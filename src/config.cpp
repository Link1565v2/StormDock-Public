// Settings: one readable text file, written safely, with a dated copy kept after every change.
#include "iconsets.h"
#include "common.h"
#include <mutex>

Config cfg;
Str dataDir;
static std::vector<Str> undo;
static Str lastText;

UINT newId() { static UINT n = 0; return ++n; }

static Str num(int v) { return std::to_wstring(v); }
static Str clean(Str s) { for (auto& c : s) if (c == L'\r' || c == L'\n') c = L' '; return s; }

static void fenceText(Str& o, const std::vector<Fence>& fences, const std::vector<LooseIcon>& loose) {
    auto n = [&](const wchar_t* k, int v) { o += Str(k) + L"=" + num(v) + L"\r\n"; }; auto s = [&](const wchar_t* k, const Str& v) { if (!v.empty()) o += Str(k) + L"=" + clean(v) + L"\r\n"; };
    for (auto& f : fences) {
        o += L"\r\n[Fence]\r\n"; n(L"Id", f.id); s(L"Title", f.title); s(L"Folder", f.folder); s(L"Screen", f.screen); n(L"X", f.x); n(L"Y", f.y); n(L"Width", f.w); n(L"Height", f.h);
        n(L"RolledUp", f.rolled); if (f.theme >= 0) n(L"Theme", f.theme); n(L"Colour", f.colour); n(L"Opacity", f.opacity); n(L"Sort", f.sort); n(L"Rules", f.rules); s(L"Match", f.match); for (auto& i : f.items) s(L"Icon", i);
    }
    for (auto& l : loose) { o += L"\r\n[LooseIcon]\r\n"; s(L"Path", l.path); s(L"Screen", l.screen); n(L"X", l.x); n(L"Y", l.y); }
}

static void glassText(Str& o, const Glass& g) {
    auto n = [&](const wchar_t* k, int v) { o += Str(k) + L"=" + num(v) + L"\r\n"; };
    n(L"Preset", g.preset); n(L"Tint", (int)g.tint); n(L"MatchWindows", g.matchWindows); n(L"Intensity", g.intensity); n(L"Blur", g.blur); n(L"Shine", g.shine); n(L"Border", g.border); n(L"Shadow", g.shadow); n(L"Radius", g.radius); n(L"Classic", g.classic); n(L"Surface", g.surface); n(L"Outline", g.rim); n(L"Tray", g.tray); if (g.dark) n(L"Dark", 1);
}
bool sameGlass(const Glass& a, const Glass& b) { Glass x = a, y = b; x.preset = y.preset = 0; Str s, t; glassText(s, x); glassText(t, y); return s == t; }
static Str fenceLook(const Config& c) {
    Str o; auto n = [&](const wchar_t* k, int v) { o += Str(k) + L"=" + num(v) + L"\r\n"; }; n(L"On", c.fences); n(L"Locked", c.fenceLock); n(L"DoubleClickHides", c.fenceDouble); n(L"OpenWhenPointedAt", c.fencePeek); n(L"IconSize", c.fenceIcon); n(L"DroppedFiles", c.fenceDrop);
    n(L"MatchDock", c.fenceMatch); if (c.fenceDock) n(L"WhichDock", c.fenceDock); n(L"Heading", c.fenceHead); n(L"HeadingAlign", c.fenceAlign); n(L"TextOutline", c.fenceOutline);
    auto t = [&](const Str& p, const TextLook& l) { if (!l.font.empty()) o += p + L"Font=" + clean(l.font) + L"\r\n"; n((p + L"Size").c_str(), l.size); n((p + L"Weight").c_str(), l.weight); n((p + L"Stretch").c_str(), l.stretch); n((p + L"Italic").c_str(), l.italic); n((p + L"Colour").c_str(), l.colour); }; t(L"Title", c.fenceTitle); t(L"Name", c.fenceNames);
    o += L"\r\n[FenceGlass]\r\n"; glassText(o, c.fenceGlass); return o;
}

