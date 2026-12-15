#pragma once
#include <windows.h>
#include "rules.h"
#include "sound.h"

constexpr int FileNameChars = 1024;
constexpr int MaxRules = 8;
struct Preferences {
    Rule rules[MaxRules]{};
    int ruleCount = 1;
    int petSkin = 0;
    int cloudSkin = 0;
    int petSize = 100; // Percent of the original standard size, 40..300.
    int petOpacity = 100;
    int seconds = 45;
    Tone tone = Tone::Marimba;
    int bubbleEffect = 0;
    int animationMs = 800;
    int configVersion = 5;
    bool gifStatic = false;
    bool startupInitialized = false;
    bool paused = false;
    bool clickThrough = false;
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    wchar_t petFile[FileNameChars]{}, cloudFile[FileNameChars]{};
};

bool OpenPreferences(Preferences& p); // True if an existing file was read.
bool SavePreferences(const Preferences& p);
void FormatTimes(const Rule& r, wchar_t* out, size_t length);
bool StartupEnabled();
bool SetStartup(bool enabled);
bool InitializeStartup(Preferences& p);
