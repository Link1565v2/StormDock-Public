// Which windows get a skin's frame, which only get its colours, and which are left alone. Used by the helpers and by Settings.
#pragma once
#include "skin.h"
#include <dwmapi.h>
#include <string>
#include <map>

enum { SK_NONE, SK_COLOUR, SK_WRAP, SK_FRAME, SK_EXPLORER };                    // wrap: a frame of ours round the outside, with nothing loaded into the program
struct SkinProc { std::wstring exe, path; bool higher = true, x86 = false, never = false; FILETIME born{}; };       // higher: started as administrator, so Windows keeps others out

// Never loaded into, whatever the settings say: games and what guards them against cheating, security programs, password managers, and
// programs for joining other PCs. Browsers and the like draw their own title bars, so they come out as "colours only" by themselves.
inline bool skinGame(const std::wstring& path) {
    static const wchar_t* const parts[] = { L"\\steamapps\\", L"\\epic games\\", L"\\riot games\\", L"\\xboxgames\\", L"\\gog galaxy\\", L"\\ubisoft game launcher\\", L"\\battlestate games\\", L"\\ea games\\" }; for (auto n : parts) if (path.find(n) != std::wstring::npos) return true; return false;
}
inline bool skinNever(const std::wstring& exe, const std::wstring& path) {
    static const wchar_t* const names[] = { L"steam.exe", L"steamwebhelper.exe", L"epicgameslauncher.exe", L"easyanticheat.exe", L"easyanticheat_eos.exe", L"beservice.exe", L"battle.net.exe", L"riotclientservices.exe", L"vgtray.exe", L"eadesktop.exe", L"upc.exe", L"galaxyclient.exe", L"faceitclient.exe",
        L"keepass.exe", L"keepassxc.exe", L"1password.exe", L"bitwarden.exe", L"msascui.exe", L"securityhealthsystray.exe", L"mbam.exe", L"avp.exe", L"avastui.exe", L"avgui.exe", L"bdagent.exe", L"consent.exe", L"credentialuibroker.exe", L"logonui.exe", L"lockapp.exe", L"dwm.exe", L"csrss.exe", L"winlogon.exe", L"taskmgr.exe", L"devenv.exe", L"windbg.exe", L"x64dbg.exe", L"x32dbg.exe", L"textinputhost.exe", L"shellexperiencehost.exe", L"startmenuexperiencehost.exe", L"searchhost.exe", L"mstsc.exe", L"vmconnect.exe", L"vmware.exe", L"virtualboxvm.exe" };
    for (auto n : names) if (exe == n) return true; if (skinGame(path)) return true; static const wchar_t* const parts[] = { L"\\windows defender\\", L"\\malwarebytes\\", L"\\kaspersky lab\\", L"\\bitdefender\\", L"\\eset\\" };
    for (auto n : parts) if (path.find(n) != std::wstring::npos) return true; return false;
}
inline DWORD skinLevel(HANDLE p) { HANDLE t; DWORD r = 0xFFFFFFFF, n; BYTE b[128]; if (!OpenProcessToken(p, TOKEN_QUERY, &t)) return r; if (GetTokenInformation(t, TokenIntegrityLevel, b, sizeof b, &n)) { PSID s = ((TOKEN_MANDATORY_LABEL*)b)->Label.Sid; r = *GetSidSubAuthority(s, *GetSidSubAuthorityCount(s) - 1); } CloseHandle(t); return r; }
inline SkinProc skinProc(DWORD pid) {
    static std::map<DWORD, SkinProc> known; static DWORD mine = skinLevel(GetCurrentProcess()); HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!h) return {}; FILETIME a{}, x; GetProcessTimes(h, &a, &x, &x, &x); auto k = known.find(pid); if (k != known.end() && !CompareFileTime(&k->second.born, &a)) { CloseHandle(h); return k->second; }
    SkinProc p; p.born = a; wchar_t b[1024]; DWORD n = 1024; if (QueryFullProcessImageName(h, 0, b, &n)) { CharLowerBuff(b, n); p.path = b; p.exe = p.path.substr(p.path.rfind(L'\\') + 1); } DWORD lv = skinLevel(h); p.higher = lv > mine; USHORT pm = 0, nm = 0; IsWow64Process2(h, &pm, &nm); p.x86 = pm == IMAGE_FILE_MACHINE_I386; p.never = p.exe.empty() || lv < 0x2000 || nm != IMAGE_FILE_MACHINE_AMD64 || pm && pm != IMAGE_FILE_MACHINE_I386 || skinNever(p.exe, p.path);
    CloseHandle(h); if (known.size() > 500) known.clear(); known[pid] = p; return p;
}
inline bool skinWindow(HWND h) { if (!IsWindowVisible(h) || GetAncestor(h, GA_ROOT) != h) return false; LONG s = GetWindowLong(h, GWL_STYLE), x = GetWindowLong(h, GWL_EXSTYLE); return (s & WS_CAPTION) == WS_CAPTION && !(s & WS_CHILD) && !(x & WS_EX_TOOLWINDOW); }
inline int skinOutside(HWND h, const SkinProc& p) {        // for a window nothing should be loaded into: a frame round it, unless it's a game or has a shape of its own
    LONG x = GetWindowLong(h, GWL_EXSTYLE); if (skinGame(p.path) || x & WS_EX_NOACTIVATE) return SK_COLOUR; if (x & WS_EX_LAYERED) { COLORREF k; BYTE a; DWORD f; if (!GetLayeredWindowAttributes(h, &k, &a, &f)) return SK_COLOUR; } HRGN r = CreateRectRgn(0, 0, 0, 0); int g = GetWindowRgn(h, r); DeleteObject(r); if (g != ERROR) return SK_COLOUR; RECT w; return IsIconic(h) || GetWindowRect(h, &w) && w.right - w.left >= 150 && w.bottom - w.top >= 80 ? SK_WRAP : SK_COLOUR;
}
// What this window can take, before the person's own choices
inline int skinKind(HWND h, const SkinProc& p) {
    if (!skinWindow(h) || p.higher) return SK_NONE; LONG s = GetWindowLong(h, GWL_STYLE), x = GetWindowLong(h, GWL_EXSTYLE); if (p.never) return skinOutside(h, p); wchar_t c[64] = L""; GetClassName(h, c, 64); if (GetProp(h, SKIN_PROP)) return p.exe == L"explorer.exe" && !wcscmp(c, L"CabinetWClass") ? SK_EXPLORER : SK_FRAME;
    if (x & (WS_EX_NOREDIRECTIONBITMAP | WS_EX_LAYOUTRTL) || !wcscmp(c, L"ApplicationFrameWindow")) return skinOutside(h, p); if (x & WS_EX_LAYERED) { COLORREF k; BYTE a; DWORD f; if (!GetLayeredWindowAttributes(h, &k, &a, &f)) return SK_COLOUR; }
    if (!wcscmp(c, L"CabinetWClass") && p.exe == L"explorer.exe") return SK_EXPLORER; HRGN r = CreateRectRgn(0, 0, 0, 0); int rg = GetWindowRgn(h, r); DeleteObject(r); if (rg != ERROR) return SK_COLOUR;        // a shape of its own
    if (s & WS_MINIMIZE) return SK_NONE; RECT w, i; if (!GetWindowRect(h, &w) || !GetClientRect(h, &i)) return SK_NONE; MapWindowPoints(h, 0, (POINT*)&i, 2); RECT u{}; AdjustWindowRectExForDpi(&u, s & ~(WS_VSCROLL | WS_HSCROLL), FALSE, x, GetDpiForWindow(h)); return i.top - w.top < -u.top / 2 ? skinOutside(h, p) : SK_FRAME;       // the program draws where the title bar would be
}

