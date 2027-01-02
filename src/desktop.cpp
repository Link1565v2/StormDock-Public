// Explorer's desktop icons. While fences are on they are hidden and switched off, never moved, so there is nothing to put right afterwards.
// Hiding alone isn't enough: a hidden list still takes the keyboard, and Ctrl+A then Delete would bin icons nobody can see.
//
// The hiding is done by a second, tiny StormDock (the guard) that then sleeps until StormDock ends, for whatever reason, and shows the
// icons again. It is started by a go-between that exits at once, so ending StormDock's process tree doesn't take the guard with it. Whoever holds
// the icons is written on Explorer's list itself, so nothing is left behind when Explorer restarts.
#include "fences.h"
#include <exdisp.h>
#include <mutex>

static const wchar_t* const OWNER = L"StormDockFences", * const GUARD = L"StormDockGuard";

Str lower(Str s) { if (!s.empty()) CharLowerBuff(&s[0], (DWORD)s.size()); return s; }
void background(std::function<void()> f) {
    auto* p = new std::function<void()>(std::move(f)); if (!TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE in, void* v) {
        CallbackMayRunLong(in); std::unique_ptr<std::function<void()>> f((std::function<void()>*)v); HRESULT co = CoInitializeEx(0, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); (*f)(); f.reset(); if (SUCCEEDED(co)) CoUninitialize();
    }, p, 0)) delete p;
}

bool deskWindows(HWND& prog, HWND& def, HWND& list) {
    prog = FindWindow(L"Progman", 0); def = prog ? FindWindowEx(prog, 0, L"SHELLDLL_DefView", 0) : 0;
    for (HWND w = 0; !def && (w = FindWindowEx(0, w, L"WorkerW", 0)); ) if ((def = FindWindowEx(w, 0, L"SHELLDLL_DefView", 0))) prog = w;       // where Windows 10 puts it when something draws on the wallpaper
    list = def ? FindWindowEx(def, 0, L"SysListView32", 0) : 0; return list != 0;
}

static ComPtr<IFolderView2> deskView() {
    ComPtr<IShellWindows> w; ComPtr<IDispatch> d; ComPtr<IServiceProvider> s; ComPtr<IShellBrowser> b; ComPtr<IShellView> v; ComPtr<IFolderView2> f; if (FAILED(CoCreateInstance(CLSID_ShellWindows, 0, CLSCTX_ALL, IID_PPV_ARGS(&w)))) return f;
    VARIANT a{}, e{}; a.vt = VT_I4; a.lVal = CSIDL_DESKTOP; long h; if (w->FindWindowSW(&a, &e, SWC_DESKTOP, &h, SWFO_NEEDDISPATCH, &d) != S_OK || !d || FAILED(d.As(&s)) || FAILED(s->QueryService(SID_STopLevelBrowser, IID_PPV_ARGS(&b))) || FAILED(b->QueryActiveShellView(&v))) return f;
    v.As(&f); return f;
}
static Str nameOf(IShellFolder* f, PCUITEMID_CHILD p, DWORD how) { STRRET s; PWSTR n = 0; Str r; if (SUCCEEDED(f->GetDisplayNameOf(p, how, &s)) && SUCCEEDED(StrRetToStr(&s, p, &n))) { r = n; CoTaskMemFree(n); } return r; }

static DeskList readDesk() {
    DeskList r; auto f = deskView(); ComPtr<IShellFolder> sf; HWND a, b, list; int n = 0; if (!f || !deskWindows(a, b, list) || FAILED(SHGetDesktopFolder(&sf)) || FAILED(f->ItemCount(SVGIO_ALLVIEW, &n))) return r;
    FOLDERVIEWMODE m; f->GetViewModeAndIconSize(&m, &r.icon); r.icon = std::min(256, std::max(16, r.icon)); POINT sp; if (SUCCEEDED(f->GetSpacing(&sp)) && sp.x > 10 && sp.y > 10) r.space = { sp.x, sp.y }; DWORD fl = 0; if (SUCCEEDED(f->GetCurrentFolderFlags(&fl))) r.grid = (fl & FWF_SNAPTOGRID) != 0;
    RECT o; GetWindowRect(list, &o); static std::mutex lock; static std::map<Str, std::pair<ULONGLONG, int>> kinds;
    for (int i = 0; i < n; i++) {
        PITEMID_CHILD p = 0; if (FAILED(f->Item(i, &p)) || !p) return r; DeskItem d; d.path = nameOf(sf.Get(), p, SHGDN_FORPARSING); d.name = nameOf(sf.Get(), p, SHGDN_NORMAL); f->GetItemPosition(p, &d.at); d.at.x += o.left; d.at.y += o.top;
        SFGAOF at = SFGAO_FOLDER | SFGAO_STREAM | SFGAO_HIDDEN; PCUITEMID_CHILD c = p; if (SUCCEEDED(sf->GetAttributesOf(1, &c, &at))) { d.folder = (at & SFGAO_FOLDER) && !(at & SFGAO_STREAM); d.ghost = (at & SFGAO_HIDDEN) != 0; } CoTaskMemFree(p); if (d.path.empty()) continue;
        WIN32_FILE_ATTRIBUTE_DATA w; if (d.path[0] != L':' && GetFileAttributesEx(d.path.c_str(), GetFileExInfoStandard, &w)) d.time = (ULONGLONG)w.ftLastWriteTime.dwHighDateTime << 32 | w.ftLastWriteTime.dwLowDateTime;
        std::lock_guard<std::mutex> l(lock); auto& k = kinds[lower(d.path)]; if (!k.second || k.first != d.time) k = { d.time, kindOf(d.path, d.folder) }; d.kind = k.second; r.v.push_back(d);
    }
    r.ok = true; return r;
}
void deskRead(HWND to) { background([to] { auto* r = new DeskList(readDesk()); if (!PostMessage(to, WM_F_DESK, 0, (LPARAM)r)) delete r; }); }

