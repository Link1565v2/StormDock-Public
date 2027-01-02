// Saved setups: how StormDock is set up, kept under a name. Each is a file of its own in the Setups folder beside the settings, and every
// version of it is copied to the backup folder as well. The same kind of file, with the icons' pictures and the screens' sizes added,
// carries setups to another PC. A file from elsewhere is only ever data: it is checked before anything is used, nothing in it says where
// a file is written, and nothing in it is looked for on another PC until the person decides to use it.
#include "fences.h"
#include "version.h"
bool logoBuiltIn(const Str&);       // skins.cpp
#include <bcrypt.h>
#include <wincrypt.h>
#include <set>

static const wchar_t* const EXT = L".stormdock"; static const char* const FIRST = "StormDock Setups\r\n"; static const int FORMAT = 2;       // 2: a file for other PCs with more than one dock, or none. Everything else is still written as 1, which older versions can read
static const DWORD MOST = 64u << 20; static const size_t PICMOST = 512u << 10;
static std::vector<SavedSetup> have; struct SetupUndo { Str file, text; bool was; }; static std::vector<SetupUndo> undone;

static Str num(int v) { return std::to_wstring(v); }
static Str stamp(bool file) { SYSTEMTIME t; GetLocalTime(&t); wchar_t b[60]; if (file) swprintf_s(b, L"%04d-%02d-%02d %02d-%02d-%02d-%03d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, t.wMilliseconds); else swprintf_s(b, L"%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute); return b; }
Str setupNow() { return stamp(false); }
static Str dir() { return dataDir + L"\\Setups"; }
static Str line(Str s, size_t most = 1000) { for (auto& c : s) if (c < 32) c = L' '; while (!s.empty() && s.back() == L' ') s.pop_back(); while (!s.empty() && s[0] == L' ') s.erase(0, 1); if (s.size() > most) s.resize(most); return s; }
static bool same(const Str& a, const Str& b) { return !_wcsicmp(a.c_str(), b.c_str()); }
static bool starts(const Str& s, const wchar_t* w) { return !_wcsnicmp(s.c_str(), w, wcslen(w)); }

// A name anyone may have typed, as one Windows takes for a file
static Str fileName(Str s, const wchar_t* other) {
    s = line(s, 60); for (auto& c : s) if (wcschr(L"\\/:*?\"<>|", c)) c = L'-'; while (!s.empty() && (s.back() == L' ' || s.back() == L'.')) s.pop_back(); while (!s.empty() && (s[0] == L'.' || s[0] == L' ')) s.erase(0, 1); if (s.empty()) return other;
    Str b = s.substr(0, s.find(L'.')); while (!b.empty() && b.back() == L' ') b.pop_back(); for (auto n : { L"CON", L"PRN", L"AUX", L"NUL", L"CONIN$", L"CONOUT$" }) if (same(b, n)) return L"_" + s; if (b.size() == 4 && (starts(b, L"COM") || starts(b, L"LPT"))) return L"_" + s; return s;
}

static bool readBytes(const Str& f, std::string& o, DWORD most, bool* big = 0) {
    HANDLE h = CreateFile(f.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; LARGE_INTEGER z; DWORD got = 0;
    if (GetFileType(h) != FILE_TYPE_DISK || !GetFileSizeEx(h, &z) || z.QuadPart > most) { if (big) *big = true; CloseHandle(h); return false; } o.assign((size_t)z.QuadPart, 0); BOOL ok = o.empty() || ReadFile(h, &o[0], (DWORD)o.size(), &got, 0); CloseHandle(h); return ok && got == o.size();
}
static bool writeBytes(const Str& f, const std::string& b) {
    Str t = f + L".new"; HANDLE h = CreateFile(t.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; DWORD n = 0; BOOL ok = WriteFile(h, b.data(), (DWORD)b.size(), &n, 0) && n == b.size() && FlushFileBuffers(h); CloseHandle(h);
    if (ok) ok = MoveFileEx(t.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); if (!ok) DeleteFile(t.c_str()); return ok != 0;
}
static std::string narrow(const Str& s) { std::string o(WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0, 0, 0), 0); if (!o.empty()) WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &o[0], (int)o.size(), 0, 0); return o; }
static Str hashOf(const char* p, size_t n) {
    BCRYPT_ALG_HANDLE a = 0; BYTE d[32]{}; Str o; if (BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, 0, 0)) return o; bool ok = !BCryptHash(a, 0, 0, (PUCHAR)p, (ULONG)n, d, 32); BCryptCloseAlgorithmProvider(a, 0); if (ok) for (BYTE b : d) { wchar_t h[3]; swprintf_s(h, L"%02x", b); o += h; } return o;
}

// ---- what is in a setup ----
int setupPartsNow() { return SP_ICONS | SP_LOOK | SP_DOCK | (cfg.fences || !cfg.fence.empty() ? SP_FENCES : 0); }

