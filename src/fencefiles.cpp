// Fences' work with files: reading a folder, the moving, copying and renaming the user asks for, and Windows' own right-click menu.
#include "fences.h"

int kindOf(const Str& p, bool folder) {
    if (folder || p.find(L"::") == 0) return FK_FOLDERS; Str e = lower(PathFindExtension(p.c_str()));
    if (e == L".url") { wchar_t u[600] = L""; GetPrivateProfileString(L"InternetShortcut", L"URL", L"", u, 600, p.c_str()); return !_wcsnicmp(u, L"http", 4) ? FK_LINKS : FK_APPS; }
    if (e == L".lnk") {                             // by what it points to, going by the name alone
        ComPtr<IShellLink> l; ComPtr<IPersistFile> f; wchar_t b[2048] = L""; CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)); if (l && SUCCEEDED(l.As(&f)) && SUCCEEDED(f->Load(p.c_str(), STGM_READ))) l->GetPath(b, 2048, 0, SLGP_RAWPATH);
        if (!b[0]) return FK_APPS; WIN32_FIND_DATA d{}; if (SUCCEEDED(l->GetPath(0, 0, &d, 0)) && d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) return FK_FOLDERS; Str t = b; if (lower(PathFindExtension(t.c_str())) == L".lnk" || lower(PathFindExtension(t.c_str())) == L".url") return FK_APPS; int k = *PathFindExtension(t.c_str()) ? kindOf(t, false) : FK_FOLDERS; return k == FK_REST ? FK_APPS : k;
    }
    static const struct { int k; const wchar_t* e; } known[] = { { FK_APPS, L".exe.com.bat.cmd.ps1.msc.appref-ms.jar.vbs.ahk." }, { FK_ARCHIVES, L".zip.7z.rar.tar.gz.bz2.xz.zst.cab.iso.img.msi.msix.msixbundle.appx.apk.deb.rpm." }, { FK_DOCS, L".doc.docx.docm.pdf.txt.rtf.odt.xls.xlsx.xlsm.xlsb.csv.ods.ppt.pptx.odp.md.epub.mobi.log.accdb.mdb.one.pub.vsdx." }, { FK_PICTURES, L".jpg.jpeg.png.gif.bmp.webp.heic.avif.tif.tiff.svg.psd.xcf.ico.raw.cr2.nef.dng." }, { FK_VIDEOS, L".mp4.mkv.avi.mov.wmv.webm.m4v.mpg.mpeg.ts.m2ts.flv.vob." }, { FK_MUSIC, L".mp3.flac.wav.m4a.m4b.aac.ogg.opus.wma.aiff.alac.mid.m3u.m3u8." }, { FK_LINKS, L".website.html.htm.mht." } };
    if (e.size() > 1) for (auto& k : known) if (Str(k.e).find(e + L".") != Str::npos) return k.k; return FK_REST;
}

