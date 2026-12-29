#pragma once
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>

// Only the UI owns gesture state, windows, bindings and drawing. The input
// thread reads a per-press snapshot and never waits for a UI message reply.
namespace pointerInput {
constexpr UINT wake = WM_APP + 61, cancelFocus = WM_APP + 62;
struct Rules {
  bool enabled, recording, radialMode, skipPanel, corners, picking;
  float dpi, bottom;
  wstring exclusions;
  vector<pair<int, wstring>> wheels;
};
std::shared_ptr<const Rules> published;
bool running = false;
void publish() {
  if (!running)
    return;
  Rules r{!editing && (mode == 1 || (!mode && mouseOn && !paused)),
          mode == 1,
          radial && !mode,
          cornerPage || prefs::open,
          cornersConfigured,
          !!pickInput,
          scale,
          ybottom() * scale,
          exclude,
          {}};
  for (const auto &row : rows)
    if (row.enabled && row.wheel())
      r.wheels.emplace_back(row.wheel(), row.scope);
  std::atomic_store(&published, std::make_shared<const Rules>(std::move(r)));
}
struct Sync {
  UINT msg;
  ~Sync() {
    if (running && msg != wake && msg != cancelFocus && msg != WM_PAINT &&
        msg != WM_MOUSEMOVE && msg != WM_INPUT && msg != WM_NCHITTEST &&
        msg != WM_TIMER)
      publish();
  }
};
struct Event {
  WPARAM kind;
  MSLLHOOKSTRUCT data;
  HWND target, focus;
  bool wheelMode, dragging;
  int recording;
};
std::mutex guard;
std::deque<Event> events;
bool enqueue(Event event) {
  std::lock_guard<std::mutex> lock(guard);
  if (events.empty() && !PostMessageW(win, wake, 0, 0))
    return false;
  if (events.size() >= 2048 && (!event.kind || event.kind == WM_MOUSEMOVE))
    return true;
  events.push_back(event);
  return true;
}
void consume() {
  std::deque<Event> batch;
  {
    std::lock_guard<std::mutex> lock(guard);
    batch.swap(events);
  }
  for (auto &e : batch) {
    if (!e.kind) {
      if (cornersConfigured)
        checkCorner(e.data.pt, e.dragging);
      continue;
    }
    // A mode change invalidates the rest of a queued gesture, including
    // wheel and middle-button events that precede the right-button release.
    if (mode != e.recording || editing || (!mode && (paused || !mouseOn)) ||
        (e.kind != WM_MOUSEMOVE && !IsWindow(e.target))) {
      if (held) {
        held = false;
        radialUI::dismiss();
        paintInk();
      }
      continue;
    }
    if (e.kind == WM_RBUTTONDOWN) {
      origin = e.target;
      initialFocus = e.focus;
      pressResolved = false;
      beginStroke(e.data.pt, e.wheelMode);
      continue;
    }
    gestureEvent(e.kind, e.data);
  }
}
struct Press {
  std::shared_ptr<const Rules> rules;
  HWND target{}, focus{};
  MSLLHOOKSTRUCT first{};
  bool forwarded = false, middle = false;
  wstring exe;
};
Press press;
bool middleCaptured = false;
int testClicks = 0;
// Only the hook thread can add clicks. A posted message just wakes its pump,
// so a stray thread message cannot generate input. Never inject in callback.
constexpr UINT clickWake = WM_APP + 64;
unsigned pendingClicks = 0;
void queueClick() {
  if (++pendingClicks == 1)
    PostThreadMessageW(GetCurrentThreadId(), clickWake, 0, 0);
}
void flushClicks() {
  while (pendingClicks) {
    --pendingClicks;
    if (testing)
      ++testClicks;
    else
      replayRightClick();
  }
}
HWND testWindow = nullptr;
bool intercept(WPARAM m, const MSLLHOOKSTRUCT &d) {
  if (d.flags & LLMHF_INJECTED)
    return false;
  if (m == WM_MOUSEMOVE) {
    auto rules = std::atomic_load(&published);
    if (rules->corners && !rules->picking)
      enqueue({0, d, nullptr, nullptr, false, !!press.rules, 0});
  }
  if (m == WM_RBUTTONDOWN) {
    auto r = std::atomic_load(&published);
    if (r->picking)
      return false;
    PostMessageW(win, cancelFocus, 0, 0);
    HWND fg = GetForegroundWindow();
    if (!r->enabled || (r->recording && fg != win))
      return false;
    HWND target =
        r->recording
            ? fg
            : mouseTarget(testWindow ? testWindow : WindowFromPoint(d.pt), fg);
    if (!target)
      return false;
    if (target == win && !r->recording) {
      POINT local = d.pt;
      ScreenToClient(win, &local);
      if (r->skipPanel || local.y < 94 * r->dpi || local.y > r->bottom)
        return false;
    }
    wstring exe;
    if (!r->recording && !r->exclusions.empty()) {
      exe = process(target);
      if (includes(r->exclusions, exe))
        return false;
    }
    press = {r, target, fg, d, false, false, std::move(exe)};
    return true;
  }
  if (m == WM_MBUTTONUP && middleCaptured) {
    middleCaptured = false;
    // Swallow the matching release, but do not forward it to a later press.
    if (press.rules && press.middle) {
      press.middle = false;
      enqueue({m, d, press.target, press.focus, false, false,
               int(press.rules->recording)});
    }
    return true;
  }
  if (!press.rules)
    return false;
  const auto &r = *press.rules;
  bool wheel = m == WM_MOUSEWHEEL || m == WM_MOUSEHWHEEL || m == WM_MBUTTONDOWN;
  if (!wheel && m != WM_MOUSEMOVE && m != WM_RBUTTONUP)
    return false;
  auto send = [&](WPARAM kind, const MSLLHOOKSTRUCT &data) {
    return enqueue({kind, data, press.target, press.focus, r.radialMode, true,
                    int(r.recording)});
  };
  if (!press.forwarded) {
    double dx = double(d.pt.x) - press.first.pt.x,
           dy = double(d.pt.y) - press.first.pt.y;
    if (!wheel && hypot(dx, dy) < (r.radialMode ? 5 * r.dpi : 5)) {
      if (m == WM_MOUSEMOVE)
        return false;
      bool own = press.target == win, record = r.recording;
      press = {};
      if (record)
        return true;
      if (own)
        PostMessageW(win, WM_APP + 7, 0, 0);
      else
        queueClick();
      return true;
    }
    if (!send(WM_RBUTTONDOWN, press.first)) {
      press = {};
      return false;
    }
    press.forwarded = true;
  }
  send(m, d);
  if (m == WM_RBUTTONUP) {
    press = {};
    return true;
  }
  if (!wheel)
    return false;
  int dir = wheelCode(m, short(HIWORD(d.mouseData)));
  if (!dir)
    return false;
  int matches = 0;
  if (!r.recording) {
    if (press.exe.empty())
      press.exe = process(press.target);
    for (const auto &binding : r.wheels)
      if (binding.first == dir &&
          (binding.second.empty() || includes(binding.second, press.exe)))
        ++matches;
    if (matches != 1)
      return false;
  }
  if (dir == 3)
    middleCaptured = press.middle = true;
  return true;
}
LRESULT CALLBACK callback(int code, WPARAM m, LPARAM l) {
  if (code >= 0 && !smoke &&
      intercept(m, *reinterpret_cast<MSLLHOOKSTRUCT *>(l)))
    return 1;
  return CallNextHookEx(nullptr, code, m, l);
}
// The test command posts a synthetic batch to this same message loop.
// Never install a global hook or synthesize real input in replay mode.
constexpr UINT probeMessage = WM_APP + 63;
std::function<void(bool)> probeTask;
std::thread worker;
DWORD threadId;
HANDLE stopEvent;
bool start(HINSTANCE instance) {
  running = true;
  publish();
  HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!ready || !stopEvent) {
    if (ready)
      CloseHandle(ready);
    if (stopEvent)
      CloseHandle(stopEvent);
    running = false;
    return false;
  }
  worker = std::thread([instance, ready] {
    threadId = GetCurrentThreadId();
    MSG msg{};
    PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE);
    if (!testing)
      hook = SetWindowsHookExW(WH_MOUSE_LL, callback, instance, 0);
    SetEvent(ready);
    if (!testing && !hook)
      return;
    while (MsgWaitForMultipleObjectsEx(1, &stopEvent, INFINITE, QS_ALLINPUT,
                                       MWMO_INPUTAVAILABLE) ==
           WAIT_OBJECT_0 + 1) {
      while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (!msg.hwnd && msg.message == clickWake) {
          flushClicks();
          continue;
        }
        if (testing && msg.message == probeMessage && probeTask) {
          probeTask(msg.wParam != 0);
          continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
      }
      // PeekMessage can service a hook without returning a posted message.
      // Also handle queue saturation without falling back to inline injection.
      flushClicks();
    }
    if (hook)
      UnhookWindowsHookEx(hook);
  });
  WaitForSingleObject(ready, INFINITE);
  CloseHandle(ready);
  return testing || hook != nullptr;
}
void stop() {
  if (!running)
    return;
  running = false;
  SetEvent(stopEvent);
  worker.join();
  CloseHandle(stopEvent);
  hook = nullptr;
  events.clear();
}

