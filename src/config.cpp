// Settings: one readable text file, written safely, with a dated copy kept after every change.
#include "common.h"
#include <mutex>

Config cfg;
Str dataDir;
static std::vector<Str> undo;
static Str lastText;

UINT newId() { static UINT n = 0; return ++n; }

static Str num(int v) { return std::to_wstring(v); }
static Str clean(Str s) { for (auto& c : s) if (c == L'\r' || c == L'\n') c = L' '; return s; }

Str toText(const Config& c) {
    Str o = L"; StormDock settings. A dated copy is kept in the backup folder after every change.\r\n[Dock]\r\n";
    auto n = [&](const wchar_t* k, int v) { o += Str(k) + L"=" + num(v) + L"\r\n"; };
    auto s = [&](const wchar_t* k, const Str& v) { if (!v.empty()) o += Str(k) + L"=" + clean(v) + L"\r\n"; };
    n(L"Edge", c.edge); n(L"Mode", c.mode); n(L"FollowPrimary", c.primary); s(L"Monitor", c.monitor);
    n(L"Size", c.size); n(L"Zoom", c.zoom); n(L"ZoomOn", c.zoomOn); n(L"Bounce", c.bounce); n(L"SmokePuff", c.puff); n(L"Spread", c.spread); n(L"Spacing", c.spacing);
    n(L"SeparatorWidth", c.sepWidth); n(L"Gap", c.gap); n(L"Locked", c.locked); n(L"Labels", c.labels);
    n(L"Indicators", c.indicators); n(L"HideForFullScreen", c.hideFull); n(L"HardwareAcceleration", c.gpu); n(L"ShowDelay", c.showDelay); n(L"HideDelay", c.hideDelay); n(L"Updates", c.updates);
    s(L"LabelFont", c.labelFont); n(L"LabelSize", c.labelSize); n(L"LabelWeight", c.labelWeight); n(L"LabelStretch", c.labelStretch); n(L"LabelItalic", c.labelItalic);
    n(L"LabelBackground", c.labelBox); n(L"LabelText", c.labelText); n(L"LabelBackColour", c.labelBack);
    if (c.accent >= 0) n(L"Accent", c.accent); s(L"IconStyle", c.iconStyle); s(L"BackupFolder", c.backupDir);
    o += L"\r\n[Glass]\r\n";
    const Glass& g = c.glass;
    n(L"Preset", g.preset); n(L"Tint", (int)g.tint); n(L"MatchWindows", g.matchWindows); n(L"Intensity", g.intensity); n(L"Blur", g.blur);
    n(L"Shine", g.shine); n(L"Border", g.border); n(L"Shadow", g.shadow); n(L"Radius", g.radius); n(L"Classic", g.classic);
    for (auto& i : c.items) {
        o += L"\r\n[Item]\r\n";
        n(L"Type", i.type);
        if (i.type == IT_SEPARATOR) continue;
        s(L"Title", i.title); s(L"Target", i.target); s(L"Args", i.args); s(L"StartIn", i.dir);
        s(L"Icon", i.icon); s(L"IconFull", i.iconFull); if (i.admin) n(L"Admin", 1);
    }
    return o + L"\r\n[End]\r\nItems=" + num((int)c.items.size()) + L"\r\n";
}

