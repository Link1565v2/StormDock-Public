// Fences: titled areas on the desktop that hold icons. Each is a window of its own just above the desktop, drawn only when something
// in it changes. An icon in no fence is a small window too, at the place Explorer has it. The files themselves are never touched by any of this.
#include "fences.h"
#include <set>

struct Tile { DeskItem i; Str key, host; bool desk = true, offline = false, asked = false; IconRef pic; int size = 0; UINT gen = 0; ComPtr<IDWriteTextLayout> text; float textK = 0, textW = 0; Str textF; };
typedef std::shared_ptr<Tile> TileRef;
struct Box {
    HWND h = 0; int id = 0; Str loose;              // id 0: one loose icon
    RECT rc{}; float k = 1; Str screen; int icon = 48; bool peek = false, inside = false, chevron = false; float scroll = 0; int hot = -1, drop = -1; std::vector<TileRef> t;
    bool loaded = false, loading = false, offline = false, gone = false, more = false, again = false; ULONG reg = 0; ULONGLONG at = 0; Str folder; std::vector<DeskItem> files;      // a folder's contents
};
static HWND hF; static bool taken, taking, hiddenAll, desktopFront; static UINT iconGen = 1; static int guardTries; static std::vector<std::unique_ptr<Box>> boxes; static std::vector<HWND> graves;
static std::map<Str, TileRef> desk; static DeskList deskInfo; static bool deskKnown, deskAsking, deskDirty; static int deskTries, starting = -1; static HWND startOwner; static bool saveIcons; static ULONG deskReg; static HWINEVENTHOOK hookFront, hookShow;
static std::set<Str> sel; static std::vector<Str> drag; static bool dragDesk; static POINT dragEndAt; static bool dragBare; static int dragFrom;
static std::vector<Str> menuFor; static int menuFrom; struct Wait { Str name; int fence, at; ULONGLONG until; }; static std::vector<Wait> waits;     // files on their way to the desktop, and the fence they were dropped on
static const int PAD = 8, EDGE = 10; enum { T_DESK = 1, T_DESK2, T_STACK, T_STACK2, T_SCREENS, T_RETRY, T_WALL, T_FOLDER = 1000 }; enum { M_MOVE = 16, M_THUMB = 32, M_TILE = 64 };
static struct { HWND h = 0; int how = 0, tile = -1; POINT at{}; RECT rc{}; float scroll = 0; bool moved = false; } hold;

static int titleH() { return std::max(28, (int)(cfg.fenceTitle.size * 1.35f + 10.5f)); }        // the heading's height, and an icon's, both with room for their text
static int rowH(int icon) { return icon + 13 + (int)(cfg.fenceNames.size * 2.75f); }
static int cellW(int icon) { return icon + 28 + std::max(0, cfg.fenceNames.size - 12) * 4; }
static Fence* fenceBy(int id) { for (auto& f : cfg.fence) if (f.id == id) return &f; return 0; }
static Box* boxBy(HWND h) { for (auto& b : boxes) if (b->h == h) return b.get(); return 0; }
static Box* boxOf(int id) { for (auto& b : boxes) if (id && b->id == id) return b.get(); return 0; }
static float scaleOf(HMONITOR m) { UINT x = 96, y; typedef HRESULT(WINAPI* G)(HMONITOR, int, UINT*, UINT*); static auto g = (G)GetProcAddress(LoadLibraryEx(L"shcore.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), "GetDpiForMonitor"); if (g) g(m, 0, &x, &y); return x / 96.f; }
static bool pickScreen(const Str& id, Screen& s) { auto v = screens(); if (v.empty()) return false; for (auto& k : v) if (k.id == id) { s = k; return true; } s = v[0]; for (auto& k : v) if (k.primary) s = k; return true; }       // unplugged: shown on the primary screen until it's back
static RECT workOf(HMONITOR m) { MONITORINFO i{ sizeof i }; GetMonitorInfo(m, &i); return i.rcWork; }
static int nextId() { int n = 0; for (auto& f : cfg.fence) n = std::max(n, f.id); return n + 1; }
static void keep() { rememberForUndo(); changed(); }
static bool rolled(const Box& b) { auto* f = fenceBy(b.id); return f && f->rolled && !b.peek; }
static bool holdsDesk(const Box& b) { auto* f = fenceBy(b.id); return !b.id || f && f->folder.empty(); }

// ---- icons ----
struct TileJob { Str path, style; int want; UINT gen; HWND to; bool desk; }; struct TileDone { Str key; IconRef pic; Str host; bool offline = false; int want = 0; UINT gen = 0; bool last = false; };
static void askIcon(TileRef& t, int want) {
    if (t->asked && t->size == want && t->gen == iconGen) return; t->asked = true; t->size = want; t->gen = iconGen; TileJob j{ t->i.path, iconLook(), want, iconGen, hF, t->desk }; bool folder = t->i.folder;
    background([j, folder] {
        Item i; i.target = j.path; Str p = lower(PathFindExtension(j.path.c_str())), host = netHost(j.path); bool up = netUp(host, 10000, 6000);
        if (p == L".lnk" && !folder && up) { Item l = itemFromPath(j.path); if (l.target != j.path || !l.icon.empty()) { if (host.empty()) host = netHost(expand(l.target)); i = l; } }         // drawn from what it points to, so the PC that is on can be asked first
        auto send = [&](bool reach, bool offline, bool last) {
            auto* d = new TileDone{ lower(j.path), std::make_shared<IconPix>(), host, offline, j.want, j.gen, last }; Pix x; bool miss; int k = folder ? 0 : kindOf(j.path, false); bool got = reach && p != L".lnk" && p != L".ico" && (k == FK_PICTURES || k == FK_VIDEOS) && loadThumb(j.path, j.want, x);
            if (!got) got = loadItemPix(i, j.style, false, j.want, x, miss, reach); if (got && miss && reach && p == L".lnk") { Item own; own.target = j.path; own.icon = i.icon; Pix y; bool m2; if (netHost(expand(i.target)).empty() && loadItemPix(own, j.style, false, j.want, y, m2)) x = y; }
            if (got && !folder && (p == L".lnk" || p == L".url")) linkArrow(x); if (got) d->pic->level.push_back(x); if (!PostMessage(j.to, WM_F_ICON, 0, (LPARAM)d)) delete d;
        };
        if (host.empty()) send(true, false, true); else { send(false, false, false); if (up && netUp(host, 10000, 6000)) send(true, false, true); else { auto* d = new TileDone{ lower(j.path), std::make_shared<IconPix>(), host, true, j.want, j.gen, true }; if (!PostMessage(j.to, WM_F_ICON, 0, (LPARAM)d)) delete d; } }
    });
}

// ---- layout ----
struct Grid { int cols; float cw, ch, x0, y0, view, total; };
static Grid gridOf(const Box& b) {
    float k = b.k, w = (float)(b.rc.right - b.rc.left), h = (float)(b.rc.bottom - b.rc.top); Grid g{}; g.cw = cellW(b.icon) * k; g.ch = rowH(b.icon) * k; if (!b.id) { g.cw = w; g.ch = h; g.cols = 1; g.view = g.total = h; return g; }
    float in = w - 2 * PAD * k; g.cols = std::max(1, (int)(in / g.cw)); g.cw = in / g.cols; g.x0 = PAD * k; g.y0 = (titleH() + 4) * k; g.view = h - g.y0 - 4 * k; g.total = ((int)b.t.size() + g.cols - 1) / g.cols * g.ch; return g;
}
static D2D1_RECT_F tileAt(const Box& b, const Grid& g, int i) { float x = g.x0 + (i % g.cols) * g.cw, y = g.y0 + (i / g.cols) * g.ch - b.scroll; return { x, y, x + g.cw, y + g.ch }; }
static int hitTile(const Box& b, POINT p) {
    if (!b.id) return b.t.empty() ? -1 : 0; if (rolled(b)) return -1; Grid g = gridOf(b); if (p.y < g.y0 || p.y >= g.y0 + g.view || p.x < g.x0) return -1; int c = (int)((p.x - g.x0) / g.cw), r = (int)((p.y - g.y0 + b.scroll) / g.ch), i = r * g.cols + c; return c < g.cols && i < (int)b.t.size() ? i : -1;
}
static float scrollMost(const Box& b) { Grid g = gridOf(b); return std::max(0.f, g.total - g.view); }

// ---- drawing ----
static ComPtr<ID2D1DCRenderTarget> rt;
static UINT32 blend2(UINT32 a, UINT32 b, float f) { UINT32 o = 0; for (int s = 0; s < 24; s += 8) { float x = (float)(a >> s & 255), y = (float)(b >> s & 255); o |= (UINT32)(x + (y - x) * f + .5f) << s; } return o; }
static ComPtr<ID2D1SolidColorBrush> brush(UINT32 c, float a) { ComPtr<ID2D1SolidColorBrush> b; rt->CreateSolidColorBrush(D2D1::ColorF(c, a), &b); return b; }
static ComPtr<ID2D1LinearGradientBrush> fade(float y0, float y1, UINT32 c, float a0, float a1) { D2D1_GRADIENT_STOP s[] = { { 0, D2D1::ColorF(c, a0) }, { 1, D2D1::ColorF(c, a1) } }; ComPtr<ID2D1GradientStopCollection> g; ComPtr<ID2D1LinearGradientBrush> b; rt->CreateGradientStopCollection(s, 2, &g); if (g) rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ 0, y0 }, { 0, y1 }), g.Get(), &b); return b; }
static void words(IDWriteTextLayout* l, float x, float y, float k, float a, int c = 0xFFFFFF, bool outline = true) { bool light = (c >> 16 & 255) * .3 + (c >> 8 & 255) * .59 + (c & 255) * .11 > 120; auto s = brush(light ? 0 : 0xFFFFFF, (light ? .55f : .5f) * a), t = brush((UINT32)c, a); float o = std::max(1.f, k * .9f); if (!s || !t) return; if (outline) for (int i = -1; i <= 1; i++) for (int j = -1; j <= 1; j++) if (i || j) rt->DrawTextLayout({ x + i * o, y + j * o + (j > 0 ? o * .4f : 0) }, l, s.Get()); rt->DrawTextLayout({ x, y }, l, t.Get()); }
static Glass lookOf(const Fence& f); static double wallLight = 110;        // how light the wallpaper is, or a middling guess when there is no picture of it
void looksMatch() {
    for (int pass = 0; pass < 2; pass++) for (auto& d : cfg.docks) if (d.matchFence) {        // twice: one dock's look can come to another by way of the fences
        const Fence* f = 0; for (auto& q : cfg.fence) if (q.id == d.matchFence) f = &q; if (d.matchFence > 0 && !f) { d.matchFence = 0; continue; }        // that fence has gone: the dock keeps how it looks
        const bool own = f && f->theme >= 0 && f->theme != 2; if (!own && cfg.fenceMatch && &fenceDockGlass() == &d.glass) { d.matchFence = 0; continue; }       // the fences copy this very dock
        Glass g = own ? glassPreset(f->theme) : cfg.fenceMatch ? fenceDockGlass() : cfg.fenceGlass; if (f && (f->colour != -1 || f->opacity >= 0)) { const bool tray = g.tray; g = lookOf(*f); g.tray = tray; g.preset = 2; } d.glass = g;
    }
}
static int inkOf(const Fence* f, const TextLook& l) {
    if (l.colour >= 0) return l.colour; if (!f) return 0xFFFFFF; Glass g = lookOf(*f); { UINT32 v; const bool t = &l == &cfg.fenceTitle; if (glassInk(g, t && cfg.fenceHead == HEAD_BAR, v)) return (int)v; } COLORREF c = glassTint(g); double see = g.intensity / 100., light = (GetRValue(c) * .3 + GetGValue(c) * .59 + GetBValue(c) * .11) * see + wallLight * (1 - see); return light > 175 ? 0x1B2228 : 0xFFFFFF;
}
static Str lookKey(const TextLook& l) { return l.font + L"|" + std::to_wstring(l.size) + L"|" + std::to_wstring(l.weight * 100 + l.stretch * 10 + l.italic) + L"|"; }
static ComPtr<IDWriteTextLayout> write(const Str& s, const TextLook& look, float k, float w, float h, int align, bool wrap) {
    static std::map<Str, ComPtr<IDWriteTextFormat>> f; if (f.size() > 24) f.clear(); auto& t = f[lookKey(look) + std::to_wstring(k)]; if (!t && FAILED(dwrite->CreateTextFormat(look.font.empty() ? L"Segoe UI" : look.font.c_str(), 0, (DWRITE_FONT_WEIGHT)look.weight, look.italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, (DWRITE_FONT_STRETCH)look.stretch, look.size * k, L"", &t))) return 0;
    ComPtr<IDWriteTextLayout> l; if (FAILED(dwrite->CreateTextLayout(s.c_str(), (UINT)s.size(), t.Get(), std::max(1.f, w), h, &l))) return 0; l->SetTextAlignment(align == 1 ? DWRITE_TEXT_ALIGNMENT_CENTER : align == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING); l->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_EMERGENCY_BREAK : DWRITE_WORD_WRAPPING_NO_WRAP); DWRITE_TRIMMING tr{ DWRITE_TRIMMING_GRANULARITY_CHARACTER }; ComPtr<IDWriteInlineObject> d; dwrite->CreateEllipsisTrimmingSign(t.Get(), &d); l->SetTrimming(&tr, d.Get()); return l;
}
static bool outlined(const Fence* f) { UINT32 v; return cfg.fenceOutline && !(f && glassInk(lookOf(*f), false, v)); }       // words on something solid need none
static void drawTile(Box& b, int n, D2D1_RECT_F r) {
    TileRef& t = b.t[n]; float k = b.k; int z = (int)lroundf(b.icon * k); bool on = sel.count(t->key) > 0, hot = b.hot == n; Accent ac = accentLook(cfg.accent); D2D1_ROUNDED_RECT q{ { floorf(r.left + k) + .5f, floorf(r.top + k) + .5f, floorf(r.right - k) - .5f, floorf(r.bottom - k) - .5f }, 3 * k, 3 * k };
    if (on || hot) { UINT32 solid = 0xFFFFFF; if (b.id && !on) if (auto* f = fenceBy(b.id)) glassInk(lookOf(*f), false, solid); UINT32 c = on || solid != 0xFFFFFF ? ac.accent : 0xFFFFFF; float s = on ? .42f : .26f; if (auto g = fade(q.rect.top, q.rect.bottom, c, s * (hot && on ? 1.25f : 1), s * .35f)) rt->FillRoundedRectangle(q, g.Get()); if (auto e = brush(c, on ? .85f : .5f)) rt->DrawRoundedRectangle(q, e.Get(), 1); D2D1_ROUNDED_RECT i{ { q.rect.left + 1, q.rect.top + 1, q.rect.right - 1, q.rect.bottom - 1 }, 2 * k, 2 * k }; if (auto e = brush(0xFFFFFF, .22f)) rt->DrawRoundedRectangle(i, e.Get(), 1); }
    askIcon(t, z); float a = t->offline || t->i.ghost ? .5f : 1; float x = floorf(r.left + (r.right - r.left - z) / 2), y = floorf(r.top + 4 * k);
    if (t->pic && !t->pic->level.empty()) { Pix& p = t->pic->level[0]; ComPtr<ID2D1Bitmap> m; rt->CreateBitmap(D2D1::SizeU(p.w, p.h), p.px.data(), p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); if (m) rt->DrawBitmap(m.Get(), D2D1::RectF(x, y, x + z, y + z), a, p.w == z ? D2D1_BITMAP_INTERPOLATION_MODE_NEAREST_NEIGHBOR : D2D1_BITMAP_INTERPOLATION_MODE_LINEAR); }
    static const TextLook plain; const TextLook& look = b.id ? cfg.fenceNames : plain; Str key = lookKey(look);       // icons outside fences look as Windows draws them
    float w = r.right - r.left - 6 * k; if (!t->text || t->textK != k || t->textW != w || t->textF != key) { t->text = write(t->i.name + (t->offline ? L" (Offline)" : L""), look, k, w, look.size * 2.75f * k, 1, true); t->textK = k; t->textW = w; t->textF = key; } if (t->text) words(t->text.Get(), r.left + 3 * k, y + z + 3 * k, k, a < 1 ? .75f : 1, inkOf(b.id ? fenceBy(b.id) : 0, look), !b.id || outlined(fenceBy(b.id)));
}
static void paint(Box& b);
// ---- the wallpaper, blurred, for behind the glass ----
// Explorer's desktop is asked for its picture, which leaves out fences and other windows. Kept at a quarter size, and taken again only when
// something changed or the desktop comes to the front, so a moving wallpaper is a still behind the glass.
struct Wall { Pix pic; POINT at{}; int radius = 0; }; static std::shared_ptr<Wall> wall; static bool wallBusy, wallAgain; static ULONGLONG wallAt; static int wallFor = 0;
static Glass lookOf(const Fence& f) { Glass g = f.theme >= 0 && f.theme != 2 ? glassPreset(f.theme) : cfg.fenceMatch ? fenceDockGlass() : cfg.fenceGlass; if (f.colour >= 0) { g.tint = RGB(f.colour >> 16 & 255, f.colour >> 8 & 255, f.colour & 255); g.matchWindows = false; } else if (f.colour == -2) g.matchWindows = true; if (f.opacity >= 0) g.intensity = f.opacity; g.tray = false; return g; }
static int blurWanted() { int m = 0; for (auto& f : cfg.fence) { Glass g = lookOf(f); if (g.intensity < 100) m = std::max(m, g.blur); } return m; }
bool desktopPicture(Pix& o, POINT& at) {
    HWND p = FindWindow(L"Progman", 0); RECT r; if (!p || IsHungAppWindow(p) || !GetWindowRect(p, &r) || r.right <= r.left) return false; o = {}; at = { r.left, r.top };
    int w = r.right - r.left, h = r.bottom - r.top, W = w / 4, H = h / 4; HDC s = GetDC(0), a = CreateCompatibleDC(s), c = CreateCompatibleDC(s); HBITMAP m = CreateCompatibleBitmap(s, w, h); BITMAPINFO i{}; i.bmiHeader = { sizeof i.bmiHeader, W, -H, 1, 32 }; void* bits = 0; HBITMAP q = CreateDIBSection(c, &i, 0, &bits, 0, 0);
    if (m && q && W > 0 && H > 0) { HGDIOBJ x = SelectObject(a, m), y = SelectObject(c, q); if (PrintWindow(p, a, PW_RENDERFULLCONTENT)) { SetStretchBltMode(c, HALFTONE); SetBrushOrgEx(c, 0, 0, 0); StretchBlt(c, 0, 0, W, H, a, 0, 0, w, h, SRCCOPY); GdiFlush(); o.w = W; o.h = H; o.px.assign((UINT32*)bits, (UINT32*)bits + (size_t)W * H); UINT32 any = 0; for (auto& v : o.px) { any |= v & 0xFFFFFF; v |= 0xFF000000; } if (!any) o = {}; } SelectObject(a, x); SelectObject(c, y); }     // all black: Windows wouldn't give it, so there is no blur
    if (m) DeleteObject(m); if (q) DeleteObject(q); DeleteDC(a); DeleteDC(c); ReleaseDC(0, s); return o.w > 0;
}
static void wallTake() {
    int blur = blurWanted(); if (!blur || !taken) { wall.reset(); wallFor = 0; return; } if (wallBusy) { wallAgain = true; return; } wallBusy = true; wallAt = GetTickCount64(); wallFor = blur; HWND to = hF;
    background([to, blur] {
        auto* o = new Wall; if (desktopPicture(o->pic, o->at)) { o->radius = std::max(1, (int)(blur * .11f + .5f)); blurPix(o->pic, o->radius); }
        if (!PostMessage(to, WM_F_WALL, 0, (LPARAM)o)) delete o;
    });
}
static void wallCame(Wall* w) {
    std::shared_ptr<Wall> n(w); wallBusy = false; if (wallAgain) { wallAgain = false; wallTake(); } if (!taken || !blurWanted()) return; bool same = wall && wall->pic.w == n->pic.w && wall->at.x == n->at.x && wall->at.y == n->at.y && wall->pic.px == n->pic.px; if (!n->pic.w && wall && wall->pic.w) return; wall = n; if (n->pic.w) { double s = 0; size_t c = 0; for (size_t i = 0; i < n->pic.px.size(); i += 97, c++) { UINT32 v = n->pic.px[i]; s += (v >> 16 & 255) * .3 + (v >> 8 & 255) * .59 + (v & 255) * .11; } wallLight = s / c; } if (!same) for (auto& b : boxes) if (b->id) paint(*b);
}
void fencesWallpaper() { if (hF && taken) SetTimer(hF, T_WALL, 1200, 0); }        // Explorer fades the new one in

