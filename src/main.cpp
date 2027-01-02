// Start-up, tray icon, menus and the main loop.
#include "common.h"
#include "senses.h"
#include "rightmenu.h"
#include <d2d1_1.h>

HWND hMain; HINSTANCE hInst; bool testMode, ownData; ComPtr<ID2D1Factory> d2d; ComPtr<IDWriteFactory> dwrite;
bool dockMessage(UINT, WPARAM, LPARAM); void dockTaskbarBack(); void skinAccentEnd();
static NOTIFYICONDATA tray; static UINT taskbarMsg, openMsg; static ULONG binReg; static int notePage = -1;

// In the tray, the taskbar and windows the logo is a white D (icon 3), or a black one (icon 2) where what's behind it is light. Icon 1, the D on a black square, is the program's own: files and shortcuts show it. Windows' light or dark taskbar decides for the tray and the taskbar.
static int taskbarLogo() { DWORD v = 0, n = sizeof v; RegGetValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"SystemUsesLightTheme", RRF_RT_REG_DWORD, 0, &v, &n); return v ? 2 : 3; }
void taskbarApart(HWND h, bool on) {         // with a shortcut in the Start menu the taskbar would show that one's icon, the black square; under a name of its own a window shows its own. The taskbar keeps one icon for a name, so each colour has one. Taken off again before the window goes
    static const PROPERTYKEY id = { { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 5 }; ComPtr<IPropertyStore> s; if (FAILED(SHGetPropertyStoreForWindow(h, IID_PPV_ARGS(&s)))) return; PROPVARIANT v{}; if (on) v.vt = VT_LPWSTR, v.pwszVal = (LPWSTR)(taskbarLogo() == 2 ? L"StormDock.Black" : L"StormDock.White"); s->SetValue(id, v);
}
static void bigIcon(HWND h) {         // the taskbar only looks again when the title bar's icon changes, so that one goes away and comes back
    LPARAM bar = SendMessage(h, WM_GETICON, ICON_SMALL, 0); if (bar) SendMessage(h, WM_SETICON, ICON_SMALL, 0);
    SendMessage(h, WM_SETICON, ICON_BIG, (LPARAM)LoadImage(hInst, MAKEINTRESOURCE(taskbarLogo()), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED)); if (bar) SendMessage(h, WM_SETICON, ICON_SMALL, bar); taskbarApart(h, true);
}
void taskbarIcon(HWND h) { SendMessage(h, WM_SETICON, ICON_SMALL, (LPARAM)LoadImage(hInst, MAKEINTRESOURCE(3), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED)); bigIcon(h); }       // the small one is for the title bar, which is always dark
static void taskbarColours() {
    static int was = 0; int now = taskbarLogo(); if (now == was) return; was = now; HICON old = tray.hIcon; if (SUCCEEDED(LoadIconMetric(hInst, MAKEINTRESOURCE(now), LIM_SMALL, &tray.hIcon))) { NOTIFYICONDATA n = tray; n.uFlags = NIF_ICON; Shell_NotifyIcon(NIM_MODIFY, &n); if (old) DestroyIcon(old); } else tray.hIcon = old;
    EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM) -> BOOL { wchar_t c[32]; if (GetClassName(h, c, 32) && (!wcscmp(c, L"StormDockUi") || !wcscmp(c, L"#32770") && SendMessage(h, WM_GETICON, ICON_BIG, 0))) bigIcon(h); return TRUE; }, 0);
}
// Windows keeps the picture it saw the first time StormDock was in the tray for its own settings, and one from the first note, as a file, for the top of every note. It never looks again, so an old logo would stay for good. Ours goes in both
static void trayPicture() {
    HRSRC g = FindResource(hInst, MAKEINTRESOURCE(1), RT_GROUP_ICON); HGLOBAL d = g ? LoadResource(hInst, g) : 0; int z = GetSystemMetrics(SM_CXSMICON), id = d ? LookupIconIdFromDirectoryEx((BYTE*)LockResource(d), TRUE, z, z, LR_DEFAULTCOLOR) : 0; HRSRC r = id ? FindResource(hInst, MAKEINTRESOURCE(id), RT_ICON) : 0; HGLOBAL p = r ? LoadResource(hInst, r) : 0; auto* b = p ? (const BYTE*)LockResource(p) : 0; DWORD n = r ? SizeofResource(hInst, r) : 0;
    HKEY all, k; wchar_t me[MAX_PATH]{}, name[64], at[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH); if (!b || n < 8 || memcmp(b, "\x89PNG", 4) || RegOpenKeyEx(HKEY_CURRENT_USER, L"Control Panel\\NotifyIconSettings", 0, KEY_READ, &all)) return;
    for (DWORD i = 0, c = 64; !RegEnumKeyEx(all, i, name, &c, 0, 0, 0, 0); i++, c = 64) { DWORD y = sizeof at, was = 0, t = 0; if (RegGetValue(all, name, L"ExecutablePath", RRF_RT_REG_SZ, 0, at, &y) || _wcsicmp(at, me)) continue; if (RegOpenKeyEx(all, name, 0, KEY_READ | KEY_SET_VALUE, &k)) continue;
        if (!RegQueryValueEx(k, L"IconSnapshot", 0, &t, 0, &was) && t == REG_BINARY) { std::vector<BYTE> v(was); if (was != n || RegQueryValueEx(k, L"IconSnapshot", 0, 0, v.data(), &was) || memcmp(v.data(), b, n)) RegSetValueEx(k, L"IconSnapshot", 0, REG_BINARY, b, n); } RegCloseKey(k);
        Str id = L"NotifyIconGeneratedAumid_" + Str(name), f; y = sizeof at; if (!RegGetValue(HKEY_CURRENT_USER, (L"Software\\Classes\\AppUserModelId\\" + id).c_str(), L"IconUri", RRF_RT_REG_SZ, 0, at, &y)) f = at; else if (GetTempPath(MAX_PATH, at)) f = at + id + L".png"; if (f.size() < id.size() + 5 || _wcsicmp(f.c_str() + f.size() - id.size() - 5, (L"\\" + id + L".png").c_str())) continue;       // only the one Windows made, or is about to
        HANDLE h = CreateFile(f.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, 0, OPEN_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) continue; std::vector<BYTE> v(n + 1); DWORD got = 0; if (!ReadFile(h, v.data(), n + 1, &got, 0) || got != n || memcmp(v.data(), b, n)) { SetFilePointer(h, 0, 0, FILE_BEGIN); if (WriteFile(h, b, n, &got, 0)) SetEndOfFile(h); } CloseHandle(h); }
    RegCloseKey(all);
}
static void trayAdd() { if (tray.hIcon) DestroyIcon(tray.hIcon); tray = { sizeof tray }; tray.hWnd = hMain; tray.uID = 1; tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP; tray.uCallbackMessage = WM_APP_TRAY; LoadIconMetric(hInst, MAKEINTRESOURCE(taskbarLogo()), LIM_SMALL, &tray.hIcon); wcscpy_s(tray.szTip, L"StormDock"); Shell_NotifyIcon(NIM_ADD, &tray); tray.uVersion = NOTIFYICON_VERSION_4; Shell_NotifyIcon(NIM_SETVERSION, &tray); trayPicture(); }
void trayShow(bool on) { if (on) trayAdd(); else Shell_NotifyIcon(NIM_DELETE, &tray); }
void trayNote(const Str& t, const Str& s, int page) { keepNoteShown(); trayPicture(); notePage = page; NOTIFYICONDATA n = tray; n.uFlags = NIF_INFO; n.dwInfoFlags = NIIF_USER | NIIF_NOSOUND; static HICON big = 0; int z = MulDiv(48, GetDpiForSystem(), 96); if (!big) LoadIconWithScaleDown(hInst, MAKEINTRESOURCE(4), z, z, &big); if (big) n.hBalloonIcon = big, n.dwInfoFlags |= NIIF_LARGE_ICON;       // without one of its own Windows blows up the tray's
    wcsncpy_s(n.szInfoTitle, t.c_str(), _TRUNCATE); wcsncpy_s(n.szInfo, s.c_str(), _TRUNCATE); Shell_NotifyIcon(NIM_MODIFY, &n); }