bool fromText(const Str& t, Config& out) {
    Config c; Str sec; int end = -1; size_t p = 0;
    while (p < t.size()) {
        size_t e = t.find(L'\n', p); if (e == Str::npos) e = t.size();
        Str l = t.substr(p, e - p); p = e + 1;
        while (!l.empty() && (l.back() == L'\r')) l.pop_back();
        if (l.empty() || l[0] == L';') continue;
        if (l[0] == L'[') { sec = l; if (sec == L"[Item]") { c.items.emplace_back(); c.items.back().id = newId(); } continue; }
        size_t q = l.find(L'='); if (q == Str::npos) continue;
        Str k = l.substr(0, q), v = l.substr(q + 1); int n = _wtoi(v.c_str());
        auto lim = [&](int a, int b) { return std::min(b, std::max(a, n)); };
        if (sec == L"[Dock]") {
            if (k == L"Edge") c.edge = lim(0, 3); else if (k == L"Mode") c.mode = lim(0, 3); else if (k == L"FollowPrimary") c.primary = n != 0;
            else if (k == L"Monitor") c.monitor = v; else if (k == L"Size") c.size = lim(16, 128); else if (k == L"Zoom") c.zoom = lim(16, 256);
            else if (k == L"ZoomOn") c.zoomOn = n != 0; else if (k == L"Bounce") c.bounce = n != 0; else if (k == L"SmokePuff") c.puff = n != 0; else if (k == L"Spread") c.spread = lim(10, 60); else if (k == L"Spacing") c.spacing = lim(0, 40);
            else if (k == L"SeparatorWidth") c.sepWidth = lim(10, 150); else if (k == L"Gap") c.gap = lim(0, 60); else if (k == L"Locked") c.locked = n != 0;
            else if (k == L"Labels") c.labels = n != 0; else if (k == L"Indicators") c.indicators = n != 0; else if (k == L"HideForFullScreen") c.hideFull = n != 0;
            else if (k == L"HardwareAcceleration") c.gpu = n != 0; else if (k == L"ShowDelay") c.showDelay = lim(0, 3000); else if (k == L"HideDelay") c.hideDelay = lim(0, 5000); else if (k == L"Updates") c.updates = lim(0, 2);
            else if (k == L"LabelFont") c.labelFont = v.substr(0, 100); else if (k == L"LabelSize") c.labelSize = lim(8, 48); else if (k == L"LabelWeight") c.labelWeight = lim(100, 950); else if (k == L"LabelStretch") c.labelStretch = lim(1, 9);
            else if (k == L"LabelItalic") c.labelItalic = n != 0; else if (k == L"LabelBackground") c.labelBox = n != 0; else if (k == L"LabelText") c.labelText = n & 0xFFFFFF; else if (k == L"LabelBackColour") c.labelBack = n & 0xFFFFFF;
            else if (k == L"Accent") c.accent = n < 0 ? -1 : n & 0xFFFFFF; else if (k == L"IconStyle") c.iconStyle = v; else if (k == L"BackupFolder") c.backupDir = v;
        } else if (sec == L"[Glass]") {
            Glass& g = c.glass;
            if (k == L"Preset") g.preset = lim(0, 2); else if (k == L"Tint") g.tint = (COLORREF)n & 0xFFFFFF; else if (k == L"MatchWindows") g.matchWindows = n != 0;
            else if (k == L"Intensity") g.intensity = lim(0, 100); else if (k == L"Blur") g.blur = lim(0, 100); else if (k == L"Shine") g.shine = lim(0, 100);
            else if (k == L"Border") g.border = lim(0, 100); else if (k == L"Shadow") g.shadow = lim(0, 100); else if (k == L"Radius") g.radius = lim(0, 40);
            else if (k == L"Classic") g.classic = n != 0;
        } else if (sec == L"[Item]") {
            Item& i = c.items.back();
            if (k == L"Type") i.type = lim(0, 2); else if (k == L"Title") i.title = v; else if (k == L"Target") i.target = v; else if (k == L"Args") i.args = v;
            else if (k == L"StartIn") i.dir = v; else if (k == L"Icon") i.icon = v; else if (k == L"IconFull") i.iconFull = v; else if (k == L"Admin") i.admin = n != 0;
        } else if (sec == L"[End]" && k == L"Items") end = n;
    }
    if (end != (int)c.items.size()) return false;      // cut short or damaged
    out = c; return true;
}

bool readTextFile(const Str& path, Str& out) {
    HANDLE h = CreateFile(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = GetFileSize(h, 0), got = 0; if (n > 16u << 20) { CloseHandle(h); return false; }
    std::string b(n, 0); BOOL ok = ReadFile(h, &b[0], n, &got, 0); CloseHandle(h);
    if (!ok || got != n) return false;
    if (n >= 2 && (BYTE)b[0] == 0xFF && (BYTE)b[1] == 0xFE) { out.assign((const wchar_t*)(b.data() + 2), (n - 2) / 2); return true; }
    size_t o = n >= 3 && !memcmp(b.data(), "\xEF\xBB\xBF", 3) ? 3 : 0; UINT cp = CP_UTF8;
    int len = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, b.data() + o, (int)(n - o), 0, 0);
    if (!len && n > o) { cp = CP_ACP; len = MultiByteToWideChar(cp, 0, b.data() + o, (int)(n - o), 0, 0); }
    out.resize(len); if (len) MultiByteToWideChar(cp, 0, b.data() + o, (int)(n - o), &out[0], len);
    return true;
}

// Written to a side file, flushed to the disk, then swapped in, so a crash or power cut can't leave half a file.
static bool writeSafe(const Str& path, const Str& text) {
    int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), 0, 0, 0, 0);
    std::string b(n, 0); WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), &b[0], n, 0, 0);
    Str tmp = path + L".new"; DWORD put = 0;
    HANDLE h = CreateFile(tmp.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false;
    BOOL ok = WriteFile(h, b.data(), n, &put, 0) && put == (DWORD)n && FlushFileBuffers(h); CloseHandle(h);
    if (ok) ok = MoveFileEx(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFile(tmp.c_str());
    return ok != 0;
}

Str backupFolder() {
    if (ownData) return dataDir + L"\\Backups";
    static Str dir;
    if (dir.empty()) {                                  // a different folder tree from the settings, so losing one leaves the other
        PWSTR p = 0;
        if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Documents, 0, 0, &p))) dir = Str(p) + L"\\StormDock Backups"; else dir = dataDir + L"\\Backups";
        CoTaskMemFree(p);
    }
    return dir;
}

