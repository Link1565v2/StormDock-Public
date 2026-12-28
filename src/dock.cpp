// The dock window: layout, zoom, sliding in and out, mouse, drag and drop.
#include "common.h"
#include "iconsets.h"
#include <set>
#include <atomic>
#include <d3d11.h>
#include <d2d1_1.h>
#include <dxgi1_3.h>
#include <dcomp.h>

static HWND wnd, view, strip, ghost, smoke, back;              // takes the mouse, shows the picture, wakes the dock, a dragged icon, live blur
// On the graphics card the picture is its own click-through window (view) and wnd is an all but invisible one the shape of the
// dock. Without it there is no view: wnd shows the picture itself.
static bool gpu; static ComPtr<ID3D11Device> d3; static ComPtr<ID2D1Device> dev2; static ComPtr<ID2D1DeviceContext> ctx; static ComPtr<IDXGISwapChain2> chain;
static ComPtr<IDCompositionDevice> comp; static ComPtr<IDCompositionTarget> compTo; static ComPtr<IDCompositionVisual> compPic;
static HDC dc; static HBITMAP bmp; static void* bits; static int W, H;
static ComPtr<ID2D1RenderTarget> rt;
static Screen scr; static RECT area; static float dpi = 1;
static int S = 48, Z = 80, barT = 56, len, depth; static const int NEAR_PAD = 4, FAR_PAD = 4;
static bool waiting = false;        // counting from when the pointer reached the edge, however much it moves along it
static float hoverTo = -1, hover = -1, zoomK = 0, slideK = 1, slideTo = 0; static bool inside = false, tracking = false, shown = false, full = false, moving = false;
static int hot = -1, press = -1, dragging = -1, gapAt = -1, hold = 0; static POINT pressAt; static bool dropOver = false;
static Pix snap; static ComPtr<ID2D1Bitmap> snapBmp, face; static COLORREF faceTint; static int snapT = 0;
static bool binFull = false; static long long binCount = 0; static bool barReg = false; static UINT iconGen = 0; static bool liveBlur = false;
static LARGE_INTEGER last; static ULONGLONG lastMouse; static float atA = 0, atD = 0;        // the pointer, along and out from the edge
enum { T_SHOW = 1, T_LEAVE, T_BIN, T_RUN, T_RETRY };

static bool leaving = false; static void leaveIn(int ms) { leaving = true; SetTimer(hMain, T_LEAVE, ms, 0); }        // look in a moment whether an auto-hiding dock can go away again

static bool vert() { return cfg.edge == ABE_LEFT || cfg.edge == ABE_RIGHT; }
static D2D1_RECT_F box(float a0, float d0, float a1, float d1) {        // along, and distance from the edge
    switch (cfg.edge) { case ABE_TOP: return { a0, d0, a1, d1 }; case ABE_BOTTOM: return { a0, H - d1, a1, H - d0 }; case ABE_LEFT: return { d0, a0, d1, a1 }; default: return { W - d1, a0, W - d0, a1 }; }
}
static void toAD(POINT p, float& a, float& d) {                          // window point
    a = (float)(vert() ? p.y : p.x); d = (float)(cfg.edge == ABE_TOP ? p.y : cfg.edge == ABE_BOTTOM ? H - 1 - p.y : cfg.edge == ABE_LEFT ? p.x : W - 1 - p.x);
}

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

static Screen pickScreen() {
    auto v = screens(); if (v.empty()) return {}; if (!cfg.primary) for (auto& s : v) if (s.id == cfg.monitor) return s;
    for (auto& s : v) if (s.primary) return s; return v[0];              // the chosen screen is unplugged: use the primary until it's back
}

static bool gpuAsked;
// ---- layout ----
struct Slot { int item; float base, at, size, open; };                        // item -1 = the opening for a dragged icon
static std::vector<Slot> slots; static float barA0, barA1;
static float endPad() { return std::max(8.f, S * .28f); }
static float sepBase() { return std::max(5.f, S * cfg.sepWidth / 100.f); }

// Openings between icons, each from 0 (shut) to 1, so icons slide aside and back instead of jumping. While an icon is held it isn't counted.
static std::vector<float> gaps; static float gapW = 0; static UINT landing = 0; static float landK = 1;       // landing: the icon gliding into its place
static float gapSize() { return gapW > 0 ? gapW : (float)S + cfg.spacing; }
static float restLength() { float n = 0; for (auto& s : slots) n += s.base; return n; }
static void layout(float m, float k, bool settled = false) {      // settled: as it will be once everything has stopped sliding
    slots.clear(); int shownN = 0; bool sliding = false; auto open = [&](int n) { return settled ? gapAt == n && (dragging >= 0 || dropOver) ? 1.f : 0.f : n < (int)gaps.size() ? gaps[n] : 0.f; };
    for (int i = 0; i <= (int)cfg.items.size(); i++) {
        float o = open(shownN); if (o > 0) { slots.push_back({ -1, gapSize() * o, 0, 0, o }); sliding = true; }
        if (i == (int)cfg.items.size()) break; if (i == dragging) continue;
        o = landing && !settled && cfg.items[i].id == landing ? landK : 1; if (o < 1) sliding = true; slots.push_back({ i, (cfg.items[i].type == IT_SEPARATOR ? sepBase() : (float)S + cfg.spacing) * o, 0, 0, o }); shownN++;
    }
    float T = restLength(), s0 = (len - T) / 2, p = s0, N = 0, z = (float)std::max(S, Z), R = (S + cfg.spacing) * cfg.spread / 10.f;
    for (auto& s : slots) {
        float c = p + s.base / 2; p += s.base; s.size = s.base; bool sep = s.item >= 0 && cfg.items[s.item].type == IT_SEPARATOR;
        if (cfg.zoomOn && k > 0 && !sep) { float q = fabsf(m - c) / R; if (q < 1) s.size += (z - S) * k * s.open * (1 + cosf(3.14159265f * q)) / 2; } N += s.size;
    }
    float x = k > 0 && T > 0 ? m - (m - s0) / T * N : s0; if (k == 0 && !sliding) x = floorf(x);
    barA0 = x - endPad(); for (auto& s : slots) { s.at = x; x += s.size; } barA1 = x + endPad();
}

static int hitSlot(float a, float d) {
    for (int i = 0; i < (int)slots.size(); i++) { auto& s = slots[i]; if (a >= s.at && a < s.at + s.size) return d < cfg.gap + NEAR_PAD + s.size + 2 ? i : -1; } return -1;
}
static int hitItem(float a, float d) { int i = hitSlot(a, d); return i < 0 ? -1 : slots[i].item; }
static int gapFor(float a) { int n = 0; layout(0, 0, true); float p = 0; int g = gapAt; for (auto& s : slots) { if (s.item < 0) continue; p = s.at + s.size / 2; if (a > p) n++; } (void)g; return n; }

// ---- drawing ----
static void freeSurface() {
    snapBmp.Reset(); face.Reset(); for (auto& i : cfg.items) if (i.pic) i.pic->bmp.clear();
    if (ctx) ctx->SetTarget(0); rt.Reset(); ctx.Reset(); if (compPic) { compPic->SetContent(0); comp->Commit(); } chain.Reset();
    if (d3) { ComPtr<ID3D11DeviceContext> c; d3->GetImmediateContext(&c); c->ClearState(); c->Flush(); ComPtr<IDXGIDevice3> x; if (dev2) dev2->ClearResources(); if (SUCCEEDED(d3.As(&x))) x->Trim(); }
    if (dc) DeleteDC(dc); if (bmp) DeleteObject(bmp); dc = 0; bmp = 0;
}
static void freeGpu() { freeSurface(); compPic.Reset(); compTo.Reset(); comp.Reset(); dev2.Reset(); d3.Reset(); }

static bool gpuStart() {
    if (dev2 && comp) return true; freeGpu(); D3D_FEATURE_LEVEL fl[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0 }; ComPtr<IDXGIDevice> x; ComPtr<ID2D1Factory1> f;
    return SUCCEEDED(D3D11CreateDevice(0, D3D_DRIVER_TYPE_HARDWARE, 0, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_SINGLETHREADED | D3D11_CREATE_DEVICE_PREVENT_INTERNAL_THREADING_OPTIMIZATIONS, fl, 3, D3D11_SDK_VERSION, &d3, 0, 0)) && SUCCEEDED(d3.As(&x)) && SUCCEEDED(d2d.As(&f)) && SUCCEEDED(f->CreateDevice(x.Get(), &dev2))
        && SUCCEEDED(DCompositionCreateDevice(x.Get(), IID_PPV_ARGS(&comp))) && SUCCEEDED(comp->CreateTargetForHwnd(view, TRUE, &compTo)) && SUCCEEDED(comp->CreateVisual(&compPic)) && SUCCEEDED(compTo->SetRoot(compPic.Get()));
}

