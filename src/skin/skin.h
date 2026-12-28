// Window skins: what StormDock, its helpers and the part loaded into other programs all share. The 32-bit and 64-bit ones read the same
// memory, so everything in it has a fixed size. StormDock draws a skin's pictures once; a program with a skin only copies pixels.
#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

enum { SKIN_MAGIC = 0x4E4B5353, SKIN_FORMAT = 11, SKIN_SCALES = 5, SKIN_NAMES = 400, SKIN_OWNS = 64, SKIN_MOST = 96 << 20 };
enum { SB_MIN, SB_MAX, SB_RESTORE, SB_CLOSE, SB_COUNT };
enum { SS_NORMAL, SS_HOT, SS_DOWN, SS_OFF, SS_QUIET, SS_COUNT };                 // off: greyed. quiet: the window isn't the one in use
struct SkinPart { INT32 x, y, w, h, l, t, r, b; };                               // where it is in the picture, and the edges that never stretch
struct SkinScale { INT32 dpi, cap, side, foot, radius, btnTop, btnRight, btnGap, btnW[3], btnH, font, pad, footRadius, glowOut; SkinPart glow[2], caption[2], left[2], right[2], bottom[2], btn[SB_COUNT][SS_COUNT]; };      // glow: the light round a button that is pointed at, Close's second; glowOut: how far it reaches, 0 for none
struct SkinBar { SkinPart back, tray, start[3], task[4], nav[2][2]; };             // nav: Back and Forward, usable and not. The rest is the taskbar. start: usual, pointed at, pressed. task: usual, pointed at, in use, wants attention
struct SkinIn { SkinPart track[2], thumb[2][3], grip[2], push[4][4], head[3], foot; };      // inside a program. [2]: up and down, across. thumb: usual, pointed at, held. push: up, down, left, right; usual, pointed at, pressed, greyed. head: a column heading. foot: the status bar
struct SkinDlg { SkinPart btn[5], check[3][4], radio[2][4], tab[4], page, group, field[2], drop[4], sign[4][2], bar, chunk[2], groove, knob[6][4], tool[3], tip; };      // the controls in a program's windows. btn: usual, pointed at, pressed, greyed, the one Enter presses; the fours are the first four of those. check: empty, ticked, partly. sign: up, down, left, right; usable and not. knob: upright, pointing down, up, on its side, pointing left, right. chunk: across, up. tool: pointed at, pressed, on
struct SkinData {                                                                // never changes once made: another look is another one of these
    UINT32 magic, format, bytes, atlasAt; INT32 atlasW, atlasH;                  // premultiplied BGRA
    UINT32 wallAt; INT32 wallW, wallH, wallX, wallY, wallDiv;                    // the blurred wallpaper behind glass, or 0
    UINT32 text[2], shadow[2]; INT32 shadowKind, centre, weight, italic;         // [0] in use, [1] not. shadow: 0 none, 1 below, 2 all round
    WCHAR font[32]; SkinScale scale[SKIN_SCALES]; SkinBar bar[SKIN_SCALES]; SkinIn in[SKIN_SCALES]; SkinDlg dlg[SKIN_SCALES]; UINT32 dlgFace, dlgPage, dlgTitle, dlgPick; INT32 barHigh, startFloat, crisp; UINT32 barText[3], faceTop, face, faceLine, faceEdge;     // face: the rows of tabs and tools in a program that draws its own title bar, at the top and below; the line round its boxes; the line where it meets the frame. barText: on the window buttons, by the clock, and on the button of the window in use. barHigh: how tall the taskbar is at 100%, 0 for as tall as Windows' own. crisp: letters without smoothing. startFloat: the Start button is a picture of its own size, which may stand over the bar's edge
};
struct SkinOwn { WCHAR name[64]; UINT32 gen, cap, edge, text; };                 // a program with a skin of its own: which look, and its three colours for windows that only get those
struct SkinCtl {                                                                 // StormDock tells its helpers what to do; only the counts come back
    UINT32 magic; volatile LONG seq;                                             // odd while it is being written
    UINT32 gen, on, only, others, bar, tintCap, tintEdge, tintText, rows, inside; UINT64 dock;        // only: the names are the ones to skin, not the ones to skip. bar: 1 a taskbar of ours, 2 with what is pinned to Windows' own. others: windows that draw their own title bar, 0 left alone, 1 coloured, 2 a frame round them
    WCHAR dll[2][MAX_PATH]; UINT32 names; WCHAR name[SKIN_NAMES][64]; UINT32 owns; SkinOwn own[SKIN_OWNS]; UINT32 controls, plains; WCHAR plain[SKIN_OWNS][64];      // controls: draw what is inside programs too, but for the ones named
    volatile LONG framed[2], coloured;
};
#define SKIN_PROP L"StormDockSkin"                                               // on a window with a skin: which one it has
#define SKIN_IN_PROP L"StormDockInside"                                          // on a window of Explorer's whose scroll bars and headings have the skin's look: which one
#define SKIN_IN L"StormDockSkinIn"
#define SKIN_ON L"StormDockSkinOn"
#define SKIN_OFF L"StormDockSkinOff"
#define SKIN_REPORT 0x5D0C                                                       // WM_COPYDATA from a helper: a program with a skin has crashed
#define WM_SKIN_COUNT (WM_APP + 40)
#define WM_SKIN_NOBAR (WM_APP + 43)                                              // the taskbar's own menu turned it off
#define WM_SKIN_START (WM_APP + 80)                                              // the skinned Start button was clicked: wParam 1 with Shift held, lParam the bar
#define WM_SKIN_ROOM (WM_APP + 44)                                               // the skinned taskbar, or the room over it, is not where it was