// ---- a list of where Explorer has everything ----
static Str savedDir() { return backupFolder() + L"\\Desktop Icons"; }
bool deskSaveIcons(const DeskList& d, Str& err) {
    Str o = L"; Where Explorer's desktop icons were. StormDock doesn't move them; this is here to be safe.\r\n"; for (auto& i : d.v) o += std::to_wstring(i.at.x) + L"," + std::to_wstring(i.at.y) + L"," + i.path + L"\r\n"; o += L"; End " + std::to_wstring(d.v.size()) + L"\r\n";
    auto old = deskSaved(); Str t; if (!old.empty() && readTextFile(old[0].path, t) && t == o) return true;
    SYSTEMTIME n; GetLocalTime(&n); wchar_t f[80]; swprintf_s(f, L"\\Icons %04d-%02d-%02d %02d-%02d-%02d.txt", n.wYear, n.wMonth, n.wDay, n.wHour, n.wMinute, n.wSecond); SHCreateDirectoryEx(0, savedDir().c_str(), 0);
    if (!writeSafe(savedDir() + f, o)) { err = L"A list of where your desktop icons are couldn't be written to " + savedDir() + L", so nothing was changed."; return false; }
    for (size_t i = 30; i + 1 < old.size(); i++) DeleteFile(old[i].path.c_str()); return true;        // the newest 31, and always the very first
}
std::vector<SavedIcons> deskSaved() {
    std::vector<Str> v; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((savedDir() + L"\\Icons *.txt").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do v.push_back(f.cFileName); while (FindNextFile(h, &f)); FindClose(h); } std::sort(v.rbegin(), v.rend());
    std::vector<SavedIcons> r; for (auto& n : v) if (n.size() == 29) { Str w = n.substr(6, 19); for (size_t i = 11; i < w.size(); i++) if (w[i] == L'-') w[i] = L':'; r.push_back({ savedDir() + L"\\" + n, w }); } return r;
}
void deskPutBack(const Str& file, HWND to) {
    background([file, to] {
        int done = -1; Str t; auto f = deskView(); ComPtr<IShellFolder> sf; int n = 0; HWND a, b, list;
        if (readTextFile(file, t) && t.find(L"; End ") != Str::npos && f && deskWindows(a, b, list) && SUCCEEDED(SHGetDesktopFolder(&sf)) && SUCCEEDED(f->ItemCount(SVGIO_ALLVIEW, &n))) {
            std::map<Str, POINT> at; for (size_t p = 0; p < t.size(); ) { size_t e = t.find(L"\r\n", p); if (e == Str::npos) e = t.size(); Str l = t.substr(p, e - p); p = e + 2; size_t c = l.find(L','), g = c == Str::npos ? c : l.find(L',', c + 1); if (g != Str::npos && l[0] != L';') at[lower(l.substr(g + 1))] = { _wtoi(l.c_str()), _wtoi(l.c_str() + c + 1) }; }
            RECT o; GetWindowRect(list, &o); std::vector<PITEMID_CHILD> id; std::vector<POINT> pt; for (int i = 0; i < n; i++) { PITEMID_CHILD p = 0; if (FAILED(f->Item(i, &p)) || !p) continue; auto k = at.find(lower(nameOf(sf.Get(), p, SHGDN_FORPARSING))); if (k == at.end()) { CoTaskMemFree(p); continue; } id.push_back(p); pt.push_back({ k->second.x - o.left, k->second.y - o.top }); }
            if (id.empty()) done = 0; else if (SUCCEEDED(f->SelectAndPositionItems((UINT)id.size(), (PCUITEMID_CHILD_ARRAY)id.data(), pt.data(), SVSI_POSITIONITEM))) done = (int)id.size(); for (auto p : id) CoTaskMemFree(p);
        }
        PostMessage(to, WM_F_SAVED, 0, done);
    });
}