static bool gpuSurface() {
    if (!gpuStart()) return false; ComPtr<IDXGIDevice> x; ComPtr<IDXGIAdapter> a; ComPtr<IDXGIFactory2> f; ComPtr<IDXGISwapChain1> c; ComPtr<IDXGISurface> b; ComPtr<ID2D1Bitmap1> t; d3.As(&x); x->GetAdapter(&a); a->GetParent(IID_PPV_ARGS(&f));
    DXGI_SWAP_CHAIN_DESC1 d{}; d.Width = W; d.Height = H; d.Format = DXGI_FORMAT_B8G8R8A8_UNORM; d.SampleDesc.Count = 1; d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT; d.BufferCount = 2; d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL; d.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    if (!f || FAILED(f->CreateSwapChainForComposition(d3.Get(), &d, 0, &c)) || FAILED(c.As(&chain))) return false;
    if (FAILED(dev2->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &ctx)) || FAILED(chain->GetBuffer(0, IID_PPV_ARGS(&b)))) return false;
    if (FAILED(ctx->CreateBitmapFromDxgiSurface(b.Get(), D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96), &t))) return false;
    ctx->SetTarget(t.Get()); rt = ctx; rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); compPic->SetContent(chain.Get()); comp->Commit(); return true;
}

static void makeWindows();
static bool surface() {
    if (rt) return true; if (gpu) { if (gpuSurface()) return true; freeGpu(); gpu = false; makeWindows(); }          // no usable graphics card: carry on without it
    HDC s = GetDC(0); dc = CreateCompatibleDC(s); ReleaseDC(0, s); BITMAPINFO b{}; b.bmiHeader = { sizeof b.bmiHeader, W, -H, 1, 32 };
    bmp = CreateDIBSection(dc, &b, 0, &bits, 0, 0); if (!bmp) return false; SelectObject(dc, bmp); ComPtr<ID2D1DCRenderTarget> t;
    auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
    if (FAILED(d2d->CreateDCRenderTarget(&p, &t))) return false; RECT r{ 0, 0, W, H }; t->BindDC(dc, &r); rt = t; rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); return true;
}

// The windows move, show and stack together.
static void showWindows(bool on) { if (view) ShowWindow(view, on ? SW_SHOWNOACTIVATE : SW_HIDE); ShowWindow(wnd, on ? SW_SHOWNOACTIVATE : SW_HIDE); if (!on && back) ShowWindow(back, SW_HIDE); }
static void stack(HWND at) { SetWindowPos(wnd, at, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); if (view) SetWindowPos(view, wnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }

static ID2D1Bitmap* level(IconPix& p, float size) {
    if (p.bmp.size() != p.level.size()) { p.bmp.clear(); p.bmp.resize(p.level.size()); }
    int n = (int)p.level.size() - 1; while (n > 0 && p.level[n].w + .5f < size) n--;
    if (!p.bmp[n]) rt->CreateBitmap(D2D1::SizeU(p.level[n].w, p.level[n].h), p.level[n].px.data(), p.level[n].w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &p.bmp[n]);
    return p.bmp[n].Get();
}

// A small, already shrunken picture of what is under the dock; taken just before it slides in, while it isn't there yet.
static void takeSnap() {
    int t = cfg.gap + barT, w = std::max(1, len / 4), h = std::max(1, t / 4); if (vert()) std::swap(w, h); RECT r; GetWindowRect(wnd, &r);
    int x = cfg.edge == ABE_RIGHT ? r.right - t : r.left, y = cfg.edge == ABE_BOTTOM ? r.bottom - t : r.top;
    HDC s = GetDC(0), m = CreateCompatibleDC(s); BITMAPINFO b{}; b.bmiHeader = { sizeof b.bmiHeader, w, -h, 1, 32 }; UINT32* q; HBITMAP k = CreateDIBSection(m, &b, 0, (void**)&q, 0, 0); HGDIOBJ o = SelectObject(m, k);
    SetStretchBltMode(m, HALFTONE); SetBrushOrgEx(m, 0, 0, 0); BOOL ok = StretchBlt(m, 0, 0, w, h, s, x, y, vert() ? t : len, vert() ? len : t, SRCCOPY); GdiFlush();
    snap = {}; if (ok) { snap.w = w; snap.h = h; snap.px.assign(q, q + (size_t)w * h); for (auto& c : snap.px) c |= 0xFF000000; }
    SelectObject(m, o); DeleteObject(k); DeleteDC(m); ReleaseDC(0, s); snapT = t; snapBmp.Reset(); face.Reset();
}

static void blurLine(UINT32* p, int n, int step, int r, std::vector<UINT32>& tmp) {
    int a[3] = { 0,0,0 }; auto at = [&](int i) { return p[(size_t)std::min(n - 1, std::max(0, i)) * step]; };
    for (int i = -r; i <= r; i++) for (int c = 0; c < 3; c++) a[c] += at(i) >> c * 8 & 255; int k = 2 * r + 1;
    for (int i = 0; i < n; i++) { tmp[i] = 0xFF000000 | a[2] / k << 16 | a[1] / k << 8 | a[0] / k; UINT32 u = at(i + r + 1), v = at(i - r); for (int c = 0; c < 3; c++) a[c] += (int)(u >> c * 8 & 255) - (int)(v >> c * 8 & 255); }
    for (int i = 0; i < n; i++) p[(size_t)i * step] = tmp[i];
}
void blurPix(Pix& p, int r) { std::vector<UINT32> t(std::max(p.w, p.h)); for (int n = 0; n < 3; n++) { for (int y = 0; y < p.h; y++) blurLine(&p.px[(size_t)y * p.w], p.w, 1, r, t); for (int x = 0; x < p.w; x++) blurLine(&p.px[x], p.h, p.w, r, t); } }
static bool afloat() { return cfg.gap > 0 || cfg.glass.tray; }      // a tray shows its front edge even against the side of the screen
static ID2D1Bitmap* behind() {
    if (cfg.glass.blur == 0 || !snap.w || cfg.mode != MODE_AUTOHIDE || liveBlur) return 0;
    if (!snapBmp) {
        Pix p = snap; int r = std::max(1, (int)(.254f * barT * cfg.glass.blur / 100 / 4 + .5f)); blurPix(p, r);
        rt->CreateBitmap(D2D1::SizeU(p.w, p.h), p.px.data(), p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &snapBmp);
    }
    return snapBmp.Get();
}

// A clicked icon hops twice, away from the screen edge: how far out it is now, or 0 once it has landed.
static const float HOP1 = 340, HOP2 = 250;
static double nowMs() { LARGE_INTEGER n, f; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f); return n.QuadPart * 1000. / f.QuadPart; }
static float hop(const Item& i) {
    if (!i.hopAt) return 0; float t = (float)(nowMs() - i.hopAt), h = std::min(S * .55f, 34 * dpi); if (t >= HOP1) { t -= HOP1; if (t >= HOP2) return 0; t /= HOP2; h *= .45f; } else t /= HOP1; return h * 4 * t * (1 - t);
}
static bool hopping() { for (auto& i : cfg.items) if (i.hopAt) { if (nowMs() - i.hopAt < HOP1 + HOP2) return true; i.hopAt = 0; } return false; }

static Str labelFor(const Item& i) {
    if (i.type == IT_BIN) return (i.title.empty() ? Str(L"Recycle Bin") : i.title) + (binFull ? binCount == 1 ? L" (1 Item)" : L" (" + std::to_wstring(binCount) + L" Items)" : L" (Empty)");
    return i.title + (i.offline ? L" (Offline)" : i.missing ? L" (Not Found)" : L"");
}

