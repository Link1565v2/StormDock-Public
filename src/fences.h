// Shared by the three fences files only.
#pragma once
#include "common.h"

struct DeskItem { Str path, name; POINT at{}; int kind = 0; bool folder = false, ghost = false; ULONGLONG time = 0; };      // at: where Explorer has it, in screen pixels
struct DeskList { bool ok = false; std::vector<DeskItem> v; int icon = 48; SIZE space{ 76, 97 }; bool grid = true; };
struct FolderList { int id = 0; Str folder; bool ok = false, offline = false, more = false; std::vector<DeskItem> v; ULONG reg = 0; };

enum { WM_F_DESK = WM_APP + 40, WM_F_ICON, WM_F_FOLDER, WM_F_CHANGE, WM_F_TAKEN, WM_F_GUARDGONE, WM_F_DOUBLE, WM_F_MENU, WM_F_SAVED, WM_F_BURY, WM_F_FRONT, WM_F_WALL, WM_F_FOLDERCHANGE = WM_APP + 200 };      // the last is the first of 500, one for each folder

Str lower(Str);
void background(std::function<void()>);             // on another thread, with COM ready

// desktop.cpp: Explorer's desktop. Its icons are hidden while fences are on, never moved.
bool deskWindows(HWND& prog, HWND& def, HWND& list);
void deskRead(HWND to);                             // answers WM_F_DESK with a DeskList
bool deskSaveIcons(const DeskList&, Str& err);      // Explorer's icon positions to a dated file
struct SavedIcons { Str path, when; };
std::vector<SavedIcons> deskSaved();
void deskPutBack(const Str& file, HWND to);         // answers WM_F_SAVED: how many were put back, or -1
void deskTake(HWND to);                             // hides Explorer's icons; answers WM_F_TAKEN once they are
void deskAgain();                                   // Explorer restarted, or showed them again
void deskRelease();
void deskRescue();                                  // left hidden by a StormDock that is no longer running?
void deskGuarded(HWND to);                          // watches the guard; answers WM_F_GUARDGONE
void deskClicks(HWND to, bool on, bool first);      // double-clicks on the bare desktop, watched for only while it is in front
int guardMain(DWORD pid, int serial, bool started);

// fencefiles.cpp: folders, file work asked for by the user, and Windows' own menu
void folderRead(int id, const Str& folder, ULONG oldReg, HWND to);
void folderForget(ULONG reg);
enum { FW_MOVE = 1, FW_COPY, FW_LINK };
void fileWork(int what, std::vector<Str> from, const Str& to, bool wait);
void fileRename(const Str& path, const Str& name);
void fileRecycle(std::vector<Str>);
void fileProperties(const Str&);
enum { MC_RENAME = 1, MC_OUT, MC_FENCE = 1000 };
bool openShellMenu(HWND reply, POINT, const std::vector<Str>& paths, bool desk, bool canTakeOut, const std::vector<std::pair<int, Str>>& fences, bool more);
int menuMain(HWND reply, POINT, bool desk, bool more, HANDLE pipe);
int kindOf(const Str& path, bool folder);
