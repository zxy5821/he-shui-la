#pragma once
#include "prefs.h"
#include <windows.h>

constexpr UINT ApplySettings = WM_APP + 20;

bool EditPreferences(HWND owner, Preferences& prefs);
HWND SettingsWindow();
