// StormDock: shared types. Lengths are in physical pixels unless a name says otherwise.
#pragma once
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define NOMINMAX
#define STRICT_TYPED_ITEMIDS
#include <winsock2.h>
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <commctrl.h>
#include <commoncontrols.h>
#include <commdlg.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <dwmapi.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>
using Microsoft::WRL::ComPtr;
typedef std::wstring Str;

enum ItemType { IT_SHORTCUT, IT_SEPARATOR, IT_BIN };
enum Mode { MODE_AUTOHIDE, MODE_ONTOP, MODE_VISIBLE, MODE_DESKTOP };

struct Pix { int w = 0, h = 0; std::vector<UINT32> px; };          // premultiplied BGRA
struct IconPix {                                                   // one icon at the sizes the dock draws
    std::vector<Pix> level;                                        // largest first; the last is the resting size
    std::vector<ComPtr<ID2D1Bitmap>> bmp;                          // made from level when first drawn
    UINT by = 0;                                                   // which dock made them
};
typedef std::shared_ptr<IconPix> IconRef;

struct Item {
    int type = IT_SHORTCUT;
    Str title, target, args, dir;
    Str icon;                       // "" = automatic, else "file" or "file,index" (negative index = resource number)
    Str iconFull;                   // the Recycle Bin's full picture
    bool admin = false;
    // not saved:
    UINT id = 0;
    IconRef pic;
    bool missing = false, running = false;
    bool net = false, offline = false, checking = false; double hopAt = 0;       // on another PC; that PC isn't answering; an answer is on its way
};

enum { SURF_GLASS, SURF_GLOSS, SURF_METAL, SURF_CARBON, SURF_WOOD, SURF_SEVEN, SURF_VISTA, SURF_XP, SURF_GREY, SURF_THREE, SURF_FLAT };       // from SURF_SEVEN on: as Windows itself looks, in glasswindows.h
struct Glass {
    int preset = 0;                 // a theme's number (see glassThemes), 2 when changed by hand, or OWN_THEME and up for one of the person's own
    COLORREF tint = RGB(0x50, 0x7A, 0x9E);
    bool matchWindows = false;
    int intensity = 44, blur = 50, shine = 50, border = 50, shadow = 50, radius = 4;
    bool classic = false;           // the grey border and shadow of the ObjectDock theme
    int surface = SURF_GLASS, rim = -1;       // rim: the outline's colour 0xRRGGBB, or -1 for the usual one
    bool tray = false;              // a slanted tray, wider at the screen edge (the dock only)
    bool dark = false;              // a dark mode of one of Windows' looks: the accent colour is taken darker too
};
enum { OWN_THEME = 100 };
struct OwnTheme { int id = 0; Str name; Glass g; };

// Fences: titled areas on the desktop that hold icons. Sizes and places here are for 100% scaling, from the top left of their screen.
enum { FK_APPS = 1, FK_FOLDERS = 2, FK_DOCS = 4, FK_PICTURES = 8, FK_VIDEOS = 16, FK_MUSIC = 32, FK_ARCHIVES = 64, FK_LINKS = 128, FK_REST = 256 };
enum { DROP_ASK, DROP_WINDOWS, DROP_COPY, DROP_LINK };
struct Fence {
    int id = 0; Str title, screen;
    Str folder;                     // set: shows what is in this folder instead of desktop icons
    int x = 40, y = 40, w = 340, h = 260;
    bool rolled = false;
    int theme = -1, colour = -1, opacity = -1;        // -1: as set for all fences; else a theme's number (not 2), 0xRRGGBB (or -2, Windows' accent colour) and a percentage
    int sort = 0;                   // 0 by hand, 1 name, 2 type, 3 newest first
    int rules = 0; Str match;       // kinds of new icon it takes (FK_), and names such as *.pdf;*.docx
    std::vector<Str> items;         // desktop icons in it, by path
};
struct LooseIcon { Str path, screen; int x = 0, y = 0; };      // an icon taken out of its fence, and where it was put
struct FenceLayout { Str name, when; std::vector<Fence> fences; std::vector<LooseIcon> loose; };

