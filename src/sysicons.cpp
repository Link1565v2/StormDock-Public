// How it keeps the way back safe:
// - Everything it needs for that is in %LOCALAPPDATA%\StormDock Windows Icons, whatever settings folder StormDock was started with, as Windows
//   has one set of icons for the account. The first record there ("First.txt") is written once and never again.
// - "Before.txt" says what was there before StormDock's icons, value by value, including the ones that weren't there at all.
// - Documents, Downloads and the like have their icon in a desktop.ini in the folder; it is treated the same way, one value at a time.
// - "Unfinished.txt" is on disk while a change is being made, and says how things must be if it's cut short. The next start sees to that.
// - Windows is only ever pointed at copies StormDock made in "In Use", so removing a pack or its original takes nothing away.
// - The .reg files put things back without StormDock.
#include "sysicons.h"
#include "valkeep.h"
#include <aclapi.h>
#include <sddl.h>

void (*sysStep)(int) = 0;
Str lower(Str);
static bool byName(const Str& a, const Str& b) { int c = StrCmpLogicalW(a.c_str(), b.c_str()); return c ? c < 0 : a < b; }

const SysSlot sysSlots[] = {
    { L"pc", L"This PC", SG_DESKTOP, SK_DESKTOP, L"{20D04FE0-3AEA-1069-A2D8-08002B30309D}", 109, L"16", L"computer|pc" },
    { L"user", L"Your User Folder", SG_DESKTOP, SK_DESKTOP, L"{59031A47-3F72-44A7-89C5-5595FE6B30EE}", 123, L"", L"user|user files|user folder|users files|profile|user profile" },
    { L"network", L"Network", SG_DESKTOP, SK_DESKTOP, L"{F02C1A0D-BE21-4350-88B0-7367FC96EF3C}", 25, L"18", L"network|network places|network neighborhood|network neighbourhood" },
    { L"control", L"Control Panel", SG_DESKTOP, SK_CLASS, L"{5399E694-6CE5-4D6C-8FCE-1D8870FDCBA0};{26EE0668-A00A-44D7-9371-BEB064C98683}", 27, L"137;36", L"control panel" },
    { L"bin-empty", L"Recycle Bin (Empty)", SG_DESKTOP, SK_BIN, L"empty", 55, L"32", L"recycle bin empty|recycler empty|bin empty|trash empty|recycle empty|trash can empty|recycle bin|recycler|trash|bin" },
    { L"bin-full", L"Recycle Bin (Full)", SG_DESKTOP, SK_BIN, L"full", 54, L"33", L"recycle bin full|recycler full|bin full|trash full|recycle full|trash can full" },
    { L"folder", L"Ordinary Folders", SG_PLACES, SK_FOLDER, L"", 3, L"4", L"folder|folder closed|generic folder|directory|yellow folder" },
    { L"desktop", L"Desktop", SG_PLACES, SK_CLASS, L"Folder:Desktop;{B4BFCC3A-DB2C-424C-B029-7FE99A87C641}", 183, L"35", L"desktop|desktop folder" },
    { L"documents", L"Documents", SG_PLACES, SK_CLASS, L"Folder:Documents;{d3162b92-9365-467a-956b-92703aca08af}", 112, L"235", L"documents|documents folder|folder documents" },
    { L"downloads", L"Downloads", SG_PLACES, SK_CLASS, L"Folder:Downloads;{088e3905-0323-4b02-9826-5d99428e115f}", 184, L"", L"downloads|downloads folder|download|download folder" },
    { L"music", L"Music", SG_PLACES, SK_CLASS, L"Folder:Music;{3dfdf296-dbec-4fb4-81d1-6a3438bcf4de}", 108, L"237", L"music|music folder" },
    { L"pictures", L"Pictures", SG_PLACES, SK_CLASS, L"Folder:Pictures;{24ad3ad4-a569-4530-98e1-ab02f9417aa8}", 113, L"236", L"pictures|pictures folder|photos|photos folder" },
    { L"videos", L"Videos", SG_PLACES, SK_CLASS, L"Folder:Videos;{f86fa3ab-70d2-4fc7-9c99-fcbf05467f3a}", 189, L"238", L"videos|videos folder|movies|movies folder|video folder" },
    { L"libraries", L"Libraries", SG_PLACES, SK_CLASS, L"{031E4825-7B94-4DC3-B131-E946B44C8DD5}", 1023, L"", L"libraries|library" },
    { L"home", L"Home In File Explorer", SG_PLACES, SK_CLASS, L"{F874310E-B6B7-47DC-BC84-B9E6B38F5903}", 0, L"51380", L"home|quick access|favorites|favourites" },
    { L"gallery", L"Gallery In File Explorer", SG_PLACES, SK_CLASS, L"{E88865EA-0E1C-4E20-9AA6-EDCD0212C87C}", 0, L"51586", L"gallery" },
    { L"drive-windows", L"Windows Drive", SG_DRIVES, SK_DRIVE, L"windows", 36, L"9", L"windows drive|system drive|os drive|c drive" },
    { L"drive-other", L"Other Drives", SG_DRIVES, SK_DRIVE, L"other", 32, L"9", L"drive|hard drive|hard disk|hdd|local disk|local drive|disk|harddrive" },
    { L"drive-usb", L"USB Drive", SG_DRIVES, SK_DRIVE, L"usb", 35, L"8", L"usb|usb drive|removable|removable drive|removable disk|flash drive|pen drive" },
    { L"drive-cd", L"CD Or DVD Drive", SG_DRIVES, SK_DRIVE, L"cd", 30, L"12", L"cd|dvd|cd drive|dvd drive|cdrom|cd rom|dvd rom|optical drive|cd dvd|cd dvd drive|cdrom drive" },
    { L"drive-network", L"Network Drive", SG_DRIVES, SK_DRIVE, L"network", 33, L"10", L"network drive|mapped drive|net drive" },
    { L"unknown", L"Unknown File", SG_FILES, SK_TYPE, L"=Unknown", 2, L"1", L"unknown|unknown file|file|blank file|generic file|default file" },
    { L"text", L"Text Document", SG_FILES, SK_TYPE, L".txt=txtfile,txtfilelegacy;.log=txtfile,txtfilelegacy", 102, L"152", L"text|text file|txt|text document|notepad document" },
    { L"ini", L"Settings File (.ini)", SG_FILES, SK_TYPE, L".ini=inifile;.inf=inffile", 69, L"151", L"ini|ini file|settings file|configuration|configuration file|config file" },
    { L"batch", L"Batch File", SG_FILES, SK_TYPE, L".bat=batfile;.cmd=cmdfile", 68, L"153", L"batch|batch file|bat|bat file|cmd file" },
    { L"dll", L"System File (.dll)", SG_FILES, SK_TYPE, L".dll=dllfile;.sys=sysfile", 67, L"154", L"dll|dll file|system file|sys file" },
    { L"registry", L"Registry File", SG_FILES, SK_TYPE, L".reg=regfile", 0, L"", L"registry|registry file|reg|reg file" },
    { L"zip", L"Zip File", SG_FILES, SK_TYPE, L".zip=CompressedFolder", 0, L"", L"zip|zip file|zip folder|zipped folder|compressed folder|archive" },
    { L"cab", L"Cabinet File", SG_FILES, SK_TYPE, L".cab=CABFolder", 0, L"", L"cab|cab file|cabinet|cabinet file" },
    { L"font", L"Font", SG_FILES, SK_TYPE, L".ttf=ttffile;.ttc=ttcfile;.otf=otffile;.fon=fonfile", 0, L"155", L"font|font file|ttf|truetype font" },
    { L"installer", L"Installer (.msi)", SG_FILES, SK_TYPE, L".msi=Msi.Package", 0, L"", L"installer|msi|msi file|setup|windows installer" },
    { L"help", L"Help File", SG_FILES, SK_TYPE, L".chm=chm.file", 0, L"", L"help|help file|chm|chm file" },
    { L"script", L"Script (.vbs, .js)", SG_FILES, SK_TYPE, L".vbs=VBSFile;.vbe=VBEFile;.js=JSFile;.jse=JSEFile;.wsf=WSFFile", 0, L"", L"script|script file|vbs|js|vbs file|js file" },
    { L"theme", L"Windows Theme", SG_FILES, SK_TYPE, L".theme=themefile;.themepack=themepackfile;.deskthemepack=desktopthemepackfile", 0, L"", L"theme|theme file" },
    { L"disc-image", L"Disc Image (.iso)", SG_FILES, SK_TYPE, L".iso=Windows.IsoFile;.img=Windows.IsoFile", 5205, L"", L"iso|iso file|disc image|disk image" },
    { L"picture", L"Picture File", SG_FILES, SK_TYPE, L".jpg=jpegfile;.jpeg=jpegfile;.png=pngfile;.gif=giffile;.bmp=Paint.Picture", 72, L"", L"picture|picture file|image|image file|jpg|jpeg|png|bmp|photo" },
    { L"sound", L"Music File", SG_FILES, SK_TYPE, L".mp3=WMP11.AssocFile.MP3;.wav=WMP11.AssocFile.WAV;.wma=WMP11.AssocFile.WMA", 0, L"", L"mp3|audio|audio file|music file|song|sound|sound file|wav" },
    { L"video", L"Video File", SG_FILES, SK_TYPE, L".mp4=WMP11.AssocFile.MP4;.avi=WMP11.AssocFile.AVI;.wmv=WMP11.AssocFile.WMV", 0, L"", L"mp4|avi|video|video file|movie|movie file" },
    { L"web", L"Web Page", SG_FILES, SK_TYPE, L".htm=htmlfile;.html=htmlfile", 0, L"", L"html|htm|web page|webpage|html file" },
    // Beside the clock. Windows has no setting for these; StormDock's skinned taskbar is what shows them
    { L"network-wired", L"Network Connected", SG_TRAY, SK_TRAY, L"pnidui:3048;netshell:193,190;glyph:E839", 0, L"", L"network connected|ethernet|wired|wired network|lan" },
    { L"network-limited", L"Network, No Internet", SG_TRAY, SK_TRAY, L"pnidui:3054,3051;netshell:196;glyph:EB56", 0, L"", L"no internet|network limited|network no internet|ethernet no internet|limited" },
    { L"network-none", L"No Network", SG_TRAY, SK_TRAY, L"pnidui:3020;netshell:195;glyph:EB55", 0, L"", L"network disconnected|network not connected|disconnected|no network|offline" },
    { L"wifi-1", L"Wi-Fi 1 Bar", SG_TRAY, SK_TRAY, L"pnidui:3022;netshell:2611;xpsp2res:2011;glyph:E872", 0, L"", L"" },
    { L"wifi-2", L"Wi-Fi 2 Bars", SG_TRAY, SK_TRAY, L"pnidui:3023;netshell:2612;xpsp2res:2012;glyph:E873", 0, L"", L"" },
    { L"wifi-3", L"Wi-Fi 3 Bars", SG_TRAY, SK_TRAY, L"pnidui:3024;netshell:2613;xpsp2res:2013;glyph:E874", 0, L"", L"" },
    { L"wifi-4", L"Wi-Fi 4 Bars", SG_TRAY, SK_TRAY, L"pnidui:3025;netshell:2614;xpsp2res:2014;glyph:E701", 0, L"", L"" },
    { L"wifi-5", L"Wi-Fi Full", SG_TRAY, SK_TRAY, L"pnidui:3026,3025;netshell:2615;xpsp2res:2015;glyph:E701", 0, L"", L"wifi|wi fi|wifi full|wireless|wireless full" },
    { L"wifi-limited", L"Wi-Fi, No Internet", SG_TRAY, SK_TRAY, L"pnidui:3032,3031;xpsp2res:1018;glyph:EB63", 0, L"", L"wifi no internet|wi fi no internet|wifi limited|wireless limited" },
    { L"airplane", L"Aeroplane Mode", SG_TRAY, SK_TRAY, L"pnidui:3300;glyph:E709", 0, L"", L"airplane|aeroplane|airplane mode|aeroplane mode|flight mode" },
    { L"volume-mute", L"Volume Muted", SG_TRAY, SK_TRAY, L"sndvolsso:120;sndvol32:303;stobject:231;systray:221;glyph:E74F", 0, L"", L"mute|muted|volume mute|volume muted|speaker mute|sound off" },
    { L"volume-0", L"Volume At Zero", SG_TRAY, SK_TRAY, L"sndvolsso:121;sndvol32:304;stobject:230;systray:220;glyph:E992", 0, L"", L"volume zero|volume empty|volume off" },
    { L"volume-1", L"Volume Low", SG_TRAY, SK_TRAY, L"sndvolsso:122;sndvol32:304;stobject:230;systray:220;glyph:E993", 0, L"", L"volume low|speaker low" },
    { L"volume-2", L"Volume Medium", SG_TRAY, SK_TRAY, L"sndvolsso:123;sndvol32:304;stobject:230;systray:220;glyph:E994", 0, L"", L"volume medium|volume mid|volume half" },
    { L"volume-3", L"Volume High", SG_TRAY, SK_TRAY, L"sndvolsso:124;sndvol32:304;stobject:230;systray:220;glyph:E995", 0, L"", L"volume|volume high|volume full|speaker|sound" },
    { L"battery-1", L"Battery Empty", SG_TRAY, SK_TRAY, L"systray+204:202;systray+306:302;glyph:EBA0", 0, L"", L"battery empty|battery critical" },
    { L"battery-2", L"Battery Low", SG_TRAY, SK_TRAY, L"systray+204:202;systray+306:302;glyph:EBA3", 0, L"", L"battery low" },
    { L"battery-3", L"Battery Half", SG_TRAY, SK_TRAY, L"systray+204:201;systray+306:301;glyph:EBA5", 0, L"", L"battery half|battery medium" },
    { L"battery-4", L"Battery High", SG_TRAY, SK_TRAY, L"systray+204:200;systray+306:300;glyph:EBA8", 0, L"", L"battery high" },
    { L"battery-5", L"Battery Full", SG_TRAY, SK_TRAY, L"systray+204:200;systray+306:300;glyph:EBAA", 0, L"", L"battery|battery full" },
    { L"battery-charging", L"Battery Charging", SG_TRAY, SK_TRAY, L"systray+204:204;systray+306:306;stobject:200;glyph:EBB0", 0, L"", L"battery charging|charging|plugged in|power|ac power" },
};
const int sysSlotCount = _countof(sysSlots);

