// The bar. "u" runs from 0 at the side facing the desktop to 1 at the screen edge, so every edge gets the same light.
#include "common.h"
UINT32 sevenGlass(UINT32 behind, UINT32 tint, int strength, bool on); Pix glassStripesOver(POINT at, int w, int h, float q, bool vista), glassCorners(int w, int h, float k, bool vista);        // skins.cpp

float shadowReach() { return 10; }

Glass glassPreset(int n) {
    Glass g; if (n >= OWN_THEME) for (auto& t : cfg.themes) if (t.id == n) { g = t.g; g.preset = n; return g; }
    auto set = [&](int surface, bool tray, UINT32 tint, int rim, int intensity, int blur, int shine, int border, int shadow, int radius) { g.preset = n; g.surface = surface; g.tray = tray; g.tint = RGB(tint >> 16 & 255, tint >> 8 & 255, tint & 255); g.rim = rim; g.intensity = intensity; g.blur = blur; g.shine = shine; g.border = border; g.shadow = shadow; g.radius = radius; };
    switch (n) {
    case 3: set(SURF_GLASS, true, 0x1D4E86, 0x06203C, 72, 30, 70, 50, 35, 6); break;
    case 4: set(SURF_GLOSS, true, 0xC3CED1, 0x7F8B8F, 96, 0, 45, 45, 40, 4); break;
    case 5: set(SURF_GLASS, true, 0x14171B, 0x000000, 94, 0, 45, 50, 45, 5); break;
    case 6: set(SURF_METAL, true, 0xC9CBCC, 0x14191D, 100, 0, 45, 60, 45, 7); break;
    case 7: set(SURF_WOOD, true, 0xB4722A, 0x5A3410, 100, 0, 45, 45, 45, 3); break;
    case 8: set(SURF_CARBON, false, 0x17191B, 0xB9BDC1, 97, 0, 45, 60, 55, 7); break;
    case 9: set(SURF_GLOSS, false, 0xE6E7E8, 0x8C8F92, 97, 0, 60, 45, 40, 0); break;
    case 10: set(SURF_GLOSS, false, 0x5C8AC4, 0x33598C, 88, 0, 45, 45, 40, 4); break;
    case 11: set(SURF_GLASS, false, 0xFFFFFF, 0xFFFFFF, 30, 0, 12, 50, 80, 8); break;
    case 12: set(SURF_GLASS, false, 0x000000, 0xFFFFFF, 58, 0, 26, 35, 60, 8); break;
    case 13: set(SURF_GLASS, false, 0xDCE9F7, 0x24517F, 42, 0, 0, 50, 25, 0); break;
    case 14: set(SURF_GLASS, true, 0xEEF4FA, 0xFFFFFF, 46, 35, 30, 50, 45, 3); break;
    case 15: set(SURF_GLOSS, false, 0x202428, 0x5A6168, 92, 0, 40, 45, 55, 10); break;
    case 16: set(SURF_FLAT, false, 0xF3F3F3, -1, 84, 60, 0, 50, 45, 8); break;
    case 17: set(SURF_FLAT, false, 0x202020, -1, 84, 60, 0, 50, 55, 8); break;
    case 18: set(SURF_FLAT, false, 0xE6E6E6, -1, 86, 50, 0, 50, 30, 0); break;
    case 19: set(SURF_FLAT, false, 0x1A1A1A, -1, 86, 50, 0, 50, 40, 0); break;
    case 20: set(SURF_SEVEN, false, 0x74B8FC, -1, 38, 45, 50, 50, 60, 6); break;
    case 21: set(SURF_SEVEN, false, 0x1C242E, -1, 52, 45, 50, 50, 60, 6); break;
    case 22: set(SURF_VISTA, false, 0x409EFE, -1, 27, 45, 50, 50, 60, 6); break;
    case 23: set(SURF_VISTA, false, 0x0A0E12, -1, 48, 45, 50, 50, 60, 6); break;
    case 24: set(SURF_XP, false, 0x245DDB, 0x0831D9, 100, 0, 50, 50, 40, 7); break;
    case 25: set(SURF_XP, false, 0x1E3566, 0x0831D9, 100, 0, 50, 50, 50, 7); break;
    case 26: set(SURF_XP, false, 0xADBD85, 0x758D5E, 100, 0, 50, 50, 40, 7); break;
    case 27: set(SURF_XP, false, 0x434D2E, 0x758D5E, 100, 0, 50, 50, 50, 7); break;
    case 28: set(SURF_XP, false, 0xBBBDCD, 0x66667E, 100, 0, 50, 50, 40, 7); break;
    case 29: set(SURF_XP, false, 0x44454F, 0x66667E, 100, 0, 50, 50, 50, 7); break;
    case 30: set(SURF_GREY, false, 0xD4D0C8, 0x0A246A, 100, 0, 50, 50, 0, 0); break;
    case 31: set(SURF_GREY, false, 0x302F2D, 0x0A246A, 100, 0, 50, 50, 0, 0); break;
    case 32: set(SURF_GREY, false, 0xC0C0C0, 0x000080, 100, 0, 50, 50, 0, 0); break;
    case 33: set(SURF_GREY, false, 0x2B2B2B, 0x000080, 100, 0, 50, 50, 0, 0); break;
    case 34: set(SURF_GREY, false, 0xC0C0C0, 0x000080, 100, 0, 0, 50, 0, 0); break;
    case 35: set(SURF_GREY, false, 0x2B2B2B, 0x000080, 100, 0, 0, 50, 0, 0); break;
    case 36: set(SURF_THREE, false, 0xC0C0C0, 0x000080, 100, 0, 0, 50, 0, 0); break;
    case 37: set(SURF_THREE, false, 0x2B2B2B, 0x000080, 100, 0, 0, 50, 0, 0); break;
    }
    if (n > 15 && n <= GLASS_LAST) g.dark = n & 1;
    return g;
}
const GlassTheme glassThemes[] = { { 0, L"Aero", 0 },
    { 3, L"Blue Glass Tray", 1 },{ 4, L"Silver Tray", 1 },{ 5, L"Black Tray", 1 },{ 6, L"Brushed Metal Tray", 1 },{ 7, L"Wooden Tray", 1 },{ 8, L"Carbon Fibre", 1 },{ 9, L"White Gloss", 1 },{ 10, L"Blue Gloss", 1 },
    { 11, L"Crystal", 2 },{ 12, L"Black Crystal", 2 },{ 13, L"Clear Line", 2 },{ 14, L"Glass Shelf", 2 },{ 15, L"Black Gloss", 2 },
    { 16, L"Windows 11", 3 },{ 17, L"Windows 11 Dark Mode", 3 },{ 18, L"Windows 10", 3 },{ 19, L"Windows 10 Dark Mode", 3 },{ 20, L"7 Aero", 3 },{ 21, L"7 Aero Dark Mode", 3 },{ 22, L"Vista Aero", 3 },{ 23, L"Vista Aero Dark Mode", 3 },{ 24, L"XP Blue", 3 },{ 25, L"XP Blue Dark Mode", 3 },{ 26, L"XP Olive", 3 },{ 27, L"XP Olive Dark Mode", 3 },{ 28, L"XP Silver", 3 },{ 29, L"XP Silver Dark Mode", 3 },{ 30, L"Windows 2000", 3 },{ 31, L"Windows 2000 Dark Mode", 3 },{ 32, L"98 And ME", 3 },{ 33, L"98 And ME Dark Mode", 3 },{ 34, L"95 And NT", 3 },{ 35, L"95 And NT Dark Mode", 3 },{ 36, L"Windows 3.x", 3 },{ 37, L"Windows 3.x Dark Mode", 3 } };
