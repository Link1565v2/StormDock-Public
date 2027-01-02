// The part that runs inside other programs. A helper asks for it one window at a time (see skinhost.cpp). It draws that window's frame,
// answers for its buttons, and puts the window back when it is told to or when StormDock ends, however it ends. Kept as small as it can be:
// no files, no settings, no libraries beyond Windows' own.
#include "skin.h"
#include <windowsx.h>
#include <commctrl.h>
#include <dwmapi.h>
#ifdef _WIN64
#pragma comment(linker, "/EXPORT:SkinHook")
#else
#pragma comment(linker, "/EXPORT:SkinHook=_SkinHook@12")
#endif

template<class T> static T max(T a, T b) { return a > b ? a : b; } template<class T> static T min(T a, T b) { return a < b ? a : b; } static int max(int a, LONG b) { return a > b ? a : (int)b; }
static HINSTANCE me; static UINT mOn, mOff; static SRWLOCK lock = SRWLOCK_INIT; static HWND all[256]; static HANDLE dock, waiting; static DWORD dockId; static bool pinned;
struct Look { DWORD dock; UINT32 gen; HANDLE map; const SkinData* d; LONG refs; }; static Look looks[8];
struct Win { HWND h; Look* look; bool explorer, controls, active, over; int hot, down; SIZE shaped; bool shapedMax; const SkinScale* fontFor; HFONT font; int deep; bool dead; Look* old[8]; };     // deep: how many calls are using it; a program's own code can let other messages in half way through one, so nothing is let go until they are all done

static Look* takeLook(DWORD pid, UINT32 gen) {
    AcquireSRWLockExclusive(&lock); Look *r = 0, *room = 0; for (auto& k : looks) if (k.d && k.dock == pid && k.gen == gen) r = &k; else if (!k.d) room = &k;
    if (!r && room) { WCHAR n[80]; skinDataName(n, pid, gen); HANDLE m = OpenFileMapping(FILE_MAP_READ, FALSE, n); auto* d = m ? (const SkinData*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : 0; MEMORY_BASIC_INFORMATION b; if (d && VirtualQuery(d, &b, sizeof b) && skinDataOk(d, b.RegionSize)) { *room = { pid, gen, m, d, 0 }; r = room; } else { if (d) UnmapViewOfFile(d); if (m) CloseHandle(m); } }
    if (r) r->refs++; ReleaseSRWLockExclusive(&lock); return r;
}
static void dropLook(Look* k) { if (!k) return; AcquireSRWLockExclusive(&lock); if (!--k->refs) { UnmapViewOfFile(k->d); CloseHandle(k->map); *k = {}; } ReleaseSRWLockExclusive(&lock); }

static void CALLBACK dockGone(void*, BOOLEAN) { HWND v[256]; AcquireSRWLockShared(&lock); memcpy(v, all, sizeof v); ReleaseSRWLockShared(&lock); for (HWND h : v) if (h) PostMessage(h, mOff, 0, 0); }
static bool watchDock(DWORD pid) {
    bool ok = true; AcquireSRWLockExclusive(&lock); if (pid != dockId || !dock || WaitForSingleObject(dock, 0) != WAIT_TIMEOUT) { if (waiting) UnregisterWait(waiting); if (dock) CloseHandle(dock); waiting = 0; dockId = pid; dock = OpenProcess(SYNCHRONIZE, FALSE, pid); ok = dock && RegisterWaitForSingleObject(&waiting, dock, dockGone, 0, INFINITE, WT_EXECUTEONLYONCE); if (!ok) { if (dock) CloseHandle(dock); dock = 0; dockId = 0; } } ReleaseSRWLockExclusive(&lock); return ok;
}
static bool listed(HWND h, bool in) { bool ok = false; AcquireSRWLockExclusive(&lock); for (auto& k : all) if (k == (in ? 0 : h)) { k = in ? h : 0; ok = true; break; } ReleaseSRWLockExclusive(&lock); return ok; }

#include "inside.h"
#include "controls.h"
// ---- the frame's size ----
static bool framed(HWND h) { return (GetWindowLong(h, GWL_STYLE) & WS_CAPTION) == WS_CAPTION && !IsIconic(h); }      // some programs take their title bar away to fill the screen
static bool ownSize(Win* v) { LONG s = GetWindowLong(v->h, GWL_STYLE), x = GetWindowLong(v->h, GWL_EXSTYLE); return v->explorer || (s & WS_THICKFRAME) && !(s & (WS_VSCROLL | WS_HSCROLL)) && !(x & (WS_EX_CLIENTEDGE | WS_EX_STATICEDGE)) && !GetMenu(v->h); }       // else Windows' own sizes, so menus, scroll bars and fixed dialogs fit as before
static bool bare(const Look* k) { return k->d->oneRow != 0; }        // the Windows 10 and 11 looks: Windows keeps its own frame, whose wide edges can't be seen, and the helper lays a thin one over it (wrap.h). Only what is inside is drawn here
static const SkinScale* scaleOf(Win* v) { return skinScale(v->look->d, (int)GetDpiForWindow(v->h)); }
static RECT usual(HWND h) { RECT r{}; AdjustWindowRectExForDpi(&r, GetWindowLong(h, GWL_STYLE) & ~(WS_VSCROLL | WS_HSCROLL), FALSE, GetWindowLong(h, GWL_EXSTYLE) & ~(WS_EX_CLIENTEDGE | WS_EX_STATICEDGE), GetDpiForWindow(h)); return { -r.left, -r.top, r.right, r.bottom }; }
static RECT onScreen(RECT r) { MONITORINFO m{ sizeof m }; RECT o = r; if (GetMonitorInfo(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST), &m)) IntersectRect(&o, &r, &m.rcMonitor); return o; }

