// Windows 3.x had no Start menu, so this is laid out as its Program Manager was: a window with menus, a group of the programs that are pinned and used most, and the
// other groups as icons below it. In startmenu.cpp, in its unnamed namespace; modern is 3, and w98 is on for its lists and its Shut Down box. All drawn here
const float P_EDGE = 5, P_CAP = 20, P_BAR = 21, P_CELL = 76, P_TALL = 74, P_ICON = 70;
D2D1_RECT_F groupAt() { auto& p = panes[0]; const float y = P_EDGE + P_CAP + P_BAR + 6; return R(P_EDGE + 6, y, p.W - 2 * P_EDGE - 12, p.H - P_EDGE - 2 * P_ICON - 14 - y); }       // the open group's window
void arrangeThree(std::vector<Row>& l, std::vector<Row>& r) {
    auto& p = panes[0]; p.W = 7 * P_CELL + 2 * P_EDGE + 12 + 14; p.H = std::min((work.bottom - work.top) / K, P_EDGE * 2 + P_CAP * 2 + P_BAR + 3 * P_TALL + 2 * P_ICON + 32); const auto g = groupAt(); const float x = g.left / K + 5, y = g.top / K + P_CAP + 5, w = (g.right - g.left) / K - 10, h = (g.bottom - g.top) / K - P_CAP - 9;
    if (view == V_SEARCH) { searchRows(l, w, h - 34); lay(l, x, y, h - 32); l.push_back({ R_MORE, L"See More Results", L"", x, y + h - 30, w, 30 }); }
    else {
        auto pins = pinnedApps(); for (int i = 0; i < (int)pins.size(); i++) { Row t{ R_APP, pins[i].name, pins[i].key, 0, 0, P_CELL, P_TALL, 0, i }; t.pin = true; l.push_back(t); } const size_t want = (pins.size() + 6) / 7 * 7; for (auto& a : oftenApps(std::max<size_t>(21, want) - pins.size())) l.push_back({ R_APP, a.name, a.key, 0, 0, P_CELL, P_TALL, 0, -1 });
        scrollMost = std::max(0.f, ((int)l.size() + 6) / 7 * P_TALL - h); scroll = std::min(scrollMost, std::max(0.f, scroll)); listTop = y; listH = h; for (int i = 0; i < (int)l.size(); i++) l[i].x = x + 2 + i % 7 * P_CELL, l[i].y = y + i / 7 * P_TALL - scroll; if (l.empty()) l.push_back({ R_NOTE, model ? L"Programs you pin or use will show here." : L"Looking\u2026", L"", x + 4, y, w - 8, 30 });
    }
    std::vector<Row> v{ { R_ALL, L"Programs", L"" }, { R_RECENT, L"Documents", L"shell:Personal" } }; if (model) for (int q : model->folders[0].in) { if (v.size() == 14) break; v.push_back({ R_FOLDER, model->folders[q].name, L"", 0, 0, 0, 0, 0, q }); } const float low = p.H - P_EDGE - 2 * P_ICON - 6; for (int i = 0; i < (int)v.size(); i++) { auto& t = v[i]; t.x = x + 2 + i % 7 * P_CELL; t.y = low + i / 7 * P_ICON; t.w = P_CELL; t.h = P_ICON; t.col = 1; r.push_back(t); }
    float at = P_EDGE + 1; const float bar = P_EDGE + P_CAP; for (Row t : { Row{ R_FILE, L"File", L"" }, Row{ R_SETS, L"Options", L"" }, Row{ R_ALL, L"Window", L"" }, placeRow(PL_HELP, L"Help") }) { t.x = at; t.y = bar; t.w = wide(t.text, 11, 700) + 16; t.h = P_BAR - 1; t.col = 2; at += t.w; r.push_back(t); } for (float b : { P_EDGE, p.W - P_EDGE - P_CAP }) r.push_back({ R_X, b == P_EDGE ? L"Close" : L"Minimise", L"", b, P_EDGE, P_CAP, P_CAP - 1, 2 });
}
void drawThree() {
    auto& p = panes[0]; const float u = std::max(1.f, floorf(K + .25f)) / K; const UINT32 grey_ = L->left, paper = page(), bar = L->hot; auto fill = [&](float x, float y, float w, float h, UINT32 c) { rt->FillRectangle(R(x, y, w, h), br(c).Get()); };
    auto window = [&](float x, float y, float w, float h, float e, const Str& name) {        // its edge has a line across at each corner, as far in as the title bar is high
        fill(x, y, w, h, 0); fill(x + u, y + u, w - 2 * u, h - 2 * u, grey_); const float c = e + P_CAP; for (float t : { x + c, x + w - c }) fill(t, y, u, h, 0); for (float t : { y + c, y + h - c }) fill(x, t, w, u, 0); fill(x + e - u, y + e - u, w - 2 * e + 2 * u, h - 2 * e + 2 * u, 0); fill(x + e, y + e, w - 2 * e, P_CAP - u, bar); text(name, x + e + P_CAP, y + e, w - 2 * e - 2 * P_CAP, P_CAP - 1, L->hotText, 11, 700, 2);
        fill(x + e, y + e, P_CAP - 1, P_CAP - u, grey_); fill(x + e + P_CAP - 1, y + e, u, P_CAP, 0); fill(x + e + 4, y + e + 8, 12, 4, 0); fill(x + e + 4 + u, y + e + 8 + u, 12 - 2 * u, 4 - 2 * u, paper);
    };
    auto sunk = [&](float x, float y) { fill(x, y, P_CAP - 1, P_CAP - u, 0); fill(x + u, y, P_CAP - 1 - u, P_CAP - u, 0x808080); fill(x + u, y, P_CAP - 1 - 2 * u, P_CAP - 2 * u, paper); fill(x + 2 * u, y + u, P_CAP - 1 - 3 * u, P_CAP - 3 * u, grey_); for (int i = 0; i < 4; i++) fill(x + 6 + i, y + 8 + i, 7.f - 2 * i, 1, night ? INK | 0xE8E8E8 : 0); };
    window(0, 0, p.W, p.H, P_EDGE, L"Program Manager"); sunk(p.W - P_EDGE - P_CAP + 1, P_EDGE); fill(P_EDGE, P_EDGE + P_CAP - u, p.W - 2 * P_EDGE, u, 0); fill(P_EDGE, P_EDGE + P_CAP, p.W - 2 * P_EDGE, p.H - 2 * P_EDGE - P_CAP, paper); fill(P_EDGE, P_EDGE + P_CAP + P_BAR - 1, p.W - 2 * P_EDGE, u, 0);
    const auto g = groupAt(); const float gx = g.left / K, gy = g.top / K, gw = (g.right - g.left) / K, gh = (g.bottom - g.top) / K; window(gx, gy, gw, gh, 4, view == V_SEARCH ? L"Search" : L"Main"); fill(gx + 4, gy + 4 + P_CAP, gw - 8, gh - 8 - P_CAP, paper); fill(gx + 4, gy + 4 + P_CAP - u, gw - 8, u, 0);
    auto named = [&](const Row& r, float y, bool hot) { const float all = wide(r.text, 10.5f) + 4, w = std::min(r.w - 2, all), h = all > r.w + 1 ? 28.f : 14.f; if (hot) fill(r.x + (r.w - w) / 2, y, w, h, bar); text(r.text, r.x + (r.w - w) / 2 + 1, y, w - 2, h, hot ? L->hotText : 0, 10.5f, 400, 2, -1, 0, h > 20); };        // a long name takes two lines
    for (int i = 0; i < (int)p.rows.size(); i++) {
        auto& r = p.rows[i]; if (!shows(r)) continue; const bool hot = (i == p.hot || open_ > 0 && panes[1].from == i) && live(r), clip = !r.col && r.kind != R_MORE; if (clip) rt->PushAxisAlignedClip(R(gx + 4, listTop, gw - 8, listH), D2D1_ANTIALIAS_MODE_ALIASED);
        if (r.kind == R_X) { if (hot) edge(R(r.x + 1, r.y + 1, P_CAP - 3, P_CAP - 3), 0, bar, 1); }
        else if (r.col == 2) { if (hot) fill(r.x, r.y, r.w, r.h, bar); text(r.text, r.x + 8, r.y, r.w - 8, r.h, hot ? L->hotText : 0, 11, 700); }
        else if (r.col == 1) {        // a group, put away: a little window with programs in it
            const float x = r.x + (r.w - 32) / 2, y = r.y + 4; fill(x, y, 32, 32, 0); fill(x + 1, y + 1, 30, 30, paper); fill(x + 1, y + 1, 30, 6, 0x008080); fill(x + 1, y + 7, 30, 1, 0); static const UINT32 dots[] = { 0xB02020, 0x1F4FB0, 0xC9A000, 0x208040, 0x7A2A8C, 0x606060 }; for (int k = 0; k < 6; k++) { const float a = x + 4 + k % 3 * 9, b = y + 11 + k / 3 * 10; fill(a, b, 6, 6, 0); fill(a + 1, b + 1, 4, 4, dots[k]); } named(r, r.y + 39, hot);
        }
        else if (r.kind == R_MORE) { auto q = R(r.x + 4, r.y + 4, r.w - 8, r.h - 8); rt->FillRectangle(q, br(paper).Get()); edge(q, 0, 0, 1); text(typed, r.x + 10, r.y, r.w - 22, r.h, 0, 11); caret(r.x + 11 + std::min(r.w - 24, wide(typed, 11)), r.y + 8, 14, 0); }
        else if (r.kind == R_HEAD) text(r.text, r.x + 6, r.y, r.w - 10, r.h, 0, 11, 700); else if (r.kind == R_NOTE) text(r.text, r.x + 6, r.y, r.w - 10, r.h, 0, 11);
        else if (view == V_SEARCH) { if (hot) fill(r.x, r.y, r.w, r.h, bar); icon(r.key, r.x + 8, r.y + (r.h - 16) / 2, 16); text(r.text, r.x + 32, r.y, r.w - 38, r.h, hot ? L->hotText : 0, 11); }
        else { icon(r.key, r.x + (r.w - 32) / 2, r.y + 6, 32); named(r, r.y + 42, hot); }
        if (clip) rt->PopAxisAlignedClip();
    }
    if (scrollMost > 0) { const float x = gx + gw - 4 - 12, th = std::max(24.f, listH * listH / (listH + scrollMost)), y = listTop + scroll / scrollMost * (listH - th); fill(x, listTop - 1, 12, listH, 0xC0C0C0); raised(R(x, y, 12, th), grey_); }
    if (dropAt >= 0) for (auto& r : p.rows) if (r.pin && (r.n == dropAt || r.n == dropAt - 1)) { fill(r.n == dropAt ? r.x - 1 : r.x + r.w - 1, r.y + 4, 2, r.h - 8, 0); break; }
}
