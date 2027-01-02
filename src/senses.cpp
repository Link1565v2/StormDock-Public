// How the way back is kept safe: see sysicons.cpp, which this follows. The folders are %LOCALAPPDATA%\StormDock Windows Sounds and ... Cursors. One more
// file here, "Put.txt", says what StormDock itself wrote, as "no sound" has no file of StormDock's to know it by.
#include "senses.h"
#include "valkeep.h"
#include <mmsystem.h>
#include <mmreg.h>
#include <msacm.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wtsapi32.h>

void (*senseStep)(int) = 0;
Str lower(Str); void background(std::function<void()>);        // desktop.cpp
static bool byName(const Str& a, const Str& b) { int c = StrCmpLogicalW(a.c_str(), b.c_str()); return c ? c < 0 : a < b; }
static std::vector<Str> parts(const Str& s, wchar_t by) { std::vector<Str> v; for (size_t p = 0;;) { size_t e = s.find(by, p); v.push_back(s.substr(p, e == Str::npos ? e : e - p)); if (e == Str::npos) return v; p = e + 1; } }        // (split leaves the empty ones out)
static Str extOf(const Str& f) { return lower(PathFindExtension(f.c_str())); }
static Str stemOf(const Str& f) { Str n = leaf(f); return n.substr(0, n.size() - wcslen(PathFindExtension(n.c_str()))); }
static bool fileOf(int kind, const Str& f) { Str e = extOf(f); return kind == SE_CURSORS ? e == L".cur" || e == L".ani" : e == L".wav" || e == L".mp3" || e == L".wma" || e == L".m4a" || e == L".flac"; }
static bool listOf(const Str& f) { Str e = extOf(f); return e == L".theme" || e == L".inf"; }        // says which file is for what

const wchar_t* const senseGroups[] = { L"Signing In", L"Messages", L"Notifications", L"Devices And Power", L"Windows And Menus", L"File Explorer", L"Pointing", L"Waiting", L"Moving And Resizing", L"Other" };
const SenseSlot senseSlots[] = {
    { L"sign-in", L"Signing In", SE_SOUNDS, 0, L"", L"windowsstart|startwindows|startup|sysstart|systemstart|start|windowsstartup|signin|signingin" },
    { L"beep", L"Default Beep", SE_SOUNDS, 1, L".Default\\.Default", L"default|defaultsound|defau|defaultbeep" },
    { L"asterisk", L"Asterisk", SE_SOUNDS, 1, L".Default\\SystemAsterisk", L"asterisk|aster|information" },
    { L"exclamation", L"Exclamation", SE_SOUNDS, 1, L".Default\\SystemExclamation", L"exclamation|excla|exclaim|warning" },
    { L"critical-stop", L"Critical Stop", SE_SOUNDS, 1, L".Default\\SystemHand", L"criticalstop|critstop|criti|critical|stop" },
    { L"question", L"Question", SE_SOUNDS, 1, L".Default\\SystemQuestion", L"question|quest" },
    { L"program-error", L"Program Error", SE_SOUNDS, 1, L".Default\\AppGPFault", L"programerror|error" },
    { L"permission", L"Permission Prompt", SE_SOUNDS, 1, L".Default\\WindowsUAC", L"useraccountcontrol|uac|permissionprompt" },
    { L"notification", L"Notification", SE_SOUNDS, 2, L".Default\\Notification.Default", L"notification|notify" },
    { L"tray-notification", L"Tray Notification", SE_SOUNDS, 2, L".Default\\SystemNotification", L"balloon|systemnotification|traynotification" },
    { L"mail", L"New Mail", SE_SOUNDS, 2, L".Default\\Notification.Mail", L"newmailnotification|notificationmail" },
    { L"mail-old", L"New Mail (Classic)", SE_SOUNDS, 2, L".Default\\MailBeep", L"newmail|nmail|mailb|mailbeep|mail|newemail" },
    { L"message", L"Instant Message", SE_SOUNDS, 2, L".Default\\Notification.IM", L"instantmessage|newmessage" },
    { L"text-message", L"Text Message", SE_SOUNDS, 2, L".Default\\Notification.SMS", L"textmessage|sms" },
    { L"reminder", L"Calendar Reminder", SE_SOUNDS, 2, L".Default\\Notification.Reminder", L"calendarreminder|reminder|calendar" },
    { L"device-connect", L"Device Connected", SE_SOUNDS, 3, L".Default\\DeviceConnect", L"deviceconnect|deviceconnected|hardwareinsert" },
    { L"device-disconnect", L"Device Disconnected", SE_SOUNDS, 3, L".Default\\DeviceDisconnect", L"devicedisconnect|devicedisconnected|hardwareremove" },
    { L"device-fail", L"Device Didn't Connect", SE_SOUNDS, 3, L".Default\\DeviceFail", L"devicefail|devicefailedtoconnect|hardwarefail|devicedidntconnect" },
    { L"battery-low", L"Low Battery", SE_SOUNDS, 3, L".Default\\LowBatteryAlarm", L"lowbattery|batterylow|lowbatteryalarm" },
    { L"battery-critical", L"Very Low Battery", SE_SOUNDS, 3, L".Default\\CriticalBatteryAlarm", L"criticalbattery|batterycritical|criticalbatteryalarm|verylowbattery" },
    { L"printed", L"Printing Finished", SE_SOUNDS, 3, L".Default\\PrintComplete", L"printcomplete|printingfinished" },
    { L"open", L"Program Opened", SE_SOUNDS, 4, L".Default\\Open", L"openprogram|open|programopened" },
    { L"close", L"Program Closed", SE_SOUNDS, 4, L".Default\\Close", L"closeprogram|close|closp|programclosed" },
    { L"maximize", L"Maximise", SE_SOUNDS, 4, L".Default\\Maximize", L"maximize|maximise|maxim" },
    { L"minimize", L"Minimise", SE_SOUNDS, 4, L".Default\\Minimize", L"minimize|minimise|minim" },
    { L"restore-up", L"Restore Up", SE_SOUNDS, 4, L".Default\\RestoreUp", L"restoreup|restu" },
    { L"restore-down", L"Restore Down", SE_SOUNDS, 4, L".Default\\RestoreDown", L"restoredown|restd" },
    { L"menu-popup", L"Menu Opened", SE_SOUNDS, 4, L".Default\\MenuPopup", L"menupopup|menup|popupmenu|menuopened" },
    { L"menu-command", L"Menu Command", SE_SOUNDS, 4, L".Default\\MenuCommand", L"menucommand|menucmd|menuc" },
    { L"recycle", L"Empty Recycle Bin", SE_SOUNDS, 5, L"Explorer\\EmptyRecycleBin", L"emptyrecyclebin|recycle|empty|recyclebin|emptytrash" },
    { L"navigate", L"Start Navigation", SE_SOUNDS, 5, L"Explorer\\Navigating", L"navigationstart|startnavigation|navigating" },

    { L"Arrow", L"Normal Select", SE_CURSORS, 6, L"Arrow", L"normalselect|normal|arrow|pointer|default|cursor|main" },
    { L"Hand", L"Link Select", SE_CURSORS, 6, L"Hand", L"linkselect|link|hand" },
    { L"IBeam", L"Text Select", SE_CURSORS, 6, L"IBeam", L"textselect|text|ibeam|beam" },
    { L"Crosshair", L"Precision Select", SE_CURSORS, 6, L"Crosshair", L"precisionselect|precision|crosshair|cross" },
    { L"UpArrow", L"Alternate Select", SE_CURSORS, 6, L"UpArrow", L"alternateselect|alternate|uparrow|up" },
    { L"Help", L"Help Select", SE_CURSORS, 6, L"Help", L"helpselect|helpsel|help" },
    { L"AppStarting", L"Working", SE_CURSORS, 7, L"AppStarting", L"workinginbackground|working|appstarting|work|app|background" },
    { L"Wait", L"Busy", SE_CURSORS, 7, L"Wait", L"busy|loading" },
    { L"No", L"Unavailable", SE_CURSORS, 7, L"No", L"unavailable|unavailiable|unavail|no" },
    { L"SizeNS", L"Vertical Resize", SE_CURSORS, 8, L"SizeNS", L"verticalresize|vertical|vert|resizeupanddown|resizevertical|sizens|ns" },
    { L"SizeWE", L"Horizontal Resize", SE_CURSORS, 8, L"SizeWE", L"horizontalresize|horizontal|horz|resizeacross|resizehorizontal|sizewe|ew|we" },
    { L"SizeNWSE", L"Diagonal Resize 1", SE_CURSORS, 8, L"SizeNWSE", L"diagonalresize1|resizediagonal1|diagonal1|dgn1|diag1|sizenwse|nwse" },
    { L"SizeNESW", L"Diagonal Resize 2", SE_CURSORS, 8, L"SizeNESW", L"diagonalresize2|resizediagonal2|diagonal2|dgn2|diag2|sizenesw|nesw" },
    { L"SizeAll", L"Move", SE_CURSORS, 8, L"SizeAll", L"move|sizeall" },
    { L"NWPen", L"Handwriting", SE_CURSORS, 9, L"NWPen", L"handwriting|nwpen|pen" },
    { L"Pin", L"Location Select", SE_CURSORS, 9, L"Pin", L"locationselect|location|pin" },
    { L"Person", L"Person Select", SE_CURSORS, 9, L"Person", L"personselect|person" },
};
const int senseSlotCount = ARRAYSIZE(senseSlots);
static const SenseSlot* slotOf(int kind, const Str& id) { for (auto& s : senseSlots) if (s.kind == kind && same(s.id, id)) return &s; return 0; }
static const wchar_t* const ORDER[] = { L"Arrow", L"Help", L"AppStarting", L"Wait", L"Crosshair", L"IBeam", L"NWPen", L"No", L"SizeNS", L"SizeWE", L"SizeNWSE", L"SizeNESW", L"SizeAll", L"UpArrow", L"Hand", L"Pin", L"Person" };       // how Windows lists the cursors of a scheme

