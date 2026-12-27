// Bringing in a Stardock Fences setup. Its format isn't published, so this goes by what its users have written about it: the registry and its
// backup files both hold pairs of text, one set for fences and one for icons, with the parts of each separated by |. Nothing of Fences' is changed.
//   Groups:  <n>     ->  id|left|top|width|height|?|name` |\\.\DISPLAY1` |screen left|top|width|height|...
//   Icons:   <path>  ->  id of its fence|left|top|...
#include "common.h"
#include <tlhelp32.h>

typedef std::vector<std::pair<Str, Str>> Pairs;
struct Setup { Pairs groups, icons, colours; Str from; };

static Str unescape(const Str& s) {
    Str o; for (size_t i = 0; i < s.size(); i++) {
        if (s[i] != L'&') { o += s[i]; continue; } size_t e = s.find(L';', i); if (e == Str::npos || e - i > 8) { o += s[i]; continue; } Str n = s.substr(i + 1, e - i - 1);
        if (n == L"amp") o += L'&'; else if (n == L"lt") o += L'<'; else if (n == L"gt") o += L'>'; else if (n == L"quot") o += L'"'; else if (n == L"apos") o += L'\''; else if (n.size() > 1 && n[0] == L'#') { UINT32 c = n[1] == L'x' ? wcstoul(n.c_str() + 2, 0, 16) : wcstoul(n.c_str() + 1, 0, 10); if (c >= 0x10000) { c -= 0x10000; o += (wchar_t)(0xD800 + (c >> 10 & 0x3FF)); o += (wchar_t)(0xDC00 + (c & 0x3FF)); } else if (c) o += (wchar_t)c; } else { o += s[i]; continue; }
        i = e;
    }
    return o;
}
static Pairs section(const Str& t, const wchar_t* name) {
    Pairs v; size_t a = t.find(Str(L"<") + name + L">"); if (a == Str::npos) return v; size_t z = t.find(Str(L"</") + name + L">", a); if (z == Str::npos) return v;
    for (size_t p = a; (p = t.find(L"<ArrayOfString", p)) != Str::npos && p < z; ) {
        size_t e = std::min(z, t.find(L"</ArrayOfString>", p)); std::vector<Str> s; while ((p = t.find(L"<string", p)) != Str::npos && p < e) { size_t b = t.find(L'>', p); if (b == Str::npos || b >= e) break; if (t[b - 1] == L'/') { s.push_back(L""); p = b; continue; } size_t c = t.find(L"</string>", b); if (c == Str::npos || c > e) break; s.push_back(unescape(t.substr(b + 1, c - b - 1))); p = c; }
        if (s.size() >= 2) v.push_back({ s[0], s[1] }); p = e;
    }
    return v;
}
static bool fromFile(const Str& f, Setup& s) { Str t; if (!readTextFile(f, t)) return false; s.groups = section(t, L"Groups"); s.icons = section(t, L"Icons"); s.colours = section(t, L"Skinning"); s.from = f; return !s.groups.empty(); }
static Pairs values(const Str& key) {
    Pairs v; HKEY k; if (RegOpenKeyEx(HKEY_CURRENT_USER, key.c_str(), 0, KEY_READ, &k)) return v;
    for (DWORD i = 0; i < 20000; i++) { std::vector<wchar_t> n(16384), d(16384); DWORD a = (DWORD)n.size(), b = (DWORD)(d.size() - 1) * 2, t; LONG r = RegEnumValue(k, i, n.data(), &a, 0, &t, (BYTE*)d.data(), &b); if (r == ERROR_MORE_DATA) continue; if (r) break; if (t == REG_SZ || t == REG_EXPAND_SZ) v.push_back({ n.data(), d.data() }); else if (t == REG_DWORD) { wchar_t h[12]; swprintf_s(h, L"%08x", *(DWORD*)d.data()); v.push_back({ n.data(), h }); } }
    RegCloseKey(k); return v;
}
static bool find(Setup& s) {
    std::vector<Str> names; HKEY k; if (!RegOpenKeyEx(HKEY_CURRENT_USER, L"Software\\Stardock", 0, KEY_READ, &k)) { wchar_t n[256]; for (DWORD i = 0, c = 256; !RegEnumKeyEx(k, i, n, &c, 0, 0, 0, 0); i++, c = 256) if (!_wcsnicmp(n, L"Fences", 6)) names.push_back(n); RegCloseKey(k); }
    for (auto i = names.rbegin(); i != names.rend(); i++) { Str b = L"Software\\Stardock\\" + *i + L"\\"; Setup x; x.groups = values(b + L"Groups"); if (x.groups.empty()) continue; x.icons = values(b + L"Icons"); x.colours = values(b + L"Skinning"); x.from = L"Stardock Fences' own settings"; if (!x.icons.empty()) { s = x; return true; } if (s.groups.empty()) s = x; }
    PWSTR p = 0; Str base; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, 0, &p))) base = Str(p) + L"\\Stardock\\"; CoTaskMemFree(p); std::vector<std::pair<ULONGLONG, Str>> v; WIN32_FIND_DATA d, f; HANDLE h = FindFirstFile((base + L"Fences*").c_str(), &d);
    if (h != INVALID_HANDLE_VALUE) { do { Str b = base + d.cFileName + L"\\Backups\\"; HANDLE g = FindFirstFile((b + L"*.xml").c_str(), &f); if (g == INVALID_HANDLE_VALUE) continue; do v.push_back({ (ULONGLONG)f.ftLastWriteTime.dwHighDateTime << 32 | f.ftLastWriteTime.dwLowDateTime, b + f.cFileName }); while (FindNextFile(g, &f)); FindClose(g); } while (FindNextFile(h, &d)); FindClose(h); }
    std::sort(v.rbegin(), v.rend()); for (auto& i : v) { Setup x; if (fromFile(i.second, x) && (!x.icons.empty() || s.groups.empty())) { s = x; break; } } return !s.groups.empty();       // the newest backup that says which icons go where
}

