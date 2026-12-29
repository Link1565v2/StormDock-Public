#include "fences.h"
#include "iconsets.h"
#include <bcrypt.h>
#include <winver.h>
#include <climits>
#pragma comment(lib, "version.lib")
#pragma comment(lib, "bcrypt.lib")

static const wchar_t* const INFO = L"\\StormDock Set.txt", * const PART = L"\\StormDock Copying.tmp";
static Str num(int v) { return std::to_wstring(v); }
static Str root() { return iconSetDir(L""); }          // ends in a backslash
static bool same(const Str& a, const Str& b) { return !_wcsicmp(a.c_str(), b.c_str()); }
static Str leaf(const Str& p) { return PathFindFileName(p.c_str()); }
static Str up(const Str& p) { size_t c = p.rfind(L'\\'); return c == Str::npos ? Str() : p.substr(0, c); }
static Str extOf(const Str& p) { return lower(PathFindExtension(p.c_str())); }
static Str deep(const Str& p) { return p.size() < 240 || p.find(L"\\\\?\\") == 0 ? p : p.find(L"\\\\") == 0 ? L"\\\\?\\UNC\\" + p.substr(2) : L"\\\\?\\" + p; }       // past Windows' old limit of 260 letters
static Str relOf(const Str& p) { Str r = root(); return p.size() > r.size() && !_wcsnicmp(p.c_str(), r.c_str(), r.size()) ? p.substr(r.size()) : Str(); }
static Str setOf(const Str& p) { Str r = relOf(p); return r.substr(0, r.find(L'\\')); }
static bool byName(const Str& a, const Str& b) { int c = StrCmpLogicalW(a.c_str(), b.c_str()); return c ? c < 0 : a < b; }

// ---- what is known about a set ----
SetInfo iconSetInfo(const Str& set) {
    SetInfo i; Str t; if (!readTextFile(iconSetDir(set) + INFO, t, 65536)) return i;
    for (size_t p = 0; p < t.size(); ) { size_t e = t.find(L'\n', p); if (e == Str::npos) e = t.size(); Str l = t.substr(p, e - p); p = e + 1; while (!l.empty() && l.back() == L'\r') l.pop_back(); size_t q = l.find(L'='); if (q == Str::npos) continue; Str k = l.substr(0, q), v = l.substr(q + 1); if (k == L"Group") i.group = v; else if (k == L"Label") i.label = v; else if (k == L"From") i.from = v; else if (k == L"Loose") i.loose = v == L"1"; }
    return i;
}
static void putInfo(const Str& set, const SetInfo& i) { writeSafe(iconSetDir(set) + INFO, L"Group=" + i.group + L"\r\nLabel=" + i.label + L"\r\nFrom=" + i.from + L"\r\nLoose=" + (i.loose ? L"1" : L"0") + L"\r\n"); }
std::vector<SetRow> iconSetRows() {
    std::vector<SetRow> v; for (auto& s : iconSets()) { SetInfo i = iconSetInfo(s); v.push_back({ s, i.group, i.label.empty() ? s : i.label, i.loose, iconSetIsStyle(s) }); }
    std::map<Str, int> n; for (auto& r : v) if (!r.group.empty()) n[lower(r.group)]++; for (auto& r : v) if (!r.group.empty() && n[lower(r.group)] == 1 && !r.loose) { r.group.clear(); r.label = r.name; }
    std::sort(v.begin(), v.end(), [](const SetRow& a, const SetRow& b) { if (!same(a.group, b.group)) return a.group.empty() || !b.group.empty() && byName(a.group, b.group); return a.loose != b.loose ? a.loose : byName(a.label, b.label); }); return v;
}

