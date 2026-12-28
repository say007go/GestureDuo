#pragma once
void goPage(bool wheel) {
  if (wheel == wheelPage)
    return;
  int old = offset;
  wstring query = content(searchBox);
  wheelPage = wheel;
  SetWindowTextW(searchBox, previousQuery.c_str());
  previousQuery = query;
  offset = previousOffset;
  previousOffset = old;
  arrange();
  if (wheelPage && content(searchBox).empty()) {
    auto idx = slotIndex(slots[wheelSlot]);
    if (idx >= 0)
      offset = clamp(idx - WheelRect{}.n / 2, 0,
                     max(0, int(visible.size()) - WheelRect{}.n));
  }
  SetFocus(win);
}
void openLibrary(int target = -1) {
  libraryTarget = target;
  mode = libraryMode;
  category = 0;
  ShowWindow(searchBox, SW_HIDE);
  SetWindowTextW(editBox, L"");
  arrange();
  filterLibrary();
  ShowWindow(editBox, SW_SHOW);
  SetFocus(editBox);
  redraw();
}
void choosePreset() {
  if (libChoice < 0)
    return;
  auto &p = library[libChoice];
  if (libraryTarget >= 0 && libraryTarget < int(rows.size())) {
    auto d = presetAction(p);
    int t = libraryTarget;
    rows[t].keys = d.keys;
    rows[t].target = d.target;
    selected = t;
    libraryTarget = -1;
    closeEditor();
    persist();
    notifyUser(L"已更新执行操作");
    return;
  }
  int i = matchPreset(p);
  if (i < 0) {
    auto d = presetAction(p);
    if (auto err = conflict(d, -1); !err.empty()) {
      if (!testing)
        MessageBoxW(win, err.c_str(), L"无法添加动作", MB_ICONINFORMATION);
      return;
    }
    d.id = newId();
    i = rows.size();
    rows.push_back(d);
  }
  selected = i;
  SetWindowTextW(searchBox, L"");
  offset = max(0, i - countRows() / 2);
  closeEditor();
  persist();
}
void libraryClick(int px, int py, bool dbl = false) {
  CatalogRect r;
  int x = px - r.x, y = py - r.y;
  if (x < 0 || x >= r.w || y < 0 || y >= r.h) {
    if (!dbl)
      closeEditor();
    return;
  }
  if (x > r.w - 56 && y < 52) {
    closeEditor();
    return;
  }
  if (py >= r.footer) {
    if (x < 180) {
      int t = libraryTarget;
      closeEditor();
      if (t >= 0)
        begin(3, t);
      else
        begin(4, -1);
    } else if (x >= r.w - 240 && x < r.w - 138)
      closeEditor();
    else if (x >= r.w - 124)
      choosePreset();
    return;
  }
  if (py < r.top)
    return;
  if (x < 198) {
    auto k = (py - r.top) / min(48, (r.footer - r.top) / 7);
    if (k < 7) {
      category = k;
      SetWindowTextW(editBox, L"");
      filterLibrary();
    }
  } else {
    int i = (py - r.top) / r.step;
    if (i < r.count && i + libOffset < int(optionsShown.size())) {
      libChoice = optionsShown[i + libOffset];
      if (dbl) {
        choosePreset();
        return;
      }
    }
  }
  redraw();
}
void showIcons(int i) {
  selected = i;
  mode = iconMode;
  iconHot = -1;
  ShowWindow(searchBox, SW_HIDE);
  SetFocus(win);
  redraw();
}
void iconClick(int x, int y) {
  IconRect r;
  int k = r.at(x, y);
  if (k >= 0 || (x >= r.x && x < r.x + r.width && y >= r.y + r.height - 43 &&
                 y < r.y + r.height)) {
    rows[selected].glyph = k;
    persist();
  }
  closeEditor();
}
void bindSlot(int n, int id) {
  if (n < 0 || n >= 24)
    return;
  if (id > 0) {
    if (slotIndex(id) < 0)
      return;
    for (auto &r : slots)
      if (r == id)
        r = 0;
  }
  slots[n] = id;
  wheelSlot = n;
  persist();
}
void wheelClick(int x, int y) {
  auto a = WheelRect{};
  int n = diskHit(x, y), i = listHit(x, y);
  if (n >= 0)
    wheelSlot = n;
  else if (i >= 0)
    bindSlot(wheelSlot, rows[i].id);
  else if (x >= a.x + 16 && x <= a.x + 122 && y >= H - 105 && y <= H - 69)
    bindSlot(wheelSlot, 0);
  redraw();
}
bool wheelDrag(UINT m, int x, int y) {
  if (m == WM_CAPTURECHANGED) {
    dragFrom = hoverSlot = -1;
    dragging = false;
    redraw();
    return false;
  }
  if (m == WM_LBUTTONDOWN) {
    int n = diskHit(x, y), i = listHit(x, y);
    if (n >= 0 || i >= 0) {
      dragFrom = n >= 0 ? n : 24 + i;
      dragStart = {x, y};
      dragging = false;
      SetCapture(win);
    }
    return true;
  }
  if (m == WM_MOUSEMOVE) {
    int old = hover, prev = hoverSlot;
    hover = listHit(x, y);
    if (dragFrom >= 0 && hypot(x - dragStart.x, y - dragStart.y) > 5)
      dragging = true;
    hoverSlot = dragging ? diskHit(x, y) : -1;
    dragPt = {x, y};
    if (dragging || prev != hoverSlot)
      redraw();
    else if (old != hover) {
      WheelRect l;
      for (int id : {old, hover})
        if (id >= 0) {
          int j =
              int(find(visible.begin(), visible.end(), id) - visible.begin()) -
              offset;
          if (j >= 0 && j < l.n)
            invalidateArea(l.x + 4, l.list + j * 43, l.side - 8, 43);
        }
    }
    return true;
  }
  if (m == WM_LBUTTONUP && dragFrom >= 0) {
    int from = dragFrom;
    bool moved = dragging;
    int to = diskHit(x, y);
    dragFrom = hoverSlot = -1;
    dragging = false;
    ReleaseCapture();
    if (!moved)
      wheelClick(x, y);
    else if (to >= 0) {
      if (from < 24) {
        swap(slots[to], slots[from]);
        wheelSlot = to;
        persist();
      } else if (from - 24 < int(rows.size()))
        bindSlot(to, rows[from - 24].id);
    }
    redraw();
    return true;
  }
  return false;
}
bool extraKeys(int k) {
  if (k == VK_ESCAPE) {
    closeEditor();
    return true;
  }
  if (mode == libraryMode) {
    if (k == VK_RETURN) {
      choosePreset();
      return true;
    }
    if ((k == VK_UP || k == VK_DOWN) && !optionsShown.empty()) {
      int i =
          clamp(int(find(optionsShown.begin(), optionsShown.end(), libChoice) -
                    optionsShown.begin()) +
                    (k == VK_UP ? -1 : 1),
                0, int(optionsShown.size()) - 1);
      libChoice = optionsShown[i];
      libOffset = clamp(libOffset, max(0, i - CatalogRect{}.count + 1), i);
      redraw();
      return true;
    }
    return false;
  }
  int id = iconHot >= 0 ? iconHot : glyphFor(rows[selected]);
  if (k == VK_RETURN || k == VK_SPACE) {
    rows[selected].glyph = id;
    closeEditor();
    persist();
    return true;
  }
  if (k == VK_UP || k == VK_DOWN || k == VK_LEFT || k == VK_RIGHT) {
    iconHot = (id +
               (k == VK_UP     ? -8
                : k == VK_DOWN ? 8
                : k == VK_LEFT ? -1
                               : 1) +
               64) %
              64;
    redraw();
  }
  return true;
}
