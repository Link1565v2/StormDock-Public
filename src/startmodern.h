// The Start menus that go with the Windows 10 and Windows 11 skins. Ten: a strip of signs, every program by letter, and what is pinned as tiles. Eleven: a search box,
// a grid of what is pinned, and what was used lately. In startmenu.cpp, in its unnamed namespace; the lists, typing, pins and right-click menus are the other looks' own
const float M_RAIL = 48, M_LIST = 272, M_TILE = 100, M_STEP = 104, M_GROUP = 3 * M_STEP + 12, M_ROW = 36, M_WIDE = 642, M_FOOT = 64; bool railOpen = false;
const wchar_t* const SIGNS = L"Segoe MDL2 Assets";
float edgeOf() { return modern == 11 ? 12.f : 0.f; }        // clear room round it, for its shadow
UINT32 inkOf() { return L->leftText; } UINT32 backOf() { return L->head[0]; }
bool darkMenu() { return (inkOf() >> 8 & 255) > 127; }
UINT32 tone(double f) { return blendTo(backOf(), inkOf(), f); }

void appList(std::vector<Row>& o, float w) {        // programs and folders together by name, under their letters
    struct One { Str name; int app, in; }; if (!model) return; std::vector<One> v; auto& k = model->folders[0]; std::set<Str> had; for (int a : k.apps) if (had.insert(lower(model->tree[a].name)).second) v.push_back({ model->tree[a].name, a, -1 });       // one of each: a shortcut and the program itself can both be there
    for (int q : k.in) v.push_back({ model->folders[q].name, -1, q }); std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return before(a.name, b.name); }); Str last; size_t from = o.size();
    for (auto& e : v) {
        wchar_t c = e.name.empty() ? L'&' : e.name[0]; CharUpperBuff(&c, 1); Str l = c >= L'0' && c <= L'9' ? Str(L"#") : IsCharAlpha(c) ? Str(1, c) : Str(L"&"); if (l != last) { o.push_back({ R_HEAD, l, L"", 0, 0, w, 32 }); last = l; }
        if (e.app >= 0) o.push_back({ R_APP, e.name, model->tree[e.app].key, 0, 0, w, M_ROW }); else { o.push_back({ R_FOLDER, e.name, L"", 0, 0, w, M_ROW, 0, e.in }); if (model->folders[e.in].open) flat(e.in, 1, o, w); }
    } for (size_t i = from; i < o.size(); i++) if (o[i].h == 25) o[i].h = M_ROW;
}
void found(std::vector<Row>& o, float w, float room) { searchRows(o, w, room * 25 / M_ROW); for (auto& r : o) r.h = r.kind == R_HEAD ? 32.f : M_ROW; }
std::vector<App> oftenApps(size_t most) {       // used a lot, and not pinned
    std::vector<App> v; std::set<Str> names; for (auto& p : cfg.startPins) names.insert(lower(p.second)); if (model) for (auto& o : model->often) { if (v.size() >= most) break; auto& a = model->apps[o.second]; if (!names.insert(lower(a.name)).second || std::find_if(cfg.startHide.begin(), cfg.startHide.end(), [&](auto& k) { return !_wcsicmp(k.c_str(), a.key.c_str()); }) != cfg.startHide.end()) continue; v.push_back(a); } return v;
}
std::vector<App> pinnedApps() { int n = 0; auto v = homeApps(40, n); v.resize(n); return v; }
void arrangeTen(std::vector<Row>& l, std::vector<Row>& r) {
    auto& p = panes[0]; const float room = (work.bottom - work.top) / K, wide_ = (work.right - work.left) / K; const float H = std::min(room, 640.f), x0 = M_RAIL + M_LIST + 12; p.H = H; auto pins = pinnedApps(); const int down = std::max(1, (int)((H - 44 - 4) / M_STEP)), most = std::max(1, (int)((wide_ - x0) / M_GROUP)), groups = std::min(most, std::max(1, ((int)pins.size() + down * 3 - 1) / (down * 3))); p.W = x0 + groups * M_GROUP;
    const float rw = railOpen ? 240.f : M_RAIL; auto rail = [&](int kind, const Str& t, const wchar_t* key, float y, int n = 0) { l.push_back({ kind, t, key, 0, y, rw, M_RAIL, 2, n }); };       // first, as it lies over the list when it is open
    rail(R_RAIL, L"Start", L"", 0); rail(R_USER, model ? model->user : userName(), L"shell:Profile", H - 5 * M_RAIL); rail(R_PLACE, L"Documents", PLACES[PL_DOCS].key, H - 4 * M_RAIL, PL_DOCS); rail(R_PLACE, L"Pictures", PLACES[PL_PICTURES].key, H - 3 * M_RAIL, PL_PICTURES); rail(R_PLACE, L"Settings", PLACES[PL_SETTINGS].key, H - 2 * M_RAIL, PL_SETTINGS); rail(R_ARROW, L"Power", L"", H - M_RAIL);
    std::vector<Row> v; if (view == V_SEARCH) { found(v, M_LIST, H - 52 - 44); lay(v, M_RAIL, 52, H - 52 - 44); v.push_back({ R_MORE, L"See More Results", L"", M_RAIL, H - 42, M_LIST, 38 }); }
    else { auto often = oftenApps(5); if (!often.empty()) v.push_back({ R_HEAD, L"Most Used", L"", 0, 0, M_LIST, 32 }); for (auto& a : often) v.push_back({ R_APP, a.name, a.key, 0, 0, M_LIST, M_ROW, 0, -1 }); appList(v, M_LIST); if (v.empty()) v.push_back({ R_NOTE, L"Looking\u2026", L"", 0, 0, M_LIST, M_ROW }); lay(v, M_RAIL, 6, H - 12); } l.insert(l.end(), v.begin(), v.end());
    r.push_back({ R_HEAD, L"Pinned", L"", x0, 8, 200, 32, 1 }); if (pins.empty()) r.push_back({ R_NOTE, L"Right-click a program to pin it here.", L"", x0, 44, M_GROUP - 20, 30, 1 });
    for (int i = 0; i < (int)pins.size() && i < groups * 3 * down; i++) { const int g = i / (3 * down), q = i % (3 * down); Row t{ R_APP, pins[i].name, pins[i].key, x0 + g * M_GROUP + q % 3 * M_STEP, 44 + q / 3 * M_STEP, M_TILE, M_TILE, 1, i }; t.pin = true; r.push_back(t); }
}
void arrangeEleven(std::vector<Row>& l, std::vector<Row>& r) {
    auto& p = panes[0]; const float e = edgeOf(), room = (work.bottom - work.top) / K - 24, H = std::min(room, 700.f), foot = e + H - M_FOOT, x = e + 32, w = M_WIDE - 64; p.H = H + 2 * e; p.W = M_WIDE + 2 * e;
    if (view == V_SEARCH) { found(l, w, foot - e - 76 - 44); lay(l, x, e + 76, foot - e - 76 - 44); l.push_back({ R_MORE, L"See More Results", L"", x, foot - 42, w, 38 }); }
    else if (view == V_ALL) { appList(l, w); lay(l, x, e + 116, foot - e - 116 - 6); r.push_back({ R_HEAD, L"All Programs", L"", x + 8, e + 76, 300, 32, 1 }); r.push_back({ R_ALL, L"Back", L"", x + w - 78, e + 78, 78, 28, 2 }); }
    else {
        auto pins = pinnedApps(); const float cw = w / 6, ch = 84, top = e + 116; const int rows = std::min(3, std::max(1, ((int)pins.size() + 5) / 6)), fit = std::max(1, std::min(rows, (int)((foot - top - 100) / ch))); for (int i = 0; i < (int)pins.size(); i++) { Row t{ R_APP, pins[i].name, pins[i].key, x + i % 6 * cw, 0, cw, ch, 0, i }; t.pin = true; l.push_back(t); }
        const float all = ((int)l.size() + 5) / 6 * ch, show = fit * ch; scrollMost = std::max(0.f, all - show); scroll = std::min(scrollMost, std::max(0.f, scroll)); listTop = top; listH = show; for (auto& t : l) t.y = top + t.n / 6 * ch - scroll; if (l.empty()) l.push_back({ R_NOTE, L"Right-click a program to pin it here.", L"", x + 8, top, w, 30 });
        r.push_back({ R_HEAD, L"Pinned", L"", x + 8, e + 76, 300, 32, 1 }); r.push_back({ R_ALL, L"All", L"", x + w - 66, e + 78, 66, 28, 2 }); const float y = top + show + 14; const int many = std::min(4, (int)((foot - 8 - (y + 40)) / 56)) * 2; if (many > 0) {
            std::vector<Row> v; auto often = oftenApps(many); const size_t docs = model ? std::min<size_t>(model->docs.size(), many / 2) : 0; for (size_t i = 0; i < often.size() && v.size() + docs < (size_t)many; i++) v.push_back({ R_APP, often[i].name, often[i].key, 0, 0, 0, 0, 1, -1 }); for (size_t i = 0; model && i < model->docs.size() && v.size() < (size_t)many; i++) v.push_back({ R_DOC, model->docs[i].name, model->docs[i].path, 0, 0, 0, 0, 1 });
            r.push_back({ R_HEAD, L"Recommended", L"", x + 8, y, 300, 32, 1 }); if (v.empty()) r.push_back({ R_NOTE, L"Programs and files you use will show here.", L"", x + 8, y + 38, w, 30, 1 }); for (size_t i = 0; i < v.size(); i++) { v[i].x = x + i % 2 * (w / 2); v[i].y = y + 40 + i / 2 * 56; v[i].w = w / 2 - 4; v[i].h = 54; r.push_back(v[i]); } }
    }
    const float y = foot + 12; r.push_back({ R_USER, model ? model->user : userName(), L"shell:Profile", x - 4, y, std::min(260.f, 62 + wide(model ? model->user : userName(), 12)), 40, 2 }); r.push_back({ R_PLACE, L"Documents", PLACES[PL_DOCS].key, x + w - 124, y, 40, 40, 2, PL_DOCS }); r.push_back({ R_PLACE, L"Settings", PLACES[PL_SETTINGS].key, x + w - 80, y, 40, 40, 2, PL_SETTINGS }); r.push_back({ R_ARROW, L"Power", L"", x + w - 36, y, 40, 40, 2 });
}
#include "startthree.h"
void arrangeModern(std::vector<Row>& l, std::vector<Row>& r) { if (modern == 3) arrangeThree(l, r); else if (modern == 11) arrangeEleven(l, r); else arrangeTen(l, r); }