// ---- telling files apart ----
static bool hashFile(const Str& f, std::string& out, const std::atomic<bool>* stop = 0) {
    HANDLE h = CreateFile(deep(f).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0); if (h == INVALID_HANDLE_VALUE) return false;
    static BCRYPT_ALG_HANDLE alg = [] { BCRYPT_ALG_HANDLE a = 0; BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, 0, 0); return a; }(); BCRYPT_HASH_HANDLE k = 0; bool ok = alg && !BCryptCreateHash(alg, &k, 0, 0, 0, 0, 0); std::vector<BYTE> b(1 << 16); DWORD n = 0;
    while (ok) { if (stop && *stop) { ok = false; break; } if (!ReadFile(h, b.data(), (DWORD)b.size(), &n, 0)) { ok = false; break; } if (!n) break; ok = !BCryptHashData(k, b.data(), n, 0); } BYTE d[32]; if (ok) ok = !BCryptFinishHash(k, d, 32, 0); if (k) BCryptDestroyHash(k); CloseHandle(h); if (ok) out.assign((char*)d, 32); return ok;
}
static bool sameBytes(const Str& a, const Str& b) {
    HANDLE x = CreateFile(deep(a).c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0), y = CreateFile(deep(b).c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); bool ok = x != INVALID_HANDLE_VALUE && y != INVALID_HANDLE_VALUE; std::vector<BYTE> p(1 << 16), q(1 << 16);
    while (ok) { DWORD n = 0, m = 0; if (!ReadFile(x, p.data(), 1 << 16, &n, 0) || !ReadFile(y, q.data(), 1 << 16, &m, 0) || n != m || memcmp(p.data(), q.data(), n)) ok = false; else if (!n) break; } if (x != INVALID_HANDLE_VALUE) CloseHandle(x); if (y != INVALID_HANDLE_VALUE) CloseHandle(y); return ok;
}
struct Kept { Str path; std::string hash; bool tried = false; };
struct Library {                // every icon file StormDock has. Only files of the same length are ever read
    std::map<ULONGLONG, std::vector<Kept>> by; void add(const Str& p, ULONGLONG z, const std::string& h = std::string()) { by[z].push_back({ p, h, !h.empty() }); }
    void read(IconWork& w, bool count) { for (auto& s : iconSets()) { if (w.stop) return; WIN32_FIND_DATA f; Str d = iconSetDir(s); HANDLE h = FindFirstFile((d + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue; do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (isPicture(f.cFileName) || isIconLibrary(f.cFileName))) { add(d + L"\\" + f.cFileName, (ULONGLONG)f.nFileSizeHigh << 32 | f.nFileSizeLow); if (count) w.total++; } while (FindNextFile(h, &f)); FindClose(h); } }
    std::vector<Str> alike(ULONGLONG z, const Str& file, std::string& hash, const std::atomic<bool>* stop) { std::vector<Str> v; auto i = by.find(z); if (i == by.end()) return v; if (hash.empty() && !hashFile(file, hash, stop)) return v; for (auto& k : i->second) { if (!k.tried) { k.tried = true; if (!hashFile(k.path, k.hash)) k.hash.clear(); } if (k.hash == hash) v.push_back(k.path); } return v; }
};

// A copy of Windows' own icon file, or one icon out of it named by its number. Sets that stand in for Windows' icons are asked for these by name.
static bool libNamed(const Str& f, const wchar_t* which) {
    if (!isIconLibrary(f)) return false; Str n = lower(leaf(f)); if (n.find(which) != Str::npos) return true; if (n.find(L"imageres") != Str::npos || n.find(L"shell32") != Str::npos) return false;
    DWORD z, n2 = GetFileVersionInfoSize(f.c_str(), &z); if (!n2) return false; std::vector<BYTE> b(n2); struct L { WORD lang, page; } *l; UINT m; if (!GetFileVersionInfo(f.c_str(), 0, n2, b.data()) || !VerQueryValue(b.data(), L"\\VarFileInfo\\Translation", (void**)&l, &m) || m < 4) return false;
    for (auto k : { L"OriginalFilename", L"InternalName" }) { wchar_t q[80], *v; swprintf_s(q, L"\\StringFileInfo\\%04x%04x\\%s", l->lang, l->page, k); if (VerQueryValue(b.data(), q, (void**)&v, &m) && m && lower(v).find(which) == 0) return true; } return false;
}
Str iconLibOf(const Str& dir, bool imageres) {
    const wchar_t* which = imageres ? L"imageres" : L"shell32"; for (auto e : { L".dll", L".dll.mun" }) { Str f = dir + L"\\" + which + e; if (PathFileExists(f.c_str()) && iconCount(f) > 0) return f; }       // since 2019 a plain .dll can be there with no icons in it
    static std::mutex m; static std::map<Str, std::pair<ULONGLONG, Str>> known; WIN32_FILE_ATTRIBUTE_DATA a{}; if (!GetFileAttributesEx(dir.c_str(), GetFileExInfoStandard, &a)) return L""; ULONGLONG when = (ULONGLONG)a.ftLastWriteTime.dwHighDateTime << 32 | a.ftLastWriteTime.dwLowDateTime; Str key = lower(dir) + (imageres ? L"|i" : L"|s"), got;
    { std::lock_guard<std::mutex> l(m); auto i = known.find(key); if (i != known.end() && i->second.first == when) return i->second.second; }
    std::vector<Str> v; for (auto p : { L"\\*.dll", L"\\*.mun", L"\\*.exe", L"\\*.icl" }) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((dir + p).c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue; do v.push_back(dir + L"\\" + f.cFileName); while (FindNextFile(h, &f)); FindClose(h); }
    std::sort(v.begin(), v.end(), byName); for (auto& f : v) if (libNamed(f, which) && iconCount(f) > 0) { got = f; break; } std::lock_guard<std::mutex> l(m); known[key] = { when, got }; return got;
}
Str iconLibReal(const Str& f) { return libNamed(f, L"imageres") ? L"imageres.dll" : libNamed(f, L"shell32") ? L"shell32.dll" : L""; }

// ---- the icons out of a program or library ----
Str iconCutName(const Str& lib, int at, const Str& id) { Str i = id; for (auto& c : i) if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) c = L'-'; if (i.size() > 40) i.resize(40); wchar_t n[16]; swprintf_s(n, L" %03d (", at + 1); return lib.substr(0, 110) + n + (i.empty() ? L"No ID" : L"ID " + i) + L").ico"; }
static bool put(const Str& f, const std::string& b, bool& full) {
    HANDLE h = CreateFile(deep(f).c_str(), GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0); DWORD n = 0, e = 0; if (h == INVALID_HANDLE_VALUE) return false; if (!WriteFile(h, b.data(), (DWORD)b.size(), &n, 0) || n != b.size()) e = GetLastError(); CloseHandle(h); if (n == b.size()) return true; full |= e == ERROR_DISK_FULL || e == ERROR_HANDLE_DISK_FULL; DeleteFile(deep(f).c_str()); return false;
}
IconsCut iconsCut(const Str& lib, const std::function<Str(int, const Str&)>& where, IconWork& w) {
    IconsCut r; iconsOut(lib, [&](int at, const Str& id, const std::string& ico) {
        Str to = where(at, id); if (to.empty()) return !w.stop; Pix p; if (!ico.empty() && put(to, ico, r.full)) { if (loadIconFile(to, 32, p)) { r.made.push_back(to); return !w.stop; } DeleteFile(deep(to).c_str()); } if (r.full) return false;
        std::string png, o; Pix q; if (loadIconFile(lib + L"," + num(at), 48, q) && encodePng(q, png, 4 << 20)) { DWORD z = (DWORD)png.size(), a = 22; BYTE s = 48; o.assign("\0\0\1\0\1\0", 6); o += (char)s; o += (char)s; o.append("\0\0\1\0\x20\0", 6); o.append((char*)&z, 4); o.append((char*)&a, 4); o += png; if (put(to, o, r.full)) { r.made.push_back(to); return !w.stop; } r.bad++; } return !w.stop && !r.full;       // Windows can draw it but it isn't usual enough for an .ico: the drawing is kept instead
    }); return r;
}
static bool numbered(const Str& f) {
    Str n = lower(leaf(f)); for (auto w : { L"imageres_", L"shell32_" }) { size_t z = wcslen(w); if (!n.compare(0, z, w) && n.size() > z + 4 && !n.compare(n.size() - 4, 4, L".ico") && n.find_first_not_of(L"0123456789", z) == n.size() - 4) return true; } return isIconLibrary(f) && (libNamed(f, L"imageres") || libNamed(f, L"shell32"));
}
static bool styleKey(const Str& f) { Str n = lower(leaf(f)); return n == L"imageres_3.ico" || n == L"shell32_4.ico" || isIconLibrary(f) && numbered(f); }