void darkMenus(bool light) {
    if (HMODULE u = LoadLibraryEx(L"uxtheme.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32)) { typedef int(WINAPI* P)(int); typedef void(WINAPI* F)(); if (auto p = (P)GetProcAddress(u, MAKEINTRESOURCEA(135))) p(light ? 3 : 2); if (auto f = (F)GetProcAddress(u, MAKEINTRESOURCEA(136))) f(); }
}

static const wchar_t* RUNKEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
bool startsWithWindows() { return !RegGetValue(HKEY_CURRENT_USER, RUNKEY, L"StormDock", RRF_RT_REG_SZ, 0, 0, 0); }
void setStartWithWindows(bool on) { if (testMode) return; HKEY k; if (RegOpenKeyEx(HKEY_CURRENT_USER, RUNKEY, 0, KEY_SET_VALUE, &k)) return; if (on) { wchar_t me[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH); Str v = L"\"" + Str(me) + L"\" --as-before"; RegSetValueEx(k, L"StormDock", 0, REG_SZ, (BYTE*)v.c_str(), (DWORD)(v.size() + 1) * 2); } else RegDeleteValue(k, L"StormDock"); RegCloseKey(k); }

int ask(HWND o, const Str& title, const Str& text, std::vector<Str> b, bool warn) {
    std::vector<TASKDIALOG_BUTTON> v; for (size_t i = 0; i < b.size(); i++) v.push_back({ 100 + (int)i, b[i].c_str() }); TASKDIALOGCONFIG c{ sizeof c }; c.hwndParent = o; c.hInstance = hInst; c.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW; c.pszWindowTitle = L"StormDock"; c.pszMainInstruction = title.c_str(); c.pszContent = text.c_str(); c.pszMainIcon = warn ? TD_WARNING_ICON : MAKEINTRESOURCE(2); c.cButtons = (UINT)v.size(); c.pButtons = v.data(); c.pfCallback = [](HWND h, UINT m, WPARAM, LPARAM, LONG_PTR) -> HRESULT { if (m == TDN_CREATED) bigIcon(h); else if (m == TDN_DESTROYED) taskbarApart(h, false); return S_OK; }; int r = 0; TaskDialogIndirect(&c, &r, 0, 0); return r >= 100 ? r - 100 : -1;
}

std::vector<Str> pickFiles(HWND o, const Str& title, bool folder, bool many, const wchar_t* filter) {
    std::vector<Str> v; ComPtr<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&d)))) return v; DWORD f; d->GetOptions(&f); d->SetOptions(f | FOS_NODEREFERENCELINKS | (folder ? FOS_PICKFOLDERS : 0) | (many ? FOS_ALLOWMULTISELECT : 0)); d->SetTitle(title.c_str());
    std::vector<COMDLG_FILTERSPEC> s; for (auto p = filter; p && *p;) { auto a = p; p += wcslen(p) + 1; s.push_back({ a, p }); p += wcslen(p) + 1; } if (!s.empty() && !folder) d->SetFileTypes((UINT)s.size(), s.data());
    if (FAILED(d->Show(o))) return v; ComPtr<IShellItemArray> a; d->GetResults(&a); DWORD n = 0; if (a) a->GetCount(&n); for (DWORD i = 0; i < n; i++) { ComPtr<IShellItem> it; PWSTR p; a->GetItemAt(i, &it); if (SUCCEEDED(it->GetDisplayName(SIGDN_DESKTOPABSOLUTEPARSING, &p))) { v.push_back(p); CoTaskMemFree(p); } } return v;
}

