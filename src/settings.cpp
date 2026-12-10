#include "settings.h"
#include "skins.h"
#include "resource.h"
#include "sticker.h"
#include "reminder_messages.h"
#include <commdlg.h>
#include <commctrl.h>
#include <objbase.h>
#include <propidl.h>
#include <gdiplus.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <uxtheme.h>
#include <strsafe.h>
#include <cwchar>
#include <cstdlib>
#include <windowsx.h>

static HWND dialog;
HWND SettingsWindow() { return dialog; }
constexpr wchar_t GithubUrl[] = L"https://github.com/zxy5821/he-shui-la";

struct Editor {
    Preferences draft;
    int tab = 0;
    int dpi = 96;
    bool playing = false;
    HFONT titleFont{}, authorFont{};
    int activeRule = 0;
    bool startupOn = false;
    int rangeDrag = -1;
    bool opacityDrag = false;
    int previewAlpha = 255;
    HBITMAP pictures[2]{};
    Gdiplus::Image* githubIcon{};
    IStream* githubStream{};
    ULONG_PTR gdiplusToken{};
    bool windowDrag = false;
    POINT dragCursorStart{};
    POINT dragWindowStart{};
    SIZE boxes[2]{};
    HBRUSH fieldBrush{}, paperBrush{}, lagoonBrush{}, mintBrush{}, quietBrush{};
    int px(int dip) const { return MulDiv(dip, dpi, 96); }
};

constexpr COLORREF Lagoon = RGB(21,79,81), Paper = RGB(251,252,249), Ink = RGB(26,59,59);
constexpr COLORREF Mint = RGB(210,241,222);
constexpr COLORREF Field = RGB(235,247,240), Quiet = RGB(242,247,243);
constexpr int HeaderDragDip = 48;

static HBRUSH Brush(HDC dc, COLORREF color) {
    SetDCBrushColor(dc, color);
    return (HBRUSH)GetStockObject(DC_BRUSH);
}