static int themeFor(Config& to, const OwnTheme& t) {       // the same one if it's there, else added, beside any other of that name
    int top = OWN_THEME - 1; for (auto& k : to.themes) { if (same(k.name, t.name) && sameGlass(k.g, t.g)) return k.id; top = std::max(top, k.id); } OwnTheme n = t; n.id = n.g.preset = top + 1;
    auto used = [&](const Str& s) { for (auto& k : to.themes) if (same(k.name, s)) return true; return false; }; for (int i = 2; used(n.name); i++) n.name = t.name + L" (" + num(i) + L")"; to.themes.push_back(n); return n.id;
}
static void dockTake(DockCfg& to, const DockCfg& d, int parts) {
    if (parts & SP_ICONS) { to.items = d.items; for (auto& i : to.items) { i.id = newId(); i.pic.reset(); i.checking = i.running = false; } }
    if (parts & SP_LOOK) { to.glass = d.glass; to.matchFence = parts & SP_FENCES ? d.matchFence : 0; to.labelFont = d.labelFont; to.labelSize = d.labelSize; to.labelWeight = d.labelWeight; to.labelStretch = d.labelStretch; to.labelItalic = d.labelItalic; to.labelBox = d.labelBox; to.labelText = d.labelText; to.labelBack = d.labelBack; }
    if (parts & SP_DOCK) { to.name = d.name; to.hidden = d.hidden; to.edge = d.edge; to.mode = d.mode; to.primary = d.primary; to.monitor = d.monitor; to.size = d.size; to.zoom = d.zoom; to.zoomPx = d.zoomPx; to.spread = d.spread; to.spacing = d.spacing; to.sepWidth = d.sepWidth; to.gap = d.gap; to.zoomOn = d.zoomOn; to.locked = d.locked; to.labels = d.labels; to.indicators = d.indicators; to.hideFull = d.hideFull; to.bounce = d.bounce; to.puff = d.puff; to.showDelay = d.showDelay; to.hideDelay = d.hideDelay; }
}
// Icons together with position bring the setup's docks and no others. Any less changes the docks there are: each goes with the one of its
// number, or else the next one that has none. Docks left over get a new one when there are icons to put on it.
static void take(Config& to, const Config& c, int parts, bool keep) {
    std::map<int, int> now; auto theme = [&](int& id) { if (id < OWN_THEME) return; auto k = now.find(id); if (k != now.end()) { id = k->second; return; } for (auto& t : c.themes) if (t.id == id) { int n = themeFor(to, t); now[id] = n; id = n; return; } id = 2; };
    if (parts & (SP_ICONS | SP_LOOK | SP_DOCK)) {
        std::vector<DockCfg> was = to.docks; std::vector<int> goes(c.docks.size(), -1); std::vector<bool> used(was.size()); for (size_t i = 0; i < c.docks.size(); i++) for (size_t j = 0; j < was.size(); j++) if (goes[i] < 0 && !used[j] && was[j].id == c.docks[i].id) { goes[i] = (int)j; used[j] = true; } for (size_t i = 0; i < c.docks.size(); i++) for (size_t j = 0; j < was.size(); j++) if (goes[i] < 0 && !used[j]) { goes[i] = (int)j; used[j] = true; }
        bool whole = keep || (parts & SP_ICONS && parts & SP_DOCK); if (whole) to.docks.clear();
        for (size_t i = 0; i < c.docks.size(); i++) {
            const DockCfg& d = c.docks[i]; if (!whole && goes[i] >= 0) { dockTake(to.docks[goes[i]], d, parts); if (parts & SP_LOOK) theme(to.docks[goes[i]].glass.preset); continue; } if (!whole && !(parts & SP_ICONS) || to.docks.size() >= DOCKS_MOST) continue;
            DockCfg n; if (keep) { n.id = d.id; n.name = d.name; } else if (goes[i] >= 0) n = was[goes[i]]; else { if (!was.empty()) n = was[0]; n.id = 0; n.name.clear(); n.hidden = false; n.items.clear(); for (auto& k : was) if (!_wcsicmp(k.name.c_str(), d.name.c_str())) n.id = -1; if (!n.id) n.name = d.name; n.id = 0; }
            dockTake(n, d, parts); if (parts & SP_LOOK) theme(n.glass.preset); if (!keep && !(parts & SP_DOCK)) { bool f; n.edge = dockFreeEdge(to, n, f); } to.docks.push_back(n);
        }
        if (!keep) dockFillIn(to);
    }
    if (parts & SP_LOOK) { to.accent = c.accent; to.iconStyle = c.iconStyle; to.winIcons = c.winIcons; if (c.skinSaid || c.skins || c.skin != Config().skin) { to.skin = c.skin; to.skinDark = c.skinDark; to.skins = c.skins; to.skinOthers = c.skinOthers; to.skinBar = c.skinBar; to.skinBarTall = c.skinBarTall; to.skinPins = c.skinPins; to.skinSpread = c.skinSpread; to.skinSelf = c.skinSelf; to.skinAccent = c.skinAccent; to.skinNoSpread = c.skinNoSpread; to.skinRows = c.skinRows; to.skinInside = c.skinInside; to.skinOld = c.skinOld; to.skinSteps = c.skinSteps; to.skinTint = c.skinTint; to.skinTintGrey = c.skinTintGrey; to.skinBtn = c.skinBtn; to.skinClose = c.skinClose; to.skinControls = c.skinControls; to.skinStart = c.skinStart; to.skinStartHigh = c.skinStartHigh; to.skinLogo = c.skinLogo; to.skinLogoSize = c.skinLogoSize; to.skinSaid = true; } }       // never which programs: that belongs to this PC, and the ones a skin crashed are in it
    if (parts & SP_LOOK && (c.startOn || c.startSeeded)) { to.startOn = c.startOn; to.startLook = c.startLook; to.startKey = c.startKey; to.startButton = c.startButton; to.startAtButton = c.startAtButton; } if (parts & SP_ICONS && c.startSeeded) { to.startPins = c.startPins; to.startHide = c.startHide; to.startSeeded = true; }
    if (parts & SP_FENCES) {
        to.fences = c.fences; to.fenceLock = c.fenceLock; to.fenceDouble = c.fenceDouble; to.fencePeek = c.fencePeek; to.fenceIcon = c.fenceIcon; to.fenceDrop = c.fenceDrop; to.fenceMatch = c.fenceMatch; to.fenceDock = c.fenceDock; to.fenceOutline = c.fenceOutline; to.fenceHead = c.fenceHead; to.fenceAlign = c.fenceAlign; to.fenceTitle = c.fenceTitle; to.fenceNames = c.fenceNames;
        to.fenceGlass = c.fenceGlass; theme(to.fenceGlass.preset); to.fence = c.fence; to.loose = c.loose; for (auto& f : to.fence) { theme(f.theme); if (f.theme == 2) f.theme = -1; }
    }
    if (parts & SP_THEMES) for (auto& t : c.themes) themeFor(to, t);
}
void setupTake(Config& to, const Config& c, int parts) { take(to, c, parts, false); }
Config setupKeep(const Config& c, int parts) { Config o; take(o, c, parts, true); return o; }

static Str setupText(const SavedSetup& s) {
    Config only = setupKeep(s.c, s.parts); Str o = L"\r\n[Setup]\r\nName=" + line(s.name, 80) + L"\r\nSaved=" + line(s.when, 40) + L"\r\nParts=" + num(s.parts) + (s.imported ? L"\r\nImported=1\r\n" : L"\r\n"), t = toText(only);
    for (size_t p = 0; p < t.size(); ) { size_t e = t.find(L'\n', p); e = e == Str::npos ? t.size() : e + 1; o += L"|"; o.append(t, p, e - p); p = e; } return o;
}
static Str finish(const Str& body, int setups) { Str o = body; std::string b = narrow(o); return o + L"\r\n[Check]\r\nSetups=" + num(setups) + L"\r\nSum=" + hashOf(b.data(), b.size()) + L"\r\n"; }
static Str heading(int format = 1) { return L"StormDock Setups\r\nFormat=" + num(format) + L"\r\nMade=" + stamp(false) + L"\r\nStormDock=" VERSION_TEXT L"\r\n"; }

