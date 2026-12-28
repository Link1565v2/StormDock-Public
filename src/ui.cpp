// The settings window, icon picker and item editor, drawn in the Storm colours. Each window redraws itself whole and reads
// its input while drawing, so what is on screen is always what the settings say.
#include "common.h"
#include <set>

enum { WM_UI_RUN = WM_APP + 61 };         // something a background thread has finished, to be done on the window's own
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
        static bool reg = false; if (!reg) { WNDCLASSEX c{ sizeof c }; c.hInstance = hInst; c.lpszClassName = L"StormDockUi"; c.lpfnWndProc = proc; c.hCursor = LoadCursor(0, IDC_ARROW); c.style = CS_DBLCLKS; c.hIcon = LoadIcon(hInst, MAKEINTRESOURCE(3)); c.hIconSm = (HICON)LoadImage(hInst, MAKEINTRESOURCE(3), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0); RegisterClassEx(&c); reg = true; }
        POINT p; GetCursorPos(&p); if (owner) { RECT r; GetWindowRect(owner, &r); p = { (r.left + r.right) / 2, (r.top + r.bottom) / 2 }; } MONITORINFO m{ sizeof m }; GetMonitorInfo(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST), &m);
        DWORD st = WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN | (sizable ? WS_THICKFRAME | WS_MAXIMIZEBOX : 0); h = CreateWindowEx(0, L"StormDockUi", title, st, m.rcWork.left, m.rcWork.top, 100, 100, owner, 0, hInst, this);
        k = GetDpiForWindow(h) / 96.f; RECT r{ 0, 0, (LONG)(w * k), (LONG)(ht * k) }; AdjustWindowRectExForDpi(&r, st, FALSE, 0, GetDpiForWindow(h)); int cx = std::min(r.right - r.left, m.rcWork.right - m.rcWork.left), cy = std::min(r.bottom - r.top, m.rcWork.bottom - m.rcWork.top);
        SetWindowPos(h, 0, (m.rcWork.left + m.rcWork.right - cx) / 2, (m.rcWork.top + m.rcWork.bottom - cy) / 2, cx, cy, SWP_NOZORDER); BOOL on = TRUE; DwmSetWindowAttribute(h, 20, &on, sizeof on); COLORREF cap = RGB(0x1C, 0x1A, 0x16); DwmSetWindowAttribute(h, 35, &cap, sizeof cap); taskbarIcon(h); if (owner) EnableWindow(owner, FALSE);
    }
    void show() { ShowWindow(h, SW_SHOW); SetForegroundWindow(h); }
    std::vector<std::unique_ptr<std::function<void()>>> waiting;       // results that came while it was drawing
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
        while (!waiting.empty() && h) { auto v = std::move(waiting); waiting.clear(); for (auto& f : v) if (h) (*f)(); }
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
        if (m == WM_UI_RUN) { std::unique_ptr<std::function<void()>> f((std::function<void()>*)l); if (s->drawing) s->waiting.push_back(std::move(f)); else (*f)(); return 0; } bool done = false; LRESULT q = s->extra(m, w, l, done); if (done) return q;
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
        case WM_DESTROY: taskbarApart(h, false); break;
        case WM_NCDESTROY: SetWindowLongPtr(h, GWLP_USERDATA, 0); s->h = 0; s->t.Reset(); s->b.Reset(); s->waiting.clear(); s->focus = s->active = -1; s->closed(); return 0;
        }
        return DefWindowProc(h, m, w, l);
    }
};

static void commit() { rememberForUndo(); changed(); }

// ---- where backups go ----
static bool backupSecondIs(HWND h, const Str& f) { if (sameFolder(f, backupFolder())) { ask(h, L"That's Your Main Backup Folder", L"A second copy is only a help somewhere else, such as another drive or PC.", { L"OK" }); return false; } cfg.backupDir = f; commit(); return true; }
static void backupGo(HWND h, const Str& to) {
    Str from = backupFolder(), err; if (sameFolder(from, to)) return; int n = (int)backupFiles(from).size(), c = 1; bool still = sameFolder(from, backupUsual());
    if (n) { c = ask(h, L"Move Your Backups Too?", L"From now on backups go in:\n" + to + L"\n\nThere " + (n == 1 ? Str(L"is 1 file") : L"are " + std::to_wstring(n) + L" files") + L" in the folder used until now:\n" + from + L"\n\n" + (still ? L"If you leave them there, you can still restore them from here." : L"If you leave them there they stay safe, but you can't restore them from here."), { L"Move Them", L"Leave Them There", L"Cancel" }); if (c < 0 || c == 2) return; }
    if (!backupSetFolder(to, c == 0, err)) ask(h, L"The Backup Folder Wasn't Changed", err, { L"OK" }, true);
}
static void backupChoose(HWND h) {
    for (;;) {
        auto v = pickFiles(h, L"Choose Where Backups Go", true, false); if (v.empty()) return; Str to = v[0]; while (to.size() > 3 && to.back() == L'\\') to.pop_back();
        if (!netHost(to).empty()) { int c = ask(h, L"That Folder Is On Another PC", L"The main backup is written after every change, so it has to be on this PC. A folder on the network can hold the second copy instead, which waits when the other PC is off.", { L"Use It For The Second Copy", L"Choose Another Folder\u2026", L"Cancel" }); if (c == 0) backupSecondIs(h, to); if (c == 1) continue; return; }
        if (to.size() <= 3 || _wcsicmp(PathFindFileName(to.c_str()), L"StormDock Backups") && !PathIsDirectoryEmpty(to.c_str()) && backupFiles(to).empty()) to += (to.back() == L'\\' ? L"" : L"\\") + Str(L"StormDock Backups");       // a folder of their own, not loose among other things
        if (!cfg.backupDir.empty() && sameFolder(to, cfg.backupDir)) { if (ask(h, L"That's Your Second Backup Folder", L"Two copies in one place are no safer than one.", { L"Choose Another Folder\u2026", L"Cancel" }) == 0) continue; return; }
        if (sameFolder(to, dataDir) || !_wcsnicmp(to.c_str(), (dataDir + L"\\").c_str(), dataDir.size() + 1)) { int c = ask(h, L"That's Where Your Settings Are", L"If that folder is lost, the backups are lost with it. Another folder is safer.", { L"Choose Another Folder\u2026", L"Use It Anyway", L"Cancel" }, true); if (c == 0) continue; if (c != 1) return; }
        backupGo(h, to); return;
    }
}

// ---- importing icons ----
static Str cleanName(Str s) { for (auto& c : s) if (wcschr(L"\\/:*?\"<>|", c)) c = L'-'; while (!s.empty() && (s.back() == L' ' || s.back() == L'.')) s.pop_back(); return s; }
static void looseFiles(const Str& d, std::vector<Str>& out) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((d + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) out.push_back(d + L"\\" + f.cFileName); while (FindNextFile(h, &f)); FindClose(h); }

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
    Str prompt, err; bool ok = false; Str out; std::function<Str(const Str&)> wrong; void okKey() override { out = val(0); if (wrong) { while (!out.empty() && iswspace(out.back())) out.pop_back(); while (!out.empty() && iswspace(out[0])) out.erase(0, 1); err = wrong(out); if (!err.empty()) { redraw(); SetFocus(ed[0]); return; } } if (out.empty()) return; ok = true; close(); }
    void draw() override { say(prompt, R(20, 16, W - 40, 40), C::muted, 0, 0, true); put(0, 20, 60, W - 40); if (!err.empty()) say(err, R(20, 98, W - 40, 22), C::bad, f12.Get()); bool a = button(L"Cancel", R(W - 236, H - 48, 100, 32)), b2 = button(L"OK", R(W - 128, H - 48, 108, 32), false, true); if (a) close(); else if (b2) okKey(); }
};
bool askName(HWND owner, const Str& title, const Str& prompt, Str& v, std::function<Str(const Str&)> wrong) {
    NameBox n; n.prompt = prompt; n.wrong = wrong; n.open(title.c_str(), 440, wrong ? 176.f : 158.f, owner); n.add(v); n.show(); UpdateWindow(n.h); SetFocus(n.ed[0]); SendMessage(n.ed[0], EM_SETSEL, 0, 0); SendMessage(n.ed[0], EM_SETSEL, 0, -1); MSG m;      // drawing gives the box its real width; only then can the text sit right in it
    while (n.h && GetMessage(&m, 0, 0, 0)) { if (m.hwnd == n.h || IsChild(n.h, m.hwnd)) { if (m.message == WM_KEYDOWN && m.wParam == VK_RETURN) { n.okKey(); continue; } if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE) { n.close(); continue; } } TranslateMessage(&m); DispatchMessage(&m); }
    if (n.h) { n.close(); PostQuitMessage(0); } if (n.ok) v = n.out; return n.ok;       // StormDock was told to close while this was open: pass that on, or it never would
}

#include "setupsui.h"
#include "skinsui.h"
#include "iconsui.h"

