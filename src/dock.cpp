// The docks: layout, zoom, sliding in and out, mouse, drag and drop. Each dock on the screen is a Dock; what they share comes first.
#include "common.h"
#include "iconsets.h"
#include "fullscreen.h"
#include <set>
#include <atomic>
#include <mutex>
#include <d3d11.h>
#include <d2d1_1.h>
#include <dxgi1_3.h>
#include <dcomp.h>

static bool gpu;                    // the graphics card is shared: one device however many docks there are
static ComPtr<ID3D11Device> d3; static ComPtr<ID2D1Device> dev2; static ComPtr<IDCompositionDevice> comp;
static const int NEAR_PAD = 4, FAR_PAD = 4;
static HWND ghost, smoke;           // an icon being dragged, and the puff when it is let go. Only one is ever held
static bool binFull = false; static long long binCount = 0; static bool ready = false; static UINT iconGens = 0, serials = 0;
static int holdAll = 0; static std::map<int, int> holds;       // menus open for every dock, and for one
enum { T_SHOW = 1, T_LEAVE, T_BIN, T_RUN, T_RETRY, T_ZOOM, T_SCALE, T_FULL, T_LIGHT };
struct Dock; static std::vector<std::unique_ptr<Dock>> docks, gone; static Dock* dockFind(int id);
static IDropTarget* dropTarget(int id, bool strip); static void runTimer(bool now); static void fullSoon();
static bool layoutAfresh = false;
bool transparencyOn() { DWORD v = 1, n = sizeof v; RegGetValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", L"EnableTransparency", RRF_RT_REG_DWORD, 0, &v, &n); return v != 0; }

std::vector<Screen> screens() {
    std::vector<Screen> v;
    EnumDisplayMonitors(0, 0, [](HMONITOR m, HDC, LPRECT, LPARAM l) -> BOOL {
        MONITORINFOEX i; i.cbSize = sizeof i; if (!GetMonitorInfo(m, &i)) return TRUE; DISPLAY_DEVICE d{}, e{ sizeof e };
        for (DWORD n = 0; EnumDisplayDevices(i.szDevice, n, &e, EDD_GET_DEVICE_INTERFACE_NAME); n++, e.cb = sizeof e) if (e.StateFlags & DISPLAY_DEVICE_ACTIVE) { d = e; break; }     // unplugged ones are listed too, the same for every screen
        Str n = L"Screen " + Str(wcsncmp(i.szDevice, L"\\\\.\\DISPLAY", 11) ? i.szDevice : i.szDevice + 11) + L" (" + std::to_wstring(i.rcMonitor.right - i.rcMonitor.left) + L" x " + std::to_wstring(i.rcMonitor.bottom - i.rcMonitor.top) + L")";
        ((std::vector<Screen>*)l)->push_back({ m, d.DeviceID[0] ? d.DeviceID : i.szDevice, n, i.rcMonitor, (i.dwFlags & MONITORINFOF_PRIMARY) != 0 }); return TRUE;
    }, (LPARAM)&v);
    std::sort(v.begin(), v.end(), [](const Screen& a, const Screen& b) { return a.name < b.name; }); return v;
}

static bool gpuAsked;
static void blurLine(UINT32* p, int n, int step, int r, std::vector<UINT32>& tmp) {
    int a[3] = { 0,0,0 }; auto at = [&](int i) { return p[(size_t)std::min(n - 1, std::max(0, i)) * step]; };
    for (int i = -r; i <= r; i++) for (int c = 0; c < 3; c++) a[c] += at(i) >> c * 8 & 255; int k = 2 * r + 1;
    for (int i = 0; i < n; i++) { tmp[i] = 0xFF000000 | a[2] / k << 16 | a[1] / k << 8 | a[0] / k; UINT32 u = at(i + r + 1), v = at(i - r); for (int c = 0; c < 3; c++) a[c] += (int)(u >> c * 8 & 255) - (int)(v >> c * 8 & 255); }
    for (int i = 0; i < n; i++) p[(size_t)i * step] = tmp[i];
}
void blurPix(Pix& p, int r) { std::vector<UINT32> t(std::max(p.w, p.h)); for (int n = 0; n < 3; n++) { for (int y = 0; y < p.h; y++) blurLine(&p.px[(size_t)y * p.w], p.w, 1, r, t); for (int x = 0; x < p.w; x++) blurLine(&p.px[x], p.h, p.w, r, t); } }
static const float HOP1 = 340, HOP2 = 250;
static double nowMs() { LARGE_INTEGER n, f; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f); return n.QuadPart * 1000. / f.QuadPart; }
static float labelMost(const DockCfg& d) { return std::min(640.f, std::max(280.f, d.labelSize * 21.5f)) + 16; }
ComPtr<IDWriteTextLayout> labelMake(const DockCfg& d, const Str& s, float scale, float& w, float& h) {
    static ComPtr<IDWriteTextFormat> f; static Str made; Str key = d.labelFont + L"|" + std::to_wstring(d.labelSize * scale) + L"|" + std::to_wstring(d.labelWeight * 100 + d.labelStretch * 10 + d.labelItalic); w = h = 0;
    if (!f || key != made) {
        f.Reset(); auto mk = [&](const wchar_t* n) { dwrite->CreateTextFormat(n, 0, (DWRITE_FONT_WEIGHT)d.labelWeight, d.labelItalic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, (DWRITE_FONT_STRETCH)d.labelStretch, d.labelSize * scale, L"", &f); };
        if (!d.labelFont.empty()) mk(d.labelFont.c_str()); if (!f) mk(L"Segoe UI"); if (!f) return 0; f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); made = key;
    }
    ComPtr<IDWriteTextLayout> l; if (FAILED(dwrite->CreateTextLayout(s.c_str(), (UINT)s.size(), f.Get(), (labelMost(d) - 16) * scale, 1000, &l))) return 0;
    DWRITE_TRIMMING tr{ DWRITE_TRIMMING_GRANULARITY_CHARACTER }; ComPtr<IDWriteInlineObject> dots; dwrite->CreateEllipsisTrimmingSign(f.Get(), &dots); l->SetTrimming(&tr, dots.Get());
    DWRITE_TEXT_METRICS m; l->GetMetrics(&m); w = ceilf(m.width) + 16 * scale; h = ceilf(m.height) + 7 * scale; return l;
}
void labelDraw(const DockCfg& d, ID2D1RenderTarget* t, IDWriteTextLayout* l, D2D1_RECT_F q, float scale) {
    auto light = [](int c) { return (c >> 16 & 255) * .3 + (c >> 8 & 255) * .59 + (c & 255) * .11 > 140; }; ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(D2D1::ColorF(d.labelBack, .94f), &b); if (!b) return; D2D1_POINT_2F at{ q.left + 8 * scale, q.top + 3 * scale };
    if (d.labelBox) {
        t->FillRoundedRectangle(D2D1::RoundedRect(q, 5 * scale, 5 * scale), b.Get()); b->SetColor(light(d.labelBack) ? D2D1::ColorF(0, .22f) : D2D1::ColorF(0xFFFFFF, .16f));
        t->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left + .5f, q.top + .5f, q.right - .5f, q.bottom - .5f), 5 * scale, 5 * scale), b.Get(), 1);
    } else {                                            // nothing behind it: an outline keeps it readable on any wallpaper
        b->SetColor(light(d.labelText) ? D2D1::ColorF(0, .5f) : D2D1::ColorF(0xFFFFFF, .6f)); float o = std::max(1.f, d.labelSize * scale / 16); for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) if (x || y) t->DrawTextLayout({ at.x + x * o, at.y + y * o }, l, b.Get());
    }
    b->SetColor(D2D1::ColorF(d.labelText)); t->DrawTextLayout(at, l, b.Get());
}

// Test mode only: when each frame reached the screen and how long it took to draw, written to frames.txt on request.
struct Frame { LONGLONG at, took; float x; }; static std::vector<Frame> trace;
void dockTrace() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); Str o; for (size_t i = 1; i < trace.size(); i++) { wchar_t b[80]; swprintf_s(b, L"%.2f %.2f %lld %.1f\n", (trace[i].at - trace[i - 1].at) * 1000. / f.QuadPart, trace[i].took * 1000. / f.QuadPart, trace[i].at, trace[i].x); o += b; } trace.clear(); FILE* h; if (!_wfopen_s(&h, (dataDir + L"\\frames.txt").c_str(), L"w")) { fputws(o.c_str(), h); fclose(h); } }


// ---- launching ----
// Background threads only. Says so when a path's PC is offline, instead of leaving Windows to wait for it.
bool reachable(const Str& path) {
    Str h = netHost(path); static std::atomic<bool> asking{ false }; DWORD keep = 10000;
    for (;;) { if (netUp(h, keep, 3500)) return true; if (asking.exchange(true)) return false; int c = ask(0, h + L" Is Offline", L"It isn't answering on the network, so this can't be opened right now.", { L"Try Again", L"Open Anyway", L"Cancel" }, true); asking = false; if (c == 1) return true; if (c) return false; keep = 0; }
}
void openLocation(const Item& i) {
    TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE in, void* p) {
        CallbackMayRunLong(in); std::unique_ptr<Str> t((Str*)p); HRESULT co = CoInitializeEx(0, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        if (reachable(*t)) { if (PIDLIST_ABSOLUTE d = ILCreateFromPath(t->c_str())) { SHOpenFolderAndSelectItems(d, 0, 0, 0); ILFree(d); } else ask(0, L"That Can't Be Found", *t, { L"OK" }, true); } if (SUCCEEDED(co)) CoUninitialize();
    }, new Str(expand(i.target)), 0);
}
// Windows opens a folder that is already open by going to its window. When that window is in plain view already, nothing would be seen to happen, so
// this says to open another. Background threads only.
static bool inView(HWND h) {
    DWORD gone = 0; RECT r; if (!IsWindowVisible(h) || IsIconic(h)) return false; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &gone, sizeof gone); if (gone) return false; if (GetForegroundWindow() == h) return true;
    if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &r, sizeof r))) return false; int seen = 0;
    for (int x = 1; x < 10; x += 2) for (int y = 1; y < 10; y += 2) { HWND t = WindowFromPoint({ r.left + (r.right - r.left) * x / 10, r.top + (r.bottom - r.top) * y / 10 }); DWORD p = 0; if (t) GetWindowThreadProcessId(t, &p); if (t && (GetAncestor(t, GA_ROOT) == h || p == GetCurrentProcessId())) seen++; }       // a dock over it doesn't count as hiding it
    return seen >= 22;
}
static bool folderInView(const Str& path, bool& folder) {
    ComPtr<IShellItem> s; SFGAOF a = 0; PIDLIST_ABSOLUTE id = 0; if (FAILED(SHCreateItemFromParsingName(path.c_str(), 0, IID_PPV_ARGS(&s))) || FAILED(s->GetAttributes(SFGAO_FOLDER, &a)) || !(a & SFGAO_FOLDER) || FAILED(SHGetIDListFromObject(s.Get(), &id))) return false; folder = true;
    ComPtr<IShellWindows> w; ComPtr<IDispatch> d; VARIANT at, none; VariantInit(&at); VariantInit(&none); long l = 0; UINT n = ILGetSize(id); void* to;
    if (SAFEARRAY* v = SafeArrayCreateVector(VT_UI1, 0, n)) { if (SUCCEEDED(SafeArrayAccessData(v, &to))) { memcpy(to, id, n); SafeArrayUnaccessData(v); } at.vt = VT_ARRAY | VT_UI1; at.parray = v; } ILFree(id);
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellWindows, 0, CLSCTX_ALL, IID_PPV_ARGS(&w)))) w->FindWindowSW(&at, &none, SWC_BROWSER, &l, 0, &d); VariantClear(&at); if (!l) return false;
    struct Look { wchar_t name[300]; bool seen; } k{}; HWND h = GetAncestor((HWND)(LONG_PTR)l, GA_ROOT); if (!h || !InternalGetWindowText(h, k.name, 300)) return false;
    EnumWindows([](HWND h, LPARAM p) -> BOOL { auto& k = *(Look*)p; wchar_t c[40], t[300]; if (GetClassName(h, c, 40) && !wcscmp(c, L"CabinetWClass") && InternalGetWindowText(h, t, 300) && !wcscmp(t, k.name) && inView(h)) k.seen = true; return !k.seen; }, (LPARAM)&k); return k.seen;       // there can be several of the same folder: any of them in view will do
}
void launch(const Item& i, bool admin) {
    AllowSetForegroundWindow(ASFW_ANY);
    if (i.type == IT_BIN) { ShellExecute(0, 0, L"explorer.exe", L"shell:RecycleBinFolder", 0, SW_SHOWNORMAL); return; } if (i.type != IT_SHORTCUT) return;
    static Str last; static ULONGLONG lastAt; static std::mutex m; bool twice; { std::lock_guard<std::mutex> l(m); twice = last == i.target && GetTickCount64() - lastAt <= GetDoubleClickTime(); last = i.target; lastAt = GetTickCount64(); }      // a double-click on a folder opens one window, not two
    auto* c = new Item(i); c->pic.reset(); c->admin = i.admin || admin; c->id = twice;
    TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE in, void* p) {
        CallbackMayRunLong(in); std::unique_ptr<Item> i((Item*)p); HRESULT co = CoInitializeEx(0, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); Str t = expand(i->target), a = expand(i->args), d = expand(i->dir);
        if (!reachable(t)) { if (SUCCEEDED(co)) CoUninitialize(); return; }
        if (d.empty() && PathIsFileSpec(t.c_str()) == FALSE && t.find(L"shell:") != 0 && t.find(L"://") == Str::npos && t.rfind(L'\\') != Str::npos && t.rfind(L'\\') > 2) d = t.substr(0, t.rfind(L'\\'));
        if (!d.empty() && d.find(L"\\\\") != 0 && netHost(d).empty() && !PathIsDirectory(d.c_str()) || !d.empty() && !netUp(netHost(d), 10000, 3500)) d.clear();
        SHELLEXECUTEINFO e{ sizeof e }; e.fMask = SEE_MASK_NOASYNC; e.lpVerb = i->admin ? L"runas" : 0; e.lpFile = t.c_str(); e.lpParameters = a.empty() ? 0 : a.c_str(); e.lpDirectory = d.empty() ? 0 : d.c_str(); e.nShow = SW_SHOWNORMAL; bool folder = false, more = !i->admin && a.empty() && folderInView(t, folder); if (folder && i->id) { if (SUCCEEDED(co)) CoUninitialize(); return; } if (more) { e.lpVerb = L"opennewwindow"; e.fMask |= SEE_MASK_FLAG_NO_UI; } if (!ShellExecuteEx(&e) && more) { e.lpVerb = 0; e.fMask = SEE_MASK_NOASYNC; ShellExecuteEx(&e); } if (SUCCEEDED(co)) CoUninitialize();
    }, c, 0);
}

