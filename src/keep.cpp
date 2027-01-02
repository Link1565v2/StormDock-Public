// Keeping the themes and fences on without the dock, and keeping them out of Windows' way.
// - In the background StormDock has no dock and no icon by the clock. Opening StormDock again brings both back. At sign-in it comes back as it was left,
//   which --as-before in the startup entry tells it: without that, somebody opened it.
// - Skins, StormDock's Start and fences wait (they are "held") after Windows was updated, while Windows is being set up, in Safe Mode, when Shift is held as StormDock
//   starts, when there is a file called Themes Off.txt, and when Explorer keeps stopping. Windows then has its own look and nothing of StormDock's is in any program.
// - The guard is a small second StormDock that sleeps until this one ends. If that was so sudden that the skins' helpers went with it, it puts Windows' taskbar,
//   windows and colour back. A go-between starts it and ends at once, so ending StormDock's process tree doesn't take the guard with it.
// Nothing here is loaded by Windows itself, so an update has nothing of StormDock's to trip over.
#include "common.h"
#include "skins.h"
#include "skin/skinrules.h"
#include <tlhelp32.h>

bool inBack; static bool asBefore; static int held; static bool buildNoted;
enum { H_SAFE = 1, H_SHIFT, H_FILE, H_SETUP, H_UPDATED, H_RESTART, H_EXPLORER };
enum { T_KEEPASK = 81, T_KEEPLOOK = 82, T_KEEPICON = 83 };
void skinTidyUp(); void trayShow(bool on); void skinAccentRescue(); void skinAccentRegFile(Str& file);

static Str keepFile() { return dataDir + L"\\window-skins.state"; }
static Str noted(const wchar_t* k) { wchar_t b[80]; GetPrivateProfileString(L"Keep", k, L"", b, 80, keepFile().c_str()); return b; }
static void note(const wchar_t* k, const Str& v) { WritePrivateProfileString(L"Keep", k, v.c_str(), keepFile().c_str()); }
static DWORD regNumber(const wchar_t* key, const wchar_t* name) { DWORD v = 0, n = sizeof v; return RegGetValue(HKEY_LOCAL_MACHINE, key, name, RRF_RT_REG_DWORD, 0, &v, &n) ? 0 : v; }
static bool regThere(const wchar_t* key) { HKEY k; if (RegOpenKeyEx(HKEY_LOCAL_MACHINE, key, 0, KEY_QUERY_VALUE, &k)) return false; RegCloseKey(k); return true; }
// What a test copy should believe, from keep-test.ini in its own settings folder. Never looked at otherwise
static bool pretend(const wchar_t* k, Str& v) { if (!testMode) return false; wchar_t b[80]; GetPrivateProfileString(L"Pretend", k, L"", b, 80, (dataDir + L"\\keep-test.ini").c_str()); v = b; return *b != 0; }

