// Finding and scaling icons. Everything here may run on a background thread, as network folders can be slow.
#include "common.h"
#include <mutex>
#include <map>

ComPtr<IWICImagingFactory> wic;

Str expand(const Str& s) { if (s.find(L'%') == Str::npos) return s; wchar_t b[4096]; DWORD n = ExpandEnvironmentStrings(s.c_str(), b, 4096); return n && n < 4096 ? Str(b) : s; }
static Str ext(const Str& p) { Str e = PathFindExtension(p.c_str()); CharLowerBuff(&e[0], (DWORD)e.size()); return e; }
bool isIconLibrary(const Str& p) { Str e = ext(p); return e == L".dll" || e == L".exe" || e == L".icl" || e == L".mun" || e == L".cpl" || e == L".ocx" || e == L".scr"; }
bool isPicture(const Str& p) { Str e = ext(p); return e == L".ico" || e == L".png" || e == L".jpg" || e == L".jpeg" || e == L".bmp" || e == L".gif" || e == L".webp"; }

static void premultiply(Pix& p) { for (auto& c : p.px) { UINT a = c >> 24; c = a << 24 | ((c >> 16 & 255) * a + 127) / 255 << 16 | ((c >> 8 & 255) * a + 127) / 255 << 8 | ((c & 255) * a + 127) / 255; } }

Pix resizePix(const Pix& s, int w, int h) {
    if (s.w == w && s.h == h || !s.w) return s;
    Pix o; ComPtr<IWICBitmap> b; ComPtr<IWICBitmapScaler> k;
    if (FAILED(wic->CreateBitmapFromMemory(s.w, s.h, GUID_WICPixelFormat32bppPBGRA, s.w * 4, (UINT)s.px.size() * 4, (BYTE*)s.px.data(), &b))) return s;
    wic->CreateBitmapScaler(&k); if (FAILED(k->Initialize(b.Get(), w, h, w < s.w ? WICBitmapInterpolationModeFant : WICBitmapInterpolationModeHighQualityCubic))) return s;
    o.w = w; o.h = h; o.px.resize((size_t)w * h); k->CopyPixels(0, w * 4, (UINT)o.px.size() * 4, (BYTE*)o.px.data());
    for (auto& c : o.px) { UINT a = c >> 24; if ((c >> 16 & 255) > a || (c >> 8 & 255) > a || (c & 255) > a) c = a << 24 | std::min(a, c >> 16 & 255) << 16 | std::min(a, c >> 8 & 255) << 8 | std::min(a, c & 255); }
    return o;
}

static Pix fit(const Pix& s, int want) {            // into a want x want square, keeping the shape
    if (!s.w) return s; double k = (double)want / std::max(s.w, s.h); int w = std::max(1, (int)(s.w * k + .5)), h = std::max(1, (int)(s.h * k + .5));
    Pix r = resizePix(s, w, h); if (w == want && h == want) return r;
    Pix o; o.w = o.h = want; o.px.assign((size_t)want * want, 0); int x = (want - r.w) / 2, y = (want - r.h) / 2;
    for (int j = 0; j < r.h; j++) memcpy(&o.px[(size_t)(y + j) * want + x], &r.px[(size_t)j * r.w], r.w * 4);
    return o;
}

static bool fromBitmap(HBITMAP hb, Pix& p, bool premul) {
    BITMAP b; if (!GetObject(hb, sizeof b, &b)) return false; p.w = b.bmWidth; p.h = abs(b.bmHeight); p.px.resize((size_t)p.w * p.h);
    BITMAPINFO i{}; i.bmiHeader = { sizeof i.bmiHeader, p.w, -p.h, 1, 32 }; HDC d = GetDC(0); int ok = GetDIBits(d, hb, 0, p.h, p.px.data(), &i, DIB_RGB_COLORS); ReleaseDC(0, d); if (!ok) return false;
    bool any = false, over = false; for (auto c : p.px) { UINT a = c >> 24; if (a) any = true; if ((c >> 16 & 255) > a || (c >> 8 & 255) > a || (c & 255) > a) over = true; }
    if (!any) return false; if (over || !premul) premultiply(p); return true;
}