static void drawFence(Box& b, const Fence& f) {
    float k = b.k, w = (float)(b.rc.right - b.rc.left), h = (float)(b.rc.bottom - b.rc.top), T = floorf(titleH() * k); Glass g = lookOf(f); g.radius = (int)std::min(24 * k, g.radius * k); if (g.intensity < 3) g.intensity = 3;        // never quite clear, or clicks would fall through
    D2D1_RECT_F all{ 0, 0, w, h }; COLORREF c = glassTint(g); UINT32 rgb = GetRValue(c) << 16 | GetGValue(c) << 8 | GetBValue(c); ComPtr<ID2D1RoundedRectangleGeometry> shape; ComPtr<ID2D1Layer> layer; d2d->CreateRoundedRectangleGeometry(D2D1::RoundedRect(all, (float)g.radius, (float)g.radius), &shape); rt->CreateLayer(&layer); bool bar = cfg.fenceHead == HEAD_BAR, wins = glassOfWindows(g), seen = false;
    if (shape && layer) {
        rt->PushLayer(D2D1::LayerParameters(D2D1::InfiniteRect(), shape.Get()), layer.Get());
        if (g.blur > 0 && wall && wall->pic.w) {
            Pix& p = wall->pic; int x0 = std::max(0L, (b.rc.left - wall->at.x) / 4), y0 = std::max(0L, (b.rc.top - wall->at.y) / 4), x1 = std::min<int>(p.w, (b.rc.right - wall->at.x) / 4 + 2), y1 = std::min<int>(p.h, (b.rc.bottom - wall->at.y) / 4 + 2); ComPtr<ID2D1Bitmap> m; const UINT32* from = &p.px[0]; int wide = p.w; std::vector<UINT32> mine; if (x1 > x0 && y1 > y0) { from = &p.px[(size_t)y0 * p.w + x0]; if (g.surface == SURF_SEVEN) { wide = x1 - x0; mine.reserve((size_t)wide * (y1 - y0)); for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) mine.push_back(glassSeven(g, p.px[(size_t)y * p.w + x])); from = mine.data(); seen = true; } }
            if (x1 > x0 && y1 > y0) rt->CreateBitmap(D2D1::SizeU(x1 - x0, y1 - y0), from, wide * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); float ox = (float)(wall->at.x + x0 * 4 - b.rc.left), oy = (float)(wall->at.y + y0 * 4 - b.rc.top); if (m) rt->DrawBitmap(m.Get(), D2D1::RectF(ox, oy, ox + (x1 - x0) * 4.f, oy + (y1 - y0) * 4.f), 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
        }
        if (wins) glassWindow(rt.Get(), all, bar ? T : 0, g, k, seen, { b.rc.left, b.rc.top, (float)(wallLight / 255) });
        else if (bar) {
            Glass in = g; if (g.surface == SURF_GLASS && !g.classic) { UINT32 d = blend2(rgb, 0, .35f); in.tint = RGB(d >> 16 & 255, d >> 8 & 255, d & 255); in.matchWindows = false; } if (!rolled(b)) glassPanel(rt.Get(), { 0, T, w, h }, in, k);
            Glass top = g; top.intensity = std::min(100, g.intensity + 12); if (auto face = glassFace(rt.Get(), { 0, 0, w, T }, ABE_BOTTOM, true, top, 0, {})) rt->DrawBitmap(face.Get(), D2D1::RectF(0, 0, w, T));
        } else glassPanel(rt.Get(), all, g, k);
        if (!rolled(b) && cfg.fenceHead != HEAD_BLEND && !(wins && bar)) { float x = bar ? 0 : 12 * k; if (auto q = brush(0, bar ? .35f : .3f)) rt->FillRectangle({ x, T - 1, w - x, T }, q.Get()); if (auto q = brush(0xFFFFFF, bar ? .22f : .3f)) rt->FillRectangle({ x, T, w - x, T + 1 }, q.Get()); } rt->PopLayer();
    }
    int al = cfg.fenceAlign; float tx = (al ? 28 : 12) * k; drawGlass(rt.Get(), all, all, ABE_BOTTOM, true, g, 0); if (auto l = write(f.title, cfg.fenceTitle, k, w - tx - 28 * k, T, al, false)) { DWRITE_TEXT_METRICS m; l->GetMetrics(&m); words(l.Get(), tx, floorf((T - m.height) / 2), k, 1, inkOf(&f, cfg.fenceTitle), outlined(&f)); }
    if (b.inside) { float x = w - 17 * k, y = T / 2, s = 4 * k; if (auto q = brush((UINT32)inkOf(&f, cfg.fenceTitle), b.chevron ? 1.f : .6f)) { float d = f.rolled ? s / 2 : -s / 2; rt->DrawLine({ x - s, y - d }, { x, y + d }, q.Get(), 1.8f * k); rt->DrawLine({ x, y + d }, { x + s, y - d }, q.Get(), 1.8f * k); } }
    if (rolled(b)) return; Grid n = gridOf(b); b.scroll = std::min(scrollMost(b), std::max(0.f, b.scroll)); rt->PushAxisAlignedClip({ 0, n.y0, w, n.y0 + n.view }, D2D1_ANTIALIAS_MODE_ALIASED);
    for (int i = (int)(b.scroll / n.ch) * n.cols; i < (int)b.t.size(); i++) { auto r = tileAt(b, n, i); if (r.top > n.y0 + n.view) break; drawTile(b, i, r); }
    if (b.drop >= 0) { int at = std::min(b.drop, (int)b.t.size()); bool end = at && at % n.cols == 0 && at == (int)b.t.size(); auto r = tileAt(b, n, end ? at - 1 : at); float x = end ? r.right : r.left; if (auto q = brush(accentLook(cfg.accent).accent, 1)) rt->FillRoundedRectangle(D2D1::RoundedRect({ x - 1.5f * k, r.top + 4 * k, x + 1.5f * k, r.top + 58 * k }, 1.5f * k, 1.5f * k), q.Get()); }
    if (b.t.empty()) { Str s = f.folder.empty() ? L"Drag icons here" : b.offline ? netHost(expand(f.folder)) + L" is offline. Click here to try again." : b.gone ? L"This folder can't be found. Click here to try again." : b.loaded ? L"This folder is empty" : L"Looking in the folder\u2026"; if (auto l = write(s, cfg.fenceNames, k, w - 24 * k, n.view, 1, true)) words(l.Get(), 12 * k, n.y0 + std::min(n.view / 3, 40 * k), k, .8f, inkOf(&f, cfg.fenceNames), outlined(&f)); }
    rt->PopAxisAlignedClip(); if (n.total > n.view) { float th = std::max(24 * k, n.view * n.view / n.total), y = n.y0 + b.scroll / (n.total - n.view) * (n.view - th); if (auto q = brush(inkOf(&f, cfg.fenceNames) == 0xFFFFFF ? 0xFFFFFF : 0x606468, b.inside ? .55f : .3f)) rt->FillRoundedRectangle(D2D1::RoundedRect({ w - 6 * k, y, w - 3 * k, y + th }, 1.5f * k, 1.5f * k), q.Get()); }
}
static void paint(Box& b) {
    const Fence* f = fenceBy(b.id); if (!b.h || b.id && !f) return; int m = b.id ? EDGE : 0, W = b.rc.right - b.rc.left + 2 * m, H = b.rc.bottom - b.rc.top + 2 * m; HDC dc = CreateCompatibleDC(0); BITMAPINFO i{}; i.bmiHeader = { sizeof i.bmiHeader, W, -H, 1, 32 }; void* bits; HBITMAP bm = CreateDIBSection(dc, &i, 0, &bits, 0, 0); if (!bm) { DeleteDC(dc); return; } HGDIOBJ old = SelectObject(dc, bm);
    for (int pass = 0; pass < 2; pass++) {
        if (!rt) { auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96); if (FAILED(d2d->CreateDCRenderTarget(&p, &rt))) break; rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); }
        RECT r{ 0, 0, W, H }; rt->BindDC(dc, &r); rt->BeginDraw(); rt->Clear(D2D1::ColorF(0, 0)); rt->SetTransform(D2D1::Matrix3x2F::Translation((float)m, (float)m)); if (f) drawFence(b, *f); else if (!b.t.empty()) { D2D1_RECT_F q{ 0, 0, (float)W, (float)H }; if (auto e = brush(0, 1 / 255.f)) rt->FillRectangle(q, e.Get()); drawTile(b, 0, q); } rt->SetTransform(D2D1::Matrix3x2F::Identity()); if (rt->EndDraw() != D2DERR_RECREATE_TARGET) break; rt.Reset();
    }
    GdiFlush(); POINT at{ b.rc.left - m, b.rc.top - m }, o{}; SIZE z{ W, H }; BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA }; UpdateLayeredWindow(b.h, 0, &at, &z, dc, &o, 0, &bf, ULW_ALPHA); SelectObject(dc, old); DeleteObject(bm); DeleteDC(dc);
}
static void paintAll() { for (auto& b : boxes) paint(*b); }

