// StormDock's own Start menu: laid out as in Windows 7, Vista, XP, 2000, ME, 98, 95, NT, 10 or 11, or as the Program Manager of 3.x.
#pragma once
#include "common.h"
enum { START_BYSKIN, START_SEVEN, START_XP, START_VISTA, START_98, START_TEN, START_ELEVEN, START_95, START_NT, START_ME, START_2000, START_3 }; enum { WM_START_KEY = WM_APP + 81, WM_START_BUTTON, WM_START_LIST, WM_START_ICON, WM_START_FOUND, WM_START_STALE };       // WM_SKIN_START, from the skinned taskbar, is in skin\skin.h
void startApply();                                  // the settings changed
void startStop();
bool startMessage(UINT, WPARAM, LPARAM);            // the main window's messages that are for it
void startOpen(HMONITOR = 0, int left = INT_MIN);       // left: where the Start button is, on the screen
void startWindows();                                // opens Windows' own instead
bool startIsOurs(int look); int startNow();                                      // which look is in use