struct TextLook { Str font; int size = 12, weight = 400, stretch = 5; bool italic = false; int colour = -1; };       // font "" = Segoe UI, colour -1 = white or dark, whichever shows up on the glass
enum { HEAD_BAR, HEAD_LINE, HEAD_BLEND };

// One dock: where it is, how it looks and behaves, and what is on it. There can be several, or none.
struct DockCfg {
    int id = 0; Str name;           // the number stays the same for as long as the dock exists
    bool hidden = false;            // put away for now: no window, no room kept for it
    int edge = ABE_BOTTOM, mode = MODE_AUTOHIDE;
    bool primary = true;            // follow the primary screen, else the one named in monitor
    Str monitor;
    int size = 48, zoom = 167, zoomPx = 80, spread = 25, spacing = 4, sepWidth = 45, gap = 0;
    // zoom: how big icons grow, as a percentage of the size they are drawn at. 0 = only zoomPx is known, from a version that kept pixels: the
    // dock works the percentage out for its screen, so it looks as it did. zoomPx: the same in pixels, as last drawn, for those versions to read
    bool zoomOn = true, locked = false, labels = true, indicators = false, hideFull = true, bounce = true, puff = true;
    int showDelay = 150, hideDelay = 400;
    Str labelFont;                  // names above the icons; "" = Segoe UI
    int labelSize = 13, labelWeight = 600, labelStretch = 5; bool labelItalic = false, labelBox = true;
    int labelText = 0xFFFFFF, labelBack = 0x1C1A16;     // 0xRRGGBB
    Glass glass;
    int matchFence = 0;             // copies the fences' look: -1 what all fences share, else one fence's number. glass holds the copy
    std::vector<Item> items;
};
enum { DOCKS_MOST = 20 };

struct Config {
    std::vector<DockCfg> docks;     // in order: where several share a screen edge, the first is nearest to it
    bool gpu = true;
    bool askUpdated = true;         // after Windows was updated, themes and fences wait until they are turned on
    int updates = 1;                // 0 off, 1 tell me first, 2 install automatically
    int accent = -1;                // 0xRRGGBB, or -1 for StormDock's own
    std::map<int, Str> winIcons;    // icons chosen one by one for Windows' own things, by number in imageres.dll; these beat iconStyle
    Str iconStyle;                  // an imported icon set used for folders, drives and the bin; "" = Windows
    Str backupDir;                  // a second folder for backups, if wanted
    std::vector<OwnTheme> themes;   // glass the person has saved under a name
    bool fences = false, fenceLock = false, fenceDouble = true, fencePeek = true; int fenceIcon = 48, fenceDrop = DROP_ASK;
    bool fenceMatch = true, fenceOutline = true; Glass fenceGlass; int fenceHead = HEAD_BAR, fenceAlign = 1;     // match: use a dock's glass; align: 0 left, 1 centre, 2 right
    int fenceDock = 0;              // which dock's glass; 0, or one that's gone, means the first
    TextLook fenceTitle{ L"", 13, 600 }, fenceNames;
    std::vector<Fence> fence; std::vector<LooseIcon> loose; std::vector<FenceLayout> layouts;
    bool startOn = false, startKey = true, startButton = true, startAtButton = true, startSeeded = false; int startLook = 0; std::vector<std::pair<Str, Str>> startPins; std::vector<Str> startHide;      // the Start menu. startLook: 0 goes by the window skin, 1 Windows 7, 2 Windows XP, 3 Vista, 4 Windows 98, 5 Windows 10, 6 Windows 11, 7 Windows 95, 8 NT, 9 ME, 10 Windows 2000, 11 Windows 3.x. startPins: what opens it, and its name
    bool skins = false, skinOnly = false; int skinOthers = 2; bool skinBar = true, skinBarTall = false, skinPins = true, skinSpread = true, skinSelf = true, skinAccent = true, skinRows = true, skinInside = true, skinOld = true, skinSteps = false, skinTint = false, skinTintGrey = false, skinControls = false; std::vector<Str> skinPlain, skinNoSpread; Str skinStart, skinLogo; int skinStartHigh = 0, skinLogoSize = 100; int skinBtn = -1, skinClose = -1, skinOpen = -1; bool skinSaid = false; Str skin = L"xp-blue", skinDark; std::vector<std::pair<Str, Str>> skinFor; std::vector<Str> skinSkip, skinJust;      // window skins: skinOpen: which of the list's sections are open, a bit each, -1 for only the one in use. skinBtn, skinClose: a colour for the minimise and maximise buttons, and for Close, whatever the look. -1 for the look's own. Which look (skinSaid: the file said so, rather than saying nothing), and the programs to leave out, or (skinOnly) the only ones to use it on. skinDark: the look while Windows is dark, "" for the same one. skinFor: programs with a look of their own, and which
};