static const struct { const wchar_t* one, * folder, * plan, * about, * state, * low; } K[] = { { L"Sound", L"Sounds", L"Choices.txt", L"Sound Pack.txt", L"StormDock Windows Sounds", L"sound" }, { L"Cursor", L"Cursors", L"Choices.txt", L"Cursor Pack.txt", L"StormDock Windows Cursors", L"cursor" } };
static Str tidy(Str s) { for (auto& c : s) if (c < 32 || wcschr(L"\\/:*?\"<>|", c)) c = L'-'; if (s.size() > 80) s.resize(80); while (!s.empty() && (s.back() == L' ' || s.back() == L'.')) s.pop_back(); while (!s.empty() && (s[0] == L' ' || s[0] == L'.')) s.erase(0, 1); static const std::set<Str> dev = { L"con", L"prn", L"aux", L"nul" }; return s.empty() ? Str(L"Pack") : dev.count(lower(s)) ? L"_" + s : s; }
Str sensePackDir(int kind, const Str& p) { return dataDir + L"\\" + K[kind].folder + L"\\" + p; }
std::vector<Str> sensePacks(int kind) { std::vector<Str> v; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((sensePackDir(kind, L"") + L"*").c_str(), &f); if (h != INVALID_HANDLE_VALUE) { do if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && f.cFileName[0] != L'.') v.push_back(f.cFileName); while (FindNextFile(h, &f)); FindClose(h); } std::sort(v.begin(), v.end(), byName); return v; }
SysAbout senseAbout(int kind, const Str& dir) { return sysPackAbout(dir, K[kind].about); }

// ---- playing, and reading, a sound ----
static bool mend(std::string& b) {         // the Horror Channel sounds of Plus! 98 say how long a block is as if they were mono, and Windows then won't play them. True if it had to be put right
    for (size_t p = 12; p + 8 <= b.size();) { DWORD z; memcpy(&z, &b[p + 4], 4); if (!b.compare(p, 4, "fmt ")) { if (z < 20 || p + 28 > b.size()) return false; WORD w[10]; memcpy(w, &b[p + 8], 20); int ch = w[1]; if (w[0] != WAVE_FORMAT_IMA_ADPCM || ch < 1 || ch > 2 || w[7] != 4 || w[6] <= 4 * ch) return false; int each = (w[6] - 4 * ch) * 8 / (4 * ch) + 1; if (w[9] == each) return false; DWORD hz; memcpy(&hz, w + 2, 4); DWORD avg = (DWORD)((ULONGLONG)hz * w[6] / each); w[9] = (WORD)each; memcpy(w + 4, &avg, 4); memcpy(&b[p + 8], w, 20); return true; } p += 8 + (size_t)z + (z & 1); } return false;
}
static bool wavWhole(const std::string& b) {        // a real .wav, in a form this Windows can play
    if (b.size() < 44 || b.compare(0, 4, "RIFF") || b.compare(8, 4, "WAVE")) return false; const WAVEFORMATEX* f = 0; WAVEFORMATEXTENSIBLE x{}; bool data = false;
    for (size_t p = 12; p + 8 <= b.size() && !(f && data);) { DWORD z = *(DWORD*)&b[p + 4]; if (!b.compare(p, 4, "fmt ")) { if (z < 14 || p + 8 + z > b.size()) return false; memcpy(&x, &b[p + 8], std::min<size_t>(z, sizeof x)); if (z < 18) x.Format.cbSize = 0; else if (18u + x.Format.cbSize > z) return false; f = z < 18 ? &x.Format : (const WAVEFORMATEX*)&b[p + 8]; } else if (!b.compare(p, 4, "data")) data = z > 0; p += 8 + (size_t)z + (z & 1); }
    if (!f || !data || !f->nChannels || f->nChannels > 8 || !f->nSamplesPerSec) return false; if (f->wFormatTag == WAVE_FORMAT_PCM || f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT || f->wFormatTag == WAVE_FORMAT_EXTENSIBLE) return true; WAVEFORMATEX to{}; to.wFormatTag = WAVE_FORMAT_PCM; return !acmFormatSuggest(0, (WAVEFORMATEX*)f, &to, sizeof to, ACM_FORMATSUGGESTF_WFORMATTAG);
}
static bool soundOf(const Str& file, std::string& out) {         // anything else Windows has a reader for, up to a minute of it. Loaded only when it's needed: some versions of Windows come without it
    static HMODULE a = LoadLibraryEx(L"mfplat.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32), r = LoadLibraryEx(L"mfreadwrite.dll", 0, LOAD_LIBRARY_SEARCH_SYSTEM32); if (!a || !r) return false; auto up = (decltype(&MFStartup))GetProcAddress(a, "MFStartup"); auto down = (decltype(&MFShutdown))GetProcAddress(a, "MFShutdown"); auto type = (decltype(&MFCreateMediaType))GetProcAddress(a, "MFCreateMediaType"); auto open = (decltype(&MFCreateSourceReaderFromURL))GetProcAddress(r, "MFCreateSourceReaderFromURL"); if (!up || !down || !type || !open) return false;
    HRESULT co = CoInitializeEx(0, COINIT_MULTITHREADED); if (FAILED(up(MF_VERSION, MFSTARTUP_LITE))) { if (SUCCEEDED(co)) CoUninitialize(); return false; } bool ok = false; std::string pcm; { ComPtr<IMFSourceReader> s; ComPtr<IMFMediaType> t; const DWORD A = (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM;
        if (SUCCEEDED(open(file.c_str(), 0, &s)) && SUCCEEDED(s->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE)) && SUCCEEDED(s->SetStreamSelection(A, TRUE)) && SUCCEEDED(type(&t)) && SUCCEEDED(t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) && SUCCEEDED(t->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM)) && SUCCEEDED(t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16)) && SUCCEEDED(s->SetCurrentMediaType(A, 0, t.Get()))) {
            ComPtr<IMFMediaType> g; UINT32 ch = 0, hz = 0; if (SUCCEEDED(s->GetCurrentMediaType(A, &g))) { g->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &ch); g->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &hz); } ok = ch && ch < 9 && hz; size_t most = (size_t)hz * ch * 2 * 60;
            while (ok) { DWORD fl = 0; ComPtr<IMFSample> q; ComPtr<IMFMediaBuffer> m; BYTE* p = 0; DWORD n = 0; if (FAILED(s->ReadSample(A, 0, 0, &fl, 0, &q)) || fl & MF_SOURCE_READERF_ERROR) { ok = false; break; } if (q && SUCCEEDED(q->ConvertToContiguousBuffer(&m)) && SUCCEEDED(m->Lock(&p, 0, &n))) { pcm.append((char*)p, n); m->Unlock(); } if (pcm.size() > most) ok = false; if (fl & MF_SOURCE_READERF_ENDOFSTREAM) break; }
            if ((ok = ok && !pcm.empty())) { DWORD h[11] = { 0x46464952, (DWORD)(36 + pcm.size()), 0x45564157, 0x20746D66, 16, 1 | ch << 16, hz, hz * ch * 2, ch * 2 | 16 << 16, 0x61746164, (DWORD)pcm.size() }; out.assign((char*)h, 44); out += pcm; }
        } } down(); if (SUCCEEDED(co)) CoUninitialize(); return ok;
}
static bool soundIn(const Str& f, std::string& b, bool* mended = 0) { if (extOf(f) == L".wav" && getFile(f, b, 64 << 20)) { bool m = mend(b); if (mended) *mended = m; if (wavWhole(b)) return true; } return soundOf(f, b); }
bool sensePlayable(const Str& f) { std::string b; return soundIn(f, b); }
void sensePlay(const Str& f) {
    static std::atomic<int> turn{ 0 }; static std::mutex m; static std::string held; int me = ++turn; PlaySound(0, 0, 0); if (f.empty()) return; background([f, me] { std::string b; if (!soundIn(f, b)) return; std::lock_guard<std::mutex> l(m); if (me != turn) return; PlaySound(0, 0, 0); held.swap(b); PlaySound((LPCWSTR)held.data(), 0, SND_MEMORY | SND_ASYNC | SND_NODEFAULT); });
}