// ---- packs ----
static const wchar_t* const PLAN = L"Choices.txt";
Str sysPackDir(const Str& pack) { return dataDir + L"\\System Icons\\" + pack; }
std::vector<Str> sysPacks() {
    std::vector<Str> v; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((sysPackDir(L"") + L"*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return v;
    do if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && f.cFileName[0] != L'.') v.push_back(f.cFileName); while (FindNextFile(h, &f)); FindClose(h); std::sort(v.begin(), v.end(), byName); return v;
}
static Str tidy(Str s) { for (auto& c : s) if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) c = L'-'; if (s.size() > 80) s.resize(80); while (!s.empty() && (s.back() == L' ' || s.back() == L'.')) s.pop_back(); while (!s.empty() && (s[0] == L' ' || s[0] == L'.')) s.erase(0, 1); if (s.empty()) return L"Icon Pack"; Str b = lower(s.substr(0, s.find(L'.'))); if (b == L"con" || b == L"prn" || b == L"aux" || b == L"nul" || b.size() == 4 && iswdigit(b[3]) && (!b.compare(0, 3, L"com") || !b.compare(0, 3, L"lpt"))) return L"_" + s; return s; }
static Str topOf(const Str& rel) { return rel.substr(0, rel.find(L'\\')); }
bool sysImportApart(const FoundIcons& f, int& folders) {
    std::set<Str> tops, whole; for (auto& d : f.dirs) { if (d.files.empty()) continue; Str t = lower(topOf(d.rel)); tops.insert(t); for (auto& p : d.files) if (isIconLibrary(p) && (has(leaf(p), L"shell32") || has(leaf(p), L"imageres"))) whole.insert(t); }
    folders = (int)tops.size(); return whole.size() > 1;
}
// Windows keeps its battery pictures as strips of little squares in batmeter.dll, not as icons, so they're cut out when a pack is added
static bool cutBattery(const Str& dll, const Str& dir) {
    HMODULE m = LoadLibraryEx(dll.c_str(), 0, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE); if (!m) return false; struct Strip { int side = 0, n = 0; bool across = false; std::vector<UINT32> px; }; std::vector<Strip> v; int row = 0; bool made = false;
    for (int first : { 353, 303, 301 }) { for (int id = first; id < first + 4; id++) { if (first == 301 && id > 301) break; for (int r : { id, first == 301 ? 300 : 0 }) { HBITMAP b = r ? (HBITMAP)LoadImage(m, MAKEINTRESOURCE(r), IMAGE_BITMAP, 0, 0, LR_CREATEDIBSECTION) : 0; if (!b) continue; DIBSECTION d{}; GetObject(b, sizeof d, &d); int w = d.dsBm.bmWidth, h = abs(d.dsBm.bmHeight); Strip s; s.across = w > h; s.side = std::min(w, h); s.n = s.side ? std::max(w, h) / s.side : 0;
        if (s.side >= 16 && s.side <= 64 && s.n >= 10 && s.n <= 100) { BITMAPINFO i{}; i.bmiHeader = { sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB }; std::vector<UINT32> all((size_t)w * h); HDC c = GetDC(0); if (GetDIBits(c, b, 0, h, all.data(), &i, DIB_RGB_COLORS) == h) { if (d.dsBm.bmBitsPixel < 32) { UINT32 clear = all[0] & 0xFFFFFF; for (auto& q : all) q = (q & 0xFFFFFF) == clear ? 0 : q | 0xFF000000; }       // an old one's corner colour is its see-through one, and Windows 8's biggest strip has a solid grey background, so it's left out
            bool solid = std::all_of(all.begin(), all.end(), [](UINT32 q) { return q >> 24 == 255; }); if (!solid) { s.px.resize((size_t)s.side * s.side * s.n); for (int k = 0; k < s.n; k++) for (int y = 0; y < s.side; y++) for (int x = 0; x < s.side; x++) s.px[((size_t)k * s.side + y) * s.side + x] = s.across ? all[(size_t)y * w + k * s.side + x] : all[((size_t)k * s.side + y) * w + x]; v.push_back(std::move(s)); } } ReleaseDC(0, c); } DeleteObject(b); } } if (!v.empty()) { row = first; break; } }
    FreeLibrary(m); static const int NEW[] = { 1, 3, 5, 7, 9, 10, 38 }, OLD[] = { 1, 2, 3, 9 }; std::vector<int> want(NEW, NEW + 7); if (row == 301) want.assign(OLD, OLD + 4);
    for (int k : want) { std::string head, body; WORD n = 0; for (auto& s : v) n += k <= s.n; if (!n) continue; head.assign("\0\0\1\0", 4); head.append((char*)&n, 2);
        for (auto& s : v) { if (k > s.n) continue; int mask = (s.side + 31) / 32 * 4; BITMAPINFOHEADER b{ sizeof b, s.side, s.side * 2, 1, 32 }; BYTE e[16]{ (BYTE)s.side, (BYTE)s.side }; e[4] = 1; e[6] = 32; *(DWORD*)(e + 8) = (DWORD)(sizeof b + s.side * s.side * 4 + mask * s.side); *(DWORD*)(e + 12) = (DWORD)(6 + n * 16 + body.size()); head.append((char*)e, 16); body.append((char*)&b, sizeof b);
            const UINT32* at = &s.px[(size_t)(k - 1) * s.side * s.side]; for (int y = s.side; y--;) body.append((const char*)(at + (size_t)y * s.side), (size_t)s.side * 4); std::string bits((size_t)mask * s.side, 0); for (int y = 0; y < s.side; y++) for (int x = 0; x < s.side; x++) if (!(at[(size_t)(s.side - 1 - y) * s.side + x] >> 24)) bits[(size_t)y * mask + x / 8] |= 0x80 >> x % 8; body += bits; }
        wchar_t name[60]; swprintf_s(name, L"\\batmeter tray %02d (row %d).ico", k, row); Str to = dir + name; if (PathFileExists(to.c_str()) || putFile(to, head + body)) made = true; }
    return made;
}
static std::set<Str> listPack(const Str& pack) { std::set<Str> v; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((sysPackDir(pack) + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return v; do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) v.insert(lower(f.cFileName)); while (FindNextFile(h, &f)); FindClose(h); return v; }
static std::vector<Str> ownOnes(const Str& pack); static void settleAdded(const Str& pack, const std::vector<Str>& was, SysImported&, IconWork&);
SysImported sysImport(const SysImport& in, IconWork& w) {
    SysImported r; w.done = 0; w.total = in.found.files; std::map<Str, Str> packs; std::map<Str, std::set<Str>> names, real; std::map<Str, std::set<Str>> bases;
    auto plain = [](const Str& f) { Str n = lower(leaf(f)); if (n.size() > 4 && !n.compare(n.size() - 4, 4, L".mun")) n.resize(n.size() - 4); return n; }; for (auto& d : in.found.dirs) for (auto& f : d.files) if (isIconLibrary(f)) { Str n = plain(f); if ((n == L"imageres.dll" || n == L"shell32.dll") && iconCount(f) > 0) real[in.each ? lower(topOf(d.rel)) : Str()].insert(n); }
    std::vector<Str> was; if (!in.into.empty()) {        // everything that's there keeps its name, and what comes in goes beside it
        r.into = true; packs[L""] = in.into; r.packs.push_back(in.into); r.before = listPack(in.into); names[in.into] = r.before; for (auto& n : r.before) { size_t q = n.find(L" (id "); if (isIconLibrary(n)) bases[in.into].insert(n); if (q == Str::npos) continue; Str b = n.substr(0, q); while (!b.empty() && iswdigit(b.back())) b.pop_back(); while (!b.empty() && b.back() == L' ') b.pop_back(); bases[in.into].insert(b); } was = ownOnes(in.into);
    }
    for (auto& d : in.found.dirs) for (auto& f : d.files) {
        if (w.stop || r.full) { r.stopped = true; return r; } w.at((d.rel.empty() ? Str() : d.rel + L"\\") + leaf(f)); Str top = in.each ? topOf(d.rel) : Str(), rest = !in.each ? d.rel : d.rel.size() > top.size() ? d.rel.substr(top.size() + 1) : Str(); Pix p; bool cells = isIconLibrary(f) && !_wcsnicmp(leaf(f).c_str(), L"batmeter.dll", 12);
        if (isIconLibrary(f) && !cells ? iconCount(f) == 0 : false) { r.empty++; w.done++; continue; } if (!in.own && isPicture(f) && !loadIconFile(f, 32, p)) { r.bad.push_back(f); w.done++; continue; }
        auto& pack = packs[lower(top)]; if (pack.empty()) { Str want = tidy(top.empty() ? in.name : top); pack = want; for (int n = 2; PathFileExists(sysPackDir(pack).c_str()); n++) pack = want + L" (" + num(n) + L")"; SHCreateDirectoryEx(0, sysPackDir(pack).c_str(), 0); r.packs.push_back(pack); }
        if (cells) { cutBattery(f, sysPackDir(pack)) ? r.added++ : r.empty++; w.done++; continue; }
        auto& have = names[pack]; if (isIconLibrary(f)) {        // only its icons are kept, never the file: "shell32.dll 005 (ID 5).ico"
            Str n = leaf(f), as = iconLibReal(f); if (n.size() > 4 && same(n.substr(n.size() - 4), L".mun")) n.resize(n.size() - 4); auto& rl = real[lower(top)]; if (!as.empty() && !same(n, as) && rl.insert(as).second) n = as; auto& used = bases[pack]; if (used.count(lower(n)) && !rest.empty()) { n = rest + L" - " + n; for (auto& c : n) if (c == L'\\') c = L'-'; } if (n.size() > 100) n = n.substr(0, 60) + L"~" + n.substr(n.size() - 38); Str b = n; for (int k = 2; used.count(lower(n)); k++) n = L"(" + num(k) + L") " + b; used.insert(lower(n));
            IconsCut c = iconsCut(f, [&](int at, const Str& id) { Str x = iconCutName(n, at, id); for (int k = 2; !have.insert(lower(x)).second; k++) x = iconCutName(n, at, id + L" " + num(k)); return sysPackDir(pack) + L"\\" + x; }, w); r.added += (int)c.made.size(); if (c.bad) r.bad.push_back(f); r.full |= c.full; if (w.stop) { r.stopped = true; return r; } w.done++; continue;
        } Str n = leaf(f); if (have.count(lower(n)) && !rest.empty()) { n = rest + L" - " + n; for (auto& c : n) if (c == L'\\') c = L'-'; } Str e = PathFindExtension(n.c_str()), b = n.substr(0, n.size() - e.size()); if (b.size() > 120) b.resize(120); n = b + e; for (int k = 2; have.count(lower(n)); k++) n = b + L" (" + num(k) + L")" + e; have.insert(lower(n));
        Str to = sysPackDir(pack) + L"\\" + n; if (in.own && CreateHardLink(to.c_str(), f.c_str(), 0)) r.added++; else if (!CopyFileEx(f.c_str(), to.c_str(), 0, 0, &w.halt, COPY_FILE_FAIL_IF_EXISTS)) { DWORD x = GetLastError(); if (w.stop) { r.stopped = true; return r; } if (x == ERROR_DISK_FULL || x == ERROR_HANDLE_DISK_FULL) r.full = true; else r.bad.push_back(f); } else { SetFileAttributes(to.c_str(), FILE_ATTRIBUTE_NORMAL); r.added++; } w.done++;
    }
    if (r.into) { if (!r.full) settleAdded(in.into, was, r, w); r.stopped = r.full || w.stop; return r; }
    if (r.packs.size() == 1 && r.added) { SysAbout a = sysPackAbout(in.about); if (!a.name.empty()) writeSafe(sysPackDir(r.packs[0]) + L"\\Icon Pack.txt", L"[Icon Pack]\r\nName=" + a.name + L"\r\nMade By=" + a.by + L"\r\nAbout=" + a.about + L"\r\n"); }
    r.stopped = r.full; for (auto& p : r.packs) RemoveDirectory(sysPackDir(p).c_str()); r.packs.erase(std::remove_if(r.packs.begin(), r.packs.end(), [](const Str& p) { return !PathIsDirectory(sysPackDir(p).c_str()); }), r.packs.end()); return r;       // (only empty ones go)
}
// The dock's icon sets can be used here too, as most people add a version of Windows there first. Sets that came in together from one folder go as one
// pack, unless more than one of them has Windows' own icons (such as XP in one folder and Windows 7 in the next).
std::vector<SysSetChoice> sysSetChoices() {
    std::vector<SetRow> rows = iconSetRows(); std::map<Str, int> styles; for (auto& r : rows) if (!r.group.empty()) styles[lower(r.group)] += r.style;
    std::vector<SysSetChoice> v; std::map<Str, size_t> at;
    for (auto& r : rows) {
        bool together = !r.group.empty() && styles[lower(r.group)] <= 1; Str name = together ? r.group : r.name; auto i = at.find(lower(name)); if (!together || i == at.end()) { at[lower(name)] = v.size(); v.push_back({ name }); i = at.find(lower(name)); }
        SysSetChoice& c = v[i->second]; if (r.style) c.sets.insert(c.sets.begin(), r.name), c.windows = true; else c.sets.push_back(r.name);       // the one with Windows' icons goes first, so its files keep their names
    }
    for (auto& c : v) c.had = PathFileExists(sysPackDir(tidy(c.name)).c_str()) != 0; return v;
}
SysImported sysImportSet(const SysSetChoice& c, IconWork& w, const Str& into) {
    SysImport in; in.into = into; in.name = c.name; in.own = true;         // not through iconScan, which leaves StormDock's own copies alone. Its files get a second name rather than a copy:
    // at once, and no room taken. No picture is ever changed where it lies
    for (auto& s : c.sets) {
        FoundFolder d; d.path = iconSetDir(s); WIN32_FIND_DATA f; HANDLE h = FindFirstFile((d.path + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue; do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && (isPicture(f.cFileName) || isIconLibrary(f.cFileName))) d.files.push_back(d.path + L"\\" + f.cFileName); while (FindNextFile(h, &f)); FindClose(h);
        std::sort(d.files.begin(), d.files.end(), byName); in.found.files += (int)d.files.size(); if (in.about.empty()) in.about = d.path; in.found.dirs.push_back(d);
    }
    SysImported r = sysImport(in, w); if (r.stopped) sysImportUndo(r); return r;
}
void sysImportUndo(const SysImported& r) { if (r.into) { for (auto& n : listPack(r.packs[0])) if (!r.before.count(n)) DeleteFile((sysPackDir(r.packs[0]) + L"\\" + n).c_str()); return; } for (auto& p : r.packs) if (!p.empty()) clearFolder(sysPackDir(p)); }       // it made these folders itself, so all that's in them is its own copies
std::vector<Str> sysPacksRemove(const std::vector<Str>& v) {
    std::vector<Str> left; ComPtr<IFileOperation> o; if (FAILED(CoCreateInstance(CLSID_FileOperation, 0, CLSCTX_ALL, IID_PPV_ARGS(&o))) || FAILED(o->SetOperationFlags(FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_NOERRORUI | FOF_SILENT))) return v; int n = 0;
    for (auto& p : v) { ComPtr<IShellItem> i; if (!p.empty() && SUCCEEDED(SHCreateItemFromParsingName(sysPackDir(p).c_str(), 0, IID_PPV_ARGS(&i))) && SUCCEEDED(o->DeleteItem(i.Get(), 0))) n++; } if (n) o->PerformOperations(); for (auto& p : v) if (PathIsDirectory(sysPackDir(p).c_str())) left.push_back(p); return left;
}
int sysPackUsed(const Str& pack) { Str d = sysPackDir(pack) + L"\\"; int n = 0; auto in = [&](const Str& s) { return !_wcsnicmp(expand(s).c_str(), d.c_str(), d.size()); }; for (auto* i : allItems(cfg)) n += in(i->icon) || in(i->iconFull); for (auto& w : cfg.winIcons) n += in(w.second); return n; }

SysPlan sysPlanLoad() {
    SysPlan p; Str t; if (!readTextFile(sysPackDir(L"") + PLAN, t, 1 << 20)) return p;
    for (auto& l0 : split(t, L'\n')) { Str l = l0; while (!l.empty() && l.back() == L'\r') l.pop_back(); size_t q = l.find(L'='); if (q == Str::npos) continue; Str k = l.substr(0, q), v = l.substr(q + 1); if (k == L"Pack") p.pack = v; else for (auto& s : sysSlots) if (k == s.id && !v.empty()) p.own[k] = v; }
    if (!p.pack.empty() && (p.pack.find_first_of(L"\\/:") != Str::npos || !PathIsDirectory(sysPackDir(p.pack).c_str()))) p.pack.clear(); return p;
}
bool sysPlanSave(const SysPlan& p) { SHCreateDirectoryEx(0, sysPackDir(L"").c_str(), 0); Str t = L"Pack=" + p.pack + L"\r\n"; for (auto& o : p.own) t += o.first + L"=" + o.second + L"\r\n"; return writeSafe(sysPackDir(L"") + PLAN, t); }

// ---- which picture in a pack goes to which icon ----
struct Lib { Str file; std::vector<int> ids; int count = 0; };        // the icons' numbers, in order (0 for one with a name instead)
struct Pack { Str dir; std::vector<Str> files; std::map<Str, Lib> libs; std::map<Str, Str> picks; };     // picks: by slot, a file in it, or "-" for none
static const wchar_t* const PICKS = L"\\Icon Choices.txt";
static Lib openLib(const Str& f) {      // read as data: nothing in it is run
    Lib l; l.file = f; HMODULE m = LoadLibraryEx(f.c_str(), 0, LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE); if (m) { EnumResourceNames(m, RT_GROUP_ICON, [](HMODULE, LPCWSTR, LPWSTR n, LONG_PTR p) -> BOOL { ((Lib*)p)->ids.push_back(IS_INTRESOURCE(n) ? (int)(INT_PTR)n : 0); return TRUE; }, (LONG_PTR)&l); FreeLibrary(m); } l.count = l.ids.empty() ? iconCount(f) : (int)l.ids.size(); return l;
}
static Pack openPack(const Str& name) {
    Pack p; if (name.empty()) return p; p.dir = sysPackDir(name); Str pt; if (readTextFile(p.dir + PICKS, pt, 1 << 20)) for (auto& l0 : split(pt, L'\n')) { Str l = l0; while (!l.empty() && l.back() == L'\r') l.pop_back(); size_t q = l.find(L'='); if (q != Str::npos && q + 1 < l.size() && l.find_first_of(L"\\/:", q) == Str::npos) p.picks[l.substr(0, q)] = l.substr(q + 1); } WIN32_FIND_DATA f; HANDLE h = FindFirstFile((p.dir + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return p; do if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) p.files.push_back(f.cFileName); while (FindNextFile(h, &f)); FindClose(h); std::sort(p.files.begin(), p.files.end(), byName);
    for (auto& n : p.files) if (isIconLibrary(n)) { Str k = lower(n); if (k.size() > 4 && !k.compare(k.size() - 4, 4, L".mun")) k.resize(k.size() - 4); Lib l = openLib(p.dir + L"\\" + n); if (l.count) p.libs[k] = l; }
    for (int im = 1; im >= 0; im--) { Str k = im ? L"imageres.dll" : L"shell32.dll"; if (p.libs.count(k)) continue; Str f2 = iconLibOf(p.dir, im != 0); if (!f2.empty()) p.libs[k] = openLib(f2); } return p;
}
static bool shows(const Str& spec) { Pix p; if (!loadIconFile(spec, 32, p) || !p.w) return false; int n = 0; for (auto c : p.px) n += (c >> 24) > 24; return n > 12; }        // some have empty places, or an icon with nothing in it
static Str cutOut(const Pack& p, const Str& lib, int number) {        // the same, from the .ico files made of a library when the pack was added
    Str a = lib + L" ", z = L" (ID " + num(-number) + L").ico"; for (auto& n : p.files) if (n.size() > a.size() + 8 && !_wcsnicmp(n.c_str(), a.c_str(), a.size()) && iswdigit(n[a.size()]) && (number < 0 ? n.size() > z.size() && same(n.substr(n.size() - z.size()), z) : _wtoi(n.c_str() + a.size()) == number + 1)) return shows(p.dir + L"\\" + n) ? p.dir + L"\\" + n : Str(); return L"";
}
static Str fromLib(const Pack& p, const Str& lib, int number) {       // number: below 0 the icon's own, else its position
    auto i = p.libs.find(lower(lib)); if (i == p.libs.end()) return cutOut(p, lib, number); const Lib& l = i->second; if (number >= 0 ? number >= l.count : std::find(l.ids.begin(), l.ids.end(), -number) == l.ids.end()) return L""; Str s = l.file + L"," + num(number); return shows(s) ? s : Str();
}
static std::set<Str> wordsOf(const Str& s, bool windows) {      // "My_RecycleBin-Full 48" is recycle, bin and full
    std::set<Str> o; Str w; auto put = [&] { static const std::set<Str> idle = { L"icon", L"icons", L"ico", L"my", L"this", L"the", L"xp", L"vista", L"win", L"px", L"x" }; Str l = lower(w); w.clear(); if (!l.empty() && !idle.count(l) && (windows || l != L"windows")) o.insert(l); };
    for (size_t i = 0; i < s.size(); i++) { if (!iswalpha(s[i])) { put(); continue; } if (i && iswupper(s[i]) && iswlower(s[i - 1])) put(); w += s[i]; } put(); return o;
}
static Str byWords(const Pack& p, const wchar_t* words) {
    for (auto& a : split(words, L'|')) { auto want = wordsOf(a, true); for (int pic = 0; pic < 2; pic++) for (auto& f : p.files) { if (!isPicture(f) || (lower(PathFindExtension(f.c_str())) == L".ico") != (pic == 0)) continue; Str b = f.substr(0, f.rfind(L'.')); if ((wordsOf(b, true) == want || wordsOf(b, false) == want) && shows(p.dir + L"\\" + f)) return p.dir + L"\\" + f; } } return L"";
}
static Str numbered(const Pack& p, const wchar_t* lib, int id) {       // imageres_109.ico, "imageres 073 (ID 109).ico", or the library itself
    Str f = Str(lib) + L"_" + num(id) + L".ico", a = Str(lib) + L" ", z = L"(id " + num(id) + L").ico"; for (auto& n : p.files) if (same(n, f) || n.size() > a.size() + z.size() && !_wcsnicmp(n.c_str(), a.c_str(), a.size()) && same(n.substr(n.size() - z.size()), z) && shows(p.dir + L"\\" + n)) return p.dir + L"\\" + n;
    Str r = fromLib(p, Str(lib) + L".dll", -id); return r.empty() ? fromLib(p, Str(lib) + L".exe", -id) : r;
}
static Str slotFile(const SysSlot& s) { return tidy(s.name); }       // what a picture for it is called in a template
static Str byExact(const Pack& p, const SysSlot& s) { Str n = slotFile(s); for (int ico = 1; ico >= 0; ico--) for (auto& f : p.files) if (isPicture(f) && same(PathFindExtension(f.c_str()), L".ico") == (ico == 1)) { Str b = f.substr(0, f.rfind(L'.')); if ((same(b, n) || same(b, s.id)) && shows(p.dir + L"\\" + f)) return p.dir + L"\\" + f; } return L""; }
static Str glyph(const Pack& p, const SysSlot& s) {       // "Ethernet (E839).ico": newer versions draw these from a font, so they're saved under its codes. White ones and those with the faint bars behind come first
    Str w = s.where, z; size_t c = w.find(L"glyph:"); if (c == Str::npos) return L""; z = L" (" + w.substr(c + 6, 4) + L").ico"; Str best; int most = -1;
    for (auto& f : p.files) { if (f.size() <= z.size() || !same(f.substr(f.size() - z.size()), z)) continue; int k = (has(f, L"White - ") ? 4 : has(f, L"Black - ") ? 0 : 2) + (has(f, L"faint bars") ? 1 : 0); if (k > most && shows(p.dir + L"\\" + f)) { most = k; best = p.dir + L"\\" + f; } } return best;
}
static Str forTray(const Pack& p, const SysSlot& s) {
    for (auto& e : split(s.where, L';')) { size_t c = e.find(L':'), q = e.find(L'+'); Str lib = e.substr(0, std::min(c, q)), r; if (lib == L"glyph") continue; if (q != Str::npos && numbered(p, lib.c_str(), _wtoi(e.c_str() + q + 1)).empty()) continue; for (auto& n : split(e.substr(c + 1), L',')) if (!(r = numbered(p, lib.c_str(), _wtoi(n.c_str()))).empty()) return r; } return L"";
}
static Str battery(const Pack& p, const SysSlot& s) {       // cut out by cutBattery, or saved under the same names
    if (wcsncmp(s.id, L"battery-", 8)) return L""; auto cell = [&](bool xp, int k) { for (auto& f : p.files) { int n = 0, r = 0, end = 0; if (swscanf_s(lower(f).c_str(), L"batmeter tray %d (row %d).ico%n", &n, &r, &end) == 2 && end == (int)f.size() && n == k && (r == 300 || r == 301) == xp && shows(p.dir + L"\\" + f)) return p.dir + L"\\" + f; } return Str(); };
    int k = s.id[8] >= L'1' && s.id[8] <= L'5' ? s.id[8] - L'0' : 0; static const int NEW[] = { 38, 1, 3, 5, 7, 9 }, XP[] = { 9, 3, 3, 2, 1, 1 }; Str r = cell(false, NEW[k]); if (k == 5 && !r.empty()) { auto light = [](const Str& f) { Pix q; ULONGLONG t = 0; if (loadIconFile(f, 32, q)) for (auto c : q.px) t += (c >> 8) & 255; return t; }; Str more = cell(false, 10); if (!more.empty() && light(more) > light(r)) r = more; }        // Vista has ten steps, the rest nine
    return r.empty() ? cell(true, XP[k]) : r;
}
static Str usualOf(const SysSlot&); static bool makeIco(const Str& spec, const Str& to);
static Str matchOne(const Pack& p, const SysSlot& s) {
    Str r = byExact(p, s); if (!r.empty()) return r; if (s.kind == SK_TRAY) { bool font = numbered(p, L"pnidui", 3020).empty(); if (font && !(r = glyph(p, s)).empty() || !(r = battery(p, s)).empty() || !(r = forTray(p, s)).empty() || !(r = glyph(p, s)).empty()) return r; return byWords(p, s.words); } if (s.im && !(r = numbered(p, L"imageres", s.im)).empty()) return r; for (auto& n : split(s.sh, L';')) if (!(r = numbered(p, L"shell32", _wtoi(n.c_str()))).empty()) return r;
    if (s.kind == SK_TYPE) { Str u = usualOf(s); size_t c = u.rfind(L','); if (!u.empty() && !(r = fromLib(p, leaf(u.substr(0, c)), c == Str::npos ? 0 : _wtoi(u.c_str() + c + 1))).empty()) return r; }         // the file this Windows takes it from, if the pack has one of the same name
    return byWords(p, s.words);
}
static const SysSlot* slotOf(const wchar_t* id) { for (auto& s : sysSlots) if (!wcscmp(s.id, id)) return &s; return 0; }
static bool leftOut(const Pack& p, const SysSlot& s) { auto i = p.picks.find(s.id); return i != p.picks.end() && i->second == L"-"; }
static Str own(const Pack& p, const SysSlot& s) { auto i = p.picks.find(s.id); if (i != p.picks.end()) { if (i->second == L"-") return L""; Str f = p.dir + L"\\" + i->second; if (shows(f)) return f; } return matchOne(p, s); }        // a picture that's gone: back to what's found
static const SysSlot* stands(const SysSlot& s) {          // whose picture it gets when a pack has none for it
    if (!wcscmp(s.id, L"drive-windows")) return slotOf(L"drive-other"); if (s.kind == SK_CLASS && s.group == SG_PLACES && s.im && s.im < 1000 && s.sh[0] | (s.im == 184)) return slotOf(L"folder"); return 0;         // before XP, folders such as Documents looked like any other
}
static Str match(const Pack& p, const SysSlot& s) {
    if (p.files.empty() || leftOut(p, s)) return L""; Str r = own(p, s); const SysSlot* o = r.empty() ? stands(s) : 0; return o ? own(p, *o) : r;
}
// Every picture in a pack that could be for one icon. "Recycle Bin (Full) (2)", "Blue - Recycle Bin Full" and "(2) shell32.dll 033 (ID 33)" are all for the full bin
static std::vector<Str> allFor(const Pack& p, const SysSlot& s) {
    std::vector<Str> o; auto add = [&](const Str& f) { if (!f.empty() && std::find(o.begin(), o.end(), f) == o.end() && shows(f)) o.push_back(f); }; auto i = p.picks.find(s.id); add(matchOne(p, s)); if (i != p.picks.end() && i->second != L"-") add(p.dir + L"\\" + i->second);
    struct Num { Str lib; int id; }; std::vector<Num> nums; Str z; if (s.im) nums.push_back({ L"imageres", s.im }); for (auto& n : split(s.sh, L';')) if (!n.empty()) nums.push_back({ L"shell32", _wtoi(n.c_str()) });
    if (s.kind == SK_TRAY) for (auto& e : split(s.where, L';')) { size_t c = e.find(L':'), q = e.find(L'+'); Str lib = e.substr(0, std::min(c, q)); if (lib == L"glyph") { z = L" (" + lower(e.substr(c + 1)) + L").ico"; continue; } if (q != Str::npos && numbered(p, lib.c_str(), _wtoi(e.c_str() + q + 1)).empty()) continue; for (auto& n : split(e.substr(c + 1), L',')) nums.push_back({ lib, _wtoi(n.c_str()) }); }
    std::vector<std::set<Str>> words; for (auto& a : split(s.words, L'|')) if (!a.empty()) words.push_back(wordsOf(a, true)); const Str name = lower(slotFile(s)), id = s.id;
    for (auto& f : p.files) {
        if (!isPicture(f)) continue; const Str l = lower(f); Str b = l.substr(0, l.rfind(L'.')), c = f.substr(0, f.rfind(L'.')); bool yes = !z.empty() && l.size() > z.size() && !l.compare(l.size() - z.size(), z.size(), z);
        for (auto& n : nums) { Str t = L" (id " + num(n.id) + L").ico", u = n.lib + L"_" + num(n.id); for (auto x : { L".dll ", L".exe " }) { size_t at = l.find(n.lib + x); yes |= at != Str::npos && (!at || l[at - 1] == L' ') && iswdigit(l[at + n.lib.size() + 5]) && l.size() > t.size() && !l.compare(l.size() - t.size(), t.size(), t); } yes |= b == u || !b.compare(0, u.size() + 2, u + L" ("); }
        if (!yes) { auto cut = [](Str& q) { if (q.size() > 4 && q.back() == L')') { size_t k = q.size() - 1; while (k && iswdigit(q[k - 1])) k--; if (k > 1 && k < q.size() - 1 && q[k - 1] == L'(' && q[k - 2] == L' ') q.resize(k - 2); } }; cut(b); cut(c); for (int whole = 1; whole >= 0 && !yes; whole--) { Str q = b, d = c; if (!whole) { size_t k = b.rfind(L" - "); if (k == Str::npos) break; q = b.substr(k + 3); d = c.substr(k + 3); } yes = q == name || q == id; if (!yes) { auto w1 = wordsOf(d, true), w2 = wordsOf(d, false); for (auto& w : words) yes |= w == w1 || w == w2; } } }
        if (yes) add(p.dir + L"\\" + f);
    }
    return o;
}
static std::vector<Str> ownOnes(const Str& pack) { Pack p = openPack(pack); std::vector<Str> v; for (auto& s : sysSlots) v.push_back(own(p, s)); return v; }
static bool savePicks(const Pack& p) { if (p.picks.empty()) return DeleteFile((p.dir + PICKS).c_str()) || GetLastError() == ERROR_FILE_NOT_FOUND; Str t; for (auto& k : p.picks) t += k.first + L"=" + k.second + L"\r\n"; return writeSafe(p.dir + PICKS, t); }
SysCheck sysCheck(const Str& pack, const std::set<Str>& fresh) {
    SysCheck k; Pack p = openPack(pack); for (auto& f : p.files) k.pictures += isPicture(f);
    for (auto& s : sysSlots) {
        SysChoice c; c.out = leftOut(p, s); c.hand = !c.out && p.picks.count(s.id); const Str use = c.out ? Str() : own(p, s); std::vector<std::vector<UINT32>> seen;
        for (auto& f : allFor(p, s)) { Pix x; loadIconFile(f, 48, x); auto at = std::find(seen.begin(), seen.end(), x.px); const bool now = fresh.count(lower(leaf(f))) > 0; if (at != seen.end()) { if (f == use) { size_t i = at - seen.begin(); c.from[i] = f; c.fresh[i] = now; c.use = (int)i; } continue; } seen.push_back(x.px); if (f == use) c.use = (int)c.from.size(); c.from.push_back(f); c.fresh.push_back(now); }
        if (c.from.empty() && !c.out) if (auto* o = stands(s)) if (!own(p, *o).empty()) c.like = o->name; k.rows.push_back(c);
    } return k;
}
static Str twinIn(const Str& dir, const std::vector<Str>& files, const std::string& b) { for (auto& n : files) { WIN32_FILE_ATTRIBUTE_DATA a; std::string o; if (GetFileAttributesEx((dir + L"\\" + n).c_str(), GetFileExInfoStandard, &a) && !a.nFileSizeHigh && a.nFileSizeLow == b.size() && getFile(dir + L"\\" + n, o, 64 << 20) && o == b) return n; } return L""; }
// After pictures went into a pack that was there: exact copies go again, and every icon that had a picture keeps it, with the new ones to choose from
static void settleAdded(const Str& pack, const std::vector<Str>& was, SysImported& r, IconWork& w) {
    const Str dir = sysPackDir(pack); Pack p = openPack(pack); std::vector<Str> now; for (auto& s : sysSlots) now.push_back(own(p, s)); std::map<DWORD, std::vector<Str>> sizes; std::map<Str, Str> twin; std::vector<Str> come;
    auto sizeOf = [&](const Str& n) { WIN32_FILE_ATTRIBUTE_DATA a; return GetFileAttributesEx((dir + L"\\" + n).c_str(), GetFileExInfoStandard, &a) && !a.nFileSizeHigh ? a.nFileSizeLow : 0; }; for (auto& n : p.files) if (!r.before.count(lower(n))) come.push_back(n); else if (DWORD z = sizeOf(n)) sizes[z].push_back(n); w.at(L"Looking for ones that are there already\u2026");
    for (auto& n : come) { if (w.stop) return; DWORD z = sizeOf(n); std::string b; if (z && isPicture(n) && getFile(dir + L"\\" + n, b, 64 << 20)) { Str t = twinIn(dir, sizes[z], b); if (!t.empty()) { twin[lower(n)] = t; continue; } } if (z) sizes[z].push_back(n); r.fresh.insert(lower(n)); }
    std::map<Str, Str> had = p.picks; for (int i = 0; i < sysSlotCount; i++) { if (now[i].empty() || now[i] == was[i]) continue; auto t = twin.find(lower(leaf(now[i]))); if (!was[i].empty()) p.picks[sysSlots[i].id] = was[i].substr(dir.size() + 1); else if (t != twin.end()) p.picks[sysSlots[i].id] = t->second; }
    if (p.picks != had && !savePicks(p)) { r.full = true; return; } for (auto& t : twin) if (DeleteFile((dir + L"\\" + t.first).c_str())) r.doubled++; r.added = (int)r.fresh.size();
}
bool sysPick(const Str& pack, const Str& id, const Str& what) {
    Pack p = openPack(pack); const SysSlot* s = slotOf(id.c_str()); if (!s || p.dir.empty()) return false; if (what.empty()) p.picks.erase(id); else if (what == L"-") p.picks[id] = what; else {
        Str v = expand(what), in = p.dir + L"\\"; if (v.size() > in.size() && !_wcsnicmp(v.c_str(), in.c_str(), in.size()) && v.find(L'\\', in.size()) == Str::npos) p.picks[id] = v.substr(in.size());
        else { Str n = slotFile(*s), to = n + L".ico"; for (int k = 2; PathFileExists((in + to).c_str()); k++) to = n + L" (" + num(k) + L").ico"; if (!makeIco(v, in + to)) { DeleteFile((in + to).c_str()); return false; } std::string b; Str t = getFile(in + to, b, 64 << 20) ? twinIn(p.dir, p.files, b) : Str(); if (!t.empty()) { DeleteFile((in + to).c_str()); to = t; } p.picks[id] = to; }
    } return savePicks(p);
}
// ---- the values in the registry ----
static const Str DESK = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\CLSID\\", CLASSES = L"Software\\Classes\\", SHELLICONS = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Icons", BIN = L"{645FF040-5081-101B-9F08-00AA002F954E}";
// Documents, Downloads and so on have theirs in a desktop.ini inside the folder, as when it's changed in the folder's Properties. Kept by the folder's name, as it can be moved
static bool isFolder(const Str& key) { return !key.compare(0, 7, L"Folder:"); }
static Str folderIni(const Str& key) {
    static const struct { const wchar_t* n; const KNOWNFOLDERID& id; } f[] = { { L"Desktop", FOLDERID_Desktop },{ L"Documents", FOLDERID_Documents },{ L"Downloads", FOLDERID_Downloads },{ L"Music", FOLDERID_Music },{ L"Pictures", FOLDERID_Pictures },{ L"Videos", FOLDERID_Videos } }; Str d;
    for (auto& x : f) if (key.substr(7) == x.n) { PWSTR p = 0; if (SUCCEEDED(SHGetKnownFolderPath(x.id, KF_FLAG_DONT_VERIFY, 0, &p))) d = p; CoTaskMemFree(p); } if (d.size() < 3 || d[1] != L':' || GetDriveType(d.substr(0, 3).c_str()) != DRIVE_FIXED || !PathIsDirectory(d.c_str())) return L""; return d + L"\\desktop.ini";        // not one on another PC, or on a drive that isn't there
}
static Val readFolder(const Str& key, const Str& name) {
    Val v; v.key = key; v.name = name; Str f = folderIni(key); if (f.empty() || !PathFileExists(f.c_str())) return v; v.state = 1; wchar_t b[2048]; DWORD n = GetPrivateProfileString(L".ShellClassInfo", name.c_str(), L"\1", b, 2048, f.c_str()); if (!n || b[0] != 1) v.set(b); return v;
}
static bool writeFolder(const Val& v) {
    Str f = folderIni(v.key); if (f.empty()) return v.state != 2; bool was = PathFileExists(f.c_str()) != 0; if (!was && v.state != 2) return true; if (!WritePrivateProfileString(L".ShellClassInfo", v.name.c_str(), v.state == 2 ? v.text().c_str() : 0, f.c_str())) return false; WritePrivateProfileString(0, 0, 0, f.c_str());
    Str d = f.substr(0, f.rfind(L'\\')); if (v.state == 2) { if (!was) SetFileAttributes(f.c_str(), FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM); if (!PathIsSystemFolder(d.c_str(), 0)) PathMakeSystemFolder(d.c_str()); } else if (v.state == 0) { Str t; if (readTextFile(f, t, 1 << 20) && t.find(L'=') == Str::npos) DeleteFile(f.c_str()); }        // it wasn't there before, and nothing else is in it
    return true;
}
static Val readVal(const Str& key, const Str& name, HKEY root = HKEY_CURRENT_USER) { return isFolder(key) ? readFolder(key, name) : regRead(key, name, root); }
static bool writeVal(const Val& v, HKEY root = HKEY_CURRENT_USER) { return isFolder(v.key) ? writeFolder(v) : regWrite(v, root); }
static Str driveKey(wchar_t d) { return CLASSES + L"Applications\\Explorer.exe\\Drives\\" + d + L"\\DefaultIcon"; }
static std::vector<std::pair<Str, Str>> placesAll() {           // every value StormDock may ever change
    static const std::vector<std::pair<Str, Str>> all = [] { std::vector<std::pair<Str, Str>> v; auto add = [&](const Str& k, const Str& n) { if (std::find(v.begin(), v.end(), std::make_pair(k, n)) == v.end()) v.push_back({ k, n }); };
        for (auto& s : sysSlots) if (s.kind == SK_DESKTOP) add(DESK + s.where + L"\\DefaultIcon", L""); else if (s.kind == SK_BIN) add(DESK + BIN + L"\\DefaultIcon", s.where); else if (s.kind == SK_CLASS) for (auto& g : split(s.where, L';')) if (isFolder(g)) add(g, L"IconResource"); else add(CLASSES + L"CLSID\\" + g + L"\\DefaultIcon", L""); else if (s.kind == SK_TYPE) for (auto& e : split(s.where, L';')) for (auto& c : split(e.substr(e.find(L'=') + 1), L',')) add(CLASSES + c + L"\\DefaultIcon", L"");
        add(DESK + BIN + L"\\DefaultIcon", L""); for (wchar_t d = L'A'; d <= L'Z'; d++) add(driveKey(d), L""); return v; }(); return all;
}
static bool binNow(const Val& v) { return v.name.empty() && has(v.key, BIN); }         // which of the two Windows shows at the moment: Explorer keeps changing it
static bool binFull() { SHQUERYRBINFO q{ sizeof q }; return SUCCEEDED(SHQueryRecycleBin(0, &q)) && q.i64NumItems > 0; }
static Str classNow(const Str& ext) { wchar_t b[256]; DWORD n = 256; return SUCCEEDED(AssocQueryString(ASSOCF_NONE, ASSOCSTR_PROGID, ext.c_str(), 0, b, &n)) ? Str(b) : Str(); }
static std::vector<std::pair<Str, Str>> placesOf(const SysSlot& s, Str& why) {        // the ones that would do something here and now
    std::vector<std::pair<Str, Str>> v; if (s.kind == SK_DESKTOP) v.push_back({ DESK + s.where + L"\\DefaultIcon", L"" }); else if (s.kind == SK_BIN) v.push_back({ DESK + BIN + L"\\DefaultIcon", s.where });
    else if (s.kind == SK_CLASS) { for (auto& g : split(s.where, L';')) if (isFolder(g)) { if (folderIni(g).empty()) { why = L"It isn't on this PC's drives"; return v; } v.push_back({ g, L"IconResource" }); } else if (keyThere(HKEY_LOCAL_MACHINE, CLASSES + L"CLSID\\" + g)) v.push_back({ CLASSES + L"CLSID\\" + g + L"\\DefaultIcon", L"" }); if (v.empty()) why = L"Not in this Windows"; }
    else if (s.kind == SK_DRIVE) {
        wchar_t w[MAX_PATH]; GetWindowsDirectory(w, MAX_PATH); DWORD m = GetLogicalDrives(); for (int i = 0; i < 26; i++) if (m >> i & 1) { wchar_t d = (wchar_t)(L'A' + i); Str r = { d, L':', L'\\' }; UINT k = GetDriveType(r.c_str()); Str is = towupper(w[0]) == d ? L"windows" : k == DRIVE_REMOTE ? L"network" : k == DRIVE_CDROM ? L"cd" : k == DRIVE_REMOVABLE ? L"usb" : k == DRIVE_FIXED || k == DRIVE_RAMDISK ? L"other" : L""; if (is == s.where) v.push_back({ driveKey(d), L"" }); } if (v.empty()) why = L"There isn't one just now";
    }
    else if (s.kind == SK_TYPE) { for (auto& e : split(s.where, L';')) { size_t q = e.find(L'='); Str now = q ? classNow(e.substr(0, q)) : Str(L"Unknown"); for (auto& c : split(e.substr(q + 1), L',')) if (same(c, now) && keyThere(HKEY_LOCAL_MACHINE, CLASSES + c) && std::find(v.begin(), v.end(), std::make_pair(CLASSES + c + L"\\DefaultIcon", Str())) == v.end()) v.push_back({ CLASSES + c + L"\\DefaultIcon", L"" }); } if (v.empty()) why = L"The app that opens them sets it"; }
    return v;
}
static Str usualOf(const SysSlot& s) {        // what Windows shows for it without any choice of the person's own
    if (s.kind == SK_TRAY) return L"";
    if (s.kind == SK_FOLDER || s.kind == SK_BIN || s.kind == SK_DESKTOP || s.kind == SK_DRIVE) return expand(L"%SystemRoot%\\System32\\imageres.dll,-") + num(s.im);
    std::vector<Str> k; if (s.kind == SK_CLASS) for (auto& g : split(s.where, L';')) { if (!isFolder(g)) k.push_back(L"CLSID\\" + g); } else for (auto& e : split(s.where, L';')) for (auto& c : split(e.substr(e.find(L'=') + 1), L',')) k.push_back(c); for (auto& c : k) { Str t = readVal(CLASSES + c + L"\\DefaultIcon", L"", HKEY_LOCAL_MACHINE).text(); if (!t.empty() && t[0] != L'@') return expand(t); } return L"";
}

// ---- what is kept, and where ----
Str sysStateDir() { static const Str d = [] { PWSTR p = 0; Str s; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, 0, &p))) s = Str(p) + L"\\StormDock Windows Icons"; CoTaskMemFree(p); return s; }(); return d; }
static Str at(const wchar_t* n) { return sysStateDir() + L"\\" + n; }
static const wchar_t* const FIRST = L"First.txt", * const BEFORE = L"Before.txt", * const UNFINISHED = L"Unfinished.txt", * const APPLIED = L"Applied.txt", * const INUSE = L"\\StormDock Windows Icons\\In Use\\";
static bool oursIs(const Val& v) { return has(expand(v.text()), INUSE); }
static Str toText(const Vals& v, const Str& when) { return toText(v, when, L"icon"); }
static bool allowed(const Val& v) { for (auto& p : placesAll()) if (same(p.first, v.key) && same(p.second, v.name)) return true; return false; }
static bool fromText(const Str& t, Vals& v, Str* when = 0) { return fromText(t, v, when, allowed); }
static bool readVals(const Str& file, Vals& v, Str* when = 0) { Str t; return readTextFile(file, t, 4 << 20) && fromText(t, v, when); }
static bool writeVals(const Str& file, const Vals& v, const Str& when) { Str t = toText(v, when), b; return writeSafe(file, t) && readTextFile(file, b, 4 << 20) && b == t; }      // read back: a record that can't be read is no way back
static Vals readNow() { Vals v; for (auto& p : placesAll()) v.push_back(readVal(p.first, p.second)); return v; }
static bool fileTypeKey(const Str& k) { return !has(k, L"\\CLSID\\") && !has(k, L"\\Drives\\"); }