// Never on a UI thread: a folder can be on another PC, and nothing there is touched until it has answered.
void folderRead(int id, const Str& folder, ULONG oldReg, HWND to) {
    SHELLSTATE ss{}; SHGetSetSettings(&ss, SSF_SHOWEXTENSIONS | SSF_SHOWALLOBJECTS, FALSE); bool ext = ss.fShowExtensions, all = ss.fShowAllObjects;
    background([=] {
        auto* r = new FolderList; r->id = id; r->folder = folder; r->reg = oldReg; Str dir = expand(folder), host = netHost(dir); if (dir.back() == L'\\') dir.pop_back();
        if (!netUp(host, 10000, 6000)) r->offline = true;
        else {
            WIN32_FIND_DATA f; HANDLE h = FindFirstFileEx((dir + L"\\*").c_str(), FindExInfoBasic, &f, FindExSearchNameMatch, 0, FIND_FIRST_EX_LARGE_FETCH); r->ok = h != INVALID_HANDLE_VALUE || GetLastError() == ERROR_FILE_NOT_FOUND;
            if (h != INVALID_HANDLE_VALUE) { do {
                if (!wcscmp(f.cFileName, L".") || !wcscmp(f.cFileName, L"..") || (f.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) && (!all || f.dwFileAttributes & FILE_ATTRIBUTE_SYSTEM)) continue; if (r->v.size() >= 1000) { r->more = true; break; }
                DeskItem d; d.path = dir + L"\\" + f.cFileName; d.name = f.cFileName; d.folder = (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0; d.ghost = (f.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN) != 0; d.time = (ULONGLONG)f.ftLastWriteTime.dwHighDateTime << 32 | f.ftLastWriteTime.dwLowDateTime; Str e = lower(PathFindExtension(f.cFileName));
                d.kind = d.folder ? FK_FOLDERS : e == L".lnk" || e == L".url" ? FK_APPS : kindOf(d.path, false); if (!d.folder && d.name.size() > e.size() && (e == L".lnk" || e == L".url" || !ext && d.kind != FK_REST)) d.name.resize(d.name.size() - e.size()); r->v.push_back(d);
            } while (FindNextFile(h, &f)); FindClose(h); }
            if (r->ok && !r->reg) if (PIDLIST_ABSOLUTE p = SHSimpleIDListFromPath(dir.c_str())) { SHChangeNotifyEntry e{ p, FALSE }; r->reg = SHChangeNotifyRegister(to, SHCNRF_ShellLevel | SHCNRF_InterruptLevel | SHCNRF_NewDelivery, SHCNE_CREATE | SHCNE_DELETE | SHCNE_MKDIR | SHCNE_RMDIR | SHCNE_RENAMEITEM | SHCNE_RENAMEFOLDER | SHCNE_UPDATEDIR | SHCNE_UPDATEITEM, WM_F_FOLDERCHANGE + id % 500, 1, &e); ILFree(p); }
        }
        if (!PostMessage(to, WM_F_FOLDER, 0, (LPARAM)r)) { if (r->reg) SHChangeNotifyDeregister(r->reg); delete r; }
    });
}
void folderForget(ULONG reg) { if (reg) background([reg] { SHChangeNotifyDeregister(reg); }); }

// ---- what the user asks for ----
void fileWork(int what, std::vector<Str> from, const Str& to, bool wait) {
    HANDLE done = wait ? CreateEvent(0, TRUE, FALSE, 0) : 0, tell = 0; if (done) DuplicateHandle(GetCurrentProcess(), done, GetCurrentProcess(), &tell, 0, FALSE, DUPLICATE_SAME_ACCESS);
    background([=] {
        bool ok = reachable(to); for (auto& f : from) { if (!ok) break; bool seen = false; for (auto& g : from) { if (&g == &f) break; if (netHost(g) == netHost(f)) seen = true; } if (!seen) ok = reachable(f); }
        Str dir = to; if (dir.back() == L'\\') dir.pop_back();
        if (ok && what == FW_LINK) for (auto& f : from) {
            bool web = f.find(L"://") != Str::npos; size_t s = f.find(L"://"); Str name = web ? f.substr(s + 3, f.find_first_of(L"/?#:", s + 3) - s - 3) : Str(PathFindFileName(f.c_str())); if (!web && (name.size() < 3 || name.find(L'\\') != Str::npos)) name = f.substr(0, 1) + L" Drive"; for (auto& c : name) if (wcschr(L"\\/:*?\"<>|", c)) c = L'-';
            wchar_t p[MAX_PATH * 2]; Str ext = web ? L".url" : L".lnk", base = name + (web ? L"" : L" - Shortcut"); swprintf_s(p, L"%s\\%s%s", dir.c_str(), base.substr(0, 150).c_str(), ext.c_str()); for (int n = 2; PathFileExists(p) && n < 100; n++) swprintf_s(p, L"%s\\%s (%d)%s", dir.c_str(), base.substr(0, 150).c_str(), n, ext.c_str());
            if (web) { WritePrivateProfileString(L"InternetShortcut", L"URL", f.c_str(), p); SHChangeNotify(SHCNE_CREATE, SHCNF_PATHW, p, 0); continue; }
            ComPtr<IShellLink> l; ComPtr<IPersistFile> k; CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)); if (l && SUCCEEDED(l->SetPath(f.c_str())) && SUCCEEDED(l.As(&k)) && FAILED(k->Save(p, TRUE))) { ask(0, L"The Shortcut Couldn't Be Made", L"Windows wouldn't write to " + dir + L".", { L"OK" }, true); break; }
        }
        else if (ok) {
            ComPtr<IFileOperation> o; ComPtr<IShellItem> d; if (SUCCEEDED(CoCreateInstance(CLSID_FileOperation, 0, CLSCTX_ALL, IID_PPV_ARGS(&o))) && SUCCEEDED(SHCreateItemFromParsingName((dir.size() == 2 ? dir + L"\\" : dir).c_str(), 0, IID_PPV_ARGS(&d)))) {
                o->SetOperationFlags(FOF_ALLOWUNDO | FOFX_ADDUNDORECORD | FOFX_SHOWELEVATIONPROMPT | FOF_NOCONFIRMMKDIR); int n = 0; for (auto& f : from) { ComPtr<IShellItem> s; if (SUCCEEDED(SHCreateItemFromParsingName(f.c_str(), 0, IID_PPV_ARGS(&s))) && SUCCEEDED(what == FW_MOVE ? o->MoveItem(s.Get(), d.Get(), 0, 0) : o->CopyItem(s.Get(), d.Get(), 0, 0))) n++; } if (n) o->PerformOperations();
            } else ask(0, L"That Folder Can't Be Found", to, { L"OK" }, true);
        }
        if (tell) { SetEvent(tell); CloseHandle(tell); }
    });
    if (!done) return; for (;;) { if (MsgWaitForMultipleObjects(1, &done, FALSE, INFINITE, QS_ALLINPUT) == WAIT_OBJECT_0) break; MSG m; while (PeekMessage(&m, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessage(&m); } } CloseHandle(done);
}
void fileRename(const Str& path, const Str& name) {
    background([=] { if (!reachable(path)) return; ComPtr<IFileOperation> o; ComPtr<IShellItem> s; if (SUCCEEDED(CoCreateInstance(CLSID_FileOperation, 0, CLSCTX_ALL, IID_PPV_ARGS(&o))) && SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), 0, IID_PPV_ARGS(&s)))) { o->SetOperationFlags(FOF_ALLOWUNDO | FOFX_ADDUNDORECORD | FOFX_SHOWELEVATIONPROMPT); if (SUCCEEDED(o->RenameItem(s.Get(), name.c_str(), 0))) o->PerformOperations(); } });
}
void fileRecycle(std::vector<Str> f) {              // asks or not as Windows is set to, and warns before anything that would be gone for good
    background([=] { ComPtr<IFileOperation> o; if (f.empty() || !reachable(f[0]) || FAILED(CoCreateInstance(CLSID_FileOperation, 0, CLSCTX_ALL, IID_PPV_ARGS(&o)))) return; o->SetOperationFlags(FOF_ALLOWUNDO | FOF_WANTNUKEWARNING | FOFX_ADDUNDORECORD | FOFX_RECYCLEONDELETE | FOFX_SHOWELEVATIONPROMPT); int n = 0; for (auto& p : f) { ComPtr<IShellItem> s; if (SUCCEEDED(SHCreateItemFromParsingName(p.c_str(), 0, IID_PPV_ARGS(&s))) && SUCCEEDED(o->DeleteItem(s.Get(), 0))) n++; } if (n) o->PerformOperations(); });
}