struct Accent { UINT32 accent, ink, logo; };        // as shown on the dark windows: the colour, text on it, the logo's bolt
Accent accentLook(int c);

// config.cpp
extern Config cfg;
extern Str dataDir;
Str toText(const Config&);
bool fromText(const Str&, Config&);                 // false when the text is cut short or not ours
bool readTextFile(const Str&, Str&, DWORD most = 16u << 20);
bool writeSafe(const Str& path, const Str& text);
struct LoadNote { Str title, text; int page = -1; };       // something to tell the user, and the settings page a click on it opens
bool loadConfig(LoadNote&);                         // false = nothing saved yet
bool saveConfig(Str& err);
struct Backup { Str path, when; int items, docks; };
std::vector<Backup> listBackups(size_t most);
bool undoAvailable();
bool undoLast();
void rememberForUndo();
UINT undoMark();                                    // changes whenever there is something else to undo
bool backupCurrent();                               // makes sure the newest backup is what is in use now
bool backupBeside(const Str& name, const Str& text);        // keeps a file of another kind in the backup folders too
bool sameGlass(const Glass&, const Glass&);         // apart from the theme's number
UINT newId();

// docks.cpp: finding, adding, copying, hiding and removing docks. Pointers and references are only good until the settings change
DockCfg* dockBy(int id);                            // 0 when it's gone
DockCfg* dockOf(UINT item);                         // the dock an icon is on
Item* itemBy(UINT id);
std::vector<Item*> allItems(Config&); std::vector<const Item*> allItems(const Config&);        // on every dock, hidden ones too
Str dockName(const DockCfg&);
int dockAdd(int like);                              // a new, empty one that looks like another one; 0 when there are too many. The caller notes it for Undo
int dockCopy(int id);
void dockSetHidden(int id, bool hidden);
bool dockRemove(HWND owner, int id);                // asks first when it has icons
bool dockRename(HWND owner, int id);
bool dockShares(int id);                            // another dock is on the same edge of the same screen
void dockMove(int id, int by);                      // changes places with the next one on that edge: -1 nearer to the edge, 1 further in
void dockFillIn(Config&);                           // gives every dock a number and a name of its own
int dockFreeEdge(const Config&, const DockCfg& on, bool& found);      // an edge of its screen that no dock is on
void looksMatch();                                 // docks that copy the fences' look take it again
const Glass& fenceDockGlass();                      // the glass fences match
bool dockTooMany(HWND owner);

// backups.cpp
Str backupFolder();                                 // where they go now
Str backupUsual();                                  // where they go unless another folder is chosen
std::vector<Str> backupPlaces();
std::vector<Str> backupFiles(const Str& dir);       // StormDock's own files in one
bool backupSetFolder(const Str& to, bool move, Str& err);
void backupArrive(Str& note);                       // does what the installer was asked to
bool sameFolder(Str a, Str b);

// importod.cpp
Str findObjectDock();
bool importObjectDock(const Str& file, Config& out, Str& report);
void iconsOut(const Str& file, const std::function<bool(int at, const Str& id, const std::string& ico)>& put);        // icons.cpp: every icon in a .dll or .exe, as an .ico
Str iconLibOf(const Str& dir, bool imageres);                     // iconsets.cpp: the copy of imageres.dll or shell32.dll in a set
std::vector<Str> iconSets();
Str iconSetDir(const Str& name);
struct WindowsIcon { int im, sh; const wchar_t* name; }; extern const WindowsIcon windowsIcons[]; extern const int windowsIconCount;       // its numbers in imageres.dll and shell32.dll
Str iconLook();                                                    // the set and the single choices in one text, "Set|3=C:\\file.ico|55=...", so other threads never read cfg
int windowsIcon(const WindowsIcon&, const Str& look, int want, Pix&);     // where it came from: 0 nowhere, 1 chosen, 2 the set, 3 Windows
bool iconSetIsStyle(const Str& name);                             // it has a folder icon under Windows' own number, so it can restyle the dock
std::vector<Str> removeIconSets(const std::vector<Str>& names);      // to the Recycle Bin; gives back the ones still there
int iconSetsInUse(const std::vector<Str>& names);                  // how many dock icons have a picture from them

