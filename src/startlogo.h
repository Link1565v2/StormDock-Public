// The little logo on the Start buttons StormDock draws: the bolt, others drawn here, or a picture of the person's own. Part of startbutton.h.
// cfg.skinLogo is "" for the bolt, "logo:" and a word for one of these, or a picture's file. cfg.skinLogoSize is in hundredths of its usual size.
#pragma once
// A drawing is in a square of 100: M, L, C and Z as in an .svg, and O for an oval (its middle, then how far it reaches across and down). line: how thick, or 0 to fill it. Colours: top, middle, foot
struct LogoPart { const char* d; float line; UINT32 c[3]; };
struct LogoArt { const wchar_t *id, *name; UINT32 main; LogoPart part[3]; };
static const LogoArt LOGOS[] = {
    { L"logo:white", L"White Bolt", 0xFFFFFF, { { "BOLT", 0, { 0xFFFFFF, 0xFFFFFF, 0xDDE4EC } } } },
    { L"logo:blue", L"Blue Bolt", 0x2E9BFF, { { "BOLT", 0, { 0xD6F1FF, 0x4DB4FF, 0x0A62D8 } } } },
    { L"logo:cloud", L"Storm Cloud", 0xE4ECF5, { { "M44 50 L68 50 L56 70 L72 70 L38 100 L47 79 L33 79 Z", 0, { 0xFFE680, 0xFFCB3D, 0xF08C00 } }, { "M23 64 C9 64 0 55 0 44 C0 33 9 25 20 24 C24 10 35 2 49 2 C64 2 75 11 78 24 C91 24 100 33 100 44 C100 56 91 64 78 64 Z", 0, { 0xFFFFFF, 0xEEF4FB, 0xA9BBD2 } }, { "M48 52 L66 52 L55 70 L69 70 L40 97 L49 77 L36 77 Z", 0, { 0xFFE680, 0xFFCB3D, 0xF08C00 } } } },
    { L"logo:star", L"Star", 0xFFC72E, { { "M50 1 L64.5 34 L100 37.5 L73.3 61.3 L81 96.5 L50 78.2 L19 96.5 L26.7 61.3 L0 37.5 L35.5 34 Z", 0, { 0xFFF6C4, 0xFFD23F, 0xF09400 } } } },
    { L"logo:heart", L"Heart", 0xF0304A, { { "M50 93 C32 77 1 57 1 31 C1 15 13 5 27 5 C37 5 46 11 50 20 C54 11 63 5 73 5 C87 5 99 15 99 31 C99 57 68 77 50 93 Z", 0, { 0xFF9AA6, 0xF23550, 0xB80A2C } } } },
    { L"logo:flame", L"Flame", 0xFF7A1A, { { "M52 0 C57 22 87 36 87 66 C87 87 70 100 50 100 C30 100 13 87 13 66 C13 50 22 40 29 30 C31 39 35 43 41 45 C38 28 42 11 52 0 Z", 0, { 0xFFC24A, 0xFF7A1A, 0xD92B0A } }, { "M52 46 C55 60 70 65 70 80 C70 91 61 98 50 98 C39 98 30 91 30 80 C30 71 36 66 40 60 C42 65 44 67 47 68 C46 60 47 52 52 46 Z", 0, { 0xFFF7C0, 0xFFE05A, 0xFFB01E } } } },
    { L"logo:moon", L"Moon", 0xE8EDF7, { { "M62 3 C36 6 16 27 16 53 C16 80 38 99 63 98 C77 97 87 91 95 80 C67 85 45 68 45 42 C45 26 51 13 62 3 Z", 0, { 0xFFFFFF, 0xF1F1E4, 0xB9C0D4 } } } },
    { L"logo:crown", L"Crown", 0xFFC72E, { { "M11 74 L2 26 L28 46 L50 10 L72 46 L98 26 L89 74 Z", 0, { 0xFFF6C4, 0xFFD23F, 0xF09400 } }, { "M12 80 L88 80 L87 92 L13 92 Z", 0, { 0xFFE27A, 0xF5B01C, 0xC97700 } }, { "O50 9 7 7 O3 25 6 6 O97 25 6 6", 0, { 0xFFF6C4, 0xFFD23F, 0xF5A300 } } } },
    { L"logo:paw", L"Paw", 0xFFFFFF, { { "M50 46 C64 46 84 66 84 81 C84 92 76 97 68 96 C61 95 56 92 50 92 C44 92 39 95 32 96 C24 97 16 92 16 81 C16 66 36 46 50 46 Z O33 19 11 16 O67 19 11 16 O11 45 10 14 O89 45 10 14", 0, { 0xFFFFFF, 0xFFFFFF, 0xD5DEE8 } } } },
    { L"logo:note", L"Music Note", 0xFFFFFF, { { "M32 14 L92 2 L92 73 L80 73 L80 27 L44 34 L44 84 L32 84 Z O27 84 18 13 O75 73 18 13", 0, { 0xFFFFFF, 0xFFFFFF, 0xCFDCEC } } } },
    { L"logo:power", L"Power", 0xFFFFFF, { { "M28 25 C15 33 8 44 8 57 C8 78 27 94 50 94 C73 94 92 78 92 57 C92 44 85 33 72 25", 12, { 0xFFFFFF, 0xFFFFFF, 0xCFDCEC } }, { "M50 7 L50 49", 12, { 0xFFFFFF, 0xFFFFFF, 0xF2F6FA } } } },
    { L"logo:leaf", L"Leaf", 0x8FD42C, { { "M97 3 C102 58 80 92 42 88 C34 87 27 84 22 80 C10 60 14 38 34 24 C52 12 76 16 97 3 Z", 0, { 0xE4FF9E, 0x9BDC34, 0x3F9A12 } }, { "M3 98 C20 72 42 50 72 34", 7, { 0xF6FFDC, 0xE4F9B0, 0xCDEB8A } } } },
    { L"logo:dots", L"Dots", 0xFFFFFF, { { "O14 14 13 13 O50 14 13 13 O86 14 13 13 O14 50 13 13 O50 50 13 13 O86 50 13 13 O14 86 13 13 O50 86 13 13 O86 86 13 13", 0, { 0xFFFFFF, 0xFFFFFF, 0xCFDCEC } } } },
};
static const wchar_t NO_LOGO[] = L"logo:none";
bool logoBuiltIn(const Str& s) { return s.compare(0, 5, L"logo:") == 0; }
std::vector<StartOrb> logoList() { std::vector<StartOrb> v{ { L"", L"StormDock's Bolt" } }; for (auto& l : LOGOS) v.push_back({ l.id, l.name }); v.push_back({ NO_LOGO, L"No Logo" }); return v; }
static const Str* logoTry;       // while the settings page draws one that isn't chosen
static const Str& logoNow() { return logoTry ? *logoTry : cfg.skinLogo; }
static Str logoFolder() { return dataDir + L"\\Start Logos"; }
std::vector<Str> logoMine() {
    std::vector<Str> v; WIN32_FIND_DATA d; HANDLE h = FindFirstFile((logoFolder() + L"\\*.png").c_str(), &d); if (h != INVALID_HANDLE_VALUE) { do if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) v.push_back(logoFolder() + L"\\" + d.cFileName); while (FindNextFile(h, &d)); FindClose(h); } std::sort(v.begin(), v.end(), [](const Str& a, const Str& b) { return StrCmpLogicalW(a.c_str(), b.c_str()) < 0; }); return v;
}
static Pix logoTrim(const Pix& p) {        // without the empty room round it, so every picture comes out as big as the others
    int l = p.w, t = p.h, r = -1, b = -1; for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) if (p.px[(size_t)y * p.w + x] >> 24 > 10) l = std::min(l, x), r = std::max(r, x), t = std::min(t, y), b = std::max(b, y); Pix o; if (r < l) return o; o.w = r - l + 1; o.h = b - t + 1; o.px.resize((size_t)o.w * o.h); for (int y = 0; y < o.h; y++) std::copy_n(p.px.begin() + (size_t)(y + t) * p.w + l, o.w, o.px.begin() + (size_t)y * o.w); return o;
}
static const Pix& logoPic(const Str& file) {       // the last few read, until they change
    struct One { Pix p; FILETIME when{}; }; static std::map<Str, One> all; WIN32_FILE_ATTRIBUTE_DATA a{}; GetFileAttributesEx(file.c_str(), GetFileExInfoStandard, &a); auto f = all.find(file); if (f != all.end() && !CompareFileTime(&f->second.when, &a.ftLastWriteTime)) return f->second.p; if (all.size() > 60) all.clear(); One& o = all[file]; o = {}; o.when = a.ftLastWriteTime; Pix p; if (startRead(file, p)) o.p = logoTrim(p); return o.p;
}
static const LogoArt* logoDrawn(const Str& id) { for (auto& l : LOGOS) if (id == l.id) return &l; return 0; }
struct LogoSize { float w, h; };
static float logoShape() {        // how wide it is for its height; 0 when there is none. One that can't be read any more gives way to the bolt
    const Str& id = logoNow(); if (id == NO_LOGO) return 0; if (auto* l = logoDrawn(id)) return !strcmp(l->part[0].d, "BOLT") ? BOLT_WIDE : 1; if (!id.empty() && !logoBuiltIn(id)) if (auto& p = logoPic(id); p.w) return std::min(6.f, std::max(.1f, (float)p.w / p.h)); return BOLT_WIDE;
}
// z: how tall the bolt is there. wide, tall: the most there is room for. The others are made to look as big as the bolt
static LogoSize logoFit(float z, float wide, float tall) { float a = logoShape(); if (!a) return { 0, 0 }; float h = a > 1.1f ? z * 1.1f / a : z; if (a > 1.1f) h = std::min(z, h * std::min(1.25f, sqrtf(a / 1.1f))); h *= cfg.skinLogoSize / 100.f; h = std::min(h, std::min(tall, wide / a)); return { h * a, h }; }
static LogoSize logoIn(float bolt, float d) { float a = logoShape(); if (!a) return { 0, 0 }; float h = std::min(bolt * sqrtf(1 + BOLT_WIDE * BOLT_WIDE), d) * cfg.skinLogoSize / 100.f / sqrtf(1 + a * a); h = std::min(h, d * .94f / sqrtf(1 + a * a)); return { h * a, h }; }       // in a ball d across: from corner to corner as far as the bolt goes
static void logoInk(RT* t, const LogoArt& l, float x, float y, float z, int plain) {       // plain: 1 in white, 2 in dark grey, where its own colour would be lost
    ComPtr<ID2D1Factory> f; t->GetFactory(&f); z /= 100; for (auto& q : l.part) {
        if (!q.d) break; ComPtr<ID2D1PathGeometry> g; ComPtr<ID2D1GeometrySink> i; f->CreatePathGeometry(&g); if (!g || FAILED(g->Open(&i))) return; i->SetFillMode(D2D1_FILL_MODE_WINDING); bool on = false; auto p = [&](float a, float b) { return D2D1::Point2F(x + a * z, y + b * z); }; auto end = [&](bool shut) { if (on) i->EndFigure(shut ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN); on = false; };
        for (const char* s = q.d; *s;) {
            char c = *s++; if (c == ' ') continue; float v[6]; int n = c == 'C' ? 6 : c == 'O' ? 4 : c == 'Z' ? 0 : 2; for (int k = 0; k < n; k++) { char* e; v[k] = strtof(s, &e); s = e; }
            if (c == 'Z') end(true); else if (c == 'M') { end(false); i->BeginFigure(p(v[0], v[1]), D2D1_FIGURE_BEGIN_FILLED); on = true; } else if (c == 'L') i->AddLine(p(v[0], v[1])); else if (c == 'C') i->AddBezier({ p(v[0], v[1]), p(v[2], v[3]), p(v[4], v[5]) }); else if (c == 'O') { end(false); i->BeginFigure(p(v[0] - v[2], v[1]), D2D1_FIGURE_BEGIN_FILLED); D2D1_SIZE_F r{ v[2] * z, v[3] * z }; for (int k = 1; k >= -1; k -= 2) i->AddArc({ p(v[0] + v[2] * k, v[1]), r, 0, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_SMALL }); i->EndFigure(D2D1_FIGURE_END_CLOSED); }
        }
        end(false); if (FAILED(i->Close())) return; D2D1_RECT_F r; g->GetBounds(0, &r); auto w = [&](int k) { return col(plain == 2 ? mix(0x56657C, 0x1E2836, k / 2.) : plain ? mix(0xFFFFFF, q.c[k], &q == l.part ? .1 * k : .35) : q.c[k]); }; auto b = down(t, r.top, r.bottom, { { 0, w(0) },{ .5f, w(1) },{ 1, w(2) } }); if (!b) return; if (!q.line) { t->FillGeometry(g.Get(), b.Get()); continue; } ComPtr<ID2D1StrokeStyle> st; f->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), 0, 0, &st); t->DrawGeometry(g.Get(), b.Get(), q.line * z, st.Get());
    }
}
static void logoArt(Pix& on, float x, float y, LogoSize z, UINT32 back, UINT32 shade, float a, float soft, float dx, float dy, bool pale = false) {       // as boltArt. pale: on light grey, where white ones are drawn dark
    if (z.h < 1) return; const Str& id = logoNow(); const LogoArt* l = logoDrawn(id); const Pix* p = l || id.empty() || logoBuiltIn(id) ? 0 : &logoPic(id); if (!l && (!p || !p->w)) { boltArt(on, x, y, z.h, back, shade, a, soft, dx, dy); return; } Pix k; k.w = on.w; k.h = on.h; k.px.resize(on.px.size());
    if (p) place(k, resizePix(*p, std::max(1, (int)(z.w + .5f)), std::max(1, (int)(z.h + .5f))), (int)(x + .5f), (int)(y + .5f)); else k = picture(on.w, on.h, [&](RT* t) {
        if (strcmp(l->part[0].d, "BOLT")) { int n = 0; for (int s = 0; s < 24; s += 8) n += abs((int)(l->main >> s & 255) - (int)(back >> s & 255)); logoInk(t, *l, x, y, z.h, pale && (l->main == 0xFFFFFF || id == L"logo:moon") ? 2 : back && n < 150); return; }
        auto& c = l->part[0].c; auto g = boltShape(t, x, y, z.h); auto b = down(t, y, y + z.h, { { 0, col(c[0]) },{ .45f, col(c[1]) },{ 1, col(c[2]) } }); if (g && b) t->FillGeometry(g.Get(), b.Get()); });
    if (pale && (id == L"logo:white" || id == L"logo:cloud")) a = .9f, dx = dy = soft * .3f; lay(on, k, shade, a, soft, dx, dy);
}