// ---- Windows' own menu ----
// Shown by a short-lived copy of StormDock, because the menu loads add-ons from other programs and a bad one could take the dock down with it.
bool openShellMenu(HWND reply, POINT p, const std::vector<Str>& paths, bool desk, bool out, const std::vector<std::pair<int, Str>>& fences, bool more) {
    SECURITY_ATTRIBUTES sa{ sizeof sa, 0, TRUE }; HANDLE rd, wr; if (!CreatePipe(&rd, &wr, &sa, 1 << 20)) return false; SetHandleInformation(wr, HANDLE_FLAG_INHERIT, 0); wchar_t me[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH);
    Str l = L"\"" + Str(me) + L"\" --fence-menu " + std::to_wstring((UINT_PTR)reply) + L" " + std::to_wstring(p.x) + L" " + std::to_wstring(p.y) + L" " + (desk ? L"1" : L"0") + L" " + (more ? L"1" : L"0") + L" " + std::to_wstring((UINT_PTR)rd);
    STARTUPINFO si{ sizeof si }; si.dwFlags = STARTF_FORCEOFFFEEDBACK; PROCESS_INFORMATION pi{}; bool ok = CreateProcess(me, &l[0], 0, 0, TRUE, 0, 0, 0, &si, &pi) != 0; CloseHandle(rd);
    if (ok) { AllowSetForegroundWindow(pi.dwProcessId); Str t; if (out) t += L"O\n"; for (auto& f : fences) t += L"F" + std::to_wstring(f.first) + L" " + f.second + L"\n"; for (auto& q : paths) t += L"P" + q + L"\n"; DWORD n; WriteFile(wr, t.data(), (DWORD)t.size() * 2, &n, 0); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); }
    CloseHandle(wr); return ok;
}

