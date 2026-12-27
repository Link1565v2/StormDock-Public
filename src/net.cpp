// Is the PC behind a network path there? Windows can wait 20 seconds or more on one that isn't, so nothing touches a share before
// its PC has answered here. Each PC is asked once however many icons need it, and the answer is kept for a little while.
#include "common.h"
#include <ws2tcpip.h>
#include <winnetwk.h>
#include <condition_variable>
#include <map>
#include <mutex>
#include <thread>

// The PC a path is on, or "" when it's on this one (or is something a file sharing check can't judge, such as WSL).
Str netHost(const Str& path) {
    Str p = path; if (!p.empty() && p[0] == L'"') p.erase(0, 1);
    if (p.size() > 1 && p[1] == L':') {
        wchar_t root[] = { p[0], L':', L'\\', 0 }, drive[] = { p[0], L':', 0 }, b[1024]; UINT k = GetDriveType(root); if (k != DRIVE_REMOTE && k != DRIVE_NO_ROOT_DIR) return L"";
        DWORD n = 1024; DWORD e = WNetGetConnection(drive, b, &n); if (e != NO_ERROR && e != ERROR_CONNECTION_UNAVAIL) { n = sizeof b; if (RegGetValue(HKEY_CURRENT_USER, (Str(L"Network\\") + p[0]).c_str(), L"RemotePath", RRF_RT_REG_SZ, 0, b, &n)) return L""; } p = b;
    }
    if (p.size() < 3 || p[0] != L'\\' || p[1] != L'\\') return L""; Str h = p.substr(2, p.find(L'\\', 2) == Str::npos ? Str::npos : p.find(L'\\', 2) - 2);
    if (h.empty() || h == L"?" || h == L"." || h.find(L'@') != Str::npos || !_wcsicmp(h.c_str(), L"wsl$") || !_wcsicmp(h.c_str(), L"wsl.localhost") || !_wcsicmp(h.c_str(), L"tsclient")) return L"";
    CharUpperBuff(&h[0], (DWORD)h.size()); return h;
}

static bool answers(const Str& host) {
    static std::once_flag once; std::call_once(once, [] { WSADATA d; WSAStartup(MAKEWORD(2, 2), &d); });
    ADDRINFOW want{}, *list = 0; want.ai_socktype = SOCK_STREAM; if (GetAddrInfoW(host.c_str(), L"445", &want, &list)) return false;
    std::vector<WSAPOLLFD> v; bool up = false;
    for (auto a = list; a && !up; a = a->ai_next) { SOCKET s = socket(a->ai_family, SOCK_STREAM, IPPROTO_TCP); if (s == INVALID_SOCKET) continue; u_long on = 1; ioctlsocket(s, FIONBIO, &on); if (!connect(s, a->ai_addr, (int)a->ai_addrlen)) up = true; else if (WSAGetLastError() != WSAEWOULDBLOCK) { up = WSAGetLastError() == WSAECONNREFUSED; closesocket(s); continue; } v.push_back({ s, POLLOUT, 0 }); }
    ULONGLONG end = GetTickCount64() + 1500;
    while (!up && !v.empty() && GetTickCount64() < end) {
        if (WSAPoll(v.data(), (ULONG)v.size(), (int)(end - GetTickCount64())) <= 0) break;
        for (size_t i = 0; i < v.size(); ) { if (!v[i].revents) { i++; continue; } int e = 0, n = sizeof e; getsockopt(v[i].fd, SOL_SOCKET, SO_ERROR, (char*)&e, &n); if ((!e && v[i].revents & POLLOUT) || e == WSAECONNREFUSED) up = true; closesocket(v[i].fd); v.erase(v.begin() + i); }      // a refusal still means it's switched on
    }
    for (auto& f : v) closesocket(f.fd); FreeAddrInfoW(list); return up;
}

// keep: how old an answer may be. wait: how long to wait for a new one; no answer by then counts as offline. Not for the dock's own thread.
bool netUp(const Str& host, DWORD keep, DWORD wait) {
    struct Pc { bool busy = false, up = false; ULONGLONG at = 0; }; static std::mutex m; static std::condition_variable cv; static std::map<Str, Pc> pcs;
    if (host.empty()) return true; std::unique_lock<std::mutex> l(m); Pc& p = pcs[host];
    if (!p.busy && (!p.at || GetTickCount64() - p.at >= keep)) { p.busy = true; std::thread([host] { bool up = answers(host); { std::lock_guard<std::mutex> l(m); Pc& p = pcs[host]; p.up = up; p.at = GetTickCount64(); p.busy = false; } cv.notify_all(); }).detach(); }
    return cv.wait_for(l, std::chrono::milliseconds(wait), [&] { return !p.busy; }) && p.up;
}
