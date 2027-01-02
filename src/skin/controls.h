// Inside ordinary programs: the buttons, boxes, tabs, lists, sliders and dialogs they borrow from Windows, in the skin's look. Part of skindll.cpp.
// Windows' own controls ask its theme for each picture, and inside.h has pointed those calls here. What a program draws for itself stays as it is.
// It lasts for as long as the thread has a window with a frame of ours that wants it.
#pragma once
static const SkinDlg* dlgScale(int dpi) { const SkinData* d = in->look->d; return &d->plainDlg[skinScale(d, dpi) - d->scale]; }
template<class F> static void upon(HDC dc, const RECT& r, const RECT* clip, F f) {      // as onto, but over what is there already
    RECT c = r, q; if (clip && !IntersectRect(&c, &r, clip)) return; if (GetClipBox(dc, &q) != ERROR && !IntersectRect(&c, &c, &q)) return; int w = c.right - c.left, h = c.bottom - c.top; if (w < 1 || h < 1 || w > 16000 || h > 16000) return;
    BITMAPINFO i{ { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 } }; void* px = 0; HDC m = CreateCompatibleDC(dc); HBITMAP b = m ? CreateDIBSection(m, &i, 0, &px, 0, 0) : 0; if (b) { HGDIOBJ o = SelectObject(m, b); BitBlt(m, 0, 0, w, h, dc, c.left, c.top, SRCCOPY); GdiFlush(); f(SkinStrip{ (UINT32*)px, c, m }); for (int n = 0; n < w * h; n++) ((UINT32*)px)[n] |= 0xFF000000; BitBlt(dc, c.left, c.top, w, h, m, 0, 0, SRCCOPY); SelectObject(m, o); DeleteObject(b); } if (m) DeleteDC(m);
}
static COLORREF colourOf(UINT32 v) { return RGB(v >> 16 & 255, v >> 8 & 255, v & 255); }
static struct Brush { UINT32 v; HBRUSH b; } brushes[64];
static HBRUSH brushOf(UINT32 v) {        // never let go: a program may hold on to one. One that a program has deleted, thinking it its own, is made again
    HBRUSH r = 0; AcquireSRWLockExclusive(&lock); for (auto& k : brushes) { if (k.b && k.v != v) continue; LOGBRUSH l; if (k.b && (GetObject(k.b, sizeof l, &l) != sizeof l || l.lbStyle != BS_SOLID || l.lbColor != colourOf(v))) k.b = 0; if (!k.b) k = { v, CreateSolidBrush(colourOf(v)) }; r = k.b; break; } ReleaseSRWLockExclusive(&lock); return r ? r : GetSysColorBrush(COLOR_3DFACE);
}
static bool brushOurs(HBRUSH b) { bool y = false; AcquireSRWLockShared(&lock); for (auto& k : brushes) y |= b && k.b == b; ReleaseSRWLockShared(&lock); return y; }
static void centred(const SkinStrip& c, const SkinData* d, const SkinPart& p, const RECT& r) { int x = r.left + (r.right - r.left - p.w) / 2, y = r.top + (r.bottom - r.top - p.h) / 2; skinBlit(c, d, p, { x, y, x + p.w, y + p.h }); }

static bool paged(HWND h) { return GetWindowLong(h, GWL_STYLE) & WS_CHILD && IsThemeDialogTextureEnabledP && IsThemeDialogTextureEnabledP(h); }      // a page behind a row of tabs

