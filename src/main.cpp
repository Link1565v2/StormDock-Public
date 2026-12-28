// Start-up, tray icon, menus and the main loop.
#include "common.h"
#include <d2d1_1.h>

HWND hMain; HINSTANCE hInst; bool testMode, ownData; ComPtr<ID2D1Factory> d2d; ComPtr<IDWriteFactory> dwrite;
bool dockMessage(UINT, WPARAM, LPARAM); void dockTaskbarBack();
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
static void trayAdd() { if (tray.hIcon) DestroyIcon(tray.hIcon); tray = { sizeof tray }; tray.hWnd = hMain; tray.uID = 1; tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP; tray.uCallbackMessage = WM_APP_TRAY; LoadIconMetric(hInst, MAKEINTRESOURCE(taskbarLogo()), LIM_SMALL, &tray.hIcon); wcscpy_s(tray.szTip, L"StormDock"); Shell_NotifyIcon(NIM_ADD, &tray); tray.uVersion = NOTIFYICON_VERSION_4; Shell_NotifyIcon(NIM_SETVERSION, &tray); }
void trayNote(const Str& t, const Str& s, int page) { notePage = page; NOTIFYICONDATA n = tray; n.uFlags = NIF_INFO; n.dwInfoFlags = NIIF_USER | NIIF_NOSOUND; wcsncpy_s(n.szInfoTitle, t.c_str(), _TRUNCATE); wcsncpy_s(n.szInfo, s.c_str(), _TRUNCATE); Shell_NotifyIcon(NIM_MODIFY, &n); }

