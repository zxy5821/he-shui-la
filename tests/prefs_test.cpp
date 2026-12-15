#include "../src/prefs.h"
#include <cassert>
#include <cstdio>
#include <cwchar>
#include <strsafe.h>

// build.cmd runs this executable in a fresh temporary directory.
int wmain() {
    wchar_t work[FileNameChars];
    DWORD length = GetCurrentDirectoryW(ARRAYSIZE(work), work);
    assert(length && length < ARRAYSIZE(work));
    assert(SetEnvironmentVariableW(L"LOCALAPPDATA", work));
    Preferences p;
    assert(!OpenPreferences(p));
    assert(p.tone == Tone::Marimba && p.petOpacity == 100 && p.seconds == 45);
    p.ruleCount = 2;
    p.rules[0].interval = 17;
    p.rules[1].fixed = true;
    p.rules[1].weekdays = 96;
    assert(ParseTimes(L"10:05，15:30", p.rules[1]));
    p.rules[1].slots = MaskForRange(10 * 60 + 30, 13 * 60) | MaskForRange(15 * 60, 18 * 60);
    p.x = -2810;
    p.y = 208;
    p.petSkin = 2;
    p.cloudSkin = 2;
    p.petSize = 180;
    p.gifStatic = true;
    p.petOpacity = 64;
    p.tone = Tone::Chime;
    p.paused = true;
    p.clickThrough = true;
    StringCchCopyW(p.cloudFile, ARRAYSIZE(p.cloudFile), L"C:\\贴图 素材\\棉花糖.png");
    assert(SavePreferences(p));
    Preferences roundTrip;
    assert(OpenPreferences(roundTrip));
    assert(roundTrip.ruleCount == 2 && roundTrip.rules[0].interval == 17);
    assert(roundTrip.rules[1].fixed && roundTrip.rules[1].weekdays == 96);
    assert(roundTrip.rules[1].slots == p.rules[1].slots);
    assert(roundTrip.rules[1].slots == (MaskForRange(10 * 60 + 30, 13 * 60) | MaskForRange(15 * 60, 18 * 60)));
    assert(roundTrip.rules[1].count == 2 && roundTrip.rules[1].times[0] == 605 && roundTrip.rules[1].times[1] == 930);
    assert(roundTrip.x == -2810 && roundTrip.y == 208 && roundTrip.paused);
    assert(roundTrip.petSkin == 2 && roundTrip.cloudSkin == 2);
    assert(roundTrip.petOpacity == 64 && roundTrip.tone == Tone::Chime && roundTrip.clickThrough);
    assert(roundTrip.petSize == 180 && roundTrip.gifStatic);
    assert(!wcscmp(roundTrip.cloudFile, p.cloudFile));
    assert(roundTrip.configVersion == 5 && roundTrip.bubbleEffect == 0 && roundTrip.animationMs == 800);
    p.seconds = 29;
    assert(SavePreferences(p) && OpenPreferences(roundTrip) && roundTrip.seconds == 29);

    // Version 2 shared one skin selection and used Droplet as the inherited default.
    assert(WritePrivateProfileStringW(L"SipPet", L"version", L"2", L"SipPet\\settings.ini"));
    assert(WritePrivateProfileStringW(L"SipPet", L"skin", L"7", L"SipPet\\settings.ini"));
    assert(WritePrivateProfileStringW(L"SipPet", L"tone", L"1", L"SipPet\\settings.ini"));
    Preferences migrated;
    assert(WritePrivateProfileStringW(L"SipPet", L"seconds", L"12", L"SipPet\\settings.ini"));
    assert(OpenPreferences(migrated));
    assert(migrated.petSkin == 0 && migrated.cloudSkin == 0);
    assert(migrated.petSize == 100 && migrated.seconds == 45);

    // Version 4 listed 水灵灵 at 3. It is gone, so the animated themes shift down one place.
    assert(WritePrivateProfileStringW(L"SipPet", L"version", L"4", L"SipPet\\settings.ini"));
    assert(WritePrivateProfileStringW(L"SipPet", L"petSkin", L"7", L"SipPet\\settings.ini"));
    assert(WritePrivateProfileStringW(L"SipPet", L"cloudSkin", L"3", L"SipPet\\settings.ini"));
    Preferences shifted;
    assert(OpenPreferences(shifted));
    assert(shifted.petSkin == 6 && shifted.cloudSkin == 0);

    // Redirect HKCU for this test process. The account's real Run key is untouched.
    wchar_t name[100];
    StringCchPrintfW(name, ARRAYSIZE(name), L"Software\\YiKouShui.SipPet.Test.%lu.%llu", GetCurrentProcessId(), GetTickCount64());
    HKEY sandbox;
    DWORD disposition;
    assert(RegCreateKeyExW(HKEY_CURRENT_USER, name, 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &sandbox, &disposition) == ERROR_SUCCESS);
    assert(disposition == REG_CREATED_NEW_KEY);
    assert(RegOverridePredefKey(HKEY_CURRENT_USER, sandbox) == ERROR_SUCCESS);
    assert(!StartupEnabled() && InitializeStartup(p) && StartupEnabled());
    wchar_t actual[FileNameChars+16], expected[FileNameChars+16], exe[FileNameChars];
    DWORD bytes = sizeof(actual);
    assert(RegGetValueW(sandbox, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", L"喝水啦", RRF_RT_REG_SZ, nullptr, actual, &bytes) == ERROR_SUCCESS);
    assert(GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe)));
    StringCchPrintfW(expected, ARRAYSIZE(expected), L"\"%s\" --login", exe);
    assert(!wcscmp(actual, expected));
    assert(SetStartup(false) && !StartupEnabled() && SetStartup(false));
    assert(InitializeStartup(p) && !StartupEnabled());
    assert(DeleteFileW(L"SipPet\\settings.ini") && RemoveDirectoryW(L"SipPet"));
    assert(RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS);
    RegCloseKey(sandbox);
    assert(RegDeleteTreeW(HKEY_CURRENT_USER, name) == ERROR_SUCCESS);
    puts("Unicode settings, replacement writes and isolated login-startup registration passed.");
}
