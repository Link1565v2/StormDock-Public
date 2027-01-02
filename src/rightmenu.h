// Right-click menus for the Start menu and the skinned taskbar: Windows' own choices, with StormDock's in a group of their own below.
#pragma once
#include "common.h"
enum { RM_ITEM, RM_TASK, RM_START };                // something in the shell; a program on the taskbar, open or pinned; the Start button
struct MenuAdd { int id; Str text; int how = 0; };  // one of StormDock's lines. id 1 to 999. how: see MA_
enum { MA_SUB = 1, MA_IN = 2, MA_LINE = 4 };        // opens a list; belongs in the list above it; a line between groups
struct RightMenu {
    int kind = RM_ITEM; Str name, item;             // item: a path, or what the shell calls it
    std::vector<BYTE> id;                           // or its id list
    Str second;                                     // the same folder for everyone who uses this PC
    HWND window = 0, owner = 0, back = 0;           // window: the open one a taskbar button is for. owner: the menu goes when this window does. back: gets the keyboard again when nothing was opened
    bool pinned = false, shift = false, keys = false, up = false;       // keys: asked for with the keyboard. up: opens upwards
    std::vector<MenuAdd> ours; std::function<void(int)> done;        // one of ours, or RM_NOTHING, RM_WINDOWS
};
enum { RM_NOTHING = 0, RM_WINDOWS = -1, RM_POWER = 1000, RM_PIN = 1100, RM_WINX, RM_MORE };         // RM_WINDOWS: one of Windows' choices, already on its way. RM_POWER and up: a way to finish. RM_PIN: wants Windows' own taskbar, to pin there. RM_WINX: wants Windows' own menu
void rightMenu(POINT, RightMenu);                   // comes back at once; done is called later, on the main thread
bool rightMessage(UINT, WPARAM, LPARAM);            // the main window's messages that are for it
bool rightArg(PWSTR* a, int n, int& code);          // true when this run was the menu's helper
DWORD rightPid();                                   // the helper showing a menu now, or 0. Any thread
void rightProgram(HWND, std::function<void(Str key, Str name)>);        // what opens the program a window belongs to; called later, on the main thread
bool startRightMenu(const COPYDATASTRUCT&);         // startmenu.cpp: the skinned taskbar asks for one