// ---- hiding them ----
static bool alive(DWORD pid) { HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid); if (!p) return false; bool r = WaitForSingleObject(p, 0) == WAIT_TIMEOUT; CloseHandle(p); return r; }
// EnableWindow tells the list, which then redraws itself; on Windows 10 that loses the wallpaper, leaving the desktop black. The style alone shuts it off
static void shut(HWND list, bool on) { LONG_PTR s = GetWindowLongPtr(list, GWL_STYLE); SetWindowLongPtr(list, GWL_STYLE, on ? s | WS_DISABLED : s & ~(LONG_PTR)WS_DISABLED); if (!on) return; MSG m; PeekMessage(&m, 0, 0, 0, PM_NOREMOVE); DWORD it = GetWindowThreadProcessId(list, 0), me = GetCurrentThreadId(); if (AttachThreadInput(me, it, TRUE)) { if (GetFocus() == list) SetFocus(0); AttachThreadInput(me, it, FALSE); } }       // and it must not keep the keyboard
static void showIcons(HWND list) {          // unless the user has Show Desktop Icons turned off in Explorer
    RemoveProp(list, OWNER); RemoveProp(list, GUARD); shut(list, false); DWORD off = 0, n = sizeof off; RegGetValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"HideIcons", RRF_RT_REG_DWORD, 0, &off, &n); if (!off) ShowWindow(list, SW_SHOWNA);
}
static Str eventName(DWORD pid, int serial, const wchar_t* what) { return L"Local\\StormDock Fences " + std::to_wstring(pid) + L" " + std::to_wstring(serial) + L" " + what; }

int guardMain(DWORD pid, int serial, bool started) {
    if (!started) {
        wchar_t me[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH); Str l = L"\"" + Str(me) + L"\" --fence-guard " + std::to_wstring(pid) + L" " + std::to_wstring(serial) + L" run"; STARTUPINFO si{ sizeof si }; PROCESS_INFORMATION pi{};
        if (CreateProcess(me, &l[0], 0, 0, FALSE, 0, 0, 0, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } return 0;
    }
    HANDLE own = OpenProcess(SYNCHRONIZE, FALSE, pid), off = OpenEvent(SYNCHRONIZE, FALSE, eventName(pid, serial, L"off").c_str()), again = OpenEvent(SYNCHRONIZE, FALSE, eventName(pid, serial, L"again").c_str()), on = OpenEvent(EVENT_MODIFY_STATE, FALSE, eventName(pid, serial, L"on").c_str());
    if (!own || !off || !again || !on) return 1; SetProcessShutdownParameters(0x100, 0);      // Windows closes StormDock first
    HANDLE w[4] = { own, off, again, 0 }; int tries = 0;
    for (;;) {
        HWND a, b, list = 0; DWORD wait = INFINITE, n = 3; if (w[3]) { CloseHandle(w[3]); w[3] = 0; }
        if (deskWindows(a, b, list)) {
            DWORD who = (DWORD)(UINT_PTR)GetProp(list, OWNER); if (who && who != pid && (w[3] = OpenProcess(SYNCHRONIZE, FALSE, who)) != 0 && WaitForSingleObject(w[3], 0) == WAIT_TIMEOUT) { n = 4; wait = 1000; }      // another StormDock has them: wait for it to let go
            else if (SetProp(list, OWNER, (HANDLE)(UINT_PTR)pid)) { SetProp(list, GUARD, (HANDLE)(UINT_PTR)GetCurrentProcessId()); shut(list, true); ShowWindow(list, SW_HIDE); SetEvent(on); tries = 0; SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); }
        } else if (++tries < 180) wait = 1000;               // Explorer is still starting
        DWORD r = WaitForMultipleObjects(n, w, FALSE, wait); if (r == WAIT_OBJECT_0 || r == WAIT_OBJECT_0 + 1 || r == WAIT_FAILED) break;
    }
    HWND a, b, list; if (deskWindows(a, b, list) && (DWORD)(UINT_PTR)GetProp(list, OWNER) == pid) showIcons(list); return 0;
}

