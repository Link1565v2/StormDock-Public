// The windows for bringing icons in and for clearing doubles, and the loader that draws icons without holding a window up. Part of ui.cpp.
#pragma once
#include "iconsets.h"
Str lower(Str);
bool ownFolderIcon(const Str& dir, Str& spec);          // icons.cpp

// Slow work off to one side. What it gives back runs on the window's own thread, and only while that window is still there.
static void later(HWND to, std::function<std::function<void()>()> f) { background([to, f] { auto* g = new std::function<void()>(f()); if (!*g || !PostMessage(to, WM_UI_RUN, 0, (LPARAM)g)) delete g; }); }
static Str many(int n) { Str s = std::to_wstring(n); for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert(i, 1, L','); return s; }
static Str manyOf(int n, const wchar_t* one, const wchar_t* more) { return many(n) + L" " + (n == 1 ? one : more); }

struct PicLoader {              // pictures read by a few threads, those on screen first
    struct Got { Str key; Pix p; int n = 0; }; struct Shared { std::mutex m; HWND to = 0; std::function<void(Got&)> make; std::vector<Str> want; std::set<Str> busy; std::vector<Got> ready; int threads = 0; bool posted = false; }; std::shared_ptr<Shared> s; std::function<void(Got&)> take;
    void begin(HWND to, std::function<void(Got&)> make, std::function<void(Got&)> t) { end(); s = std::make_shared<Shared>(); s->to = to; s->make = make; take = t; }
    void end() { if (s) { std::lock_guard<std::mutex> l(s->m); s->want.clear(); s->to = 0; } s.reset(); }
    void need(std::vector<Str> keys) {      // what the window shows now: anything else still waiting is forgotten
        if (!s) return; std::lock_guard<std::mutex> l(s->m); keys.erase(std::remove_if(keys.begin(), keys.end(), [&](const Str& k) { return s->busy.count(k) > 0; }), keys.end()); std::reverse(keys.begin(), keys.end()); s->want.swap(keys);
        for (int n = std::min((int)s->want.size(), 3); s->threads < n; s->threads++) { auto p = s; auto* me = this; background([p, me] {
            for (;;) {
                Got g; { std::lock_guard<std::mutex> l(p->m); if (p->want.empty()) { p->threads--; return; } g.key = p->want.back(); p->want.pop_back(); p->busy.insert(g.key); } p->make(g);
                std::lock_guard<std::mutex> l(p->m); p->ready.push_back(std::move(g)); if (p->posted || !p->to) continue; auto* f = new std::function<void()>([p, me] { std::vector<Got> v; { std::lock_guard<std::mutex> l(p->m); v.swap(p->ready); p->posted = false; } if (me->s != p) return; for (auto& g : v) { me->take(g); std::lock_guard<std::mutex> l(p->m); p->busy.erase(g.key); } }); if (PostMessage(p->to, WM_UI_RUN, 0, (LPARAM)f)) p->posted = true; else delete f;
            } }); }
    }
};

struct IconBox : Boxes {        // what the two windows share
    std::shared_ptr<IconWork> w = std::make_shared<IconWork>(); std::function<void()> then; float at = 0; bool quitting() { return !IsWindow(hMain); }
    void tick() { SetTimer(h, 1, 100, 0); }
    void progress(const Str& title, const Str& what, bool counted) {
        say(title, R(24, 22, W - 48, 30), C::text, f20.Get()); int d = w->done, n = w->total; auto b = R(24, 70, W - 48, 10); box(b, 0x4A4A44, 5); if (counted && n > 0) { float f = std::min(1.f, (float)d / n); if (f > .01f) box(R(24, 70, (W - 48) * f, 10), C::accent, 5); } else { float p = (GetTickCount() % 1600) / 1600.f, l = (W - 48) * .25f, x0 = 24 + p * (W - 48 + l) - l; box({ std::max(24.f, x0), 70, std::min(W - 24, x0 + l), 80 }, C::accent, 5); }
        say(what, R(24, 88, W - 48, 22)); say(w->where(), R(24, 110, W - 48, 20), C::muted, f12.Get());
    }
    float scrolling(float x, float y, float wd, float vh, float full) { float most = std::max(0.f, full - vh); if (wheel && my > y && my < y + vh) at -= wheel * .6f; if (key == VK_NEXT) at += vh; if (key == VK_PRIOR) at -= vh; if (key == VK_HOME) at = 0; if (key == VK_END) at = most; at = std::min(most, std::max(0.f, at)); if (most > 0) { float th = std::max(24.f, vh * vh / full); box(R(x + wd - 8, y + at / most * (vh - th), 4, th), 0x5A5A53, 2); } return at; }
};

