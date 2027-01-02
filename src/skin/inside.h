// Inside File Explorer: its scroll bars, column headings and status bar in the skin's look. Part of skindll.cpp, and runs on the thread of one folder window.
// Scroll bars are drawn and worked here from start to finish. Headings and the status bar are Explorer asking Windows' theme for a picture, so the few places its parts
// keep the address of that call are pointed here instead, and put back when the last skinned window is gone. On any other thread (the desktop, the taskbar) those calls go straight on.
#pragma once
#include <uxtheme.h>
#include <delayimp.h>
#include <initializer_list>
#define PSAPI_VERSION 2
#include <psapi.h>

struct Bar { HWND h; bool ctl, busy, vert, over, dead; int deep; int hot, down, inside, grab, from, at; };          // deep: how many calls are using it, as in Win. ctl: a scroll bar of its own, or else the ones at a window's edge. hot, down: 1 and 5 the arrows, 2 and 4 beside what slides, 3 that itself. vert: which of the two hot and down are about
struct Inside { HWND top; Look* look; HHOOK born; Bar* bars[64]; bool all; int users, dpi; HWND plates[64], bar; HMENU menus[32]; };       // all: an ordinary program, with every control drawn (controls.h). users: how many of its windows want that. plates: what is behind the controls
static thread_local Inside* in; static LONG insides; static UINT mIn;
typedef HRESULT(WINAPI* ThemeBg)(HTHEME, HDC, int, int, LPCRECT, LPCRECT); typedef HRESULT(WINAPI* ThemeBgEx)(HTHEME, HDC, int, int, LPCRECT, const DTBGOPTS*); typedef HRESULT(WINAPI* ThemeClass)(HTHEME, LPWSTR, int); 
static ThemeBg themeBg; static ThemeBgEx themeBgEx; static ThemeClass themeClass;
typedef HRESULT(WINAPI* ThemeText)(HTHEME, HDC, int, int, LPCWSTR, int, DWORD, DWORD, LPCRECT); typedef HRESULT(WINAPI* ThemeTextEx)(HTHEME, HDC, int, int, LPCWSTR, int, DWORD, LPRECT, const DTTOPTS*); static ThemeText themeText; static ThemeTextEx themeTextEx; static BOOL(WINAPI* IsThemeDialogTextureEnabledP)(HWND); static HRESULT(WINAPI* themeParent)(HWND, HDC, const RECT*); static HRESULT WINAPI ourParent(HWND, HDC, const RECT*);
static bool controlPart(const WCHAR* n, HDC dc, int part, int state, const RECT& r, const RECT* clip); static void takePlate(HWND h); static HRESULT WINAPI ourText(HTHEME, HDC, int, int, LPCWSTR, int, DWORD, DWORD, LPCRECT); static HRESULT WINAPI ourTextEx(HTHEME, HDC, int, int, LPCWSTR, int, DWORD, LPRECT, const DTTOPTS*); static DWORD WINAPI ourColour(int); static HBRUSH WINAPI ourBrush(int);
static bool dark(const WCHAR* c) { return !_wcsnicmp(c, L"DarkMode", 8) || !_wcsnicmp(c, L"ImmersiveStart", 14); }       // asked for by a program that is dark now: ours would be white boxes in it
struct Slot { void** at; void* was; void* now; }; static Slot slots[512]; static int slotCount;

