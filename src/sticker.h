#pragma once
#include <windows.h>

// Supply either a file path or an embedded PNG resource ID. The decoder and
// its source stream are released before returning. The caller owns the DIB.
HBITMAP LoadSticker(const wchar_t* path, int resource, SIZE box);
bool PaintSticker(HWND window, HBITMAP bitmap, POINT position, SIZE box, BYTE opacity = 255);