struct ImportBox : IconBox {
    enum { LOOK, CHOOSE, COPY, STOPPED, UNDO, DONE }; int stage = LOOK; std::vector<Str> paths; bool folder = false, each = true, skip = true, list = false, view = false; int loose = 0, places = 0; std::shared_ptr<IconImport> plan = std::make_shared<IconImport>(); std::shared_ptr<IconImported> res; Str first, err;
    void start() {
        add(first); ShowWindow(ed[0], SW_HIDE); tick(); auto work = w; auto p = paths; later(h, [this, work, p] { auto f = std::make_shared<FoundIcons>(iconScan(p, *work)); return std::function<void()>([this, f] {
            plan->found = *f; for (auto& d : f->dirs) if (!d.files.empty()) { places++; if (d.rel.empty()) loose = (int)d.files.size(); } each = places > 1; KillTimer(h, 1); stage = CHOOSE; if (f->files) { ShowWindow(ed[0], SW_SHOW); redraw(); UpdateWindow(h); SetFocus(ed[0]); SendMessage(ed[0], EM_SETSEL, 0, 0); SendMessage(ed[0], EM_SETSEL, 0, -1); } redraw(); }); });
    }
    void okKey() override {
        if (stage == DONE) { close(); return; } if (stage != CHOOSE || !plan->found.files) return; Str n = val(0); while (!n.empty() && (iswspace(n.back()) || n.back() == L'.')) n.pop_back(); while (!n.empty() && iswspace(n[0])) n.erase(0, 1); if (n.empty() || n.find_first_of(L"\\/:*?\"<>|") != Str::npos) { err = n.empty() ? L"Enter a name first." : L"A name can't have any of these in it: \\ / : * ? \" < > |"; redraw(); SetFocus(ed[0]); return; }
        plan->name = n; plan->each = each && places > 1; plan->doubles = !skip; stage = COPY; ShowWindow(ed[0], SW_HIDE); SetFocus(h); tick(); auto work = w; auto p = plan; later(h, [this, work, p] { auto r = std::make_shared<IconImported>(iconImport(*p, *work)); return std::function<void()>([this, r] {
            res = r; if (then) then(); if (r->stopped && !r->added || r->stopped && quitting()) { stage = STOPPED; close(); return; } KillTimer(h, 1); stage = r->stopped ? STOPPED : DONE; redraw(); }); }); redraw();
    }
    LRESULT extra(UINT m, WPARAM p, LPARAM l, bool& d) override {
        if (m == WM_TIMER) { redraw(); d = true; return 0; } if (m == WM_CLOSE) { if (stage == LOOK) w->cancel(); else if (stage == COPY) { w->cancel(); redraw(); d = true; } else if (stage == UNDO) d = true; } return d ? 0 : Boxes::extra(m, p, l, d);
    }
    void draw() override {
        auto foot = [&](const wchar_t* a, const wchar_t* b, float bw = 120) { int r = 0; if (a && button(a, R(W - bw - 24, H - 50, bw, 32), false, true)) r = 1; if (b && button(b, R(W - 24 - (a ? bw + 8 : 0) - 120, H - 50, 120, 32))) r = 2; return r; };
        if (stage == LOOK) { progress(L"Looking For Icons\u2026", manyOf(w->done, L"icon found so far", L"icons found so far"), false); if (foot(0, L"Cancel")) close(); return; }
        if (stage == CHOOSE) {
            auto& f = plan->found; Str n = PathFindFileName(f.root.c_str()); if (!f.files) { say(L"No Icons Were Found There", R(24, 22, W - 48, 30), C::text, f20.Get()); say(f.unread ? L"Windows wouldn't let StormDock look in there. Check that the folder still opens in File Explorer." : L"StormDock can use .ico files, pictures, and .dll or .exe files that hold icons.", R(24, 62, W - 48, 60), C::muted, 0, 0, true); if (foot(L"OK", 0)) close(); return; }
            say(manyOf(f.files, L"Icon File", L"Icon Files") + (places > 1 ? L" In " + many(places) + L" Folders" : L""), R(24, 18, W - 48, 30), C::text, f20.Get()); float y = 56;
            if (places > 1) { int r = choice(24, y, W - 48, { L"One Set For Each Folder", L"One Big Set" }, each ? 0 : 1); if (r >= 0) each = r == 0; y += 40; Str t = !each ? L"Everything goes in together, so you won't see which folder an icon came from." : loose ? manyOf(loose, L"icon is", L"icons are") + L" in " + quoted(n) + L" itself, not in a subfolder. You'll find " + (loose == 1 ? L"it" : L"them") + L" under Main Folder, at the top of the list." : L"Each subfolder stays separate, so you can look through one at a time."; say(t, R(32, y, W - 64, 36), C::muted, f12.Get(), 0, true); y += 44; }
            say(each && places > 1 ? L"Folder Name" : L"Set Name", R(32, y, 200, 20)); y += 24; put(0, 24, y, W - 48); y += 38; if (!err.empty()) say(err, R(32, y, W - 64, 20), C::bad, f12.Get()); y += 26; toggle(L"Skip Doubles", L"An icon you already have isn't added again, even under another name", 24, y, W - 48, skip);
            if (f.unread) say(manyOf(f.unread, L"folder", L"folders") + L" couldn't be opened.", R(32, H - 48, 240, 28), C::bad, f12.Get()); int r = foot(L"Import", L"Cancel"); if (r == 1) okKey(); else if (r == 2) close(); return;
        }
        if (stage == COPY) { progress(w->stop ? L"Stopping\u2026" : L"Importing Icons\u2026", many(w->done) + L" of " + many(w->total), true); if (!w->stop && foot(0, L"Cancel")) { w->cancel(); again = true; } return; }
        if (stage == UNDO) { progress(L"Taking Them Away\u2026", many(w->done) + L" of " + many(w->total), true); return; }
        auto& r = *res; if (stage == STOPPED) {
            say(r.full ? L"The Drive Is Full" : L"Importing Was Stopped", R(24, 22, W - 48, 30), C::text, f20.Get()); say(manyOf(r.added, L"icon was", L"icons were") + L" already copied. You can keep " + (r.added == 1 ? L"it" : L"them") + L", and import the same folder again later to get the rest without doubling any up. Or take " + (r.added == 1 ? L"it" : L"them") + L" away again, which leaves StormDock as it was before.", R(24, 62, W - 48, 80), C::muted, 0, 0, true);
            int b = foot(L"Keep Them", 0); if (button(L"Take Them Away", R(W - 24 - 128 - 140, H - 50, 140, 32))) b = 2; if (b == 1) close(); else if (b == 2) { stage = UNDO; tick(); auto work = w; auto q = res; later(h, [this, work, q] { iconImportUndo(*q, *work); return std::function<void()>([this] { if (then) then(); stage = STOPPED; close(); }); }); again = true; } return;
        }
        int sets = 0; { std::set<Str> s; Str root = iconSetDir(L""); for (auto& m : r.made) s.insert(m.substr(root.size(), m.find(L'\\', root.size()) - root.size())); sets = (int)s.size(); }
        say(r.added ? L"Icons Imported" : !r.skipped.empty() ? L"You Already Have These" : L"Nothing Was Imported", R(24, 18, W - 48, 30), C::text, f20.Get()); float y = 54; auto line = [&](const Str& s, UINT32 v = C::text) { say(s, R(24, y, W - 48, 22), v); y += 23; };
        if (r.added) line(manyOf(r.added, L"icon file was", L"icon files were") + L" added, in " + manyOf(sets, L"set", L"sets") + L"."); if (!r.skipped.empty()) line(manyOf((int)r.skipped.size(), L"was a double, so it was skipped.", L"were doubles, so they were skipped.")); if (!r.badFiles.empty()) line(manyOf((int)r.badFiles.size(), L"couldn't be read as an icon, so it was left out.", L"couldn't be read as icons, so they were left out."), C::bad); if (r.empty) line(manyOf(r.empty, L"file held no icons.", L"files held no icons."), C::muted); if (plan->found.unread) line(manyOf(plan->found.unread, L"folder", L"folders") + L" couldn't be opened.", C::bad);
        if (r.doubled) line(manyOf(r.doubled, L"exact copy was", L"exact copies were") + L" kept, as sets for Windows' own icons need every one.", C::muted);
        size_t n = r.skipped.size() + r.badFiles.size(); if (n && button(list ? L"Hide The List" : r.skipped.empty() ? L"See What Was Left Out" : L"See What Was Skipped", R(24, H - 50, 180, 32))) { list = !list; at = 0; RECT q; GetWindowRect(h, &q); MONITORINFO mi{ sizeof mi }; GetMonitorInfo(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &mi); int more = (int)(260 * k), ht = q.bottom - q.top + (list ? more : -more), top = list ? std::max((int)mi.rcWork.top, std::min((int)q.top, (int)mi.rcWork.bottom - ht)) : q.top; SetWindowPos(h, 0, q.left, top, q.right - q.left, std::min(ht, (int)(mi.rcWork.bottom - mi.rcWork.top)), SWP_NOZORDER); return; }
        if (list) { y += 6; float vh = H - y - 64; box(R(24, y, W - 48, vh), C::panel, 8); const float rh = 40; float a = scrolling(24, y + 6, W - 48, vh - 12, n * rh); t->PushAxisAlignedClip(R(24, y + 4, W - 60, vh - 8), D2D1_ANTIALIAS_MODE_ALIASED); size_t root = plan->found.root.size() + 1, sr = iconSetDir(L"").size(); for (size_t i = (size_t)(a / rh); i < n && i * rh - a < vh; i++) { float yy = y + 6 + i * rh - a; bool bad = i < r.badFiles.size(); const Str& f = bad ? r.badFiles[i] : r.skipped[i - r.badFiles.size()].first; say(f.size() > root ? f.substr(root) : f, R(38, yy, W - 90, 20)); Str o; if (!bad) { o = r.skipped[i - r.badFiles.size()].second.substr(sr); size_t c = o.find(L'\\'); if (c != Str::npos) o.replace(c, 1, L" \u203A "); } say(bad ? Str(L"Couldn't be read as an icon") : L"The same as " + o, R(38, yy + 18, W - 90, 18), bad ? C::bad : C::muted, f12.Get()); } t->PopAxisAlignedClip(); }
        int b = foot(r.show.empty() ? 0 : L"View Icons", L"Close"); if (b == 1) { view = true; close(); } else if (b == 2) close();
    }
};