static float labelMost() { return std::min(640.f, std::max(280.f, cfg.labelSize * 21.5f)) + 16; }
ComPtr<IDWriteTextLayout> labelMake(const Str& s, float scale, float& w, float& h) {
    static ComPtr<IDWriteTextFormat> f; static Str made; Str key = cfg.labelFont + L"|" + std::to_wstring(cfg.labelSize * scale) + L"|" + std::to_wstring(cfg.labelWeight * 100 + cfg.labelStretch * 10 + cfg.labelItalic); w = h = 0;
    if (!f || key != made) {
        f.Reset(); auto mk = [&](const wchar_t* n) { dwrite->CreateTextFormat(n, 0, (DWRITE_FONT_WEIGHT)cfg.labelWeight, cfg.labelItalic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, (DWRITE_FONT_STRETCH)cfg.labelStretch, cfg.labelSize * scale, L"", &f); };
        if (!cfg.labelFont.empty()) mk(cfg.labelFont.c_str()); if (!f) mk(L"Segoe UI"); if (!f) return 0; f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP); made = key;
    }
    ComPtr<IDWriteTextLayout> l; if (FAILED(dwrite->CreateTextLayout(s.c_str(), (UINT)s.size(), f.Get(), (labelMost() - 16) * scale, 1000, &l))) return 0;
    DWRITE_TRIMMING tr{ DWRITE_TRIMMING_GRANULARITY_CHARACTER }; ComPtr<IDWriteInlineObject> dots; dwrite->CreateEllipsisTrimmingSign(f.Get(), &dots); l->SetTrimming(&tr, dots.Get());
    DWRITE_TEXT_METRICS m; l->GetMetrics(&m); w = ceilf(m.width) + 16 * scale; h = ceilf(m.height) + 7 * scale; return l;
}
void labelDraw(ID2D1RenderTarget* t, IDWriteTextLayout* l, D2D1_RECT_F q, float scale) {
    auto light = [](int c) { return (c >> 16 & 255) * .3 + (c >> 8 & 255) * .59 + (c & 255) * .11 > 140; }; ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(D2D1::ColorF(cfg.labelBack, .94f), &b); if (!b) return; D2D1_POINT_2F at{ q.left + 8 * scale, q.top + 3 * scale };
    if (cfg.labelBox) {
        t->FillRoundedRectangle(D2D1::RoundedRect(q, 5 * scale, 5 * scale), b.Get()); b->SetColor(light(cfg.labelBack) ? D2D1::ColorF(0, .22f) : D2D1::ColorF(0xFFFFFF, .16f));
        t->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(q.left + .5f, q.top + .5f, q.right - .5f, q.bottom - .5f), 5 * scale, 5 * scale), b.Get(), 1);
    } else {                                            // nothing behind it: an outline keeps it readable on any wallpaper
        b->SetColor(light(cfg.labelText) ? D2D1::ColorF(0, .5f) : D2D1::ColorF(0xFFFFFF, .6f)); float o = std::max(1.f, cfg.labelSize * scale / 16); for (int x = -1; x <= 1; x++) for (int y = -1; y <= 1; y++) if (x || y) t->DrawTextLayout({ at.x + x * o, at.y + y * o }, l, b.Get());
    }
    b->SetColor(D2D1::ColorF(cfg.labelText)); t->DrawTextLayout(at, l, b.Get());
}

static void placeBack(D2D1_RECT_F bar) {                // only used when Windows' own transparency effects are on
    if (!back) return; RECT w; GetWindowRect(wnd, &w); int x = w.left + (int)floorf(bar.left), y = w.top + (int)floorf(bar.top), cx = (int)ceilf(bar.right - bar.left), cy = (int)ceilf(bar.bottom - bar.top);
    bool on = liveBlur && shown && slideK < .02f; if (!on) { ShowWindow(back, SW_HIDE); return; }
    SetWindowPos(back, view ? view : wnd, x, y, cx, cy, SWP_NOACTIVATE | SWP_SHOWWINDOW); if (cfg.glass.tray) { POINT p[4]; int i = 0; for (auto& q : trayShape({ 0, 0, (float)cx, (float)cy }, cfg.edge, 0, 0)) p[i++] = { (int)q.x, (int)q.y }; SetWindowRgn(back, CreatePolygonRgn(p, 4, WINDING), FALSE); return; } int r = cfg.glass.radius * 2; SetWindowRgn(back, r ? CreateRoundRectRgn(0, 0, cx + 1, cy + 1, r, r) : 0, FALSE);
}

// Test mode only: when each frame reached the screen and how long it took to draw, written to frames.txt on request.
struct Frame { LONGLONG at, took; float x; }; static std::vector<Frame> trace;
void dockTrace() { LARGE_INTEGER f; QueryPerformanceFrequency(&f); Str o; for (size_t i = 1; i < trace.size(); i++) { wchar_t b[80]; swprintf_s(b, L"%.2f %.2f %lld %.1f\n", (trace[i].at - trace[i - 1].at) * 1000. / f.QuadPart, trace[i].took * 1000. / f.QuadPart, trace[i].at, trace[i].x); o += b; } trace.clear(); FILE* h; if (!_wfopen_s(&h, (dataDir + L"\\frames.txt").c_str(), L"w")) { fputws(o.c_str(), h); fclose(h); } }

static void drawDock(); static void animate();
static RECT shapeNow; static void mouseShape() {        // where wnd takes the mouse: the bar, and the zoomed icons while the pointer is there
    if (!gpu) return; float T = restLength(), g = inside || zoomK > 0 ? (std::max(Z, S) - S) * cfg.spread / 10.f : 0, a0 = (len - T) / 2 - endPad() - g, a1 = (len + T) / 2 + endPad() + g; auto q = box(a0, 0, a1, cfg.gap + barT + (g > 0 ? std::max(0.f, (float)Z - S) : 0.f)); RECT r{ (LONG)q.left, (LONG)q.top, (LONG)ceilf(q.right), (LONG)ceilf(q.bottom) };
    if (EqualRect(&r, &shapeNow)) return; shapeNow = r; SetWindowRgn(wnd, CreateRectRgnIndirect(&r), FALSE);
}
void dockRedraw() {
    if (!wnd || !shown || !surface()) return; LARGE_INTEGER a, b; QueryPerformanceCounter(&a); drawDock(); QueryPerformanceCounter(&b); if (testMode && moving && trace.size() < 5000) { trace.push_back({ b.QuadPart, b.QuadPart - a.QuadPart, hover }); }
}
static bool sliding() { if (landK < 1) return true; for (float g : gaps) if (g > 0 && g < 1) return true; return false; }
static void drawDock() {
    layout(hover, zoomK); float off = slideK * (cfg.gap + barT + shadowReach()); auto R = [&](float a0, float d0, float a1, float d1) { return box(a0, d0 - off, a1, d1 - off); };
    rt->BeginDraw(); rt->Clear(D2D1::ColorF(0, 0));
    float out = trayReach(cfg.glass, (float)barT); D2D1_RECT_F bar = R(std::max(0.f, floorf(barA0) - out), (float)cfg.gap, std::min((float)len, ceilf(barA1) + out), (float)cfg.gap + barT);
    if (!face || faceTint != glassTint(cfg.glass)) { faceTint = glassTint(cfg.glass); face = glassFace(rt.Get(), box(0, (float)cfg.gap, (float)len, (float)cfg.gap + barT), cfg.edge, afloat(), cfg.glass, behind(), box(0, 0, (float)len, (float)snapT)); }
    drawGlass(rt.Get(), bar, R(0, (float)cfg.gap, (float)len, (float)cfg.gap + barT), cfg.edge, afloat(), cfg.glass, face.Get());
    int lab = -1; int n = 0;
    for (auto& s : slots) {
        n++; if (s.item < 0) {                          // the opening, outlined in the accent colour for something from outside
            if (!dropOver || s.size < 16) continue; ComPtr<ID2D1SolidColorBrush> b; rt->CreateSolidColorBrush(D2D1::ColorF(accentLook(cfg.accent).accent, .9f * s.open), &b); auto q = R(s.at + 3, cfg.gap + NEAR_PAD + 2.f, s.at + s.size - 3, cfg.gap + NEAR_PAD + S - 2.f); rt->DrawRoundedRectangle(D2D1::RoundedRect(q, 6, 6), b.Get(), 2); continue;
        }
        Item& i = cfg.items[s.item]; if (landing && i.id == landing) continue; if (i.type == IT_SEPARATOR) { drawSeparator(rt.Get(), s.at + s.size / 2, R(barA0, (float)cfg.gap, barA1, (float)cfg.gap + barT), cfg.edge, cfg.glass); continue; }
        float z = s.size - cfg.spacing, a = s.at + cfg.spacing / 2.f, d = (float)cfg.gap + NEAR_PAD; bool still = (zoomK == 0 || z - S < .02f && zoomK < .01f) && !sliding(); if (still) { a = floorf(a); z = (float)S; }
        if (s.item == press && dragging < 0 && inside) { d -= 1; } float up = hop(i); d += up;
        if (i.pic && !i.pic->level.empty()) rt->DrawBitmap(level(*i.pic, z), R(a, d, a + z, d + z), i.missing ? .45f : 1.f, still && up == 0 && slideK == 0 && i.pic->level.back().w == S ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        if (cfg.indicators && i.running) { ComPtr<ID2D1SolidColorBrush> b; rt->CreateSolidColorBrush(D2D1::ColorF(accentLook(cfg.accent).accent), &b); float w = std::max(6.f, z * .3f), m = a + z / 2; rt->FillRoundedRectangle(D2D1::RoundedRect(R(m - w / 2, cfg.gap + 1.f, m + w / 2, cfg.gap + 3.5f), 1, 1), b.Get()); }
        if (s.item == hot && !i.hopAt) lab = n - 1;
    }
    if (cfg.labels && lab >= 0 && dragging < 0 && inside && slideK < .5f) {
        auto& s = slots[lab]; Str t = labelFor(cfg.items[s.item]); if (dropOver && cfg.items[s.item].type == IT_BIN) t = L"Move To Recycle Bin"; ComPtr<IDWriteTextLayout> l;
        float w, h; if (!t.empty()) l = labelMake(t, dpi, w, h); if (l) {
            float d = cfg.gap + NEAR_PAD + std::max(s.size - cfg.spacing, (float)barT - NEAR_PAD) + 7 * dpi, c = s.at + s.size / 2; D2D1_RECT_F q;
            if (vert()) q = R(c - h / 2, d, c + h / 2, d + w); else { float x = std::min(len - w - 2, std::max(2.f, c - w / 2)); q = R(x, d, x + w, d + h); } q.left = floorf(q.left); q.top = floorf(q.top); q.right = q.left + (float)(int)w; q.bottom = q.top + (float)(int)h;
            labelDraw(rt.Get(), l.Get(), q, dpi);
        }
    }
    HRESULT hr = rt->EndDraw(); mouseShape();
    if (gpu) { if (SUCCEEDED(hr)) hr = chain->Present(0, 0); if (FAILED(hr)) { freeGpu(); animate(); return; } placeBack(bar); return; }      // the card was reset or changed: start again
    if (hr == D2DERR_RECREATE_TARGET) { freeSurface(); return; } GdiFlush();
    SIZE z{ W, H }; POINT o{ 0, 0 }; BLENDFUNCTION f{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UpdateLayeredWindow(wnd, 0, 0, &z, dc, &o, 0, &f, ULW_ALPHA); placeBack(bar);
}
// One frame per screen update. Frames are handed over with Present(0) and paced here: letting Present wait its turn instead queues
// them, which put the zoom about 70 ms behind the pointer.
void dockWait() { if (FAILED(DwmFlush())) Sleep(8); }

// ---- icons ----
struct IconJob { Item item; Str style; UINT gen; int big, rest; bool full, check; HWND to; };
struct IconDone { UINT id, gen; IconRef pic; bool missing, net, offline, last; };
// Something on another PC gets a picture from its name alone first, then the PC is asked. check: only see whether it has come or gone.
static void loadOne(Item& i, bool check = false) {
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
void dockReloadIcons() { iconGen++; for (auto& i : cfg.items) loadOne(i); }
static void iconDone(IconDone* p) { std::unique_ptr<IconDone> r(p); if (r->gen != iconGen) return; for (auto& i : cfg.items) if (i.id == r->id) { i.missing = r->missing; i.net = r->net; i.offline = r->offline; if (r->last) i.checking = false; if (!r->pic->level.empty()) i.pic = r->pic; } if (shown) animate(); }

void binChanged() { SetTimer(hMain, T_BIN, 250, 0); }
static void checkBin() {
    TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE, void* h) { SHQUERYRBINFO q{ sizeof q }; if (SUCCEEDED(SHQueryRecycleBin(0, &q))) PostMessage((HWND)h, WM_APP_BINSTATE, 0, (LPARAM)std::min<long long>(q.i64NumItems, 0x7FFFFFFF)); }, hMain, 0);
}

static void checkRunning() {
    TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE, void* h) {
        auto* s = new std::set<Str>; std::set<DWORD> pids; EnumWindows([](HWND w, LPARAM l) -> BOOL { if (IsWindowVisible(w) && !GetWindow(w, GW_OWNER) && GetWindowTextLength(w)) { int c = 0; DwmGetWindowAttribute(w, DWMWA_CLOAKED, &c, sizeof c); if (!c) { DWORD p; GetWindowThreadProcessId(w, &p); ((std::set<DWORD>*)l)->insert(p); } } return TRUE; }, (LPARAM)&pids);
        for (DWORD p : pids) if (HANDLE o = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, 0, p)) { wchar_t b[1024]; DWORD n = 1024; if (QueryFullProcessImageName(o, 0, b, &n)) { CharLowerBuff(b, n); s->insert(b); } CloseHandle(o); }
        if (!PostMessage((HWND)h, WM_APP_RUNNING, 0, (LPARAM)s)) delete s;
    }, hMain, 0);
}