static bool measure(Win* v, SkinFrame& f, RECT& wr) {
    HWND h = v->h; if (!GetWindowRect(h, &wr)) return false; f = {}; f.W = wr.right - wr.left; f.H = wr.bottom - wr.top; if (f.W < 1 || f.H < 1 || f.W > 32000 || f.H > 32000) return false; f.zoomed = IsZoomed(h) != 0; if (f.zoomed) { RECT s = onScreen(wr); f.ox = max(0, s.left - wr.left); f.oy = max(0, s.top - wr.top); }
    if (ownSize(v)) { RECT c; GetClientRect(h, &c); MapWindowPoints(h, 0, (POINT*)&c, 2); if (GetWindowLong(h, GWL_EXSTYLE) & WS_EX_LAYOUTRTL) return false; f.left = max(0, c.left - wr.left); f.top = max(0, c.top - wr.top); f.right = max(0, wr.right - c.right); f.bottom = max(0, wr.bottom - c.bottom); }
    else { RECT u = usual(h); f.left = u.left; f.top = u.top; f.right = u.right; f.bottom = u.bottom; }
    if (f.top <= f.oy + 4 || f.top > f.H || f.left + f.right > f.W) return false; LONG s = GetWindowLong(h, GWL_STYLE); f.active = v->active; f.at = { wr.left, wr.top }; LogicalToPhysicalPointForPerMonitorDPI(h, &f.at);
    HMENU m = GetSystemMenu(h, FALSE); UINT cs = m ? GetMenuState(m, SC_CLOSE, MF_BYCOMMAND) : 0; bool noClose = cs != (UINT)-1 && cs & (MF_GRAYED | MF_DISABLED) || GetClassLongPtr(h, GCL_STYLE) & CS_NOCLOSE; auto st = [&](int i, bool off) { return off ? SS_OFF : v->down == i + 1 && v->hot == i + 1 ? SS_DOWN : v->hot == i + 1 ? SS_HOT : v->active ? SS_NORMAL : SS_QUIET; };
    bool any = s & WS_SYSMENU, sizes = s & (WS_MINIMIZEBOX | WS_MAXIMIZEBOX); f.btn[0] = any && sizes ? st(0, !(s & WS_MINIMIZEBOX)) : -1; f.btn[1] = any && sizes ? st(1, !(s & WS_MAXIMIZEBOX)) : -1; f.btn[2] = any ? st(2, noClose) : -1; return true;
}

