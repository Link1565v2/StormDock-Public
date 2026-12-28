// The skinned taskbar: a bar of ours exactly where Windows' own is, on every screen that has one. Windows' taskbar is hidden meanwhile, because it
// comes in front of everything when Start opens. Whichever part of StormDock is left puts it back (skinTrayBack). Part of the 64-bit helper, drawn with the same pictures as the frames.
#pragma once
#include "wrap.h"
#include <string>
#include <vector>
#include <memory>

namespace bar {
enum { Z_NONE, Z_START, Z_MORE, Z_LANG, Z_STATUS, Z_CLOCK, Z_TASK = 100 }; enum { T_LIST = 1, T_CLOCK, T_ORDER, T_BACK };
struct Task { HWND h; HICON icon; bool mine, flash; std::wstring name; RECT r; };
struct Bar { HWND tray = 0, h = 0; RECT at{}; int dpi = 96, hot = 0, down = 0; bool main = false, over = false, shown = false, away = false, hid = false; int again = 0, room = 0; ULONGLONG since = 0, roomAt = 0; HWINEVENTHOOK ev = 0; const SkinData* fontFor = 0; HFONT font = 0, big = 0, signs = 0; std::vector<Task*> v; RECT start{}, more{}, lang{}, status{}, clock{}; };
static std::vector<std::unique_ptr<Bar>> bars; static std::vector<std::unique_ptr<Task>> tasks; static HWND front; static bool on; static UINT mShell, mMade; static HWND dockWnd;

static bool isTask(HWND h) {
    if (!IsWindowVisible(h)) return false; LONG x = GetWindowLong(h, GWL_EXSTYLE); if (!(x & WS_EX_APPWINDOW) && (x & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE) || GetWindow(h, GW_OWNER))) return false; WCHAR t[4]; return InternalGetWindowText(h, t, 4) > 0 && !wrap::cloaked(h);
}
static const SkinBar& parts(Bar& b) { int n = 0; for (int i = 1; i < SKIN_SCALES; i++) if (abs(wrap::look->scale[i].dpi - b.dpi) < abs(wrap::look->scale[n].dpi - b.dpi)) n = i; return wrap::look->bar[n]; }
static int px(Bar& b, int v) { return MulDiv(v, b.dpi, 96); }
static void keys(std::initializer_list<WORD> k) { INPUT i[8]{}; int n = 0; for (WORD v : k) { i[n].type = INPUT_KEYBOARD; i[n++].ki.wVk = v; } for (auto p = k.end(); p != k.begin();) { i[n].type = INPUT_KEYBOARD; i[n].ki.wVk = *--p; i[n++].ki.dwFlags = KEYEVENTF_KEYUP; } SendInput(n, i, sizeof(INPUT)); }