static struct { int serial = 0; HANDLE off = 0, again = 0, on = 0, waitOn = 0, guard = 0, waitGuard = 0; HWND to = 0; } g;
static void CALLBACK takenNow(void*, BOOLEAN) { PostMessage(g.to, WM_F_TAKEN, g.serial, 0); }
static void CALLBACK guardGone(void* s, BOOLEAN) { PostMessage(g.to, WM_F_GUARDGONE, (WPARAM)(INT_PTR)s, 0); }
static void dropGuard() { if (g.waitOn) UnregisterWaitEx(g.waitOn, INVALID_HANDLE_VALUE); if (g.waitGuard) UnregisterWaitEx(g.waitGuard, INVALID_HANDLE_VALUE); for (HANDLE* h : { &g.off, &g.again, &g.on, &g.guard }) { if (*h) CloseHandle(*h); *h = 0; } g.waitOn = g.waitGuard = 0; }
void deskTake(HWND to) {
    dropGuard(); g.to = to; g.serial++; DWORD me = GetCurrentProcessId(); g.off = CreateEvent(0, TRUE, FALSE, eventName(me, g.serial, L"off").c_str()); g.again = CreateEvent(0, FALSE, FALSE, eventName(me, g.serial, L"again").c_str()); g.on = CreateEvent(0, FALSE, FALSE, eventName(me, g.serial, L"on").c_str());
    RegisterWaitForSingleObject(&g.waitOn, g.on, takenNow, 0, INFINITE, WT_EXECUTEDEFAULT); wchar_t exe[MAX_PATH]; GetModuleFileName(0, exe, MAX_PATH); Str l = L"\"" + Str(exe) + L"\" --fence-guard " + std::to_wstring(me) + L" " + std::to_wstring(g.serial) + L" start"; STARTUPINFO si{ sizeof si }; PROCESS_INFORMATION pi{};
    if (CreateProcess(exe, &l[0], 0, 0, FALSE, 0, 0, 0, &si, &pi)) { CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
}
void deskGuarded(HWND) {
    if (g.waitGuard) return; HWND a, b, list; if (!deskWindows(a, b, list)) return; DWORD p = (DWORD)(UINT_PTR)GetProp(list, GUARD); g.guard = p ? OpenProcess(SYNCHRONIZE, FALSE, p) : 0; if (g.guard) RegisterWaitForSingleObject(&g.waitGuard, g.guard, guardGone, (void*)(INT_PTR)g.serial, INFINITE, WT_EXECUTEONLYONCE);
}
void deskAgain() { if (g.again) SetEvent(g.again); }
void deskRelease() { if (g.off) SetEvent(g.off); dropGuard(); g.serial++; }
void deskRescue() { background([] { HWND a, b, list; if (!deskWindows(a, b, list)) return; DWORD p = (DWORD)(UINT_PTR)GetProp(list, OWNER); if (p && !alive(p)) showIcons(list); }); }

// ---- double-clicks on the bare desktop ----
static HWND clickTo; static DWORD clickThread; static HHOOK clickHook; static DWORD lastAt; static POINT lastPt;
static bool bare(POINT p) { HWND h = WindowFromPoint(p); wchar_t c[40] = L""; if (h) GetClassName(GetAncestor(h, GA_ROOT), c, 40); return !wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW"); }
static void clicked(POINT p, DWORD at) {
    if (!bare(p)) { lastAt = 0; return; } if (lastAt && at - lastAt <= GetDoubleClickTime() && abs(p.x - lastPt.x) <= GetSystemMetrics(SM_CXDOUBLECLK) && abs(p.y - lastPt.y) <= GetSystemMetrics(SM_CYDOUBLECLK)) { lastAt = 0; PostMessage(clickTo, WM_F_DOUBLE, 0, 0); return; } lastAt = at ? at : 1; lastPt = p;
}
static LRESULT CALLBACK mouseHook(int n, WPARAM w, LPARAM l) { if (n == HC_ACTION && w == WM_LBUTTONDOWN) { auto* m = (MSLLHOOKSTRUCT*)l; clicked(m->pt, m->time); } return CallNextHookEx(0, n, w, l); }
void deskClicks(HWND to, bool on, bool first) {
    clickTo = to; if (!clickThread) {
        if (!on) return; HANDLE up = CreateEvent(0, FALSE, FALSE, 0), t = CreateThread(0, 65536, [](void* up) -> DWORD {
            SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); MSG m; PeekMessage(&m, 0, 0, 0, PM_NOREMOVE); SetEvent((HANDLE)up);
            while (GetMessage(&m, 0, 0, 0)) if (m.message == WM_APP) { if (m.wParam && !clickHook) { lastAt = 0; if (m.lParam) { POINT p; GetCursorPos(&p); clicked(p, m.time); } clickHook = SetWindowsHookEx(WH_MOUSE_LL, mouseHook, hInst, 0); } else if (!m.wParam && clickHook) { UnhookWindowsHookEx(clickHook); clickHook = 0; } } return 0;
        }, up, STACK_SIZE_PARAM_IS_A_RESERVATION, &clickThread); if (t) { WaitForSingleObject(up, 2000); CloseHandle(t); } CloseHandle(up);
    }
    PostThreadMessage(clickThread, WM_APP, on, first);
}