// icons.cpp
extern ComPtr<IWICImagingFactory> wic;
Pix resizePix(const Pix&, int w, int h);
bool loadIconFile(const Str& spec, int want, Pix&);
void linkArrow(Pix&);
int iconCount(const Str& file);
bool loadItemPix(const Item&, const Str& style, bool full, int want, Pix&, bool& missing, bool reach = true);     // reach false: judge by the name, don't touch the network
bool loadThumb(const Str& file, int want, Pix&);     // the small picture Windows keeps of a photo or video
Str netHost(const Str& path);                       // the PC a path is on, "" for this one
bool netUp(const Str& host, DWORD keep, DWORD wait);
Str expand(const Str&);
bool isIconLibrary(const Str&);
bool isPicture(const Str&);

// glass.cpp
struct GlassSpot { int x, y; float light; };         // where on the screen it starts, and how bright what is behind it is (0 to 1), for the glass of Windows 7 and Vista
ComPtr<ID2D1Bitmap> glassFace(ID2D1RenderTarget*, D2D1_RECT_F bar, int edge, bool floating, const Glass&, ID2D1Bitmap* behind, D2D1_RECT_F behindAt, const GlassSpot* = 0);
void glassWindow(ID2D1RenderTarget*, D2D1_RECT_F, float head, const Glass&, float scale, bool seen, GlassSpot);       // a whole fence in the look of Windows
bool glassOfWindows(const Glass&), glassInk(const Glass&, bool heading, UINT32& ink); UINT32 glassSeven(const Glass&, UINT32 behind), greyIn(UINT32 grey, UINT32 accent);
void drawGlass(ID2D1RenderTarget*, D2D1_RECT_F bar, D2D1_RECT_F whole, int edge, bool floating, const Glass&, ID2D1Bitmap* face);
void drawSeparator(ID2D1RenderTarget*, float along, D2D1_RECT_F bar, int edge, const Glass&);
COLORREF glassTint(const Glass&);
Glass glassPreset(int);
struct GlassTheme { int id; const wchar_t* name; int group; };        // group: 0 StormDock, 1 in the style of ObjectDock, 2 of RocketDock and RK Launcher, 3 of Windows itself
extern const GlassTheme glassThemes[]; extern const int glassThemeCount; const int GLASS_LAST = 37;
const wchar_t* glassName(int preset);
void glassPanel(ID2D1RenderTarget*, D2D1_RECT_F, const Glass&, float scale);     // the inside of a fence
float trayReach(const Glass&, float thick);         // how far a tray sticks out past the icons at each end
std::vector<D2D1_POINT_2F> trayShape(D2D1_RECT_F bar, int edge, float grow, float shift);
float shadowReach();

