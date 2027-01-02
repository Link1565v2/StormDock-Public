// Does something fill the whole of a screen, as a game or a film does? Looked at afresh each time and never remembered: Windows' own message about it
// (ABN_FULLSCREENAPP) doesn't say which screen, and also comes for a maximised window that has no title bar of Windows' making. The skinned taskbar has a test of its own (filled in skin/bar.h): it has to get out of the way of those windows too.
#pragma once
#include <windows.h>
#include <dwmapi.h>

inline bool fillsScreen(HWND h, const RECT& m) {
    RECT r; if (!IsWindowVisible(h) || IsIconic(h) || !GetWindowRect(h, &r) || r.left > m.left || r.top > m.top || r.right < m.right || r.bottom < m.bottom) return false;
    LONG s = GetWindowLong(h, GWL_STYLE); bool title = (s & WS_CAPTION) == WS_CAPTION, sizes = (s & WS_THICKFRAME) != 0; if (IsZoomed(h) && (title || sizes)) return false;        // only maximised: with a taskbar that hides, or none on this screen, that covers everything too
    if (title && sizes) {       // placed as if maximised without being it: its edges hang over every side by just their own width
        UINT d = GetDpiForWindow(h); int e = GetSystemMetricsForDpi(SM_CXSIZEFRAME, d) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, d); bool all = true; for (int o : { (int)(m.left - r.left), (int)(m.top - r.top), (int)(r.right - m.right), (int)(r.bottom - m.bottom) }) all &= o > 0 && abs(o - e) <= 2; if (all) return false;
    }
    int c = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &c, sizeof c); return !c;
}
inline bool screenFilled(HMONITOR on) {
    MONITORINFO mi{ sizeof mi }; if (!GetMonitorInfo(on, &mi)) return false; const RECT& m = mi.rcMonitor;
    enum { APP, DESK, SKIP }; auto kind = [](HWND h) {
        WCHAR c[64] = L""; GetClassName(h, c, 64); if (!wcscmp(c, L"Progman") || !wcscmp(c, L"WorkerW")) return DESK; if (!IsWindowVisible(h) || IsIconic(h)) return SKIP; LONG x = GetWindowLong(h, GWL_EXSTYLE); if (x & (WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TRANSPARENT)) return SKIP;
        if (!wcsncmp(c, L"Shell_", 6) || !wcsncmp(c, L"Windows.UI.", 11) || !wcsncmp(c, L"Xaml", 4) || !wcsncmp(c, L"StormDock", 9) && wcscmp(c, L"StormDockUi")) return SKIP; int k = 0; DwmGetWindowAttribute(h, DWMWA_CLOAKED, &k, sizeof k); return k ? SKIP : APP;
    };
    // The window in use says it, along with what it belongs to: a player's controls are a window of their own
    HWND f = GetForegroundWindow(); int fk = f ? kind(f) : SKIP; if (f && fk != DESK) { for (HWND h = f; h; h = GetWindow(h, GW_OWNER)) if (kind(h) == APP && fillsScreen(h, m)) return true; if (fk == APP && MonitorFromWindow(f, MONITOR_DEFAULTTONULL) == on) return false; }
    // It's on another screen, or part of Windows: then the frontmost one here. Small ones that stay on top are passed over, and so are see-through ones laid over everything
    for (HWND h = GetTopWindow(0); h; h = GetWindow(h, GW_HWNDNEXT)) {
        int k = kind(h); if (k == DESK) return false; if (k == SKIP) continue; LONG x = GetWindowLong(h, GWL_EXSTYLE); if (x & WS_EX_LAYERED) { COLORREF c; BYTE a = 0; DWORD w = 0; if (!GetLayeredWindowAttributes(h, &c, &a, &w) || w & LWA_ALPHA && !a) continue; }
        if (fillsScreen(h, m)) return true; RECT r; if (x & WS_EX_TOPMOST || MonitorFromWindow(h, MONITOR_DEFAULTTONULL) != on || !GetWindowRect(h, &r) || r.right - r.left < 60 || r.bottom - r.top < 40) continue; return false;
    } return false;
}
