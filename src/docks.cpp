// The docks as a list: finding one, adding, copying, naming, hiding and removing. What one looks like on screen is dock.cpp's work.
#include "common.h"

DockCfg* dockBy(int id) { for (auto& d : cfg.docks) if (d.id == id) return &d; return 0; }
DockCfg* dockOf(UINT item) { for (auto& d : cfg.docks) for (auto& i : d.items) if (i.id == item) return &d; return 0; }
Item* itemBy(UINT id) { for (auto& d : cfg.docks) for (auto& i : d.items) if (i.id == id) return &i; return 0; }
std::vector<Item*> allItems(Config& c) { std::vector<Item*> v; for (auto& d : c.docks) for (auto& i : d.items) v.push_back(&i); return v; }
std::vector<const Item*> allItems(const Config& c) { std::vector<const Item*> v; for (auto& d : c.docks) for (auto& i : d.items) v.push_back(&i); return v; }
Str dockName(const DockCfg& d) { return d.name.empty() ? Str(L"Dock") : d.name; }

static int freeId(const Config& c) { int top = 0; for (auto& d : c.docks) top = std::max(top, d.id); return top + 1; }
static bool nameUsed(const Config& c, const Str& n) { for (auto& d : c.docks) if (!_wcsicmp(d.name.c_str(), n.c_str())) return true; return false; }
static Str freeName(const Config& c) { for (int i = c.docks.empty() ? 1 : 2; ; i++) { Str n = i == 1 ? Str(L"Main Dock") : L"Dock " + std::to_wstring(i); if (!nameUsed(c, n)) return n; } }
void dockFillIn(Config& c) {
    for (size_t i = 0; i < c.docks.size(); i++) {
        auto& d = c.docks[i]; bool bad = d.id < 1 || d.id > 1000000; for (size_t j = 0; j < i; j++) if (c.docks[j].id == d.id) bad = true; if (bad) { d.id = 0; d.id = freeId(c); }
        if (d.name.empty()) d.name = !i && !nameUsed(c, L"Main Dock") ? Str(L"Main Dock") : freeName(c);
    }
}

static Str screenOf(const DockCfg& d, const std::vector<Screen>& v) { if (!d.primary) for (auto& s : v) if (s.id == d.monitor) return s.id; for (auto& s : v) if (s.primary) return s.id; return L""; }
int dockFreeEdge(const Config& c, const DockCfg& on, bool& found) {
    auto v = screens(); Str at = screenOf(on, v); found = true; for (int e : { ABE_BOTTOM, ABE_TOP, ABE_LEFT, ABE_RIGHT }) { bool used = false; for (auto& d : c.docks) if (d.id != on.id && d.edge == e && screenOf(d, v) == at) used = true; if (!used) return e; } found = false; return on.edge;
}
static bool shares(const DockCfg& a, const DockCfg& b, const std::vector<Screen>& v) { return a.edge == b.edge && screenOf(a, v) == screenOf(b, v); }
bool dockShares(int id) { auto* a = dockBy(id); if (!a) return false; auto v = screens(); for (auto& d : cfg.docks) if (d.id != id && !d.hidden && shares(*a, d, v)) return true; return false; }
void dockMove(int id, int by) {
    auto v = screens(); int at = -1, to = -1; for (int i = 0; i < (int)cfg.docks.size(); i++) if (cfg.docks[i].id == id) at = i; if (at < 0) return;
    for (int i = at + by; i >= 0 && i < (int)cfg.docks.size(); i += by) if (!cfg.docks[i].hidden && shares(cfg.docks[at], cfg.docks[i], v)) { to = i; break; } if (to < 0) return; rememberForUndo(); std::swap(cfg.docks[at], cfg.docks[to]); changed();
}

