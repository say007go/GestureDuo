#pragma once
struct DialVisual {
  float x, y, r;
  int slot;
  bool live;
  wstring exe;
  float dx = 0, dy = 0;
};
template <class C> void dial(C &c, const DialVisual &v) {
  auto *rt = c.rt;
  auto *br = c.br;
  float x = v.x, y = v.y, R = v.r, outer = v.live ? .71f : 1.f;
  float bounds[] = {.16f, .42f, .71f, 1.f};
  auto ellipse = [&](float r) {
    return D2D1::Ellipse(D2D1::Point2F(x, y), r * R, r * R);
  };
  auto arcPt = [&](float t, float r) {
    return D2D1::Point2F(x + cosf(t) * r * R, y + sinf(t) * r * R);
  };
  uint32_t ruleCol = v.live ? (dark ? 0x24ffffff : 0x20162438)
                            : (dark ? 0xff465360 : 0xffd6dfe9);
  if (v.live) {
    float sr = outer * R + 12.f;
    float edge = (outer * R) / sr;
    D2D1_GRADIENT_STOP sstops[3] = {
        {edge * .96f, d2d::argb(dark ? 0x42000000 : 0x26000000)},
        {edge + (1.f - edge) * .45f,
         d2d::argb(dark ? 0x16000000 : 0x0c000000)},
        {1.0f, d2d::argb(0x00000000)},
    };
    ID2D1GradientStopCollection *scol = nullptr;
    if (SUCCEEDED(rt->CreateGradientStopCollection(sstops, 3, &scol))) {
      ID2D1RadialGradientBrush *shadow = nullptr;
      if (SUCCEEDED(rt->CreateRadialGradientBrush(
              D2D1::RadialGradientBrushProperties(D2D1::Point2F(x, y + 2.f),
                                                  D2D1::Point2F(0, 0), sr, sr),
              scol, &shadow))) {
        rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y + 2.f), sr, sr),
                        shadow);
        shadow->Release();
      }
      scol->Release();
    }
  }
  br->SetColor(d2d::argb(v.live ? (dark ? 0xbc181d24 : 0xd2f5f8fc)
                                : (dark ? 0xf9292e35 : 0xf9ffffff)));
  rt->FillEllipse(ellipse(outer), br);
  if (v.live) {
    D2D1_GRADIENT_STOP stops[3] = {
        {0.0f, d2d::argb(dark ? 0x1effffff : 0x78ffffff)},
        {0.46f, d2d::argb(dark ? 0x06ffffff : 0x1effffff)},
        {1.0f, d2d::argb(dark ? 0x00ffffff : 0x06ffffff)},
    };
    ID2D1GradientStopCollection *col = nullptr;
    if (SUCCEEDED(rt->CreateGradientStopCollection(stops, 3, &col))) {
      ID2D1LinearGradientBrush *sheen = nullptr;
      if (SUCCEEDED(rt->CreateLinearGradientBrush(
              D2D1::LinearGradientBrushProperties(
                  D2D1::Point2F(x - outer * R * .7f, y - outer * R),
                  D2D1::Point2F(x + outer * R * .7f, y + outer * R)),
              col, &sheen))) {
        rt->FillEllipse(ellipse(outer), sheen);
        sheen->Release();
      }
      col->Release();
    }
  }
  for (int n = 0; n < (v.live ? 16 : 24); n++) {
    int band = n / 8, dir = n % 8;
    float angle = dir * 45.f - 90.f;
    float r0 = bounds[band], r1 = bounds[band + 1];
    bool selected = n == v.slot;
    if (selected || band == 2) {
      d2d::fillSector(rt, br, x, y, r0 * R, r1 * R, angle - 22.5f, 45.f,
                      selected
                          ? (v.live ? (dark ? 0x801a669e : 0x99c4e4ff)
                                    : (dark ? 0xff164e76 : 0xffd3eaff))
                          : (dark ? 0xff232e39 : 0xffedf4ff));
    }
    br->SetColor(d2d::argb(ruleCol));
    rt->DrawLine(arcPt((angle - 22.5f) * pi / 180, r0),
                 arcPt((angle - 22.5f) * pi / 180, r1), br, 1.f);
  }
  for (int k = 1; k <= (v.live ? 2 : 3); k++) {
    if (v.live && k == 2) {
      if (!dark) {
        br->SetColor(d2d::argb(0xc8ffffff));
        rt->DrawEllipse(
            D2D1::Ellipse(D2D1::Point2F(x, y), bounds[k] * R - 1.f,
                          bounds[k] * R - 1.f),
            br, 1.f);
      }
      br->SetColor(d2d::argb(dark ? 0x48ffffff : 0x26162438));
      rt->DrawEllipse(ellipse(bounds[k]), br, 1.1f);
    } else {
      br->SetColor(
          d2d::argb(k == 3 ? (dark ? 0xff899bb0 : 0xff93aac5) : ruleCol));
      rt->DrawEllipse(ellipse(bounds[k]), br, 1.f,
                      k == 3 ? d2d::strokeDash : nullptr);
    }
  }
  if (v.live && hypot(v.dx, v.dy) > R * .16) {
    float length = hypot(v.dx, v.dy);
    float dx = v.dx / length, dy = v.dy / length;
    float from = .16f * R, to = min(outer * R, length);
    if (to > from) {
      br->SetColor(d2d::argb(0xc8000000u | uint32_t(blue)));
      rt->DrawLine(D2D1::Point2F(x + dx * from, y + dy * from),
                   D2D1::Point2F(x + dx * to, y + dy * to), br, 2.f,
                   d2d::strokeRound);
      br->SetColor(d2d::argb(0x40000000u | uint32_t(blue)));
      rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + dx * to, y + dy * to),
                                    5.5f, 5.5f),
                      br);
      br->SetColor(d2d::rgb(blue));
      rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x + dx * to, y + dy * to),
                                    2.8f, 2.8f),
                      br);
    }
  }
  for (int n = 0; n < (v.live ? 16 : 24); n++) {
    int band = n / 8, dir = n % 8;
    float angle = dir * 45.f - 90.f;
    float r0 = bounds[band], r1 = bounds[band + 1];
    int i = slotIndex(slots[n]);
    bool selected = n == v.slot;
    bool disabled =
        i >= 0 && (!rows[i].enabled || (v.live && !rows[i].scope.empty() &&
                                        !includes(rows[i].scope, v.exe)));
    auto pos = arcPt(angle * pi / 180, (r0 + r1) * .5f);
    if (i < 0) {
      if (!v.live)
        c.icon(0xe710, pos.x, pos.y, selected ? blue : 0x8f9fb1);
      continue;
    }
    auto &a = rows[i];
    int color = disabled ? 0x8895a4 : selected ? blue : ink;
    float size = v.live ? clamp(R * .058f, 12.f, 17.5f)
                        : clamp(R * .076f, 14.f, 21.f);
    float dyIcon = R < 192 ? 0.f : (v.live ? 7.5f : 9.f);
    float dyText = v.live ? 9.5f : 10.f;
    c.glyph(glyphFor(a), pos.x, pos.y - dyIcon, size, color);
    if (R >= 192) {
      wstring name = nameFor(a);
      if (name == L"最大化或还原")
        name = L"最大化";
      if (name == L"切换顶置")
        name = L"置顶";
      if (name == L"打开剪贴板")
        name = L"剪贴板";
      if (name == L"打开微信")
        name = L"微信";
      if (band == 0 && R < 290 && name == L"上一标签页")
        name = L"上一页";
      if (band == 0 && R < 290 && name == L"下一标签页")
        name = L"下一页";
      float width = (band == 0 ? .236f : (dir % 2 ? .355f : .29f)) * R;
      if (band > 0 && dir % 2 && name.size() >= 5)
        pos.x += (dir < 4 ? 1 : -1) * R * .022f;
      float fontSize =
          v.live ? clamp(width / max(1.f, float(name.size()) + 0.8f), 10.5f,
                         11.5f)
                 : clamp(width / max(1.f, float(name.size()) + 0.6f), 11.5f,
                         13.f);
      c.text(name, pos.x - width / 2, pos.y + dyText, width, fontSize, color,
             false, true);
    }
  }
  if (v.slot >= 0) {
    if (v.live)
      d2d::drawArc(rt, br, x, y, min(outer, bounds[v.slot / 8 + 1]) * R,
                   float(v.slot % 8 * 45) - 112.5f, 45.f, 6.f,
                   0x40000000u | uint32_t(blue));
    d2d::drawArc(rt, br, x, y, min(outer, bounds[v.slot / 8 + 1]) * R,
                 float(v.slot % 8 * 45) - 112.5f, 45.f, v.live ? 3.f : 2.f,
                 0xff000000u | uint32_t(blue));
  }
  br->SetColor(d2d::argb(v.live ? (dark ? 0xdc171c22 : 0xebffffff)
                                : (dark ? 0xff20252c : 0xffffffff)));
  rt->FillEllipse(ellipse(.16f), br);
  br->SetColor(d2d::argb(v.live
                             ? (v.slot >= 0 ? (0x70000000u | uint32_t(blue))
                                            : (dark ? 0x40ffffff : 0x35162438))
                             : ruleCol));
  rt->DrawEllipse(ellipse(.16f), br, 1.1f);
  int idx = v.slot < 0 ? -1 : slotIndex(slots[v.slot]);
  wstring center = v.slot == -2 ? L"移入圆心" : v.live ? L"取消" : L"选择位置";
  if (v.slot >= 0)
    center = idx < 0 ? L"未绑定" : nameFor(rows[idx]);
  if (idx >= 0) {
    auto &a = rows[idx];
    if (!a.enabled)
      center = L"已停用";
    else if (v.live && !a.scope.empty() && !includes(a.scope, v.exe))
      center = L"不适用";
    c.glyph(glyphFor(a), x, y - (R < 192 ? 0.f : (v.live ? 8.5f : 10.f)),
            v.live ? clamp(.064f * R, 14.f, 19.5f)
                   : clamp(.078f * R, 15.f, 23.f),
            blue);
  }
  float w = R * .305f;
  if (R < 192 && idx >= 0) {
    c.text(nameFor(rows[idx]), x - 134, y + R + 11, 268, 12, blue, false, true);
    return;
  }
  float centerSize =
      v.live ? clamp(w / (center.size() + .8f), 10.5f, 12.f)
             : clamp(w / (center.size() + .6f), 11.5f, 14.f);
  c.text(center, x - w / 2, y + (idx >= 0 ? (v.live ? 10.5f : 12.f) : 0.f), w,
         centerSize, blue, false, true);
}
template <class C> void wheelView(C &c) {
  WheelRect l;
  if (c.clipLeft < l.x)
    dial(c, {float(l.cx),
             float(l.cy),
             float(l.radius),
             hoverSlot >= 0 ? hoverSlot : wheelSlot,
             false,
             {}});
  c.text(l.radius < 192 ? L"" : L"最外圈仅在设置时显示，拖出轮盘即可选中", 10,
         H - 80, l.x - 20, 13, muted, false, true);
  int x = l.x, w = l.side;
  c.box(x, l.top, w, H - l.top - 56, 0xffffff, 8, 0xd6dde6);
  c.text(L"已有动作", x + 18, l.top + 25, 96, 18, ink, true);
  c.text(to_wstring(rows.size()), x + 111, l.top + 26, 60, 14, muted);
  c.box(x + 16, l.top + 48, w - 32, 36, 0xffffff, 5,
        GetFocus() == searchBox ? blue : 0xd6dde6);
  c.icon(0xe721, x + 36, l.top + 66, muted);
  for (int j = 0; j < l.n && j + offset < int(visible.size()); j++) {
    int i = visible[j + offset], y = l.list + j * 43 + 21;
    if (!c.intersects(y - 22, 44))
      continue;
    auto &d = rows[i];
    bool sel = slots[wheelSlot] == d.id;
    if (sel || i == hover)
      c.box(x + 8, y - 20, w - 16, 40, sel ? 0xe3efff : 0xf4f8fd, 4);
    if (sel)
      c.box(x + 8, y - 11, 3, 22, blue, 1.5);
    c.glyph(glyphFor(d), x + 30, y, 19, sel ? blue : muted);
    c.text(nameFor(d), x + 50, y, w - 184, 14,
           sel          ? blue
           : !d.enabled ? muted
                        : ink);
    if (sel)
      c.icon(0xe73e, x + w - 148, y, blue);
    auto label = operation(d);
    int keyWidth = 18;
    for (auto ch : label)
      keyWidth += ch > 255 ? 13 : 7;
    keyWidth = min(117, keyWidth);
    c.box(x + w - 18 - keyWidth, y - 12, keyWidth, 24, 0xf5f6f9, 4, 0xc8d0db);
    c.text(label, x + w - 18 - keyWidth, y, keyWidth, 12, muted, false, true);
  }
  if (visible.empty())
    c.text(L"没有找到匹配的动作", x, l.list + 24, w, 14, muted, false, true);
  if (int(visible.size()) > l.n) {
    float step = l.n * 43.f / visible.size();
    c.box(x + w - 6, l.list + offset * step, 3, max(8.f, l.n * step), 0x9aabba,
          1);
  }
  c.box(x + 1, H - 119, w - 2, 1, 0xe1e6ec, 0);
  c.button(L"清除绑定", x + 16, H - 105, 106);
  c.text(savedOK ? L"✓ 已自动保存" : L"保存失败", x + w - 148, H - 87, 139, 13,
         muted, false, true);
  if (dragging && dragFrom >= 0) {
    int i = dragFrom < 24 ? slotIndex(slots[dragFrom]) : dragFrom - 24;
    if (i >= 0 && i < int(rows.size())) {
      c.box(dragPt.x - 62, dragPt.y - 17, 124, 34, 0xe3efff, 6, blue);
      c.text(nameFor(rows[i]), dragPt.x - 62, dragPt.y, 124, 14, blue, false,
             true);
    }
  }
}
template <class C> void catalogView(C &c) {
  CatalogRect r;
  int x = r.x, y = r.y, w = r.w, split = x + 198;
  bool pickingOp = libraryTarget >= 0 && libraryTarget < int(rows.size());
  c.box(x, y, w, r.h, 0xffffff, 10, 0xd6dde6);
  c.text(pickingOp ? L"选择执行操作 · " + nameFor(rows[libraryTarget])
                   : L"新建动作",
         x + 24, y + 30, w - 80, 20, ink, true);
  c.icon(0xe711, x + w - 30, y + 30);
  c.box(x + 24, y + 57, w - 48, 36, 0xffffff, 5,
        GetFocus() == editBox ? blue : 0xd6dde6);
  c.icon(0xe721, x + 45, y + 75, muted);
  c.box(x + 1, r.top - 6, 197, r.footer - r.top + 6, 0xf9fafc, 0);
  c.box(split, r.top - 6, 1, r.footer - r.top + 6, 0xd6dde6, 0);
  int catStep = min(48, (r.footer - r.top) / 7);
  for (int i = 0; i < 7; i++) {
    int cy = r.top + catStep * i + catStep / 2;
    bool on = category == i && content(editBox).empty();
    if (on) {
      c.box(x + 8, cy - catStep / 2 + 2, 182, catStep - 4, 0xe3efff, 5);
      c.box(x + 8, cy - 10, 3, 20, blue, 1);
    }
    c.glyph(categoryIcons[i], x + 32, cy, 19, on ? blue : muted);
    c.text(categories[i], x + 55, cy, 138, 14, on ? blue : ink, false);
  }
  for (int k = 0; k < r.count && k + libOffset < int(optionsShown.size());
       k++) {
    int index = optionsShown[k + libOffset];
    auto &a = library[index];
    int cy = r.top + k * r.step + r.step / 2;
    bool on = libChoice == index;
    int existing = matchPreset(a);
    if (on)
      c.box(split + 8, cy - r.step / 2 + 1, w - 216, r.step - 2, 0xe3efff, 4);
    c.glyph(a.glyph, split + 30, cy, 19, on ? blue : muted);
    c.text(a.name, split + 52, cy, w - 504, 14, on ? blue : ink);
    if (!pickingOp && existing >= 0)
      c.text(L"已添加", x + w - 234, cy, 64, 13, muted);
    auto value = operation(presetAction(a));
    int kw = 18;
    for (auto ch : value)
      kw += ch > 255 ? 14 : 8;
    kw = min(162, kw);
    c.box(x + w - kw - 26, cy - 12, kw, 24, 0xf5f6f9, 5, 0xc8d0db);
    c.text(value, x + w - kw - 26, cy, kw, 13, muted, false, true);
  }
  if (int(optionsShown.size()) > r.count) {
    float step = r.count * r.step / float(optionsShown.size());
    c.box(x + w - 7, r.top + libOffset * step, 3, max(8.f, r.count * step),
          0x9aabba, 1);
  }
  if (optionsShown.empty())
    c.text(L"没有匹配的预设，可新建自定义动作", split + 20, r.top + 35, w - 238,
           14, muted, false, true);
  c.box(x + 1, r.footer, w - 2, 1, 0xd6dde6, 0);
  c.text(pickingOp ? L"＋ 自定义快捷键" : L"＋ 自定义动作", x + 24,
         r.footer + 32, 156, 15, blue);
  c.button(L"取消", x + w - 240, r.footer + 14, 100);
  c.button(pickingOp ? L"应用"
           : (libChoice >= 0 && matchPreset(library[libChoice]) >= 0
                  ? L"定位动作"
                  : L"添加"),
           x + w - 124, r.footer + 14, 100, true);
}
template <class C> void iconView(C &c) {
  IconRect a;
  int x = a.x, y = a.y;
  c.box(x + 1, y + 3, a.width, a.height, 0xdce3eb, 9);
  c.box(x, y, a.width, a.height, 0xffffff, 9, 0xd6dde6);
  c.text(L"选择图标", x + 16, y + 24, 90, 16, ink, true);
  c.text(nameFor(rows[selected]), x + 105, y + 24, a.width - 156, 14, muted);
  c.icon(0xe711, x + a.width - 22, y + 24);
  for (int i = 0; i < 64; ++i) {
    int tx = x + 16 + i % 8 * a.step, ty = y + 48 + i / 8 * a.step;
    bool on = glyphFor(rows[selected]) == i;
    if (on || iconHot == i)
      c.box(tx + 1, ty + 1, a.step - 2, a.step - 2, 0xe3efff, 5,
            on ? blue : 0xd6dde6);
    c.glyph(i, tx + a.step / 2, ty + a.step / 2, 20, on ? blue : ink);
  }
  c.box(x + 1, y + a.height - 43, a.width - 2, 1, 0xe1e6ec, 0);
  c.text(L"恢复默认图标", x + 16, y + a.height - 22, 180, 14, blue);
}

struct CornerLayout {
  int left = 24, top = 84, height = H - 144, split = W / 2 - 18;
  int w = min(456, int((split - left) * .72)),
      h = min(int(w * 9. / 16), height - 96), x = left + (split - left - w) / 2,
      y = top + (height - h - 26) / 2;
  int start = top + clamp((height - 220) / 2, 49, 136),
      step = clamp((height - 120) / 4, 36, 62);
  int field = split + 116, fw = W - field - 92;
  int foot = H - 116;
  int corner(int a, int b) const {
    for (int i = 0; i < 4; i++) {
      int xx = x + (i % 2 ? w - 128 : 0), yy = y + (i >= 2 ? h - 64 : 0);
      if (a >= xx && a <= xx + 128 && b >= yy && b <= yy + 64)
        return i;
    }
    return -1;
  }
};
