// Right-click menus with Windows' own choices in them. A short-lived copy of StormDock shows each one, because Windows' menu loads add-ons from other
// programs: one that crashes or hangs takes only that copy with it, and the person gets a plain menu instead. The dock and the taskbar never wait for it.
#include "rightmenu.h"
#include "startmenu.h"
#include <appmodel.h>
#include <atomic>
#include <powrprof.h>
#include <propkey.h>
#include <propvarutil.h>
#include <set>
void darkMenus(bool light); Str lower(Str); void background(std::function<void()>);
enum { WM_RIGHT_SAID = WM_APP + 90, WM_RIGHT_ENDED, WM_RIGHT_FRONT, WM_RIGHT_KEY }; enum { STUCK = 0x53, WAIT_FIRST = 6000, WAIT_LATER = 8000, WAIT_LONG = 60000 };

// ---- StormDock's side ----
static struct { UINT no = 0; RightMenu m; POINT at; bool plain = false, said = false; } R; static std::atomic<DWORD> helper{ 0 };
DWORD rightPid() { return helper; }
static Str hex(const std::vector<BYTE>& v) { Str o; wchar_t b[4]; for (BYTE c : v) { swprintf_s(b, L"%02x", c); o += b; } return o; }
static bool send(bool plain, bool patient) {
    R.no++; auto& m = R.m; SECURITY_ATTRIBUTES sa{ sizeof sa, 0, TRUE }; HANDLE rd, wr; if (!CreatePipe(&rd, &wr, &sa, 1 << 20)) return false; SetHandleInformation(wr, HANDLE_FLAG_INHERIT, 0); wchar_t me[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH); auto line = [](Str s) { for (auto& c : s) if (c == L'\n' || c == L'\r') c = L' '; return s + L"\n"; };
    Str t = line(L"F" + std::to_wstring(m.kind) + L" " + std::to_wstring(R.at.x) + L" " + std::to_wstring(R.at.y) + L" " + std::to_wstring((UINT_PTR)m.window) + L" " + std::to_wstring((UINT_PTR)m.owner) + L" " + std::to_wstring((UINT_PTR)m.back) + L" " + std::to_wstring((plain ? 1 : 0) | (patient ? 2 : 0) | (m.shift ? 4 : 0) | (m.keys ? 8 : 0) | (m.up ? 16 : 0) | (m.pinned ? 32 : 0) | (testMode ? 64 : 0)));
    t += line(L"N" + m.name); if (!m.item.empty()) t += line(L"P" + m.item); if (!m.id.empty()) t += line(L"I" + hex(m.id)); if (!m.second.empty()) t += line(L"S" + m.second); for (auto& a : m.ours) t += line(L"A" + std::to_wstring(a.id) + L" " + std::to_wstring(a.how) + L" " + a.text); if (t.size() > (1 << 18)) { CloseHandle(rd); CloseHandle(wr); return false; }
    Str l = L"\"" + Str(me) + L"\" --right-menu " + std::to_wstring((UINT_PTR)hMain) + L" " + std::to_wstring(R.no) + L" " + std::to_wstring((UINT_PTR)rd); STARTUPINFOEX si{}; si.StartupInfo.cb = sizeof si; si.StartupInfo.dwFlags = STARTF_FORCEOFFFEEDBACK; PROCESS_INFORMATION pi{}; SIZE_T z = 0; InitializeProcThreadAttributeList(0, 1, 0, &z); std::vector<BYTE> list(z); si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)list.data();        // it gets the pipe and nothing else of ours
    bool ok = InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &z) && UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, &rd, sizeof rd, 0, 0) && CreateProcess(me, &l[0], 0, 0, TRUE, EXTENDED_STARTUPINFO_PRESENT, 0, 0, &si.StartupInfo, &pi); DeleteProcThreadAttributeList(si.lpAttributeList); CloseHandle(rd);
    if (ok) {
        AllowSetForegroundWindow(pi.dwProcessId); helper = pi.dwProcessId; R.plain = plain; R.said = false; DWORD n; WriteFile(wr, t.data(), (DWORD)t.size() * 2, &n, 0); CloseHandle(pi.hThread);
        struct Wait { HANDLE h, w; UINT no; }; auto* k = new Wait{ pi.hProcess, 0, R.no }; if (!TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE in, void* v) { CallbackMayRunLong(in); std::unique_ptr<Wait> k((Wait*)v); WaitForSingleObject(k->h, INFINITE); DWORD c = 0; GetExitCodeProcess(k->h, &c); CloseHandle(k->h); PostMessage(hMain, WM_RIGHT_ENDED, k->no, c); }, k, 0)) { CloseHandle(k->h); delete k; }
    }
    CloseHandle(wr); return ok;
}
static void finish(int c) { helper = 0; R.said = true; auto f = std::move(R.m.done); R.m = {}; if (f) f(c); }
void rightMenu(POINT at, RightMenu m) { R.at = at; R.m = std::move(m); if (!send(false, false)) finish(RM_NOTHING); }
bool rightMessage(UINT m, WPARAM w, LPARAM l) {
    if (m == WM_RIGHT_FRONT) {        // only StormDock was clicked, so only it can surely bring the menu to the front
        HWND h = (HWND)w; DWORD p = 0; GetWindowThreadProcessId(h, &p); if (!p || p != helper) return true; SetForegroundWindow(h); if (GetForegroundWindow() != h) { INPUT i[2]{}; i[0].type = i[1].type = INPUT_KEYBOARD; i[0].ki.wVk = i[1].ki.wVk = 0xE8; i[1].ki.dwFlags = KEYEVENTF_KEYUP; SendInput(2, i, sizeof(INPUT)); SetForegroundWindow(h); } return true;
    }
    if (m == WM_RIGHT_KEY) { std::unique_ptr<std::function<void()>> f((std::function<void()>*)l); (*f)(); return true; }
    if (m == WM_RIGHT_SAID) { if ((UINT)w != R.no || R.said) return true; if ((int)l == RM_MORE) { if (!send(false, true)) finish(RM_NOTHING); return true; } finish((int)l); return true; }
    if (m == WM_RIGHT_ENDED) { if ((UINT)w != R.no || R.said) return true; DWORD c = (DWORD)l; if (!R.plain && (c == STUCK || c >= 0xC0000000) && (!R.m.owner || IsWindowVisible(R.m.owner) || R.m.owner == hMain) && send(true, false)) return true; finish(RM_NOTHING); return true; }       // an add-on hung or crashed: the same again without them
    return false;
}

