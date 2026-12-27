// The settings window, icon picker and item editor, drawn in the Storm colours. Each window redraws itself whole and reads
// its input while drawing, so what is on screen is always what the settings say.
#include "common.h"

namespace C { const UINT32 bg = 0x161615, side = 0x1C1A16, panel = 0x1F1F1D, raised = 0x2A2A27, line = 0x34342F, text = 0xECEBE6, muted = 0x9B9A93, bad = 0xF2827A, OWN = 0xE5A00D; static UINT32 accent = OWN, ink = 0x1A1400, logo = OWN; }

// The same rules as StormAmp's: the colour is made lighter until it stands out from the background, with white on it, or black on light ones.
static UINT32 blend(UINT32 a, UINT32 b, double f) { UINT32 o = 0; for (int s = 0; s < 24; s += 8) { double x = a >> s & 255, y = b >> s & 255; o |= (UINT32)(x + (y - x) * f + .5) << s; } return o; }
static double contrast(UINT32 a, UINT32 b) { auto lum = [](UINT32 c) { auto f = [](double x) { x /= 255; return x <= .03928 ? x / 12.92 : pow((x + .055) / 1.055, 2.4); }; return .2126 * f(c >> 16 & 255) + .7152 * f(c >> 8 & 255) + .0722 * f(c & 255); }; double x = lum(a), y = lum(b); return (std::max(x, y) + .05) / (std::min(x, y) + .05); }
Accent accentLook(int v) {
    if (v < 0 || v == (int)C::OWN) return { C::OWN, 0x1A1400, C::OWN }; UINT32 a = (UINT32)v; for (int i = 0; i < 25 && contrast(a, C::bg) < 3; i++) a = blend(a, 0xFFFFFF, .08);
    int r = a >> 16 & 255, g = a >> 8 & 255, b = a & 255, hi = std::max({ r, g, b }), lo = std::min({ r, g, b }); bool grey = hi - lo < .25 * std::max(hi, 1);       // a pale grey bolt would vanish into the white S
    return { a, contrast(a, 0xFFFFFF) >= 3 ? 0xFFFFFFu : 0x141414u, grey && contrast(a, C::text) < 1.6 ? C::OWN : a };
}
static const struct { const wchar_t* n; UINT32 c; } ACCENTS[] = { { L"Amber", C::OWN },{ L"Orange", 0xFF6B1A },{ L"Red", 0xE5394B },{ L"Pink", 0xEC4F9A },{ L"Purple", 0xA066FF },{ L"Blue", 0x4C7DFF },{ L"Cyan", 0x1FB5D6 },{ L"Teal", 0x1FB58F },{ L"Green", 0x5CB83C },{ L"Gold", 0xC9B31A } };      // StormAmp's list

struct Win {
    HWND h = 0; float k = 1; ComPtr<ID2D1DCRenderTarget> t; ComPtr<ID2D1SolidColorBrush> b; ComPtr<IDWriteTextFormat> f13, f13b, f20, f12;
    float mx = -1, my = -1; bool down = false, pressed = false, released = false, dbl = false; int wheel = 0, key = 0, focus = -1, count = 0, active = -1; bool showFocus = false, again = false; float W = 0, H = 0;
    virtual ~Win() {} virtual void draw() = 0; virtual void closed() {} virtual LRESULT extra(UINT, WPARAM, LPARAM, bool& done) { done = false; return 0; }
    void redraw() { if (h) InvalidateRect(h, 0, FALSE); }

    void open(const wchar_t* title, float w, float ht, HWND owner, bool sizable = false) {
        static bool reg = false; if (!reg) { WNDCLASSEX c{ sizeof c }; c.hInstance = hInst; c.lpszClassName = L"StormDockUi"; c.lpfnWndProc = proc; c.hCursor = LoadCursor(0, IDC_ARROW); c.style = CS_DBLCLKS; c.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(1)); c.hIconSm = (HICON)LoadImage(hInst, MAKEINTRESOURCE(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0); RegisterClassEx(&c); reg = true; }
        POINT p; GetCursorPos(&p); if (owner) { RECT r; GetWindowRect(owner, &r); p = { (r.left + r.right) / 2, (r.top + r.bottom) / 2 }; } MONITORINFO m{ sizeof m }; GetMonitorInfo(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &m);
        DWORD st = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN | (sizable ? WS_THICKFRAME | WS_MAXIMIZEBOX : 0); h = CreateWindowEx(0, L"StormDockUi", title, st, m.rcWork.left, m.rcWork.top, 100, 100, owner, 0, hInst, this);
        k = GetDpiForWindow(h) / 96.f; RECT r{ 0, 0, (LONG)(w * k), (LONG)(ht * k) }; AdjustWindowRectExForDpi(&r, st, FALSE, 0, GetDpiForWindow(h)); int cx = std::min(r.right - r.left, m.rcWork.right - m.rcWork.left), cy = std::min(r.bottom - r.top, m.rcWork.bottom - m.rcWork.top);
        SetWindowPos(h, 0, (m.rcWork.left + m.rcWork.right - cx) / 2, (m.rcWork.top + m.rcWork.bottom - cy) / 2, cx, cy, SWP_NOZORDER); BOOL on = TRUE; DwmSetWindowAttribute(h, 20, &on, sizeof on); COLORREF cap = RGB(0x1C, 0x1A, 0x16); DwmSetWindowAttribute(h, 35, &cap, sizeof cap); if (owner) EnableWindow(owner, FALSE);
    }
    void show() { ShowWindow(h, SW_SHOW); SetForegroundWindow(h); }
    bool drawing = false, missed = false;       // buttons act in the middle of drawing: closing waits for it to finish, and it never starts twice
    void close() { if (h) { if (drawing) PostMessage(h, WM_CLOSE, 0, 0); else SendMessage(h, WM_CLOSE, 0, 0); } }