// One dock. The first is written as versions with a single dock wrote theirs, so an older StormDock still opens the file and shows it; the
// others are in sections of their own, which those versions pass over.
static void dockText(Str& o, const DockCfg& d) {
    auto n = [&](const wchar_t* k, int v) { o += Str(k) + L"=" + num(v) + L"\r\n"; };
    auto s = [&](const wchar_t* k, const Str& v) { if (!v.empty()) o += Str(k) + L"=" + clean(v) + L"\r\n"; };
    n(L"DockId", d.id); s(L"DockName", d.name); n(L"DockHidden", d.hidden); if (d.matchFence) n(L"MatchFence", d.matchFence); n(L"Edge", d.edge); n(L"Mode", d.mode); n(L"FollowPrimary", d.primary); s(L"Monitor", d.monitor);
    n(L"Size", d.size); n(L"Zoom", d.zoomPx); if (d.zoom) n(L"ZoomPercent", d.zoom); n(L"ZoomOn", d.zoomOn); n(L"Bounce", d.bounce); n(L"SmokePuff", d.puff); n(L"Spread", d.spread); n(L"Spacing", d.spacing);
    n(L"SeparatorWidth", d.sepWidth); n(L"Gap", d.gap); n(L"Locked", d.locked); n(L"Labels", d.labels);
    n(L"Indicators", d.indicators); n(L"HideForFullScreen", d.hideFull); n(L"ShowDelay", d.showDelay); n(L"HideDelay", d.hideDelay);
    s(L"LabelFont", d.labelFont); n(L"LabelSize", d.labelSize); n(L"LabelWeight", d.labelWeight); n(L"LabelStretch", d.labelStretch); n(L"LabelItalic", d.labelItalic);
    n(L"LabelBackground", d.labelBox); n(L"LabelText", d.labelText); n(L"LabelBackColour", d.labelBack);
}
static void itemsText(Str& o, const DockCfg& d, const wchar_t* head) {
    auto s = [&](const wchar_t* k, const Str& v) { if (!v.empty()) o += Str(k) + L"=" + clean(v) + L"\r\n"; };
    for (auto& i : d.items) {
        o += Str(L"\r\n") + head + L"\r\nType=" + num(i.type) + L"\r\n";
        if (i.type == IT_SEPARATOR) continue;
        s(L"Title", i.title); s(L"Target", i.target); s(L"Args", i.args); s(L"StartIn", i.dir);
        s(L"Icon", i.icon); s(L"IconFull", i.iconFull); if (i.admin) o += L"Admin=1\r\n";
    }
}

