#include "../src/resource.h"
#include "../src/sticker.h"
#include <cassert>
#include <cstdio>
#include <vector>

int wmain() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    HBITMAP github = LoadSticker(nullptr, ID_ICON_GITHUB, {32, 32});
    assert(github);
    BITMAP bitmap{};
    assert(GetObjectW(github, sizeof(bitmap), &bitmap) == sizeof(bitmap));
    assert(bitmap.bmWidth == 32 && (bitmap.bmHeight == 32 || bitmap.bmHeight == -32));
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = 32;
    info.bmiHeader.biHeight = -32;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    std::vector<BYTE> pixels(32 * 32 * 4);
    HDC dc = GetDC(nullptr);
    assert(GetDIBits(dc, github, 0, 32, pixels.data(), &info, DIB_RGB_COLORS) == 32);
    ReleaseDC(nullptr, dc);
    int visible = 0;
    for (size_t i = 3; i < pixels.size(); i += 4)
        if (pixels[i] > 0) ++visible;
    assert(visible > 400);
    if (github) DeleteObject(github);
    CoUninitialize();
    puts("Embedded GitHub icon decodes successfully.");
}
