// Values in Windows' settings: reading, writing, and keeping a record of what was there, so it can be put back. Shared by System Icons, and by Sounds and Cursors.
#pragma once
#include "common.h"

static Str num(int v) { return std::to_wstring(v); }
static bool same(const Str& a, const Str& b) { return !_wcsicmp(a.c_str(), b.c_str()); }
static Str leaf(const Str& p) { return PathFindFileName(p.c_str()); }
static std::vector<Str> split(const Str& s, wchar_t by) { std::vector<Str> v; for (size_t p = 0; p <= s.size(); ) { size_t e = s.find(by, p); if (e == Str::npos) e = s.size(); if (e > p) v.push_back(s.substr(p, e - p)); p = e + 1; } return v; }
static bool has(const Str& s, const Str& what) { return StrStrI(s.c_str(), what.c_str()) != 0; }

struct Val {                    // one value as it is or should be. missing: how many keys at the end of its path aren't there
    Str key, name; int state = 0, missing = 0; DWORD type = 0; std::string data; bool touched = false;         // state: 0 no such key, 1 the key but not the value, 2 there. touched: StormDock has changed it
    bool like(const Val& o) const { return state == o.state && (state != 2 || type == o.type && data == o.data) || state < 2 && o.state < 2; }
    Str text() const { if (state != 2 || type != REG_SZ && type != REG_EXPAND_SZ) return L""; Str s((const wchar_t*)data.data(), data.size() / 2); while (!s.empty() && !s.back()) s.pop_back(); return s; }
    void set(const Str& s, DWORD t = REG_SZ) { state = 2; missing = 0; type = t; data.assign((const char*)s.c_str(), (s.size() + 1) * 2); }
};
typedef std::vector<Val> Vals;
static bool keyThere(HKEY root, const Str& k) { HKEY h; if (RegOpenKeyEx(root, k.c_str(), 0, KEY_READ, &h)) return false; RegCloseKey(h); return true; }
static Val regRead(const Str& key, const Str& name, HKEY root = HKEY_CURRENT_USER) {
    Val v; v.key = key; v.name = name; HKEY h; if (RegOpenKeyEx(root, key.c_str(), 0, KEY_READ, &h)) { Str k = key; while (!k.empty() && !keyThere(root, k)) { v.missing++; size_t c = k.rfind(L'\\'); k.resize(c == Str::npos ? 0 : c); } return v; }
    v.state = 1; DWORD n = 0; if (!RegQueryValueEx(h, name.c_str(), 0, &v.type, 0, &n) && n < 1 << 20) { v.data.assign(n, 0); if (!RegQueryValueEx(h, name.c_str(), 0, &v.type, (BYTE*)&v.data[0], &n)) { v.data.resize(n); v.state = 2; } } RegCloseKey(h); return v;
}
static bool regWrite(const Val& v, HKEY root = HKEY_CURRENT_USER) {
    if (v.state == 2) { HKEY h; if (RegCreateKeyEx(root, v.key.c_str(), 0, 0, 0, KEY_SET_VALUE, 0, &h, 0)) return false; LSTATUS e = RegSetValueEx(h, v.name.c_str(), 0, v.type, (const BYTE*)v.data.data(), (DWORD)v.data.size()); RegCloseKey(h); return !e; }
    LSTATUS e = RegDeleteKeyValue(root, v.key.c_str(), v.name.c_str()); if (e && e != ERROR_FILE_NOT_FOUND && e != ERROR_PATH_NOT_FOUND) return false; Str k = v.key;
    for (int i = 0; i < v.missing && !k.empty(); i++) {       // keys that weren't there before go again, unless something else is in them by now
        HKEY h; DWORD subs = 1, vals = 1; if (!RegOpenKeyEx(root, k.c_str(), 0, KEY_READ, &h)) { RegQueryInfoKey(h, 0, 0, 0, &subs, 0, 0, &vals, 0, 0, 0, 0); RegCloseKey(h); if (subs || vals) break; RegDeleteKey(root, k.c_str()); } size_t c = k.rfind(L'\\'); if (c == Str::npos) break; k.resize(c);
    } return true;
}
static Str hex(const std::string& b) { Str o; wchar_t x[4]; for (BYTE c : b) { swprintf_s(x, L"%02x", c); o += x; } return o; }
static Str stamp(bool file) { SYSTEMTIME t; GetLocalTime(&t); wchar_t b[60]; swprintf_s(b, file ? L"%04d-%02d-%02d %02d-%02d-%02d" : L"%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond); return b; }
static Str toText(const Vals& v, const Str& when, const wchar_t* what) {
    Str t = L"; Windows' " + Str(what) + L" settings, kept by StormDock so they can be put back. Don't change this file.\r\nWhen=" + when + L"\r\n"; for (auto& x : v) t += L"Value=" + num(x.state) + L"|" + num(x.missing) + L"|" + num(x.touched) + L"|" + num((int)x.type) + L"|" + hex(x.data) + L"|" + x.name + L"|" + x.key + L"\r\n" + (x.state == 2 && !x.text().empty() ? L";     " + x.text() + L"\r\n" : L""); return t + L"End=" + num((int)v.size()) + L"\r\n";
}
static bool fromText(const Str& t, Vals& v, Str* when, bool (*allowed)(const Val&)) {       // false when it's cut short, or names a value that isn't one of these
    v.clear(); int end = -1; for (auto& l0 : split(t, L'\n')) { Str l = l0; while (!l.empty() && l.back() == L'\r') l.pop_back(); if (!l.compare(0, 5, L"When=")) { if (when) *when = l.substr(5); } else if (!l.compare(0, 4, L"End=")) end = _wtoi(l.c_str() + 4); if (l.compare(0, 6, L"Value=")) continue;
        std::vector<Str> f; size_t p = 6; for (int i = 0; i < 6; i++) { size_t e = l.find(L'|', p); if (e == Str::npos) return false; f.push_back(l.substr(p, e - p)); p = e + 1; } Val x; x.state = _wtoi(f[0].c_str()); x.missing = _wtoi(f[1].c_str()); x.touched = f[2] == L"1"; x.type = (DWORD)_wtoi(f[3].c_str()); x.name = f[5]; x.key = l.substr(p); if (x.state < 0 || x.state > 2 || x.missing < 0 || x.missing > 8 || f[4].size() % 2) return false; for (size_t i = 0; i < f[4].size(); i += 2) x.data += (char)wcstol(f[4].substr(i, 2).c_str(), 0, 16); if (!allowed(x)) return false; v.push_back(x); }
    return end == (int)v.size() && end > 0;
}
static Val* find(Vals& v, const Str& key, const Str& name) { for (auto& x : v) if (same(x.key, key) && same(x.name, name)) return &x; return 0; }
static bool regFile(const Str& file, const Vals& v, const wchar_t* root = L"HKEY_CURRENT_USER\\") {
    Str t = L"Windows Registry Editor Version 5.00\r\n"; auto esc = [](Str s) { for (size_t i = 0; i < s.size(); i++) if (s[i] == L'\\' || s[i] == L'"') s.insert(i++, 1, L'\\'); return s; };
    for (auto& x : v) { if (!x.key.compare(0, 7, L"Folder:")) continue; bool whole = x.state == 0 && x.missing && x.key.size() > 12 && same(x.key.substr(x.key.size() - 12), L"\\DefaultIcon"); if (whole) { t += L"\r\n[-" + Str(root) + x.key + L"]\r\n"; continue; } t += L"\r\n[" + Str(root) + x.key + L"]\r\n" + (x.name.empty() ? Str(L"@") : L"\"" + esc(x.name) + L"\"") + L"="; if (x.state != 2) t += L"-"; else if (x.type == REG_SZ) t += L"\"" + esc(x.text()) + L"\""; else { Str h = hex(x.data), c; for (size_t i = 0; i < h.size(); i += 2) c += (i ? L"," : L"") + h.substr(i, 2); wchar_t k[24]; swprintf_s(k, L"hex(%x):", x.type); t += k + c; } t += L"\r\n"; }
    HANDLE h = CreateFile((file + L".new").c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; DWORD n = 0, z = (DWORD)t.size() * 2; bool ok = WriteFile(h, "\xFF\xFE", 2, &n, 0) && WriteFile(h, t.data(), z, &n, 0) && n == z && FlushFileBuffers(h); CloseHandle(h); return ok && MoveFileEx((file + L".new").c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
static bool putFile(const Str& f, const std::string& b) { HANDLE h = CreateFile(f.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; DWORD n = 0; bool ok = WriteFile(h, b.data(), (DWORD)b.size(), &n, 0) && n == b.size() && FlushFileBuffers(h); CloseHandle(h); return ok; }
static bool getFile(const Str& f, std::string& b, DWORD most) { HANDLE h = CreateFile(f.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; LARGE_INTEGER z{}; DWORD n = 0; bool ok = GetFileSizeEx(h, &z) && z.QuadPart > 0 && z.QuadPart <= most; if (ok) { b.assign((size_t)z.QuadPart, 0); ok = ReadFile(h, &b[0], (DWORD)b.size(), &n, 0) && n == b.size(); } CloseHandle(h); return ok; }
static bool namedInThemes(const Str& part) {      // a theme Windows saved while these were on names them too
    PWSTR p = 0; Str d; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, 0, &p))) d = Str(p) + L"\\Microsoft\\Windows\\Themes"; CoTaskMemFree(p); std::vector<Str> dirs{ d }; bool yes = false;
    for (size_t i = 0; i < dirs.size() && i < 200 && !yes; i++) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((dirs[i] + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue; do { if (f.cFileName[0] == L'.') continue; Str q = dirs[i] + L"\\" + f.cFileName; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) dirs.push_back(q); else if (same(PathFindExtension(q.c_str()), L".theme")) { Str t; if (readTextFile(q, t, 1 << 20) && has(t, part)) yes = true; } } while (!yes && FindNextFile(h, &f)); FindClose(h); } return yes;
}
static void clearFolder(const Str& d) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((d + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFile((d + L"\\" + f.cFileName).c_str()); while (FindNextFile(h, &f)); FindClose(h); } RemoveDirectory(d.c_str()); }