// ---- the helper ----
namespace {
const wchar_t APPS[] = L"shell:AppsFolder\\"; const PROPERTYKEY TARGET{ { 0xB9B4B3FC, 0x2B51, 0x4A42, { 0xB5, 0xD8, 0x32, 0x41, 0x46, 0xAF, 0xCF, 0x25 } }, 2 };       // System.Link.TargetParsingPath
enum { SHELL_LAST = 0x6FFF, C_OURS = 0x7000, C_OWN = 0x7800 };
struct In { int kind = 0; POINT at{}; HWND window = 0, owner = 0, back = 0; bool plain = false, patient = false, shift = false, keys = false, up = false, pinned = false, test = false; Str name, item, second; std::vector<BYTE> id; std::vector<MenuAdd> ours; } in;
HWND w, reply; UINT no; std::atomic<ULONGLONG> alive{ 0 }; std::atomic<DWORD> allow{ 0 }; std::vector<std::function<void()>> own; std::vector<HBITMAP> maps; std::set<HMENU> mine; HMENU lazy = 0; ComPtr<IContextMenu> cm; ComPtr<IContextMenu2> cm2; ComPtr<IContextMenu3> cm3; ComPtr<IShellItem> theItem;
void say(int c) { PostMessage(reply, WM_RIGHT_SAID, no, c); }
void beat() { alive = GetTickCount64(); }
Str amp(Str s) { for (size_t k = 0; (k = s.find(L'&', k)) != Str::npos; k += 2) s.insert(k, 1, L'&'); return s; }
Str cut(const Str& s) { return s.size() > 70 ? s.substr(0, 68) + L"\u2026" : s; }
Str nameOf(IShellItem* i, SIGDN k) { PWSTR s = 0; Str o; if (i && SUCCEEDED(i->GetDisplayName(k, &s))) { o = s; CoTaskMemFree(s); } return o; }
Str text(IShellItem* i, const PROPERTYKEY& k) { ComPtr<IShellItem2> t; PWSTR s = 0; Str o; if (i && SUCCEEDED(i->QueryInterface(IID_PPV_ARGS(&t))) && SUCCEEDED(t->GetString(k, &s)) && s) { o = s; CoTaskMemFree(s); } return o; }
HBITMAP picture(HICON h, bool drop = true) {
    if (!h) return 0; int n = GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForWindow(w)); BITMAPINFO i{ { sizeof(BITMAPINFOHEADER), n, -n, 1, 32 } }; void* p = 0; HDC d = CreateCompatibleDC(0); HBITMAP b = CreateDIBSection(d, &i, 0, &p, 0, 0); if (b) { HGDIOBJ o = SelectObject(d, b); DrawIconEx(d, 0, 0, h, n, n, 0, 0, DI_NORMAL); GdiFlush(); auto* q = (UINT32*)p; bool any = false; for (int k = 0; k < n * n; k++) any |= q[k] >> 24 != 0; if (!any) for (int k = 0; k < n * n; k++) if (q[k]) q[k] |= 0xFF000000; SelectObject(d, o); maps.push_back(b); } DeleteDC(d); if (drop) DestroyIcon(h); return b;
}
HBITMAP pictureOf(PCIDLIST_ABSOLUTE id) { SHFILEINFO f{}; return id && SHGetFileInfo((LPCWSTR)id, 0, &f, sizeof f, SHGFI_PIDL | SHGFI_ICON | SHGFI_SMALLICON) ? picture(f.hIcon) : 0; }
HBITMAP pictureFor(const Str& path) { SHFILEINFO f{}; bool dir = !*PathFindExtension(path.c_str()); return SHGetFileInfo(path.c_str(), dir ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL, &f, sizeof f, SHGFI_USEFILEATTRIBUTES | SHGFI_ICON | SHGFI_SMALLICON) ? picture(f.hIcon) : 0; }       // by its kind alone: the file may be on a PC that is off
void line(HMENU m) { int n = GetMenuItemCount(m); if (n > 0 && !(GetMenuState(m, n - 1, MF_BYPOSITION) & MF_SEPARATOR)) AppendMenu(m, MF_SEPARATOR, 0, 0); }
void head(HMENU m, const Str& t) { AppendMenu(m, MF_GRAYED, 0, amp(t).c_str()); }
void put(HMENU m, const Str& t, std::function<void()> f, HBITMAP b = 0) { own.push_back(f); UINT c = C_OWN + (UINT)own.size() - 1; AppendMenu(m, 0, c, t.c_str()); if (b) { MENUITEMINFO i{ sizeof i }; i.fMask = MIIM_BITMAP; i.hbmpItem = b; SetMenuItemInfo(m, c, FALSE, &i); } }
void tidy(HMENU m) { for (int i = GetMenuItemCount(m) - 1; i >= 0; i--) if (GetMenuState(m, i, MF_BYPOSITION) & MF_SEPARATOR && (!i || i == GetMenuItemCount(m) - 1 || GetMenuState(m, i - 1, MF_BYPOSITION) & MF_SEPARATOR)) DeleteMenu(m, i, MF_BYPOSITION); }

bool opens = false;         // something is on its way that should come to the front
void winKey(WORD k) { opens = true; INPUT i[4]{}; WORD v[]{ VK_LWIN, k, k, VK_LWIN }; for (int n = 0; n < 4; n++) { i[n].type = INPUT_KEYBOARD; i[n].ki.wVk = v[n]; i[n].ki.dwFlags = n > 1 ? KEYEVENTF_KEYUP : 0; i[n].ki.dwExtraInfo = 0x53444D31; } SendInput(4, i, sizeof(INPUT)); }        // marked, so StormDock's own Start menu leaves it alone
bool shellRun(const Str& f, const wchar_t* verb = 0, const wchar_t* args = 0, PCIDLIST_ABSOLUTE id = 0, const wchar_t* dir = 0, int show = SW_SHOWNORMAL) {        // what opens may belong to a program already running, such as Explorer, and is to come to the front
    AllowSetForegroundWindow(ASFW_ANY); opens = true; SHELLEXECUTEINFO e{ sizeof e }; e.fMask = SEE_MASK_NOASYNC | 0x04000000; e.hwnd = 0; e.nShow = show; e.lpVerb = verb; e.lpParameters = args; e.lpDirectory = dir; if (id) { e.fMask |= SEE_MASK_IDLIST; e.lpIDList = (void*)id; } else { if (!reachable(f)) return false; e.lpFile = f.c_str(); } return ShellExecuteEx(&e) != 0;
}
void locate(const Str& f) { opens = true; AllowSetForegroundWindow(ASFW_ANY); if (reachable(f)) if (PIDLIST_ABSOLUTE d = ILCreateFromPath(f.c_str())) { SHOpenFolderAndSelectItems(d, 0, 0, 0); ILFree(d); } }
struct Link { Str path, args, dir, icon; DWORD flags = 0; };
bool linkOf(const Str& f, Link& o) { ComPtr<IShellLink> l; ComPtr<IPersistFile> p; if (FAILED(CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) || FAILED(l.As(&p)) || FAILED(p->Load(f.c_str(), STGM_READ | STGM_SHARE_DENY_NONE))) return false; wchar_t b[2048] = L""; l->GetPath(b, 2048, 0, SLGP_RAWPATH); o.path = expand(b); b[0] = 0; l->GetArguments(b, 2048); o.args = b; ComPtr<IShellLinkDataList> d; if (SUCCEEDED(l.As(&d))) d->GetFlags(&o.flags); return true; }
Str goes(const Str& f) { ComPtr<IShellLink> l; ComPtr<IPersistFile> p; PIDLIST_ABSOLUTE id = 0; PWSTR n = 0; Str o; if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) && SUCCEEDED(l.As(&p)) && SUCCEEDED(p->Load(f.c_str(), STGM_READ | STGM_SHARE_DENY_NONE)) && l->GetIDList(&id) == S_OK && id) { if (SUCCEEDED(SHGetNameFromIDList(id, SIGDN_DESKTOPABSOLUTEPARSING, &n))) { o = n; CoTaskMemFree(n); } ILFree(id); } for (auto& c : o) c = towupper(c); return o; }        // where a shortcut to a part of Windows leads
bool offline(const Str& f) {        // asked before Windows is, which would wait for it far longer
    if (f.empty() || f.find(L"shell:") == 0 || f.find(L"::") == 0) return false; Str p = expand(f), h = netHost(p); if (h.empty() && !_wcsicmp(PathFindExtension(p.c_str()), L".lnk")) { Link l; if (linkOf(p, l)) h = netHost(l.path); } return !h.empty() && !netUp(h, 10000, 1500);
}