// done: the sets changed, and the one to show, if any
static void importIcons(HWND o, bool folder, std::function<void(const Str&)> done) {
    ImportBox b; b.folder = folder; b.paths = folder ? pickFiles(o, L"Choose A Folder Of Icons", true, false) : pickFiles(o, L"Choose Icons Or .dll Files", false, true, L"Icons And Libraries\0*.ico;*.dll;*.exe;*.icl;*.mun;*.cpl;*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.webp\0All Files\0*.*\0"); if (b.paths.empty()) return;
    Str base = b.paths[0]; if (!folder && b.paths.size() > 1) base = base.substr(0, base.rfind(L'\\')); while (!base.empty() && base.back() == L'\\') base.pop_back(); b.first = cleanName(PathFindFileName(base.c_str())); if (b.first.empty() || b.first.find(L'-') == 1 && b.first.size() == 2) b.first = L"My Icons";
    b.open(L"Import Icons", 560, 330, o); b.start(); b.show(); modal(b, &b); if (b.res) done(b.view ? b.res->show : Str());
}
static void importIconsMenu(HWND o, std::function<void(const Str&)> done) { HMENU m = CreatePopupMenu(); AppendMenu(m, 0, 1, L"Files (.ico, .dll, .exe, Pictures)\u2026"); AppendMenu(m, 0, 2, L"A Whole Folder\u2026"); POINT p; GetCursorPos(&p); int c = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, o, 0); DestroyMenu(m); if (c) importIcons(o, c == 2, done); }