static void recycle(const std::vector<Str>& f) {
    auto* l = new Str; for (auto& s : f) { *l += s; l->push_back(0); } l->push_back(0);
    TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE in, void* p) { CallbackMayRunLong(in); std::unique_ptr<Str> l((Str*)p); CoInitializeEx(0, COINIT_APARTMENTTHREADED); SHFILEOPSTRUCT o{}; o.wFunc = FO_DELETE; o.pFrom = l->c_str(); o.fFlags = FOF_ALLOWUNDO | FOF_WANTNUKEWARNING; SHFileOperation(&o); CoUninitialize(); }, l, 0);
}

// ---- dropping files in ----
std::vector<Str> dropped(IDataObject* o) {
    std::vector<Str> v; static UINT url = RegisterClipboardFormat(CFSTR_INETURLW); FORMATETC f{ (CLIPFORMAT)url, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; STGMEDIUM m{}; ComPtr<IShellItemArray> a;
    FORMATETC hd{ CF_HDROP, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
    if (FAILED(o->QueryGetData(&hd)) && SUCCEEDED(o->GetData(&f, &m))) { if (auto* p = (const wchar_t*)GlobalLock(m.hGlobal)) { size_t n = GlobalSize(m.hGlobal) / 2; v.push_back(Str(p, wcsnlen(p, n))); GlobalUnlock(m.hGlobal); } ReleaseStgMedium(&m); return v; }
    if (SUCCEEDED(SHCreateShellItemArrayFromDataObject(o, IID_PPV_ARGS(&a)))) { DWORD n = 0; a->GetCount(&n); for (DWORD i = 0; i < n; i++) { ComPtr<IShellItem> s; PWSTR p = 0; a->GetItemAt(i, &s); if (s && (SUCCEEDED(s->GetDisplayName(SIGDN_FILESYSPATH, &p)) || SUCCEEDED(s->GetDisplayName(SIGDN_DESKTOPABSOLUTEPARSING, &p)))) { v.push_back(p); CoTaskMemFree(p); } } }
    return v;
}

// ---- what is held, and the puff ----
// The held icon is a small window of its own, so it can leave the dock. It starts exactly over the icon it came from.
struct Layer {                                          // a picture for a see-through window
    HDC dc = 0; HBITMAP bm = 0; HGDIOBJ old = 0; UINT32* px = 0; int z = 0;
    void size(int n) { if (n == z) return; if (bm) { SelectObject(dc, old); DeleteObject(bm); } if (!dc) dc = CreateCompatibleDC(0); BITMAPINFO b{}; b.bmiHeader = { sizeof b.bmiHeader, n, -n, 1, 32 }; void* q = 0; bm = CreateDIBSection(dc, &b, 0, &q, 0, 0); px = (UINT32*)q; old = SelectObject(dc, bm); z = px ? n : 0; }
    void show(HWND w, float x, float y, float alpha) { if (!z) return; GdiFlush(); POINT at{ (int)lroundf(x - z / 2.f), (int)lroundf(y - z / 2.f) }, o{}; SIZE sz{ z, z }; BLENDFUNCTION f{ AC_SRC_OVER, 0, (BYTE)(255 * alpha), AC_SRC_ALPHA }; UpdateLayeredWindow(w, 0, &at, &sz, dc, &o, 0, &f, ULW_ALPHA); if (!IsWindowVisible(w)) SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW); }
};
static Pix sized(const IconPix& p, int z) { const Pix* l = &p.level[0]; for (auto& k : p.level) if (k.w >= z) l = &k; return l->w == z && l->h == z ? *l : resizePix(*l, z, z); }
static struct { IconRef pic; float x = 0, y = 0, z = 0, z0 = 0, alpha = 1, gx = 0, gy = 0, fx = 0, fy = 0, fz = 0; double t0 = 0; bool out = false; int hide = 0; Dock* by = 0; int to = 0; bool stay = false; POINT dropAt{}; float a = 0, d = 0; } held; static Layer heldPic, smokePic;
static void heldShow() {
    int z = std::max(8, (int)lroundf(held.z)); if (!held.pic || held.pic->level.empty()) return;
    static const void* of = 0; if (heldPic.z != z || of != held.pic.get()) { Pix p = sized(*held.pic, z); heldPic.size(z); if (heldPic.z) memcpy(heldPic.px, p.px.data(), (size_t)z * z * 4); of = held.pic.get(); } heldPic.show(ghost, held.x, held.y, held.alpha);
}
static struct { bool on = false; double t0 = 0; float x = 0, y = 0, z = 0; Pix pic; Dock* by = 0; } puff; static const float PUFF_MS = 620;
static void puffStart(Dock* by) { puff.by = by; puff.on = true; puff.t0 = nowMs(); puff.x = held.x; puff.y = held.y; puff.z = held.z; puff.pic = held.pic && !held.pic->level.empty() ? sized(*held.pic, std::max(8, (int)held.z)) : Pix(); }
static void puffDraw(float t) {
    int n = std::max(48, (int)(puff.z * 3)) & ~1; smokePic.size(n); if (!smokePic.z) return; static std::vector<float> v, w; v.assign((size_t)n * n, 0); w.assign((size_t)n * n, 0); float mid = n / 2.f, z = puff.z;      // v brightness times cover, w cover
    static const struct { float ang, far_, size, late, tone, thick; } B[] = { { 0,0,.78f,0,.95f,.9f },{ .3f,.40f,.60f,.02f,.92f,.8f },{ 1.1f,.44f,.56f,.04f,.84f,.8f },{ 1.85f,.38f,.62f,0,.82f,.8f },{ 2.65f,.46f,.57f,.03f,.88f,.8f },{ 3.45f,.42f,.63f,.01f,.96f,.8f },{ 4.2f,.48f,.58f,.05f,1,.8f },{ 4.9f,.41f,.65f,.01f,1,.8f },{ 5.65f,.47f,.56f,.04f,.96f,.8f },{ .75f,.70f,.40f,.08f,.90f,.5f },{ 2.25f,.66f,.42f,.10f,.86f,.45f },{ 3.05f,.74f,.38f,.07f,.94f,.5f },{ 3.9f,.72f,.41f,.09f,1,.5f },{ 4.55f,.78f,.36f,.11f,1,.45f },{ 5.3f,.70f,.42f,.08f,1,.5f },{ 6.05f,.76f,.37f,.10f,.95f,.45f } };
    for (auto& b : B) {
        float u = (t - b.late) / (1 - b.late); if (u <= 0 || u >= 1) continue; float e = 1 - (1 - u) * (1 - u) * (1 - u), r = z * b.size * (.45f + .75f * e), x = mid + cosf(b.ang) * z * b.far_ * (.25f + e), y = mid + sinf(b.ang) * z * b.far_ * (.25f + e) - z * .22f * u * u, al = std::min(1.f, u * 9) * powf(1 - u, 1.35f) * b.thick;
        int x0 = std::max(0, (int)(x - r)), x1 = std::min(n - 1, (int)(x + r) + 1), y0 = std::max(0, (int)(y - r)), y1 = std::min(n - 1, (int)(y + r) + 1);
        for (int q = y0; q <= y1; q++) for (int p = x0; p <= x1; p++) { float dx = (p + .5f - x) / r, dy = (q + .5f - y) / r, k = 1 - dx * dx - dy * dy; if (k <= 0) continue; float a = al * std::min(1.f, k * sqrtf(k) * (1.7f - u * .6f)), c = b.tone - .13f * dy - .07f * (1 - k); size_t o = (size_t)q * n + p; v[o] = std::min(1.f, c) * a + v[o] * (1 - a); w[o] = a + w[o] * (1 - a); }
    }
    float ik = std::min(1.f, t / .26f), ia = 1 - ik * ik, is = 1 - .35f * ik; int pw = puff.pic.w;                       // the icon shrinks away under it
    for (int q = 0; q < n; q++) for (int p = 0; p < n; p++) {
        size_t o = (size_t)q * n + p; UINT32 under = 0; if (ia > 0 && pw) { int sx = (int)floorf((p + .5f - mid) / is + pw / 2.f), sy = (int)floorf((q + .5f - mid) / is + pw / 2.f); if (sx >= 0 && sy >= 0 && sx < pw && sy < puff.pic.h) under = puff.pic.px[(size_t)sy * pw + sx]; }
        float a = w[o], left = (1 - a) * ia; UINT32 out = 0; for (int s = 0; s < 32; s += 8) { float c = (s == 24 ? a : s == 0 ? std::min(a, v[o] * 1.01f) : v[o]) * 255 + (under >> s & 255) * left; out |= (UINT32)std::min(255.f, c + .5f) << s; } smokePic.px[o] = out;
    }
    smokePic.show(smoke, puff.x, puff.y, 1);
}
static void onTop(HWND w) { SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
// One frame per screen update. Frames are handed over with Present(0) and paced here: letting Present wait its turn instead queues
// them, which put the zoom about 70 ms behind the pointer.
void dockWait() { if (FAILED(DwmFlush())) Sleep(8); }
void binChanged() { SetTimer(hMain, T_BIN, 250, 0); }
static void checkBin() {
    TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE, void* h) { SHQUERYRBINFO q{ sizeof q }; if (SUCCEEDED(SHQueryRecycleBin(0, &q))) PostMessage((HWND)h, WM_APP_BINSTATE, 0, (LPARAM)std::min<long long>(q.i64NumItems, 0x7FFFFFFF)); }, hMain, 0);
}

static std::atomic<bool> runBusy{ false };
static void checkRunning() {        // once for all the docks
    if (runBusy.exchange(true)) return; if (!TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE, void* h) {
        auto* s = new std::set<Str>; std::set<DWORD> pids; EnumWindows([](HWND w, LPARAM l) -> BOOL { if (IsWindowVisible(w) && !GetWindow(w, GW_OWNER) && GetWindowTextLength(w)) { int c = 0; DwmGetWindowAttribute(w, DWMWA_CLOAKED, &c, sizeof c); if (!c) { DWORD p; GetWindowThreadProcessId(w, &p); ((std::set<DWORD>*)l)->insert(p); } } return TRUE; }, (LPARAM)&pids);
        for (DWORD p : pids) if (HANDLE o = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, p)) { wchar_t b[1024]; DWORD n = 1024; if (QueryFullProcessImageName(o, 0, b, &n)) { CharLowerBuff(b, n); s->insert(b); } CloseHandle(o); }
        if (!PostMessage((HWND)h, WM_APP_RUNNING, 0, (LPARAM)s)) delete s; runBusy = false;
    }, hMain, 0)) runBusy = false;
}

