// The top rows of a program that draws its own title bar (tabs, toolbar, menu) in the skin's colour, and File Explorer's Back and Forward as the skin's own round ones. Nothing is loaded into the program: this is a see-through
// window over those rows which the mouse goes straight through, so every click, hint and right-click there is still the program's own. Part of wrap.h.
#pragma once
#include <uiautomation.h>
#include <wrl/client.h>
#include <mutex>
#include <thread>
#pragma comment(lib, "oleaut32.lib")

struct RowInfo { RECT nav[2]{}, box[2]{}; bool on[2]{}; int wide = 0; bool operator==(const RowInfo& o) const { return !memcmp(nav, o.nav, sizeof nav) && !memcmp(box, o.box, sizeof box) && on[0] == o.on[0] && on[1] == o.on[1] && wide == o.wide; } };       // Back and Forward, the address and search boxes, from the window's top left corner; whether each arrow can be used
namespace rows {
static const UINT WM_ROWS = WM_APP + 6; static std::mutex lock; static std::map<HWND, HWND> asked; static std::map<HWND, RowInfo> told; static HANDLE go;       // asked: the program's window and its frame. told: by frame

// Where Explorer keeps them is asked through Windows' accessibility service, on a thread of its own: a busy Explorer can take its time
static bool find(IUIAutomation* u, IUIAutomationCondition* what, IUIAutomationCacheRequest* keep, HWND h, RowInfo& o) {
    using Microsoft::WRL::ComPtr; RECT e; if (FAILED(DwmGetWindowAttribute(h, DWMWA_EXTENDED_FRAME_BOUNDS, &e, sizeof e))) return false; bool any = false; for (HWND c = 0; (c = FindWindowEx(h, c, L"Microsoft.UI.Content.DesktopChildSiteBridge", 0)) != 0;) {
        if (!IsWindowVisible(c)) continue; ComPtr<IUIAutomationElement> r; ComPtr<IUIAutomationElementArray> v; int n = 0; if (FAILED(u->ElementFromHandle(c, &r)) || !r || FAILED(r->FindAllBuildCache(TreeScope_Descendants, what, keep, &v)) || !v || FAILED(v->get_Length(&n))) continue;
        for (int i = 0; i < n && i < 16; i++) { ComPtr<IUIAutomationElement> k; BSTR id = 0; RECT q{}; BOOL on = FALSE; if (FAILED(v->GetElement(i, &k)) || FAILED(k->get_CachedAutomationId(&id)) || !id) continue; k->get_CachedBoundingRectangle(&q); k->get_CachedIsEnabled(&on); int at = !wcscmp(id, L"backButton") ? 0 : !wcscmp(id, L"forwardButton") ? 1 : !wcscmp(id, L"PART_AutoSuggestBox") ? 2 : 3; SysFreeString(id); if (q.right <= q.left || q.bottom <= q.top) continue; OffsetRect(&q, -e.left, -e.top); if (at < 2) o.nav[at] = q, o.on[at] = on != 0; else o.box[at - 2] = q; any = true; }
    } o.wide = e.right - e.left; return any;
}
static void worker() {
    using Microsoft::WRL::ComPtr; if (FAILED(CoInitializeEx(0, COINIT_MULTITHREADED))) return; ComPtr<IUIAutomation> u; if (FAILED(CoCreateInstance(__uuidof(CUIAutomation8), 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&u)))) return; ComPtr<IUIAutomation2> u2; if (SUCCEEDED(u.As(&u2))) { u2->put_ConnectionTimeout(1500); u2->put_TransactionTimeout(1500); }
    ComPtr<IUIAutomationCondition> what; for (auto* id : { L"backButton", L"forwardButton", L"PART_AutoSuggestBox", L"FileExplorerSearchBox" }) { VARIANT v; v.vt = VT_BSTR; v.bstrVal = SysAllocString(id); ComPtr<IUIAutomationCondition> c, b; u->CreatePropertyCondition(UIA_AutomationIdPropertyId, v, &c); SysFreeString(v.bstrVal); if (!c) return; if (!what) what = c; else { u->CreateOrCondition(what.Get(), c.Get(), &b); if (!b) return; what = b; } }
    ComPtr<IUIAutomationCacheRequest> keep; u->CreateCacheRequest(&keep); if (!keep) return; for (PROPERTYID p : { UIA_AutomationIdPropertyId, UIA_BoundingRectanglePropertyId, UIA_IsEnabledPropertyId }) keep->AddProperty(p);
    for (;;) { WaitForSingleObject(go, INFINITE); std::map<HWND, HWND> v; { std::lock_guard<std::mutex> g(lock); v.swap(asked); } for (auto& k : v) { RowInfo o; if (!find(u.Get(), what.Get(), keep.Get(), k.first, o)) continue; { std::lock_guard<std::mutex> g(lock); told[k.second] = o; } PostMessage(k.second, WM_ROWS, 0, 0); } }
}
static void ask(HWND h, HWND f) { { std::lock_guard<std::mutex> g(lock); asked[h] = f; } if (!go) { go = CreateEvent(0, FALSE, FALSE, 0); std::thread(worker).detach(); } SetEvent(go); }
static bool take(HWND f, RowInfo& o) { std::lock_guard<std::mutex> g(lock); auto k = told.find(f); if (k == told.end()) return false; o = k->second; told.erase(k); return true; }
static void forget(HWND h, HWND f) { std::lock_guard<std::mutex> g(lock); asked.erase(h); told.erase(f); }

