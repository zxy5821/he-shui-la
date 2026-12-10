#include "settings.h"
#include "skins.h"
#include "resource.h"
#include "sticker.h"
#include "reminder_messages.h"
#include <commdlg.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <strsafe.h>
#include <cwchar>

static HWND dialog;
HWND SettingsWindow() { return dialog; }

struct Editor {
    Preferences draft;
    int tab = 0;
    int dpi = 96;
    bool playing = false;
    HFONT titleFont{}, authorFont{};
    int activeRule = 0;
    HBITMAP pictures[2]{};
    SIZE boxes[2]{};
    HBRUSH fieldBrush{}, paperBrush{}, lagoonBrush{}, mintBrush{}, quietBrush{};
    int px(int dip) const { return MulDiv(dip, dpi, 96); }
};

constexpr COLORREF Lagoon = RGB(21,79,81), Paper = RGB(251,252,249), Ink = RGB(26,59,59);
constexpr COLORREF Mint = RGB(210,241,222);
constexpr COLORREF Field = RGB(235,247,240), Quiet = RGB(242,247,243);

static HBRUSH Brush(HDC dc, COLORREF color) {
    SetDCBrushColor(dc, color);
    return (HBRUSH)GetStockObject(DC_BRUSH);
}

static void SelectPage(HWND h, Editor& e, int tab) {
    const int rules[] = {IDC_RULE,IDC_ADD_RULE,IDC_REMOVE_RULE,IDC_INTERVAL_MODE,IDC_FIXED_MODE,
        IDC_INTERVAL,IDC_TIMES,IDC_START,IDC_END,1100,1101,1102,1103,1020,1021,1022,1023,1024,1025,1026};
    const int skins[] = {IDC_SKIN,IDC_PET_NAME,IDC_CLOUD_NAME,IDC_PET_PICK,IDC_CLOUD_PICK,IDC_PET_RESET,
        IDC_CLOUD_RESET,IDC_PET_SCALE,1110,1111,1112,1113};
    const int sound[] = {IDC_TONE_FIRST,IDC_SECONDS,IDC_STARTUP,IDC_ANIMATION,IDC_ANIMATION_SPEED,1120,1121,1122,1123,1124};
    e.tab = tab;
    for (int id : rules) ShowWindow(GetDlgItem(h,id), tab==0 ? SW_SHOW : SW_HIDE);
    for (int id : skins) ShowWindow(GetDlgItem(h,id), tab==1 ? SW_SHOW : SW_HIDE);
    for (int id : sound) ShowWindow(GetDlgItem(h,id), tab==2 ? SW_SHOW : SW_HIDE);
    RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

static Editor* EditorOf(HWND control) {
    return reinterpret_cast<Editor*>(GetWindowLongPtrW(GetParent(control), DWLP_USER));
}

static void RoundControl(HWND h) {
    RECT rc{};
    GetClientRect(h, &rc);
    Editor* e = EditorOf(h);
    int radius = e ? e->px(11) : 11;
    HRGN region = CreateRoundRectRgn(0, 0, rc.right+1, rc.bottom+1, radius, radius);
    if (!region) return;
    if (!SetWindowRgn(h, region, TRUE)) DeleteObject(region);
}

static void DrawChevron(HDC dc, RECT box, const Editor* e, COLORREF color) {
    int right = box.right - (e ? e->px(11) : 11);
    int middle = box.top + (box.bottom-box.top)/2;
    HPEN pen = CreatePen(PS_SOLID, max(1, e ? e->px(1) : 1), color);
    HGDIOBJ old = SelectObject(dc, pen);
    MoveToEx(dc, right-7, middle-2, nullptr);
    LineTo(dc, right-3, middle+2);
    LineTo(dc, right+1, middle-2);
    SelectObject(dc, old);
    DeleteObject(pen);
}

static void PaintCombo(HWND h, HDC dc, Editor* e) {
    RECT box{};
    GetClientRect(h, &box);
    bool enabled = IsWindowEnabled(h) != FALSE;
    HBRUSH fill = enabled ? e->fieldBrush : e->quietBrush;
    FillRect(dc, &box, fill);
    wchar_t text[256]{};
    GetWindowTextW(h, text, ARRAYSIZE(text));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, enabled ? Ink : RGB(135,151,143));
    RECT textBox = box;
    textBox.left += e->px(11);
    textBox.right -= e->px(25);
    DrawTextW(dc, text, -1, &textBox, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
    DrawChevron(dc, box, e, enabled ? RGB(83,119,106) : RGB(160,174,166));
}

static LRESULT CALLBACK EditProc(HWND h, UINT msg, WPARAM wp, LPARAM lp,
                                 UINT_PTR, DWORD_PTR) {
    if (msg == WM_SIZE) {
        RoundControl(h);
    } else if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS) {
        InvalidateRect(h, nullptr, FALSE);
    } else if (msg == WM_SETCURSOR) {
        SetCursor(LoadCursorW(nullptr, IDC_IBEAM));
        return TRUE;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

static LRESULT CALLBACK ComboProc(HWND h, UINT msg, WPARAM wp, LPARAM lp,
                                  UINT_PTR, DWORD_PTR) {
    Editor* e = EditorOf(h);
    if (msg == WM_SIZE) {
        RoundControl(h);
    } else if (msg == WM_ERASEBKGND) {
        return 1;
    } else if (msg == WM_PAINT) {
        PAINTSTRUCT paint{};
        HDC dc = BeginPaint(h, &paint);
        if (e) PaintCombo(h, dc, e);
        EndPaint(h, &paint);
        return 0;
    } else if (msg == WM_SETFOCUS || msg == WM_KILLFOCUS || msg == WM_ENABLE) {
        InvalidateRect(h, nullptr, TRUE);
    }
    return DefSubclassProc(h, msg, wp, lp);
}

static LRESULT CALLBACK ComboListProc(HWND h, UINT msg, WPARAM wp, LPARAM lp,
                                      UINT_PTR, DWORD_PTR) {
    Editor* e = EditorOf(GetParent(h));
    if (msg == WM_NCCALCSIZE && wp) return 0;
    if (msg == WM_ERASEBKGND) {
        RECT rc{};
        GetClientRect(h, &rc);
        FillRect((HDC)wp, &rc, e ? e->paperBrush : (HBRUSH)GetStockObject(WHITE_BRUSH));
        return 1;
    }
    if (msg == WM_NCPAINT) return 0;
    if (msg == WM_NCDESTROY)
        RemoveWindowSubclass(h, ComboListProc, 3);
    return DefSubclassProc(h, msg, wp, lp);
}

static void StyleComboList(HWND combo, Editor& e) {
    COMBOBOXINFO info{sizeof(info)};
    if (!GetComboBoxInfo(combo, &info) || !info.hwndList) return;
    HWND list = info.hwndList;
    LONG style = GetWindowLongW(list, GWL_STYLE);
    LONG exStyle = GetWindowLongW(list, GWL_EXSTYLE);
    SetWindowLongW(list, GWL_STYLE, style & ~WS_BORDER);
    SetWindowLongW(list, GWL_EXSTYLE, exStyle & ~WS_EX_CLIENTEDGE);
    SetWindowTheme(list, L"", L"");
    RECT rc{};
    GetWindowRect(list, &rc);
    int radius = e.px(12);
    HRGN region = CreateRoundRectRgn(0, 0, rc.right-rc.left+1, rc.bottom-rc.top+1, radius, radius);
    if (region && !SetWindowRgn(list, region, TRUE)) DeleteObject(region);
    SetWindowSubclass(list, ComboListProc, 3, 0);
    InvalidateRect(list, nullptr, TRUE);
}

static void StyleField(HWND h, HFONT font, Editor& e) {
    LONG style = GetWindowLongW(h, GWL_STYLE);
    LONG exStyle = GetWindowLongW(h, GWL_EXSTYLE);
    SetWindowLongW(h, GWL_STYLE, style & ~WS_BORDER);
    SetWindowLongW(h, GWL_EXSTYLE, exStyle & ~WS_EX_CLIENTEDGE);
    SendMessageW(h, WM_SETFONT, (WPARAM)font, TRUE);
    SendMessageW(h, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                 MAKELPARAM(e.px(9), e.px(9)));
    SetWindowSubclass(h, EditProc, 1, 0);
    RoundControl(h);
}

static void StyleCombo(HWND h, HFONT font, Editor& e) {
    LONG style = GetWindowLongW(h, GWL_STYLE);
    LONG exStyle = GetWindowLongW(h, GWL_EXSTYLE);
    SetWindowLongW(h, GWL_STYLE, style & ~WS_BORDER);
    SetWindowLongW(h, GWL_EXSTYLE, exStyle & ~WS_EX_CLIENTEDGE);
    SetWindowTheme(h, L"", L"");
    SendMessageW(h, WM_SETFONT, (WPARAM)font, TRUE);
    SendMessageW(h, CB_SETITEMHEIGHT, (WPARAM)-1, e.px(24));
    SendMessageW(h, CB_SETITEMHEIGHT, 0, e.px(29));
    SetWindowSubclass(h, ComboProc, 2, 0);
    RoundControl(h);
}

static void DrawComboItem(const DRAWITEMSTRUCT& item, const Editor& e) {
    HDC dc = item.hDC;
    RECT box = item.rcItem;
    bool selected = (item.itemState & ODS_SELECTED) != 0;
    bool disabled = (item.itemState & ODS_DISABLED) != 0;
    if (item.itemID == (UINT)-1) {
        FillRect(dc, &box, disabled ? e.quietBrush : e.fieldBrush);
        DrawChevron(dc, box, &e, disabled ? RGB(160,174,166) : RGB(83,119,106));
    } else {
        FillRect(dc, &box, selected ? e.mintBrush : e.paperBrush);
        if (selected) {
            HPEN pen = CreatePen(PS_SOLID, max(1,e.px(2)), Lagoon);
            HGDIOBJ old = SelectObject(dc, pen);
            int x = box.right-e.px(17), y = box.top+(box.bottom-box.top)/2;
            MoveToEx(dc,x-4,y,nullptr);LineTo(dc,x-1,y+3);LineTo(dc,x+5,y-4);
            SelectObject(dc,old);DeleteObject(pen);
        }
    }
    wchar_t text[256]{};
    if (item.itemID == (UINT)-1) GetWindowTextW(item.hwndItem,text,ARRAYSIZE(text));
    else SendMessageW(item.hwndItem, CB_GETLBTEXT, item.itemID, (LPARAM)text);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,disabled ? RGB(135,151,143) : Ink);
    RECT target=box;
    target.left += e.px(11);
    target.right -= e.px(item.itemID==(UINT)-1 ? 27 : 26);
    DrawTextW(dc,text,-1,&target,DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
}

static void DrawButton(const DRAWITEMSTRUCT& item, const Editor& e) {
    HDC dc = item.hDC;
    int id = item.CtlID;
    bool active = id == IDC_TAB_RULE + e.tab;
    bool primary = id == IDOK, rail = id == 1083;
    bool disabled = (item.itemState & ODS_DISABLED) != 0;
    RECT box = item.rcItem;
    FillRect(dc,&box,Brush(dc,rail ? Lagoon : Paper));
    COLORREF fill = primary ? Lagoon : (rail || active) ? Mint : RGB(237,246,240);
    if (item.itemState & ODS_SELECTED) fill = primary ? Ink : RGB(176,211,195);
    HGDIOBJ oldBrush = SelectObject(dc,Brush(dc,fill));
    HGDIOBJ oldPen = SelectObject(dc,GetStockObject(NULL_PEN));
    int radius = MulDiv(13,GetDpiForWindow(item.hwndItem),96);
    RoundRect(dc,box.left,box.top,box.right,box.bottom,radius,radius);
    SelectObject(dc,oldPen);
    SelectObject(dc,oldBrush);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,disabled ? RGB(121,134,128) : primary ? RGB(255,255,255) : Ink);
    wchar_t label[64];
    GetWindowTextW(item.hwndItem,label,ARRAYSIZE(label));
    DrawTextW(dc,label,-1,&box,DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (item.itemState & ODS_FOCUS) { InflateRect(&box,-3,-3); DrawFocusRect(dc,&box); }
}

static void ClearPreview(Editor& e) {
    for (auto& bitmap : e.pictures) {
        if (bitmap) DeleteObject(bitmap);
        bitmap = nullptr;
    }
}

static void MakePreview(HWND h, Editor& e) {
    SetDlgItemTextW(h,IDC_SKIN_TITLE,SkinNames[e.draft.skin]);
    ClearPreview(e);
    RECT rect{};
    GetClientRect(GetDlgItem(h, IDC_PREVIEW), &rect);
    int side = min(rect.right * 52 / 100, rect.bottom * 75 / 100);
    e.boxes[0] = {side, side};
    e.boxes[1] = {side * 12 / 10, side * 59 / 100};
    for (int i = 0; i < 2; ++i) {
        const wchar_t* file = i ? e.draft.cloudFile : e.draft.petFile;
        int id = ID_PET_OTTER + 2 * e.draft.skin + i;
        e.pictures[i] = LoadSticker(file, id, e.boxes[i]);
        const wchar_t* label = L"套图原画";
        if (*file) {
            const wchar_t* name = wcsrchr(file, L'\\');
            label = name ? name + 1 : file;
            if (!e.pictures[i]) {
                e.pictures[i] = LoadSticker(nullptr, id, e.boxes[i]);
                label = L"已用默认图";
            }
        }
        SetDlgItemTextW(h, i ? IDC_CLOUD_NAME : IDC_PET_NAME, label);
        EnableWindow(GetDlgItem(h, i ? IDC_CLOUD_RESET : IDC_PET_RESET), *file != 0);
    }
    InvalidateRect(GetDlgItem(h, IDC_PREVIEW), nullptr, FALSE);
}

static void DrawPreview(const DRAWITEMSTRUCT& item, const Editor& e) {
    SetDCBrushColor(item.hDC, Lagoon);
    FillRect(item.hDC, &item.rcItem, (HBRUSH)GetStockObject(DC_BRUSH));
    int side = e.boxes[0].cx;
    int width = side * 58 / 100 + e.boxes[1].cx;
    int height = side * 139 / 100;
    int left = (item.rcItem.right - width) / 2;
    int top = (item.rcItem.bottom - height) / 2;
    BLENDFUNCTION alpha{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    HDC dc = CreateCompatibleDC(item.hDC);
    if (!dc) return;
    for (int i = 0; i < 2; ++i) {
        if (!e.pictures[i] || (i == 1 && !e.playing)) continue;
        HGDIOBJ old = SelectObject(dc, e.pictures[i]);
        SIZE box = e.boxes[i];
        int x = left + (i ? side * 58 / 100 : 0);
        int y = top + (i ? 0 : side * 39 / 100);
        AlphaBlend(item.hDC, x, y, box.cx, box.cy, dc, 0, 0, box.cx, box.cy, alpha);
        SelectObject(dc, old);
    }
    DeleteDC(dc);
}

static void SetMode(HWND h) {
    bool fixed = IsDlgButtonChecked(h, IDC_FIXED_MODE) == BST_CHECKED;
    EnableWindow(GetDlgItem(h, IDC_INTERVAL), !fixed);
    EnableWindow(GetDlgItem(h, IDC_TIMES), fixed);
}

static void Center(HWND h) {
    MONITORINFO monitor{sizeof(monitor)};
    RECT rect{};
    GetMonitorInfoW(MonitorFromWindow(GetWindow(h, GW_OWNER), MONITOR_DEFAULTTOPRIMARY), &monitor);
    GetWindowRect(h, &rect);
    auto& work = monitor.rcWork;
    int x = work.left + max(0L, (work.right-work.left - (rect.right-rect.left))/2);
    int y = work.top + max(0L, (work.bottom-work.top - (rect.bottom-rect.top))/2);
    SetWindowPos(h, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
}

static void LoadRule(HWND h, const Editor& e) {
    SendDlgItemMessageW(h, IDC_RULE, CB_RESETCONTENT, 0, 0);
    for (int i = 0; i < e.draft.ruleCount; ++i) {
        const auto& rule = e.draft.rules[i];
        wchar_t name[96], mode[40];
        if (rule.fixed) StringCchPrintfW(mode, ARRAYSIZE(mode), L"%d 个固定时刻", rule.count);
        else StringCchPrintfW(mode, ARRAYSIZE(mode), L"每 %d 分钟", rule.interval);
        StringCchPrintfW(name, ARRAYSIZE(name), L"规则 %d · %02d:%02d–%02d:%02d · %s", i+1,
            rule.start/60, rule.start%60, rule.end/60, rule.end%60, mode);
        SendDlgItemMessageW(h, IDC_RULE, CB_ADDSTRING, 0, (LPARAM)name);
    }
    SendDlgItemMessageW(h, IDC_RULE, CB_SETCURSEL, e.activeRule, 0);
    EnableWindow(GetDlgItem(h, IDC_ADD_RULE), e.draft.ruleCount < MaxRules);
    EnableWindow(GetDlgItem(h, IDC_REMOVE_RULE), e.draft.ruleCount > 1);
    const auto& r = e.draft.rules[e.activeRule];
    SetDlgItemInt(h, IDC_INTERVAL, r.interval, FALSE);
    wchar_t text[256];
    FormatTimes(r, text, ARRAYSIZE(text));
    SetDlgItemTextW(h, IDC_TIMES, text);
    StringCchPrintfW(text, ARRAYSIZE(text), L"%02d:%02d", r.start/60, r.start%60);
    SetDlgItemTextW(h, IDC_START, text);
    StringCchPrintfW(text, ARRAYSIZE(text), L"%02d:%02d", r.end/60, r.end%60);
    SetDlgItemTextW(h, IDC_END, text);
    for (int i = 0; i < 7; ++i)
        CheckDlgButton(h, IDC_DAY1+i, r.weekdays & (1<<i) ? BST_CHECKED : BST_UNCHECKED);
    CheckRadioButton(h, IDC_INTERVAL_MODE, IDC_FIXED_MODE, r.fixed ? IDC_FIXED_MODE : IDC_INTERVAL_MODE);
    SetMode(h);
}

static void Initialize(HWND h, Editor& e) {
    e.dpi = GetDpiForWindow(h);
    e.fieldBrush=CreateSolidBrush(Field);
    e.paperBrush=CreateSolidBrush(Paper);
    e.lagoonBrush=CreateSolidBrush(Lagoon);
    e.mintBrush=CreateSolidBrush(Mint);
    e.quietBrush=CreateSolidBrush(Quiet);
    LOGFONTW font{};
    GetObjectW((HFONT)SendMessageW(h,WM_GETFONT,0,0),sizeof(font),&font);
    font.lfHeight = -MulDiv(25,GetDpiForWindow(h),72);
    font.lfWeight = FW_BOLD;
    e.titleFont = CreateFontIndirectW(&font);
    SendDlgItemMessageW(h,IDC_BRAND,WM_SETFONT,(WPARAM)e.titleFont,TRUE);
    font.lfHeight = -MulDiv(8,GetDpiForWindow(h),72);
    font.lfWeight = FW_NORMAL;
    e.authorFont = CreateFontIndirectW(&font);
    SendDlgItemMessageW(h,IDC_AUTHOR,WM_SETFONT,(WPARAM)e.authorFont,TRUE);
    const wchar_t* tones[] = {L"静音",L"水滴",L"清铃",L"木琴"};
    for (auto tone : tones) SendDlgItemMessageW(h,IDC_TONE_FIRST,CB_ADDSTRING,0,(LPARAM)tone);
    SendDlgItemMessageW(h,IDC_TONE_FIRST,CB_SETCURSEL,(int)e.draft.tone,0);
    const wchar_t* effects[] = {L"渐显 + 轻闪",L"渐显 + 强闪",L"仅渐显",L"关闭动效"};
    for (auto effect : effects) SendDlgItemMessageW(h,IDC_ANIMATION,CB_ADDSTRING,0,(LPARAM)effect);
    SendDlgItemMessageW(h,IDC_ANIMATION,CB_SETCURSEL,e.draft.bubbleEffect,0);
    const wchar_t* speeds[] = {L"快速 · 0.35 秒",L"柔和 · 0.8 秒",L"缓慢 · 1.4 秒"};
    for (auto speed : speeds) SendDlgItemMessageW(h,IDC_ANIMATION_SPEED,CB_ADDSTRING,0,(LPARAM)speed);
    int speed = e.draft.animationMs <= 500 ? 0 : e.draft.animationMs <= 1100 ? 1 : 2;
    SendDlgItemMessageW(h,IDC_ANIMATION_SPEED,CB_SETCURSEL,speed,0);
    const auto& p = e.draft;
    const wchar_t* sizes[] = {L"小巧", L"标准", L"醒目"};
    for (auto s : SkinNames) SendDlgItemMessageW(h, IDC_SKIN, CB_ADDSTRING, 0, (LPARAM)s);
    for (auto s : sizes) SendDlgItemMessageW(h, IDC_PET_SCALE, CB_ADDSTRING, 0, (LPARAM)s);
    SendDlgItemMessageW(h, IDC_SKIN, CB_SETCURSEL, p.skin, 0);
    SendDlgItemMessageW(h, IDC_PET_SCALE, CB_SETCURSEL, p.size, 0);
    SendDlgItemMessageW(h, IDC_INTERVAL, EM_SETLIMITTEXT, 4, 0);
    SendDlgItemMessageW(h, IDC_SECONDS, EM_SETLIMITTEXT, 3, 0);
    SendDlgItemMessageW(h, IDC_TIMES, EM_SETLIMITTEXT, 480, 0);
    SendDlgItemMessageW(h, IDC_START, EM_SETLIMITTEXT, 5, 0);
    SendDlgItemMessageW(h, IDC_END, EM_SETLIMITTEXT, 5, 0);
    HFONT controlFont=(HFONT)SendMessageW(h,WM_GETFONT,0,0);
    const int edits[]={IDC_INTERVAL,IDC_TIMES,IDC_START,IDC_END,IDC_SECONDS};
    for(int id:edits) StyleField(GetDlgItem(h,id),controlFont,e);
    const int combos[]={IDC_RULE,IDC_SKIN,IDC_PET_SCALE,IDC_TONE_FIRST,IDC_ANIMATION,IDC_ANIMATION_SPEED};
    for(int id:combos) StyleCombo(GetDlgItem(h,id),controlFont,e);
    SetDlgItemInt(h, IDC_SECONDS, p.seconds, FALSE);
    CheckDlgButton(h, IDC_STARTUP, StartupEnabled() ? BST_CHECKED : BST_UNCHECKED);
    LoadRule(h, e);
    Center(h);
    MakePreview(h, e);
    SelectPage(h,e,0);
}

static void PickImage(HWND h, Editor& e, bool cloud) {
    wchar_t path[FileNameChars]{};
    OPENFILENAMEW pick{sizeof(pick)};
    pick.hwndOwner = h;
    pick.lpstrTitle = cloud ? L"选择喝水气泡图片" : L"选择桌宠贴图";
    pick.lpstrFile = path;
    pick.nMaxFile = ARRAYSIZE(path);
    pick.lpstrFilter = L"图片（PNG、JPG、BMP）\0*.png;*.jpg;*.jpeg;*.bmp\0PNG 透明贴图\0*.png\0";
    pick.Flags = OFN_EXPLORER | OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&pick)) return;
    HBITMAP test = LoadSticker(path, 0, e.boxes[cloud ? 1 : 0]);
    if (!test) {
        MessageBoxW(h, L"请选择含有可见内容的 PNG、JPG 或 BMP 图片，最大支持 3200 万像素、单边 16384 像素。", L"无法读取图片", MB_OK | MB_ICONINFORMATION);
        return;
    }
    DeleteObject(test);
    StringCchCopyW(cloud ? e.draft.cloudFile : e.draft.petFile, FileNameChars, path);
    MakePreview(h, e);
}

static bool Invalid(HWND h, int field, const wchar_t* message) {
    MessageBoxW(h, message, L"请检查提醒设置", MB_OK | MB_ICONINFORMATION);
    SetFocus(GetDlgItem(h, field));
    SendDlgItemMessageW(h, field, EM_SETSEL, 0, -1);
    return false;
}

static bool ReadRule(HWND h, Rule& draft) {
    Rule r = draft;
    r.fixed = IsDlgButtonChecked(h, IDC_FIXED_MODE) == BST_CHECKED;
    UINT interval = GetDlgItemInt(h, IDC_INTERVAL, nullptr, FALSE);
    if (interval >= 1 && interval <= 1440) r.interval = interval;
    else if (!r.fixed) return Invalid(h, IDC_INTERVAL, L"提醒间隔可设为 1 至 1440 分钟。");
    wchar_t text[512];
    GetDlgItemTextW(h, IDC_START, text, ARRAYSIZE(text));
    if (!ParseClock(text, r.start)) return Invalid(h, IDC_START, L"请用 24 小时制填写开始时间，例如 09:00。");
    GetDlgItemTextW(h, IDC_END, text, ARRAYSIZE(text));
    if (!ParseClock(text, r.end)) return Invalid(h, IDC_END, L"请用 24 小时制填写结束时间，例如 21:00。");
    GetDlgItemTextW(h, IDC_TIMES, text, ARRAYSIZE(text));
    if (!ParseTimes(text, r) && r.fixed)
        return Invalid(h, IDC_TIMES, L"请填写 1 至 32 个时刻，用逗号分隔，例如 09:15，14:30。");
    if (r.fixed) {
        for (int i = 0; i < r.count; ++i) {
            if (!InWindow(r, r.times[i]))
                return Invalid(h, IDC_TIMES, L"每个固定时刻都需落在生效时段内。结束时间是时段的边界，例如 09:00 至 21:00 可提醒到 20:59。");
        }
    }
    r.weekdays = 0;
    for (int i = 0; i < 7; ++i)
        if (IsDlgButtonChecked(h, IDC_DAY1+i) == BST_CHECKED) r.weekdays |= 1<<i;
    if (!r.weekdays) return Invalid(h, IDC_DAY1, L"请至少勾选一周中的一天。");
    draft = r;
    return true;
}

static bool SaveEditor(HWND h, Editor& e) {
    auto& p = e.draft;
    int oldPage = e.tab;
    SelectPage(h,e,0);
    if (!ReadRule(h, p.rules[e.activeRule])) return false;
    SelectPage(h,e,oldPage);
    int seconds = GetDlgItemInt(h, IDC_SECONDS, nullptr, FALSE);
    if (seconds < 1 || seconds > 300) {
        SelectPage(h,e,2);
        return Invalid(h, IDC_SECONDS, L"提醒时长可设为 1 至 300 秒。");
    }
    p.tone = (Tone)SendDlgItemMessageW(h,IDC_TONE_FIRST,CB_GETCURSEL,0,0);
    p.bubbleEffect = (int)SendDlgItemMessageW(h,IDC_ANIMATION,CB_GETCURSEL,0,0);
    constexpr int speeds[]={350,800,1400};
    p.animationMs = speeds[SendDlgItemMessageW(h,IDC_ANIMATION_SPEED,CB_GETCURSEL,0,0)];
    p.startupInitialized = true;
    p.seconds = seconds;
    p.size = (int)SendDlgItemMessageW(h, IDC_PET_SCALE, CB_GETCURSEL, 0, 0);
    if (!SavePreferences(p)) {
        MessageBoxW(h, L"无法写入本地设置。请检查用户目录的可写权限或可用空间。", L"保存失败", MB_OK | MB_ICONERROR);
        return false;
    }
    bool startup = IsDlgButtonChecked(h, IDC_STARTUP) == BST_CHECKED;
    if ((startup || StartupEnabled()) && !SetStartup(startup))
        MessageBoxW(h, L"提醒设置已保存。Windows 未能更新当前用户的登录启动项。", L"登录启动", MB_OK | MB_ICONWARNING);
    return true;
}

static INT_PTR CALLBACK DialogProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        dialog = h;
        SetWindowLongPtrW(h, DWLP_USER, lp);
        Initialize(h, *reinterpret_cast<Editor*>(lp));
        return TRUE;
    }
    auto* e = reinterpret_cast<Editor*>(GetWindowLongPtrW(h, DWLP_USER));
    if (!e) return FALSE;
    switch (msg) {
    case PreviewVisible:
        e->playing = wp != 0;
        SetDlgItemTextW(h,1083,e->playing ? L"结束预览" : L"预览提醒");
        InvalidateRect(GetDlgItem(h,IDC_PREVIEW),nullptr,FALSE);
        return TRUE;
    case WM_ERASEBKGND: {
        HDC dc = (HDC)wp;
        RECT r{};
        GetClientRect(h,&r);
        FillRect(dc,&r,Brush(dc,Paper));
        RECT limit{0,0,117,0};
        MapDialogRect(h,&limit);
        r.right = limit.right;
        FillRect(dc,&r,Brush(dc,Lagoon));
        SetWindowLongPtrW(h,DWLP_MSGRESULT,1);
        return TRUE;
    }
    case WM_CTLCOLOREDIT: {
        HDC dc=(HDC)wp;
        SetBkColor(dc,Field);
        SetTextColor(dc,Ink);
        return (INT_PTR)e->fieldBrush;
    }
    case WM_CTLCOLORLISTBOX: {
        HDC dc=(HDC)wp;
        SetBkColor(dc,Paper);
        SetTextColor(dc,Ink);
        return (INT_PTR)e->paperBrush;
    }
    case WM_CTLCOLORSTATIC: case WM_CTLCOLORBTN: {
        int id = GetDlgCtrlID((HWND)lp);
        bool rail = id == IDC_AUTHOR || id == IDC_BRAND || id == IDC_SKIN_TITLE;
        HDC dc = (HDC)wp;
        COLORREF bg = rail ? Lagoon : Paper;
        SetBkColor(dc,bg);
        SetTextColor(dc,rail ? (id == IDC_AUTHOR ? RGB(190,219,211) : RGB(242,252,239)) : Ink);
        return (INT_PTR)Brush(dc,bg);
    }
    case WM_DRAWITEM:
        {
            auto& item=*reinterpret_cast<DRAWITEMSTRUCT*>(lp);
            if (wp == IDC_PREVIEW) DrawPreview(item, *e);
            else if (item.CtlType == ODT_COMBOBOX) DrawComboItem(item,*e);
            else DrawButton(item,*e);
        }
        return TRUE;
    case WM_MEASUREITEM:
        if (((MEASUREITEMSTRUCT*)lp)->CtlType == ODT_COMBOBOX) {
            ((MEASUREITEMSTRUCT*)lp)->itemHeight=e->px(29);
            return TRUE;
        }
        break;
    case WM_CLOSE: EndDialog(h, IDCANCEL); return TRUE;
    case WM_DESTROY: {
        SendMessageW(GetWindow(h,GW_OWNER),EndPreview,0,0);
        ClearPreview(*e);
        const int edits[]={IDC_INTERVAL,IDC_TIMES,IDC_START,IDC_END,IDC_SECONDS};
        for (int id : edits)
            RemoveWindowSubclass(GetDlgItem(h,id),EditProc,1);
        const int combos[]={IDC_RULE,IDC_SKIN,IDC_PET_SCALE,IDC_TONE_FIRST,IDC_ANIMATION,IDC_ANIMATION_SPEED};
        for (int id : combos)
            RemoveWindowSubclass(GetDlgItem(h,id),ComboProc,2);
        HBRUSH brushes[]={e->fieldBrush,e->paperBrush,e->lagoonBrush,e->mintBrush,e->quietBrush};
        for (HBRUSH brush : brushes)
            if(brush) DeleteObject(brush);
        DeleteObject(e->authorFont);
        DeleteObject(e->titleFont);
        dialog = nullptr;
        return TRUE;
    }
    case WM_COMMAND:
        if (HIWORD(wp) == CBN_DROPDOWN) {
            StyleComboList((HWND)lp, *e);
            return TRUE;
        }
        switch (LOWORD(wp)) {
        case IDC_TAB_RULE: case IDC_TAB_SKIN: case IDC_TAB_SOUND:
            SelectPage(h,*e,LOWORD(wp)-IDC_TAB_RULE);
            return TRUE;
        case 1083: {
            HWND owner = GetWindow(h,GW_OWNER);
            if (e->playing) SendMessageW(owner,EndPreview,0,0);
            else {
                UINT seconds = GetDlgItemInt(h,IDC_SECONDS,nullptr,FALSE);
                if (!seconds || seconds > 300) {
                    SelectPage(h,*e,2);
                    Invalid(h,IDC_SECONDS,L"提醒时长可设为 1 至 300 秒。");
                } else SendMessageW(owner,BeginPreview,seconds,SendDlgItemMessageW(h,IDC_TONE_FIRST,CB_GETCURSEL,0,0));
            }
            return TRUE;
        }
        case IDC_TONE_FIRST:
            if (HIWORD(wp)==CBN_SELCHANGE && e->playing) SendMessageW(GetWindow(h,GW_OWNER),EndPreview,0,0);
            return TRUE;
        case IDC_RULE:
            if (HIWORD(wp) != CBN_SELCHANGE) return FALSE;
            if (ReadRule(h, e->draft.rules[e->activeRule])) {
                e->activeRule = (int)SendDlgItemMessageW(h, IDC_RULE, CB_GETCURSEL, 0, 0);
                LoadRule(h, *e);
            } else {
                SendDlgItemMessageW(h, IDC_RULE, CB_SETCURSEL, e->activeRule, 0);
            }
            return TRUE;
        case IDC_ADD_RULE:
            if (e->draft.ruleCount < MaxRules && ReadRule(h, e->draft.rules[e->activeRule])) {
                e->activeRule = e->draft.ruleCount++;
                e->draft.rules[e->activeRule] = Rule{};
                LoadRule(h, *e);
            }
            return TRUE;
        case IDC_REMOVE_RULE:
            if (e->draft.ruleCount > 1) {
                --e->draft.ruleCount;
                for (int i = e->activeRule; i < e->draft.ruleCount; ++i)
                    e->draft.rules[i] = e->draft.rules[i + 1];
                if (e->activeRule == e->draft.ruleCount) --e->activeRule;
                LoadRule(h, *e);
            }
            return TRUE;
        case IDC_INTERVAL_MODE: case IDC_FIXED_MODE: SetMode(h); return TRUE;
        case IDC_SKIN:
            if (HIWORD(wp) != CBN_SELCHANGE) return FALSE;
            e->draft.skin = (int)SendDlgItemMessageW(h, IDC_SKIN, CB_GETCURSEL, 0, 0);
            e->draft.petFile[0] = e->draft.cloudFile[0] = 0;
            MakePreview(h, *e);
            return TRUE;
        case IDC_PET_PICK: case IDC_CLOUD_PICK: PickImage(h, *e, LOWORD(wp) == IDC_CLOUD_PICK); return TRUE;
        case IDC_PET_RESET: e->draft.petFile[0] = 0; MakePreview(h, *e); return TRUE;
        case IDC_CLOUD_RESET: e->draft.cloudFile[0] = 0; MakePreview(h, *e); return TRUE;
        case IDOK: if (SaveEditor(h, *e)) EndDialog(h, IDOK); return TRUE;
        case IDCANCEL: EndDialog(h, IDCANCEL); return TRUE;
        }
    }
    return FALSE;
}

bool EditPreferences(HWND owner, Preferences& prefs) {
    if (dialog) { SetForegroundWindow(dialog); return false; }
    Editor e{prefs};
    if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), owner, DialogProc, (LPARAM)&e) != IDOK)
        return false;
    prefs = e.draft;
    return true;
}