static bool controlPart(const WCHAR* n, HDC dc, int part, int state, const RECT& r, const RECT* clip) {        // false: not one of ours, so Windows draws it
    HWND of = WindowFromDC(dc); int dpi = of ? (int)GetDpiForWindow(of) : in->dpi; if (!dpi) dpi = in->dpi; const SkinData* d = in->look->d; const SkinDlg* k = dlgScale(dpi); auto one = [&](const SkinPart& p) { upon(dc, r, clip, [&](const SkinStrip& c) { skinBlit(c, d, p, r); }); return true; }; auto mid = [&](const SkinPart& p) { upon(dc, r, clip, [&](const SkinStrip& c) { centred(c, d, p, r); }); return true; }; auto is = [&](const WCHAR* s) { return !lstrcmpi(n, s); }; int st = state < 1 ? 0 : (state - 1) % 4;
    if (is(L"Button")) { if (part == 1) return one(k->btn[state < 1 ? 0 : state > 5 ? 4 : state - 1]); const SkinDlg* t = r.bottom - r.top < MulDiv(13, dpi, 96) ? dlgScale(MulDiv(r.bottom - r.top, 96, 13)) : k; if (part == 2) return mid(t->radio[state > 4][st]); if (part == 3) return mid(t->check[state > 8 ? 2 : state > 4][st]); if (part == 4) return one(k->group); return false; }
    if (is(L"Tab")) { if (part >= 1 && part <= 8) return one(k->tab[state == 5 ? 0 : st]); if (part == 9) return one(k->page); if (part == 10) { FillRect(dc, &r, brushOf(d->plainPage)); return true; } return false; }
    if (is(L"ComboBox")) { if (part == 1 || part == 6 || part == 7) { int u = dpi >= 144 ? 2 : 1; RECT q = r; InflateRect(&q, -u, -u); if (q.right - q.left > GetSystemMetricsForDpi(SM_CXVSCROLL, dpi)) q.left = q.right - GetSystemMetricsForDpi(SM_CXVSCROLL, dpi); upon(dc, r, clip, [&](const SkinStrip& c) { if (!d->oneRow || st == 1 || st == 2) skinBlit(c, d, k->drop[st], q); else if (part == 1) { const UINT32 in = 0xFF000000 | (st ? d->plainFace : 0xFFFFFF); for (int y = max(q.top, c.r.top); y < min(q.bottom, c.r.bottom); y++) for (int x = max(q.left, c.r.left); x < min(q.right, c.r.right); x++) c.px[(SIZE_T)(y - c.r.top) * (c.r.right - c.r.left) + x - c.r.left] = in; } centred(c, d, k->sign[1][st == 3], q); }); return true; }       // the flat looks have no box round the arrow until it is pointed at
        if (part == 5 && d->oneRow) return one(k->drop[st]); if (part == 2 || part == 3 || part == 4 || part == 5) return one(k->field[st == 3]); return false; }
    if (is(L"Edit")) { WCHAR q[16] = L""; if (part == 1 || part == 3) { if (of) GetClassName(of, q, 16); if (part == 3 || !lstrcmpi(q, L"Edit")) { FillRect(dc, clip ? clip : &r, state == (part == 3 ? 3 : 4) ? brushOf(d->plainFace) : GetSysColorBrush(COLOR_WINDOW)); return true; } } if (part == 1 || part >= 5 && part <= 9) return one(k->field[st == 3]); return false; } if ((is(L"ListView") || is(L"TreeView") || is(L"ListBox")) && (!part || is(L"ListBox") && part <= 4)) return one(k->field[0]);
    if (is(L"Progress")) switch (part) { case 1: case 2: case 11: case 12: FillRect(dc, clip ? clip : &r, brushOf(d->plainFace)); return one(k->bar); case 7: case 9: return true; case 3: case 4: case 5: case 6: case 8: case 10: { bool up = part == 4 || part == 6 || part == 10, runs = in->bar && GetWindowLong(in->bar, GWL_STYLE) & 8; if ((part == 8 || part == 10) != runs) return true;        // one that only says it is busy: a few blocks go along it
         upon(dc, r, clip, [&](const SkinStrip& c) { const SkinPart& p = k->chunk[up]; int gap = 2 * dpi / 96, z = up ? p.h : p.w; RECT in = r; int e = 3 * dpi / 96; InflateRect(&in, -e, -e); if (up) in.top += dpi / 96; else in.right -= dpi / 96; if (runs) if (up) in.top += (in.bottom - in.top) / 2; else in.right -= (in.right - in.left) / 2; if (up) for (int y = in.bottom; y > in.top; y -= z + gap) skinBlit(c, d, p, { in.left, max((LONG)(y - z), in.top), in.right, y }); else for (int x = in.left; x < in.right; x += z + gap) skinBlit(c, d, p, { x, in.top, min((LONG)(x + z), in.right), in.bottom }); }); return true; } default: return false; }
    if (is(L"Spin")) { if (part < 1 || part > 4) return false; int way = part == 1 ? 0 : part == 2 ? 1 : part == 3 ? 3 : 2; upon(dc, r, clip, [&](const SkinStrip& c) { skinBlit(c, d, k->drop[st], r); centred(c, d, k->sign[way][st == 3], r); }); return true; }
    if (is(L"TrackBar")) { if (part == 1 || part == 2) return one(k->groove); if (part < 3 || part > 8) return false; const int way = part - 3, z = way > 2 ? r.right - r.left : r.bottom - r.top; const SkinDlg* t = z < MulDiv(19, dpi, 96) ? dlgScale(MulDiv(z, 96, 19)) : k; return mid(t->knob[way][state == 5 ? 3 : state == 3 ? 2 : state == 2 ? 1 : 0]); }
    if (is(L"Toolbar")) { if (part < 1 || part > 4) return false; if (state == 2 || state == 6) return one(k->tool[0]); if (state == 3) return one(k->tool[1]); if (state == 5) return one(k->tool[2]); return part == 1 || part == 3; }
    if (is(L"Rebar")) { if (part == 0 || part == 3 || part == 6) { if (part != 3) FillRect(dc, &r, brushOf(d->plainFace)); return true; } return false; } if (is(L"Status")) { if (part) return false; const SkinIn* i = inScale(dpi); return one(i->foot); }
    if (is(L"Tooltip") && part == 1) return one(k->tip); return false;
}
static HRESULT WINAPI ourParent(HWND h, HDC dc, const RECT* r) {      // behind a tick box and the like. On a page Windows would use its own white
    HWND p = GetParent(h); if (in && in->all && p && paged(p)) for (HWND q : in->plates) if (q == p) { RECT c; GetClientRect(h, &c); FillRect(dc, r ? r : &c, brushOf(in->look->d->plainPage)); return S_OK; } return themeParent(h, dc, r);
}
static bool titled(HTHEME t, int part, int state) { WCHAR c[64] = L""; if (!in || !in->all || part != 4 || state == 2 || !themeClass || FAILED(themeClass(t, c, 64))) return false; const WCHAR* n = c; for (const WCHAR* p = c; *p; p++) if (p[0] == ':' && p[1] == ':') n = p + 2; return !lstrcmpi(n, L"Button") && !dark(c); }       // a group's title
static HRESULT WINAPI ourTextEx(HTHEME t, HDC dc, int p, int s, LPCWSTR x, int n, DWORD f, LPRECT r, const DTTOPTS* o) { DTTOPTS q{ sizeof q }; if (titled(t, p, s)) { if (o && o->dwSize == sizeof q) q = *o; q.dwFlags |= DTT_TEXTCOLOR; q.crText = colourOf(in->look->d->plainTitle); o = &q; } return themeTextEx(t, dc, p, s, x, n, f, r, o); }
static HRESULT WINAPI ourText(HTHEME t, HDC dc, int p, int s, LPCWSTR x, int n, DWORD f, DWORD f2, LPCRECT r) { if (r && titled(t, p, s)) { RECT q = *r; return ourTextEx(t, dc, p, s, x, n, f, &q, 0); } return themeText(t, dc, p, s, x, n, f, f2, r); }
static DWORD WINAPI ourColour(int i) { return in && in->all && i == COLOR_3DFACE ? colourOf(in->look->d->plainFace) : GetSysColor(i); }
static HBRUSH WINAPI ourBrush(int i) { return in && in->all && i == COLOR_3DFACE ? brushOf(in->look->d->plainFace) : GetSysColorBrush(i); }