static bool explorer(HWND h) { WCHAR c[32] = L""; GetClassName(h, c, 32); return !wcscmp(c, L"CabinetWClass"); }
static int height(HWND h, const RECT& e, int tabs, int dpi) {       // how far down the rows go: where Explorer's folder or Notepad's text begins, and in other programs only the row with the buttons
    for (auto* n : { L"ShellTabWindowClass", L"NotepadTextBox" }) for (HWND c = 0; (c = FindWindowEx(h, c, n, 0)) != 0;) { RECT r; if (IsWindowVisible(c) && GetWindowRect(c, &r) && r.top - e.top >= tabs && r.top - e.top < 260 * dpi / 96) return r.top - e.top; } return tabs;
}
// A colour that turns the program's near white into t and leaves its black text black
static UINT32 stain(int r, int g, int b) { int m = r < g ? r : g; if (b < m) m = b; if (m > 245) m = 245; int a = 255 - m * 255 / 245; auto k = [&](int v) { v -= m; return (UINT32)(v > a ? a : v); }; return (UINT32)a << 24 | k(r) << 16 | k(g) << 8 | k(b); }
// In a dark mode the program is dark with white text: only a little is laid over it, so its words stay as they are
static UINT32 flatStain(int r, int g, int b) { int m = r < g ? r : g; if (b < m) m = b; return (UINT32)(255 - m) << 24 | (r - m) << 16 | (g - m) << 8 | (b - m); }       // for the flat looks: white comes out as exactly the colour asked for, to match the title bar beside it
static UINT32 shade(int r, int g, int b) { const int a = 60; auto k = [&](int v) { v -= 24; return (UINT32)(v < 0 ? 0 : v > a ? a : v); }; return (UINT32)a << 24 | k(r) << 16 | k(g) << 8 | k(b); }
// The same turned round, for a program that is dark itself: turns its near black into this colour and leaves its white text white
static UINT32 lift(int r, int g, int b) { int m = r > g ? r : g; if (b > m) m = b; int a = m > 32 ? (m - 32) * 255 / 223 : 0, u = 32 * (255 - a) / 255; auto k = [&](int v) { v -= u; return (UINT32)(v < 0 ? 0 : v > a ? a : v); }; return (UINT32)a << 24 | k(r) << 16 | k(g) << 8 | k(b); }
static int mix(int a, int b, int f) { return a + (b - a) * f / 256; }

