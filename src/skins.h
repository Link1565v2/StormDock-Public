// Window skins, StormDock's side of them.
#pragma once
#include "common.h"
struct SkinPic { Pix p; int l = 0, t = 0, r = 0, b = 0; };                       // a picture for one part, drawn for 100% scaling
struct WindowSkin {
    Str look;                                                                     // which theme the taskbar, scroll bars and headings take their shades from: a built-in one's id
    Str id, name, author; bool own = false, dark = false;                        // dark: the dark version of a look that is drawn from the light one, skingrey.h. id: a word for the built-in ones, "own:" and its name for the person's
    bool glass = false, foot = false, rim = false; int buttons = 0;                                         // start: the Start button, 0 to go by the other buttons. face: the rows of tabs and tools, 0 to go by the title bar. foot: rounded at the bottom too. 0 separate squares, 1 joined at the top, 2 raised and grey, 3 glossy, 4 smooth. rim: a light line inside the outline
    UINT32 cap[6]{}, off[6]{}; int at[6]{ 0, 6, 16, 50, 85, 100 };               // the title bar from top to bottom, in use and not; at: how far down, in %
    UINT32 side = 0, sideOff = 0, edge = 0, edgeOff = 0, start = 0, face = 0, text = 0xFFFFFF, textOff = 0xFFFFFF, shade = 0; int shadeKind = 0;
    UINT32 closeA = 0, closeB = 0, btnA = 0, btnB = 0, glyph = 0xFFFFFF; int btnSign = -1, closeSign = -1;
    UINT32 tint = 0x74B0E4; int strength = 38, shine = 60, sheen = 0, clear = 0;            // glass only. clear: how see-through the inside of a window is too, in %
    int height = 30, border = 4, radius = 7, size = 13, weight = 700; bool centre = false, italic = false; Str font = L"Trebuchet MS";
    std::map<int, SkinPic> pics; UINT64 picSum = 0;                                                 // see SKIN_PICS
};
inline bool skin9x(const WindowSkin& s) { return s.buttons == 2 && (s.look == L"win98" || s.look == L"win95" || s.look == L"winme" || s.look == L"win2000" || s.look == L"winnt" || s.look == L"win3"); }      // the grey Windows' own sizes, font and Start menu: 3.x to 2000
inline int skinGreyNew(const WindowSkin& s) { return s.buttons != 2 ? 0 : s.look == L"vista-classic" ? 1 : s.look == L"seven-classic" ? 2 : 0; }      // the grey look Vista (1) and 7 (2) still had, each with its own taskbar, Start menu and Explorer
inline bool skinFlat(const WindowSkin& s) { return !s.glass && s.buttons == 5; }                    // Windows 10's and 11's
inline bool skinEleven(const WindowSkin& s) { return !s.look.compare(0, 5, L"win11"); }               // the second of those, light or dark
inline bool skinXpClassic(const WindowSkin& s) { return s.buttons == 2 && !skin9x(s) && (s.look == L"classic" || s.look.empty() && s.id == L"classic"); }
inline bool skinWin3(const WindowSkin& s) { return s.buttons == 2 && s.look == L"win3"; }
bool skinNight(const WindowSkin& s);                                              // a dark mode of any kind
inline bool skinFollows(const WindowSkin& s) { return !s.own && (s.id.compare(0, 9, L"xp-accent") == 0 || s.id.compare(0, 19, L"media-center-accent") == 0); }      // XP's two shapes, by day and dark, in shades of Windows' accent colour. Anything that looks one up gets it in the colour of the moment
bool onWindows11(); struct WinAccent { UINT32 c[7]; bool titles, bar; };      // the accent colour picked in Windows, not one a skin has put there: three lighter, itself, three darker. And whether Windows is to show it on title bars, and on Start and the taskbar
WinAccent winAccent();
inline int skinBarHigh(const WindowSkin& s) { return skin9x(s) || skinGreyNew(s) == 1 ? 28 : skinGreyNew(s) ? 44 : skinFlat(s) ? skinEleven(s) ? 48 : 40 : s.glass && s.look != L"vista" ? 40 : 30; }       // the taskbar's own height at 100%
inline bool skinVista(const WindowSkin& s) { return s.glass && s.look == L"vista"; }      // Vista's own bar, buttons and Start menu, in whatever colour
extern const wchar_t* const SKIN_PICS[]; extern const int SKIN_PIC_COUNT;
const std::vector<WindowSkin>& skinsBuiltIn();
std::vector<WindowSkin> skinsAll();                                              // the person's own first
bool skinFind(const Str& id, WindowSkin&);
Str skinText(const WindowSkin&, bool pictures = true, bool* lost = 0);         // lost: a picture couldn't be put in
bool skinFrom(const Str& text, WindowSkin&, const Str& folder = L"");
Str skinNameWrong(const Str&);
bool skinSave(WindowSkin&, Str& err); bool skinDelete(const WindowSkin&);
bool skinRead(const Str& file, WindowSkin&, Str& why);
Pix skinSample(const WindowSkin&, int w, int h, float k, const wchar_t* title);  // a little window wearing it
UINT32 skinToned(UINT32 v, bool dark, bool glass, bool tint, UINT32 accent);        // a shade of a light look as its dark version has it, or a grey with the accent colour in it: skingrey.h. Bit 24 is for one that is right as it is
UINT32 sevenGlass(UINT32 behind, UINT32 tint, int strength, bool on);        // what is behind Windows 7's glass, seen through it
void skinRecolour(WindowSkin&, UINT32 main);                                     // the whole frame in shades of one colour
UINT32 skinMain(const WindowSkin&); Str skinNightOf(const Str& id), skinDayOf(const Str& id);       // the dark mode that goes with one
 void skinButtonColour(WindowSkin&, UINT32, bool close);      // both of a button's shades from one colour
