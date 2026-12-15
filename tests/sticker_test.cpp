#include "../src/resource.h"
#include "../src/sticker.h"
#include <cassert>
#include <cstdio>
#include <vector>

static std::vector<BYTE> Pixels(HBITMAP bitmap, int width, int height) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = width;
    info.bmiHeader.biHeight = -height;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    std::vector<BYTE> pixels((size_t)width * height * 4);
    HDC dc = GetDC(nullptr);
    assert(GetDIBits(dc, bitmap, 0, height, pixels.data(), &info, DIB_RGB_COLORS) == (int)height);
    ReleaseDC(nullptr, dc);
    return pixels;
}

static void CheckAnimation(const wchar_t* label, int resource, UINT frames) {
    StickerAnimation animation;
    assert(LoadStickerAnimation(nullptr, resource, {160, 160}, animation));
    assert(animation.frames.size() == frames);
    assert(animation.delays.size() == frames);
    assert(animation.box.cx == 160 && animation.box.cy == 160);
    unsigned long long changed = 0;
    std::vector<BYTE> first;
    for (size_t i = 0; i < animation.frames.size(); ++i) {
        BITMAP bitmap{};
        assert(GetObjectW(animation.frames[i], sizeof(bitmap), &bitmap) == sizeof(bitmap));
        assert(bitmap.bmWidth == 160 && (bitmap.bmHeight == 160 || bitmap.bmHeight == -160));
        assert(animation.delays[i] >= 20 && animation.delays[i] <= 10000);
        std::vector<BYTE> pixels = Pixels(animation.frames[i], 160, 160);
        size_t visible = 0;
        for (size_t p = 3; p < pixels.size(); p += 4) if (pixels[p]) ++visible;
        assert(visible > 300);
        if (i == 0) first = std::move(pixels);
        else {
            for (size_t p = 0; p < pixels.size(); ++p)
                if (pixels[p] != first[p]) ++changed;
        }
    }
    assert(changed > 1000);
    assert(animation.FrameAt(0) == 0);
    assert(animation.FrameAt(animation.delays[0]) == 1);
    ULONGLONG total = 0;
    for (UINT delay : animation.delays) total += delay;
    assert(animation.FrameAt(total) == 0);
    wprintf(L"%ls GIF decoded: %u frames, loop %llu ms.\n", label, frames, total);
}

int wmain() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    HBITMAP github = LoadSticker(nullptr, ID_ICON_GITHUB, {32, 32});
    assert(github);
    BITMAP bitmap{};
    assert(GetObjectW(github, sizeof(bitmap), &bitmap) == sizeof(bitmap));
    assert(bitmap.bmWidth == 32 && (bitmap.bmHeight == 32 || bitmap.bmHeight == -32));
    std::vector<BYTE> pixels = Pixels(github, 32, 32);
    int visible = 0;
    for (size_t i = 3; i < pixels.size(); i += 4)
        if (pixels[i] > 0) ++visible;
    assert(visible > 400);
    if (github) DeleteObject(github);

    CheckAnimation(L"Lemon pet", ID_PET_LEMON, 8);
    CheckAnimation(L"Lemon cloud", ID_CLOUD_LEMON, 8);
    CheckAnimation(L"Strawberry pet", ID_PET_STRAWBERRY, 8);
    CheckAnimation(L"Strawberry cloud", ID_CLOUD_STRAWBERRY, 8);
    CheckAnimation(L"Matcha pet", ID_PET_MATCHA, 8);
    CheckAnimation(L"Matcha cloud", ID_CLOUD_MATCHA, 8);
    CheckAnimation(L"Cow cat pet", ID_PET_COWCAT, 8);
    CheckAnimation(L"Cow cat cloud", ID_CLOUD_COWCAT, 8);
    CheckAnimation(L"Orange cat pet", ID_PET_ORANGECAT, 8);
    CheckAnimation(L"Orange cat cloud", ID_CLOUD_ORANGECAT, 8);
    CheckAnimation(L"Ragdoll pet", ID_PET_RAGDOLL, 8);
    CheckAnimation(L"Ragdoll cloud", ID_CLOUD_RAGDOLL, 8);
    CoUninitialize();
    puts("Embedded PNG and animated GIF resources decode successfully.");
    return 0;
}
