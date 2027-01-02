// Glass across the whole of a program's window, not only its frame. Windows has no way to ask a program for a see-through background, so the window as a whole
// is made a little see-through, words and all, and a pane of blurred, tinted glass of ours is kept right behind it, which keeps the words readable whatever is further back.
// Nothing is loaded into the program for this. Part of the 64-bit helper (skinhost.cpp); wrap.h is before it.
#pragma once
#define SEE_PROP L"StormDockClear"                                               // on a window made see-through: 1
namespace see {
struct Pane { HWND b = 0; BYTE a = 255, now = 0; UINT32 tint = 0; bool shown = false; HWINEVENTHOOK ev[3]{}; };
static std::map<HWND, Pane> all;
static void colour(HWND b, UINT32 tint) {        // tint: how much of it, then the colour
    RECT r; GetClientRect(b, &r); HDC d = GetDC(b); const UINT32 a = tint >> 24; UINT32 v = a << 24; for (int s = 0; s < 24; s += 8) v |= (tint >> s & 255) * a / 255 << s;
    BITMAPINFO i{ { sizeof(BITMAPINFOHEADER), 1, -1, 1, 32 } }; if (d) { StretchDIBits(d, 0, 0, r.right, r.bottom, 0, 0, 1, 1, &v, &i, DIB_RGB_COLORS, SRCCOPY); ReleaseDC(b, d); }
}
static LRESULT CALLBACK proc(HWND b, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_NCHITTEST) return HTTRANSPARENT; if (m == WM_ERASEBKGND) return 1; if (m == WM_PAINT) { ValidateRect(b, 0); colour(b, (UINT32)GetWindowLongPtr(b, GWLP_USERDATA)); return 0; } return DefWindowProc(b, m, w, l);
}
static HWND make() {
    static ATOM c; if (!c) { WNDCLASS k{}; k.lpfnWndProc = proc; k.hInstance = GetModuleHandle(0); k.lpszClassName = L"StormDockClear"; c = RegisterClass(&k); }
    HWND b = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"StormDockClear", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, GetModuleHandle(0), 0); if (!b) return 0; struct A { int s, f; DWORD c; int a; } a{ 3, 0, 0, 0 }; struct D { int a; void* p; SIZE_T n; } d{ 19, &a, sizeof a };
    static auto f = (BOOL(WINAPI*)(HWND, D*))GetProcAddress(GetModuleHandle(L"user32"), "SetWindowCompositionAttribute"); if (f) f(b, &d); wrap::attr(b, 3, 1); return b;
}
static void clear(HWND h, Pane& p, BYTE a) { if (p.now != a && SetLayeredWindowAttributes(h, 0, a, LWA_ALPHA)) p.now = a; }
static void fit(HWND h) {        // puts the pane where the window is now, and right behind it
    auto k = all.find(h); if (k == all.end()) return; Pane& p = k->second; const LONG st = GetWindowLong(h, GWL_STYLE); int dpi; const MONITORINFO m = wrap::screenOf(h, dpi); RECT e = wrap::seenRect(h); const bool z = IsZoomed(h) != 0, there = IsWindowVisible(h) && !IsIconic(h) && !wrap::cloaked(h);
    const bool full = (st & WS_CAPTION) != WS_CAPTION || !z && e.left <= m.rcMonitor.left && e.top <= m.rcMonitor.top && e.right >= m.rcMonitor.right && e.bottom >= m.rcMonitor.bottom;        // a film or a game that fills the screen is as it was
    if (there) clear(h, p, full ? 255 : p.a); if (!there || full) { if (p.shown) ShowWindow(p.b, SW_HIDE), p.shown = false; return; }
    if (z) e = wrap::inside(h, z, m, dpi); else InflateRect(&e, -3 * dpi / 96, -3 * dpi / 96); if (e.right - e.left < 8 || e.bottom - e.top < 8) return; RECT was; GetWindowRect(p.b, &was); const bool under = GetWindow(h, GW_HWNDNEXT) == p.b; if (p.shown && under && EqualRect(&was, &e)) return;
    const bool size = was.right - was.left != e.right - e.left || was.bottom - was.top != e.bottom - e.top; SetWindowPos(p.b, h, e.left, e.top, e.right - e.left, e.bottom - e.top, SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING | (under ? SWP_NOZORDER : 0) | (p.shown ? 0 : SWP_SHOWWINDOW)); if (size || !p.shown) colour(p.b, p.tint); p.shown = true;
}
static void solid(HWND h) {        // as it was before
    if (!RemoveProp(h, SEE_PROP)) return; SetLayeredWindowAttributes(h, 0, 255, LWA_ALPHA); SetWindowLongPtr(h, GWL_EXSTYLE, GetWindowLongPtr(h, GWL_EXSTYLE) & ~WS_EX_LAYERED); RedrawWindow(h, 0, 0, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN);
}
static void off(HWND h) { auto k = all.find(h); if (k != all.end()) { for (auto e : k->second.ev) if (e) UnhookWinEvent(e); if (k->second.b) DestroyWindow(k->second.b); all.erase(k); } if (IsWindow(h)) solid(h); }
static void CALLBACK moved(HWINEVENTHOOK, DWORD ev, HWND h, LONG o, LONG c, DWORD, DWORD) { if (o != OBJID_WINDOW || c != CHILDID_SELF || !all.count(h)) return; if (ev == EVENT_OBJECT_DESTROY) off(h); else fit(h); }
static void on(HWND h, BYTE a, UINT32 tint) {
    auto k = all.find(h); if (k == all.end()) {
        if (!GetProp(h, SEE_PROP)) { const LONG_PTR x = GetWindowLongPtr(h, GWL_EXSTYLE); if (x & WS_EX_LAYERED) return; SetProp(h, SEE_PROP, (HANDLE)1); SetWindowLongPtr(h, GWL_EXSTYLE, x | WS_EX_LAYERED); if (!(GetWindowLongPtr(h, GWL_EXSTYLE) & WS_EX_LAYERED) || !SetLayeredWindowAttributes(h, 0, 255, LWA_ALPHA)) { solid(h); return; } }       // one that is see-through already in its own way stays so
        Pane p; p.b = make(); if (!p.b) { solid(h); return; } DWORD q, t = GetWindowThreadProcessId(h, &q); static const DWORD span[3][2] = { { EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE },{ EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE },{ 0x8017, 0x8018 } }; for (int i = 0; i < 3; i++) p.ev[i] = SetWinEventHook(span[i][0], span[i][1], 0, moved, q, t, WINEVENT_OUTOFCONTEXT); k = all.insert({ h, p }).first;
    }
    Pane& p = k->second; p.a = a; if (p.tint != tint) { p.tint = tint; SetWindowLongPtr(p.b, GWLP_USERDATA, tint); if (p.shown) colour(p.b, tint); } fit(h);
}
static void order() { for (auto& k : all) if (k.second.shown && GetWindow(k.first, GW_HWNDNEXT) != k.second.b) fit(k.first); }
static void allOff() { while (!all.empty()) off(all.begin()->first); std::vector<HWND> v; EnumWindows([](HWND h, LPARAM l) -> BOOL { if (GetProp(h, SEE_PROP)) ((std::vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&v); for (HWND h : v) solid(h); }
}