// ---- place and size ----
static void appbar(DWORD m, APPBARDATA& a) { a.cbSize = sizeof a; a.hWnd = hMain; a.uCallbackMessage = WM_APP_BAR; SHAppBarMessage(m, &a); }
static void place() {
    scr = pickScreen(); MONITORINFO mi{ sizeof mi }; GetMonitorInfo(scr.h, &mi); UINT dx = 96, dy; typedef HRESULT(WINAPI* G)(HMONITOR, int, UINT*, UINT*); static auto g = (G)GetProcAddress(LoadLibrary(L"shcore.dll"), "GetDpiForMonitor"); if (g) g(scr.h, 0, &dx, &dy); dpi = dx / 96.f;
    RECT m = mi.rcMonitor, w = mi.rcWork; area = m; len = vert() ? w.bottom - w.top : m.right - m.left; Z = cfg.zoomOn ? std::max(cfg.zoom, cfg.size) : cfg.size;
    int n = 0, sep = 0; for (auto& i : cfg.items) i.type == IT_SEPARATOR ? sep++ : n++;
    for (S = cfg.size; S > 16; S--) { float extra = cfg.zoomOn ? (Z - S) * cfg.spread / 10.f : 0; if (n * (S + cfg.spacing) + sep * sepBase() + 2 * endPad() + extra <= len - 8) break; }   // shrink to fit rather than run off the screen
    barT = S + NEAR_PAD + FAR_PAD; int need = cfg.gap * 2 + barT;
    static bool reserved = false; bool want = cfg.mode == MODE_VISIBLE && !testMode;
    if (!barReg || (reserved && !want)) { APPBARDATA a{}; if (barReg) appbar(ABM_REMOVE, a); if (!testMode) appbar(ABM_NEW, a); barReg = true; }
    reserved = want; RECT edge = w;
    if (want) {
        APPBARDATA a{}; a.uEdge = cfg.edge; a.rc = m; auto cut = [&] { if (cfg.edge == ABE_TOP) a.rc.bottom = a.rc.top + need; else if (cfg.edge == ABE_BOTTOM) a.rc.top = a.rc.bottom - need; else if (cfg.edge == ABE_LEFT) a.rc.right = a.rc.left + need; else a.rc.left = a.rc.right - need; };
        cut(); appbar(ABM_QUERYPOS, a); cut(); int own = 0, top = cfg.edge == ABE_BOTTOM ? skinBarTop(scr.h, own) : 0, low = top && a.rc.bottom == own ? top - own : 0;       // Windows only knows its own taskbar: sit on the shorter skinned one, and keep that much less room
        if (low) a.rc.top = std::min<LONG>(a.rc.top + low, a.rc.bottom - 1); appbar(ABM_SETPOS, a); edge = a.rc; edge.bottom += low;
    } else GetMonitorInfo(scr.h, &mi), edge = mi.rcWork;
    if (cfg.edge == ABE_TOP) area.top = edge.top; else if (cfg.edge == ABE_BOTTOM) area.bottom = edge.bottom; else if (cfg.edge == ABE_LEFT) area.left = edge.left; else area.right = edge.right; if (vert()) { area.top = w.top; area.bottom = w.bottom; }
    float lw, lh; labelMake(L"\u00C1g", dpi, lw, lh);      // room for a name past the icons
    depth = cfg.gap + NEAR_PAD + std::max(Z, S) + (int)shadowReach() + (int)(vert() ? labelMost() * dpi + 30 * dpi : lh + 12 * dpi);
}

static HWND zpos() { return cfg.mode == MODE_DESKTOP ? HWND_BOTTOM : HWND_TOPMOST; }
static void showStrip(bool on) {
    if (!on) { ShowWindow(strip, SW_HIDE); return; } layout(0, 0); int a0 = std::max(0, (int)barA0), a1 = std::min(len, (int)barA1); POINT past = { (area.left + area.right) / 2, (area.top + area.bottom) / 2 };
    if (cfg.edge == ABE_TOP) past.y = area.top - 2; else if (cfg.edge == ABE_BOTTOM) past.y = area.bottom + 1; else if (cfg.edge == ABE_LEFT) past.x = area.left - 2; else past.x = area.right + 1; int t = MonitorFromPoint(past, MONITOR_DEFAULTTONULL) ? 3 : 1;
    if (cfg.items.empty()) { a0 = len / 4; a1 = len * 3 / 4; }
    int x = cfg.edge == ABE_RIGHT ? area.right - t : vert() ? area.left : area.left + a0, y = cfg.edge == ABE_BOTTOM ? area.bottom - t : vert() ? area.top + a0 : area.top;
    SetWindowPos(strip, HWND_TOPMOST, x, y, vert() ? t : a1 - a0, vert() ? a1 - a0 : t, SWP_NOACTIVATE | SWP_SHOWWINDOW);
}