// ---- where the windows sit: just above the desktop, under everything else ----
static bool placing;
static void put(HWND h, HWND after) { placing = true; SetWindowPos(h, after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE); placing = false; }
static void stack() {
    HWND prog, def, list; if (!deskWindows(prog, def, list)) return; HWND up = prog; do up = GetWindow(up, GW_HWNDPREV); while (up && (boxBy(up) || !IsWindowVisible(up)));
    bool top = !up || GetWindowLong(up, GWL_EXSTYLE) & WS_EX_TOPMOST;         // Show Desktop lifts the desktop above every ordinary window
    for (int pass = 0; pass < 3; pass++) for (auto& b : boxes) if ((!b->id ? 0 : b->peek ? 2 : 1) == pass) { if (top) { put(b->h, HWND_TOPMOST); put(b->h, HWND_NOTOPMOST); } else put(b->h, up); }      // fences over loose icons, and an opened one over the rest
}
static bool isDesk(HWND h) { wchar_t c[40] = L""; if (h) GetClassName(GetAncestor(h, GA_ROOT), c, 40); return !wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW"); }
static void readFolder(Box& b); static void refold(DWORD older);
static void CALLBACK happened(HWINEVENTHOOK, DWORD e, HWND h, LONG obj, LONG, DWORD, DWORD) {
    if (obj != OBJID_WINDOW || !taken && !taking) return;
    if (e == EVENT_OBJECT_SHOW) { HWND a, b, l; if (deskWindows(a, b, l) && h == l) deskAgain(); return; }
    bool d = isDesk(h), was = desktopFront; desktopFront = d; if (d != was) deskClicks(hF, d && cfg.fenceDouble, d && (GetAsyncKeyState(VK_LBUTTON) & 0x8000)); if (d || was) { stack(); SetTimer(hF, T_STACK, 150, 0); SetTimer(hF, T_STACK2, 700, 0); SetTimer(hF, T_DESK, 400, 0); } if (d) refold(30000); if (d && !was && GetTickCount64() - wallAt > 5000) wallTake(); wchar_t c[40] = L""; GetClassName(h, c, 40); if (!d && wcsncmp(c, L"StormDockFence", 14) && wcscmp(c, L"StormDockMenu") && !sel.empty()) { sel.clear(); paintAll(); }
}

// ---- the desktop's icons, sorted into their fences ----
static bool likes(const Fence& f, const DeskItem& i) {
    if (!f.folder.empty()) return false; Str e = lower(PathFindExtension(i.path.c_str())); if (e == L".tmp" || e == L".crdownload" || e == L".part" || e == L".partial") return false;          // still arriving
    if (!f.match.empty() && i.path[0] != L':' && PathMatchSpecEx(PathFindFileName(i.path.c_str()), f.match.c_str(), PMSF_MULTIPLE) == S_OK) return true; return (f.rules & ~FK_REST & i.kind) != 0;
}
static bool sortNew() {            // new icons go by the fences' rules. One the user took out stays out
    std::set<Str> in; for (auto& f : cfg.fence) for (auto& p : f.items) in.insert(lower(p)); for (auto& l : cfg.loose) in.insert(lower(l.path)); bool any = false; ULONGLONG now = GetTickCount64(); waits.erase(std::remove_if(waits.begin(), waits.end(), [&](Wait& w) { return w.until < now; }), waits.end());
    for (auto& d : desk) {
        Str n = lower(PathFindFileName(d.second->i.path.c_str())); Fence* to = 0; int at = -1; for (size_t k = 0; k < waits.size(); k++) if (waits[k].name == n) { to = fenceBy(waits[k].fence); at = waits[k].at; waits.erase(waits.begin() + k); break; }
        if (to) { for (auto& f : cfg.fence) f.items.erase(std::remove_if(f.items.begin(), f.items.end(), [&](const Str& s) { return lower(s) == d.first; }), f.items.end()); cfg.loose.erase(std::remove_if(cfg.loose.begin(), cfg.loose.end(), [&](const LooseIcon& l) { return lower(l.path) == d.first; }), cfg.loose.end()); }
        else if (in.count(d.first)) continue; else { for (auto& f : cfg.fence) if (likes(f, d.second->i)) { to = &f; break; } if (!to) for (auto& f : cfg.fence) if (f.folder.empty() && f.rules & FK_REST && !(lower(PathFindExtension(d.first.c_str())) == L".crdownload" || lower(PathFindExtension(d.first.c_str())) == L".tmp")) { to = &f; break; } }
        if (to) { to->items.insert(at >= 0 && at <= (int)to->items.size() ? to->items.begin() + at : to->items.end(), d.second->i.path); any = true; }
    }
    return any;
}
static void order(std::vector<TileRef>& v, int how) {
    if (!how) return; std::stable_sort(v.begin(), v.end(), [how](const TileRef& a, const TileRef& b) { if (how == 3) return a->i.time > b->i.time; if (a->i.folder != b->i.folder) return a->i.folder; if (how == 2) { if (a->i.kind != b->i.kind) return a->i.kind < b->i.kind; int e = StrCmpI(PathFindExtension(a->i.path.c_str()), PathFindExtension(b->i.path.c_str())); if (e) return e < 0; } return StrCmpLogicalW(a->i.name.c_str(), b->i.name.c_str()) < 0; });
}
static void fill(Box& b, const Fence& f) {
    std::map<Str, TileRef> old; for (auto& t : b.t) old[t->key] = t; b.t.clear();
    if (f.folder.empty()) for (auto& p : f.items) { auto d = desk.find(lower(p)); if (d != desk.end()) b.t.push_back(d->second); }
    else for (auto& d : b.files) { Str k = lower(d.path); auto o = old.find(k); TileRef t = o != old.end() ? o->second : std::make_shared<Tile>(); if (t->i.time != d.time) t->asked = false; if (t->i.name != d.name) t->text.Reset(); t->i = d; t->key = k; t->desk = false; b.t.push_back(t); }
    order(b.t, f.folder.empty() ? f.sort : f.sort ? f.sort : 1); b.hot = b.hot < (int)b.t.size() ? b.hot : -1;
}
static void bury(Box* b) { if (b->reg) folderForget(b->reg); ShowWindow(b->h, SW_HIDE); graves.push_back(b->h); b->h = 0; if (graves.size() == 1) PostMessage(hF, WM_F_BURY, 0, 0); }         // later: this can be called from inside its own messages
static LRESULT CALLBACK boxProc(HWND, UINT, WPARAM, LPARAM); static void dropOn(HWND);
static Box* make(int id, const Str& loose) {
    auto b = std::make_unique<Box>(); b->id = id; b->loose = loose; b->h = CreateWindowEx(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"StormDockFence", L"StormDock Fence", WS_POPUP, 0, 0, 1, 1, 0, 0, hInst, 0); if (!b->h) return 0; dropOn(b->h); boxes.push_back(std::move(b)); return boxes.back().get();
}
static void placeFence(Box& b, const Fence& f) {
    Screen s; if (!pickScreen(f.screen, s)) return; RECT w = workOf(s.h); float k = b.k = scaleOf(s.h); b.screen = s.id; b.icon = cfg.fenceIcon; int cw = (int)(f.w * k + .5f), ch = (int)((rolled(b) ? titleH() : f.h) * k + .5f), full = (int)(f.h * k + .5f); cw = std::min<int>(cw, w.right - w.left); ch = std::min<int>(ch, w.bottom - w.top); full = std::min<int>(full, w.bottom - w.top);
    int x = s.rc.left + (int)lroundf(f.x * k), y = s.rc.top + (int)lroundf(f.y * k); x = std::max<int>(w.left, std::min<int>(x, w.right - cw)); y = std::max<int>(w.top, std::min<int>(y, w.bottom - (f.rolled && !b.peek ? ch : full))); b.rc = { x, y, x + cw, y + ch };      // on a smaller screen it's moved in, but keeps its own place for later
}
static void layoutAll() {
    if (!taken) return; for (size_t i = 0; i < boxes.size(); ) { Box* b = boxes[i].get(); if (b->id && !fenceBy(b->id)) { bury(b); boxes.erase(boxes.begin() + i); } else i++; }
    bool fresh = false; std::vector<RECT> busy; std::set<Str> in;
    for (auto& f : cfg.fence) { Box* b = boxOf(f.id); if (!b) { b = make(f.id, L""); fresh = true; if (!b) continue; } if (b->folder != f.folder) { if (b->reg) folderForget(b->reg); b->reg = 0; b->folder = f.folder; b->files.clear(); b->loaded = b->offline = b->gone = false; b->at = 0; b->scroll = 0; } if (!f.folder.empty() && !b->at) readFolder(*b); fill(*b, f); placeFence(*b, f); busy.push_back(b->rc); if (f.folder.empty()) for (auto& p : f.items) in.insert(lower(p)); }
    std::map<Str, LooseIcon*> put; for (auto& l : cfg.loose) put[lower(l.path)] = &l; std::vector<std::pair<TileRef, LooseIcon*>> v; for (int own = 1; own >= 0; own--) for (auto& d : desk) if (!in.count(d.first)) { auto p = put.find(d.first); if ((p != put.end()) == (own == 1)) v.push_back({ d.second, own ? p->second : 0 }); }
    for (size_t i = 0; i < boxes.size(); ) { Box* b = boxes[i].get(); if (!b->id && (!desk.count(b->loose) || in.count(b->loose))) { bury(b); boxes.erase(boxes.begin() + i); } else i++; }
    for (auto& e : v) {
        Box* b = 0; for (auto& k : boxes) if (!k->id && k->loose == e.first->key) b = k.get(); if (!b) { b = make(0, e.first->key); fresh = true; if (!b) continue; } b->t = { e.first }; b->icon = deskInfo.icon;
        POINT p = e.first->i.at; HMONITOR m = MonitorFromPoint({ p.x + 20, p.y + 20 }, MONITOR_DEFAULTTONEAREST); Screen s; if (e.second && pickScreen(e.second->screen, s)) { m = s.h; float k = scaleOf(m); p = { s.rc.left + (int)lroundf(e.second->x * k), s.rc.top + (int)lroundf(e.second->y * k) }; }
        float k = b->k = scaleOf(m); int cw = deskInfo.space.cx, ch = std::min<int>(deskInfo.space.cy, (int)((b->icon + 46) * k)), z = (int)lroundf(b->icon * k); RECT w = workOf(m), r{ p.x - (cw - z) / 2, p.y - (int)(4 * k), 0, 0 }; int x0 = r.left, y0 = r.top, sx = deskInfo.space.cx, sy = deskInfo.space.cy; long long best = -1; POINT to{ x0, y0 };
        auto clear = [&](int x, int y) { RECT q{ x, y, x + cw, y + ch }, o; if (q.left < w.left - cw / 3 || q.top < w.top - 8 || q.right > w.right + cw / 3 || q.bottom > w.bottom + 8) return false; InflateRect(&q, -3, -3); for (auto& u : busy) if (IntersectRect(&o, &q, &u)) return false; return true; };
        if (!clear(x0, y0)) for (int i = -(w.right - w.left) / sx - 1; i <= (w.right - w.left) / sx + 1; i++) for (int j = -(w.bottom - w.top) / sy - 1; j <= (w.bottom - w.top) / sy + 1; j++) { long long d = (long long)i * i * sx * sx + (long long)j * j * sy * sy; if ((best < 0 || d < best) && clear(x0 + i * sx, y0 + j * sy)) { best = d; to = { x0 + i * sx, y0 + j * sy }; } }       // the nearest free place when a fence is over it
        b->rc = { to.x, to.y, to.x + cw, to.y + ch }; busy.push_back(b->rc);
    }
    for (auto& b : boxes) { paint(*b); if (!hiddenAll) ShowWindow(b->h, SW_SHOWNA); } if (fresh) stack();
}
static void deskArrived(DeskList* p) {
    std::unique_ptr<DeskList> l(p); deskAsking = false; if (!l->ok) { if (++deskTries < 60) SetTimer(hF, T_RETRY, 1000, 0); else if (starting >= 0) { starting = -1; ask(startOwner, L"Fences Couldn't Be Turned On", L"Explorer isn't answering, so StormDock can't tell which icons are on the desktop. Nothing was changed.", { L"OK" }, true); } return; }
    deskTries = 0; deskInfo = *l; std::map<Str, TileRef> now; for (auto& i : l->v) { Str k = lower(i.path); auto o = desk.find(k); TileRef t = o != desk.end() ? o->second : std::make_shared<Tile>(); if (t->i.time != i.time) t->asked = false; if (t->i.name != i.name) t->text.Reset(); t->i = i; t->key = k; now[k] = t; } desk.swap(now); deskKnown = true;
    void started(); if (saveIcons) { saveIcons = false; Str e; bool ok = deskSaveIcons(*l, e); ask(startOwner, ok ? L"Icon Positions Saved" : L"The Icon Positions Couldn't Be Saved", ok ? std::to_wstring(l->v.size()) + L" desktop icons are in the list. Put Icons Back brings Explorer's own layout back to it." : e, { L"OK" }, !ok); }
    if (starting >= 0) { started(); return; } if (cfg.fences && taken) { if (sortNew()) changed(); else layoutAll(); } if (deskDirty) { deskDirty = false; SetTimer(hF, T_DESK, 400, 0); }
}
static void askDesk() { if (deskAsking) { deskDirty = true; return; } deskAsking = true; deskRead(hF); }

// ---- folders ----
static void readFolder(Box& b) { if (b.loading) { b.again = true; return; } auto* f = fenceBy(b.id); if (!f || f->folder.empty()) return; b.loading = true; b.at = GetTickCount64(); folderRead(b.id, f->folder, b.reg, hF); }
static void refold(DWORD older) { for (auto& b : boxes) if (b->id && (b->offline || b->gone) && GetTickCount64() - b->at > older) readFolder(*b); }
static void folderArrived(FolderList* p) {
    std::unique_ptr<FolderList> l(p); Box* b = boxOf(l->id); auto* f = fenceBy(l->id); if (!b || !f || f->folder != l->folder) { if (l->reg && (!b || b->reg != l->reg)) folderForget(l->reg); if (b) { b->loading = false; if (f && !f->folder.empty()) readFolder(*b); } return; }
    b->loading = false; b->reg = l->reg; bool was = b->offline; b->offline = l->offline; b->gone = !l->ok && !l->offline; b->loaded = true; b->more = l->more; if (l->offline && b->reg) { folderForget(b->reg); b->reg = 0; } if (l->ok) b->files = l->v; else if (b->gone) b->files.clear(); if (l->ok && was) for (auto& t : b->t) t->asked = false; fill(*b, *f); for (auto& t : b->t) if (t->offline != b->offline && !netHost(expand(f->folder)).empty()) { t->offline = b->offline; t->text.Reset(); } paint(*b); if (b->again) { b->again = false; readFolder(*b); }
}

// ---- opening ----
static TileRef tileBy(const Str& key) { auto d = desk.find(key); if (d != desk.end()) return d->second; for (auto& b : boxes) for (auto& t : b->t) if (t->key == key) return t; return 0; }
static void openTile(const TileRef& t, bool admin) {
    AllowSetForegroundWindow(ASFW_ANY); Item i; i.target = t->i.path.find(L"::") == 0 ? L"shell:" + t->i.path : t->i.path; if (t->host.empty() || !netHost(t->i.path).empty()) { launch(i, admin); return; } Str far_ = L"\\\\" + t->host + L"\\"; background([i, admin, far_] { if (reachable(far_)) launch(i, admin); });     // a shortcut here to somewhere on another PC
}
static void openAll(bool admin) { std::vector<TileRef> v; for (auto& k : sel) if (auto t = tileBy(k)) v.push_back(t); if (v.size() > 10 && ask(0, L"Open " + std::to_wstring(v.size()) + L" Things?", L"They will all open at once.", { L"Open Them", L"Cancel" }) != 0) return; for (auto& t : v) openTile(t, admin); }

// ---- changing what is where ----
static bool same(const Str& a, const Str& b) { return !_wcsicmp(a.c_str(), b.c_str()); }
static int unlist(const std::vector<Str>& p, int fence, int at) {      // out of every fence; returns where at ends up
    for (auto& f : cfg.fence) for (size_t i = 0; i < f.items.size(); ) { bool hit = false; for (auto& q : p) if (same(q, f.items[i])) hit = true; if (hit) { f.items.erase(f.items.begin() + i); if (f.id == fence && (int)i < at) at--; } else i++; }
    cfg.loose.erase(std::remove_if(cfg.loose.begin(), cfg.loose.end(), [&](const LooseIcon& l) { for (auto& q : p) if (same(q, l.path)) return true; return false; }), cfg.loose.end()); return at;
}
static void intoFence(const std::vector<Str>& p, int fence, int tile) {
    Fence* f = fenceBy(fence); Box* b = boxOf(fence); if (!f || !f->folder.empty() || p.empty()) return; int at = (int)f->items.size(); if (b && tile >= 0 && tile < (int)b->t.size()) for (size_t i = 0; i < f->items.size(); i++) if (same(f->items[i], b->t[tile]->i.path)) at = (int)i;
    at = unlist(p, fence, at); f->items.insert(f->items.begin() + std::min(at, (int)f->items.size()), p.begin(), p.end()); keep();
}
static void outOfFence(const std::vector<Str>& p, const POINT* at) {
    unlist(p, 0, 0); int n = 0; for (auto& q : p) {
        auto t = tileBy(lower(q)); LooseIcon l; l.path = q; POINT c = at ? *at : t ? t->i.at : POINT{ 100, 100 }; HMONITOR m = MonitorFromPoint(c, MONITOR_DEFAULTTONEAREST); float k = scaleOf(m); int z = (int)(deskInfo.icon * k); if (at) { c.x += n * deskInfo.space.cx - z / 2; c.y -= z / 2; }
        if (at && deskInfo.grid && !deskInfo.v.empty()) { POINT o = deskInfo.v[0].at; auto sn = [](int v, int o, int s) { return o + (int)floor((v - o) / (double)s + .5) * s; }; c = { sn(c.x, o.x, deskInfo.space.cx), sn(c.y, o.y, deskInfo.space.cy) }; }          // the same grid as Explorer's Align To Grid
        for (auto& s : screens()) if (s.h == m) { l.screen = s.id; l.x = (int)lroundf((c.x - s.rc.left) / k); l.y = (int)lroundf((c.y - s.rc.top) / k); } cfg.loose.push_back(l); n++;
    } keep();
}

// ---- dropping ----
struct FenceDrop : IDropTarget {
    LONG refs = 1; HWND h; bool can = false, ours = false, far_ = false; DWORD keys = 0; std::vector<Str> files; ComPtr<IDropTargetHelper> pic; FenceDrop(HWND w) : h(w) { CoCreateInstance(CLSID_DragDropHelper, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&pic)); }
    STDMETHODIMP QueryInterface(REFIID r, void** p) { if (r == IID_IUnknown || r == IID_IDropTarget) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; }
    STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&refs); } STDMETHODIMP_(ULONG) Release() { LONG n = InterlockedDecrement(&refs); if (!n) delete this; return n; }
    bool sorting(Box& b) { return ours && dragDesk && holdsDesk(b); }         // only which fence it is in: no file is touched
    int what(Box& b, DWORD k, DWORD allowed) {
        bool web = !files.empty() && files[0].find(L"://") != Str::npos; if (web) return FW_LINK; if (cfg.fenceDrop == DROP_COPY) return FW_COPY; if (cfg.fenceDrop == DROP_LINK) return FW_LINK; if ((k & (MK_CONTROL | MK_SHIFT)) == (MK_CONTROL | MK_SHIFT) || k & MK_ALT) return FW_LINK; if (k & MK_CONTROL) return FW_COPY; if (k & MK_SHIFT) return FW_MOVE; Str to = folderOf(b); (void)allowed; return !files.empty() && PathIsSameRoot(files[0].c_str(), to.c_str()) ? FW_MOVE : FW_COPY;
    }
    static Str folderOf(Box& b) { auto* f = fenceBy(b.id); if (f && !f->folder.empty()) return expand(f->folder); PWSTR p = 0; Str r; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, 0, &p))) r = p; CoTaskMemFree(p); return r; }
    DWORD over(DWORD k, POINTL q, DWORD allowed) {
        Box* b = boxBy(h); if (!b || !can) return DROPEFFECT_NONE; POINT p{ q.x - b->rc.left, q.y - b->rc.top }; auto* f = fenceBy(b->id); if (f && f->rolled && !b->peek) { b->peek = true; placeFence(*b, *f); paint(*b); SetTimer(h, 2, 600, 0); } keys = k; Grid g = gridOf(*b); int d = -1;
        if (b->id && sorting(*b) && !(f && f->sort)) { int c = std::min(g.cols, std::max(0, (int)((p.x - g.x0) / g.cw + .5f))), r = std::max(0, (int)((p.y - g.y0 + b->scroll) / g.ch)); d = std::min((int)b->t.size(), r * g.cols + c); } if (b->id) { float s = b->scroll; if (p.y < g.y0 + 14 * b->k) s -= 6 * b->k; else if (p.y > g.y0 + g.view - 14 * b->k) s += 6 * b->k; s = std::min(scrollMost(*b), std::max(0.f, s)); if (s != b->scroll) { b->scroll = s; b->drop = -2; } } if (d != b->drop) { b->drop = d; paint(*b); }
        if (sorting(*b)) return allowed & DROPEFFECT_MOVE ? DROPEFFECT_MOVE : DROPEFFECT_COPY; int w = what(*b, k, allowed); DWORD e = w == FW_MOVE ? DROPEFFECT_MOVE : w == FW_COPY ? DROPEFFECT_COPY : DROPEFFECT_LINK; return allowed & e ? e : allowed & DROPEFFECT_COPY ? DROPEFFECT_COPY : allowed & DROPEFFECT_LINK;
    }
    STDMETHODIMP DragEnter(IDataObject* o, DWORD k, POINTL p, DWORD* e) {
        ours = !drag.empty(); files = ours ? drag : std::vector<Str>(); static UINT url = RegisterClipboardFormat(CFSTR_INETURLW); FORMATETC a{ CF_HDROP, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }, u{ (CLIPFORMAT)url, 0, DVASPECT_CONTENT, -1, TYMED_HGLOBAL }; can = ours || o->QueryGetData(&a) == S_OK || o->QueryGetData(&u) == S_OK; if (can && !ours) files = dropped(o);
        *e = over(k, p, *e); POINT q{ p.x, p.y }; if (pic) pic->DragEnter(h, o, &q, *e); return S_OK;
    }
    STDMETHODIMP DragOver(DWORD k, POINTL p, DWORD* e) { *e = over(k, p, *e); POINT q{ p.x, p.y }; if (pic) pic->DragOver(&q, *e); return S_OK; }
    void end() { if (Box* b = boxBy(h)) if (b->drop != -1) { b->drop = -1; paint(*b); } }
    STDMETHODIMP DragLeave() { if (pic) pic->DragLeave(); end(); return S_OK; }
    STDMETHODIMP Drop(IDataObject* o, DWORD k, POINTL q, DWORD* e) {
        DWORD fx = over(k ? k : keys, q, *e); POINT at{ q.x, q.y }; if (pic) pic->Drop(o, &at, fx); Box* b = boxBy(h); int tile = b ? b->drop : -1; end(); *e = DROPEFFECT_NONE; if (!b || !fx) return S_OK; int id = b->id;
        if (sorting(*b)) { auto v = drag; if (id) intoFence(v, id, tile); else outOfFence(v, &at); return S_OK; }          // onto a loose icon: beside it
        std::vector<Str> v; for (auto& f : files) if (f.find(L"://") != Str::npos || f.size() > 2 && (f[1] == L':' || f[0] == L'\\')) v.push_back(f); Str to = folderOf(*b); int w = what(*b, k ? k : keys, *e); if (v.empty() || to.empty()) return S_OK;
        auto parent = [](Str s) { size_t c = s.rfind(L'\\'); return c == Str::npos ? Str() : s.substr(0, c); }; Str dir = to; if (dir.back() == L'\\') dir.pop_back(); bool here = true, desk_ = id && holdsDesk(*b); for (auto& f : v) if (!same(parent(f), dir) && !(desk_ && desk.count(lower(f)))) here = false;
        if (here) { if (desk_) intoFence(v, id, tile); return S_OK; }        // already in this folder
        if (cfg.fenceDrop == DROP_ASK && v[0].find(L"://") == Str::npos) {
            HMENU m = CreatePopupMenu(); Str n = v.size() == 1 ? Str(PathFindFileName(v[0].c_str())) : std::to_wstring(v.size()) + L" Items"; AppendMenu(m, MF_GRAYED, 0, (n + L"  \u2192  " + PathFindFileName(dir.c_str())).c_str()); AppendMenu(m, MF_SEPARATOR, 0, 0); AppendMenu(m, 0, FW_MOVE, L"&Move Here"); AppendMenu(m, 0, FW_COPY, L"&Copy Here"); AppendMenu(m, 0, FW_LINK, L"Make A &Shortcut Here"); AppendMenu(m, MF_SEPARATOR, 0, 0); AppendMenu(m, 0, 9, L"Cancel");
            SetForegroundWindow(hF); w = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, at.x, at.y, 0, hF, 0); DestroyMenu(m); if (!w || w == 9) return S_OK;
        }
        wchar_t tmp[MAX_PATH]; GetTempPath(MAX_PATH, tmp); bool brief = false; for (auto& f : v) if (!_wcsnicmp(f.c_str(), tmp, wcslen(tmp))) brief = true;       // unpacked just for this by a zip program, which deletes it as soon as this returns
        if (brief && w == FW_LINK) w = FW_COPY;          // a shortcut to it would lead nowhere
        b = boxBy(h); if (id && b && holdsDesk(*b) && w != FW_LINK) for (auto& f : v) waits.push_back({ lower(PathFindFileName(f.c_str())), id, tile, GetTickCount64() + 600000 }); else if (id && b && holdsDesk(*b)) for (auto& f : v) waits.push_back({ lower(Str(PathFindFileName(f.c_str())) + L" - Shortcut.lnk"), id, tile, GetTickCount64() + 60000 });
        fileWork(w, v, to, brief); *e = w == FW_COPY ? DROPEFFECT_COPY : w == FW_LINK ? DROPEFFECT_LINK : DROPEFFECT_NONE; return S_OK;       // a move is done here, so the other program mustn't delete anything
    }
};
static void dropOn(HWND h) { ComPtr<IDropTarget> d; d.Attach(new FenceDrop(h)); RegisterDragDrop(h, d.Get()); }