Str toText(const Config& c) {
    Str o = L"; StormDock settings. A dated copy is kept in the backup folder after every change.\r\n[Dock]\r\n";
    auto n = [&](const wchar_t* k, int v) { o += Str(k) + L"=" + num(v) + L"\r\n"; };
    auto s = [&](const wchar_t* k, const Str& v) { if (!v.empty()) o += Str(k) + L"=" + clean(v) + L"\r\n"; };
    if (!c.docks.empty()) dockText(o, c.docks[0]); n(L"HardwareAcceleration", c.gpu); n(L"Updates", c.updates); if (!c.askUpdated) n(L"AskAfterUpdate", 0);
    if (c.accent >= 0) n(L"Accent", c.accent); s(L"IconStyle", c.iconStyle); s(L"BackupFolder", c.backupDir);
    if (!c.winIcons.empty()) { o += L"\r\n[WindowsIcons]\r\n"; for (auto& w : c.winIcons) s(num(w.first).c_str(), w.second); }
    if (!c.docks.empty()) { o += L"\r\n[Glass]\r\n"; glassText(o, c.docks[0].glass); itemsText(o, c.docks[0], L"[Item]"); }
    for (size_t i = 1; i < c.docks.size(); i++) { o += L"\r\n[NextDock]\r\n"; dockText(o, c.docks[i]); o += L"\r\n[NextGlass]\r\n"; glassText(o, c.docks[i].glass); itemsText(o, c.docks[i], L"[NextItem]"); }
    for (auto& t : c.themes) { o += L"\r\n[Theme]\r\n"; s(L"Name", t.name); n(L"Id", t.id); glassText(o, t.g); }
    Str look = fenceLook(c); if (!c.fence.empty() || !c.layouts.empty() || look != fenceLook(Config())) {      // nothing here until fences are first used
        o += L"\r\n[Fences]\r\n" + look;
        fenceText(o, c.fence, c.loose); for (auto& l : c.layouts) { o += L"\r\n[FenceLayout]\r\n"; s(L"Name", l.name); s(L"Saved", l.when); fenceText(o, l.fences, l.loose); }
    }
    Config none; if (c.skins || c.skin != none.skin || c.skinOthers != 2 || !c.skinBar || c.skinBarTall || !c.skinPins || !c.skinSpread || !c.skinSelf || !c.skinAccent || !c.skinRows || !c.skinInside || !c.skinOld || c.skinSteps || c.skinTint || c.skinTintGrey || c.skinBtn >= 0 || c.skinClose >= 0 || c.skinOpen >= 0 || c.skinControls || !c.skinPlain.empty() || !c.skinNoSpread.empty() || !c.skinStart.empty() || c.skinStartHigh || !c.skinLogo.empty() || c.skinLogoSize != 100 || !c.skinDark.empty() || !c.skinFor.empty() || c.skinOnly || !c.skinSkip.empty() || !c.skinJust.empty()) {      // nothing here until window skins are first used
        o += L"\r\n[WindowSkins]\r\n"; n(L"On", c.skins); s(L"Skin", c.skin); n(L"SelfDrawn", c.skinOthers); n(L"Taskbar", c.skinBar); if (c.skinBarTall) n(L"TaskbarAsTall", 1); if (!c.skinPins) n(L"TaskbarPins", 0); if (!c.skinSpread) n(L"TaskbarSpread", 0); if (!c.skinSelf) n(L"OwnWindows", 0); if (!c.skinAccent) n(L"WindowsAccent", 0); for (auto& k : c.skinNoSpread) s(L"TaskbarSpreadNot", k); if (!c.skinRows) n(L"Toolbars", 0); if (!c.skinInside) n(L"InsideExplorer", 0); if (!c.skinOld) n(L"ClassicExplorer", 0); if (c.skinSteps) n(L"ExplorerBreadcrumbs", 1); if (c.skinTint) n(L"AccentOldTitles", 1); if (c.skinTintGrey) n(L"OldGreysAccent", 1); if (c.skinBtn >= 0) n(L"ButtonColour", c.skinBtn); if (c.skinClose >= 0) n(L"CloseColour", c.skinClose); if (c.skinOpen >= 0) n(L"OpenSections", c.skinOpen); if (c.skinControls) n(L"Controls", 1); for (auto& k : c.skinPlain) s(L"PlainInside", k); if (!c.skinStart.empty()) s(L"StartButton", c.skinStart); if (c.skinStartHigh) n(L"StartButtonHeight", c.skinStartHigh); if (!c.skinLogo.empty()) s(L"StartLogo", c.skinLogo); if (c.skinLogoSize != 100) n(L"StartLogoSize", c.skinLogoSize); if (!c.skinDark.empty()) s(L"SkinWhenDark", c.skinDark); for (auto& k : c.skinFor) s(L"SkinFor", k.first + L"|" + k.second); n(L"OnlyChosen", c.skinOnly); for (auto& k : c.skinSkip) s(L"Skip", k); for (auto& k : c.skinJust) s(L"Use", k);
    }
    if (c.startOn || c.startSeeded || c.startLook || !c.startKey || !c.startButton || !c.startAtButton || !c.startPins.empty() || !c.startHide.empty()) { o += L"\r\n[StartMenu]\r\n"; n(L"On", c.startOn); n(L"Look", c.startLook); n(L"WindowsKey", c.startKey); n(L"StartButton", c.startButton); n(L"ByTheButton", c.startAtButton); n(L"FirstPins", c.startSeeded); for (auto& k : c.startPins) s(L"Pin", k.first + L"|" + k.second); for (auto& k : c.startHide) s(L"NotListed", k); }
    return o + L"\r\n[End]\r\nItems=" + num(c.docks.empty() ? 0 : (int)c.docks[0].items.size()) + L"\r\nDocks=" + num((int)c.docks.size()) + L"\r\nAllItems=" + num((int)allItems(c).size()) + L"\r\nFences=" + num((int)c.fence.size()) + L"\r\nLayouts=" + num((int)c.layouts.size()) + L"\r\nThemes=" + num((int)c.themes.size()) + L"\r\n";
}

// Number 1 was a look StormDock no longer has. Glass keeps its values beside the number, so it goes on as glass changed by hand; a single
// fence only had the number, so its look becomes one of the person's own themes.
static void themeNumbers(Config& c) {
    int top = OWN_THEME - 1; for (auto& t : c.themes) top = std::max(top, t.id < 1000000 ? t.id : 0); for (size_t i = 0; i < c.themes.size(); i++) { auto& t = c.themes[i]; bool bad = t.id < OWN_THEME || t.id >= 1000000; for (size_t j = 0; j < i; j++) if (c.themes[j].id == t.id) bad = true; if (bad) t.id = ++top; if (t.name.empty()) t.name = L"Unnamed Theme"; t.g.preset = t.id; }
    auto known = [&](int n) { for (auto& t : c.themes) if (t.id == n) return true; return n == 0 || n > 2 && n <= GLASS_LAST; }; int old = 0;
    auto fix = [&](std::vector<Fence>& v) { for (auto& f : v) { if (f.theme == 1) { if (!old) { OwnTheme t; t.id = old = ++top; t.name = L"Plain Grey Glass"; t.g.preset = old; t.g.tint = RGB(255, 255, 255); t.g.intensity = 39; t.g.blur = t.g.shine = t.g.radius = 0; t.g.classic = true; c.themes.push_back(t); } f.theme = old; } else if (!known(f.theme)) f.theme = -1; } };
    fix(c.fence); for (auto& l : c.layouts) fix(l.fences); if (!known(c.fenceGlass.preset)) c.fenceGlass.preset = 2; for (auto& d : c.docks) if (!known(d.glass.preset)) d.glass.preset = 2;
}