static bool fromIcon(HICON h, Pix& p) {
    ICONINFO i{}; if (!GetIconInfo(h, &i)) return false; bool ok = i.hbmColor && fromBitmap(i.hbmColor, p, false);
    if (!ok) {                                      // old icons: no alpha, a mask instead
        BITMAP b; if (GetObject(i.hbmColor ? i.hbmColor : i.hbmMask, sizeof b, &b)) {
            int w = b.bmWidth, h2 = i.hbmColor ? b.bmHeight : b.bmHeight / 2; HDC s = GetDC(0), d = CreateCompatibleDC(s); BITMAPINFO bi{}; bi.bmiHeader = { sizeof bi.bmiHeader, w, -h2, 1, 32 };
            UINT32 *bk, *wh; HBITMAP B = CreateDIBSection(s, &bi, 0, (void**)&bk, 0, 0), W = CreateDIBSection(s, &bi, 0, (void**)&wh, 0, 0); RECT r{ 0,0,w,h2 };
            HGDIOBJ old = SelectObject(d, B); DrawIconEx(d, 0, 0, h, w, h2, 0, (HBRUSH)GetStockObject(BLACK_BRUSH), DI_NORMAL); SelectObject(d, W); FillRect(d, &r, (HBRUSH)GetStockObject(WHITE_BRUSH)); DrawIconEx(d, 0, 0, h, w, h2, 0, 0, DI_NORMAL); GdiFlush();
            p.w = w; p.h = h2; p.px.resize((size_t)w * h2);
            for (size_t k = 0; k < p.px.size(); k++) { int a = 255 - ((int)(wh[k] >> 8 & 255) - (int)(bk[k] >> 8 & 255)); a = std::min(255, std::max(0, a)); p.px[k] = a ? (UINT)a << 24 | (bk[k] & 0xFFFFFF) : 0; }
            SelectObject(d, old); DeleteObject(B); DeleteObject(W); DeleteDC(d); ReleaseDC(0, s); ok = true;
        }
    }
    if (i.hbmColor) DeleteObject(i.hbmColor); if (i.hbmMask) DeleteObject(i.hbmMask); return ok;
}

