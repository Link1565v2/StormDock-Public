// The icons programs keep beside the clock, for the skinned taskbar. Windows' own taskbar is hidden then, so its icons can't be read from it. Programs send
// theirs to whichever window of the taskbar's class comes first: while the skinned one shows, that is one of ours, never seen, which takes note and passes everything on to Windows' own, answer and all.
// Which icons stay in view is Windows' own setting (Other System Tray Icons in Settings), read and changed in the one place.
#pragma once
#include "wrap.h"
#include <string>
#include <vector>
#include <memory>

namespace tray {
struct Raw { UINT32 cb, h, id, flags, call, icon; WCHAR tip[128]; UINT32 state, mask; WCHAR info[256]; UINT32 ver; WCHAR title[64]; UINT32 infoFlags; GUID guid; UINT32 balloon; };       // NOTIFYICONDATA as it is sent, the same from 32-bit and 64-bit programs
struct Msg { UINT32 sign, what; Raw d; };
struct Where { UINT32 sign, what, cb, pad, h, id; GUID guid; };                  // Shell_NotifyIconGetRect. what: 1 its corner, 2 its size
struct Icon { UINT n = 0; HWND h = 0; UINT id = 0, call = 0, ver = 0; GUID guid{}; bool byGuid = false, away = false, keep = false; HICON icon = 0; std::wstring tip, path, key; RECT at{}; ~Icon() { if (icon) DestroyIcon(icon); } };       // n: its own number, never used again. key: where Windows keeps its setting. at: where it is on the screen, when it is in view
struct Known { std::wstring key, path; UINT id; GUID guid; bool byGuid, keep; };
enum { SIGN = 0x34753423, T_FIRST = 1, T_DRAW, T_READ, WM_SET = WM_APP + 1, MOST = 24 };
static const wchar_t SET[] = L"Control Panel\\NotifyIconSettings";
static std::vector<std::unique_ptr<Icon>> all; static HWND own, real; static UINT made; static void (*changed)(); static HKEY setKey; static HANDLE setEvent, setWait; static bool wide; static UINT count; static std::vector<Known> known;

static HWND windows() { if (!IsWindow(real)) { real = 0; skinTrays([](HWND t) { WCHAR c[32]; if (!real && GetClassName(t, c, 32) && !wcscmp(c, L"Shell_TrayWnd")) real = t; }); } return real; }
static std::wstring full(const std::wstring& p) {       // Windows writes some folders as their ids
    if (p.size() < 39 || p[0] != L'{') return p; GUID g; PWSTR s = 0; std::wstring o = p; if (SUCCEEDED(CLSIDFromString(p.substr(0, 38).c_str(), &g)) && SUCCEEDED(SHGetKnownFolderPath(g, 0, 0, &s))) o = s + p.substr(38); CoTaskMemFree(s); return o;
}
static void read() {
    known.clear(); if (!setKey) return; for (DWORD i = 0; i < 2000; i++) { WCHAR n[64]; DWORD c = 64; if (RegEnumKeyEx(setKey, i, n, &c, 0, 0, 0, 0)) break; Known k{ n }; WCHAR p[600] = L"", g[64] = L""; DWORD z = sizeof p, v = 0; RegGetValue(setKey, n, L"ExecutablePath", RRF_RT_REG_SZ, 0, p, &z); k.path = full(p); z = sizeof v; if (!RegGetValue(setKey, n, L"UID", RRF_RT_REG_DWORD, 0, &v, &z)) k.id = v; z = sizeof g; k.byGuid = !RegGetValue(setKey, n, L"IconGuid", RRF_RT_REG_SZ, 0, g, &z) && SUCCEEDED(CLSIDFromString(g, &k.guid)); z = sizeof v; v = 0; RegGetValue(setKey, n, L"IsPromoted", RRF_RT_REG_DWORD, 0, &v, &z); k.keep = v == 1; known.push_back(k); }
}
static void look(Icon& i) { i.keep = false; i.key.clear(); for (auto& k : known) if (i.byGuid ? k.byGuid && k.guid == i.guid : !k.byGuid && k.id == i.id && !_wcsicmp(k.path.c_str(), i.path.c_str())) { i.keep = k.keep; i.key = k.key; return; } }
static void watch() {       // hears of a change made in Windows' Settings
    if (!setKey || !own) return; if (setWait) { UnregisterWaitEx(setWait, INVALID_HANDLE_VALUE); setWait = 0; } ResetEvent(setEvent); if (!RegNotifyChangeKeyValue(setKey, TRUE, REG_NOTIFY_CHANGE_NAME | REG_NOTIFY_CHANGE_LAST_SET, setEvent, TRUE)) RegisterWaitForSingleObject(&setWait, setEvent, [](void* h, BOOLEAN) { PostMessage((HWND)h, WM_SET, 0, 0); }, own, INFINITE, WT_EXECUTEDEFAULT | WT_EXECUTEONLYONCE);
}
static void draw() { if (own) SetTimer(own, T_DRAW, 30, 0); }
static std::vector<Icon*> shown() { std::vector<Icon*> v; for (auto& i : all) if (i->keep && !i->away && i->icon && v.size() < MOST) v.push_back(i.get()); return v; }
static std::vector<Icon*> hidden() { std::vector<Icon*> v; for (auto& i : all) if (!i->keep && !i->away && i->icon && v.size() < MOST) v.push_back(i.get()); return v; }       // the ones only the arrow shows
static Icon* find(HWND h, UINT id, const GUID* g) { for (auto& i : all) if (g ? i->byGuid && i->guid == *g : !i->byGuid && i->h == h && i->id == id) return i.get(); return 0; }
static void note(const Msg& m, bool& had) {        // without that setting (Windows 10) its own volume, network and battery icons are left out: they are beside the clock already
    auto& d = m.d; HWND h = (HWND)(LONG_PTR)(LONG)d.h; const GUID* g = d.flags & NIF_GUID ? &d.guid : 0; Icon* i = find(h, d.id, g); had = i != 0; if (!setKey && g && g->Data1 >= 0x7820AE73 && g->Data1 <= 0x7820AE75 && g->Data2 == 0x23E3) return; if (m.what == NIM_DELETE) { for (size_t k = 0; k < all.size(); k++) if (all[k].get() == i) { all.erase(all.begin() + k); draw(); return; } return; }
    if (m.what == NIM_SETVERSION) { if (i) i->ver = d.ver; return; } if (m.what != NIM_ADD && m.what != NIM_MODIFY || !IsWindow(h)) return; bool show = false; if (!i) { all.push_back(std::make_unique<Icon>()); i = all.back().get(); i->n = ++count; i->byGuid = g != 0; if (g) i->guid = *g; i->id = d.id; DWORD p = 0; GetWindowThreadProcessId(h, &p); i->path = skinProc(p).path; look(*i); show = true; if (i->key.empty()) SetTimer(own, T_READ, 1500, 0); }        // a new one is not in Windows' list just yet
    i->h = h; if (g) i->id = d.id; if (d.flags & NIF_MESSAGE) i->call = d.call; if (d.flags & NIF_TIP) { WCHAR t[129]; memcpy(t, d.tip, 256); t[128] = 0; i->tip = t; } if (d.flags & NIF_STATE && d.mask & NIS_HIDDEN) { i->away = (d.state & NIS_HIDDEN) != 0; show = true; }
    if (d.flags & NIF_ICON) { HICON n = d.icon ? CopyIcon((HICON)(LONG_PTR)(LONG)d.icon) : 0; if (i->icon) DestroyIcon(i->icon); i->icon = n; show = true; } if (show && (i->keep || wide || !had || d.flags & NIF_STATE)) draw();       // wide: the hidden ones are in view too
}
static LRESULT pass(UINT m, WPARAM w, LPARAM l) { HWND t = windows(); DWORD_PTR r = 0; if (t) SendMessageTimeout(t, m, w, l, SMTO_ABORTIFHUNG, 4000, &r); return (LRESULT)r; }
static void send(Icon& i, UINT m) {       // as Windows' own taskbar tells a program its icon was clicked
    if (!i.call || !IsWindow(i.h)) return; POINT p; GetCursorPos(&p); if (m != WM_MOUSEMOVE) { DWORD d; GetWindowThreadProcessId(i.h, &d); AllowSetForegroundWindow(d); } auto say = [&](UINT k) { if (i.ver >= 4) SendNotifyMessage(i.h, i.call, MAKEWPARAM(p.x, p.y), MAKELPARAM(k, i.id)); else SendNotifyMessage(i.h, i.call, i.id, k); }; HWND h = i.h; UINT v = i.ver; say(m); if (v >= 3 && IsWindow(h)) { if (m == WM_LBUTTONUP) say(NIN_SELECT); else if (m == WM_RBUTTONUP) say(WM_CONTEXTMENU); }
}
static void tidy() { size_t n = all.size(); for (size_t k = 0; k < all.size();) if (!IsWindow(all[k]->h)) all.erase(all.begin() + k); else k++; if (n != all.size()) draw(); }       // of programs that closed without a word
static void ask(bool) {        // every program with an icon sends it again, as when Explorer starts. Not to our own, which would start over
    EnumWindows([](HWND h, LPARAM) -> BOOL { DWORD p; GetWindowThreadProcessId(h, &p); if (p != GetCurrentProcessId()) SendNotifyMessage(h, made, 0, 0); return TRUE; }, 0);
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COPYDATA) {
        auto* c = (COPYDATASTRUCT*)l; if (!c) return 0; if (c->dwData == 1 && c->lpData && c->cbData >= 32) { Msg k{}; memcpy(&k, c->lpData, c->cbData < sizeof k ? c->cbData : sizeof k); if (k.sign != SIGN) return pass(m, w, l); LRESULT r = pass(m, w, l); bool had = false; if (r || k.what == NIM_ADD || k.what == NIM_DELETE) note(k, had); return k.what == NIM_ADD && !r ? find((HWND)(LONG_PTR)(LONG)k.d.h, k.d.id, k.d.flags & NIF_GUID ? &k.d.guid : 0) != 0 : r; }       // one Windows has already is refused there, and is no failure
        if (c->dwData == 3 && c->lpData && c->cbData >= sizeof(Where)) { Where q; memcpy(&q, c->lpData, sizeof q); static const GUID none{}; Icon* i = q.sign == SIGN ? find((HWND)(LONG_PTR)(LONG)q.h, q.id, q.guid == none ? 0 : &q.guid) : 0; if (i && i->at.right > i->at.left) return q.what == 1 ? MAKELRESULT(i->at.left, i->at.top) : MAKELRESULT(i->at.right - i->at.left, i->at.bottom - i->at.top); } return pass(m, w, l);
    }
    if (m == WM_TIMER) { if (w == T_FIRST) { if (FindWindow(L"Shell_TrayWnd", 0) != h) SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); tidy(); } else { KillTimer(h, w); if (w == T_READ) { read(); for (auto& i : all) look(*i); } if (changed) changed(); } return 0; } if (m == WM_SET) { watch(); SetTimer(h, T_READ, 250, 0); return 0; }
    if (m == made && made) { real = 0; all.clear(); SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); draw(); return 0; } if (m == WM_COMMAND || m == WM_SYSCOMMAND || m >= WM_USER && m < 0xC000) { HWND t = windows(); if (!t) return 0; if (InSendMessage()) return pass(m, w, l); PostMessage(t, m, w, l); return 0; }       // what other programs tell the taskbar, such as to minimise everything
    if (m == WM_CLOSE) return 0; return DefWindowProc(h, m, w, l);
}
static void start(void (*f)()) {
    if (own) return; changed = f; made = RegisterWindowMessage(L"TaskbarCreated"); static ATOM a; if (!a) { WNDCLASS c{}; c.lpfnWndProc = proc; c.hInstance = GetModuleHandle(0); c.lpszClassName = L"Shell_TrayWnd"; a = RegisterClass(&c); } windows(); if (!real || !a) return; if (!setKey) RegOpenKeyEx(HKEY_CURRENT_USER, SET, 0, KEY_READ | KEY_SET_VALUE, &setKey);        // before Windows 11 there is no such setting: every icon is then behind the arrow
    if (!setEvent) setEvent = CreateEvent(0, TRUE, FALSE, 0); own = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, L"Shell_TrayWnd", SKIN_TRAY, WS_POPUP | WS_DISABLED, 0, 0, 0, 0, 0, 0, GetModuleHandle(0), 0); if (!own) return; ChangeWindowMessageFilterEx(own, WM_COPYDATA, MSGFLT_ALLOW, 0); read(); watch(); SetWindowPos(own, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); SetTimer(own, T_FIRST, 1000, 0); ask(true);
}
static void stop() { if (!own) return; if (setWait) { UnregisterWaitEx(setWait, INVALID_HANDLE_VALUE); setWait = 0; } HWND h = own; own = 0; DestroyWindow(h); all.clear(); if (setKey) { RegCloseKey(setKey); setKey = 0; } known.clear(); }
static void stay(const RECT& r) { if (own) SetWindowPos(own, 0, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE); }       // programs put their own small windows beside it
static std::wstring name(const Icon& i) { std::wstring n = i.tip.substr(0, i.tip.find_first_of(L"\r\n")); if (n.empty()) { n = i.path.substr(i.path.find_last_of(L'\\') + 1); size_t d = n.rfind(L'.'); if (d != n.npos) n.resize(d); if (!n.empty()) n[0] = (WCHAR)(UINT_PTR)CharUpper((LPWSTR)(UINT_PTR)n[0]); } if (n.size() > 60) n = n.substr(0, 58) + L"\u2026"; return n; }
static HMENU choices(UINT from, std::vector<std::wstring>& keys) {        // one line for each icon, ticked when it is always in view
    HMENU m = CreatePopupMenu(); for (auto& i : all) { if (i->away || !i->icon || i->key.empty()) continue; std::wstring n; for (WCHAR c : name(*i)) { n += c; if (c == L'&') n += c; } AppendMenu(m, i->keep ? MF_CHECKED : 0, from + keys.size(), n.c_str()); keys.push_back(i->key); } if (keys.empty()) AppendMenu(m, MF_GRAYED, 0, L"No Icons Just Now"); return m;
}
static void flip(const std::wstring& key) { for (auto& i : all) if (i->key == key) { DWORD v = !i->keep; if (setKey && !RegSetKeyValue(setKey, key.c_str(), L"IsPromoted", REG_DWORD, &v, sizeof v)) { i->keep = v != 0; draw(); } return; } }
}