Item itemFromPath(const Str& p) {
    Item i; i.id = newId(); i.target = p.find(L"::{") == 0 ? L"shell:" + p : p; ComPtr<IShellItem> s; PWSTR n = 0; if (SUCCEEDED(SHCreateItemFromParsingName(p.c_str(), 0, IID_PPV_ARGS(&s))) && SUCCEEDED(s->GetDisplayName(SIGDN_NORMALDISPLAY, &n))) { i.title = n; CoTaskMemFree(n); }
    if (i.title.empty()) { size_t c = p.find(L"://"); i.title = c != Str::npos ? p.substr(c + 3, p.find(L'/', c + 3) - c - 3) : PathFindFileName(p.c_str()); }
    Str e = PathFindExtension(p.c_str()); if (!_wcsicmp(e.c_str(), L".exe") && i.title.size() > 4 && !_wcsicmp(i.title.c_str() + i.title.size() - 4, L".exe")) i.title.resize(i.title.size() - 4);
    if (!_wcsicmp(e.c_str(), L".lnk")) {                            // use what the shortcut points to, so it can be deleted afterwards
        if (i.title.size() > 4 && !_wcsicmp(i.title.c_str() + i.title.size() - 4, L".lnk")) i.title.resize(i.title.size() - 4); ComPtr<IShellLink> l; ComPtr<IPersistFile> f; CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)); if (l && SUCCEEDED(l.As(&f)) && SUCCEEDED(f->Load(p.c_str(), STGM_READ))) {
            wchar_t b[2048]; int ix = 0; if (l->GetPath(b, 2048, 0, 0) == S_OK && b[0]) { i.target = b; if (SUCCEEDED(l->GetArguments(b, 2048))) i.args = b; if (SUCCEEDED(l->GetWorkingDirectory(b, 2048))) i.dir = b; if (SUCCEEDED(l->GetIconLocation(b, 2048, &ix)) && b[0] && _wcsicmp(expand(b).c_str(), i.target.c_str())) i.icon = isPicture(b) ? Str(b) : Str(b) + L"," + std::to_wstring(ix); ComPtr<IShellLinkDataList> dl; DWORD fl; if (SUCCEEDED(l.As(&dl)) && SUCCEEDED(dl->GetFlags(&fl)) && fl & SLDF_RUNAS_USER) i.admin = true; }
        }
    }
    return i;
}
void addItems(std::vector<Item> v, int dock, int at) { auto* d = dockBy(dock); if (!d) return; rememberForUndo(); if (at < 0 || at >(int)d->items.size()) at = (int)d->items.size(); d->items.insert(d->items.begin() + at, v.begin(), v.end()); changed(); dockReloadIcons(); binChanged(); }

