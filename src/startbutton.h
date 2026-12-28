// The Start button on the skinned taskbar: the bolt and the word, the round ones, and the pictures a person brings. Part of skins.cpp.
// All of it is drawn here, at the very size it is shown at.
#pragma once
static const struct { const wchar_t *id, *name; UINT32 c; } START_ORBS[] = { { L"orb:skin", L"Matches The Skin", 0 }, { L"orb:blue", L"Blue Orb", 0x1A6CC0 }, { L"orb:green", L"Green Orb", 0x3C9420 }, { L"orb:red", L"Red Orb", 0xBE2418 }, { L"orb:gold", L"Gold Orb", 0xCF8F0E }, { L"orb:purple", L"Purple Orb", 0x7440B8 }, { L"orb:black", L"Black Orb", 0x262A31 }, { L"orb:silver", L"Silver Orb", 0x9AA3B0 }, { L"orb:storm", L"Thunderstorm Orb", 1 }, { L"orb:chrome", L"Chrome Orb", 2 } };        // 1 and 2: pictures in colours of their own
bool startBuiltIn(const Str& s) { return s.compare(0, 4, L"orb:") == 0; }
std::vector<StartOrb> startOrbs() { std::vector<StartOrb> v; for (auto& b : START_ORBS) v.push_back({ b.id, b.name }); return v; }
static Str startFolder() { return dataDir + L"\\Start Buttons"; }

// Lays what is drawn over a picture, with a soft shadow under it. soft: how far it spreads, in dots; dx, dy: how far it falls
static void lay(Pix& on, const Pix& ink, UINT32 shade, float a, float soft, float dx, float dy) {
    if (!ink.w || ink.w != on.w || ink.h != on.h) return; int w = on.w, h = on.h;
    if (a > 0) {
        auto kern = [&](float off, int& r) { r = (int)ceilf(soft * 2.5f + fabsf(off)) + 1; std::vector<float> k(2 * r + 1); float sum = 0; for (int i = -r; i <= r; i++) { float d = (i + off) / std::max(.35f, soft); sum += k[i + r] = expf(-.5f * d * d); } for (auto& v : k) v /= sum; return k; };
        int rx, ry; auto kx = kern(dx, rx), ky = kern(dy, ry); std::vector<float> m((size_t)w * h), n(m);
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float s = 0; for (int i = -rx; i <= rx; i++) if (x + i >= 0 && x + i < w) s += kx[i + rx] * (ink.px[(size_t)y * w + x + i] >> 24); m[(size_t)y * w + x] = s; }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float s = 0; for (int i = -ry; i <= ry; i++) if (y + i >= 0 && y + i < h) s += ky[i + ry] * m[(size_t)(y + i) * w + x]; n[(size_t)y * w + x] = s; }
        for (size_t i = 0; i < n.size(); i++) { UINT32 q = (UINT32)(std::min(255.f, n[i]) * a + .5f); if (q) on.px[i] = skinOver(on.px[i], q << 24 | (shade >> 16 & 255) * q / 255 << 16 | (shade >> 8 & 255) * q / 255 << 8 | (shade & 255) * q / 255); }
    }
    for (size_t i = 0; i < ink.px.size(); i++) on.px[i] = skinOver(on.px[i], ink.px[i]);
}
const float BOLT_WIDE = .647f;       // of its height
static ComPtr<ID2D1PathGeometry> boltShape(RT* t, float x, float y, float h) {         // StormDock's own, as in branding\stormdock.svg
    ComPtr<ID2D1Factory> f; ComPtr<ID2D1PathGeometry> g; ComPtr<ID2D1GeometrySink> i; t->GetFactory(&f); f->CreatePathGeometry(&g); if (!g || FAILED(g->Open(&i))) return 0; float z = h / 456.8f; auto p = [&](float a, float b) { return D2D1::Point2F(x + (a - 97.01f) * z, y + (b - .19f) * z); };
    i->BeginFigure(p(297.75f, .19f), D2D1_FIGURE_BEGIN_FILLED); i->AddLine(p(392.6f, .87f)); i->AddBezier({ p(361.8f, 50.7f), p(325.3f, 100.5f), p(289.9f, 150.9f) }); i->AddLine(p(385.6f, 147.9f)); i->AddBezier({ p(292.5f, 250.9f), p(193.3f, 354), p(97.9f, 457) }); i->AddLine(p(97, 457)); i->AddBezier({ p(134.1f, 383.7f), p(180.1f, 310.4f), p(220.3f, 237.1f) }); i->AddLine(p(151.7f, 242.3f)); i->EndFigure(D2D1_FIGURE_END_CLOSED); return SUCCEEDED(i->Close()) ? g : 0;
}
static void boltInk(RT* t, float x, float y, float h, UINT32 on) {       // amber, or white where amber would be lost on what is behind it
    auto g = boltShape(t, x, y, h); if (!g) return; int r = on >> 16 & 255, gr = on >> 8 & 255, b = on & 255; bool warm = r > gr + 12 && r > b + 60; auto f = warm ? down(t, y, y + h, { { 0, col(0xFFFFFF) },{ .45f, col(0xFFFFFF) },{ 1, col(0xFFE9C4) } }) : down(t, y, y + h, { { 0, col(0xFFF3BE) },{ .4f, col(0xFFCB3D) },{ 1, col(0xF08C00) } }); if (f) t->FillGeometry(g.Get(), f.Get());
}
static void plainText(RT* t) { static ComPtr<IDWriteRenderingParams> p; if (!p) dwrite->CreateCustomRenderingParams(1.8f, 0, 0, DWRITE_PIXEL_GEOMETRY_FLAT, DWRITE_RENDERING_MODE_OUTLINE, &p); t->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); if (p) t->SetTextRenderingParams(p.Get()); }        // from the letters' outlines, so their curves are smooth at any size