// Windows' own: the desktop's are in the theme that comes with it; the rest are what it shows when there's nothing here
static Vals windowsOwn() {
    Vals v; wchar_t w[MAX_PATH]; GetWindowsDirectory(w, MAX_PATH); Str theme = Str(w) + L"\\Resources\\Themes\\aero.theme"; auto ask = [&](const Str& g, const wchar_t* n, int im) { wchar_t b[MAX_PATH]; GetPrivateProfileString((L"CLSID\\" + g + L"\\DefaultIcon").c_str(), n, L"", b, MAX_PATH, theme.c_str()); return has(b, L"%SystemRoot%\\") ? Str(b) : L"%SystemRoot%\\System32\\imageres.dll,-" + num(im); };
    for (auto& p : placesAll()) { Val x; x.key = p.first; x.name = p.second; Str g = x.key.compare(0, DESK.size(), DESK) ? Str() : x.key.substr(DESK.size(), 38); if (!g.empty()) { Str f = ask(BIN, L"Full", 54), e = ask(BIN, L"Empty", 55); if (g == BIN) x.set(x.name == L"full" ? f : x.name == L"empty" ? e : binFull() ? f : e, REG_EXPAND_SZ); else for (auto& s : sysSlots) if (g == s.where) x.set(ask(g, L"DefaultValue", s.im), REG_EXPAND_SZ); } else if (isFolder(x.key)) { for (auto& s : sysSlots) if (!split(s.where, L';').empty() && split(s.where, L';')[0] == x.key) x.set(L"%SystemRoot%\\system32\\imageres.dll,-" + num(s.im)); } else x.missing = has(x.key, L"\\Drives\\") ? 5 : 2; v.push_back(x); } return v;
}
static void binSettle(Vals& v) {        // "now" follows whether the bin is full at this moment, not at the time it was noted
    Val* n = find(v, DESK + BIN + L"\\DefaultIcon", L""), * f = find(v, DESK + BIN + L"\\DefaultIcon", L"full"), * e = find(v, DESK + BIN + L"\\DefaultIcon", L"empty"); if (!n || !f || !e || n->state != 2 || f->state != 2 || e->state != 2) return; Str t = expand(n->text()); if (same(t, expand(f->text())) || same(t, expand(e->text()))) { Val& to = binFull() ? *f : *e; n->type = to.type; n->data = to.data; }
}

