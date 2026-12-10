#include "prefs.h"
#include "resource.h"
#include "settings.h"
#include "sticker.h"
#include "reminder_messages.h"
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>
#include <strsafe.h>
#include <windowsx.h>
#include <wtsapi32.h>
#include <cwchar>

namespace {
constexpr wchar_t PetClass[] = L"YiKouShui.SipPet";
constexpr wchar_t CloudClass[] = L"YiKouShui.SipCloud";
constexpr wchar_t AppName[] = L"喝水啦";
enum : UINT { TrayMessage = WM_APP+1, RefreshLayout };
enum : UINT { CmdNow = 4001, CmdPause, CmdSettings, CmdExit };
enum : UINT_PTR { DueTimer = 1, HideTimer, AnimationTimer };

struct Layout {
    SIZE pet, cloud;
    POINT cloudOffset;
};

Preferences prefs;
Layout layout{};
HWND pet, cloud, previewTarget;
HBITMAP cloudBitmap;
POINT cloudPosition;
SIZE cloudSize;
UINT taskbarCreated;
bool trayAdded, sessionRegistered, locked, suspended, dragging, dragged, menuOpen;
POINT grabOffset;
time_t due;
ULONGLONG hideAt;
ULONGLONG animationStart;
bool animating;

RECT WorkArea(HMONITOR monitor) {
    MONITORINFO info{sizeof(info)};
    if (GetMonitorInfoW(monitor, &info)) return info.rcWork;
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    return work;
}

POINT KeepOnScreen(POINT p, const Layout& shape, const RECT& work) {
    // Reserve room for the cloud even while it is hidden. A reminder never
    // moves the pet or flips to the other side at a monitor edge.
    LONG right = work.right - max(shape.pet.cx, shape.cloudOffset.x + shape.cloud.cx);
    LONG top = work.top - shape.cloudOffset.y;
    p.x = max(work.left, min(p.x, right));
    p.y = max(top, min(p.y, work.bottom - shape.pet.cy));
    return p;
}

void MovePet(POINT target, HMONITOR monitor) {
    POINT p = KeepOnScreen(target, layout, WorkArea(monitor));
    if (p.x == prefs.x && p.y == prefs.y) return;
    prefs.x = p.x;
    prefs.y = p.y;
    constexpr UINT flags = SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOZORDER;
    SetWindowPos(pet, nullptr, p.x, p.y, 0, 0, flags);
    SetWindowPos(cloud, nullptr, p.x+layout.cloudOffset.x, p.y+layout.cloudOffset.y, 0, 0, flags);
}

HBITMAP Artwork(const wchar_t* path, int id, SIZE box) {
    HBITMAP result = *path ? LoadSticker(path, id, box) : nullptr;
    return result ? result : LoadSticker(nullptr, id, box);
}

bool RefreshArtwork() {
    UINT dpi = GetDpiForWindow(pet);
    constexpr int sizes[] = {110, 146, 186};
    int side = MulDiv(sizes[prefs.size], dpi ? dpi : 96, 96);
    Layout shape{{side, side}, {MulDiv(side, 120, 100), MulDiv(side, 59, 100)},
                 {MulDiv(side, 58, 100), -MulDiv(side, 39, 100)}};
    bool firstPosition = prefs.x == CW_USEDEFAULT || prefs.y == CW_USEDEFAULT;
    POINT p = firstPosition ? POINT{} : POINT{prefs.x, prefs.y};
    RECT work = WorkArea(MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST));
    if (firstPosition) p = {work.right - shape.cloudOffset.x - shape.cloud.cx - side/8,
                            work.bottom - side - side/8};
    p = KeepOnScreen(p, shape, work);
    POINT cloudPoint{p.x+shape.cloudOffset.x, p.y+shape.cloudOffset.y};
    int id = ID_PET_OTTER + 2*prefs.skin;
    HBITMAP a = Artwork(prefs.petFile, id, shape.pet);
    HBITMAP b = Artwork(prefs.cloudFile, id+1, shape.cloud);
    if (cloudBitmap) DeleteObject(cloudBitmap);
    cloudBitmap = b;
    bool ok = a && cloudBitmap && PaintSticker(pet, a, p, shape.pet) &&
              PaintSticker(cloud, cloudBitmap, cloudPoint, shape.cloud);
    if (a) DeleteObject(a);
    if (ok) {
        layout = shape;
        cloudPosition = cloudPoint;
        cloudSize = shape.cloud;
        prefs.x = p.x;
        prefs.y = p.y;
    }
    // Layered windows retain their small surfaces. No decoder or source image
    // is needed again until a skin, desktop scale or custom file changes.
    CoFreeUnusedLibrariesEx(0, 0);
    return ok;
}