// ---- drawing a cursor ----
static HCURSOR cursorOf(const Str& f, int z) {
    if (f.empty()) return 0; if (f[0] != L'*') return (HCURSOR)LoadImage(0, f.c_str(), IMAGE_CURSOR, z, z, LR_LOADFROMFILE); static const std::map<Str, int> in = { { L"Arrow", 100 },{ L"IBeam", 101 },{ L"Wait", 102 },{ L"Crosshair", 103 },{ L"UpArrow", 104 },{ L"SizeNWSE", 105 },{ L"SizeNESW", 106 },{ L"SizeWE", 107 },{ L"SizeNS", 108 },{ L"SizeAll", 109 },{ L"No", 110 },{ L"AppStarting", 111 },{ L"Help", 112 },{ L"NWPen", 113 },{ L"Hand", 114 } };
    if (f == L"*Pin" || f == L"*Person") { HCURSOR s = LoadCursor(0, MAKEINTRESOURCE(f == L"*Pin" ? 32671 : 32672)); return s ? CopyCursor(s) : 0; } auto i = in.find(f.substr(1)); return i == in.end() ? 0 : (HCURSOR)LoadImage(GetModuleHandle(L"user32.dll"), MAKEINTRESOURCE(i->second), IMAGE_CURSOR, z, z, 0);
}
bool cursorPix(const Str& f, int want, Pix& p) {          // drawn on black and on white: what differs is see-through. The parts that turn over what's behind them come out white
    HCURSOR c = cursorOf(f, want); if (!c) return false; HDC d = CreateCompatibleDC(0); std::vector<UINT32> v[2]; bool ok = d != 0;
    for (int i = 0; ok && i < 2; i++) { BITMAPINFO b{}; b.bmiHeader = { sizeof(BITMAPINFOHEADER), want, -want, 1, 32, BI_RGB }; UINT32* px = 0; HBITMAP m = CreateDIBSection(d, &b, DIB_RGB_COLORS, (void**)&px, 0, 0); if (!m) { ok = false; break; } HGDIOBJ o = SelectObject(d, m); for (int k = 0; k < want * want; k++) px[k] = i ? 0xFFFFFF : 0; ok = DrawIconEx(d, 0, 0, c, want, want, 0, 0, DI_NORMAL) != 0; GdiFlush(); v[i].assign(px, px + want * want); SelectObject(d, o); DeleteObject(m); }
    if (d) DeleteDC(d); DestroyCursor(c); if (!ok) return false; p.w = p.h = want; p.px.assign(want * want, 0); int n = 0;
    for (int k = 0; k < want * want; k++) { UINT32 b = v[0][k] & 0xFFFFFF, w = v[1][k] & 0xFFFFFF; int g0 = b >> 8 & 255, g1 = w >> 8 & 255, a = 255 - (g1 - g0); if (g1 < g0) { p.px[k] = 0xFFFFFFFF; n++; continue; } a = std::min(255, std::max(0, a)); if (a) { UINT32 q = (UINT32)a << 24; for (int s = 0; s < 24; s += 8) q |= std::min<UINT32>(a, b >> s & 255) << s; p.px[k] = q; n++; } } return n > 0;
}
static int slope(const Str& f) {        // which way it leans: 1 like \, -1 like /, 0 can't tell
    Pix p; if (!cursorPix(f, 32, p)) return 0; double n = 0, sx = 0, sy = 0, xx = 0, yy = 0, xy = 0; for (int y = 0; y < p.h; y++) for (int x = 0; x < p.w; x++) if (p.px[y * p.w + x] >> 24 > 128) { n++; sx += x; sy += y; xx += x * x; yy += y * y; xy += x * y; } if (n < 8) return 0; double a = xx / n - sx * sx / n / n, b = yy / n - sy * sy / n / n, c = (xy / n - sx * sy / n / n) / sqrt(std::max(.01, a * b)); return c > .5 ? 1 : c < -.5 ? -1 : 0;
}