// dock.cpp
extern HWND hMain;
extern HINSTANCE hInst;
extern bool testMode, ownData;        // ownData: started with --data, so its backups stay in there too
extern ComPtr<ID2D1Factory> d2d;
extern ComPtr<IDWriteFactory> dwrite;
struct Screen { HMONITOR h; Str id, name; RECT rc; bool primary; };
std::vector<Screen> screens();
void dockCreate();
void dockDestroy();
void dockLayout();                                  // position, size or items changed
int dockZoom(const DockCfg& d);                     // the zoom percentage, even where only pixels are known yet
enum { ZOOM_MOST = 1600, ZOOM_PX_MOST = 256 };       // the largest percentage and zoomed size an older settings file can hold
void dockReloadIcons();
void dockRedraw(), dockWallpaper();
void dockClosing(int dock, int at, bool separator);          // an icon is being taken out here: let the others slide together
bool dockFrame();                                   // one animation step; false when there is nothing left to animate
void dockWait();                                    // until the screen can take another frame
void dockReveal(bool stay, int dock = 0);          // 0: every dock
void dockItemMenu(int dock, int index, POINT);
void dockTidy();                                    // main loop only: lets go of docks that have been closed
void dockDisplayChanged();
void dockHoldOpen(bool, int dock = 0);              // 0: every dock
void binChanged();
void changed();                                     // save, back up and redraw after any change
void launch(const Item&, bool admin);
void openLocation(const Item&);
bool reachable(const Str& path);                    // background threads only: asks what to do when its PC is offline
void blurPix(Pix&, int radius);
std::vector<Str> dropped(IDataObject*);             // the files or web address being dropped
bool transparencyOn();
ComPtr<IDWriteTextLayout> labelMake(const DockCfg&, const Str&, float scale, float& w, float& h);      // a name as the dock shows it, and its size with the background
void labelDraw(const DockCfg&, ID2D1RenderTarget*, IDWriteTextLayout*, D2D1_RECT_F, float scale);

// ui.cpp
void openSettings(int page, int dock = 0);
void openEditor(UINT itemId);
void openPicker(HWND owner, const Str& current, std::function<void(const Str&)> done);
bool uiMessage(MSG*);
void skinAccentCheck(), skinAccentMoved(), skinAccentStop();        // Windows' accent colour, in accent.h
void uiRefresh();
bool uiOpen();
void uiClose();

// keep.cpp: themes and fences without the dock, and when they wait
extern bool inBack;                                 // in the background: no dock, and no icon by the clock
bool keepArg(const Str&); bool keepAsBefore(); bool keepRunArg(PWSTR* a, int n, int& code);
void keepStart(), keepRunning(), keepExplorer(), keepGuard(), keepNoteShown();
bool keepMessage(UINT, WPARAM);
bool keepHeld(bool fences); Str keepWhy(); bool keepCanRelease(); void keepRelease();
bool keepOffers(); Str keepName(); void keepGo(), keepLeave(), keepExit(HWND);
bool askName(HWND owner, const Str& title, const Str& prompt, Str& value, std::function<Str(const Str&)> wrong = nullptr);      // wrong: what is the matter with a name, or "". What was typed stays

// fences.cpp
void fencesStart();
void fencesStop();
void fencesApply();                                 // the settings changed
void fencesWallpaper();
void fencesDisplay();                               // the screens, their scaling or Explorer changed
bool fencesArg(PWSTR* a, int n, int& code);         // the small helper programs fences use: true when this run was one
void fencesTurn(HWND owner, bool on, bool joined = false);       // joined: part of a change that is already noted for Undo
void fencesMenu(HMENU);
bool fencesCommand(int c);
enum { FC_USE = 60, FC_NEW, FC_FOLDER, FC_HIDE, FC_SETTINGS };
Str fencesStatus();
bool fencesHidden();
void fencesPutBack(HWND owner);                     // Explorer's own icon positions, from a saved list
void fencesSaveIcons(HWND owner);
void fencesImported(HWND owner, const std::vector<Fence>&, bool add);

// skins.cpp: window skins, on other programs' windows
void startApply(); void startStop(); bool startMessage(UINT, WPARAM, LPARAM); int startNow();      // startmenu.cpp
void skinsApply();                                  // the settings changed
void skinsStop();
void skinsTurn(bool on);
void skinsWallpaper();
bool skinsMessage(UINT, WPARAM, LPARAM);            // hMain's messages that are for them
int skinBarTop(HMONITOR, int& windows);             // where the skinned taskbar begins when it is shorter than Windows' own, or 0
bool skinsArg(PWSTR* a, int n, int& code);          // true when this run was the helper
bool desktopPicture(Pix&, POINT& at);               // fences.cpp: the wallpaper at a quarter size. Background threads only
bool encodePng(const Pix&, std::string&, size_t most = 512 << 10);           // setups.cpp