// Files that put things back without StormDock: double-click one, choose Yes, then sign out and in

// ---- the files Windows is pointed at ----
static bool icoWhole(const std::string& b, int& widest) {
    if (b.size() < 22 || *(WORD*)&b[0] || *(WORD*)&b[2] != 1) return false; size_t n = *(WORD*)&b[4]; if (!n || n > 64 || b.size() < 6 + n * 16) return false; widest = 0; for (size_t i = 0; i < n; i++) { const BYTE* e = (const BYTE*)&b[6 + i * 16]; DWORD z = *(DWORD*)(e + 8), o = *(DWORD*)(e + 12); if (!z || o < 6 + n * 16 || (ULONGLONG)o + z > b.size()) return false; widest = std::max(widest, e[0] ? (int)e[0] : 256); } return true;
}
static bool makeIco(const Str& spec, const Str& to) {        // with every size it has. An old one stops at 48, so a large size is added, or File Explorer's big views would show a small icon in an empty square
    Str f = expand(spec); int idx = 0; std::string b; int widest = 0; if (!isPicture(f)) { size_t c = f.rfind(L','), s = f.rfind(L'\\'); if (c != Str::npos && (s == Str::npos || c > s)) { idx = _wtoi(f.c_str() + c + 1); f.resize(c); } }
    bool ok = lower(PathFindExtension(f.c_str())) == L".ico" ? getFile(f, b, 8 << 20) : !isPicture(f) && icoFrom(f, idx, b); ok = ok && icoWhole(b, widest);
    std::vector<std::pair<int, std::string>> more; for (int z : { 16, 20, 24, 32, 48, 64, 256 }) { if (ok && (z != 256 || widest >= 256)) continue; Pix p; std::string x; if (!loadIconFile(spec, z, p) || !encodePng(p, x, 4 << 20)) return false; more.push_back({ z, x }); }
    if (!more.empty()) { size_t had = ok ? *(WORD*)&b[4] : 0, all = had + more.size(); std::string h("\0\0\1\0", 4), body = ok ? b.substr(6 + had * 16) : std::string(); WORD c = (WORD)all; h.append((char*)&c, 2); int by = (int)more.size() * 16; for (size_t i = 0; i < had; i++) { std::string e = b.substr(6 + i * 16, 16); *(DWORD*)&e[12] += by; h += e; }
        for (auto& m : more) { BYTE e[16]{}; e[0] = e[1] = (BYTE)(m.first & 255); e[4] = 1; e[6] = 32; *(DWORD*)(e + 8) = (DWORD)m.second.size(); *(DWORD*)(e + 12) = (DWORD)(6 + all * 16 + body.size()); h.append((char*)e, 16); body += m.second; } b = h + body; }
    return icoWhole(b, widest) && putFile(to, b) && shows(to);
}
static void tidyInUse() {       // takes away icons nothing points at any more
    Vals now = readNow(), un; readVals(at(UNFINISHED), un); Str root = at(L"In Use"); WIN32_FIND_DATA f; HANDLE h = FindFirstFile((root + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; std::vector<Str> go; do if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && f.cFileName[0] != L'.') go.push_back(f.cFileName); while (FindNextFile(h, &f)); FindClose(h);
    for (auto& d : go) { Str part = INUSE + d + L"\\"; bool used = false; for (auto* v : { &now, &un }) for (auto& x : *v) used |= has(expand(x.text()), part); if (!used && !namedInThemes(part)) clearFolder(root + L"\\" + d); } RemoveDirectory(root.c_str());
}

// ---- beside the clock: a folder of its own, that the skinned taskbar looks in. No file for something there = its usual sign ----
static Str trayFile(const Str& id) { return at(L"Tray\\") + id + L".ico"; }
static void trayTell() { static UINT m = RegisterWindowMessage(L"StormDockTrayIcons"); PostMessage(HWND_BROADCAST, m, 0, 0); }
static int trayKeep(const std::map<Str, Str>& now) {        // takes away the ones that aren't in here; how many
    int n = 0; WIN32_FIND_DATA f; HANDLE h = FindFirstFile(at(L"Tray\\*.ico").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do { Str id = f.cFileName; id.resize(id.size() - 4); if (!now.count(id) && DeleteFile(at((L"Tray\\" + Str(f.cFileName)).c_str()).c_str())) n++; } while (FindNextFile(h, &f)); FindClose(h); } if (now.empty()) RemoveDirectory(at(L"Tray").c_str()); return n;
}
static bool trayPut(const std::map<Str, Str>& now) {        // each is moved in whole, so the taskbar never reads half of one
    bool ok = true; if (!now.empty()) CreateDirectory(at(L"Tray").c_str(), 0); for (auto& e : now) ok &= MoveFileEx(e.second.c_str(), trayFile(e.first).c_str(), MOVEFILE_REPLACE_EXISTING) != 0; if (trayKeep(now) || !now.empty()) trayTell(); return ok;
}

// ---- making a change ----
struct Turn { HANDLE h = CreateMutex(0, FALSE, L"Local\\StormDock Windows Icons"); bool got; Turn(DWORD ms) { DWORD r = h ? WaitForSingleObject(h, ms) : WAIT_FAILED; got = r == WAIT_OBJECT_0 || r == WAIT_ABANDONED; } ~Turn() { if (got) ReleaseMutex(h); if (h) CloseHandle(h); } };        // one StormDock at a time
static int steps; static void step() { steps++; if (sysStep) sysStep(steps); }
static void tellWindows() { SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST | SHCNF_FLUSHNOWAIT, 0, 0); for (auto& p : placesAll()) if (isFolder(p.first)) { Str f = folderIni(p.first); if (f.empty()) continue; f.resize(f.rfind(L'\\')); SHChangeNotify(SHCNE_UPDATEITEM, SHCNF_PATH | SHCNF_FLUSHNOWAIT, f.c_str(), 0); SHChangeNotify(SHCNE_ATTRIBUTES, SHCNF_PATH | SHCNF_FLUSHNOWAIT, f.c_str(), 0); } DWORD_PTR r; SendMessageTimeout(HWND_BROADCAST, WM_SETTINGCHANGE, SPI_SETICONS, 0, SMTO_ABORTIFHUNG | SMTO_NOTIMEOUTIFNOTHUNG, 200, &r); }
static bool writeAll(const Vals& v, bool check) { bool ok = true; for (auto& x : v) if (!readVal(x.key, x.name).like(x)) { ok &= writeVal(x); step(); } else if (x.state == 0) writeVal(x); if (check) for (auto& x : v) if (!binNow(x)) ok &= readVal(x.key, x.name).like(x); return ok; }
static bool putBack(Vals to) {          // writes down where it's going first, so if it's cut short the next start finishes it
    binSettle(to); if (!writeVals(at(UNFINISHED), to, stamp(false))) return false; step(); if (!writeAll(to, true)) return false; RegFlushKey(HKEY_CURRENT_USER); step(); return DeleteFile(at(UNFINISHED).c_str()) != 0;
}
static bool recoverNow(Str& said) {
    if (!PathFileExists(at(UNFINISHED).c_str())) return false; Vals v; bool ok = readVals(at(UNFINISHED), v); if (!ok) { Vals b; if (readVals(at(BEFORE), b)) { for (auto& x : b) if (oursIs(readVal(x.key, x.name))) v.push_back(x); ok = true; } }       // (it's written whole or not at all, so this is only for a failing disk)
    if (ok) { binSettle(v); ok = writeAll(v, true); } if (ok) { RegFlushKey(HKEY_CURRENT_USER); DeleteFile(at(UNFINISHED).c_str()); int n = 0; for (auto& x : readNow()) n += oursIs(x); if (!n) { DeleteFile(at(APPLIED).c_str()); DeleteFile(at(BEFORE).c_str()); } tidyInUse(); tellWindows(); }
    said = ok ? L"The last change to Windows' icons was cut short, so they were put back to how they should be." : L"The last change to Windows' icons was cut short and couldn't be put right. Settings \u203A Windows Customization \u203A System Icons has Put Back."; return true;
}
bool sysRecover(Str& said) { if (!PathFileExists(at(UNFINISHED).c_str())) return false; Turn t(0); return t.got && recoverNow(said); }

