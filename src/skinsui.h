// Window skins in the settings window: turning them on, the skin maker, and skin files. Part of ui.cpp.
#include "skins.h"

static void skinTurnAsk(HWND h, bool on) {
    if (on && ask(h, L"Turn On Window Skins?", L"To draw another program's frame, or the scroll bars and headings in File Explorer, StormDock loads a small file into that program while it runs. No program or Windows file is changed, and turning this off puts every window back.\n\nA fault there could make that program crash, so save your work first. StormDock leaves out games, security programs and anything run as administrator, and skips a program by itself if it crashes twice.\n\nThe Programs list here says which ones to use it on.", { L"Turn On", L"Cancel" }, true) != 0) return; skinsTurn(on);
}
static Str skinFree(const Str& n) { WindowSkin s; for (int i = 1;; i++) { Str t = i == 1 ? n : n + L" " + std::to_wstring(i); if (!skinFind(L"own:" + t, s)) return t; } }
static void skinImport(HWND h, Str& pick) {
    auto v = pickFiles(h, L"Import A Window Skin", false, true, L"StormDock Window Skins\0*.stormskin\0All Files\0*.*\0"); Str last, bad; for (auto& f : v) { WindowSkin s; Str why; if (!skinRead(f, s, why)) { bad += Str(PathFindFileName(f.c_str())) + L": " + why + L"\n"; continue; } for (auto& c : s.name) if (wcschr(L"\\/:*?\"<>|", c)) c = L'-'; while (!s.name.empty() && (s.name.back() == L'.' || s.name.back() == L' ')) s.name.pop_back(); if (!skinNameWrong(s.name).empty()) s.name = L"Imported Skin"; s.name = skinFree(s.name); if (skinSave(s, why)) last = s.id; else bad += why + L"\n"; }
    if (!last.empty()) { pick = last; commit(); } if (!bad.empty()) ask(h, L"Some Skins Couldn't Be Imported", bad, { L"OK" }, true);
}
static void skinExport(HWND h, const WindowSkin& s) {
    wchar_t f[MAX_PATH]; wcsncpy_s(f, (s.name + L".stormskin").c_str(), _TRUNCATE); OPENFILENAME o{ sizeof o }; o.hwndOwner = h; o.lpstrFile = f; o.nMaxFile = MAX_PATH; o.lpstrFilter = L"StormDock Window Skins\0*.stormskin\0"; o.lpstrDefExt = L"stormskin"; o.lpstrTitle = L"Export This Skin"; o.Flags = OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST; if (GetSaveFileName(&o) && !writeSafe(f, skinText(s))) ask(h, L"It Couldn't Be Exported", Str(L"The file couldn't be written:\n") + f, { L"OK" }, true);
}

