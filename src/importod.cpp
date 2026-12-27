// Bringing things in: an ObjectDock setup, and icon sets (.ico, pictures, .dll, whole folders).
#include "common.h"

Str findObjectDock() {
    PWSTR p = 0; Str base; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, 0, &p))) base = p; CoTaskMemFree(p);
    for (auto d : { L"\\Stardock\\ObjectDockPlus\\CurrentTheme.ini", L"\\Stardock\\ObjectDock\\CurrentTheme.ini", L"\\Stardock\\ObjectDockFree\\CurrentTheme.ini" })
        if (PathFileExists((base + d).c_str())) return base + d;
    return L"";
}

typedef std::map<Str, std::map<Str, Str>> Ini;
static Str lower(Str s) { CharLowerBuff(&s[0], (DWORD)s.size()); return s; }
static Str trim(Str s) { while (!s.empty() && iswspace(s.back())) s.pop_back(); size_t i = 0; while (i < s.size() && iswspace(s[i])) i++; return s.substr(i); }

static bool readIni(const Str& f, Ini& ini) {
    Str t; if (!readTextFile(f, t)) return false; Str sec; size_t p = 0;
    while (p < t.size()) {
        size_t e = t.find(L'\n', p); if (e == Str::npos) e = t.size(); Str l = trim(t.substr(p, e - p)); p = e + 1;
        if (l.size() > 1 && l[0] == L'[' && l.back() == L']') sec = lower(l.substr(1, l.size() - 2));
        else { size_t q = l.find(L'='); if (q != Str::npos) ini[sec][lower(trim(l.substr(0, q)))] = trim(l.substr(q + 1)); }
    }
    return true;
}

bool importObjectDock(const Str& file, Config& out, Str& report) {
    Ini ini;
    if (!readIni(file, ini)) { report = L"The file couldn't be read."; return false; }
    int docks = _wtoi(ini[L"settings"][L"numberofdocks"].c_str());
    if (docks < 1) { report = L"This isn't an ObjectDock setup file. Look for CurrentTheme.ini."; return false; }
    Config c = out; c.items.clear(); int skipped = 0, seps = 0, count = 0; bool first = true;
    for (int d = 1; d <= docks; d++) {
        Str D = std::to_wstring(d); auto& s = ini[L"settings" + D]; int n = _wtoi(s[L"group1count"].c_str());
        if (first) {
            auto v = [&](const wchar_t* k, int def) { auto i = s.find(k); return i == s.end() || i->second.empty() ? def : _wtoi(i->second.c_str()); };
            c.size = std::min(128, std::max(16, v(L"sizenormal", c.size))); c.zoom = std::min(256, std::max(c.size, v(L"sizezoom", c.zoom)));
            c.edge = std::min(3, std::max(0, v(L"dockposition", c.edge)));                     // same numbers as Windows: left, top, right, bottom
            c.mode = v(L"autohide", 0) ? MODE_AUTOHIDE : v(L"reserveedge", 0) ? MODE_VISIBLE : MODE_ONTOP;
            c.showDelay = std::min(3000, std::max(0, v(L"autohideshowdelay", c.showDelay))); c.spacing = 0; c.zoomOn = true;
            Str st = file.substr(0, file.rfind(L'\\')) + L"\\Settings.ini"; Ini gs; if (readIni(st, gs)) c.locked = gs[L"settings"][L"dragginglocked"] == L"1";
            Str bg = lower(ini[L"appearance1"][L"background"]); if (bg.find(L"aero glass") != Str::npos) c.glass = glassPreset(0);
            first = false;
        }
        for (int g = 1; g <= 50; g++) {                                                         // tabbed docks hold several groups
            int m = g == 1 ? n : _wtoi(s[L"group" + std::to_wstring(g) + L"count"].c_str()); if (!m) { if (g > 1) break; continue; }
            for (int k = 1; k <= m; k++) {
                Str key = L"item(" + D + (docks > 1 || g > 1 ? L"" : L"") + L"-" + std::to_wstring(k) + L")"; if (g > 1) key = L"item(" + D + L"-" + std::to_wstring(g) + L"-" + std::to_wstring(k) + L")";
                auto f = ini.find(key); if (f == ini.end()) { skipped++; continue; } auto& o = f->second;
                Item i; i.id = newId(); Str type = lower(o[L"type"]);
                if (type == L"separator") { i.type = IT_SEPARATOR; seps++; c.items.push_back(i); continue; }
                if (type == L"recyclebin") {
                    i.type = IT_BIN; i.title = L"Recycle Bin"; auto pic = [&](const wchar_t* k) { Str p = o[k]; return p.find(L"::") == 0 ? Str() : p; };
                    i.icon = pic(L"imageempty"); i.iconFull = pic(L"imagefull"); c.items.push_back(i); count++; continue;
                }
                if (type != L"shortcut" || o[L"target"].empty()) { skipped++; continue; }
                i.title = o[L"title"]; i.target = o[L"target"]; i.args = o[L"args"]; i.dir = o[L"startin"];
                if (i.args.find(L"::{") == 0) { i.target = L"shell:" + i.args; i.args.clear(); }  // This PC and friends
                Str img = o[L"image"]; if (o[L"iconmanuallyset"] == L"1" && !img.empty() && lower(img) != lower(i.target)) i.icon = img;
                c.items.push_back(i); count++;
            }
        }
    }
    out = c;
    report = std::to_wstring(count) + L" icons and " + std::to_wstring(seps) + L" separators were imported.";
    if (skipped) report += L"\n" + std::to_wstring(skipped) + L" items were left out because StormDock has nothing like them.";
    return true;
}

