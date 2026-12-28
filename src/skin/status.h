// Network, sound and battery beside the clock, as pictures the user has imported: .ico files in one folder, put there by StormDock's settings. A sign without one keeps the usual
// font sign. The state is read on a thread of its own, since Windows may take its time to answer, and only while there is a picture to show it with.
#pragma once
#include "wrap.h"
#include <string>
#include <map>
#include <memory>
#include <mutex>
#include <shlobj.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <roapi.h>
#include <wrl.h>
#include <wrl/wrappers/corewrappers.h>
#include <windows.networking.connectivity.h>
#pragma comment(lib, "runtimeobject.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")

namespace status {
using Microsoft::WRL::ComPtr; namespace net = ABI::Windows::Networking::Connectivity; enum { WM_STATE = WM_APP + 3 };
struct State { int kind = -1, bars = 0, volume = -1; bool limited = false, mute = false; bool operator==(const State& o) const { return kind == o.kind && bars == o.bars && volume == o.volume && limited == o.limited && mute == o.mute; } };       // kind: -1 not known yet, 0 none, 1 cable, 2 Wi-Fi, 3 airplane mode. volume: in hundredths, -1 not known, -2 nothing to play on
struct Reader { HANDLE stop = CreateEvent(0, TRUE, FALSE, 0), poke = CreateEvent(0, FALSE, FALSE, 0); HWND to = 0; bool net = false, sound = false; std::mutex lock; State s; ~Reader() { CloseHandle(stop); CloseHandle(poke); } };
static std::shared_ptr<Reader> reader; static std::map<std::wstring, HICON> pics; static int size; static UINT mChanged;
static const wchar_t* const NAMES[] = { L"network-wired", L"network-limited", L"network-none", L"wifi-1", L"wifi-2", L"wifi-3", L"wifi-4", L"wifi-5", L"wifi-limited", L"airplane", L"volume-mute", L"volume-0", L"volume-1", L"volume-2", L"volume-3", L"battery-1", L"battery-2", L"battery-3", L"battery-4", L"battery-5", L"battery-charging" };

// Windows' own answer for how many bars it shows. Unlike the older Wi-Fi calls, this one asks nobody for leave to know where the PC is
static void network(net::INetworkInformationStatics* n, State& s) {
    auto look = [](net::IConnectionProfile* p, State& o) { net::NetworkConnectivityLevel v = net::NetworkConnectivityLevel_None; p->GetNetworkConnectivityLevel(&v); if (v == net::NetworkConnectivityLevel_None) return 0; boolean w = 0; ComPtr<net::IConnectionProfile2> q; if (SUCCEEDED(p->QueryInterface(IID_PPV_ARGS(&q)))) q->get_IsWlanConnectionProfile(&w); UINT32 type = 0; ComPtr<net::INetworkAdapter> a; if (SUCCEEDED(p->get_NetworkAdapter(&a)) && a) a->get_IanaInterfaceType(&type);
        o.kind = w ? 2 : 1; o.limited = v != net::NetworkConnectivityLevel_InternetAccess; o.bars = 0; if (w) { ComPtr<ABI::Windows::Foundation::IReference<BYTE>> b; BYTE k = 0; if (SUCCEEDED(q->GetSignalBars(&b)) && b) b->get_Value(&k); o.bars = k < 1 ? 1 : k > 5 ? 5 : k; } return (w || type == 6 ? 2 : 1) + (o.limited ? 0 : 2); };       // a real cable or Wi-Fi says more than the VPN that runs over it
    s.kind = 0; s.bars = 0; s.limited = false; int best = 0; auto take = [&](net::IConnectionProfile* p) { State t = s; int v = look(p, t); if (v > best) best = v, s = t; }; ComPtr<net::IConnectionProfile> p; if (SUCCEEDED(n->GetInternetConnectionProfile(&p)) && p) take(p.Get());
    if (best < 4) { ComPtr<__FIVectorView_1_Windows__CNetworking__CConnectivity__CConnectionProfile> all; UINT32 c = 0; if (SUCCEEDED(n->GetConnectionProfiles(&all)) && all) all->get_Size(&c); for (UINT32 i = 0; i < c && i < 200; i++) { ComPtr<net::IConnectionProfile> q; if (SUCCEEDED(all->GetAt(i, &q)) && q) take(q.Get()); } }
    if (!best) { DWORD v = 0, z = sizeof v; if (!RegGetValue(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\RadioManagement\\SystemRadioState", 0, RRF_RT_REG_DWORD, 0, &v, &z) && v == 1) s.kind = 3; }
}
struct Ear : Microsoft::WRL::RuntimeClass<Microsoft::WRL::RuntimeClassFlags<Microsoft::WRL::ClassicCom>, IAudioEndpointVolumeCallback, IMMNotificationClient> {       // hears of a change of volume, or of what sound plays on
    std::shared_ptr<Reader> r; Ear(std::shared_ptr<Reader> v) : r(v) {} HRESULT tell() { SetEvent(r->poke); return S_OK; }
    STDMETHODIMP OnNotify(PAUDIO_VOLUME_NOTIFICATION_DATA) override { return tell(); } STDMETHODIMP OnDeviceStateChanged(LPCWSTR, DWORD) override { return tell(); } STDMETHODIMP OnDeviceAdded(LPCWSTR) override { return tell(); } STDMETHODIMP OnDeviceRemoved(LPCWSTR) override { return tell(); } STDMETHODIMP OnDefaultDeviceChanged(EDataFlow, ERole, LPCWSTR) override { return tell(); } STDMETHODIMP OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }
};
static void run(std::shared_ptr<Reader> r) {
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return; {
        ComPtr<net::INetworkInformationStatics> n; EventRegistrationToken token{}; bool heard = false; if (r->net) { Microsoft::WRL::Wrappers::HStringReference c(RuntimeClass_Windows_Networking_Connectivity_NetworkInformation); if (SUCCEEDED(RoGetActivationFactory(c.Get(), IID_PPV_ARGS(&n)))) { auto f = Microsoft::WRL::Callback<net::INetworkStatusChangedEventHandler>([r](IInspectable*) { SetEvent(r->poke); return S_OK; }); heard = SUCCEEDED(n->add_NetworkStatusChanged(f.Get(), &token)); } }
        ComPtr<IMMDeviceEnumerator> e; ComPtr<IAudioEndpointVolume> v; std::wstring on; ComPtr<Ear> ear; if (r->sound && SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), 0, CLSCTX_ALL, IID_PPV_ARGS(&e)))) { ear = Microsoft::WRL::Make<Ear>(r); e->RegisterEndpointNotificationCallback(ear.Get()); }
        int soon = 0; HANDLE w[2] = { r->stop, r->poke }; ULONGLONG asked = 0; for (;;) {
            State s; { std::lock_guard<std::mutex> g(r->lock); s = r->s; } if (e) {
                ComPtr<IMMDevice> d; LPWSTR id = 0; std::wstring now; if (SUCCEEDED(e->GetDefaultAudioEndpoint(eRender, eConsole, &d)) && SUCCEEDED(d->GetId(&id)) && id) { now = id; CoTaskMemFree(id); } if (now != on || now.empty()) { if (v) v->UnregisterControlChangeNotify(ear.Get()); v.Reset(); on = now; if (!now.empty() && SUCCEEDED(d->Activate(__uuidof(IAudioEndpointVolume), CLSCTX_ALL, 0, (void**)v.GetAddressOf())) && v) v->RegisterControlChangeNotify(ear.Get()); }
                float f = 0; BOOL q = FALSE; if (v && SUCCEEDED(v->GetMasterVolumeLevelScalar(&f)) && SUCCEEDED(v->GetMute(&q))) s.volume = (int)(f * 100 + .5f), s.mute = q != 0; else s.volume = -2, s.mute = false, on.clear();
            }
            if (n && (!asked || soon || GetTickCount64() - asked > 900)) network(n.Get(), s), asked = GetTickCount64(); bool same; { std::lock_guard<std::mutex> g(r->lock); same = r->s == s; r->s = s; } if (!same) PostMessage(r->to, WM_STATE, 0, 0);
            DWORD x = WaitForMultipleObjects(2, w, FALSE, soon ? 2500 : n ? 20000 : INFINITE); if (x == WAIT_OBJECT_0 || x == WAIT_FAILED) break; if (x == WAIT_OBJECT_0 + 1) { soon = 2; if (WaitForSingleObject(r->stop, 40) == WAIT_OBJECT_0) break; } else if (soon) soon--;       // it is a moment before Windows knows whether a new network reaches the internet
        }
        if (v) v->UnregisterControlChangeNotify(ear.Get()); if (e) e->UnregisterEndpointNotificationCallback(ear.Get()); if (heard) n->remove_NetworkStatusChanged(token);
    } RoUninitialize();
}
static void stop() { if (reader) SetEvent(reader->stop); reader.reset(); for (auto& p : pics) DestroyIcon(p.second); pics.clear(); size = 0; }       // the thread ends by itself; nobody waits for it
static void load(int z) {
    for (auto& p : pics) DestroyIcon(p.second); pics.clear(); size = z; PWSTR d = 0; if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, 0, &d))) { std::wstring at = std::wstring(d) + L"\\StormDock Windows Icons\\Tray\\"; if (GetFileAttributes(at.c_str()) != INVALID_FILE_ATTRIBUTES) for (auto n : NAMES) if (HICON i = (HICON)LoadImage(0, (at + n + L".ico").c_str(), IMAGE_ICON, z, z, LR_LOADFROMFILE)) pics[n] = i; } CoTaskMemFree(d);
}
static void start(HWND h, int z) {       // again after any change
    load(z); bool n = false, v = false; for (auto& p : pics) { n |= p.first[0] == L'n' || p.first[0] == L'w' || p.first[0] == L'a'; v |= p.first[0] == L'v'; } if (reader && reader->to == h && reader->net == n && reader->sound == v) return; if (reader) SetEvent(reader->stop); reader.reset(); if (!n && !v) return;
    auto r = std::make_shared<Reader>(); r->to = h; r->net = n; r->sound = v; auto* p = new std::shared_ptr<Reader>(r); HANDLE t = CreateThread(0, 0, [](void* q) -> DWORD { std::shared_ptr<Reader> r = *(std::shared_ptr<Reader>*)q; delete (std::shared_ptr<Reader>*)q; run(r); return 0; }, p, 0, 0); if (t) { CloseHandle(t); reader = r; } else delete p;
}
static HICON pic(int slot, const SYSTEM_POWER_STATUS& p) {       // 0 network, 1 sound, 2 battery. 0 when the font sign is to stay
    if (pics.empty()) return 0; State s; if (reader) { std::lock_guard<std::mutex> g(reader->lock); s = reader->s; } std::wstring n;
    if (slot == 0) { if (s.kind < 0) return 0; n = s.kind == 0 ? L"network-none" : s.kind == 3 ? L"airplane" : s.kind == 1 ? s.limited ? L"network-limited" : L"network-wired" : s.limited ? L"wifi-limited" : L"wifi-" + std::to_wstring(s.bars); }
    else if (slot == 1) { if (s.volume == -1) return 0; n = s.volume == 0 && pics.count(L"volume-0") ? L"volume-0" : s.volume <= 0 || s.mute ? L"volume-mute" : L"volume-" + std::to_wstring(s.volume < 34 ? 1 : s.volume < 67 ? 2 : 3); }
    else { int v = p.BatteryLifePercent > 100 ? 100 : p.BatteryLifePercent; n = p.ACLineStatus == 1 ? L"battery-charging" : L"battery-" + std::to_wstring(v <= 10 ? 1 : v <= 35 ? 2 : v <= 65 ? 3 : v <= 90 ? 4 : 5); }
    auto i = pics.find(n); return i == pics.end() ? 0 : i->second;
}
}
