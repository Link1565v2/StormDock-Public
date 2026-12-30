// StormDock's own colourings of Windows XP's looks: a black one, and purple with yellow highlights, both concave and glossy.
// Each takes every measured shade of a theme that is here already and gives it a new colour, so its shape, shading and sizes are that theme's exactly.
#pragma once
struct OurSkin { const wchar_t *id, *of; bool purple; };                          // of: the theme it has its shape from
static const OurSkin OUR_SKINS[] = { { L"xp-black", L"xp-blue", false }, { L"xp-purple", L"xp-blue", true }, { L"media-center-purple", L"media-center", true } };
static const OurSkin* ourSkin(const wchar_t* id) { for (auto& o : OUR_SKINS) if (!wcscmp(o.id, id)) return &o; return 0; }
static bool ourYellow(const wchar_t* id) { auto* o = ourSkin(id); return o && o->purple; }        // its Start button and Close are yellow, with dark signs on them
static const wchar_t* ourShape(const wchar_t* id) { auto* o = ourSkin(id); return o ? o->of : id; }
const UINT32 OUR_YELLOW = 0xFFD423, OUR_PALE = 0xFFEE9E, OUR_INK = 0x2C0B4E;       // the highlight, words in it on purple, and words on it
static double ourLight(UINT32 c) { return ((c >> 16 & 255) * .3 + (c >> 8 & 255) * .59 + (c & 255) * .11) / 255; }
static UINT32 ourTone(double hue, double sat, double light) {        // the shade of a hue (in degrees) that is as light as wanted
    UINT32 o = 0; double a = 0, b = 1; hue = fmod(hue + 360, 360) / 60; light = std::min(1., std::max(0., light));
    for (int i = 0; i < 14; i++) { double l = (a + b) / 2, c = (1 - fabs(2 * l - 1)) * sat, x = c * (1 - fabs(fmod(hue, 2) - 1)), m = l - c / 2; int s = (int)hue; double v[3] = { s == 0 || s == 5 ? c : s == 1 || s == 4 ? x : 0, s == 1 || s == 2 ? c : s == 0 || s == 3 ? x : 0, s == 3 || s == 4 ? c : s == 2 || s == 5 ? x : 0 }; o = 0; for (double q : v) o = o << 8 | (UINT32)(std::min(1., std::max(0., q + m)) * 255 + .5); (ourLight(o) < light ? a : b) = l; } return o;
}
static double ourCurve(double v, std::initializer_list<std::pair<double, double>> p) { auto a = p.begin(); for (auto b = a + 1; b != p.end(); a = b++) if (v <= b->first) return a->second + (b->second - a->second) * (v - a->first) / (b->first - a->first); return a->second; }
static UINT32 ourGold(double light) { return ourTone(37 + 12 * std::min(1., light / .8), .97, light); }
// quiet: a window that isn't the one in use
static UINT32 ourColour(const OurSkin& o, UINT32 c, bool quiet = false) {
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
template<class T, class F> static std::vector<T> withOurs(std::vector<T> v, F each) { for (auto& o : OUR_SKINS) for (size_t i = 0; i < v.size(); i++) if (!wcscmp(v[i].id, o.of)) { T t = v[i]; t.id = o.id; each(t, o); v.push_back(std::move(t)); break; } return v; }