bool fromText(const Str& t, Config& out) {
    Config c; c.docks.emplace_back(); Str sec; int endD = -1, endA = -1, end = -1, endF = -1, endL = -1, endT = -1; size_t p = 0;
    while (p < t.size()) {
        size_t e = t.find(L'\n', p); if (e == Str::npos) e = t.size();
        Str l = t.substr(p, e - p); p = e + 1;
        while (!l.empty() && (l.back() == L'\r')) l.pop_back();
        if (l.empty() || l[0] == L';') continue;
        if (l[0] == L'[') { sec = l; if (sec == L"[NextDock]") c.docks.emplace_back(); else if (sec == L"[Item]" || sec == L"[NextItem]") { auto& v = (sec == L"[Item]" ? c.docks[0] : c.docks.back()).items; v.emplace_back(); v.back().id = newId(); } else if (sec == L"[Theme]") c.themes.emplace_back(); else if (sec == L"[FenceLayout]") c.layouts.emplace_back(); else if (sec == L"[Fence]") (c.layouts.empty() ? c.fence : c.layouts.back().fences).emplace_back(); else if (sec == L"[LooseIcon]") (c.layouts.empty() ? c.loose : c.layouts.back().loose).emplace_back(); continue; }
        size_t q = l.find(L'='); if (q == Str::npos) continue;
        Str k = l.substr(0, q), v = l.substr(q + 1); int n = _wtoi(v.c_str());
        auto lim = [&](int a, int b) { return std::min(b, std::max(a, n)); };
        if (sec == L"[Dock]" || sec == L"[NextDock]") {
            DockCfg& d = sec == L"[Dock]" ? c.docks[0] : c.docks.back(); if (k == L"DockId") d.id = n; else if (k == L"DockName") d.name = v.substr(0, 80); else if (k == L"DockHidden") d.hidden = n != 0; else if (k == L"MatchFence") d.matchFence = std::max(-1, n); else if (k == L"Edge") d.edge = lim(0, 3); else if (k == L"Mode") d.mode = lim(0, 3); else if (k == L"FollowPrimary") d.primary = n != 0;
            else if (k == L"Monitor") d.monitor = v; else if (k == L"Size") d.size = lim(16, 128); else if (k == L"Zoom") { d.zoomPx = lim(16, ZOOM_PX_MOST); d.zoom = 0; } else if (k == L"ZoomPercent") d.zoom = lim(100, ZOOM_MOST);        // pixels alone are from an older version. The percentage always comes after them
            else if (k == L"ZoomOn") d.zoomOn = n != 0; else if (k == L"Bounce") d.bounce = n != 0; else if (k == L"SmokePuff") d.puff = n != 0; else if (k == L"Spread") d.spread = lim(10, 60); else if (k == L"Spacing") d.spacing = lim(0, 40);
            else if (k == L"SeparatorWidth") d.sepWidth = lim(10, 150); else if (k == L"Gap") d.gap = lim(0, 60); else if (k == L"Locked") d.locked = n != 0;
            else if (k == L"Labels") d.labels = n != 0; else if (k == L"Indicators") d.indicators = n != 0; else if (k == L"HideForFullScreen") d.hideFull = n != 0;
            else if (sec == L"[Dock]" && k == L"HardwareAcceleration") c.gpu = n != 0; else if (k == L"ShowDelay") d.showDelay = lim(0, 3000); else if (k == L"HideDelay") d.hideDelay = lim(0, 5000); else if (sec == L"[Dock]" && k == L"Updates") c.updates = lim(0, 2); else if (sec == L"[Dock]" && k == L"AskAfterUpdate") c.askUpdated = n != 0;
            else if (k == L"LabelFont") d.labelFont = v.substr(0, 100); else if (k == L"LabelSize") d.labelSize = lim(8, 48); else if (k == L"LabelWeight") d.labelWeight = lim(100, 950); else if (k == L"LabelStretch") d.labelStretch = lim(1, 9);
            else if (k == L"LabelItalic") d.labelItalic = n != 0; else if (k == L"LabelBackground") d.labelBox = n != 0; else if (k == L"LabelText") d.labelText = n & 0xFFFFFF; else if (k == L"LabelBackColour") d.labelBack = n & 0xFFFFFF;
            else if (sec == L"[NextDock]") continue; else if (k == L"Accent") c.accent = n < 0 ? -1 : n & 0xFFFFFF; else if (k == L"IconStyle") c.iconStyle = v; else if (k == L"BackupFolder") c.backupDir = v;
        } else if (sec == L"[Glass]" || sec == L"[NextGlass]" || sec == L"[FenceGlass]" || sec == L"[Theme]") {
            Glass& g = sec == L"[Glass]" ? c.docks[0].glass : sec == L"[NextGlass]" ? c.docks.back().glass : sec == L"[FenceGlass]" ? c.fenceGlass : c.themes.back().g;
            if (sec == L"[Theme]" && k == L"Name") c.themes.back().name = v.substr(0, 100); else if (sec == L"[Theme]" && k == L"Id") c.themes.back().id = n; else if (k == L"Preset") g.preset = n; else if (k == L"Tint") g.tint = (COLORREF)n & 0xFFFFFF; else if (k == L"MatchWindows") g.matchWindows = n != 0;
            else if (k == L"Intensity") g.intensity = lim(0, 100); else if (k == L"Blur") g.blur = lim(0, 100); else if (k == L"Shine") g.shine = lim(0, 100);
            else if (k == L"Border") g.border = lim(0, 100); else if (k == L"Shadow") g.shadow = lim(0, 100); else if (k == L"Radius") g.radius = lim(0, 40);
            else if (k == L"Classic") g.classic = n != 0; else if (k == L"Surface") g.surface = lim(0, SURF_FLAT); else if (k == L"Outline") g.rim = n < 0 ? -1 : n & 0xFFFFFF; else if (k == L"Tray") g.tray = n != 0; else if (k == L"Dark") g.dark = n != 0;
        } else if (sec == L"[WindowsIcons]") { int im = _wtoi(k.c_str()); if (im > 0 && im < 100000 && !v.empty() && v.find(L'|') == Str::npos) c.winIcons[im] = v.substr(0, 4000);
        } else if (sec == L"[Item]" || sec == L"[NextItem]") {
            Item& i = (sec == L"[Item]" ? c.docks[0] : c.docks.back()).items.back();
            if (k == L"Type") i.type = lim(0, 2); else if (k == L"Title") i.title = v; else if (k == L"Target") i.target = v; else if (k == L"Args") i.args = v;
            else if (k == L"StartIn") i.dir = v; else if (k == L"Icon") i.icon = v; else if (k == L"IconFull") i.iconFull = v; else if (k == L"Admin") i.admin = n != 0;
        } else if (sec == L"[Fences]") {
            if (k == L"On") c.fences = n != 0; else if (k == L"Locked") c.fenceLock = n != 0; else if (k == L"DoubleClickHides") c.fenceDouble = n != 0; else if (k == L"OpenWhenPointedAt") c.fencePeek = n != 0; else if (k == L"IconSize") c.fenceIcon = lim(24, 96); else if (k == L"DroppedFiles") c.fenceDrop = lim(0, 3);
            else if (k == L"MatchDock") c.fenceMatch = n != 0; else if (k == L"WhichDock") c.fenceDock = n; else if (k == L"Heading") c.fenceHead = lim(0, 2); else if (k == L"HeadingAlign") c.fenceAlign = lim(0, 2); else if (k == L"TextOutline") c.fenceOutline = n != 0;
            else { bool ti = k.find(L"Title") == 0; if (!ti && k.find(L"Name") != 0) continue; TextLook& x = ti ? c.fenceTitle : c.fenceNames; Str q = k.substr(ti ? 5 : 4); if (q == L"Font") x.font = v.substr(0, 100); else if (q == L"Size") x.size = lim(8, 32); else if (q == L"Weight") x.weight = lim(100, 950); else if (q == L"Stretch") x.stretch = lim(1, 9); else if (q == L"Italic") x.italic = n != 0; else if (q == L"Colour") x.colour = n < 0 ? -1 : n & 0xFFFFFF; }
        } else if (sec == L"[FenceLayout]") { if (k == L"Name") c.layouts.back().name = v; else if (k == L"Saved") c.layouts.back().when = v; }
        else if (sec == L"[Fence]") {
            Fence& f = (c.layouts.empty() ? c.fence : c.layouts.back().fences).back();
            if (k == L"Id") f.id = n; else if (k == L"Title") f.title = v; else if (k == L"Folder") f.folder = v; else if (k == L"Screen") f.screen = v; else if (k == L"X") f.x = lim(-20000, 20000); else if (k == L"Y") f.y = lim(-20000, 20000); else if (k == L"Width") f.w = lim(100, 8000); else if (k == L"Height") f.h = lim(80, 8000);
            else if (k == L"RolledUp") f.rolled = n != 0; else if (k == L"Colour") f.colour = n == -2 ? -2 : n < 0 ? -1 : n & 0xFFFFFF; else if (k == L"Theme") f.theme = n; else if (k == L"Opacity") f.opacity = n == 45 ? -1 : lim(-1, 100); else if (k == L"Sort") f.sort = lim(0, 3); else if (k == L"Rules") f.rules = lim(0, 511); else if (k == L"Match") f.match = v; else if (k == L"Icon") f.items.push_back(v);
        } else if (sec == L"[LooseIcon]") { LooseIcon& l = (c.layouts.empty() ? c.loose : c.layouts.back().loose).back(); if (k == L"Path") l.path = v; else if (k == L"Screen") l.screen = v; else if (k == L"X") l.x = n; else if (k == L"Y") l.y = n; }
        else if (sec == L"[StartMenu]") {
            size_t q = v.find(L'|'); if (k == L"On") c.startOn = n != 0; else if (k == L"Look") c.startLook = lim(0, 11); else if (k == L"WindowsKey") c.startKey = n != 0; else if (k == L"StartButton") c.startButton = n != 0; else if (k == L"ByTheButton") c.startAtButton = n != 0; else if (k == L"FirstPins") c.startSeeded = n != 0; else if (k == L"Pin") { if (q && q != Str::npos && c.startPins.size() < 40) c.startPins.push_back({ v.substr(0, q), v.substr(q + 1, 200) }); } else if (k == L"NotListed" && c.startHide.size() < 200) c.startHide.push_back(v);
        }
        else if (sec == L"[WindowSkins]") {
            c.skinSaid = true;             if (k == L"On") c.skins = n != 0; else if (k == L"Skin") c.skin = v.substr(0, 80); else if (k == L"SkinWhenDark") c.skinDark = v.substr(0, 80); else if (k == L"SkinFor") { size_t q = v.find(L'|'); if (q && q < 64 && q + 1 < v.size() && c.skinFor.size() < 64) { Str e = v.substr(0, q); CharLowerBuff(&e[0], (DWORD)e.size()); c.skinFor.push_back({ e, v.substr(q + 1, 80) }); } } else if (k == L"SelfDrawn") c.skinOthers = std::min(2, std::max(0, (int)n)); else if (k == L"Taskbar") c.skinBar = n != 0; else if (k == L"Controls") c.skinControls = n != 0; else if (k == L"TaskbarPins") c.skinPins = n != 0; else if (k == L"WindowsAccent") c.skinAccent = n != 0; else if (k == L"OwnWindows") c.skinSelf = n != 0; else if (k == L"TaskbarSpread") c.skinSpread = n != 0; else if (k == L"TaskbarSpreadNot") { if (!v.empty() && c.skinNoSpread.size() < 200) c.skinNoSpread.push_back(v.substr(0, 80)); } else if (k == L"PlainInside") { if (!v.empty() && v.size() < 64 && c.skinPlain.size() < 64) { CharLowerBuff(&v[0], (DWORD)v.size()); c.skinPlain.push_back(v); } } else if (k == L"StartButtonHeight") c.skinStartHigh = n > 0 ? std::min(96, std::max(24, (int)n)) : 0; else if (k == L"TaskbarAsTall") c.skinBarTall = n != 0; else if (k == L"Toolbars") c.skinRows = n != 0; else if (k == L"InsideExplorer") c.skinInside = n != 0; else if (k == L"ClassicExplorer") c.skinOld = n != 0; else if (k == L"ExplorerBreadcrumbs") c.skinSteps = n != 0; else if (k == L"AccentOldTitles") c.skinTint = n != 0; else if (k == L"OldGreysAccent") c.skinTintGrey = n != 0; else if (k == L"OpenSections") c.skinOpen = n >= 0 && n < 1 << 12 ? (int)n : -1; else if (k == L"ButtonColour" || k == L"CloseColour") (k[0] == L'B' ? c.skinBtn : c.skinClose) = n >= 0 && n <= 0xFFFFFF ? (int)n : -1; else if (k == L"StartButton") c.skinStart = v; else if (k == L"StartLogo") c.skinLogo = v; else if (k == L"StartLogoSize") c.skinLogoSize = std::min(130, std::max(60, (int)n)); else if (k == L"ColourOthers") c.skinOthers = n ? 2 : 0; else if (k == L"OnlyChosen") c.skinOnly = n != 0; else if (k == L"Skip" || k == L"Use") { auto& x = k == L"Skip" ? c.skinSkip : c.skinJust; if (x.size() < 400 && v.size() < 64) { CharLowerBuff(&v[0], (DWORD)v.size()); x.push_back(v); } }
        } else if (sec == L"[End]") { if (k == L"Items") end = n; else if (k == L"Docks") endD = n; else if (k == L"AllItems") endA = n; else if (k == L"Fences") endF = n; else if (k == L"Layouts") endL = n; else if (k == L"Themes") endT = n; }
    }
    if (end != (int)c.docks[0].items.size() || endA >= 0 && endA != (int)allItems(c).size() || endD > 0 && endD != (int)c.docks.size() || endD == 0 && (c.docks.size() > 1 || end) || endF >= 0 && endF != (int)c.fence.size() || endL >= 0 && endL != (int)c.layouts.size() || endT >= 0 && endT != (int)c.themes.size()) return false;      // cut short or damaged; older versions don't have them all
    if (!endD) c.docks.clear(); dockFillIn(c);          // no docks at all, by choice. A file that doesn't say is from when there was always one
    for (auto* v : { &c.fence }) for (size_t i = 0; i < v->size(); i++) for (size_t j = 0; j < i; j++) if ((*v)[i].id == (*v)[j].id || !(*v)[i].id) { int top = 0; for (auto& f : *v) top = std::max(top, f.id); (*v)[i].id = top + 1; break; }
    for (auto& f : c.fence) if (!f.id) { int top = 0; for (auto& g : c.fence) top = std::max(top, g.id); f.id = top + 1; }
    themeNumbers(c); iconsFollow(c); out = c; return true;
}

