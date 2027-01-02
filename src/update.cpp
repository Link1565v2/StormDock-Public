// Updates from StormDock's own GitHub releases. Looking and downloading happen on a side thread; the dock never waits for them.
//
// The new exe is downloaded beside the running one as StormDock.new.exe and must match the size and SHA-256 GitHub gives for it,
// the version of its release and, once UPDATE_KEY is set, a signature made with the project's own key. Only then is the running exe
// renamed to StormDock.old.exe and the new one put in its place. The old version then closes its dock, starts the new one and waits:
// if that hasn't said within 30 seconds that it's running (--updated <from> <event>, which every later version must keep answering),
// the old exe is put back and started again. Settings aren't part of any of this; what happened is noted in update.ini beside them.
#include "common.h"
#include "version.h"
#include "skins.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <mutex>
#include <thread>
#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "version.lib")

const wchar_t* const appVersion = L"" VERSION_TEXT;
static const wchar_t* ASSETS = L"https://github.com/Link1565v2/";       // the account, not the repository: renaming that must not stop updates, and the signature is what proves a file
static Str feed = L"https://api.github.com/repos/Link1565v2/StormDock-Public/releases/latest", testRoot;       // testRoot: --update-feed, for tests, on this PC only

struct Release { Str version, url, sha, sigUrl, notes; size_t size = 0; };
struct Result { bool install = false, ok = false, folder = false, network = false; Str err; Release rel; };

// All of these belong to the dock's own thread.
static HWND hUp; static int busy = 0; static bool byHand = false, folderBad = false, going = false, showPage = false; static Release latest; static Str problem, checkedAt, cameFrom, failedNow, failedBefore, healthName;       // failedBefore: the version that was tried here and didn't start
static ULONGLONG nextCheck = 0, nextTry = 0; static HANDLE health = 0; static std::mutex swapLock;     // held while files are being swapped, so StormDock can't close halfway

// ---- small pieces ----
static Str mePath() { static Str p = [] { Str b(32768, 0); b.resize(GetModuleFileName(0, &b[0], (DWORD)b.size())); return b; }(); return p; }
static Str beside(const wchar_t* tag) { Str p = mePath(); size_t dot = p.size() > 4 && !_wcsicmp(p.c_str() + p.size() - 4, L".exe") ? p.size() - 4 : p.size(); return p.substr(0, dot) + L"." + tag + L".exe"; }
static Str folder() { return mePath().substr(0, mePath().rfind(L'\\')); }
static Str stateFile() { return dataDir + L"\\update.ini"; }
static Str recall(const wchar_t* k) { wchar_t b[256]; GetPrivateProfileString(L"Update", k, L"", b, 256, stateFile().c_str()); return b; }
static void record(const wchar_t* k, const Str& v) { SHCreateDirectoryEx(0, dataDir.c_str(), 0); WritePrivateProfileString(L"Update", k, v.c_str(), stateFile().c_str()); }
static void outcome(const Str& s) { SYSTEMTIME t; GetLocalTime(&t); wchar_t b[32]; swprintf_s(b, L"%04d-%02d-%02d %02d:%02d:%02d ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond); record(L"Last", b + s); }
static Str wide(const std::string& s) { Str o(MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), 0, 0), 0); if (!o.empty()) MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &o[0], (int)o.size()); return o; }
static bool starts(const Str& s, const Str& with) { return s.size() > with.size() && !_wcsnicmp(s.c_str(), with.c_str(), with.size()); }

// "v1.2.3" or "1.2.3" as one number that can be compared; -1 when it isn't exactly that.
static long long versionOf(const Str& s) {
    size_t i = !s.empty() && (s[0] == L'v' || s[0] == L'V'); long long v = 0;
    for (int part = 0; part < 3; part++) { size_t from = i; int n = 0; while (i < s.size() && s[i] >= L'0' && s[i] <= L'9' && i - from < 5) n = n * 10 + (s[i++] - L'0'); if (i == from || n > 65535) return -1; v = v << 16 | n; if (part < 2 && (i >= s.size() || s[i++] != L'.')) return -1; }
    return i == s.size() ? v : -1;
}

