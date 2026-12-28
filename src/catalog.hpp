#pragma once
constexpr int libraryMode = 7, iconMode = 8;
const wchar_t *categories[] = {L"窗口管理", L"常用编辑", L"浏览与标签页",
                               L"文件管理", L"Windows",  L"屏幕与截图",
                               L"媒体控制"};
const int categoryIcons[] = {17, 57, 22, 13, 28, 14, 32};
struct Preset {
  int cat;
  const wchar_t *name;
  int glyph;
  Keys keys;
  const wchar_t *target = L"";
};
const vector<Preset> library = {{0, L"最大化窗口", 18, {}, L"@maximize"},
                                {0, L"最小化窗口", 19, {}, L"@min"},
                                {0, L"还原窗口", 17, {}, L"@restore"},
                                {0, L"最大化或还原", 16, {}, L"@max"},
                                {0, L"关闭窗口", 20, {18, 115}},
                                {0, L"切换置顶", 15, {}, L"@top"},
                                {0, L"切换窗口", 17, {18, 9}},
                                {0, L"任务视图", 30, {91, 9}},
                                {0, L"左侧贴靠", 8, {91, 37}},
                                {0, L"右侧贴靠", 9, {91, 39}},
                                {0, L"最小化其他窗口", 19, {91, 36}},
                                {1, L"复制", 0, {17, 67}},
                                {1, L"粘贴", 1, {17, 86}},
                                {1, L"剪切", 2, {17, 88}},
                                {1, L"全选", 3, {17, 65}},
                                {1, L"撤销", 5, {17, 90}},
                                {1, L"重做", 6, {17, 89}},
                                {1, L"删除", 56, {46}},
                                {1, L"查找", 7, {17, 70}},
                                {1, L"保存", 4, {17, 83}},
                                {1, L"打印", 62, {17, 80}},
                                {1, L"打开剪贴板历史", 31, {91, 86}},
                                {1, L"回车", 24, {13}},
                                {1, L"取消", 20, {27}},
                                {2, L"后退", 8, {18, 37}},
                                {2, L"前进", 9, {18, 39}},
                                {2, L"刷新", 23, {116}},
                                {2, L"打开主页", 12, {18, 36}},
                                {2, L"新建标签页", 21, {17, 84}},
                                {2, L"关闭标签页", 20, {17, 87}},
                                {2, L"恢复关闭的标签页", 5, {17, 16, 84}},
                                {2, L"上一标签页", 8, {17, 16, 9}},
                                {2, L"下一标签页", 9, {17, 9}},
                                {2, L"新建窗口", 16, {17, 78}},
                                {2, L"定位地址栏", 47, {17, 76}},
                                {2, L"页面顶部", 10, {17, 36}},
                                {2, L"页面底部", 11, {17, 35}},
                                {2, L"放大", 60, {17, 187}},
                                {2, L"缩小", 61, {17, 189}},
                                {2, L"恢复默认缩放", 23, {17, 48}},
                                {3, L"打开文件资源管理器", 13, {91, 69}},
                                {3, L"新建文件夹", 13, {17, 16, 78}},
                                {3, L"重命名", 57, {113}},
                                {3, L"返回上一级", 10, {18, 38}},
                                {3, L"查看属性", 55, {18, 13}},
                                {3, L"显示预览窗格", 16, {18, 80}},
                                {4, L"开始菜单", 28, {91}},
                                {4, L"显示桌面", 14, {91, 68}},
                                {4, L"锁定电脑", 29, {}, L"@lock"},
                                {4, L"打开设置", 27, {91, 73}},
                                {4, L"运行", 63, {91, 82}},
                                {4, L"任务管理器", 17, {17, 16, 27}},
                                {4, L"Windows 搜索", 7, {91, 83}},
                                {4, L"快速设置", 27, {91, 65}},
                                {4, L"通知中心", 53, {91, 78}},
                                {4, L"切换输入法", 24, {91, 32}},
                                {4, L"表情面板", 49, {91, 190}},
                                {5, L"区域截图", 3, {91, 16, 83}},
                                {5, L"全屏截图并保存", 40, {91, 44}},
                                {5, L"当前窗口截图", 16, {18, 44}},
                                {5, L"切换投影模式", 14, {91, 80}},
                                {5, L"移到左侧显示器", 8, {91, 16, 37}},
                                {5, L"移到右侧显示器", 9, {91, 16, 39}},
                                {6, L"播放或暂停", 32, {179}},
                                {6, L"上一曲", 35, {177}},
                                {6, L"下一曲", 36, {176}},
                                {6, L"增大音量", 37, {175}},
                                {6, L"减小音量", 39, {174}},
                                {6, L"静音或取消静音", 38, {173}}};