// How bright the wallpaper is under a dock. Windows blurs what is behind by itself and doesn't say, so it is asked of the wallpaper, once and when that changes
bool desktopPicture(Pix& o, POINT& at); void background(std::function<void()>); struct Bright { Pix p; POINT at{}; }; static Bright bright; static bool brightAsked = false;
static void brightAsk() { brightAsked = true; HWND to = hMain; background([to] { auto* b = new Bright; if (desktopPicture(b->p, b->at) && b->p.w) blurPix(b->p, 4); if (!PostMessage(to, WM_APP_LIGHT, 0, (LPARAM)b)) delete b; }); }
static float wallBright(const RECT& r) {
    if (!brightAsked) brightAsk(); if (!bright.p.w) return .45f; double s = 0; int n = 0; for (int y = (r.top - bright.at.y) / 4; y < (r.bottom - bright.at.y) / 4; y += 3) for (int x = (r.left - bright.at.x) / 4; x < (r.right - bright.at.x) / 4; x += 3) if (x >= 0 && y >= 0 && x < bright.p.w && y < bright.p.h) { UINT32 v = bright.p.px[(size_t)y * bright.p.w + x]; s += (v >> 16 & 255) * .2126 + (v >> 8 & 255) * .7152 + (v & 255) * .0722; n++; } return n ? (float)(s / n / 255) : .45f;
}
struct Dock {
int id = 0; UINT serial = 0; DockCfg& my() const { if (auto* d = dockBy(id)) return *d; static DockCfg none; none = DockCfg(); return none; }        // its settings, looked up each time as they can be replaced whole
HWND wnd = 0, view = 0, strip = 0, back = 0;              // takes the mouse, shows the picture, wakes the dock, live blur
// On the graphics card the picture is its own click-through window (view) and wnd is an all but invisible one the shape of the
// dock. Without it there is no view: wnd shows the picture itself.
ComPtr<ID2D1DeviceContext> ctx; ComPtr<IDXGISwapChain2> chain; ComPtr<IDCompositionTarget> compTo; ComPtr<IDCompositionVisual> compPic;
HDC dc = 0; HBITMAP bmp = 0; void* bits = 0; int W = 0, H = 0;
ComPtr<ID2D1RenderTarget> rt;
Screen scr{}; RECT area{}, line{}, room{}; float dpi = 1;        // area: the screen, cut off where the dock starts. line: the same for where the pointer wakes it. room: what Windows keeps free for it
int S = 48, Z = 80, pct = 167, barT = 56, len = 0, depth = 0, pctLow = 0, pxOf = 0, sizeOf = 0; bool roomy = false; bool covered = false;       // covered: another dock always shows on this edge
bool waiting = false;        // counting from when the pointer reached the edge, however much it moves along it
float hoverTo = -1, hover = -1, zoomK = 0, slideK = 1, slideTo = 0; bool inside = false, tracking = false, shown = false, full = false, moving = false;        // full: a game or a film fills this screen
int hot = -1, press = -1, dragging = -1, gapAt = -1; POINT pressAt{}; bool dropOver = false, visiting = false;       // visiting: an icon from another dock is held over this one
Pix snap; ComPtr<ID2D1Bitmap> snapBmp, face; COLORREF faceTint = 0; int snapT = 0; Glass snapOf;
bool barReg = false, reserved = false; UINT iconGen = 0; bool liveBlur = false;
LARGE_INTEGER last{}; ULONGLONG lastMouse = 0; float atA = 0, atD = 0;        // the pointer, along and out from the edge
Str lookWas, screenWas; Glass glassWas; int edgeWas = -1, sizedS = 0, sizedZ = 0, skinWas = 0; HMONITOR monWas = 0; RECT workWas{}, placedIn{}, screenRect{}, shapeNow{}; float paceOf = 0, speed = 0, scaleWas = 0; double paceAt = 0;
bool leaving = false; void leaveIn(int ms) { leaving = true; SetTimer(strip, T_LEAVE, ms, 0); }        // look in a moment whether an auto-hiding dock can go away again

bool vert() { return my().edge == ABE_LEFT || my().edge == ABE_RIGHT; }
D2D1_RECT_F box(float a0, float d0, float a1, float d1) {        // along, and distance from the edge
    switch (my().edge) { case ABE_TOP: return { a0, d0, a1, d1 }; case ABE_BOTTOM: return { a0, H - d1, a1, H - d0 }; case ABE_LEFT: return { d0, a0, d1, a1 }; default: return { W - d1, a0, W - d0, a1 }; }
}
void toAD(POINT p, float& a, float& d) {                          // window point
    a = (float)(vert() ? p.y : p.x); d = (float)(my().edge == ABE_TOP ? p.y : my().edge == ABE_BOTTOM ? H - 1 - p.y : my().edge == ABE_LEFT ? p.x : W - 1 - p.x);
}

Screen pickScreen() {
    auto v = screens(); if (v.empty()) return {}; if (!my().primary) for (auto& s : v) if (s.id == my().monitor) return s;
    for (auto& s : v) if (s.primary) return s; return v[0];              // the chosen screen is unplugged: use the primary until it's back
}

// ---- layout ----
struct Slot { int item; float base, at, size, open; };                        // item -1 = the opening for a dragged icon
std::vector<Slot> slots; float barA0 = 0, barA1 = 0;
float emptyLen() { return std::max(S * 3.f, vert() ? 0.f : 190 * dpi) + 2 * endPad(); }
float endPad() { return std::max(8.f, S * .28f); }
float sepBase() { return std::max(5.f, S * my().sepWidth / 100.f); }

// Openings between icons, each from 0 (shut) to 1, so icons slide aside and back instead of jumping. While an icon is held it isn't counted.
std::vector<float> gaps; float gapW = 0; UINT landing = 0; float landK = 1;       // landing: the icon gliding into its place
float gapSize() { return gapW > 0 ? gapW : (float)S + my().spacing; }
float restLength() { float n = 0; for (auto& s : slots) n += s.base; return n; }
void layout(float m, float k, bool settled = false) {      // settled: as it will be once everything has stopped sliding
    slots.clear(); int shownN = 0; bool sliding = false; auto open = [&](int n) { return settled ? gapAt == n && (dragging >= 0 || dropOver || visiting) ? 1.f : 0.f : n < (int)gaps.size() ? gaps[n] : 0.f; };
    for (int i = 0; i <= (int)my().items.size(); i++) {
        float o = open(shownN); if (o > 0) { slots.push_back({ -1, gapSize() * o, 0, 0, o }); sliding = true; }
        if (i == (int)my().items.size()) break; if (i == dragging) continue;
        o = landing && !settled && my().items[i].id == landing ? landK : 1; if (o < 1) sliding = true; slots.push_back({ i, (my().items[i].type == IT_SEPARATOR ? sepBase() : (float)S + my().spacing) * o, 0, 0, o }); shownN++;
    }
    float T = restLength(), s0 = (len - T) / 2, p = s0, N = 0, z = (float)std::max(S, Z), R = (S + my().spacing) * my().spread / 10.f;
    for (auto& s : slots) {
        float c = p + s.base / 2; p += s.base; s.size = s.base; bool sep = s.item >= 0 && my().items[s.item].type == IT_SEPARATOR;
        if (my().zoomOn && k > 0 && !sep) { float q = fabsf(m - c) / R; if (q < 1) s.size += (z - S) * k * s.open * (1 + cosf(3.14159265f * q)) / 2; } N += s.size;
    }
    float x = k > 0 && T > 0 ? m - (m - s0) / T * N : s0; if (k == 0 && !sliding) x = floorf(x);
    barA0 = x - endPad(); for (auto& s : slots) { s.at = x; x += s.size; } barA1 = x + endPad();
    if (my().items.empty()) { float w = std::min((float)len, emptyLen()) / 2; barA0 = std::min(barA0, floorf(len / 2.f - w)); barA1 = std::max(barA1, floorf(len / 2.f + w)); }        // an empty dock still has to be found and dropped on
}

int hitSlot(float a, float d) {
    for (int i = 0; i < (int)slots.size(); i++) { auto& s = slots[i]; if (a >= s.at && a < s.at + s.size) return d < my().gap + NEAR_PAD + s.size + 2 ? i : -1; } return -1;
}
int hitItem(float a, float d) { int i = hitSlot(a, d); return i < 0 ? -1 : slots[i].item; }
int gapFor(float a) { int n = 0; layout(0, 0, true); float p = 0; int g = gapAt; for (auto& s : slots) { if (s.item < 0) continue; p = s.at + s.size / 2; if (a > p) n++; } (void)g; return n; }

// ---- drawing ----
void freeSurface() {
    snapBmp.Reset(); face.Reset(); for (auto& i : my().items) if (i.pic) i.pic->bmp.clear();
    if (ctx) ctx->SetTarget(0); rt.Reset(); ctx.Reset(); if (compPic) { compPic->SetContent(0); comp->Commit(); } chain.Reset();
    bool others = false; for (auto& k : docks) others |= k.get() != this && k->chain; if (d3 && !others) { ComPtr<ID3D11DeviceContext> c; d3->GetImmediateContext(&c); c->ClearState(); c->Flush(); ComPtr<IDXGIDevice3> x; if (dev2) dev2->ClearResources(); if (SUCCEEDED(d3.As(&x))) x->Trim(); }
    if (dc) DeleteDC(dc); if (bmp) DeleteObject(bmp); dc = 0; bmp = 0;
}
static void freeGpu() { for (auto& k : docks) { k->freeSurface(); k->compPic.Reset(); k->compTo.Reset(); } comp.Reset(); dev2.Reset(); d3.Reset(); }

bool gpuStart() {
    auto mine = [&] { return compPic || SUCCEEDED(comp->CreateTargetForHwnd(view, TRUE, &compTo)) && SUCCEEDED(comp->CreateVisual(&compPic)) && SUCCEEDED(compTo->SetRoot(compPic.Get())); }; if (dev2 && comp) return mine(); freeGpu(); D3D_FEATURE_LEVEL fl[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 }; ComPtr<IDXGIDevice> x; ComPtr<ID2D1Factory1> f;
    return SUCCEEDED(D3D11CreateDevice(0, D3D_DRIVER_TYPE_HARDWARE, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED | D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS, fl, 3, D3D11_SDK_VERSION, &d3, 0, 0)) && SUCCEEDED(d3.As(&x)) && SUCCEEDED(d2d.As(&f)) && SUCCEEDED(f->CreateDevice(x.Get(), &dev2))
        && SUCCEEDED(DCompositionCreateDevice(x.Get(), IID_PPV_ARGS(&comp))) && mine();
}

bool gpuSurface() {
    if (!gpuStart()) return false; ComPtr<IDXGIDevice> x; ComPtr<IDXGIAdapter> a; ComPtr<IDXGIFactory2> f; ComPtr<IDXGISwapChain1> c; ComPtr<IDXGISurface> b; ComPtr<ID2D1Bitmap1> t; d3.As(&x); x->GetAdapter(&a); a->GetParent(IID_PPV_ARGS(&f));
    DXGI_SWAP_CHAIN_DESC1 d{}; d.Width = W; d.Height = H; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; d.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    if (!f || FAILED(f->CreateSwapChainForComposition(d3.Get(), &d, 0, &c)) || FAILED(c.As(&chain))) return false;
    if (FAILED(dev2->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &ctx)) || FAILED(chain->GetBuffer(0, IID_PPV_ARGS(&b)))) return false;
    if (FAILED(ctx->CreateBitmapFromDxgiSurface(b.Get(), D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96), &t))) return false;
    ctx->SetTarget(t.Get()); rt = ctx; rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); compPic->SetContent(chain.Get()); comp->Commit(); return true;
}

bool surface() {
    if (rt) return true; if (gpu) { if (gpuSurface()) return true; freeGpu(); gpu = false; for (auto& k : docks) { k->makeWindows(); if (k->shown) k->animate(); } }          // no usable graphics card: carry on without it
    HDC s = GetDC(0); dc = CreateCompatibleDC(s); ReleaseDC(0, s); BITMAPINFO b{}; b.bmiHeader = { sizeof b.bmiHeader, W, -H, 1, 32 };
    bmp = CreateDIBSection(dc, &b, 0, &bits, 0, 0); if (!bmp) return false; SelectObject(dc, bmp); ComPtr<ID2D1DCRenderTarget> t;
    auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    if (FAILED(d2d->CreateDCRenderTarget(&p, &t))) return false; RECT r{ 0, 0, W, H }; t->BindDC(dc, &r); rt = t; rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); return true;
}