// First.txt: written before StormDock's first change and never again. If it's gone while StormDock's icons are on, what's there now isn't the person's own, so it comes from the copy in the backup folder, or from Before.txt.
static bool firstRecord(const Vals& now, Str& err) {
    Vals v; if (readVals(at(FIRST), v)) return true; if (PathFileExists(at(FIRST).c_str())) MoveFileEx(at(FIRST).c_str(), (at(L"First (Damaged) ") + stamp(true) + L".txt").c_str(), 0); bool ours = false; for (auto& x : now) ours |= oursIs(x); Str when = stamp(false);
    if (ours) { std::vector<Str> found; for (auto& p : backupPlaces()) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((p + L"\\Windows Icons\\First \?\?\?\?-\?\?-\?\? \?\?-\?\?-\?\?.txt").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue; do found.push_back(p + L"\\Windows Icons\\" + f.cFileName); while (FindNextFile(h, &f)); FindClose(h); } std::sort(found.begin(), found.end(), [](const Str& a, const Str& b) { return leaf(a) > leaf(b); }); for (auto& f : found) if (readVals(f, v, &when)) return writeVals(at(FIRST), v, when) || (err = L"The record of your icons couldn't be written.", false); }
    v = now; Vals own = windowsOwn(), b; readVals(at(BEFORE), b); for (auto& x : v) if (oursIs(x)) { if (Val* k = find(b, x.key, x.name)) x = *k; else x = *find(own, x.key, x.name); }
    if (!writeVals(at(FIRST), v, when)) { err = L"The record of your icons couldn't be written to:\n" + sysStateDir(); return false; } if (!backupBeside(L"Windows Icons\\First " + stamp(true) + L".txt", toText(v, when))) { DeleteFile(at(FIRST).c_str()); err = L"The second record of your icons couldn't be written to:\n" + backupFolder(); return false; } return true;
}
static bool folderIsOurs() { return has(readVal(SHELLICONS, L"3", HKEY_LOCAL_MACHINE).text(), L"\\StormDock Windows Icons\\Folder "); }
static Str folderFile() { Str t = expand(readVal(SHELLICONS, L"3", HKEY_LOCAL_MACHINE).text()); return t.substr(0, t.rfind(L',')); }
static bool folderSame(const Str& f) { std::string a, b; return folderIsOurs() && getFile(f, a, 8 << 20) && getFile(folderFile(), b, 8 << 20) && a == b; }        // it's on already: no need to ask for an administrator again
static int asAdmin(HWND h, const Str& args) {       // 0 done, 1 no permission, 2 it didn't work
    wchar_t me[MAX_PATH]; GetModuleFileName(0, me, MAX_PATH); SHELLEXECUTEINFO s{ sizeof s, SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI, h, L"runas", me, args.c_str() }; if (!ShellExecuteEx(&s)) return GetLastError() == ERROR_CANCELLED ? 1 : 2; DWORD c = 1; if (s.hProcess) { WaitForSingleObject(s.hProcess, 60000); GetExitCodeProcess(s.hProcess, &c); CloseHandle(s.hProcess); } return c ? 2 : 0;
}

