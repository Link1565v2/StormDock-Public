// The helper that puts skins on windows, kept apart from the dock so that nothing it meets can hold the dock up. StormDock.exe is the
// 64-bit one; the 32-bit one is this same file built alone. A hook is set on one window's thread just long enough to bring skindll in.
// When StormDock ends, for whatever reason, the helper puts every window back and ends too.
#include "skinrules.h"
#include "bar.h"
#include "clearglass.h"
#include <vector>
#include <set>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "dwmapi.lib")

#ifdef _WIN64
static const int BITS = 64;
#else
static const int BITS = 32;
#endif
namespace {
struct Own { UINT32 gen; COLORREF v[3]; bool night; };
struct Rules { std::map<std::wstring, Own> own; UINT32 gen = 0; bool on = false, only = false, tint = false, full = false, bar = false, pins = false, spread = false, rows = false, inside = false, old = false, steps = false, night = false, controls = false, self = false; std::set<std::wstring> plain; COLORREF cap = 0, edge = 0, text = 0; HWND dock = 0; std::wstring dll; std::set<std::wstring> names; } r;
struct Watched { HANDLE h, wait; std::wstring exe; bool worn; }; struct Slow { int n; ULONGLONG next; }; std::map<HWND, Slow> slow;       // slow: too busy to answer yet, and when to ask again
 std::map<DWORD, Watched> watched; std::map<HWND, int> failed; std::set<HWND> coloured; std::set<HWND> later;
SkinCtl* ctl; DWORD dockId, me; HMODULE dll; HOOKPROC hook; UINT mOn, mOff, mIn;
const UINT WM_ENDED = WM_APP + 1;

COLORREF rgb(UINT32 v) { return RGB(v >> 16 & 255, v >> 8 & 255, v & 255); }
bool readRules() {
    for (int i = 0; i < 50; i++) { LONG a = ctl->seq; if (a & 1) { Sleep(2); continue; } Rules n; n.gen = ctl->gen; n.on = ctl->on != 0; n.only = ctl->only != 0; n.tint = ctl->others != 0; n.full = ctl->others == 2; n.bar = ctl->bar & 1; n.pins = ctl->bar & 2; n.spread = ctl->bar & 4; n.rows = ctl->rows != 0; n.inside = ctl->inside != 0; n.old = ctl->old & 1; n.steps = ctl->old & 2; n.night = ctl->night != 0; n.controls = ctl->controls != 0; n.self = ctl->self != 0; n.cap = rgb(ctl->tintCap); n.edge = rgb(ctl->tintEdge); n.text = rgb(ctl->tintText); n.dock = (HWND)(UINT_PTR)ctl->dock; WCHAR b[MAX_PATH]; memcpy(b, (void*)ctl->dll[BITS == 32], sizeof b); b[MAX_PATH - 1] = 0; n.dll = b; UINT32 c = ctl->names; if (c > SKIN_NAMES) c = SKIN_NAMES; for (UINT32 k = 0; k < c; k++) { WCHAR e[64]; memcpy(e, (void*)ctl->name[k], sizeof e); e[63] = 0; n.names.insert(e); } c = ctl->owns; if (c > SKIN_OWNS) c = SKIN_OWNS; for (UINT32 k = 0; k < c; k++) { SkinOwn o; memcpy(&o, (void*)&ctl->own[k], sizeof o); o.name[63] = 0; n.own[o.name] = { o.gen, { rgb(o.cap), rgb(o.edge), rgb(o.text) }, o.night != 0 }; } c = ctl->plains; if (c > SKIN_OWNS) c = SKIN_OWNS; for (UINT32 k = 0; k < c; k++) { WCHAR e[64]; memcpy(e, (void*)ctl->plain[k], sizeof e); e[63] = 0; n.plain.insert(e); } MemoryBarrier(); if (ctl->seq == a) { r = n; return true; } }
    return false;
}
UINT32 genOf(const std::wstring& exe) { auto k = r.own.find(exe); return k == r.own.end() ? r.gen : k->second.gen; }       // which look this program wears
bool nightOf(const std::wstring& exe) { auto k = r.own.find(exe); return k == r.own.end() ? r.night : k->second.night; }
bool thin(const std::wstring& exe) { if (BITS != 64) return false; auto* d = wrap::lookAt(dockId, genOf(exe)); return d && d->oneRow; }       // the Windows 10 and 11 looks go round every window from outside, as an edge inside one is never under 8 dots wide
bool contrast() { HIGHCONTRAST c{ sizeof c }; return SystemParametersInfo(SPI_GETHIGHCONTRAST, sizeof c, &c, 0) && c.dwFlags & HCF_HIGHCONTRASTON; }
UINT32 wordOf(const std::wstring& exe) { return genOf(exe) << 1 | (r.controls && !r.plain.count(exe) && !contrast()); }       // and whether what is inside its windows is drawn too
bool wears(HWND h) { UINT_PTR g = (UINT_PTR)GetProp(h, SKIN_PROP); DWORD p = 0; return g && (GetWindowThreadProcessId(h, &p), g == wordOf(skinProc(p).exe)); }
int wanted(HWND h, SkinProc& p, DWORD& pid) {
    if (!r.on) return SK_NONE; GetWindowThreadProcessId(h, &pid); if (!pid || pid == me || pid == dockId && !r.self) return SK_NONE; int k; if (!skinWindow(h)) return SK_NONE; p = skinProc(pid); if (pid == dockId) return failed[h] < 2 && skinKind(h, p) == SK_FRAME ? SK_FRAME : SK_NONE; if (r.names.count(p.exe) != (r.only ? 1u : 0u)) return SK_NONE; k = skinKind(h, p); if (k >= SK_FRAME && failed[h] > 1) k = skinOutside(h, p); if (k == SK_WRAP && !r.full) k = SK_COLOUR; if (k == SK_COLOUR && !r.tint) k = SK_NONE; return k;
}
void CALLBACK ended(void* p, BOOLEAN) { PostThreadMessage((DWORD)(UINT_PTR)((void**)p)[0], WM_ENDED, (WPARAM)((void**)p)[1], 0); delete[](void**)p; }
void watch(DWORD pid, const std::wstring& exe) { if (watched.count(pid)) return; HANDLE h = OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid), w = 0; if (!h) return; void** a = new void*[2]{ (void*)(UINT_PTR)GetCurrentThreadId(), (void*)(UINT_PTR)pid }; if (!RegisterWaitForSingleObject(&w, h, ended, a, INFINITE, WT_EXECUTEONLYONCE)) { delete[] a; CloseHandle(h); return; } watched[pid] = { h, w, exe, false }; }
void unwatch(DWORD pid) { auto k = watched.find(pid); if (k == watched.end() || k->second.worn) return; UnregisterWaitEx(k->second.wait, INVALID_HANDLE_VALUE); CloseHandle(k->second.h); watched.erase(k); }
void over(DWORD pid) {        // only a real crash is told. From 0xFFFF0000 up it's a small minus number, such as the -1 PowerShell's Stop-Process ends a program with
    auto k = watched.find(pid); if (k == watched.end()) return; DWORD c = 0; GetExitCodeProcess(k->second.h, &c); if (c >= 0xC0000000 && c < 0xFFFF0000 && c != 0xC000013A && c != 0xC0000142 && r.dock && r.names.count(k->second.exe) == (r.only ? 1u : 0u)) { std::wstring e = k->second.exe; COPYDATASTRUCT d{ SKIN_REPORT, (DWORD)(e.size() + 1) * 2, (void*)e.c_str() }; DWORD_PTR q; SendMessageTimeout(r.dock, WM_COPYDATA, 0, (LPARAM)&d, SMTO_ABORTIFHUNG, 3000, &q); }
    UnregisterWait(k->second.wait); CloseHandle(k->second.h); watched.erase(k);
}
void colour(HWND h, bool on) { COLORREF v[3] = { r.cap, r.edge, r.text }; if (on && !r.own.empty()) { DWORD p = 0; GetWindowThreadProcessId(h, &p); auto k = r.own.find(skinProc(p).exe); if (k != r.own.end()) memcpy(v, k->second.v, sizeof v); } for (int i = 0; i < 3; i++) { static const DWORD at[3] = { 35, 34, 36 }; COLORREF c = on ? v[i] : 0xFFFFFFFF; DwmSetWindowAttribute(h, at[i], &c, sizeof c); } if (on) coloured.insert(h); else coloured.erase(h); }
void off(HWND h) { DWORD_PTR q; SendMessageTimeout(h, mOff, 0, 0, SMTO_ABORTIFHUNG, 1000, &q); if (GetProp(h, SKIN_PROP)) PostMessage(h, mOff, 0, 0); }
bool put(HWND h, int kind, const SkinProc& p, DWORD pid) {
    UINT_PTR has = (UINT_PTR)GetProp(h, SKIN_PROP); UINT32 gen = wordOf(p.exe); if (has == gen) return true; LPARAM l = (LPARAM)((UINT_PTR)gen << 1 | (kind == SK_EXPLORER)); DWORD_PTR q; if (IsHungAppWindow(h)) return has != 0; ULONGLONG now = GetTickCount64(); auto z = slow.find(h); if (z != slow.end() && now < z->second.next) return false; if (has) { SendMessageTimeout(h, mOn, dockId, l, SMTO_ABORTIFHUNG, 1000, &q); if ((UINT_PTR)GetProp(h, SKIN_PROP) == gen || !IsWindow(h)) { slow.erase(h); return true; } auto& s = slow[h]; if (++s.n > 20) return true; s.next = GetTickCount64() + (s.n < 5 ? 250u << s.n : 5000u); return false; }       // too busy to change over: it keeps the look it has, and is asked again
    if (!hook) { dll = LoadLibraryEx(r.dll.c_str(), 0, LOAD_WITH_ALTERED_SEARCH_PATH); hook = dll ? (HOOKPROC)GetProcAddress(dll, "SkinHook") : 0; if (!hook) return false; } if (pid != dockId) watch(pid, p.exe); HHOOK k = SetWindowsHookEx(WH_CALLWNDPROC, hook, dll, GetWindowThreadProcessId(h, 0)); if (!k) { failed[h]++; return false; }
    bool said = SendMessageTimeout(h, mOn, dockId, l, SMTO_ABORTIFHUNG, z == slow.end() ? 1000 : 300, &q) != 0; UnhookWindowsHookEx(k); if (GetProp(h, SKIN_PROP)) { slow.erase(h); auto w = watched.find(pid); if (w != watched.end()) w->second.worn = true; return true; } if (!IsWindow(h)) return false;
    if (!said) { auto& s = slow[h]; if (++s.n > 20) failed[h] = 2; s.next = GetTickCount64() + (s.n < 5 ? 250u << s.n : 5000u); return false; } failed[h]++; unwatch(pid); return false;       // no answer: only busy, so ask again later
}
// File Explorer's scroll bars and headings. A window's tabs can each have a thread of their own, and each thread is asked once, at one of its windows
bool darkApps() { DWORD v = 1, n = sizeof v; RegGetValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"AppsUseLightTheme", RRF_RT_REG_DWORD, 0, &v, &n); return !v; }        // Explorer writes in white then, which would be lost on a skin's pale colours, as black would on a dark mode's
void inside(HWND h, const SkinProc& p, DWORD pid) {
    if (BITS != 64 || p.exe != L"explorer.exe" || IsHungAppWindow(h)) return; std::map<DWORD, HWND> v; WCHAR c[32] = L""; GetClassName(h, c, 32); if (wcscmp(c, L"CabinetWClass")) return; v[GetWindowThreadProcessId(h, 0)] = h; EnumChildWindows(h, [](HWND k, LPARAM l) -> BOOL { WCHAR c[32] = L""; GetClassName(k, c, 32); if (!wcscmp(c, L"ShellTabWindowClass")) ((std::map<DWORD, HWND>*)l)->insert({ GetWindowThreadProcessId(k, 0), k }); return TRUE; }, (LPARAM)&v);
    UINT32 gen = genOf(p.exe); bool want = r.inside && !contrast() && darkApps() == nightOf(p.exe); for (auto& k : v) { DWORD_PTR q; UINT_PTR has = (UINT_PTR)GetProp(k.second, SKIN_IN_PROP); if (!want) { if (has) off(k.second); continue; } if (has == gen) continue; if (has) { SendMessageTimeout(k.second, mIn, dockId, gen, SMTO_ABORTIFHUNG, 500, &q); continue; } if (!hook) { dll = LoadLibraryEx(r.dll.c_str(), 0, LOAD_WITH_ALTERED_SEARCH_PATH); hook = dll ? (HOOKPROC)GetProcAddress(dll, "SkinHook") : 0; if (!hook) return; } watch(pid, p.exe); HHOOK z = SetWindowsHookEx(WH_CALLWNDPROC, hook, dll, k.first); if (!z) continue; SendMessageTimeout(k.second, mIn, dockId, gen, SMTO_ABORTIFHUNG, 700, &q); UnhookWindowsHookEx(z); auto w = watched.find(pid); if (GetProp(k.second, SKIN_IN_PROP) && w != watched.end()) w->second.worn = true; else unwatch(pid); }
}
void insideOff(HWND h) { WCHAR c[32] = L""; GetClassName(h, c, 32); if (wcscmp(c, L"CabinetWClass")) return; if (GetProp(h, SKIN_IN_PROP)) off(h); EnumChildWindows(h, [](HWND k, LPARAM) -> BOOL { if (GetProp(k, SKIN_IN_PROP)) off(k); return TRUE; }, 0); }
void clearly(HWND h) {        // glass behind all of it, where its look has that
    if (BITS != 64 || see::all.count(h) && IsIconic(h)) return; SkinProc p; DWORD pid = 0; const bool bare = see::all.count(h) && (GetWindowLong(h, GWL_STYLE) & WS_CAPTION) != WS_CAPTION; if (bare) GetWindowThreadProcessId(h, &pid), p = skinProc(pid);       // it fills the screen for now, and will want its glass again after
    const SkinData* d = r.on && (bare || wanted(h, p, pid) >= SK_WRAP) && !contrast() ? wrap::lookAt(dockId, genOf(pid == dockId ? L"" : p.exe)) : 0;
    if (d && d->clear) see::on(h, (BYTE)d->clear, d->clearTint); else if (see::all.count(h) || GetProp(h, SEE_PROP)) see::off(h);
}
void dress(HWND h) {
    if (wrap::of(h) && r.on && r.full && IsIconic(h) && !GetProp(h, SKIN_PROP)) { DWORD q = 0; GetWindowThreadProcessId(h, &q); wrap::put(h, dockId, genOf(skinProc(q).exe)); return; } SkinProc p; DWORD pid = 0; int k = wanted(h, p, pid); if (k == SK_EXPLORER) k = SK_WRAP; bool mine = p.x86 == (BITS == 32); if (GetProp(h, SKIN_PROP) && k < SK_FRAME && BITS == 64) { off(h); if (k == SK_NONE) { wrap::drop(h, true); return; } }
    if (k >= SK_FRAME) { if (coloured.count(h)) colour(h, false); if (mine && !put(h, k, p, pid)) { if (failed[h] < 2) later.insert(h); else k = r.full ? SK_WRAP : SK_COLOUR; } } if (BITS == 64) { if (k == SK_WRAP || k == SK_FRAME && thin(p.exe)) { if (coloured.count(h)) colour(h, false); if (wrap::put(h, dockId, genOf(p.exe))) { inside(h, p, pid); return; } k = SK_COLOUR; } else { wrap::drop(h, true); insideOff(h); } if (k == SK_COLOUR && r.tint) colour(h, true); else if (k == SK_NONE && coloured.count(h)) colour(h, false); }
    else if (k == SK_COLOUR && mine && r.tint && failed[h] > 1) colour(h, true); else if (k == SK_NONE && coloured.count(h)) colour(h, false);
}
void consider(HWND h) { dress(h); clearly(h); }
void taskbar() { if (BITS == 64) { classic::steps(r.steps); wrap::oldHead(r.old); wrap::colourRows(r.rows); bar::set(r.on && r.bar, r.pins, r.spread, dockId, r.gen, r.dock); if (!bar::on) skinTrayBack(); wrap::tidy(); } }
void counts() { LONG n = 0; EnumWindows([](HWND h, LPARAM l) -> BOOL { if (GetProp(h, SKIN_PROP)) { DWORD p; GetWindowThreadProcessId(h, &p); if (skinProc(p).x86 == (BITS == 32)) ++*(LONG*)l; } return TRUE; }, (LPARAM)&n); for (auto i = coloured.begin(); i != coloured.end();) i = IsWindow(*i) ? std::next(i) : coloured.erase(i); for (auto i = slow.begin(); i != slow.end();) i = IsWindow(i->first) ? std::next(i) : slow.erase(i); for (auto i = failed.begin(); i != failed.end();) i = IsWindow(i->first) ? std::next(i) : failed.erase(i);
    if (BITS == 64) for (auto& k : wrap::all) n += !GetProp(k.first, SKIN_PROP); LONG c = (LONG)coloured.size(); bool ch = InterlockedExchange(&ctl->framed[BITS == 32], n) != n; if (BITS == 64) ch |= InterlockedExchange(&ctl->coloured, c) != c; if (ch && r.dock) PostMessage(r.dock, WM_SKIN_COUNT, 0, 0); }
