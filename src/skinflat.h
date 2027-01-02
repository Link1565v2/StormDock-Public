// The flat looks of Windows 10 and 11, and Windows 3.x's frame. All drawn from colours and shapes. Part of skins.cpp.
#pragma once

// ---- Windows 10's and 11's: plain colours, thin signs, buttons that only show when pointed at ----
struct FlatBar { UINT32 back, line, ink, hot, front, accent, mark; };       // line: along the top, or the same as back. mark: under a button that isn't the one in use
static FlatBar flatBar(const WindowSkin& s) {       // its marks are in Windows' accent colour, and all of it when Windows is set to show that there
    const WinAccent a = winAccent(); if (a.bar) { const UINT32 b = a.c[4]; const bool pale = light(b) > .6; const UINT32 ink = pale ? 0x1A1A1A : 0xFFFFFF, mark = pale ? a.c[6] : a.c[1]; return { b, b, ink, mix(b, ink, .12), mix(b, ink, .24), mark, mark }; }
    if (s.look == L"win11-night") return { 0x1C1C1C, 0x343434, 0xFFFFFF, 0x2D2D2D, 0x3A3A3A, a.c[1], 0x9A9A9A };
    if (skinEleven(s)) return { 0xF3F3F3, 0xDCDCDC, 0x1A1A1A, 0xFAFAFA, 0xFFFFFF, a.c[4], 0x8A8A8A };
    return { 0x101010, 0x101010, 0xFFFFFF, 0x2C2C2C, 0x444444, a.c[1], a.c[1] };
}
static UINT32 flatCap(const WindowSkin& s) { const bool dark = ourNight(s.look.c_str()); return skinEleven(s) ? dark ? 0x202020 : 0xF3F3F3 : dark ? 0 : 0xFFFFFF; }
static bool tinted(const WindowSkin& s) { return cfg.skinTint && !s.own && s.buttons == 2; }       // the grey looks, 3.x to 2000, when asked to take it on their title bars
static WindowSkin accented(WindowSkin s) {       // the title bar in Windows' accent colour, when Windows is set to. Not one given a colour of its own
    if (tinted(s)) {        // one colour for those that had one, or a fade as steep as the look's own: dark to bright in 98, on to pale in ME and 2000
        const UINT32 c = winAccent().c[3]; const double a = light(s.cap[0]), b = light(s.cap[5]); const bool fade = b - a > .05, pale = b > .5; const UINT32 from = !fade ? c : mix(c, 0, pale ? .3 : .45), to = !fade ? c : mix(c, 0xFFFFFF, pale ? .6 : .1);
        for (auto& k : s.cap) k = mix(from, to, fade ? std::min(1., std::max(0., (light(k) - a) / (b - a))) : 0); if (s.dark) for (auto& k : s.cap) k = mix(k, 0x0C0C0C, .25); if (light(mix(from, to, .2)) > .6) s.text = 0; return s;
    }
    if (!skinFlat(s) || s.cap[0] != flatCap(s)) return s; const WinAccent a = winAccent(); if (!a.titles) return s;
    const UINT32 c = a.c[3]; for (auto& k : s.cap) k = c; s.side = c; s.edge = mix(c, 0, .25); s.text = s.glyph = light(c) > .6 ? 0x1A1A1A : 0xFFFFFF; s.btnA = mix(c, s.text, .14); s.btnB = mix(c, s.text, .26); return s;
}
static Str accentKey() { const WinAccent a = winAccent(); Str k = L"\naccent"; for (UINT32 v : a.c) k += L" " + num(v); return k + (a.titles ? L" t" : L"") + (a.bar ? L" b" : L""); }
static void flatRound(RT* t, D2D1_RECT_F r, float rad, UINT32 c, float a = 1) { ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(col(c, a), &b); t->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), b.Get()); }
// The title bar (which 3), or an edge as sidePart counts them: one flat colour with a single line round the outside
static Pix flatFrame(const WindowSkin& s, bool on, int w, int h, float k, int which) {
    Pix p; p.w = w; p.h = h; p.px.assign((size_t)w * h, 0xFF000000 | (which == 3 ? on ? s.cap[0] : s.off[0] : on ? s.side : s.sideOff));
    const int u = std::max(1, (int)(k + .25f)); const UINT32 e = 0xFF000000 | (on ? s.edge : s.edgeOff); const bool top = which == 3, foot = which == 2;
    const int r = top ? (int)(s.radius * k + .5f) : foot && s.foot ? std::min((int)(s.radius * k + .5f), h) : 0;
    auto in = [&](int x, int y) { int d = foot ? h - 1 - y : y; if (d < 0) return false; int n = skinInset(r, d); return x >= n && x < w - n; };
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
        UINT32& v = p.px[(size_t)y * w + x];
        bool l = which != 1 && x < u, rt = which != 0 && x >= w - u, v1 = top && y < u || foot && y >= h - u;
        if (r) { if (!in(x, y)) { v = 0; continue; } l = !in(x - u, y); rt = !in(x + u, y); v1 = !in(x, foot ? y + u : y - u) || top && y < u || foot && y >= h - u; }
        if (l || rt || v1) v = e;
    }
    return p;
}
static void flatButton(RT* t, const WindowSkin& s, int which, int state, float W, float H, float k) {
    const bool x = which == SB_CLOSE, hot = state == SS_HOT, dn = state == SS_DOWN, win11 = skinEleven(s);
    const int sg = state == SS_OFF ? -1 : x ? s.closeSign : s.btnSign; if (sg >= 0) { const UINT32 c = x ? s.closeA : s.btnA; box(t, { 0, 0, W, H }, dn ? mix(c, 0, .2) : hot ? mix(c, sg, .18) : state == SS_QUIET ? mix(c, s.off[0], .5) : c); } else if (hot || dn) box(t, { 0, 0, W, H }, x ? dn ? s.closeB : s.closeA : dn ? s.btnB : s.btnA);
    const UINT32 own = state == SS_QUIET && (light(s.glyph) > .5) == (light(s.off[0]) > .5) ? light(s.off[0]) > .5 ? 0x1A1A1A : 0xFFFFFF : s.glyph;       // an accent coloured title bar is pale again when not in use
    const UINT32 ink = sg >= 0 ? (UINT32)sg : x && (hot || dn) ? 0xFFFFFF : state == SS_OFF || state == SS_QUIET ? mix(own, s.off[0], state == SS_OFF ? .78 : .6) : s.glyph;
    ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(col(ink), &b);
    const float u = std::max(1.f, floorf(k + .25f)), z = floorf(10 * k + .5f), X = floorf((W - z) / 2), Y = floorf((H - z) / 2);
    auto rect = [&](float l, float tp, float r, float bt) { t->FillRectangle({ l, tp, r, bt }, b.Get()); };
    auto frame = [&](float l, float tp, float n) {        // a square, rounded on Windows 11
        if (win11) { t->DrawRoundedRectangle(D2D1::RoundedRect({ l + u / 2, tp + u / 2, l + n - u / 2, tp + n - u / 2 }, 2 * k, 2 * k), b.Get(), u); return; }
        rect(l, tp, l + n, tp + u); rect(l, tp + n - u, l + n, tp + n); rect(l, tp, l + u, tp + n); rect(l + n - u, tp, l + n, tp + n);
    };
    if (which == SB_MIN) { float y = Y + floorf(z / 2); rect(X, y, X + z, y + u); }
    else if (which == SB_MAX) frame(X, Y, z);
    else if (which == SB_RESTORE) { float n = z - 2 * u; frame(X, Y + 2 * u, n); rect(X + 2 * u, Y, X + z, Y + u); rect(X + z - u, Y, X + z, Y + n); rect(X + 2 * u, Y, X + 3 * u, Y + 2 * u); rect(X + n, Y + n - u, X + z, Y + n); }
    else { t->DrawLine({ X, Y }, { X + z, Y + z }, b.Get(), u); t->DrawLine({ X + z, Y }, { X, Y + z }, b.Get(), u); }
}
static void flatTaskbar(RT* t, const WindowSkin& s, int which, int state, float W, float H, float k) {       // as barPart's
    const FlatBar c = flatBar(s); const bool win11 = skinEleven(s); const float u = std::max(1.f, floorf(k + .25f));
    if (which < 2) { box(t, { 0, 0, W, H }, c.back); if (c.line != c.back) box(t, { 0, 0, W, u }, c.line); return; }
    if (which == 2) { if (state) flatRound(t, win11 ? D2D1_RECT_F{ 3 * k, 4 * k, W - 3 * k, H - 4 * k } : D2D1_RECT_F{ 0, 0, W, H }, win11 ? 5 * k : 0, state == 2 ? c.front : c.hot); return; }
    const bool front = state == 2, hot = state == 1, wants = state == 3; const UINT32 flash = light(c.ink) < .5 ? win11 ? 0xF6D0D4 : 0xFFB070 : win11 ? 0x8E2A20 : 0xA1561F, call = win11 && light(c.ink) < .5 ? 0xC42B1C : win11 ? 0xFFB3AB : light(c.ink) < .5 ? 0xB84A00 : 0xFF7200;
    if (win11) {
        D2D1_RECT_F r{ u, u, W - u, H - u };
        if (front || hot || wants) { flatRound(t, r, 5 * k, c.line); flatRound(t, { r.left + u, r.top + u, r.right - u, r.bottom - u }, 4 * k, wants ? flash : front ? c.front : c.hot); }
        const float n = front || wants ? 16 * k : 6 * k, mid = 17 * k; flatRound(t, { mid - n / 2, H - 4 * k, mid + n / 2, H - k }, 1.5f * k, wants ? call : front ? c.accent : c.mark);       // under the icon, in the part that isn't stretched
    } else {
        if (front || hot || wants) box(t, { 0, 0, W, H }, wants ? flash : front ? c.front : c.hot);
        const float in = front || wants ? 0 : 4 * k; box(t, { in, H - 2 * u, W - in, H }, wants ? call : c.accent);
    }
}
static void flatArrow(RT* t, int way, float W, float H, float k, bool win11, UINT32 c) {
    ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(col(c), &b);
    ComPtr<ID2D1Factory> fa; ComPtr<ID2D1PathGeometry> g; ComPtr<ID2D1GeometrySink> i; t->GetFactory(&fa); fa->CreatePathGeometry(&g); if (!g || FAILED(g->Open(&i))) return; const float z = 3.5f * k, y = z / 2, mx = W / 2, my = H / 2;
    auto at = [&](float a, float d) { return way == 0 ? D2D1_POINT_2F{ mx + a, my + d } : way == 1 ? D2D1_POINT_2F{ mx + a, my - d } : way == 2 ? D2D1_POINT_2F{ mx + d, my + a } : D2D1_POINT_2F{ mx - d, my + a }; };
    i->BeginFigure(at(-z, y), win11 ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW); i->AddLine(at(0, y - z)); i->AddLine(at(z, y)); i->EndFigure(win11 ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN); i->Close();
    if (win11) t->FillGeometry(g.Get(), b.Get()); else t->DrawGeometry(g.Get(), b.Get(), 1.6f * k);
}
static void flatInside(RT* t, int which, int way, int state, float W, float H, float k, const WindowSkin& s) {       // as insidePart's
    const bool win11 = skinEleven(s), over = state == 1, dn = state == 2, dim = state == 3, side = which == 3 ? way > 1 : way == 1; const float u = std::max(1.f, floorf(k + .25f)); D2D1_RECT_F all{ 0, 0, W, H };
    if (ourNight(s.look.c_str())) {       // the same shapes in the dark mode's colours
        const UINT32 bed = win11 ? 0x2C2C2C : 0x171717; if (which == 2) return;
        if (which == 1) { box(t, all, bed); if (!win11) { box(t, all, dn ? 0xA6A6A6 : over ? 0x7A7A7A : 0x4D4D4D); return; } const float in = over || dn ? 4 * k : 5 * k; D2D1_RECT_F r = side ? D2D1_RECT_F{ 0, in, W, H - in } : D2D1_RECT_F{ in, 0, W - in, H }; flatRound(t, r, std::min(r.right - r.left, r.bottom - r.top) / 2, dn ? 0xC0C0C0 : 0x9F9F9F); return; }
        if (which == 4 || which == 5) { box(t, all, which == 4 ? over ? 0x434343 : dn ? 0x505050 : win11 ? 0x202020 : 0x191919 : win11 ? 0x202020 : 0x333333); if (which == 4) box(t, { W - u, 0, W, H }, 0x464646), box(t, { 0, H - u, W, H }, 0x464646); else box(t, { 0, 0, W, u }, 0x464646); return; }
        box(t, all, which == 3 && !win11 && (over || dn) ? dn ? 0xA6A6A6 : 0x373737 : bed); if (which == 0) return; flatArrow(t, way, W, H, k, win11, dim ? 0x555555 : dn && !win11 ? 0x171717 : over || dn ? 0xE0E0E0 : 0x9F9F9F); return;
    }
    if (which == 0) { box(t, all, win11 ? 0xF9F9F9 : 0xF0F0F0); return; }
    if (which == 1) { if (!win11) { box(t, all, dn ? 0x606060 : over ? 0xA6A6A6 : 0xCDCDCD); return; } box(t, all, 0xF9F9F9); const float in = over || dn ? 4 * k : 5 * k; D2D1_RECT_F r = side ? D2D1_RECT_F{ 0, in, W, H - in } : D2D1_RECT_F{ in, 0, W - in, H }; flatRound(t, r, std::min(r.right - r.left, r.bottom - r.top) / 2, dn ? 0x6A6A6A : 0x8A8A8A); return; }
    if (which == 2) return;       // no grip
    if (which == 4) { box(t, all, over ? 0xD9EBF9 : dn ? 0xBCDCF4 : win11 ? 0xF9F9F9 : 0xFFFFFF); box(t, { W - u, 0, W, H }, 0xE5E5E5); box(t, { 0, H - u, W, H }, 0xE5E5E5); return; }
    if (which == 5) { box(t, all, win11 ? 0xF3F3F3 : 0xF0F0F0); box(t, { 0, 0, W, u }, 0xE0E0E0); return; }
    box(t, all, !win11 && dn ? 0x606060 : !win11 && over ? 0xDADADA : win11 ? 0xF9F9F9 : 0xF0F0F0);
    flatArrow(t, way, W, H, k, win11, dim ? 0xBFBFBF : !win11 && dn ? 0xFFFFFF : win11 ? over || dn ? 0x4A4A4A : 0x8A8A8A : 0x606060);
}

