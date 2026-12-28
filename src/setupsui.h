// The windows for saved setups and for the person's own themes. Part of ui.cpp, which has the pieces they are drawn with.
#pragma once
void background(std::function<void()>);
enum { WM_UI_DONE = WM_APP + 60 };

static void modal(Win& w, Boxes* b = 0) {       // until the window closes. Text boxes come first in the Tab order
    MSG m; bool quit = false; while (w.h) {
        if (!GetMessage(&m, 0, 0, 0)) { quit = true; w.close(); continue; }      // StormDock was told to close: finish here, then pass that on
        if (b && w.h && IsChild(w.h, m.hwnd) && m.message == WM_KEYDOWN) { if (m.wParam == VK_RETURN) { b->okKey(); continue; } if (m.wParam == VK_ESCAPE) { w.close(); continue; } if (m.wParam == VK_TAB) { SetFocus(w.h); w.focus = GetKeyState(VK_SHIFT) < 0 ? std::max(0, w.count - 1) : 0; w.showFocus = true; w.redraw(); continue; } }
        TranslateMessage(&m); DispatchMessage(&m);
    }
    if (quit) PostQuitMessage(0);
}

// Something that can take a while, off to one side. The window only appears if it does.
struct BusyBox : Win {
    Str text; bool done = false; void draw() override { say(text, R(20, 0, W - 40, H), C::text, 0, 1); }
    LRESULT extra(UINT m, WPARAM, LPARAM, bool& d) override { if (m == WM_UI_DONE) { done = true; close(); d = true; } else if (m == WM_CLOSE && !done) d = true; return 0; }
};
static void whileBusy(HWND o, const Str& text, std::function<void()> f) {
    struct State { HANDLE done = CreateEvent(0, TRUE, FALSE, 0); HWND to = 0; CRITICAL_SECTION c; bool over = false; } s; InitializeCriticalSection(&s.c); SetCursor(LoadCursor(0, IDC_WAIT));
    background([&] { f(); EnterCriticalSection(&s.c); s.over = true; if (s.to) PostMessage(s.to, WM_UI_DONE, 0, 0); LeaveCriticalSection(&s.c); SetEvent(s.done); });
    if (WaitForSingleObject(s.done, 300) == WAIT_TIMEOUT) { BusyBox b; b.text = text; b.open(L"StormDock", 380, 90, o); EnterCriticalSection(&s.c); s.to = b.h; bool over = s.over; LeaveCriticalSection(&s.c); if (over) PostMessage(b.h, WM_UI_DONE, 0, 0); b.show(); modal(b); WaitForSingleObject(s.done, INFINITE); }
    CloseHandle(s.done); DeleteCriticalSection(&s.c); SetCursor(LoadCursor(0, IDC_ARROW));
}

static Str howMany(int n, const wchar_t* one, const wchar_t* many) { return std::to_wstring(n) + L" " + (n == 1 ? one : many); }
static Str quoted(const Str& s) { return L"\u201C" + s + L"\u201D"; }
static const int SETUP_PART[] = { SP_ICONS, SP_LOOK, SP_DOCK, SP_FENCES }; static const wchar_t* const SETUP_NAME[] = { L"Icons And Their Order", L"Look", L"Position And Behaviour", L"Fences" };
static Str setupSays(const Config& c, int part) {
    size_t docks = c.docks.size(); if (!docks && part != SP_FENCES && part != SP_LOOK) return L"No docks"; Str on = docks > 1 ? L" on " + howMany((int)docks, L"dock", L"docks") : L"";
    if (part == SP_ICONS) { int s = 0, all = 0; for (auto* i : allItems(c)) all++, s += i->type == IT_SEPARATOR; return howMany(all - s, L"icon", L"icons") + L" and " + howMany(s, L"separator", L"separators") + on; }
    if (part == SP_LOOK) { Str t; if (docks) { int g = c.docks[0].glass.preset; t = g < OWN_THEME ? glassName(g) : L"Your Own"; for (auto& k : c.themes) if (k.id == g) t = k.name; for (auto& d : c.docks) if (d.glass.preset != g) { t = L"different for each dock"; break; } t = L"Glass (" + t + L"), icon text, "; } return t + (t.empty() ? L"Accent" : L"accent") + L" colour, " + (c.iconStyle.empty() ? Str(L"Windows' icons") : L"icon set " + c.iconStyle) + (c.winIcons.empty() ? Str() : L", " + std::to_wstring(c.winIcons.size()) + (c.winIcons.size() == 1 ? L" Windows icon chosen by hand" : L" Windows icons chosen by hand")); }
    if (part == SP_DOCK) { const wchar_t* e[] = { L"Left", L"Top", L"Right", L"Bottom" }, * m[] = { L"Auto-Hide", L"Always On Top", L"Always Visible", L"On The Desktop" }; if (docks > 1) { Str t; for (auto& d : c.docks) t += (t.empty() ? L"" : L", ") + dockName(d) + L" (" + e[d.edge & 3] + (d.hidden ? L", Hidden)" : L")"); return t; } auto& d = c.docks[0]; return Str(e[d.edge & 3]) + L", " + m[d.mode & 3] + L", " + std::to_wstring(d.size) + L" px icons, and the switches in Settings \u203A Docks"; }
    int n = 0; for (auto& f : c.fence) n += (int)f.items.size(); return howMany((int)c.fence.size(), L"fence", L"fences") + L" with " + howMany(n, L"desktop icon", L"desktop icons") + (c.fences ? L", turned on" : L", turned off");
}