bool dockTooMany(HWND o) { if (cfg.docks.size() < DOCKS_MOST) return false; ask(o, L"That's As Many Docks As There Can Be", L"StormDock can have " + std::to_wstring(DOCKS_MOST) + L" docks. Remove one to make room for another.", { L"OK" }); return true; }
int dockAdd(int like) {
    if (cfg.docks.size() >= DOCKS_MOST) return 0; DockCfg n; if (auto* d = dockBy(like)) n = *d; else if (!cfg.docks.empty()) n = cfg.docks[0]; else if (!cfg.fenceMatch) n.glass = cfg.fenceGlass;
    n.items.clear(); n.id = freeId(cfg); n.name = freeName(cfg); n.hidden = n.locked = false; bool found; n.edge = dockFreeEdge(cfg, n, found); cfg.docks.push_back(n); return n.id;
}
int dockCopy(int id) {
    auto* d = dockBy(id); if (!d || cfg.docks.size() >= DOCKS_MOST) return 0; DockCfg n = *d; Str b = dockName(*d).substr(0, 70); n.id = freeId(cfg); n.hidden = false; n.name = b + L" (Copy)"; for (int i = 2; nameUsed(cfg, n.name); i++) n.name = b + L" (Copy " + std::to_wstring(i) + L")";
    for (auto& i : n.items) { i.id = newId(); i.pic.reset(); i.checking = i.running = false; i.hopAt = 0; } bool found; n.edge = dockFreeEdge(cfg, n, found); cfg.docks.push_back(n); return n.id;
}
void dockSetHidden(int id, bool hidden) {
    auto* d = dockBy(id); if (!d || d->hidden == hidden) return; rememberForUndo(); d->hidden = hidden; Str n = dockName(*d); changed(); bool any = false; for (auto& k : cfg.docks) any |= !k.hidden;
    if (hidden && !any && !uiOpen()) trayNote(L"StormDock Is Still Running", L"\u201C" + n + L"\u201D is hidden. Click here to show it again, or right-click StormDock's icon by the clock.", 0); if (!hidden) dockReveal(true, id);
}
bool dockRemove(HWND o, int id) {
    auto* d = dockBy(id); if (!d) return false; Str n = dockName(*d); size_t icons = 0; for (auto& i : d->items) if (i.type != IT_SEPARATOR) icons++; bool last = cfg.docks.size() == 1;
    if (icons) {
        Str t = L"It has " + std::to_wstring(icons) + (icons == 1 ? L" icon" : L" icons") + L". What they open stays where it is.\n\nUndo Last Change, or Restore A Backup, brings the dock back with everything on it." + (last ? L"\n\nThis is the only dock. StormDock keeps running by the clock, and you can add a dock from there or from Settings." : L"");
        bool hidden = d->hidden; int c = ask(o, L"Remove \u201C" + n + L"\u201D?", t, hidden ? std::vector<Str>{ L"Remove The Dock", L"Cancel" } : std::vector<Str>{ L"Remove The Dock", L"Hide It Instead", L"Cancel" }); if (!hidden && c == 1) { dockSetHidden(id, true); return false; } if (c) return false;
        if (!backupCurrent() && ask(o, L"Your Settings Couldn't Be Backed Up First", L"The backup folder can't be written to:\n" + backupFolder() + L"\n\nUndo Last Change will still work until StormDock closes.", { L"Remove It Anyway", L"Cancel" }, true) != 0) return false;
    }
    if (!(d = dockBy(id))) return false; rememberForUndo(); if (cfg.fenceMatch && &fenceDockGlass() == &d->glass) { cfg.fenceGlass = d->glass; cfg.fenceMatch = false; cfg.fenceDock = 0; }        // fences that matched it keep how they look
    cfg.docks.erase(cfg.docks.begin() + (d - cfg.docks.data())); changed(); if (cfg.docks.empty() && !uiOpen()) trayNote(L"StormDock Is Still Running", L"There are no docks now. Click here to add one, or right-click StormDock's icon by the clock.", 0); return true;
}
bool dockRename(HWND o, int id) {
    auto* d = dockBy(id); if (!d) return false; Str n = dockName(*d), was = n;
    if (!askName(o, L"Rename Dock", L"What should this dock be called? The name is only shown in menus and Settings.", n, [id](const Str& s) -> Str { if (s.empty()) return L"Enter a name first."; if (s.size() > 40) return L"That name is too long. Use up to 40 characters."; for (auto& k : cfg.docks) if (k.id != id && !_wcsicmp(k.name.c_str(), s.c_str())) return L"You have another dock of that name."; return L""; }) || n == was) return false;
    if (!(d = dockBy(id))) return false; rememberForUndo(); d->name = n; changed(); return true;
}
const Glass& fenceDockGlass() { if (auto* d = dockBy(cfg.fenceDock)) return d->glass; return cfg.docks.empty() ? cfg.fenceGlass : cfg.docks[0].glass; }