// ---- which program a window or a pin belongs to ----
struct Of { Str app, exe, key; DWORD pid = 0; };         // app: what Windows knows it by. key: what opens it
Str exeOf(DWORD pid) { Str o; if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) { wchar_t b[1024]; DWORD n = 1024; if (QueryFullProcessImageName(h, 0, b, &n)) o = b; CloseHandle(h); } return o; }
Of ofWindow(HWND h) {
    Of o; GetWindowThreadProcessId(h, &o.pid); wchar_t c[64] = L""; GetClassName(h, c, 64); if (!wcscmp(c, L"ApplicationFrameWindow")) for (HWND k = 0; (k = FindWindowEx(h, k, L"Windows.UI.Core.CoreWindow", 0)) != 0;) { DWORD p = 0; GetWindowThreadProcessId(k, &p); if (p && p != o.pid) { o.pid = p; break; } } o.exe = exeOf(o.pid);
    ComPtr<IPropertyStore> s; PROPVARIANT v; PropVariantInit(&v); if (SUCCEEDED(SHGetPropertyStoreForWindow(h, IID_PPV_ARGS(&s))) && SUCCEEDED(s->GetValue(PKEY_AppUserModel_ID, &v)) && v.vt == VT_LPWSTR && v.pwszVal) o.app = v.pwszVal; PropVariantClear(&v);
    if (o.app.empty()) if (HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, o.pid)) { wchar_t b[300]; UINT32 n = 300; if (!GetApplicationUserModelId(p, &n, b)) o.app = b; CloseHandle(p); } if (o.app.empty() && !wcscmp(c, L"CabinetWClass")) o.app = L"Microsoft.Windows.Explorer"; return o;
}
bool same(const Of& a, const Of& b) { return !a.app.empty() && !b.app.empty() ? !_wcsicmp(a.app.c_str(), b.app.c_str()) : !a.exe.empty() && !_wcsicmp(a.exe.c_str(), b.exe.c_str()); }
bool isTask(HWND h) { if (!IsWindowVisible(h)) return false; LONG x = GetWindowLong(h, GWL_EXSTYLE); if (!(x & WS_EX_APPWINDOW) && (x & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE) || GetWindow(h, GW_OWNER))) return false; wchar_t t[4]; int c = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof c); return !c && InternalGetWindowText(h, t, 4) > 0; }
std::vector<HWND> windowsOf(const Of& o) { std::vector<HWND> v, r; EnumWindows([](HWND h, LPARAM l) -> BOOL { if (isTask(h)) ((std::vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&v); for (HWND h : v) if (same(o, ofWindow(h))) r.push_back(h); return r; }
ComPtr<IShellItem> appItem(const Str& id) { ComPtr<IShellItem> i; if (!id.empty()) SHCreateItemFromParsingName((APPS + id).c_str(), 0, IID_PPV_ARGS(&i)); return i; }
Str starter(const Str& exe) {        // ...\\Program\\app-1.2.3\\program.exe is started by ...\\Program\\program.exe, which is what is on the list and pinned
    size_t f = exe.rfind(L'\\'), d = f == Str::npos || !f ? f : exe.rfind(L'\\', f - 1); return d == Str::npos || f == Str::npos || _wcsnicmp(&exe[d + 1], L"app-", 4) ? Str() : exe.substr(0, d) + exe.substr(f);
}
void find(Of& o) {         // fills in what is missing from Windows' list of programs, going by the file
    if (!o.app.empty() && appItem(o.app)) { o.key = APPS + o.app; return; } o.key = o.exe; if (!o.app.empty() || o.exe.empty()) return; ComPtr<IShellItem> f, i; ComPtr<IEnumShellItems> e; if (FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, 0, IID_PPV_ARGS(&f))) || FAILED(f->BindToHandler(0, BHID_EnumItems, IID_PPV_ARGS(&e)))) return;
    Str over = starter(o.exe); while (e->Next(1, i.ReleaseAndGetAddressOf(), 0) == S_OK) if (Str t = text(i.Get(), TARGET); !_wcsicmp(t.c_str(), o.exe.c_str()) || !over.empty() && !_wcsicmp(t.c_str(), over.c_str())) { o.app = nameOf(i.Get(), SIGDN_PARENTRELATIVEPARSING); o.key = APPS + o.app; return; }
}
Str called(const Str& exe) { DWORD z, n = GetFileVersionInfoSize(exe.c_str(), &z); std::vector<BYTE> b(n); struct { WORD l, c; } *t; UINT k; wchar_t q[80]; wchar_t* s; if (n && GetFileVersionInfo(exe.c_str(), 0, n, b.data()) && VerQueryValue(b.data(), L"\\VarFileInfo\\Translation", (void**)&t, &k) && k >= 4) { swprintf_s(q, L"\\StringFileInfo\\%04x%04x\\FileDescription", t->l, t->c); if (VerQueryValue(b.data(), q, (void**)&s, &k) && k > 1 && *s) return s; } Str o = PathFindFileName(exe.c_str()); size_t d = o.rfind(L'.'); return d == Str::npos ? o : o.substr(0, d); }

// ---- a program's jump list ----
// Its recent files come from Windows by the front door. The lists and tasks a program makes for itself have no way in, so they are read from the file
// Windows keeps them in, and anything unexpected in there only means they are left out. Nothing is ever written.
UINT64 listNumber(Str s) { if (!s.empty()) CharUpperBuff(&s[0], (DWORD)s.size()); UINT64 c = ~0ull; const BYTE* p = (const BYTE*)s.data(); for (size_t i = 0; i < s.size() * 2; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0x92C64265D32139A4ull : c >> 1; } return c; }
struct Jump { Str name, path; ComPtr<IShellLink> link; bool line = false; }; struct Group { Str name; int known = 0; bool tasks = false; std::vector<Jump> v; };
Str plainText(const Str& s, const Str& app = L"") {        // a Store app may give a name as the number of a text in its own package
    Str q = s; if (q.find(L"ms-resource:") == 0) { Str f = app.substr(0, app.find(L'!')); UINT32 n = 1, z = 200; PWSTR one = 0; wchar_t b[200]; LONG e = f.empty() ? ERROR_NOT_FOUND : GetPackagesByPackageFamily(f.c_str(), &n, &one, &z, b); if (e || !n) return L""; q = L"@{" + Str(one) + L"?" + q + L"}"; }
    if (q.empty() || q[0] != L'@') return q; wchar_t b[300]; return SUCCEEDED(SHLoadIndirectString(q.c_str(), b, 300, 0)) ? Str(b) : Str();
}
bool readJump(IStream* s, Jump& j, const Str& app) {
    CLSID c; ULONG n; if (FAILED(s->Read(&c, sizeof c, &n)) || n != sizeof c || c != CLSID_ShellLink) return false; ComPtr<IPersistStream> p; if (FAILED(CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&j.link))) || FAILED(j.link.As(&p)) || FAILED(p->Load(s))) return false; ComPtr<IPropertyStore> q; if (SUCCEEDED(j.link.As(&q))) { PROPVARIANT v; PropVariantInit(&v); if (SUCCEEDED(q->GetValue(PKEY_AppUserModel_IsDestListSeparator, &v)) && v.vt == VT_BOOL && v.boolVal) j.line = true; PropVariantClear(&v); if (SUCCEEDED(q->GetValue(PKEY_Title, &v)) && v.vt == VT_LPWSTR && v.pwszVal) j.name = plainText(v.pwszVal, app); PropVariantClear(&v); }
    if (j.name.empty() && !j.line) { wchar_t b[2048] = L""; if (SUCCEEDED(j.link->GetDescription(b, 2048)) && b[0]) j.name = plainText(b, app); }
    if (j.name.empty() && !j.line && app.find(L'!') == Str::npos) { wchar_t b[2048] = L""; if (j.link->GetPath(b, 2048, 0, SLGP_RAWPATH) == S_OK && b[0]) { j.name = PathFindFileName(b); PathRemoveExtension(&j.name[0]); j.name = j.name.c_str(); } } return true;
}
bool customList(const Str& app, std::vector<Group>& out) {
    PWSTR r = 0; if (FAILED(SHGetKnownFolderPath(FOLDERID_Recent, 0, 0, &r))) return false; wchar_t n[60]; swprintf_s(n, L"\\CustomDestinations\\%llx.customDestinations-ms", listNumber(app)); Str f = Str(r) + n; CoTaskMemFree(r); ComPtr<IStream> s; STATSTG st{}; if (FAILED(SHCreateStreamOnFileEx(f.c_str(), STGM_READ | STGM_SHARE_DENY_NONE, 0, FALSE, 0, &s)) || FAILED(s->Stat(&st, STATFLAG_NONAME)) || st.cbSize.QuadPart > 4 << 20) return false;
    auto num = [&](UINT32& v) { ULONG n; return SUCCEEDED(s->Read(&v, 4, &n)) && n == 4; }; UINT32 ver, cats, zero; if (!num(ver) || ver != 2 || !num(cats) || cats > 40 || !num(zero)) return false;
    for (UINT32 i = 0; i < cats; i++) {
        beat(); Group g; UINT32 type, k = 0, end; if (!num(type) || type > 2) return !out.empty(); if (type == 1) { if (!num(k)) break; g.known = (int)k; } else { if (!type) { USHORT c = 0; ULONG n; if (FAILED(s->Read(&c, 2, &n)) || n != 2 || c > 260) break; g.name.resize(c); if (c && (FAILED(s->Read(&g.name[0], c * 2, &n)) || n != c * 2u)) break; g.name = plainText(g.name, app); } g.tasks = type == 2; if (!num(k) || k > 200) break; bool ok = true; for (UINT32 q = 0; q < k && ok; q++) { Jump j; ok = readJump(s.Get(), j, app); if (ok && (j.line || !j.name.empty())) g.v.push_back(j); } if (!ok) break; } if (!num(end) || end != 0xBABFFBAB) break; out.push_back(g);
    } return !out.empty();
}
bool remembers() { DWORD v = 1, z = sizeof v; RegGetValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced", L"Start_TrackDocs", RRF_RT_REG_DWORD, 0, &v, &z); return v != 0; }       // Settings, Personalisation, Start: show recently opened items
std::vector<Jump> documents(const Str& app, bool often, int most) {
    std::vector<Jump> v; ComPtr<IApplicationDocumentLists> l; ComPtr<IObjectArray> a; if (!remembers() || FAILED(CoCreateInstance(CLSID_ApplicationDocumentLists, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l))) || FAILED(l->SetAppID(app.c_str())) || FAILED(l->GetList(often ? ADLT_FREQUENT : ADLT_RECENT, most, IID_PPV_ARGS(&a)))) return v; UINT n = 0; a->GetCount(&n);
    for (UINT i = 0; i < n && (int)v.size() < most; i++) { beat(); Jump j; ComPtr<IShellItem> s; if (SUCCEEDED(a->GetAt(i, IID_PPV_ARGS(&s)))) { j.name = nameOf(s.Get(), SIGDN_NORMALDISPLAY); j.path = nameOf(s.Get(), SIGDN_DESKTOPABSOLUTEPARSING); wchar_t root[]{ j.path.empty() ? L'C' : j.path[0], L':', L'\\', 0 }; if (j.name.empty() || j.path.empty() || j.name.find(L"ms-") == 0 && j.name.find(L':') != Str::npos || j.path.size() > 2 && j.path[1] == L':' && GetDriveType(root) == DRIVE_FIXED && GetFileAttributes(j.path.c_str()) == INVALID_FILE_ATTRIBUTES) continue; v.push_back(j); } else if (SUCCEEDED(a->GetAt(i, IID_PPV_ARGS(&j.link)))) { wchar_t b[400] = L""; j.link->GetDescription(b, 400); j.name = b; if (!j.name.empty()) v.push_back(j); } } return v;
}
void openJump(Jump j, const Str& app) { opens = true;
    if (!j.link) { shellRun(j.path); return; } PIDLIST_ABSOLUTE id = 0; wchar_t p[2048] = L"", a[4096] = L"", d[2048] = L""; int show = SW_SHOWNORMAL; j.link->GetPath(p, 2048, 0, SLGP_RAWPATH); j.link->GetArguments(a, 4096); j.link->GetWorkingDirectory(d, 2048); j.link->GetShowCmd(&show); Str path = expand(p), dir = expand(d); if (path.empty() && app.find(L'!') != Str::npos) { ComPtr<IApplicationActivationManager> m; DWORD pid; if (SUCCEEDED(CoCreateInstance(CLSID_ApplicationActivationManager, 0, CLSCTX_LOCAL_SERVER, IID_PPV_ARGS(&m)))) { CoAllowSetForegroundWindow(m.Get(), 0); if (SUCCEEDED(m->ActivateApplication(app.c_str(), a, AO_NONE, &pid))) return; } }
    if (!path.empty()) shellRun(path, 0, *a ? a : 0, 0, dir.empty() ? 0 : dir.c_str(), show); else if (SUCCEEDED(j.link->GetIDList(&id)) && id) shellRun(L"", 0, *a ? a : 0, id, dir.empty() ? 0 : dir.c_str(), show); if (id) ILFree(id);
}
HBITMAP jumpPicture(const Jump& j) {
    if (!j.link) return pictureFor(j.path); wchar_t f[2048] = L""; int n = 0; HICON h = 0; if (SUCCEEDED(j.link->GetIconLocation(f, 2048, &n)) && *f) { Str p = expand(f); if (netHost(p).empty()) SHDefExtractIcon(p.c_str(), n, 0, 0, &h, MAKELONG(0, GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForWindow(w)))); } if (h) return picture(h); wchar_t p[2048] = L""; j.link->GetPath(p, 2048, 0, SLGP_RAWPATH); return *p && netHost(expand(p)).empty() ? pictureOf(ILCreateFromPath(expand(p).c_str())) : 0;
}
void jumpList(HMENU m, const Str& app) {
    if (app.empty()) return; std::vector<Group> g; if (!customList(app, g)) { Group k; k.known = !_wcsicmp(app.c_str(), L"Microsoft.Windows.Explorer") ? 1 : 2; g.push_back(k); } std::stable_sort(g.begin(), g.end(), [](auto& a, auto& b) { return a.tasks < b.tasks; }); int room = 14;
    for (auto& k : g) { if (k.known) { k.name = k.known == 1 ? L"Frequent" : L"Recent"; k.v = documents(app, k.known == 1, 10); } if (k.tasks) k.name = L"Tasks"; bool any = false; for (auto& j : k.v) any |= !j.line; if (!any || !k.tasks && room <= 0) continue; line(m); head(m, k.name); int n = 0; for (auto& j : k.v) { beat(); if (j.line) { line(m); continue; } if (!k.tasks && room-- <= 0 || ++n > 20) break; put(m, amp(cut(j.name)), [j, app] { openJump(j, app); }, jumpPicture(j)); } }
}