static bool pictureOk(const std::string& b, const wchar_t*& ext) {        // really a picture, and of a size an icon might be; its kind comes from what is in it
    if (b.empty() || b.size() > PICMOST) return false; ComPtr<IStream> s; s.Attach(SHCreateMemStream((const BYTE*)b.data(), (UINT)b.size())); ComPtr<IWICBitmapDecoder> d; GUID g; UINT n = 0; if (!s || FAILED(wic->CreateDecoderFromStream(s.Get(), 0, WICDecodeMetadataCacheOnDemand, &d)) || FAILED(d->GetContainerFormat(&g)) || FAILED(d->GetFrameCount(&n)) || !n || n > 64) return false;
    ext = g == GUID_ContainerFormatIco ? L".ico" : g == GUID_ContainerFormatPng ? L".png" : g == GUID_ContainerFormatJpeg ? L".jpg" : g == GUID_ContainerFormatBmp ? L".bmp" : g == GUID_ContainerFormatGif ? L".gif" : L""; if (!*ext) return false;
    for (UINT i = 0; i < n; i++) { ComPtr<IWICBitmapFrameDecode> f; ComPtr<IWICFormatConverter> c; UINT w = 0, h = 0; if (FAILED(d->GetFrame(i, &f)) || FAILED(f->GetSize(&w, &h)) || !w || !h || w > 1024 || h > 1024) return false; std::vector<BYTE> px((size_t)w * h * 4); if (FAILED(wic->CreateFormatConverter(&c)) || FAILED(c->Initialize(f.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, 0, 0, WICBitmapPaletteTypeCustom)) || FAILED(c->CopyPixels(0, w * 4, (UINT)px.size(), px.data()))) return false; }
    return true;
}

static int parse(const std::string& b, SetupFile& out, Str& why) {        // 0 fine, 1 not one of ours, 2 damaged, 3 newer
    size_t fl = strlen(FIRST); if (b.compare(0, fl, FIRST)) { why = L"This isn't a StormDock setups file."; return 1; } int fm = 0; if (!b.compare(fl, 7, "Format=")) fm = atoi(b.c_str() + fl + 7);
    if (fm > FORMAT) { why = L"This file was made by a newer version of StormDock. Update StormDock on this PC, then try again."; return 3; } why = L"The file is damaged or incomplete, so nothing in it was used. Export it again, or try another copy."; if (fm < 1) return 2;
    size_t ck = b.rfind("\r\n[Check]\r\n"); if (ck == std::string::npos || b.size() - ck > 200) return 2; size_t sm = b.find("Sum=", ck), sn = b.find("Setups=", ck); if (sm == std::string::npos || sn == std::string::npos) return 2; Str sum = hashOf(b.data(), ck); if (sum.empty() || b.compare(sm + 4, 64, narrow(sum))) return 2;
    int wn = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, b.data(), (int)ck, 0, 0); if (!wn) return 2; Str t(wn, 0); MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, b.data(), (int)ck, &t[0], wn); if (t.find(L'\0') != Str::npos) return 2;
    SetupFile f; std::vector<Str> body; Str sec;
    for (size_t p = 0; p < t.size(); ) {
        size_t e = t.find(L'\n', p); if (e == Str::npos) e = t.size(); size_t z = e; while (z > p && t[z - 1] == L'\r') z--; size_t a = p; p = e + 1; if (z == a) continue;
        if (t[a] == L'|') { if (sec != L"[Setup]" || body.back().size() > (4u << 20)) return 2; body.back().append(t, a + 1, z - a - 1); body.back() += L"\r\n"; continue; }
        if (t[a] == L'[') { sec = t.substr(a, std::min<size_t>(z - a, 40)); if (sec == L"[Setup]") { f.v.emplace_back(); body.emplace_back(); } else if (sec == L"[Picture]") f.pics.emplace_back(); else if (sec == L"[IconSet]") f.sets.emplace_back(); else if (sec == L"[Screen]") f.screens.emplace_back(); if (f.v.size() > 200 || f.pics.size() > 2000 || f.sets.size() > 200 || f.screens.size() > 64) return 2; continue; }
        size_t q = t.find(L'=', a); if (q == Str::npos || q >= z) continue; Str k = t.substr(a, std::min<size_t>(q - a, 40));
        if (sec == L"[Picture]") { if (k != L"Data") continue; DWORD n = 0, len = (DWORD)(z - q - 1); auto& pic = f.pics.back(); if (!len || len > PICMOST * 4 / 3 + 8 || !CryptStringToBinary(t.c_str() + q + 1, len, CRYPT_STRING_BASE64 | CRYPT_STRING_STRICT, 0, &n, 0, 0) || n > PICMOST) return 2; pic.bytes.assign(n, 0); if (!CryptStringToBinary(t.c_str() + q + 1, len, CRYPT_STRING_BASE64 | CRYPT_STRING_STRICT, (BYTE*)&pic.bytes[0], &n, 0, 0)) return 2; continue; }
        Str v = t.substr(q + 1, std::min<size_t>(z - q - 1, 2000)); int n = _wtoi(v.c_str());
        if (sec.empty()) { if (k == L"Made") f.made = line(v, 40); else if (k == L"StormDock") f.version = line(v, 40); }
        else if (sec == L"[Setup]") { auto& s = f.v.back(); if (k == L"Name") s.name = line(v, 80); else if (k == L"Saved") s.when = line(v, 40); else if (k == L"Parts") s.parts = n & (SP_ALL | SP_THEMES); else if (k == L"Imported") s.imported = n != 0; }
        else if (sec == L"[Screen]") { auto& s = f.screens.back(); if (k == L"Id") s.id = v; else if (k == L"Width") s.w = n; else if (k == L"Height") s.h = n; else if (k == L"Primary") s.primary = n != 0; }
        else if (sec == L"[IconSet]") {       // only ever imageres_N.ico or shell32_N.ico, whatever the file says
            auto& s = f.sets.back(); if (k == L"Name") s.name = v; else if (k == L"File") { int im = 0, id = 0, pc = -1; if (swscanf_s(v.c_str(), L"%d,%d,%d", &im, &id, &pc) != 3 || id < 1 || id > 65535 || pc < 0 || s.files.size() > 500) return 2; s.files.push_back({ (im ? L"imageres_" : L"shell32_") + num(id) + L".ico", pc }); }
        }
    }
    if (f.v.empty() || atoi(b.c_str() + sn + 7) != (int)f.v.size()) return 2;
    for (size_t i = 0; i < f.v.size(); i++) {
        auto& s = f.v[i]; if (s.name.empty()) s.name = L"Unnamed Setup"; if (!s.parts) return 2; size_t heads = 0; for (size_t p = 0; (p = body[i].find(L"\n[", p)) != Str::npos; p++) heads++; if (heads > 5000 || !fromText(body[i], s.c)) return 2;
        size_t icons = 0; bool longer = false; auto len = [&](const Str& x, size_t m) { if (x.size() > m) longer = true; }; if (s.c.docks.size() > DOCKS_MOST) return 2; for (auto* k : allItems(s.c)) { len(k->title, 1000); len(k->target, 4000); len(k->args, 8000); len(k->dir, 4000); len(k->icon, 4000); len(k->iconFull, 4000); } for (auto& k : s.c.fence) { len(k.title, 1000); len(k.folder, 4000); len(k.match, 4000); len(k.screen, 1000); icons += k.items.size(); for (auto& x : k.items) len(x, 4000); } for (auto& d : s.c.docks) len(d.monitor, 1000); len(s.c.iconStyle, 1000); len(s.c.skinStart, 4000); len(s.c.skinLogo, 4000); for (auto& k : s.c.winIcons) len(k.second, 4000); if (longer || icons > 50000 || s.c.winIcons.size() > 1000) return 2;
        Config only = setupKeep(s.c, s.parts); s.c = only;       // nothing beyond what it says it holds, so no backup folder, update choice or saved layouts
        Str set = fileName(s.c.iconStyle, L""); if (set != s.c.iconStyle) s.c.iconStyle.clear(); for (auto& l : s.c.loose) { l.x = std::min(20000, std::max(-20000, l.x)); l.y = std::min(20000, std::max(-20000, l.y)); }
    }
    for (auto& p : f.pics) if (!pictureOk(p.bytes, p.ext)) return 2; for (auto& s : f.sets) for (auto& x : s.files) if (x.second >= (int)f.pics.size() || wcscmp(f.pics[x.second].ext, L".ico")) return 2;
    out = std::move(f); why.clear(); return 0;
}

