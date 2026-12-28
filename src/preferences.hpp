#pragma once
// Layout and hit tests share the same logical coordinates.
namespace prefs {
enum Item {
  Close,
  Pause,
  Execute,
  Free,
  Radial,
  Auto,
  Light,
  Dark,
  Trace,
  Feedback,
  Startup,
  Exclude,
  Windows,
  Export,
  Import,
  GitHub,
  Author,
  Quit,
  Count
};
bool open = false;
int hover = -1, focus = -1, savedSelection = -1;
bool returnSearch = false;
struct Rect {
  int x, y, w, h;
  bool contains(int px, int py) const {
    return px >= x && px < x + w && py >= y && py < y + h;
  }
};
struct Layout {
  int width = 420, left = W - width, x = left + 22, inner = width - 44;

  int header = H < 480 ? 34 : H < 540 ? 40 : 50;
  int section = H < 480 ? 16 : H < 540 ? 22 : 28;
  int quitH = H < 480 ? 26 : 34;
  int gap = H < 480 ? 4 : 10;
  int row = clamp((H - header - 3 * section - quitH - gap * 2 - 4) / 11, 20, 45);
  int first = header + section, second = first + 3 * row + section,
      third = second + 3 * row + section;
  int about = third + 4 * row + gap;
  int bottom = min(H - quitH - 2, max(about + row + gap, H - quitH - 8));
  Rect area(int item) const {
    switch (item) {
    case Close:
      return {W - 57, max(2, header / 2 - 16), 34, min(34, header - 2)};
    case Pause:
    case Execute:
      return {x, first + (item - Pause) * row, inner, row};
    case Free:
    case Radial:
      return {W - 260 + (item - Free) * 111,
              first + 2 * row + row / 2 - min(15, max(9, row / 2 - 1)), 111,
              min(row - 2, 30)};
    case Auto:
    case Light:
    case Dark:
      return {W - 260 + (item - Auto) * 74,
              second + row / 2 - min(15, max(9, row / 2 - 1)), 74,
              min(30, row - 2)};
    case Trace:
    case Feedback:
      return {x, second + (item - Trace + 1) * row, inner, row};
    case Startup:
    case Exclude:
    case Windows:
      return {x, third + (item - Startup) * row, inner, row};
    case Export:
    case Import:
      return {W - 260 + (item - Export) * 115,
              third + 3 * row + row / 2 - min(15, max(9, row / 2 - 1)), 107,
              min(row - 2, 30)};
    case Author:
      return {x, about, inner - 44, row};
    case GitHub:
      return {x + inner - 44, about, 44, row};
    case Quit:
      return {x, bottom, 170, quitH};
    default:
      return {};
    }
  }
  int hit(int px, int py) const {
    for (int i = 0; i < Count; ++i)
      if (area(i).contains(px, py))
        return i;
    return -1;
  }
};
void show() {
  if (open || mode)
    return;
  login::current = login::inspect();
  savedSelection = selected;
  returnSearch = GetFocus() == searchBox;
  open = true;
  focus = hover = -1;
  ::hover = hotCell = -1;
  ShowWindow(searchBox, SW_HIDE);
  SetFocus(win);
  drawerSlideStart();
  redraw();
}
void hide() {
  open = false;
  hover = focus = -1;
  selected = savedSelection;
  ShowWindow(searchBox, cornerPage ? SW_HIDE : SW_SHOW);
  SetFocus(returnSearch ? searchBox : win);
  redraw();
}
template <class Painter> void paint(Painter &p) {
  Layout l;
  float prog = p.snapshot ? 1.f : drawerProgress();
  float slide = (1.f - prog) * 36.f;
  int x = int(l.x + slide), w = l.inner;
  uint32_t dimA = uint32_t((dark ? 104 : 58) * prog) << 24;
  p.fillRect(0, 0, float(l.left + slide), float(H), dimA | 0x0c1320);
  for (int j = 1; j <= 18; j++) {
    float t = 1.f - float(j) / 19.f;
    uint32_t a = uint32_t((dark ? 48.f : 26.f) * prog * t * t) << 24;
    p.fillRect(l.left + slide - j, 0, 1, float(H), a | 0x000000);
  }
  p.box(l.left + slide, 0, l.width + 1, H + 1, dark ? 0x202020 : 0xf3f3f3, 0);
  p.text(L"设置", x, l.header / 2, 115, 23, ink, true);
  auto highlight = [&](int item) {
    auto r = l.area(item);
    if (item == hover || item == focus)
      p.box(r.x + slide + 2, r.y + 2, r.w - 4, r.h - 4,
            dark ? 0x353535 : 0xf4f6f9, 6, item == focus ? blue : -1);
  };
  highlight(Close);
  p.icon(0xe711, W - 40 + slide, l.header / 2);
  auto section = [&](wstring name, int y, int n) {
    p.text(name, x + 2, y - l.section / 2, w, 14, muted, true);
    p.box(x, y, w, n * l.row, 0xffffff, 8, 0xd6dde6);
    for (int k = 1; k < n; k++)
      p.box(x + 1, y + k * l.row, w - 2, 1, 0xe1e6ec, 0);
  };
  section(L"手势识别", l.first, 3);
  section(L"外观与提示", l.second, 3);
  section(L"应用与系统", l.third, 4);
  auto sw = [&](int item, wstring name, bool state, wstring hint) {
    highlight(item);
    int cy = l.area(item).y + l.row / 2;
    bool detail = l.row >= 51 && !hint.empty();
    p.text(name, x + 16, cy - (detail ? 10 : 0), w - 94, 15);
    if (detail)
      p.text(hint, x + 16, cy + 11, w - 92, 12, muted);
    p.toggle(x + w - 57, cy, state);
  };
  sw(Pause, L"启用手势识别", !paused,
     paused ? L"已暂停，重新启动后恢复" : L"关闭后临时暂停鼠标和触控板手势");
  sw(Execute, L"识别后执行动作", !preview,
     preview ? L"当前仅预览识别结果" : L"手势匹配后直接执行对应操作");
  auto m = l.area(Free);
  p.text(L"鼠标模式", x + 16, l.first + l.row * 2 + l.row / 2, 105, 15);
  p.box(m.x + slide, m.y, 222, m.h, 0xf5f6f9, 6, 0xd6dde6);
  for (int n = 0; n < 2; n++) {
    auto r = l.area(Free + n);
    if (n == radial)
      p.box(r.x + slide + 1, r.y + 1, 109, r.h - 2, 0xe3efff, 5, blue);
    else
      highlight(Free + n);
    p.text(n ? L"手势轮盘" : L"自由手势", r.x + slide, r.y + r.h / 2, 111, 13.5f,
           n == radial ? blue : muted, false, true);
  }
  p.text(L"外观主题", x + 16, l.second + l.row / 2, 100, 15);
  auto themes = l.area(Auto);
  p.box(themes.x + slide, themes.y, 222, themes.h, 0xf5f6f9, 6, 0xd6dde6);
  for (int i = 0; i < 3; i++) {
    auto r = l.area(Auto + i);
    if (i == theme)
      p.box(r.x + slide + 1, r.y + 1, 72, r.h - 2, 0xe3efff, 5, blue);
    else
      highlight(Auto + i);
    p.text(i == 0   ? L"跟随系统"
           : i == 1 ? L"浅色"
                    : L"深色",
           r.x + slide, r.y + r.h / 2, 74, 13, i == theme ? blue : muted, false,
           true);
  }
  sw(Trace, L"显示鼠标手势轨迹", traceOn, L"");
  sw(Feedback, L"显示识别结果", feedback, L"");
  sw(Startup, l.row >= 51 ? L"开机自启动" : L"开机后在后台启动",
     login::current == login::On,
     login::current == login::OtherCopy ? L"已设置其他版本，点击切换到当前版本"
     : login::current == login::Unavailable
         ? L"无法读取启动项"
         : L"登录 Windows 后在托盘运行，不打开主界面");
  highlight(Exclude);
  highlight(Windows);
  int ey = l.area(Exclude).y + l.row / 2;
  p.text(L"不启用手势的应用", x + 16, ey, 207, 15);
  auto count = exclude.empty()
                   ? 0
                   : 1 + std::count(exclude.begin(), exclude.end(), L';');
  p.text(count ? to_wstring(count) + L" 个应用" : L"未设置", x + w - 140, ey,
         100, 13, muted, false, false, L"Microsoft YaHei UI", 0, 2);
  p.icon(0xe76c, x + w - 26, ey, muted);
  p.text(L"Windows 触摸板设置", x + 16, ey + l.row, 275, 15);
  p.icon(0xe8a7, x + w - 26, ey + l.row, muted);
  int by = l.third + 3 * l.row + l.row / 2;
  p.text(L"配置备份", x + 16, by, 105, 15);
  for (int i = 0; i < 2; i++) {
    int item = Export + i;
    auto r = l.area(item);
    bool hot = item == hover || item == focus;
    p.box(r.x + slide, r.y, r.w, r.h,
          hot ? (dark ? 0x3e3e3e : 0xf4f6fa) : (dark ? 0x333333 : 0xf8f9fc), 5,
          item == focus ? blue : (dark ? 0x4b4b4b : 0xd0d7e0));
    p.text(i == 0 ? L"导出" : L"导入", r.x + slide, r.y + r.h / 2, r.w, 13.5f,
           ink, false, true);
  }
  p.box(x, l.about, w, l.row, 0xffffff, 8, 0xd6dde6);
  highlight(Author);
  highlight(GitHub);
  int ay = l.about + l.row / 2;
  p.text(L"开发者：圣婴  |  微信：say007go", x + 16, ay, w - 66, 13, muted);
  p.box(x + w - 44, l.about + 8, 1, max(10, l.row - 16), 0xe1e6ec, 0);
  p.github(float(x + w - 22), float(ay), 18.f,
           (hover == GitHub || focus == GitHub) ? blue : ink);
  highlight(Quit);
  p.icon(0xe7e8, x + 17, l.bottom + l.quitH / 2, muted);
  p.text(L"退出 GestureDuo", x + 37, l.bottom + l.quitH / 2, 138, 14, muted,
         false);
}
void act(int item);
} // namespace prefs