struct DoublesBox : IconBox {
    enum { LOOK, LIST, CHECK, BIN, DONE }; int stage = LOOK; IconDoubles d; PicLoader load; std::map<Str, ComPtr<ID2D1Bitmap>> pics; Str told, title; bool bad = false; int moved = 0, went = 0, wanted = 0; std::vector<float> tops; float full = 0;
    static const int SH = 56, LH = 24;
    void start() {
        tick(); Str n; IconUse use = iconUse(cfg, setupList(n)); Str style = cfg.iconStyle; std::vector<Str> dirs; for (auto* i : allItems(cfg)) if (i->type == IT_SHORTCUT) dirs.push_back(i->target); for (auto& f : cfg.fence) dirs.push_back(f.folder); auto work = w;
        load.begin(h, [](PicLoader::Got& g) { loadIconFile(g.key, 64, g.p); }, [this](PicLoader::Got& g) { ComPtr<ID2D1Bitmap> m; if (g.p.w && t) t->CreateBitmap(D2D1::SizeU(g.p.w, g.p.h), g.p.px.data(), g.p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); pics[g.key] = m; redraw(); });
        later(h, [this, use, style, dirs, work]() mutable { for (auto& p : dirs) { Str f = expand(p), own; if (f.size() > 2 && f[1] == L':' && netHost(f).empty() && PathIsDirectory(f.c_str()) && ownFolderIcon(f, own)) use.files.insert(L"*" + lower(isPicture(own) ? own : own.substr(0, own.rfind(L',')))); }
            auto r = std::make_shared<IconDoubles>(iconFindDoubles(use, style, *work)); return std::function<void()>([this, r] { if (r->stopped) return; KillTimer(h, 1); d = *r; stage = LIST; measure(); if (d.groups.empty() && d.sets.empty()) { stage = DONE; title = L"No Doubles To Clear"; told = manyOf(d.files, L"icon file was", L"icon files were") + L" compared." + (d.held ? L" " + manyOf(d.held, L"exact copy stays, as a set for Windows' own icons needs it.", L"exact copies stay, as sets for Windows' own icons need them.") : L""); } redraw(); }); });
    }
    void measure() { tops.clear(); full = 0; for (size_t i = 0; i < d.sets.size(); i++) { tops.push_back(full); full += SH; } for (auto& g : d.groups) { tops.push_back(full); full += std::max(56.f, g.v.size() * (float)LH + 10); } }
    int count() { int n = 0; for (auto& s : d.sets) if (s.on) n += (int)s.files.size(); for (auto& g : d.groups) if (g.on) for (int i = 0; i < (int)g.v.size(); i++) if (i != g.keep && !g.v[i].held) n++; return n; }
    void failed(const Str& s) { stage = DONE; bad = true; title = L"Nothing Was Removed"; told = s; if (then) then(); if (quitting()) close(); redraw(); }
    void clear() {
        stage = CHECK; wanted = count(); w = std::make_shared<IconWork>(); tick(); auto work = w; auto c = d; later(h, [this, work, c] { auto m = std::make_shared<IconMoves>(iconCheckMoves(c, *work)); return std::function<void()>([this, m, work] {
            if (work->stop) { KillTimer(h, 1); if (quitting()) { stage = LIST; close(); return; } stage = LIST; redraw(); return; } KillTimer(h, 1); if (m->files.empty()) { failed(L"The files have changed since they were compared. Look for doubles again."); return; }
            // Everything that uses one of them goes over to the copy that stays before any of them go
            if (!iconMovesKeep(*m)) { failed(L"StormDock couldn't write to its Icon Sets folder. Check that the drive isn't full."); return; } Str n, e; for (auto& s : setupList(n)) if (!s.damaged && iconsFollow(s.c, m.get()) ) { moved++; if (!setupWrite(s, e)) { failed(L"The saved setup " + quoted(s.name) + L" uses one of them and couldn't be changed. " + e); return; } } if (iconsFollow(cfg, m.get())) { moved++; changed(); dockReloadIcons(); }
            stage = BIN; tick(); auto bin = std::make_shared<IconWork>(); w = bin; later(h, [this, m, bin] { int n = iconDiscard(*m, *bin); return std::function<void()>([this, n] { KillTimer(h, 1); went = n; stage = DONE; if (iconsFollow(cfg)) { changed(); dockReloadIcons(); }       // something was given one of them meanwhile
                title = manyOf(n, L"Double Cleared", L"Doubles Cleared"); told = Str(n == 1 ? L"It's" : L"They're") + L" in the Recycle Bin, and one copy of each icon stays in StormDock. Your own folders weren't touched."; if (moved) told += L" Whatever was using one now uses the copy that stays."; if (n < wanted) { told += L"\n\n" + manyOf(wanted - n, L"was left where it is.", L"were left where they are."); } if (then) then(); if (quitting()) close(); redraw(); }); }); redraw(); }); }); redraw();
    }
    LRESULT extra(UINT m, WPARAM p, LPARAM l, bool& q) override { if (m == WM_TIMER) { redraw(); q = true; return 0; } if (m == WM_CLOSE) { if (stage == LOOK) w->cancel(); else if (stage == CHECK || stage == BIN) { w->cancel(); redraw(); q = true; } } return q ? 0 : Boxes::extra(m, p, l, q); }
    void closed() override { load.end(); pics.clear(); Boxes::closed(); }
    void tick_(float x, float y, bool on) { auto r = R(x, y, 18, 18); box(r, on ? C::accent : C::raised, 4); if (!on) frame(r, C::muted, 4); else { t->DrawLine({ x + 4, y + 9 }, { x + 8, y + 13 }, c(C::ink), 2); t->DrawLine({ x + 8, y + 13 }, { x + 14, y + 5 }, c(C::ink), 2); } }
    void draw() override {
        if (stage == LOOK) { progress(L"Comparing Your Icons\u2026", w->total ? many(w->done) + L" of " + many(w->total) : Str(), w->total > 0); if (button(L"Cancel", R(W - 144, H - 50, 120, 32))) close(); return; }
        if (stage == CHECK || stage == BIN) { progress(w->stop ? L"Stopping\u2026" : stage == CHECK ? L"Checking Each One Again\u2026" : L"Moving Doubles To The Recycle Bin\u2026", many(w->done) + L" of " + many(w->total), true); if (!w->stop && button(stage == CHECK ? L"Cancel" : L"Stop", R(W - 144, H - 50, 120, 32))) { w->cancel(); again = true; } return; }
        if (stage == DONE) { say(title, R(24, 22, W - 48, 30), C::text, f20.Get()); say(told, R(24, 62, W - 48, 160), bad ? C::text : C::muted, 0, 0, true); if (button(L"Close", R(W - 144, H - 50, 120, 32), false, true)) close(); return; }
        int n = count(), all = 0, on = 0; for (auto& s : d.sets) { all++; on += s.on; } for (auto& g : d.groups) { all++; on += g.on; }
        say(L"Doubles In Your Icon Sets", R(24, 16, W - 48, 28), C::text, f20.Get()); say(L"Each block is one picture that StormDock has more than once. Click a line to choose the copy that stays, or untick a block to leave it alone.", R(24, 46, W - 48, 36), C::muted, f12.Get(), 0, true); float y = 88, vh = H - y - 66; box(R(24, y, W - 48, vh), C::panel, 8); y += 4; vh -= 8; float a = scrolling(24, y, W - 48, vh, full); t->PushAxisAlignedClip(R(24, y, W - 60, vh), D2D1_ANTIALIAS_MODE_ALIASED);
        size_t i = std::upper_bound(tops.begin(), tops.end(), a) - tops.begin(); if (i) i--; std::vector<Str> need; bool live = my >= y && my < y + vh; size_t root = iconSetDir(L"").size();
        for (; i < tops.size() && tops[i] - a < vh; i++) {
            float yy = y + tops[i] - a; if (i) t->DrawLine({ 36, yy }, { W - 48, yy }, c(C::line)); if (i < d.sets.size()) { auto& s = d.sets[i]; if (hit(R(32, yy + 4, W - 76, SH - 8)) && live) s.on = !s.on; tick_(40, yy + 19, s.on); say(quoted(s.gone) + L" has the same Windows icons as " + quoted(s.kept), R(72, yy + 7, W - 130, 22)); say(manyOf((int)s.files.size(), L"icon goes", L"icons go") + L". Anything that uses this set changes to " + quoted(s.kept) + L".", R(72, yy + 28, W - 130, 18), C::muted, f12.Get()); continue; }
            auto& g = d.groups[i - d.sets.size()]; float ht = (i + 1 < tops.size() ? tops[i + 1] : full) - tops[i]; if (hit(R(32, yy + 6, 80, ht - 12)) && live) g.on = !g.on; tick_(40, yy + ht / 2 - 9, g.on); const Str& pic = g.v[g.keep].path; auto p = pics.find(pic); if (p == pics.end()) need.push_back(pic); else if (p->second) t->DrawBitmap(p->second.Get(), R(70, yy + ht / 2 - 18, 36, 36), g.on ? 1.f : .4f); bool held = g.v[0].held > 0;
            for (int j = 0; j < (int)g.v.size(); j++) { auto& v = g.v[j]; auto r = R(116, yy + 5 + j * (float)LH, W - 170, (float)LH); if (hit(r, 4) && live && g.on && !held) g.keep = j; if (in(r) && live && g.on && !held) box(r, 0xFFFFFF, 4, .05f); bool stays = !g.on || j == g.keep || v.held; Str o = v.path.substr(root); size_t s = o.find(L'\\'); if (s != Str::npos) o.replace(s, 1, L" \u203A "); say(o, R(124, r.top, W - 170 - 190, (float)LH), stays ? C::text : C::muted); Str what = !g.on ? L"" : v.held == 1 ? L"Stays (A Windows Icon)" : v.held ? L"Stays (A Folder Uses It)" : j == g.keep ? L"Stays" : L"Goes"; if (v.used && !v.held) what = L"In Use \u00B7 " + what; say(what, R(W - 250, r.top, 184, (float)LH), stays && g.on ? C::accent : C::muted, f12.Get(), 2); }
        }
        t->PopAxisAlignedClip(); load.need(need); if (button(on ? L"Select None" : L"Select All", R(24, H - 50, 110, 32))) { bool to = !on; for (auto& s : d.sets) s.on = to; for (auto& g : d.groups) g.on = to; } if (d.held) say(many(d.held) + L" more stay for Windows' own icons.", R(144, H - 50, 260, 32), C::muted, f12.Get());
        if (button(L"Close", R(W - 24 - 170 - 8 - 90, H - 50, 90, 32))) { close(); return; } if (n && button(L"Clear " + manyOf(n, L"Double", L"Doubles"), R(W - 194, H - 50, 170, 32), false, true)) { clear(); again = true; }
    }
};
static void findDoubles(HWND o, std::function<void()> then) { DoublesBox b; b.then = then; b.open(L"Find Doubles", 720, 560, o); b.start(); b.show(); modal(b); }