void Dismiss() {
    StopTone();
    hideAt = 0;
    animating = false;
    KillTimer(pet, HideTimer);
    KillTimer(pet, AnimationTimer);
    if (cloud) ShowWindow(cloud, SW_HIDE);
    if (previewTarget) {
        HWND previous = previewTarget;
        previewTarget = nullptr;
        SendMessageW(previous, PreviewVisible, FALSE, 0);
    }
}

void ShowReminder(UINT seconds, Tone tone, HWND preview = nullptr) {
    if (locked || suspended || !cloud || seconds < 1 || seconds > 300) return;
    Dismiss();
    if (!cloudBitmap) return;
    BYTE startOpacity = prefs.bubbleEffect == 3 ? 255 : 0;
    PaintSticker(cloud, cloudBitmap, cloudPosition, cloudSize, startOpacity);
    if (preview) {
        previewTarget = preview;
        SendMessageW(preview, PreviewVisible, TRUE, 0);
    } else if (!SetWindowPos(cloud, HWND_TOPMOST, 0, 0, 0, 0,
                SWP_NOACTIVATE | SWP_NOSIZE | SWP_NOMOVE | SWP_SHOWWINDOW)) return;
    hideAt = GetTickCount64() + seconds*1000ULL;
    if (!SetTimer(pet, HideTimer, seconds*1000, nullptr)) { Dismiss(); return; }
    if (prefs.bubbleEffect != 3) {
        animationStart = GetTickCount64();
        animating = true;
        SetTimer(pet, AnimationTimer, 33, nullptr);
    }
    StartTone(tone);
}

void RepaintReminder(ULONGLONG now) {
    if (!animating || !cloudBitmap) return;
    ULONGLONG elapsed = now - animationStart;
    int fade = max(200, prefs.animationMs);
    double progress = min(1.0, double(elapsed) / fade);
    int alpha = (int)(255.0 * progress * progress * (3.0 - 2.0 * progress));
    if (progress >= 1.0) {
        if (prefs.bubbleEffect == 2) {
            alpha = 255;
            animating = false;
            KillTimer(pet, AnimationTimer);
        } else {
            int period = prefs.bubbleEffect == 1 ? 1050 : 1450;
            int phase = (int)((elapsed - fade) % period);
            int depth = prefs.bubbleEffect == 1 ? 88 : 30;
            int triangle = abs(phase * 2 - period);
            alpha = 255 - depth * triangle / period;
        }
    }
    PaintSticker(cloud, cloudBitmap, cloudPosition, cloudSize, (BYTE)alpha);
}

void StatusText(wchar_t* text, size_t length) {
    tm t{};
    if (prefs.paused) StringCchCopyW(text, length, L"提醒已暂停");
    else if (!due || localtime_s(&t, &due)) StringCchCopyW(text, length, L"暂无待提醒时刻");
    else StringCchPrintfW(text, length, L"下次提醒  %02d月%02d日 %02d:%02d",
                          t.tm_mon+1, t.tm_mday, t.tm_hour, t.tm_min);
}

