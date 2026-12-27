// The bar. "u" runs from 0 at the side facing the desktop to 1 at the screen edge, so every edge gets the same light.
#include "common.h"

float shadowReach() { return 10; }

Glass glassPreset(int n) {
    Glass g;
    if (n == 1) { g.preset = 1; g.tint = RGB(255, 255, 255); g.intensity = 39; g.blur = 0; g.shine = 0; g.radius = 0; g.classic = true; }
    return g;
}

COLORREF glassTint(const Glass& g) {
    if (!g.matchWindows) return g.tint;
    DWORD c = 0; BOOL o; if (FAILED(DwmGetColorizationColor(&c, &o))) return g.tint;
    return RGB(c >> 16 & 255, c >> 8 & 255, c & 255);
}

static D2D1_COLOR_F col(UINT32 rgb, float a) { return D2D1::ColorF(rgb, std::min(1.f, std::max(0.f, a / 255))); }

static ComPtr<ID2D1Brush> gradient(ID2D1RenderTarget* t, D2D1_POINT_2F a, D2D1_POINT_2F b, std::vector<D2D1_GRADIENT_STOP> s, bool wrap = false) {
    ComPtr<ID2D1GradientStopCollection> c; ComPtr<ID2D1LinearGradientBrush> r;
    t->CreateGradientStopCollection(s.data(), (UINT)s.size(), D2D1_GAMMA_2_2, wrap ? D2D1_EXTEND_MODE_WRAP : D2D1_EXTEND_MODE_CLAMP, &c);
    if (c) t->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(a, b), c.Get(), &r); return r;
}

static void runPast(D2D1_RECT_F& bar, int edge, const Glass& g) {       // past the screen edge, so that side has no corners or border
    float o = g.radius + 2.f; if (edge == ABE_TOP) bar.top -= o; else if (edge == ABE_BOTTOM) bar.bottom += o; else if (edge == ABE_LEFT) bar.left -= o; else bar.right += o;
}

// The inside of the glass at the dock's full possible length. Kept between frames: only the outline changes while icons zoom.
ComPtr<ID2D1Bitmap> glassFace(ID2D1RenderTarget* rt, D2D1_RECT_F bar, int edge, bool floating, const Glass& g, ID2D1Bitmap* behind, D2D1_RECT_F at) {
    if (!floating) runPast(bar, edge, g); ComPtr<ID2D1BitmapRenderTarget> t; ComPtr<ID2D1Bitmap> out; float ox = bar.left, oy = bar.top; D2D1_RECT_F all = { 0, 0, bar.right - ox, bar.bottom - oy };
    if (FAILED(rt->CreateCompatibleRenderTarget(D2D1::SizeF(all.right, all.bottom), &t))) return out; bool across = edge == ABE_LEFT || edge == ABE_RIGHT; float T = across ? all.right : all.bottom, sn = g.shine / 50.f;
    t->BeginDraw(); t->Clear(D2D1::ColorF(0, 0)); if (behind) t->DrawBitmap(behind, D2D1::RectF(at.left - ox, at.top - oy, at.right - ox, at.bottom - oy), 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    COLORREF c = glassTint(g); ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(col(GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c), g.classic && g.intensity == 39 ? 100.f : g.intensity * 2.55f), &b); t->FillRectangle(all, b.Get());
    auto pt = [&](float s, float d) { return edge == ABE_BOTTOM ? D2D1::Point2F(s, d) : edge == ABE_TOP ? D2D1::Point2F(s, T - d) : edge == ABE_LEFT ? D2D1::Point2F(T - d, s) : D2D1::Point2F(d, s); };
    auto st = [](float p, UINT32 c, float a) { return D2D1::GradientStop(p, col(c, a)); }; auto fill = [&](ComPtr<ID2D1Brush> q) { if (q) t->FillRectangle(all, q.Get()); };
    if (sn > 0) {
        fill(gradient(t.Get(), pt(0, 0), pt(0, T), { st(0, 0xFFFFFF, 54 * sn), st(.18f, 0xFFFFFF, 18 * sn), st(.46f, 0xFFFFFF, 3 * sn), st(.52f, 0, 12 * sn), st(1, 0, 48 * sn) }));
        float n = 14 * T / 1.4225f; auto w = [&](float q, float a) { return st(q / 14, 0xFFFFFF, a * sn); };
        fill(gradient(t.Get(), pt(0, 0), pt(n, -.65f * n), { w(0,0), w(1,0), w(2.1f,28), w(3.8f,0), w(4.2f,0), w(4.65f,14), w(5.3f,0), w(14,0) }, true));
    }
    if (SUCCEEDED(t->EndDraw())) t->GetBitmap(&out); return out;
}