    void paint() {
        PAINTSTRUCT ps; HWND me = h; HDC d = BeginPaint(h, &ps); if (drawing) { missed = true; EndPaint(h, &ps); return; } RECT r; GetClientRect(h, &r); k = GetDpiForWindow(h) / 96.f; W = r.right / k; H = r.bottom / k; if (r.right < 1) { EndPaint(h, &ps); return; }
        if (!t) {
            auto p = D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96); d2d->CreateDCRenderTarget(&p, &t); t->CreateSolidColorBrush(D2D1::ColorF(0), &b);
            auto f = [&](float z, DWRITE_FONT_WEIGHT w, ComPtr<IDWriteTextFormat>& o) { dwrite->CreateTextFormat(L"Segoe UI", 0, w, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, z, L"", &o); o->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); }; f(13, DWRITE_FONT_WEIGHT_NORMAL, f13); f(13, DWRITE_FONT_WEIGHT_SEMI_BOLD, f13b); f(20, DWRITE_FONT_WEIGHT_SEMI_BOLD, f20); f(12, DWRITE_FONT_WEIGHT_NORMAL, f12);
        }
        Accent look = accentLook(cfg.accent); C::accent = look.accent; C::ink = look.ink; C::logo = look.logo;
        for (int pass = 0; pass < 2; pass++) {          // a second pass when the first one changed something
            again = false; count = 0; t->BindDC(d, &r); t->SetTransform(D2D1::Matrix3x2F::Scale(k, k)); t->BeginDraw(); t->Clear(D2D1::ColorF(C::bg)); drawing = true; draw(); drawing = false; if (!h || !t) { EndPaint(me, &ps); return; } if (t->EndDraw() == D2DERR_RECREATE_TARGET) t.Reset();
            pressed = released = dbl = false; wheel = 0; key = 0; if (!again || !t) break;
        }
        if (focus >= count) focus = count - 1; EndPaint(h, &ps); if (missed) { missed = false; redraw(); }
    }

    // ---- pieces ----
    ID2D1Brush* c(UINT32 v, float a = 1) { b->SetColor(D2D1::ColorF(v, a)); return b.Get(); }
    static D2D1_RECT_F R(float x, float y, float w, float ht) { return { x, y, x + w, y + ht }; }
    bool in(D2D1_RECT_F r) { return mx >= r.left && mx < r.right && my >= r.top && my < r.bottom; }
    void box(D2D1_RECT_F r, UINT32 v, float rad = 6, float a = 1) { t->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), c(v, a)); }
    void frame(D2D1_RECT_F r, UINT32 v, float rad = 6, float w = 1) { float o = w / 2; t->DrawRoundedRectangle(D2D1::RoundedRect({ r.left + o, r.top + o, r.right - o, r.bottom - o }, rad, rad), c(v), w); }
    void say(const Str& s, D2D1_RECT_F r, UINT32 v = C::text, IDWriteTextFormat* f = 0, int al = 0, bool wrap = false) {
        if (!f) f = f13.Get(); f->SetTextAlignment(al == 1 ? DWRITE_TEXT_ALIGNMENT_CENTER : al == 2 ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING); f->SetWordWrapping(wrap ? DWRITE_WORD_WRAPPING_WRAP : DWRITE_WORD_WRAPPING_NO_WRAP); f->SetParagraphAlignment(wrap ? DWRITE_PARAGRAPH_ALIGNMENT_NEAR : DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        t->DrawText(s.c_str(), (UINT)s.size(), f, r, c(v), D2D1_DRAW_TEXT_OPTIONS_CLIP);
    }
    // Shared by every control: hover, click, Tab focus. Returns true when it was clicked or Space/Enter pressed on it.
    bool hit(D2D1_RECT_F r, float rad = 6) {
        int id = count++; if (pressed && in(r)) { active = id; focus = id; showFocus = false; } bool go = released && active == id && in(r); if (released && active == id) active = -1;
        if (focus == id && (key == VK_SPACE || key == VK_RETURN)) { go = true; key = 0; } if (focus == id && showFocus) frame({ r.left - 3, r.top - 3, r.right + 3, r.bottom + 3 }, C::text, rad + 3, 1.5f); if (go) again = true; return go;
    }
    bool button(const Str& s, D2D1_RECT_F r, bool on = false, bool strong = false) {
        bool go = hit(r), ho = in(r); UINT32 f = on || strong ? C::accent : ho ? 0x3A3A35 : C::raised; box(r, f); if (!(on || strong)) frame(r, C::line); else if (ho) box(r, 0xFFFFFF, 6, .12f); say(s, { r.left + 6, r.top, r.right - 6, r.bottom }, on || strong ? C::ink : C::text, on || strong ? f13b.Get() : 0, 1); return go;
    }
    bool toggle(const Str& s, const Str& sub, float x, float y, float w, bool& v) {
        D2D1_RECT_F r = R(x, y, w, sub.empty() ? 32.f : 44.f); bool go = hit(r); if (in(r)) box(r, 0xFFFFFF, 6, .04f); say(s, R(x + 8, y + (sub.empty() ? 6 : 4), w - 60, 20)); if (!sub.empty()) say(sub, R(x + 8, y + 22, w - 60, 18), C::muted, f12.Get());
        float ty = (r.top + r.bottom) / 2 - 10; auto q = R(x + w - 48, ty, 40, 20); if (go) v = !v; box(q, v ? C::accent : 0x4A4A44, 10); t->FillEllipse(D2D1::Ellipse({ v ? q.right - 10 : q.left + 10, ty + 10 }, 7, 7), c(v ? C::ink : 0xD8D7D0)); return go;
    }
    // 0 nothing, 1 moving, 2 let go
    int slider(const Str& s, const Str& unit, float x, float y, float w, int& v, int lo, int hi) {
        int id = count++; auto bar = R(x + 8, y + 24, w - 16, 14); bool ch = false; int r = 0; if (pressed && in({ bar.left - 8, bar.top - 6, bar.right + 8, bar.bottom + 6 })) { active = id; focus = id; showFocus = false; }
        if (active == id) { if (down || released) { float q = std::min(1.f, std::max(0.f, (mx - bar.left) / (bar.right - bar.left))); int n = lo + (int)(q * (hi - lo) + .5f); if (n != v) { v = n; ch = true; } } if (released) { active = -1; r = 2; again = true; } else if (ch) r = 1; }
        if (focus == id && active != id) { int st = key == VK_LEFT || key == VK_DOWN ? -1 : key == VK_RIGHT || key == VK_UP ? 1 : key == VK_PRIOR ? 10 : key == VK_NEXT ? -10 : 0; if (st) { v = std::min(hi, std::max(lo, v + st)); r = 2; key = 0; again = true; } if (showFocus) frame({ x, y, x + w, y + 44 }, C::text, 6, 1.5f); }
        say(s, R(x + 8, y, w - 16, 20)); say(std::to_wstring(v) + unit, R(x + 8, y, w - 16, 20), C::muted, 0, 2); float cy = y + 31, q = (float)(v - lo) / (hi - lo), px = bar.left + q * (bar.right - bar.left);
        box({ bar.left, cy - 2, bar.right, cy + 2 }, 0x4A4A44, 2); box({ bar.left, cy - 2, px, cy + 2 }, C::accent, 2); t->FillEllipse(D2D1::Ellipse({ px, cy }, 7, 7), c(active == id ? blend(C::accent, 0xFFFFFF, .3) : C::text)); return r;
    }
    int choice(float x, float y, float w, const std::vector<Str>& o, int cur, float ht = 32) { float g = 6, bw = (w - g * (o.size() - 1)) / o.size(); int r = -1; for (int i = 0; i < (int)o.size(); i++) if (button(o[i], R(x + i * (bw + g), y, bw, ht), i == cur)) r = i; return r; }
    void head(const Str& s, float x, float y) { say(s, R(x + 8, y, 500, 22), C::accent, f13b.Get()); }
    void pix(const Pix& p, float x, float y, float z) { if (!p.w) return; ComPtr<ID2D1Bitmap> m; t->CreateBitmap(D2D1::SizeU(p.w, p.h), p.px.data(), p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); if (m) t->DrawBitmap(m.Get(), R(x, y, z, z)); }

    static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
        Win* s = (Win*)GetWindowLongPtr(h, GWLP_USERDATA); if (m == WM_NCCREATE) { s = (Win*)((CREATESTRUCT*)l)->lpCreateParams; s->h = h; SetWindowLongPtr(h, GWLP_USERDATA, (LONG_PTR)s); } if (!s) return DefWindowProc(h, m, w, l);
        bool done = false; LRESULT q = s->extra(m, w, l, done); if (done) return q;
        switch (m) {
        case WM_PAINT: s->paint(); return 0; case WM_ERASEBKGND: return 1; case WM_SIZE: s->redraw(); return 0;
        case WM_MOUSEMOVE: { TRACKMOUSEEVENT t{ sizeof t, TME_LEAVE, h, 0 }; TrackMouseEvent(&t); s->mx = GET_X_LPARAM(l) / s->k; s->my = GET_Y_LPARAM(l) / s->k; s->redraw(); return 0; }
        case WM_MOUSELEAVE: if (!s->down) { s->mx = s->my = -1; s->redraw(); } return 0;
        case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: SetFocus(h); SetCapture(h); s->mx = GET_X_LPARAM(l) / s->k; s->my = GET_Y_LPARAM(l) / s->k; s->down = s->pressed = true; s->dbl = m == WM_LBUTTONDBLCLK; s->redraw(); UpdateWindow(h); return 0;
        case WM_LBUTTONUP: if (!s->down) return 0; s->mx = GET_X_LPARAM(l) / s->k; s->my = GET_Y_LPARAM(l) / s->k; s->down = false; s->released = true; ReleaseCapture(); s->redraw(); UpdateWindow(h); return 0;
        case WM_CAPTURECHANGED: if (s->down) { s->down = false; s->active = -1; s->redraw(); } return 0;
        case WM_MOUSEWHEEL: s->wheel += GET_WHEEL_DELTA_WPARAM(w); s->redraw(); return 0;
        case WM_KEYDOWN: if (w == VK_ESCAPE) { s->close(); return 0; } if (w == VK_TAB) { int n = std::max(1, s->count); s->focus = (s->focus + (GetKeyState(VK_SHIFT) & 0x8000 ? n - 1 : 1) + (s->focus < 0 ? 0 : 0)) % n; if (s->focus < 0) s->focus = 0; s->showFocus = true; } else s->key = (int)w; s->redraw(); UpdateWindow(h); return 0;
        case WM_DPICHANGED: { RECT* r = (RECT*)l; SetWindowPos(h, 0, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE); s->redraw(); return 0; }
        case WM_CLOSE: { HWND o = GetWindow(h, GW_OWNER); if (o) { EnableWindow(o, TRUE); SetForegroundWindow(o); } DestroyWindow(h); return 0; }
        case WM_NCDESTROY: SetWindowLongPtr(h, GWLP_USERDATA, 0); s->h = 0; s->t.Reset(); s->b.Reset(); s->focus = s->active = -1; s->closed(); return 0;
        }
        return DefWindowProc(h, m, w, l);
    }
};