SysLook sysLook(const SysPlan& plan) {
    SysLook k; Pack p = openPack(plan.pack); Vals b; k.before = readVals(at(BEFORE), b); Vals f; k.first = readVals(at(FIRST), f, &k.firstWhen); if (k.first) for (auto& x : f) { Val* q = find(b, x.key, x.name), n = readVal(x.key, x.name); k.differs |= !binNow(x) && !(oursIs(n) && q ? *q : n).like(x); } k.folder = folderIsOurs(); Str a; std::set<Str> put; if (readTextFile(at(APPLIED), a, 1 << 20)) for (auto& l0 : split(a, L'\n')) { Str l = l0; while (!l.empty() && l.back() == L'\r') l.pop_back(); if (!l.compare(0, 5, L"Pack=")) k.pack = l.substr(5); else if (!l.compare(0, 5, L"When=")) k.when = l.substr(5); else if (!l.compare(0, 5, L"Slot=")) put.insert(l.substr(5)); }
    for (auto& s : sysSlots) {
        SysRow r; auto v = placesOf(s, r.why); r.can = s.kind == SK_FOLDER || s.kind == SK_TRAY || !v.empty(); auto o = plan.own.find(s.id); if (r.can) { if (o != plan.own.end()) { if (o->second == L"-") r.from = 0; else if (shows(o->second)) { r.from = 2; r.spec = o->second; } else r.why = L"Its picture is gone"; } else { r.spec = match(p, s); r.from = !r.spec.empty(); } }
        r.now = usualOf(s); if (s.kind == SK_TYPE && v.empty()) r.now = L"*" + Str(s.where).substr(0, Str(s.where).find(L'=')); if (s.kind == SK_FOLDER) { Str t = readVal(SHELLICONS, L"3", HKEY_LOCAL_MACHINE).text(); if (!t.empty()) r.now = t; r.ours = k.folder; } else if (s.kind == SK_TRAY) { if (PathFileExists(trayFile(s.id).c_str())) { r.now = trayFile(s.id); r.ours = true; } } else for (auto& q : v) { Val x = readVal(q.first, q.second); if (!x.text().empty()) { r.now = expand(x.text()); r.ours |= oursIs(x); break; } }
        k.ours += r.ours; if (!r.ours && r.can && put.count(s.id)) k.lost++; k.rows.push_back(r);
    } return k;
}

