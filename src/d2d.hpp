#pragma once
#include <d2d1.h>
#include <dwrite.h>
#include <cmath>
#include <string>
#include <vector>

namespace d2d {
inline ID2D1Factory *factory = nullptr;
inline IDWriteFactory *dw = nullptr;
inline ID2D1HwndRenderTarget *hwndRT = nullptr;
inline ID2D1SolidColorBrush *hwndBrush = nullptr;
inline ID2D1DCRenderTarget *dcRT = nullptr;
inline ID2D1SolidColorBrush *dcBrush = nullptr;
inline ID2D1StrokeStyle *strokeRound = nullptr;
inline ID2D1StrokeStyle *strokeDash = nullptr;
inline ID2D1PathGeometry *iconGeo[64]{};
inline ID2D1PathGeometry *githubGeo = nullptr;
inline bool iconsReady = false;
inline bool micaEnabled = false;

struct FormatEntry {
  std::wstring family;
  float pixels;
  int weight;
  int align;
  IDWriteTextFormat *fmt;
};
inline std::vector<FormatEntry> formats;

inline D2D1_COLOR_F rgb(int c, float a = 1.f) {
  return D2D1::ColorF(((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f,
                      (c & 255) / 255.f, a);
}
inline D2D1_COLOR_F argb(uint32_t c) {
  return D2D1::ColorF(((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f,
                      (c & 255) / 255.f, ((c >> 24) & 255) / 255.f);
}

inline bool init() {
  if (factory && dw)
    return true;
  if (!factory) {
    D2D1_FACTORY_OPTIONS opt{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, opt,
                                 &factory)))
      return false;
  }
  if (!dw) {
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,
                                   __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown **>(&dw))))
      return false;
  }
  if (!strokeRound) {
    D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
        D2D1_LINE_JOIN_ROUND);
    factory->CreateStrokeStyle(&props, nullptr, 0, &strokeRound);
  }
  if (!strokeDash) {
    D2D1_STROKE_STYLE_PROPERTIES props = D2D1::StrokeStyleProperties(
        D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
        D2D1_LINE_JOIN_ROUND, 10.f, D2D1_DASH_STYLE_DASH);
    factory->CreateStrokeStyle(&props, nullptr, 0, &strokeDash);
  }
  return true;
}

inline IDWriteTextFormat *textFormat(const wchar_t *family, float pixels,
                                     int weight, int align) {
  if (!init())
    return nullptr;
  pixels = roundf(pixels * 4.f) / 4.f;
  for (auto &e : formats)
    if (e.pixels == pixels && e.weight == weight && e.align == align &&
        e.family == family)
      return e.fmt;
  if (formats.size() >= 96) {
    for (auto &e : formats)
      if (e.fmt)
        e.fmt->Release();
    formats.clear();
  }
  IDWriteTextFormat *fmt = nullptr;
  if (FAILED(dw->CreateTextFormat(family, nullptr, (DWRITE_FONT_WEIGHT)weight,
                                  DWRITE_FONT_STYLE_NORMAL,
                                  DWRITE_FONT_STRETCH_NORMAL, pixels, L"zh-CN",
                                  &fmt)))
    return nullptr;
  fmt->SetTextAlignment(align == 1   ? DWRITE_TEXT_ALIGNMENT_CENTER
                        : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING
                                     : DWRITE_TEXT_ALIGNMENT_LEADING);
  fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
  fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
  IDWriteInlineObject *ellipsis = nullptr;
  if (SUCCEEDED(dw->CreateEllipsisTrimmingSign(fmt, &ellipsis))) {
    fmt->SetTrimming(&trim, ellipsis);
    ellipsis->Release();
  } else {
    fmt->SetTrimming(&trim, nullptr);
  }
  formats.push_back({family, pixels, weight, align, fmt});
  return fmt;
}