struct SkinMaker : Win {
    bool night = false;       // it is for while Windows is dark
    WindowSkin s, base; std::function<void()> done; Str was;
    int look = -1; bool ownMain = false, ownBtn = false, ownClose = false; UINT32 btnC = 0, closeC = 0;       // base: what the shades are worked out from, so trying colours never wears them away. own: the person has picked that colour here
    void begin() { base = s; ownMain = ownBtn = ownClose = false; look = -1; const wchar_t* ids[] = { L"xp-blue", L"media-center", L"zune", L"seven", L"vista-aero" }; for (int i = 0; i < 5; i++) if (s.id == ids[i]) look = i; btnC = s.glass ? s.btnA : s.btnB; closeC = s.closeB; }
    void recolour(UINT32 c) {
        WindowSkin n = base; n.buttons = s.buttons == 3 || base.buttons == 3 ? base.buttons : s.buttons; skinRecolour(n, c); memcpy(s.cap, n.cap, sizeof s.cap); memcpy(s.off, n.off, sizeof s.off); s.side = n.side; s.sideOff = n.sideOff; s.edge = n.edge; s.edgeOff = n.edgeOff; s.text = n.text; s.textOff = n.textOff; s.shade = n.shade; s.tint = n.tint;
        if (ownBtn) skinButtonColour(s, btnC, false); else if (s.buttons != 2) { s.btnA = n.btnA; s.btnB = n.btnB; s.glyph = n.glyph; btnC = s.glass ? s.btnA : s.btnB; } if (ownClose) skinButtonColour(s, closeC, true);
    }
    void wear(int i) {       // another look, in the colours already picked
        const wchar_t* ids[] = { L"xp-blue", L"media-center", L"zune", L"seven", L"vista-aero" }; WindowSkin n; if (!skinFind(ids[i], n)) return; UINT32 c = skinMain(s); n.id = s.id; n.name = s.name; n.author = s.author; n.own = s.own; s = base = n; look = i; if (!ownBtn) btnC = s.glass ? s.btnA : s.btnB; if (!ownClose) closeC = s.closeB; if (ownMain) recolour(c); else { if (ownBtn) skinButtonColour(s, btnC, false); if (ownClose) skinButtonColour(s, closeC, true); }
    } static COLORREF* own() { static COLORREF c[16]; return c; }
    bool pick(UINT32& v) { CHOOSECOLOR c{ sizeof c, h }; c.rgbResult = RGB(v >> 16 & 255, v >> 8 & 255, v & 255); c.lpCustColors = own(); c.Flags = CC_FULLOPEN | CC_RGBINIT; if (!ChooseColor(&c)) return false; v = GetRValue(c.rgbResult) << 16 | GetGValue(c.rgbResult) << 8 | GetBValue(c.rgbResult); return true; }
    bool swatch(const wchar_t* n, float x, float y, UINT32& v) { auto r = R(x, y, 200, 32); bool go = hit(r); box(r, in(r) ? C::lift : C::raised); frame(r, C::line); auto q = R(x + 6, y + 6, 32, 20); box(q, v, 4); frame(q, C::muted, 4); say(n, R(x + 48, y, 148, 32)); return go && pick(v); }
    void save() {
        Str n = s.own ? s.name : skinFree(L"My " + s.name); if (!askName(h, L"Save This Skin", L"It appears under Your Own. Saving under a name you've already used replaces that one.", n, skinNameWrong)) return; WindowSkin old; if (n != was && skinFind(L"own:" + n, old) && ask(h, L"Replace \u201C" + n + L"\u201D?", L"You already have a skin with that name. A copy of it is in the backup folder.", { L"Replace It", L"Cancel" }) != 0) return;
        s.name = n; Str e; bool ok = skinSave(s, e); if (!e.empty()) ask(h, ok ? L"Saved Without A Backup" : L"It Wasn't Saved", e, { L"OK" }, true); if (!ok) return; (night && !cfg.skinDark.empty() ? cfg.skinDark : cfg.skin) = s.id; auto d = done; close(); commit(); if (d) d();
    }
    void draw() override {
        float pw = W - 40, ph = 150; Pix p = skinSample(s, (int)(pw * k), (int)(ph * k), k, L"This Is How It Looks"); if (p.w) { ComPtr<ID2D1Bitmap> m; t->CreateBitmap(D2D1::SizeU(p.w, p.h), p.px.data(), p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); if (m) t->DrawBitmap(m.Get(), R(20, 20, pw, ph)); }
        float y = 178, x = 20, x2 = 230, x3 = 440; head(L"Look", x, y); y += 26; int l = choice(x, y, pw, { L"XP", L"XP Glossy", L"XP Zune", L"7 Aero", L"Vista Aero" }, look, 30); if (l >= 0) wear(l); y += 42;
        UINT32 main = skinMain(s); if (swatch(L"Main Colour\u2026", x, y, main)) { ownMain = true; recolour(main); } if (swatch(L"Other Buttons\u2026", x2, y, btnC)) { ownBtn = true; skinButtonColour(s, btnC, false); } if (swatch(L"Close Button\u2026", x3, y, closeC)) { ownClose = true; skinButtonColour(s, closeC, true); } y += 40; if (swatch(L"Title Text\u2026", x, y, s.text)) {} swatch(L"Outline\u2026", x2, y, s.edge); swatch(L"Inactive Text\u2026", x3, y, s.textOff); y += 48;
        float hw = (W - 60) / 2, r2 = x + hw + 20; slider(L"Title Bar Height", L" px", x, y, hw, s.height, 22, 48); slider(L"Border Width", L" px", r2, y, hw, s.border, 1, 12); y += 48; slider(L"Rounded Corners", L" px", x, y, hw, s.radius, 0, 14); slider(L"Title Size", L" px", r2, y, hw, s.size, 9, 22); y += 48;
        if (s.glass) { const float tw = (W - 80) / 3; slider(L"Colour Strength", L"%", x, y, tw, s.strength, 0, 100); slider(L"Shine", L"%", x + tw + 20, y, tw, s.shine, 0, 100); slider(L"See-Through Inside", L"%", x + 2 * tw + 40, y, tw, s.clear, 0, 60); } else { bool sh = s.shadeKind != 0; if (toggle(L"Shadow Under The Title", L"", x, y + 4, hw, sh)) s.shadeKind = sh ? 1 : 0; } y += 50;
        head(L"Frame", x, y); head(L"Buttons", r2, y); y += 26; int r = choice(x, y, hw, { L"Glass", L"Solid" }, s.glass ? 0 : 1, 30); if (r >= 0 && (r == 0) != s.glass) { UINT32 c = skinMain(s); if (r == 0) { s.glass = true; s.tint = c; s.shadeKind = 2; skinRecolour(s, c); } else { WindowSkin b = skinsBuiltIn()[0]; s.glass = false; for (int i = 0; i < 6; i++) { s.cap[i] = b.cap[i]; s.off[i] = b.off[i]; s.at[i] = b.at[i]; } s.side = b.side; s.shadeKind = 1; s.rim = s.foot = false; if (s.buttons == 1) s.buttons = 0; skinRecolour(s, c); } base = s; look = -1; }
        r = choice(r2, y, hw, { L"Square", L"Joined", L"Raised", L"Glossy", L"Smooth" }, s.buttons, 30); if (r >= 0 && r != s.buttons) { s.buttons = r; if (r == 2) { s.btnA = s.closeA = 0xFFFFFF; s.btnB = s.closeB = 0xD4D0C8; s.glyph = 0; } else { skinButtonColour(s, btnC, false); skinButtonColour(s, closeC, true); if (r == 4) s.glyph = 0x4A5068; } } y += 40; bool b = s.weight >= 600; if (toggle(L"Bold Title", L"", x, y, hw, b)) s.weight = b ? 700 : 400; toggle(L"Title In The Middle", L"", r2, y, hw, s.centre);
        if (button(L"Cancel", R(W - 246, H - 48, 100, 32))) { close(); return; } if (button(L"Save\u2026", R(W - 138, H - 48, 118, 32), false, true)) save();
    }
    void closed() override { done = nullptr; }
};
static SkinMaker skinMaker;
static void skinMake(HWND o, const WindowSkin& s, std::function<void()> done) { if (skinMaker.h) { SetForegroundWindow(skinMaker.h); return; } skinMaker.s = s; skinMaker.was = s.own ? s.name : L""; skinMaker.done = done; skinMaker.begin(); skinMaker.open(L"Make A Window Skin", 660, 632, o); skinMaker.show(); }
static void skinMenu(HWND h, const WindowSkin& s, std::function<void()> done) {
    HMENU m = CreatePopupMenu(); AppendMenu(m, 0, 1, s.own ? L"Change\u2026" : L"Make One Like This\u2026"); AppendMenu(m, 0, 2, L"Export\u2026"); if (s.own) AppendMenu(m, 0, 3, L"Delete\u2026"); POINT p; GetCursorPos(&p); int c = TrackPopupMenu(m, TPM_RETURNCMD, p.x, p.y, 0, h, 0); DestroyMenu(m); if (c == 1) skinMake(h, s, done); else if (c == 2) skinExport(h, s);
    else if (c == 3 && ask(h, L"Delete \u201C" + s.name + L"\u201D?", L"It goes to the Recycle Bin, and copies stay in the backup folder." + Str(skinNow() == s.id ? L" It's in use now, so windows change to XP Blue." : L""), { L"Delete", L"Cancel" }) == 0) { if (!skinDelete(s)) ask(h, L"It Couldn't Be Deleted", L"Windows wouldn't move the file to the Recycle Bin.", { L"OK" }, true); else { bool ch = false; if (cfg.skin == s.id) cfg.skin = L"xp-blue", ch = true; if (cfg.skinDark == s.id) cfg.skinDark = L"xp-blue", ch = true; for (size_t i = cfg.skinFor.size(); i-- > 0;) if (cfg.skinFor[i].second == s.id) cfg.skinFor.erase(cfg.skinFor.begin() + i), ch = true; if (ch) commit(); } }
}