static void SelectPage(HWND h, Editor& e, int tab) {
    const int rules[] = {IDC_RULE,IDC_ADD_RULE,IDC_REMOVE_RULE,IDC_INTERVAL_MODE,IDC_FIXED_MODE,
        IDC_INTERVAL,IDC_TIMES,IDC_TIME_RANGE,1100,1101,1104,1105,1020,1021,1022,1023,1024,1025,1026};
    const int skins[] = {IDC_PET_SKIN,IDC_CLOUD_SKIN,IDC_PET_NAME,IDC_CLOUD_NAME,IDC_PET_PICK,IDC_CLOUD_PICK,
        IDC_PET_RESET,IDC_CLOUD_RESET,IDC_PET_SCALE,IDC_PET_OPACITY,1106,1110,1111,1112,1113,1114};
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

static void RoundDialog(HWND h, const Editor& e) {
    RECT rc{};
    GetClientRect(h, &rc);
    int radius = e.px(20);
    HRGN region = CreateRoundRectRgn(0, 0, rc.right + 1, rc.bottom + 1, radius, radius);
    if (!region) return;
    if (!SetWindowRgn(h, region, TRUE)) DeleteObject(region);
}

static Gdiplus::Image* LoadInterfaceImage(int resource, IStream** sourceStream) {
    HRSRC info = FindResourceW(nullptr, MAKEINTRESOURCEW(resource), RT_RCDATA);
    if (!info) return nullptr;
    const DWORD size = SizeofResource(nullptr, info);
    BYTE* bytes = static_cast<BYTE*>(LockResource(LoadResource(nullptr, info)));
    if (!bytes || !size) return nullptr;
    IStream* stream = SHCreateMemStream(bytes, size);
    if (!stream) return nullptr;
    Gdiplus::Image* image = Gdiplus::Image::FromStream(stream, FALSE);
    if (!image || image->GetLastStatus() != Gdiplus::Ok) {
        delete image;
        stream->Release();
        return nullptr;
    }
    *sourceStream = stream;
    return image;
}

static void CenterEditText(HWND h) {
    if ((GetWindowLongW(h, GWL_STYLE) & ES_MULTILINE) == 0) return;
    RECT client{};
    GetClientRect(h, &client);
    HDC dc = GetDC(h);
    if (!dc) return;
    HFONT font = (HFONT)SendMessageW(h, WM_GETFONT, 0, 0);
    HGDIOBJ old = font ? SelectObject(dc, font) : nullptr;
    TEXTMETRICW metrics{};
    GetTextMetricsW(dc, &metrics);
    if (old) SelectObject(dc, old);
    ReleaseDC(h, dc);
    int textHeight = metrics.tmHeight + metrics.tmExternalLeading;
    int top = max(0, (client.bottom - client.top - textHeight) / 2);
    RECT format{0, top, client.right, min(client.bottom, top + textHeight)};
    SendMessageW(h, EM_SETRECT, 0, (LPARAM)&format);
    InvalidateRect(h, nullptr, TRUE);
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
        CenterEditText(h);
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
    CenterEditText(h);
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
    bool primary = id == IDOK, rail = id == IDC_PREVIEW_BUTTON;
    bool disabled = (item.itemState & ODS_DISABLED) != 0;
    RECT box = item.rcItem;
    if (id == IDC_CLOSE) {
        FillRect(dc, &box, e.paperBrush);
        Gdiplus::Graphics graphics(dc);
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
        int width = box.right - box.left;
        int height = box.bottom - box.top;
        int diameter = max(e.px(16), min(width, height) - e.px(6));
        Gdiplus::REAL left = (Gdiplus::REAL)(box.left + (width - diameter) / 2);
        Gdiplus::REAL top = (Gdiplus::REAL)(box.top + (height - diameter) / 2);
        bool pressed = (item.itemState & ODS_SELECTED) != 0;
        Gdiplus::SolidBrush circle(pressed ? Gdiplus::Color(255, 210, 75, 68)
                                           : Gdiplus::Color(255, 235, 99, 90));
        graphics.FillEllipse(&circle, left, top, (Gdiplus::REAL)diameter, (Gdiplus::REAL)diameter);
        Gdiplus::Pen cross(Gdiplus::Color(248, 255, 249, 246),
                           (Gdiplus::REAL)max(2, e.px(2)));
        cross.SetStartCap(Gdiplus::LineCapRound);
        cross.SetEndCap(Gdiplus::LineCapRound);
        Gdiplus::REAL centerX = left + diameter / 2.0f;
        Gdiplus::REAL centerY = top + diameter / 2.0f;
        Gdiplus::REAL arm = diameter * 0.19f;
        graphics.DrawLine(&cross, centerX - arm, centerY - arm, centerX + arm, centerY + arm);
        graphics.DrawLine(&cross, centerX + arm, centerY - arm, centerX - arm, centerY + arm);
        if (item.itemState & ODS_FOCUS) {
            Gdiplus::Pen focus(Gdiplus::Color(220, 255, 255, 255), 1.0f);
            graphics.DrawEllipse(&focus, left - 2, top - 2,
                                 (Gdiplus::REAL)diameter + 4, (Gdiplus::REAL)diameter + 4);
        }
        return;
    }
    if (id == IDC_GITHUB) {
        FillRect(dc, &box, e.lagoonBrush);
        if (item.itemState & ODS_SELECTED) {
            HGDIOBJ oldBrush = SelectObject(dc, Brush(dc, RGB(45, 112, 106)));
            HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
            int radius = e.px(12);
            RoundRect(dc, box.left, box.top, box.right, box.bottom, radius, radius);
            SelectObject(dc, oldPen);
            SelectObject(dc, oldBrush);
        }
        if (e.githubIcon) {
            Gdiplus::Graphics graphics(dc);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);
            int side = min(box.right - box.left, box.bottom - box.top);
            Gdiplus::REAL x = (Gdiplus::REAL)(box.left + (box.right - box.left - side) / 2);
            Gdiplus::REAL y = (Gdiplus::REAL)(box.top + (box.bottom - box.top - side) / 2);
            graphics.DrawImage(e.githubIcon, Gdiplus::RectF(x, y, (Gdiplus::REAL)side, (Gdiplus::REAL)side),
                               0, 0, (Gdiplus::REAL)e.githubIcon->GetWidth(),
                               (Gdiplus::REAL)e.githubIcon->GetHeight(), Gdiplus::UnitPixel);
            if (item.itemState & ODS_FOCUS) {
                Gdiplus::Pen focus(Gdiplus::Color(220, 210, 241, 222), 1.0f);
                graphics.DrawEllipse(&focus, x - 1, y - 1,
                                     (Gdiplus::REAL)side + 2, (Gdiplus::REAL)side + 2);
            }
        }
        return;
    }
    bool checked = false;
    if (id >= IDC_DAY1 && id <= IDC_DAY7)
        checked = (e.draft.rules[e.activeRule].weekdays & (1 << (id - IDC_DAY1))) != 0;
    else if (id == IDC_STARTUP)
        checked = e.startupOn;
    else if (id == IDC_INTERVAL_MODE)
        checked = !e.draft.rules[e.activeRule].fixed;
    else if (id == IDC_FIXED_MODE)
        checked = e.draft.rules[e.activeRule].fixed;
    FillRect(dc,&box,Brush(dc,rail ? Lagoon : Paper));
    COLORREF fill = primary || active ? Lagoon : checked ? Lagoon : rail ? Mint : RGB(237,246,240);
    if (disabled) fill = Quiet;
    if (item.itemState & ODS_SELECTED) fill = primary || checked ? Ink : RGB(176,211,195);
    HGDIOBJ oldBrush = SelectObject(dc,Brush(dc,fill));
    HGDIOBJ oldPen = SelectObject(dc,GetStockObject(NULL_PEN));
    int radius = MulDiv(13,GetDpiForWindow(item.hwndItem),96);
    RoundRect(dc,box.left,box.top,box.right,box.bottom,radius,radius);
    SelectObject(dc,oldPen);
    SelectObject(dc,oldBrush);
    SetBkMode(dc,TRANSPARENT);
    SetTextColor(dc,disabled ? RGB(121,134,128) : (primary || active || checked) ? RGB(255,255,255) : Ink);
    wchar_t label[64];
    GetWindowTextW(item.hwndItem,label,ARRAYSIZE(label));
    DrawTextW(dc,label,-1,&box,DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (item.itemState & ODS_FOCUS) {
        InflateRect(&box, -e.px(2), -e.px(2));
        HGDIOBJ focusOldBrush = SelectObject(dc, GetStockObject(NULL_BRUSH));
        HPEN focusPen = CreatePen(PS_SOLID, 1, primary || active || checked ? RGB(220, 242, 232) : RGB(92, 137, 121));
        HGDIOBJ focusOldPen = SelectObject(dc, focusPen);
        RoundRect(dc, box.left, box.top, box.right, box.bottom, e.px(10), e.px(10));
        SelectObject(dc, focusOldPen);
        SelectObject(dc, focusOldBrush);
        DeleteObject(focusPen);
    }
}

static void DrawSliderBase(HDC dc, const Editor& e, int left, int right, int centerY) {
    int height = e.px(7);
    HGDIOBJ oldBrush = SelectObject(dc, Brush(dc, RGB(218, 235, 226)));
    HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, left, centerY - height / 2, right, centerY + (height + 1) / 2, height, height);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
}