void runImport(HWND o, Str file) {
    if (file.empty()) file = findObjectDock(); if (file.empty()) { auto v = pickFiles(o, L"Find ObjectDock's CurrentTheme.ini", false, false, L"ObjectDock Setup\0*.ini\0All Files\0*.*\0"); if (v.empty()) return; file = v[0]; }
    Config n = cfg; Str rep; if (!importObjectDock(file, n, rep)) { if (ask(o, L"That Couldn't Be Imported", rep, { L"Choose Another File…", L"Close" }, true) == 0) { auto v = pickFiles(o, L"Find ObjectDock's CurrentTheme.ini", false, false, L"ObjectDock Setup\0*.ini\0All Files\0*.*\0"); if (!v.empty()) runImport(o, v[0]); } return; }
    size_t docks = n.docks.size(); bool any = false; for (auto& d : cfg.docks) any |= !d.items.empty(); enum { REPLACE, NEW, END, OTHER, NONE }; std::vector<Str> b{ cfg.docks.size() > 1 ? L"Replace All My Docks" : L"Replace My Dock", docks > 1 ? L"Add Them As New Docks" : L"Add It As A New Dock" }; std::vector<int> does{ REPLACE, NEW };
    if (!cfg.docks.empty()) { b.push_back(L"Add The Icons To \u201C" + dockName(cfg.docks[0]) + L"\u201D"); does.push_back(END); } b.push_back(L"Choose Another File\u2026"); does.push_back(OTHER); b.push_back(L"Cancel"); does.push_back(NONE);
    int c = REPLACE; if (any) { c = ask(o, L"Import This ObjectDock Setup?", rep.substr(0, rep.find(L" were imported")) + L" are ready to import from:\n" + file + L"\n\nReplacing also takes ObjectDock's position, size and hiding. ObjectDock itself isn't changed.", b); c = c < 0 ? NONE : does[c]; }
    if (c == OTHER) { auto v = pickFiles(o, L"Find ObjectDock's CurrentTheme.ini", false, false, L"ObjectDock Setup\0*.ini\0All Files\0*.*\0"); if (!v.empty()) runImport(o, v[0]); return; } if (c == NONE) return; if (c == NEW && cfg.docks.size() + docks > DOCKS_MOST) { dockTooMany(o); return; } rememberForUndo();
    if (c == END) { auto& to = cfg.docks[0].items; for (auto* i : allItems(n)) to.push_back(*i); } else if (c == REPLACE) cfg.docks = n.docks; else for (auto& d : n.docks) { d.id = 0; d.name = docks > 1 ? L"ObjectDock " + std::to_wstring(&d - n.docks.data() + 1) : Str(L"ObjectDock"); for (auto& k : cfg.docks) if (!_wcsicmp(k.name.c_str(), d.name.c_str())) d.name.clear(); cfg.docks.push_back(d); } dockFillIn(cfg);
    changed(); dockReloadIcons(); binChanged(); if (!testMode) trayNote(L"ObjectDock Imported", rep);
}

static HMENU sub(HMENU m, const wchar_t* t) { HMENU s = CreatePopupMenu(); AppendMenu(m, MF_POPUP, (UINT_PTR)s, t); return s; }
static void put(HMENU m, UINT id, const Str& t, bool tick = false, bool on = true) { AppendMenu(m, MF_STRING | (tick ? MF_CHECKED : 0) | (on ? 0 : MF_GRAYED), id, t.c_str()); }
static int popup(HMENU m, POINT p, int dock) { dockHoldOpen(true, dock); SetForegroundWindow(hMain); SetTimer(hMain, 99, 15, 0); int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, hMain, 0); KillTimer(hMain, 99); PostMessage(hMain, WM_NULL, 0, 0); DestroyMenu(m); return c; }
static bool haveBin(const DockCfg& d) { for (auto& i : d.items) if (i.type == IT_BIN) return true; return false; }
static Item bare(int type) { Item i; i.id = newId(); i.type = type; if (type == IT_BIN) i.title = L"Recycle Bin"; return i; }