// 16-bit programs and libraries, from Windows 3 to 98 (moricons.dll, progman.exe...). 64-bit Windows can't read the icons in those, so they're looked up here
struct Old16 {
    std::string d; std::map<int, std::pair<UINT, UINT>> icons; std::vector<std::pair<int, std::pair<UINT, UINT>>> groups;
    UINT w(size_t p) const { return p + 2 <= d.size() ? (BYTE)d[p] | (BYTE)d[p + 1] << 8 : 0; } UINT dw(size_t p) const { return w(p) | w(p + 2) << 16; }
    bool open(const Str& f) {
        HANDLE h = CreateFile(f.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; DWORD n = 0; LARGE_INTEGER z{}; d.assign(64, 0); bool ok = ReadFile(h, &d[0], 64, &n, 0) && n == 64 && d[0] == 'M' && d[1] == 'Z' && GetFileSizeEx(h, &z) && z.QuadPart < 64 << 20; UINT ne = ok ? dw(60) : 0; char k[2]{}; LARGE_INTEGER to; to.QuadPart = ne;
        ok = ok && ne && SetFilePointerEx(h, to, 0, FILE_BEGIN) && ReadFile(h, k, 2, &n, 0) && n == 2 && k[0] == 'N' && k[1] == 'E'; if (ok) { d.assign((size_t)z.QuadPart, 0); to.QuadPart = 0; ok = SetFilePointerEx(h, to, 0, FILE_BEGIN) && ReadFile(h, &d[0], (DWORD)d.size(), &n, 0) && n == d.size(); } CloseHandle(h); if (!ok) return false;
        size_t p = ne + w(ne + 0x24); if (w(ne + 0x24) == w(ne + 0x26)) return true; UINT shift = w(p); if (shift > 16) return true; p += 2;
        for (UINT type; p + 8 <= d.size() && (type = w(p)) != 0; ) { UINT c = w(p + 2); p += 8; for (UINT i = 0; i < c && p + 12 <= d.size(); i++, p += 12) { ULONGLONG at = (ULONGLONG)w(p) << shift, len = (ULONGLONG)w(p + 2) << shift; if (at + len > d.size()) len = at < d.size() ? d.size() - at : 0; if (!len) continue; int id = w(p + 6) & 0x8000 ? w(p + 6) & 0x7FFF : 0; if (type == 0x8003) icons[id] = { (UINT)at, (UINT)len }; else if (type == 0x800E) groups.push_back({ id, { (UINT)at, (UINT)len } }); } } return true;
    }
    HICON icon(int index) const {
        const std::pair<UINT, UINT>* g = 0; if (index >= 0) { if (index < (int)groups.size()) g = &groups[index].second; } else for (auto& k : groups) if (k.first == -index) g = &k.second; if (!g || g->second < 6) return 0; const std::pair<UINT, UINT>* best = 0; int most = -1;
        for (UINT i = 0, n = w(g->first + 4); i < n && 6 + (i + 1) * 14 <= g->second; i++) { size_t e = g->first + 6 + i * 14; auto r = icons.find(w(e + 12)); if (r == icons.end() || r->second.second < 40) continue; int wd = (BYTE)d[e] ? (BYTE)d[e] : 256, bits = w(r->second.first + 14) * w(r->second.first + 12), v = wd * 64 + bits; if (v > most) { most = v; best = &r->second; } }
        return best ? CreateIconFromResourceEx((BYTE*)d.data() + best->first, best->second, TRUE, 0x00030000, 0, 0, 0) : 0;
    }
};

// Every icon in a program or library, each as an .ico of its own with all its sizes, so the file itself needn't be kept. at: its place, from 0. id: its number or name, "" if there's none.
// Nothing in the file is run, and each piece is copied out with a check that it's really there, so a damaged file can't bring StormDock down.
static bool pieces(const std::vector<std::pair<std::string, std::string>>& v, std::string& o) {        // the first 8 bytes of each entry, and its picture
    if (v.empty()) return false; WORD n = (WORD)v.size(); std::string body; o.assign("\0\0\1\0", 4); o.append((char*)&n, 2); for (auto& p : v) { DWORD z = (DWORD)p.second.size(), at = (DWORD)(6 + v.size() * 16 + body.size()); o += p.first; o.append((char*)&z, 4); o.append((char*)&at, 4); body += p.second; } o += body; return true;
}
static std::string exact(std::string b) {       // 16-bit files fill each picture up to a round length. In an .ico the see-through part is looked for at the end, so what's extra goes
    if (b.size() < 40 || *(DWORD*)&b[0] != 40) return b; auto& h = *(BITMAPINFOHEADER*)&b[0]; if (h.biWidth < 1 || h.biWidth > 1024 || h.biHeight < 2 || h.biHeight > 2048 || h.biCompression != BI_RGB || h.biBitCount > 32) return b; size_t w = h.biWidth, y = h.biHeight / 2, pal = h.biBitCount <= 8 ? h.biClrUsed && h.biClrUsed <= 256 ? h.biClrUsed : (size_t)1 << h.biBitCount : 0, z = 40 + pal * 4 + (w * h.biBitCount + 31) / 32 * 4 * y + (w + 31) / 32 * 4 * y;
    if (b.size() > z) b.resize(z); return b;
}
void iconsOut(const Str& f, const std::function<bool(int at, const Str& id, const std::string& ico)>& put) {
    HMODULE m = LoadLibraryEx(f.c_str(), 0, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE); std::vector<std::pair<int, Str>> names;
    if (m) EnumResourceNames(m, RT_GROUP_ICON, [](HMODULE, LPCWSTR, LPWSTR n, LONG_PTR p) -> BOOL { auto& v = *(std::vector<std::pair<int, Str>>*)p; if (IS_INTRESOURCE(n)) v.push_back({ (int)(INT_PTR)n, L"" }); else v.push_back({ 0, n }); return TRUE; }, (LONG_PTR)&names);
    auto res = [&](LPCWSTR n, LPCWSTR t) { std::string s; HRSRC r = FindResource(m, n, t); HGLOBAL g = r ? LoadResource(m, r) : 0; void* p = g ? LockResource(g) : 0; DWORD z = r ? SizeofResource(m, r) : 0; if (p && z && z < 16 << 20) { SIZE_T got = 0; s.resize(z); if (!ReadProcessMemory(GetCurrentProcess(), p, &s[0], z, &got) || got != z) s.clear(); } return s; };
    for (size_t k = 0; k < names.size(); k++) {
        std::string g = res(names[k].first ? MAKEINTRESOURCE(names[k].first) : names[k].second.c_str(), RT_GROUP_ICON), o; std::vector<std::pair<std::string, std::string>> v; size_t n = g.size() >= 6 ? *(WORD*)&g[4] : 0;
        for (size_t i = 0; i < n && v.size() < 64 && 6 + (i + 1) * 14 <= g.size(); i++) { std::string b = res(MAKEINTRESOURCE(*(WORD*)&g[6 + i * 14 + 12]), RT_ICON); if (b.size() >= 40) v.push_back({ g.substr(6 + i * 14, 8), exact(b) }); } pieces(v, o);
        if (!put((int)k, names[k].first ? std::to_wstring(names[k].first) : names[k].second, o)) break;
    }
    if (m) FreeLibrary(m); Old16 q; if (!names.empty() || !q.open(f)) return;
    for (size_t k = 0; k < q.groups.size(); k++) {
        auto g = q.groups[k].second; std::vector<std::pair<std::string, std::string>> v; std::string o; UINT n = g.second >= 6 ? q.w(g.first + 4) : 0;
        for (UINT i = 0; i < n && v.size() < 64 && 6 + (i + 1) * 14 <= g.second; i++) { size_t e = g.first + 6 + i * 14; auto r = q.icons.find(q.w(e + 12)); if (r != q.icons.end() && r->second.second >= 40) v.push_back({ q.d.substr(e, 8), exact(q.d.substr(r->second.first, r->second.second)) }); } pieces(v, o);
        if (!put((int)k, q.groups[k].first ? std::to_wstring(q.groups[k].first) : Str(), o)) break;
    }
}
int iconCount(const Str& f) { UINT n = PrivateExtractIcons(f.c_str(), 0, 0, 0, 0, 0, 0, 0); if (n && n != 0xFFFFFFFF) return (int)n; Old16 o; return isIconLibrary(f) && o.open(f) ? (int)o.groups.size() : 0; }

static bool extract(const Str& f, int index, int want, Pix& p) {
    // Ask which stored picture Windows would use at each size: the smallest size giving the same one as 256 is about its true size.
    auto idAt = [&](int s) { HICON h = 0; UINT id = 0; UINT n = PrivateExtractIcons(f.c_str(), index, s, s, &h, &id, 1, 0); if (h) DestroyIcon(h); return n == 1 && h ? id : 0; };
    UINT big = idAt(256); if (!big) { Old16 o; HICON h = o.open(f) ? o.icon(index) : 0; if (!h) return false; bool ok = fromIcon(h, p); DestroyIcon(h); if (ok) p = fit(p, want); return ok; } int size = 256;
    for (int s : { 32, 48, 64, 96, 128 }) if (idAt(s) == big) { size = s <= 64 ? s : 256; break; }
    HICON h = 0; UINT id; PrivateExtractIcons(f.c_str(), index, size, size, &h, &id, 1, 0); if (!h) return false;
    bool ok = fromIcon(h, p); DestroyIcon(h); if (ok) p = fit(p, want); return ok;
}

static bool decodePicture(const Str& f, int want, Pix& p) {     // .ico too: picks the best stored size
    ComPtr<IWICBitmapDecoder> d; if (FAILED(wic->CreateDecoderFromFilename(f.c_str(), 0, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d))) return false;
    UINT n = 0; d->GetFrameCount(&n); ComPtr<IWICBitmapFrameDecode> best; UINT bw = 0; bool ico = ext(f) == L".ico"; UINT bestBpp = 0;
    for (UINT i = 0; i < (ico ? n : std::min(n, 1u)); i++) {
        ComPtr<IWICBitmapFrameDecode> k; UINT w, h; if (FAILED(d->GetFrame(i, &k)) || FAILED(k->GetSize(&w, &h))) continue;
        UINT bpp = 0; WICPixelFormatGUID g; ComPtr<IWICComponentInfo> ci; ComPtr<IWICPixelFormatInfo> pi; if (SUCCEEDED(k->GetPixelFormat(&g)) && SUCCEEDED(wic->CreateComponentInfo(g, &ci)) && SUCCEEDED(ci.As(&pi))) pi->GetBitsPerPixel(&bpp);
        bool full = w * 16 >= (UINT)want * 15, had = bw * 16 >= (UINT)want * 15, rich = bpp > 8, was = bestBpp > 8;       // full: big enough, or as good as (some XP icons are 31 across)
        bool better = !best || (w == bw ? bpp > bestBpp : full && had ? rich != was ? rich : w < bw : full != had ? full : w > bw); if (better) { best = k; bw = w; bestBpp = bpp; }
    }
    if (!best) return false; ComPtr<IWICFormatConverter> c; wic->CreateFormatConverter(&c);
    if (FAILED(c->Initialize(best.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, 0, 0, WICBitmapPaletteTypeCustom))) return false;
    UINT w, h; c->GetSize(&w, &h); if (!w || !h || w > 8192 || h > 8192) return false; p.w = w; p.h = h; p.px.resize((size_t)w * h); if (FAILED(c->CopyPixels(0, w * 4, (UINT)p.px.size() * 4, (BYTE*)p.px.data()))) return false;
    p = fit(p, want); return true;
}

bool loadIconFile(const Str& spec0, int want, Pix& p) {
    Str spec = expand(spec0), f = spec; int idx = 0;
    if (!isPicture(f)) { size_t c = spec.rfind(L','), b = spec.find_last_of(L"\\/"); if (c != Str::npos && (b == Str::npos || c > b)) { f = spec.substr(0, c); idx = _wtoi(spec.c_str() + c + 1); } }
    if (f.find(L'\\') == Str::npos) { wchar_t s[MAX_PATH]; GetSystemDirectory(s, MAX_PATH); f = Str(s) + L"\\" + f; }
    Str h = netHost(f); if (!h.empty() && !netUp(h, 10000, 4000)) return false;
    if (isPicture(f) && decodePicture(f, want, p)) return true;
    return extract(f, idx, want, p);
}

// Windows' own icon for something. A size an icon hasn't got comes back as a small icon in a big square, so step down until it fills it.
static std::mutex shellLists;
static bool shellIcon(const Str& target, int want, Pix& p, DWORD kind = 0) {      // kind: a file or folder known only by name
    std::lock_guard<std::mutex> hold(shellLists);       // its lists give blank pages when several threads ask at once
    SHFILEINFO f{}; PIDLIST_ABSOLUTE id = 0; UINT_PTR ok; if (kind) ok = SHGetFileInfo(PathFindFileName(target.c_str()), kind, &f, sizeof f, SHGFI_USEFILEATTRIBUTES | SHGFI_SYSICONINDEX); else { if (FAILED(SHParseDisplayName(target.c_str(), 0, &id, 0, 0))) return false; ok = SHGetFileInfo((PCWSTR)id, 0, &f, sizeof f, SHGFI_PIDL | SHGFI_SYSICONINDEX); ILFree(id); } if (!ok) return false;
    for (int list : { SHIL_JUMBO, SHIL_EXTRALARGE, SHIL_LARGE }) {
        ComPtr<IImageList> l; HICON h = 0; Pix q; if (FAILED(SHGetImageList(list, IID_PPV_ARGS(&l))) || FAILED(l->GetIcon(f.iIcon, ILD_TRANSPARENT, &h)) || !h) continue; bool got = fromIcon(h, q); DestroyIcon(h); if (!got) continue; p = q;
        int in = p.w / 24 + 1, x0 = p.w, x1 = -1, y0 = p.h, y1 = -1; for (int y = in; y < p.h - in; y++) for (int x = in; x < p.w - in; x++) if (p.px[(size_t)y * p.w + x] >> 24 > 24) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = std::max(y1, y); }
        if (std::max(x1 - x0, y1 - y0) > (list == SHIL_EXTRALARGE ? p.w * 69 / 100 : p.w * 45 / 100)) break;
    }
    if (!p.w) return false; p = fit(p, want); return true;
}
// The little arrow Windows lays over a shortcut, whichever picture it is set to, or none. Asked of Windows, so it is the one the desktop itself shows
void linkArrow(Pix& p) {
    if (p.w < 16 || p.w != p.h) return; Pix a; {
        std::lock_guard<std::mutex> hold(shellLists); int n = SHGetIconOverlayIndex(0, IDO_SHGIOI_LINK), at = -1; if (n < 0) return; ComPtr<IImageList> l;
        for (int list : { SHIL_LARGE, SHIL_EXTRALARGE, SHIL_JUMBO }) { ComPtr<IImageList> k; int w = 0, h = 0; if (SUCCEEDED(SHGetImageList(list, IID_PPV_ARGS(&k))) && SUCCEEDED(k->GetIconSize(&w, &h))) { l = k; if (w >= p.w) break; } }
        HICON h = 0; if (!l || FAILED(l->GetOverlayImage(n, &at)) || at < 0 || FAILED(l->GetIcon(at, ILD_TRANSPARENT, &h)) || !h) return; bool ok = fromIcon(h, a); DestroyIcon(h); if (!ok) return;
    }
    if (a.w != p.w || a.h != p.h) a = resizePix(a, p.w, p.h); if (a.px.size() != p.px.size()) return;
    for (size_t i = 0; i < p.px.size(); i++) { UINT32 s = a.px[i], d = p.px[i], k = 255 - (s >> 24), o = 0; for (int b = 0; b < 32; b += 8) { UINT32 v = (s >> b & 255) + ((d >> b & 255) * k + 127) / 255; o |= (v > 255 ? 255 : v) << b; } p.px[i] = o; }
}
bool typeIcon(const Str& ext, int want, Pix& p) { return shellIcon(L"a" + ext, want, p, FILE_ATTRIBUTE_NORMAL); }        // what Windows shows for a kind of file
// The chosen icon set's picture for one of Windows' own icons, by its number in imageres.dll (or shell32.dll in older sets).
const WindowsIcon windowsIcons[] = { { 55, 32, L"Recycle Bin (Empty)" },{ 54, 33, L"Recycle Bin (Full)" },{ 109, 16, L"This PC" },{ 36, 9, L"Windows Drive" },{ 32, 9, L"Other Drives" },{ 35, 8, L"USB Drive" },{ 30, 12, L"CD Or DVD Drive" },{ 33, 10, L"Network Drive" },{ 152, 18, L"Network PC" },{ 143, 86, L"Shared Folder" },{ 3, 4, L"Folder" },
    { 183, 4, L"Desktop" },{ 112, 4, L"Documents" },{ 184, 4, L"Downloads" },{ 108, 4, L"Music" },{ 113, 4, L"Pictures" },{ 189, 4, L"Videos" },{ 123, 4, L"Your User Folder" },{ 25, 14, L"Web Link" },{ 2, 1, L"Unknown File" } };
