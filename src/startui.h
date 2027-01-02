// Making a Start button from pictures: how StormDock took them is shown, and can be put right, before anything is kept. Part of ui.cpp.
#pragma once
#include "skins.h"
static const wchar_t START_KINDS[] = L"Pictures\0*.png;*.bmp;*.ico;*.gif;*.jpg;*.jpeg;*.tif;*.tiff;*.webp\0All Files\0*.*\0";

struct StartMaker : Boxes {
    std::vector<StartFiles> queue; size_t at = 0; StartDraft d; Str skin, last, bad, err; int rev = 0, made = 0; std::function<void(const Str&)> done; D2D1_RECT_F spot[3]{}; HWND from = 0;
    void tryIt() { startTry(d); rev++; }
    bool next() {        // the next one that can be read. The others are told of at the end, all together
        for (; at < queue.size(); at++) { Str why; if (startOpen(queue[at], d, why)) { d.name = cleanName(d.name); if (d.name.empty()) d.name = L"Start Button"; err.clear(); tryIt(); return true; } bad += why + L"\n\n"; } return false;
    }
    void step() { at++; if (next()) { SetWindowText(ed[0], d.name.c_str()); redraw(); } else close(); }
    bool keep() {
        Str n = cleanName(val(0)); while (!n.empty() && n[0] == L' ') n.erase(0, 1); if (n.empty()) { err = L"Give it a name."; SetFocus(ed[0]); redraw(); return false; } d.name = n; Str f, why; if (!startKeep(d, f, why)) { err = why; redraw(); return false; } last = f; made++; return true;
    }
    void okKey() override { if (keep()) step(); }
    void other(int i, const Str& f) { Str why; Pix p; if (!startRead(f, p, &why)) { ask(h, L"That Picture Can't Be Used", Str(PathFindFileName(f.c_str())) + L": " + why, { L"OK" }, true); return; } d.other[i] = std::move(p); d.from[i] = SL_OTHER; tryIt(); redraw(); }
    void change(int i) {
        HMENU m = CreatePopupMenu(); auto put = [&](int f, const Str& s) { AppendMenu(m, d.from[i] == f ? MF_CHECKED : 0, 1 + f, s.c_str()); }; const wchar_t* nth[] = { L"The First Look In The Picture", L"The Second Look In The Picture", L"The Third Look In The Picture" }; for (int q = 0; q < d.parts; q++) put(q, d.parts == 1 ? L"The Whole Picture" : nth[q]);
        if (i) { AppendMenu(m, MF_SEPARATOR, 0, 0); put(SL_SAME, L"Same As Usual"); put(SL_LIT, L"Usual, But Brighter"); put(SL_DARK, L"Usual, But Darker"); } AppendMenu(m, MF_SEPARATOR, 0, 0); put(SL_OTHER, L"Another Picture\u2026"); POINT p; GetCursorPos(&p); int c = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, h, 0); DestroyMenu(m); again = true;
        if (!c) return; if (c - 1 != SL_OTHER) { d.from[i] = c - 1; tryIt(); return; } auto v = pickFiles(h, L"Choose A Picture", false, false, START_KINDS); if (!v.empty()) other(i, v[0]);
    }
    void picture(D2D1_RECT_F r) {        // the file as it is, with lines where it is cut
        t->PushAxisAlignedClip(r, D2D1_ANTIALIAS_MODE_ALIASED); for (int y = 0; r.top + y * 8 < r.bottom; y++) for (int x = 0; r.left + x * 8 < r.right; x++) t->FillRectangle(R(r.left + x * 8, r.top + y * 8, 8, 8), c((x + y) & 1 ? 0x6A6A66 : 0x55554F)); t->PopAxisAlignedClip(); if (!d.pic.w) return;
        float bw = r.right - r.left - 16, bh = r.bottom - r.top - 16, z = std::min(std::min(bw / d.pic.w, bh / d.pic.h), 3.f), w = d.pic.w * z, hh = d.pic.h * z, x = (r.left + r.right - w) / 2, y = (r.top + r.bottom - hh) / 2; static Pix fitted; static int had = -1; int W = std::max(1, (int)(w * k)), H2 = std::max(1, (int)(hh * k)); static float hadK; if (had != rev || hadK != k) { fitted = resizePix(d.pic, W, H2); had = rev; hadK = k; }
        ComPtr<ID2D1Bitmap> m; if (fitted.w) t->CreateBitmap(D2D1::SizeU(fitted.w, fitted.h), fitted.px.data(), fitted.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); if (m) t->DrawBitmap(m.Get(), R(x, y, w, hh));
        for (int i = 0; i < d.parts && d.parts > 1; i++) { auto q = startArea(d, i); frame({ x + q.left * z - 1, y + q.top * z - 1, x + q.right * z + 1, y + q.bottom * z + 1 }, C::accent, 0, 1.5f); }
    }
    void draw() override {
        auto pr = R(20, 46, 190, 210); say(PathFindFileName(d.file.c_str()), R(20, 16, 190, 24), C::muted, f12.Get()); picture(pr); say(std::to_wstring(d.pic.w) + L" \u00D7 " + std::to_wstring(d.pic.h) + L" dots", R(20, 258, 190, 20), C::muted, f12.Get());
        float x = 232, w = W - x - 20, bw = (w - 20) / 3; head(L"How It Will Look", x - 8, 16); const wchar_t* cap[] = { L"Usual", L"Pointed At", L"Pressed" };
        for (int i = 0; i < 3; i++) { auto q = R(x + i * (bw + 10), 46, bw, 74); spot[i] = { q.left, q.top, q.right, q.bottom + 60 }; Pix p = skinStartSample(skin, L"draft:" + std::to_wstring(rev), 0, i, (int)(bw * k), (int)(74 * k), k); if (p.w) { ComPtr<ID2D1Bitmap> m; t->CreateBitmap(D2D1::SizeU(p.w, p.h), p.px.data(), p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); if (m) t->DrawBitmap(m.Get(), q); } say(d.from[i] == SL_OTHER ? Str(cap[i]) + L" (own picture)" : Str(cap[i]), R(q.left, q.bottom + 2, bw, 22), C::text, d.from[i] == SL_OTHER ? f12.Get() : 0, 1); if (button(L"Change\u2026", R(q.left, q.bottom + 28, bw, 28))) { change(i); if (!h) return; } }
        say(L"Change takes that look from another picture, or makes it from the usual one. You can also drop a picture on a look.", R(x, 184, w, 36), C::muted, f12.Get(), 0, true);
        float y = 286; head(L"Looks In This Picture", 12, y); y += 26; static const struct { int n; bool across; } LAY[] = { { 1, false },{ 3, false },{ 3, true },{ 2, false },{ 2, true } }; int cur = 0; for (int i = 0; i < 5; i++) if (LAY[i].n == d.parts && (d.parts == 1 || LAY[i].across == d.across)) cur = i; int r = choice(20, y, W - 40, { L"One", L"Three Down", L"Three Across", L"Two Down", L"Two Across" }, cur, 30); if (r >= 0 && r != cur) { startLay(d, LAY[r].n, LAY[r].across); tryIt(); }
        y += 34; const wchar_t* told[] = { L"The whole picture is one button. StormDock brightens it when it's pointed at and darkens it when it's pressed.", L"Three, one below another: usual, pointed at, pressed.", L"Three, side by side: usual, pointed at, pressed.", L"Two, one below the other: usual and pressed. Pointed at is made from the usual one.", L"Two, side by side: usual and pressed. Pointed at is made from the usual one." }; bool others = false; for (int f : d.from) others |= f == SL_OTHER; say(others ? L"This picture is cut as shown. The looks marked above have pictures of their own." : told[cur], R(20, y, W - 40, 20), C::muted, f12.Get()); y += 28;
        if (d.canClear) { if (toggle(L"See-Through Background", L"Takes away the plain colour round the button", 12, y, W - 24, d.clear)) tryIt(); } y += 54;
        say(L"Name", R(20, y, 60, 32)); put(0, 80, y, W - 100); y += 36; if (!err.empty()) say(err, R(80, y, W - 100, 22), C::bad, f12.Get()); size_t left = queue.size() - at; if (left > 1) say(std::to_wstring(at + 1) + L" of " + std::to_wstring(queue.size()), R(20, H - 48, 90, 32), C::muted);
        if (button(L"Cancel", R(W - (left > 1 ? 454 : 236), H - 48, 100, 32))) { close(); return; } if (left > 1) { if (button(L"Skip", R(W - 346, H - 48, 90, 32))) { step(); return; } if (button(L"Add All " + std::to_wstring(left), R(W - 248, H - 48, 116, 32))) { while (h && at < queue.size()) { if (!keep()) return; at++; if (!next()) break; SetWindowText(ed[0], d.name.c_str()); } close(); return; } } if (button(left > 1 ? L"Add This" : L"Add", R(W - 124, H - 48, 104, 32), false, true) || key == VK_RETURN) { key = 0; okKey(); }
    }
    LRESULT extra(UINT m, WPARAM w, LPARAM l, bool& dn) override {
        if (m == WM_DROPFILES) { POINT p; DragQueryPoint((HDROP)w, &p); auto v = dropped((HDROP)w); dn = true; float x = p.x / k, y = p.y / k; for (int i = 0; i < 3; i++) if (!v.empty() && x >= spot[i].left && x < spot[i].right && y >= spot[i].top && y < spot[i].bottom) { other(i, v[0]); return 0; } auto g = startGroup(v); queue.insert(queue.end(), g.begin(), g.end()); redraw(); return 0; } return Boxes::extra(m, w, l, dn);
    }
    static std::vector<Str> dropped(HDROP d) { std::vector<Str> v; UINT n = DragQueryFile(d, ~0u, 0, 0); for (UINT i = 0; i < n && i < 500; i++) { Str s(DragQueryFile(d, i, 0, 0) + 1, 0); DragQueryFile(d, i, &s[0], (UINT)s.size()); s.resize(s.size() - 1); v.push_back(s); } DragFinish(d); return v; }
    void closed() override { Boxes::closed(); d = {}; queue.clear(); auto f = std::move(done); done = nullptr; Str b = bad, l = last; bad.clear(); HWND o = from; auto* go = new std::function<void()>([=] { if (f && !l.empty()) f(l); if (!b.empty()) told(o, b); }); if (!IsWindow(o) || !PostMessage(o, WM_UI_RUN, 0, (LPARAM)go)) delete go; }        // once this window has gone
    static void told(HWND o, Str b) { size_t n = 0, i = 0; while ((i = b.find(L"\n\n", i)) != Str::npos) { i += 2; if (++n == 6 && i < b.size()) { b.resize(i); b += L"And more."; break; } } ask(o, n == 1 ? L"A Picture Couldn't Be Used" : L"Some Pictures Couldn't Be Used", b, { L"OK" }, true); }
};
static StartMaker startMaker;
static void startMake(HWND o, const Str& skin, const std::vector<Str>& files, std::function<void(const Str&)> done) {
    if (files.empty()) return; if (startMaker.h) { SetForegroundWindow(startMaker.h); return; } auto& m = startMaker; m.queue = startGroup(files); m.at = 0; m.made = 0; m.last.clear(); m.bad.clear(); m.skin = skin; if (m.queue.empty()) { ask(o, L"There Are No Pictures In There", L"StormDock looks in a folder for .png, .bmp, .ico, .gif, .jpg, .tif and .webp pictures, but not in folders inside it.", { L"OK" }); return; }
    if (!m.next()) { Str b = m.bad; m.bad.clear(); m.queue.clear(); StartMaker::told(o, b); return; } m.done = done; m.from = o; m.open(L"Add A Start Button", 700, 540, o); m.add(m.d.name); DragAcceptFiles(m.h, TRUE); m.show();
}