// ---- looking through what was chosen ----
// Since 2019 Windows keeps the icons of its own .dll files in SystemResources, next to System32, in a file with .mun on the end. The .dll copied by itself has none.
static Str iconsOf(const Str& f) {
    if (extOf(f) != L".dll") return f; Str dir = up(f), n = leaf(f); if (dir.empty()) return f; Str over = up(dir);
    for (auto& m : { dir + L"\\" + n + L".mun", over.empty() ? Str() : over + L"\\SystemResources\\" + n + L".mun" }) if (!m.empty() && PathFileExists(m.c_str())) return m; return f;
}
static void look(const Str& dir, const Str& rel, int depth, FoundIcons& o, IconWork& w) {
    if (w.stop) return; w.at(dir); WIN32_FIND_DATA f; HANDLE h = FindFirstFileEx(deep(dir + (dir.back() == L'\\' ? L"*" : L"\\*")).c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, 0, FIND_FIRST_EX_LARGE_FETCH); if (h == INVALID_HANDLE_VALUE) { o.unread++; return; }
    FoundFolder me{ dir, rel }; std::vector<Str> subs; Str base = dir.back() == L'\\' ? dir : dir + L"\\";
    do {
        Str n = f.cFileName; if (n == L"." || n == L"..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT && IsReparseTagNameSurrogate(f.dwReserved0))) subs.push_back(n); }        // links to other folders could go round in circles; folders kept in the cloud are fine
        else if (isPicture(n) || isIconLibrary(n)) { me.files.push_back(iconsOf(base + n)); o.files++; w.done++; }
    } while (!w.stop && FindNextFile(h, &f)); FindClose(h);
    std::sort(me.files.begin(), me.files.end(), byName); me.files.erase(std::unique(me.files.begin(), me.files.end()), me.files.end()); if (!me.files.empty() || rel.empty()) o.dirs.push_back(std::move(me));
    std::sort(subs.begin(), subs.end(), byName); for (auto& s : subs) if (depth < 40) look(base + s, rel.empty() ? s : rel + L"\\" + s, depth + 1, o, w); else o.unread++;
}
FoundIcons iconScan(const std::vector<Str>& paths, IconWork& w) {
    FoundIcons o; Str inside = lower(root()); if (paths.size() == 1) { DWORD a = GetFileAttributes(paths[0].c_str()); if (a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY) { o.root = paths[0]; look(paths[0], L"", 0, o, w); } }
    if (o.root.empty()) { FoundFolder f; f.path = o.root = up(paths[0]); for (auto& p : paths) if (isPicture(p) || isIconLibrary(p)) f.files.push_back(iconsOf(p)); std::sort(f.files.begin(), f.files.end(), byName); f.files.erase(std::unique(f.files.begin(), f.files.end()), f.files.end()); o.dirs.push_back(f); }
    for (auto& d : o.dirs) d.files.erase(std::remove_if(d.files.begin(), d.files.end(), [&](const Str& f) { return !lower(f).compare(0, inside.size(), inside); }), d.files.end());        // never StormDock's own copies back into itself
    o.files = 0; for (auto& d : o.dirs) o.files += (int)d.files.size(); return o;
}

// ---- bringing them in ----
static ULONGLONG sizeOf(const Str& f) { WIN32_FILE_ATTRIBUTE_DATA a; return GetFileAttributesEx(deep(f).c_str(), GetFileExInfoStandard, &a) ? (ULONGLONG)a.nFileSizeHigh << 32 | a.nFileSizeLow : ~0ull; }
static Str tidy(Str s) { for (auto& c : s) if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) c = L'-'; if (s.size() > 80) s.resize(80); while (!s.empty() && (s.back() == L' ' || s.back() == L'.')) s.pop_back(); while (!s.empty() && (s[0] == L' ' || s[0] == L'.')) s.erase(0, 1); if (s.empty()) return L"Icons"; Str b = s.substr(0, s.find(L'.')); for (auto n : { L"CON", L"PRN", L"AUX", L"NUL" }) if (same(b, n)) return L"_" + s; if (b.size() == 4 && iswdigit(b[3]) && (!_wcsnicmp(b.c_str(), L"COM", 3) || !_wcsnicmp(b.c_str(), L"LPT", 3))) return L"_" + s; return s; }

