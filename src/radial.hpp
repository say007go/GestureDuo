#pragma once
namespace radialUI {
constexpr UINT update = WM_APP + 35, tick = 36;
Layer layer;
bool needCenter = false;
bool tracking = false, active = false, cancelled = false, queued = false;
POINT start{}, tip{}, center{};
int current = -1;
float radius = 300;
wstring exe;
void arm(POINT pos) {
  tracking = true;
  active = cancelled = false;
  current = -1;
  start = tip = pos;
}
void prepare(const wstring &name) {
  POINT pos = start;
  exe = name;
  MONITORINFO info{sizeof(info)};
  GetMonitorInfoW(MonitorFromPoint(pos, MONITOR_DEFAULTTONEAREST), &info);
  auto r = info.rcMonitor;
  radius =
      min(302.f * scale, .54f * float(min(r.right - r.left, r.bottom - r.top)));
  int pad = int(.86 * radius);
  center = {clamp(pos.x, r.left + pad, r.right - 1 - pad),
            clamp(pos.y, r.top + pad, r.bottom - 1 - pad)};
  needCenter = hypot(pos.x - center.x, pos.y - center.y) > radius * .16;
}
// Explicit setup for standalone geometry and rendering tests.
void startAt(POINT pos, HWND target) {
  arm(pos);
  prepare(process(target));
}
void dismiss() {
  tracking = active = queued = false;
  KillTimer(win, tick);
  layer.hide();
}
void queue() {
  if (!queued) {
    queued = true;
    PostMessageW(win, update, 0, 0);
  }
}
int select(POINT point) {
  tip = point;
  double x = tip.x - center.x, y = tip.y - center.y;
  if (needCenter) {
    if (hypot(x, y) < radius * .16)
      needCenter = false;
    return -1;
  }
  if (hypot(tip.x - start.x, tip.y - start.y) < 6 * scale)
    return -1;
  int next = polar(x, y, radius, true);
  if (current >= 0 && next >= 0 && next != current) {
    double len = hypot(x, y) / radius;
    if (current / 8 != next / 8 && min(abs(len - .42), abs(len - .71)) < .014)
      return current;
    if (current % 8 != next % 8 &&
        abs(remainder(atan2(x, -y) - current % 8 * pi / 4, 2 * pi)) <
            pi / 8 + .045)
      return current;
  }
  return next;
}
void draw() {
  queued = false;
  if (!tracking || !active || cancelled || !targetValid(origin, initialFocus)) {
    layer.hide();
    return;
  }
  int size = int(ceil(.71 * radius)) + 16, w = size * 2;
  if (!layer.prepare(w, w)) {
    cancelled = true;
    return;
  }
  if (!d2d::ensureDC(layer.dc, w, w)) {
    cancelled = true;
    return;
  }
  {
    auto *rt = d2d::dcRT;
    rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    rt->BeginDraw();
    rt->SetTransform(D2D1::Matrix3x2F::Identity());
    rt->Clear(D2D1::ColorF(0, 0, 0, 0));
    float unit = radius / 302.f;
    rt->SetTransform(D2D1::Matrix3x2F::Scale(unit, unit));
    Canvas painter{rt, d2d::dcBrush};
    dial(painter,
         {size / unit, size / unit, 302, needCenter ? -2 : current, true, exe,
          (tip.x - center.x) / unit, (tip.y - center.y) / unit});
    HRESULT hr = rt->EndDraw();
    if (hr == D2DERR_RECREATE_TARGET) {
      if (d2d::dcBrush) {
        d2d::dcBrush->Release();
        d2d::dcBrush = nullptr;
      }
      if (d2d::dcRT) {
        d2d::dcRT->Release();
        d2d::dcRT = nullptr;
      }
      cancelled = true;
      layer.hide();
      return;
    }
  }
  if (!layer.show(center.x - size, center.y - size, w, w,
                  dark ? L"radial-dark.png" : L"radial.png"))
    cancelled = true;
}
void poll() {
  if (!tracking || !held) {
    dismiss();
    return;
  }
  if ((!testing && (GetAsyncKeyState(VK_ESCAPE) & 0x8000)) ||
      !targetValid(origin, initialFocus)) {
    cancelled = true;
    layer.hide();
    KillTimer(win, tick);
    return;
  }
  if (queued)
    draw();
}
} // namespace radialUI
