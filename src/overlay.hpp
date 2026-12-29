#pragma once
// Transparent, nonactivating windows. The hook only queues ink updates.
struct Layer {
  HWND wnd = nullptr;
  HDC dc = nullptr;
  HBITMAP bitmap = nullptr;
  HGDIOBJ prior = nullptr;
  BYTE *bits = nullptr;
  int stride = 0, capacity = 0;
  bool init() {
    wnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE |
                              WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                          L"STATIC", L"", WS_POPUP, 0, 0, 0, 0, nullptr,
                          nullptr, GetModuleHandleW(nullptr), nullptr);
    return wnd != nullptr;
  }
  void release() {
    if (dc) {
      SelectObject(dc, prior);
      DeleteObject(bitmap);
      DeleteDC(dc);
    }
    dc = nullptr;
    bits = nullptr;
    stride = capacity = 0;
  }
  void hide() {
    if (wnd)
      ShowWindow(wnd, SW_HIDE);
    if (dc)
      scheduleGraphicsRelease();
    release();
  }
  void close() {
    hide();
    if (wnd)
      DestroyWindow(wnd);
    wnd = nullptr;
  }
  bool prepare(int w, int h) {
    if (!wnd || w <= 0 || h <= 0 || int64_t(w) * h > 24000000)
      return false;
    if (dc && stride >= w * 4 && capacity >= h)
      return true;
    release();
    int width = (w + 63) & ~63;
    capacity = (h + 63) & ~63;
    stride = 4 * width;
    BITMAPINFO bi{};
    auto &b = bi.bmiHeader;
    b.biSize = sizeof(b);
    b.biWidth = width;
    b.biHeight = -capacity;
    b.biPlanes = 1;
    b.biBitCount = 32;
    dc = CreateCompatibleDC(nullptr);
    if (!dc)
      return false;
    bitmap =
        CreateDIBSection(dc, &bi, DIB_RGB_COLORS, (void **)&bits, nullptr, 0);
    if (!bitmap) {
      DeleteDC(dc);
      dc = nullptr;
      return false;
    }
    prior = SelectObject(dc, bitmap);
    return true;
  }
  bool show(int x, int y, int w, int h, const wchar_t *proof = nullptr) {
    POINT dst{x, y}, src{};
    SIZE size{w, h};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(wnd, nullptr, &dst, &size, dc, &src, 0, &blend,
                             ULW_ALPHA))
      return false;
    if (testing) {
      if (proof) {
        CLSID png = {0x557cf406,
                     0x1a04,
                     0x11d3,
                     {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
        Bitmap shot(w, h, stride, PixelFormat32bppPARGB, bits);
        if (shot.Save(proof, &png, nullptr) != Ok)
          return false;
      }
    } else if (!IsWindowVisible(wnd))
      ShowWindow(wnd, SW_SHOWNOACTIVATE);
    return true;
  }
};
Layer inkLayer, noticeLayer;
constexpr UINT INK_UPDATE = WM_APP + 12, INK_TICK = 11;
bool inkQueued = false;
int inkIndex = 0;
constexpr DWORD colors[] = {0x19be6b, 0x0078da, 0x8655dd, 0x00a5ae, 0xf07e24};
bool drawInk(const Stroke &s) {
  if (s.size() < 2)
    return false;
  double x = s[0].x, y = s[0].y, X = x, Y = y;
  for (auto p : s) {
    x = min(x, p.x);
    X = max(X, p.x);
    y = min(y, p.y);
    Y = max(Y, p.y);
  }
  int pad = ceil(21 * scale), left = int(x) - pad, top = int(y) - pad;
  int w = int(X - x) + 2 * pad, h = int(Y - y) + 2 * pad;
  if (!inkLayer.prepare(w, h))
    return false;
  vector<PointF> pts;
  pts.reserve(s.size());
  for (auto p : s)
    pts.emplace_back(float(p.x - left), float(p.y - top));
  auto e = pts.back();
  int k = int(pts.size()) - 2;
  while (k > 0 && hypot(e.X - pts[k].X, e.Y - pts[k].Y) < 13 * scale)
    --k;
  float angle = atan2(e.Y - pts[k].Y, e.X - pts[k].X);
  auto wing = [&](float da) {
    return PointF(e.X - cos(angle + da) * 13 * scale,
                  e.Y - sin(angle + da) * 13 * scale);
  };
  PointF arrow[] = {wing(-.56f), e, wing(.56f)};
  {
    Bitmap b(w, h, inkLayer.stride, PixelFormat32bppPARGB, inkLayer.bits);
    Graphics g(&b);
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    for (int pass = 0; pass < 2; ++pass) {
      Color color = pass ? Color(0xff000000 | colors[inkIndex])
                         : Color(218, 255, 255, 255);
      Pen pen(color, (pass ? 3.f : 5.f) * scale);
      pen.SetStartCap(LineCapRound);
      pen.SetEndCap(LineCapRound);
      pen.SetLineJoin(LineJoinRound);
      g.DrawLines(&pen, pts.data(), int(pts.size()));
      g.DrawLines(&pen, arrow, 3);
      SolidBrush brush(color);
      float r = (pass ? 3.5f : 4.5f) * scale;
      g.FillEllipse(&brush, pts.front().X - r, pts.front().Y - r, r * 2, r * 2);
    }
  }
  return inkLayer.show(left, top, w, h, L"trace-test.png");
}
bool resultBubble(const wstring &value, const POINT *end) {
  POINT p{};
  if (end)
    p = *end;
  else
    GetCursorPos(&p);
  MONITORINFO mi{sizeof(mi)};
  if (!GetMonitorInfoW(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &mi))
    return false;
  RECT r = mi.rcWork;
  Font font(L"Microsoft YaHei UI", 18 * scale, FontStyleRegular, UnitPixel);
  RectF size;
  {
    Bitmap tmp(1, 1);
    Graphics g(&tmp);
    g.MeasureString(value.c_str(), -1, &font, PointF(0, 0), &size);
  }
  int w = min(int(r.right - r.left - 12), int(ceil(size.Width + 38 * scale))),
      h = int(48 * scale);
  int x = end ? p.x - w / 2 : r.right - w - int(20 * scale),
      y = end ? p.y + int(24 * scale) : r.bottom - h - int(20 * scale);
  if (y + h > r.bottom - 5)
    y = p.y - h - int(16 * scale);
  x = clamp(x, int(r.left + 6), int(r.right - w - 6));
  y = max(int(r.top + 5), y);
  if (!noticeLayer.prepare(w, h))
    return false;
  {
    Bitmap b(w, h, noticeLayer.stride, PixelFormat32bppPARGB, noticeLayer.bits);
    Graphics g(&b);
    g.Clear(Color(0, 0, 0, 0));
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    GraphicsPath box;
    float d = 20 * scale;
    box.AddArc(1.f, 1.f, d, d, 180, 90);
    box.AddArc(w - d - 1, 1.f, d, d, 270, 90);
    box.AddArc(w - d - 1, h - d - 1, d, d, 0, 90);
    box.AddArc(1.f, h - d - 1, d, d, 90, 90);
    box.CloseFigure();
    SolidBrush bg(Color(235, 25, 34, 48)), fg(Color(255, 255, 255, 255));
    g.FillPath(&bg, &box);
    StringFormat fmt;
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetLineAlignment(StringAlignmentCenter);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap);
    fmt.SetTrimming(StringTrimmingEllipsisCharacter);
    g.DrawString(value.c_str(), -1, &font, RectF(8, 0, w - 16, h), &fmt, &fg);
  }
  return noticeLayer.show(x, y, w, h, L"result-test.png");
}