static void animate();
static void showDock(bool now) {
    if (full && cfg.hideFull) return; KillTimer(hMain, T_SHOW); waiting = false; if (shown && slideTo == 0) return;
    if (!shown) {
        stack(zpos()); if (cfg.mode == MODE_AUTOHIDE) takeSnap(); shown = true; slideK = now ? 0.f : 1.f; hover = hoverTo = -1; zoomK = 0; hot = -1; inside = false; tracking = false;
        for (auto& i : cfg.items) if (i.missing || i.net) loadOne(i, true); if (cfg.indicators) { checkRunning(); SetTimer(hMain, T_RUN, 3000, 0); }
    }
    slideTo = 0; moving = true; QueryPerformanceCounter(&last); dockRedraw(); showWindows(true); showStrip(false);
}
static void hideDock(bool now) {
    if (!shown) { showStrip(cfg.mode == MODE_AUTOHIDE && !(full && cfg.hideFull)); return; }
    slideTo = 1; moving = true; QueryPerformanceCounter(&last); if (now) { slideK = 1; dockFrame(); }
}

// True when a setting that shows on the dock itself is not what it was the last time: only those bring an auto-hidden dock out.
static bool lookChanged() {
    static Str was; static Glass glass; Str s; auto n = [&](int v) { s += std::to_wstring(v) + L"|"; }; auto t = [&](const Str& v) { s += v + L"|"; }; n(cfg.edge); n(cfg.mode); n(cfg.primary); t(cfg.monitor); n(cfg.size); n(cfg.spacing); n(cfg.sepWidth); n(cfg.gap); n(cfg.indicators);
    n(cfg.zoomOn); if (cfg.zoomOn) { n(cfg.zoom); n(cfg.spread); } n(cfg.labels); if (cfg.labels) { t(cfg.labelFont); n(cfg.labelSize); n(cfg.labelWeight); n(cfg.labelStretch); n(cfg.labelItalic); n(cfg.labelBox); n(cfg.labelText); if (cfg.labelBox) n(cfg.labelBack); }
    t(cfg.iconStyle); for (auto& w : cfg.winIcons) { n(w.first); t(w.second); } for (auto& i : cfg.items) { n(i.type); t(i.title); t(i.target); t(i.icon); t(i.iconFull); }
    bool ch = !was.empty() && (s != was || !sameGlass(glass, cfg.glass)); was = s; glass = cfg.glass; return ch;
}
void dockLayout() {
    bool look = lookChanged();
    if (cfg.gpu != gpuAsked) { freeGpu(); gpuAsked = gpu = cfg.gpu; makeWindows(); if (shown) moving = true; }
    place(); int w = vert() ? depth : len, h = vert() ? len : depth;
    int x = cfg.edge == ABE_RIGHT ? area.right - w : area.left, y = cfg.edge == ABE_BOTTOM ? area.bottom - h : area.top; RECT at; GetWindowRect(wnd, &at); static int edgeWas = -1; static Str screenWas;
    if (shown && rt && w == W && h == H && at.left == x && at.top == y && edgeWas == cfg.edge && screenWas == scr.id) face.Reset();      // same place and size: keep the picture, or the dock blinks
    else { freeSurface(); W = w; H = h; SetWindowPos(wnd, zpos(), x, y, w, h, SWP_NOACTIVATE); if (view) SetWindowPos(view, wnd, x, y, w, h, SWP_NOACTIVATE); shapeNow = {}; }
    edgeWas = cfg.edge; screenWas = scr.id;
    liveBlur = transparencyOn() && cfg.glass.blur > 0 && !cfg.glass.tray;       // Windows can blur past a slanted side, so a tray only uses the picture taken before it slides in
    if (liveBlur && !back) {
        back = CreateWindowEx(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"StormDockBack", L"", WS_POPUP, 0, 0, 10, 10, 0, 0, hInst, 0); struct A { int s, f; DWORD c; int a; } a{ 3, 0, 0, 0 }; struct D { int a; void* p; SIZE_T n; } d{ 19, &a, sizeof a };
        typedef BOOL(WINAPI* F)(HWND, D*); if (auto f = (F)GetProcAddress(GetModuleHandle(L"user32"), "SetWindowCompositionAttribute")) f(back, &d);
    } else if (!liveBlur && back) { DestroyWindow(back); back = 0; }
    static int s0 = 0, z0 = 0; if (s0 != S || z0 != Z) { bool first = !s0; s0 = S; z0 = Z; if (first) dockReloadIcons(); else SetTimer(hMain, T_RETRY, 200, 0); } if (cfg.indicators && shown) { checkRunning(); SetTimer(hMain, T_RUN, 3000, 0); } else KillTimer(hMain, T_RUN);
    if (full && cfg.hideFull) { shown = false; showWindows(false); showStrip(false); return; }
    bool hides = cfg.mode == MODE_AUTOHIDE; if (hides && !hold && !shown) { if (look) showDock(false); else showStrip(true); } else if (!shown) showDock(true); else { if (look || !hides) { if (slideTo) animate(); slideTo = 0; } dockRedraw(); showWindows(true); showStrip(false); }
    if (hides && shown && (look || !leaving)) leaveIn(uiOpen() ? 2500 : 1500);        // long enough to see what a setting did. Other changes leave a dock that is on its way out alone
}
void dockDisplayChanged() { static RECT was; static HMONITOR mon; static int bar; Screen s = pickScreen(); MONITORINFO mi{ sizeof mi }; GetMonitorInfo(s.h, &mi); RECT k = mi.rcWork; int own = 0, top = skinBarTop(s.h, own); if (s.h == mon && top == bar && EqualRect(&k, &was)) return; bar = top; dockLayout(); GetMonitorInfo(s.h, &mi); was = mi.rcWork; mon = s.h; }

static bool cursorIn() {
    POINT p; GetCursorPos(&p); RECT r; GetWindowRect(wnd, &r); p.x -= r.left; p.y -= r.top; float a, d; toAD(p, a, d);
    return d >= -2 && d <= cfg.gap + barT + 2 + zoomK * std::max(0, Z - S) && a >= barA0 - 2 && a <= barA1 + 2;
}

static bool dragStep(float dt); static bool puffStep();
bool dockFrame() {
    if (!moving) return false; LARGE_INTEGER n, f; QueryPerformanceCounter(&n); QueryPerformanceFrequency(&f); float dt = std::min(.05f, (float)(n.QuadPart - last.QuadPart) / f.QuadPart); last = n;
    float zt = inside && cfg.zoomOn && dragging < 0 && !dropOver && slideTo == 0 ? 1.f : 0.f; auto go = [&](float& v, float t, float ms) { v += (t - v) * (1 - expf(-dt * 1000 / ms)); if (fabsf(v - t) < .004f) v = t; };
    if (inside && dragging < 0 && !testMode) { POINT p; float a, d; if (GetCursorPos(&p) && ScreenToClient(wnd, &p)) { toAD(p, a, d); atA = a; atD = d; float s0 = (len - restLength()) / 2; hoverTo = std::min(len - s0, std::max(s0, a)); } }      // where the pointer is now, not at its last message
    go(zoomK, zt, 30); go(slideK, slideTo, 45);
    static float was = 0, speed = 0; static double wasAt = 0; double now = nowMs(); if (now - wasAt > 60 || !inside) { speed = 0; was = hoverTo; wasAt = now; } else if (now - wasAt > 2) { float v = (hoverTo - was) / (float)(now - wasAt); speed = fabsf(v) < fabsf(speed) || v * speed < 0 ? v : speed + (v - speed) * .6f; was = hoverTo; wasAt = now; }
    float lead = std::min(S * 1.5f, std::max(S * -1.5f, speed * 8)); hover = inside ? std::min(len - (len - restLength()) / 2, std::max((len - restLength()) / 2, hoverTo + lead)) : hoverTo;      // where it will be once this frame is seen
    bool busy = false; if ((int)gaps.size() > (int)cfg.items.size() + 1) gaps.resize(cfg.items.size() + 1); for (int i = 0; i < (int)gaps.size(); i++) { float to = i == gapAt && (dragging >= 0 || dropOver) ? 1.f : 0.f; go(gaps[i], to, 55); busy |= gaps[i] != to; } go(landK, 1, 45); busy |= landK < 1;
    busy |= dragStep(dt); busy |= puffStep();
    if (slideTo == 1 && slideK > .985f) slideK = 1;
    if (slideTo == 1 && slideK == 1 && !busy) { shown = false; moving = false; zoomK = 0; showWindows(false); KillTimer(hMain, T_RUN); freeSurface(); snap = {}; showStrip(cfg.mode == MODE_AUTOHIDE && !(full && cfg.hideFull)); return false; }
    if (zoomK == zt && slideK == slideTo && GetTickCount64() - lastMouse > 120 && !hopping() && !busy) moving = false;
    if (inside && dragging < 0 && !dropOver) { layout(hover, zoomK); hot = hitItem(atA, atD); if (hot >= 0 && cfg.items[hot].type == IT_SEPARATOR) hot = -1; }      // icons move under a still pointer too
    dockRedraw(); return moving;
}
static void animate() { if (!moving) { moving = true; QueryPerformanceCounter(&last); } }