inline void ensureIcons(const short *const *outlines) {
  if (iconsReady || !init())
    return;
  constexpr float u = 1.f / (24.f * 256.f);
  for (int i = 0; i < 64; ++i) {
    auto p = outlines[i];
    ID2D1PathGeometry *geo = nullptr;
    if (FAILED(factory->CreatePathGeometry(&geo)))
      continue;
    ID2D1GeometrySink *sink = nullptr;
    if (SUCCEEDED(geo->Open(&sink))) {
      sink->SetFillMode(*p == -1 ? D2D1_FILL_MODE_ALTERNATE
                                 : D2D1_FILL_MODE_WINDING);
      auto next = [&]() -> D2D1_POINT_2F {
        D2D1_POINT_2F pt{-0.5f + p[0] * u, -0.5f + p[1] * u};
        p += 2;
        return pt;
      };
      while (*p) {
        int fillMode = *p++;
        (void)fillMode;
        bool open = false;
        while (*p > 0) {
          int c = *p++;
          if (c == 1) {
            if (open)
              sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->BeginFigure(next(), D2D1_FIGURE_BEGIN_FILLED);
            open = true;
          } else if (c == 2) {
            sink->AddLine(next());
          } else if (c == 3) {
            auto a = next(), b = next(), d = next();
            sink->AddBezier(D2D1::BezierSegment(a, b, d));
          } else if (c == 4) {
            if (open) {
              sink->EndFigure(D2D1_FIGURE_END_CLOSED);
              open = false;
            }
          }
        }
        if (open)
          sink->EndFigure(D2D1_FIGURE_END_OPEN);
      }
      sink->Close();
      sink->Release();
    }
    iconGeo[i] = geo;
  }
  iconsReady = true;
}

inline void drawSymbol(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br,
                       const short *const *outlines, int glyph, float x,
                       float y, float size, int color) {
  ensureIcons(outlines);
  int idx = glyph < 0 ? 0 : (glyph > 63 ? 63 : glyph);
  auto geo = iconGeo[idx];
  if (!geo)
    return;
  D2D1_MATRIX_3X2_F prev;
  rt->GetTransform(&prev);
  rt->SetTransform(D2D1::Matrix3x2F::Scale(size, size) *
                   D2D1::Matrix3x2F::Translation(x, y) * prev);
  br->SetColor(rgb(color));
  rt->FillGeometry(geo, br);
  rt->SetTransform(prev);
}

