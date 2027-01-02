// StormDock's own colourings of Windows XP's looks: a black one, purple with yellow highlights, both concave and glossy, and a dark mode of each.
// Each takes every measured shade of a theme that is here already and gives it a new colour, so its shape, shading and sizes are that theme's exactly.
#pragma once
enum { OUR_AS_IS, OUR_BLACK, OUR_PURPLE, OUR_RED };
struct OurSkin { const wchar_t *id, *of; int hue; bool purple; const wchar_t* day; };                          // of: the theme it has its shape from. day: for a dark mode, the light one it belongs to
static const OurSkin OUR_SKINS[] = {
    { L"xp-black", L"xp-blue", OUR_BLACK, false, 0 }, { L"xp-purple", L"xp-blue", OUR_PURPLE, true, 0 }, { L"media-center-purple", L"media-center", OUR_PURPLE, true, 0 },
    { L"xp-blue-night", L"xp-blue", OUR_AS_IS, false, L"xp-blue" }, { L"xp-olive-night", L"xp-olive", OUR_AS_IS, false, L"xp-olive" }, { L"xp-silver-night", L"xp-silver", OUR_AS_IS, false, L"xp-silver" },
    { L"xp-black-night", L"xp-blue", OUR_BLACK, false, L"xp-black" }, { L"xp-purple-night", L"xp-blue", OUR_PURPLE, true, L"xp-purple" }, { L"xp-red-gold-night", L"xp-blue", OUR_RED, false, L"xp-red-gold" },
    { L"zune-night", L"zune", OUR_AS_IS, false, L"zune" }, { L"media-center-night", L"media-center", OUR_AS_IS, false, L"media-center" }, { L"media-center-purple-night", L"media-center", OUR_PURPLE, true, L"media-center-purple" },
    { L"win10-night", L"win10", OUR_AS_IS, false, L"win10" }, { L"win11-night", L"win11", OUR_AS_IS, false, L"win11" } };       // these two have colours of their own: skins.cpp, skinflat.h and startlooks.h