// ---- the saved ones ----
static Str keptDir() { return backupFolder() + L"\\Saved Setups"; }
static bool readSetup(const Str& file, SavedSetup& s) { std::string b; SetupFile f; Str why; if (!readBytes(file, b, MOST) || parse(b, f, why) || f.v.size() != 1 || f.v[0].parts & SP_THEMES) return false; s = f.v[0]; s.file = file; return true; }
struct SetupKept { Str stem, when, path; bool gone; };
static std::vector<SetupKept> kept() {          // the copies in the backup folder, newest first
    std::vector<SetupKept> v; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((keptDir() + L"\\*" + EXT).c_str(), &f); if (h == INVALID_HANDLE_VALUE) return v; const Str G = L" (Deleted)";
    do { Str n = f.cFileName, p = keptDir() + L"\\" + n; n.resize(n.size() - wcslen(EXT)); bool g = n.size() > G.size() && !n.compare(n.size() - G.size(), G.size(), G); if (g) n.resize(n.size() - G.size()); if (n.size() < 25) continue; v.push_back({ n.substr(0, n.size() - 24), n.substr(n.size() - 23), p, g }); } while (FindNextFile(h, &f)); FindClose(h);
    std::sort(v.begin(), v.end(), [](const SetupKept& a, const SetupKept& b) { return a.when > b.when; }); return v;
}
static bool bringBack(const Str& stem, SavedSetup& s) { for (auto& k : kept()) if (same(k.stem, stem) && !k.gone && readSetup(k.path, s)) { s.file = dir() + L"\\" + stem + EXT; return CopyFile(k.path.c_str(), s.file.c_str(), FALSE) != 0; } return false; }

std::vector<SavedSetup> setupList(Str& note) {
    std::vector<SavedSetup> v; int back = 0; DWORD at = GetFileAttributes(dir().c_str());
    if (at == INVALID_FILE_ATTRIBUTES) { auto k = kept(); if (!k.empty()) { SHCreateDirectoryEx(0, dir().c_str(), 0); std::set<Str> seen; for (auto& i : k) if (seen.insert(lower(i.stem)).second && !i.gone) { SavedSetup s; if (bringBack(i.stem, s)) back++; } if (back) note = L"The saved setups were missing, so " + num(back) + (back == 1 ? L" was" : L" were") + L" put back from the backup folder."; } }
    WIN32_FIND_DATA f; HANDLE h = FindFirstFile((dir() + L"\\*" + EXT).c_str(), &f); if (h != INVALID_HANDLE_VALUE) {
        do {
            Str p = dir() + L"\\" + f.cFileName, stem = f.cFileName; stem.resize(stem.size() - wcslen(EXT)); SavedSetup s; if (readSetup(p, s)) { v.push_back(s); continue; }
            CopyFile(p.c_str(), (p + L".damaged").c_str(), FALSE); if (bringBack(stem, s)) { v.push_back(s); note = L"\u201C" + s.name + L"\u201D was damaged, so its last good copy was put back from the backup folder."; } else { s = {}; s.name = stem; s.file = p; s.damaged = true; v.push_back(s); }
        } while (FindNextFile(h, &f)); FindClose(h);
    }
    std::sort(v.begin(), v.end(), [](const SavedSetup& a, const SavedSetup& b) { return StrCmpLogicalW(a.name.c_str(), b.name.c_str()) < 0; }); have = v; return v;
}
Str setupNameWrong(const Str& s) { Str n = line(s); return n.empty() ? L"Enter a name first." : n.size() > 80 ? L"That name is too long. Use up to 80 characters." : L""; }
Str setupFreeName(const Str& s) { Str b = line(s, 74), n = line(s, 80); for (int i = 2; ; i++) { bool used = false; for (auto& k : have) if (same(k.name, n)) used = true; if (!used) return n; n = b + L" (" + num(i) + L")"; } }

static void noteFor(const Str& file) { SetupUndo u{ file, L"", false }; u.was = readTextFile(file, u.text, MOST); undone.push_back(u); if (undone.size() > 30) undone.erase(undone.begin()); }
static Str stemOf(const Str& file) { Str n = PathFindFileName(file.c_str()); size_t e = wcslen(EXT); if (n.size() > e) n.resize(n.size() - e); return n; }
static bool put(const Str& file, const Str& text, Str& err) {
    SHCreateDirectoryEx(0, dir().c_str(), 0); if (!writeSafe(file, text)) { err = L"It couldn't be saved to " + dir() + L". Nothing was changed."; return false; }
    if (!backupBeside(L"Saved Setups\\" + stemOf(file) + L" " + stamp(true) + EXT, text)) err = L"It was saved, but the backup couldn't be written to " + keptDir() + L"."; return true;
}
bool setupWrite(SavedSetup& s, Str& err) {
    s.name = line(s.name, 80); bool fresh = s.file.empty(); if (fresh) { Str b = dir() + L"\\" + fileName(s.name, L"Setup"); s.file = b + EXT; for (int i = 2; PathFileExists(s.file.c_str()); i++) s.file = b + L" (" + num(i) + L")" + EXT; }
    SetupUndo u{ s.file, L"", false }; u.was = !fresh && readTextFile(s.file, u.text, MOST); if (!put(s.file, finish(heading() + setupText(s), 1), err)) { if (fresh) s.file.clear(); return false; } if (!fresh) undone.push_back(u); Str n; setupList(n); return true;
}
bool setupDelete(const SavedSetup& s, Str& err) {
    Str t; bool read = readTextFile(s.file, t, MOST); if (!s.damaged && (!read || !backupBeside(L"Saved Setups\\" + stemOf(s.file) + L" " + stamp(true) + L" (Deleted)" + EXT, t))) { err = L"A copy couldn't be kept in " + keptDir() + L" first, so it wasn't deleted."; return false; }
    noteFor(s.file); if (!DeleteFile(s.file.c_str())) { undone.pop_back(); err = L"Windows wouldn't delete " + s.file + L"."; return false; } Str n; setupList(n); return true;
}
bool setupUndoAvailable() { return !undone.empty(); }
bool setupUndo(Str& err) { if (undone.empty()) return false; auto u = undone.back(); if (u.was && !put(u.file, u.text, err)) return false; undone.pop_back(); Str n; setupList(n); return true; }