const int glassThemeCount = (int)(sizeof glassThemes / sizeof *glassThemes);
const wchar_t* glassName(int p) { for (auto& t : glassThemes) if (t.id == p) return t.name; for (auto& t : cfg.themes) if (t.id == p) return t.name.c_str(); return L"Your Own"; }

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

// ---- surfaces ----
// Drawn from arithmetic, not pictures, and made to repeat without a seam. Black and white at different strengths, over the tint.
static const int TW = 512, TH = 128;
static const Pix& texture(int kind) {
    static Pix made[5]; Pix& p = made[kind]; if (p.w) return p; int w = kind == SURF_CARBON ? 8 : TW, h = kind == SURF_CARBON ? 8 : TH; std::vector<float> v((size_t)w * h); const float P = 6.2831853f;
    if (kind == SURF_CARBON) for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { bool up = (x / 4 + y / 4) & 1; int q = up ? y % 4 : x % 4; static const float s[] = { -.20f, .16f, .24f, .02f }; v[y * 8 + x] = s[q] * (up ? 1.f : .62f); }
    else {
        UINT32 r = 12345; auto rnd = [&] { r = r * 1664525 + 1013904223; return (r >> 8 & 0xFFFF) / 65535.f - .5f; }; std::vector<float> n(w);
        for (int y = 0; y < h; y++) {                   // streaks: noise smoothed a long way along each line
            float row = rnd() * .5f; for (auto& q : n) q = rnd(); int R = kind == SURF_WOOD ? 22 : 40; float sum = 0; for (int i = -R; i <= R; i++) sum += n[(i + w) % w];
            for (int x = 0; x < w; x++) { v[(size_t)y * w + x] = (sum / sqrtf(2.f * R + 1) * .9f + row) * (kind == SURF_WOOD ? .20f : .26f); sum += n[(x + R + 1) % w] - n[(x - R + w) % w]; }
        }
        if (kind == SURF_WOOD) for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            float X = P * x / w, Y = P * y / h, warp = 1.5f * sinf(X + .7f) + .9f * sinf(2 * X + 2 * Y) + .45f * sinf(5 * X - Y + 1), ring = sinf(9 * Y + 2.2f * warp), fine = sinf(23 * Y + 3.1f * warp + 2);
            float dark = ring > 0 ? ring * ring * ring : 0; v[(size_t)y * w + x] += .07f - .34f * dark - .07f * fine;
        }
    }
    Pix q; q.w = w; q.h = h; q.px.resize(v.size()); for (size_t i = 0; i < v.size(); i++) { UINT32 a = (UINT32)(std::min(1.f, fabsf(v[i])) * 255); q.px[i] = v[i] > 0 ? a << 24 | a << 16 | a << 8 | a : a << 24; } p = std::move(q); return p;
}
static void surface(ID2D1RenderTarget* t, D2D1_RECT_F all, const Glass& g, bool across, float a) {
    if (g.surface < SURF_METAL) return; const Pix& p = texture(g.surface); ComPtr<ID2D1Bitmap> m; ComPtr<ID2D1BitmapBrush> b; t->CreateBitmap(D2D1::SizeU(p.w, p.h), p.px.data(), p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); if (!m) return;
    auto x = across ? D2D1::Matrix3x2F::Rotation(90) : D2D1::Matrix3x2F::Identity(); t->CreateBitmapBrush(m.Get(), D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_WRAP, D2D1_EXTEND_MODE_WRAP, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR), D2D1::BrushProperties(a, x), &b); if (b) t->FillRectangle(all, b.Get());
}