void darkMenus() {
    if (HMODULE u = LoadLibraryEx(L"uxtheme.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32)) { typedef int(WINAPI* P)(int); typedef void(WINAPI* F)(); if (auto p = (P)GetProcAddress(u, MAKEINTRESOURCEA(135))) p(2); if (auto f = (F)GetProcAddress(u, MAKEINTRESOURCEA(136))) f(); }
}

static const wchar_t* RUNKEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
bool startsWithWindows() { return !RegGetValue(HKEY_CURRENT_USER, RUNKEY, L"StormDock", RRF_RT_REG_SZ, 0, 0, 0); }
void setStartWithWindows(bool on) { if (testMode) return; HKEY k; if (RegOpenKeyEx(HKEY_CURRENT_USER, RUNKEY, 0, KEY_SET_VALUE, &k)) return; if (on) { wchar_t me[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH); Str v = L"\"" + Str(me) + L"\""; RegSetValueEx(k, L"StormDock", 0, REG_SZ, (BYTE*)v.c_str(), (DWORD)(v.size() + 1) * 2); } else RegDeleteValue(k, L"StormDock"); RegCloseKey(k); }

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
void addItems(std::vector<Item> v, int at) { rememberForUndo(); if (at < 0 || at >(int)cfg.items.size()) at = (int)cfg.items.size(); cfg.items.insert(cfg.items.begin() + at, v.begin(), v.end()); changed(); dockReloadIcons(); binChanged(); }

void runImport(HWND o, Str file) {
    if (file.empty()) file = findObjectDock(); if (file.empty()) { auto v = pickFiles(o, L"Find ObjectDock's CurrentTheme.ini", false, false, L"ObjectDock Setup\0*.ini\0All Files\0*.*\0"); if (v.empty()) return; file = v[0]; }
    Config n = cfg; Str rep; if (!importObjectDock(file, n, rep)) { if (ask(o, L"That Couldn't Be Imported", rep, { L"Choose Another File…", L"Close" }, true) == 0) { auto v = pickFiles(o, L"Find ObjectDock's CurrentTheme.ini", false, false, L"ObjectDock Setup\0*.ini\0All Files\0*.*\0"); if (!v.empty()) runImport(o, v[0]); } return; }
    int c = 0; if (!cfg.items.empty()) c = ask(o, L"Import This ObjectDock Setup?", rep.substr(0, rep.find(L" were")) + L" are ready to import from:\n" + file + L"\n\nReplacing also takes ObjectDock's position, size and hiding. ObjectDock itself isn't changed.", { L"Replace My Dock", L"Add To The End", L"Choose Another File…", L"Cancel" });
    if (c == 2) { auto v = pickFiles(o, L"Find ObjectDock's CurrentTheme.ini", false, false, L"ObjectDock Setup\0*.ini\0All Files\0*.*\0"); if (!v.empty()) runImport(o, v[0]); return; } if (c < 0 || c == 3) return; rememberForUndo(); if (c == 1) cfg.items.insert(cfg.items.end(), n.items.begin(), n.items.end()); else { n.primary = cfg.primary; cfg = n; } changed(); dockReloadIcons(); binChanged(); if (!testMode) trayNote(L"ObjectDock Imported", rep);
}

static HMENU sub(HMENU m, const wchar_t* t) { HMENU s = CreatePopupMenu(); AppendMenu(m, MF_POPUP, (UINT_PTR)s, t); return s; }
static void put(HMENU m, UINT id, const Str& t, bool tick = false, bool on = true) { AppendMenu(m, MF_STRING | (tick ? MF_CHECKED : 0) | (on ? 0 : MF_GRAYED), id, t.c_str()); }
static int popup(HMENU m, POINT p) { dockHoldOpen(true); SetForegroundWindow(hMain); SetTimer(hMain, 99, 15, 0); int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, hMain, 0); KillTimer(hMain, 99); PostMessage(hMain, WM_NULL, 0, 0); DestroyMenu(m); return c; }
static bool haveBin() { for (auto& i : cfg.items) if (i.type == IT_BIN) return true; return false; }
static Item bare(int type) { Item i; i.id = newId(); i.type = type; if (type == IT_BIN) i.title = L"Recycle Bin"; return i; }

static bool addCommand(int c, int at) {
    if (c == 20) { auto v = pickFiles(0, L"Add Apps Or Files", false, true); std::vector<Item> n; for (auto& s : v) n.push_back(itemFromPath(s)); if (!n.empty()) addItems(n, at); } else if (c == 21) { auto v = pickFiles(0, L"Add A Folder", true, false); if (!v.empty()) addItems({ itemFromPath(v[0]) }, at); }
    else if (c == 22) addItems({ bare(IT_SEPARATOR) }, at); else if (c == 23) addItems({ bare(IT_BIN) }, at); else if (c == 24) { Item i = itemFromPath(L"::{20D04FE0-3AEA-1069-A2D8-08002B30309D}"); addItems({ i }, at); } else return false; return true;
}
static void addMenu(HMENU m) { HMENU a = sub(m, L"Add"); put(a, 20, L"App Or File…"); put(a, 21, L"Folder…"); put(a, 24, L"This PC"); put(a, 22, L"Separator"); put(a, 23, L"Recycle Bin", false, !haveBin()); }

void dockMenu(POINT p) {
    HMENU m = CreatePopupMenu(); put(m, 1, L"Settings…"); SetMenuDefaultItem(m, 1, FALSE); AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, 2, L"Lock The Dock", cfg.locked); if (!cfg.locked) addMenu(m);
    HMENU e = sub(m, L"Position"); put(e, 30 + ABE_TOP, L"Top", cfg.edge == ABE_TOP); put(e, 30 + ABE_BOTTOM, L"Bottom", cfg.edge == ABE_BOTTOM); put(e, 30 + ABE_LEFT, L"Left", cfg.edge == ABE_LEFT); put(e, 30 + ABE_RIGHT, L"Right", cfg.edge == ABE_RIGHT);
    HMENU h = sub(m, L"Showing"); const wchar_t* mo[] = { L"Auto-Hide", L"Always On Top", L"Always Visible", L"On The Desktop" }; for (int i = 0; i < 4; i++) put(h, 40 + i, mo[i], cfg.mode == i); auto sc = screens(); HMENU s = sub(m, L"Screen"); put(s, 50, L"Follow Primary Screen", cfg.primary); for (size_t i = 0; i < sc.size() && i < 9; i++) put(s, 51 + (UINT)i, sc[i].name, !cfg.primary && sc[i].id == cfg.monitor);
    AppendMenu(m, MF_SEPARATOR, 0, 0); fencesMenu(m); AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, 3, L"Undo Last Change", false, undoAvailable()); put(m, 4, L"Restore A Backup…"); put(m, 5, L"Import From ObjectDock…"); setupsMenu(m); AppendMenu(m, MF_SEPARATOR, 0, 0); Str up = updateLook().newer; if (!up.empty()) put(m, 6, L"Update To " + up + L"…"); put(m, 9, L"Exit StormDock"); int c = popup(m, p);
    if (c == 1) openSettings(0); else if (c == 2) { rememberForUndo(); cfg.locked = !cfg.locked; changed(); } else if (c == 3) { if (undoLast()) { changed(); dockReloadIcons(); binChanged(); } } else if (c == 4) openSettings(3); else if (c == 5) runImport(0, L""); else if (c == 6) openSettings(5); else if (c == 9) PostMessage(hMain, WM_CLOSE, 0, 0); else if (c >= 30 && c < 34) { rememberForUndo(); cfg.edge = c - 30; changed(); } else if (c >= 40 && c < 44) { rememberForUndo(); cfg.mode = c - 40; changed(); } else if (c == 50) { rememberForUndo(); cfg.primary = true; changed(); } else if (c > 50 && c <= 50 + (int)sc.size()) { rememberForUndo(); cfg.primary = false; cfg.monitor = sc[c - 51].id; changed(); } else if (!setupsCommand(c) && !fencesCommand(c)) addCommand(c, -1); dockHoldOpen(false);
}