// ---- a setup's contents, and which of them are here ----
struct ThingWin : Win {
    std::vector<SetupThing> things; bool looking = false, reach = true; int ticket = 0; float at = 0; struct Found { int ticket; std::vector<SetupThing> v; };
    void look(const std::vector<SetupThing>& v) { things = v; at = 0; looking = true; int n = ++ticket; HWND to = h; bool r = reach; background([v, n, to, r] { auto* f = new Found{ n, v }; setupLook(f->v, r); if (!PostMessage(to, WM_UI_DONE, 0, (LPARAM)f)) delete f; }); }
    LRESULT extra(UINT m, WPARAM, LPARAM l, bool& d) override { if (m == WM_UI_DONE) { std::unique_ptr<Found> f((Found*)l); if (f->ticket == ticket) { things = f->v; looking = false; redraw(); } d = true; } return 0; }
    int lost(int state = 2) { int n = 0; for (auto& t : things) if (t.state == state) n++; return n; }
    void list(float x, float y, float w, float vh, bool all) {
        box(R(x, y, w, vh), C::panel, 8); y += 6; vh -= 12; std::vector<const SetupThing*> v; for (auto& t : things) if (all || t.state > 1) v.push_back(&t); const float rh = 40; float most = std::max(0.f, v.size() * rh - vh); if (wheel && my > y && my < y + vh) at -= wheel * .6f; if (key == VK_NEXT) at += vh; if (key == VK_PRIOR) at -= vh; at = std::min(most, std::max(0.f, at));
        if (v.empty()) say(looking ? L"Looking for what it points to\u2026" : all ? L"There are no icons or fences in this one." : L"Everything it points to was found.", R(x + 14, y + 4, w - 28, 24), C::muted);
        t->PushAxisAlignedClip(R(x, y, w, vh), D2D1_ANTIALIAS_MODE_ALIASED); static const wchar_t* kinds[] = { L"", L" (Its Picture)", L" (Icon Set)", L" (Folder Fence)", L" (Desktop Icon In A Fence)", L" (Theme)" };
        for (size_t i = (size_t)(at / rh); i < v.size() && i * rh - at < vh; i++) { float yy = y + i * rh - at; auto& k = *v[i]; const wchar_t* s = k.state == 2 ? L"Not Found" : k.state == 3 ? L"PC Is Offline" : k.state == 4 ? L"On Another PC" : L""; float sw = *s ? 104.f : 0; say(k.name + kinds[k.kind], R(x + 14, yy + 2, w - 30 - sw, 19)); say(k.path, R(x + 14, yy + 20, w - 34, 17), C::muted, f12.Get()); if (*s) say(s, R(x + w - 118, yy + 2, 100, 19), k.state == 2 ? C::bad : C::muted, f12.Get(), 2); }
        t->PopAxisAlignedClip(); if (most > 0) { float th = std::max(24.f, vh * vh / (v.size() * rh)); box(R(x + w - 8, y + at / most * (vh - th), 4, th), 0x5A5A53, 2); }
    }
};