static void commit() { rememberForUndo(); changed(); }

// ---- importing icons ----
static Str cleanName(Str s) { for (auto& c : s) if (wcschr(L"\\/:*?\"<>|", c)) c = L'-'; while (!s.empty() && (s.back() == L' ' || s.back() == L'.')) s.pop_back(); return s; }
static bool holdsFolders(const Str& d, std::vector<Str>& subs) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((d + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return false; do if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != L'.') subs.push_back(f.cFileName); while (FindNextFile(h, &f)); FindClose(h); return !subs.empty(); }
static void looseFiles(const Str& d, std::vector<Str>& out) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((d + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) out.push_back(d + L"\\" + f.cFileName); while (FindNextFile(h, &f)); FindClose(h); }

static bool importIconsAsk(HWND o, bool folder) {
    auto v = folder ? pickFiles(o, L"Choose A Folder Of Icons", true, false) : pickFiles(o, L"Choose Icons Or .dll Files", false, true, L"Icons And Libraries\0*.ico;*.dll;*.exe;*.icl;*.mun;*.cpl;*.png;*.jpg;*.bmp;*.gif\0All Files\0*.*\0"); if (v.empty()) return false;
    std::vector<Str> subs; if (folder && holdsFolders(v[0], subs)) {
        int a = ask(o, L"Make One Set For Each Folder?", L"This folder has " + std::to_wstring(subs.size()) + L" folders inside it. StormDock can keep each as its own icon set, or put everything into one.", { L"One Set For Each Folder", L"One Big Set" }); if (a < 0) return false;
        if (a == 0) { SetCursor(LoadCursor(0, IDC_WAIT)); int made = 0; for (auto& s : subs) { Str r = importIcons({ v[0] + L"\\" + s }, cleanName(s)); if (PathIsDirectory(iconSetDir(cleanName(s)).c_str())) made++; } std::vector<Str> loose; looseFiles(v[0], loose); if (!loose.empty()) { importIcons(loose, cleanName(PathFindFileName(v[0].c_str()))); made++; } SetCursor(LoadCursor(0, IDC_ARROW)); ask(o, L"Icons Imported", std::to_wstring(made) + L" icon sets are ready to use.", { L"OK" }); return true; }
    }
    Str base = folder ? v[0] : v[0].substr(0, v[0].rfind(L'\\')); Str name = cleanName(!folder && v.size() == 1 ? Str(PathFindFileName(v[0].c_str())) : Str(PathFindFileName(base.c_str()))); if (name.empty() || name.find(L'\\') != Str::npos) name = L"My Icons";
    if (!askName(o, L"Name This Icon Set", L"Icons imported under a name you've already used are added to that set.", name)) return false; name = cleanName(name); if (name.empty()) return false;
    SetCursor(LoadCursor(0, IDC_WAIT)); Str r = importIcons(v, name); SetCursor(LoadCursor(0, IDC_ARROW)); ask(o, L"Icons Imported", r, { L"OK" }); return true;
}
static void importIconsMenu(HWND o, std::function<void()> done) { HMENU m = CreatePopupMenu(); AppendMenu(m, 0, 1, L"Files (.ico, .dll, .exe, Pictures)…"); AppendMenu(m, 0, 2, L"A Whole Folder…"); POINT p; GetCursorPos(&p); int c = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, o, 0); DestroyMenu(m); if (c && importIconsAsk(o, c == 2)) done(); }

// ---- icon picker ----
struct Picker : Win {
    struct Src { Str name, path; int kind; }; std::vector<Src> src; int cur = -1, sel = -1; float scroll = 0, sideScroll = 0; std::vector<Str> specs; std::map<int, ComPtr<ID2D1Bitmap>> pics; std::map<int, bool> bad; Str current; std::function<void(const Str&)> done;
    void load(int i) {
        cur = i; sel = -1; scroll = 0; specs.clear(); pics.clear(); bad.clear(); if (i < 0) return; const Str& p = src[i].path;
        if (src[i].kind == 0) { int n = iconCount(p); for (int k = 0; k < n; k++) specs.push_back(p + L"," + std::to_wstring(k)); }
        else { std::vector<Str> f; looseFiles(p, f); std::sort(f.begin(), f.end(), [](const Str& a, const Str& b) { return StrCmpLogicalW(a.c_str(), b.c_str()) < 0; }); for (auto& x : f) if (isPicture(x)) specs.push_back(x); else if (isIconLibrary(x)) { int n = iconCount(x); for (int k = 0; k < n; k++) specs.push_back(x + L"," + std::to_wstring(k)); } }
        for (size_t k = 0; k < specs.size(); k++) if (!_wcsicmp(specs[k].c_str(), current.c_str())) sel = (int)k;
    }
    void sources() {
        src.clear(); for (auto& s : iconSets()) src.push_back({ s, iconSetDir(s), 1 }); wchar_t sd[MAX_PATH]; GetSystemDirectory(sd, MAX_PATH);
        for (auto n : { L"ddores", L"wmploc", L"setupapi", L"accessibilitycpl", L"mmcndmgr", L"netshell", L"compstui", L"pifmgr", L"moricons", L"imageres", L"shell32" }) { Str p = Str(sd) + L"\\" + n + L".dll"; if (iconCount(p) > 0) src.push_back({ Str(n) + L".dll", p, 0 }); }
    }
    void draw() override {
        const float SW = 210, foot = 60; t->FillRectangle(R(0, 0, SW, H), c(C::side)); float y = 12 - sideScroll, listH = H - foot - 44; int sets = (int)iconSets().size();
        t->PushAxisAlignedClip(R(0, 0, SW, listH), D2D1_ANTIALIAS_MODE_ALIASED); int go = -1;
        for (int i = 0; i < (int)src.size(); i++) {
            if (i == 0 && sets) { say(L"Your Icon Sets", R(16, y, SW - 20, 22), C::muted, f12.Get()); y += 24; } if (i == sets) { if (sets) y += 8; say(L"In Windows", R(16, y, SW - 20, 22), C::muted, f12.Get()); y += 24; }
            auto r = R(8, y, SW - 16, 28); if (y > -28 && y < listH) { bool g = hit(r) && my < listH; if (i == cur) box(r, C::accent, 6); else if (in(r) && my < listH) box(r, 0xFFFFFF, 6, .06f); say(src[i].name, R(18, y, SW - 36, 28), i == cur ? C::ink : C::text, i == cur ? f13b.Get() : 0); if (g) go = i; } y += 30;
        }
        t->PopAxisAlignedClip(); float sideMax = std::max(0.f, y + sideScroll - listH); if (wheel && mx < SW) sideScroll = std::min(sideMax, std::max(0.f, sideScroll - wheel * .6f)), again = true; if (go >= 0) load(go);
        if (button(L"Import Icons…", R(12, listH + 6, SW - 24, 32))) { importIconsMenu(h, [this] { Str was = cur >= 0 ? src[cur].path : L""; sources(); int n = -1; for (int i = 0; i < (int)src.size(); i++) if (src[i].path == was) n = i; load(n < 0 && !src.empty() ? 0 : n); }); again = true; }
        const float cell = 68, X = SW + 12, gw = W - X - 14; int cols = std::max(1, (int)(gw / cell)); float vh = H - foot; int rows = ((int)specs.size() + cols - 1) / cols; float mxs = std::max(0.f, rows * cell + 20 - vh); if (wheel && mx >= SW) scroll -= wheel * .9f; 
        if (key == VK_NEXT) scroll += vh; if (key == VK_PRIOR) scroll -= vh; scroll = std::min(mxs, std::max(0.f, scroll)); if (specs.empty()) say(cur < 0 ? L"Choose a set on the left." : L"No icons here.", R(X, 40, gw, 24), C::muted, 0, 1);
        t->PushAxisAlignedClip(R(SW, 0, W - SW, vh), D2D1_ANTIALIAS_MODE_ALIASED); LARGE_INTEGER a, n, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a); bool more = false; int hv = -1; Str pick;
        for (int i = (int)(scroll / cell) * cols; i < (int)specs.size(); i++) {
            float x = X + (i % cols) * cell, yy = 10 + (i / cols) * cell - scroll; if (yy > vh) break; auto r = R(x + 2, yy + 2, cell - 4, cell - 4); bool over = in(r) && my < vh; if (pressed && over) { sel = i; if (dbl) pick = specs[i]; } if (i == sel) { box(r, C::accent, 8, .25f); frame(r, C::accent, 8, 1.5f); } else if (over) { box(r, 0xFFFFFF, 8, .07f); hv = i; }
            auto p = pics.find(i); if (p == pics.end() && !bad[i]) { QueryPerformanceCounter(&n); if ((n.QuadPart - a.QuadPart) * 1000 / f.QuadPart > 25) { more = true; continue; } Pix q; int z = (int)(44 * k); ComPtr<ID2D1Bitmap> m; if (loadIconFile(specs[i], z, q)) t->CreateBitmap(D2D1::SizeU(q.w, q.h), q.px.data(), q.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); if (m) p = pics.emplace(i, m).first; else bad[i] = true; }
            if (p != pics.end()) t->DrawBitmap(p->second.Get(), R(x + 12, yy + 12, 44, 44)); else if (bad[i]) say(L"?", r, C::muted, f20.Get(), 1);
        }
        t->PopAxisAlignedClip(); if (more) redraw(); if (mxs > 0) { float th = std::max(30.f, vh * vh / (rows * cell + 20)); box(R(W - 9, scroll / mxs * (vh - th), 5, th), 0x5A5A53, 3); }
        t->FillRectangle(R(SW, H - foot, W - SW, foot), c(C::side)); int nm = hv >= 0 ? hv : sel; if (nm >= 0) say(PathFindFileName(specs[nm].c_str()), R(X, H - foot, W - X - 390, foot), C::muted); 
        bool browse = button(L"Browse…", R(W - 366, H - 46, 100, 32)), cancel = button(L"Cancel", R(W - 258, H - 46, 100, 32)), ok = button(L"Use This Icon", R(W - 150, H - 46, 136, 32), false, true);
        if (browse) { auto v = pickFiles(h, L"Choose An Icon, Picture Or .dll File", false, false, L"Icons And Libraries\0*.ico;*.dll;*.exe;*.icl;*.mun;*.cpl;*.png;*.jpg;*.bmp;*.gif\0All Files\0*.*\0"); if (!v.empty()) { if (isPicture(v[0])) pick = v[0]; else if (iconCount(v[0])) { src.push_back({ PathFindFileName(v[0].c_str()), v[0], 0 }); load((int)src.size() - 1); again = true; } else ask(h, L"No Icons In That File", L"Choose a .dll, .exe or .ico file that holds icons.", { L"OK" }); } }
        if (cancel) { close(); return; } if (ok && sel >= 0) pick = specs[sel]; if (!pick.empty()) { auto d = done; close(); d(pick); }
    }
    void closed() override { pics.clear(); specs.clear(); done = nullptr; }
};
static Picker picker;
void openPicker(HWND owner, const Str& cur, std::function<void(const Str&)> done) {
    if (picker.h) { SetForegroundWindow(picker.h); return; } picker.done = done; picker.current = cur; picker.sources(); picker.open(L"Choose An Icon", 960, 620, owner, true); int n = 0;
    for (int i = 0; i < (int)picker.src.size(); i++) if (!cur.empty() && StrStrI(cur.c_str(), picker.src[i].path.c_str())) n = i; else if (cur.empty() && !cfg.iconStyle.empty() && picker.src[i].name == cfg.iconStyle) n = i; picker.load(n); picker.show();
}