// The windows move, show and stack together.
void showWindows(bool on) { if (view) ShowWindow(view, on ? SW_SHOWNOACTIVATE : SW_HIDE); ShowWindow(wnd, on ? SW_SHOWNOACTIVATE : SW_HIDE); if (!on && back) ShowWindow(back, SW_HIDE); }
void stack(HWND at) { SetWindowPos(wnd, at, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); if (view) SetWindowPos(view, wnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }

ID2D1Bitmap* level(IconPix& p, float size) {
    if (p.by != serial) { p.bmp.clear(); p.by = serial; }          // a picture belongs to the dock that made it
    if (p.bmp.size() != p.level.size()) { p.bmp.clear(); p.bmp.resize(p.level.size()); }
    int n = (int)p.level.size() - 1; while (n > 0 && p.level[n].w + .5f < size) n--;
    if (!p.bmp[n]) rt->CreateBitmap(D2D1::SizeU(p.level[n].w, p.level[n].h), p.level[n].px.data(), p.level[n].w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &p.bmp[n]);
    return p.bmp[n].Get();
}

// A small, already shrunken picture of what is under the dock; taken just before it slides in, while it isn't there yet.
void takeSnap() {
    int t = my().gap + barT, w = std::max(1, len / 4), h = std::max(1, t / 4); if (vert()) std::swap(w, h); RECT r; GetWindowRect(wnd, &r);
    int x = my().edge == ABE_RIGHT ? r.right - t : r.left, y = my().edge == ABE_BOTTOM ? r.bottom - t : r.top;
    HDC s = GetDC(0), m = CreateCompatibleDC(s); BITMAPINFO b{}; b.bmiHeader = { sizeof b.bmiHeader, w, -h, 1, 32 }; UINT32* q; HBITMAP k = CreateDIBSection(m, &b, 0, (void**)&q, 0, 0); HGDIOBJ o = SelectObject(m, k);
    SetStretchBltMode(m, HALFTONE); SetBrushOrgEx(m, 0, 0, 0); BOOL ok = StretchBlt(m, 0, 0, w, h, s, x, y, vert() ? t : len, vert() ? len : t, SRCCOPY); GdiFlush();
    snap = {}; if (ok) { snap.w = w; snap.h = h; snap.px.assign(q, q + (size_t)w * h); for (auto& c : snap.px) c |= 0xFF000000; }
    SelectObject(m, o); DeleteObject(k); DeleteDC(m); ReleaseDC(0, s); snapT = t; snapBmp.Reset(); face.Reset();
}

bool afloat() { return my().gap > 0 || my().glass.tray; }      // a tray shows its front edge even against the side of the screen
ID2D1Bitmap* behind() {
    if (my().glass.blur == 0 || !snap.w || my().mode != MODE_AUTOHIDE || liveBlur) return 0;
    if (my().glass.surface == SURF_SEVEN && (snapOf.intensity != my().glass.intensity || snapOf.surface != SURF_SEVEN || snapOf.tint != glassTint(my().glass))) snapBmp.Reset(); else if (my().glass.surface != SURF_SEVEN && snapOf.surface == SURF_SEVEN) snapBmp.Reset();
    if (!snapBmp) {
        Pix p = snap; int r = std::max(1, (int)(.254f * barT * my().glass.blur / 100 / 4 + .5f)); blurPix(p, r); snapOf = my().glass; snapOf.tint = glassTint(my().glass); if (snapOf.surface == SURF_SEVEN) for (auto& v : p.px) v = glassSeven(my().glass, v);
        rt->CreateBitmap(D2D1::SizeU(p.w, p.h), p.px.data(), p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &snapBmp);
    }
    return snapBmp.Get();
}

// A clicked icon hops twice, away from the screen edge: how far out it is now, or 0 once it has landed.
float hop(const Item& i) {
    if (!i.hopAt) return 0; float t = (float)(nowMs() - i.hopAt), h = std::min(S * .55f, 34 * dpi); if (t >= HOP1) { t -= HOP1; if (t >= HOP2) return 0; t /= HOP2; h *= .45f; } else t /= HOP1; return h * 4 * t * (1 - t);
}
bool hopping() { for (auto& i : my().items) if (i.hopAt) { if (nowMs() - i.hopAt < HOP1 + HOP2) return true; i.hopAt = 0; } return false; }

Str labelFor(const Item& i) {
    if (i.type == IT_BIN) return (i.title.empty() ? Str(L"Recycle Bin") : i.title) + (binFull ? binCount == 1 ? L" (1 Item)" : L" (" + std::to_wstring(binCount) + L" Items)" : L" (Empty)");
    return i.title + (i.offline ? L" (Offline)" : i.missing ? L" (Not Found)" : L"");
}

void placeBack(D2D1_RECT_F bar) {                // only used when Windows' own transparency effects are on
    if (!back) return; RECT w; GetWindowRect(wnd, &w); int x = w.left + (int)floorf(bar.left), y = w.top + (int)floorf(bar.top), cx = (int)ceilf(bar.right - bar.left), cy = (int)ceilf(bar.bottom - bar.top);
    bool on = liveBlur && shown && slideK < .02f; if (!on) { ShowWindow(back, SW_HIDE); return; }
    SetWindowPos(back, view ? view : wnd, x, y, cx, cy, SWP_NOACTIVATE | SWP_SHOWWINDOW); if (my().glass.tray) { POINT p[4]; int i = 0; for (auto& q : trayShape({ 0, 0, (float)cx, (float)cy }, my().edge, 0, 0)) p[i++] = { (int)q.x, (int)q.y }; SetWindowRgn(back, CreatePolygonRgn(p, 4, WINDING), FALSE); return; } int r = my().glass.radius * 2; SetWindowRgn(back, r ? CreateRoundRectRgn(0, 0, cx + 1, cy + 1, r, r) : 0, FALSE);
}

void mouseShape() {        // where wnd takes the mouse: the bar, and the zoomed icons while the pointer is there
    if (!gpu) return; float T = std::max(restLength(), my().items.empty() ? emptyLen() - 2 * endPad() : 0.f), g = inside || zoomK > 0 ? (std::max(Z, S) - S) * my().spread / 10.f : 0, a0 = (len - T) / 2 - endPad() - g, a1 = (len + T) / 2 + endPad() + g; auto q = box(a0, 0, a1, my().gap + barT + (g > 0 ? std::max(0.f, (float)Z - S) : 0.f)); RECT r{ (LONG)q.left, (LONG)q.top, (LONG)ceilf(q.right), (LONG)ceilf(q.bottom) };
    if (EqualRect(&r, &shapeNow)) return; shapeNow = r; SetWindowRgn(wnd, CreateRectRgnIndirect(&r), FALSE);
}
void redraw() {
    if (!wnd || !shown || !surface()) return; LARGE_INTEGER a, b; QueryPerformanceCounter(&a); drawDock(); QueryPerformanceCounter(&b); if (testMode && moving && trace.size() < 5000) { trace.push_back({ b.QuadPart, b.QuadPart - a.QuadPart, hover }); }
}
bool sliding() { if (landK < 1) return true; for (float g : gaps) if (g > 0 && g < 1) return true; return false; }
GlassSpot spotIs{}; const GlassSpot* spotOf() {       // where the dock is, and how bright it is there, for glass that goes by it
    if (my().glass.surface != SURF_SEVEN && my().glass.surface != SURF_VISTA) return 0; RECT r; GetWindowRect(wnd, &r); auto q = box(0, (float)my().gap, (float)len, (float)my().gap + barT); spotIs = { (int)(r.left + q.left), (int)(r.top + q.top), .45f }; RECT at{ spotIs.x, spotIs.y, (LONG)(r.left + q.right), (LONG)(r.top + q.bottom) }; spotIs.light = wallBright(at); return &spotIs;
}
void drawDock() {
    layout(hover, zoomK); float off = slideK * (my().gap + barT + shadowReach()); auto R = [&](float a0, float d0, float a1, float d1) { return box(a0, d0 - off, a1, d1 - off); };
    rt->BeginDraw(); rt->Clear(D2D1::ColorF(0, 0));
    float out = trayReach(my().glass, (float)barT); D2D1_RECT_F bar = R(std::max(0.f, floorf(barA0) - out), (float)my().gap, std::min((float)len, ceilf(barA1) + out), (float)my().gap + barT);
    if (!face || faceTint != glassTint(my().glass)) { faceTint = glassTint(my().glass); face = glassFace(rt.Get(), box(0, (float)my().gap, (float)len, (float)my().gap + barT), my().edge, afloat(), my().glass, behind(), box(0, 0, (float)len, (float)snapT), spotOf()); }
    drawGlass(rt.Get(), bar, R(0, (float)my().gap, (float)len, (float)my().gap + barT), my().edge, afloat(), my().glass, face.Get());
    int lab = -1; int n = 0;
    for (auto& s : slots) {
        n++; if (s.item < 0) {                          // the opening, outlined in the accent colour for something from outside
            if (!dropOver || s.size < 16) continue; ComPtr<ID2D1SolidColorBrush> b; rt->CreateSolidColorBrush(D2D1::ColorF(accentLook(cfg.accent).accent, .9f * s.open), &b); auto q = R(s.at + 3, my().gap + NEAR_PAD + 2.f, s.at + s.size - 3, my().gap + NEAR_PAD + S - 2.f); rt->DrawRoundedRectangle(D2D1::RoundedRect(q, 6, 6), b.Get(), 2); continue;
        }
        Item& i = my().items[s.item]; if (landing && i.id == landing) continue; if (i.type == IT_SEPARATOR) { drawSeparator(rt.Get(), s.at + s.size / 2, R(barA0, (float)my().gap, barA1, (float)my().gap + barT), my().edge, my().glass); continue; }
        float z = s.size - my().spacing, a = s.at + my().spacing / 2.f, d = (float)my().gap + NEAR_PAD; bool still = (zoomK == 0 || z - S < .02f && zoomK < .01f) && !sliding(); if (still) { a = floorf(a); z = (float)S; }
        if (s.item == press && dragging < 0 && inside) { d -= 1; } float up = hop(i); d += up;
        if (i.pic && !i.pic->level.empty()) rt->DrawBitmap(level(*i.pic, z), R(a, d, a + z, d + z), i.missing ? .45f : 1.f, still && up == 0 && slideK == 0 && i.pic->level.back().w == S ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        if (my().indicators && i.running) { ComPtr<ID2D1SolidColorBrush> b; rt->CreateSolidColorBrush(D2D1::ColorF(accentLook(cfg.accent).accent), &b); float w = std::max(6.f, z * .3f), m = a + z / 2; rt->FillRoundedRectangle(D2D1::RoundedRect(R(m - w / 2, my().gap + 1.f, m + w / 2, my().gap + 3.5f), 1, 1), b.Get()); }
        if (s.item == hot && !i.hopAt) lab = n - 1;
    }
    if (my().labels && lab >= 0 && dragging < 0 && inside && slideK < .5f) {
        auto& s = slots[lab]; Str t = labelFor(my().items[s.item]); if (dropOver && my().items[s.item].type == IT_BIN) t = L"Move To Recycle Bin"; ComPtr<IDWriteTextLayout> l;
        float w, h; if (!t.empty()) l = labelMake(my(), t, dpi, w, h); if (l) {
            float d = my().gap + NEAR_PAD + std::max(s.size - my().spacing, (float)barT - NEAR_PAD) + 7 * dpi, c = s.at + s.size / 2; D2D1_RECT_F q;
            if (vert()) q = R(c - h / 2, d, c + h / 2, d + w); else { float x = std::min(len - w - 2, std::max(2.f, c - w / 2)); q = R(x, d, x + w, d + h); } q.left = floorf(q.left); q.top = floorf(q.top); q.right = q.left + (float)(int)w; q.bottom = q.top + (float)(int)h;
            labelDraw(my(), rt.Get(), l.Get(), q, dpi);
        }
    }
    if (my().items.empty() && !vert() && slideK < .5f && !dropOver && !visiting) {
        float w, h; if (auto l = labelMake(my(), L"Drag Icons Here", dpi, w, h)) { float k = std::min(1.f, std::min(barT * .8f / h, (barA1 - barA0) * .92f / w)); auto q = R((barA0 + barA1) / 2 - w * k / 2, my().gap + barT / 2.f - h * k / 2, (barA0 + barA1) / 2 + w * k / 2, my().gap + barT / 2.f + h * k / 2); if (k < 1) l = labelMake(my(), L"Drag Icons Here", dpi * k, w, h); if (l) labelDraw(my(), rt.Get(), l.Get(), q, dpi * k); }
    }
    HRESULT hr = rt->EndDraw(); mouseShape();
    if (gpu) { if (SUCCEEDED(hr)) hr = chain->Present(0, 0); if (FAILED(hr)) { freeGpu(); animate(); return; } placeBack(bar); return; }      // the card was reset or changed: start again
    if (hr == D2DERR_RECREATE_TARGET) { freeSurface(); return; } GdiFlush();
    SIZE z{ W, H }; POINT o{ 0, 0 }; BLENDFUNCTION f{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UpdateLayeredWindow(wnd, 0, 0, &z, dc, &o, 0, &f, ULW_ALPHA); placeBack(bar);
}
// ---- icons ----
struct IconJob { Item item; Str style; UINT gen; int big, rest; bool full, check; HWND to; };
struct IconDone { UINT id, gen; IconRef pic; bool missing, net, offline, last; };
// Something on another PC gets a picture from its name alone first, then the PC is asked. check: only see whether it has come or gone.
void loadOne(Item& i, bool check = false) {
    if (i.type == IT_SEPARATOR || check && i.checking) return; i.checking = true; auto* j = new IconJob{ i, iconLook(), iconGen, std::max(S, Z), S, binFull, check && i.pic && !i.pic->level.empty(), hMain }; j->item.pic.reset();
    TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE inst, void* p) {
        CallbackMayRunLong(inst); std::unique_ptr<IconJob> j((IconJob*)p); HRESULT co = CoInitializeEx(0, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); Str host = j->item.type == IT_SHORTCUT ? netHost(expand(j->item.target)) : Str();
        auto send = [&](bool pic, bool reach, bool offline, bool last) {
            auto* r = new IconDone{ j->item.id, j->gen, std::make_shared<IconPix>(), j->item.missing, !host.empty(), offline, last }; Pix x;
            if (pic && loadItemPix(j->item, j->style, j->full, j->big, x, r->missing, reach)) { r->pic->level.push_back(x); for (int s = j->big; s > j->rest * 2; ) { s = s / 2; r->pic->level.push_back(resizePix(x, s, s)); } if (r->pic->level.back().w != j->rest) r->pic->level.push_back(resizePix(x, j->rest, j->rest)); }
            if (offline) r->missing = true; else if (!last) r->missing = false; if (!PostMessage(j->to, WM_APP_ICON, 0, (LPARAM)r)) delete r;
        };
        if (host.empty()) send(true, true, false, true);
        else { if (!j->check) send(true, false, j->item.offline, false); if (!netUp(host, 10000, 6000)) send(false, false, true, true); else send(!j->check || j->item.missing, true, false, true); }
        if (SUCCEEDED(co)) CoUninitialize();
    }, j, 0);
}
void reload() { iconGen = ++iconGens; for (auto& i : my().items) loadOne(i); }
void iconDone(IconDone* r) { if (r->gen != iconGen) return; for (auto& i : my().items) if (i.id == r->id) { i.missing = r->missing; i.net = r->net; i.offline = r->offline; if (r->last) i.checking = false; if (!r->pic->level.empty()) i.pic = r->pic; } if (shown) animate(); }

// ---- place and size ----
void appbar(DWORD m, APPBARDATA& a) { a.cbSize = sizeof a; a.hWnd = strip; a.uCallbackMessage = WM_APP_BAR; SHAppBarMessage(m, &a); }
bool reserves() { return my().mode == MODE_VISIBLE && !testMode; }
int rank() { return reserves() ? 0 : my().mode == MODE_AUTOHIDE ? 2 : 1; }
bool beside(const Dock& k) { return &k != this && k.scr.id == scr.id && k.my().edge == my().edge; }       // on the same edge of the same screen
int thick() { return my().gap * 2 + barT; }
static float scaleOf(HMONITOR m) { UINT dx = 96, dy; typedef HRESULT(WINAPI* G)(HMONITOR, int, UINT*, UINT*); static auto g = (G)GetProcAddress(LoadLibrary(L"shcore.dll"), "GetDpiForMonitor"); if (g) g(m, 0, &dx, &dy); return dx / 96.f; }
static int grown(int s, int percent) { return std::max(s, std::min<int>(ZOOM_PX_MOST, (s * percent + 50) / 100)); }        // an icon drawn at s, at its largest
// The size icons are drawn at: the one that was set, or less if that's what it takes to fit the screen rather than run off it. big: how large one of a size grows
template<class F> int fit(F big) {
    int n = 0, sep = 0, was = S; for (auto& i : my().items) i.type == IT_SEPARATOR ? sep++ : n++;
    for (S = my().size; S > 16; S--) if (n * (S + my().spacing) + sep * sepBase() + 2 * endPad() + (big(S) - S) * my().spread / 10.f <= len - 8) break;
    std::swap(S, was); return was;
}
int fitZoomed(int percent) { return fit([&](int s) { return my().zoomOn ? grown(s, percent) : s; }); }
void measure() {
    scr = pickScreen(); MONITORINFO mi{ sizeof mi }; GetMonitorInfo(scr.h, &mi); dpi = scaleOf(scr.h);
    RECT m = mi.rcMonitor, w = mi.rcWork; area = m; len = vert() ? w.bottom - w.top : m.right - m.left; sizes();
}
void sizes() {         // S, Z and barT, for the length there is
    pct = my().zoom; if (!pct) { int px = std::max(my().zoomPx, my().size), s = fit([&](int) { return px; }), p = std::min<int>(ZOOM_MOST, (px * 100 + s / 2) / s);       // what the pixels come to on this screen, laid out as versions that kept them did
        // On a screen too small for the dock that's more than was meant, and far too much back on a larger one. So it isn't noted until the icons are at their full size; till then the least so far is used
        if (pxOf != my().zoomPx || sizeOf != my().size) { pxOf = my().zoomPx; sizeOf = my().size; pctLow = p; } pct = pctLow = std::min(pctLow, p); roomy = s == my().size; if (roomy) SetTimer(hMain, T_ZOOM, 3000, 0);
    }
    S = fitZoomed(pct); Z = my().zoomOn ? grown(S, pct) : S;
    barT = S + NEAR_PAD + FAR_PAD;
}
// A dock at the side is as long as the docks above and below it leave room for, which is only known once those have been placed. True when that changed something
bool refit() { if (!vert()) return false; MONITORINFO mi{ sizeof mi }; if (!GetMonitorInfo(scr.h, &mi)) return false; int l = len, s = S, z = Z; len = mi.rcWork.bottom - mi.rcWork.top; sizes(); return l != len || s != S || z != Z; }
// Docks on one edge sit in rows. Ones that keep windows away are nearest to it, then the others that always show, then the ones that hide;
// within each of those they go by their order in the settings. rows: every dock in that order. again: ask Windows for the room afresh.
void place(const std::vector<Dock*>& rows, bool again) {
    MONITORINFO mi{ sizeof mi }; GetMonitorInfo(scr.h, &mi); RECT m = mi.rcMonitor, w = mi.rcWork; int need = thick(); if (vert()) len = w.bottom - w.top;
    bool want = reserves(), keep = want && barReg && reserved && !again;
    if (!barReg || (reserved && !want)) { APPBARDATA a{}; if (barReg) appbar(ABM_REMOVE, a); if (!testMode) appbar(ABM_NEW, a); barReg = true; }
    reserved = want; RECT edge = w;
    if (keep) edge = room; else if (want) {
        APPBARDATA a{}; a.uEdge = my().edge; a.rc = m; auto cut = [&] { if (my().edge == ABE_TOP) a.rc.bottom = a.rc.top + need; else if (my().edge == ABE_BOTTOM) a.rc.top = a.rc.bottom - need; else if (my().edge == ABE_LEFT) a.rc.right = a.rc.left + need; else a.rc.left = a.rc.right - need; };
        cut(); appbar(ABM_QUERYPOS, a); cut(); int own = 0, top = my().edge == ABE_BOTTOM ? skinBarTop(scr.h, own) : 0, low = top && a.rc.bottom == own ? top - own : 0;       // Windows only knows its own taskbar: sit on the shorter skinned one, and keep that much less room
        if (low) a.rc.top = std::min<LONG>(a.rc.top + low, a.rc.bottom - 1); appbar(ABM_SETPOS, a); edge = a.rc; edge.bottom += low; room = edge;
    } else GetMonitorInfo(scr.h, &mi), edge = mi.rcWork; placedIn = mi.rcWork;
    if (my().edge == ABE_TOP) area.top = edge.top; else if (my().edge == ABE_BOTTOM) area.bottom = edge.bottom; else if (my().edge == ABE_LEFT) area.left = edge.left; else area.right = edge.right; if (vert()) { area.top = w.top; area.bottom = w.bottom; }
    line = area; int in = 0; if (!want) for (Dock* k : rows) { if (k == this) break; if (beside(*k) && !k->reserves()) in += k->my().gap + k->barT + (int)(4 * dpi); }
    for (Dock* k : rows) if (!want && beside(*k) && k->reserves()) { (my().edge == ABE_TOP ? line.top : my().edge == ABE_BOTTOM ? line.bottom : my().edge == ABE_LEFT ? line.left : line.right) = my().edge == ABE_TOP ? k->area.top : my().edge == ABE_BOTTOM ? k->area.bottom : my().edge == ABE_LEFT ? k->area.left : k->area.right; break; }      // the pointer still wakes this one at the very edge
    if (my().edge == ABE_TOP) area.top += in; else if (my().edge == ABE_BOTTOM) area.bottom -= in; else if (my().edge == ABE_LEFT) area.left += in; else area.right -= in; covered = false; for (Dock* k : rows) covered |= beside(*k) && k->rank() < 2 && k->my().mode != MODE_DESKTOP;
    float lw, lh; labelMake(my(), L"\u00C1g", dpi, lw, lh);      // room for a name past the icons
    depth = my().gap + NEAR_PAD + std::max(Z, S) + (int)shadowReach() + (int)(vert() ? labelMost(my()) * dpi + 30 * dpi : lh + 12 * dpi);
}

HWND zpos() { return my().mode == MODE_DESKTOP ? HWND_BOTTOM : HWND_TOPMOST; }
void showStrip(bool on) {
    if (!on) { ShowWindow(strip, SW_HIDE); return; } layout(0, 0); int a0 = std::max(0, (int)barA0), a1 = std::min(len, (int)barA1); POINT past = { (line.left + line.right) / 2, (line.top + line.bottom) / 2 };
    if (my().edge == ABE_TOP) past.y = line.top - 2; else if (my().edge == ABE_BOTTOM) past.y = line.bottom + 1; else if (my().edge == ABE_LEFT) past.x = line.left - 2; else past.x = line.right + 1; int t = MonitorFromPoint(past, MONITOR_DEFAULTTONULL) ? 3 : 1;
    if (my().items.empty()) { a0 = len / 4; a1 = len * 3 / 4; } if (covered) t = 1;
    int x = my().edge == ABE_RIGHT ? line.right - t : vert() ? line.left : line.left + a0, y = my().edge == ABE_BOTTOM ? line.bottom - t : vert() ? line.top + a0 : line.top;
    HWND under = 0; if (covered) for (auto& k : docks) if (beside(*k) && k->rank() < 2 && k->shown && k->my().mode != MODE_DESKTOP) under = k->wnd;       // clicks on that dock still reach it; it passes on a touch of the edge
    SetWindowPos(strip, under ? under : HWND_TOPMOST, x, y, vert() ? t : a1 - a0, vert() ? a1 - a0 : t, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

bool away() { return full && my().hideFull; }
// Looks whether a full-screen program is there now, and puts the dock away for it or brings it back.
void lookFull() {
    bool was = away(); full = screenFilled(scr.h); if (away() == was) return;
    if (away()) { shown = false; moving = false; showWindows(false); showStrip(false); runTimer(false); fullSoon(); } else if (my().mode == MODE_AUTOHIDE) showStrip(true); else showDock(false);
}
// Puts the edge back over a window that stays on top and has come to lie over it
void overAll() {
    RECT a, b, c; if (covered || !IsWindowVisible(strip) || !GetWindowRect(strip, &a)) return;
    for (HWND h = GetWindow(strip, GW_HWNDPREV); h; h = GetWindow(h, GW_HWNDPREV)) if (IsWindowVisible(h) && GetWindowThreadProcessId(h, 0) != GetCurrentThreadId() && GetWindowRect(h, &b) && IntersectRect(&c, &a, &b)) { SetWindowPos(strip, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); return; }
}
void showDock(bool now) {
    lookFull(); if (away()) return; KillTimer(strip, T_SHOW); waiting = false; if (shown && slideTo == 0) return;
    if (!shown) {
        stack(zpos()); if (my().mode == MODE_AUTOHIDE) takeSnap(); shown = true; slideK = now ? 0.f : 1.f; hover = hoverTo = -1; zoomK = 0; hot = -1; inside = false; tracking = false;
        for (auto& i : my().items) if (i.missing || i.net) loadOne(i, true); shown = true; runTimer(my().indicators);
    }
    slideTo = 0; moving = true; QueryPerformanceCounter(&last); redraw(); showWindows(true); showStrip(false);
}
void hideDock(bool now) {
    if (!shown) { showStrip(my().mode == MODE_AUTOHIDE && !away()); return; }
    slideTo = 1; moving = true; QueryPerformanceCounter(&last); if (now) { slideK = 1; frame(); }
}

// True when a setting that shows on the dock itself is not what it was the last time: only those bring an auto-hidden dock out.
bool lookChanged() {
    Str s; auto n = [&](int v) { s += std::to_wstring(v) + L"|"; }; auto t = [&](const Str& v) { s += v + L"|"; }; n(my().edge); n(my().mode); n(my().primary); t(my().monitor); n(my().size); n(my().spacing); n(my().sepWidth); n(my().gap); n(my().indicators);
    n(my().zoomOn); if (my().zoomOn) { n(pct); n(my().spread); } n(my().labels); if (my().labels) { t(my().labelFont); n(my().labelSize); n(my().labelWeight); n(my().labelStretch); n(my().labelItalic); n(my().labelBox); n(my().labelText); if (my().labelBox) n(my().labelBack); }
    t(cfg.iconStyle); for (auto& w : cfg.winIcons) { n(w.first); t(w.second); } for (auto& i : my().items) { n(i.type); t(i.title); t(i.target); t(i.icon); t(i.iconFull); }
    bool ch = !lookWas.empty() && (s != lookWas || !sameGlass(glassWas, my().glass)); lookWas = s; glassWas = my().glass; return ch;
}
void settle() {
    bool look = lookChanged(); int w = vert() ? depth : len, h = vert() ? len : depth;
    int x = my().edge == ABE_RIGHT ? area.right - w : area.left, y = my().edge == ABE_BOTTOM ? area.bottom - h : area.top; RECT at; GetWindowRect(wnd, &at);
    if (shown && rt && w == W && h == H && at.left == x && at.top == y && edgeWas == my().edge && screenWas == scr.id) face.Reset();      // same place and size: keep the picture, or the dock blinks
    else { freeSurface(); W = w; H = h; SetWindowPos(wnd, zpos(), x, y, w, h, SWP_NOACTIVATE); if (view) SetWindowPos(view, wnd, x, y, w, h, SWP_NOACTIVATE); shapeNow = {}; }
    edgeWas = my().edge; screenWas = scr.id;
    liveBlur = transparencyOn() && my().glass.blur > 0 && !my().glass.tray;       // Windows can blur past a slanted side, so a tray only uses the picture taken before it slides in
    if (liveBlur && !back) {
        back = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"StormDockBack", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, hInst, 0); struct A { int s, f; DWORD c; int a; } a{ 3, 0, 0, 0 }; struct D { int a; void* p; SIZE_T n; } d{ 19, &a, sizeof a };
        typedef BOOL(WINAPI* F)(HWND, D*); if (auto f = (F)GetProcAddress(GetModuleHandle(L"user32"), "SetWindowCompositionAttribute")) f(back, &d);
    } else if (!liveBlur && back) { DestroyWindow(back); back = 0; }
    if (sizedS != S || sizedZ != Z) { bool first = !sizedS; sizedS = S; sizedZ = Z; if (first) reload(); else SetTimer(strip, T_RETRY, 200, 0); } runTimer(my().indicators && shown);
    full = screenFilled(scr.h); if (away()) { shown = false; showWindows(false); showStrip(false); fullSoon(); return; }
    bool hides = my().mode == MODE_AUTOHIDE; if (hides && !held_() && !shown) { if (look) showDock(false); else showStrip(true); } else if (!shown) showDock(true); else { if (look || !hides) { if (slideTo) animate(); slideTo = 0; } redraw(); showWindows(true); showStrip(false); }
    if (hides && shown && (look || !leaving)) leaveIn(uiOpen() ? 2500 : 1500);        // long enough to see what a setting did. Other changes leave a dock that is on its way out alone
}
bool displayMoved() { Screen s = pickScreen(); MONITORINFO mi{ sizeof mi }; GetMonitorInfo(s.h, &mi); RECT k = mi.rcWork; int own = 0, top = skinBarTop(s.h, own); float sc = scaleOf(s.h); if (s.h == monWas && top == skinWas && sc == scaleWas && EqualRect(&k, &workWas) && (reserves() || EqualRect(&k, &placedIn)) && EqualRect(&mi.rcMonitor, &screenRect)) return false; monWas = s.h; skinWas = top; scaleWas = sc; workWas = k; screenRect = mi.rcMonitor; return true; }        // placedIn: the skinned taskbar can change the room while a dock is being placed, and that dock then isn't where it should be though nothing is new

bool cursorIn() {
    POINT p; GetCursorPos(&p); RECT r; GetWindowRect(wnd, &r); p.x -= r.left; p.y -= r.top; float a, d; toAD(p, a, d);
    return d >= -2 && d <= my().gap + barT + 2 + zoomK * std::max(0, Z - S) && a >= barA0 - 2 && a <= barA1 + 2;
}

bool frame() {
    if (!moving) return false; LARGE_INTEGER n, f; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f); float dt = std::min(.05f, (float)(n.QuadPart - last.QuadPart) / f.QuadPart); last = n;
    float zt = inside && my().zoomOn && dragging < 0 && !dropOver && slideTo == 0 ? 1.f : 0.f; auto go = [&](float& v, float t, float ms) { v += (t - v) * (1 - expf(-dt * 1000 / ms)); if (fabsf(v - t) < .004f) v = t; };
    if (inside && dragging < 0 && !testMode) { POINT p; float a, d; if (GetCursorPos(&p) && ScreenToClient(wnd, &p)) { toAD(p, a, d); atA = a; atD = d; float s0 = (len - restLength()) / 2; hoverTo = std::min(len - s0, std::max(s0, a)); } }      // where the pointer is now, not at its last message
    go(zoomK, zt, 30); go(slideK, slideTo, 45);
    double now = nowMs(); if (now - paceAt > 60 || !inside) { speed = 0; paceOf = hoverTo; paceAt = now; } else if (now - paceAt > 2) { float v = (hoverTo - paceOf) / (float)(now - paceAt); speed = fabsf(v) < fabsf(speed) || v * speed < 0 ? v : speed + (v - speed) * .6f; paceOf = hoverTo; paceAt = now; }
    float lead = std::min(S * 1.5f, std::max(S * -1.5f, speed * 8)); hover = inside ? std::min(len - (len - restLength()) / 2, std::max((len - restLength()) / 2, hoverTo + lead)) : hoverTo;      // where it will be once this frame is seen
    bool busy = false; if ((int)gaps.size() > (int)my().items.size() + 1) gaps.resize(my().items.size() + 1); for (int i = 0; i < (int)gaps.size(); i++) { float to = i == gapAt && (dragging >= 0 || dropOver || visiting) ? 1.f : 0.f; go(gaps[i], to, 55); busy |= gaps[i] != to; } go(landK, 1, 45); busy |= landK < 1;
    busy |= dragStep(dt); busy |= puffStep();
    if (slideTo == 1 && slideK > .985f) slideK = 1;
    if (slideTo == 1 && slideK == 1 && !busy) { shown = false; moving = false; zoomK = 0; showWindows(false); runTimer(false); freeSurface(); snap = {}; showStrip(my().mode == MODE_AUTOHIDE && !away()); return false; }
    if (zoomK == zt && slideK == slideTo && GetTickCount64() - lastMouse > 120 && !hopping() && !busy) moving = false;
    if (inside && dragging < 0 && !dropOver) { layout(hover, zoomK); hot = hitItem(atA, atD); if (hot >= 0 && my().items[hot].type == IT_SEPARATOR) hot = -1; }      // icons move under a still pointer too
    redraw(); return moving;
}
void animate() { if (!moving) { moving = true; QueryPerformanceCounter(&last); } }


bool held_() { return holdAll || holds.count(id); }                    // a menu is open for it
bool withMe(const Dock& k) { return my().mode == MODE_AUTOHIDE && k.my().mode == MODE_AUTOHIDE && beside(k); }        // hiding docks on one edge come and go together
void reveal(bool stay) { showDock(false); if (my().mode == MODE_AUTOHIDE) leaveIn(stay ? 3000 : my().hideDelay + 300); }
void revealAll(bool stay) { reveal(stay); for (auto& k : docks) if (withMe(*k)) k->reveal(stay); }
void edgeTouched() { if (shown || waiting || !IsWindowVisible(strip)) return; waiting = true; SetTimer(strip, T_SHOW, std::max(10, my().showDelay), 0); }
void raise() { bool any = false; for (auto& k : docks) any |= beside(*k) && k->shown; if (any && my().mode != MODE_DESKTOP) stack(HWND_TOPMOST); }        // its zoomed icons and names go over the next row

// ---- dropping files in ----
DWORD dropOn(POINTL q, DWORD allowed, bool onStrip) {
    if (onStrip) { revealAll(false); leaveIn(1500); return DROPEFFECT_NONE; }
    POINT p{ q.x, q.y }; ScreenToClient(wnd, &p); float a, d; toAD(p, a, d); dropOver = true; inside = true; int h = hitItem(a, d); DWORD fx = DROPEFFECT_NONE;
    if (h >= 0 && my().items[h].type == IT_BIN) { gapAt = -1; hot = h; fx = allowed & DROPEFFECT_MOVE ? DROPEFFECT_MOVE : DROPEFFECT_COPY; }
    else if (!my().locked) { hot = -1; gapAt = -1; int g = gapFor(a); gapAt = g; if (gaps.size() <= my().items.size()) gaps.resize(my().items.size() + 1); gapW = 0; fx = allowed & DROPEFFECT_LINK ? DROPEFFECT_LINK : DROPEFFECT_COPY; }
    animate(); redraw(); return fx;
}
void dropEnd() { dropOver = false; gapAt = -1; inside = false; hot = -1; animate(); redraw(); if (my().mode == MODE_AUTOHIDE) leaveIn(my().hideDelay + 200); }
DWORD dropDone(IDataObject* o, POINTL p, DWORD allowed, bool onStrip) {
    DWORD fx = dropOn(p, allowed, onStrip); int g = gapAt, h = hot; dropEnd(); if (!fx) return 0; auto v = dropped(o);
    if (h >= 0) { std::vector<Str> f; for (auto& s : v) if (s.size() > 3 && (s[1] == L':' || s[0] == L'\\') && GetFileAttributes(s.c_str()) != INVALID_FILE_ATTRIBUTES) f.push_back(s); if (!f.empty()) recycle(f); return DROPEFFECT_COPY; }
    std::vector<Item> n; for (auto& s : v) n.push_back(itemFromPath(s)); if (!n.empty()) { gaps.clear(); addItems(n, id, g); } return DROPEFFECT_COPY;
}

// ---- dragging an icon that is already on the dock ----
// The held icon is a small window of its own, so it can leave the dock. It starts exactly over the icon it came from.
bool offDock(float d) { return d > my().gap + barT + S * 1.2f || d < -S; }

bool slotOnScreen(int item, float& x, float& y, float& z) {        // the middle of an icon, and its size
    for (auto& s : slots) if (s.item == item) { bool sep = my().items[item].type == IT_SEPARATOR; z = sep ? (float)S : S + (s.size - s.base) ; float m = s.at + s.size / 2, d = (float)my().gap + NEAR_PAD; auto r = box(m - z / 2, d, m + z / 2, d + z); POINT o{}; ClientToScreen(wnd, &o); x = o.x + (r.left + r.right) / 2; y = o.y + (r.top + r.bottom) / 2; return true; } return false;
}
void pickUp(int n, POINT from) {
    Item& i = my().items[n]; landing = 0; landK = 1; layout(hover, zoomK); held = {}; held.by = this; held.pic = i.pic; if (!slotOnScreen(n, held.x, held.y, held.z)) return;
    if (i.type == IT_SEPARATOR) { held.pic = std::make_shared<IconPix>(); Pix p; p.w = p.h = S; p.px.assign((size_t)S * S, 0); for (int k = S / 8; k < S - S / 8; k++) for (int w = 0; w < 3; w++) p.px[vert() ? (size_t)(S / 2 - 1 + w) * S + k : (size_t)k * S + S / 2 - 1 + w] = w == 1 ? 0xE0E0E0E0 : 0x60000000; held.pic->level.push_back(p); }
    POINT s = from; ClientToScreen(wnd, &s); held.z0 = held.z; held.gx = held.x - s.x; held.gy = held.y - s.y; gapW = i.type == IT_SEPARATOR ? sepBase() : (float)S + my().spacing; gaps.assign(my().items.size(), 0); gaps[n] = 1; dragging = n; gapAt = n; hot = -1; SetCursor(LoadCursor(0, IDC_ARROW)); animate(); heldShow();
}
// Another dock the held icon is over. One that is hidden comes out when the icon is taken to its edge.
Dock* dockUnder(POINT s) {
    for (auto& k : docks) if (k.get() != this) {
        if (!k->shown || k->slideTo == 1) { RECT r; if (IsWindowVisible(k->strip) && GetWindowRect(k->strip, &r) && InflateRect(&r, 2, 2) && PtInRect(&r, s)) { k->showDock(false); k->leaveIn(1500); } if (!k->shown) continue; }
        if (k->my().mode == MODE_DESKTOP && GetAncestor(WindowFromPoint(s), GA_ROOT) != k->wnd) continue; POINT p = s; float a, d; ScreenToClient(k->wnd, &p); k->toAD(p, a, d); float more = k->S * .5f; if (d >= -2 && d <= k->my().gap + k->barT + more && a >= k->barA0 - more && a <= k->barA1 + more) return k.get();
    }
    return 0;
}
void visit(POINT s, bool separator) { POINT p = s; float a, d; ScreenToClient(wnd, &p); toAD(p, a, d); visiting = true; inside = false; hot = -1; gapAt = -1; gapW = separator ? sepBase() : (float)S + my().spacing; int g = gapFor(a); gapAt = g; if (gaps.size() <= my().items.size()) gaps.resize(my().items.size() + 1); animate(); }
void visitEnd() { if (!visiting) return; visiting = false; gapAt = -1; animate(); if (my().mode == MODE_AUTOHIDE) leaveIn(my().hideDelay + 300); }
void dragMove(POINT c) {
    float a, d; toAD(c, a, d); held.a = a; held.d = d; POINT s = c; ClientToScreen(wnd, &s); held.dropAt = s; bool home = d >= 0 && d <= my().gap + barT && a >= barA0 && a <= barA1; Dock* t = home ? 0 : dockUnder(s); held.to = t ? t->id : 0; held.stay = t && t->my().locked;
    for (auto& k : docks) if (k.get() != t || held.stay) k->visitEnd(); if (t && !held.stay) t->visit(s, my().items[dragging].type == IT_SEPARATOR);
    held.out = !t && offDock(d); gapAt = -1; int g = gapFor(a); gapAt = held.out || t ? -1 : g; float k = held.z0 > 0 ? held.z / held.z0 : 1; held.x = s.x + held.gx * k; held.y = s.y + held.gy * k;
}
bool dragStep(float dt) {
    if (held.by != this) { landing = 0; landK = 1; return false; } if (held.hide && !--held.hide) ShowWindow(ghost, SW_HIDE); auto go = [&](float& v, float t, float ms) { v += (t - v) * (1 - expf(-dt * 1000 / ms)); };
    if (dragging >= 0) { if (!testMode) { POINT p; if (GetCursorPos(&p) && ScreenToClient(wnd, &p)) dragMove(p); } const Dock* o = dockFind(held.to); if (!o) o = this; go(held.z, o->S + (std::max(o->S, o->Z) - o->S) * .5f, 60); go(held.alpha, held.out ? .72f : 1.f, 60); heldShow(); return true; }
    if (landing) {
        float x, y, z, u = std::min(1.f, (float)((nowMs() - held.t0) / 190)), e = 1 - (1 - u) * (1 - u) * (1 - u); int at = -1; for (int i = 0; i < (int)my().items.size(); i++) if (my().items[i].id == landing) at = i; layout(hover, zoomK);
        if (at < 0 || !slotOnScreen(at, x, y, z) || u >= 1) { landing = 0; landK = 1; held.hide = 2; }      // the dock draws it from here; the held one goes a moment later so it never blinks
        else { held.x = held.fx + (x - held.fx) * e; held.y = held.fy + (y - held.fy) * e; held.z = held.fz + (z - held.fz) * e; held.alpha += (1 - held.alpha) * e; } heldShow(); return true;
    }
    return held.hide > 0;
}

// ---- a puff of smoke where an icon was dropped off the dock ----
bool puffStep() { if (!puff.on || puff.by != this) return false; float t = (float)((nowMs() - puff.t0) / PUFF_MS); if (t >= 1) { puff.on = false; puff.pic = {}; ShowWindow(smoke, SW_HIDE); return false; } puffDraw(t); return true; }

void closing(int at, bool separator) { landing = 0; landK = 1; gapW = separator ? sepBase() : (float)S + my().spacing; gaps.assign(my().items.size() + 1, 0); if (at >= 0 && at < (int)gaps.size()) gaps[at] = 1; animate(); }
// An icon held over this dock was let go: it moves here from the other one.
void receive(Dock& from, int n) {
    POINT p{ (LONG)held.dropAt.x, (LONG)held.dropAt.y }; visit(p, from.my().items[n].type == IT_SEPARATOR); int to = std::min(std::max(0, gapAt), (int)my().items.size()); visiting = false; gapAt = -1;
    landK = to < (int)gaps.size() ? gaps[to] : 1; if (to < (int)gaps.size()) { gaps[to] = 0; gaps.insert(gaps.begin() + to, 0.f); }
    held.fx = held.x; held.fy = held.y; held.fz = held.z; held.t0 = nowMs(); held.by = this; held.to = 0; rememberForUndo(); Item i = from.my().items[n]; from.my().items.erase(from.my().items.begin() + n);
    if (i.pic) { auto k = std::make_shared<IconPix>(); k->level = i.pic->level; i.pic = k; } i.checking = false; landing = i.id; my().items.insert(my().items.begin() + to, i); if (my().mode == MODE_AUTOHIDE) leaveIn(my().hideDelay + 1500);
    animate(); changed(); if (auto* k = itemBy(i.id)) loadOne(*k); onTop(ghost);
}
void dragEnd(bool cancel) {
    int from = dragging, g = gapAt; dragging = -1; gapAt = -1; press = -1; if (from < 0) return; animate();
    { layout(0, 0); float s0 = (len - restLength()) / 2; inside = held.d <= my().gap + barT + 2 && held.d >= 0 && held.a >= barA0 && held.a <= barA1; atA = held.a; atD = held.d; hot = -1; tracking = false; if (inside) hoverTo = hover = std::min(len - s0, std::max(s0, held.a)); if (my().mode == MODE_AUTOHIDE) leaveIn(my().hideDelay + 300); }      // where the pointer has ended up
    Dock* t = dockFind(held.to); if (t) t->visitEnd(); if (t && !cancel && held.stay) { cancel = true; trayNote(L"\u201C" + dockName(t->my()) + L"\u201D Is Locked", L"The icon stayed where it was. Click here, then turn off Lock The Dock for that dock to put icons on it.", 0); }
    if (t && !cancel) { t->receive(*this, from); return; }
    if (!cancel && g < 0) {
        if (my().puff) { puffStart(this); puffDraw(.01f); } ShowWindow(ghost, SW_HIDE); rememberForUndo(); Item i = my().items[from]; my().items.erase(my().items.begin() + from);
        trayNote(L"Removed From The Dock", (i.title.empty() ? Str(i.type == IT_BIN ? L"The Recycle Bin" : i.type == IT_SEPARATOR ? L"The separator" : L"The shortcut") : i.title) + L" was removed. Right-click the dock and choose Undo Last Change to put it back."); changed(); onTop(smoke); return;
    }
    int to = cancel ? from : std::min(g, (int)my().items.size() - 1); landK = to < (int)gaps.size() ? gaps[to] : 1; if (to < (int)gaps.size()) { gaps[to] = 0; gaps.insert(gaps.begin() + to, 0.f); }        // the opening becomes the icon's own place
    held.fx = held.x; held.fy = held.y; held.fz = held.z; held.t0 = nowMs(); landing = my().items[from].id; if (to == from) return; rememberForUndo(); Item i = my().items[from]; my().items.erase(my().items.begin() + from); my().items.insert(my().items.begin() + to, i); changed(); onTop(ghost);
}

// An icon was pulled off while the dock is locked: say why nothing moved, and offer to do it anyway.
void lockedDrag(int n) {
    Item i = my().items[n]; Str t = i.type == IT_SEPARATOR ? Str(L"this separator") : i.title.empty() ? i.type == IT_BIN ? Str(L"the Recycle Bin") : Str(L"this shortcut") : L"\u201C" + i.title + L"\u201D"; UINT was = i.id; int me = id; dockHoldOpen(true, me);
    int c = ask(0, L"The Dock Is Locked", L"Icons don't move while Lock The Dock is on. Remove " + t + L" anyway, or unlock the dock so you can drag icons again?", { L"Remove It", L"Unlock The Dock", L"Cancel" });
    if (auto* d = dockBy(me)) { if (c == 1) { rememberForUndo(); d->locked = false; changed(); } else if (c == 0) for (size_t k = 0; k < d->items.size(); k++) if (d->items[k].id == was) { rememberForUndo(); d->items.erase(d->items.begin() + k); dockClosing(me, (int)k, i.type == IT_SEPARATOR); changed(); break; } }
    dockHoldOpen(false, me);
}
LRESULT mouse(HWND h, UINT m, WPARAM w, LPARAM l) {
    POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; float a, d;
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_SETCURSOR: if (dragging < 0) SetCursor(LoadCursor(0, IDC_ARROW)); return TRUE;
    case WM_MOUSEMOVE: {
        toAD(p, a, d); if (dragging >= 0) { if (testMode) dragMove(p); return 0; }      // otherwise each frame reads the pointer itself
        if (press >= 0 && !my().locked && (abs(p.x - pressAt.x) > 6 || abs(p.y - pressAt.y) > 6)) { pickUp(press, pressAt); dragMove(p); return 0; }
        if (!tracking && !testMode) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); tracking = true; }
        if (my().mode == MODE_DESKTOP && !inside) stack(HWND_TOP);
        layout(hover, zoomK); bool in = d <= my().gap + barT + zoomK * std::max(0, Z - S) + 2 && a >= barA0 && a <= barA1; float s0 = (len - restLength()) / 2;
        lastMouse = GetTickCount64(); atA = a; atD = d; if (in) { hoverTo = std::min(len - s0, std::max(s0, a)); if (!inside) { raise(); if (zoomK < .03f) hover = hoverTo; } } if (d < 2) for (auto& k : docks) if (beside(*k) && k->my().mode == MODE_AUTOHIDE) k->edgeTouched(); int was = hot; hot = in ? hitItem(a, d) : -1; if (hot >= 0 && my().items[hot].type == IT_SEPARATOR) hot = -1; (void)was; inside = in; animate(); return 0; }
    case WM_MOUSELEAVE: tracking = false; inside = false; hot = -1; animate(); if (my().mode == MODE_AUTOHIDE) leaveIn(std::max(10, my().hideDelay)); if (my().mode == MODE_DESKTOP) stack(HWND_BOTTOM); return 0;
    case WM_LBUTTONDOWN: toAD(p, a, d); press = hitItem(a, d); pressAt = p; if (press >= 0) SetCapture(h); redraw(); return 0;
    case WM_LBUTTONUP: { int was = press; bool dr = dragging >= 0; if (dr) dragEnd(false); press = -1; if (GetCapture() == h) ReleaseCapture(); toAD(p, a, d); redraw(); if (!dr && was >= 0 && was < (int)my().items.size() && my().locked && offDock(d)) { lockedDrag(was); return 0; } if (!dr && was >= 0 && hitItem(a, d) == was) { if (my().bounce) { my().items[was].hopAt = nowMs(); animate(); } launch(my().items[was], (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)); } return 0; }
    case WM_CAPTURECHANGED: if (dragging >= 0) dragEnd(true); press = -1; return 0;
    case WM_RBUTTONUP: { toAD(p, a, d); int i = hitItem(a, d); ClientToScreen(h, &p); if (dragging >= 0) return 0; if (i >= 0) dockItemMenu(id, i, p); else dockMenu(p, id); return 0; }
    }
    return DefWindowProc(h, m, w, l);
}
LRESULT edgeMsg(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE; if (m == WM_MOUSEMOVE && !shown && !waiting) { waiting = true; TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); SetTimer(strip, T_SHOW, std::max(10, my().showDelay), 0); } if (m == WM_MOUSELEAVE && !covered) { waiting = false; KillTimer(strip, T_SHOW); } if (m == WM_RBUTTONUP) { POINT p; GetCursorPos(&p); dockMenu(p, id); return 0; }
    if (m == WM_APP_BAR) {
        if (w == ABN_POSCHANGED && my().mode != MODE_DESKTOP) dockDisplayChanged();
        if (w == ABN_FULLSCREENAPP) fullSoon();        // only a hint: it doesn't say which screen, and isn't always right
        return 0;
    }
    if (m == WM_TIMER) {
        if (w == T_SHOW) { KillTimer(strip, T_SHOW); waiting = false; POINT p; GetCursorPos(&p); RECT r; GetWindowRect(strip, &r); InflateRect(&r, 1, 1); if (PtInRect(&r, p) && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) revealAll(false); return 0; }
        if (w == T_LEAVE) {
            KillTimer(strip, T_LEAVE); leaving = false; if (my().mode != MODE_AUTOHIDE || held_() || dragging >= 0 || !shown || testMode) return 0; if (hopping()) { leaveIn(100); return 0; } if (visiting || dropOver) { leaveIn(300); return 0; }
            if (cursorIn()) { if (!tracking) leaveIn(300); return 0; } for (auto& k : docks) if (k.get() != this && beside(*k) && k->shown && (k->held_() || k->dragging >= 0 || (withMe(*k) ? k->cursorIn() : k->inside))) { leaveIn(300); return 0; } hideDock(false); return 0;        // it stays while any dock on its edge is in use: resting at the edge would bring it straight back
        }
        if (w == T_RETRY) { KillTimer(strip, T_RETRY); reload(); return 0; }
    }
    return DefWindowProc(h, m, w, l);
}