struct SetupSaveBox : Boxes {
    int parts = 0, can = 0; Str err, name; bool ok = false; std::vector<SavedSetup> list; SavedSetup out;
    void okKey() override {
        Str n = val(0); while (!n.empty() && iswspace(n.back())) n.pop_back(); while (!n.empty() && iswspace(n[0])) n.erase(0, 1); err = setupNameWrong(n); if (err.empty() && !parts) err = L"Choose at least one part to save."; if (!err.empty()) { redraw(); return; } Str file;
        for (auto& s : list) if (!_wcsicmp(s.name.c_str(), n.c_str())) { if (ask(h, L"Replace " + quoted(s.name) + L"?", L"There is already a saved setup with that name. Its old copy stays in the backup folder.", { L"Replace It", L"Choose Another Name" }) != 0) { if (h) SetFocus(ed[0]); return; } file = s.file; }
        out = {}; out.name = n; out.file = file; out.when = setupNow(); out.parts = parts; out.c = cfg; Str e; if (!setupWrite(out, e)) { err = e; redraw(); return; } if (!e.empty()) ask(h, L"Saved, But Not Backed Up", e, { L"OK" }, true); ok = true; close();
    }
    void draw() override {
        say(L"Name", R(20, 14, 200, 22), C::muted); put(0, 20, 38, W - 40); say(L"What To Save", R(20, 82, 300, 22), C::accent, f13b.Get()); float y = 106;
        for (int i = 0; i < 4; i++) { int p = SETUP_PART[i]; if (can & p) { bool on = (parts & p) != 0; if (toggle(SETUP_NAME[i], setupSays(cfg, p), 12, y, W - 24, on)) { parts ^= p; err.clear(); } } else { say(SETUP_NAME[i], R(20, y + 4, 300, 20), C::muted); say(L"You aren't using any", R(20, y + 22, 300, 18), C::muted, f12.Get()); } y += 48; }
        if (!err.empty()) say(err, R(20, H - 54, W - 270, 44), C::bad, f12.Get(), 0, true); if (button(L"Cancel", R(W - 236, H - 48, 100, 32))) { close(); return; } if (button(L"Save", R(W - 128, H - 48, 108, 32), false, true)) okKey();
    }
};

struct SetupUseBox : ThingWin {
    SavedSetup s; int parts = 0; bool go = false;
    void draw() override {
        say(s.name, R(20, 12, W - 40, 30), C::text, f20.Get()); say(L"Saved " + s.when + (s.imported ? L", brought in from a file" : L""), R(20, 40, W - 40, 20), C::muted, f12.Get()); say(L"What To Use", R(20, 70, 300, 22), C::accent, f13b.Get()); float y = 94;
        for (int i = 0; i < 4; i++) { int p = SETUP_PART[i]; if (s.parts & p) { bool on = (parts & p) != 0; if (toggle(SETUP_NAME[i], setupSays(s.c, p), 12, y, W - 24, on)) parts ^= p; } else { say(SETUP_NAME[i], R(20, y + 4, 300, 20), C::muted); say(L"Not in this setup, so yours stays as it is", R(20, y + 22, 400, 18), C::muted, f12.Get()); } y += 48; }
        int n = lost(), off = lost(3) + lost(4); y += 8; Str t = looking ? Str(L"Looking for what it points to\u2026") : n ? howMany(n, L"thing wasn't found on this PC. It's kept, and works again if it comes back.", L"things weren't found on this PC. They're kept, and work again if they come back.") : off ? howMany(off, L"thing is on another PC and wasn't looked for.", L"things are on another PC and weren't looked for.") : L"Everything it points to was found."; say(t, R(20, y, W - 40, 22), n ? C::text : C::muted); y += 28; if (n || off) list(20, y, W - 40, H - 100 - y, false);
        say(L"This replaces what you have now. Your current settings are backed up first, and it can be undone.", R(20, H - 88, W - 40, 20), C::muted, f12.Get()); if (button(L"Cancel", R(W - 276, H - 48, 100, 32))) { close(); return; } if (button(L"Use This Setup", R(W - 168, H - 48, 148, 32), false, parts != 0) && parts) { go = true; close(); }
    }
};