inline void drawGitHub(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br,
                       float x, float y, float size, int color) {
  if (!init())
    return;
  if (!githubGeo) {
    if (SUCCEEDED(factory->CreatePathGeometry(&githubGeo))) {
      ID2D1GeometrySink *sink = nullptr;
      if (SUCCEEDED(githubGeo->Open(&sink))) {
        auto P = [](float px, float py) {
          return D2D1::Point2F(px / 24.f - 0.5f, py / 24.f - 0.5f);
        };
        auto C = [&](float x1, float y1, float x2, float y2, float x3,
                     float y3) {
          sink->AddBezier(D2D1::BezierSegment(P(x1, y1), P(x2, y2), P(x3, y3)));
        };
        sink->SetFillMode(D2D1_FILL_MODE_WINDING);
        sink->BeginFigure(P(12.f, 0.297f), D2D1_FIGURE_BEGIN_FILLED);
        C(5.37f, 0.297f, 0.f, 5.67f, 0.f, 12.297f);
        C(0.f, 17.6f, 3.438f, 22.097f, 8.205f, 23.682f);
        C(8.805f, 23.795f, 9.025f, 23.424f, 9.025f, 23.105f);
        C(9.025f, 22.82f, 9.015f, 22.065f, 9.01f, 21.065f);
        C(5.672f, 21.789f, 4.968f, 19.455f, 4.968f, 19.455f);
        C(4.422f, 18.07f, 3.633f, 17.7f, 3.633f, 17.7f);
        C(2.546f, 16.956f, 3.717f, 16.971f, 3.717f, 16.971f);
        C(4.922f, 17.055f, 5.555f, 18.207f, 5.555f, 18.207f);
        C(6.625f, 20.042f, 8.364f, 19.512f, 9.05f, 19.205f);
        C(9.158f, 18.429f, 9.467f, 17.9f, 9.81f, 17.6f);
        C(7.145f, 17.3f, 4.344f, 16.268f, 4.344f, 11.67f);
        C(4.344f, 10.36f, 4.809f, 9.29f, 5.579f, 8.45f);
        C(5.444f, 8.147f, 5.039f, 6.927f, 5.684f, 5.274f);
        C(5.684f, 5.274f, 6.689f, 4.952f, 8.984f, 6.504f);
        C(9.944f, 6.237f, 10.964f, 6.105f, 11.984f, 6.099f);
        C(13.004f, 6.105f, 14.024f, 6.237f, 14.984f, 6.504f);
        C(17.264f, 4.952f, 18.269f, 5.274f, 18.269f, 5.274f);
        C(18.914f, 6.927f, 18.509f, 8.147f, 18.389f, 8.45f);
        C(19.154f, 9.29f, 19.619f, 10.36f, 19.619f, 11.67f);
        C(19.619f, 16.28f, 16.814f, 17.295f, 14.144f, 17.59f);
        C(14.564f, 17.95f, 14.954f, 18.686f, 14.954f, 19.81f);
        C(14.954f, 21.416f, 14.939f, 22.706f, 14.939f, 23.096f);
        C(14.939f, 23.411f, 15.149f, 23.786f, 15.764f, 23.666f);
        C(20.565f, 22.092f, 24.f, 17.592f, 24.f, 12.297f);
        C(24.f, 5.67f, 18.627f, 0.297f, 12.f, 0.297f);
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        sink->Release();
      }
    }
  }
  if (!githubGeo)
    return;
  D2D1_MATRIX_3X2_F prev;
  rt->GetTransform(&prev);
  rt->SetTransform(D2D1::Matrix3x2F::Scale(size, size) *
                   D2D1::Matrix3x2F::Translation(x, y) * prev);
  br->SetColor(rgb(color));
  rt->FillGeometry(githubGeo, br);
  rt->SetTransform(prev);
}

inline void fillSector(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br,
                       float cx, float cy, float r0, float r1, float startDeg,
                       float sweepDeg, uint32_t color) {
  if (!factory)
    return;
  constexpr float rad = 3.14159265358979323846f / 180.f;
  float a0 = startDeg * rad, a1 = (startDeg + sweepDeg) * rad;
  ID2D1PathGeometry *geo = nullptr;
  if (FAILED(factory->CreatePathGeometry(&geo)))
    return;
  ID2D1GeometrySink *sink = nullptr;
  if (SUCCEEDED(geo->Open(&sink))) {
    sink->BeginFigure(D2D1::Point2F(cx + cosf(a0) * r1, cy + sinf(a0) * r1),
                      D2D1_FIGURE_BEGIN_FILLED);
    sink->AddArc(D2D1::ArcSegment(
        D2D1::Point2F(cx + cosf(a1) * r1, cy + sinf(a1) * r1),
        D2D1::SizeF(r1, r1), 0.f, D2D1_SWEEP_DIRECTION_CLOCKWISE,
        D2D1_ARC_SIZE_SMALL));
    sink->AddLine(D2D1::Point2F(cx + cosf(a1) * r0, cy + sinf(a1) * r0));
    sink->AddArc(D2D1::ArcSegment(
        D2D1::Point2F(cx + cosf(a0) * r0, cy + sinf(a0) * r0),
        D2D1::SizeF(r0, r0), 0.f, D2D1_SWEEP_DIRECTION_COUNTER_CLOCKWISE,
        D2D1_ARC_SIZE_SMALL));
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    sink->Release();
  }
  br->SetColor(argb(color));
  rt->FillGeometry(geo, br);
  geo->Release();
}