// ---- trays ----
static const float LIP = 3;
static float trayLean(float thick) { return thick * .42f; }
float trayReach(const Glass& g, float thick) { return g.tray ? ceilf(thick * .34f) : 0; }
std::vector<D2D1_POINT_2F> trayShape(D2D1_RECT_F r, int edge, float n, float shift) {        // grow: outwards all round; shift: towards the screen edge
    bool across = edge == ABE_LEFT || edge == ABE_RIGHT; float T = across ? r.right - r.left : r.bottom - r.top, s0 = across ? r.top : r.left, s1 = across ? r.bottom : r.right, in = std::min(trayLean(T), (s1 - s0) / 3), a = -n + shift, b = T - LIP + n + shift;
    auto pt = [&](float s, float d) { return edge == ABE_BOTTOM ? D2D1::Point2F(s, r.top + d) : edge == ABE_TOP ? D2D1::Point2F(s, r.bottom - d) : edge == ABE_LEFT ? D2D1::Point2F(r.right - d, s) : D2D1::Point2F(r.left + d, s); };
    return { pt(s0 + in - n, a), pt(s1 - in + n, a), pt(s1 + n, b), pt(s0 - n, b) };
}
static ComPtr<ID2D1Geometry> trayPath(ID2D1RenderTarget* t, const std::vector<D2D1_POINT_2F>& p, float r) {
    ComPtr<ID2D1Factory> f; t->GetFactory(&f); ComPtr<ID2D1PathGeometry> g; ComPtr<ID2D1GeometrySink> s; if (FAILED(f->CreatePathGeometry(&g)) || FAILED(g->Open(&s))) return 0; size_t n = p.size();
    for (size_t i = 0; i < n; i++) {
        auto v = p[i], a = p[(i + n - 1) % n], b = p[(i + 1) % n]; auto to = [&](D2D1_POINT_2F q) { float dx = q.x - v.x, dy = q.y - v.y, l = std::max(.01f, sqrtf(dx * dx + dy * dy)), k = std::min(r, l / 2) / l; return D2D1::Point2F(v.x + dx * k, v.y + dy * k); };
        if (!i) s->BeginFigure(to(a), D2D1_FIGURE_BEGIN_FILLED); else s->AddLine(to(a)); s->AddQuadraticBezier(D2D1::QuadraticBezierSegment(v, to(b)));
    }
    s->EndFigure(D2D1_FIGURE_END_CLOSED); if (FAILED(s->Close())) return 0; return g;
}

