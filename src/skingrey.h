// The dark versions of the grey looks and of Windows 7's and Vista's, and the greys with some of Windows' accent colour in them. Part of skins.cpp.
// Each is the light look itself: every shade it is drawn with goes through toned() on the way, so its shapes, sizes and buttons can't drift from it. Signs and words
// have to turn light where edges turn dark, so those, and anything else already as it is to be, carry INK_ON.
#pragma once
const UINT32 INK_ON = 1u << 24;
struct Toning { bool dark = false, glass = false, tint = false; UINT32 accent = 0; bool on() const { return dark || tint; } };
static thread_local Toning toning;
static bool greyKind(const WindowSkin& s) { return s.buttons == 2 && !s.glass; }
// inside: what is in a program, not its frame. An Aero frame is dark by its own colour
static bool greyTinted(const WindowSkin& s) { return cfg.skinTintGrey && !s.own && greyKind(s); }        // from 3.x to XP Classic and the two after it, when asked to
struct Toned { Toning was; explicit Toned(const WindowSkin& s, bool inside = false) : was(toning) { toning = {}; toning.dark = s.dark && (!s.glass || inside); toning.glass = s.glass; toning.tint = greyTinted(s); if (toning.tint) toning.accent = winAccent().c[3]; } ~Toned() { toning = was; } Toned(const Toned&) = delete; };
static double alongOf(const double (*p)[2], int n, double v) { int i = 1; while (i < n - 1 && v > p[i][0]) i++; return p[i - 1][1] + (p[i][1] - p[i - 1][1]) * std::min(1., std::max(0., (v - p[i - 1][0]) / (p[i][0] - p[i - 1][0]))); }
static UINT32 toned(UINT32 v) {
    if (v & INK_ON || !toning.on()) return v & 0xFFFFFF; v &= 0xFFFFFF; const int r = v >> 16 & 255, g = v >> 8 & 255, b = v & 255, hi = std::max(r, std::max(g, b)), lo = std::min(r, std::min(g, b));
    if (toning.glass) {       // what is inside a program with an Aero frame: light turned to dark, each keeping its hue. Blues and greens that stand out stay
        if (hi - lo > 110) return v; static const double at[][2] = { { 0, .91 },{ .3, .68 },{ .5, .44 },{ .75, .31 },{ .88, .235 },{ .94, .17 },{ 1, .12 } }; const double l = light(v), d = (alongOf(at, 7, l) - l) * 255; UINT32 o = 0; for (int c : { r, g, b }) o = o << 8 | (UINT32)std::min(255., std::max(0., c + d + .5)); return o;
    }
    if (hi - lo > 24) return v; if (toning.dark) { static const double at[][2] = { { 0, 0 },{ .25, .03 },{ .5, .055 },{ .74, .16 },{ .82, .175 },{ .91, .25 },{ 1, .37 } }; const UINT32 k = (UINT32)(alongOf(at, 7, light(v)) * 255 + .5); v = k * 0x10101; } return toning.tint ? mix(v, greyIn(v, toning.accent), toning.dark ? .42 : .8) : v;
}
UINT32 skinToned(UINT32 v, bool dark, bool glass, bool tint, UINT32 accent) { const Toning was = toning; toning.dark = dark; toning.glass = glass; toning.tint = tint; toning.accent = accent; v = toned(v); toning = was; return v; }
static UINT32 inkOn(UINT32 v) { return !toning.dark || toning.glass ? v : INK_ON | (light(v) < .3 ? 0xE8E8E8 : 0x7C7C7C); }        // a sign's or a word's
static Pix tonedPix(Pix p) { if (toning.on()) for (auto& v : p.px) if (v >> 24 == 255) v = 0xFF000000 | toned(v & 0xFFFFFF); return p; }
// The ones a dark version is made of, each listed after the light one. Their look stays the light one's: dark is what sets them apart
static const wchar_t* const DARK_TOO[] = { L"seven", L"vista-aero", L"vista", L"seven-glass", L"vista-aero-glass", L"vista-glass", L"classic", L"win98", L"win95", L"winme", L"win2000", L"winnt", L"win3", L"vista-classic", L"seven-classic" };
static WindowSkin darkened(WindowSkin s) {
    const bool black = s.glass && s.strength == 78; if (s.look.empty()) s.look = s.id; s.id += L"-night"; s.name += L" Dark Mode"; s.dark = true;
    if (s.glass) { s.tint = black ? 0x05080C : skinVista(s) ? 0x0E2338 : 0x16304A; s.strength = black ? 88 : skinVista(s) ? 72 : 74; s.text = s.textOff = 0xFFFFFF; s.shade = 0; s.start = mix(s.start, 0, .35); return s; }
    for (auto& c : s.cap) c = mix(c, 0x0C0C0C, .34); for (auto& c : s.off) c = s.look == L"win3" ? 0x3A3A3A : mix(c, 0, .58); s.text = 0xF4F4F4; s.textOff = 0xB4B4B4; return s;
}
