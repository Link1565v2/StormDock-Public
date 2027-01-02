// The Start menus of Windows Vista and 7 as their Windows Classic look had them: the same two columns and the same rows, on plain grey. In startmenu.cpp, in its unnamed namespace, as drawSeven's other half; plain is on for it.
void drawGrey() {
    auto& p = panes[0]; const float u = std::max(1.f, floorf(K + .25f)) / K, x0 = PAD, y0 = PAD, W = 424, H = p.H - 2 * PAD, px = x0 + 9, pw = 254, sy = p.H - PAD - 38, mid = px + pw + 3; const UINT32 back = L->right, dim = 0x808080, lit = 0xFFFFFF; Str hotKey;
    auto fill = [&](float x, float y, float w, float h, UINT32 c) { rt->FillRectangle(R(x, y, w, h), br(c).Get()); }; auto across = [&](float x, float y, float w) { fill(x, y, w, u, dim); fill(x, y + u, w, u, lit); }; auto sunk = [&](float x, float y, float w, float h) { fill(x, y, w, h, lit); fill(x, y, w - u, h - u, dim); fill(x + u, y + u, w - 2 * u, h - 2 * u, back); fill(x + u, y + u, w - 3 * u, h - 3 * u, 0x404040); fill(x + 2 * u, y + 2 * u, w - 4 * u, h - 4 * u, page()); };
    auto push = [&](const Row& r, bool hot) { const float a = roundf(r.x * K) / K, b = roundf(r.y * K) / K; raised(R(a, b, r.w, r.h), back); if (hot) edge(R(a + 3, b + 3, r.w - 7, r.h - 7), 0, 0x404040, 1); };
    raised(R(x0, y0, W, H), back); fill(mid, y0 + 3, u, sy - 6 - y0 - 3, dim); fill(mid + u, y0 + 3, u, sy - 6 - y0 - 3, lit); across(x0 + 3, sy - 6, W - 6); across(px - 2, listTop + listH + 2, pw);
    for (int i = 0; i < (int)p.rows.size(); i++) {
        auto& r = p.rows[i]; if (!shows(r)) continue; const bool hot = i == p.hot && live(r), clip = !r.col && r.kind != R_ALL && r.kind != R_MORE, button = r.kind == R_SHUT || r.kind == R_LOCK || r.kind == R_ARROW; const UINT32 ink = hot ? L->hotText : night ? INK | 0xE8E8E8 : 0; if (clip) rt->PushAxisAlignedClip(R(px - 4, listTop, pw + 4, listH), D2D1_ANTIALIAS_MODE_ALIASED);
        if (hot && !button) { fill(r.x - (r.col ? 0 : 3), r.y, r.w - (r.col ? 0 : scrollMost > 0 && clip ? 10 : 2), r.h - 1, L->hot); if (r.col && r.key.compare(0, 5, L"icon:")) hotKey = r.key; }
        if (r.kind == R_LINE) across(r.x + (r.col ? 2 : 0), r.y + 3, r.w - (r.col ? 6 : 4)); else if (r.kind == R_HEAD) text(r.text, r.x + 8, r.y + 1, r.w - 16, r.h - 2, 0, 11, 700); else if (r.kind == R_NOTE) text(r.text, r.x + 10, r.y, r.w - 18, r.h, 0x404040, 11);
        else if (button) {
            push(r, hot); if (r.kind == R_ARROW) rightArrow(r.x + r.w / 2 - 2, r.y + r.h / 2, 0); else if (vista) text(r.kind == R_SHUT ? L"\uE7E8" : L"\uE72E", r.x, r.y, r.w, r.h, 0, 14, 400, 2, -1, L"Segoe MDL2 Assets"); else text(r.text, r.x, r.y, r.w, r.h, 0, 11, 400, 2);
        }
        else if (r.kind == R_ALL) { const float ax = r.x + 12, ay = r.y + r.h / 2, k = view == V_ALL ? -1.f : 1.f; shape({ { ax - 2 * k, ay - 4 }, { ax + 2 * k, ay }, { ax - 2 * k, ay + 4 } }, br(ink).Get()); text(r.text, r.x + 34, r.y, 180, r.h, ink, 11); }
        else if (r.kind == R_MORE) text(r.text, r.x + 34, r.y, 180, r.h, ink, 11);
        else if (r.col) { const bool doc = r.kind == R_DOC; if (doc) icon(r.key, r.x + 6, r.y + 4, 16); text(r.text, r.x + (doc ? 27 : 9), r.y, r.w - (doc ? 32 : 24), r.h - 1, ink, 11); if (r.kind == R_RECENT) rightArrow(r.x + r.w - 12, r.y + r.h / 2, ink); }
        else if (r.h > 30) { icon(r.key, r.x + 2, r.y + 2, 32); text(r.text, r.x + 42, r.y, r.w - 66, r.h - 1, ink, 11); if (r.more) rightArrow(r.x + r.w - 15, r.y + r.h / 2, ink); }
        else { const float d = r.deep * 16.f; icon(r.kind == R_FOLDER ? L"icon:%SystemRoot%\\System32\\shell32.dll,-4" : r.key, r.x + 6 + d, r.y + 4, 16); rowText(r, r.x + 28 + d, ink, 11, 400, -1, scrollMost > 0 ? 12.f : 0.f); }
        if (clip) rt->PopAxisAlignedClip();
    }
    if (scrollMost > 0) { const float th = std::max(24.f, listH * listH / (listH + scrollMost)), y = listTop + scroll / scrollMost * (listH - th), x = px + pw - 11; fill(x, listTop, 12, listH, 0xEAE8E4); raised(R(x, y, 12, th), back); }
    if (dropAt >= 0) for (auto& r : p.rows) if (r.pin && (r.n == dropAt || r.n == dropAt - 1)) { fill(r.x + 2, r.n == dropAt ? r.y - 1 : r.y + r.h - 2, r.w - 8, 2, 0); break; }
    // what to look for, and its little blue button
    const float bx = px - 4, bw = pw - 24; sunk(bx, sy + 2, bw, 23); text(typed.empty() ? vista ? L"Start Search" : L"Search programs and files" : typed, bx + 6, sy + 2, bw - 10, 23, typed.empty() ? 0x808080 : 0, 11); if (!typed.empty()) caret(bx + 7 + std::min(bw - 14, wide(typed, 11)), sy + 6, 15, 0);
    { auto q = R(bx + bw + 4, sy + 3, 21, 21); grad(q, 2, { { 0, C(0x6FA8F0) }, { 1, C(0x1C4FC4) } }); edge(q, 2, 0x12357E, 1); text(L"\uE721", bx + bw + 4, sy + 3, 21, 21, 0xFFFFFF, 12, 400, 2, -1, L"Segoe MDL2 Assets"); }
    if (view != V_JUMP) faceBox(px + pw + 8 + (W - pw - 26 - 62) / 2 - 2, PAD + 8, 62, hotKey);
}