// ---- icon picker ----
static std::vector<Str> iconsIn(const Str& p) { std::vector<Str> specs; std::vector<Str> f; looseFiles(p, f); std::sort(f.begin(), f.end(), [](const Str& a, const Str& b) { return StrCmpLogicalW(a.c_str(), b.c_str()) < 0; }); for (auto& x : f) if (isPicture(x)) specs.push_back(x); else if (isIconLibrary(x)) { int n = iconCount(x); for (int k = 0; k < n; k++) specs.push_back(x + L"," + std::to_wstring(k)); } return specs; }
struct Picker : Win {
    struct Src { Str name, path; int kind; Str group, label; bool loose = false, own = false; }; std::vector<Src> src; int cur = -1, sel = -1; float scroll = 0, sideScroll = 0; std::vector<Str> specs; std::map<Str, ComPtr<ID2D1Bitmap>> pics; PicLoader loader; bool looking = false, listing = false; UINT ticket = 0; Str current, note; std::function<void(const Str&)> done; bool browsing = false; std::function<void()> imported;      // browsing: opened from the Icons page, to look round and put pictures on the dock
    void useOn(const Str& s) {
        HMENU m = CreatePopupMenu(); std::vector<std::pair<UINT, bool>> to; auto add = [&](const Item& i, Str n, bool full) { Str e; for (auto c : n) { e += c; if (c == L'&') e += c; } to.push_back({ i.id, full }); AppendMenu(m, 0, to.size(), e.c_str()); };
        bool any = false; for (auto& d : cfg.docks) { bool said = cfg.docks.size() == 1; auto head = [&] { if (said) return; said = true; if (any) AppendMenu(m, MF_SEPARATOR, 0, 0); Str e; for (auto c : dockName(d)) { e += c; if (c == L'&') e += c; } AppendMenu(m, MF_GRAYED, 0, e.c_str()); };
            for (auto& i : d.items) { if (i.type == IT_SEPARATOR) continue; head(); any = true; Str n = i.title.empty() ? Str(PathFindFileName(i.target.c_str())) : i.title; if (i.type == IT_SHORTCUT) add(i, n.empty() ? L"Unnamed" : n, false); else if (i.type == IT_BIN) { add(i, L"Recycle Bin (Empty)", false); add(i, L"Recycle Bin (Full)", true); } } }
        if (to.empty()) { DestroyMenu(m); note = cfg.docks.empty() ? L"There's no dock to put it on. Add one in Settings \u203A Docks." : L"There's nothing on a dock to put it on yet."; again = true; return; } POINT p; GetCursorPos(&p); wchar_t name[200] = L""; int c = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, h, 0); if (c) GetMenuString(m, c, name, 200, MF_BYCOMMAND); DestroyMenu(m); again = true; if (!c) return;
        if (auto* i = itemBy(to[c - 1].first)) { rememberForUndo(); (to[c - 1].second ? i->iconFull : i->icon) = s; changed(); dockReloadIcons(); Str n; for (wchar_t* q = name; *q; q++) { n += *q; if (*q == L'&' && q[1] == L'&') q++; } note = n + L" now has this icon."; }
    }
    void load(int i) {
        cur = i; sel = -1; scroll = 0; specs.clear(); pics.clear(); listing = false; UINT n = ++ticket; if (i < 0) return; int z = (int)(44 * k); listing = true;
        loader.begin(h, [z](PicLoader::Got& g) { loadIconFile(g.key, z, g.p); }, [this](PicLoader::Got& g) { ComPtr<ID2D1Bitmap> m; if (g.p.w && t) t->CreateBitmap(D2D1::SizeU(g.p.w, g.p.h), g.p.px.data(), g.p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); if (pics.size() > 3000) pics.clear(); pics[g.key] = m; redraw(); });
        Str p = src[i].path; int kind = src[i].kind; later(h, [this, p, kind, n] { auto v = std::make_shared<std::vector<Str>>(); if (kind == 0) { int c = iconCount(p); for (int k = 0; k < c; k++) v->push_back(p + L"," + std::to_wstring(k)); } else *v = iconsIn(p); return std::function<void()>([this, v, n] {
            if (n != ticket) return; listing = false; specs.swap(*v); for (size_t k = 0; k < specs.size(); k++) if (!_wcsicmp(specs[k].c_str(), current.c_str())) { sel = (int)k; int cols = std::max(1, (int)((W - 236) / 68)); scroll = std::max(0.f, (k / cols) * 68.f - 200); } redraw(); }); });
    }
    void sources(const Str& want) {         // want: the set to open, or "" for the one the current icon is in
        looking = true; later(h, [this, want] {
            auto v = std::make_shared<std::vector<Src>>(); for (auto& r : iconSetRows()) v->push_back({ r.name, iconSetDir(r.name), 1, r.group, r.label, r.loose }); wchar_t sd[MAX_PATH]; GetSystemDirectory(sd, MAX_PATH);
            for (auto n : { L"ddores", L"wmploc", L"setupapi", L"accessibilitycpl", L"mmcndmgr", L"netshell", L"compstui", L"pifmgr", L"moricons", L"imageres", L"shell32" }) { Str p = Str(sd) + L"\\" + n + L".dll"; if (iconCount(p) > 0) v->push_back({ Str(n) + L".dll", p, 0 }); }
            return std::function<void()>([this, v, want] {
                looking = false; if (cur >= 0 && cur < (int)src.size() && src[cur].own) { Src mine = src[cur]; src.swap(*v); src.push_back(mine); cur = (int)src.size() - 1; redraw(); return; }      // a file was opened with Browse meanwhile: stay on it
                src.swap(*v); int n = 0; for (int i = 0; i < (int)src.size(); i++) if (!want.empty() ? src[i].kind == 1 && src[i].name == want : !current.empty() ? StrStrI(current.c_str(), (src[i].path + (src[i].kind ? L"\\" : L"")).c_str()) != 0 : !cfg.iconStyle.empty() && src[i].name == cfg.iconStyle) n = i;
                sideScroll = std::max(0.f, n * 30.f - 200); load(src.empty() ? -1 : n); redraw(); });
        });
    }
    void draw() override {
        const float SW = 210, foot = 60; t->FillRectangle(R(0, 0, SW, H), c(C::side)); float y = 12 - sideScroll, listH = H - foot - 44;
        t->PushAxisAlignedClip(R(0, 0, SW, listH), D2D1_ANTIALIAS_MODE_ALIASED); int go = -1;
        for (int i = 0; i < (int)src.size(); i++) {
            const Src& e = src[i]; bool in_ = !e.group.empty(); if (!i || e.kind != src[i - 1].kind || _wcsicmp(e.group.c_str(), src[i - 1].group.c_str())) { if (i) y += 8; say(!e.kind ? Str(L"In Windows") : in_ ? e.group : Str(L"Your Icon Sets"), R(16, y, SW - 24, 22), in_ ? C::accent : C::muted, in_ ? f13b.Get() : f12.Get()); y += 24; }
            auto r = R(8, y, SW - 16, 28); if (y > -28 && y < listH) { bool g = hit(r) && my < listH; if (i == cur) box(r, C::accent, 6); else if (in(r) && my < listH) box(r, 0xFFFFFF, 6, .06f); say(e.loose ? Str(L"Main Folder") : e.kind ? e.label : e.name, R(in_ ? 28.f : 18.f, y, SW - (in_ ? 46.f : 36.f), 28), i == cur ? C::ink : C::text, i == cur ? f13b.Get() : 0); if (g) go = i; } y += 30;
        }
        t->PopAxisAlignedClip(); float sideMax = std::max(0.f, y + sideScroll - listH); if (wheel && mx < SW) sideScroll = std::min(sideMax, std::max(0.f, sideScroll - wheel * .6f)), again = true; if (go >= 0) load(go);
        if (button(L"Import Icons…", R(12, listH + 6, SW - 24, 32))) { importIconsMenu(h, [this](const Str& show) { Str was = !show.empty() ? show : cur >= 0 && src[cur].kind ? src[cur].name : L""; if (cur >= 0) src[cur].own = false; sources(was); if (imported) imported(); }); again = true; }
        const float cell = 68, X = SW + 12, gw = W - X - 14; int cols = std::max(1, (int)(gw / cell)); float vh = H - foot; int rows = ((int)specs.size() + cols - 1) / cols; float mxs = std::max(0.f, rows * cell + 20 - vh); if (wheel && mx >= SW) scroll -= wheel * .9f; 
        if (key == VK_NEXT) scroll += vh; if (key == VK_PRIOR) scroll -= vh; if (key == VK_HOME) scroll = 0; if (key == VK_END) scroll = mxs; scroll = std::min(mxs, std::max(0.f, scroll)); if (specs.empty()) say(looking || listing ? L"Looking\u2026" : cur < 0 ? L"Choose a set on the left." : L"No icons here.", R(X, 40, gw, 24), C::muted, 0, 1);
        t->PushAxisAlignedClip(R(SW, 0, W - SW, vh), D2D1_ANTIALIAS_MODE_ALIASED); int hv = -1; Str pick; std::vector<Str> need;
        for (int i = (int)(scroll / cell) * cols; i < (int)specs.size(); i++) {
            float x = X + (i % cols) * cell, yy = 10 + (i / cols) * cell - scroll; if (yy > vh) break; auto r = R(x + 2, yy + 2, cell - 4, cell - 4); bool over = in(r) && my < vh; if (pressed && over) { sel = i; note.clear(); if (dbl) pick = specs[i]; } if (i == sel) { box(r, C::accent, 8, .25f); frame(r, C::accent, 8, 1.5f); } else if (over) { box(r, 0xFFFFFF, 8, .07f); hv = i; }
            auto p = pics.find(specs[i]); if (p == pics.end()) { need.push_back(specs[i]); box(R(x + 20, yy + 20, 28, 28), 0xFFFFFF, 6, .04f); } else if (p->second) t->DrawBitmap(p->second.Get(), R(x + 12, yy + 12, 44, 44)); else say(L"?", r, C::muted, f20.Get(), 1);
        }
        loader.need(need); t->PopAxisAlignedClip(); if (mxs > 0) { float th = std::max(30.f, vh * vh / (rows * cell + 20)); box(R(W - 9, scroll / mxs * (vh - th), 5, th), 0x5A5A53, 3); }
        t->FillRectangle(R(SW, H - foot, W - SW, foot), c(C::side)); int nm = hv >= 0 ? hv : sel; if (!note.empty()) say(note, R(X, H - foot, W - X - 390, foot)); else if (nm >= 0) say(PathFindFileName(specs[nm].c_str()), R(X, H - foot, W - X - 390, foot), C::muted); 
        bool browse = button(L"Browse…", R(W - 366, H - 46, 100, 32)), cancel = button(browsing ? L"Close" : L"Cancel", R(W - 258, H - 46, 100, 32)), ok = button(browsing ? L"Put On Dock\u2026" : L"Use This Icon", R(W - 150, H - 46, 136, 32), false, true);
        if (browse) { auto v = pickFiles(h, L"Choose An Icon, Picture Or .dll File", false, false, L"Icons And Libraries\0*.ico;*.dll;*.exe;*.icl;*.mun;*.cpl;*.png;*.jpg;*.bmp;*.gif\0All Files\0*.*\0"); if (!v.empty()) { if (isPicture(v[0])) pick = v[0]; else if (iconCount(v[0])) { src.push_back({ PathFindFileName(v[0].c_str()), v[0], 0, L"", L"", false, true }); load((int)src.size() - 1); again = true; } else ask(h, L"No Icons In That File", L"Choose a .dll, .exe or .ico file that holds icons.", { L"OK" }); } }
        if (browsing && nm < 0 && note.empty() && !specs.empty()) say(L"Click an icon, then Put On Dock.", R(X, H - foot, W - X - 390, foot), C::muted); if (cancel) { close(); return; } if (ok && sel >= 0) pick = specs[sel]; if (!pick.empty() && browsing) { useOn(pick); return; } if (!pick.empty()) { auto d = done; close(); d(pick); }
    }
    void closed() override { loader.end(); ticket++; src.clear(); cur = -1; pics.clear(); specs.clear(); done = nullptr; imported = nullptr; browsing = false; note.clear(); }
};
static Picker picker;
void openPicker(HWND owner, const Str& cur, std::function<void(const Str&)> done) {
    if (picker.h) { SetForegroundWindow(picker.h); return; } picker.done = done; picker.current = cur; picker.open(L"Choose An Icon", 960, 620, owner, true); picker.sources(L""); picker.show();
}

static void browseSet(HWND owner, const Str& name, std::function<void()> imported) {
    if (picker.h) { SetForegroundWindow(picker.h); return; } picker.browsing = true; picker.imported = imported; picker.current.clear(); picker.open(L"Icon Sets", 960, 620, owner, true); picker.sources(name); picker.show();
}

struct Editor : Boxes {
    Item it; Pix pic, pic2; bool isNew = false; Str err;
    struct Look { HWND to; UINT ticket; Item it; Str style; Pix p; }; UINT ticket = 0;
    void refresh() {
        bool miss; ticket++; pic = {}; pic2 = {}; Item x = it; if (it.type == IT_SHORTCUT && !ed.empty()) x.target = val(1); bool away = it.type == IT_SHORTCUT && !(netHost(expand(x.target)).empty() && netHost(expand(x.icon)).empty());
        loadItemPix(x, iconLook(), false, 96, pic, miss, !away); if (it.type == IT_BIN) loadItemPix(x, iconLook(), true, 96, pic2, miss); redraw(); if (!away) return;
        x.pic.reset(); TrySubmitThreadpoolCallback([](PTP_CALLBACK_INSTANCE in, void* v) { CallbackMayRunLong(in); auto* k = (Look*)v; HRESULT co = CoInitializeEx(0, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE); bool m; loadItemPix(k->it, k->style, false, 96, k->p, m, netUp(netHost(expand(k->it.target)), 10000, 6000)); if (SUCCEEDED(co)) CoUninitialize(); if (!PostMessage(k->to, WM_APP_ICON, 0, (LPARAM)k)) delete k; }, new Look{ h, ticket, x, iconLook() }, 0);
    }
    LRESULT extra(UINT m, WPARAM w, LPARAM l, bool& d) override { if (m == WM_APP_ICON) { std::unique_ptr<Look> k((Look*)l); if (k->ticket == ticket && k->p.w) { pic = k->p; redraw(); } d = true; return 0; } return Boxes::extra(m, w, l, d); }
    void save() {
        it.title = val(0); if (it.type == IT_SHORTCUT) { Str t = val(1); if (t.size() > 1 && t.front() == L'"' && t.back() == L'"') t = t.substr(1, t.size() - 2); if (t.empty()) { err = L"Enter what this icon should open."; redraw(); return; } it.target = t; it.args = val(2); it.dir = val(3); }
        if (auto* i = itemBy(it.id)) { rememberForUndo(); it.pic = i->pic; it.checking = i->checking; *i = it; close(); changed(); dockReloadIcons(); return; } close();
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
    if (editor.h) { SetForegroundWindow(editor.h); return; } if (auto* at = itemBy(id)) { const Item i = *at; editor.it = i; editor.err.clear(); bool bin = i.type == IT_BIN; editor.open(L"Edit Icon", 560, bin ? 230.f : 392.f, 0); editor.add(i.title); if (!bin) { editor.add(i.target); editor.add(i.args); editor.add(i.dir); } editor.refresh(); editor.show(); return; }
}

// ---- settings ----
struct Settings : Win {
    int page = 0; std::vector<Backup> list; std::vector<SavedSetup> setups; Str setupTold, lastTheme[2]; std::vector<Str> sets; std::vector<SetRow> rows; bool setsRead = false; UINT setsTicket = 0; PicLoader loader; std::vector<Str> need; float scroll = 0; bool startup = false;
    void load() { if (page == 8) setups = setupList(setupTold); if (page == 9) { skins = skinsAll(); apps = skinApps(); } list = listBackups(60); startup = startsWithWindows(); if (h) iconsLoad(); }
    void iconsLoad() {          // which sets there are, and their pictures, off to one side
        UINT n = ++setsTicket; later(h, [this, n] { auto v = std::make_shared<std::vector<SetRow>>(iconSetRows()); return std::function<void()>([this, v, n] { if (n != setsTicket) return; rows = *v; sets.clear(); for (auto& r : rows) sets.push_back(r.name); setsRead = true; peeks.clear(); winPeeks.clear(); int z = (int)(32 * k);
            loader.begin(h, [z](PicLoader::Got& g) {
                if (g.key[0] == L'#') { size_t c = g.key.find(L'|'); int im = _wtoi(g.key.c_str() + 1); for (int i = 0; i < windowsIconCount; i++) if (windowsIcons[i].im == im) g.n = windowsIcon(windowsIcons[i], g.key.substr(c + 1), z, g.p); return; }
                auto v = iconsIn(iconSetDir(g.key)); g.n = (int)v.size(); bool ok = false; if (iconSetIsStyle(g.key)) { Item i; i.type = IT_BIN; bool miss; ok = loadItemPix(i, g.key, true, z, g.p, miss); } for (size_t i = 0; !ok && i < v.size() && i < 5; i++) ok = loadIconFile(v[i], z, g.p);
            }, [this](PicLoader::Got& g) {
                ComPtr<ID2D1Bitmap> m; if (g.p.w && t) t->CreateBitmap(D2D1::SizeU(g.p.w, g.p.h), g.p.px.data(), g.p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m);
                if (g.key[0] != L'#') { peeks[g.key] = { m, g.n }; redraw(); return; } if (g.key.substr(g.key.find(L'|') + 1) == winLook) winPeeks[_wtoi(g.key.c_str() + 1)] = { m, g.n }; redraw();
            }); redraw(); }); });
    }

