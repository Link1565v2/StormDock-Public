// Sounds And Cursors: sets from older versions of Windows, or anyone's own, put on Windows itself. Works the way System Icons does, with the same
// care: only this account's own settings are used, what was there is written down first, and Windows is only pointed at StormDock's own copies.
#pragma once
#include "sysicons.h"

enum { SE_SOUNDS, SE_CURSORS };
struct SenseSlot {
    const wchar_t* id, * name; int kind, group;
    const wchar_t* where;       // sounds: program\event, "" for the one StormDock plays itself. Cursors: the value's name
    const wchar_t* words;       // how a file for it may end, in small letters without spaces
};
extern const SenseSlot senseSlots[]; extern const int senseSlotCount;
extern const wchar_t* const senseGroups[];

Str sensePackDir(int kind, const Str& pack);            // "" = the folder they are all in, ending in a backslash
std::vector<Str> sensePacks(int kind);
struct SenseSet { Str name; std::map<Str, Str> at; };   // at: by slot, the file
std::vector<SenseSet> senseSets(int kind, const Str& pack);         // a pack can hold several, such as Jungle and Utopia in Windows 98. The best to start with comes first

FoundIcons senseScan(int kind, const std::vector<Str>& paths, IconWork&);
struct SenseImport { int kind = 0; FoundIcons found; bool each = false; Str name; };
SysImported senseImport(const SenseImport&, IconWork&);
void senseImportUndo(int kind, const SysImported&);
std::vector<Str> sensePackRemove(int kind, const Str& pack);        // to the Recycle Bin
SysAbout senseAbout(int kind, const Str& dir);

struct SensePlan { Str pack, set; bool rest = false; std::map<Str, Str> own; };         // own: a file, "-" leave it alone, "!" no sound, or Windows' plain cursor. rest: "!" for all the set doesn't have
SensePlan sensePlanLoad(int kind); bool sensePlanSave(int kind, const SensePlan&);
struct SenseRow { int from = 0; Str spec, now; bool can = true, ours = false; Str why; };           // from: 0 left alone, 1 the set, 2 chosen by hand, 3 none. now: the file Windows has for it, "" for none
struct SenseLook { std::vector<SenseRow> rows; int ours = 0, lost = 0; bool before = false, first = false, differs = false; Str pack, set, when, firstWhen; };       // rows: one for each of senseSlots, of either kind
SenseLook senseLook(int kind, const SensePlan&);        // background threads only
SysDone senseApply(int kind, const SensePlan&, const SenseLook&);
SysDone senseApplyOne(int kind, const SensePlan&, const Str& id, bool put);
SysDone senseRestore(int kind, int which);              // SR_BEFORE and so on
bool senseRecover(Str& said);
SysDone senseMake(int kind, const Str& dir, const SensePlan&, int what, const Str& name);           // SM_BLANK and so on
bool sensesArg(PWSTR* a, int n, int& code);
bool sensePlayable(const Str& file); void sensePlay(const Str& file);       // "" stops
void senseSignIn();                                     // plays the sign-in sound, once each time someone signs in
bool cursorPix(const Str& file, int want, Pix&);        // "*id": the plain one built into Windows
void packClear(const Str& dir);                         // packzip.cpp: a folder StormDock made, and all in it
extern void (*senseStep)(int);                          // for tests