static HICON iconOf(HWND h) { DWORD_PTR ic = 0; SendMessageTimeout(h, WM_GETICON, ICON_SMALL2, 0, SMTO_ABORTIFHUNG, 200, &ic); if (!ic) SendMessageTimeout(h, WM_GETICON, ICON_SMALL, 0, SMTO_ABORTIFHUNG, 200, &ic); if (!ic) ic = GetClassLongPtr(h, GCLP_HICONSM); if (!ic) SendMessageTimeout(h, WM_GETICON, ICON_BIG, 0, SMTO_ABORTIFHUNG, 200, &ic); if (!ic) ic = GetClassLongPtr(h, GCLP_HICON); return (HICON)ic; }
static void paint(Win* v) {
    HWND h = v->h; if (v->dead || !framed(h) || !IsWindowVisible(h)) return; HICON icon = !(GetWindowLong(h, GWL_EXSTYLE) & WS_EX_DLGMODALFRAME) && GetWindowLong(h, GWL_STYLE) & WS_SYSMENU ? iconOf(h) : 0;       // first: asking runs the program's own code, which may change anything
    SkinFrame f; RECT wr; if (v->dead || !framed(h) || !IsWindowVisible(h) || !measure(v, f, wr)) return; const SkinData* d = v->look->d; const SkinScale* s = scaleOf(v); if (v->fontFor != s) { if (v->font) DeleteObject(v->font); v->font = skinFont(d, s); v->fontFor = s; }
    WCHAR t[260]; f.len = InternalGetWindowText(h, t, 260); f.text = t; f.icon = icon;
    HDC w = GetWindowDC(h); if (!w) return; HDC m = CreateCompatibleDC(w); RECT part[4] = { { 0, 0, f.W, f.top },{ 0, f.top, f.left, f.H - f.bottom },{ f.W - f.right, f.top, f.W, f.H - f.bottom },{ 0, f.H - f.bottom, f.W, f.H } };
    if (m) { for (auto& r : part) { int a = r.right - r.left, b = r.bottom - r.top; if (a < 1 || b < 1) continue; BITMAPINFO i{ { sizeof(BITMAPINFOHEADER), a, -b, 1, 32 } }; void* px = 0; HBITMAP q = CreateDIBSection(m, &i, 0, &px, 0, 0); if (!q) continue; HGDIOBJ o = SelectObject(m, q); SkinStrip c{ (UINT32*)px, r, m }; skinDraw(c, d, s, f, v->font); BitBlt(w, r.left, r.top, a, b, m, 0, 0, SRCCOPY); SelectObject(m, o); DeleteObject(q); } DeleteDC(m); } ReleaseDC(h, w);
}
static void shape(Win* v) {        // the corners, and nothing over the edge of the screen when maximised
    HWND h = v->h; RECT r; if (v->dead || IsIconic(h) || !GetWindowRect(h, &r)) return; int W = r.right - r.left, H = r.bottom - r.top; bool on = framed(h), z = IsZoomed(h) != 0; if (!on) W = H = -1; if (v->shaped.cx == W && v->shaped.cy == H && v->shapedMax == z) return; bool had = v->shaped.cx > 0; v->shaped = { W, H }; v->shapedMax = z; int q = scaleOf(v)->radius;
    if (!on) { if (had) SetWindowRgn(h, 0, TRUE); return; } if (z) { RECT s = onScreen(r); OffsetRect(&s, -r.left, -r.top); SetWindowRgn(h, CreateRectRgnIndirect(&s), TRUE); return; } int qf = scaleOf(v)->footRadius; if (!q && !qf) { SetWindowRgn(h, 0, TRUE); return; }
    HRGN a = CreateRectRgn(0, q < H ? q : H, W, H - qf > q ? H - qf : q < H ? q : H), b = CreateRectRgn(0, 0, 0, 0); if (!a || !b) { if (a) DeleteObject(a); if (b) DeleteObject(b); return; } for (int y = 0; y < q && y < H; y++) { int n = skinInset(q, y); SetRectRgn(b, n, y, W - n, y + 1); CombineRgn(a, a, b, RGN_OR); } for (int y = 0; y < qf && H - 1 - y >= q; y++) { int n = skinInset(qf, y); SetRectRgn(b, n, H - 1 - y, W - n, H - y); CombineRgn(a, a, b, RGN_OR); } DeleteObject(b); SetWindowRgn(h, a, TRUE);
}
static int over(Win* v, POINT p, SkinFrame& f) {       // which button, 1 to 3, or 0
    RECT wr; if (!measure(v, f, wr)) return -1; p.x -= wr.left; p.y -= wr.top; const SkinScale* s = scaleOf(v); for (int i = 0; i < 3; i++) if (f.btn[i] >= 0) { RECT b = skinButton(s, f, i); if (f.zoomed) { b.top = f.oy; if (i == 2 && !skinBoxLeft(s, f)) b.right = f.W; } if (PtInRect(&b, p)) return i + 1; } return 0;
}
static LRESULT where(Win* v, LPARAM l, bool& ours) {
    ours = false; if (!framed(v->h)) return 0; SkinFrame f; POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; int b = over(v, p, f); if (b < 0) return 0; RECT wr; GetWindowRect(v->h, &wr); int x = p.x - wr.left, y = p.y - wr.top; if (x < 0 || y < 0 || x >= f.W || y >= f.H || x >= f.left && x < f.W - f.right && y >= f.top && y < f.H - f.bottom) return 0;        // inside: the program's own business
    ours = true; if (b) return b == 1 ? HTMINBUTTON : b == 2 ? HTMAXBUTTON : HTCLOSE; const SkinScale* s = scaleOf(v);
    if (GetWindowLong(v->h, GWL_STYLE) & WS_THICKFRAME && !f.zoomed) { int e = max(4, f.left), c = 3 * e, t = 5 * s->dpi / 96; bool L = x < e, R = x >= f.W - e, T = y < t, B = y >= f.H - max(4, f.bottom); if (L || R || T || B) { L = x < c; R = x >= f.W - c; if (T) return L ? HTTOPLEFT : R ? HTTOPRIGHT : HTTOP; if (B) return L ? HTBOTTOMLEFT : R ? HTBOTTOMRIGHT : HTBOTTOM; bool up = y < c, low = y >= f.H - c; if (x < e) return up ? HTTOPLEFT : low ? HTBOTTOMLEFT : HTLEFT; return up ? HTTOPRIGHT : low ? HTBOTTOMRIGHT : HTRIGHT; } }
    if (y < f.top) return x < f.ox + s->pad + 20 * s->dpi / 96 && f.btn[2] >= 0 && !(GetWindowLong(v->h, GWL_EXSTYLE) & WS_EX_DLGMODALFRAME) ? HTSYSMENU : HTCAPTION; return HTBORDER;
}
static int buttonOf(WPARAM w) { return w == HTMINBUTTON ? 1 : w == HTMAXBUTTON ? 2 : w == HTCLOSE ? 3 : 0; }
static void again(HWND h) { SetWindowPos(h, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED); RedrawWindow(h, 0, 0, RDW_INVALIDATE | RDW_FRAME | RDW_ALLCHILDREN); }

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR ref);
static void leave(Win* v, bool dying) {
    HWND h = v->h; if (v->dead) return; v->dead = true; if (v->controls) { v->controls = false; if (!dying) menuBack(h, false); controlsOut(h, dying); } RemoveWindowSubclass(h, proc, 0x5D0C); RemoveProp(h, SKIN_PROP); listed(h, false); if (!dying) { SetWindowRgn(h, 0, FALSE); DWORD p = DWMNCRP_USEWINDOWSTYLE; DwmSetWindowAttribute(h, DWMWA_NCRENDERING_POLICY, &p, sizeof p); again(h); }
}
static void done(Win* v) { if (--v->deep) return; for (auto& k : v->old) if (k) { dropLook(k); k = 0; } if (!v->dead) return; if (v->font) DeleteObject(v->font); dropLook(v->look); HeapFree(GetProcessHeap(), 0, v); }
static void join(HWND h, DWORD pid, LPARAM l) {        // l: which look, and whether this is one of Explorer's windows
    UINT32 word = (UINT32)l >> 1, gen = word >> 1; if (!pinned) { HMODULE q; pinned = GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)proc, &q) != 0; if (!pinned) return; }       // before anything else: it stays until the program ends, so nothing can call code that has gone
    if (!watchDock(pid)) return; Look* k = takeLook(pid, gen); if (!k) return; Win* v = (Win*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Win)); if (!v || !listed(h, true)) { if (v) HeapFree(GetProcessHeap(), 0, v); dropLook(k); return; }
    v->h = h; v->look = k; v->explorer = l & 1; v->active = GetActiveWindow() == h && GetForegroundWindow() == h; if (!SetWindowSubclass(h, proc, 0x5D0C, (DWORD_PTR)v)) { listed(h, false); dropLook(k); HeapFree(GetProcessHeap(), 0, v); return; }
    SetProp(h, SKIN_PROP, (HANDLE)(UINT_PTR)word); if (!bare(k)) { DWORD p = DWMNCRP_DISABLED; DwmSetWindowAttribute(h, DWMWA_NCRENDERING_POLICY, &p, sizeof p); } if (word & 1) v->controls = controlsIn(h, pid, gen); bool with = v->controls; again(h); if (with && IsWindow(h)) redrawIn(h);        // v may be gone by now
}

