// Window skins, StormDock's side of them.
#pragma once
#include "common.h"
struct SkinPic { Pix p; int l = 0, t = 0, r = 0, b = 0; };                       // a picture for one part, drawn for 100% scaling
struct WindowSkin {
    Str look;                                                                     // which theme the taskbar, scroll bars and headings take their shades from: a built-in one's id
    Str id, name, author; bool own = false;                                      // id: a word for the built-in ones, "own:" and its name for the person's
    bool glass = false, foot = false, rim = false; int buttons = 0;                                         // start: the Start button, 0 to go by the other buttons. face: the rows of tabs and tools, 0 to go by the title bar. foot: rounded at the bottom too. 0 separate squares, 1 joined at the top, 2 raised and grey, 3 glossy, 4 smooth. rim: a light line inside the outline
    UINT32 cap[6]{}, off[6]{}; int at[6]{ 0, 6, 16, 50, 85, 100 };               // the title bar from top to bottom, in use and not; at: how far down, in %
    UINT32 side = 0, sideOff = 0, edge = 0, edgeOff = 0, start = 0, face = 0, text = 0xFFFFFF, textOff = 0xFFFFFF, shade = 0; int shadeKind = 0;
    UINT32 closeA = 0, closeB = 0, btnA = 0, btnB = 0, glyph = 0xFFFFFF;
    UINT32 tint = 0x74B0E4; int strength = 38, shine = 60, sheen = 0;                       // glass only
    int height = 30, border = 4, radius = 7, size = 13, weight = 700; bool centre = false, italic = false; Str font = L"Trebuchet MS";
    std::map<int, SkinPic> pics; UINT64 picSum = 0;                                                 // see SKIN_PICS
};
inline bool skin9x(const WindowSkin& s) { return s.buttons == 2 && (s.look == L"win98" || s.look == L"win95"); }      // Windows 98's and 95's own sizes, font and Start menu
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
void skinRecolour(WindowSkin&, UINT32 main);                                     // the whole frame in shades of one colour
UINT32 skinMain(const WindowSkin&); void skinButtonColour(WindowSkin&, UINT32, bool close);      // both of a button's shades from one colour
// The Start button on the skinned taskbar: cfg.skinStart is "" for the skin's own, a word for one of StormDock's round ones, or a picture's file
struct StartOrb { Str id, name; }; std::vector<StartOrb> startOrbs(); bool startBuiltIn(const Str&); std::vector<Str> startMine(); bool startImport(const Str& file, Str& made); bool startDelete(const Str&); bool startRead(const Str& file, Pix&);
Pix skinStartSample(const Str& skin, const Str& id, int high, int state, int w, int h, float k); bool skinTones(const WindowSkin&, UINT32& main, UINT32& start);
const Str& skinNow();                                                             // the look in use: Windows being dark can have its own
bool windowsDark();
struct SkinStatus { bool on = false; int framed = 0, coloured = 0; Str wrong; }; SkinStatus skinsStatus();
struct SkinApp { Str exe, title; int kind; };                                    // kind: as in skinrules.h, before the person's choices
std::vector<SkinApp> skinApps();

// The parts that go into other programs (skins.cpp), and what they need from update.cpp
void skinsTidyParts();                              // takes older versions' parts away, once no program has them loaded
bool installedHere();                               // was this copy put here by the installer?
Str sha256(const void* p, size_t n);                // in lower-case hex, or empty