struct TickList { std::vector<Str> name, sub; std::vector<bool> on; float at = 0; int cur = -1; };
static int tickRows(Win& w, TickList& l, float x, float y, float wd, float vh, bool pick) {      // returns the row clicked; its box ticks, the rest of the row chooses it when pick is set
    const float rh = 44; float most = std::max(0.f, l.name.size() * rh - vh); if (w.wheel && w.my > y && w.my < y + vh) l.at -= w.wheel * .6f; l.at = std::min(most, std::max(0.f, l.at)); int hit = -1; w.t->PushAxisAlignedClip(Win::R(x - 4, y - 4, wd + 8, vh + 8), D2D1_ANTIALIAS_MODE_ALIASED);
    for (int i = 0; i < (int)l.name.size(); i++) {
        float yy = y + i * rh - l.at; if (yy < y - rh || yy > y + vh) continue; auto r = Win::R(x, std::max(y, yy), wd - 10, std::min(y + vh, yy + rh - 4) - std::max(y, yy)); auto full = Win::R(x, yy, wd - 10, rh - 4); auto tick = Win::R(x + 12, yy + 11, 18, 18); w.box(full, pick && l.cur == i ? 0x3A3A35 : w.in(r) ? 0x2A2A27 : C::panel);
        bool g = w.hit(r); w.box(tick, l.on[i] ? C::accent : 0x161615, 4); if (!l.on[i]) w.frame(tick, 0x6A6A63, 4, 1.5f); else { auto* b = w.c(C::ink); w.t->DrawLine({ x + 16, yy + 20 }, { x + 20, yy + 24.5f }, b, 2); w.t->DrawLine({ x + 20, yy + 24.5f }, { x + 26, yy + 16 }, b, 2); }
        w.say(l.name[i], Win::R(x + 42, yy + 2, wd - 66, 20)); w.say(l.sub[i], Win::R(x + 42, yy + 20, wd - 66, 17), C::muted, w.f12.Get()); if (g) { hit = i; if (!pick || w.mx < x + 40 || w.showFocus) l.on[i] = !l.on[i]; }
    }
    w.t->PopAxisAlignedClip(); if (most > 0) { float th = std::max(24.f, vh * vh / (l.name.size() * rh)); w.box(Win::R(x + wd - 5, y + l.at / most * (vh - th), 4, th), 0x5A5A53, 2); } return hit;
}

struct SetupExportBox : Win {
    TickList l; bool icons = true, go = false; Str err;
    void draw() override {
        say(L"What To Export", R(20, 14, 300, 22), C::accent, f13b.Get()); float vh = H - 296; if (tickRows(*this, l, 20, 42, W - 40, vh, false) >= 0) err.clear(); float y = 42 + vh + 10; toggle(L"Include The Icons In Use", L"The pictures of icons you chose or imported. Windows' own are on every PC", 12, y, W - 24, icons); y += 54;
        box(R(20, y, W - 40, 92), C::panel, 8); say(L"The file includes the names and locations of your shortcuts and fences, such as folders, documents and other PCs. Keep that in mind if you share it. Startup, update choices and backup folders aren't in it.", R(34, y + 11, W - 68, 74), C::text, 0, 0, true);
        if (!err.empty()) say(err, R(20, H - 48, W - 270, 32), C::bad); if (button(L"Cancel", R(W - 236, H - 48, 100, 32))) { close(); return; } if (button(L"Export\u2026", R(W - 128, H - 48, 108, 32), false, true)) { for (bool b : l.on) if (b) go = true; if (go) close(); else err = L"Choose at least one."; }
    }
};