// ---- windows with text boxes ----
struct Boxes : Win {
    std::vector<HWND> ed; HFONT hf = 0; HBRUSH br = CreateSolidBrush(RGB(0x2A, 0x2A, 0x27));
    void add(const Str& v) { HWND e = CreateWindowEx(0, L"EDIT", v.c_str(), WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 10, 10, h, (HMENU)(INT_PTR)(100 + ed.size()), hInst, 0); if (!hf) { LOGFONT f{}; f.lfHeight = -(int)(14 * k); wcscpy_s(f.lfFaceName, L"Segoe UI"); f.lfQuality = CLEARTYPE_QUALITY; hf = CreateFontIndirect(&f); } SendMessage(e, WM_SETFONT, (WPARAM)hf, 0); SendMessage(e, EM_LIMITTEXT, 8000, 0); ed.push_back(e); }
    Str val(int i) { int n = GetWindowTextLength(ed[i]); Str s(n + 1, 0); GetWindowText(ed[i], &s[0], n + 1); s.resize(n); return s; }
    void put(int i, float x, float y, float w) { auto r = R(x, y, w, 32); box(r, C::raised); frame(r, GetFocus() == ed[i] ? C::accent : C::line); SetWindowPos(ed[i], 0, (int)((x + 9) * k), (int)((y + 7) * k), (int)((w - 18) * k), (int)(19 * k), SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS); }
    virtual void okKey() {}
    LRESULT extra(UINT m, WPARAM w, LPARAM, bool& d) override { if (m == WM_CTLCOLOREDIT) { SetTextColor((HDC)w, RGB(0xEC, 0xEB, 0xE6)); SetBkColor((HDC)w, RGB(0x2A, 0x2A, 0x27)); d = true; return (LRESULT)br; } if (m == WM_COMMAND && (HIWORD(w) == EN_SETFOCUS || HIWORD(w) == EN_KILLFOCUS)) redraw(); return 0; }
    void closed() override { ed.clear(); if (hf) DeleteObject(hf); hf = 0; }
};

struct NameBox : Boxes {
    Str prompt; bool ok = false; Str out; void okKey() override { out = val(0); if (out.empty()) return; ok = true; close(); }
    void draw() override { say(prompt, R(20, 16, W - 40, 40), C::muted, 0, 0, true); put(0, 20, 60, W - 40); bool a = button(L"Cancel", R(W - 236, 110, 100, 32)), b2 = button(L"OK", R(W - 128, 110, 108, 32), false, true); if (a) close(); else if (b2) okKey(); }
};
bool askName(HWND owner, const Str& title, const Str& prompt, Str& v) {
    NameBox n; n.prompt = prompt; n.open(title.c_str(), 440, 158, owner); n.add(v); n.show(); SetFocus(n.ed[0]); SendMessage(n.ed[0], EM_SETSEL, 0, -1); MSG m;
    while (n.h && GetMessage(&m, 0, 0, 0)) { if (m.hwnd == n.h || IsChild(n.h, m.hwnd)) { if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN) { n.okKey(); continue; } if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) { n.close(); continue; } } TranslateMessage(&m); DispatchMessage(&m); }
    if (n.ok) v = n.out; return n.ok;
}