static void forget(bool all) { DeleteFile(at(BEFORE).c_str()); DeleteFile(at(L"Put Back What I Had.reg").c_str()); DeleteFile(at(L"Put Back Windows' Own Icons.reg").c_str()); if (all) DeleteFile(at(APPLIED).c_str()); }        // Windows has none of StormDock's icons now. First.txt stays
SysDone sysApply(const SysPlan& plan, const SysLook& look, bool folder, HWND h) {
    SysDone d; Turn turn(10000); if (!turn.got) { d.err = L"Another StormDock is changing Windows' icons. Try again in a moment."; return d; } steps = 0; Str s0; recoverNow(s0); if (PathFileExists(at(UNFINISHED).c_str())) { d.err = s0; return d; }
    SHCreateDirectoryEx(0, sysStateDir().c_str(), 0); Vals now = readNow(), before; if (!firstRecord(now, d.err)) return d; step();
    // The icons themselves, in a folder of their own: nothing Windows uses now is touched
    Str part = stamp(true) + L" " + num((int)(GetTickCount() % 1000)), dir = at(L"In Use\\") + part; SHCreateDirectoryEx(0, dir.c_str(), 0); std::map<Str, Str> made, tray; Str folderIco;
    for (int i = 0; i < sysSlotCount && i < (int)look.rows.size(); i++) { auto& r = look.rows[i]; auto& s = sysSlots[i]; if (!r.from || !r.can || s.kind == SK_FOLDER && !folder) continue; Str f = dir + L"\\" + s.id + L".ico"; if (!makeIco(r.spec, f)) { d.err = Str(L"The picture for ") + s.name + L" couldn't be read:\n" + r.spec + L"\n\nNothing was changed. Choose another one for it."; clearFolder(dir); return d; } if (s.kind == SK_FOLDER) folderIco = f; else (s.kind == SK_TRAY ? tray : made)[s.id] = f; } step();
    // What was there before StormDock's icons. One that's StormDock's now keeps what is written down for it already
    Vals was; readVals(at(BEFORE), was); Vals own = windowsOwn(); before = now; for (auto& x : before) { Val* k = find(was, x.key, x.name); if (k) x.touched = k->touched; if (oursIs(x)) { bool t = x.touched; x = k ? *k : *find(own, x.key, x.name); x.touched = t || true; } }
    Vals to = now; for (size_t i = 0; i < to.size(); i++) if (oursIs(to[i])) to[i] = before[i];
    for (auto& s : sysSlots) { auto m = made.find(s.id); if (m == made.end()) continue; Str why; for (auto& q : placesOf(s, why)) { if (Val* x = find(to, q.first, q.second)) x->set(m->second + L",0"); if (Val* x = find(before, q.first, q.second)) x->touched = true; } d.count++; }
    if (made.count(L"bin-empty") || made.count(L"bin-full")) { Str bk = DESK + BIN + L"\\DefaultIcon"; Val* n = find(to, bk, L""), * u = find(to, bk, binFull() ? L"full" : L"empty"); if (u->state == 2) { n->state = 2; n->type = u->type; n->data = u->data; } find(before, bk, L"")->touched = true; }
    Vals first; readVals(at(FIRST), first); bool differs = false; for (auto& x : before) if (Val* k = find(first, x.key, x.name)) differs |= !binNow(x) && !k->like(x); Str when = stamp(false), name = stamp(true); Vals changed; for (auto& x : before) if (x.touched) changed.push_back(x); Vals usual; for (auto& x : changed) usual.push_back(*find(own, x.key, x.name));
    if (!writeVals(at(BEFORE), before, when) || !regFile(at(L"Put Back What I Had.reg"), changed) || !regFile(at(L"Put Back Windows' Own Icons.reg"), usual) || differs && !backupBeside(L"Windows Icons\\Icons " + name + L".txt", toText(before, when))) { d.err = L"The record of your icons couldn't be written, so nothing was changed. Check that the drive isn't full."; clearFolder(dir); return d; }
    writeSafe(at(L"Read Me.txt"), L"StormDock keeps Windows' icon settings here, so they can always be put back.\r\n\r\nIn StormDock: Settings > Windows Customization > System Icons > Put Back.\r\n\r\nIf StormDock won't start: double-click \"Put Back What I Had.reg\" or \"Put Back Windows' Own Icons.reg\", choose Yes, then sign out of Windows and in again. For Documents, Downloads, Music, Pictures and Videos: right-click the folder, then Properties > Customize > Change Icon > Restore Defaults.\r\n\r\nThe icons Windows is using are in the In Use folder. Put Windows' icons back before you delete it.\r\n"); step();
    if (!writeVals(at(UNFINISHED), now, when)) { d.err = L"StormDock couldn't write down what it was about to do, so nothing was changed."; clearFolder(dir); return d; } step();
    bool ok = writeAll(to, true); Str ap = L"Pack=" + plan.pack + L"\r\nWhen=" + when + L"\r\n"; for (auto* g : { &made, &tray }) for (auto& m : *g) ap += L"Slot=" + m.first + L"\r\n"; ok = ok && writeSafe(at(APPLIED), ap); step(); if (ok) { RegFlushKey(HKEY_CURRENT_USER); ok = DeleteFile(at(UNFINISHED).c_str()) != 0; }
    if (!ok) { recoverNow(s0); d.count = 0; d.err = L"Windows wouldn't take one of the changes. " + s0; return d; } step(); if (trayPut(tray)) d.count += (int)tray.size(); else d.err = L"Some of the icons beside the clock couldn't be put in place. The other icons are on."; step();
    if (folderIsOurs() && folderIco.empty()) { int r = asAdmin(h, L"--windows-icons-folder clear"); if (r == 1) d.declined = true; else if (r) d.err = L"Ordinary folders couldn't be put back. The other icons are on."; }
    if (!folderIco.empty() && !folderSame(folderIco)) { int r = asAdmin(h, L"--windows-icons-folder set \"" + folderIco + L"\""); if (!r) d.count++; else if (r == 1) d.declined = true; else d.err = L"Ordinary folders couldn't be changed. The other icons are on."; } d.ok = true;
    if (made.empty() && !folderIsOurs() && !look.lost) forget(tray.empty()); tidyInUse(); tellWindows(); return d;
}

SysDone sysRestore(int which, HWND h, bool mayAsk) {
    SysDone d; Turn turn(which == SR_UNINSTALL ? 30000 : 10000); if (!turn.got) { d.err = L"Another StormDock is changing Windows' icons. Try again in a moment."; return d; } steps = 0; Str s0; bool cut = recoverNow(s0); if (cut && PathFileExists(at(UNFINISHED).c_str())) DeleteFile(at(UNFINISHED).c_str());        // (this puts everything back in any case)
    Vals now = readNow(), before, from, to; readVals(at(BEFORE), before); Vals own = windowsOwn(); if (which == SR_FIRST && !readVals(at(FIRST), from)) { d.err = L"The first record of your icons can't be read. The others still can."; return d; } if (which == SR_WINDOWS) from = own;
    for (auto& x : now) { Val* k = find(before, x.key, x.name); bool ours = oursIs(x), touched = k && k->touched; if (which == SR_UNINSTALL ? !ours && !binNow(x) : which == SR_WINDOWS ? !ours && !touched && fileTypeKey(x.key) : which == SR_FIRST ? false : !ours && !touched) continue;       // what StormDock never changed is left alone, and an uninstall leaves what someone has changed since
        Val* t = which == SR_FIRST || which == SR_WINDOWS ? find(from, x.key, x.name) : k; if (which == SR_UNINSTALL && binNow(x) && !ours) continue; Val y = t ? *t : *find(own, x.key, x.name); if (oursIs(y)) y = *find(own, x.key, x.name); to.push_back(y); if (!y.like(x)) d.count++; }
    SHCreateDirectoryEx(0, sysStateDir().c_str(), 0); if (!to.empty() && !putBack(to)) { d.err = L"Not every icon could be put back. StormDock tries again when it next starts. You can also double-click a .reg file in:\n" + sysStateDir(); return d; } step();
    if (folderIsOurs()) { int r = mayAsk ? asAdmin(h, L"--windows-icons-folder clear") : 1; if (r == 1) d.declined = true; else if (r) d.err = L"Ordinary folders couldn't be put back."; else d.count++; } if (int n = trayKeep({})) { d.count += n; trayTell(); }
    int left = 0; for (auto& x : readNow()) left += oursIs(x); if (!left) { for (auto n : { APPLIED, BEFORE }) DeleteFile(at(n).c_str()); DeleteFile(at(L"Put Back What I Had.reg").c_str()); DeleteFile(at(L"Put Back Windows' Own Icons.reg").c_str()); } tidyInUse(); tellWindows(); d.ok = !left && d.err.empty(); return d;
}