void makeWindows() {
    if (wnd) { SetWindowLongPtr(wnd, GWLP_USERDATA, 0); RevokeDragDrop(wnd); HWND o = wnd; wnd = 0; DestroyWindow(o); } if (view) DestroyWindow(view); view = 0; shapeNow = {}; tracking = false; DWORD x = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE; int l = area.left, t = area.top;
    if (W) { l = my().edge == ABE_RIGHT ? area.right - W : area.left; t = my().edge == ABE_BOTTOM ? area.bottom - H : area.top; }
    if (gpu) { view = CreateWindowEx(x | WS_EX_TRANSPARENT | WS_EX_NOREDIRECTIONBITMAP, L"StormDockGhost", L"StormDock View", WS_POPUP, l, t, std::max(10, W), std::max(10, H), 0, 0, hInst, 0); SetLayeredWindowAttributes(view, 0, 255, LWA_ALPHA); }
    wnd = CreateWindowEx(x, L"StormDockWindow", L"StormDock", WS_POPUP, l, t, std::max(10, W), std::max(10, H), 0, 0, hInst, 0); if (gpu) SetLayeredWindowAttributes(wnd, 0, 1, LWA_ALPHA);
    SetWindowLongPtr(wnd, GWLP_USERDATA, (LONG_PTR)this); ComPtr<IDropTarget> a; a.Attach(dropTarget(id, false)); RegisterDragDrop(wnd, a.Get()); stack(my().mode == MODE_DESKTOP ? HWND_BOTTOM : HWND_TOPMOST); if (shown) showWindows(true);
}