static LRESULT handle(Win* v, HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == mOff) { leave(v, false); return 1; }
    if (m == mOn) { UINT32 word = (UINT32)l >> 1, gen = word >> 1; if ((UINT_PTR)GetProp(h, SKIN_PROP) == word && v->look->dock == (DWORD)w || !watchDock((DWORD)w)) return 1; if (Look* k = takeLook((DWORD)w, gen)) { Look* was = v->look; for (auto& o : v->old) if (!o) { o = was; break; } v->look = k; v->fontFor = 0; v->shaped = {}; if (bare(k) != bare(was)) { DWORD p = bare(k) ? DWMNCRP_USEWINDOWSTYLE : DWMNCRP_DISABLED; DwmSetWindowAttribute(h, DWMWA_NCRENDERING_POLICY, &p, sizeof p); v->hot = v->down = 0; if (bare(k)) { SetWindowRgn(h, 0, FALSE); if (v->controls) menuBack(h, false); } } SetProp(h, SKIN_PROP, (HANDLE)(UINT_PTR)word); bool had = v->controls; if (word & 1) { bool more = controlsIn(h, (DWORD)w, gen); if (had && more) in->users--; v->controls = had || more; } else if (had) { v->controls = false; menuBack(h, false); controlsOut(h, true); } again(h); if (had || v->controls) redrawIn(h); } return 1; }
    if (v->controls && (m == 0x91 || m == 0x92) && menuRow(h, m, l)) return 0;
    if (bare(v->look)) { if (m == WM_NCDESTROY) leave(v, true); if (m == WM_DPICHANGED && v->controls && in) in->dpi = LOWORD(w); LRESULT r = DefSubclassProc(h, m, w, l); if ((m == WM_NCPAINT || m == WM_NCACTIVATE) && !v->dead && v->controls && !IsIconic(h)) menuLine(h); return r; }
    switch (m) {
    case WM_NCCALCSIZE: {
        RECT *r = (RECT*)l, a = *r; LRESULT q = DefSubclassProc(h, m, w, l); if (v->dead || !framed(h) || !ownSize(v)) return q; const SkinScale* s = scaleOf(v); if (IsZoomed(h)) { MONITORINFO i{ sizeof i }; RECT c = a; if (GetMonitorInfo(MonitorFromRect(&a, MONITOR_DEFAULTTONEAREST), &i)) IntersectRect(&c, &a, &i.rcMonitor); *r = { c.left, c.top + s->cap, c.right, c.bottom }; } else *r = { a.left + s->side, a.top + s->cap, a.right - s->side, a.bottom - s->foot };
        if (r->bottom < r->top) r->bottom = r->top; if (r->right < r->left) r->right = r->left; return 0;
    }
    case WM_NCPAINT: {
        if (!framed(h)) break; if (!ownSize(v)) { RECT r; GetWindowRect(h, &r); RECT u = usual(h); r.left += u.left; r.top += u.top; r.right -= u.right; r.bottom -= u.bottom; HRGN in = CreateRectRgnIndirect(&r); if (w > 1) CombineRgn(in, in, (HRGN)w, RGN_AND); if (v->controls) menuBack(h, true); DefSubclassProc(h, m, (WPARAM)in, l); DeleteObject(in); if (v->controls) menuLine(h); }        // Windows still draws the menu and scroll bars
        paint(v); return 0;
    }
    case 0xAE: case 0xAF: if (!framed(h)) break; paint(v); return 0;             // Windows drawing a title bar by another way
    case WM_NCACTIVATE: { v->active = w != 0; if (!framed(h)) break; LRESULT r = DefSubclassProc(h, m, w, -1); if (v->controls && !ownSize(v) && GetMenu(h)) SendMessage(h, WM_NCPAINT, 1, 0); else { if (v->controls) menuLine(h); paint(v); } return r; }       // the menu's words are grey while the window isn't in use, and Windows was just told not to draw them again
    case WM_NCHITTEST: { bool ours; LRESULT r = where(v, l, ours); if (ours) return r; break; }
    case WM_NCMOUSEMOVE: { if (!framed(h)) break; int q = buttonOf(w); if (v->down && !(GetKeyState(VK_LBUTTON) & 0x8000)) v->down = 0; if (q != v->hot) { v->hot = q; paint(v); } if (!v->over) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE | TME_NONCLIENT, h }; v->over = TrackMouseEvent(&t) != 0; } if (q) return 0; break; }
    case WM_NCMOUSELEAVE: v->over = false; if (v->hot || v->down) { v->hot = v->down = 0; paint(v); } break;
    case WM_NCLBUTTONDOWN: case WM_NCLBUTTONDBLCLK: if (int q = framed(h) ? buttonOf(w) : 0) { SkinFrame f; RECT r; if (GetForegroundWindow() != h) SetForegroundWindow(h); if (!v->dead && measure(v, f, r) && f.btn[q - 1] != SS_OFF) { v->down = v->hot = q; paint(v); } return 0; } break;
    case WM_NCLBUTTONUP: if (int q = framed(h) ? buttonOf(w) : 0) { bool go = v->down == q; v->down = 0; paint(v); if (go) PostMessage(h, WM_SYSCOMMAND, q == 1 ? SC_MINIMIZE : q == 3 ? SC_CLOSE : IsZoomed(h) ? SC_RESTORE : SC_MAXIMIZE, l); return 0; } break;
    case WM_SETTEXT: case WM_SETICON: case WM_THEMECHANGED: case WM_SYSCOLORCHANGE: { LRESULT r = DefSubclassProc(h, m, w, l); paint(v); return r; }
    case WM_WINDOWPOSCHANGED: { auto* p = (WINDOWPOS*)l; UINT fl = p->flags; LRESULT r = DefSubclassProc(h, m, w, l); if (v->dead) return r; shape(v); if (!(fl & SWP_NOSIZE) || fl & SWP_FRAMECHANGED || v->look->d->wallAt && !(fl & SWP_NOMOVE)) paint(v); return r; }
    case WM_STYLECHANGED: case WM_DPICHANGED: { if (m == WM_DPICHANGED && v->controls && in) in->dpi = LOWORD(w); LRESULT r = DefSubclassProc(h, m, w, l); if (!v->dead) { v->shaped.cy = -2; shape(v); } return r; }
    case WM_NCDESTROY: { leave(v, true); return DefSubclassProc(h, m, w, l); }
    }
    return DefSubclassProc(h, m, w, l);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR ref) { Win* v = (Win*)ref; v->deep++; LRESULT r = handle(v, h, m, w, l); done(v); return r; }

extern "C" LRESULT CALLBACK SkinHook(int c, WPARAM w, LPARAM l) { if (c == HC_ACTION) { auto* m = (CWPSTRUCT*)l; if (m->message == mIn && mIn && !in && !GetProp(m->hwnd, SKIN_PROP) && GetWindowThreadProcessId(m->hwnd, 0) == GetCurrentThreadId()) enterIn(m->hwnd, (DWORD)m->wParam, (UINT32)m->lParam); if (m->message == mOn && mOn && !GetProp(m->hwnd, SKIN_PROP) && GetWindowThreadProcessId(m->hwnd, 0) == GetCurrentThreadId()) join(m->hwnd, (DWORD)m->wParam, m->lParam); } return CallNextHookEx(0, c, w, l); }
BOOL WINAPI DllMain(HINSTANCE h, DWORD r, void*) { if (r == DLL_PROCESS_ATTACH) { me = h; DisableThreadLibraryCalls(h); mOn = RegisterWindowMessage(SKIN_ON); mOff = RegisterWindowMessage(SKIN_OFF); mIn = RegisterWindowMessage(SKIN_IN); } return TRUE; }