static void DrawSliderActive(HDC dc, const Editor& e, int from, int to, int centerY) {
    if (to <= from) return;
    int height = e.px(7);
    HGDIOBJ oldBrush = SelectObject(dc, Brush(dc, Lagoon));
    HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, from, centerY - height / 2, to, centerY + (height + 1) / 2, height, height);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
}

static void DrawThumb(HDC dc, const Editor& e, int x, int centerY) {
    int radius = e.px(8);
    HGDIOBJ oldBrush = SelectObject(dc, Brush(dc, RGB(255, 255, 255)));
    HPEN pen = CreatePen(PS_SOLID, max(2, e.px(2)), Lagoon);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    Ellipse(dc, x - radius, centerY - radius, x + radius + 1, centerY + radius + 1);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(pen);
}

static int RangeStartSlot(const Rule& rule) {
    return max(0, min(47, (rule.start + 15) / 30));
}

static int RangeEndSlot(const Rule& rule) {
    if (rule.end == 0) return 48;
    return max(0, min(48, (rule.end + 15) / 30));
}

static void FormatSlot(int slot, wchar_t* text, size_t length) {
    if (slot >= 48) StringCchCopyW(text, length, L"24:00");
    else StringCchPrintfW(text, length, L"%02d:%02d", slot / 2, slot % 2 ? 30 : 0);
}