// ---- drawing ----
static const SkinIn* inScale(int dpi) { const SkinData* d = in->look->d; return &(in->all ? d->plainIn : d->in)[skinScale(d, dpi) - d->scale]; }
template<class F> static void onto(HDC dc, const RECT& r, const RECT* clip, F f) {        // the skin's pixels, by way of a picture of our own. f must not run anybody else's code
    RECT c = r, q; if (clip && !IntersectRect(&c, &r, clip)) return; if (GetClipBox(dc, &q) != ERROR && !IntersectRect(&c, &c, &q)) return; int w = c.right - c.left, h = c.bottom - c.top; if (w < 1 || h < 1 || w > 16000 || h > 16000) return;
    BITMAPINFO i{ { sizeof(BITMAPINFOHEADER), w, -h, 1, 32 } }; void* px = 0; HDC m = CreateCompatibleDC(dc); HBITMAP b = m ? CreateDIBSection(m, &i, 0, &px, 0, 0) : 0; if (b) { HGDIOBJ o = SelectObject(m, b); for (int n = 0; n < w * h; n++) ((UINT32*)px)[n] = 0xFF000000; f(SkinStrip{ (UINT32*)px, c, m }); GdiFlush(); BitBlt(dc, c.left, c.top, w, h, m, 0, 0, SRCCOPY); SelectObject(m, o); DeleteObject(b); } if (m) DeleteDC(m);
}
struct Slide { RECT r; bool vert, on; int len, btn, a, b, room, span; SCROLLINFO s; };              // len: along it. a to b: what slides. room: how far it can go, for span steps
static bool slideOf(const Bar* b, bool vert, Slide& o) {           // r is in the control, or from the corner of the window
    o = {}; o.vert = vert; o.s.cbSize = sizeof o.s; o.s.fMask = SIF_ALL; if (b->ctl) { GetClientRect(b->h, &o.r); if (!SendMessage(b->h, SBM_GETSCROLLINFO, 0, (LPARAM)&o.s)) return false; o.on = IsWindowEnabled(b->h) != 0; }
    else { SCROLLBARINFO i{ sizeof i }; RECT w; if (!(GetWindowLong(b->h, GWL_STYLE) & (vert ? WS_VSCROLL : WS_HSCROLL)) || !GetScrollBarInfo(b->h, vert ? OBJID_VSCROLL : OBJID_HSCROLL, &i) || i.rgstate[0] & (STATE_SYSTEM_INVISIBLE | STATE_SYSTEM_OFFSCREEN) || !GetWindowRect(b->h, &w)) return false; o.r = i.rcScrollBar; OffsetRect(&o.r, -w.left, -w.top); o.on = !(i.rgstate[0] & STATE_SYSTEM_UNAVAILABLE); if (!GetScrollInfo(b->h, vert ? SB_VERT : SB_HORZ, &o.s)) return false;
        RECT c; GetClientRect(b->h, &c); MapWindowPoints(b->h, 0, (POINT*)&c, 2); OffsetRect(&c, -w.left, -w.top); int gap = vert ? w.right - w.left - c.right - c.left : w.bottom - w.top - c.bottom - c.top, due = GetSystemMetricsForDpi(vert ? SM_CXVSCROLL : SM_CYHSCROLL, GetDpiForWindow(b->h)); if (gap > due / 2 && gap < due * 2 && !(GetWindowLong(b->h, GWL_EXSTYLE) & WS_EX_LEFTSCROLLBAR)) { if (vert) o.r = { c.right, c.top, c.right + gap, c.bottom }; else o.r = { c.left, c.bottom, c.right, c.bottom + gap }; } }       // Windows can answer with the width from before the screen's scaling changed, which cut the bar off
    int dpi = GetDpiForWindow(b->h); o.len = vert ? o.r.bottom - o.r.top : o.r.right - o.r.left; int wide = vert ? o.r.right - o.r.left : o.r.bottom - o.r.top; if (o.len < 1 || wide < 1) return false; o.btn = GetSystemMetricsForDpi(vert ? SM_CYVSCROLL : SM_CXHSCROLL, dpi); if (o.btn > o.len / 2) o.btn = o.len / 2;
    INT64 all = (INT64)o.s.nMax - o.s.nMin + 1, page = o.s.nPage; int track = o.len - 2 * o.btn; o.span = (int)max((LONG)0, (LONG)(all - (page > 0 ? page : 1))); if (all < 1 || page >= all || o.span < 1) o.on = false; int z = page > 0 ? (int)(track * page / (all < 1 ? 1 : all)) : wide, least = 17 * dpi / 96; if (z < least) z = least; if (!o.on || z > track) { o.a = o.b = 0; return true; }
    o.room = track - z; int p = b->down == 3 && b->vert == vert ? b->at : o.s.nPos; if (p < o.s.nMin) p = o.s.nMin; if (p > o.s.nMin + o.span) p = o.s.nMin + o.span; o.a = o.btn + (int)((INT64)o.room * (p - o.s.nMin) / o.span); o.b = o.a + z; return true;
}
static int partAt(const Slide& s, POINT p) { if (!PtInRect(&s.r, p)) return 0; int q = s.vert ? p.y - s.r.top : p.x - s.r.left; return q < s.btn ? 1 : q >= s.len - s.btn ? 5 : s.b <= s.a ? 0 : q < s.a ? 2 : q < s.b ? 3 : 4; }
static void drawSlide(HDC dc, const Bar* b, const Slide& s) {
    const SkinIn* k = inScale(GetDpiForWindow(b->h)); const SkinData* d = in->look->d; int v = s.vert ? 0 : 1; bool mine = b->vert == s.vert; auto st = [&](int part) { return !s.on ? 3 : mine && b->down == part ? part == 3 || b->inside == part ? 2 : 0 : mine && !b->down && b->hot == part ? 1 : 0; };
    onto(dc, s.r, 0, [&](const SkinStrip& c) { auto to = [&](int a, int z) { return s.vert ? RECT{ s.r.left, s.r.top + a, s.r.right, s.r.top + z } : RECT{ s.r.left + a, s.r.top, s.r.left + z, s.r.bottom }; }; skinBlit(c, d, k->track[v], s.r); skinBlit(c, d, k->push[2 * v][st(1)], to(0, s.btn)); skinBlit(c, d, k->push[2 * v + 1][st(5)], to(s.len - s.btn, s.len)); if (s.b <= s.a) return; RECT t = to(s.a, s.b); skinBlit(c, d, k->thumb[v][st(3)], t); const SkinPart& g = k->grip[v]; if (s.b - s.a > 2 * (s.vert ? g.h : g.w)) { int x = (t.left + t.right - g.w) / 2, y = (t.top + t.bottom - g.h) / 2; skinBlit(c, d, g, { x, y, x + g.w, y + g.h }); } });
}
static void drawBar(Bar* b, HDC dc = 0) {
    if (!in || b->dead || b->busy || !IsWindowVisible(b->h)) return; b->busy = true; Slide s; HDC w = dc ? dc : b->ctl ? GetDC(b->h) : GetWindowDC(b->h); if (w) { if (b->ctl) { if (slideOf(b, !!(GetWindowLong(b->h, GWL_STYLE) & SBS_VERT), s)) drawSlide(w, b, s); } else { Slide z; bool one = slideOf(b, true, s), two = slideOf(b, false, z); if (one) drawSlide(w, b, s); if (two) drawSlide(w, b, z); if (one && two) { UINT32 f = in->look->d->wallAt ? in->look->d->night && !in->all ? 0x2B2B2B : 0xF0F0F0 : in->all && in->look->d->night ? in->look->d->plainFace : in->look->d->face; onto(w, { s.r.left, z.r.top, s.r.right, z.r.bottom }, 0, [&](const SkinStrip& c) { for (int n = (c.r.right - c.r.left) * (c.r.bottom - c.r.top); n-- > 0;) c.px[n] = 0xFF000000 | f; }); } } if (!dc) ReleaseDC(b->h, w); } b->busy = false;
}