struct SetupImportBox : ThingWin {
    SetupFile f; TickList l; Str file; int go = 0; bool all = true; std::vector<Str> hosts; int admins = 0; Str err;
    void pick(int i) {
        l.cur = i; auto& s = f.v[i]; auto v = setupThings(s); for (auto& k : s.c.themes) v.push_back({ k.name, L"Glass saved under a name", 5, 1 }); admins = 0; for (auto* k : allItems(s.c)) if (k->admin) admins++; hosts = setupHosts(v); look(v);
    }
    LRESULT extra(UINT m, WPARAM w, LPARAM p, bool& d) override { LRESULT r = ThingWin::extra(m, w, p, d); if (d) for (auto& t : things) if (t.kind == 2) for (auto& s : f.sets) if (s.name == t.name) { t.state = 1; t.path = L"Comes with the file"; } return r; }
    void draw() override {
        say(PathFindFileName(file.c_str()), R(20, 10, W - 40, 28), C::text, f20.Get()); say(L"Made " + f.made + L" with StormDock " + f.version, R(20, 38, W - 40, 20), C::muted, f12.Get()); say(L"What To Bring In", R(20, 66, 300, 22), C::accent, f13b.Get()); float vh = std::min(136.f, l.name.size() * 44.f); int c = tickRows(*this, l, 20, 92, W - 40, vh, true); if (c >= 0) { err.clear(); if (c != l.cur) pick(c); } float y = 92 + vh + 12;
        int n = lost(); say(L"Inside " + quoted(f.v[l.cur].name), R(20, y, W - 330, 28), C::accent, f13b.Get()); int r = choice(W - 300, y, 280, { L"Everything", L"Not Found (" + (looking ? Str(L"\u2026") : std::to_wstring(n)) + L")" }, all ? 0 : 1, 28); if (r >= 0) { all = r == 0; at = 0; } y += 36;
        Str w; if (!hosts.empty()) { w = L"Some of these are on other PCs: "; for (size_t i = 0; i < hosts.size() && i < 6; i++) w += (i ? L", " : L"") + hosts[i]; if (hosts.size() > 6) w += L" and more"; w += L". StormDock hasn't contacted them, but will once you use this setup. Go on only if you know them."; } if (admins) w += (w.empty() ? L"" : L"\n") + howMany(admins, L"shortcut runs as administrator.", L"shortcuts run as administrator."); float wh = w.empty() ? 0.f : hosts.empty() ? 34.f : admins ? 66.f : 50.f, foot = H - 92 - (wh ? wh + 8 : 0); list(20, y, W - 40, foot - y, all); if (wh) { box(R(20, foot + 8, W - 40, wh), C::panel, 8); say(w, R(32, foot + 14, W - 64, wh - 8), C::text, f12.Get(), 0, true); }
        int on = 0, own = 0, any = 0; for (size_t i = 0; i < l.on.size(); i++) { bool o = (f.v[i].parts & SP_ALL) != 0; any += o; if (l.on[i]) { on++; own += o; } } say(any ? L"Nothing is changed until you use a setup. What isn't found here is kept, not left out." : L"Your dock and fences stay as they are until you choose one of these themes.", R(20, H - 80, W - 40, 20), C::muted, f12.Get());
        if (!err.empty()) say(err, R(20, H - 48, 180, 32), C::bad); if (button(L"Cancel", R(W - (own == 1 ? 414 : 258), H - 48, 90, 32))) { close(); return; } bool add = button(L"Add To Mine", R(W - (own == 1 ? 316 : 160), H - 48, 140, 32), false, own != 1), use = own == 1 && button(L"Add And Use\u2026", R(W - 168, H - 48, 148, 32), false, true); if (add || use) { if (!on) err = L"Choose at least one."; else { go = use ? 2 : 1; close(); } }
    }
};

