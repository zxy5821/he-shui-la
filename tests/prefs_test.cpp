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
    p.ruleCount = 2;
    p.rules[0].interval = 17;
    p.rules[1].fixed = true;
    p.rules[1].weekdays = 96;
    assert(ParseTimes(L"10:05，15:30", p.rules[1]));
    p.x = -2810;
    p.y = 208;
    p.skin = 2;
    p.paused = true;
    StringCchCopyW(p.cloudFile, ARRAYSIZE(p.cloudFile), L"C:\\贴图 素材\\棉花糖.png");
    assert(SavePreferences(p));
    Preferences roundTrip;
    assert(OpenPreferences(roundTrip));
    assert(roundTrip.ruleCount == 2 && roundTrip.rules[0].interval == 17);
    assert(roundTrip.rules[1].fixed && roundTrip.rules[1].weekdays == 96);
    assert(roundTrip.rules[1].count == 2 && roundTrip.rules[1].times[0] == 605 && roundTrip.rules[1].times[1] == 930);
    assert(roundTrip.x == -2810 && roundTrip.y == 208 && roundTrip.paused && roundTrip.skin == 2);
    assert(!wcscmp(roundTrip.cloudFile, p.cloudFile));
    assert(roundTrip.configVersion == 2 && roundTrip.bubbleEffect == 0 && roundTrip.animationMs == 800);
    p.seconds = 29;
    assert(SavePreferences(p) && OpenPreferences(roundTrip) && roundTrip.seconds == 29);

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