static void arrange(Bar& b) {
    // sh: a few px taller than the bar so the Start button's bottom bevel clips off the edge and the green meets the bar, like XP; the blit is clipped to the bar's height
    int W = b.at.right - b.at.left, H = b.at.bottom - b.at.top; auto& k = parts(b); int sh = H + px(b, 3), sw = k.start[0].w * sh / (k.start[0].h > 0 ? k.start[0].h : 1); b.start = { 0, 0, sw, sh }; int x = W - px(b, 8); auto take = [&](int w) { RECT r{ x - w, 0, x, H }; x -= w; return r; };
    b.clock = take(px(b, 74)); SYSTEM_POWER_STATUS p{}; bool bat = GetSystemPowerStatus(&p) && !(p.BatteryFlag & 128) && p.BatteryFlag != 255; b.status = b.main ? take(px(b, bat ? 72 : 50)) : RECT{}; b.lang = b.main && GetKeyboardLayoutList(0, 0) > 1 ? take(px(b, 32)) : RECT{}; b.more = b.main ? take(px(b, 24)) : RECT{}; x -= px(b, 10);
    b.v.clear(); HMONITOR m = MonitorFromWindow(b.tray, MONITOR_DEFAULTTONEAREST); for (auto& t : tasks) if (b.main || MonitorFromWindow(t->h, MONITOR_DEFAULTTONEAREST) == m) b.v.push_back(t.get());
    int l = sw + px(b, 8), n = (int)b.v.size(), rows = n * px(b, 120) > x - l && H >= px(b, 40) ? 2 : 1, per = n ? (n + rows - 1) / rows : 1, w = (x - l) / per, i = 0; if (w > px(b, 170)) w = px(b, 170); if (w < px(b, 26)) w = px(b, 26); int top = px(b, rows == 2 ? 2 : H > px(b, 40) ? 7 : H > px(b, 34) ? 3 : 4), h = (H - 2 * top + (rows == 1 && H <= px(b, 34) ? px(b, 1) : 0) - (rows - 1) * px(b, 2)) / rows;
    for (auto* t : b.v) { int c = i % per, y = top + i / per * (h + px(b, 2)); t->r = { l + c * w, y, l + (c + 1) * w - px(b, 3), y + h }; if (t->r.right > x) t->r = {}; i++; }
}
static int at(Bar& b, POINT p) { if (PtInRect(&b.start, p)) return Z_START; if (PtInRect(&b.more, p)) return Z_MORE; if (PtInRect(&b.lang, p)) return Z_LANG; if (PtInRect(&b.status, p)) return Z_STATUS; if (PtInRect(&b.clock, p)) return Z_CLOCK; for (size_t i = 0; i < b.v.size(); i++) if (PtInRect(&b.v[i]->r, p)) return Z_TASK + (int)i; return 0; }
static void paint(Bar& b) {
    auto* d = wrap::look; if (!d || !b.shown) return; arrange(b); auto& k = parts(b); int W = b.at.right - b.at.left, H = b.at.bottom - b.at.top; if (b.fontFor != d) { for (HFONT f : { b.font, b.big, b.signs }) if (f) DeleteObject(f); auto f = [&](const wchar_t* n, int s, int w) { return CreateFont(-px(b, s), 0, 0, 0, w, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, n); }; b.font = f(L"Tahoma", 11, 400); b.big = f(L"Tahoma", 11, 700); b.signs = f(L"Segoe Fluent Icons", 14, 400); b.fontFor = d; }
    HDC w = GetDC(b.h), m = w ? CreateCompatibleDC(w) : 0; if (!m) { if (w) ReleaseDC(b.h, w); return; } BITMAPINFO i{ { sizeof(BITMAPINFOHEADER), W, -H, 1, 32 } }; void* bits = 0; HBITMAP q = CreateDIBSection(m, &i, 0, &bits, 0, 0); if (!q) { DeleteDC(m); ReleaseDC(b.h, w); return; } HGDIOBJ o = SelectObject(m, q); SkinStrip c{ (UINT32*)bits, { 0, 0, W, H }, m };
    if (d->wallAt) skinWall(c, d, { b.at.left, b.at.top }); else for (int n = 0; n < W * H; n++) c.px[n] = 0xFF000000; skinBlit(c, d, k.back, { 0, 0, W, H }); int tl = b.main ? b.more.left : b.clock.left; skinBlit(c, d, k.tray, { tl - px(b, 4), 0, W, H }); skinBlit(c, d, k.start[b.hot == Z_START ? b.down == Z_START ? 2 : 1 : 0], b.start); int n = 0;
    for (auto* t : b.v) { bool act = t->h == front, hot = b.hot == Z_TASK + n; skinBlit(c, d, k.task[act ? 2 : t->flash ? 3 : hot ? 1 : 0], t->r); n++; }
    GdiFlush(); SetBkMode(m, TRANSPARENT); auto say = [&](const std::wstring& s, RECT r, HFONT f, UINT how, UINT32 col) { bool sh = col == 0xFFFFFF; SelectObject(m, f); how |= DT_NOPREFIX | DT_SINGLELINE | DT_VCENTER; if (sh) { RECT z = r; OffsetRect(&z, 1, 1); SetTextColor(m, 0); DrawText(m, s.c_str(), (int)s.size(), &z, how); } SetTextColor(m, wrap::cref(col)); DrawText(m, s.c_str(), (int)s.size(), &r, how); }; bool dark = d->barText[1] != 0xFFFFFF;
    for (auto* t : b.v) { if (t->r.right <= t->r.left) continue; RECT r = t->r; bool act = t->h == front; int z = px(b, 16), u = act ? 1 : 0; if (t->icon) DrawIconEx(m, r.left + px(b, 6) + u, (r.top + r.bottom - z) / 2 + u, t->icon, z, z, 0, 0, DI_NORMAL); r.left += px(b, 6) + z + px(b, 5); r.right -= px(b, 5); OffsetRect(&r, u, u); if (r.right - r.left > px(b, 12)) say(t->name, r, act ? b.big : b.font, DT_LEFT | DT_END_ELLIPSIS, d->barText[act ? 2 : 0]); }
    WCHAR s[80], e[80]; GetTimeFormatEx(0, TIME_NOSECONDS, 0, 0, s, 80); GetDateFormatEx(0, DATE_SHORTDATE, 0, 0, e, 80, 0); RECT r = b.clock; if (H >= px(b, 38)) { RECT a = r; a.bottom = r.top + H / 2 + px(b, 2); a.top += px(b, 6); say(s, a, b.font, DT_CENTER, d->barText[1]); a = r; a.top = H / 2 - px(b, 2); a.bottom -= px(b, 6); say(e, a, b.font, DT_CENTER, d->barText[1]); } else say(s, r, b.font, DT_CENTER, d->barText[1]);
    if (b.main) { auto lit = [&](int z) { return b.hot == z ? dark ? 0x505050u : 0xFFFFFFu : d->barText[1]; }; say(L"\uE70E", b.more, b.signs, DT_CENTER, lit(Z_MORE)); if (b.lang.right > b.lang.left) { HKL l = GetKeyboardLayout(GetWindowThreadProcessId(front, 0)); WCHAR q3[10] = L""; GetLocaleInfo(MAKELCID(LOWORD((UINT_PTR)l), 0), LOCALE_SISO639LANGNAME, q3, 10); CharUpper(q3); say(q3, b.lang, b.font, DT_CENTER, lit(Z_LANG)); }
        SYSTEM_POWER_STATUS p{}; std::wstring g = L"\uE839\uE767"; if (GetSystemPowerStatus(&p) && !(p.BatteryFlag & 128) && p.BatteryFlag != 255) { int lv = p.BatteryLifePercent > 100 ? 10 : p.BatteryLifePercent / 10; g += p.ACLineStatus == 1 ? lv > 9 ? L'\uE83E' : (WCHAR)(0xE85A + (lv > 8 ? 8 : lv)) : lv > 9 ? L'\uE83F' : (WCHAR)(0xE850 + lv); } int n2 = (int)g.size(), cw = (b.status.right - b.status.left) / n2; for (int z = 0; z < n2; z++) say(g.substr(z, 1), { b.status.left + z * cw, b.status.top, b.status.left + (z + 1) * cw, b.status.bottom }, b.signs, DT_CENTER, lit(Z_STATUS)); }
    GdiFlush(); for (int z = 0; z < W * H; z++) c.px[z] |= 0xFF000000; BitBlt(w, 0, 0, W, H, m, 0, 0, SRCCOPY); SelectObject(m, o); DeleteObject(q); DeleteDC(m); ReleaseDC(b.h, w);
}
static void all() { for (auto& b : bars) paint(*b); }
static bool above(Bar& b) { HWND k = b.h; while (k && k != b.tray) k = GetWindow(k, GW_HWNDNEXT); return k != 0; }
static void order(Bar& b) {        // over Windows' taskbar. While Start is open Windows may lift its own over everything; this one is back when Start closes
    if (!b.shown) return; if (b.hid) { if (!(GetWindowLong(b.h, GWL_EXSTYLE) & WS_EX_TOPMOST)) SetWindowPos(b.h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); return; } if (above(b)) return; const UINT fl = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOOWNERZORDER; HWND up = GetWindow(b.tray, GW_HWNDPREV); if (up && GetWindowLong(up, GWL_EXSTYLE) & WS_EX_TOPMOST) SetWindowPos(b.h, up, 0, 0, 0, 0, fl); if (!above(b)) SetWindowPos(b.h, HWND_TOPMOST, 0, 0, 0, 0, fl);
}
static bool slides() { APPBARDATA a{ sizeof a }; return (SHAppBarMessage(ABM_GETSTATE, &a) & ABS_AUTOHIDE) != 0; }
static bool filled(HMONITOR on, const RECT& m) {        // does the front window on this screen take all of it, as a film or a game does?
    for (HWND h = GetTopWindow(0); h; h = GetWindow(h, GW_HWNDNEXT)) {
        if (!IsWindowVisible(h) || IsIconic(h) || GetWindowLong(h, GWL_EXSTYLE) & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT) || MonitorFromWindow(h, MONITOR_DEFAULTTONULL) != on || wrap::cloaked(h)) continue; WCHAR c[64] = L""; GetClassName(h, c, 64); if (!wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW")) return false; if (!wcsncmp(c, L"StormDock", 9) || !wcsncmp(c, L"Shell_", 6) || !wcsncmp(c, L"Windows.UI.", 11) || !wcsncmp(c, L"Xaml", 4)) continue;
        RECT r; if (!GetWindowRect(h, &r) || r.right - r.left < 60 || r.bottom - r.top < 40) continue; return r.left <= m.left && r.top <= m.top && r.right >= m.right && r.bottom >= m.bottom && !(IsZoomed(h) && (GetWindowLong(h, GWL_STYLE) & WS_CAPTION) == WS_CAPTION);
    } return false;
}
static void conceal(Bar& b) {       // one that slides away by itself has to stay, or there'd be no telling when it is wanted
    if (slides()) return; if (b.hid && !IsWindowVisible(b.tray)) return; ULONGLONG n = GetTickCount64(); if (n - b.since > 10000) b.since = n, b.again = 0; if (++b.again > 12) { b.hid = false; skinTrayBack(b.tray); return; }        // something keeps showing it: leave it be, and lie over it
    if (!SetProp(b.tray, TRAY_PROP, (HANDLE)1)) return; b.hid = true; ShowWindowAsync(b.tray, SW_HIDE);
}
static void room(Bar& b) {         // the strip above a shorter bar goes to the windows; Explorer takes it back now and then
    int t = b.at.top; RECT r; if (!b.hid || !GetWindowRect(b.tray, &r) || t <= r.top) { skinRoom(b.tray, false); return; } MONITORINFO m{ sizeof m }; GetMonitorInfo(MonitorFromWindow(b.tray, MONITOR_DEFAULTTONEAREST), &m); if (m.rcWork.bottom == t) return; ULONGLONG n = GetTickCount64(); if (n - b.roomAt > 10000) b.roomAt = n, b.room = 0; if (++b.room > 12) return; skinRoom(b.tray, true, t);
}
static void place(Bar& b) {        // over the taskbar, wherever it is; away when it has slid off the screen or a program fills it
    if (b.hid && (b.away || slides())) { b.hid = false; skinTrayBack(b.tray); } HMONITOR on = MonitorFromWindow(b.tray, MONITOR_DEFAULTTONEAREST); RECT r, v{}; MONITORINFO m{ sizeof m }; bool ok = (b.hid || IsWindowVisible(b.tray)) && GetWindowRect(b.tray, &r) && GetMonitorInfo(on, &m) && IntersectRect(&v, &r, &m.rcMonitor) && v.bottom - v.top > (r.bottom - r.top) / 4 && r.right - r.left > r.bottom - r.top && !b.away && !filled(on, m.rcMonitor);
    if (!ok) { if (b.shown) { b.shown = false; ShowWindow(b.h, SW_HIDE); } return; } int dpi; wrap::screenOf(b.tray, dpi); int high = wrap::look ? MulDiv(wrap::look->barHigh, dpi, 96) : 0; if (high && b.again <= 12 && !slides() && high < r.bottom - r.top && r.bottom >= m.rcMonitor.bottom) r.top = r.bottom - high; if (b.shown && EqualRect(&r, &b.at) && dpi == b.dpi) { order(b); conceal(b); room(b); return; } if (dpi != b.dpi) b.fontFor = 0; b.dpi = dpi; b.at = r; bool was = b.shown; b.shown = true; SetWindowPos(b.h, 0, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE | (was ? 0 : SWP_SHOWWINDOW)); order(b); paint(b); conceal(b); room(b); if (dockWnd) PostMessage(dockWnd, WM_SKIN_ROOM, 0, 0);
}
static void list() {
    std::vector<HWND> v; EnumWindows([](HWND h, LPARAM l) -> BOOL { if (isTask(h)) ((std::vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&v); auto has = [&](HWND h) { for (HWND k : v) if (k == h) return true; return false; };
    for (size_t i = 0; i < tasks.size();) if (!has(tasks[i]->h)) { if (tasks[i]->mine) DestroyIcon(tasks[i]->icon); tasks.erase(tasks.begin() + i); } else i++;       // the rest keep their places
    for (auto k = v.rbegin(); k != v.rend(); ++k) { Task* t = 0; for (auto& q : tasks) if (q->h == *k) t = q.get(); if (!t) { tasks.push_back(std::make_unique<Task>()); t = tasks.back().get(); *t = {}; t->h = *k; } WCHAR n[260]; InternalGetWindowText(*k, n, 260); t->name = n; if (!t->icon || !t->mine) { bool my = t->mine; HICON ic = wrap::iconOf(*k, my, t->icon); t->icon = ic; t->mine = my; } }
    HWND g = GetForegroundWindow(), r = g ? GetAncestor(g, GA_ROOTOWNER) : 0; bool ours = false; for (auto& b : bars) ours |= g == b->h; if (!ours) front = r; for (auto& t : tasks) if (t->h == front) t->flash = false; all();
}
static void soon(int ms = 40) { if (!bars.empty()) SetTimer(bars[0]->h, T_LIST, ms, 0); }
static void clock(Bar& b) { SYSTEMTIME t; GetLocalTime(&t); SetTimer(b.h, T_CLOCK, (60 - t.wSecond) * 1000 + 100, 0); }
static void CALLBACK moved(HWINEVENTHOOK, DWORD, HWND h, LONG o, LONG, DWORD, DWORD) { if (o == OBJID_WINDOW) for (auto& b : bars) if (b->tray == h) { place(*b); return; } }
static void go(HWND h) { if (h == front && !IsIconic(h)) { PostMessage(h, WM_SYSCOMMAND, SC_MINIMIZE, 0); return; } if (IsIconic(h)) ShowWindowAsync(h, SW_RESTORE); HWND p = GetLastActivePopup(h); SetForegroundWindow(p && IsWindowVisible(p) ? p : h); }
static void remake();
static void menu(Bar& b) {
    HMENU m = CreatePopupMenu(); AppendMenu(m, 0, 1, L"Task Manager"); AppendMenu(m, 0, 2, L"Taskbar Settings"); AppendMenu(m, MF_SEPARATOR, 0, 0); AppendMenu(m, 0, 3, L"Show Windows' Taskbar For 15 Seconds"); AppendMenu(m, 0, 4, L"Stop Skinning The Taskbar"); POINT p; GetCursorPos(&p); SetForegroundWindow(b.h); HWND h = b.h; int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_BOTTOMALIGN, p.x, p.y, 0, h, 0); DestroyMenu(m);
    if (c == 1) ShellExecute(0, 0, L"taskmgr.exe", 0, 0, SW_SHOWNORMAL); else if (c == 2) ShellExecute(0, 0, L"ms-settings:taskbar", 0, 0, SW_SHOWNORMAL); else if (c == 3) { for (auto& k : bars) { k->away = true; place(*k); SetTimer(k->h, T_BACK, 15000, 0); } } else if (c == 4) PostMessage(dockWnd, WM_SKIN_NOBAR, 0, 0);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Bar* b = 0; for (auto& k : bars) if (k->h == h) b = k.get(); if (!b) return DefWindowProc(h, m, w, l); if (m == mMade && mMade) { remake(); return 0; } if (m == mShell && mShell) { if ((w & 0x7FFF) == 6 && w & 0x8000) for (auto& t : tasks) if (t->h == (HWND)l && t->h != front) t->flash = true; soon(); return 0; } POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) };
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_ERASEBKGND: return 1; case WM_PAINT: ValidateRect(h, 0); paint(*b); return 0; case WM_SETCURSOR: SetCursor(LoadCursor(0, IDC_ARROW)); return TRUE;
    case WM_TIMER: if (w == T_LIST) { KillTimer(h, w); list(); } else if (w == T_CLOCK) { clock(*b); paint(*b); } else if (w == T_ORDER) { KillTimer(h, w); place(*b); } else if (w == T_BACK) { KillTimer(h, w); b->away = false; place(*b); } return 0;
    case WM_SETTINGCHANGE: if (w == SPI_SETWORKAREA) SetTimer(h, T_ORDER, 150, 0); return 0; case WM_DISPLAYCHANGE: SetTimer(h, T_ORDER, 500, 0); return 0;
    case WM_APP + 1: if (w == ABN_FULLSCREENAPP) { place(*b); SetTimer(h, T_ORDER, 200, 0); } else if (w == ABN_STATECHANGE || w == ABN_POSCHANGED) SetTimer(h, T_ORDER, 200, 0); return 0;       // Windows says a program fills the screen, or the taskbar now slides away by itself
    case WM_MOUSEMOVE: { int z = at(*b, p); if (z != b->hot) { b->hot = z; paint(*b); } if (!b->over) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h }; b->over = TrackMouseEvent(&t) != 0; } return 0; }
    case WM_MOUSELEAVE: b->over = false; b->hot = 0; paint(*b); return 0; case WM_CAPTURECHANGED: b->down = 0; paint(*b); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: b->down = b->hot = at(*b, p); SetCapture(h); paint(*b); return 0;
    case WM_LBUTTONUP: { int z = at(*b, p), d = b->down; ReleaseCapture(); if (z != d) return 0; if (z == Z_START) keys({ VK_LWIN }); else if (z == Z_MORE) { keys({ VK_LWIN, 'B' }); Sleep(120); keys({ VK_RETURN }); } else if (z == Z_LANG) keys({ VK_LWIN, VK_SPACE }); else if (z == Z_STATUS) keys({ VK_LWIN, 'A' }); else if (z == Z_CLOCK) keys({ VK_LWIN, 'N' }); else if (z >= Z_TASK && z - Z_TASK < (int)b->v.size()) go(b->v[z - Z_TASK]->h); return 0; }
    case WM_MBUTTONUP: { int z = at(*b, p); if (z >= Z_TASK && z - Z_TASK < (int)b->v.size()) PostMessage(b->v[z - Z_TASK]->h, WM_SYSCOMMAND, SC_CLOSE, 0); return 0; }
    case WM_RBUTTONUP: { int z = at(*b, p); if (z == Z_START) { keys({ VK_LWIN, 'X' }); return 0; } if (z >= Z_TASK && z - Z_TASK < (int)b->v.size()) { HWND t = b->v[z - Z_TASK]->h; GetCursorPos(&p); SetForegroundWindow(t); PostMessage(t, 0x313, 0, MAKELPARAM(p.x, p.y)); } else menu(*b); return 0; }
    }
    return DefWindowProc(h, m, w, l);
}
static void stop() {
    for (auto& b : bars) { if (b->ev) UnhookWinEvent(b->ev); if (b->hid) skinTrayBack(b->tray); APPBARDATA a{ sizeof a }; a.hWnd = b->h; SHAppBarMessage(ABM_REMOVE, &a); if (b->main) DeregisterShellHookWindow(b->h); for (HFONT f : { b->font, b->big, b->signs }) if (f) DeleteObject(f); HWND h = b->h; b->h = 0; DestroyWindow(h); } bars.clear(); for (auto& t : tasks) if (t->mine) DestroyIcon(t->icon); tasks.clear(); if (dockWnd) PostMessage(dockWnd, WM_SKIN_ROOM, 0, 0);
}
static void start() {
    static ATOM cls; if (!cls) { WNDCLASS c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandle(0); c.lpszClassName = L"StormDockTaskbar"; c.style = CS_DBLCLKS; cls = RegisterClass(&c); mShell = RegisterWindowMessage(L"SHELLHOOK"); mMade = RegisterWindowMessage(L"TaskbarCreated"); }
    std::vector<HWND> v; skinTrays([&](HWND t) { v.push_back(t); });
    for (HWND t : v) { auto b = std::make_unique<Bar>(); b->tray = t; b->main = t == v[0]; b->h = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, L"StormDockTaskbar", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, GetModuleHandle(0), 0); if (!b->h) continue; wrap::attr(b->h, 3, 1); APPBARDATA a{ sizeof a }; a.hWnd = b->h; a.uCallbackMessage = WM_APP + 1; SHAppBarMessage(ABM_NEW, &a); DWORD p, id = GetWindowThreadProcessId(t, &p); b->ev = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_LOCATIONCHANGE, 0, moved, p, id, WINEVENT_OUTOFCONTEXT); if (b->main) RegisterShellHookWindow(b->h); clock(*b); bars.push_back(std::move(b)); }
    list(); for (auto& b : bars) place(*b);
}
static void remake() { stop(); if (on) start(); }
static HWINEVENTHOOK watching = 0; static DWORD watched = 0;
static void CALLBACK sized(HWINEVENTHOOK, DWORD, HWND h, LONG o, LONG c, DWORD, DWORD) { if (o == OBJID_WINDOW && c == CHILDID_SELF && h == GetForegroundWindow()) for (auto& b : bars) SetTimer(b->h, T_ORDER, 80, 0); }
static void watch(bool go) {        // the program in use may fill the screen, or stop, without another window coming forward
    DWORD p = 0, t = go ? GetWindowThreadProcessId(GetForegroundWindow(), &p) : 0; if (p == GetCurrentProcessId()) t = 0; if (t == watched) return; if (watching) UnhookWinEvent(watching); watching = t ? SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, 0, sized, p, t, WINEVENT_OUTOFCONTEXT) : 0; watched = watching ? t : 0;
}
static void set(bool want, DWORD dock, UINT32 gen, HWND d) { dockWnd = d; want = want && wrap::wear(dock, gen); if (want == on && !(on && bars.empty())) { if (on) { for (auto& b : bars) place(*b); all(); } return; } on = want; watch(on); if (on) start(); else stop(); }
static void screens() { size_t n = 0; skinTrays([&](HWND) { n++; }); bool gone = false; for (auto& b : bars) gone |= !IsWindow(b->tray); if (on && (gone || n != bars.size())) remake(); }
static void attention() { if (!on) return; watch(true); screens(); soon(); for (auto& b : bars) { place(*b); SetTimer(b->h, T_ORDER, 200, 0); } }
}