// ---- pictures the person brings ----
static bool logoOpen(const Str& file, Pix& p, Str& why) {
    const wchar_t* e = PathFindExtension(file.c_str()); bool prog = !_wcsicmp(e, L".exe") || !_wcsicmp(e, L".dll") || !_wcsicmp(e, L".icl") || !_wcsicmp(e, L".lnk"); if (prog) { if (loadIconFile(file, 256, p) && p.w) return true; why = L"It has no icon StormDock can read."; return false; } if (startRead(file, p, &why)) return true; if (size_t i = why.find(L"nothing to click"); i != Str::npos) why.replace(i, 16, L"nothing to see"); return false;
}
static bool startPlain(const Pix& p), startPink(const Pix& p); static void startClear(Pix& p, bool pink);
bool logoPlain(const Str& file) { Pix p; Str why; if (!logoOpen(file, p, why) || !startPlain(p)) return false; startClear(p, startPink(p)); return logoTrim(p).w != 0; }       // it has one colour all round it, and something else inside
bool logoKeep(const Str& file, bool clear, Str& made, Str& why) {        // kept as a .png of its own, so nothing is lost when the original goes
    Pix p, o; if (!logoOpen(file, p, why)) return false; if (clear && startPlain(p)) { Pix q = p; startClear(q, startPink(q)); if (logoTrim(q).w) p = std::move(q); } o = logoTrim(p); if (!o.w) { why = L"There is nothing in it to see."; return false; } if (int m = std::max(o.w, o.h); m > 256) o = resizePix(o, std::max(1, o.w * 256 / m), std::max(1, o.h * 256 / m)); std::string b; if (!o.w || !encodePng(o, b, 4u << 20)) { why = L"There wasn't enough memory to keep it."; return false; }
    SHCreateDirectoryEx(0, logoFolder().c_str(), 0); Str n = PathFindFileName(file.c_str()); n.resize(PathFindExtension(n.c_str()) - n.c_str()); if (n.size() > 80) n.resize(80); while (!n.empty() && (n.back() == L' ' || n.back() == L'.')) n.pop_back(); if (n.empty()) n = L"Logo"; why = L"It couldn't be written to " + logoFolder() + L". Check that the drive has room and isn't write-protected.";
    for (int i = 1; i < 1000; i++) { Str f = logoFolder() + L"\\" + n + (i > 1 ? L" (" + num(i) + L")" : L"") + L".png"; HANDLE h = CreateFile(f.c_str(), GENERIC_READ | GENERIC_WRITE, 0, 0, CREATE_NEW, 0, 0); if (h == INVALID_HANDLE_VALUE) { if (GetLastError() != ERROR_FILE_EXISTS) return false; h = CreateFile(f.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) continue; LARGE_INTEGER z{}; GetFileSizeEx(h, &z); std::string had(z.QuadPart == (LONGLONG)b.size() ? b.size() : 0, 0); DWORD got = 0; bool same = !had.empty() && ReadFile(h, &had[0], (DWORD)had.size(), &got, 0) && had == b; CloseHandle(h); if (same) { made = f; return true; } continue; }
        DWORD got = 0; bool ok = WriteFile(h, b.data(), (DWORD)b.size(), &got, 0) && got == b.size(); CloseHandle(h); if (!ok) { DeleteFile(f.c_str()); return false; } made = f; return true; } return false;
}