void open() {
    serial = ++serials; DWORD x = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE; strip = CreateWindowEx(x, L"StormDockEdge", L"", WS_POPUP, 0, 0, 1, 1, 0, 0, hInst, 0); SetWindowLongPtr(strip, GWLP_USERDATA, (LONG_PTR)this);
    SetLayeredWindowAttributes(strip, 0, 1, LWA_ALPHA); ComPtr<IDropTarget> b; b.Attach(dropTarget(id, true)); RegisterDragDrop(strip, b.Get()); makeWindows();
}
void letGo() { if (barReg && !testMode) { APPBARDATA a{}; appbar(ABM_REMOVE, a); } barReg = reserved = false; }        // gives Windows the room back
// Puts everything away. The dock itself is freed later by dockTidy, as one of its own functions may be what led here.
void close() {
    if (held.by == this) { ShowWindow(ghost, SW_HIDE); held = {}; } if (puff.by == this) { puff.on = false; puff.by = 0; ShowWindow(smoke, SW_HIDE); } dragging = press = -1; shown = moving = visiting = dropOver = inside = false; letGo(); freeSurface(); compPic.Reset(); compTo.Reset(); for (auto& i : my().items) { i.pic.reset(); i.checking = false; }
    if (wnd) { SetWindowLongPtr(wnd, GWLP_USERDATA, 0); RevokeDragDrop(wnd); } if (strip) { SetWindowLongPtr(strip, GWLP_USERDATA, 0); RevokeDragDrop(strip); } HWND v[] = { wnd, view, strip, back }; wnd = view = strip = back = 0; for (HWND h : v) if (h) DestroyWindow(h);
}
};