void setupUse(HWND o, const SavedSetup& s, int parts) {
    if (!backupCurrent() && ask(o, L"Your Settings Couldn't Be Backed Up First", L"The backup folder can't be written to:\n" + backupFolder() + L"\n\nUndo Last Change will still work until StormDock closes.", { L"Use It Anyway", L"Cancel" }, true) != 0) return;
    Config n = cfg; setupTake(n, s.c, parts & s.parts); if (s.imported) n.skins = cfg.skins, n.startOn = cfg.startOn;       // a file from elsewhere never turns window skins or the Start menu on
    bool turn = n.fences && !cfg.fences; if (turn) n.fences = false; rememberForUndo(); cfg = n; changed(); dockReloadIcons(); binChanged(); if (turn) fencesTurn(o, true, true);        // turning fences on notes where Explorer's icons are first
}

// ---- what a setup points to, and whether it's here ----
static bool fromWindows(const Str& spec) { Str s = expand(spec); if (s.find_first_of(L"\\/") == Str::npos) return true; wchar_t w[MAX_PATH]; UINT n = GetWindowsDirectory(w, MAX_PATH); return n && !_wcsnicmp(s.c_str(), w, n) && s[n] == L'\\'; }
static Str iconPath(const Str& spec, int& idx) { Str s = expand(spec); idx = 0; if (isPicture(s)) return s; size_t c = s.rfind(L','), b = s.find_last_of(L"\\/"); if (c == Str::npos || b != Str::npos && c < b) return s; idx = _wtoi(s.c_str() + c + 1); return s.substr(0, c); }
static Str winIconName(int im) { for (int i = 0; i < windowsIconCount; i++) if (windowsIcons[i].im == im) return windowsIcons[i].name; return L"Windows Icon " + num(im); }
std::vector<SetupThing> setupThings(const SavedSetup& s) {
    std::vector<SetupThing> v; for (auto* at : allItems(s.c)) { const Item& i = *at; Str n = i.type == IT_BIN ? L"Recycle Bin" : i.title.empty() ? i.target : i.title; if (i.type == IT_SHORTCUT) v.push_back({ n, i.target + (i.args.empty() ? L"" : L"  " + i.args) + (i.admin ? L"  (Runs As Administrator)" : L""), 0, 0, i.target }); for (auto* k : { &i.icon, &i.iconFull }) if (!k->empty() && k->find(L"<Picture ") != 0 && !fromWindows(*k)) { int x; v.push_back({ n, iconPath(*k, x), 1 }); } }
    if (!s.c.skinStart.empty() && s.c.skinStart.compare(0, 4, L"orb:") && s.c.skinStart.find(L"<Picture ") != 0) v.push_back({ L"Start Button", s.c.skinStart, 1 });
    if (!s.c.skinLogo.empty() && !logoBuiltIn(s.c.skinLogo) && s.c.skinLogo.find(L"<Picture ") != 0) v.push_back({ L"Start Button's Logo", s.c.skinLogo, 1 });
    for (auto& w : s.c.winIcons) if (w.second.find(L"<Picture ") != 0 && !fromWindows(w.second)) { int x; v.push_back({ winIconName(w.first), iconPath(w.second, x), 1 }); }
    if (!s.c.iconStyle.empty()) v.push_back({ s.c.iconStyle, iconSetDir(s.c.iconStyle), 2 }); for (auto& f : s.c.fence) { if (!f.folder.empty()) v.push_back({ f.title, f.folder, 3 }); for (auto& p : f.items) if (p.find(L"::") != 0) v.push_back({ PathFindFileName(p.c_str()), p, 4 }); } return v;
}
static Str plain(const Str& path) { Str p = expand(path); if (!p.empty() && p[0] == L'"') { p.erase(0, 1); p = p.substr(0, p.find(L'"')); } for (auto& c : p) if (c == L'/' && p.find(L"://") == Str::npos) c = L'\\'; if (starts(p, L"\\\\?\\UNC\\")) p = L"\\\\" + p.substr(8); return p; }
static Str hostOf(const Str& p) { Str h = netHost(p); if (h.empty() && p.size() > 2 && p[0] == L'\\' && p[1] == L'\\') { h = p.substr(2, p.find(L'\\', 2) - 2); CharUpperBuff(&h[0], (DWORD)h.size()); if (h.empty()) h = L"?"; } return h; }
static bool notFile(const Str& p) { return starts(p, L"shell:") || p.find(L"::") == 0 || p.find(L"://") != Str::npos || starts(p, L"mailto:") || starts(p, L"ms-settings:"); }
void setupLook(std::vector<SetupThing>& v, bool reach) {
    for (auto& t : v) { const Str& at = t.look.empty() ? t.path : t.look;
        if (t.kind == 5 || t.kind == 0 && notFile(at)) { t.state = 1; continue; } Str p = plain(at), h = hostOf(p); bool far_ = !h.empty(), drive = p.size() > 2 && p[1] == L':' && p[2] == L'\\';
        if (far_ && !reach) { t.state = 4; continue; } if (far_ && !netUp(netHost(p), 10000, 6000)) { t.state = 3; continue; } if (far_ && p.find(L'\\', 2) == Str::npos) { t.state = 1; continue; }
        if (!far_ && !drive) { wchar_t b[MAX_PATH]; t.state = t.kind == 0 && p.find(L'\\') == Str::npos && !p.empty() && SearchPath(0, p.c_str(), L".exe", MAX_PATH, b, 0) ? 1 : 2; continue; } t.state = GetFileAttributes(p.c_str()) != INVALID_FILE_ATTRIBUTES ? 1 : 2;
    }
}
std::vector<Str> setupHosts(const std::vector<SetupThing>& v) { std::set<Str> s; for (auto& t : v) { const Str& at = t.look.empty() ? t.path : t.look; if (t.kind == 5 || t.kind == 0 && notFile(at)) continue; Str h = hostOf(plain(at)); if (!h.empty()) s.insert(h); } return std::vector<Str>(s.begin(), s.end()); }

