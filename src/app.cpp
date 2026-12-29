#include "core.hpp"
#include "login.hpp"
#include "shellview.hpp"
#include <commctrl.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <gdiplus.h>
#include <shlwapi.h>
using namespace Gdiplus;
HWND win, searchBox, editBox;
HHOOK hook;
NOTIFYICONDATAW tray{};
float scale = 1;
int selected = 0, offset = 0, hover = -1, mode = 0, field = 0;
bool smoke = false;
bool paused = false, testing = false, editing = false, dirty = false;
wstring message;
Action draft;
vector<int> visible;
namespace rowDrag {
constexpr UINT_PTR scrollTimer = 44;
int from = -1, target = -1;
bool active = false;
POINT start{}, pt{};
} // namespace rowDrag
int W = 900, H = 660;
int countRows() { return max(1, (H - 182) / 50); }
int rowHeight() { return (H - 182) / countRows(); }
int ybottom() { return 126 + rowHeight() * countRows(); }
int col(int n) {
  return int(W * array<double, 6>{.046, .268, .412, .538, .942, .733}[n]);
}
wstring content(HWND e) {
  wchar_t b[2049]{};
  GetWindowTextW(e, b, 2049);
  return b;
}
#include "d2d.hpp"
#include "buffer.hpp"
wstring normalized(wstring);
#include "catalog.hpp"
#include "experience.hpp"
int libraryTarget = -1;
#include "views.hpp"
void refresh() {
  visible.clear();
  auto q = normalized(content(searchBox));
  hover = hotCell = -1;
  for (int i = 0; i < int(rows.size()); i++) {
    auto &d = rows[i];
    if (q.empty() ||
        StrStrIW(normalized(d.name + L"|" + nameFor(d) + L"|" + operation(d) +
                            L"|" + scopeText(d) + L"|" + d.scope)
                     .c_str(),
                 q.c_str()))
      visible.push_back(i);
  }
  offset = clamp(
      offset, 0,
      max(0, int(visible.size()) - (wheelPage ? WheelRect{}.n : countRows())));
  redraw();
}
void persist() {
  savedOK = testing || save();
  if (!savedOK)
    MessageBoxW(
        win,
        L"无法保存设置。请检查配置文件夹的写入权限，否则重启后会丢失本次修改。",
        L"GestureDuo", MB_ICONERROR);
  refresh();
}

wstring wheelLabel(int k) {
  switch (k) {
  case 1:
    return L"滚轮 ↑";
  case -1:
    return L"滚轮 ↓";
  case 2:
    return L"滚轮 ←";
  case -2:
    return L"滚轮 →";
  case 3:
    return L"中键";
  default:
    return L"";
  }
}
int wheelCode(WPARAM msg, short delta) {
  if (msg == WM_MBUTTONDOWN)
    return 3;
  if (!delta)
    return 0;
  if (msg == WM_MOUSEHWHEEL)
    return delta < 0 ? 2 : -2;
  if (msg == WM_MOUSEWHEEL)
    return delta > 0 ? 1 : -1;
  return 0;
}
void notifyUser(wstring, const POINT *endpoint = nullptr);
bool desktopRoot(HWND);
bool desktopBlocked(const Action &);
constexpr UINT animTimer = 55;
float mouseX = -1000.f, mouseY = -1000.f;
bool mouseDown = false;
struct UIAnim {
  float drawer = 1.f;
  float tabX = 194.f, tabW = 72.f;
  float scrollY = 0.f;
  bool active = false;
  void targetTab(float &tx, float &tw) const;
  void kick() {
    if (testing || smoke || !win)
      return;
    if (!active) {
      active = true;
      SetTimer(win, animTimer, 16, nullptr);
    }
  }
  void snap();
  void tick();
} uiAnim;
void drawerSlideStart() {
  if (testing || smoke) {
    uiAnim.drawer = 1.f;
    return;
  }
  uiAnim.drawer = 0.f;
  uiAnim.kick();
}
float drawerProgress() { return uiAnim.drawer; }
#include "corner_view.hpp"
#include "corners.hpp"
#include "preferences.hpp"
void UIAnim::targetTab(float &tx, float &tw) const {
  if (cornerPage) {
    tx = 395.f;
    tw = 104.f;
  } else if (wheelPage) {
    tx = 290.f;
    tw = 72.f;
  } else {
    tx = 194.f;
    tw = 72.f;
  }
}
void UIAnim::snap() {
  drawer = 1.f;
  targetTab(tabX, tabW);
  scrollY = float(offset * rowHeight());
  if (active && win)
    KillTimer(win, animTimer);
  active = false;
}
void UIAnim::tick() {
  bool more = false;
  auto ease = [&](float &v, float target, float k, float eps) {
    float d = target - v;
    if (fabsf(d) <= eps) {
      v = target;
    } else {
      v += d * k;
      more = true;
    }
  };
  ease(drawer, 1.f, 0.30f, 0.008f);
  float tx, tw;
  targetTab(tx, tw);
  ease(tabX, tx, 0.32f, 0.4f);
  ease(tabW, tw, 0.32f, 0.4f);
  ease(scrollY, float(offset * rowHeight()), 0.34f, 0.5f);
  if (!more) {
    active = false;
    KillTimer(win, animTimer);
  }
  if (IsWindowVisible(win) && !IsIconic(win))
    InvalidateRect(win, nullptr, FALSE);
}
struct Canvas {
  ID2D1RenderTarget *rt;
  ID2D1SolidColorBrush *br;
  int clipTop = 0, clipBottom = INT_MAX, clipLeft = 0;
  bool snapshot = false;
  bool intersects(int y, int h) const {
    return y + h >= clipTop && y <= clipBottom;
  }
  void fillRect(float x, float y, float w, float h, uint32_t argbCol) {
    br->SetColor(d2d::argb(argbCol));
    rt->FillRectangle(D2D1::RectF(x, y, x + w, y + h), br);
  }
  void text(const wstring &s, float x, float y, float width, float size = 16,
            int color = ink, bool bold = false, bool center = false,
            const wchar_t *font = L"Microsoft YaHei UI", int weight = 0,
            int align = -1) {
    if (s.empty() || !intersects(int(y) - 24, 48))
      return;
    int w = weight ? weight
                   : (bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD
                           : DWRITE_FONT_WEIGHT_REGULAR);
    int a = align >= 0 ? align : (center ? 1 : 0);
    auto *fmt = d2d::textFormat(font, size, w, a);
    if (!fmt)
      return;
    br->SetColor(d2d::rgb(color));
    rt->DrawTextW(s.c_str(), UINT32(s.size()), fmt,
                  D2D1::RectF(x, y - 24.f, x + width, y + 24.f), br,
                  D2D1_DRAW_TEXT_OPTIONS_CLIP);
  }
  void box(float x, float y, float w, float h, int col, float r = 6,
           int border = -1) {
    if (!intersects(int(y) - 1, int(h) + 3))
      return;
    col = tone(col);
    border = tone(border);
    br->SetColor(d2d::rgb(col));
    if (r <= 0.f) {
      rt->FillRectangle(D2D1::RectF(x, y, x + w, y + h), br);
      if (border >= 0) {
        br->SetColor(d2d::rgb(border));
        rt->DrawRectangle(
            D2D1::RectF(x + 0.5f, y + 0.5f, x + w - 0.5f, y + h - 0.5f), br,
            1.f);
      }
    } else {
      auto rr = D2D1::RoundedRect(D2D1::RectF(x, y, x + w, y + h), r, r);
      rt->FillRoundedRectangle(rr, br);
      if (border >= 0) {
        br->SetColor(d2d::rgb(border));
        rt->DrawRoundedRectangle(
            D2D1::RoundedRect(
                D2D1::RectF(x + 0.5f, y + 0.5f, x + w - 0.5f, y + h - 0.5f), r,
                r),
            br, 1.f);
      }
    }
  }
  void dot(float x, float y, float r, int color) {
    br->SetColor(d2d::rgb(tone(color)));
    rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), r, r), br);
  }
  void glyph(int id, float x, float y, float size, int color) {
    d2d::drawSymbol(rt, br, outlines, id, x, y, size, color);
  }
  void github(float x, float y, float size, int color) {
    d2d::drawGitHub(rt, br, x, y, size, color);
  }
  void icon(int c, float x, float y, int color = ink) {
    text(wstring(1, wchar_t(c)), x - 14.f, y, 28.f, 16.f, color, false, true,
         L"Segoe Fluent Icons");
  }
  void button(wstring s, int x, int y, int w, bool primary = false) {
    bool hot = !snapshot && mouseX >= x && mouseX < x + w && mouseY >= y &&
               mouseY < y + 36;
    bool down = hot && mouseDown;
    int bg = primary ? (down  ? (dark ? 0x47b5eb : 0x005a9e)
                        : hot ? (dark ? 0x7ad6ff : 0x1674c4)
                              : blue)
                     : (down  ? (dark ? 0x2d2d2d : 0xedeff3)
                        : hot ? (dark ? 0x3f3f3f : 0xf6f8fb)
                              : (dark ? 0x353535 : 0xffffff));
    int bd = primary ? bg : (dark ? (hot ? 0x575757 : 0x484848)
                                  : (hot ? 0xc2cbd6 : 0xd2d8e1));
    br->SetColor(d2d::rgb(bg));
    rt->FillRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(float(x), float(y), float(x + w),
                                      float(y + 36)),
                          6.f, 6.f),
        br);
    br->SetColor(d2d::rgb(bd));
    rt->DrawRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(x + 0.5f, y + 0.5f, x + w - 0.5f,
                                      y + 35.5f),
                          6.f, 6.f),
        br, 1.f);
    text(s, float(x), y + 18.f, float(w), 14.f,
         primary ? (dark ? 0x0c1e2e : 0xffffff) : ink, false, true);
  }
  void gesture(const Hand &h, float cx, float cy, float width) {
    if (h.empty()) {
      icon(0xe710, cx, cy, 0x9ba5b3);
      return;
    }
    bool tap =
        all_of(h.begin(), h.end(), [](auto &s) { return s.size() == 1; });
    float step = min(30.f, width / h.size());
    for (int i = 0; i < int(h.size()); ++i) {
      auto &s = h[i];
      float x = cx + (i - (h.size() - 1) * .5f) * step;
      if (s.size() == 1) {
        dot(x, cy, 5, tap ? blue : 0xed8100);
        continue;
      }
      double l = 1e8, t = l, r = -l, b = r;
      for (auto p : s) {
        l = min(l, p.x);
        r = max(r, p.x);
        t = min(t, p.y);
        b = max(b, p.y);
      }
      double z =
          min(min(23.f, step * .69f) / max(1., r - l), 22. / max(1., b - t));
      vector<D2D1_POINT_2F> pts;
      for (auto p : s)
        pts.push_back(D2D1::Point2F(float(x + (p.x - (l + r) / 2) * z),
                                    float(cy + (p.y - (t + b) / 2) * z)));
      br->SetColor(d2d::rgb(blue));
      auto e = pts.back(), a = pts.front();
      int idx = int(pts.size()) - 2;
      while (idx > 0 && hypot(e.x - pts[idx].x, e.y - pts[idx].y) < 5)
        --idx;
      float angle = atan2f(e.y - pts[idx].y, e.x - pts[idx].x);
      if (h.size() == 1 && s.size() == 3 &&
          duo::distance(s.front(), s.back()) <
              .30 * duo::distance(s[0], s[1])) {
        bool horizontal = fabs(s[0].x - s[1].x) > fabs(s[0].y - s[1].y);
        bool reverse = horizontal ? s[1].x < s[0].x : s[1].y < s[0].y;
        for (int k = 0; k < 2; k++) {
          float xx = x + 26 * k - 13, dy = horizontal ? 0 : (reverse ? -9 : 9),
                dx = horizontal ? (reverse ? -10 : 10) : 0;
          rt->DrawLine(D2D1::Point2F(xx - dx, cy - dy),
                       D2D1::Point2F(xx + dx, cy + dy), br, 2.f,
                       d2d::strokeRound);
          for (int n : {-1, 1})
            rt->DrawLine(
                D2D1::Point2F(xx + dx, cy + dy),
                D2D1::Point2F(xx + dx * .45f + n * dy * .43f,
                              cy + dy * .45f - n * dx * .43f),
                br, 2.f, d2d::strokeRound);
          reverse = !reverse;
        }
        continue;
      }
      if (hypot(e.x - a.x, e.y - a.y) > 21) {
        double len = 0;
        for (size_t k = 1; k < s.size(); k++)
          len += duo::distance(s[k - 1], s[k]);
        if (len < 1.06 * duo::distance(s.front(), s.back())) {
          if (fabs(e.y - a.y) < 4)
            e.y = a.y = cy;
          if (fabs(e.x - a.x) < 4)
            e.x = a.x = x;
          pts = {a, e};
          angle = atan2f(e.y - a.y, e.x - a.x);
        }
      }
      for (size_t k = 1; k < pts.size(); ++k)
        rt->DrawLine(pts[k - 1], pts[k], br, 2.f, d2d::strokeRound);
      for (float da : {-.64f, .64f})
        rt->DrawLine(e,
                     D2D1::Point2F(e.x - 7 * cosf(angle + da),
                                   e.y - 7 * sinf(angle + da)),
                     br, 2.f, d2d::strokeRound);
    }
  }
  void toggle(int x, int y, bool on) {
    auto rr = D2D1::RoundedRect(
        D2D1::RectF(float(x) + 0.5f, float(y - 10) + 0.5f, float(x + 40) - 0.5f,
                    float(y + 10) - 0.5f),
        9.5f, 9.5f);
    if (on) {
      br->SetColor(d2d::rgb(blue));
      rt->FillRoundedRectangle(rr, br);
      dot(x + 30.f, float(y), 6.f, dark ? 0x0a1929 : 0xffffff);
    } else {
      br->SetColor(d2d::argb(dark ? 0x10ffffff : 0x06000000));
      rt->FillRoundedRectangle(rr, br);
      br->SetColor(d2d::rgb(dark ? 0x9e9e9e : 0x626b78));
      rt->DrawRoundedRectangle(rr, br, 1.35f);
      dot(x + 10.f, float(y), 5.5f, dark ? 0xcfcfcf : 0x5c6573);
    }
  }
  void paint() {
    rt->SetTransform(D2D1::Matrix3x2F::Scale(scale, scale));
    rt->Clear(d2d::rgb(dark ? 0x202020 : 0xf3f3f3));
    text(L"GestureDuo", 24, 42, 157, 23, ink, true, false,
         L"Segoe UI Variable Display", DWRITE_FONT_WEIGHT_BOLD);
    for (int i = 0; i < 2; i++) {
      int tx = 184 + i * 96;
      text(i ? L"手势轮盘" : L"动作管理", tx, 43, 92, 15.5f,
           !cornerPage && i == wheelPage ? blue : muted, false, true);
    }
    text(L"屏幕四角快捷键", 382, 43, 130, 15.5f, cornerPage ? blue : muted,
         false, true);
    float indX = uiAnim.tabX, indW = uiAnim.tabW;
    if (snapshot)
      uiAnim.targetTab(indX, indW);
    box(indX, 64, indW, 3, blue, 1.5);
    if (!wheelPage && !cornerPage) {
      int start = 524;
      box(start, 25, W - 204 - start, 38, 0xffffff, 6, 0xd6dde6);
      bool focused = GetFocus() == searchBox;
      if (focused)
        box(start + 5, 61, W - 214 - start, 2, blue, 1);
      icon(0xe721, start + 20, 44, focused ? blue : muted);
      button(L"＋ 新建动作", W - 190, 26, 112, true);
    }

    if (hover == -2)
      box(W - 66, 26, 38, 36, 0xe2e8ef, 5);
    icon(0xe713, W - 47, 44);
    if (cornerPage)
      cornerView(*this);
    else if (wheelPage)
      wheelView(*this);
    else {
      int end = ybottom();
      box(24, 83, W - 48, end - 82, 0xdce3eb, 9);
      box(24, 82, W - 48, end - 82, 0xffffff, 9, 0xd6dde6);
      box(25, 83, W - 50, 42, 0xf9fafc, 8);
      text(L"动作", col(0), 104, 120, 13.5f, muted, false);
      text(L"鼠标手势", col(1) - 40, 104, 80, 13.5f, muted, false, true);
      text(L"触控板手势", col(2) - 55, 104, 110, 13.5f, muted, false, true);
      text(L"执行操作", col(3) - 14, 104, 120, 13.5f, muted, false);
      text(L"适用范围", col(5), 104, 120, 13.5f, muted, false);

      const int rh = rowHeight();
      float curScroll = snapshot ? float(offset * rh) : uiAnim.scrollY;
      int firstRow = max(0, int(floorf(curScroll / rh)) - 1);
      int lastRow = min(int(visible.size()) - 1, firstRow + countRows() + 2);
      rt->PushAxisAlignedClip(
          D2D1::RectF(25.f, 126.f, float(W - 25), float(end - 1)),
          D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
      for (int k = firstRow; k <= lastRow; k++) {
        int id = visible[k];
        int y = int(roundf(126.f + k * rh - curScroll + rh * 0.5f));
        if (!intersects(y - rh / 2 - 2, rh + 4))
          continue;
        auto &d = rows[id];
        bool isDragged = rowDrag::active && id == rowDrag::from;
        if (isDragged)
          box(25, y - rh / 2, W - 50, rh - 1, dark ? 0x262b32 : 0xf2f5f9, 5);
        else if (id == selected || id == hover)
          box(25, y - rh / 2, W - 50, rh - 1,
              id == selected ? 0xe3efff : 0xf4f8fd, 5);
        box(26, y - rh / 2, W - 52, 1, 0xe1e6ec, 0);
        if (id == selected && !isDragged)
          box(25, y - 14, 3, 28, blue, 1.5);
        if (!rowDrag::active && id == hover && hoverIcon)
          box(col(0) - 9, y - 18, 36, 36, dark ? 0x3d3d3d : 0xffffff, 6, blue);
        else if (!rowDrag::active && id == hover && hotCell >= 0) {
          auto [l, r] = cellBounds(hotCell);
          int bh = min(38, rh - 10);
          box(float(l), float(y - bh / 2), float(r - l), float(bh),
              dark ? 0x3d3d3d : 0xffffff, 6, dark ? 0x525252 : 0xd0d7e0);
        }
        if (!d.enabled)
          icon(0xe769, col(0) + 9, y, muted);
        else
          glyph(glyphFor(d), col(0) + 9, y, 20,
                !isDragged && id == selected ? blue : muted);
        text(nameFor(d), col(0) + 31, y, col(1) - col(0) - 80, 15,
             d.enabled && !isDragged ? ink : muted);
        if (d.wheel())
          text(wheelLabel(d.wheel()), col(1) - 43, y, 86, 14, blue, false,
               true);
        else
          gesture(d.path().empty() ? Hand{} : Hand{d.path()}, col(1), y, 78);
        gesture(d.pad, col(2), y, W * .145f);
        int x = col(3) - 14, width = col(5) - x - 18;
        auto label = operation(d);
        {
          const auto &keys = d.keys;
          int total = -16;
          for (int k : keys)
            total += max(28, 14 + int(keyName(k).size()) * 8) + 16;
          if (keys.empty() || total > width)
            text(keys.empty() ? label : chordText(keys), x, y, width, 14);
          else
            for (size_t k = 0; k < keys.size(); k++) {
              auto name = keyName(keys[k]);
              int w = max(28, 14 + int(name.size()) * 8);
              box(x, y - 12, w, 24, 0xf5f6f9, 4, 0xc8d0db);
              text(name, x, y, w, 12.5f, ink, false, true,
                   L"Segoe UI Variable Text", DWRITE_FONT_WEIGHT_REGULAR);
              x += w + 16;
              if (k + 1 < keys.size())
                text(L"+", x - 16, y, 16, 12, muted, false, true);
            }
        }
        int sx = col(5), sw = col(4) - sx - 26;
        {
          wstring scope = scopeText(d);
          if (scope == L"所有应用")
            text(scope, sx, y, sw, 14, muted);
          else
            text(scope, sx, y, sw, 14, blue);
        }
        icon(0xe712, col(4), y, muted);
      }
      if (rowDrag::active && rowDrag::target >= 0 &&
          rowDrag::target != rowDrag::from &&
          rowDrag::target != rowDrag::from + 1) {
        float lineY = clamp(126.f + rowDrag::target * rh - curScroll, 127.f,
                            float(end - 2));
        box(32.f, lineY - 1.25f, float(W - 64), 2.5f, blue, 1.25f);
        dot(32.f, lineY, 4.f, blue);
      }
      rt->PopAxisAlignedClip();
      if (rowDrag::active && rowDrag::from >= 0 &&
          rowDrag::from < int(rows.size())) {
        auto &d = rows[rowDrag::from];
        float pw = 176.f, ph = 36.f;
        float px = clamp(rowDrag::pt.x - pw * .35f, 28.f, float(W) - pw - 28.f);
        float py = clamp(rowDrag::pt.y - ph * .5f, 88.f, float(end) - ph - 4.f);
        box(px, py, pw, ph, dark ? 0x1c354c : 0xe8f3ff, 7, blue);
        glyph(glyphFor(d), px + 20.f, py + ph * .5f, 17.f, blue);
        text(nameFor(d), px + 36.f, py + ph * .5f, pw - 46.f, 13.5f, blue);
      }
      if (visible.empty())
        text(content(searchBox).empty()
                 ? L"还没有动作，点击「新建动作」开始设置"
                 : L"没有找到匹配项，按 Esc 清空搜索",
             0, 214, W, 15, muted, false, true);
      if (int(visible.size()) > countRows()) {
        float step = (end - 126.f) / visible.size();
        float fracOffset = (snapshot ? float(offset * rh) : uiAnim.scrollY) /
                           max(1, rh);
        box(W - 17, 126 + fracOffset * step, 4, max(10.f, step * countRows()),
            0x9aabba, 2);
      }
    }
    int y = H - 28;
    dot(37, y, 4, paused ? muted : preview ? 0xe18400 : 0x16aa63);
    text(paused    ? L"手势已暂停"
         : preview ? L"仅识别 · 不执行"
                   : L"手势已启用",
         49, y, 138, 14);
    wstring hint = message.empty() ? (radial ? L"鼠标模式   手势轮盘"
                                             : L"鼠标模式   自由手势")
                                   : message;
    if (hover == -3)
      hint = L"把鼠标移到屏幕任一角，即可触发快捷键";
    if (hover == -2)
      hint = L"设置手势识别、应用排除和外观主题";
    if (hover == -4)
      hint = L"为快捷键、程序或网址绑定手势";
    if (wheelPage)
      hint = radial ? L"鼠标模式   手势轮盘" : L"鼠标模式   自由手势";
    if (!wheelPage && hover >= 0)
      hint = array<wstring, 6>{
          L"修改名称",
          L"录制鼠标手势",
          L"录制触控板手势",
          L"设置快捷键、程序或窗口操作",
          L"选择在哪些应用中启用此动作",
          L"启用、停用、排序或删除动作"}[clamp(hotCell, 0, 5)];
    if (hover >= 0 && !wheelPage && hoverIcon)
      hint = L"更换动作图标";
    text(hint, 186, y, W - 495, 13, muted);
    text(L"鼠标", W - 265, y, 55, 14);
    toggle(W - 223, y, mouseOn);
    text(L"触控板", W - 148, y, 65, 14);
    toggle(W - 88, y, padOn);

    if (prefs::open)
      prefs::paint(*this);
    if (mode == iconMode) {
      iconView(*this);
      return;
    }
    if (mode) {
      fillRect(0, 0, float(W), float(H), 0x4c19273b);
      if (mode == libraryMode) {
        catalogView(*this);
        return;
      }
      if (mode == scopeMode) {
        int x = W / 2 - 260, y = H / 2 - 136;
        box(x, y, 520, 272, 0xffffff, 12, 0xd6dde6);
        text(L"适用范围", x + 26, y + 35, 112, 21, ink, true);
        text(nameFor(draft), x + 143, y + 36, 339, 15, muted);
        box(x + 26, y + 76, 272, 38, 0xffffff, 5,
            GetFocus() == editBox ? blue : 0xd6dde6);
        if (!content(editBox).empty())
          icon(0xe70d, x + 279, y + 95, muted);
        button(L"    选择窗口", x + 310, y + 77, 105);
        icon(0xe81d, x + 326, y + 95, blue);
        text(L"取消限制", x + 423, y + 95, 76, 14, blue, false, true);
        text(L"点击「选择窗口」，再点击要添加的应用。按 Esc 取消选择。", x + 26,
             y + 144, 475, 14, muted);
        text(scopeError.empty()
                 ? L"可添加多个应用。点击下拉箭头逐个移除，或手动输入进程名。"
                 : scopeError,
             x + 26, y + 172, 475, 14, scopeError.empty() ? muted : blue);
        button(L"取消", x + 280, y + 211, 99);
        button(L"保存", x + 390, y + 211, 105, true);
        return;
      }
      int x = W / 2 - 230, t = H / 2 - 125;
      box(x, t, 460, 250, 0xffffff, 12);
      text(mode == 1   ? L"录制鼠标手势"
           : mode == 2 ? L"录制触控板手势"
           : mode == 3 ? L"设置快捷键"
                       : title,
           x + 26, t + 35, 410, 20, ink, true);
      text(detail, x + 26, t + 76, 416, 14, muted);
      if (mode == 1) {
        if (draft.wheel())
          text(L"右键 + " + wheelLabel(draft.wheel()), x, t + 127, 460, 17,
               blue, false, true);
        else
          gesture(draft.path().empty() ? Hand{} : Hand{draft.path()}, W / 2,
                  t + 127, 200);
      }
      if (mode == 2)
        gesture(draft.pad, W / 2, t + 127, 340);
      if (mode == 4)
        box(x + 21, t + 101, 418, 51, 0xffffff, 5,
            GetFocus() == editBox ? blue : 0xd6dde6);
      if (mode == 4 && field == 4)
        button(L"选择窗口", x + 26, t + 190, 110);
      if (mode == 3 && selected < 0)
        button(L"程序或网址", x + 26, t + 190, 128);
      if (mode == 3)
        text(operation(draft), x, t + 127, 460, 20, blue, false, true);
      button(L"取消", x + 222, t + 190, 98);
      button(mode == 4 && field == 0 && selected < 0 ? L"下一步" : L"保存",
             x + 332, t + 190, 100, true);
      if (mode <= 2)
        button(L"移除手势", x + 26, t + 190, 112);
    }
  }
};

