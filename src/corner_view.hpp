#include "corners.hpp"
#pragma once
template <class C> void cornerView(C &c) {
  CornerLayout a;
  c.box(24, a.top, W - 48, a.height, 0xffffff, 8, 0xd6dde6);
  c.box(a.split, a.top + 24, 1, a.height - 48, 0xe1e6ec, 0);
  c.box(a.x - 3, a.y - 3, a.w + 6, a.h + 6, 0xd6dde6, 12);
  c.box(a.x, a.y, a.w, a.h, 0xf9fafc, 9);
  int mid = a.x + a.w / 2;
  c.box(mid - 10, a.y + a.h + 3, 20, 20, 0xd6dde6, 1);
  c.box(mid - 42, a.y + a.h + 20, 84, 4, 0xd6dde6, 2);
  if (a.h > 144) {
    c.glyph(25, mid, a.y + a.h / 2 - 13, 23, blue);
    c.text(L"移到角落，触发快捷键", a.x, a.y + a.h / 2 + 18, a.w, 14, muted,
           false, true);
  }
  c.text(L"设置四角快捷键", a.split + 32, a.top + (a.height < 340 ? 25 : 40),
         300, 20, ink, true);
  if (a.start - a.top >= 98)
    c.text(L"点击角落或右侧选项进行设置", a.split + 32, a.top + 72,
           W - a.split - 64, 14, muted);
  for (int i = 0; i < 4; i++) {
    int cx = a.x + (i % 2 ? a.w - 64 : 64), cy = a.y + (i >= 2 ? a.h - 32 : 32);
    bool empty = cornerEdit[i].empty(), rec = i == captureCorner;
    c.dot(a.x + (i % 2 ? a.w - 12 : 12), a.y + (i >= 2 ? a.h - 12 : 12), 5,
          empty ? muted : blue);
    c.text(empty ? L"＋" : chordText(cornerEdit[i]), cx - 61, cy, 122,
           empty ? 18 : 14, empty ? muted : blue, !empty, true);
    int y = a.start + i * a.step;
    c.text(cornerNames[i], a.split + 32, y + 17, 72, 15);
    c.box(a.field, y, a.fw, 34, rec ? 0xe3efff : 0xf8f9fc, 5,
          rec ? blue : 0xd6dde6);
    c.text(rec     ? (captureWin ? L"按下与 Win 组合的键" : L"请按下快捷键")
           : empty ? wstring(L"未设置")
                   : cornerLabel(cornerEdit[i]),
           a.field + 12, y + 17, a.fw - 48, 14,
           rec     ? blue
           : empty ? muted
                   : ink);
    c.icon(0xe70d, a.field + a.fw - 18, y + 17, muted);
    if (!empty)
      c.icon(0xe711, W - 63, y + 17, muted);
  }
  c.button(L"取消", W - 276, a.foot, 100);
  c.button(L"保存", W - 160, a.foot, 108, true);
  if (a.height >= 380)
    c.text(!cornersConfigured      ? L"示例快捷键保存后生效"
           : cornerEdit != corners ? L"有未保存的更改"
                                   : L"已保存",
           a.split + 32, a.foot + 18, W - 324 - a.split, 13, muted);
}