static Str windowsBuild() {
    Str p; if (pretend(L"Build", p)) return p; wchar_t b[40]; DWORD n = sizeof b; const wchar_t* k = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion"; if (RegGetValue(HKEY_LOCAL_MACHINE, k, L"CurrentBuild", RRF_RT_REG_SZ, 0, b, &n)) return L""; return Str(b) + L"." + std::to_wstring(regNumber(k, L"UBR"));
}
static bool settingUp() {        // a version upgrade, or Windows still finishing one
    Str p; if (pretend(L"Setup", p)) return p == L"1"; if (regNumber(L"SYSTEM\\Setup", L"SystemSetupInProgress")) return true;
    wchar_t s[80]; DWORD n = sizeof s; if (!RegGetValue(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Setup\\State", L"ImageState", RRF_RT_REG_SZ, 0, s, &n) && _wcsicmp(s, L"IMAGE_STATE_COMPLETE")) return true;
    bool r = false; HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (h == INVALID_HANDLE_VALUE) return false; PROCESSENTRY32 e{ sizeof e }; if (Process32First(h, &e)) do r = !_wcsicmp(e.szExeFile, L"SetupHost.exe"); while (!r && Process32Next(h, &e)); CloseHandle(h); return r;
}
static bool restartWaiting() { Str p; if (pretend(L"Restart", p)) return p == L"1"; return regThere(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Component Based Servicing\\RebootPending") || regThere(L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\WindowsUpdate\\Auto Update\\RebootRequired"); }
static bool offFile() {
    wchar_t me[MAX_PATH]; DWORD n = GetModuleFileName(0, me, MAX_PATH); Str d = n && n < MAX_PATH ? Str(me).substr(0, Str(me).rfind(L'\\')) : L""; for (const Str& f : { dataDir, d }) if (!f.empty() && PathFileExists((f + L"\\Themes Off.txt").c_str())) return true; return false;
}
static bool anything() { return cfg.skins || cfg.startOn || cfg.fences; }
static Str kept() { bool t = cfg.skins || cfg.startOn; return t && cfg.fences ? L"Themes And Fences" : cfg.fences ? L"Fences" : L"Themes"; }

bool keepHeld(bool fences) { return held && !(fences && (held == H_SETUP || held == H_RESTART)); }        // fences touch no other program, so they needn't wait for Setup or a restart
Str keepWhy() {
    switch (held) {
    case H_SAFE: return L"Window skins, Start and fences stay off while Windows is in Safe Mode.";
    case H_SHIFT: return L"They are off for now, because Shift was held while StormDock started.";
    case H_FILE: return L"They are off because there is a file called Themes Off.txt in StormDock's folder. Delete it to have them back.";
    case H_SETUP: return L"Window skins and Start are waiting, because Windows is installing a new version.";
    case H_UPDATED: return L"Windows was updated, so window skins, Start and fences are waiting for you to turn them on.";
    case H_RESTART: return L"Window skins and Start are waiting, because Windows has to restart to finish an update.";
    case H_EXPLORER: return L"Window skins, Start and fences are off, because Windows Explorer stopped three times within ten minutes."; } return L"";
}
bool keepCanRelease() { return held && held != H_SAFE && held != H_FILE; }
static void applyAll() { skinsApply(); startApply(); fencesApply(); uiRefresh(); }
static void hold(int why) { if (held == why) return; held = why; applyAll(); }
void keepRelease() { if (!keepCanRelease()) return; if (held == H_UPDATED) note(L"Windows", windowsBuild()); held = 0; applyAll(); }

bool keepArg(const Str& s) { if (s != L"--as-before") return false; asBefore = true; return true; }
bool keepAsBefore() { return asBefore; }
void keepStart() {         // before anything of StormDock's shows
    inBack = asBefore && noted(L"Background") == L"1" && anything(); if (!asBefore && noted(L"Background") == L"1") note(L"Background", L"0"); Str now = windowsBuild(), was = noted(L"Windows");
    if (GetSystemMetrics(SM_CLEANBOOT)) held = H_SAFE; else if (!testMode && GetAsyncKeyState(VK_SHIFT) & 0x8000) held = H_SHIFT; else if (offFile()) held = H_FILE; else if (settingUp()) held = H_SETUP;
    else if (!was.empty() && !now.empty() && was != now && cfg.askUpdated && anything()) held = H_UPDATED; else if (asBefore && restartWaiting()) held = H_RESTART;
    if (!now.empty() && was != now && (was.empty() || !cfg.askUpdated || !anything())) note(L"Windows", now);
}
static DWORD explorerNow() { DWORD p = 0; skinTrays([&](HWND t) { if (!p) GetWindowThreadProcessId(t, &p); }); return p; }
static DWORD explorerWas;
void keepRunning() {       // once it is up
    explorerWas = explorerNow(); SetCoalescableTimer(hMain, T_KEEPLOOK, 60000, 0, 20000); if (held && held != H_FILE && held != H_SAFE && anything()) SetTimer(hMain, T_KEEPASK, testMode ? 1500 : 5000, 0); if (inBack) SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
}
void keepExplorer() {      // Explorer has made a new taskbar. It says so when only the scaling changed, too
    static std::vector<ULONGLONG> times; DWORD p = explorerNow(); if (!p || p == explorerWas) return; explorerWas = p; if (held || !(cfg.skins || cfg.fences)) return; ULONGLONG n = GetTickCount64(); times.push_back(n); while (!times.empty() && n - times[0] > 600000) times.erase(times.begin()); if (times.size() < 3) return;
    times.clear(); hold(H_EXPLORER); trayNote(L"Themes And Fences Were Turned Off", L"Windows Explorer stopped three times within ten minutes. Click here to turn them back on.", 15);
}
bool keepMessage(UINT m, WPARAM w) {
    if (m != WM_TIMER || (w != T_KEEPASK && w != T_KEEPLOOK && w != T_KEEPICON)) return false;
    if (w == T_KEEPICON) { KillTimer(hMain, w); if (inBack) trayShow(false); return true; }
    if (w == T_KEEPLOOK) { if (held && held != H_SETUP) return true; bool up = settingUp(); if (up && !held) { hold(H_SETUP); if (cfg.skins || cfg.startOn) trayNote(L"Themes Are Waiting For Windows", L"Windows is installing a new version, so it has its own look until that's done.", 15); } else if (!up && held == H_SETUP) hold(0); return true; }
    KillTimer(hMain, w); if (held != H_UPDATED) { if (held == H_SHIFT || held == H_RESTART) trayNote(held == H_SHIFT ? L"Themes And Fences Are Off For Now" : L"Themes Are Waiting For A Restart", held == H_SHIFT ? L"Shift was held while StormDock started. Click here to turn them on." : L"Windows has to restart to finish an update. Click here to turn them on anyway.", 15); return true; }
    static bool asking = false; if (asking) return true; asking = true; int a = ask(0, L"Windows Was Updated. Turn " + kept() + L" Back On?", L"StormDock left Windows with its own look in case the update doesn't suit them. If anything looks wrong afterwards, hold Shift while StormDock starts and they stay off.\n\nYou can also turn them on later in Settings \u203A General.", { L"Turn On", L"Not Now" }); asking = false; if (a == 0 && held == H_UPDATED) keepRelease(); return true;
}

// ---- without the dock ----
bool keepOffers() { return anything() && !held && !inBack; }
Str keepName() { return L"Close The Dock, Keep " + kept(); }
void keepGo() {
    if (!keepOffers()) return; inBack = true; note(L"Background", L"1"); bool starts = startsWithWindows(); if (starts) setStartWithWindows(true);        // (the entry may be from before --as-before)
    dockLayout(); trayNote(cfg.fences && !cfg.skins && !cfg.startOn ? L"Your Fences Stay On" : cfg.fences ? L"Your Themes And Fences Stay On" : L"Your Themes Stay On", starts ? L"Open StormDock again to bring the dock back." : L"Open StormDock again to bring the dock back. They end when you sign out, as StormDock doesn't start with Windows."); SetTimer(hMain, T_KEEPICON, 15000, 0); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1);
}
void keepLeave() { if (!inBack) return; inBack = false; note(L"Background", L"0"); KillTimer(hMain, T_KEEPICON); trayShow(true); dockLayout(); dockReveal(true); }
void keepNoteShown() { if (inBack) { trayShow(true); SetTimer(hMain, T_KEEPICON, 15000, 0); } }       // a note needs the icon by the clock while it shows
void keepExit(HWND o) {       // Exit StormDock in Settings
    if (keepOffers()) { int a = ask(o, L"Close StormDock?", L"The dock can close on its own. " + Str(cfg.fences && (cfg.skins || cfg.startOn) ? L"Your themes and fences stay on" : cfg.fences ? L"Your fences stay on" : L"Your themes stay on") + L", and opening StormDock again brings the dock back.", { L"Keep " + kept(), L"Close Everything", L"Cancel" }); if (a == 0) { uiClose(); keepGo(); return; } if (a != 1) return; }
    PostMessage(hMain, WM_CLOSE, 0, 0);
}

// ---- the guard ----
static Str lockName() { Str key = dataDir; CharLowerBuff(&key[0], (DWORD)key.size()); for (auto& c : key) if (c == L'\\') c = L'/'; return L"Local\\StormDock " + key; }
static bool there(const Str& mutex) { HANDLE h = OpenMutex(SYNCHRONIZE, FALSE, mutex.c_str()); if (h) CloseHandle(h); return h != 0; }
static bool runMe(const Str& extra) {
    wchar_t me[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH); Str l = L"\"" + Str(me) + L"\" " + extra; STARTUPINFO si{ sizeof si }; PROCESS_INFORMATION pi{}; if (!CreateProcess(me, &l[0], 0, 0, FALSE, 0, 0, 0, &si, &pi)) return false; CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return true;
}
void keepGuard() { static bool up = false; if (!up) up = runMe(L"--skin-guard " + std::to_wstring(GetCurrentProcessId()) + L" start \"" + dataDir + L"\""); }
static int guard(DWORD pid) {
    HANDLE d = OpenProcess(SYNCHRONIZE, FALSE, pid); SetProcessShutdownParameters(0x100, 0); SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); if (d) { WaitForSingleObject(d, INFINITE); CloseHandle(d); }
    for (int i = 0; i < 48 && (there(L"Local\\StormDockSkinHost64") || there(L"Local\\StormDockSkinHost32")); i++) { if (there(lockName())) return 0; Sleep(250); }        // the helpers are putting everything back themselves
    if (there(lockName())) return 0; HANDLE one = CreateMutex(0, FALSE, L"Local\\StormDockSkinHost64"); DWORD got = WaitForSingleObject(one, 0); if (got != WAIT_OBJECT_0 && got != WAIT_ABANDONED) return 0; skinTidyUp(); ReleaseMutex(one); CloseHandle(one); if (!there(lockName())) skinAccentRescue(); return 0;        // (a new StormDock's helper waits for that one)
}
bool keepRunArg(PWSTR* a, int n, int& code) {        // true when this run was one of the small ones
    if (n >= 5 && !wcscmp(a[1], L"--skin-guard")) { dataDir = a[4]; SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); DWORD pid = (DWORD)_wtoi(a[2]); code = wcscmp(a[3], L"start") ? guard(pid) : !runMe(L"--skin-guard " + std::to_wstring(pid) + L" run \"" + dataDir + L"\""); return true; }
    if (n == 2 && !wcscmp(a[1], L"--accent-back")) { PWSTR p = 0; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, 0, &p))) dataDir = Str(p) + L"\\StormDock"; CoTaskMemFree(p); if (dataDir.empty() || there(lockName())) { code = 2; return true; } skinAccentRescue(); code = 0; return true; } return false;
}