static bool ourFlat(const OurSkin& o) { return !wcsncmp(o.of, L"win1", 4); }
static const OurSkin* ourSkin(const wchar_t* id) { for (auto& o : OUR_SKINS) if (!wcscmp(o.id, id)) return &o; return 0; }
static bool ourYellow(const wchar_t* id) { auto* o = ourSkin(id); return o && o->purple; }        // its Start button and Close are yellow, with dark signs on them
static bool ourNight(const wchar_t* id) { auto* o = ourSkin(id); return o && o->day; }
static const wchar_t* ourShape(const wchar_t* id) { auto* o = ourSkin(id); return o ? o->of : id; }
const UINT32 OUR_YELLOW = 0xFFD423, OUR_PALE = 0xFFEE9E, OUR_INK = 0x2C0B4E;       // the highlight, words in it on purple, and words on it
static double ourLight(UINT32 c) { return ((c >> 16 & 255) * .3 + (c >> 8 & 255) * .59 + (c & 255) * .11) / 255; }
static UINT32 ourTone(double hue, double sat, double light) {        // the shade of a hue (in degrees) that is as light as wanted
    UINT32 o = 0; double a = 0, b = 1; hue = fmod(hue + 360, 360) / 60; light = std::min(1., std::max(0., light));
    for (int i = 0; i < 14; i++) { double l = (a + b) / 2, c = (1 - fabs(2 * l - 1)) * sat, x = c * (1 - fabs(fmod(hue, 2) - 1)), m = l - c / 2; int s = (int)hue; double v[3] = { s == 0 || s == 5 ? c : s == 1 || s == 4 ? x : 0, s == 1 || s == 2 ? c : s == 0 || s == 3 ? x : 0, s == 3 || s == 4 ? c : s == 2 || s == 5 ? x : 0 }; o = 0; for (double q : v) o = o << 8 | (UINT32)(std::min(1., std::max(0., q + m)) * 255 + .5); (ourLight(o) < light ? a : b) = l; } return o;
}
static double ourCurve(double v, std::initializer_list<std::pair<double, double>> p) { auto a = p.begin(); for (auto b = a + 1; b != p.end(); a = b++) if (v <= b->first) return a->second + (b->second - a->second) * (v - a->first) / (b->first - a->first); return a->second; }
static UINT32 ourGold(double light) { return ourTone(37 + 12 * std::min(1., light / .8), .97, light); }
struct OurParts { int d; double y, h, s; };       // how far from grey it is, how light, and its hue and strength
static OurParts ourParts(UINT32 c) { int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, hi = std::max(r, std::max(g, b)), lo = std::min(r, std::min(g, b)), d = hi - lo; return { d, std::min(1., ourLight(c)), !d ? 0 : 60 * (hi == r ? fmod((g - b) / (double)d + 6, 6) : hi == g ? (b - r) / (double)d + 2 : (r - g) / (double)d + 4), d / 255. / std::max(.01, 1 - fabs((hi + lo) / 255. - 1)) }; }
// The colour alone, as by day. quiet: a window that isn't the one in use
static UINT32 ourTint(const OurSkin& o, UINT32 c, bool quiet = false) {
    if (o.hue == OUR_AS_IS) return c; if (o.hue == OUR_RED) { auto p = ourParts(c); if (p.d >= 10 && p.h >= 165 && p.h < 298) return ourTone(4 + 8 * p.y, std::min(.88, p.s), p.y); if (p.h >= 100 && p.h < 165 && p.d >= 10) return ourTone(43, .8, p.y + (1 - p.y) * .2); return c; }
    int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, hi = std::max(r, std::max(g, b)), lo = std::min(r, std::min(g, b)), d = hi - lo; double y = ourLight(c); if (d < 3) return c;
    double h = 60 * (hi == r ? fmod((g - b) / (double)d + 6, 6) : hi == g ? (b - r) / (double)d + 2 : (r - g) / (double)d + 4), s = d / 255. / std::max(.01, 1 - fabs((hi + lo) / 255. - 1));
    if (h >= 20 && h < 100 && d < 36 && y > .5) return o.purple ? ourTone(268, .3, y) : ourTone(0, 0, y);        // the beige of windows and rows
    if (d < 10) return c;
    if (h >= 165 && h < 298) {        // the theme's own colour
        if (!o.purple) return ourTone(0, 0, quiet ? ourCurve(y, { { 0, 0 }, { .3, .17 }, { .5, .28 }, { .6, .36 }, { .8, .62 }, { 1, 1 } }) : ourCurve(y, { { 0, 0 }, { .15, .035 }, { .3, .11 }, { .4, .19 }, { .55, .36 }, { .7, .6 }, { .85, .82 }, { 1, 1 } }));
        double z = quiet ? ourCurve(y, { { 0, 0 }, { .3, .2 }, { .5, .34 }, { .6, .43 }, { .8, .68 }, { 1, 1 } }) : ourCurve(y, { { 0, 0 }, { .3, .25 }, { .5, .43 }, { .75, .71 }, { 1, 1 } }); return ourTone(270 - (h - 220) * .5, (s < .25 ? s * 1.3 : .2 + .5 * s) * (quiet ? .66 : 1), z);
    }
    if (h >= 298 || h < 20) {         // Close
        if (o.purple) return quiet ? ourTone(46, .5, ourCurve(y, { { 0, 0 }, { .4, .42 }, { .6, .58 }, { 1, 1 } })) : ourGold(ourCurve(y, { { 0, 0 }, { .15, .27 }, { .3, .48 }, { .42, .64 }, { .6, .78 }, { 1, 1 } }));
        return quiet ? ourTone(8, .38, y * .72) : c;
    }
    if (!o.purple) return c; if (h < 75) return ourTone(47, std::max(s, .9), y + (1 - y) * .2);        // what is pointed at or chosen
    return ourGold(ourCurve(y, { { 0, 0 }, { .2, .32 }, { .35, .53 }, { .5, .69 }, { .7, .84 }, { 1, 1 } }));        // Start, and bars that fill up
}
// ---- dark mode ----
// A title bar, the taskbar, the Start menu's head and foot: the same hue, deeper. What Windows XP is known by stays as it is: the red Close, the orange that wants attention
static UINT32 ourDeep(const OurSkin& o, UINT32 c, bool quiet) {
    auto p = ourParts(c); bool pale = !wcscmp(o.of, L"xp-olive") || !wcscmp(o.of, L"xp-silver"), theme = o.hue == OUR_RED && (p.h < 25 || p.h >= 298);
    if (!theme && p.d >= 90 && p.s > .5 && (p.h < 60 || p.h >= 298) && p.y > .12) return quiet ? ourTone(p.h, p.s * .6, p.y * .7) : pale && p.y > .55 ? ourTone(p.h, p.s, .55) : c; if (o.hue == OUR_BLACK || !wcscmp(o.of, L"zune")) return quiet ? ourTone(p.h, p.s * .6, p.y * .62) : c;
    double y = pale ? ourCurve(p.y, { { 0, 0 }, { .25, .07 }, { .45, .15 }, { .7, .26 }, { .85, .32 }, { .95, .38 }, { 1, .43 } }) : !wcscmp(o.of, L"media-center") ? ourCurve(p.y, { { 0, 0 }, { .3, .15 }, { .5, .25 }, { .75, .36 }, { .9, .46 }, { 1, .62 } }) : ourCurve(p.y, { { 0, 0 }, { .3, .18 }, { .5, .29 }, { .75, .45 }, { 1, .74 } }); if (pale) p.s = std::min(p.s, p.d / 110.); return p.d < 3 ? ourTone(0, 0, quiet ? y * .6 : y) : ourTone(p.h, quiet ? p.s * .42 : p.s * .95, quiet ? y * .6 : y);
}
struct OurTinge { double h, s; }; static OurTinge ourTinge(const OurSkin& o) { if (o.hue == OUR_BLACK || ourFlat(o) || !wcscmp(o.of, L"zune")) return { 0, 0 }; if (o.hue == OUR_PURPLE) return { 268, .26 }; if (o.hue == OUR_RED) return { 6, .16 }; return !wcscmp(o.of, L"xp-olive") ? OurTinge{ 74, .13 } : !wcscmp(o.of, L"xp-silver") ? OurTinge{ 240, .06 } : OurTinge{ 218, .17 }; }
static UINT32 ourGround(const OurSkin& o, double y, double more = 1) { auto t = ourTinge(o); return ourTone(t.h, std::min(1., t.s * more), y); }       // what words and boxes are on
const double OUR_STRIP = .135;       // how light a dark mode's menus, tools, headings and status bar are: all the same, just above what Windows paints files and folders on
// Headings and the status bar: that shade, with their lines kept faint. up: pointed at
static UINT32 ourStrip(const OurSkin& o, UINT32 c, double up) { c = ourTint(o, c); auto p = ourParts(c); if (p.d >= 90 && p.h >= 20 && p.h < 75) return ourTone(p.h, p.s, std::min(p.y, .62)); return ourGround(o, ourCurve(p.y, { { 0, .05 }, { .7, .09 }, { .84, .125 }, { .88, OUR_STRIP }, { .97, OUR_STRIP }, { 1, .16 } }) + up); }
// What is inside a window: pale things turn dark and keep their shading, and dark lines, signs and words turn light
static UINT32 ourInner(const OurSkin& o, UINT32 c) {
    c = ourTint(o, c); if (!o.day) return c; auto p = ourParts(c); bool pale = !wcscmp(o.of, L"xp-olive") || !wcscmp(o.of, L"xp-silver"), theme = p.h >= 165 && p.h < 298 || o.hue == OUR_RED && (p.h < 25 || p.h >= 298) || !wcscmp(o.of, L"xp-olive") && p.h >= 45 && p.h < 110 && p.s < .6;
    if (p.d < 10 || p.h >= 20 && p.h < 100 && p.d < 36 && p.y > .5 || pale && p.d < 30) return ourGround(o, ourCurve(p.y, { { 0, .86 }, { .35, .55 }, { .5, .42 }, { .66, .31 }, { .8, .2 }, { .91, .165 }, { .97, .2 }, { 1, .25 } }));
    if (theme) return ourTone(p.h, std::min(p.s, .5), ourCurve(p.y, { { 0, .62 }, { .2, .5 }, { .45, .42 }, { .65, .34 }, { .83, .28 }, { .95, .22 }, { 1, .25 } }));
    return p.h >= 20 && p.h < 75 ? ourTone(p.h, p.s, std::min(p.y, .62)) : p.h >= 75 && p.h < 165 ? ourTone(p.h, p.s, std::max(p.y, .5)) : c;
}
// A scroll bar's slide and arrows in a dark mode: much lighter than the title bar, as Windows XP's own are beside theirs
static UINT32 ourSlide(const OurSkin& o, UINT32 c) { c = ourTint(o, c); auto p = ourParts(c); bool grey = p.d < 10 || p.h >= 20 && p.h < 100 && p.d < 36 && p.y > .5 && wcscmp(o.of, L"xp-olive"); double y = ourCurve(p.y, { { 0, .1 }, { .3, .28 }, { .5, .4 }, { .7, .5 }, { .83, .58 }, { .93, .66 }, { 1, .76 } }); return grey ? ourGround(o, y, 1.3) : ourTone(p.h, std::min(p.s, .42), y); }
static UINT32 ourColour(const OurSkin& o, UINT32 c, bool quiet = false) { c = ourTint(o, c, quiet && !o.day); return o.day ? ourDeep(o, c, quiet) : c; }
// Close, all of it by one rule: its palest pinks are as much the red button as the rest, and would be dark blots if they went with the title bar
static bool ourReddish(const OurParts& p) { return p.d >= 12 && (p.h < 60 || p.h >= 298); }
static UINT32 ourClose(const OurSkin& o, UINT32 c, bool quiet, bool red) {       // red: the middle of it is
    if (red && (o.day || o.purple) && o.hue != OUR_RED) { const auto q = ourParts(c); if (!ourReddish(q)) c = ourTone(345, std::max(.12, std::min(q.s, .4)), q.y); }       // its corner in a window not in use runs to violet
    const bool silver = !wcscmp(o.of, L"xp-silver"); const UINT32 t = ourTint(o, c); auto p = ourParts(t); if (o.day && silver && p.h > 10 && p.h < 60) p.h = 10, p.s = std::min(p.s, .75);       // the cream along silver's top would be a yellow band
    if (!o.day || o.hue == OUR_RED || p.d < 12 || p.h >= 60 && p.h < 298) return ourColour(o, c, quiet); if (quiet) return ourTone(p.h, p.s * .6, p.y * .7);
    return (silver || !wcscmp(o.of, L"xp-olive")) && p.y > .45 ? ourTone(p.h, p.s, .45 + (p.y - .45) * .55) : t;
}
template<class T, class F> static std::vector<T> withOurs(std::vector<T> v, F each) { for (auto& o : OUR_SKINS) for (size_t i = 0; i < v.size(); i++) if (!wcscmp(v[i].id, o.of)) { T t = v[i]; t.id = o.id; each(t, o); v.push_back(std::move(t)); break; } return v; }