void everything() { std::vector<HWND> v; EnumWindows([](HWND h, LPARAM l) -> BOOL { ((std::vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&v); for (HWND h : v) if (skinWindow(h) || GetProp(h, SKIN_PROP) || wrap::of(h)) consider(h); }
void allBack() { if (BITS == 64) see::allOff(); std::vector<HWND> v; EnumWindows([](HWND h, LPARAM l) -> BOOL { if (GetProp(h, SKIN_PROP)) ((std::vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&v); for (HWND h : v) { DWORD p; GetWindowThreadProcessId(h, &p); if (skinProc(p).x86 == (BITS == 32)) off(h); } auto c = coloured; for (HWND h : c) colour(h, false); if (BITS == 64) { v.clear(); EnumWindows([](HWND h, LPARAM l) -> BOOL { ((std::vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&v); for (HWND h : v) { WCHAR n[32] = L""; GetClassName(h, n, 32); if (!wcscmp(n, L"CabinetWClass")) insideOff(h); } } if (BITS == 64) bar::set(false, false, true, 0, 0, 0); while (!wrap::all.empty()) wrap::drop(wrap::all.begin()->first, true); if (BITS == 64) { v.clear(); EnumWindows([](HWND h, LPARAM l) -> BOOL { if (GetProp(h, WRAP_PROP)) ((std::vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&v); for (HWND h : v) wrap::undo(h); } }        // and any that a helper stopped by force left marked
void CALLBACK restacked(HWINEVENTHOOK, DWORD, HWND h, LONG, LONG, DWORD, DWORD) { if (h != GetDesktopWindow()) return; for (auto& w : wrap::all) wrap::order(*w.second); for (auto& b : bar::bars) bar::order(*b); see::order(); }       // a window came in front of another, whether or not it is now in use
void CALLBACK seen(HWINEVENTHOOK, DWORD ev, HWND h, LONG o, LONG c, DWORD, DWORD) { if (BITS == 64 && ev >= EVENT_OBJECT_CREATE && h && o == OBJID_WINDOW && c == CHILDID_SELF && !(GetWindowLong(h, GWL_STYLE) & WS_CHILD)) wrap::cornersSoon(); if (BITS == 64 && ev < EVENT_OBJECT_CREATE && !wrap::all.empty()) wrap::attention(0, ev, h); if (BITS == 64 && ev == EVENT_SYSTEM_FOREGROUND) bar::attention(); if (ev == EVENT_SYSTEM_MOVESIZESTART || ev == EVENT_SYSTEM_MOVESIZEEND || ev == EVENT_SYSTEM_MINIMIZESTART || wrap::of(h)) return; if (!h || o != OBJID_WINDOW || c != CHILDID_SELF || !skinWindow(h) || ev == EVENT_SYSTEM_FOREGROUND && (wears(h) || coloured.count(h))) return; consider(h); later.insert(h); }
}

int skinHost(DWORD dock) {
    dockId = dock; me = GetCurrentProcessId(); SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); SetProcessShutdownParameters(0x100, 0); WCHAR n[80]; HANDLE d = OpenProcess(SYNCHRONIZE, FALSE, dock); if (!d) return 2; skinCtlName(n, dock); HANDLE m = OpenFileMapping(FILE_MAP_ALL_ACCESS, FALSE, n); ctl = m ? (SkinCtl*)MapViewOfFile(m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SkinCtl)) : 0; if (!ctl || ctl->magic != SKIN_MAGIC) return 3;
    skinGoName(n, dock, BITS); HANDLE go = OpenEvent(SYNCHRONIZE, FALSE, n); if (!go) return 4; wsprintfW(n, L"Local\\StormDockSkinHost%d", BITS); HANDLE one = CreateMutex(0, FALSE, n), w[2] = { d, one }; DWORD got = WaitForMultipleObjects(2, w, FALSE, 8000); if (got != WAIT_OBJECT_0 + 1 && got != WAIT_ABANDONED_0 + 1) return 5;       // another StormDock is at it
    mOn = RegisterWindowMessage(SKIN_ON); mOff = RegisterWindowMessage(SKIN_OFF); mIn = RegisterWindowMessage(SKIN_IN); MSG q; PeekMessage(&q, 0, 0, 0, PM_NOREMOVE); if (!readRules()) return 0; if (!r.on) { allBack(); skinTrayBack(); if (BITS == 64 && ctl->coloured) { std::vector<HWND> v; EnumWindows([](HWND h, LPARAM l) -> BOOL { if (skinWindow(h)) ((std::vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&v); for (HWND h : v) { colour(h, false); wrap::undo(h); } ctl->coloured = 0; } return 0; }       // started only to tidy up after one that was stopped
    DWORD fl = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS; HWINEVENTHOOK a = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, 0, seen, 0, 0, fl), b = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, 0, seen, 0, 0, fl), c = SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART, EVENT_SYSTEM_MINIMIZEEND, 0, seen, 0, 0, fl), e = BITS == 64 ? SetWinEventHook(EVENT_SYSTEM_MOVESIZESTART, EVENT_SYSTEM_MOVESIZEEND, 0, seen, 0, 0, fl) : 0; HWINEVENTHOOK z = BITS == 64 ? SetWinEventHook(EVENT_OBJECT_REORDER, EVENT_OBJECT_REORDER, 0, restacked, 0, 0, fl) : 0; if (BITS == 64) SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    wrap::fresh = [](HWND h) { if (r.inside) later.insert(h); }; if (BITS == 64) wrap::old = r.old, classic::steps(r.steps); everything(); taskbar(); counts(); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); HANDLE wait[2] = { d, go }; ULONGLONG tidy = GetTickCount64();
    for (;;) {
        DWORD ms = later.empty() ? INFINITE : 250, x = MsgWaitForMultipleObjects(2, wait, FALSE, ms, QS_ALLINPUT); if (x == WAIT_OBJECT_0 || x == WAIT_FAILED) break; if (x == WAIT_OBJECT_0 + 1) { auto sum = [] { UINT64 v = r.gen; for (auto& k : r.own) v = v * 31 + k.second.gen + k.first.size(); return v; }; UINT64 was = sum(); if (!readRules()) continue; if (!r.on) break; if (was != sum()) failed.clear(), slow.clear(); everything(); taskbar(); counts(); continue; }
        while (PeekMessage(&q, 0, 0, 0, PM_REMOVE)) { if (q.message == WM_ENDED && !q.hwnd) over((DWORD)q.wParam); else TranslateMessage(&q), DispatchMessage(&q); } if (!later.empty() && (x == WAIT_TIMEOUT || GetTickCount64() - tidy > 1000)) { auto v = later; later.clear(); for (HWND h : v) if (IsWindow(h)) consider(h); counts(); tidy = GetTickCount64(); }       // some windows only settle a moment after they appear
    }
    UnhookWinEvent(a); UnhookWinEvent(b); UnhookWinEvent(c); if (e) UnhookWinEvent(e); if (z) UnhookWinEvent(z); allBack(); skinTrayBack(); ctl->framed[BITS == 32] = 0; if (BITS == 64) ctl->coloured = 0; ReleaseMutex(one); return 0;
}
#ifdef STORMDOCK_EXE
void skinTidyUp() {        // the guard, once StormDock and both helpers are gone: every window and the taskbar as Windows has them. What is inside 32-bit programs sees to itself
    me = GetCurrentProcessId(); mOn = RegisterWindowMessage(SKIN_ON); mOff = RegisterWindowMessage(SKIN_OFF); mIn = RegisterWindowMessage(SKIN_IN); skinTrayBack(); std::vector<HWND> v; EnumWindows([](HWND h, LPARAM l) -> BOOL { if (skinWindow(h)) ((std::vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&v); allBack(); for (HWND h : v) { colour(h, false); wrap::undo(h); } skinTrayBack();
}
#endif
#ifndef STORMDOCK_EXE
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR a, int) { SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); return skinHost((DWORD)_wtoi(a)); }
#endif