bool readTextFile(const Str& path, Str& out, DWORD most) {
    HANDLE h = CreateFile(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD n = GetFileSize(h, 0), got = 0; if (n > most) { CloseHandle(h); return false; }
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
bool writeSafe(const Str& path, const Str& text) {
    int n = WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), 0, 0, 0, 0);
    std::string b(n, 0); WideCharToMultiByte(CP_UTF8, 0, text.data(), (int)text.size(), &b[0], n, 0, 0);
    Str tmp = path + L".new"; DWORD put = 0;
    HANDLE h = CreateFile(tmp.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) return false;
    BOOL ok = WriteFile(h, b.data(), n, &put, 0) && put == (DWORD)n && FlushFileBuffers(h); CloseHandle(h);
    if (ok) ok = MoveFileEx(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    if (!ok) DeleteFile(tmp.c_str());
    return ok != 0;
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
// 0 kept in the backup folder, 1 that can't be used just now so it went to the usual one, 2 neither.
static int keep(const Str& text, const Str& name) { Str d = backupFolder(), u = backupUsual(); return backupTo(d, text, name) ? 0 : !sameFolder(d, u) && backupTo(u, text, name) ? 1 : 2; }
// Every backup there is to go back to, newest first, as full paths.
static std::vector<Str> kept() {
    std::vector<std::pair<Str, Str>> v; for (auto& d : backupPlaces()) for (auto& n : names(d)) { bool in = false; if (d != backupFolder()) for (auto& k : v) in |= k.first == n; if (!in) v.push_back({ n, d + L"\\" + n }); }
    std::stable_sort(v.begin(), v.end(), [](const std::pair<Str, Str>& a, const std::pair<Str, Str>& b) { return a.first > b.first; }); std::vector<Str> r; for (auto& k : v) r.push_back(k.second); return r;
}

// The second folder is often on another PC, so its copies are written in the background, in order. Ones that can't be wait for the next change.
struct Second { Str dir, name, text; }; static std::mutex secondLock; static std::vector<Second> second; static bool secondBusy;
static void backupSecond(const Str& name, const Str& text, const Str& sub = L"") {
    std::lock_guard<std::mutex> l(secondLock); if (second.size() >= 100) second.erase(second.begin()); second.push_back({ cfg.backupDir + sub, name, text }); if (secondBusy) return; secondBusy = true;
    TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE in, void*) {
        CallbackMayRunLong(in); bool ok = true;
        for (;;) { Second s; { std::lock_guard<std::mutex> l(secondLock); if (second.empty() || !ok) { secondBusy = false; break; } s = second.front(); second.erase(second.begin()); } ok = netUp(netHost(s.dir), 10000, 6000) && backupTo(s.dir, s.text, s.name); if (!ok) { std::lock_guard<std::mutex> l(secondLock); second.insert(second.begin(), s); } }
        PostMessage(hMain, WM_APP_SECOND, 0, !ok);
    }, 0, 0);
}