// setups.cpp: saved setups, and the files that carry them to another PC
enum { SP_ICONS = 1, SP_LOOK = 2, SP_DOCK = 4, SP_FENCES = 8, SP_ALL = 15, SP_THEMES = 16 };       // the last: a list of themes, only in exported files
struct SavedSetup { Str name, when, file; int parts = 0; bool imported = false, damaged = false; Config c; };
struct SetupPicture { std::string bytes; const wchar_t* ext = L""; };
struct SetupIconSet { Str name; std::vector<std::pair<Str, int>> files; };        // a file's name in the set, and which picture
struct SetupScreen { Str id; int w = 0, h = 0; bool primary = false; };             // size at 100% scaling
struct SetupFile { Str made, version; std::vector<SavedSetup> v; std::vector<SetupPicture> pics; std::vector<SetupIconSet> sets; std::vector<SetupScreen> screens; };
struct SetupThing { Str name, path; int kind; int state = 0; Str look; };      // something a setup points to. kind: 0 opens, 1 icon picture, 2 icon set, 3 fence's folder, 4 desktop icon, 5 theme. state: 1 found, 2 not found, 3 its PC is offline, 4 on another PC and not looked for. look: the path alone, when path says more
Str setupNow();
void setupTake(Config& to, const Config& from, int parts);       // uses those parts
Config setupKeep(const Config& from, int parts);                 // only those parts, for a file
int setupPartsNow();
std::vector<SavedSetup> setupList(Str& note);
Str setupNameWrong(const Str&);
Str setupFreeName(const Str&);
bool setupWrite(SavedSetup&, Str& err);             // file "" = a new one
bool setupDelete(const SavedSetup&, Str& err);
bool setupUndo(Str& err);                           // the last overwrite, rename or delete
bool setupUndoAvailable();
void setupUse(HWND owner, const SavedSetup&, int parts);
std::vector<SetupThing> setupThings(const SavedSetup&);
void setupLook(std::vector<SetupThing>&, bool reach);        // background threads only
std::vector<Str> setupHosts(const std::vector<SetupThing>&);
bool setupExport(const Str& to, std::vector<SavedSetup>, bool icons, Str& report);       // background threads only
bool setupOpen(const Str& from, SetupFile&, Str& why);      // background threads only
bool setupImport(const SetupFile&, const std::vector<bool>& take, std::vector<SavedSetup>& made, std::vector<OwnTheme>& themes, Str& err);

// importfences.cpp
bool haveStardockFences();
void importStardockFences(HWND owner);

// main.cpp
void darkMenus(bool light = false);
void taskbarIcon(HWND); void taskbarApart(HWND, bool on);                                      // gives a window the logo that shows up on the taskbar, white or black
void trayNote(const Str& title, const Str& text, int page = -1);      // page: the settings page a click on it opens
void dockMenu(POINT, int dock = 0);                 // 0: from the tray icon
bool startsWithWindows();
void setStartWithWindows(bool);
void runImport(HWND owner, Str file);
int ask(HWND owner, const Str& title, const Str& text, std::vector<Str> buttons, bool warn = false);   // index, -1 = closed
void setupsMenu(HMENU); bool setupsCommand(int c);          // in ui.cpp
std::vector<Str> pickFiles(HWND owner, const Str& title, bool folder, bool many, const wchar_t* filter = nullptr);
void addItems(std::vector<Item>, int dock, int at);
Item itemFromPath(const Str&);

// update.cpp
extern const wchar_t* const appVersion;
struct UpdateLook { bool busy = false, bad = false, folder = false; Str status, newer, notes, notesFor; };       // folder: it can't write to its own folder
UpdateLook updateLook();
void updateCheck();
void updateInstall();
bool updateArg(PWSTR* a, int n, int& i);            // takes the command line's update options
void updateStart();
void updateFinish(HANDLE single);

#define WM_APP_TRAY (WM_APP + 1)
#define WM_APP_ICON (WM_APP + 2)
#define WM_APP_BIN (WM_APP + 3)
#define WM_APP_BINSTATE (WM_APP + 4)
#define WM_APP_BAR (WM_APP + 5)
#define WM_APP_SHOW (WM_APP + 6)
#define WM_APP_RUNNING (WM_APP + 7)
#define WM_APP_LIGHT (WM_APP + 9)       // how bright the wallpaper is, for docks of Windows 7's glass
#define WM_APP_SECOND (WM_APP + 8)      // the second backup folder can't be written to
