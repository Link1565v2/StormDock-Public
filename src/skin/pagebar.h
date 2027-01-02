// The scroll bar of Explorer's newer pages, such as Home on Windows 11. Those draw themselves and have no control to dress, so this is a bar of our own over theirs: it asks the page how far down it is, and tells it where to go. Part of wrap.h.
#pragma once

namespace pages {
using classic::ComPtr; using classic::min; using classic::max; enum { WM_PAGE = WM_APP + 9 }; struct Told { HWND page; bool on; double at, view; };
struct View { ComPtr<IUIAutomationElement> e; ComPtr<IUIAutomationScrollPattern> p; }; static std::map<HWND, View> views;       // only for classic's thread
struct Page { HWND h, g, page; const SkinData* d; const SkinScale* s; double at, view, want; bool on, busy, over; int hot, down, inside, grab, W, H; };       // at, view: how far down, and how much of it shows, in hundredths. want: where it is to go next, or under 0. hot, down: 1 and 5 the arrows, 2 and 4 beside what slides, 3 that itself
static std::map<HWND, Page*> bars; static Page* barOf(HWND g) { auto k = bars.find(g); return k == bars.end() ? 0 : k->second; }

static bool read(const View& v, Told& o) { BOOL on = FALSE; RECT r{}; if (!v.p || FAILED(v.e->get_CurrentBoundingRectangle(&r)) || r.right <= r.left || FAILED(v.p->get_CurrentVerticallyScrollable(&on))) return false; o.on = on != 0; return !on || SUCCEEDED(v.p->get_CurrentVerticalScrollPercent(&o.at)) && SUCCEEDED(v.p->get_CurrentVerticalViewSize(&o.view)); }
static View find(HWND page) {       // the tallest part of it that can scroll
    View v; HWND in = FindWindowEx(page, 0, L"Microsoft.UI.Content.DesktopChildSiteBridge", 0); ComPtr<IUIAutomationElement> e; ComPtr<IUIAutomationCondition> k; ComPtr<IUIAutomationElementArray> a; int n = 0; VARIANT yes; yes.vt = VT_BOOL; yes.boolVal = VARIANT_TRUE; if (!in || !classic::uia || FAILED(classic::uia->ElementFromHandle(in, &e)) || !e || FAILED(classic::uia->CreatePropertyCondition(UIA_IsScrollPatternAvailablePropertyId, yes, &k)) || FAILED(e->FindAll(TreeScope_Descendants, k.Get(), &a)) || !a) return v; a->get_Length(&n);
    for (int i = 0, tall = 0; i < n && i < 12; i++) { ComPtr<IUIAutomationElement> q; ComPtr<IUIAutomationScrollPattern> p; RECT r{}; if (FAILED(a->GetElement(i, &q)) || !q || FAILED(q->get_CurrentBoundingRectangle(&r)) || r.bottom - r.top <= tall || FAILED(q->GetCurrentPatternAs(UIA_ScrollPatternId, IID_PPV_ARGS(&p))) || !p) continue; tall = r.bottom - r.top; v.e = q; v.p = p; } return v;
}
static void ask(Page& k) {
    if (k.busy || !k.page) return; k.busy = true; HWND g = k.g, page = k.page; double to = k.want; k.want = -1;
    classic::job([g, page, to] { for (auto i = views.begin(); i != views.end();) if (IsWindow(i->first)) i++; else i = views.erase(i); auto* o = new Told{ page }; if (IsWindowVisible(page)) { View& v = views[page]; if (to >= 0 && v.p) v.p->SetScrollPercent(UIA_ScrollPatternNoScroll, to); if (!read(v, *o)) { v = find(page); *o = { page }; if (!read(v, *o)) *o = { page }, views.erase(page); } } if (!PostMessage(g, WM_PAGE, 0, (LPARAM)o)) delete o; });
}
struct Slide { int btn, a, b, room; };
static Slide slide(const Page& k) { Slide o{}; o.btn = min((int)GetSystemMetricsForDpi(SM_CYVSCROLL, k.s->dpi), k.H / 2); int track = k.H - 2 * o.btn, z = max((int)(track * k.view / 100), 17 * k.s->dpi / 96); if (z > track) return o; o.room = track - z; o.a = o.btn + (int)(o.room * k.at / 100 + .5); o.b = o.a + z; return o; }
static void paint(Page& k, HDC to = 0) {
    if (!k.d || k.W < 1 || k.H < 1) return; HDC d = to ? to : GetDC(k.g), m = CreateCompatibleDC(d); BITMAPINFO i{ { sizeof(BITMAPINFOHEADER), k.W, -k.H, 1, 32 } }; void* px = 0; HBITMAP b = CreateDIBSection(d, &i, 0, &px, 0, 0);
    if (b) { HGDIOBJ had = SelectObject(m, b); const SkinIn& n = k.d->in[k.s - k.d->scale]; const Slide s = slide(k); SkinStrip c{ (UINT32*)px, { 0, 0, k.W, k.H }, m }; for (int q = 0; q < k.W * k.H; q++) c.px[q] = 0xFF000000; auto st = [&](int part) { return k.down == part ? part == 3 || k.inside == part ? 2 : 0 : !k.down && k.hot == part ? 1 : 0; };
        skinBlit(c, k.d, n.track[0], c.r); skinBlit(c, k.d, n.push[0][st(1)], { 0, 0, k.W, s.btn }); skinBlit(c, k.d, n.push[1][st(5)], { 0, k.H - s.btn, k.W, k.H }); if (s.b > s.a) { skinBlit(c, k.d, n.thumb[0][st(3)], { 0, s.a, k.W, s.b }); const SkinPart& g = n.grip[0]; if (s.b - s.a > 2 * g.h) { int x = (k.W - g.w) / 2, y = (s.a + s.b - g.h) / 2; skinBlit(c, k.d, g, { x, y, x + g.w, y + g.h }); } }
        GdiFlush(); BitBlt(d, 0, 0, k.W, k.H, m, 0, 0, SRCCOPY); SelectObject(m, had); DeleteObject(b); } DeleteDC(m); if (!to) ReleaseDC(k.g, d);
}
static int partAt(const Page& k, POINT p) { Slide s = slide(k); return p.x < 0 || p.y < 0 || p.x >= k.W || p.y >= k.H ? 0 : p.y < s.btn ? 1 : p.y >= k.H - s.btn ? 5 : s.b <= s.a ? 0 : p.y < s.a ? 2 : p.y < s.b ? 3 : 4; }
static void go(Page& k, double to) { to = to < 0 ? 0 : to > 100 ? 100 : to; if (to == k.at) return; k.at = k.want = to; paint(k); ask(k); }
static void by(Page& k, double part) { if (k.view > 0 && k.view < 100) go(k, k.at + part * k.view / (100 - k.view) * 100); }       // part: of what shows at once
static void step(Page& k) { if (k.down && k.down != 3 && k.inside == k.down) by(k, k.down == 1 ? -.1 : k.down == 5 ? .1 : k.down == 2 ? -.9 : .9); }
static bool dressed(const Page& k) { for (HWND p = k.page; p; p = p == k.h ? 0 : GetAncestor(p, GA_PARENT)) if (GetProp(p, SKIN_IN_PROP)) return true; return false; }       // only beside scroll bars that have the look too
static bool fit(Page& k, bool may) {        // true when it has just come up
    RECT r; if (!may || !k.on || !k.page || !k.d || !IsWindowVisible(k.page) || !dressed(k) || !GetWindowRect(k.page, &r) || r.bottom - r.top < 40) { if (IsWindowVisible(k.g)) ShowWindow(k.g, SW_HIDE); return false; } const int W = min((int)GetSystemMetricsForDpi(SM_CXVSCROLL, k.s->dpi), (int)(r.right - r.left)), H = r.bottom - r.top; const bool was = IsWindowVisible(k.g) != 0, size = W != k.W || H != k.H; k.W = W; k.H = H; RECT q; GetWindowRect(k.g, &q);
    if (!was || size || q.left != r.right - W || q.top != r.top) SetWindowPos(k.g, 0, r.right - W, r.top, W, H, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING | (was ? 0 : SWP_SHOWWINDOW)); if (!was || size) paint(k); return !was;
}
static void (*changed)(HWND);       // from wrap.h: it may have to come or go
static LRESULT CALLBACK proc(HWND g, UINT m, WPARAM w, LPARAM l) {
    Page* k = barOf(g); if (!k) { if (m == WM_PAGE) { delete (Told*)l; return 0; } return DefWindowProc(g, m, w, l); } POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    switch (m) {
    case WM_PAGE: { std::unique_ptr<Told> o((Told*)l); k->busy = false; if (o->page != k->page) return 0; if (k->want >= 0) { ask(*k); return 0; } if (k->down == 3) return 0; const bool draw = o->on && (fabs(o->at - k->at) > .01 || fabs(o->view - k->view) > .01), turn = o->on != k->on; k->on = o->on; if (o->on) k->at = o->at < 0 ? 0 : o->at, k->view = o->view; if (turn && changed) changed(k->h); else if (draw && IsWindowVisible(g)) paint(*k); return 0; }
    case WM_TIMER: {
        if (w == 2) { SetTimer(g, 2, 50, 0); POINT c; GetCursorPos(&c); ScreenToClient(g, &c); k->inside = partAt(*k, c); step(*k); return 0; } if (!k->page || !IsWindow(k->page)) { KillTimer(g, 1); k->page = 0; k->on = false; if (changed) changed(k->h); return 0; } RECT r; POINT c; GetCursorPos(&c); GetWindowRect(k->page, &r); const bool seen = IsWindowVisible(k->page) != 0, here = seen && PtInRect(&r, c), front = GetForegroundWindow() == k->h; if (!seen && IsWindowVisible(g) && changed) changed(k->h);
        if (seen && (front || here)) ask(*k); SetTimer(g, 1, here && k->on ? 50 : front && k->on ? 150 : 600, 0); return 0; }       // it says nothing by itself when it is scrolled
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_ERASEBKGND: return 1; case WM_PAINT: { PAINTSTRUCT q; BeginPaint(g, &q); EndPaint(g, &q); paint(*k); return 0; } case WM_PRINTCLIENT: paint(*k, (HDC)w); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: k->down = k->inside = k->hot = partAt(*k, p); if (!k->down) return 0; SetForegroundWindow(k->h); k->grab = p.y - slide(*k).a; SetCapture(g); if (k->down != 3) SetTimer(g, 2, 300, 0); paint(*k); step(*k); return 0;
    case WM_MOUSEMOVE: { int n = partAt(*k, p); if (k->down == 3) { Slide s = slide(*k); if (s.room > 0) go(*k, (p.y - k->grab - s.btn) * 100.0 / s.room); } else if (k->down ? n != k->inside : n != k->hot) { (k->down ? k->inside : k->hot) = n; paint(*k); } if (!k->over) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, g }; k->over = TrackMouseEvent(&t) != 0; } return 0; }
    case WM_MOUSELEAVE: k->over = false; if (k->hot && !k->down) { k->hot = 0; paint(*k); } return 0; case WM_LBUTTONUP: if (k->down) ReleaseCapture(); return 0; case WM_CAPTURECHANGED: KillTimer(g, 2); if (k->down) { k->down = k->hot = 0; paint(*k); } return 0;
    case WM_MOUSEWHEEL: by(*k, -.25 * GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA); return 0; case WM_NCDESTROY: bars.erase(g); delete k; break;
    }
    return DefWindowProc(g, m, w, l);
}
static HWND make(HWND h, HWND owner) {
    static ATOM c; if (!c) { WNDCLASS k{}; k.lpfnWndProc = proc; k.hInstance = GetModuleHandle(0); k.lpszClassName = L"StormDockPageBar"; k.hCursor = LoadCursor(0, IDC_ARROW); k.style = CS_DBLCLKS; c = RegisterClass(&k); } HWND g = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"StormDockPageBar", L"", WS_POPUP, 0, 0, 1, 1, owner, 0, GetModuleHandle(0), 0); if (!g) return 0;
    auto* k = new Page{}; k->h = h; k->g = g; k->want = -1; bars[g] = k; DWORD v = 1; for (DWORD a : { 3, 33, 2 }) DwmSetWindowAttribute(g, a, &v, sizeof v); return g;
}
}