bool backupBeside(const Str& name, const Str& text) { Str n = L"\\" + name; size_t c = n.rfind(L'\\'); Str dir = c ? n.substr(0, c) : L""; Str at = backupFolder(); SHCreateDirectoryEx(0, (at + dir).c_str(), 0); bool ok = writeSafe(at + n, text); if (!ok && !sameFolder(at, backupUsual())) { at = backupUsual(); SHCreateDirectoryEx(0, (at + dir).c_str(), 0); ok = writeSafe(at + n, text); } if (!cfg.backupDir.empty()) backupSecond(n.substr(c), text, dir); return ok; }
bool backupCurrent() { Str t = toText(cfg), old; auto b = names(backupFolder()); return !b.empty() && readTextFile(backupFolder() + L"\\" + b[0], old) && old == t || keep(t, backupName()) < 2; }

bool saveConfig(Str& err) {
    Str t = toText(cfg);
    if (t == lastText) return true;
    SHCreateDirectoryEx(0, dataDir.c_str(), 0);
    bool a = writeSafe(dataDir + L"\\settings.ini", t); Str n = backupName(); int b = keep(t, n); if (!cfg.backupDir.empty()) backupSecond(n, t);
    if (!a) err = L"The settings couldn't be saved to " + dataDir + L".";
    else if (b == 1) err = L"Your settings are saved. The backup folder " + backupFolder() + L" can't be used just now, so backups are going to " + backupUsual() + L".";
    else if (b) err = L"The settings were saved, but the backup couldn't be written to " + backupFolder() + L".";
    if (a) lastText = t;
    return a && !b;
}