// ---- which file is for what ----
struct Dir { Str path, rel; std::vector<Str> files, lists; std::map<Str, Str> stem; };         // stem: a file by its name in small letters, without the .wav
static void walk(int kind, const Str& path, const Str& rel, std::vector<Dir>& o, int deep = 0) {
    Dir d{ path, rel }; std::vector<Str> subs; WIN32_FIND_DATA f; HANDLE h = FindFirstFile((path + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; do { Str n = f.cFileName; if (n == L"." || n == L"..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) subs.push_back(n); } else if (fileOf(kind, n)) d.files.push_back(path + L"\\" + n); else if (listOf(n)) d.lists.push_back(path + L"\\" + n); } while (FindNextFile(h, &f)); FindClose(h);
    std::sort(d.files.begin(), d.files.end(), byName); std::sort(subs.begin(), subs.end(), byName); for (auto& p : d.files) d.stem.insert({ lower(stemOf(p)), p }); o.push_back(d); for (auto& s : subs) if (deep < 20) walk(kind, path + L"\\" + s, rel.empty() ? s : rel + L"\\" + s, o, deep + 1);
}
static const SenseSlot* wordFor(int kind, const Str& stem, size_t& cut, bool& wait) {        // "Jazz 04 busy" is Busy, and its first 8 letters are the set's
    Str n; std::vector<size_t> pos; for (size_t i = 0; i < stem.size(); i++) if (iswalnum(stem[i])) { n += (wchar_t)towlower(stem[i]); pos.push_back(i); } const SenseSlot* best = 0; size_t most = 0; wait = false;
    auto fits = [&](const Str& w) { if (w.size() > n.size() || n.compare(n.size() - w.size(), w.size(), w)) return false; size_t p = pos[n.size() - w.size()]; bool edge = !p || !iswalpha(stem[p - 1]) || iswupper(stem[p]) && iswlower(stem[p - 1]) || iswupper(stem[p]) && p + 1 < stem.size() && iswlower(stem[p + 1]); return edge || w.size() >= 5; };
    for (auto& s : senseSlots) if (s.kind == kind) for (auto& w : split(s.words, L'|')) if (w.size() > most && fits(w)) { best = &s; most = w.size(); } if (kind == SE_CURSORS && most < 5 && fits(L"wait")) { best = slotOf(kind, L"Wait"); most = 4; wait = true; } if (best) cut = pos[n.size() - most]; return best;
}
static Str before(Str s) {       // the set's name, without the number some packs put before each part
    auto trim = [&] { while (!s.empty() && !iswalnum(s.back()) && s.back() != L'!' && s.back() != L')') s.pop_back(); }; trim(); size_t z = s.size(); while (z && iswdigit(s[z - 1])) z--; size_t d = s.size() - z; if (d && d < 3 && (!z || !iswalnum(s[z - 1])) && _wtoi(s.c_str() + z) <= 17) { s.resize(z); trim(); } return s;
}
struct Fixed { const wchar_t* name, * list; int least; };      // sound|sound: the first that's there
static const Fixed SCHEMES[] = {
    { L"Windows Aero", L"aero_arrow#,aero_helpsel#,aero_working#,aero_busy#,,,aero_pen#,aero_unavail#,aero_ns#,aero_ew#,aero_nwse#,aero_nesw#,aero_move#,aero_up#,aero_link#,aero_pin#,aero_person#=; (Large)=_l; (Extra Large)=_xl", 6 },
    { L"", L"arrow#,help#,wait#,busy#,cross#,beam#,pen#,no#,size4#,size3#,size2#,size1#,move#,up#,,pin#,person#=Windows Black=_r;Windows Black (Large)=_rm;Windows Black (Extra Large)=_rl;Windows Standard (Large)=_m;Windows Standard (Extra Large)=_l;3D Pointers=_1", 6 },
    { L"", L"arrow#,help#,wait#,busy#,cross#,beam#,pen#,no#,size4#,size3#,size2#,size1#,move#,up#,aero_link#,pin#,person#=Windows Inverted=_i;Windows Inverted (Large)=_im;Windows Inverted (Extra Large)=_il", 6 },
    { L"Magnified", L"larrow,,lappstrt,lwait,lcross,libeam,,lnodrop,lns,lwe,lnwse,lnesw,lmove,,,lpin,lperson", 6 },
    { L"3D-Bronze", L"3dgarro,,appstar2,hourgla2,cross,,,3dgno,3dgns,3dgwe,3dgnwse,3dgnesw,3dgmove", 6 }, { L"3D-White", L"3dwarro,,appstar3,hourgla3,cross,,,3dwno,3dwns,3dwwe,3dwnwse,3dwnesw,3dwmove", 6 },
    { L"Conductor", L",,drum,metronom,,,,piano", 3 }, { L"Dinosaur", L",,dinosaur,dinosau2,cross,,,banana,3dsns,3dgwe,3dsnwse,3dgnesw,3dsmove", 6 },
    { L"Hands 1", L"harrow,,handapst,hand,hcross,hibeam,,hnodrop,hns,hwe,hnwse,hnesw,hmove", 6 }, { L"Hands 2", L"harrow,,handapst,handwait,hcross,hibeam,,handno,handns,handwe,handnwse,handnesw,hmove", 6 },
    { L"Old Fashioned", L"harrow,,horse,barber,hcross,hibeam,,coin,3dgns,3dgwe,3dgnwse,3dgnesw,3dgmove", 6 }, { L"Variations", L"fillitup,,raindrop,counter,cross,,,wagtail,sizens,sizewe,sizenwse,sizenesw", 6 },
    { L"Windows Animated", L"rainbow,,appstart,hourglas,cross,,,,sizens,sizewe,sizenwse,sizenesw", 6 }, { L"Animated Hourglasses", L",,appstart,hourglas", 2 },
};
static const Fixed ERAS[] = {          // what each version of Windows plays for what when it's new
    { L"windows background", L"beep=windows background;asterisk=windows background;exclamation=windows background;critical-stop=windows foreground;permission=windows user account control;notification=windows notify system generic;tray-notification=windows background;mail=windows notify email;mail-old=windows notify email;message=windows notify messaging;text-message=windows notify messaging;reminder=windows notify calendar;device-connect=windows hardware insert;device-disconnect=windows hardware remove;device-fail=windows hardware fail;battery-low=windows background;battery-critical=windows foreground;sign-in=windows logon", 6 },
    { L"windows exclamation", L"beep=windows ding;asterisk=windows error;exclamation=windows exclamation;critical-stop=windows critical stop;permission=windows user account control;notification=windows balloon;tray-notification=windows balloon;mail=windows notify;mail-old=windows notify;message=windows notify;text-message=windows notify;reminder=windows notify;device-connect=windows hardware insert;device-disconnect=windows hardware remove;device-fail=windows hardware fail;battery-low=windows battery low;battery-critical=windows battery critical;printed=windows print complete;recycle=windows recycle;navigate=windows navigation start;sign-in=windows startup|windows logon sound", 6 },
    { L"windows xp exclamation", L"beep=windows xp ding;asterisk=windows xp error;exclamation=windows xp exclamation;critical-stop=windows xp critical stop;notification=windows xp balloon;tray-notification=windows xp balloon;mail=windows xp notify;mail-old=windows xp notify;message=windows xp notify;text-message=windows xp notify;reminder=windows xp notify;device-connect=windows xp hardware insert;device-disconnect=windows xp hardware remove;device-fail=windows xp hardware fail;battery-low=windows xp battery low;battery-critical=windows xp battery critical;printed=windows xp print complete;recycle=windows xp recycle;navigate=windows xp start;sign-in=windows xp startup|windows xp logon sound", 6 },
    { L"xpexcl", L"beep=xpding;asterisk=xperror;exclamation=xpexcl;critical-stop=xpcrtstp;notification=xpballn;tray-notification=xpballn;mail=xpnotify;mail-old=xpnotify;message=xpnotify;text-message=xpnotify;reminder=xpnotify;device-connect=xphdinst;device-disconnect=xphdrem;device-fail=xphdfail;battery-low=xpbatlow;battery-critical=xpbatcrt;printed=xpprint;recycle=xprecycl;navigate=xpstart;sign-in=xpstartu|xplogon", 6 },
    { L"ding", L"beep=ding;asterisk=chord|ding;exclamation=chord|ding;critical-stop=chord|ding;question=chord|ding;sign-in=the microsoft sound|mssound|logon|tada|chimes;mail=notify|newemail;mail-old=notify|newemail;recycle=recycle|ding;navigate=start", 4 },
};
static void lists(int kind, const Str& f, const std::map<Str, Str>& all, std::vector<SenseSet>& o) {         // a .theme, or the .inf that installs a set of cursors
    Str t; if (!readTextFile(f, t, 1 << 20)) return; SenseSet s; auto put = [&](const Str& id, Str v) { while (!v.empty() && (v.back() == L'"' || v.back() == L' ' || v.back() == L'\r')) v.pop_back(); auto i = all.find(lower(leaf(v))); if (slotOf(kind, id) && i != all.end()) s.at[id] = i->second; };
    if (extOf(f) == L".theme") { s.name = stemOf(f); if (size_t p = s.name.find(L" (")) s.name = s.name.substr(0, p); Str sec; for (auto l : split(t, L'\n')) { while (!l.empty() && l.back() == L'\r') l.pop_back(); if (l.empty() || l[0] == L';') continue; if (l[0] == L'[') { sec = l; continue; } size_t q = l.find(L'='); if (q == Str::npos) continue; Str k = l.substr(0, q), v = l.substr(q + 1); if (kind == SE_CURSORS) { if (same(sec, L"[Control Panel\\Cursors]")) put(k, v); } else if (same(k, L"DefaultValue")) for (auto& e : senseSlots) if (e.kind == kind && (e.where[0] ? same(sec, L"[AppEvents\\Schemes\\Apps\\" + Str(e.where) + L"\\.Current]") : same(sec, L"[AppEvents\\Schemes\\Apps\\.Default\\SystemStart\\.Current]"))) put(e.id, v); } }
    else if (kind == SE_CURSORS) {
        std::map<Str, Str> str; bool in = false; Str line; for (auto l : split(t, L'\n')) { while (!l.empty() && iswspace(l.back())) l.pop_back(); if (l.empty() || l[0] == L';') continue; if (l[0] == L'[') { in = same(l, L"[Strings]"); continue; } size_t q = l.find(L'='); if (in && q != Str::npos) { Str k = l.substr(0, q), v = l.substr(q + 1); while (!k.empty() && iswspace(k.back())) k.pop_back(); while (!v.empty() && (iswspace(v[0]) || v[0] == L'"')) v.erase(0, 1); while (!v.empty() && v.back() == L'"') v.pop_back(); str[lower(k)] = v; } else if (has(l, L"Cursors\\Schemes") && line.empty()) line = l; }
        auto full = [&](Str x) { for (int turns = 0; turns < 200; turns++) { size_t a = x.find(L'%'); bool did = false; while (a != Str::npos) { size_t b = x.find(L'%', a + 1); if (b == Str::npos) break; auto i = str.find(lower(x.substr(a + 1, b - a - 1))); if (i != str.end() && i->second.find(L'%') == Str::npos) { x.replace(a, b - a + 1, i->second); did = true; break; } a = b; } if (!did) break; } return x; };
        s.name = str.count(L"scheme_name") ? str[L"scheme_name"] : stemOf(f); if (!line.empty()) { auto p = parts(full(line), L','); size_t from = 4; if (p.size() > 5) { for (size_t i = 0; i < ARRAYSIZE(ORDER) && from + i < p.size(); i++) if (!leaf(p[from + i]).empty()) put(ORDER[i], p[from + i]); } }
        if (s.at.size() < 3) for (auto& e : str) { size_t c; bool w; if (auto* k = wordFor(kind, e.first, c, w)) if (!c) put(same(e.first, L"hand") && str.count(L"link") ? L"NWPen" : k->id, e.second); }
    } if (s.at.size() >= 3) o.push_back(s);
}
static bool startsLow(const Str& s, const wchar_t* w) { return !_wcsnicmp(s.c_str(), w, wcslen(w)); }
std::vector<SenseSet> senseSets(int kind, const Str& pack) {
    std::vector<SenseSet> o; if (pack.empty()) return o; std::vector<Dir> dirs; walk(kind, sensePackDir(kind, pack), L"", dirs); std::map<Str, Str> all; for (auto& d : dirs) for (auto& f : d.files) all.insert({ lower(leaf(f)), f }); for (auto& d : dirs) for (auto& f : d.lists) lists(kind, f, all, o);
    SenseSet exact; exact.name = pack; for (auto& d : dirs) for (auto& s : senseSlots) if (s.kind == kind && !exact.at.count(s.id)) for (auto& n : { lower(tidy(s.name)), lower(s.id) }) { auto i = d.stem.find(n); if (i != d.stem.end()) { exact.at[s.id] = i->second; break; } }         // named as in a template, in whatever folder
    if (exact.at.size() >= 3 && (kind == SE_SOUNDS || exact.at.count(L"Arrow") || exact.at.count(L"Wait") || exact.at.count(L"AppStarting")) || !exact.at.empty() && exact.at.size() == all.size()) o.push_back(exact);
    for (auto& d : dirs) {
        std::set<Str> used; Str own = d.rel.empty() ? pack : leaf(d.rel); for (auto w : { L" scheme", L" theme" }) if (own.size() > wcslen(w) && same(own.substr(own.size() - wcslen(w)), w)) own.resize(own.size() - wcslen(w)); if (startsLow(own, L"From inside")) own = pack; if (own == L"dm") own = L"Dark Mode"; size_t known = o.size();
        auto take = [&](SenseSet& s, const Str& id, const Str& names) { for (auto& n : split(names, L'|')) { auto i = d.stem.find(n); if (i != d.stem.end()) { s.at[id] = i->second; return; } } };
        if (kind == SE_SOUNDS) { for (auto& e : ERAS) if (d.stem.count(e.name)) { SenseSet s; s.name = own; for (auto& p : split(e.list, L';')) take(s, p.substr(0, p.find(L'=')), p.substr(p.find(L'=') + 1)); if ((int)s.at.size() < e.least) continue; for (auto& f : d.files) if (startsLow(leaf(f), L"windows ") || startsLow(leaf(f), L"xp")) used.insert(f); for (auto& a : s.at) used.insert(a.second); o.push_back(s); break; } }
        else {
            for (auto& e : SCHEMES) { auto p = split(e.list, L'='); std::vector<std::pair<Str, Str>> kinds; Str list = Str(e.list).substr(0, Str(e.list).find(L'=')); if (list.size() == wcslen(e.list)) kinds.push_back({ e.name, L"" }); else for (auto& q : parts(Str(e.list).substr(list.size() + 1), L';')) { size_t c = q.find(L'='); kinds.push_back({ e.name + (c == Str::npos ? q : q.substr(0, c)), c == Str::npos ? Str() : q.substr(c + 1) }); }
                for (auto& q : kinds) { SenseSet s; s.name = q.first; auto v = parts(list, L','); for (size_t i = 0; i < v.size(); i++) { Str n = v[i]; size_t c = n.find(L'#'); if (c != Str::npos) n = n.substr(0, c) + q.second; if (!n.empty()) take(s, ORDER[i], n); } if ((int)s.at.size() < e.least) continue; for (auto& a : s.at) used.insert(a.second); o.push_back(s); } }
            // The ones built into Windows, by their numbers: "user32 100", "XGA 32512"
            std::map<Str, SenseSet> built; static const std::map<int, const wchar_t*> num1 = { { 100, L"Arrow" },{ 101, L"IBeam" },{ 102, L"Wait" },{ 103, L"Crosshair" },{ 104, L"UpArrow" },{ 105, L"SizeNWSE" },{ 106, L"SizeNESW" },{ 107, L"SizeWE" },{ 108, L"SizeNS" },{ 109, L"SizeAll" },{ 110, L"No" },{ 111, L"AppStarting" },{ 112, L"Help" },{ 113, L"NWPen" },{ 114, L"Hand" } }, num2 = { { 32512, L"Arrow" },{ 32513, L"IBeam" },{ 32514, L"Wait" },{ 32515, L"Crosshair" },{ 32516, L"UpArrow" },{ 32640, L"SizeAll" },{ 32642, L"SizeNWSE" },{ 32643, L"SizeNESW" },{ 32644, L"SizeWE" },{ 32645, L"SizeNS" },{ 32646, L"SizeAll" },{ 32648, L"No" },{ 32649, L"Hand" },{ 32650, L"AppStarting" },{ 32651, L"Help" } };
            for (auto& f : d.files) { Str n = stemOf(f); if (n.size() > 4 && n.back() == L')') n = n.substr(0, n.rfind(L" (")); size_t z = n.size(); while (z && iswdigit(n[z - 1])) z--; if (z == n.size() || !z) continue; int id = _wtoi(n.c_str() + z); Str who = n.substr(0, z); while (!who.empty() && !iswalnum(who.back())) who.pop_back(); bool user = same(who, L"user") || same(who, L"user32"); auto& m = user ? num1 : num2; auto i = m.find(id); if (i == m.end()) continue; auto& s = built[lower(who)]; s.name = user ? L"Standard" : who; used.insert(f); Str slot = i->second; auto h = s.at.find(slot); if (h == s.at.end()) { s.at[slot] = f; continue; } if (slot != L"Arrow") continue;
                auto spot = [](const Str& p) { ICONINFO q{}; int v = 99; HCURSOR c = cursorOf(p, 32); if (c && GetIconInfo(c, &q)) { v = (int)(q.xHotspot + q.yHotspot); if (q.hbmColor) DeleteObject(q.hbmColor); if (q.hbmMask) DeleteObject(q.hbmMask); } if (c) DestroyCursor(c); return v; }; if (spot(f) < spot(h->second)) h->second = f; }         // Windows 95 has two with that number, and the other is the no sign
            { auto w = built.find(L"user"); if (w != built.end() && w->second.at.count(L"Hand") && built.size() == 1 && slope(w->second.at[L"Hand"]) == 0 && all.count(L"user 115.cur") == 0) w->second.at.erase(L"Hand"); auto nt = built.find(L"user32"); if (nt != built.end() && all.count(L"user32 115.cur") == 0) nt->second.at.erase(L"Hand"); }        // before the hand came in, 114 was the little square icons were dragged with
            for (auto& b : built) if (b.second.at.size() >= 6) o.push_back(b.second);
        }
        std::map<Str, SenseSet> by; std::map<Str, Str> waits; int kinds = 0; for (auto& f : d.files) { if (used.count(f)) continue; size_t cut = 0; bool w; Str n = stemOf(f); auto* s = wordFor(kind, n, cut, w); if (!s) continue; Str p = before(n.substr(0, cut)); auto& g = by[lower(p)]; if (g.name.empty()) g.name = p; if (w) waits[lower(p)] = f; else if (!g.at.count(s->id) || extOf(g.at[s->id]) == L".cur" && extOf(f) == L".ani") g.at[s->id] = f; }
        for (auto& g : by) {
            auto& s = g.second; if (waits.count(g.first)) { bool busy = s.at.count(L"Wait") > 0; s.at[busy && !s.at.count(L"AppStarting") ? L"AppStarting" : busy ? L"-" : L"Wait"] = waits[g.first]; s.at.erase(L"-"); }          // Microsoft's packs say wait for "working" when there's a busy too
            if (kind == SE_CURSORS) { Str a = s.at.count(L"SizeNWSE") ? s.at[L"SizeNWSE"] : L"", b = s.at.count(L"SizeNESW") ? s.at[L"SizeNESW"] : L""; int x = slope(a), y = slope(b); if (x < 0 && y >= 0 || y > 0 && x <= 0) { s.at.erase(L"SizeNWSE"); s.at.erase(L"SizeNESW"); if (!b.empty()) s.at[L"SizeNWSE"] = b; if (!a.empty()) s.at[L"SizeNESW"] = a; } }         // 1 and 2 aren't the same way round in every pack
            else if (s.at.count(L"tray-notification") && !s.at.count(L"notification")) s.at[L"notification"] = s.at[L"tray-notification"];
            if (s.at.size() >= 3) kinds++;
        }
        for (auto& g : by) {
            auto& s = g.second; if (s.at.size() < 3 || g.first.empty() && o.size() > known || kind == SE_CURSORS && !s.at.count(L"Arrow") && !s.at.count(L"Wait") && !s.at.count(L"AppStarting")) continue; for (auto& q : { std::pair<Str, Str>(L"Plus! Aq", L"Aquarium"), std::pair<Str, Str>(L"Plus! DV", L"Da Vinci"), std::pair<Str, Str>(L"Plus! Na", L"Nature"), std::pair<Str, Str>(L"Plus! Sp", L"Space") }) if (s.name == q.first) s.name = q.second;
            if (s.name.empty() || kinds == 1 && (!d.rel.empty() || startsLow(own, s.name.c_str()))) s.name = own; if (iswlower(s.name[0])) s.name[0] = towupper(s.name[0]); o.push_back(s); }
    }
    std::vector<SenseSet> v; std::set<Str> names; for (auto& s : o) { bool twice = false; for (auto& q : v) twice |= q.at == s.at; for (auto& q : o) twice |= q.at.size() > s.at.size() && std::includes(q.at.begin(), q.at.end(), s.at.begin(), s.at.end()); if (twice) continue; Str n = s.name; for (int i = 2; names.count(lower(n)); i++) n = s.name + L" (" + num(i) + L")"; names.insert(lower(n)); s.name = n; v.push_back(s); }
    auto rank = [&](const SenseSet& s) { return s.name == L"Windows Aero" ? 0 : s.name == L"Standard" ? 1 : same(s.name, pack) ? 2 : 3; }; std::stable_sort(v.begin(), v.end(), [&](const SenseSet& a, const SenseSet& b) { int x = rank(a), y = rank(b); return x != y ? x < y : byName(a.name, b.name); }); return v;
}

// ---- adding a pack ----
static void look(int kind, const Str& dir, const Str& rel, int depth, FoundIcons& o, IconWork& w) {
    if (w.stop) return; w.at(dir); WIN32_FIND_DATA f; Str base = dir.back() == L'\\' ? dir : dir + L"\\"; HANDLE h = FindFirstFile((base + L"*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) { o.unread++; return; } FoundFolder me{ dir, rel }; std::vector<Str> subs;
    do { Str n = f.cFileName; if (n == L"." || n == L"..") continue; if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (!(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT && IsReparseTagNameSurrogate(f.dwReserved0))) subs.push_back(n); } else if (fileOf(kind, n)) { me.files.push_back(base + n); o.files++; w.done++; } else if (listOf(n) || same(n, K[kind].about)) me.files.push_back(base + n); } while (!w.stop && FindNextFile(h, &f)); FindClose(h);
    std::sort(me.files.begin(), me.files.end(), byName); if (!me.files.empty()) o.dirs.push_back(me); std::sort(subs.begin(), subs.end(), byName); for (auto& s : subs) if (depth < 30) look(kind, base + s, rel.empty() ? s : rel + L"\\" + s, depth + 1, o, w); else o.unread++;
}
FoundIcons senseScan(int kind, const std::vector<Str>& paths, IconWork& w) {
    FoundIcons o; if (paths.size() == 1 && PathIsDirectory(paths[0].c_str())) { o.root = paths[0]; look(kind, paths[0], L"", 0, o, w); } else { FoundFolder f; f.path = o.root = paths[0].substr(0, paths[0].rfind(L'\\')); for (auto& p : paths) { bool file = fileOf(kind, p); if (file || listOf(p)) f.files.push_back(p); o.files += file; } o.dirs.push_back(f); }
    Str mine = lower(sensePackDir(kind, L"")); for (auto& d : o.dirs) if (!(lower(d.path) + L"\\").compare(0, mine.size(), mine)) { for (auto& f : d.files) o.files -= fileOf(kind, f); d.files.clear(); } return o;       // never its own copies
}
static bool cursorWhole(const Str& f) { WIN32_FILE_ATTRIBUTE_DATA a; if (!GetFileAttributesEx(f.c_str(), GetFileExInfoStandard, &a) || a.nFileSizeHigh || a.nFileSizeLow > 32 << 20) return false; HCURSOR c = cursorOf(f, 32); if (c) DestroyCursor(c); return c != 0; }
SysImported senseImport(const SenseImport& in, IconWork& w) {
    SysImported r; w.done = 0; w.total = in.found.files; std::map<Str, Str> packs; for (auto& d : in.found.dirs) for (auto& f : d.files) {
        if (w.stop || r.full) { r.stopped = true; return r; } bool list = !fileOf(in.kind, f); w.at((d.rel.empty() ? Str() : d.rel + L"\\") + leaf(f)); size_t c = d.rel.find(L'\\'); Str top = in.each ? d.rel.substr(0, c) : Str(), rest = !in.each ? d.rel : c == Str::npos ? Str() : d.rel.substr(c + 1);
        bool mended = false; std::string b; if (!list && !(in.kind == SE_CURSORS ? cursorWhole(f) : soundIn(f, b, &mended))) { r.bad.push_back(f); w.done++; continue; }
        auto& pack = packs[lower(top)]; if (pack.empty()) { Str want = tidy(top.empty() ? in.name : top); pack = want; for (int n = 2; PathFileExists(sensePackDir(in.kind, pack).c_str()); n++) pack = want + L" (" + num(n) + L")"; SHCreateDirectoryEx(0, sensePackDir(in.kind, pack).c_str(), 0); r.packs.push_back(pack); }
        Str dir = sensePackDir(in.kind, pack) + (rest.empty() ? Str() : L"\\" + rest); SHCreateDirectoryEx(0, dir.c_str(), 0); Str to = dir + L"\\" + leaf(f); if (mended) { if (putFile(to, b)) r.added++; else r.bad.push_back(f); w.done++; continue; } if (!CopyFileEx(f.c_str(), to.c_str(), 0, 0, &w.halt, COPY_FILE_FAIL_IF_EXISTS)) { DWORD x = GetLastError(); if (w.stop) { r.stopped = true; return r; } if (x == ERROR_DISK_FULL || x == ERROR_HANDLE_DISK_FULL) r.full = true; else if (!list) r.bad.push_back(f); } else { SetFileAttributes(to.c_str(), FILE_ATTRIBUTE_NORMAL); r.added += !list; } w.done += !list;
    } r.stopped = r.full; if (!r.added && !r.full) { senseImportUndo(in.kind, r); r.packs.clear(); } return r;
}
void senseImportUndo(int kind, const SysImported& r) { for (auto& p : r.packs) if (!p.empty()) packClear(sensePackDir(kind, p)); }        // it made these itself
std::vector<Str> sensePackRemove(int kind, const Str& pack) {
    Str d = sensePackDir(kind, pack); ComPtr<IFileOperation> o; ComPtr<IShellItem> i; if (!pack.empty() && SUCCEEDED(CoCreateInstance(CLSID_FileOperation, 0, CLSCTX_ALL, IID_PPV_ARGS(&o))) && SUCCEEDED(o->SetOperationFlags(FOF_ALLOWUNDO | FOFX_RECYCLEONDELETE | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING | FOF_NOERRORUI | FOF_SILENT)) && SUCCEEDED(SHCreateItemFromParsingName(d.c_str(), 0, IID_PPV_ARGS(&i))) && SUCCEEDED(o->DeleteItem(i.Get(), 0))) o->PerformOperations(); if (PathIsDirectory(d.c_str())) return { pack }; return {};
}

SensePlan sensePlanLoad(int kind) {
    SensePlan p; Str t; if (!readTextFile(sensePackDir(kind, L"") + K[kind].plan, t, 1 << 20)) return p; for (auto l : split(t, L'\n')) { while (!l.empty() && l.back() == L'\r') l.pop_back(); size_t q = l.find(L'='); if (q == Str::npos) continue; Str k = l.substr(0, q), v = l.substr(q + 1); if (k == L"Pack") p.pack = v; else if (k == L"Set") p.set = v; else if (k == L"Rest") p.rest = v == L"1"; else if (slotOf(kind, k) && !v.empty()) p.own[k] = v; }
    if (!p.pack.empty() && (p.pack.find_first_of(L"\\/:") != Str::npos || !PathIsDirectory(sensePackDir(kind, p.pack).c_str()))) { p.pack.clear(); p.set.clear(); } return p;
}
bool sensePlanSave(int kind, const SensePlan& p) { SHCreateDirectoryEx(0, sensePackDir(kind, L"").c_str(), 0); Str t = L"Pack=" + p.pack + L"\r\nSet=" + p.set + L"\r\nRest=" + num(p.rest) + L"\r\n"; for (auto& o : p.own) t += o.first + L"=" + o.second + L"\r\n"; return writeSafe(sensePackDir(kind, L"") + K[kind].plan, t); }

// ---- the values in the registry ----
static const Str APPS = L"AppEvents\\Schemes\\Apps\\", CURSORS = L"Control Panel\\Cursors";
static Val placeOf(const SenseSlot& s) { Val v; if (s.kind == SE_CURSORS) { v.key = CURSORS; v.name = s.where; } else v.key = APPS + s.where + L"\\.Current"; return v; }
static std::vector<Val> placesAll(int kind) { std::vector<Val> v; for (auto& s : senseSlots) if (s.kind == kind && s.where[0]) v.push_back(placeOf(s)); if (kind == SE_CURSORS) for (auto n : { L"", L"Scheme Source" }) { Val x; x.key = CURSORS; x.name = n; v.push_back(x); } return v; }
static bool allowed(const Val& v) { for (int k : { SE_SOUNDS, SE_CURSORS }) for (auto& p : placesAll(k)) if (same(p.key, v.key) && same(p.name, v.name)) return true; return false; }
static Vals readNow(int kind) { Vals v; for (auto& p : placesAll(kind)) v.push_back(regRead(p.key, p.name)); return v; }
static Vals windowsOwn(int kind) {        // sounds: Windows keeps its own beside each one. Cursors: they're in the theme it comes with
    Vals v = placesAll(kind); wchar_t w[MAX_PATH]; GetWindowsDirectory(w, MAX_PATH); Str theme = Str(w) + L"\\Resources\\Themes\\aero.theme";
    for (auto& x : v) { if (kind == SE_SOUNDS) { Val d = regRead(x.key.substr(0, x.key.size() - 8) + L".Default", L""); if (d.state == 2) { x.state = 2; x.type = d.type; x.data = d.data; } else x.set(L""); continue; }
        if (x.name == L"Scheme Source") { DWORD two = 2; x.state = 2; x.type = REG_DWORD; x.data.assign((char*)&two, 4); continue; } wchar_t b[MAX_PATH]; Str n = x.name.empty() ? L"DefaultValue" : x.name; GetPrivateProfileString(L"Control Panel\\Cursors", n.c_str(), L"", b, MAX_PATH, theme.c_str()); Str t = b; if (t.empty()) for (auto& e : { std::pair<Str, Str>(L"Pin", L"aero_pin.cur"), std::pair<Str, Str>(L"Person", L"aero_person.cur") }) if (n == e.first && PathFileExists((Str(w) + L"\\Cursors\\" + e.second).c_str())) t = L"%SystemRoot%\\cursors\\" + e.second; x.set(t, x.name.empty() ? REG_SZ : REG_EXPAND_SZ); } return v;
}

// ---- what is kept, and where ----
static Str at(int kind, const wchar_t* n) { static const Str d = [] { PWSTR p = 0; Str s; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, 0, &p))) s = p; CoTaskMemFree(p); return s; }(); return d + L"\\" + K[kind].state + (n[0] ? L"\\" : L"") + n; }
static const wchar_t* const FIRST = L"First.txt", * const BEFORE = L"Before.txt", * const UNFINISHED = L"Unfinished.txt", * const APPLIED = L"Applied.txt", * const PUT = L"Put.txt", * const PUTNEW = L"Put New.txt", * const SIGNIN = L"Sign In.wav", * const REG1 = L"Put Back What I Had.reg", * const REG2 = L"Put Back Windows' Own.reg";
static Str inUse(int kind) { return L"\\" + Str(K[kind].state) + L"\\In Use\\"; }
static bool readVals(const Str& file, Vals& v, Str* when = 0) { Str t; return readTextFile(file, t, 4 << 20) && fromText(t, v, when, allowed); }
static bool writeVals(int kind, const Str& file, const Vals& v, const Str& when) { Str t = toText(v, when, K[kind].low), b; return writeSafe(file, t) && readTextFile(file, b, 4 << 20) && b == t; }
struct Ours { int kind; Vals put; Ours(int k) : kind(k) { readVals(at(k, PUT), put); } bool is(const Val& x) { Val* p = find(put, x.key, x.name); return p && p->like(x) || has(expand(x.text()), inUse(kind)); } };          // is this what StormDock put there?
static void tell(int kind) { if (kind == SE_CURSORS) SystemParametersInfo(SPI_SETCURSORS, 0, 0, 0); }       // sounds are looked up each time
struct Turn { HANDLE h; bool got; Turn(int kind, DWORD ms) { h = CreateMutex(0, FALSE, (Str(L"Local\\") + K[kind].state).c_str()); DWORD r = h ? WaitForSingleObject(h, ms) : WAIT_FAILED; got = r == WAIT_OBJECT_0 || r == WAIT_ABANDONED; } ~Turn() { if (got) ReleaseMutex(h); if (h) CloseHandle(h); } };
static int steps; static void step() { steps++; if (senseStep) senseStep(steps); }
static bool writeAll(const Vals& v) { bool ok = true; for (auto& x : v) if (!regRead(x.key, x.name).like(x)) { ok &= regWrite(x); step(); } else if (x.state == 0) regWrite(x); for (auto& x : v) ok &= regRead(x.key, x.name).like(x); return ok; }
static void tidyInUse(int kind) {
    Vals now = readNow(kind), un; readVals(at(kind, UNFINISHED), un); Str root = at(kind, L"In Use"); WIN32_FIND_DATA f; HANDLE h = FindFirstFile((root + L"\\*").c_str(), &f); if (h == INVALID_HANDLE_VALUE) return; std::vector<Str> go; do if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY && f.cFileName[0] != L'.') go.push_back(f.cFileName); while (FindNextFile(h, &f)); FindClose(h);
    for (auto& d : go) { Str part = inUse(kind) + d + L"\\"; bool used = false; for (auto* v : { &now, &un }) for (auto& x : *v) used |= has(expand(x.text()), part); if (!used && !namedInThemes(part)) clearFolder(root + L"\\" + d); } RemoveDirectory(root.c_str());
}
static bool cutShort(int kind) { return PathFileExists(at(kind, UNFINISHED).c_str()) || PathFileExists(at(kind, PUTNEW).c_str()); }
static void forget(int kind) { for (auto n : { APPLIED, BEFORE, PUT, PUTNEW, REG1, REG2 }) DeleteFile(at(kind, n).c_str()); }        // Windows has none of StormDock's now. First.txt stays
static bool recoverNow(int kind, Str& said) {
    if (!PathFileExists(at(kind, UNFINISHED).c_str())) { if (PathFileExists(at(kind, PUTNEW).c_str())) MoveFileEx(at(kind, PUTNEW).c_str(), at(kind, PUT).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); return false; }          // that one was as good as done
    Vals v; bool ok = readVals(at(kind, UNFINISHED), v); if (!ok) { Vals b; Ours mine(kind); if (readVals(at(kind, BEFORE), b)) { for (auto& x : b) if (mine.is(regRead(x.key, x.name))) v.push_back(x); ok = true; } }
    if (ok) ok = writeAll(v); if (ok) { RegFlushKey(HKEY_CURRENT_USER); DeleteFile(at(kind, PUTNEW).c_str()); DeleteFile(at(kind, UNFINISHED).c_str()); int n = PathFileExists(at(kind, SIGNIN).c_str()) != 0; Ours mine(kind); for (auto& x : readNow(kind)) n += mine.is(x); if (!n) forget(kind); tidyInUse(kind); tell(kind); }
    Str w = kind ? L"cursors" : L"sounds"; said = L"The last change to Windows' " + w + (ok ? L" was cut short, so they were put back to how they should be." : L" was cut short and couldn't be put right. Settings \u203A Windows Customization \u203A Sounds & Cursors has Put Back."); return true;
}
bool senseRecover(Str& said) { bool any = false; for (int k : { SE_SOUNDS, SE_CURSORS }) if (cutShort(k)) { Turn t(k, 0); Str s; if (t.got && recoverNow(k, s)) { said += (any ? L" " : L"") + s; any = true; } } return any; }

static bool firstRecord(int kind, const Vals& now, Ours& mine, Str& err) {        // written before StormDock's first change and never again
    Vals v; if (readVals(at(kind, FIRST), v)) return true; if (PathFileExists(at(kind, FIRST).c_str())) MoveFileEx(at(kind, FIRST).c_str(), (at(kind, L"First (Damaged) ") + stamp(true) + L".txt").c_str(), 0); bool ours = false; for (auto& x : now) ours |= mine.is(x); Str when = stamp(false), sub = L"Windows " + Str(K[kind].folder);
    if (ours) { std::vector<Str> found; for (auto& p : backupPlaces()) { WIN32_FIND_DATA f; HANDLE h = FindFirstFile((p + L"\\" + sub + L"\\First \?\?\?\?-\?\?-\?\? \?\?-\?\?-\?\?.txt").c_str(), &f); if (h == INVALID_HANDLE_VALUE) continue; do found.push_back(p + L"\\" + sub + L"\\" + f.cFileName); while (FindNextFile(h, &f)); FindClose(h); } std::sort(found.begin(), found.end(), [](const Str& a, const Str& b) { return leaf(a) > leaf(b); }); for (auto& f : found) if (readVals(f, v, &when)) return writeVals(kind, at(kind, FIRST), v, when) || (err = L"The record of what you have now couldn't be written.", false); }
    v = now; Vals own = windowsOwn(kind), b; readVals(at(kind, BEFORE), b); for (auto& x : v) if (mine.is(x)) { Val* k = find(b, x.key, x.name); x = k ? *k : *find(own, x.key, x.name); }
    if (!writeVals(kind, at(kind, FIRST), v, when)) { err = L"The record of what you have now couldn't be written to:\n" + at(kind, L""); return false; } if (!backupBeside(sub + L"\\First " + stamp(true) + L".txt", toText(v, when, K[kind].low))) { DeleteFile(at(kind, FIRST).c_str()); err = L"The second record of what you have now couldn't be written to:\n" + backupFolder(); return false; } return true;
}

static bool ready(int kind, const Str& from, const Str& to) { std::string b; if (kind == SE_SOUNDS) return soundIn(from, b) && putFile(to, b); return getFile(from, b, 32 << 20) && putFile(to, b) && cursorWhole(to); }
static void readApplied(int kind, SenseLook& k, std::set<Str>& put) { Str a; if (readTextFile(at(kind, APPLIED), a, 1 << 20)) for (auto l : split(a, L'\n')) { while (!l.empty() && l.back() == L'\r') l.pop_back(); size_t q = l.find(L'='); if (q == Str::npos) continue; Str n = l.substr(0, q), v = l.substr(q + 1); if (n == L"Pack") k.pack = v; else if (n == L"Set") k.set = v; else if (n == L"When") k.when = v; else if (n == L"Slot") put.insert(v); } }
SenseLook senseLook(int kind, const SensePlan& plan) {
    SenseLook k; auto sets = senseSets(kind, plan.pack); const SenseSet* set = 0; for (auto& s : sets) if (s.name == plan.set) set = &s; if (!set && !sets.empty()) set = &sets[0]; Vals b, f; k.before = readVals(at(kind, BEFORE), b); k.first = readVals(at(kind, FIRST), f, &k.firstWhen); Ours mine(kind); if (k.first) for (auto& x : f) { Val* q = find(b, x.key, x.name), n = regRead(x.key, x.name); k.differs |= !(mine.is(n) && q ? *q : n).like(x); }
    std::set<Str> put; readApplied(kind, k, put);
    for (auto& s : senseSlots) {
        SenseRow r; if (s.kind != kind) { r.can = false; k.rows.push_back(r); continue; } bool self = !s.where[0]; Val v = placeOf(s); if (kind == SE_SOUNDS && !self && !keyThere(HKEY_CURRENT_USER, APPS + s.where)) { r.can = false; r.why = L"This Windows doesn't play it"; }
        auto o = plan.own.find(s.id); if (r.can) { if (o != plan.own.end()) { if (o->second == L"!") r.from = 3; else if (o->second != L"-") { if (PathFileExists(o->second.c_str())) { r.from = 2; r.spec = o->second; } else r.why = L"Its file is gone"; } } else if (set && set->at.count(s.id)) { r.from = 1; r.spec = set->at.at(s.id); } else if (set && plan.rest && !self) r.from = 3; }
        if (self) { if (PathFileExists(at(kind, SIGNIN).c_str())) { r.now = at(kind, SIGNIN); r.ours = true; } } else { v = regRead(v.key, v.name); r.now = expand(v.text()); r.ours = put.count(s.id) && mine.is(v) || has(r.now, inUse(kind)); } k.ours += r.ours; k.lost += !r.ours && r.can && put.count(s.id); k.rows.push_back(r);
    } return k;
}

SysDone senseApply(int kind, const SensePlan& plan, const SenseLook& look) {
    SysDone d; Str what = kind ? L"cursors" : L"sounds"; Turn turn(kind, 10000); if (!turn.got) { d.err = L"Another StormDock is changing these. Try again in a moment."; return d; } steps = 0; Str s0; recoverNow(kind, s0); if (cutShort(kind)) { d.err = s0; return d; }
    SHCreateDirectoryEx(0, at(kind, L"").c_str(), 0); Vals now = readNow(kind), before = now, was, own = windowsOwn(kind); Ours mine(kind); if (!firstRecord(kind, now, mine, d.err)) return d; step();
    Str dir = at(kind, L"In Use\\") + stamp(true) + L" " + num((int)(GetTickCount() % 1000)); SHCreateDirectoryEx(0, dir.c_str(), 0); std::map<Str, Str> made; Str signin; std::map<Str, Str> same_;
    for (int i = 0; i < senseSlotCount && i < (int)look.rows.size(); i++) { auto& r = look.rows[i]; auto& s = senseSlots[i]; if (s.kind != kind || !r.from || !r.can) continue; if (r.from == 3) { if (s.where[0]) made[s.id] = L""; continue; } auto k = same_.find(lower(r.spec)); if (k != same_.end() && s.where[0]) { made[s.id] = k->second; continue; } Str f = dir + L"\\" + s.id + (kind ? extOf(r.spec) : Str(L".wav"));         // several often share one file
        if (!ready(kind, r.spec, f)) { d.err = Str(L"The file for ") + s.name + L" couldn't be read:\n" + r.spec + L"\n\n" + (kind || extOf(r.spec) == L".wav" ? L"" : L"Sounds other than .wav can be up to a minute long. ") + L"Nothing was changed. Choose another one for it."; clearFolder(dir); tidyInUse(kind); return d; } if (s.where[0]) { made[s.id] = f; same_[lower(r.spec)] = f; } else signin = f; } step();
    readVals(at(kind, BEFORE), was); for (auto& x : before) { Val* k = find(was, x.key, x.name); bool t = k && k->touched; if (mine.is(x)) { Val y = k ? *k : *find(own, x.key, x.name); x = y; t = true; } x.touched = t; } Vals to = before, put;
    for (auto& m : made) { Val p = placeOf(*slotOf(kind, m.first)); if (Val* x = find(to, p.key, p.name)) { x->set(m.second); put.push_back(*x); } if (Val* x = find(before, p.key, p.name)) x->touched = true; d.count++; }
    if (kind == SE_CURSORS && !made.empty()) { DWORD none = 0; Val* n = find(to, CURSORS, L""), * s = find(to, CURSORS, L"Scheme Source"); n->set(L""); s->state = 2; s->missing = 0; s->type = REG_DWORD; s->data.assign((char*)&none, 4); put.push_back(*n); put.push_back(*s); find(before, CURSORS, L"")->touched = find(before, CURSORS, L"Scheme Source")->touched = true; }        // "(None)": what Windows itself writes for cursors picked one by one
    Vals first, changed, usual; readVals(at(kind, FIRST), first); bool differs = false; for (auto& x : before) { if (Val* k = find(first, x.key, x.name)) differs |= !k->like(x); if (x.touched) { changed.push_back(x); usual.push_back(*find(own, x.key, x.name)); } } Str when = stamp(false);
    if (!writeVals(kind, at(kind, BEFORE), before, when) || !regFile(at(kind, REG1), changed) || !regFile(at(kind, REG2), usual) || differs && !backupBeside(L"Windows " + Str(K[kind].folder) + L"\\" + K[kind].folder + L" " + stamp(true) + L".txt", toText(before, when, K[kind].low))) { d.err = L"The record of what you have now couldn't be written, so nothing was changed. Check that the drive isn't full."; clearFolder(dir); return d; }
    writeSafe(at(kind, L"Read Me.txt"), L"StormDock keeps the settings for Windows' " + what + L" here, so they can always be put back.\r\n\r\nIn StormDock: Settings > Windows Customization > Sounds & Cursors > Put Back.\r\n\r\nIf StormDock won't start: double-click \"" + REG1 + L"\" or \"" + REG2 + L"\", choose Yes, then sign out of Windows and in again.\r\n\r\nThe ones Windows is using are in the In Use folder. Put Windows' " + what + L" back before you delete it.\r\n"); step();
    if (!writeVals(kind, at(kind, UNFINISHED), now, when)) { d.err = L"StormDock couldn't write down what it was about to do, so nothing was changed."; clearFolder(dir); return d; } step();
    bool ok = writeAll(to); if (ok && !put.empty()) ok = writeVals(kind, at(kind, PUTNEW), put, when); step(); if (ok) { RegFlushKey(HKEY_CURRENT_USER); ok = DeleteFile(at(kind, UNFINISHED).c_str()) != 0; } if (!ok) { recoverNow(kind, s0); d.count = 0; d.err = L"Windows wouldn't take one of the changes. " + s0; return d; } step();
    if (put.empty()) DeleteFile(at(kind, PUT).c_str()); else { recoverNow(kind, s0); step(); }          // (moves Put New.txt into place)
    if (kind == SE_SOUNDS) { if (signin.empty()) DeleteFile(at(kind, SIGNIN).c_str()); else if (MoveFileEx(signin.c_str(), at(kind, SIGNIN).c_str(), MOVEFILE_REPLACE_EXISTING)) d.count++; else { d.err = L"The sound for signing in couldn't be put in place. The others are on."; signin.clear(); } }
    Str ap = L"Pack=" + plan.pack + L"\r\nSet=" + plan.set + L"\r\nWhen=" + when + L"\r\n"; for (auto& m : made) ap += L"Slot=" + m.first + L"\r\n"; if (!signin.empty()) ap += L"Slot=sign-in\r\n"; writeSafe(at(kind, APPLIED), ap); step(); d.ok = true; if (made.empty() && signin.empty()) forget(kind); tidyInUse(kind); tell(kind); return d;
}
SysDone senseApplyOne(int kind, const SensePlan& plan, const Str& id, bool put) {
    SenseLook k = senseLook(kind, plan); SensePlan p = plan; bool others = false; int from = 0; Str hp = k.pack, hs = k.set;
    for (int i = 0; i < senseSlotCount; i++) { auto& s = senseSlots[i]; auto& r = k.rows[i]; if (s.kind != kind) continue; if (id == s.id) { from = r.from; if (put && (!r.from || !r.can)) { SysDone d; d.err = L"There's nothing chosen for that one yet."; return d; } if (!put) r.from = 0; } else if (r.ours) { r.from = r.now.empty() ? 3 : 2; r.spec = r.now; r.can = others = true; } else r.from = 0; }
    if (!put || others && (hp != plan.pack || hs != plan.set)) { p.pack = put && others ? Str() : hp; p.set = put && others ? Str() : hs; } else if (put && from > 1 && !others) p.pack = p.set = L""; SysDone d = senseApply(kind, p, k); if (d.ok) d.count = 1; return d;
}
SysDone senseRestore(int kind, int which) {
    SysDone d; Turn turn(kind, which == SR_UNINSTALL ? 30000 : 10000); if (!turn.got) { d.err = L"Another StormDock is changing these. Try again in a moment."; return d; } steps = 0; Str s0; recoverNow(kind, s0); if (cutShort(kind)) DeleteFile(at(kind, UNFINISHED).c_str());        // (this puts everything back in any case)
    Vals now = readNow(kind), before, from, to, own = windowsOwn(kind); readVals(at(kind, BEFORE), before); Ours mine(kind); if (which == SR_FIRST && !readVals(at(kind, FIRST), from)) { d.err = L"The first record can't be read. The others still can."; return d; } if (which == SR_WINDOWS) from = own;
    for (auto& x : now) { Val* k = find(before, x.key, x.name); bool ours = mine.is(x), touched = k && k->touched; if (which == SR_UNINSTALL ? !ours : which == SR_BEFORE && !ours && !touched) continue; if (which == SR_WINDOWS && kind == SE_SOUNDS && !keyThere(HKEY_CURRENT_USER, x.key.substr(0, x.key.size() - 9))) continue; Val* t = which == SR_FIRST || which == SR_WINDOWS ? find(from, x.key, x.name) : k; Val y = t ? *t : *find(own, x.key, x.name); if (has(expand(y.text()), inUse(kind))) y = *find(own, x.key, x.name); to.push_back(y); if (!y.like(x)) d.count++; }
    SHCreateDirectoryEx(0, at(kind, L"").c_str(), 0); if (!to.empty()) { bool ok = writeVals(kind, at(kind, UNFINISHED), to, stamp(false)); step(); ok = ok && writeAll(to); if (ok) { RegFlushKey(HKEY_CURRENT_USER); step(); ok = DeleteFile(at(kind, UNFINISHED).c_str()) != 0; } if (!ok) { d.err = L"Not everything could be put back. StormDock tries again when it next starts. You can also double-click a .reg file in:\n" + at(kind, L""); return d; } } step();
    if (kind == SE_SOUNDS && DeleteFile(at(kind, SIGNIN).c_str())) d.count++; int left = 0; for (auto& x : readNow(kind)) left += has(expand(x.text()), inUse(kind)); if (!left) forget(kind); tidyInUse(kind); RemoveDirectory(at(kind, L"").c_str()); tell(kind); d.ok = !left && d.err.empty(); return d;
}

// ---- a pack of one's own ----
SysDone senseMake(int kind, const Str& dir, const SensePlan& plan, int what, const Str& name) {
    SysDone d; SenseLook k = what == SM_BLANK ? SenseLook() : senseLook(kind, plan); Str list; bool ok = true; int g = -1; for (int i = 0; i < senseSlotCount; i++) { auto& s = senseSlots[i]; if (s.kind != kind) continue; if (s.group != g) { g = s.group; list += L"\r\n" + Str(senseGroups[g]) + L"\r\n"; } list += L"    " + tidy(s.name) + L"\r\n"; if (what == SM_BLANK) continue; auto& r = k.rows[i]; Str f = r.from == 1 || r.from == 2 ? r.spec : what == SM_FILLED ? r.now : Str(); if (f.empty() || !PathFileExists(f.c_str())) continue; if (ready(kind, f, dir + L"\\" + tidy(s.name) + (kind ? extOf(f) : Str(L".wav")))) d.count++; else ok = false; }
    Str one = K[kind].one, low = K[kind].low; ok &= writeSafe(dir + L"\\" + K[kind].about, L"[" + one + L" Pack]\r\nName=" + name + L"\r\nMade By=\r\nAbout=\r\n");
    ok &= writeSafe(dir + L"\\Read Me.txt", L"A " + low + L" pack for StormDock.\r\n\r\n1.  Put your " + low + L"s in this folder, named as in the list below. For example: " + (kind ? L"Normal Select.cur" : L"Critical Stop.wav") + L"\r\n2.  Use " + (kind ? L".cur files, or .ani for ones that move. Each file says which point of it does the clicking: set that in the program you draw it with." : L".wav files. StormDock also takes .mp3, .m4a, .wma and .flac, up to a minute long, and turns them into .wav. Under two seconds is best for most.") + L"\r\n3.  Make only the ones you want. Windows keeps its own for the rest.\r\n4.  Open " + K[kind].about + L" and fill in the pack's name, and yours if you like.\r\n5.  In StormDock: Settings > Windows Customization > Sounds & Cursors > " + K[kind].folder + L" > Add A Pack. Choose this folder, or a .zip of it.\r\n\r\nSharing it: only share " + low + L"s you made or may pass on. Those taken from Windows belong to Microsoft" + Str(what == SM_FILLED ? L", and the ones this template started with are Windows' own, or from the set you had chosen. Replace or delete them first" : L"") + L".\r\n\r\nThe names\r\n" + list);
    d.ok = ok; if (!ok) d.err = L"One of them couldn't be read, or couldn't be written to:\n" + dir; return d;
}

// ---- signing in: Windows hasn't played a sound for it since Windows 7, so StormDock does when it starts ----
void senseSignIn() {
    Str f = at(SE_SOUNDS, SIGNIN); if (testMode || !PathFileExists(f.c_str())) return; background([f] {
        WTSINFO* i = 0; DWORD n = 0; if (!WTSQuerySessionInformation(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, WTSSessionInfo, (LPWSTR*)&i, &n) || !i) return; LONGLONG when = i->LogonTime.QuadPart; WTSFreeMemory(i); FILETIME t; GetSystemTimeAsFileTime(&t); LONGLONG now = (LONGLONG)t.dwHighDateTime << 32 | t.dwLowDateTime; if (!when || now < when || now - when > 3000000000ll) return;         // started later than five minutes in: by hand, or after an update
        wchar_t id[40]; swprintf_s(id, L"%lld", when); Str note = at(SE_SOUNDS, L"Signed In.txt"), was; readTextFile(note, was, 100); if (was == id || !writeSafe(note, id)) return; PlaySound(f.c_str(), 0, SND_FILENAME | SND_SYNC | SND_NODEFAULT); });
}

// StormDock.exe --windows-sounds before | first | windows | uninstall [quiet], and the same for --windows-cursors. Nothing else of StormDock starts
bool sensesArg(PWSTR* a, int n, int& code) {
    if (n < 3) return false; Str k = a[1], v = a[2]; int kind = k == L"--windows-sounds" ? SE_SOUNDS : k == L"--windows-cursors" ? SE_CURSORS : -1; if (kind < 0) return false; int w = v == L"before" ? SR_BEFORE : v == L"first" ? SR_FIRST : v == L"windows" ? SR_WINDOWS : v == L"uninstall" ? SR_UNINSTALL : -1; code = 2; if (w < 0) return true;
    SysDone d = senseRestore(kind, w); code = d.ok ? 0 : 1; if (w != SR_UNINSTALL && !(n > 3 && !wcscmp(a[3], L"quiet"))) MessageBox(0, d.ok ? kind ? L"Windows' cursors were put back." : L"Windows' sounds were put back." : d.err.c_str(), L"StormDock", d.ok ? MB_OK : MB_ICONWARNING); return true;
}
