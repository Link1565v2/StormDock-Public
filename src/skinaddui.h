// Adding programs to the list on the Programs page before they have been opened: those Windows lists in Start, or any other file. Included by ui.cpp.
#pragma once

struct AddProg { Str name, exe, path; bool never = false; };

static Str addExe(const Str& path) { Str e = PathFindFileName(path.c_str()); if (!e.empty()) CharLowerBuff(&e[0], (DWORD)e.size()); return e.size() > 4 && e.size() < 64 && !e.compare(e.size() - 4, 4, L".exe") && e.find_first_of(L"=[]|\r\n") == Str::npos ? e : Str(); }
static Str addWord(IShellItem2* i, const PROPERTYKEY& k) { PWSTR s = 0; Str o; if (SUCCEEDED(i->GetString(k, &s)) && s) o = s; CoTaskMemFree(s); return o; }
static Str addStarts(const Str& exe, const Str& path, const Str& args) {        // some are opened by their updater, which is told which program to start
    if (exe != L"update.exe") return exe; size_t a = args.find(L"--processStart"); if (a == Str::npos) return exe; a = args.find_first_not_of(L" =\"", a + 14); if (a == Str::npos) return exe; Str n = args.substr(a, args.find_first_of(L"\" ", a) - a), e = addExe(n); return e.empty() ? exe : e;
}
static Str addPacked(const Str& dir, const Str& id) {        // the program a Store app starts, from its own description. Nothing for the kind that all share one window of Windows', which can't be told apart by program
    HANDLE f = CreateFile((dir + L"\\AppxManifest.xml").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); if (f == INVALID_HANDLE_VALUE) return L""; LARGE_INTEGER z{}; GetFileSizeEx(f, &z); std::string s; DWORD n = 0; if (z.QuadPart > 0 && z.QuadPart < 4 << 20) { s.resize((size_t)z.QuadPart); if (!ReadFile(f, &s[0], (DWORD)s.size(), &n, 0)) n = 0; s.resize(n); } CloseHandle(f);
    auto word = [](const std::string& t, const char* k) { std::string q = std::string(" ") + k + "=\""; size_t a = t.find(q); if (a == std::string::npos) return Str(); a += q.size(); size_t b = t.find('"', a); if (b == std::string::npos) return Str(); int c = MultiByteToWideChar(CP_UTF8, 0, &t[a], (int)(b - a), 0, 0); Str o(c, 0); MultiByteToWideChar(CP_UTF8, 0, &t[a], (int)(b - a), &o[0], c); return o; };
    for (size_t a = 0; (a = s.find("<Application", a)) != std::string::npos; a += 12) { char after = a + 12 < s.size() ? s[a + 12] : 0; if (after != ' ' && after != '\r' && after != '\n' && after != '\t') continue; size_t b = s.find('>', a); if (b == std::string::npos) break; std::string t = s.substr(a, b - a); for (auto& c : t) if (c == '\r' || c == '\n' || c == '\t') c = ' '; if (_wcsicmp(word(t, "Id").c_str(), id.c_str())) continue; bool plain = word(t, "EntryPoint") == L"Windows.FullTrustApplication" || word(t, "uap10:RuntimeBehavior") == L"packagedClassicApp" || word(t, "uap10:TrustLevel") == L"mediumIL"; Str e = word(t, "Executable"); return plain && !e.empty() ? dir + L"\\" + e : Str(); } return L"";
}
static std::vector<AddProg> addList() {
    static const PROPERTYKEY TO{ { 0xB9B4B3FC, 0x2B51, 0x4A42, { 0xB5, 0xD8, 0x32, 0x41, 0x46, 0xAF, 0xCF, 0x25 } }, 2 }, ARGS{ { 0x436F2667, 0x14E2, 0x4FEB, { 0xB3, 0x0A, 0x14, 0x6C, 0x53, 0xB5, 0xB6, 0x74 } }, 100 }, DIR{ { 0x9F4C2855, 0x9F79, 0x4B39, { 0xA8, 0xD0, 0xE1, 0xD4, 0x2D, 0xE1, 0xD5, 0xF3 } }, 15 };       // System.Link.TargetParsingPath, System.Link.Arguments, System.AppUserModel.PackageInstallPath
    std::vector<AddProg> v; ComPtr<IShellItem> f, i; ComPtr<IEnumShellItems> e; if (FAILED(SHGetKnownFolderItem(FOLDERID_AppsFolder, KF_FLAG_DEFAULT, 0, IID_PPV_ARGS(&f))) || FAILED(f->BindToHandler(0, BHID_EnumItems, IID_PPV_ARGS(&e)))) return v;
    while (e->Next(1, i.ReleaseAndGetAddressOf(), 0) == S_OK) {
        ComPtr<IShellItem2> q; PWSTR s = 0; AddProg a; if (FAILED(i.As(&q))) continue; if (SUCCEEDED(i->GetDisplayName(SIGDN_NORMALDISPLAY, &s)) && s) a.name = s; CoTaskMemFree(s); s = 0; Str key; if (SUCCEEDED(i->GetDisplayName(SIGDN_PARENTRELATIVEPARSING, &s)) && s) key = s; CoTaskMemFree(s);
        a.path = addWord(q.Get(), TO); size_t c = key.find(L'!'); if (a.path.empty() && c != Str::npos) { Str d = addWord(q.Get(), DIR); if (!d.empty()) a.path = addPacked(d, key.substr(c + 1)); } a.exe = addExe(a.path); if (a.name.empty() || a.exe.empty()) continue; if (StrStrI(a.name.c_str(), L"uninstall") || StrStrI(a.exe.c_str(), L"unins") || a.exe == L"msiexec.exe") continue;
        a.exe = addStarts(a.exe, a.path, addWord(q.Get(), ARGS)); a.never = skinsNever(a.exe, a.path); v.push_back(a);
    }
    std::sort(v.begin(), v.end(), [](const AddProg& a, const AddProg& b) { int c = StrCmpLogicalW(a.name.c_str(), b.name.c_str()); return c ? c < 0 : a.exe < b.exe; }); v.erase(std::unique(v.begin(), v.end(), [](const AddProg& a, const AddProg& b) { return a.name == b.name && a.exe == b.exe; }), v.end()); return v;
}