static ComPtr<IContextMenu> shown; static ComPtr<IContextMenu2> shown2; static ComPtr<IContextMenu3> shown3; static HWND menuFrom;
static LRESULT CALLBACK menuProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER && !IsWindow(menuFrom)) { EndMenu(); return 0; }        // StormDock has closed
    if (m == WM_INITMENUPOPUP || m == WM_DRAWITEM || m == WM_MEASUREITEM || m == WM_MENUCHAR) { LRESULT r = 0; if (shown3 && SUCCEEDED(shown3->HandleMenuMsg2(m, w, l, &r))) return r; if (shown2 && m != WM_MENUCHAR && SUCCEEDED(shown2->HandleMenuMsg(m, w, l))) return 0; } return DefWindowProc(h, m, w, l);
}
int menuMain(HWND reply, POINT at, bool desk, bool more, HANDLE pipe) {
    Str t; for (;;) { wchar_t b[4096]; DWORD n = 0; if (!ReadFile(pipe, b, sizeof b, &n, 0) || !n) break; t.append(b, n / 2); } CloseHandle(pipe); if (FAILED(OleInitialize(0))) return 1; darkMenus();
    std::vector<Str> paths; std::vector<std::pair<int, Str>> fences; bool out = false; for (size_t p = 0; p < t.size(); ) { size_t e = t.find(L'\n', p); if (e == Str::npos) break; Str l = t.substr(p, e - p); p = e + 1; if (l == L"O") out = true; else if (l[0] == L'P') paths.push_back(l.substr(1)); else if (l[0] == L'F') { size_t s = l.find(L' '); fences.push_back({ _wtoi(l.c_str() + 1), l.substr(s + 1) }); } } if (paths.empty()) return 1;
    LONG refs = 0; ComPtr<IUnknown> life; SHCreateThreadRef(&refs, &life); SHSetThreadRef(life.Get()); SHSetInstanceExplorer(life.Get());        // so this stays until work started from the menu has finished
    WNDCLASS c{}; c.lpfnWndProc = menuProc; c.hInstance = hInst; c.lpszClassName = L"StormDockMenu"; RegisterClass(&c); HWND w = CreateWindowEx(WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, at.x, at.y, 0, 0, 0, 0, hInst, 0); ShowWindow(w, SW_SHOWNA); SetForegroundWindow(w);
    // Icons from both desktop folders can be chosen together, as in Explorer, because they are looked up through the desktop itself.
    ComPtr<IShellFolder> f; std::vector<PITEMID_CHILD> id; std::vector<PIDLIST_ABSOLUTE> whole;
    if (desk) { SHGetDesktopFolder(&f); ComPtr<IEnumIDList> e; PITEMID_CHILD p; if (f && f->EnumObjects(0, SHCONTF_FOLDERS | SHCONTF_NONFOLDERS | SHCONTF_INCLUDEHIDDEN | SHCONTF_INCLUDESUPERHIDDEN, &e) == S_OK) while (e->Next(1, &p, 0) == S_OK) { STRRET s; PWSTR n = 0; bool want = false; if (SUCCEEDED(f->GetDisplayNameOf(p, SHGDN_FORPARSING, &s)) && SUCCEEDED(StrRetToStr(&s, p, &n))) { for (auto& q : paths) if (!_wcsicmp(q.c_str(), n)) want = true; CoTaskMemFree(n); } if (want) id.push_back(p); else CoTaskMemFree(p); } }
    else for (auto& q : paths) { PIDLIST_ABSOLUTE p = 0; PCUITEMID_CHILD k; if (FAILED(SHParseDisplayName(q.c_str(), 0, &p, 0, 0))) continue; ComPtr<IShellFolder> pf; if (SUCCEEDED(SHBindToParent(p, IID_PPV_ARGS(&pf), &k))) { if (!f) f = pf; id.push_back(ILCloneChild(k)); } whole.push_back(p); }
    HMENU m = CreatePopupMenu(); UINT cmd = 0; if (id.size() == paths.size() && f && SUCCEEDED(f->GetUIObjectOf(w, (UINT)id.size(), (PCUITEMID_CHILD_ARRAY)id.data(), IID_IContextMenu, 0, (void**)shown.GetAddressOf()))) { shown.As(&shown2); shown.As(&shown3); shown->QueryContextMenu(m, 0, 1, 0x6FFF, CMF_NORMAL | CMF_CANRENAME | CMF_ITEMMENU | (more ? CMF_EXTENDEDVERBS : 0)); }
    if (out || !fences.empty()) { int at2 = 0; if (!fences.empty()) { HMENU s = CreatePopupMenu(); for (auto& k : fences) { Str n = k.second; for (size_t i = 0; (i = n.find(L'&', i)) != Str::npos; i += 2) n.insert(i, 1, L'&'); AppendMenu(s, 0, 0x7000 + 10 + k.first, n.c_str()); } InsertMenu(m, at2++, MF_BYPOSITION | MF_POPUP, (UINT_PTR)s, L"Move To Fence"); } if (out) InsertMenu(m, at2++, MF_BYPOSITION, 0x7000, L"Take Out Of This Fence"); if (GetMenuItemCount(m) > at2) InsertMenu(m, at2, MF_BYPOSITION | MF_SEPARATOR, 0, 0); }
    // Only StormDock was clicked, so only it can surely bring this to the front. A menu that isn't in front ignores the keyboard and stays when you click elsewhere, so then none is shown.
    DWORD_PTR r; if (GetForegroundWindow() != w) SendMessageTimeout(reply, WM_F_FRONT, (WPARAM)w, 0, SMTO_ABORTIFHUNG, 1000, &r); menuFrom = reply; SetTimer(w, 1, 500, 0);
    if (GetForegroundWindow() == w && GetMenuItemCount(m)) cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, 0, w, 0); int say = 0;
    if (cmd == 0x7000) say = MC_OUT; else if (cmd > 0x7000) say = MC_FENCE + (int)cmd - 0x7000 - 10;
    else if (cmd) {
        wchar_t v[80] = L""; if (FAILED(shown->GetCommandString(cmd - 1, GCS_VERBW, 0, (LPSTR)v, 80))) v[0] = 0; if (!_wcsicmp(v, L"rename")) say = MC_RENAME;
        else { CMINVOKECOMMANDINFOEX i{ sizeof i }; i.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE | (GetKeyState(VK_SHIFT) < 0 ? CMIC_MASK_SHIFT_DOWN : 0) | (GetKeyState(VK_CONTROL) < 0 ? CMIC_MASK_CONTROL_DOWN : 0); i.hwnd = w; i.lpVerb = MAKEINTRESOURCEA(cmd - 1); i.lpVerbW = MAKEINTRESOURCEW(cmd - 1); i.nShow = SW_SHOWNORMAL; i.ptInvoke = at; shown->InvokeCommand((CMINVOKECOMMANDINFO*)&i); }
    }
    PostMessage(reply, WM_F_MENU, say, 0); DestroyMenu(m); shown.Reset(); shown2.Reset(); shown3.Reset(); f.Reset(); for (auto p : id) ILFree(p); for (auto p : whole) ILFree(p); SHSetInstanceExplorer(0); SHSetThreadRef(0); life.Reset();
    while (refs > 0) { MSG q; MsgWaitForMultipleObjects(0, 0, FALSE, 500, QS_ALLINPUT); while (PeekMessage(&q, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&q); DispatchMessage(&q); } }
    OleFlushClipboard(); OleUninitialize(); ExitProcess(0);
}
