// A frame of its own for a program that draws its own title bar: the program's top row stays, with the skin's edge round it and the skin's buttons in its corner. Nothing is loaded into the program: the frame is a separate window with a
// hole in it, held just above the program's window and moved with it. Dragging or resizing the frame moves both. Part of the 64-bit helper (skinhost.cpp).
#pragma once
#include "skinrules.h"
#include <windowsx.h>
#include <memory>
#include <vector>
#include <set>
#include <shellapi.h>
#include <shlobj.h>
#include <propsys.h>
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

#include "rows.h"
#include "classic.h"
#include "pagebar.h"

namespace wrap {
static int max(int a, int b) { return a > b ? a : b; }
enum { T_SETTLE = 1, T_ORDER = 2, T_ROWS = 3 };
struct Peek { std::vector<HTHUMBNAIL> t; HWND of = 0; int r = 0; };
struct Frame {
    const SkinData* look = 0; HWND h = 0, f = 0, g = 0, b = 0; bool head = false; WCHAR title[260]{}; HWINEVENTHOOK ev[4]{}; SkinFrame s{}; RECT at{}, ext{}, patch[2]{}, set{}, was{}; const SkinScale* scale = 0; int own = -1, keep = 0, tries = 0, hot = 0, down = 0, room = 0; bool active = false, moving = false, over = false, shown = false, zoomed = false, pressed = false, dragging = false; POINT from{}, grab{}, at0{}; RECT start{}; int edge = 0; SIZE freed{}, held{};        // freed: its size before it was snapped to held
   