int matchPreset(const Preset &p) {
  for (int i = 0; i < int(rows.size()); ++i)
    if (rows[i].target == p.target && rows[i].keys == p.keys)
      return i;
  return -1;
}
int glyphFor(const Action &a) {
  if (a.glyph >= 0 && a.glyph < 64)
    return a.glyph;
  for (auto &p : library)
    if (a.keys == p.keys && a.target == p.target)
      return p.glyph;
  if (a.name == L"打开微信")
    return 54;
  if (a.target == L"@browser")
    return 46;
  return a.target.empty() ? 24 : 63;
}
Action presetAction(const Preset &p) {
  Action a;
  a.name = p.name;
  a.target = p.target;
  a.keys = p.keys;
  if (p.cat == 3 && p.keys != Keys{91, 69})
    a.scope = L"explorer.exe";
  return a;
}
int category = 0, libOffset = 0, libChoice = -1, iconHot = -1;
vector<int> optionsShown;
bool wheelPage = false, savedOK = true, hoverIcon = false;
wstring previousQuery;
int previousOffset = 0;
int wheelSlot = 19;
int hoverSlot = -1, dragFrom = -1;
bool dragging = false;
POINT dragStart{}, dragPt{};
int slotIndex(int id) {
  if (id <= 0)
    return -1;
  for (int i = 0; i < int(rows.size()); i++)
    if (rows[i].id == id)
      return i;
  return -1;
}
struct CatalogRect {
  int w = min(W - 64, 760), h = min(H - 32, 568), x = (W - w) / 2,
      y = (H - h) / 2;
  int top = y + 112, step = clamp((h - 184) / 9, 28, 44),
      count = max(1, (h - 184) / step);
  int footer = y + h - 64;
};
struct IconRect {
  int step = min(42, (H - 112) / 8), width = step * 8 + 32,
      height = step * 8 + 96;
  int x = col(0) + 36,
      y = clamp(126 + rowHeight() / 2 +
                    int(find(visible.begin(), visible.end(), selected) -
                        visible.begin() - offset) *
                        rowHeight() -
                    height / 2,
                8, max(8, H - height - 8));
  int at(int a, int b) const {
    a -= x + 16;
    b -= y + 48;
    return a >= 0 && b >= 0 && a < step * 8 && b < step * 8
               ? b / step * 8 + a / step
               : -1;
  }
};
struct WheelRect {
  int side = clamp(int(W * .36), 304, 412), x = W - side - 24, top = 82;
  int cx = x / 2, cy = (H - 10) / 2;
  int radius = min((x - 52) / 2, (H - 184) / 2);
  int list = top + 100, n = max(1, (H - list - 123) / 43);
};
constexpr double pi = 3.141592653589793;
int polar(double dx, double dy, double radius, bool runtime) {
  double r = hypot(dx, dy) / radius;
  if (r < .16 || (!runtime && r > 1))
    return -1;
  int ring = r < .42 ? 0 : r < .71 ? 1 : 2;
  int direction = (int(floor(atan2(dx, -dy) * 4 / pi + .5)) + 8) % 8;
  return ring * 8 + direction;
}
int diskHit(int x, int y) {
  WheelRect a;
  return polar(x - a.cx, y - a.cy, a.radius, false);
}
int listHit(int x, int y) {
  WheelRect a;
  if (x < a.x || x >= a.x + a.side || y < a.list || y >= a.list + a.n * 43)
    return -1;
  int j = (y - a.list) / 43 + offset;
  return j < int(visible.size()) ? visible[j] : -1;
}
void filterLibrary() {
  auto q = normalized(content(editBox));
  optionsShown.clear();
  libOffset = 0;
  for (int i = 0; i < int(library.size()); i++) {
    auto &p = library[i];
    auto a = presetAction(p);
    if (q.empty() ? p.cat == category
                  : StrStrIW(normalized(a.name + L" " + operation(a) + L" " +
                                        categories[p.cat])
                                 .c_str(),
                             q.c_str()) != nullptr)
      optionsShown.push_back(i);
  }
  libChoice = optionsShown.empty() ? -1 : optionsShown.front();
  for (int i : optionsShown)
    if (matchPreset(library[i]) < 0) {
      libChoice = i;
      break;
    }
  if (!optionsShown.empty() &&
      find(optionsShown.begin(),
           optionsShown.begin() +
               min(int(optionsShown.size()), CatalogRect{}.count),
           libChoice) == optionsShown.begin() +
                             min(int(optionsShown.size()), CatalogRect{}.count))
    libChoice = optionsShown.front();
}
#include "icons.inc"
void symbol(Graphics &g, int glyph, float x, float y, float size, int color) {
  auto p = outlines[clamp(glyph, 0, 63)];
  SolidBrush fill(Color(0xff000000 | color));
  float u = size / (24 * 256);
  auto next = [&]() {
    PointF a{x - size / 2 + p[0] * u, y - size / 2 + p[1] * u};
    p += 2;
    return a;
  };
  while (*p) {
    GraphicsPath path(*p++ == -1 ? FillModeAlternate : FillModeWinding);
    PointF last{};
    while (*p > 0) {
      int c = *p++;
      if (c == 1) {
        path.StartFigure();
        last = next();
      }
      if (c == 2) {
        auto a = next();
        path.AddLine(last, a);
        last = a;
      }
      if (c == 3) {
        auto a = next(), b = next(), d = next();
        path.AddBezier(last, a, b, d);
        last = d;
      }
      if (c == 4)
        path.CloseFigure();
    }
    g.FillPath(&fill, &path);
  }
}