// ---- reading GitHub's answer ----
struct Json {
    char kind = 0; std::string s; double n = 0; std::vector<std::string> keys; std::vector<Json> v;          // kind: s n o a, or 0 for null, true and false
    const Json& operator[](const char* k) const { static const Json none; for (size_t i = 0; i < keys.size(); i++) if (keys[i] == k) return v[i]; return none; }
};
struct Reader {
    const char* p; const char* end; bool bad = false;
    void gap() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
    bool eat(char c) { gap(); if (p < end && *p == c) { p++; return true; } return false; }
    unsigned hex4() { unsigned u = 0; for (int i = 0; i < 4; i++) { char c = p < end ? *p++ : 0; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (d < 0) { bad = true; return 0; } u = u << 4 | d; } return u; }
    std::string text() {
        std::string o; if (!eat('"')) { bad = true; return o; }
        while (p < end && *p != '"') {
            char c = *p++; if (c != '\\') { o += c; continue; } if (p >= end) break; c = *p++;
            if (c == 'n') o += '\n'; else if (c == 't') o += '\t'; else if (c == 'r' || c == 'b' || c == 'f') continue; else if (c != 'u') o += c;
            else { unsigned u = hex4(); if (u >= 0xD800 && u < 0xDC00 && end - p > 1 && p[0] == '\\' && p[1] == 'u') { p += 2; u = 0x10000 + ((u - 0xD800) << 10) + ((hex4() - 0xDC00) & 0x3FF); }
                if (u < 0x80) o += (char)u; else if (u < 0x800) { o += (char)(0xC0 | u >> 6); o += (char)(0x80 | (u & 63)); } else if (u < 0x10000) { o += (char)(0xE0 | u >> 12); o += (char)(0x80 | (u >> 6 & 63)); o += (char)(0x80 | (u & 63)); } else { o += (char)(0xF0 | u >> 18); o += (char)(0x80 | (u >> 12 & 63)); o += (char)(0x80 | (u >> 6 & 63)); o += (char)(0x80 | (u & 63)); } }
        }
        if (p >= end) bad = true; else p++; return o;
    }
    Json value(int depth = 0) {
        Json j; gap(); if (p >= end || depth > 40) { bad = true; return j; }
        if (*p == '"') { j.kind = 's'; j.s = text(); }
        else if (*p == '{' || *p == '[') { bool ob = *p++ == '{'; char close = ob ? '}' : ']'; j.kind = ob ? 'o' : 'a'; if (eat(close)) return j; do { if (ob) { gap(); j.keys.push_back(text()); if (!eat(':')) bad = true; } if (bad) return j; j.v.push_back(value(depth + 1)); } while (!bad && eat(',')); if (!eat(close)) bad = true; }
        else { std::string w; while (p < end && !strchr(",]} \r\n\t", *p)) w += *p++; if (w.empty()) bad = true; else if (w != "null" && w != "true" && w != "false") { j.kind = 'n'; j.n = atof(w.c_str()); } }
        return j;
    }
};

// Release notes are written for GitHub: take out the marks that only mean something there.
static Str plainNotes(const std::string& in) {
    Str s = wide(in), o; size_t p = 0; if (s.size() > 6000) s.resize(6000);
    while (p < s.size()) {
        size_t e = std::min(s.find(L'\n', p), s.size()); Str l = s.substr(p, e - p); p = e + 1; size_t h = l.find_first_not_of(L'#'); if (h && h != Str::npos && l[h] == L' ') l.erase(0, h + 1);
        if (l.size() > 1 && (l[0] == L'-' || l[0] == L'*') && l[1] == L' ') l[0] = L'•'; for (size_t q; (q = l.find(L"**")) != Str::npos; ) l.erase(q, 2); for (auto& c : l) if (c < 32) c = L' '; l.erase(std::remove(l.begin(), l.end(), L'`'), l.end()); o += l + L"\n";
    }
    while (!o.empty() && o.back() == L'\n') o.pop_back(); return o;
}