// ---- Windows' menu for the thing itself ----
bool shellMenu(HMENU m) {
    if (!theItem || FAILED(theItem->BindToHandler(0, BHID_SFUIObject, IID_PPV_ARGS(&cm)))) return false; cm.As(&cm2); cm.As(&cm3); if (FAILED(cm->QueryContextMenu(m, 0, 1, SHELL_LAST, CMF_NORMAL | CMF_ITEMMENU | (in.shift ? CMF_EXTENDEDVERBS : 0)))) { cm.Reset(); cm2.Reset(); cm3.Reset(); return false; } return GetMenuItemCount(m) > 0;
}
Str verb(UINT c) { wchar_t v[120] = L""; return c && c <= SHELL_LAST && cm && SUCCEEDED(cm->GetCommandString(c - 1, GCS_VERBW, 0, (LPSTR)v, 120)) ? Str(v) : Str(); }
bool has(HMENU m, const wchar_t* v) { for (int i = 0; i < GetMenuItemCount(m); i++) { UINT c = GetMenuItemID(m, i); if (c != (UINT)-1 && !_wcsicmp(verb(c).c_str(), v)) return true; } return false; }
void plainMenu(HMENU m, bool task) {        // when Windows' can't be had: its main choices, done without any add-ons
    Str key = in.item, file = theItem ? nameOf(theItem.Get(), SIGDN_FILESYSPATH) : Str(); if (file.empty() && theItem && key.find(APPS) == 0) { file = text(theItem.Get(), TARGET); if (PathIsRelative(file.c_str())) file.clear(); } Str e = PathFindExtension(file.c_str()); bool program = !_wcsicmp(e.c_str(), L".exe") || !_wcsicmp(e.c_str(), L".lnk") || !_wcsicmp(e.c_str(), L".msc") || !_wcsicmp(e.c_str(), L".bat") || !_wcsicmp(e.c_str(), L".cmd"); PIDLIST_ABSOLUTE id = 0; if (theItem) SHGetIDListFromObject(theItem.Get(), &id);
    if (!task) { put(m, L"Open", [=] { if (key.empty() && id) shellRun(L"", 0, 0, id); else shellRun(key); }); SetMenuDefaultItem(m, 0, TRUE); } if (program) put(m, L"Run As Administrator", [=] { shellRun(key.empty() ? file : key, L"runas"); }); if (!file.empty()) put(m, L"Open File Location", [=] { Link l; locate(!_wcsicmp(e.c_str(), L".lnk") && linkOf(file, l) && !l.path.empty() ? l.path : file); });
}
LRESULT CALLBACK menuProc(HWND h, UINT m, WPARAM a, LPARAM l) {
    if (m == WM_TIMER) { beat(); if (in.owner && !IsWindow(in.owner)) EndMenu(); return 0; }
    if (m == WM_INITMENUPOPUP && lazy && (HMENU)a == lazy) { lazy = 0; HMENU q = (HMENU)a; beat(); while (GetMenuItemCount(q)) DeleteMenu(q, 0, MF_BYPOSITION); if (!shellMenu(q)) plainMenu(q, false); else for (int i = GetMenuItemCount(q) - 1; i >= 0; i--) { Str v = lower(verb(GetMenuItemID(q, i))); if (v == L"taskbarunpin" || v == L"taskbarpin") DeleteMenu(q, i, MF_BYPOSITION); } tidy(q); beat(); return 0; }
    if ((m == WM_INITMENUPOPUP && !mine.count((HMENU)a)) || m == WM_DRAWITEM || m == WM_MEASUREITEM || m == WM_MENUCHAR) { LRESULT r = 0; if (cm3 && SUCCEEDED(cm3->HandleMenuMsg2(m, a, l, &r))) return r; if (cm2 && m != WM_MENUCHAR && SUCCEEDED(cm2->HandleMenuMsg(m, a, l))) return 0; } return DefWindowProc(h, m, a, l);
}