void dockItemMenu(int n, POINT p) {
    Item i = cfg.items[n]; HMENU m = CreatePopupMenu(); bool path = i.type == IT_SHORTCUT && i.target.find(L"shell:") != 0 && i.target.find(L"://") == Str::npos;
    if (i.type != IT_SEPARATOR) { put(m, 1, L"Open"); SetMenuDefaultItem(m, 1, FALSE); } if (path && !_wcsicmp(PathFindExtension(i.target.c_str()), L".exe")) put(m, 2, L"Run As Administrator"); if (path) put(m, 3, L"Open File Location"); if (i.type == IT_BIN) put(m, 6, L"Empty Recycle Bin…"); if (i.type != IT_SEPARATOR) { AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, 7, L"Change Icon…"); put(m, 4, L"Edit…"); }
    put(m, 5, i.type == IT_SEPARATOR ? L"Remove This Separator" : i.type == IT_BIN ? L"Remove The Recycle Bin" : L"Remove This Shortcut");       // there when locked too: nobody picks it by accident, and Undo Last Change brings it back
    if (!cfg.locked) { AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, 22, L"Add Separator Here"); addMenu(m); } AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, 8, L"Lock The Dock", cfg.locked); put(m, 9, L"Dock Settings…"); int c = popup(m, p); int at = -1; for (int k = 0; k < (int)cfg.items.size(); k++) if (cfg.items[k].id == i.id) at = k;
    if (at < 0) c = 0; if (c == 1) launch(i, false); else if (c == 2) launch(i, true); else if (c == 3) openLocation(i);
    else if (c == 4) openEditor(i.id); else if (c == 5) { rememberForUndo(); cfg.items.erase(cfg.items.begin() + at); dockClosing(at, i.type == IT_SEPARATOR); changed(); } else if (c == 6) { SHEmptyRecycleBin(hMain, 0, 0); binChanged(); } else if (c == 7) { if (i.type == IT_BIN) openEditor(i.id); else { UINT id = i.id; openPicker(0, i.icon, [id](const Str& s) { for (auto& k : cfg.items) if (k.id == id) { rememberForUndo(); k.icon = s; changed(); dockReloadIcons(); break; } }); } } else if (c == 8) { rememberForUndo(); cfg.locked = !cfg.locked; changed(); } else if (c == 9) openSettings(0); else if (c) addCommand(c, at + 1); dockHoldOpen(false);
}

static LRESULT CALLBACK mainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == taskbarMsg && taskbarMsg) { trayAdd(); dockTaskbarBack(); return 0; } if (m == openMsg && openMsg) { openSettings(0); return 0; } if (hMain && skinsMessage(m, w, l)) return 1; if (hMain && dockMessage(m, w, l)) return 0;
    switch (m) {
    case WM_APP_SECOND: { static bool told = false; if (l && !told) trayNote(L"Second Backup Folder Can't Be Reached", L"Your settings are saved and in the main backup folder. The second copies will be added when " + cfg.backupDir + L" is back."); told = l != 0; return 0; }
    case WM_TIMER: if (w == 99) dockFrame(); return 0;     // menus run their own loop, so the main one can't animate
    case WM_APP_TRAY: { UINT e = LOWORD(l); if (e == NIN_SELECT || e == NIN_KEYSELECT) dockReveal(true); else if (e == WM_LBUTTONDBLCLK) openSettings(0); else if (e == NIN_BALLOONUSERCLICK && notePage >= 0) openSettings(notePage); else if (e == WM_CONTEXTMENU) { POINT p{ GET_X_LPARAM(w), GET_Y_LPARAM(w) }; dockMenu(p); } return 0; }
    case WM_APP_BIN: { LONG ev; PIDLIST_ABSOLUTE* p; HANDLE k = SHChangeNotification_Lock((HANDLE)w, (DWORD)l, &p, &ev); if (k) SHChangeNotification_Unlock(k); binChanged(); return 0; }
    case WM_DISPLAYCHANGE: dockDisplayChanged(); fencesDisplay(); skinsWallpaper(); return 0; case WM_DEVICECHANGE: if (w == 0x8000 || w == 0x8004) dockReloadIcons(); return TRUE;
    case WM_SETTINGCHANGE: if (w == SPI_SETDESKWALLPAPER) { fencesWallpaper(); skinsWallpaper(); } if (w == SPI_SETWORKAREA) { dockDisplayChanged(); fencesDisplay(); } else if (l && !wcscmp((PCWSTR)l, L"ImmersiveColorSet")) { taskbarColours(); static bool was = transparencyOn(); if (was != transparencyOn()) { was = !was; dockLayout(); } else dockRedraw(); uiRefresh(); } return 0;
    case WM_DWMCOLORIZATIONCOLORCHANGED: dockRedraw(); fencesApply(); return 0; case WM_ENDSESSION: if (w) { skinsStop(); Shell_NotifyIcon(NIM_DELETE, &tray); } return 0; case WM_CLOSE: DestroyWindow(h); return 0; case WM_DESTROY: SHChangeNotifyDeregister(binReg); Shell_NotifyIcon(NIM_DELETE, &tray); skinsStop(); fencesStop(); dockDestroy(); PostQuitMessage(0); return 0;
    }
    return DefWindowProc(h, m, w, l);
}