// ---- all of them ----
static Dock* dockFind(int id) { for (auto& k : docks) if (k->id == id) return k.get(); return 0; }
void dockTidy() { gone.clear(); }
struct DropIn : IDropTarget {           // knows its dock by number, as something can still be held over one that has been removed
    LONG refs = 1; int id; bool strip; DropIn(int i, bool s) : id(i), strip(s) {}
    STDMETHODIMP QueryInterface(REFIID r, void** p) { if (r == IID_IUnknown || r == IID_IDropTarget) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&refs); } STDMETHODIMP_(ULONG) Release() { LONG n = InterlockedDecrement(&refs); if (!n) delete this; return n; }
    STDMETHODIMP DragEnter(IDataObject*, DWORD, POINTL p, DWORD* e) { Dock* k = dockFind(id); *e = k ? k->dropOn(p, *e, strip) : 0; return S_OK; }
    STDMETHODIMP DragOver(DWORD, POINTL p, DWORD* e) { Dock* k = dockFind(id); *e = k ? k->dropOn(p, *e, strip) : 0; return S_OK; }
    STDMETHODIMP DragLeave() { Dock* k = dockFind(id); if (k && !strip) k->dropEnd(); return S_OK; }
    STDMETHODIMP Drop(IDataObject* o, DWORD, POINTL p, DWORD* e) { Dock* k = dockFind(id); *e = k ? k->dropDone(o, p, *e, strip) : 0; return S_OK; }
};
static IDropTarget* dropTarget(int id, bool strip) { return new DropIn(id, strip); }

