// Icon packs in one file. Windows has its own tool for these (tar.exe, in System32 since 2018), so StormDock needs no code of its own to read a zip
// someone else made. It is opened into an empty folder in Temp, watched while that goes on, and anything in it that points somewhere else is taken out.
#include "sysicons.h"

static bool tarRun(const Str& args, const Str& dir, const std::function<bool()>& go) {
    wchar_t s[MAX_PATH]; GetSystemDirectory(s, MAX_PATH); Str exe = Str(s) + L"\\tar.exe", line = L"\"" + exe + L"\" " + args; STARTUPINFO si{ sizeof si }; PROCESS_INFORMATION p{}; if (!PathFileExists(exe.c_str()) || !CreateProcess(exe.c_str(), &line[0], 0, 0, FALSE, CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS, 0, dir.c_str(), &si, &p)) return false;
    bool ok = true; while (WaitForSingleObject(p.hProcess, 250) == WAIT_TIMEOUT) if (ok && !go()) { ok = false; TerminateProcess(p.hProcess, 1); } DWORD c = 1; GetExitCodeProcess(p.hProcess, &c); CloseHandle(p.hThread); CloseHandle(p.hProcess); return ok && !c;
}
static void weigh(const Str& d, ULONGLONG& size, int& files, int deep = 0) {       // and takes links out: a pack has no business pointing anywhere else
    WIN32_FIND_DATA f; HANDLE h = FindFirstFile((d + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do {
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue; Str p = d + L"\\" + f.cFileName; bool dir = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0; files++;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) { if (dir) RemoveDirectory(p.c_str()); else DeleteFile(p.c_str()); } else if (dir) { if (deep < 30) weigh(p, size, files, deep + 1); } else size += (ULONGLONG)f.nFileSizeHigh << 32 | f.nFileSizeLow;
    } while (FindNextFile(h, &f)); FindClose(h);
}
static void clearTree(const Str& d, int deep = 0) {
    WIN32_FIND_DATA f; HANDLE h = FindFirstFile((d + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do {
        if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..")) continue; Str p = d + L"\\" + f.cFileName; if (f.dwFileAttributes & FILE_ATTRIBUTE_READONLY) SetFileAttributes(p.c_str(), FILE_ATTRIBUTE_NORMAL);
        if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFile(p.c_str()); else if (f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT || deep > 60) RemoveDirectory(p.c_str()); else clearTree(p, deep + 1);
    } while (FindNextFile(h, &f)); FindClose(h); } RemoveDirectory(d.c_str());
}
void packClear(const Str& d) { clearTree(d); }
static const wchar_t* const TEMP = L"StormDock Pack ";
Str packTemp() { wchar_t t[MAX_PATH]; if (!GetTempPath(MAX_PATH, t)) return L""; for (int i = 0; i < 50; i++) { Str d = Str(t) + TEMP + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64() + i); if (CreateDirectory(d.c_str(), 0)) return d; } return L""; }
void packTempDone(const Str& d) { if (Str(PathFindFileName(d.c_str())).compare(0, wcslen(TEMP), TEMP) == 0) clearTree(d); }       // (only ever one packTemp made)

bool packOpen(const Str& file, const Str& dir, IconWork& w, Str& err) {
    const ULONGLONG MOST = 1ull << 30; const int FILES = 30000; ULONGLONG size = 0; int files = 0; auto fits = [&] { size = 0; files = 0; weigh(dir, size, files); w.done = files; return size < MOST && files < FILES; };
    bool ok = tarRun(L"-xf \"" + file + L"\" -C \"" + dir + L"\"", dir, [&] { return !w.stop && fits(); }); if (w.stop) return false; if (!fits()) { err = L"There's more in it than a pack would have (over 1 GB or 30,000 files), so StormDock stopped."; return false; }
    if (!ok) err = L"Windows couldn't open it. It may be damaged, have a password, or be a kind this Windows doesn't know. Unpack it yourself, then use A Whole Folder."; return ok;
}
bool packZip(const Str& dir, const Str& to, Str& err) {
    Str names; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((dir + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do if (wcscmp(f.cFileName, L".") && wcscmp(f.cFileName, L"..")) names += L" \"" + Str(f.cFileName) + L"\""; while (FindNextFile(h, &f)); FindClose(h); } Str t = packTemp(); if (t.empty() || names.empty()) { err = L"The Temp folder couldn't be used."; return false; }
    Str z = t + L"\\pack.zip"; bool ok = tarRun(L"-a -cf \"" + z + L"\" -C \"" + dir + L"\"" + names, dir, [] { return true; }); if (!ok) err = L"The .zip couldn't be made."; else if (!MoveFileEx(z.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED | MOVEFILE_WRITE_THROUGH)) { ok = false; err = L"It couldn't be written to:\n" + to; } packTempDone(t); return ok;
}