const int windowsIconCount = _countof(windowsIcons);
Str iconLook() { Str s = cfg.iconStyle; for (auto& w : cfg.winIcons) s += L"|" + std::to_wstring(w.first) + L"=" + w.second; return s; }
static bool chosen(const Str& look, int im, int want, Pix& p) {
    Str k = L"|" + std::to_wstring(im) + L"="; size_t a = look.find(k); if (!im || a == Str::npos) return false; a += k.size(); Str f = look.substr(a, look.find(L'|', a) - a); return netHost(expand(f)).empty() && loadIconFile(f, want, p);
}
static bool styled(const Str& look, int im, int sh, int want, Pix& p) {
    if (chosen(look, im, want, p)) return true; Str style = look.substr(0, look.find(L'|')); if (style.empty()) return false; Str d = iconSetDir(style) + L"\\";
    static const int older[][2] = { { 183, 35 },{ 112, 235 },{ 113, 236 },{ 108, 237 },{ 189, 238 } }; int old = 0; for (auto& o : older) if (o[0] == im) old = o[1];        // Windows 95 to XP had a desktop of their own in shell32.dll, and XP these folders
    struct { const wchar_t* n; int id; } tries[] = { { L"imageres", im }, { L"shell32", old }, { L"shell32", sh }, { L"shell32", im == 143 ? 4 : 0 } };
    for (auto& t : tries) if (t.id) {
        Str f = d + t.n + L"_" + std::to_wstring(t.id) + L".ico"; if (PathFileExists(f.c_str()) && decodePicture(f, want, p)) return true;
        f = iconLibOf(iconSetDir(style), t.n[0] == L'i'); if (!f.empty() && extract(f, -t.id, want, p)) return true;
    }
    return false;
}