// Windows' own taskbar is hidden while the skinned one shows, and marked first, so that whichever part of StormDock is left can put it back
#define WRAP_PROP L"StormDockWrap"                                               // on a window with a frame round it: 1, 2 = made room at the top by getting shorter, 4 = by moving down, 8 = Windows remembers a place for it that has to be forgotten, and from bit 8 how much
#define TRAY_PROP L"StormDockHid"
#define SKIN_TRAY L"StormDockTray"                                               // the name of our own window of that class (tray.h), which is never one of them
template<class F> inline void skinTrays(F f) { for (HWND t = 0; (t = FindWindowEx(0, t, L"Shell_TrayWnd", 0)) != 0;) { WCHAR n[20]; if (!InternalGetWindowText(t, n, 20) || wcscmp(n, SKIN_TRAY)) { f(t); break; } } for (HWND t = 0; (t = FindWindowEx(0, t, L"Shell_SecondaryTrayWnd", 0)) != 0;) f(t); }
#define TRAY_ROOM L"StormDockRoom"                                               // on Windows' taskbar while a shorter or taller one stands in for it: how far down windows may reach on its screen, plus 2^24 so it is never 0
inline void skinRoomSaid(HMONITOR on, int was, int now) {        // Windows won't pass on WM_SETTINGCHANGE unless it is waited for, so StormDock has a message of its own. Full-size windows are moved, as Explorer would have
    struct Q { HMONITOR on; int was, now; } q{ on, was, now }; EnumWindows([](HWND h, LPARAM l) -> BOOL { auto& q = *(Q*)l; WCHAR c[64] = L""; GetClassName(h, c, 64); if (!wcsncmp(c, L"Shell_", 6) || !wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW")) return TRUE; if (!wcscmp(c, L"StormDockMain")) PostMessage(h, WM_SKIN_ROOM, 0, 0);
        RECT r; if (IsWindowVisible(h) && IsZoomed(h) && MonitorFromWindow(h, MONITOR_DEFAULTTONULL) == q.on && GetWindowRect(h, &r) && r.bottom >= q.was && r.bottom <= q.was + 24) SetWindowPos(h, 0, 0, 0, r.right - r.left, r.bottom - r.top + q.now - q.was, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER | SWP_ASYNCWINDOWPOS); return TRUE; }, (LPARAM)&q);
}
inline void skinRoom(HWND t, bool more, int to = 0) {       // lets windows reach down to there, or only to the top of Windows' taskbar again. Anything else that keeps room down there is left alone
    RECT r; MONITORINFO m{ sizeof m }; HMONITOR on = MonitorFromWindow(t, MONITOR_DEFAULTTONEAREST); INT_PTR p = (INT_PTR)GetProp(t, TRAY_ROOM); if ((!more && !p) || !GetWindowRect(t, &r) || !GetMonitorInfo(on, &m)) return; int was = (int)(p - (1 << 24)), now = m.rcWork.bottom, want = more ? to : r.top;
    if (now != want && (now == r.top || (p && now == was)) && want > m.rcWork.top + 100 && want <= m.rcMonitor.bottom) { if (more && !SetProp(t, TRAY_ROOM, (HANDLE)((INT_PTR)to + (1 << 24)))) return; RECT k = m.rcWork; k.bottom = want; if (!SystemParametersInfo(SPI_SETWORKAREA, 0, &k, 0)) return; skinRoomSaid(on, now, want); }
    if (!more) RemoveProp(t, TRAY_ROOM);
}
inline void skinTrayBack(HWND only = 0) { skinTrays([&](HWND t) { if (!only || only == t) skinRoom(t, false); if ((!only || only == t) && GetProp(t, TRAY_PROP)) { ShowWindowAsync(t, SW_SHOWNOACTIVATE); RemoveProp(t, TRAY_PROP); } }); }