void dockReveal(bool stay) { showDock(false); if (cfg.mode == MODE_AUTOHIDE) leaveIn(stay ? 3000 : cfg.hideDelay + 300); }
void dockHoldOpen(bool on) { hold += on ? 1 : -1; if (on) showDock(false); else if (!hold && cfg.mode == MODE_AUTOHIDE) leaveIn(cfg.hideDelay + 300); }

void changed() { iconsFollow(cfg); Str e; static bool told = false; if (!saveConfig(e)) { if (!told) trayNote(L"StormDock Couldn't Save Everything", e); told = true; } else told = false; dockLayout(); fencesApply(); skinsApply(); uiRefresh(); }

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
void launch(const Item& i, bool admin) {
    AllowSetForegroundWindow(ASFW_ANY);
    if (i.type == IT_BIN) { ShellExecute(0, 0, L"explorer.exe", L"shell:RecycleBinFolder", 0, SW_SHOWNORMAL); return; } if (i.type != IT_SHORTCUT) return;
    auto* c = new Item(i); c->pic.reset(); c->admin = i.admin || admin;
    TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE in, void* p) {
        CallbackMayRunLong(in); std::unique_ptr<Item> i((Item*)p); HRESULT co = CoInitializeEx(0, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); Str t = expand(i->target), a = expand(i->args), d = expand(i->dir);
        if (!reachable(t)) { if (SUCCEEDED(co)) CoUninitialize(); return; }
        if (d.empty() && PathIsFileSpec(t.c_str()) == FALSE && t.find(L"shell:") != 0 && t.find(L"://") == Str::npos && t.rfind(L'\\') != Str::npos && t.rfind(L'\\') > 2) d = t.substr(0, t.rfind(L'\\'));
        if (!d.empty() && d.find(L"\\\\") != 0 && netHost(d).empty() && !PathIsDirectory(d.c_str()) || !d.empty() && !netUp(netHost(d), 10000, 3500)) d.clear();
        SHELLEXECUTEINFO e{ sizeof e }; e.fMask = SEE_MASK_NOASYNC; e.lpVerb = i->admin ? L"runas" : 0; e.lpFile = t.c_str(); e.lpParameters = a.empty() ? 0 : a.c_str(); e.lpDirectory = d.empty() ? 0 : d.c_str(); e.nShow = SW_SHOWNORMAL; ShellExecuteEx(&e); if (SUCCEEDED(co)) CoUninitialize();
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

struct DropIn : IDropTarget {
    LONG refs = 1; bool isStrip; DropIn(bool s) : isStrip(s) {}
    STDMETHODIMP QueryInterface(REFIID r, void** p) { if (r == IID_IUnknown || r == IID_IDropTarget) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&refs); } STDMETHODIMP_(ULONG) Release() { LONG n = InterlockedDecrement(&refs); if (!n) delete this; return n; }
    DWORD over(POINTL q, DWORD allowed) {
        if (isStrip) { showDock(false); leaveIn(1500); return DROPEFFECT_NONE; }
        POINT p{ q.x, q.y }; ScreenToClient(wnd, &p); float a, d; toAD(p, a, d); dropOver = true; inside = true; int was = gapAt; int h = hitItem(a, d); DWORD fx = DROPEFFECT_NONE;
        if (h >= 0 && cfg.items[h].type == IT_BIN) { gapAt = -1; hot = h; fx = allowed & DROPEFFECT_MOVE ? DROPEFFECT_MOVE : DROPEFFECT_COPY; }
        else if (!cfg.locked) { hot = -1; gapAt = -1; int g = gapFor(a); gapAt = g; if ((int)gaps.size() <= (int)cfg.items.size()) gaps.resize(cfg.items.size() + 1); gapW = 0; fx = allowed & DROPEFFECT_LINK ? DROPEFFECT_LINK : DROPEFFECT_COPY; }
        (void)was; animate(); dockRedraw(); return fx;
    }
    STDMETHODIMP DragEnter(IDataObject*, DWORD, POINTL p, DWORD* e) { *e = over(p, *e); return S_OK; }
    STDMETHODIMP DragOver(DWORD, POINTL p, DWORD* e) { *e = over(p, *e); return S_OK; }
    void end() { dropOver = false; gapAt = -1; inside = false; hot = -1; animate(); dockRedraw(); if (cfg.mode == MODE_AUTOHIDE) leaveIn(cfg.hideDelay + 200); }
    STDMETHODIMP DragLeave() { if (!isStrip) end(); return S_OK; }
    STDMETHODIMP Drop_(IDataObject* o, POINTL p, DWORD* e) {
        DWORD fx = over(p, *e); int g = gapAt, h = hot; end(); *e = fx ? DROPEFFECT_COPY : 0; if (!fx) return S_OK; auto v = dropped(o);
        if (h >= 0) { std::vector<Str> f; for (auto& s : v) if (s.size() > 3 && (s[1] == L':' || s[0] == L'\\') && GetFileAttributes(s.c_str()) != INVALID_FILE_ATTRIBUTES) f.push_back(s); if (!f.empty()) recycle(f); return S_OK; }
        std::vector<Item> n; for (auto& s : v) n.push_back(itemFromPath(s)); if (!n.empty()) { gaps.clear(); addItems(n, g); } return S_OK;
    }
    STDMETHODIMP Drop(IDataObject* o, DWORD, POINTL p, DWORD* e) { return Drop_(o, p, e); }
};

// ---- dragging an icon that is already on the dock ----
// The held icon is a small window of its own, so it can leave the dock. It starts exactly over the icon it came from.
struct Layer {                                          // a picture for a see-through window
    HDC dc = 0; HBITMAP bm = 0; HGDIOBJ old = 0; UINT32* px = 0; int z = 0;
    void size(int n) { if (n == z) return; if (bm) { SelectObject(dc, old); DeleteObject(bm); } if (!dc) dc = CreateCompatibleDC(0); BITMAPINFO b{}; b.bmiHeader = { sizeof b.bmiHeader, n, -n, 1, 32 }; void* q = 0; bm = CreateDIBSection(dc, &b, 0, &q, 0, 0); px = (UINT32*)q; old = SelectObject(dc, bm); z = px ? n : 0; }
    void show(HWND w, float x, float y, float alpha) { if (!z) return; GdiFlush(); POINT at{ (int)lroundf(x - z / 2.f), (int)lroundf(y - z / 2.f) }, o{}; SIZE sz{ z, z }; BLENDFUNCTION f{ AC_SRC_OVER, 0, (BYTE)(255 * alpha), AC_SRC_ALPHA }; UpdateLayeredWindow(w, 0, &at, &sz, dc, &o, 0, &f, ULW_ALPHA); if (!IsWindowVisible(w)) SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW); }
};
static Pix sized(const IconPix& p, int z) { const Pix* l = &p.level[0]; for (auto& k : p.level) if (k.w >= z) l = &k; return l->w == z && l->h == z ? *l : resizePix(*l, z, z); }
static struct { IconRef pic; float x = 0, y = 0, z = 0, z0 = 0, alpha = 1, gx = 0, gy = 0, fx = 0, fy = 0, fz = 0; double t0 = 0; bool out = false; int hide = 0; float a = 0, d = 0; } held; static Layer heldPic, smokePic;
static bool offDock(float d) { return d > cfg.gap + barT + S * 1.2f || d < -S; }