int windowsIcon(const WindowsIcon& w, const Str& look, int want, Pix& p) { return chosen(look, w.im, want, p) ? 1 : styled(look, w.im, w.sh, want, p) ? 2 : loadIconFile(L"imageres.dll,-" + std::to_wstring(w.im), want, p) ? 3 : 0; }

bool ownFolderIcon(const Str& dir, Str& spec) {      // the icon set in the folder's own properties
    wchar_t v[MAX_PATH]; Str f = dir + (dir.back() == L'\\' ? L"" : L"\\") + L"desktop.ini";
    if (GetPrivateProfileString(L".ShellClassInfo", L"IconResource", L"", v, MAX_PATH, f.c_str())) spec = v;
    else if (GetPrivateProfileString(L".ShellClassInfo", L"IconFile", L"", v, MAX_PATH, f.c_str())) { spec = v; GetPrivateProfileString(L".ShellClassInfo", L"IconIndex", L"0", v, MAX_PATH, f.c_str()); spec += Str(L",") + v; }
    else return false;
    spec = expand(spec); if (spec.find(L':') == Str::npos && spec.find(L'\\') != Str::npos) spec = dir + L"\\" + spec; return true;
}

// An icon taken from shell32.dll or imageres.dll by position: its number there, so an older set's version can stand in.
static int stockNumber(const Str& spec, bool& shell) {
    size_t c = spec.rfind(L','); Str f = spec.substr(0, c); int i = c == Str::npos ? 0 : _wtoi(spec.c_str() + c + 1); const wchar_t* n = PathFindFileName(f.c_str()); shell = !_wcsicmp(n, L"shell32.dll"); if (!shell && _wcsicmp(n, L"imageres.dll")) return 0; if (i < 0) return -i;
    struct S { int left, id; } s{ i, 0 }; HMODULE m = LoadLibraryEx(f.c_str(), 0, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE); if (!m) return 0;
    EnumResourceNames(m, RT_GROUP_ICON, [](HMODULE, LPCWSTR, LPWSTR n, LONG_PTR p) -> BOOL { auto* s = (S*)p; if (s->left--) return TRUE; if (IS_INTRESOURCE(n)) s->id = (int)(INT_PTR)n; return FALSE; }, (LONG_PTR)&s); FreeLibrary(m); return s.id;
}
static bool styledTarget(const Str& style, const Str& t, DWORD attr, int want, Pix& p) {
    if (style.empty()) return false;
    if (StrStrI(t.c_str(), L"{20D04FE0-")) return styled(style, 109, 16, want, p);
    if (t.size() <= 3 && t.size() >= 2 && t[1] == L':') {
        wchar_t w[MAX_PATH]; GetWindowsDirectory(w, MAX_PATH); Str r = { t[0], L':', L'\\' }; UINT k = GetDriveType(r.c_str());
        if (towupper(t[0]) == towupper(w[0])) return styled(style, 36, 9, want, p);
        return k == DRIVE_REMOTE ? styled(style, 33, 10, want, p) : k == DRIVE_CDROM ? styled(style, 30, 12, want, p) : k == DRIVE_REMOVABLE ? styled(style, 35, 8, want, p) : styled(style, 32, 9, want, p);
    }
    if (t.find(L"\\\\") == 0) { size_t s = t.find(L'\\', 2); if (s == Str::npos || s + 1 == t.size()) return styled(style, 152, 18, want, p); if (t.find(L'\\', s + 1) == Str::npos) return styled(style, 143, 86, want, p) || styled(style, 3, 4, want, p); }
    if (attr != INVALID_FILE_ATTRIBUTES && attr & FILE_ATTRIBUTE_DIRECTORY) {
        const struct { const KNOWNFOLDERID* id; int im; } known[] = { { &FOLDERID_Documents,112 },{ &FOLDERID_Pictures,113 },{ &FOLDERID_Music,108 },{ &FOLDERID_Videos,189 },{ &FOLDERID_Downloads,184 },{ &FOLDERID_Desktop,183 },{ &FOLDERID_Profile,123 } };
        for (auto& k : known) { PWSTR q = 0; bool same = SUCCEEDED(SHGetKnownFolderPath(*k.id, 0, 0, &q)) && !_wcsicmp(q, t.c_str()); CoTaskMemFree(q); if (same) return styled(style, k.im, 4, want, p); }
        Str own; if (!ownFolderIcon(t, own)) return styled(style, 3, 4, want, p); bool sh; int n = stockNumber(own, sh); return n && styled(style, sh ? 0 : n, sh ? n : 0, want, p) || loadIconFile(own, want, p);
    }
    return false;
}