// ---- places that are somewhere else on another PC ----
// Written as <Desktop>, <Documents> and so on, which no real path can hold, and turned into this PC's own folders when they come in.
struct SetupRoot { const wchar_t* name; Str path; };
static const std::vector<SetupRoot>& roots() {
    static const std::vector<SetupRoot> r = [] {
        std::vector<SetupRoot> v{ { L"<IconSets>", dataDir + L"\\Icon Sets" } }; const struct { const wchar_t* n; const KNOWNFOLDERID* id; } k[] = { { L"<Desktop>", &FOLDERID_Desktop },{ L"<PublicDesktop>", &FOLDERID_PublicDesktop },{ L"<Documents>", &FOLDERID_Documents },{ L"<Downloads>", &FOLDERID_Downloads },{ L"<Pictures>", &FOLDERID_Pictures },{ L"<Music>", &FOLDERID_Music },{ L"<Videos>", &FOLDERID_Videos },{ L"<StartMenu>", &FOLDERID_Programs },{ L"<CommonStartMenu>", &FOLDERID_CommonPrograms },{ L"<LocalAppData>", &FOLDERID_LocalAppData },{ L"<AppData>", &FOLDERID_RoamingAppData },{ L"<Profile>", &FOLDERID_Profile },{ L"<Public>", &FOLDERID_Public },{ L"<ProgramFilesX86>", &FOLDERID_ProgramFilesX86 },{ L"<ProgramFiles>", &FOLDERID_ProgramFiles },{ L"<ProgramData>", &FOLDERID_ProgramData },{ L"<Windows>", &FOLDERID_Windows } };
        for (auto& i : k) { PWSTR p = 0; if (SUCCEEDED(SHGetKnownFolderPath(*i.id, KF_FLAG_DONT_VERIFY, 0, &p)) && wcslen(p) > 3) v.push_back({ i.n, p }); CoTaskMemFree(p); } std::stable_sort(v.begin(), v.end(), [](const SetupRoot& a, const SetupRoot& b) { return a.path.size() > b.path.size(); }); return v;
    }(); return r;
}
static bool edgeEnd(const Str& s, size_t i) { return i >= s.size() || wcschr(L"\\\"/;,", s[i]); }
static void pack(Str& s) { for (size_t i = 0; i < s.size(); i++) { if (i && (iswalnum(s[i - 1]) || s[i - 1] == L'\\')) continue; for (auto& r : roots()) if (!_wcsnicmp(s.c_str() + i, r.path.c_str(), r.path.size()) && edgeEnd(s, i + r.path.size())) { s.replace(i, r.path.size(), r.name); i += wcslen(r.name) - 1; break; } } }
static void unpack(Str& s) { for (size_t i = 0; (i = s.find(L'<', i)) != Str::npos; i++) for (auto& r : roots()) { size_t n = wcslen(r.name); if (!s.compare(i, n, r.name) && edgeEnd(s, i + n)) { s.replace(i, n, r.path); i += r.path.size() - 1; break; } } }
static void everyPath(Config& c, void (*f)(Str&)) { for (auto* i : allItems(c)) for (auto* s : { &i->target, &i->args, &i->dir, &i->icon, &i->iconFull }) f(*s); for (auto& k : c.fence) { f(k.folder); for (auto& p : k.items) f(p); } for (auto& l : c.loose) f(l.path); for (auto& w : c.winIcons) f(w.second); f(c.skinStart); f(c.skinLogo); for (auto& k : c.startPins) f(k.first); }

// ---- pictures for the journey ----
bool encodePng(const Pix& p, std::string& o, size_t most) {
    ComPtr<IStream> s; s.Attach(SHCreateMemStream(0, 0)); ComPtr<IWICBitmap> b; ComPtr<IWICBitmapEncoder> e; ComPtr<IWICBitmapFrameEncode> f; ComPtr<IWICFormatConverter> c; WICPixelFormatGUID g = GUID_WICPixelFormat32bppBGRA; if (!s || !p.w || FAILED(wic->CreateBitmapFromMemory(p.w, p.h, GUID_WICPixelFormat32bppPBGRA, p.w * 4, (UINT)p.px.size() * 4, (BYTE*)p.px.data(), &b)) || FAILED(wic->CreateFormatConverter(&c)) || FAILED(c->Initialize(b.Get(), g, WICBitmapDitherTypeNone, 0, 0, WICBitmapPaletteTypeCustom))) return false;
    if (FAILED(wic->CreateEncoder(GUID_ContainerFormatPng, 0, &e)) || FAILED(e->Initialize(s.Get(), WICBitmapEncoderNoCache)) || FAILED(e->CreateNewFrame(&f, 0)) || FAILED(f->Initialize(0)) || FAILED(f->SetSize(p.w, p.h)) || FAILED(f->SetPixelFormat(&g)) || FAILED(f->WriteSource(c.Get(), 0)) || FAILED(f->Commit()) || FAILED(e->Commit())) return false;
    STATSTG st; ULONG n = 0; LARGE_INTEGER z{}; if (FAILED(s->Stat(&st, STATFLAG_NONAME)) || st.cbSize.QuadPart > most || FAILED(s->Seek(z, STREAM_SEEK_SET, 0))) return false; o.assign((size_t)st.cbSize.QuadPart, 0); return SUCCEEDED(s->Read(&o[0], (ULONG)o.size(), &n)) && n == o.size();
}
bool icoFrom(const Str& file, int idx, std::string& o) {         // one icon out of a .dll or .exe, with every size it has
    HMODULE m = LoadLibraryEx(file.c_str(), 0, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE); if (!m) return false; auto res = [&](LPCWSTR n, LPCWSTR t) { std::string s; HRSRC r = FindResource(m, n, t); HGLOBAL g = r ? LoadResource(m, r) : 0; if (void* p = g ? LockResource(g) : 0) s.assign((char*)p, SizeofResource(m, r)); return s; };
    std::string g; if (idx < 0) g = res(MAKEINTRESOURCE(-idx), RT_GROUP_ICON); else { struct S { int left; std::vector<wchar_t> name; WORD id; } s{ idx }; EnumResourceNames(m, RT_GROUP_ICON, [](HMODULE, LPCWSTR, LPWSTR n, LONG_PTR p) -> BOOL { auto* s = (S*)p; if (s->left--) return TRUE; if (IS_INTRESOURCE(n)) s->id = (WORD)(ULONG_PTR)n; else s->name.assign(n, n + wcslen(n) + 1); return FALSE; }, (LONG_PTR)&s); if (s.id || !s.name.empty()) g = res(s.id ? MAKEINTRESOURCE(s.id) : s.name.data(), RT_GROUP_ICON); }
    size_t n = g.size() >= 6 ? *(WORD*)&g[4] : 0; bool ok = n && n <= 64 && g.size() >= 6 + n * 14; std::string head, body; if (ok) { head = g.substr(0, 6); for (size_t i = 0; i < n && ok; i++) { const char* e = &g[6 + i * 14]; std::string b = res(MAKEINTRESOURCE(*(WORD*)(e + 12)), RT_ICON); if (b.empty()) ok = false; DWORD z = (DWORD)b.size(), at = (DWORD)(6 + n * 16 + body.size()); head.append(e, 8); head.append((char*)&z, 4); head.append((char*)&at, 4); body += b; } } FreeLibrary(m); if (ok) o = head + body; return ok;
}
static bool pictureOf(const Str& spec, std::string& o) {
    int idx; Str f = iconPath(spec, idx); Str h = netHost(f); if (!h.empty() && !netUp(h, 60000, 6000)) return false; const wchar_t* e; bool pic = isPicture(f); if ((pic ? readBytes(f, o, (DWORD)PICMOST) : icoFrom(f, idx, o)) && pictureOk(o, e)) return true; Pix p; return loadIconFile(spec, 256, p) && encodePng(p, o) && pictureOk(o, e);          // too big or an unusual kind: one good size of it
}