static bool addCommand(int c, int dock, int at) {
    if (c == 20) { auto v = pickFiles(0, L"Add Apps Or Files", false, true); std::vector<Item> n; for (auto& s : v) n.push_back(itemFromPath(s)); if (!n.empty()) addItems(n, dock, at); } else if (c == 21) { auto v = pickFiles(0, L"Add A Folder", true, false); if (!v.empty()) addItems({ itemFromPath(v[0]) }, dock, at); }
    else if (c == 22) addItems({ bare(IT_SEPARATOR) }, dock, at); else if (c == 23) addItems({ bare(IT_BIN) }, dock, at); else if (c == 24) { Item i = itemFromPath(L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}"); addItems({ i }, dock, at); } else return false; return true;
}
static void addMenu(HMENU m, const DockCfg& d, UINT b = 0) { HMENU a = sub(m, L"Add"); put(a, b + 20, L"App Or File\u2026"); put(a, b + 21, L"Folder\u2026"); put(a, b + 24, L"This PC"); put(a, b + 22, L"Separator"); put(a, b + 23, L"Recycle Bin", false, !haveBin(d)); }
static Str amp(Str s) { for (size_t k = 0; (k = s.find(L'&', k)) != Str::npos; k += 2) s.insert(k, 1, L'&'); return s; }

// What can be done to one dock. b: added to its command numbers, so one menu can hold several docks
static void dockPart(HMENU m, const DockCfg& d, UINT b, const std::vector<Screen>& sc) {
    put(m, b + 2, L"Lock The Dock", d.locked); if (!d.locked) addMenu(m, d, b);
    HMENU e = sub(m, L"Position"); put(e, b + 30 + ABE_TOP, L"Top", d.edge == ABE_TOP); put(e, b + 30 + ABE_BOTTOM, L"Bottom", d.edge == ABE_BOTTOM); put(e, b + 30 + ABE_LEFT, L"Left", d.edge == ABE_LEFT); put(e, b + 30 + ABE_RIGHT, L"Right", d.edge == ABE_RIGHT); if (dockShares(d.id)) { AppendMenu(e, MF_SEPARATOR, 0, 0); put(e, b + 14, L"Nearer To The Edge"); put(e, b + 15, L"Further From The Edge"); }
    HMENU h = sub(m, L"Showing"); const wchar_t* mo[] = { L"Auto-Hide", L"Always On Top", L"Always Visible", L"On The Desktop" }; for (int i = 0; i < 4; i++) put(h, b + 40 + i, mo[i], d.mode == i); HMENU s = sub(m, L"Screen"); put(s, b + 50, L"Follow Primary Screen", d.primary); for (size_t i = 0; i < sc.size() && i < 9; i++) put(s, b + 51 + (UINT)i, sc[i].name, !d.primary && sc[i].id == d.monitor);
}
static void dockPart2(HMENU m, const DockCfg& d, UINT b) { put(m, b + 10, L"Rename\u2026"); put(m, b + 11, L"Duplicate"); put(m, b + 12, d.hidden ? L"Show This Dock" : L"Hide This Dock"); put(m, b + 13, L"Remove This Dock\u2026"); }
static bool dockCommand(int c, int id, const std::vector<Screen>& sc) {
    auto* d = dockBy(id); if (!d) return true; auto set = [&](int& v, int to) { rememberForUndo(); v = to; changed(); };
    if (c == 2) { rememberForUndo(); d->locked = !d->locked; changed(); } else if (c == 10) dockRename(0, id); else if (c == 11) { if (!dockTooMany(0)) { rememberForUndo(); int n = dockCopy(id); changed(); dockReveal(true, n); } } else if (c == 12) dockSetHidden(id, !d->hidden); else if (c == 13) dockRemove(0, id); else if (c == 14 || c == 15) dockMove(id, c == 14 ? -1 : 1);
    else if (c >= 30 && c < 34) set(d->edge, c - 30); else if (c >= 40 && c < 44) set(d->mode, c - 40); else if (c == 50) { rememberForUndo(); d->primary = true; changed(); } else if (c > 50 && c <= 50 + (int)sc.size()) { rememberForUndo(); d->primary = false; d->monitor = sc[c - 51].id; changed(); } else return addCommand(c, id, -1); return true;
}

// The menu for one dock, or for the tray icon (0). With a single dock that's showing the two are the same.
void dockMenu(POINT p, int id) {
    static bool open = false; if (open) return; if (!id && cfg.docks.size() == 1 && !cfg.docks[0].hidden) id = cfg.docks[0].id; auto* d = dockBy(id); auto sc = screens(); std::vector<int> ids; int shown = 0; for (auto& k : cfg.docks) ids.push_back(k.id), shown += !k.hidden;
    HMENU m = CreatePopupMenu(); put(m, 1, L"Settings\u2026"); SetMenuDefaultItem(m, 1, FALSE); AppendMenu(m, MF_SEPARATOR, 0, 0);
    if (d) {
        dockPart(m, *d, 1000, sc); HMENU k = sub(m, L"Docks"); if (cfg.docks.size() > 1) { for (size_t i = 0; i < cfg.docks.size(); i++) put(k, 2000 + (UINT)i, amp(dockName(cfg.docks[i])), !cfg.docks[i].hidden); AppendMenu(k, MF_SEPARATOR, 0, 0); } put(k, 80, L"Add A Dock"); AppendMenu(k, MF_SEPARATOR, 0, 0); dockPart2(k, *d, 1000);
    } else {
        for (size_t i = 0; i < cfg.docks.size(); i++) { auto& k = cfg.docks[i]; HMENU s = sub(m, (amp(dockName(k)) + (k.hidden ? L"  (Hidden)" : L"")).c_str()); UINT b = 10000 + 1000 * (UINT)i; dockPart(s, k, b, sc); AppendMenu(s, MF_SEPARATOR, 0, 0); dockPart2(s, k, b); }
        if (!cfg.docks.empty()) { AppendMenu(m, MF_SEPARATOR, 0, 0); if (shown < (int)cfg.docks.size()) put(m, 81, cfg.docks.size() == 1 ? L"Show The Dock" : L"Show All Docks"); if (shown) put(m, 82, L"Hide All Docks"); } put(m, 80, L"Add A Dock");
    }
    AppendMenu(m, MF_SEPARATOR, 0, 0); fencesMenu(m); AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, 3, L"Undo Last Change", false, undoAvailable()); put(m, 4, L"Restore A Backup\u2026"); put(m, 5, L"Import From ObjectDock\u2026"); setupsMenu(m); AppendMenu(m, MF_SEPARATOR, 0, 0); Str up = updateLook().newer; if (!up.empty()) put(m, 6, L"Update To " + up + L"\u2026"); if (keepOffers()) put(m, 8, keepName()); put(m, 9, L"Exit StormDock"); open = true; int c = popup(m, p, id); open = false;
    if (c >= 10000) dockCommand((c - 10000) % 1000, ids[(c - 10000) / 1000], sc); else if (c >= 2000) { if (auto* k = dockBy(ids[c - 2000])) dockSetHidden(k->id, !k->hidden); } else if (c >= 1000) dockCommand(c - 1000, id, sc);
    else if (c == 80) { if (!dockTooMany(0)) { rememberForUndo(); int n = dockAdd(id); changed(); dockReveal(true, n); openSettings(0, n); } } else if (c == 81 || c == 82) { rememberForUndo(); for (auto& k : cfg.docks) k.hidden = c == 82; changed(); if (c == 81) dockReveal(true); }
    else if (c == 1) openSettings(0, id); else if (c == 3) { if (undoLast()) { changed(); dockReloadIcons(); binChanged(); } } else if (c == 4) openSettings(3); else if (c == 5) runImport(0, L""); else if (c == 6) openSettings(5); else if (c == 8) { dockHoldOpen(false, id); keepGo(); return; } else if (c == 9) PostMessage(hMain, WM_CLOSE, 0, 0); else if (!setupsCommand(c)) fencesCommand(c); dockHoldOpen(false, id);
}