// ---- the side thread ----
struct Got { DWORD status = 0, err = 0; std::string body; bool strange = false; };       // strange: it came from somewhere it shouldn't
static bool allowed(const Str& url) {       // where an answer may come from, after any redirect
    if (!testRoot.empty()) return starts(url, testRoot); if (!starts(url, L"https://")) return false; Str h = url.substr(8, url.find_first_of(L"/?#", 8) - 8); const Str tail = L".githubusercontent.com";
    return !_wcsicmp(h.c_str(), L"api.github.com") || !_wcsicmp(h.c_str(), L"github.com") || (h.size() > tail.size() && !_wcsicmp(h.c_str() + h.size() - tail.size(), tail.c_str()) && h.find(L'@') == Str::npos);
}
static Got fetch(const Str& url, size_t most) {
    Got g; if (!allowed(url)) { g.strange = true; return g; } URL_COMPONENTS u{ sizeof u }; wchar_t host[256]; u.lpszHostName = host; u.dwHostNameLength = 256; u.dwUrlPathLength = u.dwExtraInfoLength = (DWORD)-1; if (!WinHttpCrackUrl(url.c_str(), 0, 0, &u)) { g.strange = true; return g; }
    Str path = Str(u.lpszUrlPath); HINTERNET s = WinHttpOpen(L"StormDock", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, 0, 0, 0), c = 0, r = 0; if (s) WinHttpSetTimeouts(s, 10000, 10000, 15000, 20000);
    if (s) c = WinHttpConnect(s, host, u.nPort, 0); if (c) r = WinHttpOpenRequest(c, L"GET", path.c_str(), 0, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, (u.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0) | WINHTTP_FLAG_REFRESH);
    if (r) { DWORD off = WINHTTP_DISABLE_COOKIES | WINHTTP_DISABLE_AUTHENTICATION, pol = WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP; WinHttpSetOption(r, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof off); WinHttpSetOption(r, WINHTTP_OPTION_REDIRECT_POLICY, &pol, sizeof pol); }
    if (!r || !WinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, 0, 0, 0, 0) || !WinHttpReceiveResponse(r, 0)) g.err = GetLastError();
    else {
        DWORD n = sizeof g.status; WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, 0, &g.status, &n, 0); wchar_t at[4096]; n = sizeof at; if (!WinHttpQueryOption(r, WINHTTP_OPTION_URL, at, &n) || !allowed(at)) g.strange = true;
        ULONGLONG stop = GetTickCount64() + 10 * 60000; char b[16384]; while (!g.strange) { if (!WinHttpReadData(r, b, sizeof b, &n)) { g.err = GetLastError(); break; } if (!n) break; g.body.append(b, n); if (g.body.size() > most) break; if (GetTickCount64() > stop) { g.err = ERROR_WINHTTP_TIMEOUT; break; } }
    }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s); return g;
}
static bool fetched(const Got& g, Result& x, bool file) {      // false, with why in plain words
    if (g.strange) x.err = L"The answer didn't come from StormDock's releases on GitHub, so it wasn't used.";
    else if (g.err == ERROR_WINHTTP_SECURE_FAILURE) x.err = L"A secure connection to GitHub couldn't be made, so nothing was downloaded. Check that this PC's date and time are right.";
    else if (g.err && file && !g.body.empty()) x.network = true, x.err = L"The download was cut short.";
    else if (g.err) x.network = true, x.err = L"GitHub couldn't be reached. Check the internet connection, then try again.";
    else if (g.status == 403 || g.status == 429) x.network = true, x.err = L"GitHub is limiting requests from this internet connection. Try again in an hour.";
    else if (g.status != 200) x.network = true, x.err = L"GitHub answered with an error (" + std::to_wstring(g.status) + L"). Try again later."; else return true; return false;
}

static void look(Result& x) {
    Got g = fetch(feed, 4u << 20); if (g.status == 404 && !g.strange) { x.ok = true; return; }       // nothing published yet
    if (!fetched(g, x, false)) return; Reader r{ g.body.data(), g.body.data() + g.body.size() }; Json j = r.value(); Release& k = x.rel; Str tag = wide(j["tag_name"].s);
    if (r.bad || versionOf(tag) < 0) { x.network = true; x.err = L"GitHub's answer couldn't be read. Try again later."; return; } k.version = tag[0] == L'v' || tag[0] == L'V' ? tag.substr(1) : tag; k.notes = plainNotes(j["body"].s); x.ok = true;
    for (auto& a : j["assets"].v) { Str u = wide(a["browser_download_url"].s); if (!starts(u, testRoot.empty() ? ASSETS : testRoot)) continue; if (a["name"].s == "StormDock.exe") { k.url = u; k.size = a["size"].n > 0 && a["size"].n < 1e9 ? (size_t)a["size"].n : 0; k.sha = wide(a["digest"].s); } else if (a["name"].s == "StormDock.exe.sig") k.sigUrl = u; }
}