struct DragOut : IDropSource {
    LONG refs = 1; STDMETHODIMP QueryInterface(REFIID r, void** p) { if (r == IID_IUnknown || r == IID_IDropSource) { *p = this; AddRef(); return S_OK; } *p = 0; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() { return InterlockedIncrement(&refs); } STDMETHODIMP_(ULONG) Release() { LONG n = InterlockedDecrement(&refs); if (!n) delete this; return n; }
    STDMETHODIMP QueryContinueDrag(BOOL esc, DWORD k) { if (esc || k & MK_RBUTTON) return DRAGDROP_S_CANCEL; if (k & MK_LBUTTON) return S_OK; GetCursorPos(&dragEndAt); if (dragDesk && isDesk(WindowFromPoint(dragEndAt))) { dragBare = true; return DRAGDROP_S_CANCEL; } return DRAGDROP_S_DROP; }     // a desktop icon let go on the bare desktop only moves on screen
    STDMETHODIMP GiveFeedback(DWORD) { return DRAGDROP_S_USEDEFAULTCURSORS; }
};
static void dragStart(HWND h, int from) {
    Box* b = boxBy(h); if (!b) return; drag.clear(); std::vector<PIDLIST_ABSOLUTE> id; dragDesk = true; dragFrom = b->id; if (from >= 0 && from < (int)b->t.size() && !sel.count(b->t[from]->key)) sel = { b->t[from]->key }; std::vector<TileRef> v; for (auto& k : sel) if (auto t = tileBy(k)) v.push_back(t); bool d = holdsDesk(*b);
    for (auto& k : b->t) if (sel.count(k->key)) drag.push_back(k->i.path); for (auto& t : v) if (t->desk == d) { bool in = false; for (auto& p : drag) if (same(p, t->i.path)) in = true; if (!in) drag.push_back(t->i.path); } dragDesk = d;
    for (auto& p : drag) { PIDLIST_ABSOLUTE q = 0; if (!netHost(p).empty()) q = SHSimpleIDListFromPath(p.c_str()); else SHParseDisplayName(p.c_str(), 0, &q, 0, 0); if (q) id.push_back(q); }
    ComPtr<IShellItemArray> a; ComPtr<IDataObject> o; if (!id.empty() && SUCCEEDED(SHCreateShellItemArrayFromIDLists((UINT)id.size(), (PCIDLIST_ABSOLUTE_ARRAY)id.data(), &a))) a->BindToHandler(0, BHID_DataObject, IID_PPV_ARGS(&o)); for (auto p : id) ILFree(p);
    if (o) { b->hot = -1; paint(*b); ComPtr<IDropSource> s; s.Attach(new DragOut); DWORD e = 0; dragBare = false; SetTimer(hMain, 99, 15, 0); SHDoDragDrop(h, o.Get(), s.Get(), DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &e); KillTimer(hMain, 99); }       // the timer keeps the dock moving meanwhile
    auto p = drag; drag.clear(); if (dragBare) { dragBare = false; outOfFence(p, &dragEndAt); }
}

// ---- menus ----
static HMENU sub(HMENU m, const wchar_t* t) { HMENU s = CreatePopupMenu(); AppendMenu(m, MF_POPUP, (UINT_PTR)s, t); return s; }
static void put(HMENU m, UINT id, const Str& t, bool tick = false, bool on = true) { AppendMenu(m, MF_STRING | (tick ? MF_CHECKED : 0) | (on ? 0 : MF_GRAYED), id, t.c_str()); }
static int popup(HMENU m, POINT p) { SetForegroundWindow(hF); SetTimer(hMain, 99, 15, 0); int c = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, hF, 0); KillTimer(hMain, 99); PostMessage(hF, WM_NULL, 0, 0); DestroyMenu(m); return c; }
static void newFence(const Str& folder) {
    Fence f; f.id = nextId(); f.folder = folder; Screen s; POINT c; GetCursorPos(&c); auto v = screens(); if (v.empty()) return; s = v[0]; for (auto& k : v) if (k.primary) s = k; for (auto& k : v) if (PtInRect(&k.rc, c)) s = k; f.screen = s.id; RECT w = workOf(s.h); float k = scaleOf(s.h); f.title = L"New Fence"; if (!folder.empty()) { const wchar_t* n = PathFindFileName(folder.c_str()); f.title = n; while (!f.title.empty() && f.title.back() == L'\\') f.title.pop_back(); }
    int fw = (int)(f.w * k), fh = (int)(f.h * k), st = (int)(20 * k); RECT best{ w.left + st, w.top + st, 0, 0 }; bool got = false; for (int y = w.top + st; !got && y + fh < w.bottom; y += st) for (int x = w.left + st; !got && x + fw < w.right; x += st) { RECT r{ x, y, x + fw, y + fh }, o; got = true; for (auto& b : boxes) if (b->id && IntersectRect(&o, &r, &b->rc)) { got = false; break; } if (got) best = r; }
    f.x = (int)((best.left - s.rc.left) / k); f.y = (int)((best.top - s.rc.top) / k); if (folder.empty() && !askName(0, L"New Fence", L"What should it be called?", f.title)) return; cfg.fence.push_back(f); keep();
}
static void rename(int id) { auto* f = fenceBy(id); if (!f) return; Str t = f->title; if (askName(0, L"Rename Fence", L"The name along the top of the fence.", t) && (f = fenceBy(id)) != 0) { f->title = t; keep(); } }
static void removeFence(int id) { for (size_t i = 0; i < cfg.fence.size(); i++) if (cfg.fence[i].id == id) { Str t = cfg.fence[i].title; bool fo = !cfg.fence[i].folder.empty(); cfg.fence.erase(cfg.fence.begin() + i); trayNote(L"Fence Removed", (t.empty() ? Str(L"The fence") : L"\u201C" + t + L"\u201D") + (fo ? L" was removed. The folder and its files haven't been touched." : L" was removed. Its icons are back on the desktop, or in a fence that takes their kind, and no files were touched.") + L" Undo Last Change brings it back.", 6); if (deskKnown) sortNew(); keep(); return; } }
static const struct { int k; const wchar_t* n; } KINDS[] = { { FK_APPS, L"Programs" }, { FK_FOLDERS, L"Folders" }, { FK_DOCS, L"Documents" }, { FK_PICTURES, L"Pictures" }, { FK_VIDEOS, L"Videos" }, { FK_MUSIC, L"Music" }, { FK_ARCHIVES, L"Archives And Installers" }, { FK_LINKS, L"Web Links" }, { FK_REST, L"Everything Else" } };
static void undoNow() { if (undoLast()) { changed(); dockReloadIcons(); binChanged(); } }
static void toggleAll() { hiddenAll = !hiddenAll; for (auto& b : boxes) ShowWindow(b->h, hiddenAll ? SW_HIDE : SW_SHOWNA); if (!hiddenAll) stack(); uiRefresh(); }
static void roll(int id) { auto* f = fenceBy(id); if (!f) return; f->rolled = !f->rolled; if (Box* b = boxOf(id)) b->peek = false; keep(); }
static Str menuText(Str s) { for (size_t i = 0; (i = s.find(L'&', i)) != Str::npos; i += 2) s.insert(i, 1, L'&'); return s; }
static void fenceMenu(int id, POINT p) {
    auto* f = fenceBy(id); if (!f) return; HMENU m = CreatePopupMenu(); bool fo = !f->folder.empty(); put(m, 1, L"Rename Fence\u2026"); put(m, 2, f->rolled ? L"Roll Down" : L"Roll Up"); if (fo) { put(m, 3, L"Open Folder"); put(m, 4, L"Choose Another Folder\u2026"); }
    HMENU c = sub(m, L"Colour"); HMENU th = sub(m, L"Theme"); put(th, 100, L"As Set For All Fences", f->theme < 0); AppendMenu(th, MF_SEPARATOR, 0, 0); for (int i = 0; i < glassThemeCount; i++) if (glassThemes[i].group != 3) put(th, 101 + i, glassThemes[i].name, f->theme == glassThemes[i].id); { HMENU wi = sub(th, L"Windows"); for (int i = 0; i < glassThemeCount; i++) if (glassThemes[i].group == 3) put(wi, 101 + i, glassThemes[i].name, f->theme == glassThemes[i].id); } if (!cfg.themes.empty()) AppendMenu(th, MF_SEPARATOR, 0, 0); for (int i = 0; i < (int)cfg.themes.size() && i < 100; i++) put(th, 200 + i, menuText(cfg.themes[i].name), f->theme == cfg.themes[i].id); put(c, 10, L"Match The Theme", f->colour == -1); put(c, 12, L"Windows\u2019 Accent Colour", f->colour == -2); put(c, 11, L"Choose A Colour\u2026", f->colour >= 0); HMENU t = sub(m, L"Transparency"); put(t, 26, L"Match The Theme", f->opacity < 0); for (int i = 0; i <= 5; i++) { int see = i * 20 - (i == 5 ? 5 : 0); put(t, 20 + i, i ? std::to_wstring(see) + L"%" : L"Solid", f->opacity >= 0 && abs(100 - see - f->opacity) < 9); }
    HMENU s = sub(m, L"Sort Icons By"); if (!fo) put(s, 30, L"Your Own Order", !f->sort); put(s, 31, L"Name", f->sort == 1 || fo && !f->sort); put(s, 32, L"Type", f->sort == 2); put(s, 33, L"Newest First", f->sort == 3);
    if (!fo) { HMENU r = sub(m, L"New Icons That Go Here"); for (int i = 0; i < 9; i++) put(r, 40 + i, KINDS[i].n, (f->rules & KINDS[i].k) != 0); AppendMenu(r, MF_SEPARATOR, 0, 0); put(r, 50, f->match.empty() ? Str(L"Names Like\u2026") : L"Names Like " + f->match + L"\u2026", !f->match.empty()); }
    AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, FC_NEW, L"New Fence\u2026"); put(m, FC_FOLDER, L"New Folder Fence\u2026"); put(m, 5, L"Lock Fences", cfg.fenceLock); put(m, FC_HIDE, L"Hide Fences And Icons"); put(m, 6, L"Undo Last Change", false, undoAvailable()); put(m, FC_SETTINGS, L"Fence Settings\u2026"); AppendMenu(m, MF_SEPARATOR, 0, 0); put(m, 7, L"Remove This Fence"); int q = popup(m, p); if (!q || !(f = fenceBy(id))) return;
    if (q == 1) rename(id); else if (q == 2) roll(id); else if (q == 3) { Item i; i.target = f->folder; launch(i, false); } else if (q == 4) { auto v = pickFiles(0, L"Choose A Folder To Show", true, false); if (!v.empty() && (f = fenceBy(id)) != 0) { if (f->title == PathFindFileName(f->folder.c_str())) f->title = PathFindFileName(v[0].c_str()); f->folder = v[0]; keep(); } } else if (q == 5) { cfg.fenceLock = !cfg.fenceLock; keep(); } else if (q == 6) undoNow(); else if (q == 7) removeFence(id); else if (q == 10) { f->colour = -1; keep(); } else if (q == 12) { f->colour = -2; keep(); }
    else if (q == 11) { static COLORREF cust[16]; int v = f->colour < 0 ? 0x3A6EA5 : f->colour; CHOOSECOLOR cc{ sizeof cc, hF }; cc.rgbResult = RGB(v >> 16 & 255, v >> 8 & 255, v & 255); cc.lpCustColors = cust; cc.Flags = CC_FULLOPEN | CC_RGBINIT; if (ChooseColor(&cc) && (f = fenceBy(id)) != 0) { f->colour = GetRValue(cc.rgbResult) << 16 | GetGValue(cc.rgbResult) << 8 | GetBValue(cc.rgbResult); keep(); } }
    else if (q == 100) { f->theme = -1; keep(); } else if (q > 100 && q <= 100 + glassThemeCount) { f->theme = glassThemes[q - 101].id; f->colour = f->opacity = -1; keep(); } else if (q >= 200 && q < 200 + (int)cfg.themes.size()) { f->theme = cfg.themes[q - 200].id; f->colour = f->opacity = -1; keep(); } else if (q == 26) { f->opacity = -1; keep(); } else if (q >= 20 && q <= 25) { f->opacity = q == 25 ? 5 : 100 - (q - 20) * 20; keep(); } else if (q >= 30 && q <= 33) { f->sort = q - 30; keep(); } else if (q >= 40 && q < 49) { f->rules ^= KINDS[q - 40].k; if (deskKnown) sortNew(); keep(); }
    else if (q == 50) { Str v = f->match.empty() ? L"*.pdf" : f->match; if (askName(0, L"Names Like", L"* stands for anything. Put ; between several, such as *.pdf;Invoice*. To stop using it, enter none.", v) && (f = fenceBy(id)) != 0) { f->match = same(v, L"none") ? L"" : v; if (deskKnown) sortNew(); keep(); } } else fencesCommand(q);
}
static void tileMenu(Box& b, int n, POINT p) {
    Str k = b.t[n]->key; if (!sel.count(k)) sel = { k }; paintAll(); menuFor.clear(); menuFrom = b.id; bool d = holdsDesk(b); for (auto& s : sel) if (auto t = tileBy(s)) if (t->desk == d) { if (!d) { bool in = false; for (auto& q : b.t) if (q == t) in = true; if (!in) continue; } menuFor.push_back(t->i.path); }
    if (!d && b.offline) { openTile(b.t[n], false); return; } std::vector<std::pair<int, Str>> to; if (d) for (auto& f : cfg.fence) if (f.folder.empty() && f.id != b.id && f.id < 3000) to.push_back({ f.id, f.title.empty() ? L"Unnamed Fence" : f.title }); openShellMenu(hF, p, menuFor, d, d && b.id, to, GetKeyState(VK_SHIFT) < 0);
}
static void renameTile(const Str& path) {
    auto t = tileBy(lower(path)); if (!t || path.find(L"::") == 0) return; Str file = PathFindFileName(path.c_str()), v = t->i.name, ext = PathFindExtension(file.c_str()); bool cut = v != file && v + ext == file; if (!cut) v = file; Str was = v; if (!askName(0, L"Rename", cut ? L"This renames the file itself. Its ending (" + ext + L") stays the same." : L"This renames the file itself.", v) || v == was) return; if (v.find_first_of(L"\\/:*?\"<>|") != Str::npos) { ask(0, L"That Name Can't Be Used", L"A file's name can't have any of these in it: \\ / : * ? \" < > |", { L"OK" }, true); return; } fileRename(path, cut ? v + ext : v);
}
static void menuSaid(int c) { auto v = menuFor; if (v.empty()) return; if (c == MC_RENAME) renameTile(v[0]); else if (c == MC_OUT) outOfFence(v, 0); else if (c >= MC_FENCE) intoFence(v, c - MC_FENCE, -1); }