// Splits at |, except that text parts end with "` |" and may hold a | of their own, written `|`
static std::vector<Str> parts(const Str& s) { std::vector<Str> v(1); for (size_t i = 0; i < s.size(); i++) { if (!s.compare(i, 3, L"`|`")) { v.back() += L'|'; i += 2; } else if (!s.compare(i, 3, L"` |")) { v.emplace_back(); i += 2; } else if (s[i] == L'|') v.emplace_back(); else v.back() += s[i]; } return v; }
static bool number(const Str& s, int& n) { wchar_t* e; n = (int)wcstol(s.c_str(), &e, 10); return e != s.c_str() && (!*e || *e == L' '); }

static bool convert(const Setup& s, std::vector<Fence>& out, int& icons) {
    auto sc = screens(); if (sc.empty()) return false; std::map<int, size_t> by; icons = 0;
    for (auto& g : s.groups) {
        auto p = parts(g.second); int id, n[4], m[4]; if (p.size() < 12 || !number(p[0], id)) continue; bool ok = true; for (int i = 0; i < 4; i++) ok = ok && number(p[1 + i], n[i]) && number(p[8 + i], m[i]); if (!ok || n[2] < 20 || n[3] < 10 || n[2] > 20000 || n[3] > 20000 || m[2] < 200 || m[3] < 200 || by.count(id)) continue;
        Screen t = sc[0]; for (auto& q : sc) if (q.primary) t = q; for (auto& q : sc) if (q.rc.left == m[0] && q.rc.top == m[1] && q.rc.right - q.rc.left == m[2] && q.rc.bottom - q.rc.top == m[3]) t = q;       // the same screen if it's here, else the primary one at the same part of it
        UINT dx = 96, dy; typedef HRESULT(WINAPI* D)(HMONITOR, int, UINT*, UINT*); if (auto d = (D)GetProcAddress(LoadLibraryEx(L"shcore.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), "GetDpiForMonitor")) d(t.h, 0, &dx, &dy); double k = dx / 96., W = t.rc.right - t.rc.left, H = t.rc.bottom - t.rc.top;
        Fence f; f.id = (int)out.size() + 1; f.title = p[6]; while (!f.title.empty() && iswspace(f.title.back())) f.title.pop_back(); f.screen = t.id; f.x = (int)lround((n[0] - m[0]) * W / m[2] / k); f.y = (int)lround((n[1] - m[1]) * H / m[3] / k); f.w = std::max(100, (int)lround(n[2] / k)); f.h = std::max(80, (int)lround(n[3] / k));
        for (size_t i = 12; i < p.size(); i++) { Str q = p[i]; if (q.size() > 3 && (q[1] == L':' && q[2] == L'\\' || q.find(L"\\\\") == 0 && q.find(L"\\\\.\\") != 0)) { f.folder = q; break; } }        // a folder it shows
        for (auto& c : s.colours) if (c.first == std::to_wstring(id) + L"Color" && c.second.size() == 8) f.colour = (int)(wcstoul(c.second.c_str(), 0, 16) & 0xFFFFFF);
        by[id] = out.size(); out.push_back(f);
    }
    struct At { int y, x; Str path; }; std::map<size_t, std::vector<At>> in;
    for (auto& i : s.icons) { auto p = parts(i.second); int id, x = 0, y = 0; if (p.size() < 3 || i.first.empty() || !number(p[0], id)) continue; auto f = by.find(id); if (f == by.end() || !out[f->second].folder.empty()) continue; number(p[1], x); number(p[2], y); in[f->second].push_back({ y, x, i.first }); }
    for (auto& i : in) { std::sort(i.second.begin(), i.second.end(), [](const At& a, const At& b) { return abs(a.y - b.y) > 20 ? a.y < b.y : a.x < b.x; }); for (auto& a : i.second) { out[i.first].items.push_back(a.path); icons++; } }
    return !out.empty();
}
static bool running() { bool r = false; HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); PROCESSENTRY32 e{ sizeof e }; if (Process32First(h, &e)) do if (!_wcsnicmp(e.szExeFile, L"Fences", 6)) r = true; while (Process32Next(h, &e)); CloseHandle(h); return r; }

bool haveStardockFences() { static int has = -1; if (has < 0) { Setup s; has = find(s); } return has == 1; }
void importStardockFences(HWND o) {
    Setup s; bool got = find(s); Str why = L"No Stardock Fences setup was found on this PC.";
    for (;;) {
        std::vector<Fence> v; int icons = 0; if (got && !convert(s, v, icons)) { got = false; why = L"StormDock couldn't make sense of what is in:\n" + s.from; }
        if (!got) { if (ask(o, L"Nothing To Import", why + L"\n\nYou can choose one of its backups yourself. They are .xml files, normally in %APPDATA%\\Stardock\\Fences\\Backups.", { L"Choose A Backup\u2026", L"Close" }) != 0) return; }
        else {
            bool have = !cfg.fence.empty(); std::vector<Str> b = have ? std::vector<Str>{ L"Replace My Fences", L"Add To My Fences", L"Choose A Backup\u2026", L"Cancel" } : std::vector<Str>{ L"Import", L"Choose A Backup\u2026", L"Cancel" };
            int c = ask(o, L"Import These Fences?", std::to_wstring(v.size()) + (v.size() == 1 ? L" fence holding " : L" fences holding ") + std::to_wstring(icons) + (icons == 1 ? L" icon, from:\n" : L" icons, from:\n") + s.from + L"\n\nNames, places, sizes, colours and icons come across. Rules, tabs and pages don't. No files are moved, and Stardock Fences isn't changed. Icons that are no longer on the desktop are left out." + (running() ? L"\n\nStardock Fences is running. Close it first, or both will show on the desktop." : L""), b); if (c < 0 || c == (int)b.size() - 1) return;
            if (c != (int)b.size() - 2) { fencesImported(o, v, have && c == 1); return; }
        }
        auto f = pickFiles(o, L"Choose A Stardock Fences Backup", false, false, L"Fences Backups\0*.xml\0All Files\0*.*\0"); if (f.empty()) return; s = Setup(); got = fromFile(f[0], s); why = L"This isn't a Stardock Fences backup, or it's a kind StormDock doesn't know:\n" + f[0];
    }
}
