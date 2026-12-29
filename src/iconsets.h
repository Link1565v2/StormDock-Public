// Icon sets: bringing icons in, where each came from, and finding ones that are there twice. Everything slow in here is for background threads.
#pragma once
#include "common.h"
#include <atomic>
#include <mutex>
#include <set>

struct IconWork {               // how far it has got, for the window to show, and the way to stop it
    std::atomic<int> done{ 0 }, total{ 0 }, stage{ 0 }; std::atomic<bool> stop{ false }; BOOL halt = FALSE; std::mutex lock; Str now;
    void at(const Str& s) { std::lock_guard<std::mutex> l(lock); now = s; } Str where() { std::lock_guard<std::mutex> l(lock); return now; } void cancel() { stop = true; halt = TRUE; }
};
struct SetInfo { Str group, label, from; bool loose = false; };         // kept in a file inside the set. group: the folder it was imported with; loose: the icons that were directly in that folder
struct SetRow { Str name, group, label; bool loose = false, style = false; };
SetInfo iconSetInfo(const Str& set);
std::vector<SetRow> iconSetRows();                      // in the order to show them: sets by themselves first, then each imported folder, its own icons before its subfolders

struct FoundFolder { Str path, rel; std::vector<Str> files; };          // rel "" = the chosen folder itself
struct FoundIcons { Str root; std::vector<FoundFolder> dirs; int files = 0, unread = 0; };
FoundIcons iconScan(const std::vector<Str>& paths, IconWork&);

struct IconImport { FoundIcons found; bool each = false, doubles = false; Str name; };          // each: a set for every folder; doubles: keep them too
struct IconImported {
    int added = 0, empty = 0, doubled = 0; bool stopped = false, full = false; Str show;         // doubled: kept twice because a set for Windows' own icons needs them. show: the set to look at first
    std::vector<Str> made, madeSets, badFiles; std::vector<std::pair<Str, Str>> skipped; std::vector<std::pair<Str, SetInfo>> oldInfo;         // the file, and the copy that was already here
};
IconImported iconImport(const IconImport&, IconWork&);
void iconImportUndo(const IconImported&, IconWork&);
Str packTemp(); void packTempDone(const Str& dir);      // packzip.cpp: a folder in Temp for one job
struct IconsCut { std::vector<Str> made; int bad = 0; bool full = false; };
IconsCut iconsCut(const Str& file, const std::function<Str(int at, const Str& id)>& where, IconWork&);         // the icons in a .dll or .exe as .ico files, for when the file itself isn't to be kept. where: the path for each
Str iconCutName(const Str& lib, int at, const Str& id);  // "shell32.dll 005 (ID 5).ico"
Str iconLibReal(const Str& file);                       // imageres.dll or shell32.dll if it's a copy of that, whatever it has been renamed to
Str iconKeepIcon(const Str& lib, int idx, const Str& set);       // one icon out of a .dll or .exe. idx: below 0 its own number, else its place
Str iconKeepOne(const Str& file, const Str& set);       // copies one file in, unless it's here already; the copy's path, or "" if it couldn't be

struct IconUse { std::set<Str> files, sets; };          // lower case paths and set names that something uses
struct DoubleCopy { Str set, path; bool used = false; int held = 0; };          // held: 1 a set for Windows' own icons needs it under this name, 2 a folder's own icon
struct DoubleGroup { std::vector<DoubleCopy> v; int keep = 0; bool on = true; };
struct DoubleSet { Str gone, kept; std::vector<std::pair<Str, Str>> files; bool on = true; };     // a set for Windows' own icons that another one has all of
struct IconDoubles { std::vector<DoubleSet> sets; std::vector<DoubleGroup> groups; int files = 0, held = 0; bool stopped = false; };
IconDoubles iconFindDoubles(const IconUse&, const Str& style, IconWork&);
struct IconMoves { std::map<Str, Str> files, sets; };   // from (lower case) to
IconUse iconUse(const Config&, const std::vector<SavedSetup>&);
IconMoves iconCheckMoves(const IconDoubles&, IconWork&);                 // compares each pair once more, byte for byte
bool iconMovesKeep(const IconMoves&);                   // written down first, so old backups and Undo still find their icons
bool iconsFollow(Config&, const IconMoves* now = 0);    // points it at the kept copies. Without now: the ones written down, for icons that aren't there any more
int iconDiscard(const IconMoves&, IconWork&);           // to the Recycle Bin; how many went
Str iconLibOf(const Str& dir, bool imageres);           // the copy of imageres.dll or shell32.dll in a set, whatever it has been renamed to
