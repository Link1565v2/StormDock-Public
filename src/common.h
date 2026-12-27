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

struct Glass {
    int preset = 0;                 // 0 Windows 7 Aero, 1 My Aero Glass, 2 changed by hand
    COLORREF tint = RGB(0x50, 0x7A, 0x9E);
    bool matchWindows = false;
    int intensity = 44, blur = 50, shine = 50, border = 50, shadow = 50, radius = 4;
    bool classic = false;           // the grey border and shadow of the ObjectDock theme
};

struct Config {
    int edge = ABE_BOTTOM, mode = MODE_AUTOHIDE;
    bool primary = true;            // follow the primary screen, else the one named in monitor
    Str monitor;
    int size = 48, zoom = 80, spread = 25, spacing = 4, sepWidth = 45, gap = 0;
    bool zoomOn = true, locked = false, labels = true, indicators = false, hideFull = true, gpu = true, bounce = true, puff = true;
    int showDelay = 150, hideDelay = 400;
    int updates = 1;                // 0 off, 1 tell me first, 2 install automatically
    Str labelFont;                  // names above the icons; "" = Segoe UI
    int labelSize = 13, labelWeight = 600, labelStretch = 5; bool labelItalic = false, labelBox = true;
    int labelText = 0xFFFFFF, labelBack = 0x1C1A16;     // 0xRRGGBB
    int accent = -1;                // 0xRRGGBB, or -1 for StormDock's own
    Str iconStyle;                  // an imported icon set used for folders, drives and the bin; "" = Windows
    Str backupDir;                  // a second folder for backups, if wanted
    Glass glass;
    std::vector<Item> items;
};

struct Accent { UINT32 accent, ink, logo; };        // as shown on the dark windows: the colour, text on it, the logo's bolt
Accent accentLook(int c);

// config.cpp
extern Config cfg;
extern Str dataDir;
Str toText(const Config&);
bool fromText(const Str&, Config&);                 // false when the text is cut short or not ours
bool readTextFile(const Str&, Str&);
bool loadConfig(Str& note);                         // false = nothing saved yet; note = something to tell the user
bool saveConfig(Str& err);
struct Backup { Str path, when; int items; };
std::vector<Backup> listBackups(size_t most);
bool undoAvailable();
bool undoLast();
void rememberForUndo();
Str backupFolder();
UINT newId();

// importod.cpp
Str findObjectDock();
bool importObjectDock(const Str& file, Config& out, Str& report);
Str importIcons(const std::vector<Str>& paths, const Str& setName);   // copies into the data folder, returns a report
std::vector<Str> iconSets();
Str iconSetDir(const Str& name);

// icons.cpp
extern ComPtr<IWICImagingFactory> wic;
Pix resizePix(const Pix&, int w, int h);
bool loadIconFile(const Str& spec, int want, Pix&);
int iconCount(const Str& file);
bool loadItemPix(const Item&, const Str& style, bool full, int want, Pix&, bool& missing, bool reach = true);     // reach false: judge by the name, don't touch the network
Str netHost(const Str& path);                       // the PC a path is on, "" for this one
bool netUp(const Str& host, DWORD keep, DWORD wait);
Str expand(const Str&);
bool isIconLibrary(const Str&);
bool isPicture(const Str&);

// glass.cpp
ComPtr<ID2D1Bitmap> glassFace(ID2D1RenderTarget*, D2D1_RECT_F bar, int edge, bool floating, const Glass&, ID2D1Bitmap* behind, D2D1_RECT_F behindAt);
void drawGlass(ID2D1RenderTarget*, D2D1_RECT_F bar, D2D1_RECT_F whole, int edge, bool floating, const Glass&, ID2D1Bitmap* face);
void drawSeparator(ID2D1RenderTarget*, float along, D2D1_RECT_F bar, int edge, const Glass&);
COLORREF glassTint(const Glass&);
Glass glassPreset(int);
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
void dockReloadIcons();
void dockRedraw();
void dockClosing(int at, bool separator);          // an icon is being taken out here: let the others slide together
bool dockFrame();                                   // one animation step; false when there is nothing left to animate
void dockWait();                                    // until the screen can take another frame
void dockReveal(bool stay);
void dockItemMenu(int index, POINT);
void dockDisplayChanged();
void dockHoldOpen(bool);
void binChanged();
void changed();                                     // save, back up and redraw after any change
void launch(const Item&, bool admin);
void openLocation(const Item&);
bool transparencyOn();
ComPtr<IDWriteTextLayout> labelMake(const Str&, float scale, float& w, float& h);      // a name as the dock shows it, and its size with the background
void labelDraw(ID2D1RenderTarget*, IDWriteTextLayout*, D2D1_RECT_F, float scale);

// ui.cpp
void openSettings(int page);
void openEditor(UINT itemId);
void openPicker(HWND owner, const Str& current, std::function<void(const Str&)> done);
bool uiMessage(MSG*);
void uiRefresh();
bool uiOpen();
bool askName(HWND owner, const Str& title, const Str& prompt, Str& value);

// main.cpp
void trayNote(const Str& title, const Str& text, int page = -1);      // page: the settings page a click on it opens
void dockMenu(POINT);
bool startsWithWindows();
void setStartWithWindows(bool);
void runImport(HWND owner, Str file);
int ask(HWND owner, const Str& title, const Str& text, std::vector<Str> buttons, bool warn = false);   // index, -1 = closed
std::vector<Str> pickFiles(HWND owner, const Str& title, bool folder, bool many, const wchar_t* filter = nullptr);
void addItems(std::vector<Item>, int at);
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
#define WM_APP_SECOND (WM_APP + 8)      // the second backup folder can't be written to