static SysDone trayOne(const SysRow& r, const Str& id, bool put) {         // none of Windows' settings are involved
    SysDone d; Turn turn(10000); if (!turn.got) { d.err = L"Another StormDock is changing Windows' icons. Try again in a moment."; return d; } if (put) { if (!r.from) { d.err = L"There's no picture for that one yet."; return d; } Str t = at(L"New Clock Icon.ico"); SHCreateDirectoryEx(0, at(L"Tray").c_str(), 0); if (!makeIco(r.spec, t) || !MoveFileEx(t.c_str(), trayFile(id).c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFile(t.c_str()); RemoveDirectory(at(L"Tray").c_str()); d.err = L"Its picture couldn't be read or put in place:\n" + r.spec; return d; } }
    else if (!DeleteFile(trayFile(id).c_str()) && GetLastError() != ERROR_FILE_NOT_FOUND) { d.err = L"Something is using that icon. Try again in a moment."; return d; } else RemoveDirectory(at(L"Tray").c_str());        // (only when it's empty)
    Str a, o, slots; readTextFile(at(APPLIED), a, 1 << 20); for (auto& l0 : split(a, L'\n')) { Str l = l0; while (!l.empty() && l.back() == L'\r') l.pop_back(); if (l.compare(0, 5, L"Slot=")) o += l + L"\r\n"; else if (l.substr(5) != id) slots += l + L"\r\n"; } if (o.empty()) o = L"Pack=\r\nWhen=" + stamp(false) + L"\r\n"; if (put) slots += L"Slot=" + id + L"\r\n"; if (slots.empty()) DeleteFile(at(APPLIED).c_str()); else writeSafe(at(APPLIED), o + slots);
    trayTell(); d.ok = true; d.count = 1; return d;
}
SysDone sysApplyOne(const SysPlan& plan, const Str& id, bool put, HWND h) {      // the same careful way as all of them at once: what's on now goes along as it is
    SysLook k = sysLook(plan); SysPlan p = plan; bool folder = false, others = false, fromPack = false; SysDone d; Str had = k.pack; for (int i = 0; i < sysSlotCount; i++) if (id == sysSlots[i].id && sysSlots[i].kind == SK_TRAY) return trayOne(k.rows[i], id, put);
    for (int i = 0; i < sysSlotCount; i++) { auto& s = sysSlots[i]; auto& r = k.rows[i]; if (id == s.id) { if (put && !r.from) { d.err = L"There's no picture for that one yet."; return d; } fromPack = r.from == 1; if (!put) r.from = 0; } else if (r.ours && shows(r.now)) { r.from = 2; r.spec = r.now; r.can = others = true; } else r.from = 0; if (s.kind == SK_FOLDER) folder = r.from > 0; }
    p.pack = !put ? had : fromPack && (!others || had == plan.pack) ? plan.pack : Str(); d = sysApply(p, k, folder, h); if (d.ok) d.count = 1; return d;
}

// ---- a pack of one's own ----
static const wchar_t* const ABOUT = L"Icon Pack.txt"; static const wchar_t* const GROUPS[] = { L"Desktop", L"Folders", L"Drives", L"Files", L"Beside The Clock" };
SysAbout sysPackAbout(const Str& dir, const wchar_t* file) {
    SysAbout a; Str t; if (!readTextFile(dir + L"\\" + file, t, 65536)) return a; for (auto& l : split(t, L'\n')) { size_t q = l.find(L'='); if (q == Str::npos || l[0] == L';') continue; Str n = l.substr(0, q), v = l.substr(q + 1); for (auto* s : { &n, &v }) { for (auto& c : *s) if (c < 32) c = L' '; while (!s->empty() && s->back() == L' ') s->pop_back(); while (!s->empty() && (*s)[0] == L' ') s->erase(0, 1); } if (v.size() > 200) v.resize(200); if (same(n, L"Name")) a.name = v; else if (same(n, L"Made By")) a.by = v; else if (same(n, L"About")) a.about = v; } return a;
}
SysDone sysMake(const Str& dir, const SysPlan& plan, int kind, const Str& name) {
    SysDone d; SysLook k = kind == SM_BLANK ? SysLook() : sysLook(plan); Str list; bool ok = true; int g = -1;
    for (int i = 0; i < sysSlotCount; i++) {
        auto& s = sysSlots[i]; if (s.group != g) { g = s.group; list += L"\r\n" + Str(GROUPS[g]) + L"\r\n"; if (kind != SM_CHOSEN) ok &= SHCreateDirectoryEx(0, (dir + L"\\" + GROUPS[g]).c_str(), 0) == ERROR_SUCCESS; } list += L"    " + slotFile(s) + L"\r\n"; if (kind == SM_BLANK) continue;
        auto& r = k.rows[i]; Str f = r.from ? r.spec : kind == SM_FILLED ? r.now : Str(); if (f.empty() || f[0] == L'*' || !shows(f)) continue; SHCreateDirectoryEx(0, (dir + L"\\" + GROUPS[g]).c_str(), 0); if (makeIco(f, dir + L"\\" + GROUPS[g] + L"\\" + slotFile(s) + L".ico")) d.count++; else ok = false;
    }
    ok &= writeSafe(dir + L"\\" + ABOUT, L"[Icon Pack]\r\nName=" + name + L"\r\nMade By=\r\nAbout=\r\n");
    ok &= writeSafe(dir + L"\\Read Me.txt", L"An icon pack for StormDock's System Icons.\r\n\r\n1.  Put your pictures in these folders, named as in the list below. For example: Desktop\\This PC.ico\r\n2.  Use .ico files, or .png pictures of 256 x 256 with a see-through background. An .ico looks best when it also has 16, 20, 24, 32 and 48.\r\n3.  Make only the ones you want. Windows keeps its own icon for the rest.\r\n4.  Open Icon Pack.txt and fill in the pack's name, and yours if you like.\r\n5.  In StormDock: Settings > Windows Customization > System Icons > Add A Pack. Choose this folder, or a .zip of it.\r\n\r\nSharing it: only share icons you made or may pass on. Icons taken from Windows belong to Microsoft"
        + Str(kind == SM_FILLED ? L", and the ones this template started with are Windows' own, or from the pack you had chosen. Replace or delete them first" : L"") + L".\r\n\r\nThe names\r\n" + list);
    d.ok = ok; if (!ok) d.err = L"Not everything could be written to:\n" + dir; return d;
}

// ---- ordinary folders: one setting for the whole PC, so an administrator has to say yes ----
// The icon goes where every account can read it and only an administrator can change it.
static Str sharedDir() { PWSTR p = 0; Str s; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramData, 0, 0, &p))) s = Str(p) + L"\\StormDock Windows Icons"; CoTaskMemFree(p); return s; }
static bool sharedReady(const Str& d) {
    PSECURITY_DESCRIPTOR sd = 0; if (!ConvertStringSecurityDescriptorToSecurityDescriptor(L"O:BAG:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;0x1200a9;;;BU)", SDDL_REVISION_1, &sd, 0)) return false; SECURITY_ATTRIBUTES a{ sizeof a, sd, FALSE }; bool ok = CreateDirectory(d.c_str(), &a) != 0; LocalFree(sd); if (ok) return true; if (GetLastError() != ERROR_ALREADY_EXISTS) return false;
    DWORD at_ = GetFileAttributes(d.c_str()); if (at_ == INVALID_FILE_ATTRIBUTES || !(at_ & FILE_ATTRIBUTE_DIRECTORY) || at_ & FILE_ATTRIBUTE_REPARSE_POINT) return false; PSID o = 0; PSECURITY_DESCRIPTOR s2 = 0; if (GetNamedSecurityInfo(d.c_str(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &o, 0, 0, 0, &s2)) return false; ok = IsWellKnownSid(o, WinBuiltinAdministratorsSid) || IsWellKnownSid(o, WinLocalSystemSid); LocalFree(s2); return ok;        // one somebody else made isn't trusted
}
static int folderAdmin(const Str& what, const Str& file) {
    if (!IsUserAnAdmin()) return 3; Str d = sharedDir(), note = d + L"\\Before.txt"; auto icons = [&](const Str& but) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((d + L"\\Folder *.ico").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do if (!same(f.cFileName, but)) DeleteFile((d + L"\\" + f.cFileName).c_str()); while (FindNextFile(h, &f)); FindClose(h); };
    if (what == L"set") {
        std::string b; int w; if (!same(PathFindExtension(file.c_str()), L".ico") || !getFile(file, b, 8 << 20) || !icoWhole(b, w) || !sharedReady(d)) return 4; Val now = readVal(SHELLICONS, L"3", HKEY_LOCAL_MACHINE); if (!folderIsOurs()) { Str t = num(now.state) + L"|" + num((int)now.type) + L"|" + hex(now.data) + L"|" + num(now.missing) + L"\r\n", r; if (!writeSafe(note, t) || !readTextFile(note, r) || r != t) return 5; }
        Str n = L"Folder " + stamp(true) + L".ico"; if (!putFile(d + L"\\" + n, b)) return 6; Val v; v.key = SHELLICONS; v.name = L"3"; v.set(d + L"\\" + n + L",0"); if (!writeVal(v, HKEY_LOCAL_MACHINE)) { DeleteFile((d + L"\\" + n).c_str()); return 7; } icons(n); return 0;
    }
    if (what != L"clear") return 2; if (!folderIsOurs()) return 0; Val v; v.key = SHELLICONS; v.name = L"3"; v.missing = 1; Str t; if (sharedReady(d) && readTextFile(note, t)) { auto f = split(t, L'|'); if (f.size() == 4 && f[0] == L"2") { v.state = 2; v.missing = 0; v.type = (DWORD)_wtoi(f[1].c_str()); for (size_t i = 0; i + 1 < f[2].size(); i += 2) v.data += (char)wcstol(f[2].substr(i, 2).c_str(), 0, 16); } else if (!f.empty() && f[0] == L"1") v.missing = 0; } if (!writeVal(v, HKEY_LOCAL_MACHINE)) return 7; icons(L""); DeleteFile(note.c_str()); RemoveDirectory(d.c_str()); return 0;
}

// StormDock.exe --windows-icons before | first | windows | uninstall [ask]. Nothing else of StormDock starts, so it works when the rest won't
bool sysIconsArg(PWSTR* a, int n, int& code) {
    if (n < 3) return false; Str k = a[1], v = a[2]; if (k == L"--windows-icons-folder") { code = folderAdmin(v, n > 3 ? a[3] : L""); return true; } if (k != L"--windows-icons") return false; HRESULT co = CoInitializeEx(0, COINIT_APARTMENTTHREADED); int w = v == L"before" ? SR_BEFORE : v == L"first" ? SR_FIRST : v == L"windows" ? SR_WINDOWS : v == L"uninstall" ? SR_UNINSTALL : -1; code = 2;
    if (w >= 0) { bool quiet = w == SR_UNINSTALL || n > 3 && !wcscmp(a[3], L"quiet"); SysDone d = sysRestore(w, 0, w != SR_UNINSTALL || n > 3 && !wcscmp(a[3], L"ask")); code = d.ok ? 0 : 1; if (!quiet) MessageBox(0, d.ok ? L"Windows' icons were put back. If some still look the same, sign out of Windows and in again." : d.err.c_str(), L"StormDock", d.ok ? MB_OK : MB_ICONWARNING); } if (SUCCEEDED(co)) CoUninitialize(); return true;
}