bool loadThumb(const Str& file, int want, Pix& p) {
    ComPtr<IShellItemImageFactory> f; HBITMAP b = 0; if (FAILED(SHCreateItemFromParsingName(file.c_str(), 0, IID_PPV_ARGS(&f))) || FAILED(f->GetImage({ want, want }, SIIGBF_THUMBNAILONLY | SIIGBF_BIGGERSIZEOK, &b)) || !b) return false;
    bool ok = fromBitmap(b, p, true); if (!ok && p.w) { for (auto& c : p.px) c |= 0xFF000000; ok = true; } DeleteObject(b); if (ok) p = fit(p, want); return ok;
}

static bool isAddress(const Str& t) { size_t c = t.find(L"://"); return c != Str::npos && c > 1; }

bool loadItemPix(const Item& i, const Str& style, bool full, int want, Pix& p, bool& missing, bool reach) {
    missing = false;
    if (i.type == IT_BIN) {
        const Str& own = full ? i.iconFull : i.icon; if (!own.empty() && loadIconFile(own, want, p)) return true;
        if (styled(style, full ? 54 : 55, full ? 33 : 32, want, p)) return true;
        wchar_t v[MAX_PATH * 2]; DWORD n = sizeof v;                                            // whatever picture the user gave the real bin
        if (!RegGetValue(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\CLSID\\{645FF040-5081-101B-9F08-00AA002F954E}\\DefaultIcon", full ? L"full" : L"empty", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, 0, v, &n) && loadIconFile(v, want, p)) return true;
        return loadIconFile(full ? L"imageres.dll,-54" : L"imageres.dll,-55", want, p);
    }
    Str t = expand(i.target); DWORD a = INVALID_FILE_ATTRIBUTES; bool file = t.find(L"shell:") != 0 && t.find(L"::") != 0 && !isAddress(t);
    bool server = t.find(L"\\\\") == 0 && (t.find(L'\\', 2) == Str::npos || t.find(L'\\', 2) + 1 == t.size());
    if (!reach) {
        missing = true; if (!i.icon.empty() && netHost(expand(i.icon)).empty() && loadIconFile(i.icon, want, p)) return true; if (styledTarget(style, t, a, want, p)) return true;
        bool dir = !*PathFindExtension(t.c_str()); return dir && styled(style, 3, 4, want, p) || !server && shellIcon(t, want, p, dir ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL) || loadIconFile(server ? L"imageres.dll,-152" : L"imageres.dll,-2", want, p);
    }
    if (file && !server) {
        a = GetFileAttributes(t.c_str());
        if (a == INVALID_FILE_ATTRIBUTES) { wchar_t b[MAX_PATH]; missing = !SearchPath(0, t.c_str(), L".exe", MAX_PATH, b, 0); if (!missing) t = b; }
    }
    if (!i.icon.empty() && loadIconFile(i.icon, want, p)) return true;
    if (isAddress(t)) return styled(style, 25, 14, want, p) || loadIconFile(L"shell32.dll,-14", want, p);
    if (styledTarget(style, t, a, want, p)) return true;
    if (file && !missing && !_wcsicmp(PathFindExtension(t.c_str()), L".exe") && iconCount(t) > 0 && extract(t, 0, want, p)) return true;
    if (!missing && !server && shellIcon(t.find(L"shell:::") == 0 ? t.substr(6) : t, want, p)) return true;
    if (server) return loadIconFile(L"imageres.dll,-152", want, p) || loadIconFile(L"shell32.dll,-18", want, p);
    return styled(style, 2, 1, want, p) || loadIconFile(L"imageres.dll,-2", want, p);
}