#include "overlay.hpp"
void notifyUser(wstring s, const POINT *endpoint) {
  message = s;
  if (IsWindowVisible(win) && !IsIconic(win))
    invalidateArea(175, H - 54, W - 465, 54);
  if (testing || !feedback)
    return;
  if (resultBubble(s, endpoint))
    SetTimer(win, 2, 950, nullptr);
}
wstring minimizingLabel;
POINT minEnd{};
bool minFromMouse = false;
void minNotice(bool ok) {
  notifyUser(minimizingLabel +
                 (ok ? L" · 已最小化" : L" · 未能确认窗口已最小化"),
             minFromMouse ? &minEnd : nullptr);
}
HWND minimizing = nullptr;

// The shell can host the icon view directly or under a WorkerW.
bool desktopRoot(HWND root) {
  if (!root)
    return false;
  auto shell = GetShellWindow();
  if (!shell)
    return false;
  if (root == shell)
    return true;
  wchar_t cls[64]{};
  if (!GetClassNameW(root, cls, 64) || wcscmp(cls, L"WorkerW"))
    return false;
  DWORD pid = 0, owner = 0;
  GetWindowThreadProcessId(root, &pid);
  GetWindowThreadProcessId(shell, &owner);
  return pid && pid == owner &&
         FindWindowExW(root, nullptr, L"SHELLDLL_DefView", nullptr);
}
HWND mouseTarget(HWND hit, HWND foreground) {
  HWND root = GetAncestor(hit, GA_ROOT);
  if (!root)
    return nullptr;
  if (desktopRoot(root))
    return root;
  if (root != foreground) {
    if (!IsWindowVisible(root) || !IsWindowEnabled(root) ||
        (GetWindowLongPtrW(root, GWL_EXSTYLE) & WS_EX_NOACTIVATE))
      return nullptr;
    wchar_t name[64]{};
    GetClassNameW(root, name, 64);
    if (!wcscmp(name, L"Shell_TrayWnd") ||
        !wcscmp(name, L"Shell_SecondaryTrayWnd") || !wcscmp(name, L"#32768"))
      return nullptr;
  }
  if (root != win) {
    RECT rect;
    MONITORINFO mi{sizeof(mi)};
    if (GetWindowRect(root, &rect) &&
        GetMonitorInfoW(MonitorFromWindow(root, MONITOR_DEFAULTTONEAREST),
                        &mi) &&
        EqualRect(&rect, &mi.rcMonitor))
      return nullptr;
  }
  return root;
}
bool targetValid(HWND target, HWND initial) {
  HWND fg = GetForegroundWindow();
  return IsWindow(target) && (fg == target || fg == initial);
}
bool desktopBlocked(const Action &d) {
  const auto &keys = d.keys;
  return d.target == L"@maximize" || d.target == L"@restore" ||
         d.target == L"@min" || d.target == L"@max" || d.target == L"@top" ||
         (find(keys.begin(), keys.end(), VK_MENU) != keys.end() &&
          find(keys.begin(), keys.end(), VK_F4) != keys.end());
}
bool desktopRefresh(HWND target, const Action &d) {
  const auto &keys = d.keys;
  return desktopRoot(target) && d.target.empty() && keys.size() == 1 &&
         keys.front() == VK_F5;
}
struct DeferredKeys {
  HWND target = nullptr, initial = nullptr;
  DWORD pid = 0;
  ULONGLONG deadline = 0;
  Action action;
  POINT end{};
  wstring label;
} deferred;
constexpr UINT_PTR focusTimer = 17;
void finishKeys() {
  auto &d = deferred;
  DWORD pid = 0;
  GetWindowThreadProcessId(d.target, &pid);
  HWND fg = GetForegroundWindow();
  if (pid && pid == d.pid && fg == d.target) {
    KillTimer(win, focusTimer);
    notifyUser(d.label + (execute(d.target, d.action) ? L"" : L" · 未执行"),
               &d.end);
  } else if (pid != d.pid || (fg && fg != d.initial) ||
             GetTickCount64() >= d.deadline) {
    KillTimer(win, focusTimer);
    notifyUser(d.label + L" · 未切换到目标窗口，已取消", &d.end);
  }
}
void fire(HWND target, bool mouseInput, const Hand &h, int wheel = 0,
          int actionId = 0) {
  if (mode || editing || paused || !target)
    return;
  auto exe = process(target);
  if (exe.empty() || includes(exclude, exe))
    return;
  POINT end{};
  if (mouseInput) {
    if (wheel)
      GetCursorPos(&end);
    else {
      auto last = h.at(0).back();
      end = {LONG(last.x), LONG(last.y)};
    }
  }
  auto result = [&](const wstring &text) {
    notifyUser(text, mouseInput ? &end : nullptr);
  };
  int i = actionId ? slotIndex(actionId)
          : wheel  ? wheelAction(wheel, exe)
                   : findAction(mouseInput, h, exe);
  if (actionId && (i < 0 || !rows[i].enabled ||
                   (!rows[i].scope.empty() && !includes(rows[i].scope, exe)))) {
    result(L"此动作在当前应用中不可用");
    return;
  }
  if (i == -2) {
    result(L"匹配到多个手势，未执行");
    return;
  }
  if (!wheel && target == win && i < 0) {
    for (auto &d : rows) {
      if (!d.enabled)
        continue;
      if (mouseInput ? similarity(h.at(0), d.path()) > .85
                     : padScore(h, d.pad) > .8) {
        result(nameFor(d) + L" · 仅限指定应用");
        return;
      }
    }
  }
  if (i < 0) {
    if (mouseInput || preview)
      result(L"未识别到对应动作");
    return;
  }
  auto &d = rows[i];
  wstring label = (mouseInput ? L"鼠标 · " : L"触控板 · ") + nameFor(d);
  if (preview || testing) {
    result(label + L"（仅识别，未执行）");
    return;
  }
  if (target == win) {
    result(label + L"（在设置窗口中不执行）");
    return;
  }
  if (desktopRoot(target)) {
    if (desktopBlocked(d)) {
      result(label + L" · 不适用于桌面");
      return;
    }
    if (desktopRefresh(target, d)) {
      auto hr = shellview::refresh();
      result(SUCCEEDED(hr) ? label : label + L" · 桌面刷新失败");
      return;
    }
  }
  // Commands on window handles do not need focus. Input must never go to the
  // previous app.
  if (mouseInput && d.target.empty() && GetForegroundWindow() != target) {
    KillTimer(win, focusTimer);
    deferred.target = target;
    deferred.initial = GetForegroundWindow();
    GetWindowThreadProcessId(target, &deferred.pid);
    deferred.action = d;
    deferred.end = end;
    deferred.label = label;
    deferred.deadline = GetTickCount64() + 300;
    SetForegroundWindow(target);
    if (GetForegroundWindow() != target) {
      if (!SetTimer(win, focusTimer, 15, nullptr))
        result(label + L" · 未执行");
      return;
    }
  }
  if (!execute(target, d)) {
    result(label + L" · 未执行");
    return;
  }
  if (d.target == L"@min") {
    KillTimer(win, 4);
    minFromMouse = mouseInput;
    minEnd = end;
    minimizing = target;
    minimizingLabel = label;
    SetTimer(win, 3, 350, nullptr);
    return;
  }
  result(label);
}
void received(HWND, const Hand &h) {
  if (mode == 2 && (testing || GetForegroundWindow() == win)) {
    draft.pad = h;
    dirty = true;
    redraw();
    return;
  }
  if (!padOn || mode || editing || paused)
    return;
  fire(GetForegroundWindow(), false, h);
}
struct Pending {
  HWND target;
  Stroke stroke;
  int wheel = 0;
  HWND initial = nullptr;
  int actionId = 0;
  int sourceMode = mode;
};
vector<Pending> pending;
bool held = false, rolled = false;
Stroke path;
HWND origin, initialFocus;
constexpr UINT RELEASED = WM_APP + 5, TRAY = WM_APP + 6;
#include "radial.hpp"
// Scope the cache to one physical press. Never reuse an HWND across clicks.
static wstring pressExe;
static bool pressResolved;
static const wstring &pressProcess() {
  if (!pressResolved) {
    pressExe = process(origin);
    pressResolved = true;
  }
  return pressExe;
}
// Replay only: isolate target selection and never inject test clicks.
static HWND replayTarget;
static int replayClicks;
void beginStroke(POINT pt, bool wheelMode) {
  duo::Point p{double(pt.x), double(pt.y)};
  if (!testing)
    inkIndex = (inkIndex + 1 + GetTickCount() % 4) % 5;
  held = true;
  rolled = false;
  path = {p};
  if (wheelMode)
    radialUI::arm(pt);
}
void replayRightClick() {
  INPUT click[2] = {};
  click[0].mi.dwFlags = MOUSEEVENTF_RIGHTDOWN;
  click[1].mi.dwFlags = MOUSEEVENTF_RIGHTUP;
  SendInput(2, click, sizeof(INPUT));
}
LRESULT gestureEvent(WPARAM m, const MSLLHOOKSTRUCT &info);
// Legacy UI replay for hand-built geometry and ink test cases only.
LRESULT replayGesture(WPARAM m, LPARAM lp) {
  auto pass = [] { return LRESULT(0); };
  if (!testing || pickInput)
    return pass();
  auto &info = *(MSLLHOOKSTRUCT *)lp;
  if (info.flags & LLMHF_INJECTED)
    return pass();
  if (m == WM_MOUSEMOVE && cornersConfigured)
    checkCorner(info.pt, held);
  if (m == WM_RBUTTONDOWN) {
    KillTimer(win, focusTimer);
    if (editing || (mode && mode != 1) ||
        (mode == 1 && GetForegroundWindow() != win) ||
        (mode != 1 && (paused || !mouseOn)))
      return pass();
    initialFocus = GetForegroundWindow();
    origin = mode ? initialFocus
                  : mouseTarget(testing && replayTarget ? replayTarget
                                                       : WindowFromPoint(info.pt),
                                initialFocus);
    pressResolved = false;
    if (!origin || (!mode && !exclude.empty() && includes(exclude, pressProcess())))
      return pass();
    if (!mode && origin == win && (cornerPage || prefs::open))
      return pass();
    if (!mode && origin == win) {
      POINT local = info.pt;
      ScreenToClient(win, &local);
      if (local.y < 94 * scale || local.y > ybottom() * scale)
        return pass();
    }
    beginStroke(info.pt, radial && !mode);
    return 1;
  }
  return gestureEvent(m, info);
}
LRESULT gestureEvent(WPARAM m, const MSLLHOOKSTRUCT &info) {
  auto pass = [] { return LRESULT(0); };
  duo::Point p{double(info.pt.x), double(info.pt.y)};
  static bool middle = false;
  if (m == WM_RBUTTONUP)
    middle = false;
  static POINT press{};
  static DWORD stamp = 0;
  if (m == WM_MBUTTONUP && middle) {
    middle = false;
    if (held && targetValid(origin, initialFocus) && info.time - stamp < 600 &&
        abs(press.x - info.pt.x) <= GetSystemMetrics(SM_CXDRAG) &&
        abs(press.y - info.pt.y) <= GetSystemMetrics(SM_CYDRAG)) {
      pending.push_back({origin, {}, 3, initialFocus});
      PostMessageW(win, RELEASED, 0, 0);
    }
    return 1;
  }
  if (!held)
    return pass();
  if (m == WM_MOUSEWHEEL || m == WM_MOUSEHWHEEL || m == WM_MBUTTONDOWN) {
    rolled = true;
    if (radialUI::tracking) {
      radialUI::tracking = false;
      PostMessageW(win, radialUI::update, 0, 0);
    }
    PostMessageW(win, INK_UPDATE, 0, 0);
    int direction = wheelCode(m, short(HIWORD(info.mouseData)));
    if (!direction ||
        (mode != 1 && (mode || wheelAction(direction, pressProcess()) < 0)))
      return pass();
    if (direction == 3) {
      middle = true;
      press = info.pt;
      stamp = info.time;
      return 1;
    }
    pending.push_back({origin, {}, direction, initialFocus});
    PostMessageW(win, RELEASED, 0, 0);
    return 1;
  }
  if (m != WM_RBUTTONUP && m != WM_MOUSEMOVE)
    return pass();
  if (radialUI::tracking) {
    using namespace radialUI;
    if (!active && hypot(info.pt.x - start.x, info.pt.y - start.y) >= 5 * scale) {
      if (!cancelled)
        prepare(pressProcess());
      active = true;
    }
    if (active) {
      if (cancelled) {
        if (m == WM_MOUSEMOVE)
          return pass();
      } else {
        current = radialUI::select(info.pt);
        if (m == WM_MOUSEMOVE) {
          radialUI::queue();
          return pass();
        }
      }
      held = false;
      tracking = false;
      PostMessageW(win, update, 0, 0);
      if (current >= 0 && !cancelled && slots[current] &&
          (testing || !(GetAsyncKeyState(VK_ESCAPE) & 0x8000))) {
        pending.push_back({origin, {p}, 0, initialFocus, slots[current]});
        PostMessageW(win, RELEASED, 0, 0);
      }
      return 1;
    }
    if (m == WM_MOUSEMOVE)
      return pass();
    tracking = false;
    // Still inside the scaled wheel threshold, even at high DPI.
    path.front() = p;
  }
  const auto oldSize = path.size();
  if (path.size() < 2048 &&
      duo::distance(path.back(), p) >= (path.size() == 1 ? 5 : 2))
    path.push_back(p);
  if (m == WM_MOUSEMOVE) {
    if (traceOn && !rolled && path.size() != oldSize && !inkQueued) {
      inkQueued = PostMessageW(win, INK_UPDATE, 0, 0);
    }
    return pass();
  }
  held = false;
  // A stationary click never queued ink. Only clean up actual drawing.
  if (path.size() > 1 || inkQueued || inkLayer.dc)
    PostMessageW(win, INK_UPDATE, 0, 0);
  if (!rolled && path.size() > 1) {
    pending.push_back({origin, std::move(path), 0, initialFocus});
    PostMessageW(win, RELEASED, 0, 0);
  } else if (!rolled && !mode && origin == win) {
    PostMessageW(win, WM_APP + 7, 0, 0);
  } else if (!rolled && !mode) {
    if (testing)
      ++replayClicks;
  }
  return 1;
}
void paintInk() {
  KillTimer(win, INK_TICK);
  inkQueued = false;
  if (!held || rolled || !traceOn || path.size() < 2 ||
      !targetValid(origin, initialFocus)) {
    inkLayer.hide();
    return;
  }
  if (!drawInk(path))
    inkLayer.hide();
}
void drain() {
  // Executing an action can pump messages. Keep reentrant input in its
  // own batch, and never reinterpret a recording as a live command.
  vector<Pending> batch;
  batch.swap(pending);
  for (auto &p : batch) {
    if (mode != p.sourceMode || !targetValid(p.target, p.initial))
      continue;
    if (mode == 1) {
      if (p.wheel)
        draft.mouse = p.wheel;
      else
        draft.mouse = p.stroke;
      dirty = true;
      redraw();
    } else if (mouseOn)
      fire(p.target, true, {p.stroke}, p.wheel, p.actionId);
  }
}
bool trayMenu = false;
int menu(vector<wstring> options) {
  const bool themed = dark && !trayMenu;
  HMENU h = CreatePopupMenu();
  int id = 0;
  for (auto &s : options) {
    id++;
    if (!s.empty())
      AppendMenuW(h, themed ? MF_OWNERDRAW : MF_STRING, id, s.c_str());
  }
  if (themed) {
    MENUINFO mi{sizeof(mi)};
    mi.fMask = MIM_BACKGROUND | MIM_STYLE;
    mi.dwStyle = MNS_NOCHECK;
    mi.hbrBack = inputBrush;
    SetMenuInfo(h, &mi);
  }
  POINT p;
  GetCursorPos(&p);
  editing = true;
  SetForegroundWindow(win);
  int c =
      TrackPopupMenu(h, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, win, 0);
  DestroyMenu(h);
  editing = false;
  return c;
}
void arrange() {
  RECT r;
  GetClientRect(win, &r);
  W = round(r.right / scale);
  H = round(r.bottom / scale);
  WheelRect wheel;
  int sx = wheelPage ? wheel.x + 54 : 564;
  MoveWindow(searchBox, sx * scale, (wheelPage ? wheel.top + 54 : 32) * scale,
             (wheelPage ? wheel.side - 86 : W - 778) * scale, 24 * scale, TRUE);
  if (mode == libraryMode) {
    CatalogRect r;
    MoveWindow(editBox, (r.x + 64) * scale, (r.y + 63) * scale,
               (r.w - 102) * scale, 24 * scale, TRUE);
    libOffset = clamp(libOffset, 0, max(0, int(optionsShown.size()) - r.count));
  } else if (mode == scopeMode) {
    MoveWindow(editBox, (W / 2 - 223) * scale, (H / 2 - 53) * scale,
               220 * scale, 24 * scale, TRUE);
  } else
    MoveWindow(editBox, (W / 2 - 201) * scale, (H / 2 - 20) * scale,
               402 * scale, 36 * scale, TRUE);
  refresh();
}
void begin(int m, int id, int f = 0) {
  selected = id;
  draft = id < 0 ? Action{} : rows[id];
  mode = m;
  field = f;
  dirty = false;
  ShowWindow(searchBox, SW_HIDE);
  SetFocus(win);
  if (m == 1)
    detail = L"按住右键，再移动鼠标、滚动、按下或左右倾斜滚轮。";
  if (m == 2)
    detail = L"在触控板上做手势，抬起所有手指后查看结果。";
  if (m == 3)
    detail = L"按下要执行的快捷键。按 Esc 取消。";
  if (m == 4) {
    title = f == 0   ? L"动作名称"
            : f == 1 ? L"打开程序或网址"
                     : L"不启用手势的应用";
    detail = f == 0   ? (id < 0 ? L"输入动作名称，下一步选择要执行的操作。"
                                : L"修改显示名称，保留已绑定的手势")
             : f == 1 ? L"输入程序完整路径或 https:// 网址"
                      : L"选择要停用手势的窗口，或用分号分隔多个进程名。";
    SetWindowTextW(editBox, (f == 0   ? draft.name
                             : f == 1 ? draft.target
                                      : exclude)
                                .c_str());
    arrange();
    ShowWindow(editBox, SW_SHOW);
    SendMessageW(editBox, EM_SETSEL, 0, -1);
    SetFocus(editBox);
  }
  redraw();
}
void openLibrary(int target);
void closeEditor() {
  mode = 0;
  libraryTarget = -1;

  ShowWindow(editBox, SW_HIDE);
  if (!prefs::open)
    ShowWindow(searchBox, cornerPage ? SW_HIDE : SW_SHOW);
  else
    selected = prefs::savedSelection;
  SetFocus(win);
  refresh();
}
void commit() {
  if (mode == scopeMode) {
    if (!cleanScopes(content(editBox), draft.scope)) {
      scopeError = L"请填写进程名，例如 explorer.exe";
      redraw();
      return;
    }
    if (auto reason = conflict(draft, selected); !reason.empty()) {
      scopeError = reason;
      redraw();
      return;
    }
    rows[selected] = draft;
    closeEditor();
    persist();
    return;
  }
  if (!mode)
    return;
  if (mode == 4) {
    auto v = content(editBox);
    if (field == 4) {
      wstring normalizedExclude;
      if (!cleanScopes(v, normalizedExclude)) {
        detail = L"请使用进程名，不含路径";
        redraw();
        return;
      }
      exclude = normalizedExclude;
      closeEditor();
      persist();
      return;
    }
    if (field < 2 && v.empty()) {
      detail = field == 0 ? L"请输入动作名称" : L"请输入程序路径或网址";
      redraw();
      return;
    }
    if (field == 0) {
      v.erase(0, v.find_first_not_of(L" \t"));
      v.erase(v.find_last_not_of(L" \t") + 1);
      if (v.empty()) {
        detail = L"名称不能为空";
        redraw();
        return;
      }
      draft.name = v;
    }
    if (field == 1) {
      if (!(v.rfind(L"https://", 0) == 0 || v.rfind(L"http://", 0) == 0 ||
            GetFileAttributesW(v.c_str()) != INVALID_FILE_ATTRIBUTES)) {
        detail = L"路径不存在或网址格式不正确";
        redraw();
        return;
      }
      draft.target = v;
      draft.keys.clear();
    }
  }
  if (mode == 3 && draft.keys.empty()) {
    detail = L"请先按下要绑定的快捷键";
    redraw();
    return;
  }
  if (auto reason = conflict(draft, selected); !reason.empty()) {
    detail = reason;
    redraw();
    return;
  }
  if (selected < 0) {
    if (mode == 4 && field == 0) {
      auto temp = draft;
      begin(3, -1);
      draft = temp;
      return;
    }
    selected = rows.size();
    draft.id = newId();
    rows.push_back(draft);
    SetWindowTextW(searchBox, L"");
    offset = max(0, int(rows.size()) - countRows());
  } else
    rows[selected] = draft;
  closeEditor();
  persist();
}
void more(int i, bool operationOnly = false) {
  auto &d = rows[i];
  auto previous = d;
  int c = 0;
  if (operationOnly) {
    int choice =
        menu({L"从预设库选择…", L"快捷键", L"打开程序或网址", L"窗口控制"});
    if (!choice)
      return;
    if (choice == 1) {
      openLibrary(i);
      return;
    }
    if (choice == 2) {
      begin(3, i);
      return;
    }
    if (choice == 3) {
      begin(4, i, 1);
      return;
    }
    c = 4;
  } else {
    int choice = menu(
        {d.enabled ? L"停用动作" : L"启用动作", L"调整顺序…", L"删除动作"});
    if (!choice)
      return;
    if (choice == 2) {
      int dir = menu({L"上移", L"下移"});
      if (!dir)
        return;
      c = dir + 7;
    } else
      c = choice == 1 ? 7 : 10;
  }
  if (c == 4) {
    int k = menu({L"最大化或还原", L"最小化", L"置顶或取消置顶"});
    if (!k)
      return;
    d.target = k == 1 ? L"@max" : k == 2 ? L"@min" : L"@top";
    d.keys.clear();
  }

  if (c == 7)
    d.enabled = !d.enabled;
  if (c == 4 || c == 7) {
    auto reason = conflict(d, i);
    if (!reason.empty()) {
      d = previous;
      editing = true;
      MessageBoxW(win, reason.c_str(), L"绑定冲突", MB_ICONWARNING);
      editing = false;
      return;
    }
  }
  if (c == 8 && i > 0)
    swap(rows[i], rows[--selected]);
  if (c == 9 && i + 1 < int(rows.size()))
    swap(rows[i], rows[++selected]);
  if (c == 10) {
    editing = true;
    int choice = MessageBoxW(win, (L"删除动作“" + nameFor(d) + L"”？").c_str(),
                             L"GestureDuo", MB_YESNO | MB_DEFBUTTON2);
    editing = false;
    if (choice == IDYES) {
      for (auto &n : slots)
        if (n == d.id)
          n = 0;
      rows.erase(rows.begin() + i);
      selected = -1;
    }
  }
  if (c >= 7 || c == 4)
    persist();
}
#include "actions_ui.hpp"
void openTouchSettings() {
  if (INT_PTR(ShellExecuteW(win, L"open", L"ms-settings:devices-touchpad",
                            nullptr, nullptr, SW_SHOWNORMAL)) <= 32)
    MessageBoxW(win, L"请在 Windows 设置中打开「蓝牙和设备 → 触摸板」。",
                L"GestureDuo", MB_ICONINFORMATION);
}
bool needsPadNotice() { return padOn && !padNoticeSeen; }
HRESULT CALLBACK dismissTestNotice(HWND dlg, UINT event, WPARAM, LPARAM,
                                   LONG_PTR) {
  if (event == TDN_CREATED)
    PostMessageW(dlg, TDM_CLICK_BUTTON, IDCANCEL, 0);
  return S_OK;
}
void firstTouchNotice() {
  if (!needsPadNotice() || smoke)
    return;
  TASKDIALOG_BUTTON buttons[] = {{101, L"打开触摸板设置"},
                                 {IDCANCEL, L"稍后再说"}};
  TASKDIALOGCONFIG cfg{};
  if (testing)
    cfg.pfCallback = dismissTestNotice;
  cfg.cbSize = sizeof(cfg);
  cfg.hwndParent = win;
  cfg.dwFlags = TDF_POSITION_RELATIVE_TO_WINDOW | TDF_ALLOW_DIALOG_CANCELLATION;
  cfg.pszWindowTitle = L"GestureDuo";
  cfg.pszMainInstruction = L"避免三指和四指手势重复触发";
  cfg.pszContent =
      L"如果你打算用 GestureDuo 接管这些手势，建议在 Windows "
      L"触摸板设置中，将对应的“滑动”和“点击”设为“无”。\n\n保留双指"
      L"滚动和缩放即可。你也可以稍后在设置面板中打开 Windows 触摸板设置。";
  cfg.cButtons = 2;
  cfg.pButtons = buttons;
  cfg.nDefaultButton = IDCANCEL;
  int choice = 0;
  editing = true;
  auto result = TaskDialogIndirect(&cfg, &choice, nullptr, nullptr);
  editing = false;
  if (FAILED(result)) {
    message = L"请在设置面板中检查 Windows 触摸板设置";
    redraw();
    return;
  }
  padNoticeSeen = true;
  persist();
  if (choice == 101 && !testing)
    openTouchSettings();
}
void prefs::act(int item) {
  if (mode || editing)
    return;
  switch (item) {
  case Close:
    hide();
    return;
  case Pause:
    paused = !paused;
    message.clear();
    break;
  case Execute:
    if (preview && !testing) {
      editing = true;
      int choice =
          MessageBoxW(win,
                      L"启用后，手势会直接执行快捷键、关闭窗口等操作。\\n\\n如"
                      L"有其他手势软件正在运行，请先关闭，避免重复触发。",
                      L"识别手势后执行动作", MB_OKCANCEL | MB_DEFBUTTON2);
      editing = false;
      if (choice != IDOK)
        return;
    }
    preview = !preview;
    message.clear();
    persist();
    break;
  case Auto:
  case Light:
  case Dark:
    theme = item - Auto;
    applyTheme();
    persist();
    break;
  case Trace:
    traceOn = !traceOn;
    if (!traceOn)
      inkLayer.hide();
    persist();
    break;
  case Feedback:
    feedback = !feedback;
    if (!feedback) {
      KillTimer(win, 2);
      noticeLayer.hide();
    }
    persist();
    break;
  case Free:
  case Radial:
    radial = item == Radial;
    message.clear();
    persist();
    break;
  case Startup:
    editing = true;
    login::toggle(win, testing);
    editing = false;
    break;
  case Exclude:
    begin(4, -1, 4);
    break;
  case Windows:
    openTouchSettings();
    break;
  case Export: {
    if (testing)
      break;
    wchar_t path[MAX_PATH] = L"GestureDuo-backup.json";
    OPENFILENAMEW ofn{sizeof(ofn)};
    ofn.hwndOwner = win;
    ofn.lpstrFilter = L"GestureDuo 配置文件 (*.json)\0*.json\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"json";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    editing = true;
    bool picked = GetSaveFileNameW(&ofn) != 0;
    editing = false;
    if (!picked)
      break;
    auto s = encode();
    string buf(s.size() * 4, 0);
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), int(s.size()), buf.data(),
                                int(buf.size()), 0, 0);
    auto f = _wfopen(path, L"wb");
    bool ok = f && fwrite(buf.data(), 1, n, f) == size_t(n);
    if (f && fclose(f) != 0)
      ok = false;
    notifyUser(ok ? L"配置已导出" : L"导出配置失败");
    if (!ok)
      MessageBoxW(win, L"无法写入导出文件，请检查目标文件夹的写入权限。",
                  L"导出失败", MB_ICONERROR);
    break;
  }
  case Import: {
    if (testing)
      break;
    wchar_t path[MAX_PATH]{};
    OPENFILENAMEW ofn{sizeof(ofn)};
    ofn.hwndOwner = win;
    ofn.lpstrFilter = L"GestureDuo 配置文件 (*.json)\0*.json\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    editing = true;
    bool picked = GetOpenFileNameW(&ofn) != 0;
    editing = false;
    if (!picked)
      break;
    auto f = _wfopen(path, L"rb");
    if (!f) {
      MessageBoxW(win, L"无法读取所选配置文件。", L"导入失败", MB_ICONERROR);
      break;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    rewind(f);
    string raw;
    if (sz > 0 && sz <= 16 * 1024 * 1024) {
      raw.resize(sz);
      if (fread(raw.data(), 1, sz, f) != size_t(sz))
        raw.clear();
    }
    fclose(f);
    if (raw.size() >= 3 && (unsigned char)raw[0] == 0xEF &&
        (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF)
      raw.erase(0, 3);
    int wlen = raw.empty() ? 0
                           : MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                                 raw.data(), int(raw.size()),
                                                 nullptr, 0);
    wstring text;
    if (wlen > 0) {
      text.resize(wlen);
      MultiByteToWideChar(CP_UTF8, 0, raw.data(), int(raw.size()), text.data(),
                          wlen);
    }
    bool valid = false;
    try {
      if (!text.empty()) {
        auto parsed = mouse::Parser{text}.parse();
        valid = parsed.obj.count(L"actions") > 0;
      }
    } catch (...) {
      valid = false;
    }
    if (!valid) {
      MessageBoxW(win,
                  L"所选文件不是有效的 GestureDuo JSON 配置文件，当前设置未被修改。",
                  L"导入失败", MB_ICONWARNING);
      break;
    }
    editing = true;
    int confirm = MessageBoxW(
        win,
        L"导入将覆盖当前所有的手势动作、轮盘布局与屏幕四角设置。\n\n确定继续导入吗？",
        L"确认导入配置", MB_OKCANCEL | MB_ICONQUESTION | MB_DEFBUTTON2);
    editing = false;
    if (confirm != IDOK)
      break;
    auto backup = encode();
    try {
      load(text);
    } catch (...) {
      load(backup);
      MessageBoxW(win, L"配置文件解析异常，已自动恢复原设置。", L"导入失败",
                  MB_ICONERROR);
      break;
    }
    cornerBaseline = cornerEdit = corners;
    selected = offset = 0;
    uiAnim.snap();
    applyTheme();
    persist();
    notifyUser(L"配置已导入");
    break;
  }
  case GitHub:
    if (!testing)
      ShellExecuteW(win, L"open", L"https://github.com/say007go/GestureDuo",
                    nullptr, nullptr, SW_SHOWNORMAL);
    break;
  case Author: {
    const wchar_t *wechat = L"say007go";
    if (!testing && OpenClipboard(win)) {
      EmptyClipboard();
      size_t bytes = (wcslen(wechat) + 1) * sizeof(wchar_t);
      if (HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes)) {
        memcpy(GlobalLock(mem), wechat, bytes);
        GlobalUnlock(mem);
        SetClipboardData(CF_UNICODETEXT, mem);
      }
      CloseClipboard();
    }
    notifyUser(L"已复制微信号：say007go");
    break;
  }
  case Quit:
    DestroyWindow(win);
    return;
  }
  redraw();
}
void trayActions() {
  trayMenu = true;
  int c = menu({L"打开 GestureDuo", paused ? L"恢复手势识别" : L"暂停手势识别",
                preview ? L"识别后执行动作" : L"仅识别，不执行动作", L"设置…",
                L"退出 GestureDuo"});
  trayMenu = false;
  if (c == 1 || c == 4) {
    ShowWindow(win, SW_RESTORE);
    SetForegroundWindow(win);
    if (c == 4)
      prefs::show();
    else if (prefs::open)
      prefs::hide();
  }
  if (c == 2)
    prefs::act(prefs::Pause);
  if (c == 3)
    prefs::act(prefs::Execute);
  if (c == 5)
    prefs::act(prefs::Quit);
}
int hit(int x, int y) {
  int j = (y - 126) / rowHeight() + offset;
  return x >= 24 && x < W - 24 && y >= 126 && y < ybottom() &&
                 j < int(visible.size())
             ? visible[j]
             : -1;
}
namespace rowDrag {
bool canReorder() {
  return !mode && !wheelPage && !cornerPage && !prefs::open &&
         visible.size() == rows.size() && rows.size() > 1;
}
int gapAt(int y) {
  const int rh = rowHeight();
  int gap = int(roundf((y - 126.f + uiAnim.scrollY) / max(1, rh)));
  return clamp(gap, 0, int(rows.size()));
}
void cancel() {
  if (from < 0)
    return;
  from = target = -1;
  active = false;
  if (win)
    KillTimer(win, scrollTimer);
  if (GetCapture() == win)
    ReleaseCapture();
  redraw();
}
void moveRow(int src, int dst) {
  if (src < 0 || src >= int(rows.size()) || dst < 0 || dst > int(rows.size()))
    return;
  if (dst == src || dst == src + 1)
    return;
  Action item = std::move(rows[src]);
  rows.erase(rows.begin() + src);
  int pos = dst > src ? dst - 1 : dst;
  rows.insert(rows.begin() + pos, std::move(item));
  selected = pos;
  persist();
}
void autoScroll() {
  if (!active || from < 0) {
    if (win)
      KillTimer(win, scrollTimer);
    return;
  }
  int end = ybottom();
  int maxOff = max(0, int(visible.size()) - countRows());
  int dir = pt.y < 148 ? -1 : pt.y > end - 22 ? 1 : 0;
  if (!dir || (dir < 0 && offset <= 0) || (dir > 0 && offset >= maxOff))
    return;
  offset = clamp(offset + dir, 0, maxOff);
  uiAnim.scrollY = float(offset * rowHeight());
  target = gapAt(pt.y);
  redraw();
}
} // namespace rowDrag
void click(int x, int y, bool right) {
  if (mode == iconMode) {
    iconClick(x, y);
    return;
  }
  if (mode == libraryMode) {
    if (!right)
      libraryClick(x, y);
    return;
  }
  if (mode == scopeMode) {
    if (!right)
      clickScope(x, y);
    return;
  }
  if (prefs::open && !mode) {
    if (right)
      return;
    prefs::Layout layout;
    if (x < layout.left)
      prefs::hide();
    else
      prefs::act(layout.hit(x, y));
    return;
  }
  if (!mode && !right && x >= W - 66 && y >= 25 && y <= 64) {
    prefs::show();
    return;
  }
  SetFocus(win);
  if (mode) {
    int a = x - W / 2 + 230, b = y - H / 2 + 125;
    if (b >= 190 && b <= 226) {
      if (mode == 4 && field == 4 && a >= 26 && a <= 136) {
        startPick(editBox);
        return;
      }
      if (a >= 222 && a <= 320)
        closeEditor();
      else if (a >= 332 && a <= 432)
        commit();
      else if (a >= 26 && a <= 154 && mode == 3 && selected < 0) {
        auto temp = draft;
        begin(4, -1, 1);
        draft = temp;
      } else if (a >= 26 && a <= 138 && mode <= 2) {
        if (mode == 1) {
          draft.mouse = Stroke{};
        } else
          draft.pad.clear();
        redraw();
      }
    }
    return;
  }
  if (y > H - 53) {
    if (x > W - 286 && x < W - 172)
      mouseOn = !mouseOn;
    else if (x > W - 165)
      padOn = !padOn;
    else {
      prefs::show();
      return;
    }
    persist();
    firstTouchNotice();
    return;
  }
  if (y >= 20 && y <= 68) {
    if (x >= 184 && x < 376) {
      if (cornerPage && cornerEdit != cornerBaseline && !testing) {
        editing = true;
        int k = MessageBoxW(win, L"保存屏幕四角快捷键的更改？", L"GestureDuo",
                            MB_YESNOCANCEL);
        editing = false;
        if (k == IDCANCEL)
          return;
        if (k == IDYES)
          finishCorners();
      }
      cornerPage = false;
      captureCorner = -1;
      ShowWindow(searchBox, SW_SHOW);
      goPage(x >= 280);
      uiAnim.kick();
      redraw();
    } else if (x >= 382 && x < 512 && !cornerPage) {
      if (wheelPage)
        goPage(false);
      openCorners();
      uiAnim.kick();
    } else if (!wheelPage && !cornerPage && x >= W - 190)
      openLibrary();
    else if (!wheelPage && !cornerPage && x >= 524)
      SetFocus(searchBox);
    return;
  }
  if (cornerPage) {
    if (!right)
      editCorner(x, y);
    return;
  }
  if (wheelPage) {
    if (!right)
      wheelClick(x, y);
    return;
  }
  int i = hit(x, y);
  if (i < 0)
    return;
  selected = i;
  redraw();
  if (!right && x < col(0) + 27) {
    showIcons(i);
    return;
  }
  int c = right ? 5 : cellAt(x);
  switch (c) {
  case 0:
    begin(4, i);
    break;
  case 1:
    begin(1, i);
    break;
  case 2:
    begin(2, i);
    break;
  case 3:
    more(i, true);
    break;
  case 4:
    openScope(i);
    break;
  default:
    more(i);
  }
}
void render(HDC dc, bool snapshot = false) {
  RECT r;
  GetClientRect(win, &r);
  if (!r.right || !r.bottom)
    return;
  if (!surface.prepare(dc, r.right, r.bottom))
    return;
  HDC mem = surface.dc;
  auto bmp = surface.bitmap;
  auto old = surface.previous;
  if (!d2d::ensureDC(mem, r.right, r.bottom))
    return;
  auto *rt = d2d::dcRT;
  rt->SetTextAntialiasMode(snapshot ? D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE
                                    : D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
  rt->BeginDraw();
  rt->SetTransform(D2D1::Matrix3x2F::Identity());
  Canvas{rt, d2d::dcBrush, 0, INT_MAX, 0, snapshot}.paint();
  if (FAILED(rt->EndDraw())) {
    d2d::shutdown();
    InvalidateRect(win, nullptr, FALSE);
    return;
  }
  surface.full = false;
  surface.patches.clear();
  BitBlt(dc, 0, 0, r.right, r.bottom, mem, 0, 0, SRCCOPY);
  if (snapshot) {
    RECT sr;
    GetWindowRect(searchBox, &sr);
    POINT pt{sr.left, sr.top};
    ScreenToClient(win, &pt);
    SaveDC(mem);
    SetViewportOrgEx(mem, pt.x, pt.y, nullptr);
    if (!mode && !prefs::open && !cornerPage)
      SendMessageW(searchBox, WM_PRINTCLIENT, (WPARAM)mem,
                   PRF_CLIENT | PRF_ERASEBKGND);
    RestoreDC(mem, -1);
    if (mode == scopeMode || mode == libraryMode) {
      {
        HWND e = editBox;
        RECT rr;
        GetWindowRect(e, &rr);
        POINT pos{rr.left, rr.top};
        ScreenToClient(win, &pos);
        SaveDC(mem);
        SetViewportOrgEx(mem, pos.x, pos.y, nullptr);
        SendMessageW(e, WM_PRINTCLIENT, (WPARAM)mem,
                     PRF_CLIENT | PRF_ERASEBKGND);
        RestoreDC(mem, -1);
      }
    }
    SelectObject(mem, old);
    BITMAPINFO bi{};
    auto &info = bi.bmiHeader;
    info.biSize = 40;
    info.biWidth = r.right;
    info.biHeight = r.bottom;
    info.biPlanes = 1;
    info.biBitCount = 32;
    vector<BYTE> pixels(r.right * r.bottom * 4);
    GetDIBits(mem, bmp, 0, r.bottom, pixels.data(), &bi, DIB_RGB_COLORS);
    BITMAPFILEHEADER fh{0x4d42, DWORD(54 + pixels.size()), 0, 0, 54};
    FILE *ff = fopen(
        scale > 1.4f ? (cornerPage ? "corners-150.bmp" : "wheel-150.bmp")
        : mode == libraryMode ? (dark ? "presets-dark.bmp" : "presets.bmp")
        : mode == iconMode    ? (dark ? "icons-dark.bmp" : "icons.bmp")
        : wheelPage && !prefs::open ? (dark ? "wheel-dark.bmp" : "wheel.bmp")
        : prefs::open               ? (dark ? "panel-dark.bmp" : "panel.bmp")
        : mode == scopeMode         ? (dark ? "scope-dark.bmp" : "scope.bmp")
        : cornerPage ? (dark ? "corners-dark.bmp" : "corners.bmp")
        : dark       ? "settings-dark.bmp"
                     : "settings.bmp",
        "wb");
    if (ff) {
      fwrite(&fh, 14, 1, ff);
      fwrite(&info, 40, 1, ff);
      fwrite(pixels.data(), 1, pixels.size(), ff);
      fclose(ff);
    }
    SelectObject(mem, bmp);
  }
}
#include "pointer_input.hpp"
LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM l) {
  pointerInput::Sync sync{m};
  if (m == pointerInput::wake) {
    pointerInput::consume();
    return 0;
  }
  if (m == pointerInput::cancelFocus) {
    KillTimer(win, focusTimer);
    return 0;
  }
  if (m == WM_MEASUREITEM && !a) {
    auto mi = (MEASUREITEMSTRUCT *)l;
    if (mi->CtlType == ODT_MENU && mi->itemData) {
      auto text = (const wchar_t *)mi->itemData;
      mi->itemHeight = UINT(35 * scale);
      mi->itemWidth =
          UINT(scale * clamp(42 + int(wcslen(text)) * 14, 178, 520));
      return TRUE;
    }
  }
  if (m == WM_DRAWITEM && !a) {
    auto di = (DRAWITEMSTRUCT *)l;
    if (di->CtlType == ODT_MENU && di->itemData) {
      HDC dc = di->hDC;
      SaveDC(dc);
      RECT r = di->rcItem;
      FillRect(dc, &r, inputBrush);
      if (di->itemState & ODS_SELECTED) {
        InflateRect(&r, -3, -2);
        auto sel = CreateSolidBrush(RGB(56, 65, 78));
        FillRect(dc, &r, sel);
        DeleteObject(sel);
      }
      r = di->rcItem;
      r.left += int(14 * scale);
      r.right -= int(10 * scale);
      SelectObject(dc, (HFONT)SendMessageW(searchBox, WM_GETFONT, 0, 0));
      SetBkMode(dc, TRANSPARENT);
      SetTextColor(dc, RGB(239, 243, 249));
      DrawTextW(dc, (const wchar_t *)di->itemData, -1, &r,
                DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
      RestoreDC(dc, -1);
      return TRUE;
    }
  }
  if (m == radialUI::update) {
    if (!radialUI::tracking) {
      radialUI::dismiss();
      return 0;
    }
    if (radialUI::cancelled) {
      radialUI::queued = false;
      radialUI::layer.hide();
      KillTimer(w, radialUI::tick);
      return 0;
    }
    if (!radialUI::layer.dc) {
      KillTimer(win, 2);
      noticeLayer.hide();
      radialUI::draw();
      if (!radialUI::cancelled && !SetTimer(w, radialUI::tick, 16, nullptr)) {
        radialUI::cancelled = true;
        radialUI::layer.hide();
      }
    }
    return 0;
  }
  if (m == WM_INPUT && !testing && !smoke) {
    if ((padOn && !paused && !mode && !editing) || mode == 2)
      input(w, (HRAWINPUT)l);
    else {
      tracks.clear();
      reader.needed = 0;
      reader.pending.clear();
      released = false;
    }
  }
  if (m == WM_SETTINGCHANGE && win && theme == 0) {
    applyTheme();
    redraw();
    return 0;
  }
  if (m == WM_DISPLAYCHANGE || m == WM_DPICHANGED ||
      (m == WM_POWERBROADCAST && a == PBT_APMRESUMEAUTOMATIC)) {
    radialUI::cancelled = true;
    radialUI::layer.hide();
    updateScreens();
    return 0;
  }
  if (m == cornerMessage) {
    performCorner(int(a), reinterpret_cast<HWND>(l));
    return 0;
  }
  if (m == WM_SETCURSOR && LOWORD(l) == HTCLIENT && !mode) {
    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(win, &pt);
    int x = pt.x / scale, y = pt.y / scale;
    if (prefs::open) {
      int item = prefs::Layout{}.hit(x, y);
      if (item >= 0) {
        SetCursor(LoadCursorW(nullptr, IDC_HAND));
        return TRUE;
      }
    } else if ((x >= 184 && x <= 512 && y >= 20 && y <= 68) ||
               (!wheelPage && !cornerPage && x >= W - 190 && x < W - 78 &&
                y >= 25 && y <= 64) ||
               (x >= W - 66 && x < W - 26 && y >= 25 && y <= 64) ||
               (wheelPage && (diskHit(x, y) >= 0 || listHit(x, y) >= 0)) ||
               (cornerPage && CornerLayout{}.corner(x, y) >= 0)) {
      SetCursor(LoadCursorW(nullptr, IDC_HAND));
      return TRUE;
    }
  }
  if (m == WM_NCHITTEST) {
    auto hitArea = DefWindowProcW(w, m, a, l);
    if (hitArea != HTCLIENT || mode || prefs::open)
      return hitArea;
    POINT pos{GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    ScreenToClient(w, &pos);
    if (pos.y < 84 * scale &&
        (pos.x < 178 * scale || pos.y < 20 * scale || pos.y > 69 * scale))
      return HTCAPTION;
    return HTCLIENT;
  }
  if (m == WM_COMMAND && (HWND(l) == searchBox || HWND(l) == editBox) &&
      (HIWORD(a) == EN_SETFOCUS || HIWORD(a) == EN_KILLFOCUS))
    redraw();
  if (m == WM_COMMAND && mode == scopeMode && HIWORD(a) == EN_CHANGE) {
    scopeError.clear();
    redraw();
  }
  if (m == WM_COMMAND && HWND(l) == editBox && mode == libraryMode &&
      HIWORD(a) == EN_CHANGE) {
    filterLibrary();
    redraw();
    return 0;
  }
  if (m == WM_MOUSEMOVE) {
    mouseX = GET_X_LPARAM(l) / scale;
    mouseY = GET_Y_LPARAM(l) / scale;
    if ((mode && mode != iconMode) || cornerPage)
      InvalidateRect(win, nullptr, FALSE);
  }
  if (m == WM_LBUTTONDOWN) {
    mouseX = GET_X_LPARAM(l) / scale;
    mouseY = GET_Y_LPARAM(l) / scale;
    mouseDown = true;
    InvalidateRect(win, nullptr, FALSE);
  }
  if (m == WM_LBUTTONUP || m == WM_CAPTURECHANGED) {
    if (mouseDown) {
      mouseDown = false;
      InvalidateRect(win, nullptr, FALSE);
    }
  }
  if (m == WM_MOUSELEAVE) {
    mouseX = mouseY = -1000.f;
    mouseDown = false;
    if (hover == -1 && prefs::hover == -1) {
      InvalidateRect(win, nullptr, FALSE);
      return 0;
    }
    prefs::hover = -1;
    hover = -1;
    redraw();
    return 0;
  }
  if (m == WM_GETMINMAXINFO) {
    ((MINMAXINFO *)l)->ptMinTrackSize = {LONG(860 * scale), LONG(490 * scale)};
    return 0;
  }
  if ((m == WM_SIZE && a == SIZE_MINIMIZED) || (m == WM_SHOWWINDOW && !a))
    discardUI();
  if (m == WM_SIZE && searchBox && a != SIZE_MINIMIZED) {
    arrange();
    return 0;
  }
  if (m == WM_COMMAND && HWND(l) == searchBox && HIWORD(a) == EN_CHANGE) {
    offset = 0;
    refresh();
    return 0;
  }
  if (m == WM_PAINT) {
    PAINTSTRUCT ps;
    auto dc = BeginPaint(w, &ps);
    if (win && IsWindowVisible(win) && !IsIconic(win))
      render(dc);
    EndPaint(w, &ps);
    return 0;
  }
  if (m == WM_CTLCOLOREDIT) {
    SetTextColor((HDC)a, dark ? RGB(244, 246, 250) : RGB(32, 38, 49));
    SetBkColor((HDC)a, dark ? RGB(38, 42, 48) : RGB(255, 255, 255));
    return (LRESULT)inputBrush;
  }
  if (m == WM_ERASEBKGND)
    return 1;
  static UINT restart = RegisterWindowMessageW(L"TaskbarCreated");
  if (m == restart && tray.hWnd && !testing) {
    Shell_NotifyIconW(NIM_ADD, &tray);
    return 0;
  }
  if (m == TRAY) {
    if (l == WM_LBUTTONUP) {
      ShowWindow(w, SW_RESTORE);
      SetForegroundWindow(w);
    }
    if (l == WM_RBUTTONUP && !mode)
      trayActions();
    return 0;
  }
  if (m == WM_APP + 7) {
    POINT p;
    GetCursorPos(&p);
    ScreenToClient(win, &p);
    click(p.x / scale, p.y / scale, true);
    return 0;
  }
  if (m == INK_UPDATE) {
    if (!held || rolled || !traceOn || path.size() < 2) {
      paintInk();
      return 0;
    }
    if (!inkLayer.dc) {
      KillTimer(win, 2);
      noticeLayer.hide();
      paintInk();
    } else if (!SetTimer(win, INK_TICK, 16, nullptr))
      paintInk();
    return 0;
  }
  if (m == RELEASED) {
    drain();
    return 0;
  }
  if (m == WM_SHOWWINDOW && a && needsPadNotice() && !testing && !smoke)
    PostMessageW(win, WM_APP + 28, 0, 0);
  if (m == WM_APP + 28) {
    if (IsWindowVisible(win) && !mode && !editing)
      firstTouchNotice();
    return 0;
  }
  if (m == WM_TIMER) {
    if (a == graphicsIdle) {
      KillTimer(w, graphicsIdle);
      if ((!IsWindowVisible(w) || IsIconic(w)) && !radialUI::layer.dc &&
          !inkLayer.dc && !noticeLayer.dc && !radialUI::tracking)
        discardUI();
      else if (radialUI::tracking)
        scheduleGraphicsRelease();
      return 0;
    }
    if (a == animTimer) {
      uiAnim.tick();
      return 0;
    }
    if (a == cornerRetry) {
      KillTimer(w, a);
      int slot = waitingCorner;
      waitingCorner = -1;
      if (trigger.latched)
        performCorner(slot, nullptr, true);
      return 0;
    }
    if (a == radialUI::tick) {
      radialUI::poll();
      return 0;
    }
    if (a == rowDrag::scrollTimer) {
      rowDrag::autoScroll();
      return 0;
    }
    if (a == 21) {
      if (Shell_NotifyIconW(NIM_ADD, &tray) ||
          Shell_NotifyIconW(NIM_MODIFY, &tray))
        KillTimer(w, 21);
      return 0;
    }
    if (a == 22 && smoke) {
      KillTimer(w, 22);
      DestroyWindow(w);
      return 0;
    }
    if (a == focusTimer) {
      finishKeys();
      return 0;
    }
    KillTimer(w, a);
    if (a == INK_TICK) {
      paintInk();
      return 0;
    }
    if (a == 3) {
      if (IsIconic(minimizing))
        minNotice(true);
      else if (IsWindow(minimizing) && minimizing == GetForegroundWindow() &&
               ShowWindowAsync(minimizing, SW_MINIMIZE)) {
        SetTimer(w, 4, 350, nullptr);
      } else
        minNotice(false);
      return 0;
    }
    if (a == 4) {
      minNotice(IsIconic(minimizing));
      return 0;
    }
    noticeLayer.hide();
    return 0;
  }
  if (prefs::open && !mode) {
    if (m == WM_MOUSEWHEEL || m == WM_LBUTTONDOWN)
      return 0;
    if (m == WM_MOUSEMOVE) {
      TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, w, 0};
      TrackMouseEvent(&track);
      int item =
          prefs::Layout{}.hit(GET_X_LPARAM(l) / scale, GET_Y_LPARAM(l) / scale);
      if (prefs::hover != item) {
        auto l = prefs::Layout{};
        for (int v : {prefs::hover, item})
          if (v >= 0) {
            auto r = l.area(v);
            invalidateArea(r.x - 2, r.y - 2, r.w + 4, r.h + 4);
          }
        prefs::hover = item;
      }
      return 0;
    }
  }
  if (m == WM_MOUSEMOVE && mode == iconMode) {
    int i = IconRect{}.at(GET_X_LPARAM(l) / scale, GET_Y_LPARAM(l) / scale);
    if (i != iconHot) {
      IconRect a;
      for (int k : {iconHot, i})
        if (k >= 0)
          invalidateArea(a.x + 16 + k % 8 * a.step, a.y + 48 + k / 8 * a.step,
                         a.step, a.step);
      iconHot = i;
    }
    return 0;
  }
  if (m == WM_MOUSEWHEEL && mode == iconMode)
    return 0;
  if (m == WM_MOUSEWHEEL && mode == libraryMode) {
    libOffset = clamp(libOffset - (GET_WHEEL_DELTA_WPARAM(a) > 0 ? 2 : -2), 0,
                      max(0, int(optionsShown.size()) - CatalogRect{}.count));
    redraw();
    return 0;
  }
  if (wheelPage && !mode && !prefs::open &&
      (m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || m == WM_MOUSEMOVE ||
       m == WM_CAPTURECHANGED)) {
    int x = GET_X_LPARAM(l) / scale, y = GET_Y_LPARAM(l) / scale;
    if ((m == WM_CAPTURECHANGED || dragFrom >= 0 || (y >= 80 && y < H - 53)) &&
        wheelDrag(m, x, y))
      return 0;
  }
  if (cornerPage && !mode &&
      (m == WM_MOUSEWHEEL || m == WM_MOUSEMOVE || m == WM_LBUTTONDOWN))
    return 0;
  static int remainder = 0, scrollGrab = -1;
  if (m == WM_LBUTTONDOWN && !mode && !wheelPage &&
      GET_X_LPARAM(l) / scale >= W - 24 && int(visible.size()) > countRows() &&
      GET_Y_LPARAM(l) / scale >= 126 && GET_Y_LPARAM(l) / scale <= ybottom()) {
    int pos = GET_Y_LPARAM(l) / scale - 126;
    float step = (ybottom() - 126.f) / visible.size();
    if (pos < offset * step || pos > (offset + countRows()) * step) {
      offset = int(pos / step) - countRows() / 2;
      refresh();
    }
    scrollGrab = pos - round(offset * step);
    scrollGrab = max(0, scrollGrab);
    SetCapture(w);
    return 0;
  }
  if (m == WM_CAPTURECHANGED) {
    scrollGrab = -1;
    if (rowDrag::from >= 0)
      rowDrag::cancel();
  }
  if (scrollGrab >= 0 && m == WM_LBUTTONUP) {
    scrollGrab = -1;
    ReleaseCapture();
    return 0;
  }
  if (scrollGrab >= 0 && m == WM_MOUSEMOVE) {
    offset = round((GET_Y_LPARAM(l) / scale - 126 - scrollGrab) *
                   visible.size() / (ybottom() - 126.f));
    refresh();
    return 0;
  }
  if (m == WM_LBUTTONDOWN && rowDrag::canReorder()) {
    int x = GET_X_LPARAM(l) / scale, y = GET_Y_LPARAM(l) / scale;
    int i = hit(x, y);
    if (i >= 0) {
      rowDrag::from = i;
      rowDrag::target = i;
      rowDrag::start = rowDrag::pt = {x, y};
      rowDrag::active = false;
      SetCapture(w);
      return 0;
    }
  }
  if (rowDrag::from >= 0 && m == WM_MOUSEMOVE) {
    int x = GET_X_LPARAM(l) / scale, y = GET_Y_LPARAM(l) / scale;
    rowDrag::pt = {x, y};
    if (!rowDrag::active &&
        hypot(x - rowDrag::start.x, y - rowDrag::start.y) >= 6) {
      rowDrag::active = true;
      hover = hotCell = -1;
      hoverIcon = false;
      SetTimer(w, rowDrag::scrollTimer, 45, nullptr);
    }
    if (rowDrag::active) {
      rowDrag::target = rowDrag::gapAt(y);
      redraw();
    }
    return 0;
  }
  if (rowDrag::from >= 0 && m == WM_LBUTTONUP) {
    int x = GET_X_LPARAM(l) / scale, y = GET_Y_LPARAM(l) / scale;
    int from = rowDrag::from, target = rowDrag::target;
    bool moved = rowDrag::active;
    rowDrag::from = rowDrag::target = -1;
    rowDrag::active = false;
    KillTimer(w, rowDrag::scrollTimer);
    if (GetCapture() == w)
      ReleaseCapture();
    if (!moved)
      click(x, y, false);
    else {
      rowDrag::moveRow(from, target);
      redraw();
    }
    return 0;
  }
  if (m == WM_MOUSEWHEEL && !mode) {
    int oldOffset = offset;
    remainder += GET_WHEEL_DELTA_WPARAM(a);
    offset -= remainder / 60;
    remainder %= 60;
    offset = clamp(offset, 0,
                   max(0, int(visible.size()) -
                              (wheelPage ? WheelRect{}.n : countRows())));
    if (offset != oldOffset) {
      hover = hotCell = -1;
      uiAnim.kick();
      if (wheelPage) {
        WheelRect a;
        invalidateArea(a.x, a.list - 1, a.side, H - a.list - 116);
      } else
        invalidateArea(23, 124, W - 28, H - 125);
    }
    return 0;
  }
  if (m == WM_MOUSEMOVE && !mode) {
    TRACKMOUSEEVENT track{sizeof(track), TME_LEAVE, w, 0};
    TrackMouseEvent(&track);
    int x = GET_X_LPARAM(l) / scale, y = GET_Y_LPARAM(l) / scale;
    int i = (x >= W - 66 && x < W - 26 && y >= 25 && y <= 64) ? -2 : hit(x, y);
    if (y >= 25 && y <= 64) {
      if (x >= 382 && x < 512)
        i = -3;
      if (!wheelPage && x >= W - 190 && x < W - 78)
        i = -4;
    }
    int cell = cellAt(x);
    bool onIcon = i >= 0 && x < col(0) + 27;
    if (i != hover || cell != hotCell || onIcon != hoverIcon) {
      hoverIcon = onIcon;
      int prior = hover;
      hotCell = cell;
      hover = i;
      auto mark = [](int item) {
        if (item < 0) {
          if (item != -1)
            invalidateArea(0, 0, W, 82);
          return;
        }
        int index =
            int(find(visible.begin(), visible.end(), item) - visible.begin()) -
            offset;
        if (index >= 0 && index < countRows())
          invalidateArea(24, 124 + index * rowHeight(), W - 48,
                         rowHeight() + 4);
      };
      mark(prior);
      mark(i);
      invalidateArea(180, H - 50, W - 470, 48);
    }
    return 0;
  }
  if (m == WM_LBUTTONDBLCLK && mode == libraryMode) {
    libraryClick(GET_X_LPARAM(l) / scale, GET_Y_LPARAM(l) / scale, true);
    return 0;
  }
  if (m == WM_LBUTTONUP || m == WM_RBUTTONUP) {
    click(GET_X_LPARAM(l) / scale, GET_Y_LPARAM(l) / scale, m == WM_RBUTTONUP);
    return 0;
  }
  if (m == WM_CLOSE) {
    if (mode)
      closeEditor();
    else {
      if (prefs::open)
        prefs::hide();
      ShowWindow(w, SW_HIDE);
    }
    return 0;
  }
  if (m == WM_SHOWWINDOW && a && smoke) {
    PostQuitMessage(43);
    return 0;
  }
  if (m == WM_DESTROY) {
    discardUI();
    if (pickWindow)
      DestroyWindow(pickWindow);
    if (inputBrush)
      DeleteObject(inputBrush);
    pointerInput::stop();
    radialUI::layer.close();
    inkLayer.close();
    noticeLayer.close();
    KillTimer(win, graphicsIdle);
    if (!testing)
      Shell_NotifyIconW(NIM_DELETE, &tray);
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(w, m, a, l);
}
bool key(MSG &msg) {
  if (pickInput)
    return false;
  int k = msg.wParam;
  if (msg.message != WM_KEYDOWN && msg.message != WM_SYSKEYDOWN)
    return false;
  if (mode == iconMode || mode == libraryMode)
    return extraKeys(k);
  if (radialUI::tracking && k == VK_ESCAPE) {
    radialUI::cancelled = true;
    radialUI::layer.hide();
    return true;
  }
  if (rowDrag::from >= 0 && k == VK_ESCAPE) {
    rowDrag::cancel();
    return true;
  }
  if (prefs::open && !mode) {
    if (k == VK_ESCAPE) {
      prefs::hide();
      return true;
    }
    if (k == VK_TAB || k == VK_DOWN || k == VK_UP || k == VK_LEFT ||
        k == VK_RIGHT) {
      bool prev = k == VK_UP || k == VK_LEFT ||
                  (k == VK_TAB && GetKeyState(VK_SHIFT) < 0);
      prefs::focus =
          prefs::focus < 0
              ? (prev ? prefs::Count - 1 : 0)
              : (prefs::focus + (prev ? -1 : 1) + prefs::Count) % prefs::Count;
      redraw();
      return true;
    }
    if (k == VK_SPACE || k == VK_RETURN) {
      if (prefs::focus >= 0 && !(msg.lParam & (1L << 30)))
        prefs::act(prefs::focus);
      return true;
    }
    return msg.message == WM_KEYDOWN;
  }
  if (!mode && captureCorner < 0 && (GetKeyState(VK_CONTROL) & 0x8000) &&
      k >= 49 && k <= 51) {
    click(k == 49 ? 210 : k == 50 ? 316 : 420, 44, false);
    return true;
  }
  if (cornerPage && !mode)
    return cornerKey(k);
  if (!mode && GetFocus() == win) {
    if (k == VK_INSERT && !wheelPage) {
      openLibrary();
      return true;
    }
    if (wheelPage) {
      if (k == VK_DELETE) {
        bindSlot(wheelSlot, 0);
        return true;
      }
      if (k == VK_LEFT || k == VK_RIGHT) {
        wheelSlot =
            wheelSlot / 8 * 8 + (wheelSlot + (k == VK_LEFT ? 7 : 1)) % 8;
        redraw();
        return true;
      }
      if (k == VK_UP || k == VK_DOWN) {
        wheelSlot = (wheelSlot + (k == VK_UP ? 16 : 8)) % 24;
        redraw();
        return true;
      }
    } else if (k == VK_UP || k == VK_DOWN) {
      if (!visible.empty()) {
        int i = int(find(visible.begin(), visible.end(), selected) -
                    visible.begin());
        i = clamp(i + (k == VK_UP ? -1 : 1), 0, int(visible.size()) - 1);
        selected = visible[i];
        offset = clamp(offset, max(0, i - countRows() + 1), i);
        redraw();
      }
      return true;
    } else if (selected >= 0 && selected < int(rows.size()) &&
               find(visible.begin(), visible.end(), selected) !=
                   visible.end()) {
      if (k == VK_F2) {
        begin(4, selected);
        return true;
      }
      if (k == 'I') {
        showIcons(selected);
        return true;
      }
    }
  }
  if (!mode && wheelPage && GetFocus() == searchBox && k == VK_RETURN &&
      visible.size() == 1) {
    bindSlot(wheelSlot, rows[visible[0]].id);
    return true;
  }
  if (!mode) {
    if (k == 'F' && (GetKeyState(VK_CONTROL) & 0x8000)) {
      SetFocus(searchBox);
      return true;
    }
    if (k == VK_ESCAPE) {
      SetWindowTextW(searchBox, L"");
      SetFocus(win);
      return true;
    }
    if (GetFocus() == win &&
        (k == VK_PRIOR || k == VK_NEXT || k == VK_HOME || k == VK_END)) {
      offset = k == VK_HOME  ? 0
               : k == VK_END ? int(visible.size())
                             : offset + (k == VK_PRIOR ? -1 : 1) * countRows();
      refresh();
      return true;
    }
    return false;
  }

  if (k == VK_ESCAPE) {
    closeEditor();
    return true;
  }
  if (mode != 3) {
    if (k == VK_RETURN) {
      commit();
      return true;
    }
    return false;
  }
  if (k == VK_CONTROL || k == VK_MENU || k == VK_SHIFT || k == VK_LWIN ||
      k == VK_RWIN)
    return true;
  draft.target.clear();
  draft.keys.clear();
  for (int mod : {VK_CONTROL, VK_SHIFT, VK_MENU, VK_LWIN})
    if (GetKeyState(mod) & 0x8000)
      draft.keys.push_back(mod);
  draft.keys.push_back(k);
  dirty = true;
  redraw();
  return true;
}
int tests() {
  load(defaults);
  if (!needsPadNotice())
    return 60;
  padOn = false;
  if (needsPadNotice())
    return 61;
  padOn = true;
  padNoticeSeen = true;
  load(encode());
  if (needsPadNotice())
    return 62;
  load(defaults);
  Stroke tap = {{0, 0}}, move = {{0, 0}, {100, 0}},
         reverse = {{300, 0}, {200, 0}}, shortStep = {{0, 0}, {40, 0}};
  if (customTouch({tap}) || customTouch({tap, tap}) ||
      customTouch({move, move}) || customTouch({move, reverse}) ||
      customTouch({reverse, move}) || customTouch({shortStep, tap}) ||
      customTouch({move, shortStep}))
    return 63;
  if (!customTouch({move, tap}) || !customTouch({tap, move}) ||
      !customTouch({tap, tap, tap}))
    return 64;
  for (auto &d : rows)
    if (!d.pad.empty() && !customTouch(d.pad))
      return 65;
  int mouseMin =
      findAction(true, {{{300, 100}, {250, 150}, {200, 200}}}, L"test.exe");
  if (mouseMin < 0 || rows[mouseMin].target != L"@min")
    return 51;
  int touchMin = findAction(false, rows[mouseMin].pad, L"test.exe");
  if (touchMin != mouseMin)
    return 52;
  for (int index : {mouseMin, touchMin}) {
    auto t = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC",
                             L"GestureDuo test", WS_OVERLAPPEDWINDOW, -30000,
                             -30000, 120, 100, nullptr, nullptr,
                             GetModuleHandleW(nullptr), nullptr);
    if (!t || IsIconic(t) || rows[index].target != L"@min" ||
        !minimizeWindow(t))
      return 53;
    MSG event{};
    while (PeekMessageW(&event, t, 0, 0, PM_REMOVE))
      DispatchMessageW(&event);
    if (!IsIconic(t))
      return 54;
    DestroyWindow(t);
  }
  auto s = encode();
  if (s.find(L"alternate") != wstring::npos)
    return 217;
  for (auto &d : rows) {
    if (!d.target.empty() && !d.keys.empty())
      return 218;
    if (d.path().empty() || d.pad.empty())
      continue;
    auto exe = d.scope.substr(0, d.scope.find(';'));
    int i = findAction(true, {d.path()}, exe),
        j = findAction(false, d.pad, exe);
    if (i < 0 || i != j || &rows[i] != &d)
      return 219;
  }
  load(s);
  if (encode() != s || rows.size() != 37)
    return 1;
  int i = 0;
  for (auto &d : rows) {
    auto exe = [](auto &sc) { return sc.substr(0, sc.find(';')); };
    if (!d.pad.empty() && findAction(false, d.pad, exe(d.scope)) != i)
      return 100 + i;
    if ((!d.path().empty()) && findAction(true, {d.path()}, exe(d.scope)) != i)
      return 200 + i;
    i++;
  }
  for (int n = 0; n < int(rows.size()); n++)
    if (!conflict(rows[n], n).empty())
      return 300 + n;
  if (!overlaps(L"chrome.exe;edge.exe", L"firefox.exe; CHROME.EXE") ||
      overlaps(L"chrome.exe", L"ego.exe"))
    return 401;
  Action dup;
  dup.name = L"另一条";
  dup.keys = {17, 87};
  if (conflict(dup, -1).empty())
    return 402;
  dup.keys.clear();
  dup.scope = L"chrome.exe";
  dup.mouse = Stroke{{100, 100}, {0, 0}};
  if (conflict(dup, -1).empty())
    return 403;
  if (findAction(true, {{{100, 100}, {0, 0}}}, L"chrome.exe") != 10 ||
      findAction(true, {{{0, 100}, {0, 0}, {100, 0}}}, L"chrome.exe") != 11)
    return 404;
  if (wheelAction(1) != -1 || wheelAction(-1) != -1 || wheelAction(0) != -1 ||
      rows[6].keys != Keys{17, 16, 9} || rows[7].keys != Keys{17, 9})
    return 405;
  if (wheelCode(WM_MOUSEWHEEL, 120) != 1 ||
      wheelCode(WM_MOUSEWHEEL, -120) != -1 ||
      wheelCode(WM_MOUSEHWHEEL, -120) != 2 ||
      wheelCode(WM_MOUSEHWHEEL, 120) != -2 ||
      wheelCode(WM_MBUTTONDOWN, 0) != 3 || wheelCode(WM_MOUSEMOVE, 0) != 0)
    return 407;
  auto saved = rows[6];
  for (int code : {1, -1, 2, -2, 3}) {
    rows[6].scope = L"chrome.exe";
    rows[6].mouse = code;
    load(encode());
    if (wheelAction(code, L"chrome.exe") != 6 ||
        wheelAction(code, L"explorer.exe") != -1 || !rows[6].path().empty() ||
        padScore(rows[6].pad, saved.pad) < .99)
      return 409;
    Action dupWheel;
    dupWheel.mouse = code;
    if (conflict(dupWheel, -1).empty())
      return 406;
    rows[6] = saved;
    load(encode());
    if (wheelAction(code, L"chrome.exe") != -1 || rows[6].wheel() ||
        findAction(true, {saved.path()}, L"chrome.exe") != 6)
      return 408;
  }
  Stroke left = {{450, 150}, {200, 150}}, still = {{650, 140}};
  if (findAction(false, {left, still}, L"") != 0 ||
      findAction(false, {left, still, still}, L"") != 2 ||
      findAction(false, {still, left}, L"") == 0)
    return 2;
  if (findAction(true, {{{0, 100}, {0, 0}}}, L"Photoshop.exe") != -1)
    return 3;
  if (!save())
    return 4;
  readFile();
  if (encode() != s)
    return 5;
  return 0;
}
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR args, int show) {
  shellview::Apartment apartment;
  if (wstring(args) == L"--verify-desktop") {
    load(defaults);
    auto shell = GetShellWindow();
    HWND fg = GetForegroundWindow();
    int i = findAction(true, {{{100, 100}, {180, 180}, {240, 240}}},
                       L"explorer.exe");
    if (i < 0 || !desktopRefresh(shell, rows[i]))
      return 131;
    HRESULT hr = shellview::refresh();
    auto f = fopen("desktop-refresh.txt", "w");
    if (f) {
      fprintf(f, "index=%d hr=0x%08lx foregroundUnchanged=%d", i,
              (unsigned long)hr, GetForegroundWindow() == fg);
      fclose(f);
    }
    return FAILED(hr) ? 132 : 0;
  }
  bool hiddenTest = wstring(args) == L"--smoke-background";
  bool background = hiddenTest || wstring(args) == login::flag;
  testing = wstring(args) == L"--test";
  smoke = hiddenTest || wstring(args) == L"--smoke";
  login::initialize(testing || smoke);
  wchar_t buf[4096];
  GetModuleFileNameW(nullptr, buf, 4096);
  file = wstring(buf);
  file.resize(file.find_last_of(L"\\") + 1);
  file += smoke     ? L"smoke-config.json"
          : testing ? L"test-config.json"
                    : L"GestureDuo.json";
  if (!testing && !smoke) {
    CreateMutexW(nullptr, FALSE, L"Local\\GestureDuoSettings1");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
      if (background)
        return 0;
      auto other = FindWindowW(L"DuoSettings", nullptr);
      if (other) {
        ShowWindow(other, SW_RESTORE);
        SetForegroundWindow(other);
      }
      return 0;
    }
  }
  try {
    if (testing) {
      int r = tests();
      if (r)
        return r;
    } else
      readFile();
  } catch (...) {
    if (!testing && !smoke && !background)
      MessageBoxW(nullptr,
                  L"无法读取或创建 GestureDuo.json，请检查格式和目录权限。",
                  L"GestureDuo", MB_ICONERROR);
    return 21;
  }
  INITCOMMONCONTROLSEX ic{sizeof(ic), ICC_STANDARD_CLASSES};
  InitCommonControlsEx(&ic);
  SetProcessDPIAware();
  scale = testing ? 1 : GetDpiForSystem() / 96.f;
  GdiplusStartupInput init;
  ULONG_PTR token;
  GdiplusStartup(&token, &init, nullptr);
  WNDCLASSW wc{};
  wc.style = CS_DBLCLKS;
  wc.hInstance = h;
  wc.lpfnWndProc = proc;
  wc.lpszClassName = L"DuoSettings";
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hIcon = LoadIconW(h, MAKEINTRESOURCEW(1));
  RegisterClassW(&wc);
  RECT area;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
  RECT r = {0, 0, 1020, 684};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  win = CreateWindowW(
      wc.lpszClassName, L"GestureDuo", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
      CW_USEDEFAULT, CW_USEDEFAULT,
      testing ? r.right - r.left
              : min(int(1052 * scale), int(area.right - area.left)),
      testing ? r.bottom - r.top
              : min(int(730 * scale), int(area.bottom - area.top)),
      nullptr, nullptr, h, nullptr);
  if (!win)
    return 22;
  // Keep the native caption, system menu, snap layouts and frame hit testing.
  if (testing)
    theme = 1;
  applyTheme();
  auto font = CreateFontW(-14 * scale, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET,
                          0, 0, CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
  auto edit = [&](DWORD flags) {
    auto e = CreateWindowW(L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL | flags, 0,
                           0, 0, 0, win, nullptr, h, 0);
    SendMessageW(e, WM_SETFONT, WPARAM(font), 1);
    SendMessageW(e, EM_SETLIMITTEXT, 2048, 0);
    SetWindowSubclass(e, editPaint, 1, 0);
    return e;
  };
  searchBox = edit(WS_VISIBLE);
  editBox = edit(0);

  arrange();
  if (!inkLayer.init() || !noticeLayer.init() || !radialUI::layer.init())
    return 80;
  if (testing) {
    if (auto shell = GetShellWindow()) {
      auto view = FindWindowExW(shell, nullptr, L"SHELLDLL_DefView", nullptr);
      auto icons = view
                       ? FindWindowExW(view, nullptr, L"SysListView32", nullptr)
                       : nullptr;
      if (mouseTarget(shell, shell) != shell ||
          mouseTarget(shell, win) != shell ||
          (view && mouseTarget(view, win) != shell) ||
          (icons && mouseTarget(icons, win) != shell))
        return 93;
      if (desktopRoot(win) ||
          desktopRoot(FindWindowW(L"Shell_TrayWnd", nullptr)))
        return 94;
      if (!desktopBlocked(rows[10]) || desktopBlocked(rows[0]))
        return 95;
      MONITORINFO mi{sizeof(mi)};
      GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi);
      auto r = mi.rcMonitor;
      HWND full = CreateWindowW(L"STATIC", L"", WS_POPUP, r.left, r.top,
                                r.right - r.left, r.bottom - r.top, nullptr,
                                nullptr, h, nullptr);
      auto normal =
          CreateWindowW(L"STATIC", L"", WS_OVERLAPPEDWINDOW, -30000, -30000,
                        260, 120, nullptr, nullptr, h, nullptr);
      ShowWindow(normal, SW_SHOWNOACTIVATE);
      if (mouseTarget(normal, shell) != normal ||
          desktopRefresh(normal, rows[15]))
        return 108;
      DestroyWindow(normal);
      if (!full || mouseTarget(full, full) != nullptr)
        return 96;
      DestroyWindow(full);
      auto report = fopen("shell-check.txt", "w");
      if (report) {
        fprintf(report, "desktop=%p view=%p icons=%p fullScreenExcluded=1",
                shell, view, icons);
        fclose(report);
      }
    }
    {
      replayTarget = CreateWindowW(L"STATIC", L"", WS_OVERLAPPEDWINDOW,
                                   -30000, -30000, 260, 120, nullptr, nullptr, h, nullptr);
      if (!replayTarget) return 401;
      ShowWindow(replayTarget, SW_SHOWNOACTIVATE);
      auto savedExclude = exclude;
      bool savedRadial = radial;
      MSLLHOOKSTRUCT ev{};
      ev.pt = {100, 100};
      auto fire = [&](WPARAM m) { return replayGesture(m, LPARAM(&ev)); };
      exclude = process(replayTarget);
      if (fire(WM_RBUTTONDOWN) || held) return 402;
      exclude = L"Photoshop.exe";
      LARGE_INTEGER freq, a, b, c;
      QueryPerformanceFrequency(&freq);
      auto log = fopen("click-times.csv", "w");
      if (!log) return 403;
      fprintf(log, "radial,down_us,up_us\n");
      for (bool wheelMode : {false, true}) {
        radial = wheelMode;
        for (int i = 0; i < 2000; ++i) {
          int before = replayClicks;
          QueryPerformanceCounter(&a);
          auto down = fire(WM_RBUTTONDOWN);
          QueryPerformanceCounter(&b);
          auto up = fire(WM_RBUTTONUP);
          QueryPerformanceCounter(&c);
          if (!down || !up || held || radialUI::tracking || !pending.empty() ||
              replayClicks != before + 1) return 404;
          fprintf(log, "%d,%.3f,%.3f\n", int(radial),
                  (b.QuadPart-a.QuadPart)*1e6/freq.QuadPart,
                  (c.QuadPart-b.QuadPart)*1e6/freq.QuadPart);
          MSG msg;
          while (PeekMessageW(&msg, win, INK_UPDATE, INK_UPDATE, PM_REMOVE))
            DispatchMessageW(&msg);
        }
      }
      fclose(log);
      // A fresh press must not inherit the previous executable or geometry.
      exclude.clear();
      radial = true;
      radialUI::radius = -1;
      int before = replayClicks;
      if (!fire(WM_RBUTTONDOWN) || pressResolved || !radialUI::tracking)
        return 405;
      ev.pt.x++;
      fire(WM_MOUSEMOVE);
      fire(WM_RBUTTONUP);
      if (pressResolved || radialUI::radius != -1 || replayClicks != before + 1)
        return 406;
      fire(WM_RBUTTONDOWN);
      ev.pt.x += 100;
      fire(WM_MOUSEMOVE);
      if (!pressResolved || !radialUI::active || radialUI::radius <= 0 ||
          radialUI::exe != process(replayTarget)) return 407;
      radialUI::cancelled = true;
      fire(WM_RBUTTONUP);
      if (held || !pending.empty() || replayClicks != before + 1) return 408;
      radialUI::dismiss();
      fire(WM_RBUTTONDOWN);
      ev.mouseData = DWORD(WHEEL_DELTA) << 16;
      fire(WM_MOUSEWHEEL);
      if (!rolled || radialUI::tracking) return 409;
      fire(WM_RBUTTONUP);
      if (held || replayClicks != before + 1) return 410;
      pending.clear();
      rolled = false;
      radial = savedRadial;
      exclude = savedExclude;
      if (auto error = pointerInput::stress(replayTarget))
        return error;
      bool wasDirty = dirty;
      dirty = false;
      pending.push_back({replayTarget, {}, 1, GetForegroundWindow()});
      mode = 1;
      drain();
      mode = 0;
      if (dirty || !pending.empty())
        return 442;
      dirty = wasDirty;
      DestroyWindow(replayTarget);
      replayTarget = nullptr;
    }
    // Feed synthetic moves to the hook handler without injecting system input.
    auto pumpInk = []() {
      MSG update{};
      while (PeekMessageW(&update, win, INK_UPDATE, INK_UPDATE, PM_REMOVE))
        DispatchMessageW(&update);
    };
    auto moveTest = [](WPARAM event, int x, int y) {
      MSLLHOOKSTRUCT info{};
      info.pt = {x, y};
      replayGesture(event, LPARAM(&info));
    };
    if (auto shell = GetShellWindow()) {
      // Exercise the real hit test with a visible desktop point, when
      // available.
      POINT pt{96, 260};
      bool found = false;
      for (int y = 5; y < GetSystemMetrics(SM_CYSCREEN) && !found; y += 40)
        for (int x = 5; x < GetSystemMetrics(SM_CXSCREEN); x += 40) {
          POINT samplePt{x, y};
          if (GetAncestor(WindowFromPoint(samplePt), GA_ROOT) == shell) {
            pt = samplePt;
            found = true;
            break;
          }
        }
      if (found) {
        moveTest(WM_RBUTTONDOWN, pt.x, pt.y);
        if (!held || origin != shell)
          return 101;
      } else {
        origin = shell;
        initialFocus = GetForegroundWindow();
        held = true;
        rolled = false;
        path = {{96, 260}};
      }
      auto logFile = fopen("shell-check.txt", "a");
      if (logFile) {
        fprintf(logFile, " actualDesktopRightDown=%d", int(found));
        fclose(logFile);
      }
      moveTest(WM_MOUSEMOVE, pt.x, pt.y - 130);
      pumpInk();
      if (!inkLayer.dc)
        return 97;
      moveTest(WM_RBUTTONUP, pt.x, pt.y - 150);
      pumpInk();
      if (pending.size() != 1 || pending.front().target != shell || inkLayer.dc)
        return 98;
      drain();
      if (message.find(L"复制") == wstring::npos)
        return 99;
      message.clear();
    }
    held = true;
    rolled = false;
    origin = GetForegroundWindow();
    path = {{12, 110}};
    moveTest(WM_MOUSEMOVE, 14, 111);
    pumpInk();
    if (inkLayer.dc || inkQueued || path.size() != 1)
      return 86;
    moveTest(WM_MOUSEMOVE, 12, 50);
    pumpInk();
    if (!inkLayer.dc || inkQueued)
      return 87;
    moveTest(WM_MOUSEMOVE, 84, 50);
    moveTest(WM_MOUSEMOVE, 150, 50);
    pumpInk();
    if (!inkQueued)
      return 88;
    SendMessageW(win, WM_TIMER, INK_TICK, 0);
    if (!inkLayer.dc || inkQueued || path.size() != 4)
      return 89;
    moveTest(WM_RBUTTONUP, 160, 50);
    pumpInk();
    if (held || inkLayer.dc || pending.size() != 1 ||
        pending.front().stroke.size() != 5)
      return 90;
    pending.clear();
    held = true;
    path = {{10, 50}};
    moveTest(WM_MOUSEMOVE, 95, 50);
    pumpInk();
    moveTest(WM_MOUSEWHEEL, 95, 50);
    pumpInk();
    if (inkLayer.dc || !rolled)
      return 91;
    moveTest(WM_RBUTTONUP, 95, 50);
    pumpInk();
    if (held || !pending.empty())
      return 92;
    rolled = false;
    path.clear();
    auto before = GetForegroundWindow();
    POINT where{170, 120};
    if (!drawInk({{15, 180},
                  {15, 120},
                  {17, 70},
                  {21, 50},
                  {35, 38},
                  {55, 35},
                  {95, 35},
                  {235, 35}}))
      return 81;
    if (!resultBubble(L"鼠标 · 关闭标签页", &where))
      return 82;
    if (GetForegroundWindow() != before)
      return 83;
    held = false;
    paintInk();
    if (inkLayer.dc)
      return 84;
    noticeLayer.hide();
    traceOn = false;
    load(encode());
    if (traceOn)
      return 85;
    traceOn = true;

    firstTouchNotice();
    if (!padNoticeSeen || needsPadNotice())
      return 68;
    auto dc = GetDC(win);
    // The test executable never dispatches commands to other applications.
    for (int idx = 0; idx < int(library.size()); ++idx) {
      auto a = presetAction(library[idx]);
      if (a.glyph != -1 || glyphFor(a) != library[idx].glyph ||
          operation(a).empty() || library[idx].cat < 0 || library[idx].cat > 6)
        return 354;
    }
    if (library.size() != 69 || size(outlines) != 64)
      return 301;
    for (auto &a : rows)
      if (a.id <= 0 || slotIndex(a.id) != &a - rows.data())
        return 302;
    for (int n = 0; n < 24; n++) {
      double t = n * pi / 4., r = (n / 8) * .28 + .29;
      if (polar(sin(t) * r, -cos(t) * r, 1, false) != n ||
          polar(sin(t) * r, -cos(t) * r, 1, true) != n)
        return 303;
    }
    if (polar(0, 0, 1, true) != -1 || polar(-1, 1, 1, false) != -1 ||
        polar(1, 1, 1, true) != 19)
      return 304;
    auto base = encode();
    for (int pass = 1; pass <= 2; pass++) {
      theme = pass;
      applyTheme();
      offset = 0;
      selected = 0;
      arrange();
      click(W - 145, 42, false);
      if (mode != libraryMode)
        return 305;
      category = 4;
      filterLibrary();
      auto it = find_if(library.begin(), library.end(), [](const Preset &a) {
        return wstring(a.name) == L"任务管理器";
      });
      libChoice = int(it - library.begin());
      SetFocus(win);
      render(dc, true);
      SetWindowTextW(editBox, L"Ctrl+Shift+Esc");
      if (optionsShown.size() != 1 || libChoice != it - library.begin())
        return 306;
      choosePreset();
      if (rows.size() != 38 || rows.back().id <= 37 || mode)
        return 307;
      openLibrary();
      libChoice = int(it - library.begin());
      choosePreset();
      if (rows.size() != 38 || selected != 37)
        return 308;
      offset = 10;
      selected = 15;
      refresh();
      click(col(0) + 9, 126 + 5 * rowHeight() + 10, false);
      if (mode != iconMode)
        return 309;
      render(dc, true);
      IconRect ir;
      iconClick(ir.x + 20, ir.y + 52);
      if (rows[15].glyph != 0 || mode)
        return 310;
      rows[15].glyph = -1;
      offset = 0;
      refresh();
      click(321, 42, false);
      if (!wheelPage || radial)
        return 311;
      bindSlot(9, rows.back().id);
      wheelSlot = 19;
      offset = 8;
      refresh();
      if (slots[19] != rows[15].id)
        return 312;
      render(dc, true);
      auto savedSlots = slots;
      WheelRect l;
      wheelDrag(WM_LBUTTONDOWN, l.cx, l.cy - l.radius / 3);
      wheelDrag(WM_MOUSEMOVE, l.cx + l.radius / 3, l.cy);
      wheelDrag(WM_LBUTTONUP, l.cx + l.radius / 3, l.cy);
      if (slots[2] != savedSlots[0] || slots[0] != savedSlots[2])
        return 313;
      slots = savedSlots;
      bindSlot(1, rows[15].id);
      if (slots[19] || slots[1] != rows[15].id)
        return 314;
      bindSlot(1, 0);
      if (slots[1])
        return 315;
      slots = savedSlots;
      swap(rows[15], rows[2]);
      rows[2].name = L"改名";
      rows[2].glyph = 63;
      radial = true;
      if (!save())
        return 316;
      readFile();
      if (slotIndex(slots[19]) != 2 || !radial || rows[2].glyph != 63 ||
          rows[2].name != L"改名")
        return 317;
      goPage(false);
      load(base);
      previousOffset = 0;
      selected = offset = 0;
      arrange();
      theme = pass;
      applyTheme();
      origin = initialFocus = GetForegroundWindow();
      radial = true;
      held = true;
      rolled = false;
      radialUI::startAt({500, 400}, origin);
      POINT center = radialUI::center;
      radialUI::start = center;
      path = {{double(center.x), double(center.y)}};
      moveTest(WM_MOUSEMOVE, center.x + 196, center.y + 196);
      radialUI::draw();
      radialUI::poll();
      if (radialUI::current != 19 || radialUI::cancelled || !radialUI::layer.dc)
        return 318;
      moveTest(WM_RBUTTONUP, center.x + 196, center.y + 196);
      if (pending.size() != 1 || pending[0].actionId != rows[15].id)
        return 319;
      pending.clear();
      radialUI::dismiss();
      for (int cancel = 0; cancel < 3; cancel++) {
        held = true;
        rolled = false;
        radialUI::startAt(center, origin);
        moveTest(WM_MOUSEMOVE, center.x, center.y - 90);
        if (cancel == 1)
          radialUI::cancelled = true;
        moveTest(WM_RBUTTONUP, center.x + (cancel == 2 ? 65 : 0),
                 center.y - (cancel == 0 ? 0 : 65));
        if (!pending.empty())
          return 320 + cancel;
        radialUI::dismiss();
      }
      radial = false;
    }
    {
      int id0 = rows[0].id, id1 = rows[1].id, id2 = rows[2].id;
      auto savedSlots = slots;
      rowDrag::moveRow(0, 3);
      if (rows[0].id != id1 || rows[1].id != id2 || rows[2].id != id0 ||
          slots != savedSlots)
        return 357;
      rowDrag::moveRow(2, 0);
      if (rows[0].id != id0 || rows[1].id != id1 || rows[2].id != id2)
        return 358;
    }
    load(base);
    for (auto &item : rows)
      if (item.id == slots[19])
        item.enabled = false;
    theme = 1;
    message.clear();
    fire(win, true, {{{100, 100}}}, 0, slots[19]);
    if (message.find(L"不可用") == wstring::npos)
      return 355;
    load(base);
    rows[15].scope = L"no-such-application.exe";
    message.clear();
    fire(win, true, {{{100, 100}}}, 0, slots[19]);
    if (message.find(L"不可用") == wstring::npos)
      return 356;
    load(base);
    message.clear();
    theme = 1;
    selected = 0;
    offset = 0;
    applyTheme();
    arrange();
    render(dc, true);
    click(W - 47, 44, false);
    if (!prefs::open)
      return 221;
    render(dc, true);
    auto press = [](int item) {
      auto r = prefs::Layout{}.area(item);
      click(r.x + r.w / 2, r.y + r.h / 2, false);
    };
    press(prefs::Dark);
    if (!dark || theme != 2)
      return 222;
    render(dc, true);
    for (int t :
         {prefs::Pause, prefs::Execute, prefs::Trace, prefs::Feedback}) {
      bool a = paused, b = preview, c = traceOn, d = feedback;
      press(t);
      if (paused != (a ^ (t == prefs::Pause)) ||
          preview != (b ^ (t == prefs::Execute)) ||
          traceOn != (c ^ (t == prefs::Trace)) ||
          feedback != (d ^ (t == prefs::Feedback)))
        return 223;
      press(t);
    }
    if (login::current != login::Off ||
        login::path.find(L"login-test-") == wstring::npos)
      return 230;
    press(prefs::Startup);
    if (login::current != login::On || login::inspect() != login::On)
      return 231;
    press(prefs::Startup);
    if (login::current != login::Off || login::inspect() != login::Off)
      return 232;
    press(prefs::Radial);
    if (!radial)
      return 324;
    press(prefs::Free);
    if (radial)
      return 325;
    press(prefs::Exclude);
    if (mode != 4 || field != 4)
      return 224;
    closeEditor();
    if (!prefs::open)
      return 225;
    press(prefs::Close);
    int savedW = W, savedH = H;
    W = 840;
    for (int height : {410, 428, 460, 539, 540, 590, 684, 920}) {
      H = height;
      prefs::Layout layout;
      for (int i = 0; i < prefs::Count; i++) {
        auto r = layout.area(i);
        if (r.x < layout.left || r.y < 0 || r.x + r.w > W || r.y + r.h > H ||
            layout.hit(r.x + r.w / 2, r.y + r.h / 2) != i)
          return 228;
      }
    }
    W = savedW;
    H = savedH;
    prefs::show();
    MSG nav{};
    nav.message = WM_KEYDOWN;
    nav.wParam = VK_DOWN;
    key(nav);
    if (prefs::focus != prefs::Close)
      return 229;
    nav.wParam = VK_ESCAPE;
    key(nav);
    if (prefs::open)
      return 226;
    SetWindowTextW(searchBox, L"所有应用");
    offset = 2;
    refresh();
    int oldOffset = offset, oldSelected = selected;
    prefs::show();
    press(prefs::Light);
    click(32, 210, false);
    if (prefs::open || content(searchBox) != L"所有应用" ||
        offset != oldOffset || selected != oldSelected)
      return 227;
    SetWindowTextW(searchBox, L"");
    theme = 2;
    applyTheme();
    render(dc, true);
    click(col(5) + 12, 126 + 6 * rowHeight() + 15, false);
    if (mode != scopeMode || selected != 6)
      return 211;
    if (!rows[6].scope.empty())
      return 215;
    closeEditor();
    openScope(35);
    render(dc, true);
    theme = 1;
    applyTheme();
    render(dc, true);
    const auto original = rows[35].scope;
    // Exercise capture, hit-testing and cancellation with a native test
    // surface.
    HWND target = CreateWindowExW(
        WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"BUTTON", L"",
        WS_POPUP, 32, 32, 48, 48, nullptr, nullptr, h, nullptr);
    ShowWindow(target, SW_SHOWNOACTIVATE);
    startPick(editBox);
    if (!pickWindow || !pickInput)
      return 212;
    SendMessageW(pickWindow, WM_KEYDOWN, VK_ESCAPE, 0);
    if (pickInput || content(editBox) != original)
      return 213;
    startPick(editBox);
    SendMessageW(pickWindow, WM_LBUTTONUP, 0, MAKELPARAM(15, 15));
    POINT pt{47, 47};
    auto hitWindow = WindowFromPoint(pt);
    auto log = fopen("pick-test.txt", "w");
    fprintf(log, "testWindow=%p hit=%p correctApp=%d", target, hitWindow,
            includes(content(editBox), process(win)));
    fclose(log);
    DestroyWindow(target);
    if (pickInput || !includes(content(editBox), process(win)))
      return 214;
    SetWindowTextW(editBox, original.c_str());
    if (!addPicked(editBox, L"Example.exe") ||
        !addPicked(editBox, L"EXAMPLE.EXE") ||
        content(editBox) != original + L";Example.exe")
      return 201;
    closeEditor();
    if (rows[35].scope != original || !includes(original, L"ego.exe") ||
        !includes(original, L"Chrome.exe"))
      return 202;
    openScope(0);
    SetWindowTextW(editBox, L"explorer.exe; EXPLORER.EXE");
    commit();
    if (mode || rows[0].scope != L"explorer.exe" ||
        scopeText(rows[0]) != L"资源管理器")
      return 204;
    for (bool mouse : {true, false}) {
      auto h = mouse ? Hand{rows[0].path()} : rows[0].pad;
      if (findAction(mouse, h, L"explorer.exe") != 0 ||
          findAction(mouse, h, L"unrelated.exe") == 0)
        return 205;
    }
    openScope(0);
    SetWindowTextW(editBox, L"");
    commit();
    if (mode || scopeText(rows[0]) != L"所有应用")
      return 206;
    SetWindowTextW(searchBox, L"Ctrl+PgUp");
    if (!visible.empty())
      return 216;
    SetWindowTextW(searchBox, L"Ctrl+Shift+Tab");
    if (visible.empty())
      return 207;
    SetWindowTextW(searchBox, L"资源管理器");
    if (visible.empty())
      return 208;
    SetWindowTextW(searchBox, L"");
    if (keyName(VK_PRIOR) != L"PgUp" || keyName(VK_NEXT) != L"PgDn")
      return 209;
    theme = 2;
    load(encode());
    if (theme != 2)
      return 210;
    theme = 1;
    applyTheme();
    if (cornerLabel(Keys{VK_LWIN}).find(L"开始菜单") == wstring::npos ||
        cornerLabel(Keys{VK_LWIN, 'D'}).find(L"显示桌面") == wstring::npos)
      return 220;
    click(430, 44, false);
    if (!cornerPage || cornerEdit[2] != Keys{VK_LWIN, 'D'} ||
        cornerEdit[3] != Keys{VK_LWIN})
      return 141;
    render(dc, true);
    theme = 2;
    applyTheme();
    render(dc, true);
    theme = 1;
    applyTheme();
    ReleaseDC(win, dc);
    {
      CornerLayout a;
      editCorner(W - 63, a.start + 3 * a.step + 17);
    }
    if (!cornerEdit[3].empty())
      return 142;
    cornerKey(VK_ESCAPE);
    if (mode || cornersConfigured)
      return 143;
    openCorners();
    finishCorners();
    load(encode());
    if (!cornersConfigured || corners[2] != Keys{VK_LWIN, 'D'} ||
        corners[3] != Keys{VK_LWIN})
      return 144;
    if (!save())
      return 149;
    corners = {};
    readFile();
    if (corners[2] != Keys{VK_LWIN, 'D'} || corners[3] != Keys{VK_LWIN})
      return 150;
    openCorners();
    captureCorner = 0;
    captureWin = true;
    cornerKey('R');
    if (cornerEdit[0] != Keys{VK_LWIN, 'R'})
      return 151;
    cornerKey(VK_ESCAPE);
    if (!corners[0].empty())
      return 152;

    openCorners();
    cornerEdit = {};
    finishCorners();
    load(encode());
    openCorners();
    if (!cornerEdit[3].empty())
      return 145;
    if (!save())
      return 153;
    readFile();
    if (!cornersConfigured || corners != CornerKeys{})
      return 154;
    click(220, 44, false);
    if (cornerPage)
      return 330;
    for (int size : {4, 5, 6, 7}) {
      Trigger check;
      check.reach = size;
      check.exitDistance = size + 5;
      check.add({0, 0, 1920, 1080});
      for (auto &spot : check.spots) {
        int dx = spot.index % 2 ? -1 : 1, dy = spot.index >= 2 ? -1 : 1;
        for (int d = -2; d <= size; d++) {
          check.enter({600, 500}, false);
          POINT pt{spot.p.x + dx * d, spot.p.y + dy * d};
          if (check.enter(pt, false) != (d < size ? spot.index : -1))
            return 361;
          if (check.enter(pt, false) != -1)
            return 362;
        }
        check.enter({600, 500}, false);
        if (check.enter(spot.p, true) != -1 || check.enter(spot.p, false) != -1)
          return 363;
        check.enter({spot.p.x + dx * (size + 5), spot.p.y}, false);
        if (check.enter(spot.p, false) != spot.index)
          return 364;
      }
    }
    Trigger mock;
    mock.add({-1280, 0, 0, 720});
    mock.add({0, 0, 1920, 1080});
    for (auto &spot : mock.spots) {
      if (mock.enter(spot.p, false) != spot.index ||
          mock.enter(spot.p, false) != -1)
        return 146;
      auto p = spot.p;
      p.x += 5;
      mock.enter(p, false);
      if (mock.enter(spot.p, false) != -1)
        return 147;
      mock.enter({150, 150}, false);
      if (mock.enter(spot.p, true) != -1 || mock.enter(spot.p, false) != -1)
        return 148;
      mock.enter({150, 150}, false);
    }
    mock.enter({200, 200}, false);
    if (mock.enter({-1, 0}, false) != 1 || mock.enter({0, 0}, false) != -1)
      return 365;
    mock.enter({500, 300}, false);
    if (mock.enter({2, 1}, false) != 0)
      return 366;
    begin(1, 6);
    draft.mouse = 1;
    closeEditor();
    if (rows[6].wheel() || rows[6].path().empty())
      return 410;
    begin(1, 0);
    draft.mouse = Stroke{{0, 0}, {0, 100}};
    commit();
    if (!mode)
      return 31;
    closeEditor();
    begin(2, 0);
    dirty = false;
    frame(win, {{1, {100, 100}, true}, {2, {300, 100}, true}});
    frame(win, {{1, {100, 190}, true}, {2, {300, 200}, true}});
    frame(win, {});
    if (dirty)
      return 66;
    frame(win, {{1, {100, 100}, true}, {2, {300, 100}, true}});
    frame(win, {{1, {10, 100}, true}, {2, {302, 100}, true}});
    frame(win, {});
    if (!dirty || draft.pad.size() != 2 || draft.pad[1].size() != 1)
      return 67;
    received(win, rows[2].pad);
    commit();
    if (!mode)
      return 32;
    closeEditor();
    begin(4, -1);
    SetWindowTextW(editBox, L"测试动作");
    commit();
    draft.keys = {17, 75};
    commit();
    if (rows.size() != 38)
      return 33;
    SetWindowTextW(searchBox, L"测试动作");
    if (visible.size() != 1)
      return 34;
    SetWindowTextW(searchBox, L"");
    begin(1, 0);
    draft.mouse = Stroke{{300, 200}, {305, 102}, {301, 0}};
    commit();
    if (mode || rows[0].path().size() != 3)
      return 35;
    if (findAction(true, {{{80, 80}, {10, 10}}}, L"chrome.exe") < 0)
      return 36;
    begin(2, 0);
    received(win, {{{500, 250}, {300, 250}}, {{620, 100}}});
    commit();
    if (mode || rows[0].pad[0].size() != 2)
      return 37;
    if (!save())
      return 38;
    readFile();
    if (rows[0].path().size() != 3 || rows[0].pad[0].size() != 2)
      return 39;
    radialUI::startAt({0, 0}, win);
    if (!radialUI::needCenter || radialUI::select({10, 10}) != -1)
      return 350;
    radialUI::select(radialUI::center);
    if (radialUI::needCenter)
      return 351;
    radialUI::dismiss();
    for (int width : {840, 1020, 1400})
      for (int height : {410, 460, 540, 684, 900}) {
        W = width;
        H = height;
        CornerLayout a;
        if (a.x - a.left < 48 ||
            abs((a.x - a.left) - (a.split - a.x - a.w)) > 1 ||
            a.start + 3 * a.step + 34 > a.foot)
          return 352;
        for (int k = 0; k < 4; k++)
          if (a.corner(a.x + (k % 2 ? a.w - 12 : 12),
                       a.y + (k >= 2 ? a.h - 12 : 12)) != k)
            return 353;
      }
    load(defaults);
    theme = 1;
    applyTheme();
    scale = 1.5f;
    RECT outer{0, 0, 1350, 900};
    AdjustWindowRect(&outer, WS_OVERLAPPEDWINDOW, FALSE);
    SetWindowPos(win, nullptr, 0, 0, outer.right - outer.left,
                 outer.bottom - outer.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    HFONT large = CreateFontW(-21, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
                              CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
    SendMessageW(searchBox, WM_SETFONT, WPARAM(large), 0);
    arrange();
    goPage(true);
    HDC big = GetDC(win);
    render(big, true);
    goPage(false);
    openCorners();
    render(big, true);
    // A hidden window must release both drawing paths and recreate them
    // on a subsequent live paint, including at high DPI.
    for (int cycle = 0; cycle < 3; ++cycle) {
      SendMessageW(win, WM_TIMER, graphicsIdle, 0);
      if (surface.dc || d2d::dcRT || d2d::dcBrush || d2d::factory ||
          d2d::dw || !d2d::formats.empty() || d2d::iconsReady)
        return 440;
      render(big);
      if (!surface.dc || !d2d::dcRT || !d2d::dw || d2d::formats.empty())
        return 441;
    }
    ReleaseDC(win, big);
    SendMessageW(searchBox, WM_SETFONT, WPARAM(font), 0);
    DeleteObject(large);
    return 0;
  }
  tray.cbSize = sizeof(tray);
  tray.hWnd = win;
  tray.uID = 1;
  tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
  tray.uCallbackMessage = TRAY;
  tray.hIcon = wc.hIcon ? wc.hIcon : LoadIconW(nullptr, IDI_APPLICATION);
  wcscpy(tray.szTip, L"GestureDuo");
  if (!Shell_NotifyIconW(NIM_ADD, &tray)) {
    if (!background || !SetTimer(win, 21, 1500, nullptr))
      return 24;
  }
  updateScreens();
  RAWINPUTDEVICE d = {13, 5, RIDEV_INPUTSINK, win};
  if (!RegisterRawInputDevices(&d, 1, sizeof(d))) {
    padOn = false;
    message = L"触控板注册失败";
  }
  if (!pointerInput::start(h)) {
    mouseOn = false;
    message = L"鼠标监听失败";
  }
  if (smoke) {
    bool ok = pointerInput::threadId != GetCurrentThreadId() && message.empty() && hook && inkLayer.wnd && noticeLayer.wnd &&
              tray.hIcon;
    if (!ok || !hiddenTest) {
      DestroyWindow(win);
      return ok ? 0 : 41;
    }
    if (!SetTimer(win, 22, 350, nullptr)) {
      DestroyWindow(win);
      return 42;
    }
  }
  if (!background) {
    ShowWindow(win, show);
    UpdateWindow(win);
  } else if (!smoke) {
    discardUI();
  }
  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    if (key(msg)) {
      pointerInput::publish();
      continue;
    }
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  pointerInput::stop();
  DeleteObject(font);
  GdiplusShutdown(token);
  return 0;
}
