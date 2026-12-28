int menu(vector<wstring>);
#pragma once
constexpr int scopeMode = 6;
HWND pickWindow = nullptr, pickInput = nullptr;
bool dark = false;
wstring scopeError;
int hotCell = -1;
int ink = 0x172132, blue = 0x0067c0, muted = 0x586577;
HBRUSH inputBrush{};
int tone(int c) {
  if (!dark)
    return c;
  switch (c) {
  case 0xffffff:
    return 0x2b2b2b;
  case 0xd6dce4:
  case 0xd6dde6:
  case 0xd9dfe7:
  case 0xc8d0db:
    return 0x424242;
  case 0xdce3eb:
    return 0x181818;
  case 0xf9fafc:
    return 0x323232;
  case 0xe1e6ec:
  case 0xe0e5eb:
  case 0xe5e8ed:
    return 0x383838;
  case 0xe2e8ef:
  case 0xf4f8fd:
    return 0x353535;
  case 0xe3efff:
  case 0xecf6ff:
    return 0x1d3a52;
  case 0xf5f6f9:
  case 0xf2f6fc:
  case 0xf8f9fc:
    return 0x333333;
  case 0x939ba5:
    return 0x6b7280;
  case 0xed8100:
    return 0xffaa4c;
  }
  return c;
}
bool systemDark() {
  DWORD light = 1, bytes = sizeof(light);
  RegGetValueW(
      HKEY_CURRENT_USER,
      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
      L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &bytes);
  return !light;
}
void applyTheme() {
  dark = theme == 2 || (!theme && systemDark());
  ink = dark ? 0xf3f3f3 : 0x1a1a1a;
  muted = dark ? 0xb4b4b4 : 0x5d6470;
  blue = dark ? 0x60cdff : 0x0067c0;
  BOOL enabled = dark;
  DwmSetWindowAttribute(win, DWMWA_USE_IMMERSIVE_DARK_MODE, &enabled,
                        sizeof(enabled));
  DWORD corner = 2; // DWMWCP_ROUND
  DwmSetWindowAttribute(win, 33, &corner, sizeof(corner));
  bool mica = false;
  if (!testing && !smoke) {
    MARGINS m{-1, -1, -1, -1};
    DWORD backdrop = 2; // DWMSBT_MAINWINDOW (Win11 Mica)
    if (SUCCEEDED(DwmExtendFrameIntoClientArea(win, &m)) &&
        SUCCEEDED(DwmSetWindowAttribute(win, 38, &backdrop, sizeof(backdrop))))
      mica = true;
  }
  d2d::micaEnabled = mica;
  if (mica) {
    COLORREF defCol = 0xFFFFFFFF; // DWMWA_COLOR_DEFAULT (seamless Mica titlebar)
    DwmSetWindowAttribute(win, DWMWA_CAPTION_COLOR, &defCol, sizeof(defCol));
  } else {
    COLORREF bg = dark ? RGB(32, 32, 32) : RGB(243, 243, 243);
    DwmSetWindowAttribute(win, DWMWA_CAPTION_COLOR, &bg, sizeof(bg));
  }
  COLORREF fg = dark ? RGB(243, 243, 243) : RGB(26, 26, 26);
  DwmSetWindowAttribute(win, DWMWA_TEXT_COLOR, &fg, sizeof(fg));
  if (inputBrush)
    DeleteObject(inputBrush);
  inputBrush = CreateSolidBrush(dark ? RGB(43, 43, 43) : RGB(255, 255, 255));
  RedrawWindow(win, nullptr, nullptr,
               RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_FRAME);
}
wstring nameFor(const Action &d) {
  if (d.name == L"Enter")
    return L"回车";
  if (d.name == L"向左切换标签页")
    return L"上一标签页";
  if (d.name == L"向右切换标签页")
    return L"下一标签页";
  return d.name;
}
wstring prettyScope(const wstring &list) {
  if (list.empty())
    return L"所有应用";
  if (!_wcsicmp(list.c_str(), L"explorer.exe"))
    return L"资源管理器";
  int count = 1 + std::count(list.begin(), list.end(), L';');
  if (count > 1) {
    bool browsers = true;
    wistringstream input(list);
    wstring t;
    while (getline(input, t, L';'))
      if (!includes(L"Chrome.exe;Firefox.exe;MicrosoftEdge.exe;iexplore.exe;"
                    L"msedge.exe;safari.exe;opera.exe;qqbrowser.exe;360chrome."
                    L"exe;ego.exe;brave.exe",
                    t))
        browsers = false;
    return browsers ? L"浏览器 (" + to_wstring(count) + L")"
                    : to_wstring(count) + L" 个应用";
  }
  return list.size() > 4 && !_wcsicmp(list.c_str() + list.size() - 4, L".exe")
             ? list.substr(0, list.size() - 4)
             : list;
}
bool hasMouse(const Action &a) { return a.wheel() || !a.path().empty(); }
wstring scopeText(const Action &a) { return prettyScope(a.scope); }
bool cleanScopes(wstring src, wstring &out) {
  out.clear();
  for (auto &c : src)
    if (c == L'；' || c == L',' || c == L'，')
      c = L';';
  wistringstream list(src);
  wstring t;
  while (getline(list, t, L';')) {
    t.erase(0, t.find_first_not_of(L" \t"));
    t.erase(t.find_last_not_of(L" \t") + 1);
    if (t.empty())
      continue;
    if (t.find_first_of(L"\\/:*?\"<>|") != wstring::npos || t.size() > 255)
      return false;
    if (t.size() < 4 || _wcsicmp(t.c_str() + t.size() - 4, L".exe"))
      t += L".exe";
    if (!includes(out, t)) {
      if (!out.empty())
        out += L";";
      out += t;
    }
  }
  return out.size() <= 2048;
}
wstring appAt(POINT pt) {
  HWND root = GetAncestor(WindowFromPoint(pt), GA_ROOT);
  if (!root || root == win || root == pickWindow)
    return {};
  return process(root);
}
bool addPicked(HWND e, const wstring &name) {
  wstring out;
  if (name.empty() || !cleanScopes(content(e) + L";" + name, out))
    return false;
  SetWindowTextW(e, out.c_str());
  SendMessageW(e, EM_SETSEL, out.size(), out.size());
  SendMessageW(e, EM_SCROLLCARET, 0, 0);
  return true;
}
void endPick(bool take, POINT pt = {}) {
  if (!pickInput)
    return;
  HWND e = pickInput;
  pickInput = nullptr;
  ShowWindow(pickWindow, SW_HIDE);
  if (take) {
    auto name = appAt(pt);
    scopeError = addPicked(e, name)
                     ? L"已选中 " + name + L"，保存后生效"
                     : L"未能识别应用，请重新选择窗口或输入进程名";
  }
  if (mode == 4 && !scopeError.empty())
    detail = scopeError;
  if (testing)
    return;
  ShowWindow(win, SW_SHOW);
  SetForegroundWindow(win);
  SetFocus(win);
  redraw();
}
LRESULT CALLBACK pickerProc(HWND w, UINT m, WPARAM a, LPARAM b) {
  if (m == WM_LBUTTONUP) {
    POINT pt{GET_X_LPARAM(b), GET_Y_LPARAM(b)};
    ClientToScreen(w, &pt);
    endPick(true, pt);
    return 0;
  }
  if (m == WM_RBUTTONUP || m == WM_CLOSE ||
      (m == WM_KEYDOWN && a == VK_ESCAPE)) {
    endPick(false);
    return 0;
  }
  if (m == WM_ACTIVATE && LOWORD(a) == WA_INACTIVE && pickInput && !testing)
    PostMessageW(w, WM_CLOSE, 0, 0);
  return DefWindowProcW(w, m, a, b);
}
void startPick(HWND input) {
  scopeError.clear();
  if (!pickWindow) {
    WNDCLASSW wc{};
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpfnWndProc = pickerProc;
    wc.hCursor = LoadCursorW(nullptr, IDC_CROSS);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"GestureDuoPick";
    RegisterClassW(&wc);
    pickWindow =
        CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_LAYERED,
                        wc.lpszClassName, L"选择应用窗口", WS_POPUP, 0, 0, 1, 1,
                        nullptr, nullptr, wc.hInstance, nullptr);
  }
  if (!pickWindow ||
      !SetLayeredWindowAttributes(pickWindow, 0, 14, LWA_ALPHA)) {
    scopeError = L"无法选择窗口，请手动输入进程名";
    redraw();
    return;
  }
  pickInput = input;
  if (testing) {
    SetWindowPos(pickWindow, HWND_TOPMOST, 32, 32, 48, 48,
                 SWP_SHOWWINDOW | SWP_NOACTIVATE);
    return;
  }
  SetWindowPos(pickWindow, HWND_TOPMOST, GetSystemMetrics(SM_XVIRTUALSCREEN),
               GetSystemMetrics(SM_YVIRTUALSCREEN),
               GetSystemMetrics(SM_CXVIRTUALSCREEN),
               GetSystemMetrics(SM_CYVIRTUALSCREEN), SWP_SHOWWINDOW);
  SetForegroundWindow(pickWindow);
  SetFocus(pickWindow);
  ShowWindow(win, SW_HIDE);
}
void arrange();
void closeEditor();
void commit();
void openScope(int i) {
  selected = i;
  draft = rows[i];
  mode = scopeMode;

  scopeError.clear();
  ShowWindow(searchBox, SW_HIDE);
  SetWindowTextW(editBox, draft.scope.c_str());

  arrange();
  ShowWindow(editBox, SW_SHOW);

  SetFocus(win);
  redraw();
}
void removeScopeEntry(HWND e) {
  wstring src;
  if (!cleanScopes(content(e), src) || src.empty())
    return;
  wistringstream stream(src);
  wstring item;
  vector<wstring> labels, items;
  while (getline(stream, item, L';')) {
    labels.push_back(L"移除  " + item);
    items.push_back(item);
  }
  int choice = menu(labels);
  if (!choice)
    return;
  items.erase(items.begin() + choice - 1);
  wstring result;
  for (auto &name : items) {
    if (!result.empty())
      result += L";";
    result += name;
  }
  SetWindowTextW(e, result.c_str());
  InvalidateRect(e, nullptr, TRUE);
}
void clickScope(int x, int y) {
  x -= W / 2 - 260;
  y -= H / 2 - 136;
  scopeError.clear();
  if (y >= 211 && y <= 247) {
    if (x >= 280 && x <= 379)
      closeEditor();
    else if (x >= 390 && x <= 495)
      commit();
  } else if (y >= 75 && y <= 115) {
    if (x >= 260 && x < 299)
      removeScopeEntry(editBox);
    else if (x >= 310 && x < 415)
      startPick(editBox);
    else if (x >= 423 && x <= 499)
      SetWindowTextW(editBox, L"");
  }
  redraw();
}
pair<int, int> cellBounds(int c) {
  int half1 = min(48, (col(2) - col(1)) / 2 - 8);
  int half2 = min(int(W * .082f),
                  min(col(2) - (col(1) + half1) - 8, col(3) - 24 - col(2)));
  switch (c) {
  case 0:
    return {col(0) + 25, col(1) - half1 - 8};
  case 1:
    return {col(1) - half1, col(1) + half1};
  case 2:
    return {col(2) - half2, col(2) + half2};
  case 3:
    return {col(3) - 20, col(5) - 12};
  case 4:
    return {col(5) - 8, col(4) - 24};
  default:
    return {col(4) - 18, col(4) + 18};
  }
}
int cellAt(int x) {
  if (x >= col(4) - 22)
    return 5;
  if (x >= col(5) - 10)
    return 4;
  if (x >= col(3) - 22)
    return 3;
  int half1 = min(48, (col(2) - col(1)) / 2 - 8);
  if (x >= col(1) + half1 + 4)
    return 2;
  if (x >= col(1) - half1 - 4)
    return 1;
  return 0;
}