// ---- what is behind the controls ----
static LRESULT CALLBACK plateProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR ref) {        // ref: 1 a dialog, 2 a plain window whose class is painted in the usual grey, 3 a bar that fills up
    if (m == WM_NCDESTROY) { if (in) for (auto& p : in->plates) if (p == h) p = 0; RemoveWindowSubclass(h, plateProc, 0x5D0F); return DefSubclassProc(h, m, w, l); } if (!in || !in->all) return DefSubclassProc(h, m, w, l); if (ref == 3) { HWND was = in->bar; in->bar = h; LRESULT r = DefSubclassProc(h, m, w, l); if (in) in->bar = was; return r; }
    if (m == WM_CTLCOLORDLG || m == WM_CTLCOLORSTATIC || m == WM_CTLCOLORBTN) {
        LRESULT r = DefSubclassProc(h, m, w, l); if (!in || !in->all || !r) return r; bool page = ref == 1 && paged(h); COLORREF sys = GetSysColor(COLOR_3DFACE); LOGBRUSH b{}; bool usual = (HBRUSH)r == GetSysColorBrush(COLOR_3DFACE) || (HBRUSH)r == (HBRUSH)(COLOR_3DFACE + 1); if (!usual && GetObject((HGDIOBJ)r, sizeof b, &b)) usual = b.lbStyle == BS_SOLID ? b.lbColor == sys || page && b.lbColor == 0xFFFFFF : page && (b.lbStyle == BS_PATTERN || b.lbStyle == BS_DIBPATTERN || b.lbStyle == BS_DIBPATTERNPT); const SkinData* d = in->look->d;
        if (!usual) return r; UINT32 v = page ? d->plainPage : d->plainFace; SetBkColor((HDC)w, colourOf(v)); return (LRESULT)brushOf(v);
    }
    if (m == WM_ERASEBKGND && ref == 2) {       // only where the program itself leaves it plain grey, so a picture or banner it draws there stays
        LRESULT r = DefSubclassProc(h, m, w, l); RECT c, k; if (!r || !in || !in->all || !GetClientRect(h, &c) || GetClipBox((HDC)w, &k) <= NULLREGION) return r; COLORREF sys = GetSysColor(COLOR_3DFACE); LONG xs[]{ k.left, (k.left + k.right) / 2, k.right - 1 }, ys[]{ k.top, (k.top + k.bottom) / 2, k.bottom - 1 }; for (LONG y : ys) for (LONG x : xs) { COLORREF q = GetPixel((HDC)w, x, y); if (q != CLR_INVALID && q != sys) return r; } FillRect((HDC)w, &c, brushOf(in->look->d->plainFace)); return r;
    }
    return DefSubclassProc(h, m, w, l);
}
static void takePlate(HWND h) {
    if (!in || !in->all || GetWindowThreadProcessId(h, 0) != GetCurrentThreadId()) return; WCHAR c[64] = L""; GetClassName(h, c, 64); ULONG_PTR b = GetClassLongPtr(h, GCLP_HBRBACKGROUND); int kind = !lstrcmp(c, L"#32770") ? 1 : b == COLOR_3DFACE + 1 || b == (ULONG_PTR)GetSysColorBrush(COLOR_3DFACE) ? 2 : 0; if (!lstrcmpi(c, L"msctls_progress32")) kind = 3; if (!kind) return;
    if (kind == 2) for (auto* n : { L"msctls_statusbar32", L"ToolbarWindow32", L"ReBarWindow32", L"SysTabControl32", L"msctls_trackbar32", L"msctls_updown32", L"tooltips_class32" }) if (!lstrcmpi(c, n)) return;
    for (auto& p : in->plates) if (p == h) return; for (auto& p : in->plates) if (!p) { if (SetWindowSubclass(h, plateProc, 0x5D0F, kind)) p = h; return; }
}