    int deep = 0; HICON icon = 0; bool myIcon = false; WCHAR text[260]{}; int len = 0; const SkinScale* fontFor = 0; HFONT font = 0; HTHUMBNAIL thumb[2]{}; RECT notch{}; int lip = 0, up = 0, again = 0; bool fit = false; int pl = 0, pt = 0, pb = 0, src = 0; bool edgeOnly = false, stays = false, recall = false; HWND c = 0; bool cutOn = false; int cut = 0; SIZE cutAs{}; int cutHad = 0; Peek peek[4][2];       // c: covers the corners, see below. cut: how round they are, 0 for square. deep: how far the glass of the title bar runs on down through Explorer's rows. edgeOnly: a dark program under a flat look keeps its own buttons, as it would in Windows, and only gets the thin edge
    SIZE scanned{}; HWND t = 0; RowInfo info{}, drawn{}; RECT rowAt{}; bool rowOn = false, lit = false, dark = false; int tallRow = -1; const SkinData* rowLook = 0; int late = 0;      // pl to src: the program's own buttons, measured from its right and top edges, and the plain column beside them
};
static std::map<HWND, std::unique_ptr<Frame>> all; struct Worn { HANDLE map; const SkinData* d; }; static std::map<UINT32, Worn> worn; static const SkinData* look; static bool colours = true, old = true; static UINT32 lookGen; static DWORD lookDock; static bool sizing;       // worn: every look in use here, by its number. look: the one most programs and the taskbar have

static std::set<std::wstring> stayers;       // programs that draw from the top of the screen when maximised wherever their window is moved to, as some remote desktop programs do: making room there only cuts their top off
static std::wstring exeOf(HWND h) { DWORD p = 0; GetWindowThreadProcessId(h, &p); return skinProc(p).exe; }
static void attr(HWND h, DWORD a, DWORD v) { DwmSetWindowAttribute(h, a, &v, sizeof v); }
static bool cloaked(HWND h) { int c = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof c); return c != 0; }
static bool isDark(HWND h) { BOOL v = 0; return SUCCEEDED(DwmGetWindowAttribute(h, 20, &v, sizeof v)) && v; }        // the program asked Windows for a dark title bar, so it is dark itself
static RECT seenRect(HWND h) { RECT r{}; if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r)) || r.right <= r.left) GetWindowRect(h, &r); return r; }
static MONITORINFO screenOf(HWND h, int& dpi) { HMONITOR m = MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST); MONITORINFO i{ sizeof i }; GetMonitorInfo(m, &i); static auto get = (HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*))GetProcAddress(LoadLibraryEx(L"shcore.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), "GetDpiForMonitor"); UINT x = 96, y = 96; if (get) get(m, 0, &x, &y); dpi = (int)x; return i; }
static bool snapped(HWND h) { static auto f = (BOOL(WINAPI*)(HWND))GetProcAddress(GetModuleHandle(L"user32.dll"), "IsWindowArranged"); return f && f(h); }

// How tall Windows' own title bar is, when the program has a plain one under there: then the skin's goes right over it. 0: the program draws its own
static int plainBar(HWND h) {
    WCHAR c[64] = L""; GetClassName(h, c, 64); RECT e = seenRect(h), r; int least = 20 * (int)GetDpiForWindow(h) / 96; HWND in = !wcscmp(c, L"ApplicationFrameWindow") ? FindWindowEx(h, 0, L"Windows.UI.Core.CoreWindow", 0) : h; if (!in) return 0; if (in == h) { GetClientRect(h, &r); MapWindowPoints(h, 0, (POINT*)&r, 2); MENUBARINFO i{ sizeof i }; if (!(GetWindowLong(h, GWL_STYLE) & WS_CHILD) && GetMenu(h) && GetMenuBarInfo(h, OBJID_MENU, 0, &i) && i.rcBar.bottom > i.rcBar.top && i.rcBar.top > e.top && i.rcBar.top < r.top) r.top = i.rcBar.top; } else GetWindowRect(in, &r); int n = r.top - e.top; return n >= least && n < least * 4 ? n : 0;
}
static bool eleven() { static const bool yes = [] { auto f = (LONG(WINAPI*)(OSVERSIONINFOW*))GetProcAddress(GetModuleHandle(L"ntdll.dll"), "RtlGetVersion"); OSVERSIONINFOW v{ sizeof v }; return f && !f(&v) && v.dwBuildNumber >= 22000; }(); return yes; }
static LRESULT hitOne(HWND h, int x, int y) { DWORD_PTR r = 0; return SendMessageTimeout(h, WM_NCHITTEST, 0, MAKELPARAM(x, y), SMTO_ABORTIFHUNG | SMTO_BLOCK, 60, &r) ? (LRESULT)r : HTNOWHERE; }
static LRESULT hit(HWND h, int x, int y) {         // some answer through a child window laid over the top, as Terminal does
    LRESULT r = hitOne(h, x, y); if (r != HTCLIENT && r != HTNOWHERE && r != HTCAPTION) return r; int n = 0; for (HWND c = GetWindow(h, GW_CHILD); c && n < 12; c = GetWindow(c, GW_HWNDNEXT), n++) { RECT q; if (!IsWindowVisible(c) || !GetWindowRect(c, &q) || !PtInRect(&q, { x, y })) continue; LRESULT k = hitOne(c, x, y); if (r != HTCAPTION && k == HTCAPTION || k == HTMINBUTTON || k == HTMAXBUTTON || k == HTCLOSE) return k; } return r;
}
static RECT inside(HWND h, bool z, const MONITORINFO& m, int dpi) {       // the part of the window that shows: a maximised one hangs over every edge
    RECT e = seenRect(h); if (z) { RECT q; GetWindowRect(h, &q); int o = GetSystemMetricsForDpi(SM_CXSIZEFRAME, dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, dpi); InflateRect(&q, -o, -o); IntersectRect(&e, &e, &q); IntersectRect(&e, &e, &m.rcMonitor); } return e;
}
static bool isButton(LRESULT r) { return r == HTMINBUTTON || r == HTMAXBUTTON || r == HTCLOSE; }
static void findButtons(Frame& w) {        // so the program's own can be covered: two sets side by side look wrong
    if (w.own) { w.pl = 0; return; } int dpi; MONITORINFO mi = screenOf(w.h, dpi); RECT e = inside(w.h, IsZoomed(w.h) != 0, mi, dpi); auto z = [&](int v) { return v * dpi / 96; }; int y = e.top + z(14), x = e.right - z(20), end = e.right - z(240), left = 0; if (end < e.left + z(40)) end = e.left + z(40); if (hit(w.h, x, y) != HTCLOSE) return;
    for (; x > end; x -= z(8)) if (isButton(hit(w.h, x, y))) left = x; else break; if (!left || x <= end) return; int a = x, b = left; while (b - a > 1) { int m = (a + b) / 2; (isButton(hit(w.h, m, y)) ? b : a) = m; } int low = y, no = e.top + z(70); while (no - low > 1) { int m = (low + no) / 2; (isButton(hit(w.h, e.right - z(20), m)) ? low : no) = m; } if (no >= e.top + z(68)) return;
    for (int k = 1; k < z(60); k += z(4)) if (hit(w.h, b - k - 2, y) == HTCAPTION) { w.pl = e.right - b; w.pt = 0; w.pb = no - e.top; w.src = e.right - (b - k - 2); return; }
}
// Windows' Settings has a taller top row than its buttons say, with a search box in it. How tall, or 0 for any other program
static int ownRow(Frame& w, int dpi) {
    if (w.tallRow < 0) { WCHAR c[48] = L""; GetClassName(w.h, c, 48); if (wcscmp(c, L"ApplicationFrameWindow")) w.tallRow = 0; else if (HWND in = FindWindowEx(w.h, 0, L"Windows.UI.Core.CoreWindow", 0)) { DWORD d = 0; GetWindowThreadProcessId(in, &d); w.tallRow = skinProc(d).exe == L"systemsettings.exe" ? 48 : 0; } } return w.tallRow > 0 ? w.tallRow * dpi / 96 : 0;
}
static COLORREF cref(UINT32 v) { return RGB(v >> 16 & 255, v >> 8 & 255, v & 255); }
static HICON iconOf(HWND h, bool& mine, HICON had, bool big = false) {        // mine: made here, so it's for us to destroy. An app from the Store only has one in the Start menu's list
    DWORD_PTR ic = 0; for (WPARAM k : { big ? ICON_BIG : ICON_SMALL2, big ? ICON_SMALL2 : ICON_SMALL, big ? ICON_SMALL : ICON_BIG }) if (!ic && !(big && k != ICON_BIG && (ic = GetClassLongPtr(h, GCLP_HICON)) != 0)) SendMessageTimeout(h, WM_GETICON, k, 0, SMTO_ABORTIFHUNG, 60, &ic); if (!ic) ic = GetClassLongPtr(h, GCLP_HICONSM); if (!ic) ic = GetClassLongPtr(h, GCLP_HICON); if (ic) { if (mine && had) DestroyIcon(had); mine = false; return (HICON)ic; } if (had) return had;
    static bool com = SUCCEEDED(CoInitializeEx(0, COINIT_APARTMENTTHREADED)); (void)com; SHFILEINFO i{}; IPropertyStore* p = 0; if (SUCCEEDED(SHGetPropertyStoreForWindow(h, IID_PPV_ARGS(&p)))) { static const PROPERTYKEY id = { { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 5 }; PROPVARIANT v; PropVariantInit(&v); if (SUCCEEDED(p->GetValue(id, &v)) && v.vt == VT_LPWSTR) { PIDLIST_ABSOLUTE q = 0; if (SUCCEEDED(SHParseDisplayName((std::wstring(L"shell:AppsFolder\\") + v.pwszVal).c_str(), 0, &q, 0, 0))) { SHGetFileInfo((LPCWSTR)q, 0, &i, sizeof i, SHGFI_PIDL | SHGFI_ICON | (big ? SHGFI_LARGEICON : SHGFI_SMALLICON)); CoTaskMemFree(q); } } PropVariantClear(&v); p->Release(); }
    if (!i.hIcon) { DWORD d; GetWindowThreadProcessId(h, &d); SkinProc q = skinProc(d); if (q.exe != L"applicationframehost.exe") SHGetFileInfo(q.path.c_str(), 0, &i, sizeof i, SHGFI_ICON | (big ? SHGFI_LARGEICON : SHGFI_SMALLICON)); } mine = i.hIcon != 0; return i.hIcon;
}
static void takeIcon(Frame& w) { w.icon = iconOf(w.h, w.myIcon, w.icon); }

static void cornerLine(Frame& w, HDC d, UINT32 line) {       // the thin edge, on round the corners
    HBRUSH b = CreateSolidBrush(cref(line)); int r = w.cut, u = max(1, w.s.left), W = w.s.W, H = w.s.H; for (int y = 0; y < r; y++) { int a = skinInset(r, y), z = skinLineEnd(r, u, y); for (int v : { y, H - 1 - y }) { RECT p{ a, v, z, v + 1 }, q{ W - z, v, W - a, v + 1 }; FillRect(d, &p, b); FillRect(d, &q, b); } } DeleteObject(b);
}
static void paint(Frame& w) {
    if (!w.look || !w.scale || !w.shown) return; SkinFrame f = w.s; f.active = w.active; f.at = { w.at.left, w.at.top }; const bool named = w.head && w.title[0]; auto* top = w.g ? classic::headOf(w.g) : 0; f.icon = w.fit && !w.head ? 0 : top && top->n.icon ? top->n.icon : w.icon; f.text = named ? w.title : w.text; f.len = w.fit && !w.head ? 0 : named ? (int)wcslen(w.title) : w.len; LONG s = GetWindowLong(w.h, GWL_STYLE); auto st = [&](int i, bool off) { return off ? SS_OFF : w.down == i + 1 && w.hot == i + 1 ? SS_DOWN : w.hot == i + 1 && !w.down ? SS_HOT : w.active ? SS_NORMAL : SS_QUIET; };
    bool sizes = s & (WS_MINIMIZEBOX | WS_MAXIMIZEBOX); f.btn[0] = sizes ? st(0, !(s & WS_MINIMIZEBOX)) : -1; f.btn[1] = sizes ? st(1, !(s & WS_MAXIMIZEBOX)) : -1; f.btn[2] = st(2, false); if (w.edgeOnly) f.btn[0] = f.btn[1] = f.btn[2] = -1; memcpy(w.s.btn, f.btn, sizeof f.btn); if (w.fontFor != w.scale) { if (w.font) DeleteObject(w.font); w.font = skinFont(w.look, w.scale); w.fontFor = w.scale; }
    HDC d = GetDC(w.f), m = d ? CreateCompatibleDC(d) : 0; RECT part[5] = { { 0, 0, f.W, w.lip },{ 0, w.lip, f.left, f.H - f.bottom },{ f.W - f.right, f.top, f.W, f.H - f.bottom },{ 0, f.H - f.bottom, f.W, f.H }, w.notch }; if (w.head && w.look->wallAt) f.len = 0, f.icon = 0; if (w.head && w.look->classic == classic::C_11 && (w.look->text[0] >> 8 & 255) > 128 == (w.look->night != 0)) f.tab = 240 * w.scale->dpi / 96, f.tabFace = w.look->night ? 0x2B2B2B : 0xF9F9F9; f.top += w.deep;       // Vista and 7 don't name a folder up there
    UINT32 line = 0; if (m) { for (auto& r : part) { int a = r.right - r.left, b = r.bottom - r.top; if (a < 1 || b < 1) continue; BITMAPINFO i{ { sizeof(BITMAPINFOHEADER), a, -b, 1, 32 } }; void* px = 0; HBITMAP q = CreateDIBSection(m, &i, 0, &px, 0, 0); if (!q) continue; HGDIOBJ o = SelectObject(m, q); SkinStrip c{ (UINT32*)px, r, m }; skinDraw(c, w.look, w.scale, f, w.font); if (w.cut && &r == part + 1) { GdiFlush(); line = c.px[(size_t)(b / 2) * a]; } BitBlt(d, r.left, r.top, a, b, m, 0, 0, SRCCOPY); SelectObject(m, o); DeleteObject(q); } DeleteDC(m); } if (d && m && w.cut) cornerLine(w, d, line); if (d) ReleaseDC(w.f, d);
}
static void shape(Frame& w) {
    int W = w.s.W, H = w.s.H, q = w.zoomed ? 0 : w.scale->radius, qf = w.zoomed || w.s.bottom < 1 ? 0 : w.scale->footRadius; while (q > 1 && skinInset(q, w.lip) > w.s.left) q--; HRGN a = CreateRectRgn(0, q, W, H - qf), b = CreateRectRgn(0, 0, 0, 0); auto row = [&](int n, int y) { SetRectRgn(b, n, y, W - n, y + 1); CombineRgn(a, a, b, RGN_OR); }; for (int y = 0; y < q; y++) row(skinInset(q, y), y); for (int y = 0; y < qf; y++) row(skinInset(qf, y), H - 1 - y);
    SetRectRgn(b, w.s.left, w.lip, W - w.s.right, H - w.s.bottom); CombineRgn(a, a, b, RGN_DIFF); for (auto& p : w.patch) if (p.right > p.left) { SetRectRgn(b, p.left, p.top, p.right, p.bottom); CombineRgn(a, a, b, RGN_OR); }
    if (w.fit) { RECT n = w.notch; SetRectRgn(b, n.left, n.top, n.right, n.bottom); CombineRgn(a, a, b, RGN_OR); }
    for (int y = 0; y < w.cut; y++) { int z = skinLineEnd(w.cut, max(1, w.s.left), y); for (int v : { y, H - 1 - y }) { SetRectRgn(b, 0, v, z, v + 1); CombineRgn(a, a, b, RGN_OR); SetRectRgn(b, W - z, v, W, v + 1); CombineRgn(a, a, b, RGN_OR); } }
    if (w.zoomed) { SetRectRgn(b, w.s.ox, w.s.oy, W - w.s.ox, H); CombineRgn(a, a, b, RGN_AND); } DeleteObject(b); SetWindowRgn(w.f, a, TRUE);
}
static void cover(Frame& w) {        // over the program's own buttons goes a live copy of the plain column beside them, stretched
    RECT r; GetWindowRect(w.h, &r); int x = w.ext.right - w.src - r.left, y = w.ext.top - r.top; for (int i = 0; i < 2; i++) {
        RECT& q = w.patch[i]; HTHUMBNAIL& t = w.thumb[i]; if (q.right <= q.left) { if (t) DwmUnregisterThumbnail(t), t = 0; continue; } if (!t && FAILED(DwmRegisterThumbnail(w.f, w.h, &t))) { t = 0; continue; }
        DWM_THUMBNAIL_PROPERTIES p{}; p.dwFlags = DWM_TNP_RECTDESTINATION | DWM_TNP_RECTSOURCE | DWM_TNP_VISIBLE | DWM_TNP_OPACITY; p.rcDestination = q; int from = i ? w.at.top + q.top - w.ext.top : w.pt + 3; if (from > w.pb - 3) from = w.pb - 3; p.rcSource = { x, y + from, x + 1, y + w.pb - 1 }; p.fVisible = TRUE; p.opacity = 255; DwmUpdateThumbnailProperties(t, &p);
    }
}
// Windows 10 only has square windows, and shaping one from outside costs it its shadow. So a corner is covered instead, with a live picture of what is behind it there: the desktop, and the nearest window over that. Nothing is done to the program
static bool holds(HWND h, POINT p) { HRGN g = CreateRectRgn(0, 0, 0, 0); int k = GetWindowRgn(h, g); RECT r; bool in = k == ERROR || GetWindowRect(h, &r) && PtInRegion(g, p.x - r.left, p.y - r.top); DeleteObject(g); return in; }
static HWND behind(HWND h, POINT p, HWND desk) {
    int n = 0; while ((h = GetWindow(h, GW_HWNDNEXT)) != 0 && h != desk && n++ < 400) {
        if (!IsWindowVisible(h) || IsIconic(h)) continue; LONG x = GetWindowLong(h, GWL_EXSTYLE); if (x & WS_EX_TRANSPARENT) continue; { WCHAR c[24] = L""; GetClassName(h, c, 24); if (!wcscmp(c, L"StormDockClear")) continue; } if (x & WS_EX_LAYERED) { BYTE a = 255; DWORD how = 0; COLORREF k; if (!GetLayeredWindowAttributes(h, &k, &a, &how) || how & LWA_ALPHA && a < 128) continue; }       // see-through ones would show black
        RECT r; if (!GetWindowRect(h, &r) || !PtInRect(&r, p) || cloaked(h)) continue; r = seenRect(h); if (PtInRect(&r, p) && holds(h, p)) return h;
    } return 0;
}
static void unpeek(Peek& k) { for (auto t : k.t) DwmUnregisterThumbnail(t); k = {}; }
static bool peekAt(Frame& w, Peek& k, HWND from, int i, RECT see, BYTE how) {        // one strip for each step of the curve, as Windows shows all of a picture whatever the shape of the window it is in. i: which corner. see: the part of the screen that window shows in. False when there is nothing of it there
    const int r = w.cut, W = w.s.W, H = w.s.H; if (k.of != from || k.r != r) { unpeek(k); k.of = from; k.r = r; } if (!from) return false; RECT o; if (!GetWindowRect(from, &o)) return false; size_t n = 0; bool any = false;
    for (int y = 0, z; y < r; y = z, n++) {
        const int in = skinInset(r, y); if (in < 1) break; for (z = y + 1; z < r && skinInset(r, z) == in;) z++; if (k.t.size() <= n) { HTHUMBNAIL t = 0; if (FAILED(DwmRegisterThumbnail(w.c, from, &t))) return any; k.t.push_back(t); }
        RECT at{ i & 1 ? W - in : 0, i > 1 ? H - z : y, i & 1 ? W : in, i > 1 ? H - y : z }, q; OffsetRect(&at, w.at.left, w.at.top); DWM_THUMBNAIL_PROPERTIES p{}; p.dwFlags = DWM_TNP_VISIBLE; if (IntersectRect(&q, &at, &see)) { any = true; p.dwFlags |= DWM_TNP_RECTDESTINATION | DWM_TNP_RECTSOURCE | DWM_TNP_OPACITY; p.fVisible = TRUE; p.opacity = how; p.rcSource = p.rcDestination = q; OffsetRect(&p.rcSource, -o.left, -o.top); OffsetRect(&p.rcDestination, -w.at.left, -w.at.top); } DwmUpdateThumbnailProperties(k.t[n], &p);
    } return any;
}
static void cornersOff(Frame& w) { if (w.cutOn) { w.cutOn = false; ShowWindow(w.c, SW_HIDE); } }
static void corners(Frame& w) {
    HWND desk = GetShellWindow(); const int r = w.cut, W = w.s.W, H = w.s.H; if (!r || !w.shown || !desk) { cornersOff(w); return; }
    if (!w.c) { static ATOM c; if (!c) { WNDCLASS k{}; k.lpfnWndProc = [](HWND h, UINT m, WPARAM a, LPARAM l) -> LRESULT { return m == WM_NCHITTEST ? HTTRANSPARENT : DefWindowProc(h, m, a, l); }; k.hInstance = GetModuleHandle(0); k.lpszClassName = L"StormDockCorners"; k.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH); c = RegisterClass(&k); } w.c = CreateWindowEx(WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"StormDockCorners", L"", WS_POPUP, 0, 0, 1, 1, w.f, 0, GetModuleHandle(0), 0); if (!w.c) return; attr(w.c, 3, 1); attr(w.c, 2, 1); }
    SetWindowPos(w.c, 0, w.at.left, w.at.top, W, H, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING);
    int has = 0; for (int i = 0; i < 4; i++) { const bool right = i & 1, low = i > 1; RECT q{ right ? W - r : 0, low ? H - r : 0, right ? W : r, low ? H : r }; POINT p{ w.at.left + (right ? W - 1 : 0), w.at.top + (low ? H - 1 : 0) };
        HWND top = behind(w.h, p, desk); const BYTE dim = low ? 205 : 232; RECT all, see{}, in; GetWindowRect(desk, &all); if (top) see = seenRect(top); OffsetRect(&q, w.at.left, w.at.top); const bool whole = top && IntersectRect(&in, &q, &see) && EqualRect(&in, &q);       // the black under the picture stands in for the window's shadow
        const bool a = peekAt(w, w.peek[i][0], whole ? 0 : desk, i, all, dim), b = peekAt(w, w.peek[i][1], top, i, see, whole ? dim : 255); if (a || b) has |= 1 << i; }
    if (w.cutAs.cx != W || w.cutAs.cy != H || w.cutHad != (has | r << 4)) { w.cutAs = { W, H }; w.cutHad = has | r << 4; HRGN a = CreateRectRgn(0, 0, 0, 0), b = CreateRectRgn(0, 0, 0, 0); for (int i = 0; i < 4; i++) if (has & 1 << i) for (int y = 0; y < r; y++) { int n = skinInset(r, y), v = i > 1 ? H - 1 - y : y; if (n < 1) break; SetRectRgn(b, i & 1 ? W - n : 0, v, i & 1 ? W : n, v + 1); CombineRgn(a, a, b, RGN_OR); } DeleteObject(b); SetWindowRgn(w.c, a, TRUE); }
    if (!w.cutOn) { w.cutOn = true; ShowWindow(w.c, SW_SHOWNOACTIVATE); }
}
static void cornersSoon() {       // what is behind a corner may have moved
    static UINT_PTR t; if (t) return; bool any = false; for (auto& k : all) any |= k.second->cut != 0; if (any) t = SetTimer(0, 0, 15, [](HWND, UINT, UINT_PTR id, DWORD) { KillTimer(0, id); t = 0; for (auto& k : all) corners(*k.second); });
}
// The coloured rows go straight above the frame, and wherever it goes
static void rowsOff(Frame& w) { if (w.rowOn) { w.rowOn = false; ShowWindow(w.t, SW_HIDE); } }
static void headOff(Frame& w) { if (w.g) { DestroyWindow(w.g); w.g = 0; } if (w.ev[3]) UnhookWinEvent(w.ev[3]), w.ev[3] = 0; w.title[0] = 0; w.deep = 0; }
static void CALLBACK chose(HWINEVENTHOOK, DWORD ev, HWND h, LONG, LONG, DWORD, DWORD);
static void headOn(Frame& w) {        // what goes over Explorer's own rows: see classic.h
    if (!w.g) { w.g = classic::make(w.h, w.f); if (!w.g) return; DWORD p, t = GetWindowThreadProcessId(w.h, &p); (void)t; w.ev[3] = SetWinEventHook(EVENT_OBJECT_FOCUS, EVENT_OBJECT_SELECTIONWITHIN, 0, chose, p, 0, WINEVENT_OUTOFCONTEXT); }
    auto* k = classic::headOf(w.g); const int least = w.at.top + w.s.top - w.ext.top, tall = rows::height(w.h, w.ext, max(least, 1), w.scale->dpi); classic::fit(w.g, w.look, w.scale, { w.at.left + w.s.left, w.at.top + w.s.top, w.at.left + w.s.W - w.s.right, w.ext.top + tall }, w.shown && k && !k->aside && !k->mine && tall > least, [&] { SkinFrame f = w.s; f.active = w.active; f.at = { w.at.left, w.at.top }; return f; }(), { w.s.left, w.s.top }); const int deep = k && IsWindowVisible(w.g) ? classic::glassOf(*k) : 0; if (deep != w.deep) w.deep = deep, paint(w);
}
static void above(Frame& w);
static void pageOn(Frame& w, bool look = false) {        // the scroll bar of a page that draws itself: see pagebar.h. look: see whether there is such a page now
    if (look && w.look && !w.look->oneRow && rows::explorer(w.h) && !(GetWindowLong(w.h, GWL_EXSTYLE) & WS_EX_LAYOUTRTL)) if (HWND page = classic::under(w.h, L"FileExplorer_FolderViewIsland")) { if (!w.b) { pages::changed = [](HWND h) { auto k = all.find(h); if (k != all.end()) pageOn(*k->second); }; w.b = pages::make(w.h, w.f); } if (auto* k = pages::barOf(w.b)) { if (page != k->page) k->page = page, k->on = false; pages::ask(*k); SetTimer(w.b, 1, 150, 0); } }
    auto* k = w.b ? pages::barOf(w.b) : 0; if (!k) return; const bool draw = k->d != w.look || k->s != w.scale; k->d = w.look; k->s = w.scale; if (pages::fit(*k, w.shown && w.look && w.scale && !w.look->oneRow)) above(w); else if (draw && IsWindowVisible(w.b)) pages::paint(*k);
}
static void colourOne(Frame& w, bool fresh = false) {
    pageOn(w); if (w.head && w.look && w.scale) { rowsOff(w); headOn(w); return; } headOff(w);
    if (!colours || !w.shown || !w.fit || w.edgeOnly || !w.look || !w.scale) { rowsOff(w); return; } int dpi = w.scale->dpi, tabs = max(w.pb, ownRow(w, dpi)), tall = rows::height(w.h, w.ext, tabs, dpi), dx = w.ext.left - w.at.left, dy = w.ext.top - w.at.top; RECT r{ w.at.left + w.s.left, w.at.top + w.lip, w.at.left + w.s.W - w.s.right, w.ext.top + tall }; int W = r.right - r.left, H = r.bottom - r.top; if (W < 20 || H < 4 || W > 16384) { rowsOff(w); return; }
    RowInfo n = w.info; int more = w.ext.right - w.ext.left - n.wide; if (n.wide && more) { if (n.box[0].right > n.box[0].left) n.box[0].right += more; OffsetRect(&n.box[1], more, 0); } for (RECT* q : { &n.nav[0], &n.nav[1], &n.box[0], &n.box[1] }) if (q->right > q->left) OffsetRect(q, dx - w.s.left, dy - w.lip);
    bool dark = w.look->wallAt && isDark(w.h), same = !fresh && w.rowOn && dark == w.dark && W == w.rowAt.right - w.rowAt.left && H == w.rowAt.bottom - w.rowAt.top && n == w.drawn && w.lit == w.active && w.rowLook == w.look, still = r.left == w.rowAt.left && r.top == w.rowAt.top; if (same && still) return; if (!w.t) { static ATOM c; if (!c) { WNDCLASS k{}; k.lpfnWndProc = DefWindowProc; k.hInstance = GetModuleHandle(0); k.lpszClassName = L"StormDockRows"; c = RegisterClass(&k); } w.t = CreateWindowEx(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"StormDockRows", L"", WS_POPUP, 0, 0, 1, 1, w.f, 0, GetModuleHandle(0), 0); if (!w.t) return; attr(w.t, 3, 1); }
    w.rowAt = r; if (same && !w.look->wallAt) { SetWindowPos(w.t, 0, r.left, r.top, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING); return; }
    HDC s = GetDC(0), m = CreateCompatibleDC(s); BITMAPINFO i{ { sizeof(BITMAPINFOHEADER), W, -H, 1, 32 } }; void* px = 0; HBITMAP b = m ? CreateDIBSection(m, &i, 0, &px, 0, 0) : 0; if (b) { HGDIOBJ o = SelectObject(m, b); RECT no = w.notch; OffsetRect(&no, -w.s.left, -w.lip); int c = w.zoomed || dark || !w.scale->radius ? 0 : 6 * dpi / 96, glass = dark ? w.s.top - w.lip : 0; if (glass > H) glass = H; std::vector<UINT32> bit((size_t)c * c); if (c) { SkinFrame f = w.s; f.active = w.active; f.at = { w.at.left, w.at.top }; f.icon = 0; f.len = 0; for (int& k : f.btn) k = -1; skinDraw({ bit.data(), { w.notch.left - c, w.lip, w.notch.left, w.lip + c }, m }, w.look, w.scale, f, 0); } if (glass > 0) { SkinFrame f = w.s; f.active = w.active; f.at = { w.at.left, w.at.top }; f.icon = 0; f.len = 0; for (int& k : f.btn) k = -1; skinDraw({ (UINT32*)px, { w.s.left, w.lip, w.s.left + W, w.lip + glass }, m }, w.look, w.scale, f, 0); GdiFlush(); } rows::draw((UINT32*)px, m, W, H, tabs, no, c, bit.data(), w.look, w.look->bar[w.scale - w.look->scale], { r.left, r.top }, n, w.active, glass); GdiFlush(); POINT at{ r.left, r.top }, from{}; SIZE z{ W, H }; BLENDFUNCTION f{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UpdateLayeredWindow(w.t, 0, &at, &z, m, &from, 0, &f, ULW_ALPHA); SelectObject(m, o); DeleteObject(b); w.drawn = n; w.lit = w.active; w.dark = dark; w.rowLook = w.look; if (!w.rowOn) { w.rowOn = true; ShowWindow(w.t, SW_SHOWNOACTIVATE); } } if (m) DeleteDC(m); ReleaseDC(0, s);
}
static void onto(Frame& w, HWND it, HWND on) { HWND up = GetWindow(on, GW_HWNDPREV); if (up == it) return; bool top = GetWindowLong(w.f, GWL_EXSTYLE) & WS_EX_TOPMOST; if (!top && up && GetWindowLong(up, GWL_EXSTYLE) & WS_EX_TOPMOST) up = 0; SetWindowPos(it, up ? up : top ? HWND_TOPMOST : HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING); }
static void above(Frame& w) { const bool g = w.g && IsWindowVisible(w.g); if (g) onto(w, w.g, w.f); if (w.b && IsWindowVisible(w.b)) onto(w, w.b, g ? w.g : w.f); if (w.rowOn) onto(w, w.t, w.f); if (w.cutOn) onto(w, w.c, w.rowOn ? w.t : w.f); }
static void (*fresh)(HWND);        // told when something new may be showing in one of Explorer's windows, such as another tab
static void askRows(Frame& w) { pageOn(w, true); if (w.g) classic::ask(w.h, w.g); if (fresh && rows::explorer(w.h)) fresh(w.h); if (colours && w.fit && rows::explorer(w.h)) rows::ask(w.h, w.f); }
static void order(Frame& w) {
    if (!w.shown) return; HWND up = GetWindow(w.h, GW_HWNDPREV); if (up == w.f) { above(w); return; } while (up && (up == w.t || up == w.c || up == w.g || up == w.b)) up = GetWindow(up, GW_HWNDPREV); bool top = GetWindowLong(w.h, GWL_EXSTYLE) & WS_EX_TOPMOST, mine = GetWindowLong(w.f, GWL_EXSTYLE) & WS_EX_TOPMOST; const UINT fl = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING;
    if (!top && mine) SetWindowPos(w.f, HWND_NOTOPMOST, 0, 0, 0, 0, fl); if (!top && up && GetWindowLong(up, GWL_EXSTYLE) & WS_EX_TOPMOST) up = 0; SetWindowPos(w.f, up ? up : top ? HWND_TOPMOST : HWND_TOP, 0, 0, 0, 0, fl); above(w);
}
static void hide(Frame& w) { if (w.shown) { w.shown = false; rowsOff(w); if (w.g) ShowWindow(w.g, SW_HIDE); if (w.b) ShowWindow(w.b, SW_HIDE); cornersOff(w); ShowWindow(w.f, SW_HIDE); cornersSoon(); } }
static void place(Frame& w, bool fresh = false) {       // puts the frame where the window is now
    HWND h = w.h; LONG st = GetWindowLong(h, GWL_STYLE); if (!w.look || !IsWindowVisible(h) || st & WS_MINIMIZE || (st & WS_CAPTION) != WS_CAPTION || cloaked(h)) { hide(w); return; } int dpi; MONITORINFO m = screenOf(h, dpi); RECT e = seenRect(h); bool z = IsZoomed(h) != 0; if (!z && e.left <= m.rcMonitor.left && e.top <= m.rcMonitor.top && e.right >= m.rcMonitor.right && e.bottom >= m.rcMonitor.bottom) { hide(w); return; }       // it fills the screen
    if (z && w.stays) { hide(w); return; }        // no room for a title bar: its own stays
    if (z) e = inside(h, z, m, dpi);
    const SkinScale* s = skinScale(w.look, dpi); if (w.own < 0) w.own = plainBar(h); SkinFrame f{}; RECT a; int in = z ? 0 : 1, over = z ? 8 * dpi / 96 : 0, bar = w.own ? w.own : s->cap; w.head = old && w.look->classic && !w.own && rows::explorer(h); w.fit = !w.own && (w.pl || w.head); w.edgeOnly = w.fit && !w.head && w.look->oneRow && isDark(h); f.noBox = w.fit && !w.head; w.up = w.own ? 0 : w.fit ? w.look->oneRow ? s->side : max(s->side, 3) : bar; const int cut = z || eleven() || snapped(h) ? 0 : s->round; const bool lift = !z && w.look->oneRow && w.own; int up = z && w.fit ? 0 : lift ? in : w.up;       // lift: over that line along the top too, where the flat looks would leave it showing, and its ends would stick out past round corners. in: Windows' thin edge line goes under the frame. up: how far the frame goes above the window
    a.top = e.top + in - up - over; f.top = bar + over - (w.own && !lift ? in : 0); w.lip = w.fit ? up + over : f.top; f.ox = f.oy = over; f.zoomed = z; if (z) { a.left = e.left - over; a.right = e.right + over; a.bottom = e.bottom; f.left = f.right = over; } else { f.left = f.right = s->side; f.bottom = s->foot; a.left = e.left + in - s->side; a.right = e.right - in + s->side; a.bottom = e.bottom - in + s->foot; } f.W = a.right - a.left; f.H = a.bottom - a.top; if (f.W < 40 || f.H <= f.top + f.bottom) { hide(w); return; }
    RECT pt[2]{}, no{}; LONG bs = st; bool sizes = bs & (WS_MINIMIZEBOX | WS_MAXIMIZEBOX); for (int i = 0; i < 3; i++) f.btn[i] = i < 2 && !sizes ? -1 : w.s.btn[i] < 0 ? 0 : w.s.btn[i];
    if (w.edgeOnly) { f.top = w.lip; f.btn[0] = f.btn[1] = f.btn[2] = -1; }
    else if (w.head) { f.top = bar + over; no = { f.left, w.lip, f.W - over, f.top }; }       // a title bar of its own, all the way across
    else if (w.fit) {       // the program's own top row stays the title bar: the skin's buttons sit in its corner, and what still shows of the program's own is covered beside them. The skin goes as far down as the program's own buttons did, or the tabs where those are known to be taller, to the edge of what is under them. Before Windows 11 File Explorer has no tabs, and its help button is right below
        int l = skinButton(s, f, sizes ? 0 : 2).left - s->pad, pl = e.right - w.pl - a.left, pb = e.top + w.pb - a.top; WCHAR k[48] = L""; GetClassName(h, k, 48); int deep = pb; if (eleven() && (!wcscmp(k, L"CabinetWClass") || !wcscmp(k, L"Notepad")) || !wcscmp(k, L"CASCADIA_HOSTING_WINDOW_CLASS")) deep = max(deep, e.top + 40 * dpi / 96 - a.top); if (w.look->wallAt) deep = max(deep, e.top + ownRow(w, dpi) - a.top); if (deep > f.top) f.top = deep; no = { l, w.lip, f.W - over, f.top }; if (pl < l) pt[0] = { pl, w.lip, l, pb }; if (pb > f.top) pt[1] = { l, f.top, f.W - f.right, pb };
    }
    bool size = fresh || f.W != w.s.W || f.H != w.s.H || f.top != w.s.top || z != w.zoomed || s != w.scale || memcmp(pt, w.patch, sizeof pt) || memcmp(&no, &w.notch, sizeof no) || cut != w.cut || !w.shown, move = a.left != w.at.left || a.top != w.at.top; w.ext = e; w.at = a; w.s = f; w.scale = s; w.zoomed = z; w.cut = cut; if (!size && !move) return; bool was = w.shown; w.shown = true;
    if (size) { memcpy(w.patch, pt, sizeof pt); w.notch = no; shape(w); } SetWindowPos(w.f, 0, a.left, a.top, f.W, f.H, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING | SWP_NOCOPYBITS * size | (was ? 0 : SWP_SHOWWINDOW)); if (size) cover(w); colourOne(w, fresh); corners(w); if (!was) order(w); else if (w.cutOn) above(w); cornersSoon(); if (size || w.look->wallAt) paint(w);
}
static void mark(Frame& w) { SetProp(w.h, WRAP_PROP, (HANDLE)(UINT_PTR)(1 | w.keep | (w.recall ? 8 : 0) | w.room << 8)); }
static bool forget(HWND h) {        // Windows keeps the place a maximised window was moved to, uses it again the next time, and makes the window too tall by twice as much. Only for one that isn't maximised now
    WINDOWPLACEMENT p{ sizeof p }; if (IsZoomed(h) || (!IsIconic(h) && snapped(h)) || !IsWindowVisible(h) || !GetWindowPlacement(h, &p)) return false; p.length = sizeof p; p.flags |= WPF_ASYNCWINDOWPLACEMENT; p.showCmd = IsIconic(h) ? SW_SHOWMINNOACTIVE : SW_SHOWNOACTIVATE; p.ptMaxPosition = { -1, -1 }; return SetWindowPlacement(h, &p) != 0;
}
static void makeRoom(Frame& w) {        // the new title bar needs a place: a maximised or snapped window gets shorter, one at the top of the screen moves down
    if (!w.shown || w.moving || GetAsyncKeyState(VK_LBUTTON) & 0x8000) return; RECT r; if (!GetWindowRect(w.h, &r)) return;
    if (w.recall && !w.zoomed && forget(w.h)) { w.recall = false; mark(w); }
    if (w.zoomed && w.keep == 2 && EqualRect(&r, &w.set)) { POINT p{}; if (ClientToScreen(w.h, &p) && p.y < r.top) { w.stays = true; stayers.insert(exeOf(w.h)); w.keep = w.room = 0; w.set = {}; mark(w); r = w.was; SetWindowPos(w.h, 0, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING | SWP_ASYNCWINDOWPOS); place(w); return; } }       // it is back where it was
    if (!EqualRect(&r, &w.set)) { if (w.keep) { w.keep = w.room = 0; mark(w); } } else return; if (w.own) return; int dpi; MONITORINFO m = screenOf(w.h, dpi); int cap = w.zoomed && w.fit ? 0 : w.up, side = w.scale->side - 1, need = 0; RECT n = r; int how = 0; bool sn = !w.zoomed && snapped(w.h);
    if (w.zoomed) { need = m.rcWork.top + cap - max(w.ext.top, m.rcWork.top); if (need > 0) n.top += need, how = 2; } else if (sn) { need = cap; n.top += cap; n.left += side; n.right -= side; n.bottom -= w.scale->foot; how = 2; } else { need = m.rcWork.top - w.at.top; if (need > 0 && need <= cap + 2) { how = 4; n.top += need; if (w.ext.bottom + need > m.rcWork.bottom) how = 2; else n.bottom += need; } }
    RECT was = r; const int edge = m.rcWork.left - r.left, top = m.rcWork.top - edge, low = m.rcWork.bottom + edge;
    if (w.zoomed && !how && cap > 0 && edge >= 0 && edge <= 40 && r.top > top && r.bottom > low) { was.top = top; was.bottom = low; n = was; n.top += cap; need = cap; how = 2; }       // moved down before, and maximised again by Windows with that place: too tall
    if (!how || n.bottom - n.top < 100 || ++w.tries > 4) return; w.was = was; w.set = n; if (w.zoomed) w.recall = true; w.keep = how; w.room = need; mark(w);       // browsers turn the size down if they are asked first
    SetWindowPos(w.h, 0, n.left, n.top, n.right - n.left, n.bottom - n.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING | SWP_ASYNCWINDOWPOS);
}
static void settle(Frame& w) { KillTimer(w.f, T_SETTLE); int own = plainBar(w.h); bool ch = own != w.own; w.own = own; place(w, ch); if (!w.shown) return; SIZE z{ w.ext.right - w.ext.left, w.zoomed }; if (!w.pl || z.cx != w.scanned.cx || z.cy != w.scanned.cy) { w.scanned = z; findButtons(w); place(w); } makeRoom(w); HICON o = w.icon; takeIcon(w); if (o != w.icon) paint(w); askRows(w); colourOne(w); order(w); }

static Frame* of(HWND h) { auto k = all.find(h); return k == all.end() ? 0 : k->second.get(); }
static bool inUse(HWND h) { HWND g = GetForegroundWindow(); Frame* w = of(h); return g && (g == h || w && w->g && g == w->g || GetAncestor(g, GA_ROOTOWNER) == h); }
static void drop(HWND h, bool alive);
static void CALLBACK chose(HWINEVENTHOOK, DWORD ev, HWND h, LONG, LONG, DWORD, DWORD) {        // something in a folder was picked, or is being typed in
    Frame* w = h ? of(GetAncestor(h, GA_ROOT)) : 0; if (!w || !w->g) return; if (ev == EVENT_OBJECT_FOCUS && h != w->h) { bool in = false; for (HWND p = h; p && p != w->h && !in; p = GetAncestor(p, GA_PARENT)) { WCHAR c[32] = L""; GetClassName(p, c, 32); in = !wcscmp(c, L"ShellTabWindowClass"); } if (in) PostMessage(w->g, classic::WM_ASIDE, 0, 0); else classic::typing(w->g, { w->at.left, w->at.top, w->at.left + w->s.W, w->ext.top + rows::height(w->h, w->ext, 1, w->scale ? w->scale->dpi : 96) }); } SetTimer(w->g, 1, 150, 0);
}
static void headTold(HWND h) { Frame* w = of(h); auto* k = w && w->g ? classic::headOf(w->g) : 0; if (!k) return; wcsncpy_s(w->title, k->n.name.c_str(), _TRUNCATE); paint(*w); const bool was = IsWindowVisible(w->g) != 0; headOn(*w); if (was != (IsWindowVisible(w->g) != 0)) above(*w); }
static void CALLBACK moved(HWINEVENTHOOK, DWORD ev, HWND h, LONG o, LONG c, DWORD, DWORD) {
    if (o != OBJID_WINDOW || c != CHILDID_SELF || !h) return; Frame* w = of(h); if (!w && ev == EVENT_OBJECT_LOCATIONCHANGE) { classic::slid(h); return; } if (!w) { if (ev == EVENT_OBJECT_SHOW && colours) { WCHAR k[32] = L""; GetClassName(h, k, 32); if (!wcscmp(k, L"DUIViewWndClassName") || !wcscmp(k, L"ShellTabWindowClass")) if ((w = of(GetAncestor(h, GA_ROOT))) != 0) w->late = 0, SetTimer(w->f, T_ROWS, 60, 0); } return; } if (ev == EVENT_OBJECT_DESTROY) { drop(h, false); return; } if (ev == EVENT_OBJECT_NAMECHANGE) w->late = 0, SetTimer(w->f, T_ROWS, 60, 0); if (ev == EVENT_OBJECT_NAMECHANGE) { WCHAR t[260]; int n = InternalGetWindowText(h, t, 260); if (n != w->len || wcscmp(t, w->text)) { wcscpy_s(w->text, t); w->len = n; paint(*w); } return; }
    if (ev == EVENT_OBJECT_LOCATIONCHANGE && w->dragging && !w->edge && !w->zoomed && seenRect(h).left == w->ext.left && seenRect(h).top == w->ext.top) return; if (ev == EVENT_OBJECT_LOCATIONCHANGE || ev == EVENT_OBJECT_SHOW || ev == EVENT_OBJECT_HIDE || ev == 0x8017 || ev == 0x8018) { bool z = w->zoomed; place(*w); if (z != w->zoomed) w->tries = 0; SetTimer(w->f, T_SETTLE, 90, 0); }
}
static void attention(HWND, DWORD ev, HWND h) {        // which window is in use, minimising, and moves by hand; from the helper's own hooks
    Frame* w = of(h); if (ev == EVENT_SYSTEM_MOVESIZESTART) { if (w) w->moving = true; return; } if (ev == EVENT_SYSTEM_MOVESIZEEND) { if (w) { w->moving = false; w->tries = 0; place(*w); SetTimer(w->f, T_SETTLE, 60, 0); } return; } if (ev == EVENT_SYSTEM_MINIMIZESTART) { if (w) hide(*w); return; } if (ev == EVENT_SYSTEM_MINIMIZEEND && w) { place(*w); SetTimer(w->f, T_SETTLE, 60, 0); }
    cornersSoon(); for (auto& k : all) { Frame& q = *k.second; bool a = inUse(q.h); order(q); if (a != q.active) { q.active = a; paint(q); colourOne(q); } if (a) q.again = 0, SetTimer(q.f, T_ORDER, 120, 0); }
}

static int zone(Frame& w, POINT p) {       // a sizing edge as SC_SIZE counts them, or 0
    if (w.zoomed || !(GetWindowLong(w.h, GWL_STYLE) & WS_THICKFRAME)) return 0; int e = max(5, w.s.left), t = 5 * w.scale->dpi / 96, c = 3 * e; bool L = p.x < e, R = p.x >= w.s.W - e, T = p.y < t, B = p.y >= w.s.H - max(5, w.s.bottom); if (!L && !R && !T && !B) return 0; L = p.x < c; R = p.x >= w.s.W - c; bool up = p.y < c, low = p.y >= w.s.H - c;
    return T || up && (p.x < e || p.x >= w.s.W - e) ? L ? 4 : R ? 5 : 3 : B || low && (p.x < e || p.x >= w.s.W - e) ? L ? 7 : R ? 8 : 6 : L ? 1 : 2;
}
static int button(Frame& w, POINT p) { for (int i = 0; i < 3; i++) if (w.s.btn[i] >= 0) { RECT b = skinButton(w.scale, w.s, i); if (w.zoomed) { b.top = w.s.oy; if (i == 2 && !skinBoxLeft(w.scale, w.s)) b.right = w.s.W; } if (PtInRect(&b, p)) return i + 1; } return 0; }
static void ask(Frame& w, WPARAM c, LPARAM l = 0) { PostMessage(w.h, WM_SYSCOMMAND, c, l); }

// Moving by the title bar is done here, the program's window and then the frame straight after, so they stay together. The edges of the screen snap as they do in Windows: the top fills it, a side or a corner takes a half or a quarter
static HWND hint; static RECT hintAt;
static void showHint(const RECT* r, HWND under) {
    if (!r) { if (hint) ShowWindow(hint, SW_HIDE); hintAt = {}; return; } if (EqualRect(r, &hintAt)) return; hintAt = *r; if (!hint) { WNDCLASS c{}; c.lpfnWndProc = DefWindowProc; c.hInstance = GetModuleHandle(0); c.lpszClassName = L"StormDockSnapHint"; c.hbrBackground = CreateSolidBrush(RGB(120, 170, 235)); RegisterClass(&c); hint = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TRANSPARENT, L"StormDockSnapHint", L"", WS_POPUP, 0, 0, 1, 1, 0, 0, GetModuleHandle(0), 0); SetLayeredWindowAttributes(hint, 0, 90, LWA_ALPHA); }
    SetWindowPos(hint, under, r->left + 6, r->top + 6, r->right - r->left - 12, r->bottom - r->top - 12, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}
static int snapAt(Frame& w, POINT c, RECT& r) {        // 0 none, 1 fill the screen, 2 the part of it in r
    LONG st = GetWindowLong(w.h, GWL_STYLE); if (!(st & WS_MAXIMIZEBOX) || !(st & WS_THICKFRAME)) return 0; BOOL on = TRUE; SystemParametersInfo(SPI_GETWINARRANGING, 0, &on, 0); if (!on) return 0; MONITORINFO m{ sizeof m }; GetMonitorInfo(MonitorFromPoint(c, MONITOR_DEFAULTTONEAREST), &m); RECT q = m.rcMonitor, k = m.rcWork; r = k; bool L = c.x <= q.left + 1, R = c.x >= q.right - 2; int near_ = (q.bottom - q.top) / 6;
    if (!L && !R) return c.y <= q.top + 1 ? 1 : 0; (L ? r.right : r.left) = (k.left + k.right) / 2; if (c.y < q.top + near_) r.bottom = (k.top + k.bottom) / 2; else if (c.y > q.bottom - near_) r.top = (k.top + k.bottom) / 2; return 2;
}
static void beginDrag(Frame& w, int edge) {
    RECT r; if (IsHungAppWindow(w.h) || !GetWindowRect(w.h, &r)) return; w.edge = edge; w.start = r; if (edge) { w.dragging = w.moving = true; w.freed = {}; return; } POINT p{ w.at.left + w.from.x, w.at.top + w.from.y }; w.grab = { p.x - r.left, p.y - r.top }; w.dragging = w.moving = true; SIZE to{};
    if (w.zoomed) { WINDOWPLACEMENT q{ sizeof q }; GetWindowPlacement(w.h, &q); to = { q.rcNormalPosition.right - q.rcNormalPosition.left, q.rcNormalPosition.bottom - q.rcNormalPosition.top }; w.grab.y = w.own ? w.from.y - w.s.oy : w.from.y - w.s.oy - w.up; ShowWindowAsync(w.h, SW_RESTORE); }
    else if (w.freed.cx && r.right - r.left == w.held.cx && r.bottom - r.top == w.held.cy) { to = w.freed; SetWindowPos(w.h, 0, 0, 0, to.cx, to.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_ASYNCWINDOWPOS); } w.freed = {}; if (to.cx > 0 && r.right > r.left) w.grab.x = (LONG)((INT64)w.grab.x * to.cx / (r.right - r.left));
}
static void sizeTo(Frame& w, POINT c, int wait = 40) {
    DWORD_PTR q; if (!SendMessageTimeout(w.h, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, wait, &q)) return; int e = w.edge, dx = c.x - w.at0.x, dy = c.y - w.at0.y; bool L = e == 1 || e == 4 || e == 7, R = e == 2 || e == 5 || e == 8, T = e >= 3 && e <= 5, B = e >= 6; RECT n = w.start, g; if (L) n.left += dx; if (R) n.right += dx; if (T) n.top += dy; if (B) n.bottom += dy;
    if (n.right - n.left < 60) (L ? n.left : n.right) = L ? n.right - 60 : n.left + 60; if (n.bottom - n.top < 40) (T ? n.top : n.bottom) = T ? n.bottom - 40 : n.top + 40; const UINT fl = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER; SetWindowPos(w.h, 0, n.left, n.top, n.right - n.left, n.bottom - n.top, fl);
    if ((L || T) && GetWindowRect(w.h, &g)) { int x = L ? n.right - (g.right - g.left) : g.left, y = T ? n.bottom - (g.bottom - g.top) : g.top; if (x != g.left || y != g.top) SetWindowPos(w.h, 0, x, y, 0, 0, fl | SWP_NOSIZE); } place(w);       // the program has its own smallest size: the far edge stays put
}
static void dragTo(Frame& w, POINT c) {
    if (w.edge) { sizeTo(w, c); return; }
    if (IsZoomed(w.h)) return; if (IsHungAppWindow(w.h)) { ReleaseCapture(); return; } RECT r; if (!GetWindowRect(w.h, &r)) return; int x = c.x - w.grab.x, y = c.y - w.grab.y, dx = x - r.left, dy = y - r.top; const UINT fl = SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER;
    if (dx || dy) { RECT a = seenRect(w.h); if (a.left != w.ext.left || a.top != w.ext.top || w.zoomed) place(w); DWORD_PTR q; bool quick = SendMessageTimeout(w.h, WM_NULL, 0, 0, SMTO_ABORTIFHUNG, 40, &q) != 0; if (SetWindowPos(w.h, 0, x, y, 0, 0, fl | (quick ? 0 : SWP_ASYNCWINDOWPOS))) { SetWindowPos(w.f, 0, w.at.left + dx, w.at.top + dy, 0, 0, fl | SWP_NOSENDCHANGING); OffsetRect(&w.at, dx, dy); OffsetRect(&w.ext, dx, dy); colourOne(w); corners(w); cornersSoon(); if (w.look->wallAt) paint(w); } }
    RECT z; showHint(snapAt(w, c, z) ? &z : 0, w.h);
}
static void endDrag(Frame& w, bool go) {
    if (!w.dragging) return; w.dragging = w.moving = false; w.tries = 0; showHint(0, 0); POINT c; GetCursorPos(&c); if (w.edge && go) sizeTo(w, c, 1500);        // a busy program may have missed the last steps
    RECT z, r; int s = go && !w.edge ? snapAt(w, c, z) : 0; if (s == 1) PostMessage(w.h, WM_SYSCOMMAND, SC_MAXIMIZE, 0);
    else if (s == 2 && GetWindowRect(w.h, &r)) { w.freed = { r.right - r.left, r.bottom - r.top }; RECT n = { z.left + r.left - w.at.left, z.top + r.top - w.at.top, z.right + r.right - w.at.right, z.bottom + r.bottom - w.at.bottom }; w.held = { n.right - n.left, n.bottom - n.top }; SetWindowPos(w.h, 0, n.left, n.top, w.held.cx, w.held.cy, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_ASYNCWINDOWPOS); } SetTimer(w.f, T_SETTLE, 90, 0);
}
static LRESULT CALLBACK proc(HWND f, UINT m, WPARAM a, LPARAM l) {
    Frame* w = of((HWND)GetWindowLongPtr(f, GWLP_USERDATA)); if (!w || w->f != f || !w->scale) return DefWindowProc(f, m, a, l); POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_ERASEBKGND: return 1; case WM_PAINT: ValidateRect(f, 0); paint(*w); return 0;
    case rows::WM_ROWS: { RowInfo n; if (rows::take(f, n)) { w->info = n; colourOne(*w); above(*w); } return 0; }
    case WM_TIMER: if (a == T_ROWS) { if (w->shown && (plainBar(w->h) != w->own || !w->own && !w->pl)) settle(*w); else { askRows(*w); colourOne(*w); } int n = w->late++; if (n > 2) KillTimer(f, a); else SetTimer(f, a, n == 0 ? 500 : n == 1 ? 1500 : 4000, 0); return 0; }       // looked at again a few times: some are measured while they are still starting, with a title bar they are about to drop
        if (a == T_SETTLE) settle(*w); else { order(*w); cornersSoon(); if (w->again > 2) KillTimer(f, a); else SetTimer(f, T_ORDER, 250 * ++w->again, 0); } return 0;        // some come to the front a while after Windows says so
    case WM_SETCURSOR: { GetCursorPos(&p); ScreenToClient(f, &p); int z = button(*w, p) ? 0 : zone(*w, p); SetCursor(LoadCursor(0, z == 1 || z == 2 ? IDC_SIZEWE : z == 3 || z == 6 ? IDC_SIZENS : z == 4 || z == 8 ? IDC_SIZENWSE : z ? IDC_SIZENESW : IDC_ARROW)); return TRUE; }
    case WM_MOUSEMOVE: {
        if (w->dragging) { GetCursorPos(&p); if (a & MK_LBUTTON) dragTo(*w, p); else ReleaseCapture(); return 0; } if (w->pressed && a & MK_LBUTTON) { if (abs(p.x - w->from.x) + abs(p.y - w->from.y) > 2) { w->pressed = false; int z = zone(*w, w->from); POINT c; GetCursorPos(&c); w->at0 = { w->at.left + w->from.x, w->at.top + w->from.y }; beginDrag(*w, z); if (w->dragging) dragTo(*w, c); } return 0; }
        int b = button(*w, p); if (b != w->hot) { w->hot = b; paint(*w); } if (!w->over) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, f }; w->over = TrackMouseEvent(&t) != 0; } return 0;
    }
    case WM_MOUSELEAVE: w->over = false; if (w->hot) { w->hot = 0; paint(*w); } return 0; case WM_CAPTURECHANGED: w->pressed = false; endDrag(*w, false); if (w->down) { w->down = 0; paint(*w); } return 0;
    case WM_LBUTTONDOWN: { SetForegroundWindow(w->h); if (int b = button(*w, p)) { if (w->s.btn[b - 1] != SS_OFF) { w->down = w->hot = b; SetCapture(f); paint(*w); } } else { w->pressed = true; w->from = p; SetCapture(f); } return 0; }
    case WM_LBUTTONUP: { endDrag(*w, true); int d = w->down; bool menu = w->pressed && p.x < w->s.ox + w->scale->pad + 20 * w->scale->dpi / 96 && p.y < w->s.top && p.y > 4; ReleaseCapture(); if (d && button(*w, p) == d) ask(*w, d == 1 ? SC_MINIMIZE : d == 3 ? SC_CLOSE : IsZoomed(w->h) ? SC_RESTORE : SC_MAXIMIZE); if (menu) { POINT c{ w->at.left + w->s.ox + 4, w->at.top + w->s.top }; PostMessage(w->h, 0x313, 0, MAKELPARAM(c.x, c.y)); } return 0; }
    case WM_LBUTTONDBLCLK: if (int b = button(*w, p)) { if (w->s.btn[b - 1] != SS_OFF) { w->down = w->hot = b; SetCapture(f); paint(*w); } } else if (!zone(*w, p) && GetWindowLong(w->h, GWL_STYLE) & WS_MAXIMIZEBOX) ask(*w, IsZoomed(w->h) ? SC_RESTORE : SC_MAXIMIZE); return 0;
    case WM_RBUTTONUP: SetForegroundWindow(w->h); GetCursorPos(&p); PostMessage(w->h, 0x313, 0, MAKELPARAM(p.x, p.y)); return 0;       // the window's own menu
    }
    return DefWindowProc(f, m, a, l);
}

