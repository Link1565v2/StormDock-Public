// Where backups go. The usual place is StormDock Backups in Documents; another folder on this PC can be chosen in Settings or in the
// installer. The choice is kept in the registry (HKCU\Software\StormDock), not with the settings: when those are lost it says where the
// backups to put back are. A folder that can't be used just now, such as one on an unplugged drive, never stops a backup: it goes to the usual place.
#include "common.h"
#include <mutex>

static const wchar_t* const KEY = L"Software\\StormDock", * const PLACE = L"BackupFolder", * const FROM = L"MoveBackupsFrom";      // FROM: written by the installer, for the next start to do
static std::mutex placeLock; static Str chosen; static bool known = false;

static Str recalled(const wchar_t* name) { wchar_t b[1024]; DWORD n = sizeof b; if (RegGetValue(HKEY_CURRENT_USER, KEY, name, RRF_RT_REG_SZ, 0, b, &n)) return L""; Str s = b; while (s.size() > 3 && s.back() == L'\\') s.pop_back(); return s; }
static bool remember(const wchar_t* name, const Str& v) {
    if (v.empty()) {
        LSTATUS e = RegDeleteKeyValue(HKEY_CURRENT_USER, KEY, name); HKEY k; DWORD subs = 1, values = 1;
        if (!RegOpenKeyEx(HKEY_CURRENT_USER, KEY, 0, KEY_READ, &k)) { bool none = !RegQueryInfoKey(k, 0, 0, 0, &subs, 0, 0, &values, 0, 0, 0, 0) && !subs && !values; RegCloseKey(k); if (none) RegDeleteKey(HKEY_CURRENT_USER, KEY); }       // Windows would delete it with values still in it
        return !e || e == ERROR_FILE_NOT_FOUND;
    }
    return !RegSetKeyValue(HKEY_CURRENT_USER, KEY, name, REG_SZ, v.c_str(), (DWORD)(v.size() + 1) * 2) && recalled(name) == v;
}
static bool local(const Str& p) { return p.size() > 3 && p[1] == L':' && p[2] == L'\\' && netHost(p).empty(); }      // the dock's own thread writes here, so never on another PC
bool sameFolder(Str a, Str b) { while (a.size() > 3 && a.back() == L'\\') a.pop_back(); while (b.size() > 3 && b.back() == L'\\') b.pop_back(); return !_wcsicmp(a.c_str(), b.c_str()); }

Str backupUsual() {
    static const Str dir = [] {                         // a different folder tree from the settings, so losing one leaves the other
        if (ownData) return dataDir + L"\\Backups"; PWSTR p = 0; Str d; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, 0, &p))) d = Str(p) + L"\\StormDock Backups"; else d = dataDir + L"\\Backups"; CoTaskMemFree(p); return d;
    }(); return dir;
}
Str backupFolder() { std::lock_guard<std::mutex> l(placeLock); if (!known) { known = true; if (!ownData) { Str s = recalled(PLACE); if (local(s)) chosen = s; } } return chosen.empty() ? backupUsual() : chosen; }
std::vector<Str> backupPlaces() {       // everywhere to look for backups to put back
    std::vector<Str> v{ backupFolder() }; if (!sameFolder(v[0], backupUsual())) v.push_back(backupUsual()); if (!ownData) { Str f = recalled(FROM); if (local(f)) { bool in = false; for (auto& k : v) in |= sameFolder(k, f); if (!in) v.push_back(f); } } return v;
}

