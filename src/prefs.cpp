#include "prefs.h"
#include "skins.h"
#include <strsafe.h>
#include <cwchar>

static wchar_t ini[FileNameChars], directory[FileNameChars];
static constexpr wchar_t RunKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static constexpr wchar_t RunName[] = L"喝水啦";
static constexpr wchar_t PreviousRunName[] = L"喝口水";
static constexpr wchar_t LegacyRunName[] = L"YiKouShui.SipPet";

void FormatTimes(const Rule& r, wchar_t* out, size_t length) {
    *out = 0;
    for (int i = 0; i < r.count; ++i) {
        wchar_t item[12];
        StringCchPrintfW(item, ARRAYSIZE(item), L"%s%02d:%02d", i ? L", " : L"", r.times[i]/60, r.times[i]%60);
        StringCchCatW(out, length, item);
    }
}

static int Number(const wchar_t* key, int fallback, int low, int high, const wchar_t* section = L"SipPet") {
    wchar_t text[32];
    if (!GetPrivateProfileStringW(section, key, L"", text, ARRAYSIZE(text), ini)) return fallback;
    wchar_t* end = nullptr;
    long long value = _wcstoi64(text, &end, 10);
    return end != text && !*end && value >= low && value <= high ? (int)value : fallback;
}

bool OpenPreferences(Preferences& p) {
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", directory, ARRAYSIZE(directory));
    if (!n || n >= ARRAYSIZE(directory) || FAILED(StringCchCatW(directory, ARRAYSIZE(directory), L"\\SipPet")))
        return false;
    if (!CreateDirectoryW(directory, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) return false;
    if (FAILED(StringCchPrintfW(ini, ARRAYSIZE(ini), L"%s\\settings.ini", directory))) return false;
    if (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES) return false;
    p.configVersion = Number(L"version", 1, 1, 5);
    p.ruleCount = Number(L"ruleCount", 1, 1, MaxRules);
    for (int i = 0; i < p.ruleCount; ++i) {
        auto& r = p.rules[i];
        wchar_t section[16], text[512];
        StringCchPrintfW(section, ARRAYSIZE(section), L"Rule%d", i + 1);
        r.fixed = Number(L"fixed", 0, 0, 1, section) != 0;
        r.interval = Number(L"interval", r.interval, 1, 1440, section);
        r.weekdays = Number(L"weekdays", r.weekdays, 1, 127, section);
        int start = 9 * 60, end = 18 * 60;
        GetPrivateProfileStringW(section, L"start", L"", text, ARRAYSIZE(text), ini);
        ParseClock(text, start);
        GetPrivateProfileStringW(section, L"end", L"", text, ARRAYSIZE(text), ini);
        ParseClock(text, end);
        r.slots = MaskForRange(start, end);
        if (p.configVersion >= 4) {
            GetPrivateProfileStringW(section, L"slots", L"", text, ARRAYSIZE(text), ini);
            wchar_t* tail = nullptr;
            long long value = _wcstoi64(text, &tail, 16);
            if (tail != text && !*tail && value >= 0) r.slots = (uint64_t)value;
        }
        GetPrivateProfileStringW(section, L"times", L"", text, ARRAYSIZE(text), ini);
        ParseTimes(text, r);
    }
    int petSkin = 0, cloudSkin = 0;
    if (p.configVersion < 3) {
        petSkin = cloudSkin = Number(L"skin", 0, 0, 15);
    } else {
        petSkin = Number(L"petSkin", Number(L"skin", 0, 0, 15), 0, 15);
        cloudSkin = Number(L"cloudSkin", petSkin, 0, 15);
    }
    if (p.configVersion < 4) {
        // v1-v3: 0-2 the original pets, 3-11 retired static art work, 12-15 the first animated themes.
        auto migrate = [](int skin) {
            return skin < 3 ? skin : skin == 12 ? 0 : skin >= 13 && skin <= 15 ? skin - 10 : 0;
        };
        petSkin = migrate(petSkin);
        cloudSkin = migrate(cloudSkin);
    } else if (p.configVersion < 5) {
        // v4 showed 水灵灵 at 3; with it gone every animated theme moves down one place.
        auto migrate = [](int skin) {
            return skin < 3 ? skin : skin == 3 ? 0 : skin >= 4 && skin <= 9 ? skin - 1 : 0;
        };
        petSkin = migrate(petSkin);
        cloudSkin = migrate(cloudSkin);
    }
    p.petSkin = min(SkinCount - 1, max(0, petSkin));
    p.cloudSkin = min(SkinCount - 1, max(0, cloudSkin));
    if (p.configVersion < 4) {
        int legacySize = Number(L"size", 1, 0, 2);
        p.petSize = legacySize == 0 ? 75 : legacySize == 1 ? 100 : 127;
    } else {
        p.petSize = Number(L"petSize", p.petSize, 40, 300);
    }
    p.petOpacity = Number(L"petOpacity", p.petOpacity, 20, 100);
    p.seconds = Number(L"seconds", p.seconds, 1, 300);
    p.tone = (Tone)Number(L"tone", (int)p.tone, (int)Tone::Silent, (int)Tone::ToneCount - 1);
    p.bubbleEffect = Number(L"bubbleEffect", p.bubbleEffect, 0, 3);
    p.animationMs = Number(L"animationMs", p.animationMs, 200, 3000);
    p.gifStatic = Number(L"gifStatic", 0, 0, 1) != 0;
    if (p.configVersion < 4 && p.seconds == 12) p.seconds = 45;
    if (p.configVersion < 3 && p.tone == Tone::Droplet) p.tone = Tone::Marimba;
    p.startupInitialized = Number(L"startupInitialized", 0, 0, 1) != 0;
    p.paused = Number(L"paused", 0, 0, 1) != 0;
    p.clickThrough = Number(L"clickThrough", 0, 0, 1) != 0;
    p.x = Number(L"x", CW_USEDEFAULT, -1000000, 1000000);
    p.y = Number(L"y", CW_USEDEFAULT, -1000000, 1000000);
    GetPrivateProfileStringW(L"SipPet", L"pet", L"", p.petFile, ARRAYSIZE(p.petFile), ini);
    GetPrivateProfileStringW(L"SipPet", L"cloud", L"", p.cloudFile, ARRAYSIZE(p.cloudFile), ini);
    return true;
}

bool SavePreferences(const Preferences& p) {
    if (!ini[0]) return false;
    wchar_t text[2*FileNameChars + 1024 + MaxRules*1024], temp[FileNameChars];
    wchar_t* next;
    size_t left;
    HRESULT hr = StringCchPrintfExW(text, ARRAYSIZE(text), &next, &left, 0,
        L"\xfeff[SipPet]\r\nversion=5\r\nruleCount=%d\r\npetSkin=%d\r\ncloudSkin=%d\r\npetSize=%d\r\n"
        L"petOpacity=%d\r\n"
        L"seconds=%d\r\ntone=%d\r\nbubbleEffect=%d\r\nanimationMs=%d\r\ngifStatic=%d\r\n"
        L"startupInitialized=%d\r\npaused=%d\r\nclickThrough=%d\r\nx=%d\r\ny=%d\r\npet=%s\r\ncloud=%s\r\n",
        p.ruleCount, p.petSkin, p.cloudSkin, p.petSize, p.petOpacity,
        p.seconds, (int)p.tone, p.bubbleEffect, p.animationMs, p.gifStatic,
        p.startupInitialized, p.paused, p.clickThrough, p.x, p.y, p.petFile, p.cloudFile);
    for (int i = 0; SUCCEEDED(hr) && i < p.ruleCount; ++i) {
        const auto& r = p.rules[i];
        wchar_t times[256], slots[32];
        FormatTimes(r, times, ARRAYSIZE(times));
        StringCchPrintfW(slots, ARRAYSIZE(slots), L"%016llX", (unsigned long long)r.slots);
        hr = StringCchPrintfExW(next, left, &next, &left, 0,
            L"\r\n[Rule%d]\r\nfixed=%d\r\ninterval=%d\r\nweekdays=%d\r\nslots=%s\r\ntimes=%s\r\n",
            i+1, r.fixed, r.interval, r.weekdays, slots, times);
    }
    if (FAILED(hr) || FAILED(StringCchPrintfW(temp, ARRAYSIZE(temp), L"%s.new", ini))) return false;
    HANDLE file = CreateFileW(temp, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD length = (DWORD)(wcslen(text) * sizeof(wchar_t)), written = 0;
    bool ok = WriteFile(file, text, length, &written, nullptr) && written == length;
    CloseHandle(file);
    if (ok && MoveFileExW(temp, ini, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileW(temp);
    return false;
}

static bool HasRunEntry(const wchar_t* name) {
    DWORD bytes = 0;
    return RegGetValueW(HKEY_CURRENT_USER, RunKey, name, RRF_RT_REG_SZ, nullptr, nullptr, &bytes) == ERROR_SUCCESS && bytes > sizeof(wchar_t);
}

bool StartupEnabled() {
    return HasRunEntry(RunName) || HasRunEntry(PreviousRunName) || HasRunEntry(LegacyRunName);
}

static bool DeleteRunEntry(const wchar_t* name) {
    LSTATUS s = RegDeleteKeyValueW(HKEY_CURRENT_USER, RunKey, name);
    return s == ERROR_SUCCESS || s == ERROR_FILE_NOT_FOUND || s == ERROR_PATH_NOT_FOUND;
}

bool SetStartup(bool enabled) {
    if (!enabled) {
        return DeleteRunEntry(RunName) && DeleteRunEntry(PreviousRunName) && DeleteRunEntry(LegacyRunName);
    }
    wchar_t exe[FileNameChars], command[FileNameChars + 16];
    DWORD n = GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe));
    if (!n || n >= ARRAYSIZE(exe)) return false;
    StringCchPrintfW(command, ARRAYSIZE(command), L"\"%s\" --login", exe);
    wchar_t existing[ARRAYSIZE(command)];
    DWORD bytes = sizeof(existing);
    if (RegGetValueW(HKEY_CURRENT_USER, RunKey, RunName, RRF_RT_REG_SZ, nullptr, existing, &bytes) != ERROR_SUCCESS ||
        wcscmp(command, existing) != 0) {
        if (RegSetKeyValueW(HKEY_CURRENT_USER, RunKey, RunName, REG_SZ, command,
            (DWORD)((wcslen(command)+1) * sizeof(wchar_t))) != ERROR_SUCCESS) return false;
    }
    return (!HasRunEntry(PreviousRunName) || DeleteRunEntry(PreviousRunName)) &&
           (!HasRunEntry(LegacyRunName) || DeleteRunEntry(LegacyRunName));
}

bool InitializeStartup(Preferences& p) {
    // Refresh the path of an enabled installation after a move. Once the
    // default has been applied, a deleted Run entry is an opt-out.
    if (p.startupInitialized) return !StartupEnabled() || SetStartup(true);
    if (!SetStartup(true)) return false;
    p.startupInitialized = true;
    return SavePreferences(p);
}