struct Editor : Boxes {
    Item it; Pix pic, pic2; bool isNew = false; Str err;
    struct Look { HWND to; UINT ticket; Item it; Str style; Pix p; }; UINT ticket = 0;
    void refresh() {
        bool miss; ticket++; pic = {}; pic2 = {}; Item x = it; if (it.type == IT_SHORTCUT && !ed.empty()) x.target = val(1); bool away = it.type == IT_SHORTCUT && !(netHost(expand(x.target)).empty() && netHost(expand(x.icon)).empty());
        loadItemPix(x, cfg.iconStyle, false, 96, pic, miss, !away); if (it.type == IT_BIN) loadItemPix(x, cfg.iconStyle, true, 96, pic2, miss); redraw(); if (!away) return;
        x.pic.reset(); TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE in, void* v) { CallbackMayRunLong(in); auto* k = (Look*)v; HRESULT co = CoInitializeEx(0, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); bool m; loadItemPix(k->it, k->style, false, 96, k->p, m, netUp(netHost(expand(k->it.target)), 10000, 6000)); if (SUCCEEDED(co)) CoUninitialize(); if (!PostMessage(k->to, WM_APP_ICON, 0, (LPARAM)k)) delete k; }, new Look{ h, ticket, x, cfg.iconStyle }, 0);
    }
    LRESULT extra(UINT m, WPARAM w, LPARAM l, bool& d) override { if (m == WM_APP_ICON) { std::unique_ptr<Look> k((Look*)l); if (k->ticket == ticket && k->p.w) { pic = k->p; redraw(); } d = true; return 0; } return Boxes::extra(m, w, l, d); }
    void save() {
        it.title = val(0); if (it.type == IT_SHORTCUT) { Str t = val(1); if (t.size() > 1 && t.front() == L'"' && t.back() == L'"') t = t.substr(1, t.size() - 2); if (t.empty()) { err = L"Enter what this icon should open."; redraw(); return; } it.target = t; it.args = val(2); it.dir = val(3); }
        for (auto& i : cfg.items) if (i.id == it.id) { rememberForUndo(); it.pic = i.pic; i = it; close(); changed(); dockReloadIcons(); return; } close();
    }
    void okKey() override { save(); }
    void draw() override {
        bool bin = it.type == IT_BIN; box(R(20, 20, 88, 88), C::panel, 10); pix(pic, 40, 40, 48); float x = 124; if (bin) { box(R(116, 20, 88, 88), C::panel, 10); pix(pic2, 136, 40, 48); say(L"Empty", R(20, 88, 88, 18), C::muted, f12.Get(), 1); say(L"Full", R(116, 88, 88, 18), C::muted, f12.Get(), 1); x = 220; }
        if (button(bin ? L"Change Empty Icon…" : L"Change Icon…", R(x, 24, 170, 32))) openPicker(h, it.icon, [this](const Str& s) { it.icon = s; refresh(); });
        if (bin && button(L"Change Full Icon…", R(x, 64, 170, 32))) openPicker(h, it.iconFull, [this](const Str& s) { it.iconFull = s; refresh(); });
        if (button(L"Use Default Icon", bin ? R(x + 180, 24, 150, 32) : R(x, 64, 170, 32))) { it.icon.clear(); it.iconFull.clear(); refresh(); }
        const wchar_t* lab[] = { L"Name", L"Opens", L"Arguments", L"Start In" }; float y = 122; for (int i = 0; i < (int)ed.size(); i++) { say(lab[i], R(20, y, 90, 32)); bool br2 = i == 1 || i == 3; put(i, 110, y, W - 130 - (br2 ? 100 : 0)); if (br2 && button(L"Browse…", R(W - 112, y, 92, 32))) { auto v = pickFiles(h, i == 1 ? L"Choose What To Open" : L"Choose A Folder", i == 3, false); if (!v.empty()) { SetWindowText(ed[i], v[0].c_str()); if (i == 1) refresh(); } } y += 42; }
        if (!bin) { toggle(L"Run As Administrator", L"", 12, y, W - 24, it.admin); y += 38; } if (!err.empty()) say(err, R(20, H - 48, W - 270, 32), C::bad); if (button(L"Cancel", R(W - 236, H - 48, 100, 32))) { close(); return; } if (button(L"Save", R(W - 128, H - 48, 108, 32), false, true)) save();
    }
};
static Editor editor;
void openEditor(UINT id) {
    if (editor.h) { SetForegroundWindow(editor.h); return; } for (auto& i : cfg.items) if (i.id == id) { editor.it = i; editor.err.clear(); bool bin = i.type == IT_BIN; editor.open(L"Edit Icon", 560, bin ? 230.f : 392.f, 0); editor.add(i.title); if (!bin) { editor.add(i.target); editor.add(i.args); editor.add(i.dir); } editor.refresh(); editor.show(); return; }
}