// One picture of the rows. bit: the frame's own colours in the corner beside its buttons. W, H: its size. tabs: the first row's height. notch: where the skin's own buttons are. at: where it is on the screen. glass: for a dark program in a glass skin, how many
// lines at the top already hold the frame's own title bar, which then runs on through the program's, with no edge at the buttons. 0: not one of those
static void draw(UINT32* px, HDC dc, int W, int H, int tabs, RECT notch, int round, const UINT32* bit, const SkinData* d, const SkinBar& b, POINT at, const RowInfo& n, bool active, int glass) {
    SkinStrip c{ px, { 0, 0, W, H }, dc }; auto part = [](UINT32 v, int s) { return (int)(v >> s & 255); }; if (d->wallAt && glass < H) skinWall({ px + (SIZE_T)glass * W, { 0, glass, W, H }, dc }, d, at, active); if (tabs < 1) tabs = 1;
    if (glass) for (int y = 0; y < H; y++) { UINT32* o = px + (SIZE_T)y * W; for (int x = 0; x < W; x++) {
        int k[3], m = 0; for (int i = 0; i < 3; i++) { k[i] = part(o[x], 16 - 8 * i); if (y >= glass) k[i] = mix(k[i], 32, 150); if (k[i] > m) m = k[i]; }
        if (m > 150) { int near_ = y < notch.bottom ? notch.left - x : 256, f = near_ < 1 ? 256 : near_ < 64 ? 256 - near_ * 4 : 0, to = mix(150, m, f); for (int& v : k) v = v * to / m; } o[x] = lift(k[0], k[1], k[2]); } }        // white words need it no lighter than this, except close to the buttons, where it meets the frame
    else
    for (int y = 0; y < H; y++) { UINT32* o = px + (SIZE_T)y * W; int f = y < tabs ? y * 256 / tabs : 256; if (!d->wallAt) { UINT32 v = (d->night ? shade : d->oneRow ? flatStain : stain)(mix(part(d->faceTop, 16), part(d->face, 16), f), mix(part(d->faceTop, 8), part(d->face, 8), f), mix(part(d->faceTop, 0), part(d->face, 0), f)); for (int x = 0; x < W; x++) o[x] = v; continue; }
        int w = 105 + f * 45 / 256; for (int x = 0; x < W; x++) { UINT32 v = o[x]; o[x] = d->night ? shade(mix(part(v, 16), 32, 190), mix(part(v, 8), 32, 190), mix(part(v, 0), 32, 190)) : stain(mix(mix(part(v, 16), part(d->face, 16), 40), 255, w), mix(mix(part(v, 8), part(d->face, 8), 40), 255, w), mix(mix(part(v, 0), part(d->face, 0), 40), 255, w)); } }
    for (auto& q : n.box) if (q.right > q.left) for (int y = q.top < 0 ? 0 : q.top; y < q.bottom && y < H; y++) for (int x = q.left < 0 ? 0 : q.left; x < q.right && x < W; x++) px[(SIZE_T)y * W + x] = y == q.top || y == q.bottom - 1 || x == q.left || x == q.right - 1 ? 0xFF000000 | d->faceLine : 0;
    for (int i = 0; i < 2; i++) { RECT q = n.nav[i]; if (q.right <= q.left) continue; const SkinPart& p = b.nav[i][n.on[i] ? 0 : 1]; int x = (q.left + q.right - p.w) / 2, y = (q.top + q.bottom - p.h) / 2; skinBlit(c, d, p, { x, y, x + p.w, y + p.h }); }
    if (glass) { for (int y = 0; y < H && y < notch.bottom; y++) for (int x = notch.left < 0 ? 0 : notch.left; x < W; x++) px[(SIZE_T)y * W + x] = 0; return; }
    auto out = [&](int x, int y) { return y < 0 || x >= notch.left && y < notch.bottom || y < round && x >= notch.left - skinInset(round, y); }; UINT32 l = d->faceEdge; int a = active ? 150 : 90; l = (UINT32)a << 24 | (l >> 16 & 255) * a / 255 << 16 | (l >> 8 & 255) * a / 255 << 8 | (l & 255) * a / 255;
    for (int y = 0; y < H && y < notch.bottom; y++) for (int x = y < round || y == 0 ? 0 : notch.left - 1 < 0 ? 0 : notch.left - 1; x < W; x++) { UINT32& v = px[(SIZE_T)y * W + x]; if (out(x, y)) v = y < round && x < notch.left && x >= notch.left - round ? bit[y * round + x - notch.left + round] : 0; else if (!d->oneRow && (out(x, y - 1) || out(x + 1, y))) v = skinOver(v, l); }        // the program's corner is rounded into the frame, with a fine line along it. The flat looks have no such line
}
}