static void DrawTimeRange(const DRAWITEMSTRUCT& item, const Editor& e) {
    HDC dc = item.hDC;
    RECT box = item.rcItem;
    FillRect(dc, &box, e.paperBrush);
    HFONT font = (HFONT)SendMessageW(item.hwndItem, WM_GETFONT, 0, 0);
    HGDIOBJ oldFont = font ? SelectObject(dc, font) : nullptr;
    SetBkMode(dc, TRANSPARENT);
    const Rule& rule = e.draft.rules[e.activeRule];
    int start = RangeStartSlot(rule), end = RangeEndSlot(rule);
    int left = box.left + e.px(10), right = box.right - e.px(10);
    int trackWidth = max(1, right - left);
    int startX = left + trackWidth * start / 48;
    int endX = left + trackWidth * end / 48;
    int centerY = box.top + e.px(31);
    wchar_t startText[16], endText[16];
    FormatSlot(start, startText, ARRAYSIZE(startText));
    FormatSlot(end, endText, ARRAYSIZE(endText));
    SetTextColor(dc, Ink);
    RECT startBox{left, box.top + e.px(2), left + e.px(70), box.top + e.px(20)};
    RECT endBox{right - e.px(70), box.top + e.px(2), right, box.top + e.px(20)};
    DrawTextW(dc, startText, -1, &startBox, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DrawTextW(dc, endText, -1, &endBox, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    DrawSliderBase(dc, e, left, right, centerY);
    if (rule.start == rule.end) {
        DrawSliderActive(dc, e, left, right, centerY);
    } else if (end > start) {
        DrawSliderActive(dc, e, startX, endX, centerY);
    } else {
        DrawSliderActive(dc, e, startX, right, centerY);
        DrawSliderActive(dc, e, left, endX, centerY);
    }
    DrawThumb(dc, e, startX, centerY);
    DrawThumb(dc, e, endX, centerY);
    if (oldFont) SelectObject(dc, oldFont);
}

static void DrawOpacity(const DRAWITEMSTRUCT& item, const Editor& e) {
    HDC dc = item.hDC;
    RECT box = item.rcItem;
    FillRect(dc, &box, e.paperBrush);
    HFONT font = (HFONT)SendMessageW(item.hwndItem, WM_GETFONT, 0, 0);
    HGDIOBJ oldFont = font ? SelectObject(dc, font) : nullptr;
    SetBkMode(dc, TRANSPARENT);
    int left = box.left + e.px(10), right = box.right - e.px(10);
    int trackWidth = max(1, right - left);
    int value = max(20, min(100, e.draft.petOpacity));
    int thumbX = left + trackWidth * (value - 20) / 80;
    int centerY = box.top + e.px(25);
    DrawSliderBase(dc, e, left, right, centerY);
    DrawSliderActive(dc, e, left, thumbX, centerY);
    DrawThumb(dc, e, thumbX, centerY);
    wchar_t percent[16];
    StringCchPrintfW(percent, ARRAYSIZE(percent), L"%d%%", value);
    SetTextColor(dc, Ink);
    RECT label{left, box.top, right, box.top + e.px(17)};
    DrawTextW(dc, percent, -1, &label, DT_RIGHT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    if (oldFont) SelectObject(dc, oldFont);
}

static void UpdateRangeFromX(HWND h, Editor& e, int x) {
    RECT box{};
    GetClientRect(h, &box);
    int left = e.px(10), right = box.right - e.px(10);
    int width = max(1, right - left);
    int slot = (max(0, min(width, x - left)) * 48 + width / 2) / width;
    auto& rule = e.draft.rules[e.activeRule];
    if (e.rangeDrag == 0) rule.start = slot == 48 ? 0 : slot * 30;
    else rule.end = slot == 48 ? 0 : slot * 30;
    InvalidateRect(h, nullptr, TRUE);
}

static void UpdateOpacityFromX(HWND h, Editor& e, int x) {
    RECT box{};
    GetClientRect(h, &box);
    int left = e.px(10), right = box.right - e.px(10);
    int width = max(1, right - left);
    int offset = max(0, min(width, x - left));
    e.draft.petOpacity = 20 + (offset * 80 + width / 2) / width;
    InvalidateRect(h, nullptr, TRUE);
    InvalidateRect(GetDlgItem(GetParent(h), IDC_PREVIEW), nullptr, FALSE);
}

static LRESULT CALLBACK RangeProc(HWND h, UINT msg, WPARAM wp, LPARAM lp,
                                  UINT_PTR, DWORD_PTR) {
    Editor* e = EditorOf(h);
    if (!e) return DefSubclassProc(h, msg, wp, lp);
    if (msg == WM_LBUTTONDOWN) {
        RECT box{};
        GetClientRect(h, &box);
        int left = e->px(10), right = box.right - e->px(10);
        int width = max(1, right - left);
        const Rule& rule = e->draft.rules[e->activeRule];
        int startX = left + width * RangeStartSlot(rule) / 48;
        int endX = left + width * RangeEndSlot(rule) / 48;
        int x = GET_X_LPARAM(lp);
        e->rangeDrag = abs(x - startX) <= abs(x - endX) ? 0 : 1;
        SetFocus(h);
        SetCapture(h);
        UpdateRangeFromX(h, *e, x);
        return 0;
    }
    if (msg == WM_MOUSEMOVE && e->rangeDrag >= 0 && GetCapture() == h) {
        UpdateRangeFromX(h, *e, GET_X_LPARAM(lp));
        return 0;
    }
    if (msg == WM_LBUTTONUP || msg == WM_CAPTURECHANGED) {
        if (GetCapture() == h) ReleaseCapture();
        e->rangeDrag = -1;
        return 0;
    }
    if (msg == WM_SETCURSOR) {
        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
        return TRUE;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

static LRESULT CALLBACK OpacityProc(HWND h, UINT msg, WPARAM wp, LPARAM lp,
                                    UINT_PTR, DWORD_PTR) {
    Editor* e = EditorOf(h);
    if (!e) return DefSubclassProc(h, msg, wp, lp);
    if (msg == WM_LBUTTONDOWN) {
        e->opacityDrag = true;
        SetFocus(h);
        SetCapture(h);
        UpdateOpacityFromX(h, *e, GET_X_LPARAM(lp));
        return 0;
    }
    if (msg == WM_MOUSEMOVE && e->opacityDrag && GetCapture() == h) {
        UpdateOpacityFromX(h, *e, GET_X_LPARAM(lp));
        return 0;
    }
    if (msg == WM_LBUTTONUP || msg == WM_CAPTURECHANGED) {
        if (GetCapture() == h) ReleaseCapture();
        e->opacityDrag = false;
        return 0;
    }
    if (msg == WM_SETCURSOR) {
        SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
        return TRUE;
    }
    return DefSubclassProc(h, msg, wp, lp);
}

static void ClearPreview(Editor& e) {
    for (auto& bitmap : e.pictures) {
        if (bitmap) DeleteObject(bitmap);
        bitmap = nullptr;
    }
}

static void BaseSkinName(int index, wchar_t* text, size_t length) {
    StringCchCopyW(text, length, SkinNames[index]);
    wchar_t* marker = wcschr(text, L'·');
    if (marker) {
        while (marker > text && marker[-1] == L' ') --marker;
        *marker = 0;
    }
}

static void MakePreview(HWND h, Editor& e) {
    wchar_t combination[96], petName[64], cloudName[64];
    BaseSkinName(e.draft.petSkin, petName, ARRAYSIZE(petName));
    BaseSkinName(e.draft.cloudSkin, cloudName, ARRAYSIZE(cloudName));
    StringCchPrintfW(combination, ARRAYSIZE(combination), L"%s + %s",
                     petName, cloudName);
    SetDlgItemTextW(h,IDC_SKIN_TITLE,combination);
    ClearPreview(e);
    RECT rect{};
    GetClientRect(GetDlgItem(h, IDC_PREVIEW), &rect);
    int side = min(rect.right * 52 / 100, rect.bottom * 75 / 100);
    e.boxes[0] = {side, side};
    e.boxes[1] = {side * 12 / 10, side * 59 / 100};
    for (int i = 0; i < 2; ++i) {
        const wchar_t* file = i ? e.draft.cloudFile : e.draft.petFile;
        int id = i ? ID_PET_OTTER + 2 * e.draft.cloudSkin + 1
                   : ID_PET_OTTER + 2 * e.draft.petSkin;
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
        if (!e.pictures[i] || (i == 1 && (!e.playing || e.previewAlpha <= 0))) continue;
        HGDIOBJ old = SelectObject(dc, e.pictures[i]);
        SIZE box = e.boxes[i];
        int x = left + (i ? side * 58 / 100 : 0);
        int y = top + (i ? 0 : side * 39 / 100);
        alpha.SourceConstantAlpha = i ? (BYTE)e.previewAlpha
                                      : (BYTE)(255 * max(20, min(100, e.draft.petOpacity)) / 100);
        AlphaBlend(item.hDC, x, y, box.cx, box.cy, dc, 0, 0, box.cx, box.cy, alpha);
        SelectObject(dc, old);
    }
    DeleteDC(dc);
}

static void SetMode(HWND h, const Editor& e) {
    bool fixed = e.draft.rules[e.activeRule].fixed;
    EnableWindow(GetDlgItem(h, IDC_INTERVAL), !fixed);
    EnableWindow(GetDlgItem(h, IDC_TIMES), fixed);
    InvalidateRect(GetDlgItem(h, IDC_INTERVAL_MODE), nullptr, TRUE);
    InvalidateRect(GetDlgItem(h, IDC_FIXED_MODE), nullptr, TRUE);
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
    InvalidateRect(GetDlgItem(h, IDC_TIME_RANGE), nullptr, TRUE);
    for (int i = 0; i < 7; ++i) InvalidateRect(GetDlgItem(h, IDC_DAY1 + i), nullptr, TRUE);
    SetMode(h, e);
    InvalidateRect(GetDlgItem(h, IDC_PET_OPACITY), nullptr, TRUE);
}

static void Initialize(HWND h, Editor& e) {
    e.dpi = GetDpiForWindow(h);
    SetWindowTextW(h, L"喝水啦");
    LONG_PTR style = GetWindowLongPtrW(h, GWL_STYLE);
    style &= ~(WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_BORDER | WS_DLGFRAME);
    SetWindowLongPtrW(h, GWL_STYLE, style);
    SetWindowPos(h, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    e.fieldBrush=CreateSolidBrush(Field);
    e.paperBrush=CreateSolidBrush(Paper);
    e.lagoonBrush=CreateSolidBrush(Lagoon);
    e.mintBrush=CreateSolidBrush(Mint);
    e.quietBrush=CreateSolidBrush(Quiet);
    e.githubIcon = LoadInterfaceImage(ID_ICON_GITHUB, &e.githubStream);
    LOGFONTW font{};
    GetObjectW((HFONT)SendMessageW(h,WM_GETFONT,0,0),sizeof(font),&font);
    font.lfHeight = -MulDiv(22,GetDpiForWindow(h),72);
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
    const wchar_t* effects[] = {L"柔和闪烁 · 完整消失",L"快速闪烁 · 完整消失",
                                L"慢速呼吸 · 完整消失",L"关闭动效"};
    for (auto effect : effects) SendDlgItemMessageW(h,IDC_ANIMATION,CB_ADDSTRING,0,(LPARAM)effect);
    SendDlgItemMessageW(h,IDC_ANIMATION,CB_SETCURSEL,e.draft.bubbleEffect,0);
    const wchar_t* speeds[] = {L"快速 · 0.35 秒",L"柔和 · 0.8 秒",L"缓慢 · 1.4 秒"};
    for (auto speed : speeds) SendDlgItemMessageW(h,IDC_ANIMATION_SPEED,CB_ADDSTRING,0,(LPARAM)speed);
    int speed = e.draft.animationMs <= 500 ? 0 : e.draft.animationMs <= 1100 ? 1 : 2;
    SendDlgItemMessageW(h,IDC_ANIMATION_SPEED,CB_SETCURSEL,speed,0);
    const auto& p = e.draft;
    const wchar_t* sizes[] = {L"小巧", L"标准", L"醒目"};
    for (auto s : SkinNames) {
        SendDlgItemMessageW(h, IDC_PET_SKIN, CB_ADDSTRING, 0, (LPARAM)s);
        SendDlgItemMessageW(h, IDC_CLOUD_SKIN, CB_ADDSTRING, 0, (LPARAM)s);
    }
    for (auto s : sizes) SendDlgItemMessageW(h, IDC_PET_SCALE, CB_ADDSTRING, 0, (LPARAM)s);
    SendDlgItemMessageW(h, IDC_PET_SKIN, CB_SETCURSEL, p.petSkin, 0);
    SendDlgItemMessageW(h, IDC_CLOUD_SKIN, CB_SETCURSEL, p.cloudSkin, 0);
    SendDlgItemMessageW(h, IDC_PET_SCALE, CB_SETCURSEL, p.size, 0);
    SendDlgItemMessageW(h, IDC_INTERVAL, EM_SETLIMITTEXT, 4, 0);
    SendDlgItemMessageW(h, IDC_SECONDS, EM_SETLIMITTEXT, 3, 0);
    SendDlgItemMessageW(h, IDC_TIMES, EM_SETLIMITTEXT, 480, 0);
    HFONT controlFont=(HFONT)SendMessageW(h,WM_GETFONT,0,0);
    const int edits[]={IDC_INTERVAL,IDC_TIMES,IDC_SECONDS};
    for(int id:edits) StyleField(GetDlgItem(h,id),controlFont,e);
    const int combos[]={IDC_RULE,IDC_PET_SKIN,IDC_CLOUD_SKIN,IDC_PET_SCALE,
                        IDC_TONE_FIRST,IDC_ANIMATION,IDC_ANIMATION_SPEED};
    for(int id:combos) StyleCombo(GetDlgItem(h,id),controlFont,e);
    SetDlgItemInt(h, IDC_SECONDS, p.seconds, FALSE);
    e.startupOn = StartupEnabled() != FALSE;
    SetWindowSubclass(GetDlgItem(h, IDC_TIME_RANGE), RangeProc, 4, 0);
    SetWindowSubclass(GetDlgItem(h, IDC_PET_OPACITY), OpacityProc, 5, 0);
    SetLayeredWindowAttributes(h, 0, 252, LWA_ALPHA);
    LoadRule(h, e);
    Center(h);
    RoundDialog(h, e);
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
    UINT interval = GetDlgItemInt(h, IDC_INTERVAL, nullptr, FALSE);
    if (interval >= 1 && interval <= 1440) r.interval = interval;
    else if (!r.fixed) return Invalid(h, IDC_INTERVAL, L"提醒间隔可设为 1 至 1440 分钟。");
    wchar_t text[512];
    GetDlgItemTextW(h, IDC_TIMES, text, ARRAYSIZE(text));
    if (!ParseTimes(text, r) && r.fixed)
        return Invalid(h, IDC_TIMES, L"请填写 1 至 32 个时刻，用逗号分隔，例如 09:15，14:30。");
    if (r.fixed) {
        for (int i = 0; i < r.count; ++i) {
            if (!InWindow(r, r.times[i]))
                return Invalid(h, IDC_TIMES, L"每个固定时刻都需落在生效时段内。结束时间是时段的边界，例如 09:00 至 21:00 可提醒到 20:59。");
        }
    }
    if (!r.weekdays) return Invalid(h, IDC_DAY1, L"请至少选择一个提醒日。");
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
    if ((e.startupOn || StartupEnabled()) && !SetStartup(e.startupOn))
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
        if (!e->playing) e->previewAlpha = 255;
        SetDlgItemTextW(h,IDC_PREVIEW_BUTTON,e->playing ? L"结束预览" : L"预览提醒");
        InvalidateRect(GetDlgItem(h,IDC_PREVIEW),nullptr,FALSE);
        return TRUE;
    case PreviewFrame:
        e->previewAlpha = (int)wp;
        if (e->playing) InvalidateRect(GetDlgItem(h,IDC_PREVIEW),nullptr,FALSE);
        return TRUE;
    case WM_SIZE:
        RoundDialog(h, *e);
        return TRUE;
    case WM_LBUTTONDOWN: {
        POINT point{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
        if (point.y < e->px(HeaderDragDip) &&
            ChildWindowFromPointEx(h, point, CWP_SKIPINVISIBLE | CWP_SKIPDISABLED) == h) {
            e->dragCursorStart = point;
            ClientToScreen(h, &e->dragCursorStart);
            RECT window{};
            GetWindowRect(h, &window);
            e->dragWindowStart = {window.left, window.top};
            e->windowDrag = true;
            SetCapture(h);
            SetCursor(LoadCursorW(nullptr, IDC_SIZEALL));
            return TRUE;
        }
        break;
    }
    case WM_MOUSEMOVE:
        if (e->windowDrag && GetCapture() == h) {
            POINT cursor{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
            ClientToScreen(h, &cursor);
            SetWindowPos(h, nullptr,
                         e->dragWindowStart.x + cursor.x - e->dragCursorStart.x,
                         e->dragWindowStart.y + cursor.y - e->dragCursorStart.y,
                         0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
            return TRUE;
        }
        break;
    case WM_LBUTTONUP:
        if (e->windowDrag) {
            e->windowDrag = false;
            if (GetCapture() == h) ReleaseCapture();
            return TRUE;
        }
        break;
    case WM_CAPTURECHANGED:
        e->windowDrag = false;
        return TRUE;
    case WM_SETCURSOR: {
        if ((HWND)wp == h && LOWORD(lp) == HTCLIENT) {
            POINT cursor{};
            GetCursorPos(&cursor);
            ScreenToClient(h, &cursor);
            if (cursor.y < e->px(HeaderDragDip)) {
                SetCursor(LoadCursorW(nullptr, IDC_SIZEALL));
                return TRUE;
            }
        }
        break;
    }
    case WM_DPICHANGED: {
        e->dpi = HIWORD(wp);
        RECT* suggested = reinterpret_cast<RECT*>(lp);
        SetWindowPos(h, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left, suggested->bottom - suggested->top,
                     SWP_NOACTIVATE | SWP_NOZORDER);
        RoundDialog(h, *e);
        return TRUE;
    }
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
            else if (wp == IDC_TIME_RANGE) DrawTimeRange(item, *e);
            else if (wp == IDC_PET_OPACITY) DrawOpacity(item, *e);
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
        delete e->githubIcon;
        e->githubIcon = nullptr;
        if (e->githubStream) e->githubStream->Release();
        e->githubStream = nullptr;
        const int edits[]={IDC_INTERVAL,IDC_TIMES,IDC_SECONDS};
        for (int id : edits)
            RemoveWindowSubclass(GetDlgItem(h,id),EditProc,1);
        const int combos[]={IDC_RULE,IDC_PET_SKIN,IDC_CLOUD_SKIN,IDC_PET_SCALE,
                            IDC_TONE_FIRST,IDC_ANIMATION,IDC_ANIMATION_SPEED};
        for (int id : combos)
            RemoveWindowSubclass(GetDlgItem(h,id),ComboProc,2);
        RemoveWindowSubclass(GetDlgItem(h, IDC_TIME_RANGE), RangeProc, 4);
        RemoveWindowSubclass(GetDlgItem(h, IDC_PET_OPACITY), OpacityProc, 5);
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
        case IDC_PREVIEW_BUTTON: {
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
        case IDC_INTERVAL_MODE:
            e->draft.rules[e->activeRule].fixed = false;
            SetMode(h, *e);
            return TRUE;
        case IDC_FIXED_MODE:
            e->draft.rules[e->activeRule].fixed = true;
            SetMode(h, *e);
            return TRUE;
        case IDC_DAY1: case IDC_DAY1 + 1: case IDC_DAY1 + 2: case IDC_DAY1 + 3:
        case IDC_DAY1 + 4: case IDC_DAY1 + 5: case IDC_DAY7: {
            int bit = 1 << (LOWORD(wp) - IDC_DAY1);
            e->draft.rules[e->activeRule].weekdays ^= bit;
            InvalidateRect((HWND)lp, nullptr, TRUE);
            return TRUE;
        }
        case IDC_STARTUP:
            e->startupOn = !e->startupOn;
            InvalidateRect((HWND)lp, nullptr, TRUE);
            return TRUE;
        case IDC_PET_SKIN:
            if (HIWORD(wp) != CBN_SELCHANGE) return FALSE;
            e->draft.petSkin = (int)SendDlgItemMessageW(h, IDC_PET_SKIN, CB_GETCURSEL, 0, 0);
            e->draft.petFile[0] = 0;
            MakePreview(h, *e);
            return TRUE;
        case IDC_CLOUD_SKIN:
            if (HIWORD(wp) != CBN_SELCHANGE) return FALSE;
            e->draft.cloudSkin = (int)SendDlgItemMessageW(h, IDC_CLOUD_SKIN, CB_GETCURSEL, 0, 0);
            e->draft.cloudFile[0] = 0;
            MakePreview(h, *e);
            return TRUE;
        case IDC_PET_PICK: case IDC_CLOUD_PICK: PickImage(h, *e, LOWORD(wp) == IDC_CLOUD_PICK); return TRUE;
        case IDC_PET_RESET: e->draft.petFile[0] = 0; MakePreview(h, *e); return TRUE;
        case IDC_CLOUD_RESET: e->draft.cloudFile[0] = 0; MakePreview(h, *e); return TRUE;
        case IDOK: if (SaveEditor(h, *e)) EndDialog(h, IDOK); return TRUE;
        case IDC_CLOSE: case IDCANCEL: EndDialog(h, IDCANCEL); return TRUE;
        case IDC_GITHUB:
            ShellExecuteW(h, L"open", GithubUrl, nullptr, nullptr, SW_SHOWNORMAL);
            return TRUE;
        }
    }
    return FALSE;
}

bool EditPreferences(HWND owner, Preferences& prefs) {
    if (dialog) { SetForegroundWindow(dialog); return false; }
    Editor e{prefs};
    Gdiplus::GdiplusStartupInput input;
    if (Gdiplus::GdiplusStartup(&e.gdiplusToken, &input, nullptr) != Gdiplus::Ok)
        return false;
    if (DialogBoxParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), owner, DialogProc, (LPARAM)&e) != IDOK)
    {
        Gdiplus::GdiplusShutdown(e.gdiplusToken);
        return false;
    }
    prefs = e.draft;
    Gdiplus::GdiplusShutdown(e.gdiplusToken);
    return true;
}