void Tray(bool add) {
    NOTIFYICONDATAW data{sizeof(data)};
    data.hWnd = pet;
    data.uID = 1;
    data.uFlags = NIF_TIP | NIF_SHOWTIP;
    wchar_t status[64];
    StatusText(status, ARRAYSIZE(status));
    StringCchPrintfW(data.szTip, ARRAYSIZE(data.szTip), L"喝水啦\n%s", status);
    if (add) {
        data.uFlags |= NIF_MESSAGE | NIF_ICON;
        data.uCallbackMessage = TrayMessage;
        data.hIcon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDI_PET));
        trayAdded = Shell_NotifyIconW(NIM_ADD, &data) != FALSE;
        if (trayAdded) {
            data.uVersion = NOTIFYICON_VERSION_4;
            Shell_NotifyIconW(NIM_SETVERSION, &data);
        }
    } else if (trayAdded) {
        Shell_NotifyIconW(NIM_MODIFY, &data);
    }
}

long long NowMilliseconds() {
    FILETIME stamp;
    GetSystemTimeAsFileTime(&stamp);
    ULARGE_INTEGER ticks{};
    ticks.LowPart = stamp.dwLowDateTime;
    ticks.HighPart = stamp.dwHighDateTime;
    return (long long)(ticks.QuadPart / 10000) - 11644473600000LL;
}

void Schedule() {
    KillTimer(pet, DueTimer);
    due = 0;
    if (!prefs.paused && !locked && !suspended) {
        long long now = NowMilliseconds();
        due = NextReminder(prefs.rules, prefs.ruleCount, now / 1000);
        if (due) {
            long long wait = due*1000 - now;
            UINT delay = (UINT)min((long long)USER_TIMER_MAXIMUM, max(1LL, wait));
            if (!SetTimer(pet, DueTimer, delay, nullptr)) due = 0;
        }
    }
    Tray(false);
}

void OpenSettings() {
    if (HWND h = SettingsWindow()) { SetForegroundWindow(h); return; }
    Dismiss();
    SetForegroundWindow(pet);
    if (!EditPreferences(pet, prefs)) return;
    POINT previous{prefs.x, prefs.y};
    if (!RefreshArtwork())
        MessageBoxW(pet, L"未能刷新桌宠图片，可在设置中重新选择套图。", AppName, MB_ICONWARNING);
    if (prefs.x != previous.x || prefs.y != previous.y) SavePreferences(prefs);
    Schedule();
}

void Menu(POINT where) {
    if (menuOpen) return;
    if (HWND h = SettingsWindow()) { SetForegroundWindow(h); return; }
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    menuOpen = true;
    wchar_t status[64];
    StatusText(status, ARRAYSIZE(status));
    AppendMenuW(menu, MF_STRING | MF_GRAYED, 0, status);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CmdNow, L"现在提醒");
    AppendMenuW(menu, MF_STRING, CmdPause, prefs.paused ? L"继续提醒" : L"暂停提醒");
    AppendMenuW(menu, MF_STRING, CmdSettings, L"设置…");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CmdExit, L"退出桌宠");
    SetForegroundWindow(pet);
    UINT command = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY,
                                    where.x, where.y, pet, nullptr);
    DestroyMenu(menu);
    menuOpen = false;
    PostMessageW(pet, command ? WM_COMMAND : WM_NULL, command, 0);
}

POINT MenuPoint(LPARAM packed) {
    POINT p{GET_X_LPARAM(packed), GET_Y_LPARAM(packed)};
    if (p.x == -1 && p.y == -1) GetCursorPos(&p);
    return p;
}

LRESULT CALLBACK CloudProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_LBUTTONUP: case WM_CLOSE: Dismiss(); return 0;
    case WM_CONTEXTMENU: Menu(MenuPoint(lp)); return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