// ---- working a scroll bar ----
static void tell(Bar* b, int code, int pos = 0) { SendMessage(b->ctl ? GetParent(b->h) : b->h, b->vert ? WM_VSCROLL : WM_HSCROLL, MAKEWPARAM(code, pos), b->ctl ? (LPARAM)b->h : 0); }
static POINT pointIn(const Bar* b) { DWORD m = GetMessagePos(); POINT p{ GET_X_LPARAM(m), GET_Y_LPARAM(m) }; if (b->ctl) ScreenToClient(b->h, &p); else { RECT w; GetWindowRect(b->h, &w); p.x -= w.left; p.y -= w.top; } return p; }
static void step(Bar* b) { static const int codes[6] = { 0, SB_LINEUP, SB_PAGEUP, 0, SB_PAGEDOWN, SB_LINEDOWN }; if (b->down && b->down != 3 && b->inside == b->down) tell(b, codes[b->down]); }
static const UINT_PTR T_AGAIN = 0x5D0C;
static bool press(Bar* b, bool vert) {
    Slide s; POINT p = pointIn(b); if (!slideOf(b, vert, s)) return false; int q = partAt(s, p); if (!q || !s.on) return true; HWND h = b->h; b->vert = vert; b->hot = b->down = b->inside = q; b->at = b->from = s.s.nPos; b->grab = (vert ? p.y - s.r.top : p.x - s.r.left) - s.a; SetCapture(h); if (q != 3) SetTimer(h, T_AGAIN, 300, 0); drawBar(b); step(b); return true;
}
static void drag(Bar* b) {
    Slide s; POINT p = pointIn(b); if (!slideOf(b, b->vert, s)) return; if (b->down != 3) { int q = partAt(s, p); if (q != b->inside) { b->inside = q; drawBar(b); } return; } int far_ = 150 * (int)GetDpiForWindow(b->h) / 96, off = b->vert ? p.x < s.r.left - far_ || p.x > s.r.right + far_ : p.y < s.r.top - far_ || p.y > s.r.bottom + far_, to = b->from;
    if (!off && s.room > 0) { INT64 a = (INT64)(b->vert ? p.y - s.r.top : p.x - s.r.left) - b->grab - s.btn; if (a < 0) a = 0; if (a > s.room) a = s.room; to = s.s.nMin + (int)((a * s.span + s.room / 2) / s.room); } if (to == b->at) return; b->at = to; drawBar(b); tell(b, SB_THUMBTRACK, to);
}
static void letGo(Bar* b, bool done) { int q = b->down, at = b->at; if (!q) return; KillTimer(b->h, T_AGAIN); HWND h = b->h; b->down = b->inside = 0; if (GetCapture() == h) ReleaseCapture(); if (q == 3 && done) tell(b, SB_THUMBPOSITION, at); if (b->dead) return; tell(b, SB_ENDSCROLL); drawBar(b); }
static void leaveBar(Bar* b); static LRESULT CALLBACK barProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
static LRESULT barDo(Bar* b, HWND h, UINT m, WPARAM w, LPARAM l) {
    if (!in || b->dead) return DefSubclassProc(h, m, w, l); auto look = [&](bool vert) { Slide s; int q = slideOf(b, vert, s) ? partAt(s, pointIn(b)) : 0; if (q != b->hot || vert != b->vert) { b->hot = q; b->vert = vert; drawBar(b); } if (!b->over) { TRACKMOUSEEVENT t{ sizeof t, (DWORD)(b->ctl ? TME_LEAVE : TME_LEAVE | TME_NONCLIENT), h }; b->over = TrackMouseEvent(&t) != 0; } };
    if (m == WM_NCDESTROY) { leaveBar(b); return DefSubclassProc(h, m, w, l); } if (b->down) switch (m) { case WM_MOUSEMOVE: drag(b); return 0; case WM_LBUTTONUP: letGo(b, true); return 0; case WM_CAPTURECHANGED: letGo(b, false); break; case WM_CANCELMODE: letGo(b, false); break; case WM_TIMER: if (w == T_AGAIN) { SetTimer(h, T_AGAIN, 50, 0); drag(b); if (!b->dead) step(b); return 0; } break; }
    if (b->ctl) switch (m) {
    case WM_PAINT: { PAINTSTRUCT p; if (HDC dc = BeginPaint(h, &p)) { drawBar(b, dc); EndPaint(h, &p); } return 0; }
    case WM_PRINTCLIENT: drawBar(b, (HDC)w); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: press(b, !!(GetWindowLong(h, GWL_STYLE) & SBS_VERT)); return 0;
    case WM_MOUSEMOVE: look(!!(GetWindowLong(h, GWL_STYLE) & SBS_VERT)); return 0;
    case WM_MOUSELEAVE: b->over = false; if (b->hot) { b->hot = 0; drawBar(b); } return 0;
    case SBM_SETSCROLLINFO: { LRESULT r = DefSubclassProc(h, m, FALSE, l); drawBar(b); return r; }
    case SBM_SETPOS: { LRESULT r = DefSubclassProc(h, m, w, FALSE); drawBar(b); return r; }
    case SBM_SETRANGE: case SBM_SETRANGEREDRAW: { LRESULT r = DefSubclassProc(h, SBM_SETRANGE, w, l); drawBar(b); return r; }
    case SBM_GETSCROLLINFO: { LRESULT r = DefSubclassProc(h, m, w, l); auto* s = (SCROLLINFO*)l; if (b->down == 3 && s && s->fMask & SIF_TRACKPOS) s->nTrackPos = b->at; return r; }
    case SBM_ENABLE_ARROWS: case WM_ENABLE: { LRESULT r = DefSubclassProc(h, m, w, l); InvalidateRect(h, 0, FALSE); return r; }
    } else switch (m) {
    case WM_NCPAINT: { RECT r; GetWindowRect(h, &r); HRGN a = CreateRectRgnIndirect(&r); if (w > 1) CombineRgn(a, (HRGN)w, 0, RGN_COPY); for (bool v : { true, false }) { Slide s; if (slideOf(b, v, s)) { HRGN c = CreateRectRgn(s.r.left + r.left, s.r.top + r.top, s.r.right + r.left, s.r.bottom + r.top); CombineRgn(a, a, c, RGN_DIFF); DeleteObject(c); } } DefSubclassProc(h, m, (WPARAM)a, l); DeleteObject(a); drawBar(b); return 0; }
    case WM_NCLBUTTONDOWN: case WM_NCLBUTTONDBLCLK: if ((w == HTVSCROLL || w == HTHSCROLL) && press(b, w == HTVSCROLL)) return 0; break;
    case WM_NCMOUSEMOVE: if (w == HTVSCROLL || w == HTHSCROLL) { look(w == HTVSCROLL); return 0; } if (b->hot) { b->hot = 0; drawBar(b); } break;
    case WM_NCMOUSELEAVE: b->over = false; if (b->hot) { b->hot = 0; drawBar(b); } return 0;
    }
    return DefSubclassProc(h, m, w, l);
}
static LRESULT CALLBACK barProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR ref) { Bar* b = (Bar*)ref; b->deep++; LRESULT r = barDo(b, h, m, w, l); if (!--b->deep && b->dead) HeapFree(GetProcessHeap(), 0, b); return r; }
static Bar* barOf(HWND h) { if (in) for (auto* b : in->bars) if (b && b->h == h) return b; return 0; }
static void leaveBar(Bar* b) { if (in) for (auto*& k : in->bars) if (k == b) k = 0; if (b->down) { KillTimer(b->h, T_AGAIN); b->down = 0; if (GetCapture() == b->h) ReleaseCapture(); } RemoveWindowSubclass(b->h, barProc, 0x5D0D); b->dead = true; if (!b->deep) HeapFree(GetProcessHeap(), 0, b); }
static void takeBar(HWND h) {
    WCHAR c[32] = L""; if (!in || barOf(h) || GetWindowThreadProcessId(h, 0) != GetCurrentThreadId() || !GetClassName(h, c, 32) || GetWindowLong(h, GWL_EXSTYLE) & WS_EX_LAYOUTRTL) return; bool ctl = !lstrcmpi(c, L"ScrollBar"); bool own = in->all && (!lstrcmpi(c, L"Edit") || !lstrcmpi(c, L"ListBox") || !lstrcmpi(c, L"ComboLBox")) && (HMODULE)GetClassLongPtr(h, GCLP_HMODULE) != GetModuleHandle(L"user32.dll");        // the older ones move their own without asking
    if (!ctl && !own && lstrcmpi(c, L"SysTreeView32") && lstrcmpi(c, L"SysListView32") || ctl && GetWindowLong(h, GWL_STYLE) & (SBS_SIZEBOX | SBS_SIZEGRIP)) return;
    for (auto*& k : in->bars) if (!k) { Bar* b = (Bar*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Bar)); if (!b) return; b->h = h; b->ctl = ctl; if (!SetWindowSubclass(h, barProc, 0x5D0D, (DWORD_PTR)b)) { HeapFree(GetProcessHeap(), 0, b); return; } k = b; return; }
}
static LRESULT CALLBACK born(int c, WPARAM w, LPARAM l) { if (c == HCBT_CREATEWND) { takeBar((HWND)w); takePlate((HWND)w); } return CallNextHookEx(0, c, w, l); }