static void oldHead(bool on) { if (on == old) return; old = on; for (auto& k : all) { place(*k.second, true); SetTimer(k.second->f, T_SETTLE, 60, 0); } }
static void colourRows(bool on) { if (on == colours) return; colours = on; for (auto& k : all) { askRows(*k.second); colourOne(*k.second, true); above(*k.second); } }
static void plain(HWND h) { attr(h, 33, 0); attr(h, 34, 0xFFFFFFFF); attr(h, 3, 0); }
static void undo(HWND h) {        // for one whose helper was stopped: only what the mark on the window says
    UINT_PTR v = (UINT_PTR)GetProp(h, WRAP_PROP); if (!v) return; RemoveProp(h, WRAP_PROP); plain(h); if (v & 8) forget(h); int n = (int)(v >> 8 & 0xFFFF); RECT r; if (v & 6 && n < 400 && !IsIconic(h) && GetWindowRect(h, &r)) SetWindowPos(h, 0, r.left, r.top - n, r.right - r.left, r.bottom - r.top + (v & 2 ? n : 0), SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING | SWP_ASYNCWINDOWPOS);
}
static void drop(HWND h, bool alive) {
    auto k = all.find(h); if (k == all.end()) return; std::unique_ptr<Frame> w = std::move(k->second); all.erase(k); for (auto e : w->ev) if (e) UnhookWinEvent(e); for (auto t : w->thumb) if (t) DwmUnregisterThumbnail(t); rows::forget(h, w->f); for (auto& c : w->peek) for (auto& p : c) unpeek(p); cornersSoon(); if (w->c) DestroyWindow(w->c); if (w->t) DestroyWindow(w->t); if (w->b) DestroyWindow(w->b); headOff(*w); DestroyWindow(w->f); if (w->font) DeleteObject(w->font); if (w->myIcon) DestroyIcon(w->icon); if (!alive || !IsWindow(h)) return;
    RECT r; RemoveProp(h, WRAP_PROP); plain(h); if (w->recall) forget(h); if (w->keep && GetWindowRect(h, &r) && EqualRect(&r, &w->set)) SetWindowPos(h, 0, w->was.left, w->was.top, w->was.right - w->was.left, w->was.bottom - w->was.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_NOSENDCHANGING | SWP_ASYNCWINDOWPOS);
}
static const SkinData* lookAt(DWORD dock, UINT32 gen) {        // kept until tidy() finds nothing wearing it
    if (dock != lookDock) { for (auto& k : all) if (k.second->look) return 0; for (auto& k : worn) { UnmapViewOfFile(k.second.d); CloseHandle(k.second.map); } worn.clear(); look = 0; lookGen = 0; lookDock = dock; } auto k = worn.find(gen); if (k != worn.end()) return k->second.d;
    WCHAR n[80]; skinDataName(n, dock, gen); HANDLE m = OpenFileMapping(FILE_MAP_READ, FALSE, n); auto* d = m ? (const SkinData*)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : 0; MEMORY_BASIC_INFORMATION b; if (!d || !VirtualQuery(d, &b, sizeof b) || !skinDataOk(d, b.RegionSize)) { if (d) UnmapViewOfFile(d); if (m) CloseHandle(m); return 0; } worn[gen] = { m, d }; return d;
}
static bool wear(DWORD dock, UINT32 gen) { if (look && lookGen == gen && lookDock == dock) return true; auto* d = lookAt(dock, gen); if (d) { look = d; lookGen = gen; } return look != 0; }
static void tidy() { for (auto i = worn.begin(); i != worn.end();) { bool used = i->second.d == look; for (auto& k : all) used |= k.second->look == i->second.d; if (used) { ++i; continue; } UnmapViewOfFile(i->second.d); CloseHandle(i->second.map); i = worn.erase(i); } }
static bool put(HWND h, DWORD dock, UINT32 gen) {
    auto* d = lookAt(dock, gen); if (Frame* o = of(h)) { if (!d || o->look == d) return true; o->look = d; o->fontFor = 0; o->scale = 0; o->tries = 0; place(*o, true); if (o->shown) SetTimer(o->f, T_SETTLE, 90, 0); return true; } if (!d) return false; static ATOM cls; if (!cls) { classic::asideNow = headTold; WNDCLASS c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandle(0); c.lpszClassName = L"StormDockFrame"; c.style = CS_DBLCLKS; cls = RegisterClass(&c); }
    auto w = std::make_unique<Frame>(); w->h = h; w->look = d; w->f = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"StormDockFrame", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, GetModuleHandle(0), 0); if (!w->f) return false; SetWindowLongPtr(w->f, GWLP_USERDATA, (LONG_PTR)h); attr(w->f, 3, 1);
    undo(h); DWORD p, t = GetWindowThreadProcessId(h, &p); static const DWORD span[3][2] = { { EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE },{ EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_NAMECHANGE },{ 0x8017, 0x8018 } }; for (int i = 0; i < 3; i++) w->ev[i] = SetWinEventHook(span[i][0], span[i][1], 0, moved, p, t, WINEVENT_OUTOFCONTEXT);
    attr(h, 33, 1); attr(h, 34, 0xFFFFFFFE); attr(h, 3, 1); w->len = InternalGetWindowText(h, w->text, 260); w->active = inUse(h); w->stays = stayers.count(exeOf(h)) != 0; takeIcon(*w); w->own = plainBar(h); findButtons(*w); HWND f = w->f; Frame& r = *w; all[h] = std::move(w); mark(r); place(r); SetTimer(f, T_SETTLE, 60, 0); SetTimer(f, T_ROWS, 400, 0); return true;       // square corners, no edge line, and no fading in and out that the frame can't follow
}
}