// StormDock's own files in a backup folder, by the names it gives them. Anything else in there belongs to someone else.
std::vector<Str> backupFiles(const Str& dir) {
    static const wchar_t* const own[][2] = { { L"", L"StormDock \?\?\?\?-\?\?-\?\? \?\?-\?\?-\?\?-\?\?\?.ini" }, { L"Desktop Icons\\", L"Icons \?\?\?\?-\?\?-\?\? \?\?-\?\?-\?\?.txt" }, { L"Windows Icons\\", L"First \?\?\?\?-\?\?-\?\? \?\?-\?\?-\?\?.txt" }, { L"Windows Icons\\", L"Icons \?\?\?\?-\?\?-\?\? \?\?-\?\?-\?\?.txt" }, { L"Saved Setups\\", L"* \?\?\?\?-\?\?-\?\? \?\?-\?\?-\?\?-\?\?\?.stormdock" }, { L"Saved Setups\\", L"* \?\?\?\?-\?\?-\?\? \?\?-\?\?-\?\?-\?\?\? (Deleted).stormdock" }, { L"Window Skins\\", L"* \?\?\?\?-\?\?-\?\? \?\?-\?\?-\?\?-\?\?\?.stormskin" } };
    std::vector<Str> v; for (auto& o : own) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((dir + L"\\" + o[0] + o[1]).c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue; do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) v.push_back(Str(o[0]) + f.cFileName); while (FindNextFile(h, &f)); FindClose(h); } return v;
}
static bool bytes(const Str& f, std::string& o) { HANDLE h = CreateFile(f.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; DWORD n = GetFileSize(h, 0), got = 0; bool ok = n != INVALID_FILE_SIZE; if (ok) { o.resize(n); ok = ReadFile(h, &o[0], n, &got, 0) && got == n; } CloseHandle(h); return ok; }
static bool alike(const Str& a, const Str& b) { std::string x, y; return bytes(a, x) && bytes(b, y) && x == y; }

// Copies them all and checks each copy. done: the ones now in both places. False = they couldn't all be copied, and what was is taken away again.
static bool copyAll(const Str& from, const Str& to, std::vector<Str>& done) {
    std::vector<Str> made; bool ok = true; for (auto& n : backupFiles(from)) {
        Str a = from + L"\\" + n, b = to + L"\\" + n; size_t c = n.find(L'\\'); if (c != Str::npos) CreateDirectory((to + L"\\" + n.substr(0, c)).c_str(), 0);
        if (PathFileExists(b.c_str())) { if (alike(a, b)) done.push_back(n); continue; }        // a different file of the same name: both stay
        if (!CopyFile(a.c_str(), b.c_str(), TRUE)) { ok = false; break; } made.push_back(b); HANDLE h = CreateFile(b.c_str(), GENERIC_WRITE, 0, 0, OPEN_EXISTING, 0, 0); ok = h != INVALID_HANDLE_VALUE && FlushFileBuffers(h); if (h != INVALID_HANDLE_VALUE) CloseHandle(h); if (!ok || !alike(a, b)) { ok = false; break; } done.push_back(n);
    }
    if (!ok) { for (auto& b : made) DeleteFile(b.c_str()); done.clear(); } return ok;
}
static void takeAway(const Str& from, const std::vector<Str>& done) { for (auto& n : done) DeleteFile((from + L"\\" + n).c_str()); for (auto s : { L"\\Desktop Icons", L"\\Windows Icons", L"\\Saved Setups", L"\\Window Skins", L"" }) RemoveDirectory((from + s).c_str()); }     // folders only when they're empty

bool backupSetFolder(const Str& to, bool move, Str& err) {
    Str from = backupFolder(); if (sameFolder(from, to)) return true; HCURSOR was = SetCursor(LoadCursor(0, IDC_WAIT)); std::vector<Str> done; bool ok = false; SHCreateDirectoryEx(0, to.c_str(), 0); Str probe = to + L"\\StormDock check.tmp";
    if (!writeSafe(probe, L"check")) err = L"StormDock can't save anything in:\n" + to + L"\n\nChoose a folder you can change files in. Nothing was changed.";
    else if (DeleteFile(probe.c_str()), move && !copyAll(from, to, done)) err = L"Your backups couldn't all be copied to:\n" + to + L"\n\nThey are still where they were, and nothing was changed.";
    else if (!ownData && !remember(PLACE, sameFolder(to, backupUsual()) ? Str() : to)) err = L"Windows wouldn't keep the choice. Your backups are still in the old folder.";
    else { { std::lock_guard<std::mutex> l(placeLock); chosen = sameFolder(to, backupUsual()) ? Str() : to; } takeAway(from, done); backupCurrent(); ok = true; }
    SetCursor(was); return ok;
}
// The installer's choice, at the next start. It's tried again another time if it can't be done now; until then backups in the old folder are still found.
void backupArrive(Str& note) {
    if (ownData) return; Str from = recalled(FROM), to = backupFolder(); if (from.empty()) return; if (!local(from) || sameFolder(from, to) || backupFiles(from).empty()) { remember(FROM, L""); return; }
    std::vector<Str> done; SHCreateDirectoryEx(0, to.c_str(), 0); if (copyAll(from, to, done)) { takeAway(from, done); remember(FROM, L""); } else note = L"Your backups couldn't be moved to " + to + L" yet. They are safe in " + from + L", and StormDock tries again when it next starts.";
}