static float scaleHere(HMONITOR m) { UINT x = 96, y; typedef HRESULT(WINAPI* D)(HMONITOR, int, UINT*, UINT*); static auto d = (D)GetProcAddress(LoadLibraryEx(L"shcore.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), "GetDpiForMonitor"); if (d) d(m, 0, &x, &y); return x / 96.f; }

bool setupExport(const Str& to, std::vector<SavedSetup> v, bool icons, Str& report) {
    std::map<Str, int> had; std::vector<std::string> pics; int lost = 0; std::map<Str, std::vector<std::pair<Str, int>>> sets; auto add = [&](const std::string& b) { pics.push_back(b); return (int)pics.size() - 1; };
    auto take = [&](Str& s) { if (s.empty() || fromWindows(s) || s.compare(0, 4, L"orb:") == 0 || s.compare(0, 5, L"logo:") == 0) return; Str k = lower(expand(s)); auto i = had.find(k); if (i == had.end()) { std::string b; int n = pictureOf(s, b) ? add(b) : -1; if (n < 0) lost++; i = had.emplace(k, n).first; } if (i->second >= 0) s = L"<Picture " + num(i->second) + L">"; };
    static const int IM[] = { 2, 3, 25, 30, 32, 33, 35, 36, 54, 55, 108, 109, 112, 113, 123, 143, 152, 183, 184, 189 }, SH[] = { 1, 4, 8, 9, 10, 12, 14, 16, 18, 32, 33, 35, 86, 235, 236, 237, 238 };         // the ones icons.cpp asks a set for
    for (auto& s : v) {
        s.imported = false; if (icons) {
            for (auto* i : allItems(s.c)) { take(i->icon); take(i->iconFull); } for (auto& w : s.c.winIcons) take(w.second); take(s.c.skinStart); take(s.c.skinLogo); const Str& st = s.c.iconStyle; if (!st.empty() && !sets.count(st) && PathIsDirectory(iconSetDir(st).c_str())) { auto& o = sets[st]; for (int im = 1; im >= 0; im--) for (int id : im ? std::vector<int>(IM, IM + _countof(IM)) : std::vector<int>(SH, SH + _countof(SH))) { Str b = iconSetDir(st) + (im ? L"\\imageres" : L"\\shell32"); std::string x; const wchar_t* e = L""; if ((readBytes(b + L"_" + num(id) + L".ico", x, (DWORD)PICMOST) || icoFrom(iconLibOf(iconSetDir(st), im != 0), -id, x)) && pictureOk(x, e) && !wcscmp(e, L".ico")) o.push_back({ num(im) + L"," + num(id), add(x) }); } if (o.empty()) sets.erase(st); }
        } everyPath(s.c, pack);
    }
    int format = 1; for (auto& s : v) if (s.parts & SP_ALL && s.c.docks.size() != 1) format = FORMAT; Str t = heading(format); for (auto& k : screens()) { float z = scaleHere(k.h); t += L"\r\n[Screen]\r\nId=" + line(k.id) + L"\r\nWidth=" + num((int)((k.rc.right - k.rc.left) / z)) + L"\r\nHeight=" + num((int)((k.rc.bottom - k.rc.top) / z)) + L"\r\nPrimary=" + num(k.primary) + L"\r\n"; } for (auto& s : v) t += setupText(s);
    for (auto& s : sets) { t += L"\r\n[IconSet]\r\nName=" + line(s.first) + L"\r\n"; for (auto& f : s.second) t += L"File=" + f.first + L"," + num(f.second) + L"\r\n"; } size_t all = t.size(); for (auto& p : pics) all += p.size() * 4 / 3 + 40; if (all > MOST - (1u << 20)) { report = L"With its icons the file would be over 64 MB. Export fewer setups at once, or leave the icons out."; return false; }
    for (auto& p : pics) { DWORD n = 0; CryptBinaryToString((const BYTE*)p.data(), (DWORD)p.size(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, 0, &n); Str b(n, 0); CryptBinaryToString((const BYTE*)p.data(), (DWORD)p.size(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, &b[0], &n); b.resize(n); t += L"\r\n[Picture]\r\nData=" + b + L"\r\n"; }
    t = finish(t, (int)v.size()); std::string b = narrow(t); SetupFile chk; Str why; if (parse(b, chk, why)) { report = L"StormDock couldn't read back what it was about to write, so no file was made. One of these setups holds something unusual, such as a very long path."; return false; }       // never hand over a file the other PC would refuse
    if (!writeBytes(to, b)) { report = L"The file couldn't be written to:\n" + to + L"\n\nCheck that the folder can be written to and has room."; return false; }
    report = to; if (lost) report += L"\n\n" + num(lost) + (lost == 1 ? L" icon picture" : L" icon pictures") + L" couldn't be read, so " + (lost == 1 ? L"it isn't" : L"they aren't") + L" in the file. Those shortcuts use their usual icon if the picture isn't on the other PC."; return true;
}

bool setupOpen(const Str& from, SetupFile& f, Str& why) {
    std::string b; bool big = false; if (!readBytes(from, b, MOST, &big)) { why = big ? L"This file is too big to be a StormDock setups file." : L"The file couldn't be opened."; return false; } if (parse(b, f, why)) return false;
    auto pic = [&](const Str& s) { if (s.find(L"<Picture") != 0) return true; int n = -1; wchar_t z = 0; return swscanf_s(s.c_str(), L"<Picture %d%c", &n, &z, 1) == 2 && z == L'>' && n >= 0 && n < (int)f.pics.size() && s == L"<Picture " + num(n) + L">"; };
    for (auto& s : f.v) { for (auto* i : allItems(s.c)) if (!pic(i->icon) || !pic(i->iconFull)) { why = L"The file is damaged or incomplete, so nothing in it was used. Export it again, or try another copy."; return false; } if (!pic(s.c.skinStart) || !pic(s.c.skinLogo)) { why = L"The file is damaged or incomplete, so nothing in it was used. Export it again, or try another copy."; return false; } for (auto& w : s.c.winIcons) if (!pic(w.second)) { why = L"The file is damaged or incomplete, so nothing in it was used. Export it again, or try another copy."; return false; } everyPath(s.c, unpack); int id = 0; for (auto& k : s.c.fence) k.id = ++id; s.imported = true; s.file.clear(); } return true;
}

// A picture into the person's own icon folder. The same picture isn't kept twice.
static bool keepPicture(const SetupPicture& p, const Str& folder, const Str& name, Str& path) {
    SHCreateDirectoryEx(0, folder.c_str(), 0); Str b = folder + L"\\" + name + L" " + hashOf(p.bytes.data(), p.bytes.size()).substr(0, 8); for (int i = 1; i < 100; i++) { path = b + (i > 1 ? L" (" + num(i) + L")" : L"") + p.ext; std::string old; if (!PathFileExists(path.c_str())) return writeBytes(path, p.bytes); if (readBytes(path, old, (DWORD)PICMOST) && old == p.bytes) return true; } return false;
}
bool setupImport(const SetupFile& f, const std::vector<bool>& take, std::vector<SavedSetup>& made, std::vector<OwnTheme>& themes, Str& err) {
    auto here = screens(); std::map<Str, std::pair<int, SetupScreen>> to; int first = -1; std::set<int> used; for (int i = 0; i < (int)here.size(); i++) if (here[i].primary) first = i; if (first < 0 && !here.empty()) first = 0;
    for (auto& s : f.screens) for (int i = 0; i < (int)here.size(); i++) if (here[i].id == s.id) { to[s.id] = { i, s }; used.insert(i); }        // the same screen, on this PC
    for (auto& s : f.screens) if (!to.count(s.id)) { int at = first; if (!s.primary) for (int i = 0; i < (int)here.size(); i++) if (i != first && !used.count(i)) { at = i; break; } used.insert(at); to[s.id] = { at, s }; }
    auto screen = [&](Str& id, int* x, int* y) { if (id.empty() || first < 0) return first; for (int i = 0; i < (int)here.size(); i++) if (here[i].id == id) return i; auto k = to.find(id); int at = k == to.end() ? first : k->second.first; if (k != to.end() && x) { auto& s = k->second.second; float z = scaleHere(here[at].h); if (s.w > 100 && s.h > 100 && s.w < 50000 && s.h < 50000) { *x = (int)((double)*x * ((here[at].rc.right - here[at].rc.left) / z) / s.w); *y = (int)((double)*y * ((here[at].rc.bottom - here[at].rc.top) / z) / s.h); } } id = here[at].id; return at; };
    std::map<Str, Str> set; std::map<int, Str> pics; const Str folder = iconSetDir(L"Imported Icons");
    auto setFor = [&](const Str& name) -> Str {        // a set of the same name with other pictures in it is left alone
        auto k = set.find(name); if (k != set.end()) return k->second; for (auto& s : f.sets) if (s.name == name && fileName(name, L"") == name && !name.empty()) for (int n = 1; n < 100; n++) {
            Str own = name + (n == 1 ? L"" : n == 2 ? L" (Imported)" : L" (Imported " + num(n - 1) + L")"), d = iconSetDir(own); bool there = PathIsDirectory(d.c_str()) != 0, all = true; if (there) { for (auto& x : s.files) { std::string old; if (!readBytes(d + L"\\" + x.first, old, (DWORD)PICMOST) || old != f.pics[x.second].bytes) { all = false; break; } } if (all) return set[name] = own; continue; }
            SHCreateDirectoryEx(0, d.c_str(), 0); for (auto& x : s.files) if (!writeBytes(d + L"\\" + x.first, f.pics[x.second].bytes)) all = false; if (!all) err = L"Some icons couldn't be written to " + d + L"."; return set[name] = own;
        } return set[name] = name;
    };
    for (size_t n = 0; n < f.v.size(); n++) if (n < take.size() && take[n]) {
        SavedSetup s = f.v[n]; if (s.parts & SP_THEMES) { themes.insert(themes.end(), s.c.themes.begin(), s.c.themes.end()); if (!(s.parts & SP_ALL)) continue; }
        auto keepPic = [&](Str& k, const Str& name) { if (k.find(L"<Picture ") != 0) return; int p = _wtoi(k.c_str() + 9); auto h = pics.find(p); if (h == pics.end()) { Str path; if (!keepPicture(f.pics[p], folder, fileName(name, L"Icon"), path)) { err = L"Some icons couldn't be written to " + folder + L"."; path.clear(); } h = pics.emplace(p, path).first; } k = h->second; };
        for (auto* i : allItems(s.c)) for (auto* k : { &i->icon, &i->iconFull }) keepPic(*k, i->type == IT_BIN ? Str(L"Recycle Bin") : i->title); keepPic(s.c.skinStart, L"Start Button"); keepPic(s.c.skinLogo, L"Start Logo"); for (auto w = s.c.winIcons.begin(); w != s.c.winIcons.end();) { keepPic(w->second, winIconName(w->first)); w = w->second.empty() ? s.c.winIcons.erase(w) : std::next(w); }
        if (!s.c.iconStyle.empty()) s.c.iconStyle = setFor(s.c.iconStyle); if (s.parts & SP_DOCK) for (auto& d : s.c.docks) if (!d.primary && screen(d.monitor, 0, 0) == first) { d.primary = true; d.monitor.clear(); }
        Str a, b; for (auto& r : roots()) if (!wcscmp(r.name, L"<Desktop>")) a = r.path; else if (!wcscmp(r.name, L"<PublicDesktop>")) b = r.path;
        if (!netHost(a).empty() || !netHost(b).empty()) a.clear(); auto desk = [&](Str& p) { for (int i = 0; i < 2; i++) { const Str& x = i ? b : a, & y = i ? a : b; if (x.empty() || y.empty() || p.size() <= x.size() || _wcsnicmp(p.c_str(), x.c_str(), x.size()) || p[x.size()] != L'\\' || PathFileExists(p.c_str())) continue; Str q = y + p.substr(x.size()); if (PathFileExists(q.c_str())) p = q; return; } };         // the same shortcut may be on everyone's desktop here, or only on this person's
        for (auto& k : s.c.fence) { screen(k.screen, &k.x, &k.y); for (auto& p : k.items) desk(p); } for (auto& l : s.c.loose) { screen(l.screen, &l.x, &l.y); desk(l.path); }
        s.name = setupFreeName(s.name); s.imported = true; s.file.clear(); Str e; if (!setupWrite(s, e)) { err = e; return false; } if (!e.empty()) err = e; made.push_back(s);
    }
    return true;
}
