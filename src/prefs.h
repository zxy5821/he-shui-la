#pragma once
#include <windows.h>
#include "rules.h"
#include "sound.h"

constexpr int FileNameChars = 1024;
constexpr int MaxRules = 8;
struct Preferences {
    Rule rules[MaxRules]{};
    int ruleCount = 1;
    int skin = 0;
    int size = 1;
    int seconds = 12;
    Tone tone = Tone::Droplet;
    int bubbleEffect = 0;
    int animationMs = 800;
    int configVersion = 2;
    bool startupInitialized = false;
    bool paused = false;
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT;
    wchar_t petFile[FileNameChars]{}, cloudFile[FileNameChars]{};
};

bool OpenPreferences(Preferences& p); // True if an existing file was read.
bool SavePreferences(const Preferences& p);
void FormatTimes(const Rule& r, wchar_t* out, size_t length);
bool StartupEnabled();
bool SetStartup(bool enabled);
bool InitializeStartup(Preferences& p);