std::vector<Backup> listBackups(size_t most) {
    std::vector<Backup> r;
    for (auto& p : kept()) {
        if (r.size() >= most) break;
        Str t; Config c; if (!readTextFile(p, t) || !fromText(t, c)) continue;
        Str n = PathFindFileName(p.c_str()), w = n.substr(10, 19); for (size_t i = 11; i < w.size(); i++) if (w[i] == L'-') w[i] = L':';
        r.push_back({ p, w, (int)allItems(c).size(), (int)c.docks.size() });
    }
    return r;
}

// A file from a version that only knew one dock. It's kept beside the settings, whatever happens to the backups later.
static bool oneDock(const Str& t) { return t.find(L"\nDocks=", t.rfind(L"[End]") == Str::npos ? 0 : t.rfind(L"[End]")) == Str::npos; }
static void wasOneDock(const Str& t, LoadNote& note) {
    Str f = dataDir + L"\\settings.ini.one-dock"; if (!PathFileExists(f.c_str())) { writeSafe(f, t); return; }        // the first time: just the change to the new version
    for (auto& p : kept()) {                            // an older StormDock has been used since, and it only writes the first dock: say where the others are
        Str b; Config c; if (!readTextFile(p, b) || oneDock(b) || !fromText(b, c)) continue; if (c.docks.size() < 2) return; Str w = PathFindFileName(p.c_str()); w = w.substr(10, 16); for (size_t i = 11; i < w.size(); i++) if (w[i] == L'-') w[i] = L':';
        note.title = L"Your Other Docks Are In The Backups"; note.text = L"An older StormDock was used, and it only keeps one dock. You had " + num((int)c.docks.size()) + L" docks on " + w + L". Click here to restore them."; note.page = 3; Str e; saveConfig(e); return;       // saved as this version does, so it's only said once
    }
}
bool loadConfig(LoadNote& note) {
    backupArrive(note.text); note.title = L"Your Backups Haven't Moved Yet"; note.page = 3; Str t; Str f = dataDir + L"\\settings.ini"; bool there = readTextFile(f, t);
    if (there && fromText(t, cfg)) {      // edited by hand since the last backup? keep a copy of that too
        lastText = t; auto b = kept(); Str old; if (b.empty() || !readTextFile(b[0], old) || old != t) keep(t, backupName()); if (oneDock(t)) wasOneDock(t, note); return true;
    }
    note.title = L"StormDock Restored Its Settings"; auto b = listBackups(1);
    if (b.empty()) { if (there) { CopyFile(f.c_str(), (f + L".damaged").c_str(), FALSE); note.title = L"StormDock Couldn't Read Its Settings"; note.text = L"The settings file was damaged and there was no backup. A copy of it was kept as settings.ini.damaged."; } return false; }
    if (there) CopyFile(f.c_str(), (f + L".damaged").c_str(), FALSE);
    if (!readTextFile(b[0].path, t) || !fromText(t, cfg)) return false;
    note.text = Str(there ? L"The settings file was damaged" : L"The settings file was missing") + L", so the backup from " + b[0].when + L" was put back.";
    Str err; saveConfig(err); return true;
}

static UINT mark; UINT undoMark() { return mark; }
void rememberForUndo() { if (!lastText.empty() && (undo.empty() || undo.back() != lastText)) { mark++; undo.push_back(lastText); if (undo.size() > 100) undo.erase(undo.begin()); } }
bool undoAvailable() { return !undo.empty(); }
bool undoLast() { if (undo.empty()) return false; mark++; Str t = undo.back(); undo.pop_back(); return fromText(t, cfg); }