static bool slotOnScreen(int item, float& x, float& y, float& z) {        // the middle of an icon, and its size
    for (auto& s : slots) if (s.item == item) { bool sep = cfg.items[item].type == IT_SEPARATOR; z = sep ? (float)S : S + (s.size - s.base) ; float m = s.at + s.size / 2, d = (float)cfg.gap + NEAR_PAD; auto r = box(m - z / 2, d, m + z / 2, d + z); POINT o{}; ClientToScreen(wnd, &o); x = o.x + (r.left + r.right) / 2; y = o.y + (r.top + r.bottom) / 2; return true; } return false;
}
static void heldShow() {
    int z = std::max(8, (int)lroundf(held.z)); if (!held.pic || held.pic->level.empty()) return;
    static const void* of = 0; if (heldPic.z != z || of != held.pic.get()) { Pix p = sized(*held.pic, z); heldPic.size(z); if (heldPic.z) memcpy(heldPic.px, p.px.data(), (size_t)z * z * 4); of = held.pic.get(); } heldPic.show(ghost, held.x, held.y, held.alpha);
}
static void pickUp(int n, POINT from) {
    Item& i = cfg.items[n]; landing = 0; landK = 1; layout(hover, zoomK); held = {}; held.pic = i.pic; if (!slotOnScreen(n, held.x, held.y, held.z)) return;
    if (i.type == IT_SEPARATOR) { held.pic = std::make_shared<IconPix>(); Pix p; p.w = p.h = S; p.px.assign((size_t)S * S, 0); for (int k = S / 8; k < S - S / 8; k++) for (int w = 0; w < 3; w++) p.px[vert() ? (size_t)(S / 2 - 1 + w) * S + k : (size_t)k * S + S / 2 - 1 + w] = w == 1 ? 0xE0E0E0E0 : 0x60000000; held.pic->level.push_back(p); }
    POINT s = from; ClientToScreen(wnd, &s); held.z0 = held.z; held.gx = held.x - s.x; held.gy = held.y - s.y; gapW = i.type == IT_SEPARATOR ? sepBase() : (float)S + cfg.spacing; gaps.assign(cfg.items.size(), 0); gaps[n] = 1; dragging = n; gapAt = n; hot = -1; SetCursor(LoadCursor(0, IDC_ARROW)); animate(); heldShow();
}
static void dragMove(POINT c) {
    float a, d; toAD(c, a, d); held.a = a; held.d = d; held.out = offDock(d); gapAt = -1; int g = gapFor(a); gapAt = held.out ? -1 : g; POINT s = c; ClientToScreen(wnd, &s); float k = held.z0 > 0 ? held.z / held.z0 : 1; held.x = s.x + held.gx * k; held.y = s.y + held.gy * k;
}
static bool dragStep(float dt) {
    if (held.hide && !--held.hide) ShowWindow(ghost, SW_HIDE); auto go = [&](float& v, float t, float ms) { v += (t - v) * (1 - expf(-dt * 1000 / ms)); };
    if (dragging >= 0) { if (!testMode) { POINT p; if (GetCursorPos(&p) && ScreenToClient(wnd, &p)) dragMove(p); } go(held.z, S + (std::max(S, Z) - S) * .5f, 60); go(held.alpha, held.out ? .72f : 1.f, 60); heldShow(); return true; }
    if (landing) {
        float x, y, z, u = std::min(1.f, (float)((nowMs() - held.t0) / 190)), e = 1 - (1 - u) * (1 - u) * (1 - u); int at = -1; for (int i = 0; i < (int)cfg.items.size(); i++) if (cfg.items[i].id == landing) at = i; layout(hover, zoomK);
        if (at < 0 || !slotOnScreen(at, x, y, z) || u >= 1) { landing = 0; landK = 1; held.hide = 2; }      // the dock draws it from here; the held one goes a moment later so it never blinks
        else { held.x = held.fx + (x - held.fx) * e; held.y = held.fy + (y - held.fy) * e; held.z = held.fz + (z - held.fz) * e; held.alpha += (1 - held.alpha) * e; } heldShow(); return true;
    }
    return held.hide > 0;
}

// ---- a puff of smoke where an icon was dropped off the dock ----
static struct { bool on = false; double t0 = 0; float x = 0, y = 0, z = 0; Pix pic; } puff; static const float PUFF_MS = 620;
static void puffStart() { puff.on = true; puff.t0 = nowMs(); puff.x = held.x; puff.y = held.y; puff.z = held.z; puff.pic = held.pic && !held.pic->level.empty() ? sized(*held.pic, std::max(8, (int)held.z)) : Pix(); }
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
static bool puffStep() { if (!puff.on) return false; float t = (float)((nowMs() - puff.t0) / PUFF_MS); if (t >= 1) { puff.on = false; puff.pic = {}; ShowWindow(smoke, SW_HIDE); return false; } puffDraw(t); return true; }

void dockClosing(int at, bool separator) { landing = 0; landK = 1; gapW = separator ? sepBase() : (float)S + cfg.spacing; gaps.assign(cfg.items.size() + 1, 0); if (at >= 0 && at < (int)gaps.size()) gaps[at] = 1; animate(); }
static void onTop(HWND w) { SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); }
static void dragEnd(bool cancel) {
    int from = dragging, g = gapAt; dragging = -1; gapAt = -1; press = -1; if (from < 0) return; animate();
    { layout(0, 0); float s0 = (len - restLength()) / 2; inside = held.d <= cfg.gap + barT + 2 && held.d >= 0 && held.a >= barA0 && held.a <= barA1; atA = held.a; atD = held.d; hot = -1; tracking = false; if (inside) hoverTo = hover = std::min(len - s0, std::max(s0, held.a)); if (cfg.mode == MODE_AUTOHIDE) leaveIn(cfg.hideDelay + 300); }      // where the pointer has ended up
    if (!cancel && g < 0) {
        if (cfg.puff) { puffStart(); puffDraw(.01f); } ShowWindow(ghost, SW_HIDE); rememberForUndo(); Item i = cfg.items[from]; cfg.items.erase(cfg.items.begin() + from);
        trayNote(L"Removed From The Dock", (i.title.empty() ? Str(i.type == IT_BIN ? L"The Recycle Bin" : i.type == IT_SEPARATOR ? L"The separator" : L"The shortcut") : i.title) + L" was removed. Right-click the dock and choose Undo Last Change to put it back."); changed(); onTop(smoke); return;
    }
    int to = cancel ? from : std::min(g, (int)cfg.items.size() - 1); landK = to < (int)gaps.size() ? gaps[to] : 1; if (to < (int)gaps.size()) { gaps[to] = 0; gaps.insert(gaps.begin() + to, 0.f); }        // the opening becomes the icon's own place
    held.fx = held.x; held.fy = held.y; held.fz = held.z; held.t0 = nowMs(); landing = cfg.items[from].id; if (to == from) return; rememberForUndo(); Item i = cfg.items[from]; cfg.items.erase(cfg.items.begin() + from); cfg.items.insert(cfg.items.begin() + to, i); changed(); onTop(ghost);
}