int stress(HWND target) {
  testWindow = target;
  bool savedRadial = radial;
  auto savedExclude = exclude;
  radial = true;
  exclude = L"Photoshop.exe";
  HANDLE done = CreateEventW(nullptr, TRUE, FALSE, nullptr);
  if (!done)
    return 420;
  int errors = 0;
  LARGE_INTEGER freq;
  QueryPerformanceFrequency(&freq);
  vector<double> samples;
  probeTask = [&](bool fence) {
    if (fence) {
      if (pendingClicks || testClicks != 2000)
        ++errors;
      SetEvent(done);
      return;
    }
    MSLLHOOKSTRUCT d{};
    d.pt = {200, 200};
    for (int i = 0; i < 2000; ++i) {
      LARGE_INTEGER a, b;
      QueryPerformanceCounter(&a);
      if (!intercept(WM_RBUTTONDOWN, d))
        ++errors;
      d.pt.x++;
      if (intercept(WM_MOUSEMOVE, d))
        ++errors;
      if (!intercept(WM_RBUTTONUP, d))
        ++errors;
      d.pt.x--;
      QueryPerformanceCounter(&b);
      samples.push_back((b.QuadPart - a.QuadPart) * 1e6 / freq.QuadPart);
    }
    if (testClicks || pendingClicks != 2000)
      ++errors;
    // The fence must run after the click wake queued by the first release.
    if (!PostThreadMessageW(GetCurrentThreadId(), probeMessage, 1, 0))
      ++errors;
  };
  if (!start(nullptr) || !PostThreadMessageW(threadId, probeMessage, 0, 0)) {
    stop();
    CloseHandle(done);
    probeTask = {};
    return 430;
  }
  // Deliberately do not dispatch any window messages on this thread.
  auto wait = WaitForSingleObject(done, 1500);
  stop();
  probeTask = {};
  running = true;
  CloseHandle(done);
  if (wait != WAIT_OBJECT_0 || errors || testClicks != 2000 || press.rules)
    return 421;
  sort(samples.begin(), samples.end());
  if (auto out = fopen("p1-probe.txt", "w")) {
    fprintf(out, "clicks=%d median_us=%.2f p95_us=%.2f max_us=%.2f\n",
            testClicks, samples[1000], samples[1899], samples.back());
    fclose(out);
  }
  MSLLHOOKSTRUCT d{};
  d.pt = {200, 200};
  d.flags = LLMHF_INJECTED;
  if (intercept(WM_RBUTTONDOWN, d))
    return 422;
  d.flags = 0;
  exclude = process(target);
  publish();
  if (intercept(WM_RBUTTONDOWN, d))
    return 423;
  exclude.clear();
  paused = true;
  publish();
  if (intercept(WM_RBUTTONDOWN, d))
    return 424;
  paused = false;
  for (bool wheelMode : {true, false}) {
    radial = wheelMode;
    publish();
    d.pt = {200, 200};
    if (!intercept(WM_RBUTTONDOWN, d))
      return 425;
    d.pt.x += 90;
    intercept(WM_MOUSEMOVE, d);
    consume();
    if (!held || (wheelMode ? !radialUI::active : path.size() < 2))
      return 426;
    if (wheelMode)
      radialUI::cancelled = true;
    intercept(WM_RBUTTONUP, d);
    consume();
    if (held || testClicks != 2000 || pending.size() != size_t(!wheelMode))
      return 427;
    pending.clear();
    radialUI::dismiss();
    for (auto event : {WM_MOUSEWHEEL, WM_MOUSEHWHEEL, WM_MBUTTONDOWN}) {
      intercept(WM_RBUTTONDOWN, d);
      d.mouseData = DWORD(WHEEL_DELTA) << 16;
      int dir = wheelCode(event, WHEEL_DELTA);
      bool bound = wheelAction(dir, process(target)) >= 0;
      if (intercept(event, d) != bound)
        return 428;
      if (event == WM_MBUTTONDOWN && bound)
        intercept(WM_MBUTTONUP, d);
      intercept(WM_RBUTTONUP, d);
      consume();
      if (held || !rolled || testClicks != 2000)
        return 429;
      pending.clear();
    }
  }
  MSG msg;
  for (UINT id : {wake, cancelFocus, RELEASED, INK_UPDATE, radialUI::update})
    while (PeekMessageW(&msg, win, id, id, PM_REMOVE)) {
    }
  inkQueued = false;
  rolled = false;
  radial = savedRadial;
  exclude = savedExclude;
  // Exercise bound wheel capture even when no wheel shortcuts have been
  // configured.
  auto record = std::make_shared<Rules>(*std::atomic_load(&published));
  record->wheels = {{1, L""}, {-2, L""}, {3, L""}};
  std::atomic_store(&published, std::shared_ptr<const Rules>(record));
  for (auto m : {WM_MOUSEWHEEL, WM_MOUSEHWHEEL, WM_MBUTTONDOWN}) {
    if (!intercept(WM_RBUTTONDOWN, d) || !intercept(m, d))
      return 431;
    if (m == WM_MBUTTONDOWN && !intercept(WM_MBUTTONUP, d))
      return 432;
    if (!intercept(WM_RBUTTONUP, d) || testClicks != 2000)
      return 433;
    events.clear();
  }
  if (!intercept(WM_RBUTTONDOWN, d) || !intercept(WM_MBUTTONDOWN, d) ||
      !intercept(WM_RBUTTONUP, d) || !intercept(WM_RBUTTONDOWN, d))
    return 435;
  events.clear();
  if (!intercept(WM_MBUTTONUP, d) || !events.empty() || middleCaptured)
    return 436;
  press = {};
  // Queue a wheel command in live mode, then enter recording before delivery.
  if (!intercept(WM_RBUTTONDOWN, d) || !intercept(WM_MOUSEWHEEL, d) ||
      !intercept(WM_RBUTTONUP, d))
    return 437;
  mode = 1;
  consume();
  mode = 0;
  if (!pending.empty() || held || radialUI::tracking)
    return 438;
  while (PeekMessageW(&msg, win, wake, cancelFocus, PM_REMOVE)) {
  }
  running = false;
  testWindow = nullptr;
  return pendingClicks ? 434 : 0;
}
} // namespace pointerInput