void itemMenu(HMENU m) {
    // An address, such as a page of Settings, can only be opened
    size_t colon = in.item.find(L":"); if (in.id.empty() && colon != Str::npos && colon > 1 && in.item.find(L"shell:")) theItem.Reset(); bool got = !in.plain && theItem && shellMenu(m);
    if (!got) { plainMenu(m, false); return; } bool app = in.item.find(APPS) == 0 && !in.id.size();
    if (app) { bool store = in.item.find(L'!') != Str::npos; line(m); if (store) { Str fam = in.item.substr(_countof(APPS) - 1); fam = fam.substr(0, fam.find(L'!')); put(m, L"App Settings", [fam] { shellRun(L"ms-settings:appsfeatures-app?" + fam); }); } Str t = text(theItem.Get(), TARGET); wchar_t win[MAX_PATH]; UINT wn = GetWindowsDirectory(win, MAX_PATH); bool part = !store && (PathIsRelative(t.c_str()) && t.find(L"://") == Str::npos || !_wcsnicmp(t.c_str(), win, wn)); if (!part && !store && !has(m, L"Uninstall")) put(m, L"Uninstall Or Change\u2026", [] { shellRun(L"ms-settings:appsfeatures"); }); }       // Windows' Start has these, and the shell's menu doesn't
    if (!in.second.empty()) { Str f = in.second; line(m); put(m, L"Open All Users' Folder", [f] { shellRun(f); }); }
}
bool endable(const Of& o) { DWORD v = 0, z = sizeof v; RegGetValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Advanced\\TaskbarDeveloperSettings", L"TaskbarEndTask", RRF_RT_REG_DWORD, 0, &v, &z); return v == 1 && o.pid && !o.exe.empty() && _wcsicmp(PathFindFileName(o.exe.c_str()), L"explorer.exe"); }
void endTask(HWND h, DWORD pid, const Str& name) {        // Windows' own switch for it is in Settings, System, Advanced. Never Explorer, which is the desktop as well
    if (!IsWindow(h) || ofWindow(h).pid != pid) return; HANDLE p = OpenProcess(PROCESS_TERMINATE, FALSE, pid); bool ok = p && TerminateProcess(p, 1); if (p) CloseHandle(p); if (!ok) ask(0, L"That Program Couldn't Be Ended", name + L" runs as administrator, or Windows protects it. Task Manager may be able to.", { L"OK" }, true);
}
ComPtr<IShellItem> pinOf(const Of& o) {         // the same program among what is pinned to Windows' taskbar. The list is only read
    std::vector<BYTE> v; DWORD n = 0; const wchar_t *k = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Taskband", *f = L"Favorites"; if (RegGetValue(HKEY_CURRENT_USER, k, f, RRF_RT_REG_BINARY, 0, 0, &n) || n < 8 || n > 1 << 20) return 0; v.resize(n); if (RegGetValue(HKEY_CURRENT_USER, k, f, RRF_RT_REG_BINARY, 0, v.data(), &n)) return 0; Str over = starter(o.exe);
    for (size_t at = 0; at + 5 < n && !v[at];) {
        DWORD c = *(DWORD UNALIGNED*)&v[at + 1]; at += 5; if (c < 4 || c > n - at) break; size_t z = 0; bool whole = false; while (z + 2 <= c) { USHORT q = *(USHORT UNALIGNED*)&v[at + z]; if (!q) { whole = z > 0; break; } if (q < 3 || z + q > c) break; z += q; } if (!whole) break; beat(); ComPtr<IShellItem> i; HRESULT h = SHCreateItemFromIDList((PCIDLIST_ABSOLUTE)&v[at], IID_PPV_ARGS(&i)); at += c; if (FAILED(h)) continue;
        Str id = text(i.Get(), PKEY_AppUserModel_ID), to = text(i.Get(), TARGET); if (!o.app.empty() && !_wcsicmp(id.c_str(), o.app.c_str()) || !to.empty() && (!_wcsicmp(to.c_str(), o.exe.c_str()) || !_wcsicmp(to.c_str(), over.c_str()))) return i;
    } return 0;
}
void unpin(IShellItem* i) { ComPtr<IStartMenuPinnedList> p; if (i && SUCCEEDED(CoCreateInstance(CLSID_StartMenuPin, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&p)))) p->RemoveFromList(i); }
void taskMenu(HMENU m) {
    Of o; if (in.window) o = ofWindow(in.window); else if (theItem) { o.app = text(theItem.Get(), PKEY_AppUserModel_ID); o.exe = text(theItem.Get(), TARGET); if (o.exe.empty()) { Link l; if (linkOf(nameOf(theItem.Get(), SIGDN_FILESYSPATH), l)) o.exe = l.path; } } beat(); if (!in.plain) find(o); else o.key = o.app.empty() ? o.exe : APPS + o.app; beat();
    PIDLIST_ABSOLUTE id = 0; Str name = in.name; if (in.window) { theItem = o.key.find(APPS) == 0 ? appItem(o.app) : nullptr; if (!theItem && !o.exe.empty()) SHCreateItemFromParsingName(o.exe.c_str(), 0, IID_PPV_ARGS(&theItem)); name = theItem && o.key.find(APPS) == 0 ? nameOf(theItem.Get(), SIGDN_NORMALDISPLAY) : o.exe.empty() ? name : called(o.exe); in.item = o.key; } if (theItem) SHGetIDListFromObject(theItem.Get(), &id);
    if (!in.plain) jumpList(m, o.app); line(m); Str key = o.key; bool pin = in.pinned; if (id || !key.empty()) put(m, amp(cut(name)), [=] { if (pin && id) shellRun(L"", 0, 0, id); else shellRun(key); }, pictureOf(id));
    if (theItem) { HMENU s = CreatePopupMenu(); if (in.plain) { mine.insert(s); plainMenu(s, true); } else { AppendMenu(s, MF_GRAYED, 0, L"\u2026"); lazy = s; } AppendMenu(m, MF_POPUP, (UINT_PTR)s, L"More For This Program"); }
    ComPtr<IShellItem> pin2 = in.pinned ? theItem : in.plain ? nullptr : pinOf(o); if (pin2) put(m, L"Unpin From Taskbar", [pin2] { unpin(pin2.Get()); }); else if (in.window) AppendMenu(m, 0, C_OURS + RM_PIN, L"Pin To Taskbar\u2026");
    if (in.window) { HWND h = in.window; DWORD pid = o.pid; if (endable(o)) put(m, L"End Task", [=] { endTask(h, pid, name); }); put(m, L"Window Menu", [h] { POINT p; GetCursorPos(&p); SetForegroundWindow(h); PostMessage(h, 0x313, 0, MAKELPARAM(p.x, p.y)); }); put(m, L"Close Window", [h] { PostMessage(h, WM_SYSCOMMAND, SC_CLOSE, 0); }); } auto all = windowsOf(o); if (all.size() > 1 || !in.window && all.size()) put(m, all.size() == 1 ? Str(L"Close Window") : L"Close All " + std::to_wstring(all.size()) + L" Windows", [all] { for (HWND h : all) PostMessage(h, WM_SYSCOMMAND, SC_CLOSE, 0); });
}
bool startMenu(HMENU m) {       // what Win+X gives, from the shortcuts Windows makes it of, so changes made to those show here as well
    PWSTR p = 0; if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, 0, &p))) return false; Str root = Str(p) + L"\\Microsoft\\Windows\\WinX\\"; CoTaskMemFree(p); auto list = [](const Str& d, const wchar_t* what, bool dirs) { std::vector<Str> v; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((d + what).c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do if (((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) == dirs && f.cFileName[0] != L'.') v.push_back(f.cFileName); while (FindNextFile(h, &f)); FindClose(h); } std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return _wcsicmp(a.c_str(), b.c_str()) > 0; }); return v; };
    auto groups = list(root, L"Group*", true); bool term = !!appItem(L"Microsoft.WindowsTerminal_8wekyb3d8bbwe!App"), any = false; POWER_PLATFORM_ROLE role = PowerDeterminePlatformRoleEx(POWER_PLATFORM_ROLE_V2); bool carried = role == PlatformRoleMobile || role == PlatformRoleSlate; for (size_t g = 0; g < groups.size(); g++) {
        bool last = g + 1 == groups.size(); auto finish = [&] { line(m); HMENU s = CreatePopupMenu(); mine.insert(s); SYSTEM_POWER_CAPABILITIES c{}; GetPwrCapabilities(&c); AppendMenu(s, 0, C_OURS + RM_POWER + 3, L"Sign Out"); if (c.SystemS3 || c.AoAc || c.SystemS1 || c.SystemS2) AppendMenu(s, 0, C_OURS + RM_POWER + 2, L"Sleep"); if (c.SystemS4 && c.HiberFilePresent) AppendMenu(s, 0, C_OURS + RM_POWER + 6, L"Hibernate"); AppendMenu(s, 0, C_OURS + RM_POWER, L"Shut Down"); AppendMenu(s, 0, C_OURS + RM_POWER + 1, L"Restart"); AppendMenu(m, MF_POPUP, (UINT_PTR)s, L"Shut Down Or Sign Out"); }; if (last) finish(); else if (g) line(m);
        for (auto& f : list(root + groups[g], L"\\*.lnk", false)) { beat(); Str path = root + groups[g] + L"\\" + f; Link l; if (!linkOf(path, l)) continue; ComPtr<IShellItem> i; SHCreateItemFromParsingName(path.c_str(), 0, IID_PPV_ARGS(&i)); Str n = nameOf(i.Get(), SIGDN_NORMALDISPLAY), exe = lower(PathFindFileName(l.path.c_str())); if (n.empty() || exe == L"mblctr.exe" && !carried) continue; bool admin = (l.flags & SLDF_RUNAS_USER) != 0; if (term && (exe == L"powershell.exe" || exe == L"cmd.exe")) { put(m, admin ? L"Terminal (Admin)" : L"Terminal", [admin] { shellRun(APPS + Str(L"Microsoft.WindowsTerminal_8wekyb3d8bbwe!App"), admin ? L"runas" : 0); }); any = true; continue; }
            if (admin && n.find(L"(") == Str::npos) n += L" (Admin)"; bool run = goes(path).find(L"2559A1F3-21D7") != Str::npos; put(m, amp(n), [path, run] { if (run) winKey('R'); else shellRun(path); }); any = true; }
    } return any;
}

