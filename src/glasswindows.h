// The looks of Windows itself for docks and fences: a dock takes after that version's taskbar, and a fence after its windows. Drawn from
// measured colours; no picture in here is Microsoft's. In glass.cpp. A theme's tint is what the accent colour stands in for.
#pragma once
static double lum(UINT32 c) { return ((c >> 16 & 255) * .3 + (c >> 8 & 255) * .59 + (c & 255) * .11) / 255; }
static UINT32 mixTo(UINT32 a, UINT32 b, double f) { UINT32 o = 0; f = std::min(1., std::max(0., f)); for (int s = 0; s < 24; s += 8) { double x = a >> s & 255, y = b >> s & 255; o |= (UINT32)(x + (y - x) * f + .5) << s; } return o; }
static UINT32 shifted(UINT32 v, UINT32 was, UINT32 now) { double w = lum(was), d = lum(v) - w; return was == now ? v : d > 0 ? mixTo(now, 0xFFFFFF, d / std::max(.05, 1 - w)) : mixTo(now, 0, -d / std::max(.05, w)); }        // as light or dark beside the new colour as it was beside the old
UINT32 greyIn(UINT32 grey, UINT32 accent) {       // a grey as light as it was, with some of a colour in it
    double y = lum(grey), a = lum(accent); UINT32 full = y > a ? mixTo(accent, 0xFFFFFF, (y - a) / std::max(.01, 1 - a)) : mixTo(accent, 0, (a - y) / std::max(.01, a)); return mixTo(grey, full, .6);
}
// The two Aero looks are see-through all over while Windows' transparency is on, and solid while it is off, as Aero was
static int aeroDeep(const Glass& g) { return transparencyOn() ? g.intensity : std::max(g.intensity, 92); }
bool glassOfWindows(const Glass& g) { return g.surface >= SURF_SEVEN; }
struct WinLook { std::vector<std::pair<float, UINT32>> bar, cap; UINT32 capTo = 0, body[2]{}, side = 0, edge = 0, lit = 0, dim = 0, deep = 0; bool across = false; };       // bar: a dock, from the desktop inwards. cap: a fence's heading, downwards, or across to capTo
static WinLook winLook(const Glass& g) {
    WinLook o; UINT32 t = rgbOf(glassTint(g)); const bool mine = g.matchWindows; if (mine && g.dark) t = mixTo(t, 0, .62);
    if (g.surface == SURF_XP) {
        static const struct { UINT32 rim, main, body[2], side; std::vector<std::pair<float, UINT32>> bar, cap; } K[] = {
            { 0x0831D9, 0x245DDB, { 0x7BA2E7, 0x6375D6 }, 0x0855DD, { { 0, 0x3168D5 }, { .035f, 0x3888E9 }, { .07f, 0x4993E6 }, { .1f, 0x307BE5 }, { .18f, 0x245DD7 }, { .27f, 0x2257D5 }, { .88f, 0x2561DE }, { .93f, 0x235BD9 }, { .97f, 0x1E50C4 }, { 1, 0x1941A5 } }, { { 0, 0x3D95FF }, { .06f, 0x005CE9 }, { .16f, 0x0053E1 }, { .5f, 0x026AFE }, { .85f, 0x0064FC }, { 1, 0x0143CF } } },
            { 0x758D5E, 0xADBD85, { 0xCCD9AD, 0xA5BD84 }, 0xA8BA84, { { 0, 0x8BA169 }, { .035f, 0xEAF5C9 }, { .07f, 0xE0E7B8 }, { .1f, 0xC2CD95 }, { .18f, 0xAFBC84 }, { .25f, 0xA8B680 }, { .57f, 0xADBD85 }, { .78f, 0xC2CD95 }, { .9f, 0xBBC98F }, { .96f, 0xA7B680 }, { 1, 0x96A867 } }, { { 0, 0xEAF5C9 }, { .06f, 0xB0BE86 }, { .16f, 0xA7B580 }, { .5f, 0xC0CC94 }, { .85f, 0xBAC88E }, { 1, 0x96A867 } } },
            { 0x66667E, 0xBBBDCD, { 0xC4C8D4, 0xB1B3C8 }, 0xB8B9C8, { { 0, 0x7D7E99 }, { .035f, 0xDADCE8 }, { .07f, 0xFFFFFF }, { .1f, 0xDADCE8 }, { .15f, 0xB3B6C5 }, { .2f, 0x9A99B1 }, { .36f, 0xA8A9BF }, { .52f, 0xBBBDCD }, { .67f, 0xD7D7D7 }, { .9f, 0xECEBEC }, { .96f, 0xBFC4D4 }, { 1, 0x83829D } }, { { 0, 0xFFFFFF }, { .07f, 0xFFFFFF }, { .17f, 0xB8B8CC }, { .22f, 0xA4A3BE }, { .88f, 0xFFFFFF }, { .93f, 0xE4E3E3 }, { 1, 0x8C8CA4 } } } };
        int n = g.rim == 0x758D5E ? 1 : g.rim == 0x66667E ? 2 : 0; auto& k = K[n]; auto to = [&](UINT32 v) { UINT32 r = shifted(v, k.main, t); return g.dark && lum(r) > lum(t) ? mixTo(t, r, n ? .3 : .6) : r; };       // by night what shines only glimmers
        for (auto& q : k.bar) o.bar.push_back({ q.first, to(q.second) }); for (auto& q : k.cap) o.cap.push_back({ q.first, to(q.second) }); o.side = to(k.side); o.edge = to(mixTo(k.rim, 0, .1)); for (int i = 0; i < 2; i++) o.body[i] = g.dark ? mixTo(t, 0, i ? .62 : .5) : to(k.body[i]); return o;
    }
    if (g.surface == SURF_GREY || g.surface == SURF_THREE) {
        const UINT32 acc = rgbOf(glassTint(g)), face = !mine ? t : greyIn(g.dark ? 0x2E2E2E : 0xCACAC4, acc); const bool dark = lum(face) < .45; UINT32 a = g.rim < 0 ? 0x000080 : g.rim, b = a; if (g.shine > 0) b = a == 0x000080 ? 0x1084D0 : a == 0x0A246A ? 0xA6CAF0 : mixTo(a, 0xFFFFFF, .55);
        if (mine) a = g.dark ? mixTo(acc, 0, .3) : acc, b = g.shine > 0 ? mixTo(a, g.dark ? 0 : 0xFFFFFF, .5) : a; else if (g.dark) a = mixTo(a, 0, .1), b = mixTo(b, 0, .5);
        o.bar = { { 0, face }, { 1, face } }; o.cap = { { 0, a }, { 1, b } }; o.across = true; o.capTo = b; o.body[0] = o.body[1] = o.side = face; o.lit = dark ? mixTo(face, 0xFFFFFF, .3) : 0xFFFFFF; o.dim = mixTo(face, 0, dark ? .45 : .35); o.deep = mixTo(face, 0, dark ? .8 : .7); o.edge = g.surface == SURF_THREE ? 0 : o.deep; return o;
    }
    // Windows 10 and 11: one colour, and a thin line round it
    const bool dark = lum(t) < .5; const UINT32 page = mine ? g.dark ? mixTo(t, 0, .35) : mixTo(t, 0xFFFFFF, .84) : g.dark ? mixTo(t, 0, .2) : mixTo(t, 0xFFFFFF, .4);
    o.bar = { { 0, t }, { 1, t } }; o.cap = o.bar; o.capTo = t; o.body[0] = o.body[1] = o.side = page; o.edge = mixTo(t, dark ? 0xFFFFFF : 0, dark ? .2 : .2); return o;
}
static UINT32 inkOn(UINT32 c) { return lum(c) > .6 ? 0x16181C : 0xFFFFFF; }
bool glassInk(const Glass& g, bool heading, UINT32& ink) {       // the colour words need on a fence, where it isn't see-through
    if (g.surface < SURF_XP || g.intensity < 55) return false; const WinLook o = winLook(g); if (heading && o.across) { ink = inkOn(mixTo(o.cap[0].second, o.capTo, .2)); return true; }
    UINT32 mid = o.cap[0].second; for (auto& q : o.cap) if (q.first <= .5f) mid = q.second; ink = inkOn(heading ? mid : mixTo(o.body[0], o.body[1], .5)); return true;
}
static UINT32 greyAt(float l) { UINT32 v = (UINT32)(std::min(1.f, std::max(0.f, l)) * 255 + .5f); return v * 0x010101; }
// Glass that can only be laid over what is there. Windows 7's takes more of its colour the brighter that is, so how bright it is on the whole is asked for
static void sevenOver(const Glass& g, float light, UINT32& c, float& a) {
    const int deep = aeroDeep(g);
    UINT32 t = rgbOf(glassTint(g)); if (g.matchWindows && g.dark) t = mixTo(t, 0, .7); const UINT32 seen = sevenGlass(greyAt(light), t, deep, true);
    float q = deep / 38.f, keep = q <= 1 ? 1 - .51f * q : .49f - .44f * (deep - 38) / 62.f; a = 1 - keep; c = 0; for (int s = 0; s < 24; s += 8) { float v = ((seen >> s & 255) - light * 255 * keep) / std::max(.01f, a); c |= (UINT32)std::min(255.f, std::max(0.f, v + .5f)) << s; }
}
UINT32 glassSeven(const Glass& g, UINT32 behind) { const int deep = aeroDeep(g); UINT32 t = rgbOf(glassTint(g)); if (g.matchWindows && g.dark) t = mixTo(t, 0, .7); return sevenGlass(behind, t, deep, true); }
static UINT32 vistaTone(const Glass& g) { UINT32 t = rgbOf(glassTint(g)); return g.matchWindows && g.dark ? mixTo(t, 0, .75) : t; }
static void overlay(ID2D1RenderTarget* t, const Pix& p, D2D1_RECT_F r, float a = 1) { if (!p.w) return; ComPtr<ID2D1Bitmap> m; t->CreateBitmap(D2D1::SizeU(p.w, p.h), p.px.data(), p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); if (m) t->DrawBitmap(m.Get(), r, a, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR); }
static std::vector<D2D1_GRADIENT_STOP> stopsOf(const std::vector<std::pair<float, UINT32>>& v, float a) { std::vector<D2D1_GRADIENT_STOP> s; for (auto& q : v) s.push_back({ q.first, D2D1::ColorF(q.second, a) }); return s; }
// A dock's inside. a to b: from the side facing the desktop to the edge of the screen
static void winBar(ID2D1RenderTarget* t, D2D1_RECT_F all, D2D1_POINT_2F a, D2D1_POINT_2F b, const Glass& g, bool seen, const GlassSpot* at) {
    auto fill = [&](ComPtr<ID2D1Brush> q) { if (q) t->FillRectangle(all, q.Get()); }; auto flat = [&](UINT32 c, float al) { ComPtr<ID2D1SolidColorBrush> q; t->CreateSolidColorBrush(D2D1::ColorF(c, al), &q); if (q) t->FillRectangle(all, q.Get()); }; const float sn = g.shine / 50.f;
    if (g.surface == SURF_SEVEN) { if (!seen) { UINT32 c; float al; sevenOver(g, at ? at->light : .5f, c, al); flat(c, al); } }
    else if (g.surface == SURF_VISTA) {       // the same glass as its windows, with a little light along the side that faces the desktop. Its real taskbar was a dark grey with hardly anything to be seen through it
        flat(mixTo(vistaTone(g), 0, .1), std::min(1.f, aeroDeep(g) * .0111f)); auto s = [](float p, UINT32 c, float al) { return D2D1::GradientStop(p, D2D1::ColorF(c, al)); }; const float m = (g.dark ? .5f : 1) * std::min(1.f, sn); fill(gradient(t, a, b, { s(0, 0xFFFFFF, .3f * m), s(.47f, 0xFFFFFF, .08f * m), s(.5f, 0, .1f * m), s(1, 0, .04f * m) }));
    }
    else { fill(gradient(t, a, b, stopsOf(winLook(g).bar, g.intensity / 100.f))); return; }
    if (at && sn > 0) overlay(t, glassStripesOver({ at->x, at->y }, (int)all.right, (int)all.bottom, sn * (g.surface == SURF_VISTA ? .6f : 1), g.surface == SURF_VISTA), all);
}
// The whole of a fence. head: how tall its heading is, or 0 when it has no bar of its own. seen: Windows 7's glass is in the picture behind already
void glassWindow(ID2D1RenderTarget* t, D2D1_RECT_F r, float head, const Glass& g, float k, bool seen, GlassSpot at) {
    auto box = [&](D2D1_RECT_F q, UINT32 c, float a) { ComPtr<ID2D1SolidColorBrush> b; if (q.right <= q.left || q.bottom <= q.top) return; t->CreateSolidColorBrush(D2D1::ColorF(c, std::min(1.f, a)), &b); if (b) t->FillRectangle(q, b.Get()); }; const float w = r.right - r.left, h = r.bottom - r.top, sn = g.shine / 50.f, a = g.intensity / 100.f; const bool vista = g.surface == SURF_VISTA;
    if (g.surface < SURF_XP) {
        if (vista) box(r, mixTo(vistaTone(g), 0, .1), aeroDeep(g) * .0111f); else if (!seen) { UINT32 c; float al; sevenOver(g, at.light, c, al); box(r, c, al); }
        if (sn > 0) { overlay(t, glassStripesOver({ at.x, at.y }, (int)w, (int)h, sn, vista), r); overlay(t, glassCorners((int)w, (int)std::min(h, 172 * k), k, vista), { r.left, r.top, r.right, r.top + std::min(h, 172 * k) }, std::min(1.f, sn * (g.dark ? .3f : .6f))); }
        if (head > 0 && h > head && !transparencyOn()) box({ r.left, r.top + head, r.right, r.bottom }, 0, .16f); return;
    }
    const WinLook o = winLook(g); const float e = o.across ? roundf(4 * k) : 0, top = head > 0 ? head : 0;
    if (h > top) { if (auto q = gradient(t, { 0, r.top + top }, { 0, r.bottom }, { { 0, D2D1::ColorF(o.body[0], a) }, { 1, D2D1::ColorF(o.body[1], a) } })) t->FillRectangle({ r.left, r.top + top, r.right, r.bottom }, q.Get()); }
    if (top > 0) { if (e > 0) { box({ r.left, r.top, r.right, r.top + top }, o.side, a); D2D1_RECT_F q{ r.left + e, r.top + e, r.right - e, r.top + top - roundf(2 * k) }; if (auto b = gradient(t, { q.left, 0 }, { q.right, 0 }, stopsOf(o.cap, a))) t->FillRectangle(q, b.Get()); } else if (auto b = gradient(t, { 0, r.top }, { 0, r.top + top }, stopsOf(o.cap, a))) t->FillRectangle({ r.left, r.top, r.right, r.top + top }, b.Get());
        if (g.surface == SURF_XP && h > top) { const float s = roundf(3 * k); box({ r.left, r.top + top, r.left + s, r.bottom }, o.side, a); box({ r.right - s, r.top + top, r.right, r.bottom }, o.side, a); box({ r.left + s, r.bottom - s, r.right - s, r.bottom }, o.side, a); } }
}
static void winEdge(ID2D1RenderTarget* t, D2D1_RECT_F r, float radius, const Glass& g) {
    const float bo = std::min(1.f, g.border / 50.f); ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(D2D1::ColorF(0, 0), &b); auto pen = [&](UINT32 c, float a) { b->SetColor(D2D1::ColorF(c, a * bo)); return b.Get(); }; auto ring = [&](float n, UINT32 c, float a) { const float q = std::max(0.f, radius - n); t->DrawRoundedRectangle(D2D1::RoundedRect({ r.left + n, r.top + n, r.right - n, r.bottom - n }, q, q), pen(c, a), 1); };
    if (g.surface == SURF_SEVEN || g.surface == SURF_VISTA) { ring(.5f, 0, g.surface == SURF_VISTA ? .84f : .72f); ring(1.5f, 0xFFFFFF, g.dark ? .3f : .52f); return; }
    const WinLook o = winLook(g); if (!o.across) { ring(.5f, o.edge, g.surface == SURF_XP ? 1 : .8f); return; }
    r = { roundf(r.left), roundf(r.top), roundf(r.right), roundf(r.bottom) }; auto lines = [&](float n, UINT32 tl, UINT32 br) { t->FillRectangle({ r.left + n, r.top + n, r.right - n - 1, r.top + n + 1 }, pen(tl, 1)); t->FillRectangle({ r.left + n, r.top + n + 1, r.left + n + 1, r.bottom - n - 1 }, pen(tl, 1)); t->FillRectangle({ r.left + n, r.bottom - n - 1, r.right - n, r.bottom - n }, pen(br, 1)); t->FillRectangle({ r.right - n - 1, r.top + n, r.right - n, r.bottom - n - 1 }, pen(br, 1)); };
    if (g.surface == SURF_THREE) lines(0, 0, 0), lines(1, o.lit, o.dim); else lines(0, o.side, o.deep), lines(1, o.lit, o.dim);
}