inline void skinDataName(WCHAR* o, DWORD dock, UINT32 gen) { wsprintfW(o, L"Local\\StormDockSkin.%u.%u", dock, gen); }
inline void skinCtlName(WCHAR* o, DWORD dock) { wsprintfW(o, L"Local\\StormDockSkinCtl.%u", dock); }
inline void skinGoName(WCHAR* o, DWORD dock, int bits) { wsprintfW(o, L"Local\\StormDockSkinGo.%u.%d", dock, bits); }

// Nothing in the shared memory is believed until it is seen to fit
inline bool skinPartOk(const SkinData* d, const SkinPart& p) { return p.w > 0 && p.h > 0 && p.x >= 0 && p.y >= 0 && p.w <= d->atlasW && p.h <= d->atlasH && p.x <= d->atlasW - p.w && p.y <= d->atlasH - p.h && p.l >= 0 && p.t >= 0 && p.r >= 0 && p.b >= 0 && p.l <= p.w && p.r <= p.w - p.l && p.t <= p.h && p.b <= p.h - p.t; }
inline bool skinDataOk(const SkinData* d, SIZE_T room) {
    if (room < sizeof *d || d->magic != SKIN_MAGIC || d->format != SKIN_FORMAT || d->bytes > room || d->bytes > SKIN_MOST || d->atlasW < 1 || d->atlasH < 1 || d->atlasW > 8192 || d->atlasH > 8192 || d->font[31] || d->barHigh < 0 || d->barHigh > 48 || (d->atlasAt | d->wallAt) & 3) return false;
    if (d->atlasAt < sizeof *d || d->atlasAt + (UINT64)d->atlasW * d->atlasH * 4 > d->bytes) return false; if (d->wallAt && (d->wallAt < sizeof *d || d->wallW < 2 || d->wallH < 2 || d->wallW > 16384 || d->wallH > 16384 || d->wallDiv < 1 || d->wallDiv > 64 || d->wallAt + (UINT64)d->wallW * d->wallH * 4 > d->bytes)) return false;
    for (auto& s : d->scale) { if (s.dpi < 48 || s.dpi > 960 || s.cap < 8 || s.cap > 400 || s.side < 0 || s.side > 100 || s.foot < 0 || s.foot > 100 || s.radius < 0 || s.radius > 100 || s.footRadius < 0 || s.footRadius > 100 || s.btnH < 1 || s.btnH > 400 || s.glowOut < 0 || s.glowOut > 100 || s.glowOut && (!skinPartOk(d, s.glow[0]) || !skinPartOk(d, s.glow[1]))) return false; for (int i = 0; i < 2; i++) if (!skinPartOk(d, s.caption[i]) || !skinPartOk(d, s.left[i]) || !skinPartOk(d, s.right[i]) || !skinPartOk(d, s.bottom[i])) return false; for (auto& b : s.btn) for (auto& p : b) if (!skinPartOk(d, p)) return false; for (int w : s.btnW) if (w < 1 || w > 400) return false; }
    for (auto& b : d->bar) { if (!skinPartOk(d, b.back) || !skinPartOk(d, b.tray)) return false; for (auto& p : b.start) if (!skinPartOk(d, p)) return false; for (auto& p : b.task) if (!skinPartOk(d, p)) return false; for (auto& v : b.nav) for (auto& p : v) if (!skinPartOk(d, p)) return false; }
    for (auto& i : d->in) for (auto* p = (const SkinPart*)&i; p < (const SkinPart*)(&i + 1); p++) if (!skinPartOk(d, *p)) return false;
    for (auto& i : d->dlg) for (auto* p = (const SkinPart*)&i; p < (const SkinPart*)(&i + 1); p++) if (!skinPartOk(d, *p)) return false;
    return true;
}
inline const SkinScale* skinScale(const SkinData* d, int dpi) { const SkinScale* s = &d->scale[0]; for (auto& k : d->scale) if (abs(k.dpi - dpi) < abs(s->dpi - dpi)) s = &k; return s; }