// ---- what the page and the menu do ----
static struct { Str text; int undo = 0; UINT mark = 0; } setupSaid;       // the line under the list. undo: 1 the settings, 2 the saved setups
static void setupNote(const Str& t, int undo) { setupSaid.text = t; setupSaid.undo = undo; setupSaid.mark = undoMark(); }
static void setupSaveAs(HWND o, const Str& name = L"") {
    SetupSaveBox b; Str n; b.list = setupList(n); b.can = setupPartsNow(); b.parts = b.can; b.name = name; b.open(L"Save Settings As", 560, 372, o); b.add(name.empty() ? setupFreeName(L"My Setup") : name); b.show(); SetFocus(b.ed[0]); SendMessage(b.ed[0], EM_SETSEL, 0, -1); modal(b, &b); if (b.ok) setupNote(quoted(b.out.name) + L" was saved.", 0);
}
static void setupRecall(HWND o, const SavedSetup& s) {
    SetupUseBox b; b.s = s; b.parts = s.parts & SP_ALL; b.reach = !s.imported; b.open(L"Use A Saved Setup", 600, 600, o); b.look(setupThings(s)); b.show(); modal(b); if (!b.go) return; setupUse(o, s, b.parts); setupNote(quoted(s.name) + L" is in use now.", 1);
}
static bool saveWhere(HWND o, const Str& name, Str& to) {
    ComPtr<IFileSaveDialog> d; if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return false; COMDLG_FILTERSPEC f[] = { { L"StormDock Setups", L"*.stormdock" } }; d->SetFileTypes(1, f); d->SetDefaultExtension(L"stormdock"); d->SetFileName(name.c_str()); d->SetTitle(L"Export StormDock Setups"); ComPtr<IShellItem> i; PWSTR p = 0; if (FAILED(d->Show(o)) || FAILED(d->GetResult(&i)) || FAILED(i->GetDisplayName(SIGDN_FILESYSPATH, &p))) return false; to = p; CoTaskMemFree(p); return true;
}
static void setupSend(HWND o, const std::vector<SavedSetup>& list) {
    SetupExportBox b; std::vector<SavedSetup> v; SavedSetup now; now.name = L"Current Settings"; now.when = setupNow(); now.parts = setupPartsNow(); now.c = cfg; v.push_back(now); for (auto& s : list) if (!s.damaged) v.push_back(s); if (!cfg.themes.empty()) { SavedSetup t; t.name = L"My Themes"; t.when = now.when; t.parts = SP_THEMES; t.c.themes = cfg.themes; v.push_back(t); }
    for (auto& s : v) { bool th = s.parts == SP_THEMES, first = &s == &v[0]; b.l.name.push_back(first ? L"What You're Using Now" : th ? L"Your Own Themes" : s.name); Str sub; if (th) for (auto& k : s.c.themes) sub += (sub.empty() ? L"" : L", ") + k.name; else { for (int i = 0; i < 4; i++) if (s.parts & SETUP_PART[i]) sub += (sub.empty() ? L"" : L", ") + Str(SETUP_NAME[i]); if (!first) sub = s.when + L"   " + sub; } b.l.sub.push_back(sub); b.l.on.push_back(first ? list.empty() : !th); }
    b.open(L"Export Setups", 560, 520, o); b.show(); modal(b); if (!b.go) return; std::vector<SavedSetup> out; for (size_t i = 0; i < v.size(); i++) if (b.l.on[i]) out.push_back(v[i]); Str n = out.size() == 1 ? out[0].name : L"StormDock Setups", to, rep; for (auto& c : n) if (wcschr(L"\\/:*?\"<>|", c)) c = L'-'; if (!saveWhere(o, n, to)) return;
    bool ok = false, icons = b.icons; whileBusy(o, L"Collecting the setups and their icons\u2026", [&] { ok = setupExport(to, out, icons, rep); }); int a = ask(o, ok ? L"Setups Exported" : L"Nothing Was Exported", rep, ok ? std::vector<Str>{ L"OK", L"Open Folder" } : std::vector<Str>{ L"OK" }, !ok); if (a == 1) if (PIDLIST_ABSOLUTE d = ILCreateFromPath(to.c_str())) { SHOpenFolderAndSelectItems(d, 0, 0, 0); ILFree(d); }
}
static void setupBring(HWND o) {
    Str name; for (;;) {
        auto p = pickFiles(o, L"Import StormDock Setups", false, false, L"StormDock Setups\0*.stormdock\0All Files\0*.*\0"); if (p.empty()) return; SetupImportBox b; Str why; bool ok = false; whileBusy(o, L"Checking the file\u2026", [&] { ok = setupOpen(p[0], b.f, why); }); if (!ok) { if (ask(o, L"That File Can't Be Used", why + L"\n\n" + p[0], { L"Choose Another File\u2026", L"Close" }, true) != 0) return; continue; }
        b.file = p[0]; b.reach = false; for (auto& s : b.f.v) { Str sub; if (s.parts & SP_THEMES) sub = howMany((int)s.c.themes.size(), L"theme", L"themes") + L", added to Settings \u203A Themes"; else { for (int i = 0; i < 4; i++) if (s.parts & SETUP_PART[i]) sub += (sub.empty() ? L"" : L", ") + Str(SETUP_NAME[i]); Str n = setupFreeName(s.name); if (n != s.name) sub = L"You have one of this name, so it's added as " + quoted(n); } b.l.name.push_back(s.name); b.l.sub.push_back(sub); b.l.on.push_back(true); }
        b.open(L"Import Setups", 640, 640, o); b.pick(0); b.show(); modal(b); if (!b.go) return; std::vector<SavedSetup> made; std::vector<OwnTheme> th; Str err; SetCursor(LoadCursor(0, IDC_WAIT)); ok = setupImport(b.f, b.l.on, made, th, err); SetCursor(LoadCursor(0, IDC_ARROW));
        if (!th.empty()) { size_t was = cfg.themes.size(); Config t; t.themes = th; rememberForUndo(); setupTake(cfg, t, SP_THEMES); if (cfg.themes.size() != was) changed(); } Str said = made.empty() ? L"" : made.size() == 1 ? quoted(made[0].name) + L" was added." : howMany((int)made.size(), L"setup was", L"setups were") + L" added."; if (!th.empty()) said += (said.empty() ? L"" : L" ") + howMany((int)th.size(), L"theme is", L"themes are") + L" in Settings \u203A Themes."; setupNote(said, 0);
        if (!err.empty()) ask(o, ok ? L"Brought In, With A Problem" : L"Not Everything Was Brought In", err, { L"OK" }, true); if (ok && b.go == 2 && made.size() == 1) setupRecall(o, made[0]); return;
    }
}