// ---- what Explorer asks Windows' theme for ----
static bool themed(HTHEME t, HDC dc, int part, int state, LPCRECT r, LPCRECT clip) {
    if (!in || !r || !themeClass) return false; WCHAR c[64] = L""; if (FAILED(themeClass(t, c, 64))) return false; const WCHAR* n = c; for (const WCHAR* p = c; *p; p++) if (p[0] == ':' && p[1] == ':') n = p + 2; if (in->all && dark(c)) return false; int dpi = in->all ? in->dpi : GetDpiForWindow(in->top); const SkinData* d = in->look->d; const SkinIn* k = inScale(dpi);
    if (!lstrcmpi(n, L"Header") && part <= 3) { int s = part ? (state < 1 ? 0 : (state - 1) % 3) : 0; onto(dc, *r, clip, [&](const SkinStrip& q) { RECT z = *r; if (!part) z.right += k->head[0].w; skinBlit(q, d, k->head[s], z); }); return true; }
    return in->all && controlPart(n, dc, part, state, *r, clip);
}
static HRESULT WINAPI ourBg(HTHEME t, HDC dc, int p, int s, LPCRECT r, LPCRECT c) { return themed(t, dc, p, s, r, c) ? S_OK : themeBg(t, dc, p, s, r, c); }
static HRESULT WINAPI ourBgEx(HTHEME t, HDC dc, int p, int s, LPCRECT r, const DTBGOPTS* o) { return !(o && o->dwFlags & DTBG_COMPUTINGREGION) && themed(t, dc, p, s, r, o && o->dwFlags & DTBG_CLIPRECT ? &o->rcClip : 0) ? S_OK : themeBgEx(t, dc, p, s, r, o); }
static int WINAPI ourFill(HDC dc, const RECT* r, HBRUSH b) {        // the status bar is only a plain strip along the bottom of the folder window
    if (in && !in->all && r && r->top > 60 && r->right > r->left) { int dpi = GetDpiForWindow(in->top), h = r->bottom - r->top; if (h >= 16 * dpi / 96 && h <= 40 * dpi / 96) for (HWND t = 0; (t = FindWindowEx(in->top, t, L"ShellTabWindowClass", 0)) != 0;) { RECT c; if (IsWindowVisible(t) && GetClientRect(t, &c) && c.right >= r->right && c.bottom == r->bottom) { const SkinIn* k = inScale(dpi); const SkinData* d = in->look->d; onto(dc, *r, 0, [&](const SkinStrip& q) { skinBlit(q, d, k->foot, *r); }); return 1; } } }
    return FillRect(dc, r, b);
}
static int WINAPI ourScroll(HWND h, int bar, LPCSCROLLINFO s, BOOL draw) {       // a window's own scroll bars are moved this way, which would draw Windows' over ours
    Bar* b = bar != SB_CTL && draw ? barOf(h) : 0; if (!b) return SetScrollInfo(h, bar, s, draw); LONG was = GetWindowLong(h, GWL_STYLE); int r = SetScrollInfo(h, bar, s, FALSE); if ((was ^ GetWindowLong(h, GWL_STYLE)) & (WS_VSCROLL | WS_HSCROLL)) SetWindowPos(h, 0, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_FRAMECHANGED); if (b = barOf(h)) drawBar(b); return r;
}
static BOOL WINAPI ourScrollAt(HWND h, int bar, LPSCROLLINFO s) { BOOL r = GetScrollInfo(h, bar, s); Bar* b = r && bar != SB_CTL && s->fMask & SIF_TRACKPOS ? barOf(h) : 0; if (b && b->down == 3 && b->vert == (bar == SB_VERT)) s->nTrackPos = b->at; return r; }        // Windows doesn't know one is being dragged
static bool opened(void** at, DWORD& o) { MEMORY_BASIC_INFORMATION b; return VirtualQuery(at, &b, sizeof b) && b.State == MEM_COMMIT && b.Type == MEM_IMAGE && VirtualProtect(at, sizeof *at, b.Protect & 0xF0 ? PAGE_EXECUTE_READWRITE : PAGE_READWRITE, &o); }      // some old programs keep code on the same page, which has to stay runnable meanwhile
static void point(void** at, void* to) { if (slotCount >= 512 || *at == to) return; DWORD o; if (!opened(at, o)) return; slots[slotCount++] = { at, InterlockedExchangePointer(at, to), to }; VirtualProtect(at, sizeof *at, o, &o); }
static void* swapFor(bool dui, const char* dll, const char* name, WORD ord) { if (!lstrcmpiA(dll, "uxtheme.dll")) return name ? !lstrcmpA(name, "DrawThemeBackground") ? (void*)ourBg : !lstrcmpA(name, "DrawThemeBackgroundEx") ? (void*)ourBgEx : !themeText || !themeTextEx || !themeParent ? 0 : !lstrcmpA(name, "DrawThemeParentBackground") ? (void*)ourParent : !lstrcmpA(name, "DrawThemeText") ? (void*)ourText : !lstrcmpA(name, "DrawThemeTextEx") ? (void*)ourTextEx : 0 : ord == 47 ? (void*)ourBgEx : 0; return !name || lstrcmpiA(dll, "user32.dll") ? 0 : !lstrcmpA(name, "SetScrollInfo") ? (void*)ourScroll : !lstrcmpA(name, "GetScrollInfo") ? (void*)ourScrollAt : !lstrcmpA(name, "GetSysColor") ? (void*)ourColour : !lstrcmpA(name, "GetSysColorBrush") ? (void*)ourBrush : dui && !lstrcmpA(name, "FillRect") ? (void*)ourFill : 0; }
static void redirect(HMODULE m, bool dui) {          // both kinds of list a module keeps of what it calls in others
    BYTE* b = (BYTE*)m; if (!b) return; auto* nt = (IMAGE_NT_HEADERS*)(b + ((IMAGE_DOS_HEADER*)b)->e_lfanew); auto& dir = nt->OptionalHeader.DataDirectory; DWORD size = nt->OptionalHeader.SizeOfImage; auto each = [&](const char* dll, DWORD names, DWORD at) { if (!names || !at || names >= size || at >= size) return; auto* n = (IMAGE_THUNK_DATA*)(b + names); auto** a = (void**)(b + at); for (; n->u1.AddressOfData; n++, a++) { bool o = IMAGE_SNAP_BY_ORDINAL(n->u1.Ordinal); if (!o && n->u1.AddressOfData >= size) return; if (void* to = swapFor(dui, dll, o ? 0 : (const char*)((IMAGE_IMPORT_BY_NAME*)(b + n->u1.AddressOfData))->Name, o ? (WORD)IMAGE_ORDINAL(n->u1.Ordinal) : 0)) point(a, to); } };
    if (DWORD v = dir[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress) for (auto* i = (IMAGE_IMPORT_DESCRIPTOR*)(b + v); i->Name && i->Name < size; i++) each((const char*)(b + i->Name), i->OriginalFirstThunk, i->FirstThunk);
    if (DWORD v = dir[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT].VirtualAddress) for (auto* i = (IMAGE_DELAYLOAD_DESCRIPTOR*)(b + v); i->DllNameRVA && i->DllNameRVA < size; i++) if (i->Attributes.RvaBased) each((const char*)(b + i->DllNameRVA), i->ImportNameTableRVA, i->ImportAddressTableRVA);
}
static bool wanted(HMODULE m, const WCHAR* n) {       // which parts of the program ask on behalf of its controls
    for (auto* w : { L"dui70.dll", L"ExplorerFrame.dll", L"comctl32.dll", L"shell32.dll" }) if (!lstrcmpi(n, w)) return true; if (!in || !in->all) return false; if (m == GetModuleHandle(0) || !lstrcmpi(n, L"comdlg32.dll")) return true; int z = lstrlen(n); return z > 4 && !lstrcmpi(n + z - 4, L".cpl") || !_wcsnicmp(n, L"mfc", 3);
}
static void redirects(bool on) {        // each part is only changed once, however many threads want it
    AcquireSRWLockExclusive(&lock); if (on) { insides++; static HMODULE m[1024]; DWORD n = 0; if (K32EnumProcessModules(GetCurrentProcess(), m, sizeof m, &n)) for (DWORD i = 0; i < n / sizeof *m && i < 1024; i++) { WCHAR p[MAX_PATH]; DWORD z = GetModuleFileName(m[i], p, MAX_PATH); while (z && p[z - 1] != L'\\') z--; if (wanted(m[i], p + z)) redirect(m[i], !lstrcmpi(p + z, L"dui70.dll")); } }
    else if (!--insides) { for (int i = slotCount; i-- > 0;) { Slot& s = slots[i]; DWORD o; if (opened(s.at, o)) { InterlockedCompareExchangePointer(s.at, s.was, s.now); VirtualProtect(s.at, sizeof *s.at, o, &o); } } slotCount = 0; } ReleaseSRWLockExclusive(&lock);       // a part may have been unloaded since
}
static bool themeCalls() {
    HMODULE u = GetModuleHandle(L"uxtheme.dll"); if (!u) return false; themeBg = (ThemeBg)GetProcAddress(u, "DrawThemeBackground"); themeBgEx = (ThemeBgEx)GetProcAddress(u, "DrawThemeBackgroundEx"); if (!themeBgEx) themeBgEx = (ThemeBgEx)GetProcAddress(u, (LPCSTR)47); themeClass = (ThemeClass)GetProcAddress(u, (LPCSTR)74); themeText = (ThemeText)GetProcAddress(u, "DrawThemeText"); themeTextEx = (ThemeTextEx)GetProcAddress(u, "DrawThemeTextEx"); themeParent = (HRESULT(WINAPI*)(HWND, HDC, const RECT*))GetProcAddress(u, "DrawThemeParentBackground"); IsThemeDialogTextureEnabledP = (BOOL(WINAPI*)(HWND))GetProcAddress(u, "IsThemeDialogTextureEnabled"); return themeBg && themeBgEx;
}

// ---- in and out ----
static void repaint(HWND h) { RedrawWindow(GetAncestor(h, GA_ROOT), 0, 0, RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN); }
static LRESULT CALLBACK topProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR);
static void leaveIn(bool dying) {
    Inside* i = in; if (!i || i->all) return; if (i->born) UnhookWindowsHookEx(i->born); for (auto* b : i->bars) if (b) leaveBar(b); in = 0; redirects(false); RemoveWindowSubclass(i->top, topProc, 0x5D0E); RemoveProp(i->top, SKIN_IN_PROP); listed(i->top, false); dropLook(i->look); if (!dying) repaint(i->top); HeapFree(GetProcessHeap(), 0, i);
}
static LRESULT CALLBACK topProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (in && in->top == h) { if (m == mOff) { leaveIn(false); return 1; } if (m == mIn) { UINT32 gen = (UINT32)l; if (in->look->dock == (DWORD)w && in->look->gen == gen) return 1; if (watchDock((DWORD)w)) if (Look* k = takeLook((DWORD)w, gen)) { Look* was = in->look; in->look = k; dropLook(was); SetProp(h, SKIN_IN_PROP, (HANDLE)(UINT_PTR)gen); repaint(h); } return 1; } if (m == WM_NCDESTROY) leaveIn(true); }
    return DefSubclassProc(h, m, w, l);
}
static void enterIn(HWND h, DWORD pid, UINT32 gen) {
    if (in) return; if (!pinned) { HMODULE q; pinned = GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN, (LPCWSTR)topProc, &q) != 0; if (!pinned) return; } if (!themeCalls()) return;
    if (!watchDock(pid)) return; Look* k = takeLook(pid, gen); if (!k) return; Inside* i = (Inside*)HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, sizeof(Inside)); if (!i || !listed(h, true)) { if (i) HeapFree(GetProcessHeap(), 0, i); dropLook(k); return; } i->top = h; i->look = k; if (!SetWindowSubclass(h, topProc, 0x5D0E, 0)) { listed(h, false); dropLook(k); HeapFree(GetProcessHeap(), 0, i); return; }
    in = i; redirects(true); SetProp(h, SKIN_IN_PROP, (HANDLE)(UINT_PTR)gen); i->born = SetWindowsHookEx(WH_CBT, born, 0, GetCurrentThreadId()); EnumChildWindows(GetAncestor(h, GA_ROOT), [](HWND c, LPARAM) -> BOOL { takeBar(c); return TRUE; }, 0); repaint(h);
}