// ---- icon sets: each is a folder of files under the data folder, so the originals can move or go ----
static Str setsRoot() { return dataDir + L"\\Icon Sets"; }
Str iconSetDir(const Str& name) { return setsRoot() + L"\\" + name; }
std::vector<Str> iconSets() {
    std::vector<Str> v; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((setsRoot() + L"\\*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) { do if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != L'.') v.push_back(f.cFileName); while (FindNextFile(h, &f)); FindClose(h); }
    return v;
}

bool iconSetIsStyle(const Str& name) { Str d = iconSetDir(name) + L"\\"; for (auto f : { L"imageres_3.ico", L"imageres.dll", L"imageres.dll.mun", L"shell32_4.ico", L"shell32.dll", L"shell32.dll.mun" }) if (PathFileExists((d + f).c_str())) return true; return false; }
int iconSetsInUse(const std::vector<Str>& names) {
    int n = 0; for (auto& i : cfg.items) { bool in = false; for (auto& s : names) { Str d = iconSetDir(s) + L"\\"; for (auto& p : { i.icon, i.iconFull }) { Str q = expand(p); if (q.size() > d.size() && !_wcsnicmp(q.c_str(), d.c_str(), d.size())) in = true; } } n += in; }
    for (auto& w : cfg.winIcons) for (auto& s : names) { Str d = iconSetDir(s) + L"\\", q = expand(w.second); if (q.size() > d.size() && !_wcsnicmp(q.c_str(), d.c_str(), d.size())) { n++; break; } } return n;
}
std::vector<Str> removeIconSets(const std::vector<Str>& names) {
    std::vector<Str> left; auto known = iconSets(); ComPtr<IFileOperation> o; bool ok = SUCCEEDED(CoCreateInstance(CLSID_FileOperation, 0, CLSCTX_ALL, IID_PPV_ARGS(&o))) && SUCCEEDED(o->SetOperationFlags(FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_NOERRORUI | FOF_SILENT)); int n = 0;       // Windows asks first if one can't go to the Recycle Bin
    for (auto& s : names) { if (std::find(known.begin(), known.end(), s) == known.end()) continue; ComPtr<IShellItem> i; if (ok && SUCCEEDED(SHCreateItemFromParsingName(iconSetDir(s).c_str(), 0, IID_PPV_ARGS(&i))) && SUCCEEDED(o->DeleteItem(i.Get(), 0))) n++; }
    if (n) o->PerformOperations(); for (auto& s : names) if (PathIsDirectory(iconSetDir(s).c_str())) left.push_back(s); return left;
}

// Since 2019 Windows keeps the icons of its own .dll files in SystemResources, next to System32, in a file with .mun on the end. The .dll copied by itself has none.
static Str iconsOf(const Str& f) {
    if (_wcsicmp(PathFindExtension(f.c_str()), L".dll")) return f; size_t a = f.rfind(L'\\'); if (a == Str::npos) return f; Str dir = f.substr(0, a), n = f.substr(a + 1); size_t b = dir.rfind(L'\\');
    for (auto& m : { dir + L"\\" + n + L".mun", b == Str::npos ? Str() : dir.substr(0, b) + L"\\SystemResources\\" + n + L".mun" }) if (!m.empty() && PathFileExists(m.c_str())) return m; return f;
}

static void gather(const Str& path, std::vector<Str>& out, int depth) {
    DWORD a = GetFileAttributes(path.c_str()); if (a == INVALID_FILE_ATTRIBUTES) return;
    if (!(a & FILE_ATTRIBUTE_DIRECTORY)) { if (isIconLibrary(path) || isPicture(path)) out.push_back(path); return; }
    if (depth > 3 || (a & FILE_ATTRIBUTE_REPARSE_POINT)) return;
    WIN32_FIND_DATA f; HANDLE h = FindFirstFile((path + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return;
    do if (wcscmp(f.cFileName, L".") && wcscmp(f.cFileName, L"..")) gather(path + L"\\" + f.cFileName, out, depth + 1); while (FindNextFile(h, &f)); FindClose(h);
}

Str importIcons(const std::vector<Str>& paths, const Str& setName) {
    std::vector<Str> files; for (auto& p : paths) gather(p, files, 0);
    Str dir = iconSetDir(setName); int done = 0, bad = 0, empty = 0; SHCreateDirectoryEx(0, dir.c_str(), 0);
    for (auto& f : files) f = iconsOf(f); std::sort(files.begin(), files.end()); files.erase(std::unique(files.begin(), files.end()), files.end());
    for (auto& f : files) {
        if (isIconLibrary(f) && iconCount(f) == 0) { empty++; continue; }
        Str name = PathFindFileName(f.c_str()), to = dir + L"\\" + name;
        for (int n = 2; PathFileExists(to.c_str()) && n < 1000; n++) {                          // same name: keep both, unless it's the same file
            WIN32_FILE_ATTRIBUTE_DATA a{}, b{}; GetFileAttributesEx(f.c_str(), GetFileExInfoStandard, &a); GetFileAttributesEx(to.c_str(), GetFileExInfoStandard, &b);
            if (a.nFileSizeLow == b.nFileSizeLow && !CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime)) break;
            size_t dot = name.rfind(L'.'); to = dir + L"\\" + name.substr(0, dot) + L" (" + std::to_wstring(n) + L")" + name.substr(dot);
        }
        if (CopyFile(f.c_str(), to.c_str(), FALSE)) { SetFileAttributes(to.c_str(), FILE_ATTRIBUTE_NORMAL); done++; } else bad++;
    }
    if (!done) RemoveDirectory(dir.c_str());
    Str r = done ? std::to_wstring(done) + (done == 1 ? L" file was" : L" files were") + L" copied into the icon set \"" + setName + L"\"." : Str(L"No icons were found there.");
    if (empty) r += L"\n" + std::to_wstring(empty) + L" held no icons.";
    if (bad) r += L"\n" + std::to_wstring(bad) + L" couldn't be copied.";
    return r;
}