struct Taking {                 // one set being filled
    Str set, dir; std::set<Str> names; std::map<Str, int> next; bool fresh = false;
    void begin(const Str& s) { set = s; dir = iconSetDir(s); fresh = !PathIsDirectory(dir.c_str()); WIN32_FIND_DATA f; HANDLE h = FindFirstFile((dir + L"\\*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do names.insert(lower(f.cFileName)); while (FindNextFile(h, &f)); FindClose(h); } }
    Str room(Str n) {       // a name nobody has yet, so a different picture never replaces one that's there
        size_t most = std::max<size_t>(20, 250 - std::min<size_t>(230, dir.size())); Str e = PathFindExtension(n.c_str()), b = n.substr(0, n.size() - e.size()); if (n.size() > most && e.size() < 12) { b.resize(most - e.size()); n = b + e; } if (!names.count(lower(n))) return n; int& k = next[lower(n)]; if (!k) k = 2; for (;; k++) { Str t = b + L" (" + num(k) + L")" + e; if (!names.count(lower(t))) return t; }
    }
};
static int copyIn(const Str& f, Taking& t, IconWork& w, Str& to) {       // 0 done, 1 couldn't, 2 stopped, 3 no room. Under another name until it's whole, so a half copy is never taken for an icon
    if (!PathIsDirectory(t.dir.c_str())) SHCreateDirectoryEx(0, t.dir.c_str(), 0); Str part = t.dir + PART, n = t.room(leaf(f)); to = t.dir + L"\\" + n; SetFileAttributes(part.c_str(), FILE_ATTRIBUTE_NORMAL); DWORD e = 0;
    if (!CopyFileEx(deep(f).c_str(), deep(part).c_str(), 0, 0, &w.halt, 0)) e = GetLastError(); else { SetFileAttributes(part.c_str(), FILE_ATTRIBUTE_NORMAL); if (!MoveFileEx(deep(part).c_str(), deep(to).c_str(), 0)) e = GetLastError(); }
    if (e) { DeleteFile(part.c_str()); return w.stop ? 2 : e == ERROR_DISK_FULL || e == ERROR_HANDLE_DISK_FULL ? 3 : 1; } t.names.insert(lower(n)); return 0;
}

static bool cameFrom(const Str& set, const FoundFolder& d) {        // a set from before StormDock kept a record: is everything in it from this folder?
    std::map<Str, Str> n; for (auto& f : d.files) n[lower(leaf(f))] = f; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((iconSetDir(set) + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return true; bool ok = true;
    do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (isPicture(f.cFileName) || isIconLibrary(f.cFileName))) { auto i = n.find(lower(f.cFileName)); ok = i != n.end() && sizeOf(i->second) == ((ULONGLONG)f.nFileSizeHigh << 32 | f.nFileSizeLow); } while (ok && FindNextFile(h, &f)); FindClose(h); return ok;
}
IconImported iconImport(const IconImport& in, IconWork& w) {
    IconImported r; w.done = 0; w.total = in.found.files; w.at(L"Looking at the icons you have\u2026"); Library lib; lib.read(w, false); std::set<Str> taken; std::map<size_t, Str> goes; auto dirs = in.found.dirs; Str group = tidy(in.name); int places = 0;
    // Programs and libraries aren't kept: their icons are taken out first, into Temp, and those go in like any others
    std::map<Str, Str> cameOut; Str temp; int libs = 0; for (auto& d : dirs) { std::vector<Str> all; for (auto& f : d.files) {
        if (!isIconLibrary(f)) { all.push_back(f); continue; } if (w.stop || r.full) break; libs++; w.at((d.rel.empty() ? Str() : d.rel + L"\\") + leaf(f)); w.done++; bool win = !iconLibReal(f).empty(); std::string h; auto v = lib.alike(sizeOf(f), f, h, &w.stop); Str have; for (auto& k : v) if (same(setOf(k), group) || sameFolder(iconSetInfo(setOf(k)).from, d.path)) have = k; if (have.empty() && !v.empty() && !win && !in.doubles) have = v[0]; if (!have.empty()) { r.skipped.push_back({ f, have }); continue; }       // whole ones from before StormDock did this
        if (iconCount(f) == 0) { r.empty++; continue; } if (temp.empty() && (temp = packTemp()).empty()) { r.badFiles.push_back(f); continue; } Str to = temp + L"\\" + num(libs), n = leaf(f), real = iconLibReal(f), short_ = lower(real.substr(0, real.find(L'.'))); if (n.size() > 4 && same(n.substr(n.size() - 4), L".mun")) n.resize(n.size() - 4); CreateDirectory(to.c_str(), 0);
        IconsCut c = iconsCut(f, [&](int at, const Str& id) { return to + L"\\" + (!short_.empty() && !id.empty() && id.find_first_not_of(L"0123456789") == Str::npos ? short_ + L"_" + id + L".ico" : iconCutName(n, at, id)); }, w); r.full |= c.full; if (c.bad) r.badFiles.push_back(f); for (size_t i = 0; i < c.made.size(); i++) { cameOut[c.made[i]] = f + L" \u203A " + leaf(c.made[i]); all.push_back(c.made[i]); }
    } d.files = all; } if (r.full) w.stop = true; w.total = libs; for (auto& d : dirs) w.total += (int)d.files.size(); for (auto& d : dirs) if (!d.files.empty()) places++;
    auto setFor = [&](const FoundFolder& d) {
        if (!in.each) return group; Str rel = d.rel; for (size_t p = 0; (p = rel.find(L'\\', p)) != Str::npos; ) rel.replace(p, 1, L" - "); Str base = d.rel.empty() ? group : tidy(rel);
        for (int n = 0;; n++) { Str s = !n ? base : base + L" (" + (n == 1 && !same(base, group) ? group : num(std::max(2, n))) + L")"; if (s.size() > 120) s.resize(120); if (taken.count(lower(s))) continue; if (PathIsDirectory(iconSetDir(s).c_str())) { SetInfo i = iconSetInfo(s); if (i.from.empty() ? !cameFrom(s, in.found.dirs[&d - dirs.data()]) : !sameFolder(i.from, d.path)) continue; } return s; }      // the same folder again goes on with the set it had; another folder of that name gets its own
    };
    // The chosen folder's own icons first, then its subfolders. Sets that replace Windows' own icons go before both, as they need every file whatever else has it.
    std::vector<size_t> order; std::vector<bool> style(dirs.size()); std::set<Str> styles, whole; for (size_t i = 0; i < dirs.size() && !w.stop; i++) { if (dirs[i].files.empty()) continue; goes[i] = setFor(dirs[i]); Str g = lower(goes[i]); if (in.each) taken.insert(g); if (iconSetIsStyle(goes[i])) styles.insert(g), whole.insert(g); for (auto& f : dirs[i].files) if (styles.count(g) || w.stop) break; else if (styleKey(f)) styles.insert(g); } for (size_t i = 0; i < dirs.size(); i++) style[i] = goes.count(i) && styles.count(lower(goes[i])); for (int s = 1; s >= 0; s--) for (size_t i = 0; i < dirs.size(); i++) if (style[i] == (s != 0)) order.push_back(i);
    std::map<Str, std::unique_ptr<Taking>> sets; std::map<size_t, Str> twins; std::set<Str> seen; std::map<Str, std::string> hashes;
    for (size_t at : order) {
        if (w.stop) break; auto& d = dirs[at]; if (d.files.empty()) continue; auto& tp = sets[lower(goes[at])]; if (!tp) { tp.reset(new Taking); tp->begin(goes[at]); } Taking& t = *tp;
        if (style[at] && !in.doubles && !whole.count(lower(t.set)) && seen.insert(lower(t.set)).second) {         // other sets may have every numbered icon of each folder going in here already. Then this one needn't stand in for Windows' icons too
            std::map<size_t, Str> tw; bool every = true; for (size_t o : order) if (every && goes.count(o) && same(goes[o], t.set)) { std::map<Str, int> n; int all = 0; for (auto& f : dirs[o].files) { if (w.stop) break; if (!numbered(f)) continue; all++; std::string h; for (auto& k : lib.alike(sizeOf(f), f, h, &w.stop)) if (same(leaf(k), leaf(f)) && !same(setOf(k), t.set)) n[setOf(k)]++; hashes[f] = h; } if (!all) continue; every = false; for (auto& k : n) if (k.second == all) { tw[o] = k.first; every = true; } }
            if (every) twins.insert(tw.begin(), tw.end());
        }
        Str twin = twins.count(at) ? twins[at] : Str();
        for (auto& f : d.files) {
            if (w.stop) break; w.at((d.rel.empty() ? Str() : d.rel + L"\\") + leaf(f)); ULONGLONG z = sizeOf(f); if (z == ~0ull) { r.badFiles.push_back(f); w.done++; continue; } std::string h = hashes[f]; auto v = lib.alike(z, f, h, &w.stop); if (w.stop) break; Str have; bool must = style[at] && !t.names.count(lower(leaf(f))) && numbered(f);       // with that name taken it couldn't be found by its number anyway
            for (auto& k : v) if (same(k, t.dir + L"\\" + leaf(f))) have = k; if (have.empty() && !v.empty() && !in.doubles) { if (!must) { have = v[0]; for (auto& k : v) if (same(setOf(k), t.set)) have = k; } else if (!twin.empty()) { for (auto& k : v) if (same(setOf(k), twin)) have = k; } }
            if (!have.empty()) { r.skipped.push_back({ f, have }); w.done++; continue; }
            Pix p; bool far_ = f.size() >= 240; if (!far_ && isPicture(f) && !loadIconFile(f, 32, p)) { r.badFiles.push_back(f); w.done++; continue; }       // the original is read, not the copy: virus scanners go over a new file again when it's opened
            Str to; int e = copyIn(f, t, w, to); if (e == 2) break; if (e == 3) { r.full = r.stopped = true; w.done++; break; } if (e) { r.badFiles.push_back(f); w.done++; continue; }
            if (far_ && isPicture(to) && !loadIconFile(to, 32, p)) { DeleteFile(to.c_str()); t.names.erase(lower(leaf(to))); r.badFiles.push_back(f); w.done++; continue; }
            if (!v.empty() && must && !in.doubles) r.doubled++; r.made.push_back(to); r.added++; lib.add(to, z, h); w.done++;
        }
        bool there = PathIsDirectory(t.dir.c_str()) != 0; if (there && t.fresh && RemoveDirectory(t.dir.c_str())) there = false; else if (there && t.fresh && std::find(r.madeSets.begin(), r.madeSets.end(), t.set) == r.madeSets.end()) r.madeSets.push_back(t.set);
        if (there && in.each) { SetInfo old = iconSetInfo(t.set); if (std::find(r.madeSets.begin(), r.madeSets.end(), t.set) == r.madeSets.end()) r.oldInfo.push_back({ t.set, old }); putInfo(t.set, { group, d.rel.empty() ? group : d.rel, d.path, d.rel.empty() }); } if (w.stop || r.full) break;
    }
    if (!temp.empty()) packTempDone(temp); for (auto& b : r.badFiles) if (cameOut.count(b)) b = cameOut[b]; for (auto& s : r.skipped) if (cameOut.count(s.first)) s.first = cameOut[s.first];
    r.stopped = r.stopped || w.stop; for (int pass = 0; pass < 2 && r.show.empty(); pass++) for (size_t i = 0; i < dirs.size() && r.show.empty(); i++) if (goes.count(i) && PathIsDirectory(iconSetDir(goes[i]).c_str())) { if (pass) r.show = goes[i]; else for (auto& m : r.made) if (same(setOf(m), goes[i])) { r.show = goes[i]; break; } }
    if (r.show.empty() && !r.skipped.empty()) r.show = setOf(r.skipped[0].second); return r;
}
void iconImportUndo(const IconImported& r, IconWork& w) {
    w.done = 0; w.total = (int)r.made.size(); for (auto& f : r.made) { DeleteFile(deep(f).c_str()); w.done++; } for (auto& s : r.madeSets) { DeleteFile((iconSetDir(s) + INFO).c_str()); RemoveDirectory(iconSetDir(s).c_str()); }
    for (auto& i : r.oldInfo) if (i.second.group.empty() && i.second.from.empty()) DeleteFile((iconSetDir(i.first) + INFO).c_str()); else putInfo(i.first, i.second);
}
Str iconKeepIcon(const Str& lib, int idx, const Str& set) {
    Str f = iconsOf(lib), t = packTemp(), n = leaf(f), r; if (t.empty()) return L""; if (n.size() > 4 && same(n.substr(n.size() - 4), L".mun")) n.resize(n.size() - 4); IconWork w; IconsCut c = iconsCut(f, [&](int at, const Str& id) { return idx < 0 ? id == num(-idx) ? t + L"\\" + iconCutName(n, at, id) : Str() : at == idx ? t + L"\\" + iconCutName(n, at, id) : Str(); }, w); if (!c.made.empty()) r = iconKeepOne(c.made[0], set); packTempDone(t); return r;
}
Str iconKeepOne(const Str& f, const Str& set) {
    Str from = iconsOf(f); IconWork w; Library lib; lib.read(w, false); std::string h; auto v = lib.alike(sizeOf(from), from, h, 0); if (!v.empty()) return v[0]; Taking t; t.begin(set); Str to; return copyIn(from, t, w, to) ? Str() : to;
}

// ---- finding the ones that are here twice ----
static Str iconFile(const Str& spec) { Str s = expand(spec); if (isPicture(s)) return s; size_t c = s.rfind(L','), b = s.find_last_of(L"\\/"); return c == Str::npos || b != Str::npos && c < b ? s : s.substr(0, c); }
static void usedBy(const Config& c, IconUse& u) { for (auto* i : allItems(c)) for (auto* s : { &i->icon, &i->iconFull }) if (!s->empty()) u.files.insert(lower(iconFile(*s))); for (auto& w : c.winIcons) u.files.insert(lower(iconFile(w.second))); if (!c.skinStart.empty()) u.files.insert(lower(iconFile(c.skinStart))); if (!c.iconStyle.empty()) u.sets.insert(lower(c.iconStyle)); }
IconUse iconUse(const Config& c, const std::vector<SavedSetup>& v) { IconUse u; usedBy(c, u); for (auto& s : v) usedBy(s.c, u); return u; }
bool ownFolderIcon(const Str& dir, Str& spec);          // icons.cpp

IconDoubles iconFindDoubles(const IconUse& use, const Str& style, IconWork& w) {
    IconDoubles o; w.done = w.total = 0; w.at(L"Looking through your icon sets\u2026"); Library lib; lib.read(w, true); std::map<std::string, std::vector<Str>> by; o.files = w.total;
    for (auto& k : lib.by) for (auto& f : k.second) { if (w.stop) { o.stopped = true; return o; } w.done++; if (k.second.size() < 2) continue; w.at(relOf(f.path)); std::string h; if (hashFile(f.path, h, &w.stop)) by[h].push_back(f.path); }
    std::map<Str, bool> styles; std::map<Str, std::map<Str, std::string>> need; for (auto& s : iconSets()) if (iconSetIsStyle(s)) styles[s] = true;
    std::map<Str, std::string> hashOf; for (auto& b : by) for (auto& f : b.second) hashOf[lower(f)] = b.first; std::map<Str, bool> num_; auto isNum = [&](const Str& f) { auto i = num_.find(f); return i != num_.end() ? i->second : num_[f] = numbered(f); };
    for (auto& k : lib.by) for (auto& f : k.second) { Str s = setOf(f.path); if (!styles.count(s) || !isNum(f.path)) continue; auto h = hashOf.find(lower(f.path)); need[s][lower(leaf(f.path))] = h == hashOf.end() ? std::string() : h->second; }
    std::set<Str> going; for (auto it = need.rbegin(); it != need.rend(); ++it) { auto& a = *it;          // every numbered icon of a, under the same name, in b too
        if (same(a.first, style)) continue; bool worn = false; for (auto& f : a.second) if (use.files.count(L"*" + lower(iconSetDir(a.first) + L"\\" + f.first))) worn = true; if (worn) continue;       // a folder in Windows shows one of these as its icon
        for (auto& b : need) { if (a.first == b.first || going.count(b.first)) continue; bool all = true; for (auto& f : a.second) { auto i = b.second.find(f.first); if (f.second.empty() || i == b.second.end() || i->second != f.second) { all = false; break; } } if (!all) continue; DoubleSet d; d.gone = a.first; d.kept = b.first; for (auto& f : a.second) d.files.push_back({ iconSetDir(a.first) + L"\\" + f.first, iconSetDir(b.first) + L"\\" + f.first }); o.sets.push_back(d); going.insert(a.first); break; }
    }
    for (auto& s : o.sets) for (bool more = true; more; ) { more = false; for (auto& q : o.sets) if (same(s.kept, q.gone)) { s.kept = q.kept; for (auto& f : s.files) f.second = iconSetDir(q.kept) + L"\\" + leaf(f.first); more = true; break; } }      // the one kept may be going too: straight to the one that stays, which has all of both
    for (auto& b : by) {
        if (b.second.size() < 2) continue; DoubleGroup g; int held = 0; for (auto& f : b.second) { DoubleCopy c; c.set = setOf(f); c.path = f; c.used = use.files.count(lower(f)) > 0; if (styles.count(c.set) && isNum(f)) { if (going.count(c.set)) continue; c.held = 1; } else if (use.files.count(L"*" + lower(f))) c.held = 2; if (c.held) held++; g.v.push_back(c); }
        if (g.v.size() < 2) continue; if (held == (int)g.v.size()) { o.held += held - 1; continue; } o.held += std::max(0, held - 1);
        std::sort(g.v.begin(), g.v.end(), [](const DoubleCopy& a, const DoubleCopy& b) { if ((a.held > 0) != (b.held > 0)) return a.held > 0; if (a.used != b.used) return a.used; Str x = leaf(a.path), y = leaf(b.path); bool p = x.find(L" (") != Str::npos, q = y.find(L" (") != Str::npos; if (p != q) return q; return byName(a.path, b.path); }); o.groups.push_back(std::move(g));
    }
    std::sort(o.groups.begin(), o.groups.end(), [](const DoubleGroup& a, const DoubleGroup& b) { return byName(relOf(a.v[0].path), relOf(b.v[0].path)); }); return o;
}

IconMoves iconCheckMoves(const IconDoubles& d, IconWork& w) {
    IconMoves m; w.done = 0; int n = 0; for (auto& s : d.sets) if (s.on) n += (int)s.files.size(); for (auto& g : d.groups) if (g.on) n += (int)g.v.size() - 1; w.total = n; auto pair = [&](const Str& a, const Str& b) { w.done++; w.at(relOf(a)); if (same(a, b) || !sameBytes(a, b)) return false; m.files[lower(a)] = b; return true; };
    for (auto& s : d.sets) if (s.on && !w.stop) { bool all = true; for (auto& f : s.files) if (!pair(f.first, f.second)) all = false; if (all) m.sets[lower(s.gone)] = s.kept; else for (auto& f : s.files) m.files.erase(lower(f.first)); }
    for (auto& g : d.groups) if (g.on && !w.stop) for (int i = 0; i < (int)g.v.size(); i++) if (i != g.keep && !g.v[i].held) pair(g.v[i].path, g.v[g.keep].path);
    if (w.stop) return {}; return m;
}

// ---- where an icon went ----
static Str movesFile() { return root() + L"Moved Icons.txt"; }
static std::mutex movesLock; static bool movesRead = false; static IconMoves moved;         // in here paths are from the Icon Sets folder on
static void movesLoad() {       // with movesLock held
    if (movesRead) return; movesRead = true; Str t; if (!readTextFile(movesFile(), t)) return; for (size_t p = 0; p < t.size(); ) { size_t e = t.find(L'\n', p); if (e == Str::npos) e = t.size(); Str l = t.substr(p, e - p); p = e + 1; while (!l.empty() && l.back() == L'\r') l.pop_back(); size_t a = l.find(L'|'), b = l.find(L'|', a + 1); if (a == Str::npos || b == Str::npos) continue; Str k = l.substr(0, a), x = l.substr(a + 1, b - a - 1), y = l.substr(b + 1); if (k == L"Icon") moved.files[lower(x)] = y; else if (k == L"Set") moved.sets[lower(x)] = y; }
}
bool iconMovesKeep(const IconMoves& m) {
    std::lock_guard<std::mutex> l(movesLock); movesLoad(); IconMoves n = moved; for (auto& f : m.files) { n.files[lower(relOf(f.first))] = relOf(f.second); n.files.erase(lower(relOf(f.second))); } for (auto& s : m.sets) { n.sets[s.first] = s.second; n.sets.erase(lower(s.second)); }
    Str t; for (auto& f : n.files) t += L"Icon|" + f.first + L"|" + f.second + L"\r\n"; for (auto& s : n.sets) t += L"Set|" + s.first + L"|" + s.second + L"\r\n"; if (!writeSafe(movesFile(), t)) return false; moved = n; return true;
}
static bool follow(Str& spec, const IconMoves* now) {
    if (spec.empty()) return false; Str f = iconFile(spec), full = expand(spec), r = relOf(f), tail = full.substr(std::min(full.size(), f.size())); if (r.empty()) return false; Str to = f;
    if (now) { auto i = now->files.find(lower(f)); if (i == now->files.end()) return false; to = i->second; }
    else { for (int n = 0; n < 20; n++) { auto i = moved.files.find(lower(relOf(to))); if (i == moved.files.end() || GetFileAttributes(to.c_str()) != INVALID_FILE_ATTRIBUTES) break; to = root() + i->second; } if (same(to, f) || GetFileAttributes(to.c_str()) == INVALID_FILE_ATTRIBUTES) return false; } spec = to + tail; return true;
}
bool iconsFollow(Config& c, const IconMoves* now) {
    std::unique_lock<std::mutex> l(movesLock, std::defer_lock); if (!now) { l.lock(); movesLoad(); if (moved.files.empty() && moved.sets.empty()) return false; }
    bool any = false; for (auto* i : allItems(c)) { any |= follow(i->icon, now); any |= follow(i->iconFull, now); } for (auto& w : c.winIcons) any |= follow(w.second, now); any |= follow(c.skinStart, now);
    auto& s = now ? now->sets : moved.sets; for (int n = 0; n < 20 && !c.iconStyle.empty(); n++) { auto i = s.find(lower(c.iconStyle)); if (i == s.end() || !now && iconSetIsStyle(c.iconStyle)) break; c.iconStyle = i->second; any = true; if (now) break; } return any;
}
int iconDiscard(const IconMoves& m, IconWork& w) {
    w.done = 0; w.total = (int)m.files.size(); int gone = 0; std::vector<Str> v; std::set<Str> dirs; for (auto& f : m.files) v.push_back(f.first);
    for (size_t at = 0; at < v.size() && !w.stop; at += 40) {
        ComPtr<IFileOperation> o; if (FAILED(CoCreateInstance(CLSID_FileOperation, 0, CLSCTX_ALL, IID_PPV_ARGS(&o))) || FAILED(o->SetOperationFlags(FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_NOERRORUI | FOF_SILENT))) break; size_t end = std::min(v.size(), at + 40); int n = 0;
        for (size_t i = at; i < end; i++) { ComPtr<IShellItem> s; auto k = m.files.find(v[i]); if (!sameBytes(v[i], k->second)) continue; if (SUCCEEDED(SHCreateItemFromParsingName(v[i].c_str(), 0, IID_PPV_ARGS(&s))) && SUCCEEDED(o->DeleteItem(s.Get(), 0))) n++; dirs.insert(up(v[i])); }       // never without its other copy there, still the same
        if (n) o->PerformOperations(); for (size_t i = at; i < end; i++) if (GetFileAttributes(v[i].c_str()) == INVALID_FILE_ATTRIBUTES) gone++; w.done = (int)end;
    }
    for (auto& d : dirs) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((d + L"\\*").c_str(), &f); bool other = false; if (h == INVALID_HANDLE_VALUE) continue; do if (wcscmp(f.cFileName, L".") && wcscmp(f.cFileName, L"..") && _wcsicmp(f.cFileName, INFO + 1)) other = true; while (FindNextFile(h, &f)); FindClose(h); if (!other) { DeleteFile((d + INFO).c_str()); RemoveDirectory(d.c_str()); } } return gone;
}
