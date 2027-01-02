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
    Config c = out; DockCfg like; if (!c.docks.empty()) like = c.docks[0]; like.items.clear(); like.hidden = false; c.docks.clear(); int skipped = 0, seps = 0, count = 0;
    Ini gs; bool haveGs = readIni(file.substr(0, file.rfind(L'\\')) + L"\\Settings.ini", gs);
    for (int d = 1; d <= docks && c.docks.size() < DOCKS_MOST; d++) {
        Str D = std::to_wstring(d); auto& s = ini[L"settings" + D]; int n = _wtoi(s[L"group1count"].c_str()); DockCfg k = like; if (d > 1) { k.id = 0; k.name.clear(); }
        auto v = [&](const wchar_t* w, int def) { auto i = s.find(w); return i == s.end() || i->second.empty() ? def : _wtoi(i->second.c_str()); };
        k.size = std::min(128, std::max(16, v(L"sizenormal", k.size))); int z = v(L"sizezoom", 0); if (z > 0) { k.zoomPx = std::min<int>(ZOOM_PX_MOST, std::max(k.size, z)); k.zoom = 0; }       // pixels, as in StormDock's own older files
        k.edge = std::min(3, std::max(0, v(L"dockposition", k.edge)));                     // same numbers as Windows: left, top, right, bottom
        k.mode = v(L"autohide", 0) ? MODE_AUTOHIDE : v(L"reserveedge", 0) ? MODE_VISIBLE : MODE_ONTOP;
        k.showDelay = std::min(3000, std::max(0, v(L"autohideshowdelay", k.showDelay))); k.spacing = 0; k.zoomOn = true; if (haveGs) k.locked = gs[L"settings"][L"dragginglocked"] == L"1";
        Str bg = lower(ini[L"appearance" + D][L"background"]); if (bg.find(L"aero glass") != Str::npos) k.glass = glassPreset(0), k.matchFence = 0;
        for (int g = 1; g <= 50; g++) {                                                         // tabbed docks hold several groups
            int m = g == 1 ? n : _wtoi(s[L"group" + std::to_wstring(g) + L"count"].c_str()); if (!m) { if (g > 1) break; continue; }
            for (int q = 1; q <= m; q++) {
                Str key = L"item(" + D + (docks > 1 || g > 1 ? L"" : L"") + L"-" + std::to_wstring(q) + L")"; if (g > 1) key = L"item(" + D + L"-" + std::to_wstring(g) + L"-" + std::to_wstring(q) + L")";
                auto f = ini.find(key); if (f == ini.end()) { skipped++; continue; } auto& o = f->second;
                Item i; i.id = newId(); Str type = lower(o[L"type"]);
                if (type == L"separator") { i.type = IT_SEPARATOR; seps++; k.items.push_back(i); continue; }
                if (type == L"recyclebin") {
                    i.type = IT_BIN; i.title = L"Recycle Bin"; auto pic = [&](const wchar_t* w) { Str p = o[w]; return p.find(L"::") == 0 ? Str() : p; };
                    i.icon = pic(L"imageempty"); i.iconFull = pic(L"imagefull"); k.items.push_back(i); count++; continue;
                }
                if (type != L"shortcut" || o[L"target"].empty()) { skipped++; continue; }
                i.title = o[L"title"]; i.target = o[L"target"]; i.args = o[L"args"]; i.dir = o[L"startin"];
                if (i.args.find(L"::{") == 0) { i.target = L"shell:" + i.args; i.args.clear(); }  // This PC and friends
                Str img = o[L"image"]; if (o[L"iconmanuallyset"] == L"1" && !img.empty() && lower(img) != lower(i.target)) i.icon = img;
                k.items.push_back(i); count++;
            }
        }
        if (d == 1 || !k.items.empty()) c.docks.push_back(k);
    }
    dockFillIn(c); out = c;
    report = std::to_wstring(count) + L" icons and " + std::to_wstring(seps) + L" separators" + (c.docks.size() > 1 ? L" on " + std::to_wstring(c.docks.size()) + L" docks" : L"") + L" were imported.";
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

bool iconSetIsStyle(const Str& name) { Str d = iconSetDir(name) + L"\\"; for (auto f : { L"imageres_3.ico", L"shell32_4.ico" }) if (PathFileExists((d + f).c_str())) return true; d.pop_back(); return !iconLibOf(d, true).empty() || !iconLibOf(d, false).empty(); }
int iconSetsInUse(const std::vector<Str>& names) {
    int n = 0; for (auto* i : allItems(cfg)) { bool in = false; for (auto& s : names) { Str d = iconSetDir(s) + L"\\"; for (auto& p : { i->icon, i->iconFull }) { Str q = expand(p); if (q.size() > d.size() && !_wcsnicmp(q.c_str(), d.c_str(), d.size())) in = true; } } n += in; }
    for (auto& w : cfg.winIcons) for (auto& s : names) { Str d = iconSetDir(s) + L"\\", q = expand(w.second); if (q.size() > d.size() && !_wcsnicmp(q.c_str(), d.c_str(), d.size())) { n++; break; } } return n;
}
std::vector<Str> removeIconSets(const std::vector<Str>& names) {
    std::vector<Str> left; auto known = iconSets(); ComPtr<IFileOperation> o; bool ok = SUCCEEDED(CoCreateInstance(CLSID_FileOperation, 0, CLSCTX_ALL, IID_PPV_ARGS(&o))) && SUCCEEDED(o->SetOperationFlags(FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_NOERRORUI | FOF_SILENT)); int n = 0;       // Windows asks first if one can't go to the Recycle Bin
    for (auto& s : names) { if (std::find(known.begin(), known.end(), s) == known.end()) continue; ComPtr<IShellItem> i; if (ok && SUCCEEDED(SHCreateItemFromParsingName(iconSetDir(s).c_str(), 0, IID_PPV_ARGS(&i))) && SUCCEEDED(o->DeleteItem(i.Get(), 0))) n++; }
    if (n) o->PerformOperations(); for (auto& s : names) if (PathIsDirectory(iconSetDir(s).c_str())) left.push_back(s); return left;
}