LRESULT CALLBACK PetProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg && msg == taskbarCreated && pet) { Tray(true); return 0; }
    switch (msg) {
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE;
    case WM_LBUTTONDOWN: {
        POINT cursor;
        GetCursorPos(&cursor);
        grabOffset = {cursor.x-prefs.x, cursor.y-prefs.y};
        dragging = true;
        dragged = false;
        SetForegroundWindow(h);
        SetCapture(h);
        return 0;
    }
    case WM_MOUSEMOVE:
        if (dragging && (wp & MK_LBUTTON)) {
            POINT cursor;
            GetCursorPos(&cursor);
            POINT target{cursor.x-grabOffset.x, cursor.y-grabOffset.y};
            if (target.x != prefs.x || target.y != prefs.y) {
                MovePet(target, MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST));
                dragged = true;
            }
        }
        return 0;
    case WM_LBUTTONUP:
        if (dragging) ReleaseCapture();
        return 0;
    case WM_CAPTURECHANGED:
        if (dragging && dragged) SavePreferences(prefs);
        dragging = dragged = false;
        return 0;
    case WM_LBUTTONDBLCLK: PostMessageW(h, WM_COMMAND, CmdSettings, 0); return 0;
    case WM_CONTEXTMENU: Menu(MenuPoint(lp)); return 0;
    case TrayMessage:
        switch (LOWORD(lp)) {
        case NIN_SELECT: case NIN_KEYSELECT: case WM_CONTEXTMENU:
            Menu(MenuPoint((LPARAM)wp));
            break;
        }
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case CmdNow: ShowReminder(prefs.seconds, prefs.tone); break;
        case CmdSettings: OpenSettings(); break;
        case CmdPause:
            prefs.paused = !prefs.paused;
            Dismiss();
            Schedule();
            if (!SavePreferences(prefs))
                MessageBoxW(h, L"本次提醒状态已更新，但未能写入本地设置。", AppName, MB_ICONWARNING);
            break;
        case CmdExit: PostMessageW(h, WM_CLOSE, 0, 0); break;
        }
        return 0;
    case WM_TIMER:
        if (wp == AnimationTimer) {
            RepaintReminder(GetTickCount64());
        } else if (wp == HideTimer) {
            ULONGLONG now = GetTickCount64();
            if (!hideAt || now >= hideAt) Dismiss();
            else SetTimer(pet, HideTimer, (UINT)(hideAt-now), nullptr);
        }
        else if (wp == DueTimer) {
            time_t now = NowMilliseconds() / 1000;
            // A suspended or busy system may deliver a stale WM_TIMER. Never
            // replay missed reminders, and coalesce rules due in the same minute.
            if (due && now >= due && now-due < 60 && !prefs.paused)
                ShowReminder(prefs.seconds, prefs.tone);
            Schedule();
        }
        return 0;
    case WM_TIMECHANGE:
        _tzset();
        if (pet && cloud) { Dismiss(); Schedule(); }
        return 0;
    case WM_POWERBROADCAST:
        if (wp == PBT_APMSUSPEND || wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND) {
            suspended = wp == PBT_APMSUSPEND;
            Dismiss();
            Schedule();
        }
        return TRUE;
    case WM_WTSSESSION_CHANGE:
        if (wp == WTS_SESSION_LOCK || wp == WTS_SESSION_UNLOCK) {
            locked = wp == WTS_SESSION_LOCK;
            Dismiss();
            Schedule();
        }
        return 0;
    case WM_DPICHANGED: case WM_DISPLAYCHANGE:
        if (pet && cloud) PostMessageW(h, RefreshLayout, 0, 0);
        return 0;
    case WM_SETTINGCHANGE:
        if (wp == SPI_SETWORKAREA && pet && cloud) PostMessageW(h, RefreshLayout, 0, 0);
        break;
    case RefreshLayout: RefreshArtwork(); return 0;
    case BeginPreview:
        if (HWND target = SettingsWindow()) ShowReminder((UINT)wp, (Tone)lp, target);
        return 0;
    case EndPreview:
        if (previewTarget) Dismiss();
        return 0;
    case WM_QUERYENDSESSION: return TRUE;
    case WM_CLOSE:
        if (HWND settings = SettingsWindow()) SendMessageW(settings, WM_CLOSE, 0, 0);
        DestroyWindow(h);
        return 0;
    case WM_DESTROY: {
        StopTone();
        if (cloudBitmap) {
            DeleteObject(cloudBitmap);
            cloudBitmap = nullptr;
        }
        KillTimer(h, DueTimer);
        KillTimer(h, HideTimer);
        KillTimer(h, AnimationTimer);
        if (sessionRegistered) WTSUnRegisterSessionNotification(h);
        if (trayAdded) {
            NOTIFYICONDATAW data{sizeof(data)};
            data.hWnd = h;
            data.uID = 1;
            Shell_NotifyIconW(NIM_DELETE, &data);
        }
        PostQuitMessage(0);
        return 0;
    }
    }
    return DefWindowProcW(h, msg, wp, lp);
}