// Full-screen programs are looked for when another window comes to the front and when Windows says one came or went: at once, and twice more as it may still be
// changing size. After that only while one keeps a dock away, once a second, so that the dock is always back when it has gone, however it went.
static int fullLooks = 0;
static void fullLook() {
    bool any = false; for (size_t i = 0; i < docks.size(); i++) { docks[i]->lookFull(); docks[i]->overAll(); any |= docks[i]->away(); } if (fullLooks > 0) fullLooks--; if (fullLooks) SetTimer(hMain, T_FULL, 300, 0); else if (any) SetTimer(hMain, T_FULL, 1000, 0); else KillTimer(hMain, T_FULL);
}
static void fullSoon() { fullLooks = 3; SetTimer(hMain, T_FULL, 10, 0); }
static HWINEVENTHOOK frontHook = 0;
static void CALLBACK frontChanged(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) { if (ready) fullSoon(); }

// The check for running programs goes on while any dock that shows them is out. now: one has just come out
static void runTimer(bool now) {
    static bool on = false; bool want = false; for (auto& k : docks) want |= k->shown && k->my().indicators; if (now) checkRunning(); if (want == on) return; on = want; if (on) SetTimer(hMain, T_RUN, 3000, 0); else KillTimer(hMain, T_RUN);
}

void dockLayout() {
    if (!ready) return;
    for (size_t i = 0; i < docks.size();) { auto* d = dockBy(docks[i]->id); if (d && !d->hidden && !inBack) { i++; continue; } docks[i]->close(); gone.push_back(std::move(docks[i])); docks.erase(docks.begin() + i); }
    if (docks.empty()) Dock::freeGpu(); if (cfg.gpu != gpuAsked) { Dock::freeGpu(); gpuAsked = gpu = cfg.gpu; for (auto& k : docks) { k->makeWindows(); if (k->shown) k->moving = true; } }
    for (auto& d : cfg.docks) if (!d.hidden && !inBack && !dockFind(d.id)) { auto k = std::make_unique<Dock>(); k->id = d.id; k->open(); docks.push_back(std::move(k)); }
    auto at = [](const std::unique_ptr<Dock>& k) { return dockBy(k->id) - cfg.docks.data(); }; std::stable_sort(docks.begin(), docks.end(), [&](const std::unique_ptr<Dock>& a, const std::unique_ptr<Dock>& b) { return at(a) < at(b); });
    std::vector<Dock*> rows; for (auto& k : docks) { k->measure(); rows.push_back(k.get()); } std::stable_sort(rows.begin(), rows.end(), [](Dock* a, Dock* b) { return a->rank() < b->rank(); });
    // Windows stacks bars on one edge by when they asked. With two or more they all ask again, in order, whenever one of them changes
    for (int n = 0; n < 3; n++) {        // more than once only when a dock at the side has to be another size after all
    static Str was; Str now; bool crowded = false; for (auto* k : rows) if (k->reserves()) { for (auto* o : rows) crowded |= o->reserves() && k->beside(*o); now += std::to_wstring(k->id) + L"," + k->scr.id + L"," + std::to_wstring(k->my().edge) + L"," + std::to_wstring(k->thick()) + L"|"; }
    bool again = !crowded || now != was || layoutAfresh; layoutAfresh = false; if (crowded && again) for (auto* k : rows) if (k->reserves()) k->letGo(); was = now;
    for (auto* k : rows) k->place(rows, again); bool other = false; for (auto* k : rows) other |= k->refit(); if (!other) break;
    }
    for (auto* k : rows) k->settle(); runTimer(false);
}
// What decides where docks go, other than the docks themselves: the screens and Windows' taskbars. Room asked for by our own docks changes the
// work area too, and asking all over again because of that would never end.
static Str surroundings() {
    Str s; auto r = [&](const RECT& q) { for (LONG v : { q.left, q.top, q.right, q.bottom }) s += std::to_wstring(v) + L","; s += L"|"; }; for (auto& k : screens()) { MONITORINFO m{ sizeof m }; GetMonitorInfo(k.h, &m); s += k.id; r(m.rcMonitor); int own = 0; s += std::to_wstring(skinBarTop(k.h, own)); }
    APPBARDATA a{ sizeof a }; if (SHAppBarMessage(ABM_GETSTATE, &a) & ABS_AUTOHIDE) return s + L"hides"; RECT q; for (auto c : { L"Shell_TrayWnd", L"Shell_SecondaryTrayWnd" }) for (HWND h = 0; (h = FindWindowEx(0, h, c, 0)) != 0; ) if (GetWindowRect(h, &q)) r(q); return s;
}
void dockWallpaper() { if (brightAsked) SetTimer(hMain, T_LIGHT, 1500, 0); }        // Explorer fades the new one in
void dockDisplayChanged() { bool ch = false; for (auto& k : docks) ch |= k->displayMoved(); if (!ch) return; static Str was; for (int n = 0; n < 4; n++) { Str now = surroundings(); if (now != was) { was = now; layoutAfresh = true; } else if (n) break; dockLayout(); for (auto& k : docks) k->displayMoved(); } }        // once more if the skinned taskbar came or went during the layout: its message then finds nothing new
void dockRedraw() { for (auto& k : docks) k->redraw(); }
void dockReloadIcons() { for (auto& k : docks) k->reload(); }
bool dockFrame() { bool any = false; for (size_t i = 0; i < docks.size(); i++) any |= docks[i]->frame(); return any; }
void dockReveal(bool stay, int id) { if (Dock* k = dockFind(id)) k->revealAll(stay); else if (!id) for (auto& d : docks) d->reveal(stay); }
void dockHoldOpen(bool on, int id) {
    if (!id) holdAll += on ? 1 : -1; else if (on) holds[id]++; else if (!--holds[id]) holds.erase(id);
    for (auto& k : docks) if (!id || k->id == id) { if (on) k->showDock(false); else if (!k->held_() && k->my().mode == MODE_AUTOHIDE) k->leaveIn(k->my().hideDelay + 300); }
}
void dockClosing(int id, int at, bool separator) { if (Dock* k = dockFind(id)) k->closing(at, separator); }
int dockZoom(const DockCfg& d) { if (d.zoom) return d.zoom; if (Dock* k = dockFind(d.id)) return k->pct; return std::min<int>(ZOOM_MOST, (std::max(d.zoomPx, d.size) * 100 + d.size / 2) / d.size); }
// Older versions read the zoom in pixels, so those are kept in step with the percentage.
static void zoomPixels() { for (auto& d : cfg.docks) if (d.zoom) { Dock* k = dockFind(d.id); d.zoomPx = Dock::grown(k && k->len ? k->fitZoomed(d.zoom) : d.size, d.zoom); } }
static void zoomNote() {         // pixels from an older version become the percentage they came to, once things have settled. A dock whose own screen isn't there waits for it
    KillTimer(hMain, T_ZOOM); if (GetKeyState(VK_LBUTTON) < 0) { SetTimer(hMain, T_ZOOM, 1000, 0); return; } bool any = false; for (auto& k : docks) { auto* d = dockBy(k->id); if (d && !d->zoom && k->roomy && (d->primary || d->monitor == k->scr.id)) { d->zoom = k->pct; any = true; } }
    if (any) { zoomPixels(); Str e; saveConfig(e); uiRefresh(); }
}
void changed() { looksMatch(); iconsFollow(cfg); zoomPixels(); Str e; static bool told = false; if (!saveConfig(e)) { if (!told) trayNote(L"StormDock Couldn't Save Everything", e); told = true; } else told = false; dockLayout(); fencesApply(); skinsApply(); startApply(); uiRefresh(); }

// Messages the main window passes on. True when it was for the docks.
bool dockMessage(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_APP_SHOW: dockTrace(); return true;
    case WM_APP_ICON: { std::unique_ptr<Dock::IconDone> r((Dock::IconDone*)l); auto* d = dockOf(r->id); if (Dock* k = d ? dockFind(d->id) : 0) k->iconDone(r.get()); return true; }
    case WM_APP_BINSTATE: { bool f = l > 0, ch = f != binFull; binCount = l; binFull = f; for (auto& k : docks) { if (ch) for (auto& i : k->my().items) if (i.type == IT_BIN) k->loadOne(i); k->redraw(); } return true; }
    case WM_APP_RUNNING: { std::unique_ptr<std::set<Str>> s((std::set<Str>*)l); for (auto& k : docks) if (k->my().indicators) { bool ch = false; for (auto& i : k->my().items) { Str t = expand(i.target); CharLowerBuff(&t[0], (DWORD)t.size()); bool r = s->count(t) > 0; if (r != i.running) { i.running = r; ch = true; } } if (ch) k->redraw(); } return true; }
    case WM_APP_LIGHT: { std::unique_ptr<Bright> b((Bright*)l); if (b->p.w) { bright = std::move(*b); for (auto& k : docks) k->face.Reset(); dockRedraw(); } return true; }
    case WM_TIMER: if (w == T_LIGHT) { KillTimer(hMain, T_LIGHT); brightAsk(); return true; } if (w == T_BIN) { KillTimer(hMain, T_BIN); checkBin(); return true; } if (w == T_RUN) { checkRunning(); return true; } if (w == T_ZOOM) { zoomNote(); return true; } if (w == T_FULL) { fullLook(); return true; } if (w == T_SCALE) { KillTimer(hMain, T_SCALE); dockDisplayChanged(); return true; }
    }
    return false;
}

void dockTaskbarBack() { for (auto& k : docks) k->barReg = k->reserved = false; layoutAfresh = true; dockLayout(); fencesDisplay(); }     // Explorer restarted

static LRESULT CALLBACK dockProc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_DPICHANGED) { SetTimer(hMain, T_SCALE, 50, 0); return 0; } Dock* k = (Dock*)GetWindowLongPtr(h, GWLP_USERDATA); return k ? k->mouse(h, m, w, l) : DefWindowProc(h, m, w, l); }
static LRESULT CALLBACK stripProc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_DPICHANGED) { SetTimer(hMain, T_SCALE, 50, 0); return 0; } Dock* k = (Dock*)GetWindowLongPtr(h, GWLP_USERDATA); return k ? k->edgeMsg(h, m, w, l) : DefWindowProc(h, m, w, l); }
static LRESULT CALLBACK backProc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_PAINT) { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); FillRect(d, &p.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH)); EndPaint(h, &p); return 0; } if (m == WM_ERASEBKGND) return 1; return DefWindowProc(h, m, w, l); }

void dockCreate() {
    WNDCLASSEX c{ sizeof c }; c.hInstance = hInst; c.hCursor = LoadCursor(0, IDC_ARROW); c.lpfnWndProc = dockProc; c.lpszClassName = L"StormDockWindow"; RegisterClassEx(&c); c.lpfnWndProc = stripProc; c.lpszClassName = L"StormDockEdge"; RegisterClassEx(&c); c.lpfnWndProc = DefWindowProc; c.lpszClassName = L"StormDockGhost"; RegisterClassEx(&c); c.lpfnWndProc = backProc; c.lpszClassName = L"StormDockBack"; RegisterClassEx(&c);
    DWORD x = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE; smoke = CreateWindowEx(x | WS_EX_TRANSPARENT, L"StormDockGhost", L"", WS_POPUP, 0, 0, 1, 1, 0, 0, hInst, 0); ghost = CreateWindowEx(x | WS_EX_TRANSPARENT, L"StormDockGhost", L"", WS_POPUP, 0, 0, 1, 1, 0, 0, hInst, 0);
    gpuAsked = gpu = cfg.gpu; ready = true; dockLayout(); checkBin();
    frontHook = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, 0, frontChanged, 0, 0, WINEVENT_OUTOFCONTEXT);
}
void dockDestroy() { ready = false; if (frontHook) UnhookWinEvent(frontHook); frontHook = 0; for (auto& k : docks) k->close(); Dock::freeGpu(); docks.clear(); gone.clear(); for (HWND h : { ghost, smoke }) if (h) DestroyWindow(h); ghost = smoke = 0; }
