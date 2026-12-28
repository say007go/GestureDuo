#pragma once
bool cornerPage = false;

constexpr UINT cornerMessage = WM_APP + 19;
constexpr const wchar_t *cornerNames[] = {L"左上角", L"右上角", L"左下角",
                                          L"右下角"};
CornerKeys cornerEdit, cornerBaseline;
int captureCorner = -1;
bool captureWin = false;
wstring chordText(const Keys &keys) {
  wstring text;
  for (auto k : keys) {
    if (!text.empty())
      text += L" + ";
    text += keyName(k);
  }
  return text;
}
wstring cornerLabel(const Keys &keys) {
  auto s = chordText(keys);
  if (keys == Keys{VK_LWIN})
    return s + L"  ·  开始菜单";
  if (keys == Keys{VK_LWIN, 'D'})
    return s + L"  ·  显示桌面";
  if (keys == Keys{VK_LWIN, VK_TAB})
    return s + L"  ·  任务视图";
  if (keys == Keys{VK_LWIN, 'E'})
    return s + L"  ·  资源管理器";
  return s;
}
void openCorners() {
  cornerPage = true;
  cornerEdit = corners;
  if (!cornersConfigured) {
    cornerEdit[2] = {VK_LWIN, 'D'};
    cornerEdit[3] = {VK_LWIN};
  }
  cornerBaseline = cornerEdit;
  captureCorner = -1;
  ShowWindow(searchBox, SW_HIDE);
  SetFocus(win);
  redraw();
}
// Hot areas face inward only. A small exit band prevents chatter and also
// prevents an adjacent monitor's corner firing on the same crossing.
struct HotSpot {
  POINT p;
  int index;
  RECT area;
};
struct Trigger {
  vector<HotSpot> spots;
  vector<RECT> screens;
  bool latched = false;
  int reach = 4, exitDistance = 9;
  static bool inside(POINT pt, const RECT &r) {
    return pt.x >= r.left && pt.x < r.right && pt.y >= r.top && pt.y < r.bottom;
  }
  POINT bounded(POINT pt) const {
    // Some pointer reports are still outside the virtual desktop before
    // Windows clips them. Never clamp through an internal monitor gap.
    if (screens.size() == 1) {
      auto r = screens.front();
      pt.x = clamp(pt.x, r.left, r.right - 1);
      pt.y = clamp(pt.y, r.top, r.bottom - 1);
    }
    return pt;
  }
  int enter(POINT pt, bool blocked) {
    pt = bounded(pt);
    if (latched) {
      for (const auto &spot : spots)
        if (abs(spot.p.x - pt.x) < exitDistance &&
            abs(spot.p.y - pt.y) < exitDistance)
          return -1;
      latched = false;
    }
    for (const auto &spot : spots)
      if (inside(pt, spot.area)) {
        latched = true;
        return blocked ? -1 : spot.index;
      }
    return -1;
  }
  void add(RECT r) {
    if (r.right <= r.left || r.bottom <= r.top)
      return;
    screens.push_back(r);
    for (int i = 0; i < 4; i++) {
      LONG x = i % 2 ? r.right - reach : r.left,
           y = i >= 2 ? r.bottom - reach : r.top;
      spots.push_back(
          {{i % 2 ? r.right - 1 : r.left, i >= 2 ? r.bottom - 1 : r.top},
           i,
           {x, y, x + reach, y + reach}});
    }
  }
} trigger;
BOOL CALLBACK addScreen(HMONITOR, HDC, LPRECT r, LPARAM data) {
  reinterpret_cast<Trigger *>(data)->add(*r);
  return TRUE;
}
constexpr UINT_PTR cornerRetry = 42;
int waitingCorner = -1;
void updateScreens() {
  auto previous =
      SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
  trigger = Trigger{};
  trigger.reach = clamp(int(lround(3 * scale)), 4, 7);
  trigger.exitDistance = trigger.reach + 5;
  EnumDisplayMonitors(nullptr, nullptr, addScreen,
                      reinterpret_cast<LPARAM>(&trigger));
  POINT p{};
  GetCursorPos(&p);
  trigger.enter(p, true);
  if (previous)
    SetThreadDpiAwarenessContext(previous);
  waitingCorner = -1;
  KillTimer(win, cornerRetry);
}
bool busyButtons() {
  for (int k : {VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2,
                VK_CONTROL, VK_SHIFT, VK_MENU, VK_LWIN, VK_RWIN})
    if (GetAsyncKeyState(k) & 0x8000)
      return true;
  return false;
}
void checkCorner(POINT pt, bool dragging) {
  const int slot = trigger.enter(pt, dragging || !mouseOn || paused || mode ||
                                         editing || captureCorner >= 0);
  if (!trigger.latched && waitingCorner >= 0) {
    waitingCorner = -1;
    KillTimer(win, cornerRetry);
  }
  if (slot < 0 || corners[slot].empty() || busyButtons())
    return;
  if (!PostMessageW(win, cornerMessage, slot,
                    reinterpret_cast<LPARAM>(GetForegroundWindow())))
    trigger.latched = false;
}
void performCorner(int index, HWND target, bool retry = false) {
  if (index < 0 || index >= 4 || paused || editing || mode ||
      captureCorner >= 0 || !mouseOn || corners[index].empty() || busyButtons())
    return;
  HWND fg = GetForegroundWindow();
  if (!target) {
    if (!fg && !retry && trigger.latched) {
      waitingCorner = index;
      SetTimer(win, cornerRetry, 25, nullptr);
      return;
    }
    // No original focus: never deliver custom shortcuts to another app.
    if (corners[index] != Keys{VK_LWIN} && corners[index] != Keys{VK_LWIN, 'D'})
      return;
    target = fg;
  }
  if (!target || target != fg || includes(exclude, process(target)))
    return;
  Action a;
  a.keys = corners[index];
  if (desktopRoot(target) && desktopBlocked(a))
    return;
  wstring name = wstring(cornerNames[index]) + L" · " + chordText(a.keys);
  if (testing || preview) {
    notifyUser(name + L"（仅识别）");
    return;
  }
  if (!execute(target, a))
    notifyUser(name + L" · 未执行");
}
void closeEditor();
int menu(vector<wstring>);
void finishCorners() {
  corners = cornerBaseline = cornerEdit;
  cornersConfigured = true;
  captureCorner = -1;
  persist();
}
void chooseCorner(int row) {
  captureCorner = -1;
  auto &keys = cornerEdit[row];
  int k = menu({L"Win  ·  开始菜单", L"Win + D  ·  显示桌面",
                L"Win + Tab  ·  任务视图", L"Win + E  ·  文件资源管理器",
                L"自定义快捷键…", L"自定义 Win 组合键…", L"清除快捷键"});
  if (k >= 1 && k <= 4)
    keys = CornerKeys{Keys{VK_LWIN}, Keys{VK_LWIN, 'D'}, Keys{VK_LWIN, VK_TAB},
                      Keys{VK_LWIN, 'E'}}[k - 1];
  if (k == 5 || k == 6) {
    captureCorner = row;
    captureWin = k == 6;
    SetFocus(win);
  }
  if (k == 7)
    keys.clear();
  redraw();
}
void editCorner(int x, int y) {
  CornerLayout a;
  if (y >= a.foot && y <= a.foot + 36) {
    if (x >= W - 276 && x < W - 176)
      openCorners();
    if (x >= W - 160 && x <= W - 52)
      finishCorners();
    return;
  }
  int n = a.corner(x, y);
  if (n >= 0) {
    chooseCorner(n);
    return;
  }
  for (int i = 0; i < 4; i++) {
    int t = a.start + a.step * i;
    if (y >= t && y < t + 34) {
      if (x >= a.field && x < a.field + a.fw)
        chooseCorner(i);
      else if (x >= W - 83 && x < W - 43) {
        cornerEdit[i].clear();
        captureCorner = -1;
        redraw();
      }
    }
  }
}
bool cornerKey(int k) {
  if (k == VK_ESCAPE) {
    if (captureCorner >= 0) {
      captureCorner = -1;
      redraw();
    } else
      openCorners();
    return true;
  }
  if (captureCorner < 0) {
    if (k == VK_RETURN)
      finishCorners();
    return true;
  }
  if (k == VK_CONTROL || k == VK_SHIFT || k == VK_MENU || k == VK_LWIN ||
      k == VK_RWIN)
    return true;
  Keys keys;
  if (captureWin)
    keys.push_back(VK_LWIN);
  for (int m : {VK_CONTROL, VK_SHIFT, VK_MENU})
    if (GetKeyState(m) & 0x8000)
      keys.push_back(m);
  keys.push_back(k);
  cornerEdit[captureCorner] = keys;
  captureCorner = -1;
  redraw();
  return true;
}