    int forWhat = 0, glassFor = 0, fenceTab = 0;       // themes: both, the dock, fences; glass: the dock, fences
    int dockSel = 0;                                   // which dock Settings is on. Looked up each time, as docks come and go while this is open
    DockCfg* sel() { auto* d = dockBy(dockSel); if (!d && !cfg.docks.empty()) d = &cfg.docks[0]; dockSel = d ? d->id : 0; return d; }
    static Str amp(const Str& s) { Str e; for (auto c : s) { e += c; if (c == L'&') e += c; } return e; }
    void pickDock(float x, float y, float w, float ht = 28) {         // the drop-down that says which dock
        auto* d = sel(); if (!d) return; auto r = R(x, y, w, ht); bool go = button(L"", r); say(dockName(*d) + (d->hidden ? L"  (Hidden)" : L""), { r.left + 12, r.top, r.right - 28, r.bottom }, C::text, f13b.Get()); say(L"\u25BE", { r.right - 26, r.top, r.right - 8, r.bottom }, C::muted, 0, 1); if (!go) return;
        HMENU m = CreatePopupMenu(); std::vector<int> ids; for (auto& k : cfg.docks) { ids.push_back(k.id); AppendMenu(m, k.id == dockSel ? MF_CHECKED : 0, ids.size(), (amp(dockName(k)) + (k.hidden ? L"  (Hidden)" : L"")).c_str()); } POINT p{ (LONG)(r.left * this->k), (LONG)(r.bottom * this->k) }; ClientToScreen(h, &p); int c = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, h, 0); DestroyMenu(m); if (c) { dockSel = ids[c - 1]; lastTheme[0].clear(); } again = true;
    }
    void addDock() { if (dockTooMany(h)) return; rememberForUndo(); int n = dockAdd(dockSel); if (!n) return; dockSel = n; changed(); dockReveal(true, n); again = true; }
    void moreDock(float x, float y) {
        auto* d = sel(); if (!d) return; int id = d->id; HMENU m = CreatePopupMenu(); AppendMenu(m, 0, 1, L"Rename\u2026"); AppendMenu(m, 0, 2, L"Duplicate"); AppendMenu(m, 0, 3, d->hidden ? L"Show This Dock" : L"Hide This Dock"); if (dockShares(id)) { AppendMenu(m, MF_SEPARATOR, 0, 0); AppendMenu(m, 0, 4, L"Nearer To The Edge"); AppendMenu(m, 0, 5, L"Further From The Edge"); } AppendMenu(m, MF_SEPARATOR, 0, 0); AppendMenu(m, 0, 6, L"Remove This Dock\u2026");
        POINT p{ (LONG)(x * k), (LONG)(y * k) }; ClientToScreen(h, &p); int c = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, h, 0); DestroyMenu(m); again = true;
        if (c == 1) dockRename(h, id); else if (c == 2) { if (!dockTooMany(h)) { rememberForUndo(); int n = dockCopy(id); if (n) { dockSel = n; changed(); dockReveal(true, n); } } } else if (c == 3) { if (auto* k2 = dockBy(id)) dockSetHidden(id, !k2->hidden); } else if (c == 4 || c == 5) dockMove(id, c == 4 ? -1 : 1); else if (c == 6) dockRemove(h, id);
    }
    void live(int r) { if (r == 2) commit(); else if (r == 1) { dockLayout(); fencesApply(); } }
    void draw() override {
        const float SW = 170; t->FillRectangle(R(0, 0, SW, H), c(C::side)); static Pix plain, logo; static UINT32 is = 0; if (!plain.w) { wchar_t me[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH); loadIconFile(Str(me) + L",-3", 96, plain); }
        if (is != C::logo) {                            // the bolt is the only coloured part, so how coloured a dot is says how much of it is bolt
            is = C::logo; logo = plain; if (is != C::OWN) for (auto& q : logo.px) { double f = std::min(1., std::max(0., ((int)(q >> 16 & 255) - (int)(q & 255) - 8) / 208.)); if (f <= 0) continue; UINT32 o = q & 0xFF000000; for (int z = 0; z < 24; z += 8) o |= (UINT32)std::min((double)(q >> 24), std::max(0., (double)(q >> z & 255) + f * ((int)(is >> z & 255) - (int)(C::OWN >> z & 255)))) << z; q = o; }
        } pix(logo, 16, 16, 40); say(L"StormDock", R(66, 16, 100, 40), C::text, f13b.Get());
        static const struct { const wchar_t* n; int id; } pg[] = { { L"Docks", 0 },{ L"Themes", 7 },{ L"Window Skins", 9 },{ L"Glass", 1 },{ L"Appearance", 4 },{ L"Icons", 2 },{ L"Fences", 6 },{ L"Saved Setups", 8 },{ L"Backups", 3 },{ L"Updates", 5 } }; for (int i = 0; i < 10; i++) { bool on = pg[i].id == page; auto r = R(10, 74 + i * 38.f, SW - 20, 34); bool g = hit(r); if (on) box(r, C::accent); else if (in(r)) box(r, 0xFFFFFF, 6, .06f); say(pg[i].n, R(22, 74 + i * 38.f, SW - 40, 34), on ? C::ink : C::text, on ? f13b.Get() : 0); if (g) { page = pg[i].id; scroll = 0; load(); } }
        bool imp = button(L"Import ObjectDock…", R(10, H - 84, SW - 20, 32)); if (button(L"Exit StormDock", R(10, H - 44, SW - 20, 32))) { PostMessage(hMain, WM_CLOSE, 0, 0); return; }
        float x = SW + 16, w = W - x - 16, y = 16, hw = (w - 16) / 2, x2 = x + hw + 16;
        if (page == 0) dockPage(x, x2, y, w, hw); else if (page == 7) themePage(x, y, w); else if (page == 1) glassPage(x, x2, y, w, hw); else if (page == 4) lookPage(x, y, w); else if (page == 2) iconPage(x, y, w); else if (page == 5) updatePage(x, y, w); else if (page == 6) fencePage(x, x2, y, w, hw); else if (page == 8) setupPage(x, y, w); else if (page == 9) skinPage(x, y, w); else backupPage(x, y, w);
        if (imp) { runImport(h, L""); load(); }
    }
    void everyDock(float x, float x2, float y, float hw) { if (toggle(L"Hardware Acceleration", L"Draws docks on the graphics card", x, y, hw, cfg.gpu)) commit(); if (toggle(L"Start With Windows", L"Docks, fences and the rest", x2, y, hw, startup)) { setStartWithWindows(startup); startup = startsWithWindows(); } }
    void dockPage(float x, float x2, float y, float w, float hw) {
        auto* sd = sel();
        if (!sd) {
            head(L"No Docks", x, y); say(L"There are no docks. StormDock keeps running by the clock, with fences, window skins and updates working as before.", R(x + 8, y + 28, w - 16, 44), C::text, 0, 0, true); if (button(L"Add A Dock", R(x + 8, y + 80, 130, 32), false, true)) { addDock(); return; } if (button(L"Restore A Backup\u2026", R(x + 146, y + 80, 160, 32))) { page = 3; scroll = 0; load(); return; } y += 140; head(L"StormDock", x, y); everyDock(x, x2, y + 26, hw); return;
        }
        pickDock(x, y, 214, 32); if (sd->hidden && button(L"Show This Dock", R(x + 222, y, 130, 32), false, true)) { dockSetHidden(sd->id, false); return; } if (button(L"Add A Dock", R(x + w - 208, y, 116, 32))) { addDock(); return; } if (button(L"More\u2026", R(x + w - 84, y, 84, 32))) { moreDock(x + w - 84, y + 32); return; } y += 44; DockCfg& dk = *sd; if (!dk.hidden && dockShares(dk.id)) say(L"It shares this edge, so the docks sit in rows", R(x + 100, y, w - 108, 22), C::muted, f12.Get(), 2);
        head(L"Position", x, y); static const int ed[] = { ABE_TOP, ABE_BOTTOM, ABE_LEFT, ABE_RIGHT }; int cur = 0; for (int i = 0; i < 4; i++) if (ed[i] == dk.edge) cur = i; int r = choice(x, y + 26, w, { L"Top", L"Bottom", L"Left", L"Right" }, cur); if (r >= 0) { dk.edge = ed[r]; commit(); } y += 70;
        head(L"Screen", x, y); auto sc = screens(); std::vector<Str> o{ L"Follow Primary Screen" }; int at = 0; for (size_t i = 0; i < sc.size() && i < 4; i++) { o.push_back(sc[i].name + (sc[i].primary && sc.size() < 3 ? L"" : L"")); if (!dk.primary && sc[i].id == dk.monitor) at = (int)i + 1; } r = choice(x, y + 26, w, o, !dk.primary && !at ? -1 : at);
        if (r == 0) { dk.primary = true; commit(); } else if (r > 0) { dk.primary = false; dk.monitor = sc[r - 1].id; commit(); } y += 62; if (!dk.primary && !at) { say(L"The chosen screen isn't connected. The dock is on the primary screen until it's back.", R(x + 8, y, w, 20), C::muted, f12.Get()); y += 22; } y += 8;
        head(L"Showing", x, y); r = choice(x, y + 26, w, { L"Auto-Hide", L"Always On Top", L"Always Visible", L"On The Desktop" }, dk.mode); if (r >= 0) { dk.mode = r; commit(); } const wchar_t* ex[] = { L"Slides in when the pointer touches the screen edge.", L"Always showing, over other windows.", L"Always showing, and maximised windows stop at the dock.", L"Other windows can cover the dock." }; say(ex[dk.mode], R(x + 8, y + 60, w, 20), C::muted, f12.Get()); y += 90;
        float l = y, q = y; live(slider(L"Icon Size", L" px", x, l, hw, dk.size, 20, 96)); l += 44; if (dk.zoom < dk.size) dk.zoom = dk.size; live(slider(L"Zoomed Size", L" px", x, l, hw, dk.zoom, 20, 160)); l += 44; live(slider(L"Zoom Reach", L"", x, l, hw, dk.spread, 10, 60)); l += 44; live(slider(L"Space Between Icons", L" px", x, l, hw, dk.spacing, 0, 30)); l += 44; live(slider(L"Separator Width", L"%", x, l, hw, dk.sepWidth, 10, 120)); l += 44; live(slider(L"Gap From Screen Edge", L" px", x, l, hw, dk.gap, 0, 40)); l += 44;
        if (dk.mode == MODE_AUTOHIDE) { live(slider(L"Wait Before Showing", L" ms", x, l, hw, dk.showDelay, 0, 1500)); l += 44; live(slider(L"Wait Before Hiding", L" ms", x, l, hw, dk.hideDelay, 0, 3000)); }
        auto tg = [&](const Str& s, const Str& sub, bool& v) { bool z = toggle(s, sub, x2, q, hw, v); q += sub.empty() ? 36 : 48; return z; };
        if (tg(L"Lock The Dock", L"Icons can't be added or dragged", dk.locked)) commit(); if (tg(L"Zoom On Hover", L"", dk.zoomOn)) commit(); if (tg(L"Bounce When Clicked", L"", dk.bounce)) commit(); if (tg(L"Smoke Puff When Dragged Off", L"", dk.puff)) commit(); if (tg(L"Show Names", L"", dk.labels)) commit(); if (tg(L"Running Indicators", L"Checked every 3 seconds while showing", dk.indicators)) commit(); if (tg(L"Hide For Full-Screen Apps", L"", dk.hideFull)) commit(); head(L"StormDock", x, H - 80); everyDock(x, x2, H - 56, hw);
    }
    void sample(D2D1_RECT_F r, Glass g) {      // a little dock on something like a wallpaper
        { D2D1_GRADIENT_STOP s[] = { { 0, D2D1::ColorF(0x2B6CB0) },{ .5f, D2D1::ColorF(0x63A9DE) },{ 1, D2D1::ColorF(0x2F7F5B) } }; ComPtr<ID2D1GradientStopCollection> gc; ComPtr<ID2D1LinearGradientBrush> gb; t->CreateGradientStopCollection(s, 3, &gc); t->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ r.left, r.top }, { r.left + 12, r.bottom }), gc.Get(), &gb); if (gb) t->FillRoundedRectangle(D2D1::RoundedRect(r, 5, 5), gb.Get()); }
        t->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED); D2D1_RECT_F bar{ r.left + 16, r.top + 17, r.right - 16, r.bottom - 8 }; g.radius = (int)(g.radius * .8f); if (auto f = glassFace(t.Get(), bar, ABE_BOTTOM, true, g, 0, {})) drawGlass(t.Get(), bar, bar, ABE_BOTTOM, true, g, f.Get()); static const UINT32 ic[] = { 0xF2B632, 0x4FA3E3, 0xE2574C }; float z = 17, x = (r.left + r.right) / 2 - z * 1.5f - 6, y = bar.bottom - z - 5;
        for (int i = 0; i < 3; i++) { auto q = R(x + i * (z + 6), y, z, z); box(q, ic[i], 4); box({ q.left + 1, q.top + 1, q.right - 1, q.top + z * .48f }, 0xFFFFFF, 3, .32f); } t->PopAxisAlignedClip();
    }
    Str themeIdea(bool fe) { auto* d = sel(); const Glass& g = fe || !d ? cfg.fenceGlass : d->glass; Str n = g.preset != 2 ? Str(glassName(g.preset)) : lastTheme[fe]; if (n.empty()) return L"My Theme"; for (int i = 0; i < glassThemeCount; i++) if (n == glassThemes[i].name) return L"My " + n; return n; }        // changed from one of their own: offer to save over that
    void themePage(float x, float y, float w) {
        // 0 every dock and the fences, 1 the dock that's picked, 2 fences, 3 every dock
        auto* sd = sel(); bool many = cfg.docks.size() > 1; if (!sd) forWhat = 2; else if (!many && forWhat == 3) forWhat = 1; static const int fw[] = { 0, 3, 1, 2 }, f1[] = { 0, 1, 2 }; int at = 0; for (int i = 0; i < (many ? 4 : 3); i++) if ((many ? fw : f1)[i] == forWhat) at = i;
        head(L"Use A Theme For", x, y); int r = !sd ? choice(x, y + 26, w / 3, { L"Fences" }, 0) : many ? choice(x, y + 26, w, { L"Docks And Fences", L"Every Dock", L"One Dock", L"Fences Only" }, at) : choice(x, y + 26, w, { L"Dock And Fences", L"Dock Only", L"Fences Only" }, at); if (r >= 0 && sd) forWhat = (many ? fw : f1)[r]; if (many && forWhat == 1) pickDock(x + 130, y - 6, w - 130 - 218); sd = sel();
        if (button(L"Save This Look As A Theme\u2026", R(x + w - 210, y - 6, 210, 28))) { bool fe = !sd || forWhat == 2 && !cfg.fenceMatch; themeSave(h, fe, themeIdea(fe), forWhat == 2 && !fe && dockBy(cfg.fenceDock) ? cfg.fenceDock : dockSel); return; } y += 70; const wchar_t* gn[] = { L"StormDock", L"ObjectDock Style", L"RocketDock And RK Launcher Style", L"Your Own" }; float gap = 8, bw = (w - 3 * gap) / 4, bh = 64; int take = -1;
        const Glass& fg = cfg.fenceMatch ? fenceDockGlass() : cfg.fenceGlass; auto all = [&](int id) { for (auto& d : cfg.docks) if (d.glass.preset != id) return false; return true; }; std::vector<GlassTheme> th(glassThemes, glassThemes + glassThemeCount); for (auto& k : cfg.themes) th.push_back({ k.id, k.name.c_str(), 3 }); int dots = 0; float top = y, vh = H - y, full = 25; for (int g = 0; g < 4; g++) { int n = 0; for (auto& k : th) n += k.group == g; if (n) full += 25 + (n + 3) / 4 * (bh + 26) + 4; } if (wheel && mx > x) scroll -= wheel * .6f; scroll = std::min(std::max(0.f, full - vh), std::max(0.f, scroll)); y -= scroll; t->PushAxisAlignedClip(R(x - 5, top - 3, w + 10, vh + 3), D2D1_ANTIALIAS_MODE_ALIASED);
        for (int q0 = 0; q0 < 4; q0++) { int g = (q0 + 3) % 4; if (g == 3 && cfg.themes.empty()) continue;        // their own come first
            head(gn[g], x, y); y += 25; int n = 0; for (int i = 0; i < (int)th.size(); i++) if (th[i].group == g) {
                if (n && n % 4 == 0) y += bh + 26; auto q = R(x + n % 4 * (bw + gap), y, bw, bh); if (q.bottom + 22 < top) { n++; continue; } bool on = forWhat == 0 ? all(th[i].id) && fg.preset == th[i].id : forWhat == 3 ? all(th[i].id) : (forWhat == 1 ? sd->glass.preset : fg.preset) == th[i].id; bool go = hit({ q.left, std::max(top, q.top), q.right, q.bottom + (g == 3 ? 0 : 22) }); sample(q, glassPreset(th[i].id)); if (on) frame({ q.left - 1, q.top - 1, q.right + 1, q.bottom + 1 }, C::accent, 6, 3); else if (in({ q.left, q.top, q.right, q.bottom + 22 })) frame(q, C::text, 5, 1.5f); say(th[i].name, { q.left - 2, q.bottom, q.right + (g == 3 ? -26.f : 2.f), q.bottom + 22 }, on ? C::accent : C::text, f12.Get(), 1); if (g == 3 && q.bottom > top && button(L"\u22EF", R(q.right - 26, q.bottom + 2, 26, 19))) dots = th[i].id; if (go) take = th[i].id; n++;
            } y += bh + 30;
        }
        say(L"Colour, clearness and the rest can be changed in Glass. Trays are for docks; fences take the same surface.", R(x + 8, y - 2, w - 8, 20), C::muted, f12.Get()); t->PopAxisAlignedClip(); if (full > vh) { float sh = std::max(30.f, vh * vh / full); box(R(W - 9, top + scroll / (full - vh) * (vh - sh), 5, sh), 0x5A5A53, 3); } if (dots) { themeMenu(h, dots); return; }
        if (take >= 0) { Glass n = glassPreset(take); if (forWhat != 2) for (auto& d : cfg.docks) if (forWhat != 1 || d.id == dockSel) { if (forWhat && cfg.fenceMatch && &fenceDockGlass() == &d.glass) { cfg.fenceGlass = d.glass; cfg.fenceMatch = false; } d.glass = n; } if (forWhat == 0) cfg.fenceMatch = true; if (forWhat == 2) { cfg.fenceGlass = n; cfg.fenceMatch = false; } commit(); }
    }
    void glassPage(float x, float x2, float y, float w, float hw) {
        auto* sd = sel(); bool many = cfg.docks.size() > 1; if (!sd) glassFor = 1; head(L"Glass For", x, y); int r = sd ? choice(x, y + 26, w, { many ? L"A Dock" : L"The Dock", L"Fences" }, glassFor) : choice(x, y + 26, w / 2, { L"Fences" }, 0); if (r >= 0 && sd) glassFor = r; if (many && glassFor == 0) { pickDock(x + w - 260, y - 6, 260); sd = sel(); } y += 66; bool fe = glassFor == 1;
        if (fe && sd) { bool m = cfg.fenceMatch; if (toggle(many ? L"Same As A Dock" : L"Same As The Dock", m ? L"Turn this off to give fences a look of their own" : L"Fences have a look of their own", x, y, w, m)) { if (!m) cfg.fenceGlass = fenceDockGlass(); cfg.fenceMatch = m; commit(); } y += 52; if (cfg.fenceMatch) {
            auto* like = dockBy(cfg.fenceDock); if (!like) like = &cfg.docks[0]; int lid = like->id; if (many) { std::vector<Str> n; std::vector<int> ids; int cur = 0; for (auto& d : cfg.docks) { if (d.id == lid) cur = (int)n.size(); n.push_back(dockName(d)); ids.push_back(d.id); } say(L"Fences take their look from:", R(x + 8, y, w, 24), C::muted, f12.Get()); y += 26; for (size_t i = 0; i < n.size(); i += 4) { std::vector<Str> row(n.begin() + i, n.begin() + std::min(n.size(), i + 4)); int k2 = choice(x, y, n.size() > 4 ? (w + 6) * row.size() / 4 - 6 : w, row, cur - (int)i); if (k2 >= 0) { cfg.fenceDock = ids[i + k2]; lid = cfg.fenceDock; commit(); } y += 38; } y += 10; }
            if (button(L"Change The Dock's Glass", R(x + 8, y, 190, 32))) { glassFor = 0; dockSel = lid; } if (button(L"Fence Text And Headings", R(x + 206, y, 190, 32))) { page = 6; fenceTab = 1; } return; } }
        int on = dockSel; auto now = [&]() -> Glass* { if (fe) return &cfg.fenceGlass; auto* d = dockBy(on); return d ? &d->glass : 0; }; Glass& g = *now();       // now(): asked again after a window has been up, as the dock may have gone
        if (g.preset != 2) lastTheme[fe] = glassName(g.preset); say(Str(L"Theme: ") + glassName(g.preset), R(x + 8, y, w - 330, 28), C::muted); if (button(L"Save As A Theme\u2026", R(x + w - 308, y, 150, 28))) { themeSave(h, fe, themeIdea(fe), dockSel); return; } if (button(L"Choose A Theme\u2026", R(x + w - 150, y, 150, 28))) { page = 7; forWhat = fe ? 2 : cfg.fenceMatch && !many ? 0 : 1; return; } y += 38;
        head(L"Colour", x, y); y += 28; static const struct { const wchar_t* n; COLORREF c; } sw[] = { { L"Aero Blue", RGB(0x50,0x7A,0x9E) },{ L"Sky", RGB(0x74,0xB8,0xFC) },{ L"Twilight", RGB(0,0x46,0xAD) },{ L"Sea", RGB(0x32,0xCD,0xCD) },{ L"Leaf", RGB(0x14,0xA6,0) },{ L"Lime", RGB(0x97,0xD9,0x37) },{ L"Sun", RGB(0xFA,0xDC,0x0E) },{ L"Pumpkin", RGB(0xFF,0x9C,0) },{ L"Ruby", RGB(0xCE,0x0F,0x0F) },{ L"Fuchsia", RGB(0xFF,0,0x99) },{ L"Blush", RGB(0xFC,0xC7,0xF8) },{ L"Violet", RGB(0x6E,0x3B,0xA1) },{ L"Lavender", RGB(0x8D,0x5A,0x94) },{ L"Taupe", RGB(0x98,0x84,0x4C) },{ L"Chocolate", RGB(0x4F,0x1B,0x1B) },{ L"Slate", RGB(0x55,0x55,0x55) },{ L"Frost", RGB(0xFC,0xFC,0xFC) } };
        Str nm; const float z = 27, s = z + 6; for (int i = 0; i < 17; i++) { auto q = R(x + 8 + i * s, y, z, z); bool go = hit(q); UINT32 v = GetRValue(sw[i].c) << 16 | GetGValue(sw[i].c) << 8 | GetBValue(sw[i].c); box(q, v); bool on = !g.matchWindows && g.tint == sw[i].c; frame(q, on ? C::text : C::line, 6, on ? 2.5f : 1); if (in(q) || (on && nm.empty())) nm = sw[i].n; if (go) { g.tint = sw[i].c; g.matchWindows = false; g.preset = 2; commit(); } }
        y += 32; say(nm, R(x + 8, y, 200, 20), C::muted, f12.Get()); y += 24; if (button(L"Another Colour…", R(x + 8, y, 150, 32))) { static COLORREF cust[16]; CHOOSECOLOR cc{ sizeof cc, h }; cc.rgbResult = g.tint; cc.lpCustColors = cust; cc.Flags = CC_FULLOPEN | CC_RGBINIT; if (ChooseColor(&cc)) if (auto* q = now()) { q->tint = cc.rgbResult; q->matchWindows = false; q->preset = 2; commit(); } again = true; return; } bool mw = g.matchWindows; if (toggle(L"Match The Windows Colour", L"", x2, y, hw, mw)) { g.matchWindows = mw; g.preset = 2; commit(); } y += 48;
        auto sl = [&](const Str& n, const Str& u, float X, float Y, int& v, int hi) { int k2 = slider(n, u, X, Y, hw, v, 0, hi); if (k2) g.preset = 2; live(k2); }; int see = 100 - g.intensity, was = see; { int k2 = slider(L"Transparency", L"%", x, y, hw, see, 0, 100); if (see != was) g.intensity = 100 - see; if (k2) g.preset = 2; live(k2); }
        sl(L"Blur", L"%", x2, y, g.blur, 100); y += 50; sl(L"Shine", L"%", x, y, g.shine, 100); sl(L"Border", L"%", x2, y, g.border, 100); y += 50; sl(L"Shadow", L"%", x, y, g.shadow, 100); sl(L"Rounded Corners", L" px", x2, y, g.radius, 24); y += 54;
        head(L"Surface", x, y); r = choice(x, y + 24, w, { L"Glass", L"Gloss", L"Metal", L"Carbon", L"Wood" }, g.surface); if (r >= 0) { g.surface = r; g.preset = 2; commit(); } y += 64;
        int rim = g.rim < 0 ? 0x182B3B : g.rim; if (button(L"Outline Colour\u2026", R(x + 8, y, 140, 32)) && true) { if (pickColour(rim)) if (auto* q = now()) { q->rim = rim; q->preset = 2; commit(); } again = true; return; } if (g.rim >= 0) { auto q = R(x + 156, y + 4, 24, 24); box(q, (UINT32)g.rim); frame(q, C::muted); if (button(L"Usual", R(x + 188, y, 70, 32))) { g.rim = -1; g.preset = 2; commit(); } }
        if (!fe) { bool tr = g.tray; if (toggle(L"Slanted Tray", L"", x2, y, hw, tr)) { g.tray = tr; g.preset = 2; commit(); } } else { bool cl = g.classic; if (toggle(L"Plain Grey Border", L"", x2, y, hw, cl)) { g.classic = cl; g.preset = 2; commit(); } } y += 38; if (!fe) { bool cl = g.classic; if (toggle(L"Plain Grey Border", L"", x2, y, hw, cl)) { g.classic = cl; g.preset = 2; commit(); } y += 40; if (g.tray && g.blur && sd->mode != MODE_AUTOHIDE) say(L"A slanted tray is only blurred when the dock auto-hides.", R(x + 8, y, w - 8, 20), C::muted, f12.Get()); }
        if (fe) { if (g.blur) say(L"Fences blur a still picture of the wallpaper, so a moving wallpaper stands still behind them.", R(x + 8, y, w - 8, 20), C::muted, f12.Get()); return; }
        if (!transparencyOn()) { box(R(x, y, w, 66), C::panel, 8); say(sd->mode == MODE_AUTOHIDE ? L"Windows' transparency effects are off, so StormDock blurs a snapshot taken as it slides in. Turn them on for live blur." : L"Windows' transparency effects are off, so there is no blur in this mode. Turn them on, or use Auto-Hide.", R(x + 12, y + 14, w - 190, 44), C::muted, 0, 0, true); if (button(L"Open Windows Setting", R(x + w - 168, y + 17, 156, 32))) ShellExecute(0, 0, L"ms-settings:colors", 0, 0, SW_SHOWNORMAL); }
    }
    void lookPage(float x, float y, float w) {
        head(L"Accent Colour", x, y); say(L"Used in StormDock's windows, and on the dock for running indicators and where a dropped icon will go.", R(x + 8, y + 22, w, 20), C::muted, f12.Get()); y += 56;
        int now = cfg.accent < 0 ? (int)C::OWN : cfg.accent, at = -1, over = -1; const float z = 34, s = 46; auto take = [&](int v) { v = v == (int)C::OWN ? -1 : v; if (v != cfg.accent) { cfg.accent = v; commit(); } };
        for (int i = 0; i < 10; i++) { auto q = R(x + 8 + i * s, y, z, z); if ((int)ACCENTS[i].c == now) at = i; bool go = hit(q, z / 2); if (in(q)) over = i; D2D1_ELLIPSE e{ { q.left + z / 2, q.top + z / 2 }, z / 2 - 4, z / 2 - 4 }; t->FillEllipse(e, c(ACCENTS[i].c)); if (at == i || in(q)) { e.radiusX = e.radiusY = z / 2 - 1; t->DrawEllipse(e, c(C::text, at == i ? 1.f : .35f), 2); } if (go) take((int)ACCENTS[i].c); }
        if (at < 0) { D2D1_ELLIPSE e{ { x + 8 + 10 * s + z / 2, y + z / 2 }, z / 2 - 4, z / 2 - 4 }; t->FillEllipse(e, c((UINT32)now)); e.radiusX = e.radiusY = z / 2 - 1; t->DrawEllipse(e, c(C::text), 2); }
        y += 42; wchar_t own[40]; swprintf_s(own, L"Your Own (#%06X)", now); int n = over >= 0 ? over : at; say(n < 0 ? Str(own) : Str(ACCENTS[n].n) + (n ? L"" : L" (StormDock's Own)"), R(x + 8, y, w, 20), C::muted, f12.Get()); y += 32;
        if (button(L"Another Colour…", R(x + 8, y, 150, 32))) { static COLORREF cust[16]; CHOOSECOLOR cc{ sizeof cc, h }; cc.rgbResult = RGB(now >> 16 & 255, now >> 8 & 255, now & 255); cc.lpCustColors = cust; cc.Flags = CC_FULLOPEN | CC_RGBINIT; if (ChooseColor(&cc)) take(GetRValue(cc.rgbResult) << 16 | GetGValue(cc.rgbResult) << 8 | GetBValue(cc.rgbResult)); }
        if (cfg.accent >= 0 && button(L"StormDock's Own", R(x + 166, y, 150, 32))) take(-1);
        y += 56; head(L"Icon Text", x, y); if (cfg.docks.size() > 1) pickDock(x + w - 260, y - 4, 260); auto* sd = sel(); if (!sd) { say(L"There are no docks to show names on.", R(x + 8, y + 26, w, 20), C::muted); if (button(L"Add A Dock", R(x + 8, y + 56, 130, 32))) { addDock(); page = 0; } return; } DockCfg& dk = *sd; int on = dk.id; say(L"The name shown when you point at an icon.", R(x + 8, y + 22, w, 20), C::muted, f12.Get()); y += 50; float hw = (w - 16) / 2, x2 = x + hw + 16;
        // how it will look, on something like a wallpaper
        auto pv = R(x + 8, y, w - 16, 84); { D2D1_GRADIENT_STOP g[] = { { 0, D2D1::ColorF(0x1D3B57) },{ .55f, D2D1::ColorF(0x5B8DB8) },{ 1, D2D1::ColorF(0xDCE9F2) } }; ComPtr<ID2D1GradientStopCollection> gc; ComPtr<ID2D1LinearGradientBrush> gb; t->CreateGradientStopCollection(g, 3, &gc); t->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ pv.left, 0 }, { pv.right, 0 }), gc.Get(), &gb); if (gb) t->FillRoundedRectangle(D2D1::RoundedRect(pv, 8, 8), gb.Get()); }
        if (dk.labels) { t->PushAxisAlignedClip(pv, D2D1_ANTIALIAS_MODE_ALIASED); const wchar_t* eg[] = { L"Recycle Bin", L"My Computer" }; for (int i = 0; i < 2; i++) { float a, e; auto l = labelMake(dk, eg[i], 1, a, e); float cx = pv.left + (pv.right - pv.left) * (i ? .75f : .25f), cy = (pv.top + pv.bottom) / 2; if (l) labelDraw(dk, t.Get(), l.Get(), { cx - a / 2, cy - e / 2, cx + a / 2, cy + e / 2 }, 1); } t->PopAxisAlignedClip(); }
        else { box(R(pv.left + 12, pv.top + 26, 190, 32), C::bg, 6, .8f); say(L"Names are turned off.", R(pv.left + 22, pv.top + 26, 180, 32)); if (button(L"Show Names", R(pv.left + 212, pv.top + 26, 110, 32), false, true)) { dk.labels = true; commit(); } }
        y += 96; live(slider(L"Text Size", L" px", x, y, hw, dk.labelSize, 8, 48)); if (toggle(L"Show Background", L"", x2, y + 6, hw, dk.labelBox)) commit(); y += 56;
        Str fn = dk.labelFont.empty() ? L"Segoe UI" : dk.labelFont; if (dk.labelWeight >= 700) fn += L" Bold"; else if (dk.labelWeight >= 600) fn += L" Semibold"; else if (dk.labelWeight <= 350) fn += L" Light"; if (dk.labelItalic) fn += L" Italic";
        if (button(L"Change Font…", R(x + 8, y, 150, 32))) { DockCfg f = dk; if (pickFont(f.labelFont, f.labelSize, f.labelWeight, f.labelStretch, f.labelItalic, 48)) if (auto* q = dockBy(on)) { q->labelFont = f.labelFont; q->labelSize = f.labelSize; q->labelWeight = f.labelWeight; q->labelStretch = f.labelStretch; q->labelItalic = f.labelItalic; commit(); } again = true; return; } say(fn, R(x + 170, y, w - 330, 32), C::muted);
        DockCfg d; if ((dk.labelFont != d.labelFont || dk.labelSize != d.labelSize || dk.labelWeight != d.labelWeight || dk.labelItalic != d.labelItalic || dk.labelStretch != d.labelStretch || dk.labelBox != d.labelBox || dk.labelText != d.labelText || dk.labelBack != d.labelBack) && button(L"StormDock's Own", R(x + w - 158, y, 150, 32))) { dk.labelFont = d.labelFont; dk.labelSize = d.labelSize; dk.labelWeight = d.labelWeight; dk.labelItalic = d.labelItalic; dk.labelStretch = d.labelStretch; dk.labelBox = d.labelBox; dk.labelText = d.labelText; dk.labelBack = d.labelBack; commit(); } y += 42;
        bool gone = false; auto col = [&](const Str& s, float X, int DockCfg::* m) { int v = dk.*m; if (button(s, R(X + 8, y, 170, 32))) { if (pickColour(v)) if (auto* q = dockBy(on)) { q->*m = v; commit(); } again = gone = true; return; } auto q = R(X + 188, y + 4, 24, 24); box(q, (UINT32)v); frame(q, C::muted); wchar_t z[12]; swprintf_s(z, L"#%06X", v); say(z, R(X + 220, y, 80, 32), C::muted, f12.Get()); };
        col(L"Text Colour…", x, &DockCfg::labelText); if (!gone && dk.labelBox) col(L"Background Colour…", x2, &DockCfg::labelBack);
    }
    bool pickColour(int& v) { static COLORREF cust[16]; CHOOSECOLOR cc{ sizeof cc, h }; cc.rgbResult = RGB(v >> 16 & 255, v >> 8 & 255, v & 255); cc.lpCustColors = cust; cc.Flags = CC_FULLOPEN | CC_RGBINIT; if (!ChooseColor(&cc)) return false; v = GetRValue(cc.rgbResult) << 16 | GetGValue(cc.rgbResult) << 8 | GetBValue(cc.rgbResult); return true; }
    bool pickFont(Str& face, int& size, int& weight, int& stretch, bool& italic, int most) {           // Windows' own font window; it and the dock name fonts differently, so convert both ways
        ComPtr<IDWriteGdiInterop> gi; ComPtr<IDWriteFontCollection> all; ComPtr<IDWriteFontFamily> fam; ComPtr<IDWriteFont> f; LOGFONTW lf{}; BOOL ok; UINT32 at; dwrite->GetGdiInterop(&gi); dwrite->GetSystemFontCollection(&all); if (!gi || !all) return false; Str now = face.empty() ? L"Segoe UI" : face;
        if (SUCCEEDED(all->FindFamilyName(now.c_str(), &at, &ok)) && ok && SUCCEEDED(all->GetFontFamily(at, &fam)) && SUCCEEDED(fam->GetFirstMatchingFont((DWRITE_FONT_WEIGHT)weight, (DWRITE_FONT_STRETCH)stretch, italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, &f))) gi->ConvertFontToLOGFONT(f.Get(), &lf, &ok); else wcscpy_s(lf.lfFaceName, L"Segoe UI");
        HDC dc = GetDC(h); int dy = GetDeviceCaps(dc, LOGPIXELSY); ReleaseDC(h, dc); lf.lfHeight = -MulDiv(size, dy, 96); CHOOSEFONT cf{ sizeof cf, h }; cf.lpLogFont = &lf; cf.nSizeMin = 6; cf.nSizeMax = most * 3 / 4; cf.Flags = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_NOVERTFONTS | CF_SCALABLEONLY | CF_FORCEFONTEXIST | CF_LIMITSIZE | CF_NOSCRIPTSEL; if (!ChooseFont(&cf)) return false;
        f.Reset(); fam.Reset(); ComPtr<IDWriteLocalizedStrings> nm; wchar_t s[120]; UINT32 li = 0; if (FAILED(gi->CreateFontFromLOGFONT(&lf, &f)) || FAILED(f->GetFontFamily(&fam)) || FAILED(fam->GetFamilyNames(&nm))) { ask(h, L"That Font Can't Be Used", L"StormDock can't draw with it. Nothing was changed, so try another one.", { L"OK" }); return false; }
        nm->FindLocaleName(L"en-us", &li, &ok); if (!ok) li = 0; if (FAILED(nm->GetString(li, s, 120))) return false; face = s; weight = lf.lfWeight >= 700 ? std::max(700, (int)f->GetWeight()) : (int)f->GetWeight(); stretch = f->GetStretch(); italic = f->GetStyle() != DWRITE_FONT_STYLE_NORMAL || lf.lfItalic; size = std::min(most, std::max(8, MulDiv(cf.iPointSize, 96, 720))); return true;
    }
    bool removing = false; std::set<Str> ticked;
    void removeTicked() {
        std::vector<Str> v(ticked.begin(), ticked.end()); int used = iconSetsInUse(v); bool style = ticked.count(cfg.iconStyle) > 0; Str n; for (size_t i = 0; i < v.size() && i < 8; i++) n += (i ? L", " : L"") + v[i]; if (v.size() > 8) n += L" and " + std::to_wstring(v.size() - 8) + L" more";
        Str m = n + L"\n\n" + (v.size() == 1 ? L"It goes" : L"They go") + L" to the Recycle Bin. These are StormDock's own copies, so the files they came from aren't touched."; if (style) m += L"\n\n" + cfg.iconStyle + L" is in use now for folders, drives and the Recycle Bin. They will change to Windows Default."; if (used) m += L"\n\n" + std::to_wstring(used) + (used == 1 ? L" icon you chose is a picture from here. It" : L" icons you chose are pictures from here. They") + L" will show the usual icon instead.";
        again = true; if (ask(h, v.size() == 1 ? L"Remove This Icon Set?" : L"Remove These " + std::to_wstring(v.size()) + L" Icon Sets?", m, { L"Move To Recycle Bin", L"Cancel" }, style || used) != 0) return; std::vector<Str> left; whileBusy(h, L"Moving icon sets to the Recycle Bin\u2026", [&] { left = removeIconSets(v); }); if (style && std::find(left.begin(), left.end(), cfg.iconStyle) == left.end()) { cfg.iconStyle.clear(); commit(); }
        dockReloadIcons(); load(); ticked.clear(); if (left.empty()) removing = false; else { Str l; for (auto& s : left) l += s + L"\n"; ticked.insert(left.begin(), left.end()); ask(h, L"Some Sets Couldn't Be Removed", l + L"\nAnother program may have a file in them open.", { L"OK" }, true); }
    }
    struct Peek { ComPtr<ID2D1Bitmap> pic; int n = 0; }; std::map<Str, Peek> peeks;      // each set's first picture and how many it has, read a few at a time
    bool tile(const Str& name, D2D1_RECT_F r, bool on, bool live, bool count, const Str& label = Str()) {
        bool go = hit(r) && live, over = in(r) && live; box(r, on ? C::accent : over ? 0x3A3A35 : C::raised); if (!on) frame(r, C::line); auto p = peeks.find(name);
        if (p == peeks.end()) need.push_back(name);
        float h2 = r.bottom - r.top, z = std::min(32.f, h2 - 8), ix = r.left + 8; if (p != peeks.end() && p->second.pic) t->DrawBitmap(p->second.pic.Get(), R(ix, r.top + (h2 - z) / 2, z, z)); float tx = ix + z + 8; UINT32 ink = on ? C::ink : C::text;
        if (count) { say(label.empty() ? name : label, { tx, r.top + 5, r.right - 6, r.top + 25 }, ink, on ? f13b.Get() : 0); if (p != peeks.end()) say(std::to_wstring(p->second.n) + (p->second.n == 1 ? L" icon" : L" icons"), { tx, r.top + 24, r.right - 6, r.top + 42 }, on ? C::ink : C::muted, f12.Get()); } else say(name, { tx, r.top, r.right - 6, r.bottom }, ink, on ? f13b.Get() : 0); return go;
    }
    struct WinPeek { ComPtr<ID2D1Bitmap> pic; int from = 0; }; std::map<int, WinPeek> winPeeks; Str winLook; int iconTab = 0;
    static Str keepLocal(const Str& spec) {         // a picture on another PC is copied in, so the dock never has to wait for that PC
        if (netHost(expand(spec)).empty()) return spec; Str f = expand(spec), at; size_t c = f.rfind(L','); if (c != Str::npos && isIconLibrary(f.substr(0, c))) { at = f.substr(c); f.resize(c); } Str k = iconKeepOne(f, L"Chosen Icons"); return k.empty() ? k : k + at;
    }
    void setWinIcon(int im, const Str& spec) { if (spec.empty()) cfg.winIcons.erase(im); else { Str v = spec; if (!netHost(expand(spec)).empty()) whileBusy(h, L"Copying the icon\u2026", [&] { v = keepLocal(spec); }); if (v.empty()) { ask(h, L"That Icon Can't Be Used", L"It couldn't be copied from the other PC. Nothing was changed.", { L"OK" }, true); return; } cfg.winIcons[im] = v; } commit(); dockReloadIcons(); fencesApply(); redraw(); }
    void windowsIconsPage(float x, float y, float w) {
        need.clear(); float bw = (w - 12) / 3;
        head(L"Start With A Set", x, y); say(L"Fills in every icon below that the set has. Anything it doesn't have stays as Windows has it.", R(x + 8, y + 22, w - 8, 20), C::muted, f12.Get()); y += 46;
        std::vector<Str> o; for (auto& s : rows) if (s.style || s.name == cfg.iconStyle) o.push_back(s.name); if (button(L"Windows Default", R(x, y, bw, 36), cfg.iconStyle.empty())) { cfg.iconStyle.clear(); commit(); dockReloadIcons(); fencesApply(); }
        for (size_t i = 0; i < o.size(); i++) if (tile(o[i], R(x + ((i + 1) % 3) * (bw + 6), y + ((i + 1) / 3) * 42, bw, 36), cfg.iconStyle == o[i], true, false)) { cfg.iconStyle = o[i]; commit(); dockReloadIcons(); fencesApply(); } y += (o.size() / 3 + 1) * 42 + 8;
        head(L"Choose Each One", x, y); say(L"Click one to pick its icon from any set, a .dll or a picture. These stay when you change the set above.", R(x + 8, y + 22, w - 8, 20), C::muted, f12.Get()); y += 46; Str look = iconLook(); if (look != winLook) { winLook = look; winPeeks.clear(); }
        float top = y, vh = H - y - 60, tot = (float)((windowsIconCount + 2) / 3) * 54, most = std::max(0.f, tot - vh); if (wheel && mx > x) scroll -= wheel * .6f; scroll = std::min(most, std::max(0.f, scroll)); t->PushAxisAlignedClip(R(x - 4, top - 4, w + 8, vh + 4), D2D1_ANTIALIAS_MODE_ALIASED); int pick = 0, reset = 0;
        for (int i = 0; i < windowsIconCount; i++) {
            auto& wi = windowsIcons[i]; float xx = x + (i % 3) * (bw + 6), yy = top + (i / 3) * 54 - scroll; if (yy < top - 52 || yy > top + vh) continue; bool seen = my < top + vh && my > top - 4, own = cfg.winIcons.count(wi.im) > 0; auto r = R(xx, yy, bw, 48), q = R(xx + bw - 54, yy + 23, 48, 20); bool go = hit(r) && seen; box(r, in(r) && seen ? 0x3A3A35 : C::raised); frame(r, own ? C::accent : C::line); auto p = winPeeks.find(wi.im);
            if (p == winPeeks.end()) need.push_back(L"#" + std::to_wstring(wi.im) + L"|" + look);
            if (p != winPeeks.end() && p->second.pic) t->DrawBitmap(p->second.pic.Get(), R(xx + 8, yy + 8, 32, 32)); say(wi.name, R(xx + 48, yy + 5, bw - 54, 20)); if (p != winPeeks.end()) say(p->second.from == 1 ? Str(L"Your choice") : own ? Str(L"File missing") : p->second.from == 2 ? cfg.iconStyle : Str(L"Windows"), R(xx + 48, yy + 24, bw - (own ? 104 : 54), 18), own && p->second.from != 1 ? C::bad : own ? C::accent : C::muted, f12.Get());
            if (own) { bool z = hit(q, 4) && seen; box(q, in(q) && seen ? 0x4A4A44 : 0x34342F, 4); say(L"Reset", q, C::text, f12.Get(), 1); if (z) reset = wi.im; } if (go && !(own && in(q))) pick = wi.im;
        }
        t->PopAxisAlignedClip(); if (most > 0) { float th = std::max(30.f, vh * vh / tot); box(R(x + w + 3, top + scroll / most * (vh - th), 4, th), 0x5A5A53, 2); } loader.need(need);
        if (button(L"Import Icons\u2026", R(x, H - 44, 150, 32), false, true)) { importIconsMenu(h, [this](const Str& s) { load(); toShow = s; }); if (!toShow.empty()) { iconTab = 1; browse(); return; } } if (!cfg.winIcons.empty() && button(L"Reset All", R(x + w - 110, H - 44, 110, 32))) { cfg.winIcons.clear(); commit(); dockReloadIcons(); fencesApply(); }
        if (reset) setWinIcon(reset, L""); else if (pick) { auto c = cfg.winIcons.find(pick); openPicker(h, c == cfg.winIcons.end() ? L"" : c->second, [this, pick](const Str& s) { setWinIcon(pick, s); }); }
    }
    Str toShow; void browse() { Str s = toShow; toShow.clear(); browseSet(h, s, [this] { load(); }); }
    void iconPage(float x, float y, float w) {
        need.clear(); float bw = (w - 12) / 3;
        if (!removing) { int r = choice(x, y, w, { L"Windows Icons", L"Your Icon Sets" }, iconTab, 30); if (r >= 0) { iconTab = r; scroll = 0; } y += 40; if (iconTab == 0) { windowsIconsPage(x, y, w); return; } }
        head(removing ? L"Remove Icon Sets" : L"Your Icon Sets", x, y); say(removing ? L"Click the sets you want to remove. Nothing goes until you confirm it." : !setsRead ? L"Looking\u2026" : sets.empty() ? L"None yet. Import some icons to use them on your dock." : L"Click a set to see its icons and put one on your dock.", R(x + 8, y + 22, w - 8, 20), C::muted, f12.Get()); y += 48;
        std::vector<D2D1_POINT_2F> at; float tot = 0; int col = 0; std::vector<std::pair<float, Str>> heads; for (size_t i = 0; i < rows.size(); i++) { bool first = !i || _wcsicmp(rows[i].group.c_str(), rows[i - 1].group.c_str()); if (first) { if (col) tot += 54; col = 0; if (i) tot += 6; if (!rows[i].group.empty()) { heads.push_back({ tot, rows[i].group }); tot += 26; } } at.push_back({ x + col * (bw + 6), tot }); if (++col == 3) { col = 0; tot += 54; } } if (col) tot += 54;
        float top = y, vh = H - y - 60, most = std::max(0.f, tot - vh); if (wheel && mx > x) scroll -= wheel * .6f; scroll = std::min(most, std::max(0.f, scroll)); t->PushAxisAlignedClip(R(x - 4, top - 4, w + 8, vh + 4), D2D1_ANTIALIAS_MODE_ALIASED); for (auto& q : heads) say(q.second, R(x + 4, top + q.first - scroll, w - 8, 22), C::accent, f13b.Get());
        for (size_t i = 0; i < rows.size(); i++) { float yy = top + at[i].y - scroll; if (yy < top - 52 || yy > top + vh) continue; const Str& s = rows[i].name; bool on = removing && ticked.count(s) > 0; if (tile(s, R(at[i].x, yy, bw, 48), on, my < top + vh && my > top - 4, true, rows[i].loose ? Str(L"Main Folder") : rows[i].label)) { if (!removing) toShow = s; else if (on) ticked.erase(s); else ticked.insert(s); again = true; } } t->PopAxisAlignedClip(); loader.need(need);
        if (most > 0) { float th = std::max(30.f, vh * vh / tot); box(R(x + w + 3, top + scroll / most * (vh - th), 4, th), 0x5A5A53, 2); } if (!toShow.empty()) { browse(); return; }
        if (removing) {
            if (button(L"Cancel", R(x, H - 44, 110, 32))) { removing = false; ticked.clear(); again = true; return; } bool all = ticked.size() == sets.size(); if (button(all ? L"Select None" : L"Select All", R(x + 118, H - 44, 120, 32))) { ticked.clear(); if (!all) ticked.insert(sets.begin(), sets.end()); again = true; }
            if (!ticked.empty() && button(ticked.size() == 1 ? Str(L"Remove 1 Set\u2026") : L"Remove " + std::to_wstring(ticked.size()) + L" Sets\u2026", R(x + w - 170, H - 44, 170, 32), false, true)) removeTicked(); return;
        }
        if (!sets.empty() && button(L"Find Doubles\u2026", R(x + 270, H - 44, 126, 32))) { findDoubles(h, [this] { load(); }); again = true; return; }
        if (!sets.empty() && button(L"Remove Sets\u2026", R(x + w - 126, H - 44, 126, 32))) { removing = true; ticked.clear(); again = true; return; }
        if (button(L"Import Icons…", R(x, H - 44, 126, 32), false, true)) { importIconsMenu(h, [this](const Str& s) { load(); toShow = s; }); if (!toShow.empty()) { browse(); return; } } if (button(L"Open Icon Folder", R(x + 132, H - 44, 132, 32))) { SHCreateDirectoryEx(0, iconSetDir(L"").c_str(), 0); ShellExecute(0, 0, iconSetDir(L"").c_str(), 0, 0, SW_SHOWNORMAL); }
    }
    static Str fontName(const Str& f, int weight, bool italic) { Str n = f.empty() ? L"Segoe UI" : f; if (weight >= 700) n += L" Bold"; else if (weight >= 600) n += L" Semibold"; else if (weight <= 350) n += L" Light"; if (italic) n += L" Italic"; return n; }
    void fenceLookPage(float x, float x2, float y, float w, float hw) {
        head(L"Heading Row", x, y); int r = choice(x, y + 26, w, { L"Separate Bar", L"Thin Line", L"Blended In" }, cfg.fenceHead); if (r >= 0) { cfg.fenceHead = r; commit(); } const wchar_t* ex[] = { L"The name sits on a bar of its own, like a window's title.", L"One piece of glass, with a line under the name.", L"One piece of glass from top to bottom, with nothing between the name and the icons." }; say(ex[cfg.fenceHead], R(x + 8, y + 60, w, 20), C::muted, f12.Get()); y += 90;
        head(L"Name Position", x, y); r = choice(x, y + 26, w, { L"Left", L"Centre", L"Right" }, cfg.fenceAlign); if (r >= 0) { cfg.fenceAlign = r; commit(); } y += 74;
        auto text = [&](const wchar_t* n, TextLook& l) {
            head(n, x, y); y += 28; if (button(L"Change Font\u2026", R(x + 8, y, 140, 32))) { if (pickFont(l.font, l.size, l.weight, l.stretch, l.italic, 32)) commit(); } say(fontName(l.font, l.weight, l.italic), R(x + 158, y, hw - 150, 32), C::muted); live(slider(L"Text Size", L" px", x2, y - 6, hw, l.size, 8, 32)); y += 42;
            if (button(L"Text Colour\u2026", R(x + 8, y, 140, 32)) ) { int c = l.colour < 0 ? 0xFFFFFF : l.colour; if (pickColour(c)) { l.colour = c; commit(); } } if (l.colour < 0) say(L"Automatic: light or dark, to suit the glass", R(x + 158, y, w - 160, 32), C::muted, f12.Get()); else { auto q = R(x + 158, y + 4, 24, 24); box(q, (UINT32)l.colour); frame(q, C::muted); if (button(L"Automatic", R(x + 192, y, 100, 32))) { l.colour = -1; commit(); } } y += 50;
        }; text(L"Heading Text", cfg.fenceTitle); text(L"Icon Names", cfg.fenceNames);
        if (toggle(L"Outline Around Text", L"Keeps names readable on any wallpaper", x, y, w, cfg.fenceOutline)) commit(); y += 58;
        head(L"Glass", x, y); y += 26; if (button(L"Choose A Theme\u2026", R(x + 8, y, 150, 32))) { page = 7; forWhat = cfg.fenceMatch && cfg.docks.size() < 2 ? 0 : 2; return; } if (button(L"Glass Settings\u2026", R(x + 166, y, 150, 32))) { page = 1; glassFor = 1; return; } say(cfg.fenceMatch && !cfg.docks.empty() ? (cfg.docks.size() < 2 ? Str(L"Same as the dock") : L"Same as " + dockName(dockBy(cfg.fenceDock) ? *dockBy(cfg.fenceDock) : cfg.docks[0])) : Str(glassName(cfg.fenceGlass.preset)), R(x + 328, y, w - 328, 32), C::muted);
        y += 42; say(L"Right-click a fence to give just that one its own theme, colour or transparency.", R(x + 8, y, w, 20), C::muted, f12.Get());
        Config d; auto same = [](const TextLook& a, const TextLook& b) { return a.font == b.font && a.size == b.size && a.weight == b.weight && a.stretch == b.stretch && a.italic == b.italic && a.colour == b.colour; }; if ((cfg.fenceHead != d.fenceHead || cfg.fenceAlign != d.fenceAlign || !cfg.fenceOutline || !same(cfg.fenceTitle, d.fenceTitle) || !same(cfg.fenceNames, d.fenceNames)) && button(L"StormDock's Own", R(x + w - 150, H - 44, 150, 32))) { cfg.fenceHead = d.fenceHead; cfg.fenceAlign = d.fenceAlign; cfg.fenceOutline = true; cfg.fenceTitle = d.fenceTitle; cfg.fenceNames = d.fenceNames; commit(); }
    }
    void fencePage(float x, float x2, float y, float w, float hw) {
        { int r = choice(x, y, w, { L"Setup", L"Text And Headings" }, fenceTab, 30); if (r >= 0) { fenceTab = r; scroll = 0; } y += 40; } if (fenceTab == 1) { fenceLookPage(x, x2, y, w, hw); return; }
        head(L"Fences", x, y); bool on = cfg.fences; if (toggle(L"Use Fences", L"Titled areas on the desktop that hold your icons. Sorting never moves the files.", x, y + 24, w, on)) { fencesTurn(h, on); return; } say(fencesStatus(), R(x + 8, y + 72, w - 16, 20), C::muted, f12.Get()); y += 102;
        if (cfg.fences) {
            if (button(L"New Fence\u2026", R(x, y, 130, 32), false, true)) { fencesCommand(FC_NEW); return; } if (button(L"New Folder Fence\u2026", R(x + 138, y, 160, 32))) { fencesCommand(FC_FOLDER); return; } if (button(fencesHidden() ? L"Show Fences" : L"Hide Fences", R(x + 306, y, 120, 32))) fencesCommand(FC_HIDE); if (undoAvailable() && button(L"Undo Last Change", R(x + w - 140, y, 140, 32))) { undoLast(); changed(); dockReloadIcons(); binChanged(); } y += 46;
        }
        if (toggle(L"Double-Click To Hide", L"On the bare desktop; again to show", x, y, hw, cfg.fenceDouble)) commit(); if (toggle(L"Lock Fences", L"Fences can't be moved or resized", x2, y, hw, cfg.fenceLock)) commit(); y += 48; if (toggle(L"Open When Pointed At", L"For fences that are rolled up", x, y, hw, cfg.fencePeek)) commit(); { int r = slider(L"Icon Size In Fences", L" px", x2, y, hw, cfg.fenceIcon, 24, 96); if (r == 2) commit(); } y += 60;
        head(L"Files Dropped From Other Folders", x, y); int r = choice(x, y + 26, w, { L"Ask Each Time", L"Same As Windows", L"Always Copy", L"Always Shortcut" }, cfg.fenceDrop); if (r >= 0) { cfg.fenceDrop = r; commit(); } const wchar_t* ex[] = { L"A small menu offers Move Here, Copy Here or Make A Shortcut Here.", L"Moves a file on the same drive and copies it from another. Ctrl copies, Shift moves.", L"The original always stays where it was.", L"The original stays put and the fence gets a shortcut. Files from a zip program are copied." }; say(ex[cfg.fenceDrop], R(x + 8, y + 60, w, 20), C::muted, f12.Get()); y += 92;
        head(L"Saved Layouts", x, y); if (button(L"Import Stardock Fences\u2026", R(x + w - 340, y - 4, 182, 28))) { importStardockFences(h); again = true; } if (button(L"Save This Layout\u2026", R(x + w - 150, y - 4, 150, 28))) { Str n = L"My Layout"; if (cfg.fence.empty()) ask(h, L"There's Nothing To Save Yet", L"Turn fences on and make one first.", { L"OK" }); else if (askName(h, L"Save This Layout", L"Keeps every fence, its place and what is in it. A name you've used before is replaced.", n)) { SYSTEMTIME t; GetLocalTime(&t); wchar_t d[40]; swprintf_s(d, L"%04d-%02d-%02d %02d:%02d", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute); for (size_t i = 0; i < cfg.layouts.size(); i++) if (cfg.layouts[i].name == n) cfg.layouts.erase(cfg.layouts.begin() + i--); cfg.layouts.push_back({ n, d, cfg.fence, cfg.loose }); commit(); } again = true; } y += 30;
        float vh = std::max(40.f, H - y - 60); if (wheel && mx > x) scroll -= wheel * .6f; scroll = std::min(std::max(0.f, cfg.layouts.size() * 38.f - vh), std::max(0.f, scroll)); int use = -1, del = -1; if (cfg.layouts.empty()) say(L"None yet.", R(x + 8, y, w, 24), C::muted); t->PushAxisAlignedClip(R(x, y, w, vh), D2D1_ANTIALIAS_MODE_ALIASED);
        for (int i = 0; i < (int)cfg.layouts.size(); i++) { float yy = y + i * 38 - scroll; if (yy < y - 38 || yy > y + vh) continue; auto& l = cfg.layouts[i]; box(R(x, yy, w, 34), C::panel); say(l.name, R(x + 12, yy, w - 380, 34)); say(l.when + L"   " + std::to_wstring(l.fences.size()) + (l.fences.size() == 1 ? L" Fence" : L" Fences"), R(x + w - 370, yy, 200, 34), C::muted, f12.Get()); bool seen = my < y + vh && my > y; if (button(L"Use", R(x + w - 164, yy + 3, 70, 28)) && seen) use = i; if (button(L"Delete", R(x + w - 86, yy + 3, 80, 28)) && seen) del = i; } t->PopAxisAlignedClip();
        if (use >= 0) { cfg.fence = cfg.layouts[use].fences; cfg.loose = cfg.layouts[use].loose; commit(); } if (del >= 0) { cfg.layouts.erase(cfg.layouts.begin() + del); commit(); }
        say(L"Windows' own icon positions", R(x + 8, H - 44, 200, 32), C::muted); if (button(L"Save Icon Positions", R(x + w - 326, H - 44, 160, 32))) fencesSaveIcons(h); if (button(L"Put Icons Back\u2026", R(x + w - 158, H - 44, 158, 32))) fencesPutBack(h);
    }
    std::vector<WindowSkin> skins; std::vector<SkinApp> apps; int skinTab = 0;
    void bar(float x, float top, float w, float vh, float full) { if (full > vh) { float th = std::max(30.f, vh * vh / full); box(R(x + w + 3, top + scroll / (full - vh) * (vh - th), 4, th), 0x5A5A53, 2); } }
    void skinPage(float x, float y, float w) {
        head(L"Window Skins", x, y); bool on = cfg.skins; if (toggle(L"Use Window Skins", L"Other programs' windows wear the look you choose below", x, y + 24, w, on)) { skinTurnAsk(h, on); again = true; return; } SkinStatus st = skinsStatus();
        Str says = !st.wrong.empty() ? st.wrong : !cfg.skins ? Str(L"Off. No other program is touched.") : std::to_wstring(st.framed) + (st.framed == 1 ? L" window has" : L" windows have") + L" the full frame, and " + std::to_wstring(st.coloured) + (st.coloured == 1 ? L" has" : L" have") + L" only its colours."; bool wrap = says.size() > 100; say(says, R(x + 8, y + 72, w - 16, wrap ? 34.f : 20.f), st.wrong.empty() ? C::muted : C::bad, f12.Get(), 0, wrap); y += wrap ? 114 : 100;
        int r = choice(x, y, w, { L"Skins", L"Programs", L"Taskbar" }, skinTab, 30); if (r >= 0) { skinTab = r; scroll = 0; apps = skinApps(); } y += 40; if (skinTab == 1) { skinPrograms(x, y, w); return; } if (skinTab == 2) { skinTaskbar(x, y, w); return; }
        float gap = 10, bw = (w - 2 * gap) / 3, bh = 82, top = y, vh = H - y - 56; size_t mine = 0; for (auto& s : skins) mine += s.own; auto rows = [](size_t n) { return (float)((n + 2) / 3); }; float full = (mine ? 26 + rows(mine) * (bh + 28) + 4 : 0) + 26 + rows(skins.size() - mine) * (bh + 28); if (wheel && mx > x) scroll -= wheel * .6f; scroll = std::min(std::max(0.f, full - vh), std::max(0.f, scroll)); y -= scroll;
        t->PushAxisAlignedClip(R(x - 4, top - 2, w + 8, vh + 2), D2D1_ANTIALIAS_MODE_ALIASED); int take = -1, dots = -1; bool seen = my >= top && my < top + vh;
        for (int g = 0; g < 2; g++) {
            if (g == 0 && !mine) continue; head(g ? L"StormDock's" : L"Your Own", x, y); y += 26; int n = 0; for (int i = 0; i < (int)skins.size(); i++) {
                auto& s = skins[i]; if (s.own != (g == 0)) continue; auto q = R(x + n % 3 * (bw + gap), y + n / 3 * (bh + 28), bw, bh); n++; if (q.bottom + 26 < top || q.top > top + vh) continue; bool sel = s.id == cfg.skin; bool go = hit(q) && seen; Pix p = skinSample(s, (int)(bw * k), (int)(bh * k), k, s.name.c_str());
                if (p.w) { ComPtr<ID2D1Bitmap> m; t->CreateBitmap(D2D1::SizeU(p.w, p.h), p.px.data(), p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); if (m) t->DrawBitmap(m.Get(), q); }
                if (sel) frame({ q.left - 2, q.top - 2, q.right + 2, q.bottom + 2 }, C::accent, 5, 3); else if (in(q) && seen) frame(q, C::text, 3, 1.5f); say(s.name, { q.left + 2, q.bottom + 2, q.right - 30, q.bottom + 24 }, sel ? C::accent : C::text, f12.Get()); if (button(L"\u22EF", R(q.right - 28, q.bottom + 4, 28, 19)) && seen) dots = i; if (go) take = i;
            } y += rows(n) * (bh + 28) + 4;
        }
        t->PopAxisAlignedClip(); bar(x, top, w, vh, full); if (button(L"Make Your Own\u2026", R(x, H - 44, 150, 32), false, true)) { WindowSkin s; if (!skinFind(cfg.skin, s)) s = skinsBuiltIn()[0]; skinMake(h, s, [this] { load(); }); return; } if (button(L"Import\u2026", R(x + 158, H - 44, 100, 32))) { skinImport(h); load(); again = true; } say(L"\u22EF changes, exports or deletes one.", R(x + 270, H - 44, w - 270, 32), C::muted, f12.Get());
        if (dots >= 0) { WindowSkin s = skins[dots]; skinMenu(h, s, [this] { load(); }); load(); again = true; return; } if (take >= 0 && skins[take].id != cfg.skin) { cfg.skin = skins[take].id; commit(); }
    }
    void skinTaskbar(float x, float y, float w) {
        if (toggle(L"Skin The Taskbar", L"A bar in the skin's look, with a named button for each window", x, y, w, cfg.skinBar)) commit(); y += 62; if (toggle(L"As Tall As Windows' Own", L"Off, it is the height it was in that Windows, and your windows get the room", x, y, w, cfg.skinBarTall)) commit(); y += 62; head(L"Start Button", x, y); y += 26; int r = choice(x, y, w, { L"The Skin's Own", L"My Own Picture\u2026" }, cfg.skinStart.empty() ? 0 : 1, 30); if (r == 0 && !cfg.skinStart.empty()) { cfg.skinStart.clear(); commit(); } if (r == 1) { auto v = pickFiles(h, L"Choose A Start Button Picture", false, false, L"Pictures\0*.png;*.bmp;*.jpg;*.gif\0All Files\0*.*\0"); if (!v.empty()) { cfg.skinStart = v[0]; commit(); } again = true; } y += 38;
        say(cfg.skinStart.empty() ? Str(L"A picture can hold three looks, one below another: usual, pointed at and pressed.") : Str(PathFindFileName(cfg.skinStart.c_str())), R(x + 8, y, w - 16, 20), C::muted, f12.Get()); y += 40; head(L"How It Works", x, y); y += 24;
        say(L"Click a button to open or minimise its window, middle-click to close it, and right-click for its menu. The arrow opens hidden icons, the sound and network signs open Quick Settings, and the clock opens notifications. Right-click an empty part for more, including Windows' own taskbar for a moment.\n\nWindows' taskbar is only hidden, and comes back when this is off or StormDock closes. Programs you've pinned to it are reached from Start or the dock.", R(x + 8, y, w - 16, 150), C::muted, f12.Get(), 0, true);
    }
    void skinPrograms(float x, float y, float w) {
        int r = choice(x, y, w, { L"Every Program It Suits", L"Only The Ones I Choose" }, cfg.skinOnly); if (r >= 0 && (r == 1) != cfg.skinOnly) { cfg.skinOnly = r == 1; commit(); } y += 40; head(L"Programs That Draw Their Own Title Bar", x, y); r = choice(x, y + 26, w, { L"Full Frame Around Them", L"Colours Only", L"Leave Alone" }, 2 - cfg.skinOthers, 30); if (r >= 0 && 2 - r != cfg.skinOthers) { cfg.skinOthers = 2 - r; commit(); } y += 68; if (cfg.skinOthers == 2) { float half = (w - 24) / 2; if (toggle(L"Colour Their Toolbars Too", L"With round arrows in File Explorer", x, y, half, cfg.skinRows)) commit(); if (toggle(L"Skin Inside File Explorer", L"Scroll bars and column headings", x + half + 24, y, half, cfg.skinInside)) commit(); y += 62; }
        head(L"Open Programs", x, y); if (button(L"Refresh", R(x + w - 90, y - 4, 90, 26))) { apps = skinApps(); again = true; } y += 28; auto& v = cfg.skinOnly ? cfg.skinJust : cfg.skinSkip; float top = y, vh = H - y - 40, full = apps.size() * 46.f; if (wheel && mx > x) scroll -= wheel * .6f; scroll = std::min(std::max(0.f, full - vh), std::max(0.f, scroll)); if (apps.empty()) say(L"No programs have a window open.", R(x + 8, y, w, 24), C::muted); t->PushAxisAlignedClip(R(x - 4, top, w + 8, vh), D2D1_ANTIALIAS_MODE_ALIASED); Str flip;
        for (size_t i = 0; i < apps.size(); i++) {
            float yy = top + i * 46 - scroll; if (yy < top - 46 || yy > top + vh) continue; auto& a = apps[i]; bool named = std::find(v.begin(), v.end(), a.exe) != v.end(), use = named == cfg.skinOnly; const wchar_t* what = a.kind == 0 ? L"Runs as administrator, so it can't have a skin" : a.kind == 1 ? L"A game, or has a shape of its own: colours only" : a.exe == L"explorer.exe" && a.kind > 1 ? L"Gets a separate frame, and its scroll bars and headings are skinned" : a.kind == 2 ? L"Gets a separate frame around it. Nothing is loaded into it" : a.kind > 2 ? L"Can have the full frame" : L"Not open just now"; bool was = use; Str n = a.exe + (a.title.empty() ? Str() : L"   " + a.title); if (toggle(n, what, x, yy, w - 8, use) && my >= top && my < top + vh && use != was) flip = a.exe;
        }
        t->PopAxisAlignedClip(); bar(x, top, w, vh, full); say(L"Games, security programs and password managers are never loaded into, whatever is chosen here.", R(x + 8, H - 34, w - 8, 20), C::muted, f12.Get()); if (!flip.empty()) { auto k = std::find(v.begin(), v.end(), flip); if (k == v.end()) v.push_back(flip); else v.erase(k); commit(); }
    }
    void setupPage(float x, float y, float w) {
        head(L"Saved Setups", x, y); say(L"Keep how StormDock is set up under a name, go back to it later, or take it to another PC.", R(x + 8, y + 22, w, 20), C::muted, f12.Get()); y += 50; int act = 0; if (button(L"Save Settings As\u2026", R(x, y, 160, 32), false, true)) act = 1; if (button(L"Import\u2026", R(x + w - 216, y, 104, 32))) act = 2; if (button(L"Export\u2026", R(x + w - 104, y, 104, 32))) act = 3; y += 46;
        bool und = setupSaid.undo == 1 ? undoAvailable() && setupSaid.mark == undoMark() : setupSaid.undo == 2 && setupUndoAvailable(); if (setupSaid.undo == 1 && !und) setupSaid.text.clear(); Str told = setupTold.empty() ? setupSaid.text : setupTold; float vh = H - y - (told.empty() ? 16 : 66); if (wheel && mx > x) scroll -= wheel * .6f; const float rh = 60; scroll = std::min(std::max(0.f, setups.size() * rh - vh), std::max(0.f, scroll)); int at = -1, what = 0;
        if (setups.empty()) { box(R(x, y, w, 88), C::panel, 8); say(L"None yet. Save Settings As keeps your icons, look, dock position and fences, or just the parts you choose. Backups are separate and carry on as before.", R(x + 14, y + 14, w - 28, 66), C::muted, 0, 0, true); }
        t->PushAxisAlignedClip(R(x - 4, y - 4, w + 8, vh + 4), D2D1_ANTIALIAS_MODE_ALIASED);
        for (int i = 0; i < (int)setups.size(); i++) {
            float yy = y + i * rh - scroll; if (yy < y - rh || yy > y + vh) continue; auto& s = setups[i]; box(R(x, yy, w - 8, rh - 6), C::panel); bool seen = my > y && my < y + vh; float bx = x + w - 16; auto b = [&](const wchar_t* n, float bw, int a, bool strong) { bx -= bw; if (button(n, R(bx, yy + 12, bw, 30), false, strong) && seen) { at = i; what = a; } bx -= 6; };
            b(L"Delete", 62, 3, false); if (!s.damaged) { b(L"Rename", 68, 2, false); b(L"Save Over", 82, 4, false); b(L"Use\u2026", 58, 1, true); } Str sub; if (s.damaged) sub = L"This file is damaged and has no good backup"; else { for (int p = 0; p < 4; p++) if (s.parts & SETUP_PART[p]) sub += (sub.empty() ? L"" : L", ") + Str(p == 0 ? L"icons" : p == 1 ? L"look" : p == 2 ? L"position" : L"fences"); sub = s.when + L"  " + sub; }
            say(s.name, R(x + 12, yy + 6, bx - x - 14, 22), C::text, f13b.Get()); say(sub, R(x + 12, yy + 28, bx - x - 14, 20), s.damaged ? C::bad : C::muted, f12.Get());
        }
        t->PopAxisAlignedClip(); if (setups.size() * rh > vh) { float all = setups.size() * rh, th = std::max(30.f, vh * vh / all); box(R(x + w - 4, y + scroll / (all - vh) * (vh - th), 5, th), 0x5A5A53, 3); }
        if (!told.empty()) { auto r = R(x, H - 54, w, 40); box(r, C::panel, 8); say(told, R(x + 14, H - 54, w - (und ? 190 : 28), 40)); if (und && setupTold.empty() && button(L"Undo", R(x + w - 110, H - 50, 102, 32))) act = 4; }
        if (!act && at < 0) return; setupTold.clear(); Str err; SavedSetup s = at >= 0 ? setups[at] : SavedSetup(); again = true;
        if (act == 1) setupSaveAs(h); else if (act == 2) setupBring(h); else if (act == 3) setupSend(h, setups); else if (act == 4) { if (setupSaid.undo == 1) { undoLast(); changed(); dockReloadIcons(); binChanged(); setupNote(L"Your settings are back as they were.", 0); } else if (setupUndo(err)) setupNote(L"That was undone.", 0); }
        else if (what == 1) setupRecall(h, s);
        else if (what == 2) { Str n = s.name; auto all = setups; if (askName(h, L"Rename Saved Setup", L"What should it be called?", n, [all, s](const Str& v) -> Str { Str e = setupNameWrong(v); if (!e.empty()) return e; for (auto& k : all) if (k.file != s.file && !_wcsicmp(k.name.c_str(), v.c_str())) return L"There is another saved setup of that name."; return L""; }) && n != s.name) { Str was = s.name; s.name = n; if (setupWrite(s, err)) setupNote(quoted(was) + L" is now " + quoted(n) + L".", 2); } }
        else if (what == 3) { if (ask(h, L"Delete " + quoted(s.name) + L"?", s.damaged ? L"It can't be read, so it can't be used." : L"What you're using isn't changed. A copy stays in the backup folder.", { L"Delete", L"Cancel" }) == 0 && setupDelete(s, err)) setupNote(quoted(s.name) + L" was deleted.", 2); }
        else if (what == 4) { int can = setupPartsNow() & s.parts; Str parts; for (int p = 0; p < 4; p++) if (can & SETUP_PART[p]) parts += (parts.empty() ? L"" : L", ") + Str(SETUP_NAME[p]); if (!can) err = L"You aren't using any of what this setup holds."; else if (ask(h, L"Save Over " + quoted(s.name) + L"?", L"It will hold what you're using now: " + parts + L". The old one stays in the backup folder.", { L"Save Over It", L"Cancel" }) == 0) { s.c = cfg; s.parts = can; s.when = setupNow(); s.imported = false; if (setupWrite(s, err)) setupNote(quoted(s.name) + L" now holds what you're using.", 2); } }
        if (!err.empty() && h) ask(h, L"That Didn't Go To Plan", err, { L"OK" }, true); if (h) load();
    }
    void backupPage(float x, float y, float w) {
        head(L"Backups", x, y); say(L"A copy is kept after every change. The newest 300 stay, then the last one from each day.", R(x + 8, y + 22, w, 20), C::muted, f12.Get()); y += 48; float vh = H - y - 136; if (wheel && mx > x) scroll -= wheel * .6f; scroll = std::min(std::max(0.f, list.size() * 38.f - vh), std::max(0.f, scroll)); int go = -1;
        t->PushAxisAlignedClip(R(x, y, w, vh), D2D1_ANTIALIAS_MODE_ALIASED); for (int i = 0; i < (int)list.size(); i++) { float yy = y + i * 38 - scroll; if (yy < y - 38 || yy > y + vh) continue; box(R(x, yy, w - 8, 34), C::panel); say(list[i].when, R(x + 12, yy, 170, 34)); say(list[i].docks ? std::to_wstring(list[i].items) + (list[i].items == 1 ? L" Item" : L" Items") + (list[i].docks > 1 ? L" On " + std::to_wstring(list[i].docks) + L" Docks" : Str()) : Str(L"No Docks"), R(x + 190, yy, 170, 34), C::muted); if (!i) say(L"Now", R(x + 370, yy, 60, 34), C::accent); else if (button(L"Restore", R(x + w - 104, yy + 3, 90, 28)) && my < y + vh && my > y) go = i; } t->PopAxisAlignedClip();
        Str at = backupFolder(); bool usual = sameFolder(at, backupUsual()); auto place = [&](const wchar_t* n, const Str& p, float yy, float room) { wchar_t s[512] = L""; PathCompactPathEx(s, p.c_str(), (UINT)std::min(500.f, std::max(12.f, room / 6.8f)), 0); say(n, R(x + 8, yy, 100, 32)); say(s, R(x + 108, yy, room, 32), C::muted, f12.Get()); };
        float a1 = H - 92, a2 = H - 48; place(L"Backups go in", at, a1 - 32, w - 116); if (button(L"Open Folder", R(x + w - 112, a1, 112, 32))) ShellExecute(0, 0, at.c_str(), 0, 0, SW_SHOWNORMAL); if (button(L"Change\u2026", R(x + 108, a1, 86, 32))) { backupChoose(h); load(); again = true; } if (!usual && button(L"Use The Usual One", R(x + 200, a1, 144, 32))) { backupGo(h, backupUsual()); load(); again = true; }
        bool two = !cfg.backupDir.empty(); place(L"Second copy", two ? cfg.backupDir : Str(L"None"), a2, w - 108 - (two ? 220 : 170)); if (button(two ? L"Change\u2026" : L"Add A Folder\u2026", R(x + w - (two ? 86 : 126), a2, two ? 86.f : 126.f, 32))) { auto v = pickFiles(h, L"Choose A Second Backup Folder", true, false); if (!v.empty()) backupSecondIs(h, v[0]); load(); } if (two && button(L"Stop Using It", R(x + w - 204, a2, 112, 32))) { cfg.backupDir.clear(); commit(); load(); }
        if (go > 0) { Str s; Config n; if (readTextFile(list[go].path, s) && fromText(s, n)) { rememberForUndo(); Config was = cfg; cfg = n; for (auto& k : was.themes) { bool in = false; for (auto& m : cfg.themes) if (!_wcsicmp(m.name.c_str(), k.name.c_str())) in = true; if (!in) { Config one; one.themes = { k }; setupTake(cfg, one, SP_THEMES); } } changed(); dockReloadIcons(); binChanged(); load(); again = true; } else ask(h, L"That Backup Can't Be Read", L"Nothing was changed. Try another one.", { L"OK" }); }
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
    void closed() override { loader.end(); setsTicket++; setsRead = false; rows.clear(); sets.clear(); toShow.clear(); peeks.clear(); winPeeks.clear(); removing = false; ticked.clear(); }
};
static Settings settings;
void openSettings(int page, int dock) { settings.page = page; if (dock) settings.dockSel = dock; settings.load(); if (settings.h) { ShowWindow(settings.h, SW_RESTORE); SetForegroundWindow(settings.h); settings.redraw(); return; } settings.open(L"StormDock Settings", 780, 700, 0); settings.iconsLoad(); settings.show(); }
static std::vector<SavedSetup> menuSetups;       // as they were when the menu opened
void setupsMenu(HMENU m) {
    HMENU s = CreatePopupMenu(); AppendMenu(m, MF_POPUP, (UINT_PTR)s, L"Saved Setups"); Str n; menuSetups = setupList(n); for (size_t i = 0; i < menuSetups.size() && i < 40; i++) { Str t = menuSetups[i].name; for (size_t k = 0; (k = t.find(L'&', k)) != Str::npos; k += 2) t.insert(k, 1, L'&'); AppendMenu(s, menuSetups[i].damaged ? MF_GRAYED : 0, 210 + i, (t + L"\u2026").c_str()); } if (!menuSetups.empty()) AppendMenu(s, MF_SEPARATOR, 0, 0); AppendMenu(s, 0, 200, L"Save Settings As\u2026"); AppendMenu(s, 0, 201, L"Manage Saved Setups\u2026");
}
bool setupsCommand(int c) { if (c < 200 || c > 250) return false; HWND o = settings.h; if (c == 201) { openSettings(8); return true; } if (o && !IsWindowEnabled(o)) { SetForegroundWindow(o); return true; } if (c == 200) setupSaveAs(o); else if (c - 210 < (int)menuSetups.size() && c >= 210) setupRecall(o, menuSetups[c - 210]); if (settings.h && settings.page == 8) { settings.load(); settings.redraw(); } return true; }
void uiRefresh() { if (settings.h) { if (settings.page == 3) settings.load(); settings.redraw(); } }
bool uiOpen() { return settings.h || editor.h || picker.h; }
bool uiMessage(MSG* m) {        // Tab, Enter and Escape in the editor's text boxes
    if (!editor.h || m->message != WM_KEYDOWN || !IsChild(editor.h, m->hwnd)) return false; if (m->wParam == VK_ESCAPE) { editor.close(); return true; } if (m->wParam == VK_RETURN) { editor.save(); return true; }
    if (m->wParam == VK_TAB) { int n = (int)editor.ed.size(), i = 0; while (i < n && editor.ed[i] != m->hwnd) i++; bool sh = GetKeyState(VK_SHIFT) & 0x8000; i += sh ? -1 : 1; if (i < 0 || i >= n) { SetFocus(editor.h); editor.focus = sh ? editor.count - 1 : 0; editor.showFocus = true; editor.redraw(); } else { SetFocus(editor.ed[i]); SendMessage(editor.ed[i], EM_SETSEL, 0, -1); } return true; } return false;
}