bool CreateStickers(HINSTANCE instance) {
    WNDCLASSW wc{};
    wc.style = CS_DBLCLKS;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_PET));
    wc.lpszClassName = PetClass;
    wc.lpfnWndProc = PetProc;
    if (!RegisterClassW(&wc)) return false;
    wc.lpszClassName = CloudClass;
    wc.lpfnWndProc = CloudProc;
    wc.hCursor = LoadCursorW(nullptr, IDC_HAND);
    if (!RegisterClassW(&wc)) return false;
    constexpr DWORD flags = WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST | WS_EX_NOACTIVATE;
    bool fresh = prefs.x == CW_USEDEFAULT || prefs.y == CW_USEDEFAULT;
    int x = fresh ? 0 : prefs.x, y = fresh ? 0 : prefs.y;
    pet = CreateWindowExW(flags, PetClass, AppName, WS_POPUP, x, y, 1, 1, nullptr, nullptr, instance, nullptr);
    if (!pet) return false;
    cloud = CreateWindowExW(flags, CloudClass, L"该喝水啦~", WS_POPUP, x, y, 1, 1, pet, nullptr, instance, nullptr);
    return cloud && RefreshArtwork();
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR commandLine, int) {
    HANDLE single = CreateMutexW(nullptr, FALSE, L"Local\\YiKouShui.SipPet.v1");
    if (!single) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(PetClass, nullptr);
        if (existing && wcscmp(commandLine, L"--login")) {
            DWORD pid = 0;
            GetWindowThreadProcessId(existing, &pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(existing, WM_COMMAND, CmdSettings, 0);
        }
        CloseHandle(single);
        return 0;
    }
    HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    bool known = OpenPreferences(prefs);
    int result = 1;
    if (SUCCEEDED(com) && CreateStickers(instance)) {
        taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
        sessionRegistered = WTSRegisterSessionNotification(pet, NOTIFY_FOR_THIS_SESSION) != FALSE;
        Schedule();
        Tray(true);
        ShowWindow(pet, SW_SHOWNOACTIVATE);
        if (!InitializeStartup(prefs))
            MessageBoxW(pet, L"未能保存登录启动设置。可以在「声音与启动」中重新设置。", AppName, MB_ICONWARNING);
        if (prefs.configVersion < 2) {
            SavePreferences(prefs);
            prefs.configVersion = 2;
        }
        if (!known) {
            if (wcscmp(commandLine, L"--login")) ShowReminder(prefs.seconds, prefs.tone);
        }
        MSG msg;
        BOOL read;
        while ((read = GetMessageW(&msg, nullptr, 0, 0)) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        result = read < 0 ? 1 : (int)msg.wParam;
    } else {
        MessageBoxW(nullptr, L"无法创建透明桌宠窗口或读取内置贴图。", AppName, MB_OK | MB_ICONERROR);
        if (pet) DestroyWindow(pet);
    }
    if (SUCCEEDED(com)) CoUninitialize();
    CloseHandle(single);
    return result;
}