inline void drawArc(ID2D1RenderTarget *rt, ID2D1SolidColorBrush *br, float cx,
                    float cy, float r, float startDeg, float sweepDeg,
                    float strokeWidth, uint32_t color) {
  if (!factory)
    return;
  constexpr float rad = 3.14159265358979323846f / 180.f;
  float a0 = startDeg * rad, a1 = (startDeg + sweepDeg) * rad;
  ID2D1PathGeometry *geo = nullptr;
  if (FAILED(factory->CreatePathGeometry(&geo)))
    return;
  ID2D1GeometrySink *sink = nullptr;
  if (SUCCEEDED(geo->Open(&sink))) {
    sink->BeginFigure(D2D1::Point2F(cx + cosf(a0) * r, cy + sinf(a0) * r),
                      D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddArc(D2D1::ArcSegment(
        D2D1::Point2F(cx + cosf(a1) * r, cy + sinf(a1) * r),
        D2D1::SizeF(r, r), 0.f, D2D1_SWEEP_DIRECTION_CLOCKWISE,
        D2D1_ARC_SIZE_SMALL));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    sink->Release();
  }
  br->SetColor(argb(color));
  rt->DrawGeometry(geo, br, strokeWidth, strokeRound);
  geo->Release();
}

inline bool ensureHwnd(HWND hwnd, UINT w, UINT h) {
  if (!init() || !w || !h)
    return false;
  if (hwndRT) {
    auto sz = hwndRT->GetPixelSize();
    if (sz.width != w || sz.height != h)
      hwndRT->Resize(D2D1::SizeU(w, h));
    return true;
  }
  D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
      D2D1_RENDER_TARGET_TYPE_DEFAULT,
      D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                        D2D1_ALPHA_MODE_PREMULTIPLIED),
      96.f, 96.f);
  D2D1_HWND_RENDER_TARGET_PROPERTIES hprops =
      D2D1::HwndRenderTargetProperties(hwnd, D2D1::SizeU(w, h),
                                       D2D1_PRESENT_OPTIONS_NONE);
  if (FAILED(factory->CreateHwndRenderTarget(props, hprops, &hwndRT)))
    return false;
  hwndRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE);
  hwndRT->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), &hwndBrush);
  return hwndBrush != nullptr;
}

inline bool ensureDC(HDC dc, int w, int h) {
  if (!init() || !w || !h)
    return false;
  if (!dcRT) {
    D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                          D2D1_ALPHA_MODE_PREMULTIPLIED),
        96.f, 96.f);
    if (FAILED(factory->CreateDCRenderTarget(&props, &dcRT)))
      return false;
    dcRT->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    dcRT->CreateSolidColorBrush(D2D1::ColorF(0, 0, 0, 1), &dcBrush);
  }
  RECT rc{0, 0, w, h};
  return dcBrush && SUCCEEDED(dcRT->BindDC(dc, &rc));
}

inline void releaseLive() {
  if (hwndBrush) {
    hwndBrush->Release();
    hwndBrush = nullptr;
  }
  if (hwndRT) {
    hwndRT->Release();
    hwndRT = nullptr;
  }
}

inline void shutdown() {
  releaseLive();
  if (dcBrush) {
    dcBrush->Release();
    dcBrush = nullptr;
  }
  if (dcRT) {
    dcRT->Release();
    dcRT = nullptr;
  }
  for (auto &e : formats)
    if (e.fmt)
      e.fmt->Release();
  formats.clear();
  for (int i = 0; i < 64; ++i)
    if (iconGeo[i]) {
      iconGeo[i]->Release();
      iconGeo[i] = nullptr;
    }
  if (githubGeo) {
    githubGeo->Release();
    githubGeo = nullptr;
  }
  iconsReady = false;
  if (strokeRound) {
    strokeRound->Release();
    strokeRound = nullptr;
  }
  if (strokeDash) {
    strokeDash->Release();
    strokeDash = nullptr;
  }
  if (dw) {
    dw->Release();
    dw = nullptr;
  }
  if (factory) {
    factory->Release();
    factory = nullptr;
  }
}
} // namespace d2d