// How far in a rounded corner's row y starts. The drawing, the window's shape and the samples all go by this, so no scrap of one shows past another. 7 gives XP's own 5 3 2 1 1
inline int skinInset(int r, int y) { if (y < 0 || y >= r) return 0; int c = 10 * (r - y) - 5, m = 100 * r * r - c * c, n = 0; while (n < r) { int q = 10 * (r - n - 1) + 6; if (q * q < m) break; n++; } return n; }

// ---- drawing: the same code paints real windows and the samples in Settings ----
struct SkinFrame { int W, H, top, left, right, bottom, ox, oy; bool active; int btn[3]; bool zoomed; POINT at; HICON icon; const WCHAR* text; int len; };     // top to bottom: how wide the frame is. ox, oy: how much hangs over the screen's edge. btn: a state, or -1 for none
struct SkinStrip { UINT32* px; RECT r; HDC dc; };                                 // one part of the window being drawn, in the window's own coordinates

inline RECT skinButton(const SkinScale* s, const SkinFrame& f, int slot) {       // slot: 0 minimise, 1 maximise, 2 close
    int x = f.W - f.ox - s->btnRight; for (int i = 2; i >= slot; i--) { if (f.btn[i] < 0) { if (i == slot) return {}; continue; } x -= s->btnW[i]; if (i > slot) x -= s->btnGap; } int h = s->btnH, y = f.oy + s->btnTop; if (y + h > f.top) y = f.oy; if (y + h > f.top) h = f.top - y; return { x, y, x + s->btnW[slot], y + (h < 1 ? 1 : h) };
}
inline UINT32 skinOver(UINT32 b, UINT32 s) { UINT32 a = 255 - (s >> 24); if (a == 255) return b; if (!a) return s; UINT32 rb = (b & 0xFF00FF) * a + 0x800080, ag = (b >> 8 & 0xFF00FF) * a + 0x800080; rb = (rb + (rb >> 8 & 0xFF00FF)) >> 8 & 0xFF00FF; ag = (ag + (ag >> 8 & 0xFF00FF)) & 0xFF00FF00; return s + (rb | ag); }
inline int skinFrom(int i, int n, int src, int a, int b) { if (a + b > n) { if (i < n / 2 || !b) return i < a ? i : a - 1 < 0 ? 0 : a - 1; int q = src - (n - i); return q < 0 ? 0 : q; } if (i < a) return i; if (i >= n - b) return src - (n - i); int m = src - a - b, r = n - a - b; if (m < 1) return a < src ? a : src - 1; return a + (int)((INT64)(i - a) * m / r); }
inline void skinBlit(const SkinStrip& c, const SkinData* d, const SkinPart& p, RECT to) {
    const UINT32* a = (const UINT32*)((const BYTE*)d + d->atlasAt); int W = to.right - to.left, H = to.bottom - to.top, cw = c.r.right - c.r.left; if (W < 1 || H < 1) return; RECT v; if (!IntersectRect(&v, &to, &c.r)) return;
    for (int y = v.top; y < v.bottom; y++) { const UINT32* s = a + (SIZE_T)(p.y + skinFrom(y - to.top, H, p.h, p.t, p.b)) * d->atlasW + p.x; UINT32* o = c.px + (SIZE_T)(y - c.r.top) * cw - c.r.left; for (int x = v.left; x < v.right; x++) o[x] = skinOver(o[x], s[skinFrom(x - to.left, W, p.w, p.l, p.r)]); }
}
inline void skinWall(const SkinStrip& c, const SkinData* d, POINT at) {
    const UINT32* a = (const UINT32*)((const BYTE*)d + d->wallAt); int w = c.r.right - c.r.left, h = c.r.bottom - c.r.top, q = d->wallDiv * 256; auto mix = [](UINT32 a, UINT32 b, UINT32 f) { UINT32 rb = ((a & 0xFF00FF) * (256 - f) + (b & 0xFF00FF) * f) >> 8 & 0xFF00FF, g = ((a & 0xFF00) * (256 - f) + (b & 0xFF00) * f) >> 8 & 0xFF00; return rb | g; };
    for (int y = 0; y < h; y++) {
        INT64 v = ((INT64)(at.y + c.r.top + y - d->wallY) * 65536) / q; int yy = (int)(v >> 8), fy = (int)(v & 255); if (yy < 0) yy = fy = 0; if (yy > d->wallH - 2) { yy = d->wallH - 2; fy = 255; } const UINT32 *l0 = a + (SIZE_T)yy * d->wallW, *l1 = l0 + d->wallW; UINT32* o = c.px + (SIZE_T)y * w;
        for (int x = 0; x < w; x++) { INT64 u = ((INT64)(at.x + c.r.left + x - d->wallX) * 65536) / q; int xx = (int)(u >> 8), fx = (int)(u & 255); if (xx < 0) xx = fx = 0; if (xx > d->wallW - 2) { xx = d->wallW - 2; fx = 255; } o[x] = 0xFF000000 | mix(mix(l0[xx], l0[xx + 1], fx), mix(l1[xx], l1[xx + 1], fx), fy); }
    }
}
inline void skinDraw(const SkinStrip& c, const SkinData* d, const SkinScale* s, const SkinFrame& f, HFONT font) {
    int i = f.active ? 0 : 1, n = (c.r.right - c.r.left) * (c.r.bottom - c.r.top); if (d->wallAt) skinWall(c, d, f.at); else for (int k = 0; k < n; k++) c.px[k] = 0xFF000000;
    skinBlit(c, d, s->caption[i], { 0, f.oy, f.W, f.top }); skinBlit(c, d, s->left[i], { 0, f.top, f.left, f.H - f.bottom }); skinBlit(c, d, s->right[i], { f.W - f.right, f.top, f.W, f.H - f.bottom }); skinBlit(c, d, s->bottom[i], { 0, f.H - f.bottom, f.W, f.H });
    if (c.r.top >= f.top) return; int end = f.W - f.ox - s->pad;
    for (int k = 0; k < 3; k++) if (f.btn[k] >= 0) { RECT r = skinButton(s, f, k); skinBlit(c, d, s->btn[k == 0 ? SB_MIN : k == 2 ? SB_CLOSE : f.zoomed ? SB_RESTORE : SB_MAX][f.btn[k] < SS_COUNT ? f.btn[k] : 0], r); if (r.left - s->pad < end) end = r.left - s->pad; }
    if (int g = s->glowOut) for (int k = 0; k < 3; k++) if (f.btn[k] == SS_HOT) { RECT r = skinButton(s, f, k); InflateRect(&r, g, g); if (r.bottom > f.top) r.bottom = f.top; skinBlit(c, d, s->glow[k == 2], r); }
    POINT o; SetViewportOrgEx(c.dc, -c.r.left, -c.r.top, &o); int x = f.ox + s->pad + (f.left > s->pad ? f.left - s->pad / 2 : 0), z = 16 * s->dpi / 96; if (f.icon) { DrawIconEx(c.dc, x, f.oy + (f.top - f.oy - z) / 2 + 1, f.icon, z, z, 0, 0, DI_NORMAL); x += z + 5 * s->dpi / 96; }
    if (f.len > 0 && end > x && font) {
        HGDIOBJ was = SelectObject(c.dc, font); SetBkMode(c.dc, TRANSPARENT); RECT r{ x, f.oy, end, f.top }; UINT how = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX; if (d->centre) { RECT m = r; DrawText(c.dc, f.text, f.len, &m, DT_SINGLELINE | DT_NOPREFIX | DT_CALCRECT); int q = m.right - m.left, at = (f.W - q) / 2; if (q < end - x) r.left = at < x ? x : at + q > end ? end - q : at; }
        auto say = [&](int dx, int dy, UINT32 v) { RECT q{ r.left + dx, r.top + dy, r.right + dx, r.bottom + dy }; SetTextColor(c.dc, RGB(v >> 16 & 255, v >> 8 & 255, v & 255)); DrawText(c.dc, f.text, f.len, &q, how); };
        if (d->shadowKind == 1) say(1, 1, d->shadow[i]); else if (d->shadowKind == 2) for (int k = 0; k < 9; k++) if (k != 4) say(k % 3 - 1, k / 3 - 1, d->shadow[i]); say(0, 0, d->text[i]); SelectObject(c.dc, was);
    }
    SetViewportOrgEx(c.dc, o.x, o.y, 0); GdiFlush(); for (int k = 0; k < n; k++) c.px[k] |= 0xFF000000;       // text leaves holes in the alpha, which some windows show as see-through
}
inline HFONT skinFont(const SkinData* d, const SkinScale* s) { return CreateFont(-s->font, 0, 0, 0, d->weight, d->italic, 0, 0, DEFAULT_CHARSET, 0, 0, d->crisp ? NONANTIALIASED_QUALITY : d->shadowKind == 2 ? ANTIALIASED_QUALITY : CLEARTYPE_QUALITY, 0, d->font); }