// The balls and the golden bolt are StormDock's own pictures, in branding\start; the grey one is tinted to any colour
enum { ART_GLASS = 20, ART_STORM, ART_CHROME, ART_BOLT };
static const Pix& startArt(int id) { static Pix all[4]; Pix& p = all[id - ART_GLASS]; if (p.w) return p; HRSRC r = FindResource(hInst, MAKEINTRESOURCE(id), RT_RCDATA); HGLOBAL g = r ? LoadResource(hInst, r) : 0; if (void* b = g ? LockResource(g) : 0) decode((const BYTE*)b, SizeofResource(hInst, r), p); return p; }
static void place(Pix& on, const Pix& p, int x, int y) { for (int j = std::max(0, -y); j < p.h && y + j < on.h; j++) for (int i = std::max(0, -x); i < p.w && x + i < on.w; i++) { UINT32& v = on.px[(size_t)(y + j) * on.w + x + i]; v = skinOver(v, p.px[(size_t)j * p.w + i]); } }
static void boltArt(Pix& on, float x, float y, float h, UINT32 back, UINT32 shade, float a, float soft, float dx, float dy) {        // the bolt with its shadow: golden, or white where gold would be lost on what is behind it
    Pix k; k.w = on.w; k.h = on.h; k.px.resize(on.px.size()); int r = back >> 16 & 255, g = back >> 8 & 255, b = back & 255; const Pix& art = startArt(ART_BOLT); if (art.w && !(r > g + 12 && r > b + 60 && g > 70)) place(k, resizePix(art, std::max(1, (int)(h * art.w / art.h + .5f)), std::max(1, (int)(h + .5f))), (int)(x + .5f), (int)(y + .5f)); else k = picture(on.w, on.h, [&](RT* t) { boltInk(t, x, y, h, back); }); lay(on, k, shade, a, soft, dx, dy);
}
// A ball with the bolt in it. art: which picture. z: how big it all is, with room for a shadow, or a glow while it is pointed at
static Pix orb(UINT32 c, int state, int z, int art = ART_GLASS) {
    const Pix& a = startArt(art); if (!a.w) return {}; bool hot = state == 1, dn = state == 2; if (art == ART_STORM) c = 0x3A22A0; if (art == ART_CHROME) c = 0x2A2C30; int d = std::max(4, z - 2 * std::max(1, (int)(z * .055f + .5f))), at = (z - d) / 2; float m = z / 2.f; UINT32 glow = art == ART_CHROME ? 0xFFC850 : mix(c, 0xFFFFFF, .55);
    Pix o = picture(z, z, [&](RT* t) { ComPtr<ID2D1GradientStopCollection> g; ComPtr<ID2D1RadialGradientBrush> b; float e = d / 2.f / m; D2D1_GRADIENT_STOP s[] = { { 0, col(hot ? glow : 0) },{ e - .03f, col(hot ? glow : 0, hot ? .95f : .55f) },{ e + (1 - e) * .45f, col(hot ? glow : 0, hot ? .5f : .2f) },{ 1, col(hot ? glow : 0, 0) } }; t->CreateGradientStopCollection(s, 4, &g); if (g) t->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({ m, m }, {}, m, m), g.Get(), &b); if (b) t->FillEllipse({ { m, m }, m, m }, b.Get()); });
    Pix p = resizePix(a, d, d); if (!o.w || p.w != d) return {}; for (auto& v : p.px) {
        UINT32 q = v >> 24; if (!q) continue; UINT32 n = std::min(255u, (v >> 16 & 255) * 255 / q) << 16 | std::min(255u, (v >> 8 & 255) * 255 / q) << 8 | std::min(255u, (v & 255) * 255 / q); if (art == ART_GLASS) { double g = (n & 255) / 255.; n = g < .4 ? mix(mix(c, 0, .82), c, g / .4) : mix(c, 0xFFFFFF, (g - .4) / .6 * .9); }
        if (hot) { UINT32 e = 0; for (int s = 0; s < 24; s += 8) { int x = n >> s & 255, l = c >> s & 255; e |= (UINT32)std::min(255, x * 125 / 100 + l * (art == ART_CHROME ? 1 : 3) / 10) << s; } n = e; } if (dn) n = mix(n, 0, .3); v = q << 24 | (n >> 16 & 255) * q / 255 << 16 | (n >> 8 & 255) * q / 255 << 8 | (n & 255) * q / 255; }
    place(o, p, at, at); float h = d * (art == ART_CHROME ? .58f : .68f); boltArt(o, m - h * BOLT_WIDE / 2, m - h / 2, h, art == ART_GLASS ? c : 0, mix(c, 0, .85), .8f, z * .02f, 0, z * .015f); return o;
}