void dockItemMenu(int dock, int n, POINT p) {
    auto* d = dockBy(dock); if (!d || n >= (int)d->items.size()) return; Item i = d->items[n]; HMENU m = CreatePopupMenu(); bool path = i.type == IT_SHORTCUT && i.target.find(L"shell:") != 0 && i.target.find(L"://") == Str::npos;
    if (i.type != IT_SEPARATOR) { put(m, 1, L"Open"); SetMenuDefaultItem(m, 1, FALSE); } if (path && !_wcsicmp(PathFindExtension(i.target.c_str()), L".exe")) put(m, 2, L"Run As Administrator"); if (path) put(m, 3, L"Open File Location"); if (i.type == IT_BIN) put(m, 6, L"Empty Recycle Bin…"); if (i.type != IT_SEPARATOR) { AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, 7, L"Change Icon…"); put(m, 4, L"Edit…"); }
    put(m, 5, i.type == IT_SEPARATOR ? L"Remove This Separator" : i.type == IT_BIN ? L"Remove The Recycle Bin" : L"Remove This Shortcut");       // there when locked too: nobody picks it by accident, and Undo Last Change brings it back
    if (!d->locked) { AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, 22, L"Add Separator Here"); addMenu(m, *d); } std::vector<int> to; if (cfg.docks.size() > 1) { HMENU s = sub(m, L"Move To"); for (auto& k : cfg.docks) if (k.id != dock) { to.push_back(k.id); put(s, 299 + (UINT)to.size(), amp(dockName(k)) + (k.hidden ? L"  (Hidden)" : L"")); } } AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, 8, L"Lock The Dock", d->locked); put(m, 9, L"Dock Settings…"); int c = popup(m, p, dock); int at = -1; d = dockBy(dock); if (d) for (int k = 0; k < (int)d->items.size(); k++) if (d->items[k].id == i.id) at = k;
    if (at < 0) c = 0; if (c == 1) launch(i, false); else if (c == 2) launch(i, true); else if (c == 3) openLocation(i);
    else if (c == 4) openEditor(i.id); else if (c == 5) { rememberForUndo(); d->items.erase(d->items.begin() + at); dockClosing(dock, at, i.type == IT_SEPARATOR); changed(); } else if (c == 6) { SHEmptyRecycleBin(hMain, 0, 0); binChanged(); } else if (c == 7) { if (i.type == IT_BIN) openEditor(i.id); else { UINT id = i.id; openPicker(0, i.icon, [id](const Str& s) { if (auto* k = itemBy(id)) { rememberForUndo(); k->icon = s; changed(); dockReloadIcons(); } }); } } else if (c == 8) { rememberForUndo(); d->locked = !d->locked; changed(); } else if (c == 9) openSettings(0, dock);
    else if (c >= 300 && c < 300 + (int)to.size()) { if (auto* t = dockBy(to[c - 300])) { rememberForUndo(); Item k = d->items[at]; k.pic.reset(); k.checking = false; d->items.erase(d->items.begin() + at); t->items.push_back(k); int went = t->id; dockClosing(dock, at, i.type == IT_SEPARATOR); changed(); dockReloadIcons(); dockReveal(true, went); } }
    else if (c) addCommand(c, dock, at + 1); dockHoldOpen(false, dock);
}