// ---- the row of menus ----
// Windows asks the window itself to draw it, by messages it has never written up. Where they don't come, the row keeps Windows' own grey
struct BarAsk { HMENU menu; HDC dc; DWORD flags; }; struct BarItem { DRAWITEMSTRUCT d; BarAsk bar; int at; };
static bool menuRow(HWND h, UINT m, LPARAM l) {
    if (!in || !in->all || !l) return false; const SkinData* d = in->look->d; if (m == 0x91) { auto* a = (BarAsk*)l; MENUBARINFO i{ sizeof i }; RECT w; if (!GetMenuBarInfo(h, OBJID_MENU, 0, &i) || !GetWindowRect(h, &w)) return false; RECT r = i.rcBar; OffsetRect(&r, -w.left, -w.top); r.bottom++; FillRect(a->dc, &r, brushOf(d->plainFace)); return true; }
    auto* a = (BarItem*)l; WCHAR t[128] = L""; MENUITEMINFO i{ sizeof i }; i.fMask = MIIM_STRING | MIIM_FTYPE; i.dwTypeData = t; i.cch = 127; if (!GetMenuItemInfo(a->bar.menu, a->at, TRUE, &i) || i.fType & (MFT_OWNERDRAW | MFT_BITMAP) || !t[0]) return false; UINT s = a->d.itemState; HDC dc = a->bar.dc; RECT r = a->d.rcItem; bool hot = s & (ODS_HOTLIGHT | ODS_SELECTED), off = s & (ODS_GRAYED | ODS_DISABLED | ODS_INACTIVE);
    FillRect(dc, &r, brushOf(hot ? d->plainPick : d->plainFace)); int was = SetBkMode(dc, TRANSPARENT); COLORREF k = SetTextColor(dc, off ? RGB(120, 118, 110) : hot ? RGB(255, 255, 255) : 0); DrawText(dc, t, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | (s & ODS_NOACCEL ? DT_HIDEPREFIX : 0)); SetTextColor(dc, k); SetBkMode(dc, was); return true;
}
static void menuBack(HWND h, bool on) {       // a window whose frame Windows doesn't draw has its menus drawn the old way, which asks nobody but does use the menu's own brush
    HMENU m = GetMenu(h); MENUINFO i{ sizeof i, MIM_BACKGROUND }; if (!in || !in->all || !m || !GetMenuInfo(m, &i) || i.hbrBack && !brushOurs(i.hbrBack)) return; HBRUSH want = on ? brushOf(in->look->d->plainFace) : 0; if (want == i.hbrBack) return; i.hbrBack = want; if (!SetMenuInfo(m, &i) || !want) return; for (auto& k : in->menus) if (k == m) return; for (auto& k : in->menus) if (!IsMenu(k)) { k = m; return; }
}
static void menuLine(HWND h) {       // the light line Windows leaves under it
    MENUBARINFO i{ sizeof i }; RECT w; if (!in || !in->all || !GetMenu(h) || !GetMenuBarInfo(h, OBJID_MENU, 0, &i) || !GetWindowRect(h, &w)) return; RECT r{ i.rcBar.left - w.left, i.rcBar.bottom - w.top, i.rcBar.right - w.left, i.rcBar.bottom - w.top + 1 }; if (HDC dc = GetWindowDC(h)) { FillRect(dc, &r, brushOf(in->look->d->plainFace)); ReleaseDC(h, dc); }
}

