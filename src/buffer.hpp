#pragma once
// A retained top-down bitmap for the settings window. No surface in the tray.
struct BackBuffer {
  HDC dc = nullptr;
  HBITMAP bitmap = nullptr;
  HGDIOBJ previous = nullptr;
  BYTE *bits = nullptr;
  int w = 0, h = 0;
  bool full = true;
  vector<RECT> patches;
  void release() {
    if (dc) {
      SelectObject(dc, previous);
      DeleteObject(bitmap);
      DeleteDC(dc);
    }
    dc = nullptr;
    bits = nullptr;
    w = h = 0;
    full = true;
    patches.clear();
  }
  bool prepare(HDC screen, int width, int height) {
    if (dc && w == width && h == height)
      return true;
    release();
    BITMAPINFO bi{};
    auto &b = bi.bmiHeader;
    b.biSize = sizeof(b);
    b.biWidth = width;
    b.biHeight = -height;
    b.biPlanes = 1;
    b.biBitCount = 32;
    auto bm = CreateDIBSection(screen, &bi, DIB_RGB_COLORS, (void **)&bits,
                               nullptr, 0);
    if (!bm)
      return false;
    dc = CreateCompatibleDC(screen);
    if (!dc) {
      DeleteObject(bm);
      return false;
    }
    bitmap = bm;
    previous = SelectObject(dc, bitmap);
    w = width;
    h = height;
    return true;
  }
} surface;
struct FontPool {
  struct Entry {
    wstring family;
    float pixels;
    bool bold;
    Font *value;
  };
  vector<Entry> entries;
  Font *lookup(const wchar_t *name, float pixels, bool bold) {
    pixels = roundf(pixels * 4) / 4;
    for (auto &f : entries)
      if (f.pixels == pixels && f.bold == bold && f.family == name)
        return f.value;
    if (entries.size() >= 64)
      clear();
    entries.push_back(
        {name, pixels, bold,
         new Font(name, pixels, bold ? FontStyleBold : FontStyleRegular,
                  UnitPixel)});
    return entries.back().value;
  }
  void clear() {
    for (auto &f : entries)
      delete f.value;
    entries.clear();
  }
} fonts;
void redraw() {
  surface.full = true;
  InvalidateRect(win, nullptr, FALSE);
}
void invalidateArea(int x, int y, int w, int h) {
  RECT r{LONG(floor(x * scale)), LONG(floor(y * scale)),
         LONG(ceil((x + w) * scale)), LONG(ceil((y + h) * scale))};
  if (!surface.full) {
    auto &list = surface.patches;
    for (auto it = list.begin(); it != list.end();) {
      RECT overlap;
      if (IntersectRect(&overlap, &r, &*it)) {
        UnionRect(&r, &r, &*it);
        it = list.erase(it);
      } else
        ++it;
    }
    list.push_back(r);
    if (list.size() > 8) {
      redraw();
      return;
    }
  }
  InvalidateRect(win, &r, FALSE);
}
void discardUI() {
  surface.release();
  fonts.clear();
  d2d::shutdown();
  if (!testing) {
    HEAP_OPTIMIZE_RESOURCES_INFORMATION opt{HEAP_OPTIMIZE_RESOURCES_CURRENT_VERSION, 0};
    HeapSetInformation(nullptr, HeapOptimizeResources, &opt, sizeof(opt));
    SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
  }
}
// Reuse graphics for a burst of gestures, release once when idle.
constexpr UINT_PTR graphicsIdle = 67;
void scheduleGraphicsRelease() {
  if (!testing && win && (!IsWindowVisible(win) || IsIconic(win)))
    SetTimer(win, graphicsIdle, 3000, nullptr);
}