// An icon was pulled off while the dock is locked: say why nothing moved, and offer to do it anyway.
static void lockedDrag(int n) {
    Item i = cfg.items[n]; Str t = i.type == IT_SEPARATOR ? Str(L"this separator") : i.title.empty() ? i.type == IT_BIN ? Str(L"the Recycle Bin") : Str(L"this shortcut") : L"\u201C" + i.title + L"\u201D"; dockHoldOpen(true);
    int c = ask(0, L"The Dock Is Locked", L"Icons don't move while Lock The Dock is on. Remove " + t + L" anyway, or unlock the dock so you can drag icons again?", { L"Remove It", L"Unlock The Dock", L"Cancel" });
    if (c == 1) { rememberForUndo(); cfg.locked = false; changed(); } else if (c == 0) for (size_t k = 0; k < cfg.items.size(); k++) if (cfg.items[k].id == i.id) { rememberForUndo(); cfg.items.erase(cfg.items.begin() + k); dockClosing((int)k, i.type == IT_SEPARATOR); changed(); break; }
    dockHoldOpen(false);
}
static LRESULT CALLBACK dockProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; float a, d;
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_SETCURSOR: if (dragging < 0) SetCursor(LoadCursor(0, IDC_ARROW)); return TRUE;
    case WM_MOUSEMOVE: {
        toAD(p, a, d); if (dragging >= 0) { if (testMode) dragMove(p); return 0; }      // otherwise each frame reads the pointer itself
        if (press >= 0 && !cfg.locked && (abs(p.x - pressAt.x) > 6 || abs(p.y - pressAt.y) > 6)) { pickUp(press, pressAt); dragMove(p); return 0; }
        if (!tracking && !testMode) { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); tracking = true; }
        if (cfg.mode == MODE_DESKTOP && !inside) stack(HWND_TOP);
        layout(hover, zoomK); bool in = d <= cfg.gap + barT + zoomK * std::max(0, Z - S) + 2 && a >= barA0 && a <= barA1; float s0 = (len - restLength()) / 2;
        lastMouse = GetTickCount64(); atA = a; atD = d; if (in) { hoverTo = std::min(len - s0, std::max(s0, a)); if (!inside && zoomK < .03f) hover = hoverTo; } int was = hot; hot = in ? hitItem(a, d) : -1; if (hot >= 0 && cfg.items[hot].type == IT_SEPARATOR) hot = -1; (void)was; inside = in; animate(); return 0; }
    case WM_MOUSELEAVE: tracking = false; inside = false; hot = -1; animate(); if (cfg.mode == MODE_AUTOHIDE) leaveIn(std::max(10, cfg.hideDelay)); if (cfg.mode == MODE_DESKTOP) stack(HWND_BOTTOM); return 0;
    case WM_LBUTTONDOWN: toAD(p, a, d); press = hitItem(a, d); pressAt = p; if (press >= 0) SetCapture(h); dockRedraw(); return 0;
    case WM_LBUTTONUP: { int was = press; bool dr = dragging >= 0; if (dr) dragEnd(false); press = -1; if (GetCapture() == h) ReleaseCapture(); toAD(p, a, d); dockRedraw(); if (!dr && was >= 0 && was < (int)cfg.items.size() && cfg.locked && offDock(d)) { lockedDrag(was); return 0; } if (!dr && was >= 0 && hitItem(a, d) == was) { if (cfg.bounce) { cfg.items[was].hopAt = nowMs(); animate(); } launch(cfg.items[was], (GetKeyState(VK_CONTROL) & 0x8000) && (GetKeyState(VK_SHIFT) & 0x8000)); } return 0; }
    case WM_CAPTURECHANGED: if (dragging >= 0) dragEnd(true); press = -1; return 0;
    case WM_RBUTTONUP: { toAD(p, a, d); int i = hitItem(a, d); ClientToScreen(h, &p); if (dragging >= 0) return 0; if (i >= 0) dockItemMenu(i, p); else dockMenu(p); return 0; }
    }
    return DefWindowProc(h, m, w, l);
}
static LRESULT CALLBACK stripProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_MOUSEACTIVATE) return MA_NOACTIVATE; if (m == WM_MOUSEMOVE && !shown && !waiting) { waiting = true; TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); SetTimer(hMain, T_SHOW, std::max(10, cfg.showDelay), 0); } if (m == WM_MOUSELEAVE) { waiting = false; KillTimer(hMain, T_SHOW); } if (m == WM_RBUTTONUP) { POINT p; GetCursorPos(&p); dockMenu(p); return 0; }
    return DefWindowProc(h, m, w, l);
}
static LRESULT CALLBACK backProc(HWND h, UINT m, WPARAM w, LPARAM l) { if (m == WM_PAINT) { PAINTSTRUCT p; HDC d = BeginPaint(h, &p); FillRect(d, &p.rcPaint, (HBRUSH)GetStockObject(BLACK_BRUSH)); EndPaint(h, &p); return 0; } if (m == WM_ERASEBKGND) return 1; return DefWindowProc(h, m, w, l); }

// Messages the main window passes on. True when it was for the dock.
bool dockMessage(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_APP_SHOW: dockTrace(); return true;
    case WM_APP_ICON: iconDone((IconDone*)l); return true;
    case WM_APP_BINSTATE: { bool f = l > 0; binCount = l; if (f != binFull) { binFull = f; for (auto& i : cfg.items) if (i.type == IT_BIN) loadOne(i); } dockRedraw(); return true; }
    case WM_APP_RUNNING: { std::unique_ptr<std::set<Str>> s((std::set<Str>*)l); bool ch = false; for (auto& i : cfg.items) { Str t = expand(i.target); CharLowerBuff(&t[0], (DWORD)t.size()); bool r = cfg.indicators && s->count(t); if (r != i.running) { i.running = r; ch = true; } } if (ch) dockRedraw(); return true; }
    case WM_APP_BAR:
        if (w == ABN_POSCHANGED && cfg.mode != MODE_DESKTOP) dockDisplayChanged();
        if (w == ABN_FULLSCREENAPP) { HWND f = GetForegroundWindow(); if (l && f && MonitorFromWindow(f, MONITOR_DEFAULTTONEAREST) != scr.h) return true; full = l != 0; if (!cfg.hideFull) return true; if (full) { shown = false; moving = false; showWindows(false); showStrip(false); } else if (cfg.mode == MODE_AUTOHIDE) showStrip(true); else showDock(false); }
        return true;
    case WM_TIMER:
        if (w == T_SHOW) { KillTimer(hMain, T_SHOW); waiting = false; POINT p; GetCursorPos(&p); RECT r; GetWindowRect(strip, &r); InflateRect(&r, 1, 1); if (PtInRect(&r, p) && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) dockReveal(false); return true; }
        if (w == T_LEAVE) { KillTimer(hMain, T_LEAVE); leaving = false; if (cfg.mode != MODE_AUTOHIDE || hold || dragging >= 0 || !shown || testMode) return true; if (hopping()) { leaveIn(100); return true; } if (cursorIn()) { if (!tracking) leaveIn(300); return true; } hideDock(false); return true; }
        if (w == T_RETRY) { KillTimer(hMain, T_RETRY); dockReloadIcons(); return true; } if (w == T_BIN) { KillTimer(hMain, T_BIN); checkBin(); return true; } if (w == T_RUN) { if (shown) checkRunning(); return true; }
    }
    return false;
}

void dockTaskbarBack() { barReg = false; dockLayout(); fencesDisplay(); }     // Explorer restarted

static void makeWindows() {
    if (wnd) { RevokeDragDrop(wnd); HWND o = wnd; wnd = 0; DestroyWindow(o); } if (view) DestroyWindow(view); view = 0; shapeNow = {}; tracking = false; DWORD x = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE; int l = area.left, t = area.top;
    if (W) { l = cfg.edge == ABE_RIGHT ? area.right - W : area.left; t = cfg.edge == ABE_BOTTOM ? area.bottom - H : area.top; }
    if (gpu) { view = CreateWindowEx(x | WS_EX_TRANSPARENT | WS_EX_NOREDIRECTIONBITMAP, L"StormDockGhost", L"StormDock View", WS_POPUP, l, t, std::max(10, W), std::max(10, H), 0, 0, hInst, 0); SetLayeredWindowAttributes(view, 0, 255, LWA_ALPHA); }
    wnd = CreateWindowEx(x, L"StormDockWindow", L"StormDock", WS_POPUP, l, t, std::max(10, W), std::max(10, H), 0, 0, hInst, 0); if (gpu) SetLayeredWindowAttributes(wnd, 0, 1, LWA_ALPHA);
    ComPtr<IDropTarget> a; a.Attach(new DropIn(false)); RegisterDragDrop(wnd, a.Get()); stack(cfg.mode == MODE_DESKTOP ? HWND_BOTTOM : HWND_TOPMOST); if (shown) showWindows(true);
}

void dockCreate() {

    WNDCLASSEX c{ sizeof c }; c.hInstance = hInst; c.hCursor = LoadCursor(0, IDC_ARROW); c.lpfnWndProc = dockProc; c.lpszClassName = L"StormDockWindow"; RegisterClassEx(&c); c.lpfnWndProc = stripProc; c.lpszClassName = L"StormDockEdge"; RegisterClassEx(&c); c.lpfnWndProc = DefWindowProc; c.lpszClassName = L"StormDockGhost"; RegisterClassEx(&c); c.lpfnWndProc = backProc; c.lpszClassName = L"StormDockBack"; RegisterClassEx(&c);
    DWORD x = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE; strip = CreateWindowEx(x, L"StormDockEdge", L"", WS_POPUP, 0, 0, 1, 1, 0, 0, hInst, 0); smoke = CreateWindowEx(x | WS_EX_TRANSPARENT, L"StormDockGhost", L"", WS_POPUP, 0, 0, 1, 1, 0, 0, hInst, 0); ghost = CreateWindowEx(x | WS_EX_TRANSPARENT, L"StormDockGhost", L"", WS_POPUP, 0, 0, 1, 1, 0, 0, hInst, 0);
    SetLayeredWindowAttributes(strip, 0, 1, LWA_ALPHA); ComPtr<IDropTarget> b; b.Attach(new DropIn(true)); RegisterDragDrop(strip, b.Get()); gpuAsked = gpu = cfg.gpu; makeWindows();
    dockLayout(); checkBin();
}
void dockDestroy() { RevokeDragDrop(wnd); RevokeDragDrop(strip); APPBARDATA a{}; if (barReg && !testMode) appbar(ABM_REMOVE, a); freeGpu(); for (HWND h : { wnd, view, strip, ghost, smoke, back }) if (h) DestroyWindow(h); wnd = 0; }