static UINT32 rgbOf(COLORREF c) { return GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c); }
static UINT32 darker(UINT32 c, float k) { return (UINT32)((c >> 16 & 255) * k) << 16 | (UINT32)((c >> 8 & 255) * k) << 8 | (UINT32)((c & 255) * k); }
#include "glasswindows.h"
void glassPanel(ID2D1RenderTarget* t, D2D1_RECT_F r, const Glass& g, float k) {
    ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(col(rgbOf(glassTint(g)), g.intensity * 2.55f), &b); if (b) t->FillRectangle(r, b.Get()); surface(t, r, g, false, std::min(1.f, g.intensity / 60.f));
    float sn = g.shine / 50.f, h = r.bottom - r.top; if (sn <= 0) return; auto st = [](float p, UINT32 c, float a) { return D2D1::GradientStop(p, col(c, a)); }; auto fill = [&](ComPtr<ID2D1Brush> q) { if (q) t->FillRectangle(r, q.Get()); };
    if (g.surface == SURF_GLOSS) { fill(gradient(t, { 0, r.top }, { 0, r.bottom }, { st(0, 0xFFFFFF, 90 * sn), st(.3f, 0xFFFFFF, 24 * sn), st(.55f, 0, 0), st(1, 0, 44 * sn) })); return; }
    fill(gradient(t, { 0, r.top }, { 0, r.top + std::min(h, 110 * k) }, { st(0, 0xFFFFFF, 44 * sn), st(.25f, 0xFFFFFF, 20 * sn), st(1, 0xFFFFFF, 0) }));
    if (g.surface == SURF_GLASS) { float n = 620 * k; auto w = [&](float q, float a) { return st(q / 14, 0xFFFFFF, a * sn); }; fill(gradient(t, { r.left, r.top }, { r.left + n, r.top - .65f * n }, { w(0,0), w(1,0), w(2.1f,17), w(3.8f,0), w(4.2f,0), w(4.65f,9), w(5.3f,0), w(14,0) }, true)); }
}