// ---- mouse and keyboard ----
static int edgeAt(const Box& b, POINT p) { if (!b.id || cfg.fenceLock) return 0; int w = b.rc.right - b.rc.left, h = b.rc.bottom - b.rc.top, e = (int)(6 * b.k), r = 0; if (p.x < e) r |= 1; else if (p.x >= w - e) r |= 4; if (!rolled(b)) { if (p.y < e / 2 + 1) r |= 2; else if (p.y >= h - e) r |= 8; if (r & 8 && p.x > w - 3 * e) r |= 4; if (r & 8 && p.x < 3 * e) r |= 1; } return r; }
static bool overChevron(const Box& b, POINT p) { return p.y < titleH() * b.k && p.x > b.rc.right - b.rc.left - 30 * b.k && b.id; }
static bool overThumb(const Box& b, POINT p) { return b.id && !rolled(b) && scrollMost(b) > 0 && p.y > titleH() * b.k && p.x > b.rc.right - b.rc.left - 9 * b.k; }
static void snap(Box& b, RECT& r, int how) {        // to the screen and to other fences, unless Shift is down
    if (GetKeyState(VK_SHIFT) < 0) return; int near_ = (int)(9 * b.k), gap = (int)(8 * b.k), w = r.right - r.left, h = r.bottom - r.top; std::vector<int> X, Y; RECT s = workOf(MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST)); std::vector<int> L{ s.left, s.left + gap }, R{ s.right, s.right - gap }, T{ s.top, s.top + gap }, B{ s.bottom, s.bottom - gap };
    for (auto& o : boxes) if (o->id && o.get() != &b) { auto& q = o->rc; if (q.top < r.bottom + 60 && q.bottom > r.top - 60) { L.push_back(q.left); L.push_back(q.right + gap); R.push_back(q.right); R.push_back(q.left - gap); } if (q.left < r.right + 60 && q.right > r.left - 60) { T.push_back(q.top); T.push_back(q.bottom + gap); B.push_back(q.bottom); B.push_back(q.top - gap); } }
    auto close = [&](const std::vector<int>& v, int at, int& d) { bool y = false; for (int k : v) if (abs(k - at) <= near_ && (!y || abs(k - at) < abs(d))) { d = k - at; y = true; } return y; }; int d = 0;
    if (how == M_MOVE) { if (close(L, r.left, d) || close(R, r.right, d)) { r.left += d; r.right = r.left + w; } if (close(T, r.top, d) || close(B, r.bottom, d)) { r.top += d; r.bottom = r.top + h; } return; } if (how & 1 && close(L, r.left, d)) r.left += d; if (how & 4 && close(R, r.right, d)) r.right += d; if (how & 2 && close(T, r.top, d)) r.top += d; if (how & 8 && close(B, r.bottom, d)) r.bottom += d;
}
static void savePlace(Box& b, bool size) {
    auto* f = fenceBy(b.id); if (!f) return; HMONITOR m = MonitorFromRect(&b.rc, MONITOR_DEFAULTTONEAREST); float k = scaleOf(m); for (auto& s : screens()) if (s.h == m) { f->screen = s.id; f->x = (int)lroundf((b.rc.left - s.rc.left) / k); f->y = (int)lroundf((b.rc.top - s.rc.top) / k); } if (size) { f->w = (int)lroundf((b.rc.right - b.rc.left) / b.k); if (!f->rolled) f->h = (int)lroundf((b.rc.bottom - b.rc.top) / b.k); } keep();
}
static void showTile(Box& b, int n) { Grid g = gridOf(b); auto r = tileAt(b, g, n); if (r.top < g.y0) b.scroll -= g.y0 - r.top; else if (r.bottom > g.y0 + g.view) b.scroll += r.bottom - g.y0 - g.view; }
static void key(Box& b, WPARAM w) {
    int now = -1; for (int i = 0; i < (int)b.t.size(); i++) if (sel.count(b.t[i]->key)) { now = i; break; } std::vector<Str> p; for (auto& s : sel) if (auto t = tileBy(s)) if (t->i.path.find(L"::") != 0) p.push_back(t->i.path); bool ctrl = GetKeyState(VK_CONTROL) < 0, shift = GetKeyState(VK_SHIFT) < 0;
    if (w == VK_RETURN) openAll(ctrl && shift); else if (w == VK_F2 && p.size() == 1) renameTile(p[0]); else if (w == VK_DELETE && !p.empty()) fileRecycle(p); else if (w == VK_ESCAPE) { sel.clear(); paintAll(); } else if (w == 'A' && ctrl) { sel.clear(); for (auto& t : b.t) sel.insert(t->key); paintAll(); } else if (w == 'Z' && ctrl) undoNow(); else if (w == VK_F5) { iconGen++; b.at = 0; readFolder(b); askDesk(); paintAll(); }
    else if (!b.t.empty() && (w == VK_LEFT || w == VK_RIGHT || w == VK_UP || w == VK_DOWN || w == VK_HOME || w == VK_END) && b.id) { int c = gridOf(b).cols, n = now < 0 ? 0 : w == VK_LEFT ? now - 1 : w == VK_RIGHT ? now + 1 : w == VK_UP ? now - c : w == VK_DOWN ? now + c : w == VK_HOME ? 0 : (int)b.t.size() - 1; n = std::max(0, std::min((int)b.t.size() - 1, n)); sel = { b.t[n]->key }; showTile(b, n); paintAll(); }
}
static LRESULT CALLBACK boxProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    Box* b = boxBy(h); if (!b) return DefWindowProc(h, m, w, l); POINT p{ GET_X_LPARAM(l), GET_Y_LPARAM(l) }; int e = b->id ? EDGE : 0; p.x -= e; p.y -= e;
    switch (m) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_WINDOWPOSCHANGING: if (!placing) ((WINDOWPOS*)l)->flags |= SWP_NOZORDER; return 0;          // being in front of the keyboard never puts it over other windows
    case WM_SETCURSOR: { POINT c; GetCursorPos(&c); c.x -= b->rc.left; c.y -= b->rc.top; int g = hold.h == h ? hold.how & 15 : edgeAt(*b, c); SetCursor(LoadCursor(0, g == 5 || g == 10 ? IDC_ARROW : g == 3 || g == 12 ? IDC_SIZENWSE : g == 6 || g == 9 ? IDC_SIZENESW : g & 5 ? IDC_SIZEWE : g & 10 ? IDC_SIZENS : IDC_ARROW)); return TRUE; }
    case WM_MOUSEMOVE: {
        if (!b->inside) { b->inside = true; TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); auto* f = fenceBy(b->id); if (f && f->rolled && !b->peek && cfg.fencePeek) SetTimer(h, 1, 350, 0); KillTimer(h, 2); if ((b->offline || b->gone) && GetTickCount64() - b->at > 10000) readFolder(*b); paint(*b); }
        if (hold.h == h && hold.how) {
            POINT c; GetCursorPos(&c); if (testMode) { c = { p.x + b->rc.left, p.y + b->rc.top }; } int dx = c.x - hold.at.x, dy = c.y - hold.at.y; if (!hold.moved && abs(dx) < 5 * b->k && abs(dy) < 5 * b->k) return 0; hold.moved = true;
            if (hold.how == M_TILE) { int n = hold.tile; hold = {}; ReleaseCapture(); dragStart(h, n); return 0; } if (hold.how == M_THUMB) { Grid g = gridOf(*b); float th = std::max(24 * b->k, g.view * g.view / g.total); b->scroll = std::min(scrollMost(*b), std::max(0.f, hold.scroll + dy * (g.total - g.view) / std::max(1.f, g.view - th))); paint(*b); return 0; }
            RECT r = hold.rc; int mw = (int)(110 * b->k), mh = (int)((titleH() + 60) * b->k); if (hold.how == M_MOVE) OffsetRect(&r, dx, dy); else { if (hold.how & 1) r.left = std::min<int>(r.right - mw, r.left + dx); if (hold.how & 4) r.right = std::max<int>(r.left + mw, r.right + dx); if (hold.how & 2) r.top = std::min<int>(r.bottom - mh, r.top + dy); if (hold.how & 8) r.bottom = std::max<int>(r.top + mh, r.bottom + dy); }
            snap(*b, r, hold.how); b->rc = r; if (hold.how == M_MOVE) SetWindowPos(h, 0, r.left - EDGE, r.top - EDGE, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); else paint(*b); return 0;
        }
        int n = hitTile(*b, p); bool ch = overChevron(*b, p); if (n != b->hot || ch != b->chevron) { b->hot = n; b->chevron = ch; paint(*b); } return 0; }
    case WM_MOUSELEAVE: b->inside = false; b->hot = -1; b->chevron = false; KillTimer(h, 1); if (b->peek) SetTimer(h, 2, 450, 0); paint(*b); return 0;
    case WM_TIMER: KillTimer(h, w); if (w == 1 && b->inside && !hold.how || w == 2 && b->peek) { if (w == 2) { POINT c; GetCursorPos(&c); if (PtInRect(&b->rc, c)) { SetTimer(h, 2, 450, 0); return 0; } } b->peek = w == 1; if (auto* f = fenceBy(b->id)) { placeFence(*b, *f); paint(*b); if (b->peek) stack(); } } return 0;
    case WM_MOUSEWHEEL: if (b->id && !rolled(*b)) { float s = std::min(scrollMost(*b), std::max(0.f, b->scroll - GET_WHEEL_DELTA_WPARAM(w) / 120.f * gridOf(*b).ch * .6f)); if (s != b->scroll) { b->scroll = s; ScreenToClient(h, &(p = { GET_X_LPARAM(l), GET_Y_LPARAM(l) })); b->hot = hitTile(*b, { p.x - e, p.y - e }); paint(*b); } } return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: {
        SetForegroundWindow(h); SetFocus(h); int n = hitTile(*b, p), g = edgeAt(*b, p); bool twice = m == WM_LBUTTONDBLCLK; if (overChevron(*b, p) && !(g & 5)) { roll(b->id); return 0; }
        if (n >= 0 && !g) { Str k = b->t[n]->key; if (twice) { sel = { k }; paintAll(); openTile(b->t[n], GetKeyState(VK_CONTROL) < 0 && GetKeyState(VK_SHIFT) < 0); return 0; } if (GetKeyState(VK_CONTROL) < 0) { if (!sel.erase(k)) sel.insert(k); } else if (GetKeyState(VK_SHIFT) < 0) { int a = n; for (int i = 0; i < (int)b->t.size(); i++) if (sel.count(b->t[i]->key)) { a = i; break; } sel.clear(); for (int i = std::min(a, n); i <= std::max(a, n); i++) sel.insert(b->t[i]->key); } else if (!sel.count(k)) sel = { k }; hold = { h, M_TILE, n }; paintAll(); }
        else { if (!sel.empty()) { sel.clear(); paintAll(); } bool title = p.y < titleH() * b->k; if (twice && title && !g) { roll(b->id); return 0; } if (!g && !title && !overThumb(*b, p) && (b->offline || b->gone)) { readFolder(*b); b->loaded = false; b->offline = b->gone = false; paint(*b); return 0; } hold = { h, g ? g : overThumb(*b, p) ? M_THUMB : title && !cfg.fenceLock ? M_MOVE : 0, -1 }; }
        if (hold.how) { hold.at = { p.x + b->rc.left, p.y + b->rc.top }; hold.rc = b->rc; hold.scroll = b->scroll; SetCapture(h); } return 0; }
    case WM_LBUTTONUP: { auto was = hold; hold = {}; if (GetCapture() == h) ReleaseCapture(); if (was.h != h) return 0; if (was.how == M_TILE && !was.moved && GetKeyState(VK_CONTROL) >= 0 && GetKeyState(VK_SHIFT) >= 0 && was.tile < (int)b->t.size() && sel.size() > 1) { sel = { b->t[was.tile]->key }; paintAll(); } if (was.moved && (was.how == M_MOVE || was.how & 15)) savePlace(*b, was.how != M_MOVE); return 0; }
    case WM_CAPTURECHANGED: if (hold.h == h && hold.how && (HWND)l != h) { auto was = hold; hold = {}; if (was.moved && was.how != M_THUMB && was.how != M_TILE) { b->rc = was.rc; paint(*b); } } return 0;
    case WM_RBUTTONUP: { POINT s{ p.x + b->rc.left, p.y + b->rc.top }; int n = hitTile(*b, p); SetForegroundWindow(h); if (n >= 0) tileMenu(*b, n, s); else if (b->id) { sel.clear(); paintAll(); fenceMenu(b->id, s); } return 0; }
    case WM_KEYDOWN: key(*b, w); return 0;
    case WM_CLOSE: return 0;
    }
    return DefWindowProc(h, m, w, l);
}