LRESULT CALLBACK editPaint(HWND e, UINT msg, WPARAM wp, LPARAM lp, UINT_PTR,
                           DWORD_PTR) {
  if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS) {
    auto value = DefSubclassProc(e, msg, wp, lp);
    InvalidateRect(e, nullptr, TRUE);
    redraw();
    return value;
  }
  if ((msg == WM_PAINT || msg == WM_PRINTCLIENT) && GetFocus() != e) {
    auto raw = content(e);
    wstring label;
    if (e == searchBox && raw.empty())
      label = L"搜索动作";
    if(e==editBox&&mode==7&&raw.empty())label=L"搜索预设动作或快捷键";
    if (e != searchBox && mode == scopeMode)
      label = prettyScope(raw);
    if (!label.empty()) {
      PAINTSTRUCT ps{};
      auto dc = msg == WM_PAINT ? BeginPaint(e, &ps) : (HDC)wp;
      RECT r;
      GetClientRect(e, &r);
      SaveDC(dc);
      FillRect(dc, &r, inputBrush);
      SelectObject(dc, (HFONT)SendMessageW(e, WM_GETFONT, 0, 0));
      int color = raw.empty() ? muted : ink;
      SetTextColor(dc, RGB(color >> 16, (color >> 8) & 255, color & 255));
      SetBkMode(dc, TRANSPARENT);
      DrawTextW(dc, label.c_str(), -1, &r,
                DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
      RestoreDC(dc, -1);
      if (msg == WM_PAINT)
        EndPaint(e, &ps);
      return 0;
    }
  }
  return DefSubclassProc(e, msg, wp, lp);
}
wstring normalized(wstring s) {
  s.erase(remove_if(s.begin(), s.end(), [](wchar_t c) { return iswspace(c); }),
          s.end());
  return s;
}