// ---- the person's own pictures: one, or three one below another (usual, pointed at, pressed), as those made for other Start buttons are ----
static bool startThree(int w, int h) { return h % 3 == 0 && h >= w * 9 / 10 && (h >= w * 2 || h / 3 >= 20 && w > h / 3 * 2); }
bool startRead(const Str& file, Pix& o) {
    const DWORD MOST = 48u << 20; o = {}; HANDLE f = CreateFile(file.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) return false; DWORD n = GetFileSize(f, 0), got = 0; std::vector<BYTE> b(n && n <= MOST ? n : 0); bool ok = !b.empty() && ReadFile(f, b.data(), n, &got, 0) && got == n; CloseHandle(f); if (!ok) return false;
    ComPtr<IStream> s; s.Attach(SHCreateMemStream(b.data(), n)); ComPtr<IWICBitmapDecoder> d; ComPtr<IWICBitmapFrameDecode> best; ComPtr<IWICFormatConverter> c; UINT many = 0, w = 0, h = 0; if (!s || FAILED(wic->CreateDecoderFromStream(s.Get(), 0, WICDecodeMetadataCacheOnDemand, &d)) || FAILED(d->GetFrameCount(&many))) return false;
    GUID kind{}; d->GetContainerFormat(&kind); for (UINT i = 0; i < std::min(many, kind == GUID_ContainerFormatIco ? 64u : 1u); i++) { ComPtr<IWICBitmapFrameDecode> q; UINT a, e; if (FAILED(d->GetFrame(i, &q)) || FAILED(q->GetSize(&a, &e)) || a < w) continue; best = q; w = a; h = e; }
    if (!best || !w || !h || w > 4096 || h > 8192 || (UINT64)w * h > 24u << 20 || FAILED(wic->CreateFormatConverter(&c)) || FAILED(c->Initialize(best.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, 0, 0, WICBitmapPaletteTypeCustom))) return false; o.w = w; o.h = h; o.px.resize((size_t)w * h); if (FAILED(c->CopyPixels(0, w * 4, (UINT)o.px.size() * 4, (BYTE*)o.px.data()))) { o = {}; return false; }
    // A .bmp made for a Start button keeps how see-through it is in its spare byte, which Windows' reader leaves out
    if (n > 54 && b[0] == 'B' && b[1] == 'M') { DWORD at = *(DWORD UNALIGNED*)&b[10], pack = *(DWORD UNALIGNED*)&b[30]; int bw = *(int UNALIGNED*)&b[18], bh = *(int UNALIGNED*)&b[22]; if (*(WORD UNALIGNED*)&b[28] == 32 && (!pack || pack == 3 || pack == 6) && bw == (int)w && (bh == (int)h || bh == -(int)h) && at <= n && (UINT64)w * h * 4 <= n - at) {
        std::vector<UINT32> v((size_t)w * h); bool any = false, done = true; for (UINT y = 0; y < h; y++) memcpy(&v[(size_t)y * w], &b[at + (size_t)(bh > 0 ? h - 1 - y : y) * w * 4], (size_t)w * 4); for (UINT32 q : v) { UINT32 a = q >> 24; any |= a != 0; done &= (q >> 16 & 255) <= a && (q >> 8 & 255) <= a && (q & 255) <= a; }
        if (any) { if (!done) for (auto& q : v) { UINT32 a = q >> 24; q = a << 24 | (q >> 16 & 255) * a / 255 << 16 | (q >> 8 & 255) * a / 255 << 8 | (q & 255) * a / 255; } o.px = v; } } }
    bool see = false; for (UINT32 v : o.px) see |= (v >> 24) != 0; if (!see) for (auto& v : o.px) v |= 0xFF000000; return true;
}
static Pix startCut(const Pix& p, int state) { bool three = startThree(p.w, p.h); int h = three ? p.h / 3 : p.h; Pix o; o.w = p.w; o.h = h; size_t at = three ? (size_t)state * h * p.w : 0; o.px.assign(p.px.begin() + at, p.px.begin() + at + (size_t)h * p.w); return o; }
static const Pix& startKept(const Str& file) {       // the last few read, until they change
    struct Kept { Pix p; FILETIME when; }; static std::map<Str, Kept> all; static const Pix none; WIN32_FILE_ATTRIBUTE_DATA a{}; if (!GetFileAttributesEx(file.c_str(), GetFileExInfoStandard, &a)) return none; auto i = all.find(file); if (i != all.end() && !CompareFileTime(&i->second.when, &a.ftLastWriteTime)) return i->second.p; if (all.size() > 40) all.clear(); auto& k = all[file]; k.when = a.ftLastWriteTime; startRead(file, k.p); return k.p;
}
std::vector<Str> startMine() {
    std::vector<Str> v; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((startFolder() + L"\\*.png").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) v.push_back(startFolder() + L"\\" + f.cFileName); while (FindNextFile(h, &f)); FindClose(h); } std::sort(v.begin(), v.end(), [](const Str& a, const Str& b) { return StrCmpLogicalW(a.c_str(), b.c_str()) < 0; }); return v;
}
bool startImport(const Str& file, Str& made) {       // kept as a .png of a sensible size, so nothing is lost when the original goes
    Pix p; if (!startRead(file, p)) return false; if (p.w < 8 || p.h < 8) return false; bool three = startThree(p.w, p.h); int n = three ? 3 : 1, h = p.h / n; const int TALL = 192; if (h > TALL || p.w > 800) { double z = std::min((double)TALL / h, 800. / p.w); int W = std::max(1, (int)(p.w * z + .5)), H = std::max(1, (int)(h * z + .5)); Pix o; o.w = W; o.h = H * n; for (int i = 0; i < n; i++) { Pix q = resizePix(startCut(p, i), W, H); if (q.w != W || q.h != H) return false; o.px.insert(o.px.end(), q.px.begin(), q.px.end()); } p = o; }
    std::string b; if (!encodePng(p, b, 8u << 20)) return false; SHCreateDirectoryEx(0, startFolder().c_str(), 0); Str base = PathFindFileName(file.c_str()); size_t c = base.rfind(L'.'); if (c != Str::npos && c) base.resize(c); if (base.size() > 80) base.resize(80);
    for (int i = 1; i < 1000; i++) { made = startFolder() + L"\\" + base + (i > 1 ? L" (" + num(i) + L")" : L"") + L".png"; HANDLE f = CreateFile(made.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (f != INVALID_HANDLE_VALUE) { std::string old(b.size(), 0); DWORD got = 0; bool same = GetFileSize(f, 0) == b.size() && ReadFile(f, &old[0], (DWORD)old.size(), &got, 0) && old == b; CloseHandle(f); if (same) return true; continue; } f = CreateFile(made.c_str(), GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0); if (f == INVALID_HANDLE_VALUE) return false; DWORD got = 0; bool ok = WriteFile(f, b.data(), (DWORD)b.size(), &got, 0) && got == b.size(); CloseHandle(f); if (!ok) DeleteFile(made.c_str()); return ok; } return false;
}
bool startDelete(const Str& file) { Str f = file + L'\0'; SHFILEOPSTRUCT o{}; o.wFunc = FO_DELETE; o.pFrom = f.c_str(); o.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI; return !SHFileOperation(&o) && !o.fAnyOperationsAborted; }

// ---- the one in use ----
const int START_ORB = 44;           // how tall a round one is unless the person says otherwise, at 100%. More than the bar, so it stands over the edge as Vista's did
static UINT32 startColour(const WindowSkin& s) { LookNow n = lookOf(s); return n.l && n.start ? n.start : s.start ? s.start : s.btnB; }
static bool startChosen(const WindowSkin& s, const Str& id, int high, int state, int bar, float k, Pix& o) {      // high: 0 to go by the kind of picture. bar: how tall the taskbar is, in dots
    if (id.empty()) return false; if (startBuiltIn(id)) { UINT32 c = startColour(s); for (auto& b : START_ORBS) if (id == b.id && b.c) c = b.c; o = orb(c, state, std::max(8, (int)((high ? high : START_ORB) * k + .5f)), c == 1 ? ART_STORM : c == 2 ? ART_CHROME : ART_GLASS); return o.w != 0; }
    const Pix& p = startKept(id); if (!p.w) return false; o = startCut(p, state); bool round = o.w * 10 <= o.h * 13; int h = high ? (int)(high * k + .5f) : round ? (int)((o.h >= 36 && o.h <= 60 ? o.h : 54) * k + .5f) : bar; h = std::max(8, h); o = resizePix(o, std::min((int)(400 * k), std::max(1, (int)((double)o.w * h / o.h + .5))), h); return o.w != 0;
}
static bool startShown(const WindowSkin& s, const Str& id, int high, int state, int bar, float k, Pix& o) { return id.empty() && skinVista(s) ? startChosen(s, L"orb:skin", 42, state, bar, k, o) : startChosen(s, id, high, state, bar, k, o); }       // Vista's own is an orb that stands over the bar