// ---- Windows 3.x: a wide grey border between two black lines, notched near its corners, a plain title bar, and the box at the top left that closes ----
static Pix win3Frame(const WindowSkin& s, bool on, int w, int h, float k, int which) {       // which: as sidePart's, or 3 for the title bar
    Pix p; p.w = w; p.h = h; p.px.assign((size_t)w * h, 0xFF000000 | toned(s.side));
    const int u = std::max(1, (int)(k + .25f)), m = std::max(3 * u, (int)(s.border * k + .5f)), notch = (int)(s.height * k + .5f);
    auto fill = [&](int l, int t, int r, int b, UINT32 c) { for (int y = std::max(0, t); y < std::min(h, b); y++) for (int x = std::max(0, l); x < std::min(w, r); x++) p.px[(size_t)y * w + x] = 0xFF000000 | c; };
    if (which == 3) {
        fill(m, m, w - m, h - u, s.dark || on ? on ? s.cap[0] : s.off[0] : toned(s.off[0]));
        fill(0, 0, w, u, 0); fill(0, 0, u, h, 0); fill(w - u, 0, w, h, 0);
        fill(m - u, m - u, w - m + u, m, 0); fill(m - u, m - u, m, h, 0); fill(w - m, m - u, w - m + u, h, 0); fill(m, h - u, w - m, h, 0);
        fill(notch, 0, notch + u, m, 0); fill(w - notch - u, 0, w - notch, m, 0);
    } else if (which == 2) {
        fill(0, h - u, w, h, 0); fill(0, 0, u, h, 0); fill(w - u, 0, w, h, 0); fill(m - u, 0, w - m + u, u, 0);
        fill(notch, h - m, notch + u, h, 0); fill(w - notch - u, h - m, w - notch, h, 0);
    } else { const int out = which ? w - u : 0, inner = which ? 0 : w - u; fill(out, 0, out + u, h, 0); fill(inner, 0, inner + u, h, 0); }
    return p;
}
static void win3Button(RT* t, const WindowSkin& s, int which, int state, float W, float H, float k) {
    const float u = std::max(1.f, floorf(k + .25f)); const bool dn = state == SS_DOWN, dim = state == SS_OFF;
    box(t, { 0, 0, W, H }, which == SB_CLOSE ? s.closeSign >= 0 ? INK_ON | s.closeB : s.btnB : s.btnSign >= 0 ? INK_ON | s.btnB : s.btnB);
    ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(col(dim ? 0x808080 : s.btnSign >= 0 ? INK_ON | s.btnSign : inkOn(0)), &b);
    if (which == SB_CLOSE) {       // the box with a bar across it
        box(t, { W - u, 0, W, H }, 0);
        const float l = floorf(3 * k), r = W - floorf(4 * k), y = floorf(H / 2 - u);
        box(t, { l + u, y + u, r + u, y + 4 * u }, 0x808080); box(t, { l, y, r, y + 3 * u }, 0); box(t, { l + u, y + u, r - u, y + 2 * u }, 0xFFFFFF);
        if (dn) box(t, { 0, 0, W - u, H }, 0, .35f);
        return;
    }
    box(t, { 0, 0, u, H }, 0);
    box(t, { u, 0, W, u }, dn ? 0x808080 : 0xFFFFFF); box(t, { u, 0, 2 * u, H }, dn ? 0x808080 : 0xFFFFFF);
    if (!dn) { box(t, { 2 * u, H - 2 * u, W, H }, 0x808080); box(t, { u, H - u, W, H }, 0x808080); box(t, { W - 2 * u, u, W, H }, 0x808080); }
    const float cx = floorf(W / 2) + u + (dn ? u : 0), cy = floorf(H / 2) + (dn ? u : 0);
    auto arrow = [&](float y, bool down) { for (int i = 0; i < 4; i++) { const float half = floorf((down ? 3.5f - i : .5f + i) * k + .5f); box(t, { cx - half, y + i * u, cx + half, y + (i + 1) * u }, dim ? 0x808080 : 0); } };
    if (which == SB_MIN) arrow(cy - 2 * u, true); else if (which == SB_MAX) arrow(cy - 2 * u, false); else { arrow(cy - 5 * u, false); arrow(cy + u, true); }
}