// ---- settings ----
struct Settings : Win {
    int page = 0; std::vector<Backup> list; std::vector<Str> sets; float scroll = 0; bool startup = false, held = false;
    void load() { list = listBackups(60); sets = iconSets(); startup = startsWithWindows(); }
    void live(int r) { if (r == 2) commit(); else if (r == 1) dockLayout(); }
    void draw() override {
        const float SW = 170; t->FillRectangle(R(0, 0, SW, H), c(C::side)); static Pix plain, logo; static UINT32 is = 0; if (!plain.w) { wchar_t me[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH); loadIconFile(Str(me) + L",0", 96, plain); }
        if (is != C::logo) {                            // the bolt is the only coloured part, so how coloured a dot is says how much of it is bolt
            is = C::logo; logo = plain; if (is != C::OWN) for (auto& q : logo.px) { double f = std::min(1., std::max(0., ((int)(q >> 16 & 255) - (int)(q & 255) - 8) / 208.)); if (f <= 0) continue; UINT32 o = q & 0xFF000000; for (int z = 0; z < 24; z += 8) o |= (UINT32)std::min((double)(q >> 24), std::max(0., (double)(q >> z & 255) + f * ((int)(is >> z & 255) - (int)(C::OWN >> z & 255)))) << z; q = o; }
        } pix(logo, 16, 16, 40); say(L"StormDock", R(66, 16, 100, 40), C::text, f13b.Get());
        static const struct { const wchar_t* n; int id; } pg[] = { { L"Dock", 0 },{ L"Glass", 1 },{ L"Appearance", 4 },{ L"Icons", 2 },{ L"Backups", 3 },{ L"Updates", 5 } }; for (int i = 0; i < 6; i++) { bool on = pg[i].id == page; auto r = R(10, 74 + i * 38.f, SW - 20, 34); bool g = hit(r); if (on) box(r, C::accent); else if (in(r)) box(r, 0xFFFFFF, 6, .06f); say(pg[i].n, R(22, 74 + i * 38.f, SW - 40, 34), on ? C::ink : C::text, on ? f13b.Get() : 0); if (g) { page = pg[i].id; scroll = 0; load(); } }
        bool imp = button(L"Import ObjectDock…", R(10, H - 84, SW - 20, 32)); if (button(L"Exit StormDock", R(10, H - 44, SW - 20, 32))) { PostMessage(hMain, WM_CLOSE, 0, 0); return; }
        float x = SW + 16, w = W - x - 16, y = 16, hw = (w - 16) / 2, x2 = x + hw + 16;
        if (page == 0) dockPage(x, x2, y, w, hw); else if (page == 1) glassPage(x, x2, y, w, hw); else if (page == 4) lookPage(x, y, w); else if (page == 2) iconPage(x, y, w); else if (page == 5) updatePage(x, y, w); else backupPage(x, y, w);
        if (imp) { runImport(h, L""); load(); }
    }
    void dockPage(float x, float x2, float y, float w, float hw) {
        head(L"Position", x, y); static const int ed[] = { ABE_TOP, ABE_BOTTOM, ABE_LEFT, ABE_RIGHT }; int cur = 0; for (int i = 0; i < 4; i++) if (ed[i] == cfg.edge) cur = i; int r = choice(x, y + 26, w, { L"Top", L"Bottom", L"Left", L"Right" }, cur); if (r >= 0) { cfg.edge = ed[r]; commit(); } y += 70;
        head(L"Screen", x, y); auto sc = screens(); std::vector<Str> o{ L"Follow Primary Screen" }; int at = 0; for (size_t i = 0; i < sc.size() && i < 4; i++) { o.push_back(sc[i].name + (sc[i].primary && sc.size() < 3 ? L"" : L"")); if (!cfg.primary && sc[i].id == cfg.monitor) at = (int)i + 1; } r = choice(x, y + 26, w, o, !cfg.primary && !at ? -1 : at);
        if (r == 0) { cfg.primary = true; commit(); } else if (r > 0) { cfg.primary = false; cfg.monitor = sc[r - 1].id; commit(); } y += 62; if (!cfg.primary && !at) { say(L"The chosen screen isn't connected. The dock is on the primary screen until it's back.", R(x + 8, y, w, 20), C::muted, f12.Get()); y += 22; } y += 8;
        head(L"Showing", x, y); r = choice(x, y + 26, w, { L"Auto-Hide", L"Always On Top", L"Always Visible", L"On The Desktop" }, cfg.mode); if (r >= 0) { cfg.mode = r; commit(); } const wchar_t* ex[] = { L"Slides in when the pointer touches the screen edge.", L"Always showing, over other windows.", L"Always showing, and maximised windows stop at the dock.", L"Other windows can cover the dock." }; say(ex[cfg.mode], R(x + 8, y + 60, w, 20), C::muted, f12.Get()); y += 90;
        float l = y, q = y; live(slider(L"Icon Size", L" px", x, l, hw, cfg.size, 20, 96)); l += 48; if (cfg.zoom < cfg.size) cfg.zoom = cfg.size; live(slider(L"Zoomed Size", L" px", x, l, hw, cfg.zoom, 20, 160)); l += 48; live(slider(L"Zoom Reach", L"", x, l, hw, cfg.spread, 10, 60)); l += 48; live(slider(L"Space Between Icons", L" px", x, l, hw, cfg.spacing, 0, 30)); l += 48; live(slider(L"Separator Width", L"%", x, l, hw, cfg.sepWidth, 10, 120)); l += 48; live(slider(L"Gap From Screen Edge", L" px", x, l, hw, cfg.gap, 0, 40)); l += 48;
        if (cfg.mode == MODE_AUTOHIDE) { live(slider(L"Wait Before Showing", L" ms", x, l, hw, cfg.showDelay, 0, 1500)); l += 48; live(slider(L"Wait Before Hiding", L" ms", x, l, hw, cfg.hideDelay, 0, 3000)); }
        auto tg = [&](const Str& s, const Str& sub, bool& v) { bool z = toggle(s, sub, x2, q, hw, v); q += sub.empty() ? 36 : 48; return z; };
        if (tg(L"Lock The Dock", L"Icons can't be added or dragged", cfg.locked)) commit(); if (tg(L"Zoom On Hover", L"", cfg.zoomOn)) commit(); if (tg(L"Bounce When Clicked", L"", cfg.bounce)) commit(); if (tg(L"Smoke Puff When Dragged Off", L"", cfg.puff)) commit(); if (tg(L"Show Names", L"", cfg.labels)) commit(); if (tg(L"Running Indicators", L"Checked every 3 seconds while showing", cfg.indicators)) commit(); if (tg(L"Hide For Full-Screen Apps", L"", cfg.hideFull)) commit(); if (tg(L"Hardware Acceleration", L"Draws on the graphics card", cfg.gpu)) commit(); if (tg(L"Start With Windows", L"", startup)) { setStartWithWindows(startup); startup = startsWithWindows(); }
    }
    void glassPage(float x, float x2, float y, float w, float hw) {
        Glass& g = cfg.glass; head(L"Style", x, y); int r = choice(x, y + 26, w, { L"Windows 7 Aero", L"My Aero Glass (ObjectDock)" }, g.preset < 2 ? g.preset : -1); if (r >= 0) { g = glassPreset(r); commit(); } y += 72;
        head(L"Colour", x, y); y += 28; static const struct { const wchar_t* n; COLORREF c; } sw[] = { { L"Aero Blue", RGB(0x50,0x7A,0x9E) },{ L"Sky", RGB(0x74,0xB8,0xFC) },{ L"Twilight", RGB(0,0x46,0xAD) },{ L"Sea", RGB(0x32,0xCD,0xCD) },{ L"Leaf", RGB(0x14,0xA6,0) },{ L"Lime", RGB(0x97,0xD9,0x37) },{ L"Sun", RGB(0xFA,0xDC,0x0E) },{ L"Pumpkin", RGB(0xFF,0x9C,0) },{ L"Ruby", RGB(0xCE,0x0F,0x0F) },{ L"Fuchsia", RGB(0xFF,0,0x99) },{ L"Blush", RGB(0xFC,0xC7,0xF8) },{ L"Violet", RGB(0x6E,0x3B,0xA1) },{ L"Lavender", RGB(0x8D,0x5A,0x94) },{ L"Taupe", RGB(0x98,0x84,0x4C) },{ L"Chocolate", RGB(0x4F,0x1B,0x1B) },{ L"Slate", RGB(0x55,0x55,0x55) },{ L"Frost", RGB(0xFC,0xFC,0xFC) } };
        Str nm; const float z = 27, s = z + 6; for (int i = 0; i < 17; i++) { auto q = R(x + 8 + i * s, y, z, z); bool go = hit(q); UINT32 v = GetRValue(sw[i].c) << 16 | GetGValue(sw[i].c) << 8 | GetBValue(sw[i].c); box(q, v); bool on = !g.matchWindows && g.tint == sw[i].c; frame(q, on ? C::text : C::line, 6, on ? 2.5f : 1); if (in(q) || (on && nm.empty())) nm = sw[i].n; if (go) { g.tint = sw[i].c; g.matchWindows = false; g.preset = 2; commit(); } }
        y += 32; say(nm, R(x + 8, y, 200, 20), C::muted, f12.Get()); y += 24; if (button(L"Another Colour…", R(x + 8, y, 150, 32))) { static COLORREF cust[16]; CHOOSECOLOR cc{ sizeof cc, h }; cc.rgbResult = g.tint; cc.lpCustColors = cust; cc.Flags = CC_FULLOPEN | CC_RGBINIT; if (ChooseColor(&cc)) { g.tint = cc.rgbResult; g.matchWindows = false; g.preset = 2; commit(); } } bool mw = g.matchWindows; if (toggle(L"Match The Windows Colour", L"", x2, y, hw, mw)) { g.matchWindows = mw; g.preset = 2; commit(); } y += 48;
        auto sl = [&](const Str& n, const Str& u, float X, float Y, int& v, int hi) { int k2 = slider(n, u, X, Y, hw, v, 0, hi); if (k2) g.preset = 2; live(k2); }; int see = 100 - g.intensity, was = see; { int k2 = slider(L"Transparency", L"%", x, y, hw, see, 0, 100); if (see != was) g.intensity = 100 - see; if (k2) g.preset = 2; live(k2); }
        sl(L"Blur", L"%", x2, y, g.blur, 100); y += 50; sl(L"Shine", L"%", x, y, g.shine, 100); sl(L"Border", L"%", x2, y, g.border, 100); y += 50; sl(L"Shadow", L"%", x, y, g.shadow, 100); sl(L"Rounded Corners", L" px", x2, y, g.radius, 24); y += 56; bool cl = g.classic; if (toggle(L"Plain Grey Border", L"The flat border and shadow from your ObjectDock theme", x, y, w, cl)) { g.classic = cl; g.preset = 2; commit(); } y += 56;
        if (!transparencyOn()) { box(R(x, y, w, 66), C::panel, 8); say(cfg.mode == MODE_AUTOHIDE ? L"Windows' transparency effects are off, so StormDock blurs a snapshot taken as it slides in. Turn them on for live blur." : L"Windows' transparency effects are off, so there is no blur in this mode. Turn them on, or use Auto-Hide.", R(x + 12, y + 14, w - 190, 44), C::muted, 0, 0, true); if (button(L"Open Windows Setting", R(x + w - 168, y + 17, 156, 32))) ShellExecute(0, 0, L"ms-settings:colors", 0, 0, SW_SHOWNORMAL); }
    }
    void lookPage(float x, float y, float w) {
        head(L"Accent Colour", x, y); say(L"Used in StormDock's windows, and on the dock for running indicators and where a dropped icon will go.", R(x + 8, y + 22, w, 20), C::muted, f12.Get()); y += 56;
        int now = cfg.accent < 0 ? (int)C::OWN : cfg.accent, at = -1, over = -1; const float z = 34, s = 46; auto take = [&](int v) { v = v == (int)C::OWN ? -1 : v; if (v != cfg.accent) { cfg.accent = v; commit(); } };
        for (int i = 0; i < 10; i++) { auto q = R(x + 8 + i * s, y, z, z); if ((int)ACCENTS[i].c == now) at = i; bool go = hit(q, z / 2); if (in(q)) over = i; D2D1_ELLIPSE e{ { q.left + z / 2, q.top + z / 2 }, z / 2 - 4, z / 2 - 4 }; t->FillEllipse(e, c(ACCENTS[i].c)); if (at == i || in(q)) { e.radiusX = e.radiusY = z / 2 - 1; t->DrawEllipse(e, c(C::text, at == i ? 1.f : .35f), 2); } if (go) take((int)ACCENTS[i].c); }
        if (at < 0) { D2D1_ELLIPSE e{ { x + 8 + 10 * s + z / 2, y + z / 2 }, z / 2 - 4, z / 2 - 4 }; t->FillEllipse(e, c((UINT32)now)); e.radiusX = e.radiusY = z / 2 - 1; t->DrawEllipse(e, c(C::text), 2); }
        y += 42; wchar_t own[40]; swprintf_s(own, L"Your Own (#%06X)", now); int n = over >= 0 ? over : at; say(n < 0 ? Str(own) : Str(ACCENTS[n].n) + (n ? L"" : L" (StormDock's Own)"), R(x + 8, y, w, 20), C::muted, f12.Get()); y += 32;
        if (button(L"Another Colour…", R(x + 8, y, 150, 32))) { static COLORREF cust[16]; CHOOSECOLOR cc{ sizeof cc, h }; cc.rgbResult = RGB(now >> 16 & 255, now >> 8 & 255, now & 255); cc.lpCustColors = cust; cc.Flags = CC_FULLOPEN | CC_RGBINIT; if (ChooseColor(&cc)) take(GetRValue(cc.rgbResult) << 16 | GetGValue(cc.rgbResult) << 8 | GetBValue(cc.rgbResult)); }
        if (cfg.accent >= 0 && button(L"StormDock's Own", R(x + 166, y, 150, 32))) take(-1);
        y += 56; head(L"Icon Text", x, y); say(L"The name shown when you point at an icon.", R(x + 8, y + 22, w, 20), C::muted, f12.Get()); y += 50; float hw = (w - 16) / 2, x2 = x + hw + 16;
        // how it will look, on something like a wallpaper
        auto pv = R(x + 8, y, w - 16, 84); { D2D1_GRADIENT_STOP g[] = { { 0, D2D1::ColorF(0x1D3B57) },{ .55f, D2D1::ColorF(0x5B8DB8) },{ 1, D2D1::ColorF(0xDCE9F2) } }; ComPtr<ID2D1GradientStopCollection> gc; ComPtr<ID2D1LinearGradientBrush> gb; t->CreateGradientStopCollection(g, 3, &gc); t->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ pv.left, 0 }, { pv.right, 0 }), gc.Get(), &gb); if (gb) t->FillRoundedRectangle(D2D1::RoundedRect(pv, 8, 8), gb.Get()); }
        if (cfg.labels) { t->PushAxisAlignedClip(pv, D2D1_ANTIALIAS_MODE_ALIASED); const wchar_t* eg[] = { L"Recycle Bin", L"My Computer" }; for (int i = 0; i < 2; i++) { float a, e; auto l = labelMake(eg[i], 1, a, e); float cx = pv.left + (pv.right - pv.left) * (i ? .75f : .25f), cy = (pv.top + pv.bottom) / 2; if (l) labelDraw(t.Get(), l.Get(), { cx - a / 2, cy - e / 2, cx + a / 2, cy + e / 2 }, 1); } t->PopAxisAlignedClip(); }
        else { box(R(pv.left + 12, pv.top + 26, 190, 32), C::bg, 6, .8f); say(L"Names are turned off.", R(pv.left + 22, pv.top + 26, 180, 32)); if (button(L"Show Names", R(pv.left + 212, pv.top + 26, 110, 32), false, true)) { cfg.labels = true; commit(); } }
        y += 96; live(slider(L"Text Size", L" px", x, y, hw, cfg.labelSize, 8, 48)); if (toggle(L"Show Background", L"", x2, y + 6, hw, cfg.labelBox)) commit(); y += 56;
        Str fn = cfg.labelFont.empty() ? L"Segoe UI" : cfg.labelFont; if (cfg.labelWeight >= 700) fn += L" Bold"; else if (cfg.labelWeight >= 600) fn += L" Semibold"; else if (cfg.labelWeight <= 350) fn += L" Light"; if (cfg.labelItalic) fn += L" Italic";
        if (button(L"Change Font…", R(x + 8, y, 150, 32))) pickFont(); say(fn, R(x + 170, y, w - 330, 32), C::muted);
        Config d; if ((cfg.labelFont != d.labelFont || cfg.labelSize != d.labelSize || cfg.labelWeight != d.labelWeight || cfg.labelItalic != d.labelItalic || cfg.labelStretch != d.labelStretch || cfg.labelBox != d.labelBox || cfg.labelText != d.labelText || cfg.labelBack != d.labelBack) && button(L"StormDock's Own", R(x + w - 158, y, 150, 32))) { cfg.labelFont = d.labelFont; cfg.labelSize = d.labelSize; cfg.labelWeight = d.labelWeight; cfg.labelItalic = d.labelItalic; cfg.labelStretch = d.labelStretch; cfg.labelBox = d.labelBox; cfg.labelText = d.labelText; cfg.labelBack = d.labelBack; commit(); } y += 42;
        auto col = [&](const Str& s, float X, int& v) { if (button(s, R(X + 8, y, 170, 32)) && pickColour(v)) commit(); auto q = R(X + 188, y + 4, 24, 24); box(q, (UINT32)v); frame(q, C::muted); wchar_t z[12]; swprintf_s(z, L"#%06X", v); say(z, R(X + 220, y, 80, 32), C::muted, f12.Get()); };
        col(L"Text Colour…", x, cfg.labelText); if (cfg.labelBox) col(L"Background Colour…", x2, cfg.labelBack);
    }
    bool pickColour(int& v) { static COLORREF cust[16]; CHOOSECOLOR cc{ sizeof cc, h }; cc.rgbResult = RGB(v >> 16 & 255, v >> 8 & 255, v & 255); cc.lpCustColors = cust; cc.Flags = CC_FULLOPEN | CC_RGBINIT; if (!ChooseColor(&cc)) return false; v = GetRValue(cc.rgbResult) << 16 | GetGValue(cc.rgbResult) << 8 | GetBValue(cc.rgbResult); return true; }
    void pickFont() {           // Windows' own font window; it and the dock name fonts differently, so convert both ways
        ComPtr<IDWriteGdiInterop> gi; ComPtr<IDWriteFontCollection> all; ComPtr<IDWriteFontFamily> fam; ComPtr<IDWriteFont> f; LOGFONTW lf{}; BOOL ok; UINT32 at; dwrite->GetGdiInterop(&gi); dwrite->GetSystemFontCollection(&all); if (!gi || !all) return; Str now = cfg.labelFont.empty() ? L"Segoe UI" : cfg.labelFont;
        if (SUCCEEDED(all->FindFamilyName(now.c_str(), &at, &ok)) && ok && SUCCEEDED(all->GetFontFamily(at, &fam)) && SUCCEEDED(fam->GetFirstMatchingFont((DWRITE_FONT_WEIGHT)cfg.labelWeight, (DWRITE_FONT_STRETCH)cfg.labelStretch, cfg.labelItalic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, &f))) gi->ConvertFontToLOGFONT(f.Get(), &lf, &ok); else wcscpy_s(lf.lfFaceName, L"Segoe UI");
        HDC dc = GetDC(h); int dy = GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(h, dc); lf.lfHeight = -MulDiv(cfg.labelSize, dy, 96); CHOOSEFONT cf{ sizeof cf, h }; cf.lpLogFont = &lf; cf.nSizeMin = 6; cf.nSizeMax = 36; cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOVERTFONTS | CF_SCALABLEONLY | CF_FORCEFONTEXIST | CF_LIMITSIZE | CF_NOSCRIPTSEL; if (!ChooseFont(&cf)) return;
        f.Reset(); fam.Reset(); ComPtr<IDWriteLocalizedStrings> nm; wchar_t s[120]; UINT32 li = 0; if (FAILED(gi->CreateFontFromLOGFONT(&lf, &f)) || FAILED(f->GetFontFamily(&fam)) || FAILED(fam->GetFamilyNames(&nm))) { ask(h, L"That Font Can't Be Used", L"StormDock can't draw with it. Nothing was changed, so try another one.", { L"OK" }); return; }
        nm->FindLocaleName(L"en-us", &li, &ok); if (!ok) li = 0; if (FAILED(nm->GetString(li, s, 120))) return; cfg.labelFont = s; cfg.labelWeight = lf.lfWeight >= 700 ? std::max(700, (int)f->GetWeight()) : (int)f->GetWeight(); cfg.labelStretch = f->GetStretch(); cfg.labelItalic = f->GetStyle() != DWRITE_FONT_STYLE_NORMAL || lf.lfItalic; cfg.labelSize = std::min(48, std::max(8, MulDiv(cf.iPointSize, 96, 720))); commit();
    }
    void iconPage(float x, float y, float w) {
        head(L"Folders, Drives And The Recycle Bin", x, y); say(L"Which icons to use when you haven't chosen one yourself.", R(x + 8, y + 22, w, 20), C::muted, f12.Get()); y += 48; std::vector<Str> o{ L"Windows Default" }; o.insert(o.end(), sets.begin(), sets.end());
        head(L"", x, y); float top = y, vh = H - y - 60; if (wheel && mx > x) scroll -= wheel * .6f; float tot = (float)((o.size() + 2) / 3) * 38; scroll = std::min(std::max(0.f, tot - vh), std::max(0.f, scroll)); t->PushAxisAlignedClip(R(x - 4, top - 4, w + 8, vh + 4), D2D1_ANTIALIAS_MODE_ALIASED); float bw = (w - 12) / 3;
        for (size_t i = 0; i < o.size(); i++) { float yy = top + (i / 3) * 38 - scroll; if (yy < top - 34 || yy > top + vh) continue; bool on = i ? cfg.iconStyle == o[i] : cfg.iconStyle.empty(); if (button(o[i], R(x + (i % 3) * (bw + 6), yy, bw, 32), on) && my < top + vh) { cfg.iconStyle = i ? o[i] : L""; commit(); dockReloadIcons(); } } t->PopAxisAlignedClip();
        if (button(L"Import Icons…", R(x, H - 44, 150, 32), false, true)) importIconsMenu(h, [this] { load(); }); if (button(L"Open Icon Folder", R(x + 158, H - 44, 150, 32))) { SHCreateDirectoryEx(0, iconSetDir(L"").c_str(), 0); ShellExecute(0, 0, iconSetDir(L"").c_str(), 0, 0, SW_SHOWNORMAL); }
    }
    void backupPage(float x, float y, float w) {
        head(L"Backups", x, y); say(L"A copy is kept after every change. The newest 300 stay, then the last one from each day.", R(x + 8, y + 22, w, 20), C::muted, f12.Get()); y += 48; float vh = H - y - 104; if (wheel && mx > x) scroll -= wheel * .6f; scroll = std::min(std::max(0.f, list.size() * 38.f - vh), std::max(0.f, scroll)); int go = -1;
        t->PushAxisAlignedClip(R(x, y, w, vh), D2D1_ANTIALIAS_MODE_ALIASED); for (int i = 0; i < (int)list.size(); i++) { float yy = y + i * 38 - scroll; if (yy < y - 38 || yy > y + vh) continue; box(R(x, yy, w - 8, 34), C::panel); say(list[i].when, R(x + 12, yy, 170, 34)); say(std::to_wstring(list[i].items) + L" Items", R(x + 190, yy, 120, 34), C::muted); if (!i) say(L"Now", R(x + 320, yy, 60, 34), C::accent); else if (button(L"Restore", R(x + w - 104, yy + 3, 90, 28)) && my < y + vh && my > y) go = i; } t->PopAxisAlignedClip();
        float b2 = H - 92; say(L"Second backup folder: " + (cfg.backupDir.empty() ? Str(L"None") : cfg.backupDir), R(x + 8, b2, w, 28), C::muted); if (button(cfg.backupDir.empty() ? L"Add Second Folder…" : L"Change Second Folder…", R(x, H - 44, 180, 32))) { auto v = pickFiles(h, L"Choose A Second Backup Folder", true, false); if (!v.empty()) { cfg.backupDir = v[0]; commit(); load(); } } if (!cfg.backupDir.empty() && button(L"Stop Using It", R(x + 188, H - 44, 120, 32))) { cfg.backupDir.clear(); commit(); load(); } if (button(L"Open Backup Folder", R(x + w - 160, H - 44, 152, 32))) ShellExecute(0, 0, backupFolder().c_str(), 0, 0, SW_SHOWNORMAL);
        if (go > 0) { Str s; Config n; if (readTextFile(list[go].path, s) && fromText(s, n)) { rememberForUndo(); cfg = n; changed(); dockReloadIcons(); binChanged(); load(); again = true; } else ask(h, L"That Backup Can't Be Read", L"Nothing was changed. Try another one.", { L"OK" }); }
    }
    void updatePage(float x, float y, float w) {
        head(L"New Versions", x, y); static const int md[] = { 2, 1, 0 }; int r = choice(x, y + 26, w, { L"Install Automatically", L"Tell Me First", L"Off" }, 2 - cfg.updates); if (r >= 0 && md[r] != cfg.updates) { cfg.updates = md[r]; commit(); }
        const wchar_t* ex[] = { L"StormDock never looks by itself. Check Now still works.", L"Looks once a day and tells you. Nothing is installed until you press Update.", L"Looks once a day, and installs once you've been away from the PC for 5 minutes. The dock restarts by itself." }; say(ex[cfg.updates], R(x + 8, y + 60, w, 20), C::muted, f12.Get()); y += 96;
        UpdateLook u = updateLook(); float ph = u.folder ? 168.f : u.bad ? 130.f : 112.f; box(R(x, y, w, ph), C::panel, 8); say(Str(L"StormDock ") + appVersion, R(x + 14, y + 10, w - 28, 22), C::text, f13b.Get()); say(u.status, R(x + 14, y + 34, w - 28, ph - 80), u.bad ? C::bad : C::muted, 0, 0, true); float bx = x + 14, by = y + ph - 44; bool go = false;
        if (!u.busy) { if (!u.newer.empty()) { go = button(L"Update To " + u.newer, R(bx, by, 150, 32), false, true); bx += 158; } if (!u.folder) { if (button(L"Check Now", R(bx, by, 110, 32))) updateCheck(); } else { if (button(L"Open Folder", R(bx, by, 110, 32))) { wchar_t me[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH); PathRemoveFileSpec(me); ShellExecute(0, 0, me, 0, 0, SW_SHOWNORMAL); } } }
        if (button(L"See Releases On GitHub", R(x + w - 184, by, 170, 32))) ShellExecute(0, 0, L"https://github.com/Link1565v2/StormDock-Public/releases", 0, 0, SW_SHOWNORMAL); if (go) updateInstall(); y += ph + 20; if (u.notes.empty()) return;
        head(L"What's New In " + u.notesFor, x, y); y += 28; float vh = H - y - 16; ComPtr<IDWriteTextLayout> l; f13->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING); f13->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR); f13->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP); dwrite->CreateTextLayout(u.notes.c_str(), (UINT)u.notes.size(), f13.Get(), w - 28, 100000, &l); if (!l) return; DWRITE_TEXT_METRICS tm; l->GetMetrics(&tm);
        if (wheel && mx > x) scroll -= wheel * .6f; if (key == VK_NEXT) scroll += vh; if (key == VK_PRIOR) scroll -= vh; scroll = std::min(std::max(0.f, tm.height - vh), std::max(0.f, scroll)); t->PushAxisAlignedClip(R(x, y, w, vh), D2D1_ANTIALIAS_MODE_ALIASED); t->DrawTextLayout({ x + 8, y - scroll }, l.Get(), c(C::text)); t->PopAxisAlignedClip();
        if (tm.height > vh) { float th = std::max(30.f, vh * vh / tm.height); box(R(x + w - 6, y + scroll / (tm.height - vh) * (vh - th), 5, th), 0x5A5A53, 3); }
    }
    void closed() override { if (held) { held = false; dockHoldOpen(false); } }
};
static Settings settings;
void openSettings(int page) { settings.page = page; settings.load(); if (settings.h) { ShowWindow(settings.h, SW_RESTORE); SetForegroundWindow(settings.h); settings.redraw(); return; } settings.open(L"StormDock Settings", 780, 660, 0); settings.held = true; dockHoldOpen(true); settings.show(); }
void uiRefresh() { if (settings.h) { if (settings.page == 3) settings.load(); settings.redraw(); } }
bool uiOpen() { return settings.h || editor.h || picker.h; }
bool uiMessage(MSG* m) {        // Tab, Enter and Escape in the editor's text boxes
    if (!editor.h || m->message != WM_KEYDOWN || !IsChild(editor.h, m->hwnd)) return false; if (m->wParam == VK_ESCAPE) { editor.close(); return true; } if (m->wParam == VK_RETURN) { editor.save(); return true; }
    if (m->wParam == VK_TAB) { int n = (int)editor.ed.size(), i = 0; while (i < n && editor.ed[i] != m->hwnd) i++; bool sh = GetKeyState(VK_SHIFT) & 0x8000; i += sh ? -1 : 1; if (i < 0 || i >= n) { SetFocus(editor.h); editor.focus = sh ? editor.count - 1 : 0; editor.showFocus = true; editor.redraw(); } else { SetFocus(editor.ed[i]); SendMessage(editor.ed[i], EM_SETSEL, 0, -1); } return true; } return false;
}