Str sha256(const void* p, size_t n) {
    BYTE h[32]; if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, 0, 0, (PUCHAR)p, (ULONG)n, h, 32)) return L""; Str o; wchar_t b[3]; for (BYTE v : h) { swprintf_s(b, L"%02x", v); o += b; } return o;
}
static std::vector<BYTE> from64(const std::string& s) { DWORD n = 0; std::vector<BYTE> v; if (s.empty() || !CryptStringToBinaryA(s.c_str(), (DWORD)s.size(), CRYPT_STRING_BASE64, 0, &n, 0, 0)) return v; v.resize(n); CryptStringToBinaryA(s.c_str(), (DWORD)s.size(), CRYPT_STRING_BASE64, v.data(), &n, 0, 0); return v; }
// An ECDSA P-256 signature over "StormDock <version> <sha256>", so an older release can't be passed off as a newer one either.
static bool signedByUs(const Str& version, const Str& sha, const std::string& sig64) {
    auto key = from64(UPDATE_KEY), sig = from64(sig64); if (key.size() != 64 || sig.size() != 64) return false; std::string m; for (wchar_t c : L"StormDock " + version + L" " + sha) m += (char)c;
    BYTE h[32]; if (BCryptHash(BCRYPT_SHA256_ALG_HANDLE, 0, 0, (PUCHAR)m.data(), (ULONG)m.size(), h, 32)) return false; std::vector<BYTE> blob(sizeof(BCRYPT_ECCKEY_BLOB)); *(BCRYPT_ECCKEY_BLOB*)blob.data() = { BCRYPT_ECDSA_PUBLIC_P256_MAGIC, 32 }; blob.insert(blob.end(), key.begin(), key.end());
    BCRYPT_KEY_HANDLE k = 0; if (BCryptImportKeyPair(BCRYPT_ECDSA_P256_ALG_HANDLE, 0, BCRYPT_ECCPUBLIC_BLOB, &k, blob.data(), (ULONG)blob.size(), 0)) return false; bool ok = !BCryptVerifySignature(k, 0, h, 32, sig.data(), 64, 0); BCryptDestroyKey(k); return ok;
}
static long long fileVersion(const Str& f) { DWORD z, n = GetFileVersionInfoSize(f.c_str(), &z); std::vector<BYTE> b(n); VS_FIXEDFILEINFO* i = 0; UINT l; if (!n || !GetFileVersionInfo(f.c_str(), 0, n, b.data()) || !VerQueryValue(b.data(), L"\\", (void**)&i, &l) || !i) return -1; return (long long)i->dwFileVersionMS << 16 | i->dwFileVersionLS >> 16; }
static bool readBack(const Str& f, std::string& o) { HANDLE h = CreateFile(f.c_str(), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, 0, 0); if (h == INVALID_HANDLE_VALUE) return false; DWORD n = GetFileSize(h, 0), got = 0; o.resize(n); bool ok = n != INVALID_FILE_SIZE && ReadFile(h, &o[0], n, &got, 0) && got == n; CloseHandle(h); return ok; }
static bool move(const Str& a, const Str& b, int tries = 15) {      // virus scanners like to hold a new file for a moment
    for (;;) { if (MoveFileEx(a.c_str(), b.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true; DWORD e = GetLastError(); if (--tries <= 0 || (e != ERROR_SHARING_VIOLATION && e != ERROR_ACCESS_DENIED && e != ERROR_LOCK_VIOLATION)) { SetLastError(e); return false; } Sleep(200); }
}
// Windows' own record of a copy put here by the installer (installer\setup.iss has the same number), or 0 when this one wasn't.
static HKEY installed(REGSAM how) {
    HKEY k; if (RegOpenKeyEx(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{7C1E5B0A-2F64-4D39-A8B1-53D6E90F4C27}_is1", 0, KEY_QUERY_VALUE | how, &k)) return 0;
    wchar_t b[1024]; DWORD n = sizeof b; Str at; if (!RegGetValue(k, 0, L"InstallLocation", RRF_RT_REG_SZ, 0, b, &n)) at = b; while (!at.empty() && at.back() == L'\\') at.pop_back(); if (!at.empty() && !_wcsicmp(at.c_str(), folder().c_str())) return k; RegCloseKey(k); return 0;
}
bool installedHere() { HKEY k = installed(0); if (k) RegCloseKey(k); return k != 0; }
static void noteVersion() {         // the installer wrote its own version there, and an update since then has changed it
    HKEY k = installed(KEY_SET_VALUE); if (!k) return; wchar_t b[64]; DWORD n = sizeof b, a = VER_A, i = VER_B; if (RegGetValue(k, 0, L"DisplayVersion", RRF_RT_REG_SZ, 0, b, &n) || wcscmp(b, appVersion)) {
        RegSetValueEx(k, L"DisplayVersion", 0, REG_SZ, (const BYTE*)appVersion, (DWORD)(wcslen(appVersion) + 1) * 2); for (auto v : { L"VersionMajor", L"MajorVersion" }) RegSetValueEx(k, v, 0, REG_DWORD, (BYTE*)&a, 4); for (auto v : { L"VersionMinor", L"MinorVersion" }) RegSetValueEx(k, v, 0, REG_DWORD, (BYTE*)&i, 4);
    } RegCloseKey(k);
}
static void cantWrite(Result& x) {
    DWORD e = GetLastError(); if (e == ERROR_DISK_FULL || e == ERROR_HANDLE_DISK_FULL) x.err = L"There isn't enough space on the disk for the new version."; else { x.folder = true; x.err = L"StormDock can't change files in its own folder:\n" + folder(); if (HKEY k = installed(0)) { RegCloseKey(k); x.err += L"\nRun StormDock's Setup again to put that right, or to choose another folder."; } else x.err += L"\nMove StormDock.exe to a folder you can change, such as one in Documents, and start it from there."; }
}

static void install(Result& x) {
    const Release& k = x.rel; Str part = beside(L"new"); if (k.url.empty() || !k.size || k.size > 100u << 20 || !starts(k.sha, L"sha256:")) { x.network = true; x.err = L"StormDock " + k.version + L" is out, but its file isn't ready on GitHub yet. Try again later."; return; }
    HANDLE h = CreateFile(part.c_str(), GENERIC_WRITE, 0, 0, CREATE_ALWAYS, 0, 0); if (h == INVALID_HANDLE_VALUE) { cantWrite(x); return; }
    Got g = fetch(k.url, k.size), s; bool ok = fetched(g, x, true); if (ok && UPDATE_KEY[0]) { if (k.sigUrl.empty()) { ok = false; x.err = L"The new version isn't signed with StormDock's key, so it wasn't used."; } else { s = fetch(k.sigUrl, 1000); ok = fetched(s, x, true); } }
    if (ok && g.body.size() < k.size) { ok = false; x.network = true; x.err = L"The download was cut short."; } DWORD put = 0; if (ok && !(WriteFile(h, g.body.data(), (DWORD)g.body.size(), &put, 0) && put == g.body.size() && FlushFileBuffers(h))) { ok = false; cantWrite(x); } CloseHandle(h);
    if (ok) {                                       // judged by what is now on the disk, not by what was sent
        std::string f; Str sha; if (readBack(part, f)) sha = sha256(f.data(), f.size());
        if (f.size() != k.size || sha.empty() || _wcsicmp(sha.c_str(), k.sha.c_str() + 7)) ok = false, x.err = L"The download didn't match its checksum, so it wasn't used."; else if (UPDATE_KEY[0] && !signedByUs(k.version, sha, s.body)) ok = false, x.err = L"The new version isn't signed with StormDock's key, so it wasn't used.";
        else if (fileVersion(part) != versionOf(k.version)) ok = false, x.err = L"The file on GitHub isn't version " + k.version + L", so it wasn't used.";
    }
    if (ok) {
        std::lock_guard<std::mutex> l(swapLock); Str old = beside(L"old");
        if (!move(mePath(), old)) { ok = false; cantWrite(x); } else if (!move(part, mePath())) { DWORD e = GetLastError(); move(old, mePath(), 50); SetLastError(e); ok = false; cantWrite(x); }
    }
    if (!ok) DeleteFile(part.c_str()); else x.ok = true;
}

static void begin(bool inst, bool hand) {
    if (busy || going || !hUp) return; busy = inst ? 2 : 1; byHand = hand; problem.clear(); folderBad = false; auto* x = new Result; x->install = inst; if (inst) x->rel = latest;
    std::thread([x] { if (x->install) install(*x); else look(*x); if (!PostMessage(hUp, WM_APP, 0, (LPARAM)x)) delete x; }).detach(); uiRefresh();
}

// ---- the dock's thread ----
static bool newer() { return versionOf(latest.version) > versionOf(appVersion); }
static bool quiet() {       // nobody is at the PC, and nothing is on the full screen
    if (uiOpen()) return false; if (!testRoot.empty()) return true; LASTINPUTINFO i{ sizeof i }; if (!GetLastInputInfo(&i) || GetTickCount() - i.dwTime < 5 * 60000) return false;
    QUERY_USER_NOTIFICATION_STATE q; return FAILED(SHQueryUserNotificationState(&q)) || (q != QUNS_BUSY && q != QUNS_RUNNING_D3D_FULL_SCREEN && q != QUNS_PRESENTATION_MODE);
}
static void tell(const Str& t, const Str& s) { if (!testMode) trayNote(t, s, 5); }

static void done(Result& x) {
    ULONGLONG now = GetTickCount64(); busy = 0; problem = x.err; folderBad = x.folder;
    if (!x.install) {
        nextCheck = now + (x.ok ? 24 : 1) * 3600000ull; if (x.ok) { latest = x.rel; wchar_t b[40]; GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, 0, 0, b, 40); checkedAt = b; }
        if (x.ok && newer() && cfg.updates == 1 && !byHand && recall(L"Told") != latest.version) { record(L"Told", latest.version); tell(L"StormDock " + latest.version + L" Is Available", L"Click here to see what's new and update."); }
    } else if (x.ok) { going = true; PostMessage(hMain, WM_CLOSE, 0, 0); return; }       // carries on in updateFinish
    else {
        outcome(latest.version + L" not installed: " + x.err.substr(0, x.err.find(L'\n'))); nextTry = now + (x.network ? 1 : 24) * 3600000ull;
        if (!byHand && !x.network && recall(L"Told") != latest.version) { record(L"Told", latest.version); tell(L"StormDock " + latest.version + L" Couldn't Be Installed", L"Nothing was changed. Click here to see why."); }
    }
    uiRefresh();
}
static void tick() {
    if (busy || going) return; ULONGLONG now = GetTickCount64(); if (cfg.updates && now >= nextCheck) { begin(false, false); return; }
    if (cfg.updates == 2 && newer() && now >= nextTry && failedBefore != latest.version && quiet()) begin(true, false);
}
static LRESULT CALLBACK upProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_APP) { std::unique_ptr<Result> x((Result*)l); done(*x); return 0; }
    if (m == WM_TIMER) { if (w == 1) tick(); else { KillTimer(h, w); if (health) SetEvent(health); } return 0; } return DefWindowProc(h, m, w, l);
}

UpdateLook updateLook() {
    UpdateLook o; o.busy = busy || going; o.folder = folderBad; if (newer()) o.newer = latest.version; o.notes = latest.notes; o.notesFor = latest.version; bool dud = newer() && failedBefore == latest.version; o.bad = !busy && !going && (dud || !problem.empty());
    if (busy == 1) o.status = L"Looking for a new version…"; else if (busy || going) o.status = L"Downloading StormDock " + latest.version + L"…"; else if (!problem.empty()) o.status = problem; else if (dud) o.status = L"StormDock " + latest.version + L" is available, but it didn't start properly here before, so " + appVersion + L" was put back. Your settings weren't touched.";
    else if (newer()) o.status = L"StormDock " + latest.version + L" is available." + (cfg.updates == 2 ? L" It installs when you're next away from the PC." : L"");
    else if (!checkedAt.empty()) o.status = (latest.version.empty() ? Str(L"Nothing has been released yet.") : Str(L"You have the newest version.")) + L" Checked at " + checkedAt + L".";
    else if (!cameFrom.empty()) o.status = L"Updated from " + cameFrom + L"."; else o.status = L"Not checked since StormDock started."; return o;
}
void updateCheck() { begin(false, true); }
void updateInstall() { if (newer()) begin(true, true); }

bool updateArg(PWSTR* a, int n, int& i) {
    Str s = a[i]; if (s == L"--updated" && i + 2 < n) { cameFrom = a[++i]; healthName = a[++i]; } else if (s == L"--update-failed" && i + 1 < n) failedNow = a[++i]; else if (s == L"--show-updates") showPage = true;
    else if (s == L"--update-feed" && i + 1 < n) { Str u = a[++i]; if (testMode && starts(u, L"http://127.0.0.1:")) { feed = u; testRoot = u.substr(0, u.find(L'/', 7)) + L"/"; } } else return false; return true;
}
void updateStart() {
    noteVersion();
    WNDCLASS c{}; c.lpfnWndProc = upProc; c.hInstance = hInst; c.lpszClassName = L"StormDockUpdate"; RegisterClass(&c); hUp = CreateWindowEx(0, L"StormDockUpdate", 0, 0, 0, 0, 0, 0, HWND_MESSAGE, 0, hInst, 0); bool test = !testRoot.empty();
    failedBefore = recall(L"Failed"); if (!healthName.empty()) { health = OpenEvent(EVENT_MODIFY_STATE, FALSE, healthName.c_str()); SetTimer(hUp, 2, 3000, 0); } if (healthName.empty()) DeleteFile(beside(L"new").c_str()), DeleteFile(beside(L"failed").c_str()), skinsTidyParts();       // left by a download that was interrupted, and by older versions. Not just after an update: the old version may have to come back
    nextCheck = GetTickCount64() + (test ? 2000 : 60000); if (!testMode || test) SetCoalescableTimer(hUp, 1, test ? 1000 : 60000, 0, test ? 0 : 20000);       // other test copies don't look by themselves
    if (!failedNow.empty()) { problem = L"StormDock " + failedNow + L" didn't start properly, so " + appVersion + L" was put back. Your settings weren't touched."; if (!showPage) tell(L"StormDock " + failedNow + L" Didn't Start", Str(L"You're still on ") + appVersion + L", and your settings weren't touched."); }
    else if (!cameFrom.empty() && !showPage) tell(L"StormDock Was Updated", Str(L"You now have ") + appVersion + L". Click here to see what's new."); if (showPage) { openSettings(5); if (failedNow.empty()) updateCheck(); }
}

static Str quoted(const Str& s) { Str o = L"\""; size_t back = 0; for (wchar_t c : s) { if (c == L'\\') back++; else back = 0; o += c; } return o + Str(back, L'\\') + L"\""; }
static HANDLE start(const Str& exe, const Str& extra) {
    Str l = quoted(exe); if (testMode) l += L" --test"; if (ownData) l += L" --data " + quoted(dataDir); if (!testRoot.empty()) l += L" --update-feed " + quoted(feed); if (byHand) l += L" --show-updates"; l += extra;
    STARTUPINFO si{ sizeof si }; PROCESS_INFORMATION pi{}; if (!CreateProcess(exe.c_str(), &l[0], 0, 0, FALSE, 0, 0, 0, &si, &pi)) return 0; AllowSetForegroundWindow(pi.dwProcessId); CloseHandle(pi.hThread); return pi.hProcess;
}
// Called as StormDock closes. After an update it starts the new version, makes sure it's running, and goes back to this one if not.
void updateFinish(HANDLE single) {
    std::lock_guard<std::mutex> l(swapLock); if (health) SetEvent(health); if (!going) return; EnumThreadWindows(GetCurrentThreadId(), [](HWND h, LPARAM) -> BOOL { ShowWindow(h, SW_HIDE); return TRUE; }, 0); if (single) CloseHandle(single);
    Str name = L"Local\\StormDockUpdate" + std::to_wstring(GetCurrentProcessId()), old = beside(L"old"), dud = beside(L"failed"); HANDLE w[2] = { CreateEvent(0, TRUE, FALSE, name.c_str()), start(mePath(), Str(L" --as-before --updated ") + appVersion + L" " + name) }; bool ok = false;
    if (w[0] && w[1]) for (ULONGLONG end = GetTickCount64() + 30000, now; (now = GetTickCount64()) < end; ) { DWORD r = MsgWaitForMultipleObjects(2, w, FALSE, (DWORD)(end - now), QS_ALLINPUT); if (r != WAIT_OBJECT_0 + 2) { ok = r == WAIT_OBJECT_0; break; } MSG m; while (PeekMessage(&m, 0, 0, 0, PM_REMOVE)) DispatchMessage(&m); }
    if (ok) { outcome(Str(appVersion) + L" to " + latest.version + L": installed"); return; } if (w[1]) { TerminateProcess(w[1], 1); WaitForSingleObject(w[1], 5000); }
    record(L"Failed", latest.version); outcome(latest.version + L" didn't start, " + appVersion + L" put back"); move(mePath(), dud, 50); bool back = move(old, mePath(), 50); start(back ? mePath() : old, L" --as-before --update-failed " + latest.version); DeleteFile(dud.c_str());
}