void drawGlass(ID2D1RenderTarget* t, D2D1_RECT_F bar, D2D1_RECT_F whole, int edge, bool floating, const Glass& g, ID2D1Bitmap* face) {
    if (!floating) { runPast(bar, edge, g); runPast(whole, edge, g); }
    bool across = edge == ABE_LEFT || edge == ABE_RIGHT; float T = across ? bar.right - bar.left : bar.bottom - bar.top, r = std::min((float)g.radius, T / 2);
    auto grow = [&](float n) { float q = std::max(0.f, r + (r > 0 || !g.classic ? n : 0)); return D2D1::RoundedRect(D2D1::RectF(bar.left - n, bar.top - n, bar.right + n, bar.bottom + n), q, q); };
    ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(col(0, 0), &b); auto pen = [&](UINT32 c, float a) { b->SetColor(col(c, a)); return b.Get(); };
    float sh = g.shadow / 50.f, bo = g.border / 50.f;
    if (sh > 0) {
        if (g.classic) { static const BYTE a[] = { 108, 88, 71, 55, 41, 29, 20, 12, 6 }; for (int i = 0; i < 9; i++) t->DrawRoundedRectangle(grow(i + .5f), pen(0x494949, a[i] * sh), 1); }
        else { static const BYTE a[] = { 42, 32, 24, 18, 13, 9, 6, 3 }; for (int i = 0; i < 8; i++) t->DrawRoundedRectangle(grow(i + .5f), pen(0, a[i] * sh), 1); }
    }
    if (face) { ComPtr<ID2D1BitmapBrush> f; t->CreateBitmapBrush(face, D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR), D2D1::BrushProperties(1, D2D1::Matrix3x2F::Translation(whole.left, whole.top)), &f); if (f) t->FillRoundedRectangle(grow(0), f.Get()); }
    if (bo > 0) {
        auto in = [&](float n) { auto q = grow(-n); q.radiusX = q.radiusY = std::max(0.f, r - n); return q; };
        if (g.classic) t->DrawRoundedRectangle(in(.5f), pen(0x71797E, 254 * bo), 1);
        else {
            auto pt = [&](float d) { return edge == ABE_BOTTOM ? D2D1::Point2F(0, bar.top + d) : edge == ABE_TOP ? D2D1::Point2F(0, bar.bottom - d) : edge == ABE_LEFT ? D2D1::Point2F(bar.right - d, 0) : D2D1::Point2F(bar.left + d, 0); };
            t->DrawRoundedRectangle(in(.5f), pen(0x182B3B, 132 * bo), 1); auto st = [&](float p, float a) { return D2D1::GradientStop(p, col(0xFFFFFF, a * bo)); };
            if (auto q = gradient(t, pt(0), pt(T), { st(0, 108), st(.25f, 40), st(1, 12) })) t->DrawRoundedRectangle(in(1.5f), q.Get(), 1);
        }
    }
}
void drawSeparator(ID2D1RenderTarget* t, float at, D2D1_RECT_F bar, int edge, const Glass& g) {
    bool across = edge == ABE_LEFT || edge == ABE_RIGHT; float a = across ? bar.left : bar.top, T = across ? bar.right - bar.left : bar.bottom - bar.top;
    float d0 = floorf(a + T * (g.classic ? .06f : .16f)), d1 = floorf(a + T * (g.classic ? .94f : .84f)); at = floorf(at);
    auto line = [&](float x, UINT32 c, float al) {
        ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(col(c, al), &b);
        t->FillRectangle(across ? D2D1::RectF(d0, x, d1, x + 1) : D2D1::RectF(x, d0, x + 1, d1), b.Get());
    };
    if (g.classic) line(at, 0x71797E, 254); else { line(at, 0x152534, 110); line(at + 1, 0xFFFFFF, 90); }
}