// ---- on and off ----
static void watch(bool on) {
    if (on && !hookFront) { HWND a, b, c; DWORD pid = 0, th = 0; if (deskWindows(a, b, c)) th = GetWindowThreadProcessId(c, &pid); hookFront = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, 0, happened, 0, 0, WINEVENT_OUTOFCONTEXT); if (pid) hookShow = SetWinEventHook(EVENT_OBJECT_SHOW, EVENT_OBJECT_SHOW, 0, happened, pid, th, WINEVENT_OUTOFCONTEXT);
        PIDLIST_ABSOLUTE p[3]{}; SHGetKnownFolderIDList(FOLDERID_Desktop, 0, 0, &p[0]); SHGetKnownFolderIDList(FOLDERID_PublicDesktop, 0, 0, &p[1]); SHGetSpecialFolderLocation(0, CSIDL_DESKTOP, (PIDLIST_ABSOLUTE*)&p[2]); SHChangeNotifyEntry e[3]; int n = 0; for (auto q : p) if (q) e[n++] = { q, FALSE };
        deskReg = SHChangeNotifyRegister(hF, SHCNRF_ShellLevel | SHCNRF_InterruptLevel | SHCNRF_NewDelivery, SHCNE_CREATE | SHCNE_DELETE | SHCNE_MKDIR | SHCNE_RMDIR | SHCNE_RENAMEITEM | SHCNE_RENAMEFOLDER | SHCNE_UPDATEDIR | SHCNE_UPDATEITEM | SHCNE_ATTRIBUTES | SHCNE_UPDATEIMAGE | SHCNE_ASSOCCHANGED, WM_F_CHANGE, n, e); for (auto q : p) if (q) ILFree(q); desktopFront = isDesk(GetForegroundWindow()); if (desktopFront) deskClicks(hF, cfg.fenceDouble, false); }
    else if (!on && hookFront) { UnhookWinEvent(hookFront); if (hookShow) UnhookWinEvent(hookShow); hookFront = hookShow = 0; if (deskReg) SHChangeNotifyDeregister(deskReg); deskReg = 0; deskClicks(hF, false, false); desktopFront = false; }
}
static void renamed(PIDLIST_ABSOLUTE a, PIDLIST_ABSOLUTE b) {      // keeps its place under its new name
    wchar_t x[MAX_PATH], y[MAX_PATH]; if (!a || !b || !SHGetPathFromIDList(a, x) || !SHGetPathFromIDList(b, y) || same(x, y)) return; bool any = false; auto fix = [&](Str& s) { if (same(s, x)) { s = y; any = true; } }; for (auto& f : cfg.fence) { for (auto& s : f.items) fix(s); } for (auto& l : cfg.loose) fix(l.path); for (auto& k : cfg.layouts) { for (auto& f : k.fences) for (auto& s : f.items) fix(s); for (auto& l : k.loose) fix(l.path); } if (any) { Str e; saveConfig(e); }
}
static void clearBoxes() { for (auto& b : boxes) bury(b.get()); boxes.clear(); sel.clear(); hold = {}; }
void fencesApply() {
    if (!hF || starting >= 0) return;
    if (!cfg.fences || keepHeld(true)) { if (taken || taking) { taken = taking = false; deskRelease(); watch(false); clearBoxes(); desk.clear(); deskKnown = false; deskInfo.v.clear(); rt.Reset(); hiddenAll = false; wall.reset(); wallFor = 0; } return; }
    if (!taken) { if (!taking) { taking = true; guardTries = 0; deskTake(hF); if (!deskKnown) askDesk(); } return; } static Str style; if (style != iconLook()) { style = iconLook(); iconGen++; } if (desktopFront) deskClicks(hF, cfg.fenceDouble, false); if (blurWanted() != wallFor) wallTake(); if (deskKnown) layoutAll();
}
void fencesDisplay() { if (hF && cfg.fences) { deskAgain(); SetTimer(hF, T_SCREENS, 500, 0); } }