struct AddProgBox : IconBox {
    std::vector<AddProg> all; std::set<Str> ticked, had; bool ready = false, only = false; UINT ticket = 0; PicLoader load; std::map<Str, ComPtr<ID2D1Bitmap>> pics; std::function<void(const std::vector<Str>&)> took;
    void begin(HWND o) {
        all.clear(); ticked.clear(); pics.clear(); ready = false; at = 0; open(L"Add Programs", 560, 600, o); add(L""); SendMessage(ed[0], EM_SETCUEBANNER, TRUE, (LPARAM)L"Search"); int z = (int)(28 * this->k);
        load.begin(h, [z](PicLoader::Got& g) { loadIconFile(g.key, z, g.p); }, [this](PicLoader::Got& g) { ComPtr<ID2D1Bitmap> m; if (g.p.w && t) t->CreateBitmap(D2D1::SizeU(g.p.w, g.p.h), g.p.px.data(), g.p.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &m); pics[g.key] = m; redraw(); });
        UINT n = ++ticket; later(h, [this, n] { auto v = std::make_shared<std::vector<AddProg>>(addList()); return std::function<void()>([this, n, v] { if (n != ticket) return; auto own = all; all = *v; for (auto& a : own) all.insert(all.begin(), a); ready = true; redraw(); }); }); show(); SetFocus(ed[0]);
    }
    void closed() override { load.end(); ticket++; pics.clear(); IconBox::closed(); }
    LRESULT extra(UINT m, WPARAM w, LPARAM l, bool& d) override { if (m == WM_COMMAND && HIWORD(w) == EN_CHANGE) { at = 0; redraw(); } if (m == WM_MOUSEWHEEL && GetFocus() != h) SetFocus(h); return IconBox::extra(m, w, l, d); }
    void finish() { std::vector<Str> v(ticked.begin(), ticked.end()); auto f = took; close(); if (f && !v.empty()) f(v); }
    void okKey() override { if (!ticked.empty()) finish(); }
    void browse() {
        auto v = pickFiles(h, L"Choose Programs", false, true, L"Programs And Shortcuts\0*.exe;*.lnk\0"); again = true; Str bad; for (auto& f : v) {
            Str p = f, args; if (f.size() > 4 && !_wcsicmp(f.c_str() + f.size() - 4, L".lnk")) { ComPtr<IShellLink> l; ComPtr<IPersistFile> q; wchar_t b[2048] = L""; p.clear(); CoCreateInstance(CLSID_ShellLink, 0, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&l)); if (l && SUCCEEDED(l.As(&q)) && SUCCEEDED(q->Load(f.c_str(), STGM_READ))) { if (SUCCEEDED(l->GetPath(b, 2048, 0, 0))) p = b; b[0] = 0; if (SUCCEEDED(l->GetArguments(b, 2048))) args = b; } }
            AddProg a; a.path = p; a.exe = addStarts(addExe(p), p, args); if (a.exe.empty()) { bad += L"\n" + Str(PathFindFileName(f.c_str())); continue; } a.name = PathFindFileName(f.c_str()); if (a.name.size() > 4) a.name.resize(a.name.size() - 4); a.never = skinsNever(a.exe, p); if (std::none_of(all.begin(), all.end(), [&](const AddProg& o) { return o.exe == a.exe && !_wcsicmp(o.path.c_str(), a.path.c_str()); })) all.insert(all.begin(), a); if (!a.never && !had.count(a.exe)) ticked.insert(a.exe);
        }
        if (!v.empty()) { SetWindowText(ed[0], L""); at = 0; } if (!bad.empty()) ask(h, L"Some Of Those Aren't Programs", L"These don't open a program file, so they can't be added:\n" + bad, { L"OK" }, true);
    }
    void draw() override {
        say(only ? L"Tick the programs that should get the skin." : L"Tick the programs that should keep their usual look.", R(20, 12, W - 40, 26)); put(0, 20, 44, W - 40); const float top = 88, vh = H - top - 88, wd = W - 40, rh = 44; Str q = val(0); while (!q.empty() && iswspace(q.back())) q.pop_back(); std::vector<int> v;
        for (int i = 0; i < (int)all.size(); i++) if (q.empty() || StrStrI(all[i].name.c_str(), q.c_str()) || StrStrI(all[i].exe.c_str(), q.c_str())) v.push_back(i);
        if (!ready && all.empty()) say(L"Finding your programs\u2026", R(28, top, wd, 30), C::muted); else if (v.empty()) say(L"Nothing matches. Browse can find a program that isn't listed here.", R(28, top, wd, 30), C::muted);
        float y = top - scrolling(20, top, wd + 8, vh, v.size() * rh); std::vector<Str> need; clip(R(16, top, wd + 8, vh)); Str flip;
        for (size_t i = 0; i < v.size(); i++) {
            float yy = y + i * rh; if (yy < top - rh || yy > top + vh) continue; auto& a = all[v[i]]; const bool there = had.count(a.exe) != 0, fixed = there || a.never, on = ticked.count(a.exe) != 0; auto r = R(20, yy, wd - 14, rh - 2); if (!fixed && hit(r)) flip = a.exe; if (!fixed && in(r)) box(r, C::over, 6, .05f);
            auto p = pics.find(a.path); if (p == pics.end()) need.push_back(a.path); else if (p->second) t->DrawBitmap(p->second.Get(), R(28, yy + 7, 28, 28), fixed ? .45f : 1.f); say(a.name, R(66, yy + 3, wd - 130, 20), fixed ? C::muted : C::text); say(a.exe + (there ? L"  \u2022  already in the list" : a.never ? L"  \u2022  never gets a skin anyway" : L""), R(66, yy + 21, wd - 130, 18), C::muted, f12.Get());
            if (!fixed) { auto s = R(20 + wd - 46, yy + 12, 18, 18); if (!Win::tick(s, on, in(r))) { box(s, on ? C::accent : C::raised, 4); frame(s, on ? C::accent : C::dim, 4, 1.5f); if (on) { auto at2 = [&](float x1, float y1) { return D2D1::Point2F(s.left + x1, s.top + y1); }; t->DrawLine(at2(4, 9), at2(8, 13), c(C::ink), 2); t->DrawLine(at2(8, 13), at2(14, 5), c(C::ink), 2); } } }
        }
        unclip(); load.need(need); if (!flip.empty()) { if (!ticked.erase(flip)) ticked.insert(flip); }
        say(L"Apps like Calculator aren't here: Windows shows them all through one program.", R(20, H - 82, W - 40, 20), C::muted, f12.Get()); if (button(L"Browse\u2026", R(20, H - 48, 100, 32))) { browse(); return; } if (button(L"Cancel", R(W - 236, H - 48, 100, 32))) { close(); return; }
        const size_t n = ticked.size(); if (button(n > 1 ? L"Add " + std::to_wstring(n) : Str(L"Add"), R(W - 128, H - 48, 108, 32), false, n > 0) && n) finish();
    }
};
static AddProgBox addProgBox;
