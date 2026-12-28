#pragma once
#include "data.hpp"
#include "touch.hpp"
#include <shellapi.h>
#include <shlwapi.h>
#include <sstream>
#include <variant>
using Keys = vector<int>;
using CornerKeys = array<Keys, 4>;
CornerKeys corners{};
bool cornersConfigured = false;
struct Action {
  int id = 0, glyph = -1;
  wstring name, target, scope;
  Keys keys;
  Hand pad;
  std::variant<Stroke, int> mouse;
  const Stroke &path() const {
    static const Stroke empty;
    auto p = std::get_if<Stroke>(&mouse);
    return p ? *p : empty;
  }
  int wheel() const {
    auto p = std::get_if<int>(&mouse);
    return p ? *p : 0;
  }
  bool enabled = true;
};
vector<Action> rows;
bool radial = false;
array<int, 24> slots{};
int idSeed = 1;
int newId() {
  while (
      any_of(rows.begin(), rows.end(), [](auto &a) { return a.id == idSeed; }))
    ++idSeed;
  return idSeed++;
}
void seedWheel() {
  // Clockwise from north. Empty slots remain unbound.
  const wchar_t *names[] = {
      L"复制",         L"",         L"向右切换标签页", L"",
      L"粘贴",         L"",         L"向左切换标签页", L"",
      L"切换顶置",     L"",         L"打开剪贴板",     L"查找",
      L"显示桌面",     L"撤回",     L"全选",           L"新建标签页",
      L"最大化或还原", L"关闭窗口", L"前进",           L"刷新",
      L"最小化",       L"打开微信", L"后退",           L"关闭标签页"};
  slots.fill(0);
  for (int i = 0; i < 24; i++)
    for (auto &a : rows)
      if (!a.name.empty() && a.name == names[i]) {
        slots[i] = a.id;
        break;
      }
}
bool mouseOn = true, padOn = true, preview = true, feedback = true;
int theme = 0;
bool traceOn = true;
bool padNoticeSeen = false;
wstring exclude, file;
const wchar_t *defaults =
#include "default.inc"
    ;