// The inside of the glass at the dock's full possible length. Kept between frames: only the outline changes while icons zoom.
ComPtr<ID2D1Bitmap> glassFace(ID2D1RenderTarget* rt, D2D1_RECT_F bar, int edge, bool floating, const Glass& g, ID2D1Bitmap* behind, D2D1_RECT_F at, const GlassSpot* spot) {
    if (!floating) runPast(bar, edge, g); ComPtr<ID2D1BitmapRenderTarget> t; ComPtr<ID2D1Bitmap> out; float ox = bar.left, oy = bar.top; D2D1_RECT_F all = { 0, 0, bar.right - ox, bar.bottom - oy };
    if (FAILED(rt->CreateCompatibleRenderTarget(D2D1::SizeF(all.right, all.bottom), &t))) return out; bool across = edge == ABE_LEFT || edge == ABE_RIGHT; float T = across ? all.right : all.bottom, sn = g.shine / 50.f;
    t->BeginDraw(); t->Clear(D2D1::ColorF(0, 0)); if (behind) t->DrawBitmap(behind, D2D1::RectF(at.left - ox, at.top - oy, at.right - ox, at.bottom - oy), 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    if (glassOfWindows(g)) { auto q = [&](float d) { return edge == ABE_BOTTOM ? D2D1::Point2F(0, d) : edge == ABE_TOP ? D2D1::Point2F(0, T - d) : edge == ABE_LEFT ? D2D1::Point2F(T - d, 0) : D2D1::Point2F(d, 0); }; winBar(t.Get(), all, q(0), q(T), g, behind != 0, spot); if (SUCCEEDED(t->EndDraw())) t->GetBitmap(&out); return out; }
    COLORREF c = glassTint(g); ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(col(GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c), g.classic && g.intensity == 39 ? 100.f : g.intensity * 2.55f), &b); t->FillRectangle(all, b.Get()); surface(t.Get(), all, g, across, std::min(1.f, g.intensity / 60.f));
    auto pt = [&](float s, float d) { return edge == ABE_BOTTOM ? D2D1::Point2F(s, d) : edge == ABE_TOP ? D2D1::Point2F(s, T - d) : edge == ABE_LEFT ? D2D1::Point2F(T - d, s) : D2D1::Point2F(d, s); };
    auto st = [](float p, UINT32 c, float a) { return D2D1::GradientStop(p, col(c, a)); }; auto fill = [&](ComPtr<ID2D1Brush> q) { if (q) t->FillRectangle(all, q.Get()); };
    if (sn > 0 && g.surface == SURF_GLOSS) fill(gradient(t.Get(), pt(0, 0), pt(0, T), { st(0, 0xFFFFFF, 150 * sn), st(.44f, 0xFFFFFF, 62 * sn), st(.5f, 0, 10 * sn), st(.74f, 0, 46 * sn), st(1, 0xFFFFFF, 40 * sn) }));
    else if (sn > 0 && g.surface != SURF_GLASS) fill(gradient(t.Get(), pt(0, 0), pt(0, T), { st(0, 0xFFFFFF, 60 * sn), st(.4f, 0xFFFFFF, 10 * sn), st(1, 0, 60 * sn) }));
    else if (sn > 0) {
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
    if (g.tray) {
        auto path = [&](float n, float shift) { return trayPath(t, trayShape(bar, edge, n, shift), std::max(0.f, r + n)); }; ComPtr<ID2D1Geometry> p;
        if (sh > 0) { static const BYTE a[] = { 40, 30, 22, 16, 11, 7, 4 }; for (int i = 0; i < 7; i++) if ((p = path(i + .5f, LIP)) != 0) t->DrawGeometry(p.Get(), pen(0, a[i] * sh), 1); }
        UINT32 side = darker(rgbOf(glassTint(g)), .45f); if ((p = path(0, LIP)) != 0) t->FillGeometry(p.Get(), pen(side, std::min(255.f, 90 + g.intensity * 1.65f)));      // the front of the tray
        if ((p = path(0, 0)) == 0) return; if (face) { ComPtr<ID2D1BitmapBrush> f; t->CreateBitmapBrush(face, D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR), D2D1::BrushProperties(1, D2D1::Matrix3x2F::Translation(whole.left, whole.top)), &f); if (f) t->FillGeometry(p.Get(), f.Get()); }
        if (bo > 0) { bool light = g.rim == 0xFFFFFF; if (ComPtr<ID2D1Geometry> o = path(-.5f, LIP)) t->DrawGeometry(o.Get(), pen(light ? 0x2A3A4A : darker(side, .6f), 150 * bo), 1); if (ComPtr<ID2D1Geometry> i = path(-1.5f, 0)) t->DrawGeometry(i.Get(), pen(0xFFFFFF, 58 * bo), 1); if (ComPtr<ID2D1Geometry> i = path(-.5f, 0)) t->DrawGeometry(i.Get(), pen(g.rim >= 0 ? (UINT32)g.rim : 0x182B3B, 190 * bo), 1); }
        return;
    }
    if (sh > 0) {
        if (g.classic) { static const BYTE a[] = { 108, 88, 71, 55, 41, 29, 20, 12, 6 }; for (int i = 0; i < 9; i++) t->DrawRoundedRectangle(grow(i + .5f), pen(0x494949, a[i] * sh), 1); }
        else { static const BYTE a[] = { 42, 32, 24, 18, 13, 9, 6, 3 }; for (int i = 0; i < 8; i++) t->DrawRoundedRectangle(grow(i + .5f), pen(0, a[i] * sh), 1); }
    }
    if (face) { ComPtr<ID2D1BitmapBrush> f; t->CreateBitmapBrush(face, D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR), D2D1::BrushProperties(1, D2D1::Matrix3x2F::Translation(whole.left, whole.top)), &f); if (f) t->FillRoundedRectangle(grow(0), f.Get()); }
    if (bo > 0 && glassOfWindows(g)) { winEdge(t, bar, r, g); return; }
    if (bo > 0) {
        auto in = [&](float n) { auto q = grow(-n); q.radiusX = q.radiusY = std::max(0.f, r - n); return q; };
        if (g.rim >= 0) {
            bool light = (g.rim >> 16 & 255) + (g.rim >> 8 & 255) + (g.rim & 255) > 600; t->DrawRoundedRectangle(in(.5f), pen((UINT32)g.rim, 215 * bo), 1); t->DrawRoundedRectangle(in(1.5f), pen(0xFFFFFF, (light ? 84 : 105) * bo), 1); if (light) t->DrawRoundedRectangle(in(2.5f), pen(0xFFFFFF, 30 * bo), 1);
        } else if (g.classic) t->DrawRoundedRectangle(in(.5f), pen(0x71797E, 254 * bo), 1);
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
    if (g.surface == SURF_GREY || g.surface == SURF_THREE) { const WinLook o = winLook(g); line(at, o.dim, 255); line(at + 1, o.lit, 255); } else if (g.surface == SURF_FLAT) line(at, winLook(g).edge, 255); else if (g.classic) line(at, 0x71797E, 254); else { line(at, 0x152534, 110); line(at + 1, 0xFFFFFF, 90); }
}