int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, PWSTR, int) {
    hInst = hi; int n; PWSTR* a = CommandLineToArgvW(GetCommandLine(), &n); int code = 0; if (fencesArg(a, n, code) || skinsArg(a, n, code)) return code; Str imp, icons, set; for (int i = 1; i < n; i++) { Str s = a[i]; if (s == L"--data" && i + 1 < n) dataDir = a[++i], ownData = true; else if (s == L"--test") testMode = true; else if (s == L"--import" && i + 1 < n) imp = a[++i]; else updateArg(a, n, i); }
    if (dataDir.empty()) { PWSTR p = 0; SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, 0, &p); dataDir = Str(p) + L"\\StormDock"; CoTaskMemFree(p); }
    Str key = dataDir; CharLowerBuff(&key[0], (DWORD)key.size()); for (auto& c : key) if (c == L'\\') c = L'/'; openMsg = RegisterWindowMessage((L"StormDockOpen " + key).c_str()); taskbarMsg = RegisterWindowMessage(L"TaskbarCreated"); HANDLE single = CreateMutex(0, FALSE, (L"Local\\StormDock " + key).c_str()); if (GetLastError() == ERROR_ALREADY_EXISTS) { AllowSetForegroundWindow(ASFW_ANY); PostMessage(HWND_BROADCAST, openMsg, 0, 0); return 0; }
    if (FAILED(OleInitialize(0))) return 1; INITCOMMONCONTROLSEX ic{ sizeof ic, ICC_STANDARD_CLASSES }; InitCommonControlsEx(&ic); { ComPtr<ID2D1Factory1> f; if (SUCCEEDED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, f.GetAddressOf()))) d2d = f; } DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown**)dwrite.GetAddressOf()); CoCreateInstance(CLSID_WICImagingFactory, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)); if (!d2d || !dwrite || !wic) return 1;
    darkMenus();
    Str note; bool had = loadConfig(note); WNDCLASS c{}; c.lpfnWndProc = mainProc; c.hInstance = hi; c.lpszClassName = L"StormDockMain"; RegisterClass(&c); HWND w = CreateWindowEx(WS_EX_TOOLWINDOW, L"StormDockMain", L"StormDock", WS_POPUP, 0, 0, 0, 0, 0, 0, hi, 0); hMain = w; ChangeWindowMessageFilterEx(w, taskbarMsg, MSGFLT_ALLOW, 0); trayAdd();
    if (!had) { cfg = Config(); cfg.items = { bare(IT_BIN) }; if (!imp.empty()) { Str r; importObjectDock(imp, cfg, r); } } dockCreate(); if (!had) { changed(); dockReloadIcons(); } fencesStart(); skinsApply();
    PIDLIST_ABSOLUTE bin = 0; if (SUCCEEDED(SHGetKnownFolderIDList(FOLDERID_RecycleBinFolder, 0, 0, &bin))) { SHChangeNotifyEntry e{ bin, TRUE }; binReg = SHChangeNotifyRegister(w, SHCNRF_ShellLevel | SHCNRF_InterruptLevel | SHCNRF_NewDelivery, SHCNE_CREATE | SHCNE_DELETE | SHCNE_MKDIR | SHCNE_RMDIR | SHCNE_RENAMEITEM | SHCNE_RENAMEFOLDER | SHCNE_UPDATEDIR | SHCNE_UPDATEITEM | SHCNE_UPDATEIMAGE, WM_APP_BIN, 1, &e); ILFree(bin); }
    updateStart(); if (!note.empty()) trayNote(L"StormDock Restored Its Settings", note);
    if (!had && imp.empty() && !testMode) { Str od = findObjectDock(); if (!od.empty() && ask(0, L"Import Your ObjectDock Setup?", L"StormDock found your ObjectDock icons and settings. ObjectDock itself isn't changed.", { L"Import", L"Start Empty" }) == 0) { cfg.items.clear(); runImport(0, od); } dockReveal(true); }
    MSG m; for (;;) {
        while (PeekMessage(&m, 0, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) { updateFinish(single); OleUninitialize(); ExitProcess(0); } if (!uiMessage(&m)) { TranslateMessage(&m); DispatchMessage(&m); } }
        if (dockFrame()) dockWait(); else WaitMessage();        // draw in step with the screen while moving, otherwise sleep
    }
}