static void starterSet(int how) {
    auto v = screens(); Screen s{}; for (auto& k : v) if (k.primary) s = k; if (!s.h) return; float k = scaleOf(s.h); RECT w = workOf(s.h); int cell = cellW(cfg.fenceIcon), row = rowH(cfg.fenceIcon), x0 = (int)((w.left - s.rc.left) / k) + 24, y0 = (int)((w.top - s.rc.top) / k) + 24, high = (int)((w.bottom - w.top) / k) - 48, x = x0, y = y0, id = 0;
    auto add = [&](const wchar_t* n, int rules) { int c = 0; std::set<Str> in; for (auto& f : cfg.fence) for (auto& p : f.items) in.insert(p); Fence f; f.id = ++id; f.title = n; f.rules = rules; f.screen = s.id; for (auto& d : deskInfo.v) if (!in.count(d.path) && (rules & FK_REST || d.kind & rules)) { f.items.push_back(d.path); c++; } if (!c && how == 0) { id--; return; } int cols = how == 2 ? 4 : c > 16 ? 6 : 4, rows = std::min(4, std::max(1, (c + cols - 1) / cols)); if (how == 2) rows = 2; f.w = cols * cell + 2 * PAD + 6; f.h = titleH() + 8 + rows * row + 4; if (y + f.h > y0 + high && y > y0) { y = y0; x += 6 * cell + 40; } f.x = x; f.y = y; y += f.h + 12; if (how == 2) f.items.clear(); cfg.fence.push_back(f); };
    if (how == 0) { add(L"Programs", FK_APPS); add(L"Folders", FK_FOLDERS); add(L"Documents", FK_DOCS); add(L"Pictures And Videos", FK_PICTURES | FK_VIDEOS); add(L"Music", FK_MUSIC); add(L"Archives And Installers", FK_ARCHIVES); add(L"Web Links", FK_LINKS); add(L"Everything Else", FK_REST); } else if (how == 1) add(L"Desktop", FK_REST); else add(L"New Fence", 0);
}
static bool startJoined;
void started() {                    // the icons have been read; note where they are before anything else
    int how = starting; starting = -1; Str e; if (!deskSaveIcons(deskInfo, e)) { ask(startOwner, L"Fences Weren't Turned On", e, { L"OK" }, true); return; } if (!startJoined) rememberForUndo(); if (how < 3) starterSet(how); cfg.fences = true; changed(); trayNote(L"Fences Are On", L"Drag icons between fences, and right-click a fence for its choices. Turning fences off puts the normal desktop back. Click here for the settings.", 6);
}
void fencesTurn(HWND owner, bool on, bool joined) {
    if (on == cfg.fences || starting >= 0) return; if (!on) { cfg.fences = false; keep(); return; }
    startJoined = joined; int how = 3; if (cfg.fence.empty() && !joined) { bool sd = haveStardockFences(); std::vector<Str> b{ L"Sort My Icons By Type", L"One Fence For Everything", L"One Empty Fence" }; if (sd) b.push_back(L"Import From Stardock Fences\u2026"); how = ask(owner, L"How Should Your Fences Start?", L"Your files stay exactly where they are: fences only show them differently. Where your icons are now is noted first, and turning fences off brings the normal desktop back.", b); if (how < 0) return; if (how == 3) { importStardockFences(owner); return; } }
    starting = how; startOwner = owner; deskTries = 0; askDesk();
}
void fencesImported(HWND owner, const std::vector<Fence>& v, bool add) {
    rememberForUndo(); if (!add) { cfg.fence.clear(); cfg.loose.clear(); } std::set<Str> in; for (auto& f : v) for (auto& p : f.items) in.insert(lower(p)); for (auto& f : cfg.fence) f.items.erase(std::remove_if(f.items.begin(), f.items.end(), [&](const Str& p) { return in.count(lower(p)) > 0; }), f.items.end());
    cfg.loose.erase(std::remove_if(cfg.loose.begin(), cfg.loose.end(), [&](const LooseIcon& l) { return in.count(lower(l.path)) > 0; }), cfg.loose.end()); for (auto f : v) { f.id = nextId(); cfg.fence.push_back(f); } changed(); if (!cfg.fences) fencesTurn(owner, true); else if (!testMode) trayNote(L"Fences Imported", std::to_wstring(v.size()) + (v.size() == 1 ? L" fence was" : L" fences were") + L" brought in. Undo Last Change takes them out again.", 6);
}
Str fencesStatus() { return starting >= 0 ? L"Looking at the desktop\u2026" : !cfg.fences ? L"Off. The desktop is as Windows shows it." : !taken ? L"Waiting for the desktop. Is another copy of StormDock using fences?" : hiddenAll ? L"Hidden for now. Double-click the desktop or press Show Fences to bring them back." : L"On. Windows' own icons are hidden, not moved. They return if StormDock closes."; }
bool fencesHidden() { return hiddenAll; }
void fencesSaveIcons(HWND o) { saveIcons = true; startOwner = o; askDesk(); }
void fencesPutBack(HWND o) {
    auto v = deskSaved(); if (v.empty()) { ask(o, L"There's No Saved List Yet", L"One is made when fences are first turned on, or by Save Icon Positions.", { L"OK" }); return; } HMENU m = CreatePopupMenu(); for (size_t i = 0; i < v.size() && i < 31; i++) put(m, 1 + (UINT)i, v[i].when + (i + 1 == v.size() ? L"  (The First)" : L"")); POINT p; GetCursorPos(&p); int c = popup(m, p); if (!c) return;
    if (ask(o, L"Put Explorer's Icons Back?", L"This moves Windows' own desktop icons to where they were on " + v[c - 1].when + L". Fences aren't changed, and no files are touched. Where the icons are now is saved first if fences are on.", { L"Put Them Back", L"Cancel" }) != 0) return; startOwner = o; Str e; if (deskKnown && deskInfo.ok) deskSaveIcons(deskInfo, e); deskPutBack(v[c - 1].path, hF);
}
void fencesMenu(HMENU m) { HMENU s = sub(m, L"Fences"); put(s, FC_USE, L"Use Fences", cfg.fences); put(s, FC_NEW, L"New Fence\u2026", false, cfg.fences); put(s, FC_FOLDER, L"New Folder Fence\u2026", false, cfg.fences); put(s, FC_HIDE, L"Hide Fences And Icons", hiddenAll, cfg.fences); AppendMenu(s, MF_SEPARATOR, 0, 0); put(s, FC_SETTINGS, L"Fence Settings\u2026"); }
bool fencesCommand(int c) {
    if (c == FC_USE) fencesTurn(0, !cfg.fences); else if (c == FC_NEW) newFence(L""); else if (c == FC_FOLDER) { auto v = pickFiles(0, L"Choose A Folder To Show", true, false); if (!v.empty()) newFence(v[0]); } else if (c == FC_HIDE) toggleAll(); else if (c == FC_SETTINGS) openSettings(6); else return false; return true;
}