static LRESULT CALLBACK mainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == taskbarMsg && taskbarMsg) { if (!inBack) trayAdd(); dockTaskbarBack(); keepExplorer(); return 0; } if (m == openMsg && openMsg) { if (inBack) { keepLeave(); if (!keepWhy().empty()) openSettings(15); } else openSettings(0); return 0; } if (hMain && keepMessage(m, w)) return 0; if (hMain && rightMessage(m, w, l)) return 0; if (hMain && m == WM_COPYDATA && l && startRightMenu(*(COPYDATASTRUCT*)l)) return 1; if (hMain && startMessage(m, w, l)) return 0; if (hMain && skinsMessage(m, w, l)) return 1; if (hMain && dockMessage(m, w, l)) return 0;
    switch (m) {
    case WM_APP_SECOND: { static bool told = false; if (l && !told) trayNote(L"Second Backup Folder Can't Be Reached", L"Your settings are saved and in the main backup folder. The second copies will be added when " + cfg.backupDir + L" is back."); told = l != 0; return 0; }
    case WM_TIMER: if (w == 99) dockFrame(); return 0;     // menus run their own loop, so the main one can't animate
    case WM_APP_TRAY: { UINT e = LOWORD(l); if (e == NIN_SELECT || e == NIN_KEYSELECT) { bool any = false; for (auto& d : cfg.docks) any |= !d.hidden; if (any) dockReveal(true); else openSettings(0); } else if (e == WM_LBUTTONDBLCLK) openSettings(0); else if (e == NIN_BALLOONUSERCLICK && notePage >= 0) openSettings(notePage); else if (e == WM_CONTEXTMENU) { POINT p{ GET_X_LPARAM(w), GET_Y_LPARAM(w) }; dockMenu(p); } return 0; }
    case WM_APP_BIN: { LONG ev; PIDLIST_ABSOLUTE* p; HANDLE k = SHChangeNotification_Lock((HANDLE)w, (DWORD)l, &p, &ev); if (k) SHChangeNotification_Unlock(k); binChanged(); return 0; }
    case WM_DISPLAYCHANGE: dockDisplayChanged(); fencesDisplay(); skinsWallpaper(); return 0; case WM_DEVICECHANGE: if (w == 0x8000 || w == 0x8004) dockReloadIcons(); return TRUE;
    case WM_SETTINGCHANGE: if (w == SPI_SETDESKWALLPAPER) { fencesWallpaper(); skinsWallpaper(); dockWallpaper(); } if (w == SPI_SETWORKAREA) { dockDisplayChanged(); fencesDisplay(); } else if (l && !wcscmp((PCWSTR)l, L"ImmersiveColorSet")) { skinAccentCheck(); taskbarColours(); if (!cfg.skinDark.empty()) skinsApply(); else skinAccentMoved(); static bool was = transparencyOn(); if (was != transparencyOn()) { was = !was; dockLayout(); fencesApply(); } else dockRedraw(); uiRefresh(); } return 0;
    case WM_DWMCOLORIZATIONCOLORCHANGED: skinAccentMoved(); dockRedraw(); fencesApply(); return 0; case WM_ENDSESSION: if (w) { startStop(); skinAccentEnd(); skinsStop(); Shell_NotifyIcon(NIM_DELETE, &tray); } return 0; case WM_CLOSE: DestroyWindow(h); return 0; case WM_DESTROY: SHChangeNotifyDeregister(binReg); Shell_NotifyIcon(NIM_DELETE, &tray); startStop(); skinAccentStop(); skinsStop(); fencesStop(); dockDestroy(); PostQuitMessage(0); return 0;
    }
    return DefWindowProc(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int) {
    hInst = hi; int n; PWSTR* a = CommandLineToArgvW(GetCommandLine(), &n); int code = 0; if (keepRunArg(a, n, code) || rightArg(a, n, code) || sysIconsArg(a, n, code) || sensesArg(a, n, code) || fencesArg(a, n, code) || skinsArg(a, n, code)) return code; Str imp, icons, set; for (int i = 1; i < n; i++) { Str s = a[i]; if (s == L"--data" && i + 1 < n) dataDir = a[++i], ownData = true; else if (s == L"--test") testMode = true; else if (s == L"--import" && i + 1 < n) imp = a[++i]; else if (!keepArg(s)) updateArg(a, n, i); }
    if (dataDir.empty()) { PWSTR p = 0; SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, 0, &p); dataDir = Str(p) + L"\\StormDock"; CoTaskMemFree(p); }
    Str key = dataDir; CharLowerBuff(&key[0], (DWORD)key.size()); for (auto& c : key) if (c == L'\\') c = L'/'; openMsg = RegisterWindowMessage((L"StormDockOpen " + key).c_str()); taskbarMsg = RegisterWindowMessage(L"TaskbarCreated"); HANDLE single = CreateMutex(0, FALSE, (L"Local\\StormDock " + key).c_str()); if (GetLastError() == ERROR_ALREADY_EXISTS) { if (keepAsBefore()) return 0; AllowSetForegroundWindow(ASFW_ANY); PostMessage(HWND_BROADCAST, openMsg, 0, 0); return 0; }
    if (FAILED(OleInitialize(0))) return 1; INITCOMMONCONTROLSEX ic{ sizeof ic, ICC_STANDARD_CLASSES }; InitCommonControlsEx(&ic); { ComPtr<ID2D1Factory1> f; if (SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, f.GetAddressOf()))) d2d = f; } DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)dwrite.GetAddressOf()); CoCreateInstance(CLSID_WICImagingFactory, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)); if (!d2d || !dwrite || !wic) return 1;
    darkMenus();
    LoadNote note; bool had = loadConfig(note); WNDCLASS c{}; c.lpfnWndProc = mainProc; c.hInstance = hi; c.lpszClassName = L"StormDockMain"; RegisterClass(&c); HWND w = CreateWindowEx(WS_EX_TOOLWINDOW, L"StormDockMain", L"StormDock", WS_POPUP, 0, 0, 0, 0, 0, 0, hi, 0); hMain = w; ChangeWindowMessageFilterEx(w, taskbarMsg, MSGFLT_ALLOW, 0); keepStart(); if (!inBack) trayAdd();
    if (!had) { cfg = Config(); cfg.docks.resize(1); cfg.docks[0].items = { bare(IT_BIN) }; dockFillIn(cfg); if (!imp.empty()) { Str r; importObjectDock(imp, cfg, r); } } dockCreate(); if (!had) { changed(); dockReloadIcons(); } fencesStart(); skinsApply(); startApply(); keepRunning();
    PIDLIST_ABSOLUTE bin = 0; if (SUCCEEDED(SHGetKnownFolderIDList(FOLDERID_RecycleBinFolder, 0, 0, &bin))) { SHChangeNotifyEntry e{ bin, TRUE }; binReg = SHChangeNotifyRegister(w, SHCNRF_ShellLevel | SHCNRF_InterruptLevel | SHCNRF_NewDelivery, SHCNE_CREATE | SHCNE_DELETE | SHCNE_MKDIR | SHCNE_RMDIR | SHCNE_RENAMEITEM | SHCNE_RENAMEFOLDER | SHCNE_UPDATEDIR | SHCNE_UPDATEITEM | SHCNE_UPDATEIMAGE, WM_APP_BIN, 1, &e); ILFree(bin); }
    updateStart(); if (!note.text.empty()) trayNote(note.title, note.text, note.page); { Str s; if (sysRecover(s)) { dockReloadIcons(); trayNote(L"Windows' Icons", s, 12); } s.clear(); if (senseRecover(s)) trayNote(L"Windows' Sounds And Cursors", s, 13); senseSignIn(); }
    if (!had && imp.empty() && !testMode) { Str od = findObjectDock(); if (!od.empty() && ask(0, L"Import Your ObjectDock Setup?", L"StormDock found your ObjectDock icons and settings. ObjectDock itself isn't changed.", { L"Import", L"Start Empty" }) == 0) { for (auto& d : cfg.docks) d.items.clear(); runImport(0, od); } dockReveal(true); }
    MSG m; for (;;) {
        while (PeekMessage(&m, 0, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) { updateFinish(single); OleUninitialize(); ExitProcess(0); } if (!uiMessage(&m)) { TranslateMessage(&m); DispatchMessage(&m); } }
        dockTidy(); if (dockFrame()) dockWait(); else WaitMessage();        // draw in step with the screen while moving, otherwise sleep
    }
}
