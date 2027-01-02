// Windows' accent colour in the skin's: what Settings and other newer apps draw their switches and highlights with. Theirs is kept in window-accent.state and put back when this goes off, or StormDock closes. In skins.cpp
struct AccentPart { const wchar_t* key; const wchar_t* name; DWORD type; };
static const AccentPart accentParts[] = {
    { L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentPalette", REG_BINARY },{ L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"StartColorMenu", REG_DWORD },
    { L"Software\\Microsoft\\Windows\\DWM", L"AccentColor", REG_DWORD },{ L"Software\\Microsoft\\Windows\\DWM", L"ColorizationColor", REG_DWORD },{ L"Software\\Microsoft\\Windows\\DWM", L"ColorizationAfterglow", REG_DWORD },
    { L"Control Panel\\Desktop", L"AutoColorization", REG_DWORD },{ L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent", L"AccentColorMenu", REG_DWORD } };        // the last is the one looked at to tell whose it is
static const int ACCENTS = 7;
static Str accentFile() { return dataDir + L"\\window-accent.state"; }
static Str accentReg() { return dataDir + L"\\Put Back My Colour.reg"; }        // for the uninstaller when StormDock.exe is gone, and for anyone by hand
static bool accentGet(int i, std::vector<BYTE>& v) { auto& p = accentParts[i]; DWORD n = 0; if (RegGetValue(HKEY_CURRENT_USER, p.key, p.name, p.type == REG_DWORD ? RRF_RT_REG_DWORD : RRF_RT_REG_BINARY, 0, 0, &n)) return false; v.resize(n); return !RegGetValue(HKEY_CURRENT_USER, p.key, p.name, p.type == REG_DWORD ? RRF_RT_REG_DWORD : RRF_RT_REG_BINARY, 0, v.data(), &n); }
static void accentSet(int i, const void* v, DWORD n) { auto& p = accentParts[i]; if (v) RegSetKeyValue(HKEY_CURRENT_USER, p.key, p.name, p.type, v, n); else RegDeleteKeyValue(HKEY_CURRENT_USER, p.key, p.name); }
static UINT32 accentNow() { std::vector<BYTE> v; UINT32 c = 0; if (accentGet(ACCENTS - 1, v) && v.size() == 4) memcpy(&c, v.data(), 4); return c; }        // 0xAABBGGRR
static void accentTell(bool wait) { auto f = [] { DWORD_PTR q; SendMessageTimeout(HWND_BROADCAST, WM_SETTINGCHANGE, 0, (LPARAM)L"ImmersiveColorSet", SMTO_ABORTIFHUNG, 300, &q); }; if (wait) f(); else background(f); }
static bool accentOurs(UINT32& c) { wchar_t b[20]; GetPrivateProfileString(L"Accent", L"Ours", L"", b, 20, accentFile().c_str()); if (!*b) return false; c = wcstoul(b, 0, 16); return true; }
static void accentWear(UINT32 c) {
    auto turn = [](UINT32 v) { return 0xFF000000 | (v & 255) << 16 | (v & 0xFF00) | (v >> 16 & 255); }; UINT32 ours = 0, want = turn(c); bool worn = accentOurs(ours); if (worn && ours == want) return; Str f = accentFile();
    if (!worn) for (int i = 0; i < ACCENTS; i++) { std::vector<BYTE> v; Str t = L"none"; if (accentGet(i, v)) { t.clear(); for (BYTE b : v) { wchar_t x[4]; swprintf_s(x, L"%02X", b); t += x; } } if (!WritePrivateProfileString(L"Accent", accentParts[i].name, t.c_str(), f.c_str())) return; }        // nowhere to keep theirs: leave it alone
    if (!worn) { Str t = L"Windows Registry Editor Version 5.00\r\n"; for (int i = 0; i < ACCENTS; i++) { std::vector<BYTE> v; auto& p = accentParts[i]; t += Str(L"\r\n[HKEY_CURRENT_USER\\") + p.key + L"]\r\n\"" + p.name + L"\"="; if (!accentGet(i, v) || p.type == REG_DWORD && v.size() != 4) { t += L"-\r\n"; continue; } wchar_t x[12]; if (p.type == REG_DWORD) { DWORD d; memcpy(&d, v.data(), 4); swprintf_s(x, L"%08x", d); t += Str(L"dword:") + x; } else { t += L"hex:"; for (size_t k = 0; k < v.size(); k++) { swprintf_s(x, k ? L",%02x" : L"%02x", v[k]); t += x; } } t += L"\r\n"; } if (!writeSafe(accentReg(), t)) return; }
    wchar_t o[20]; swprintf_s(o, L"%08X", want); if (!WritePrivateProfileString(L"Accent", L"Ours", o, f.c_str())) return;
    UINT32 s[8] = { mix(c, 0xFFFFFF, .75), mix(c, 0xFFFFFF, .5), mix(c, 0xFFFFFF, .22), c, mix(c, 0, .14), mix(c, 0, .4), mix(c, 0, .62), mix(c, 0xFFFFFF, .3) }; BYTE p[32]; for (int i = 0; i < 8; i++) { p[i * 4] = s[i] >> 16 & 255; p[i * 4 + 1] = s[i] >> 8 & 255; p[i * 4 + 2] = s[i] & 255; p[i * 4 + 3] = 0; }        // three lighter, itself, three darker
    UINT32 menu = turn(s[4]), glow = 0xC4000000 | c, off = 0; accentSet(0, p, 32); accentSet(1, &menu, 4); accentSet(2, &want, 4); accentSet(3, &glow, 4); accentSet(4, &glow, 4); accentSet(5, &off, 4); accentSet(6, &want, 4); accentTell(false);
}
WinAccent winAccent() {       // while a skin's is worn, Windows' own is in the file
    UINT32 ours = 0; const bool worn = accentOurs(ours) && accentNow() == ours; auto get = [&](int i) { std::vector<BYTE> v; if (!worn) { accentGet(i, v); return v; } wchar_t b[200]; GetPrivateProfileString(L"Accent", accentParts[i].name, L"", b, 200, accentFile().c_str()); if (*b && wcscmp(b, L"none")) for (wchar_t* q = b; q[0] && q[1]; q += 2) { wchar_t x[3] = { q[0], q[1], 0 }; v.push_back((BYTE)wcstoul(x, 0, 16)); } return v; };
    WinAccent a{}; auto p = get(0), m = get(ACCENTS - 1); if (p.size() >= 28) for (int i = 0; i < 7; i++) a.c[i] = (UINT32)p[i * 4] << 16 | (UINT32)p[i * 4 + 1] << 8 | p[i * 4 + 2];
    else { UINT32 c = 0x0078D7; if (m.size() == 4) c = (UINT32)m[0] << 16 | (UINT32)m[1] << 8 | m[2]; const UINT32 s[7] = { mix(c, 0xFFFFFF, .75), mix(c, 0xFFFFFF, .5), mix(c, 0xFFFFFF, .22), c, mix(c, 0, .14), mix(c, 0, .4), mix(c, 0, .62) }; memcpy(a.c, s, sizeof s); }
    auto on = [](const wchar_t* k) { DWORD v = 0, n = sizeof v; RegGetValue(HKEY_CURRENT_USER, k, L"ColorPrevalence", RRF_RT_REG_DWORD, 0, &v, &n); return v != 0; }; a.titles = on(L"Software\\Microsoft\\Windows\\DWM"); a.bar = on(L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize"); return a;
}
void skinAccentMoved() { if (S.on) for (auto& m : S.made) { WindowSkin s; if (skinFind(m.id, s) && (skinFlat(s) || tinted(s) || greyTinted(s) || skinFollows(s) || s.glass && s.clear)) { skinsApply(); return; } } }       // the looks that are in Windows' accent colour: drawn again only if it did change
// Windows is busy with these itself when they change, and now and then writes the skin's colour over the one just put back. So they are looked at again a little later, unless a skin's is on again by then
static void accentSettle(const std::vector<BYTE> (&theirs)[3], UINT32 ours) {
    const UINT32 glow = 0xC4000000 | (ours & 255) << 16 | (ours & 0xFF00) | (ours >> 16 & 255), worn[3] = { ours, glow, glow }; for (int n = 0; n < 4; n++) { Sleep(120); UINT32 c; if (accentOurs(c)) return; for (int i = 0; i < 3; i++) { std::vector<BYTE> v; if (theirs[i].size() == 4 && accentGet(i + 2, v) && v.size() == 4 && !memcmp(v.data(), &worn[i], 4) && v != theirs[i]) accentSet(i + 2, theirs[i].data(), 4); } }
}
static void accentBack(bool wait, bool quiet = false) {       // quiet: Windows is signing out, so nobody is told
    UINT32 ours = 0; if (!accentOurs(ours)) return; Str f = accentFile(); if (accentNow() == ours) { std::vector<BYTE> was[3];
        for (int i = 0; i < ACCENTS; i++) { wchar_t b[200]; GetPrivateProfileString(L"Accent", accentParts[i].name, L"", b, 200, f.c_str()); if (!*b) continue; if (!wcscmp(b, L"none")) { accentSet(i, 0, 0); continue; } std::vector<BYTE> v; for (wchar_t* q = b; q[0] && q[1]; q += 2) { wchar_t x[3] = { q[0], q[1], 0 }; v.push_back((BYTE)wcstoul(x, 0, 16)); } if (!v.empty()) accentSet(i, v.data(), (DWORD)v.size()); if (i >= 2 && i < 5) was[i - 2] = v; } DeleteFile(f.c_str()); DeleteFile(accentReg().c_str()); if (quiet) return; accentTell(wait); if (wait) accentSettle(was, ours); else background([a = was[0], b = was[1], c = was[2], ours] { const std::vector<BYTE> all[3] = { a, b, c }; accentSettle(all, ours); }); return;        // forgotten first, or StormDock would hear this and take it for a colour just picked
    } DeleteFile(f.c_str()); DeleteFile(accentReg().c_str());
}
void skinAccentCheck() {        // another colour was picked in Windows meanwhile: that one stays
    UINT32 ours = 0; if (!accentOurs(ours) || accentNow() == ours) return; DeleteFile(accentFile().c_str()); DeleteFile(accentReg().c_str()); if (!cfg.skinAccent) return; cfg.skinAccent = false; changed(); trayNote(L"Windows Keeps The Colour You Picked", L"StormDock has stopped matching Windows' accent colour to the skin. You can turn that back on in Settings.", 9);
}
static bool accentOver;        // StormDock is closing: its own message about the colour comes back to it, and with a skin for dark that would put the skin's colour on again
static void accentApply() {
    if (accentOver) return; HIGHCONTRAST hc{ sizeof hc }; if (!cfg.skins || !cfg.skinAccent || !S.on) { accentBack(false); return; } if (SystemParametersInfo(SPI_GETHIGHCONTRAST, sizeof hc, &hc, 0) && hc.dwFlags & HCF_HIGHCONTRASTON) return; WindowSkin s; if (!skinFind(skinNow(), s)) s = skinsBuiltIn()[0]; if (skinFlat(s) || tinted(s) || greyTinted(s) || skinFollows(s)) { accentBack(false); return; } skinAccentCheck(); if (!cfg.skinAccent) return; accentWear(controlsOf(lookOf(s), s).chosen & 0xFFFFFF);
}
void skinAccentStop() { accentOver = true; accentBack(true); }
void skinAccentEnd() { accentOver = true; accentBack(true, true); }        // at sign-out, so Windows never starts with a skin's colour if StormDock doesn't
void skinAccentRescue() { accentBack(true); }          // from the guard and the uninstaller, when StormDock isn't running