void faceRound(float x, float y, float s) {
    ComPtr<ID2D1Bitmap> m; ComPtr<ID2D1BitmapBrush> b; const D2D1_ELLIPSE o{ { (x + s / 2) * K, (y + s / 2) * K }, s / 2 * K, s / 2 * K }; if (model && model->face.w) rt->CreateBitmap(D2D1::SizeU(model->face.w, model->face.h), model->face.px.data(), model->face.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m);
    if (m) rt->CreateBitmapBrush(m.Get(), D2D1::BitmapBrushProperties(D2D1_EXTEND_MODE_CLAMP, D2D1_EXTEND_MODE_CLAMP, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR), D2D1::BrushProperties(1, D2D1::Matrix3x2F::Scale(s * K / model->face.w, s * K / model->face.h) * D2D1::Matrix3x2F::Translation(x * K, y * K)), &b); rt->FillEllipse(o, br(tone(.16)).Get()); if (b) rt->FillEllipse(o, b.Get()); else text(L"\uE77B", x, y, s, s, inkOf(), s * .5f, 400, 2, -1, SIGNS);
}
void drawModern() {
    if (modern == 3) { drawThree(); return; }
    auto& p = panes[0]; const bool w11 = modern == 11; const float e = edgeOf(), W = p.W - 2 * e, H = p.H - 2 * e; const UINT32 ink = inkOf(), faint = tone(.62), go = L->arrow[0]; auto all = R(e, e, W, H); auto fill = [&](float x, float y, float w, float h, UINT32 c, float rad = 0) { if (rad > 0) rt->FillRoundedRectangle({ R(x, y, w, h), rad * K, rad * K }, br(c).Get()); else rt->FillRectangle(R(x, y, w, h), br(c).Get()); };
    if (w11) {
        for (int i = 10; i > 0; i--) { auto s = R(e - i, e - i + 2, W + 2 * i, H + 2 * i - 2); rt->FillRoundedRectangle({ s, (8 + i) * K, (8 + i) * K }, br(0, .022f).Get()); } rt->FillRoundedRectangle({ all, 8 * K, 8 * K }, br(backOf()).Get());
        const UINT32 low = L->foot[0] == backOf() ? L->right : L->foot[0]; rt->PushAxisAlignedClip(R(e, e + H - M_FOOT, W, M_FOOT), D2D1_ANTIALIAS_MODE_ALIASED); rt->FillRoundedRectangle({ all, 8 * K, 8 * K }, br(low).Get()); rt->PopAxisAlignedClip(); fill(e, e + H - M_FOOT, W, 1, tone(.1)); edge(all, 8, L->rim, 1);
    } else { fill(0, 0, W, H, backOf()); edge(all, 0, tone(.14), 1); }
    if (w11 || view == V_SEARCH) {       // what is typed
        const float x = w11 ? e + 32 : M_RAIL + 6, y = w11 ? e + 24 : 10, w = w11 ? M_WIDE - 64 : M_LIST - 12, h = w11 ? 36.f : 34.f; const UINT32 box_ = !darkMenu() ? 0xFFFFFF : tone(.08); fill(x, y, w, h, box_, w11 ? 18.f : 0.f); edge(R(x, y, w, h), w11 ? 18.f : 0.f, typed.empty() ? tone(.14) : go, 1); text(L"\uE721", x + 8, y, 24, h, faint, 13, 400, 2, -1, SIGNS);
        text(typed.empty() ? Str(L"Search For Programs, Settings And Files") : typed, x + 40, y, w - 56, h, typed.empty() ? faint : ink, 12.5f); if (!typed.empty()) caret(x + 41 + std::min(w - 58, wide(typed, 12.5f)), y + h / 2 - 8, 16, ink);
    }
    for (int i = 0; i < (int)p.rows.size(); i++) {
        auto& r = p.rows[i]; if (!shows(r) || !w11 && r.col == 2) continue; const bool hot = i == p.hot && live(r), clip = !r.col && r.kind != R_MORE; if (clip) rt->PushAxisAlignedClip(R(r.x, listTop, r.w, listH), D2D1_ANTIALIAS_MODE_ALIASED); const float rad = w11 ? 4.f : 0.f, in = 12 + r.deep * 18.f;
        auto lit = [&](float gap) { if (hot) fill(r.x + gap, r.y + gap, r.w - 2 * gap, r.h - 2 * gap, tone(w11 ? .06 : .14), rad); };
        if (r.kind == R_HEAD) text(r.text, r.x + (r.col ? 0 : 12), r.y, r.w - 12, r.h, ink, w11 && r.col ? 14.f : 12.f, r.col || w11 ? 600 : 400); else if (r.kind == R_NOTE) text(r.text, r.x + (r.col ? 0 : 12), r.y, r.w - 12, r.h, faint, 12);
        else if (!w11 && r.pin) { fill(r.x, r.y, r.w, r.h, tone(hot ? .2 : .12)); if (hot) edge(R(r.x, r.y, r.w, r.h), 0, tone(.55), 1, 1); icon(r.key, r.x + 34, r.y + 26, 32); text(r.text, r.x + 8, r.y + r.h - 24, r.w - 14, 20, ink, 11.5f); }
        else if (w11 && r.pin) { lit(2); icon(r.key, r.x + (r.w - 32) / 2, r.y + 12, 32); const bool two = wide(r.text, 11.5f) > r.w - 12; text(r.text, r.x + 6, r.y + 48, r.w - 12, two ? 28.f : 18.f, ink, 11.5f, 400, 2, -1, 0, two); }
        else if (r.kind == R_ALL) { fill(r.x, r.y, r.w, r.h, hot ? tone(.08) : !darkMenu() ? 0xFDFDFD : tone(.05), 4); edge(R(r.x, r.y, r.w, r.h), 4, tone(.13), 1); const bool back = view == V_ALL; text(r.text, r.x + (back ? 30 : 12), r.y, r.w - 36, r.h, ink, 12); text(back ? L"\uE76B" : L"\uE76C", back ? r.x + 8 : r.x + r.w - 26, r.y, 18, r.h, ink, 9, 400, 2, -1, SIGNS); }
        else if (r.kind == R_USER) { lit(0); faceRound(r.x + 4, r.y + 4, 32); text(r.text, r.x + 46, r.y, r.w - 50, r.h, ink, 12); }
        else if (r.col == 2) { lit(0); text(r.kind == R_ARROW ? L"\uE7E8" : r.n == PL_DOCS ? L"\uE8A5" : L"\uE713", r.x, r.y, r.w, r.h, ink, 16, 400, 2, -1, SIGNS); }
        else if (r.kind == R_MORE) { lit(1); text(L"\uE721", r.x + 12, r.y, 24, r.h, go, 13, 400, 2, -1, SIGNS); text(r.text, r.x + 48, r.y, r.w - 60, r.h, go, 12.5f); }
        else if (r.col == 1) { lit(0); icon(r.key, r.x + 10, r.y + 11, 32); text(r.text, r.x + 54, r.y + 8, r.w - 62, 20, ink, 12); text(r.kind == R_DOC ? L"Recently Opened" : L"Often Used", r.x + 54, r.y + 27, r.w - 62, 18, faint, 11); }
        else { lit(1); icon(r.kind == R_FOLDER ? L"icon:%SystemRoot%\\System32\\imageres.dll,-112" : r.key, r.x + in, r.y + 6, 24); text(r.text, r.x + in + 36, r.y, r.w - in - 36 - (r.kind == R_FOLDER ? 34 : 14), r.h, ink, 12.5f); if (r.kind == R_FOLDER) text(model && model->folders[r.n].open ? L"\uE70E" : L"\uE70D", r.x + r.w - 36, r.y, 20, r.h, faint, 9, 400, 2, -1, SIGNS); }
        if (clip) rt->PopAxisAlignedClip();
    }
    if (scrollMost > 0) { const float th = std::max(24.f, listH * listH / (listH + scrollMost)), y = listTop + scroll / scrollMost * (listH - th), x = w11 ? e + W - 20 : M_RAIL + M_LIST - 5; fill(x, y, 3, th, tone(.42), 1.5f); }
    if (!w11) {        // the strip of signs, over the list when it is open
        const float rw = railOpen ? 240.f : M_RAIL; if (railOpen) { fill(0, 0, rw, H, tone(.06)); for (int i = 0; i < 6; i++) rt->FillRectangle(R(rw + i, 0, 1, H), br(0, .22f - i * .035f).Get()); } for (int i = 0; i < (int)p.rows.size(); i++) { auto& r = p.rows[i]; if (r.col != 2) continue; if (i == p.hot) fill(r.x, r.y, r.w, r.h, tone(.16)); if (r.kind == R_USER) faceRound(r.x + 12, r.y + 12, 24); else text(r.kind == R_RAIL ? L"\uE700" : r.kind == R_ARROW ? L"\uE7E8" : r.n == PL_DOCS ? L"\uE8A5" : r.n == PL_PICTURES ? L"\uEB9F" : L"\uE713", r.x, r.y, M_RAIL, r.h, ink, 16, 400, 2, -1, SIGNS); if (railOpen) text(r.kind == R_RAIL ? Str(L"START") : r.text, r.x + M_RAIL, r.y, r.w - M_RAIL - 8, r.h, ink, 12.5f, r.kind == R_RAIL ? 600 : 400); }
    }
    if (dropAt >= 0) for (auto& r : p.rows) if (r.pin && (r.n == dropAt || r.n == dropAt - 1)) { fill(r.n == dropAt ? r.x - 2 : r.x + r.w, r.y + 4, 2, r.h - 8, go); break; }
}
