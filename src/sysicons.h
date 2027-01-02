// System Icons: icon packs and icon files from older versions of Windows, and putting them on Windows itself. Kept apart from the dock's own
// icon sets, though one of those can be copied in as a pack. Only settings Windows has for this are used, nearly all for this account alone; no Windows file is ever changed.
#pragma once
#include "iconsets.h"

enum { SG_DESKTOP, SG_PLACES, SG_DRIVES, SG_FILES, SG_TRAY };
enum { SK_DESKTOP, SK_BIN, SK_CLASS, SK_DRIVE, SK_TYPE, SK_FOLDER, SK_TRAY };
struct SysSlot {                // one of Windows' icons that can be changed
    const wchar_t* id, * name; int group, kind;
    const wchar_t* where;       // SK_DESKTOP, SK_CLASS: class numbers; SK_BIN: the value; SK_DRIVE: the kind of drive; SK_TYPE: .ext=the classes that are Windows' own; SK_TRAY: library:its numbers, best first (library+n: only if it has n too)
    int im; const wchar_t* sh;  // its numbers in imageres.dll, and in shell32.dll (the first one found is used)
    const wchar_t* words;       // names an icon file for it may have
};
extern const SysSlot sysSlots[]; extern const int sysSlotCount;

Str sysPackDir(const Str& pack);                        // "" = the folder they are all in, ending in a backslash
std::vector<Str> sysPacks();
struct SysImport { FoundIcons found; bool each = false, own = false; Str name, about, into; };         // into: a pack that is there already, to add to. about: the folder its Icon Pack.txt is in. own: from a dock icon set, checked when it went in
struct SysImported { std::vector<Str> packs, bad; int added = 0, empty = 0, doubled = 0; bool stopped = false, full = false, into = false; std::set<Str> before, fresh; };       // into: added to one that was there. before: what was in it. fresh: what came in, in lower case. doubled: left out, as the same picture file was in it
bool sysImportApart(const FoundIcons&, int& folders);   // is it several packs side by side? folders: how many it would make
SysImported sysImport(const SysImport&, IconWork&);
void sysImportUndo(const SysImported&);
struct SysSetChoice { Str name; std::vector<Str> sets; bool windows = false, had = false; };  // one of the dock's icon sets (or the sets one folder was imported as). windows: it has Windows' own icons
std::vector<SysSetChoice> sysSetChoices();             // had: there is a pack of that name already. Background threads only
SysImported sysImportSet(const SysSetChoice&, IconWork&, const Str& into = L"");
std::vector<Str> sysPacksRemove(const std::vector<Str>&);        // to the Recycle Bin; the ones still there
struct SysAbout { Str name, by, about; };                // from a pack's own Icon Pack.txt, if it has one
SysAbout sysPackAbout(const Str& dir, const wchar_t* file = L"Icon Pack.txt");
bool packOpen(const Str& file, const Str& dir, IconWork&, Str& err); bool packZip(const Str& dir, const Str& to, Str& err);
// What a pack has for each of Windows' icons. A pack keeps its own choices, in "Icon Choices.txt", for when it has more than one picture for the same thing
struct SysChoice { std::vector<Str> from; std::vector<bool> fresh; int use = -1; bool out = false, hand = false; const wchar_t* like = 0; };      // from: every different picture for it, use: the one it gets. out: left out. hand: chosen, not found. like: it has none, and gets this other one's
struct SysCheck { std::vector<SysChoice> rows; int pictures = 0; };
SysCheck sysCheck(const Str& pack, const std::set<Str>& fresh);       // background threads only
bool sysPick(const Str& pack, const Str& id, const Str& what);        // what: a picture (copied in if it's from elsewhere), "-" to leave it out, "" for what StormDock finds
int sysPackUsed(const Str& pack);                       // how many dock icons have a picture from it

struct SysPlan { Str pack; std::map<Str, Str> own; };   // own: by slot, a picture chosen by hand, or "-" for leave it as it is
SysPlan sysPlanLoad(); bool sysPlanSave(const SysPlan&);
struct SysRow { int from = 0; Str spec, now; bool can = true, ours = false; Str why; };         // from: 0 left alone, 1 the pack, 2 chosen by hand. now: what Windows shows. why: it can't be changed
struct SysLook { std::vector<SysRow> rows; int ours = 0, lost = 0; bool folder = false, before = false, first = false, differs = false; Str pack, when, firstWhen; };        // differs: the first record isn't what was there last. lost: put on by StormDock, and something else has changed them since
SysLook sysLook(const SysPlan&);                        // background threads only

struct SysDone { bool ok = false, declined = false; int count = 0; Str err; };        // declined: Windows wasn't given permission for ordinary folders
SysDone sysApply(const SysPlan&, const SysLook&, bool folder, HWND);
SysDone sysApplyOne(const SysPlan&, const Str& id, bool put, HWND);      // only this one, or only this one back; the others stay as they are
enum { SM_BLANK, SM_FILLED, SM_CHOSEN };                // a template with no icons, one with an icon for everything, and only the ones the page has picked
SysDone sysMake(const Str& dir, const SysPlan&, int kind, const Str& name);     // writes a pack into an empty folder
enum { SR_BEFORE, SR_FIRST, SR_WINDOWS, SR_UNINSTALL };
SysDone sysRestore(int which, HWND, bool mayAsk);       // mayAsk: Windows may ask for an administrator, for ordinary folders
bool sysRecover(Str& said);                             // puts right a change that was cut short. True when there was one
bool sysIconsArg(PWSTR* a, int n, int& code);           // true when this run was only for putting icons back
Str sysStateDir();
extern void (*sysStep)(int);                            // for tests: called after each step of a change

bool icoFrom(const Str& file, int idx, std::string& o); // setups.cpp