bool includes(const wstring &, const wstring &);
wstring legacyScope(const Action &a, const wstring &ms, const wstring &ps) {
  if (a.pad.empty())
    return ms;
  if (a.path().empty() && !a.wheel())
    return ps;
  if (ms.empty() || ps.empty())
    return {};
  wstring out = ms;
  wistringstream input(ps);
  wstring item;
  while (getline(input, item, L';'))
    if (!item.empty() && !includes(out, item))
      out += L";" + item;
  return out;
}
void load(const wstring &text) {
  auto j = mouse::Parser{text}.parse();
  auto flag = [](auto &a, auto k) { return a[k].value == L"1"; };
  mouseOn = flag(j, L"mouseOn");
  padOn = flag(j, L"padOn");
  padNoticeSeen = j.obj.count(L"padNoticeSeen") && flag(j, L"padNoticeSeen");
  preview = flag(j, L"preview");
  theme = j.obj.count(L"theme") ? clamp(stoi(j[L"theme"].value), 0, 2) : 0;
  traceOn = !j.obj.count(L"traceOn") || flag(j, L"traceOn");
  feedback = flag(j, L"feedback");
  exclude = j[L"exclude"].value;
  corners = {};
  cornersConfigured = j.obj.count(L"corners") != 0;
  if (cornersConfigured) {
    const auto &group = j[L"corners"].list;
    if (group.size() != 4)
      throw 1;
    for (int i = 0; i < 4; i++) {
      if (group[i].list.size() > 5)
        throw 1;
      for (auto &key : group[i].list) {
        int k = stoi(key.value);
        if (k < 1 || k > 254)
          throw 1;
        corners[i].push_back(k);
      }
    }
  }
  rows.clear();
  auto stroke = [](const auto &v) {
    Stroke s;
    for (auto &p : v.list) {
      double x = stod(p.list.at(0).value), y = stod(p.list.at(1).value);
      if (!isfinite(x) || !isfinite(y) || abs(x) > 1e7 || abs(y) > 1e7)
        throw 1;
      s.push_back({x, y});
    }
    return s;
  };
  for (auto &r : j[L"actions"].list) {
    Action d;
    if (r.obj.count(L"id"))
      d.id = stoi(r[L"id"].value);
    if (r.obj.count(L"icon"))
      d.glyph = clamp(stoi(r[L"icon"].value), -1, 63);
    d.name = r[L"name"].value;
    d.target = r[L"target"].value;

    d.enabled = flag(r, L"enabled");
    for (auto &p : r[L"pad"].list) {
      d.pad.push_back(stroke(p));
      if (d.pad.back().empty())
        throw 1;
    }
    const auto &input = r[L"mouse"];
    d.mouse = stroke(input);
    if (d.path().empty()) {
      int code = input.obj.count(L"wheel") ? stoi(input[L"wheel"].value)
                 : r.obj.count(L"wheel")   ? stoi(r[L"wheel"].value)
                                           : 0;
      if (code < -2 || code > 3)
        throw 1;
      if (code)
        d.mouse = code;
    }
    if (d.path().size() == 1)
      throw 1;
    for (auto &k : r[L"keys"].list)
      d.keys.push_back(stoi(k.value));
    // Legacy files can contain mouse-only actions with no primary keys.
    if (d.keys.empty() && d.target.empty() && r.obj.count(L"alternate"))
      for (auto &k : r[L"alternate"].list)
        d.keys.push_back(stoi(k.value));
    // Only discard unchanged legacy aliases, never a custom recorded action.
    if (d.pad.empty() && d.target.empty()) {
      if (d.name == L"关闭标签页 (2)" && d.keys == Keys{17, 87} &&
          d.path().size() == 2 && d.path()[0].x == 100 &&
          d.path()[0].y == 100 && d.path()[1].x == 0 && d.path()[1].y == 0 &&
          any_of(j[L"actions"].list.begin(), j[L"actions"].list.end(),
                 [](auto &x) {
                   return x[L"name"].value == L"关闭标签页" &&
                          x[L"keys"].list.size() == 2 &&
                          x[L"keys"].list[0].value == L"17" &&
                          x[L"keys"].list[1].value == L"87";
                 }))
        continue;
    }
    d.scope = r.obj.count(L"scope")
                  ? r[L"scope"].value
                  : legacyScope(d, r[L"ms"].value, r[L"ps"].value);
    rows.push_back(d);
  }
  for (int sign : {1, -1}) {
    auto it = find_if(rows.begin(), rows.end(), [&](const Action &a) {
      return a.name == (sign == 1 ? L"向左切换标签页" : L"向右切换标签页") &&
             a.keys == (sign == 1 ? Keys{17, 16, 9} : Keys{17, 9}) &&
             a.enabled && !a.wheel();
    });
    if (it == rows.end())
      continue;
    auto old = find_if(rows.begin(), rows.end(), [&](const Action &a) {
      return a.wheel() == sign && a.keys == Keys{17, sign == 1 ? 33 : 34} &&
             a.name == (sign == 1 ? L"滚轮切换-上" : L"滚轮切换-下") &&
             a.enabled && a.path().empty() && a.pad.empty() &&
             a.scope.empty() && a.target.empty();
    });
    if (old != rows.end()) {
      if (it->path().empty())
        it->mouse = sign;
      rows.erase(old);
    }
  }
  idSeed = 1;
  for (auto &a : rows) {
    if (a.id < 0 || a.id > 1000000000 ||
        (a.id && count_if(rows.begin(), rows.end(),
                          [&](auto &b) { return a.id == b.id; }) > 1))
      throw 1;
    if (!a.id)
      a.id = newId();
    idSeed = max(idSeed, a.id + 1);
  }
  radial = j.obj.count(L"radial") && flag(j, L"radial");
  if (!j.obj.count(L"wheelSlots")) {
    seedWheel();
    radial = false;
  } else {
    auto &data = j[L"wheelSlots"].list;
    if (data.size() != 24)
      throw 1;
    for (int i = 0; i < 24; i++) {
      int id = stoi(data[i].value);
      slots[i] =
          any_of(rows.begin(), rows.end(), [&](auto &a) { return a.id == id; })
              ? id
              : 0;
    }
  }
}
wstring quote(wstring s) {
  wstring r = L"\"";
  for (auto c : s) {
    if (c == '\\' || c == '"')
      r += '\\';
    if (c >= 32)
      r += c;
  }
  return r + L"\"";
}
wstring encode() {
  wostringstream o;
  o << L"{\"mouseOn\":" << mouseOn << L",\"padOn\":" << padOn
    << L",\"padNoticeSeen\":" << padNoticeSeen << L",\"preview\":" << preview
    << L",\"theme\":" << theme << L",\"traceOn\":" << traceOn
    << L",\"feedback\":" << feedback << L",\"exclude\":" << quote(exclude)
    << L",\"actions\":[";
  auto list = [&](auto &a, auto emit) {
    o << '[';
    bool first = true;
    for (auto &p : a) {
      if (!first)
        o << ',';
      emit(p);
      first = false;
    }
    o << ']';
  };
  auto stroke = [&](auto &s) {
    list(s, [&](auto p) { o << '[' << int(p.x) << ',' << int(p.y) << ']'; });
  };
  auto key = [&](int k) { o << k; };
  for (auto &d : rows) {
    if (&d != &rows.front())
      o << ',';
    o << L"\n{\"id\":" << d.id << L",\"icon\":" << d.glyph << L",\"name\":"
      << quote(d.name) << L",\"target\":" << quote(d.target) << L",\"scope\":"
      << quote(d.scope) << L",\"enabled\":" << d.enabled << L",\"keys\":";
    list(d.keys, key);
    o << L",\"mouse\":";
    if (d.wheel())
      o << L"{\"wheel\":" << d.wheel() << L"}";
    else
      stroke(d.path());
    o << L",\"pad\":";
    list(d.pad, stroke);
    o << '}';
  }
  o << L"\n]";
  o << L",\"radial\":" << radial << L",\"wheelSlots\":";
  list(slots, key);
  if (cornersConfigured) {
    o << L",\"corners\":";
    list(corners, [&](auto &k) { list(k, key); });
  }
  return o.str() + L"}";
}
bool save() {
  auto s = encode();
  string buf(s.size() * 4, 0);
  int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), s.size(), buf.data(),
                              buf.size(), 0, 0);
  auto tmp = file + L".tmp";
  auto f = _wfopen(tmp.c_str(), L"wb");
  if (!f)
    return false;
  bool ok = fwrite(buf.data(), 1, n, f) == size_t(n);
  return fclose(f) == 0 && ok &&
         MoveFileExW(tmp.c_str(), file.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
void readFile() {
  auto f = _wfopen(file.c_str(), L"rb");
  if (!f) {
    if (errno != ENOENT)
      throw 1;
    load(defaults);
    if (!save())
      throw 1;
    return;
  }
  fseek(f, 0, SEEK_END);
  long n = ftell(f);
  rewind(f);
  if (n < 1 || n > 16000000) {
    fclose(f);
    throw 1;
  }
  string b(n, 0);
  auto got = fread(b.data(), 1, n, f);
  fclose(f);
  if (got != size_t(n))
    throw 1;
  wstring s(n, 0);
  s.resize(MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, b.data(), n,
                               s.data(), n));
  load(s);
}
bool includes(const wstring &scope, const wstring &exe) {
  wistringstream ss(scope);
  wstring t;
  while (getline(ss, t, L';')) {
    t.erase(0, t.find_first_not_of(L" \t"));
    t.erase(t.find_last_not_of(L" \t") + 1);
    if (!t.empty() && !_wcsicmp(t.c_str(), exe.c_str()))
      return true;
  }
  return false;
}
wstring rawProcess(HWND w) {
  DWORD id = 0;
  GetWindowThreadProcessId(w, &id);
  auto h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
  wchar_t b[2048];
  DWORD n = 2048;
  wstring s;
  if (h) {
    if (QueryFullProcessImageNameW(h, 0, b, &n))
      s = b;
    CloseHandle(h);
  }
  return s.substr(s.find_last_of(L"\\/") + 1);
}
wstring process(HWND w) {
  auto name = rawProcess(w);
  if (!_wcsicmp(name.c_str(), L"ApplicationFrameHost.exe")) {
    auto child =
        FindWindowExW(w, nullptr, L"Windows.UI.Core.CoreWindow", nullptr);
    if (child) {
      auto exe = rawProcess(child);
      if (!exe.empty())
        return exe;
    }
  }
  return name;
}
double similarity(const Stroke &a, const Stroke &b) {
  if (a.size() < 2 || b.size() < 2)
    return 0;
  auto x = mouse::normalize(a), y = mouse::normalize(b);
  double e = 0;
  for (size_t i = 0; i < x.size(); i++)
    e += duo::distance(x[i], y[i]) / x.size();
  return e < .44 ? 1 - e : 0;
}
double padScore(const Hand &a, const Hand &b) {
  if (a.empty() || a.size() != b.size())
    return 0;
  double sum = 0;
  for (size_t i = 0; i < a.size(); i++) {
    double n = compare(a[i], b[i]);
    if (n <= 80)
      return 0;
    sum += n;
  }
  return sum / (100 * a.size());
}
bool overlaps(const wstring &a, const wstring &b) {
  if (a.empty() || b.empty())
    return true;
  wistringstream ss(a);
  wstring t;
  while (getline(ss, t, L';')) {
    t.erase(0, t.find_first_not_of(L" \t"));
    t.erase(t.find_last_not_of(L" \t") + 1);
    if (includes(b, t))
      return true;
  }
  return false;
}
int wheelAction(int sign, const wstring &exe = L"") {
  if (!sign)
    return -1;
  int found = -1;
  for (int i = 0; i < int(rows.size()); ++i)
    if (rows[i].enabled && rows[i].wheel() == sign &&
        (rows[i].scope.empty() || includes(rows[i].scope, exe))) {
      if (found != -1)
        return -2;
      found = i;
    }
  return found;
}
wstring conflict(const Action &d, int id) {
  if (!d.enabled)
    return {};
  for (int i = 0; i < int(rows.size()); i++) {
    if (i == id || !rows[i].enabled)
      continue;
    const auto &a = rows[i];
    if (!overlaps(d.scope, a.scope))
      continue;
    if (d.wheel() && d.wheel() == a.wheel())
      return L"鼠标手势已用于「" + a.name + L"」";
    if (similarity(d.path(), a.path()) > .90)
      return L"鼠标手势已用于「" + a.name + L"」";
    if (padScore(d.pad, a.pad) > .95)
      return L"触控板手势已用于「" + a.name + L"」";

    if (!d.name.empty() && !_wcsicmp(d.name.c_str(), a.name.c_str()))
      return L"已有同名动作，请直接编辑「" + a.name + L"」";
    if ((!d.keys.empty() && d.keys == a.keys) ||
        (!d.target.empty() && d.target == a.target))
      return L"操作已用于「" + a.name + L"」，请在原动作上绑定手势";
  }
  return {};
}
int findAction(bool mouseInput, const Hand &h, const wstring &exe) {
  if (includes(exclude, exe))
    return -1;
  int result = -1;
  double best = 0;
  for (int i = 0; i < int(rows.size()); i++) {
    auto &d = rows[i];
    if (!d.enabled)
      continue;
    auto &scope = d.scope;
    if (!scope.empty() && !includes(scope, exe))
      continue;
    double q = mouseInput ? similarity(h.at(0), d.path()) : padScore(h, d.pad);
    if (q > 0 && best > 0 && abs(best - q) < 0.02) {
      result = -2;
      best = max(q, best);
      continue;
    }
    if (q > best) {
      best = q;
      result = i;
    }
  }
  return result;
}
wstring keyName(int k) {
  switch (k) {
  case VK_PRIOR:
    return L"PgUp";
  case VK_NEXT:
    return L"PgDn";
  case VK_HOME:
    return L"Home";
  case VK_END:
    return L"End";
  case VK_DELETE:
    return L"Del";
  case VK_LEFT:
    return L"←";
  case VK_RIGHT:
    return L"→";
  case VK_UP:
    return L"↑";
  case VK_DOWN:
    return L"↓";
  case 173:
    return L"静音";
  case 174:
    return L"音量 −";
  case 175:
    return L"音量 +";
  case 176:
    return L"下一曲";
  case 177:
    return L"上一曲";
  case 179:
    return L"播放 / 暂停";
  case 187:
    return L"+";
  case 189:
    return L"−";
  case VK_CONTROL:
    return L"Ctrl";
  case VK_SHIFT:
    return L"Shift";
  case VK_MENU:
    return L"Alt";
  case VK_LWIN:
    return L"Win";
  case 166:
    return L"后退";
  case 167:
    return L"前进";
  }
  wchar_t b[64] = {};
  auto sc = MapVirtualKeyW(k, MAPVK_VK_TO_VSC_EX);
  GetKeyNameTextW(((sc & 255) << 16) | (sc > 255 ? 1 << 24 : 0), b, 64);
  return *b ? b : to_wstring(k);
}
wstring operation(const Action &d) {
  if (d.target == L"@maximize")
    return L"最大化";
  if (d.target == L"@restore")
    return L"还原";
  if (d.target == L"@lock")
    return L"Win + L";
  if (d.target == L"@max")
    return L"最大化 / 还原";
  if (d.target == L"@min")
    return L"最小化";
  if (d.target == L"@top")
    return L"切换置顶";
  if (d.target == L"@browser")
    return L"默认浏览器";
  if (!d.target.empty())
    return d.target;
  wstring s;
  for (int k : d.keys) {
    if (!s.empty())
      s += L" + ";
    s += keyName(k);
  }
  return s;
}
bool minimizeWindow(HWND w) {
  return PostMessageW(w, WM_SYSCOMMAND, SC_MINIMIZE, 0);
}
bool execute(HWND w, const Action &d) {
  if (!IsWindow(w) || (d.target.empty() && GetForegroundWindow() != w))
    return false;
  if (d.target == L"@min")
    return minimizeWindow(w);
  if (d.target == L"@maximize")
    return ShowWindowAsync(w, SW_MAXIMIZE);
  if (d.target == L"@restore")
    return ShowWindowAsync(w, SW_RESTORE);
  if (d.target == L"@lock")
    return LockWorkStation();
  if (d.target == L"@max")
    return ShowWindowAsync(w, IsZoomed(w) ? SW_RESTORE : SW_MAXIMIZE);
  if (d.target == L"@top")
    return SetWindowPos(w,
                        (GetWindowLongW(w, GWL_EXSTYLE) & WS_EX_TOPMOST)
                            ? HWND_NOTOPMOST
                            : HWND_TOPMOST,
                        0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
  if (d.target == L"@browser") {
    wchar_t path[2048];
    DWORD len = 2048;
    if (AssocQueryStringW(ASSOCF_IS_PROTOCOL, ASSOCSTR_EXECUTABLE, L"https",
                          L"open", path, &len) != S_OK)
      return false;
    return INT_PTR(ShellExecuteW(nullptr, L"open", path, nullptr, nullptr,
                                 SW_SHOWNORMAL)) > 32;
  }
  if (!d.target.empty())
    return INT_PTR(ShellExecuteW(nullptr, L"open", d.target.c_str(), nullptr,
                                 nullptr, SW_SHOWNORMAL)) > 32;
  const auto &keys = d.keys;
  vector<INPUT> events;
  for (int k : keys) {
    INPUT e{};
    e.type = INPUT_KEYBOARD;
    e.ki.wVk = k;
    if ((k >= 33 && k <= 46) || k == 91 || (k >= 166 && k <= 179))
      e.ki.dwFlags = KEYEVENTF_EXTENDEDKEY;
    events.push_back(e);
  }
  for (int i = int(keys.size()) - 1; i >= 0; i--) {
    auto e = events[i];
    e.ki.dwFlags |= KEYEVENTF_KEYUP;
    events.push_back(e);
  }
  return !events.empty() && SendInput(events.size(), events.data(),
                                      sizeof(INPUT)) == events.size();
}