DWORD WINAPI watchdog(void*) { for (;;) { Sleep(250); DWORD a = allow; if (a && GetTickCount64() - alive > a) TerminateProcess(GetCurrentProcess(), STUCK); } }
bool readIn(HANDLE pipe) {
    Str t; for (;;) { wchar_t b[4096]; DWORD n = 0; if (!ReadFile(pipe, b, sizeof b, &n, 0) || !n) break; t.append(b, n / 2); } CloseHandle(pipe); bool ok = false;
    for (size_t p = 0; p < t.size();) { size_t e = t.find(L'\n', p); if (e == Str::npos) break; Str l = t.substr(p, e - p); p = e + 1; if (l.empty()) continue; Str r = l.substr(1); switch (l[0]) { case L'F': { UINT64 a = 0, b = 0, c = 0; int f = 0; ok = swscanf_s(r.c_str(), L"%d %ld %ld %llu %llu %llu %d", &in.kind, &in.at.x, &in.at.y, &a, &b, &c, &f) == 7; in.window = (HWND)(UINT_PTR)a; in.owner = (HWND)(UINT_PTR)b; in.back = (HWND)(UINT_PTR)c; in.plain = f & 1; in.patient = f & 2; in.shift = f & 4; in.keys = f & 8; in.up = f & 16; in.pinned = f & 32; in.test = f & 64; break; } case L'N': in.name = r; break; case L'P': in.item = r; break; case L'S': in.second = r; break; case L'I': for (size_t i = 0; i + 1 < r.size(); i += 2) in.id.push_back((BYTE)wcstoul(r.substr(i, 2).c_str(), 0, 16)); break; case L'A': { int id = 0, how = 0, at = 0; if (swscanf_s(r.c_str(), L"%d %d %n", &id, &how, &at) == 2) in.ours.push_back({ id, at < (int)r.size() ? r.substr(at) : Str(), how }); break; } } } return ok;
}
void ours(HMENU m) {        // StormDock's, below the rest and under its own name
    if (in.ours.empty()) return; line(m); head(m, L"StormDock"); HMENU to = m; for (auto& a : in.ours) { if (a.how & MA_LINE) { line(m); continue; } if (a.how & MA_SUB) { to = CreatePopupMenu(); mine.insert(to); AppendMenu(m, MF_POPUP, (UINT_PTR)to, a.text.c_str()); continue; } AppendMenu(a.how & MA_IN ? to : m, 0, C_OURS + a.id, a.text.c_str()); }
}
int menuMain(HANDLE pipe) {
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX); SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* e) -> LONG { TerminateProcess(GetCurrentProcess(), e->ExceptionRecord->ExceptionCode); return 0; });        // gone at once, so the plain menu comes sooner
    if (!readIn(pipe) || FAILED(OleInitialize(0))) return 1; darkMenus(false); LONG refs = 0; ComPtr<IUnknown> life; SHCreateThreadRef(&refs, &life); SHSetThreadRef(life.Get()); SHSetInstanceExplorer(life.Get());       // so this stays until work started from the menu has finished
    WNDCLASS c{}; c.lpfnWndProc = menuProc; c.hInstance = hInst; c.lpszClassName = L"StormDockMenu"; RegisterClass(&c); w = CreateWindowEx(WS_EX_TOOLWINDOW, c.lpszClassName, L"", WS_POPUP, in.at.x, in.at.y, 0, 0, 0, 0, hInst, 0); if (!w) return 1; ShowWindow(w, SW_SHOWNA); SetForegroundWindow(w); beat(); allow = in.patient ? WAIT_LONG : WAIT_FIRST; CloseHandle(CreateThread(0, 0, watchdog, 0, 0, 0));
    HMENU m = CreatePopupMenu(); mine.insert(m); bool away = offline(in.item); if (in.id.size() > 2 && ILGetSize((PCUIDLIST_RELATIVE)in.id.data()) <= in.id.size()) { PWSTR s = 0; if (SUCCEEDED(SHGetNameFromIDList((PCIDLIST_ABSOLUTE)in.id.data(), SIGDN_FILESYSPATH, &s))) { away |= offline(s); CoTaskMemFree(s); } SHCreateItemFromIDList((PCIDLIST_ABSOLUTE)in.id.data(), IID_PPV_ARGS(&theItem)); } else in.id.clear(); if (away) in.plain = true; if (!theItem && !in.item.empty() && !away) SHCreateItemFromParsingName(expand(in.item).c_str(), 0, IID_PPV_ARGS(&theItem)); beat();
    bool own_ = false; if (in.kind == RM_ITEM) itemMenu(m); else if (in.kind == RM_TASK) taskMenu(m); else if (!startMenu(m)) { say(RM_WINX); own_ = true; } if (in.plain && !away && in.kind != RM_START) { line(m); AppendMenu(m, 0, C_OURS + RM_MORE, L"More From Windows\u2026"); } if (!own_) ours(m); tidy(m); beat();
    // A menu that isn't in front ignores the keyboard and stays when you click elsewhere, so then none is shown.
    DWORD_PTR r; if (GetForegroundWindow() != w) SendMessageTimeout(reply, WM_RIGHT_FRONT, (WPARAM)w, 0, SMTO_ABORTIFHUNG, 1000, &r); allow = in.patient ? WAIT_LONG : WAIT_LATER; SetTimer(w, 1, 400, 0); UINT cmd = 0; if (in.keys) PostMessage(w, WM_KEYDOWN, VK_DOWN, 0);
    if (!own_ && GetForegroundWindow() == w && GetMenuItemCount(m)) cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | (in.up ? TPM_BOTTOMALIGN : 0), in.at.x, in.at.y, 0, w, 0); allow = 0;
    auto back = [&] { if (!in.back || !IsWindowVisible(in.back)) return; ULONGLONG t = GetTickCount64(); while (GetTickCount64() - t < 80) { MSG q; while (PeekMessage(&q, 0, 0, 0, PM_REMOVE)) DispatchMessage(&q); Sleep(5); } if (GetForegroundWindow() == w) SetForegroundWindow(in.back); };        // unless a click elsewhere has just moved it
    if (cmd) { DWORD d = 0; GetWindowThreadProcessId(reply, &d); AllowSetForegroundWindow(d); }        // it may be about to open a window of its own
    // When this window goes, Windows puts the last one back in front, and what was chosen would then open behind it. So it stays until that has come up
    // What Explorer opens, such as Run, isn't let through by Windows, so a new window that stays behind this one is brought forward
    auto shown = [] { std::vector<HWND> v; EnumWindows([](HWND h, LPARAM l) -> BOOL { if (isTask(h)) ((std::vector<HWND>*)l)->push_back(h); return TRUE; }, (LPARAM)&v); return v; }; auto before = cmd ? shown() : std::vector<HWND>();
    auto stay = [&](DWORD most) {
        ULONGLONG t = GetTickCount64(), seen = 0; while (GetForegroundWindow() == w && GetTickCount64() - t < most) {
            MSG q; while (PeekMessage(&q, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&q); DispatchMessage(&q); } MsgWaitForMultipleObjects(0, 0, FALSE, 15, QS_ALLINPUT); HWND fresh = 0; for (HWND h : shown()) if (std::find(before.begin(), before.end(), h) == before.end()) fresh = h;
            if (!fresh) continue; if (!seen) seen = GetTickCount64(); else if (GetTickCount64() - seen > 120 && GetForegroundWindow() == w) { SetForegroundWindow(fresh); seen = GetTickCount64(); }
        }
    };
    if (own_) {} else if (!cmd || cmd >= C_OURS && cmd < C_OURS + RM_POWER) { if (!cmd || in.owner != reply) back(); say(cmd ? (int)(cmd - C_OURS) : RM_NOTHING); if (cmd && in.owner == reply) { stay(700); back(); } } else if (cmd >= C_OWN && cmd - C_OWN < own.size()) { say(RM_WINDOWS); own[cmd - C_OWN](); if (opens) stay(3000); back(); }
    else if (cmd >= C_OURS) say((int)(cmd - C_OURS));
    else if (cm) { say(RM_WINDOWS); AllowSetForegroundWindow(ASFW_ANY); CMINVOKECOMMANDINFOEX i{ sizeof i }; i.fMask = CMIC_MASK_UNICODE | CMIC_MASK_PTINVOKE | (GetKeyState(VK_SHIFT) < 0 ? CMIC_MASK_SHIFT_DOWN : 0) | (GetKeyState(VK_CONTROL) < 0 ? CMIC_MASK_CONTROL_DOWN : 0); i.hwnd = w; i.lpVerb = MAKEINTRESOURCEA(cmd - 1); i.lpVerbW = MAKEINTRESOURCEW(cmd - 1); i.nShow = SW_SHOWNORMAL; i.ptInvoke = in.at; Str v = lower(verb(cmd)); bool quiet = false; for (auto q : { L"copy", L"cut", L"link", L"copyaspath", L"pintohome", L"unpinfromhome", L"taskbarpin", L"taskbarunpin", L"pintostartscreen", L"unpinfromstartscreen" }) quiet |= v == q; cm->InvokeCommand((CMINVOKECOMMANDINFO*)&i); if (!quiet) stay(3000); back(); }
    DestroyMenu(m); for (auto b : maps) DeleteObject(b); cm.Reset(); cm2.Reset(); cm3.Reset(); theItem.Reset(); own.clear(); SHSetInstanceExplorer(0); SHSetThreadRef(0); life.Reset();
    while (refs > 0) { MSG q; MsgWaitForMultipleObjects(0, 0, FALSE, 500, QS_ALLINPUT); while (PeekMessage(&q, 0, 0, 0, PM_REMOVE)) { TranslateMessage(&q); DispatchMessage(&q); } }
    OleFlushClipboard(); OleUninitialize(); ExitProcess(0);
}
}
void rightProgram(HWND h, std::function<void(Str, Str)> then) { background([=] { Of o = ofWindow(h); find(o); auto i = o.key.find(APPS) == 0 ? appItem(o.app) : nullptr; auto* f = new std::function<void()>([=, n = i ? nameOf(i.Get(), SIGDN_NORMALDISPLAY) : called(o.exe)] { if (!o.key.empty()) then(o.key, n); }); if (!PostMessage(hMain, WM_RIGHT_KEY, 0, (LPARAM)f)) delete f; }); }
bool rightArg(PWSTR* a, int n, int& code) { if (n < 5 || wcscmp(a[1], L"--right-menu")) return false; reply = (HWND)(UINT_PTR)_wcstoui64(a[2], 0, 10); no = (UINT)wcstoul(a[3], 0, 10); code = menuMain((HANDLE)(UINT_PTR)_wcstoui64(a[4], 0, 10)); return true; }