static LRESULT CALLBACK fencesProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_F_CHANGE || m >= WM_F_FOLDERCHANGE && m < WM_F_FOLDERCHANGE + 500) {
        LONG ev = 0; PIDLIST_ABSOLUTE* p; HANDLE k = SHChangeNotification_Lock((HANDLE)w, (DWORD)l, &p, &ev); if (k) { if (m == WM_F_CHANGE) { if (ev & (SHCNE_RENAMEITEM | SHCNE_RENAMEFOLDER)) renamed(p[0], p[1]); if (ev & (SHCNE_UPDATEITEM | SHCNE_UPDATEIMAGE | SHCNE_ASSOCCHANGED)) { wchar_t x[MAX_PATH]; auto t = ev & SHCNE_UPDATEITEM && p[0] && SHGetPathFromIDList(p[0], x) ? desk.find(lower(x)) : desk.end(); if (t != desk.end()) t->second->asked = false; else if (ev & SHCNE_ASSOCCHANGED) iconGen++; else for (auto& d : desk) if (d.first.find(L"::") == 0) d.second->asked = false; } } SHChangeNotification_Unlock(k); }
        if (m == WM_F_CHANGE) { SetTimer(h, T_DESK, 400, 0); SetTimer(h, T_DESK2, 1800, 0); } else for (auto& b : boxes) if (b->reg && b->id % 500 == (int)(m - WM_F_FOLDERCHANGE)) SetTimer(h, T_FOLDER + b->id, 350, 0); return 0;
    }
    switch (m) {
    case WM_F_DESK: deskArrived((DeskList*)l); return 0;
    case WM_F_FOLDER: folderArrived((FolderList*)l); return 0;
    case WM_F_ICON: { std::unique_ptr<TileDone> d((TileDone*)l); if (d->gen != iconGen) return 0; for (auto& b : boxes) { bool hit = false; for (auto& t : b->t) if (t->key == d->key && t->size == d->want) { if (!d->pic->level.empty()) t->pic = d->pic; t->host = d->host; if (t->offline != d->offline) { t->offline = d->offline; t->text.Reset(); } hit = true; } if (hit) paint(*b); } return 0; }
    case WM_F_TAKEN: if (!taking && !taken) return 0; { bool first = !taken; taken = true; taking = false; guardTries = 0; deskGuarded(h); if (first) { watch(true); uiRefresh(); SetTimer(h, T_WALL, 250, 0); }        // once Explorer has drawn itself without its icons
        if (deskKnown) { if (sortNew()) changed(); else layoutAll(); } else askDesk(); } return 0;
    case WM_F_GUARDGONE: if (taken && ++guardTries < 5) deskTake(h); return 0;       // ended by hand: start another, so the icons are never left hidden
    case WM_F_DOUBLE: if (taken && cfg.fenceDouble) toggleAll(); return 0;
    case WM_F_FRONT: { DWORD p = 0; GetWindowThreadProcessId(GetForegroundWindow(), &p); if (p == GetCurrentProcessId()) SetForegroundWindow((HWND)w); return 0; }       // the menu helper; not if something else has been opened since the click
    case WM_F_MENU: menuSaid((int)w); return 0;
    case WM_F_SAVED: ask(startOwner, (int)l < 0 ? L"The Icons Couldn't Be Put Back" : L"Icons Put Back", (int)l < 0 ? L"Explorer isn't answering, or that list can't be read. Nothing was changed." : std::to_wstring((int)l) + L" of Explorer's icons are back where they were. If Auto Arrange Icons is on in the desktop's View menu, Windows keeps its own order.", { L"OK" }, (int)l < 0); if (cfg.fences) askDesk(); return 0;
    case WM_F_WALL: wallCame((Wall*)l); return 0;
    case WM_F_BURY: for (HWND g : graves) { RevokeDragDrop(g); DestroyWindow(g); } graves.clear(); return 0;
    case WM_TIMER: KillTimer(h, w); if (w == T_DESK || w == T_DESK2 || w == T_RETRY) { if (cfg.fences || starting >= 0) askDesk(); } else if (w == T_STACK || w == T_STACK2) stack(); else if (w == T_WALL) wallTake(); else if (w == T_SCREENS) { wallTake(); if (hookFront) { watch(false); watch(true); } layoutAll(); stack(); deskTries = 0; askDesk(); } else if (w > T_FOLDER) { if (Box* b = boxOf((int)w - T_FOLDER)) readFolder(*b); } return 0;
    }
    return DefWindowProc(h, m, w, l);
}
void fencesStart() {
    WNDCLASSEX c{ sizeof c }; c.hInstance = hInst; c.lpfnWndProc = fencesProc; c.lpszClassName = L"StormDockFences"; RegisterClassEx(&c); c.style = CS_DBLCLKS; c.hCursor = LoadCursor(0, IDC_ARROW); c.lpfnWndProc = boxProc; c.lpszClassName = L"StormDockFence"; RegisterClassEx(&c); hF = CreateWindowEx(WS_EX_TOOLWINDOW, L"StormDockFences", L"StormDock Fences", WS_POPUP, 0, 0, 0, 0, 0, 0, hInst, 0); if (cfg.fences && !keepHeld(true)) fencesApply(); else deskRescue();
}
void fencesStop() { if (!hF) return; if (taken || taking) deskRelease(); watch(false); for (auto& b : boxes) if (b->h) { RevokeDragDrop(b->h); DestroyWindow(b->h); } boxes.clear(); taken = taking = false; DestroyWindow(hF); hF = 0; }
bool fencesArg(PWSTR* a, int n, int& code) {
    if (n >= 5 && !wcscmp(a[1], L"--fence-guard")) { code = guardMain((DWORD)_wtoi(a[2]), _wtoi(a[3]), !wcscmp(a[4], L"run")); return true; }
    if (n >= 8 && !wcscmp(a[1], L"--fence-menu")) { code = menuMain((HWND)(UINT_PTR)_wcstoui64(a[2], 0, 10), { _wtoi(a[3]), _wtoi(a[4]) }, a[5][0] == L'1', a[6][0] == L'1', (HANDLE)(UINT_PTR)_wcstoui64(a[7], 0, 10)); return true; } return false;
}