// ---- themes of the person's own ----
static bool themeSave(HWND o, bool fences, Str name, int dock) {       // from the fences' glass, or from a dock's
    auto* from = dockBy(dock); if (!fences && !from) return false; Glass g = fences ? cfg.fenceGlass : from->glass; for (;;) {
        if (!askName(o, L"Save As A Theme", L"Keeps this glass: its colour, transparency, blur, shine, border and the rest. It joins the others in Settings \u203A Themes.", name, [](const Str& s) -> Str { Str n = setupNameWrong(s); if (!n.empty()) return n; for (int i = 0; i < glassThemeCount; i++) if (!_wcsicmp(glassThemes[i].name, s.c_str())) return L"StormDock has a theme of that name. Choose another."; return L""; })) return false;
        OwnTheme* t = 0; for (auto& k : cfg.themes) if (!_wcsicmp(k.name.c_str(), name.c_str())) t = &k; if (t) { int c = ask(o, L"Replace " + quoted(t->name) + L"?", L"You have a theme of that name already. Everything using it changes to the new look. Undo Last Change brings the old one back.", { L"Replace It", L"Choose Another Name" }); if (c < 0) return false; if (c) continue; }
        if (!t) { int top = OWN_THEME - 1; for (auto& k : cfg.themes) top = std::max(top, k.id); cfg.themes.push_back({ top + 1, name, g }); t = &cfg.themes.back(); } g.preset = t->id; t->g = g; for (auto& d : cfg.docks) if (d.glass.preset == t->id || !fences && d.id == dock) d.glass = g; if (cfg.fenceGlass.preset == t->id || fences) cfg.fenceGlass = g; commit(); return true;
    }
}
static void themeMenu(HWND o, int id) {
    HMENU m = CreatePopupMenu(); AppendMenu(m, 0, 1, L"Rename\u2026"); AppendMenu(m, 0, 2, L"Delete\u2026"); POINT p; GetCursorPos(&p); int c = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, o, 0); DestroyMenu(m); size_t i = 0; while (i < cfg.themes.size() && cfg.themes[i].id != id) i++; if (!c || i == cfg.themes.size()) return; Str n = cfg.themes[i].name;
    if (c == 1) { if (askName(o, L"Rename Theme", L"What should it be called?", n, [id](const Str& s) -> Str { Str w = setupNameWrong(s); if (!w.empty()) return w; for (int k = 0; k < glassThemeCount; k++) if (!_wcsicmp(glassThemes[k].name, s.c_str())) return L"StormDock has a theme of that name. Choose another."; for (auto& k : cfg.themes) if (k.id != id && !_wcsicmp(k.name.c_str(), s.c_str())) return L"You have another theme of that name."; return L""; })) { cfg.themes[i].name = n; commit(); } return; }
    int own = 0; for (auto& f : cfg.fence) if (f.theme == id) own++; if (ask(o, L"Delete " + quoted(n) + L"?", (own ? howMany(own, L"fence was given this theme by itself, and goes", L"fences were given this theme by themselves, and go") + L" back to the look for all fences. " : Str(L"Docks and fences keep how they look now. ")) + L"Undo Last Change, in the dock's right-click menu, brings it back.", { L"Delete", L"Cancel" }) != 0) return;
    cfg.themes.erase(cfg.themes.begin() + i); for (auto& f : cfg.fence) if (f.theme == id) f.theme = -1; for (auto& l : cfg.layouts) for (auto& f : l.fences) if (f.theme == id) f.theme = -1; if (cfg.fenceGlass.preset == id) cfg.fenceGlass.preset = 2; for (auto& d : cfg.docks) if (d.glass.preset == id) d.glass.preset = 2; commit();
}