static std::vector<Str> names(const Str& dir) {
    std::vector<Str> v; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((dir + L"\\StormDock *.ini").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) { do v.push_back(f.cFileName); while (FindNextFile(h, &f)); FindClose(h); }
    std::sort(v.rbegin(), v.rend()); return v;
}

// Keeps the newest 300, then the last one of each day.
static void prune(const Str& dir) {
    auto v = names(dir); Str day;
    for (size_t i = 0; i < v.size(); i++) { Str d = v[i].substr(0, 20); if (i >= 300 && d == day) DeleteFile((dir + L"\\" + v[i]).c_str()); day = d; }
}

static Str backupName() { SYSTEMTIME t; GetLocalTime(&t); wchar_t n[80]; swprintf_s(n, L"\\StormDock %04d-%02d-%02d %02d-%02d-%02d-%03d.ini", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds); return n; }
static bool backupTo(const Str& dir, const Str& text, const Str& name) {
    SHCreateDirectoryEx(0, dir.c_str(), 0); if (!writeSafe(dir + name, text)) return false;
    prune(dir); return true;
}

// The second folder is often on another PC, so its copies are written in the background, in order. Ones that can't be wait for the next change.
struct Second { Str dir, name, text; }; static std::mutex secondLock; static std::vector<Second> second; static bool secondBusy;
static void backupSecond(const Str& name, const Str& text) {
    std::lock_guard<std::mutex> l(secondLock); if (second.size() >= 100) second.erase(second.begin()); second.push_back({ cfg.backupDir, name, text }); if (secondBusy) return; secondBusy = true;
    TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE in, void*) {
        CallbackMayRunLong(in); bool ok = true;
        for (;;) { Second s; { std::lock_guard<std::mutex> l(secondLock); if (second.empty() || !ok) { secondBusy = false; break; } s = second.front(); second.erase(second.begin()); } ok = netUp(netHost(s.dir), 10000, 6000) && backupTo(s.dir, s.text, s.name); if (!ok) { std::lock_guard<std::mutex> l(secondLock); second.insert(second.begin(), s); } }
        PostMessage(hMain, WM_APP_SECOND, 0, !ok);
    }, 0, 0);
}

bool saveConfig(Str& err) {
    Str t = toText(cfg);
    if (t == lastText) return true;
    SHCreateDirectoryEx(0, dataDir.c_str(), 0);
    bool a = writeSafe(dataDir + L"\\settings.ini", t), b; Str n = backupName(); b = backupTo(backupFolder(), t, n); if (!cfg.backupDir.empty()) backupSecond(n, t);
    if (!a) err = L"The settings couldn't be saved to " + dataDir + L".";
    else if (!b) err = L"The settings were saved, but the backup couldn't be written to " + backupFolder() + L".";
    if (a) lastText = t;
    return a && b;
}

std::vector<Backup> listBackups(size_t most) {
    std::vector<Backup> r; Str dir = backupFolder();
    for (auto& n : names(dir)) {
        if (r.size() >= most) break;
        Str t; Config c; if (!readTextFile(dir + L"\\" + n, t) || !fromText(t, c)) continue;
        Str w = n.substr(10, 19); for (size_t i = 11; i < w.size(); i++) if (w[i] == L'-') w[i] = L':';
        r.push_back({ dir + L"\\" + n, w, (int)c.items.size() });
    }
    return r;
}

bool loadConfig(Str& note) {
    Str t; Str f = dataDir + L"\\settings.ini"; bool there = readTextFile(f, t);
    if (there && fromText(t, cfg)) {      // edited by hand since the last backup? keep a copy of that too
        lastText = t; auto b = names(backupFolder()); Str old; if (b.empty() || !readTextFile(backupFolder() + L"\\" + b[0], old) || old != t) backupTo(backupFolder(), t, backupName()); return true;
    }
    auto b = listBackups(1);
    if (b.empty()) { if (there) { CopyFile(f.c_str(), (f + L".damaged").c_str(), FALSE); note = L"The settings file was damaged and there was no backup. A copy of it was kept as settings.ini.damaged."; } return false; }
    if (there) CopyFile(f.c_str(), (f + L".damaged").c_str(), FALSE);
    if (!readTextFile(b[0].path, t) || !fromText(t, cfg)) return false;
    note = Str(there ? L"The settings file was damaged" : L"The settings file was missing") + L", so the backup from " + b[0].when + L" was put back.";
    Str err; saveConfig(err); return true;
}

void rememberForUndo() { if (!lastText.empty() && (undo.empty() || undo.back() != lastText)) { undo.push_back(lastText); if (undo.size() > 100) undo.erase(undo.begin()); } }
bool undoAvailable() { return !undo.empty(); }
bool undoLast() { if (undo.empty()) return false; Str t = undo.back(); undo.pop_back(); return fromText(t, cfg); }