// ---- in and out ----
static BOOL CALLBACK slider(HWND c, LPARAM) { WCHAR n[32] = L""; GetClassName(c, n, 32); if (!lstrcmpi(n, L"msctls_trackbar32") && GetWindowThreadProcessId(c, 0) == GetCurrentThreadId()) SendMessage(c, WM_THEMECHANGED, 0, 0); return TRUE; }       // these keep a picture of themselves
static void redrawIn(HWND h) { EnumChildWindows(h, slider, 0);  RedrawWindow(h, 0, 0, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN); }
static bool controlsIn(HWND h, DWORD pid, UINT32 gen) {         // one more window on this thread that wants them
    if (in && !in->all) return false; if (in) { in->users++; if (in->look->gen != gen || in->look->dock != pid) if (Look* k = takeLook(pid, gen)) { Look* was = in->look; in->look = k; dropLook(was); } }
    else { if (!themeCalls()) return false; Look* k = takeLook(pid, gen); if (!k) return false; Inside* i = (Inside*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Inside)); if (!i) { dropLook(k); return false; } i->all = true; i->users = 1; i->look = k; i->dpi = GetDpiForWindow(h); in = i; redirects(true); i->born = SetWindowsHookEx(WH_CBT, born, 0, GetCurrentThreadId()); }
    takePlate(h); takeBar(h); EnumChildWindows(h, [](HWND c, LPARAM) -> BOOL { takePlate(c); takeBar(c); return TRUE; }, 0); return true;
}
static void controlsOut(HWND h, bool dying) {
    if (!in || !in->all) return; if (--in->users < 1) { Inside* i = in; if (i->born) UnhookWindowsHookEx(i->born); for (auto* b : i->bars) if (b) leaveBar(b); for (auto& p : i->plates) if (p) RemoveWindowSubclass(p, plateProc, 0x5D0F); for (HMENU m : i->menus) { MENUINFO q{ sizeof q, MIM_BACKGROUND }; if (m && GetMenuInfo(m, &q) && brushOurs(q.hbrBack)) { q.hbrBack = 0; SetMenuInfo(m, &q); } } in = 0; redirects(false); dropLook(i->look); HeapFree(GetProcessHeap(), 0, i); } if (!dying) redrawIn(h);
}