// The Start button on the skinned taskbar: cfg.skinStart is "" for the skin's own, a word for one of StormDock's round ones or another theme's own, or a picture's file
struct StartOrb { Str id, name; }; std::vector<StartOrb> startOrbs(), startThemes(); bool startBuiltIn(const Str&); int startTallest(const Str&); std::vector<Str> startMine(); bool startDelete(const Str&); bool startRead(const Str& file, Pix&, Str* why = 0, bool* noted = 0); bool startFills(const Str& skin, const Str& id);
// The little logo on the ones StormDock draws: cfg.skinLogo, as startlogo.h says
bool logoBuiltIn(const Str&); std::vector<StartOrb> logoList(); std::vector<Str> logoMine(); bool logoPlain(const Str& file), logoKeep(const Str& file, bool clear, Str& made, Str& why);
// Making one from pictures. from, for each look: 0 to 2 a part of the picture, or one of these
enum { SL_OTHER = 10, SL_SAME, SL_LIT, SL_DARK };
struct StartDraft { Str name, file; Pix pic, other[3]; int parts = 1; bool across = false, canClear = false, clear = false; int from[3] = { 0, SL_LIT, SL_DARK }; };       // parts, across: how the looks lie in the picture
struct StartFiles { Str name, file[3]; };                                          // a button's pictures: one file, or one for each look
std::vector<StartFiles> startGroup(const std::vector<Str>& dropped);             // which files belong together, by their names. Folders are looked into
bool startOpen(const StartFiles&, StartDraft&, Str& why); void startLay(StartDraft&, int parts, bool across); D2D1_RECT_U startArea(const StartDraft&, int part); Pix startLook(const StartDraft&, int look); void startTry(const StartDraft&); bool startKeep(const StartDraft&, Str& made, Str& why);       // startTry: skinStartSample shows it as "draft:"
Pix skinStartSample(const Str& skin, const Str& id, int high, int state, int w, int h, float k, const Str* logo = 0); bool skinTones(const WindowSkin&, UINT32& main, UINT32& start);
bool skinSpreadsFirst(const Str& id);                                                // the same before anyone chooses: cfg.skinNoSpread has the skins set the other way
bool skinSpreads(const Str& id);                                                     // whether hidden icons open along the taskbar with this skin
const Str& skinNow();                                                             // the look in use: Windows being dark can have its own
bool windowsDark(); 
// What StormDock's own windows are drawn with when they have the skin in use too: the same pictures other programs' buttons and boxes get, in the order of SkinDlg, and its colours. Nothing when they keep StormDock's own look
struct SelfLook { std::vector<SkinPic> v; UINT32 face = 0, page = 0, chosen = 0, title = 0, grey = 0, edit = 0, cap = 0, capText = 0; bool old = false, night = false; Str font; }; std::shared_ptr<const SelfLook> skinSelf(float k); void skinSelfOpen(bool up);       // up: a window of ours with a skin has opened, or closed
struct SkinStatus { bool on = false; int framed = 0, coloured = 0; Str wrong; }; SkinStatus skinsStatus();
struct SkinApp { Str exe, title; int kind; };                                    // kind: as in skinrules.h, before the person's choices
std::vector<SkinApp> skinApps(); bool skinsNever(const Str& exe, Str path);

// The parts that go into other programs (skins.cpp), and what they need from update.cpp
void skinsTidyParts();                              // takes older versions' parts away, once no program has them loaded
bool installedHere();                               // was this copy put here by the installer?
Str sha256(const void* p, size_t n);                // in lower-case hex, or empty
