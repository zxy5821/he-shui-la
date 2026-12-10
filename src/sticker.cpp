#include "sticker.h"
#include <wincodec.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;

HBITMAP LoadSticker(const wchar_t* path, int resource, SIZE box) {
    if (box.cx < 1 || box.cy < 1) return nullptr;
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory)))) return nullptr;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICStream> stream;
    HRESULT hr;
    if (path && path[0]) {
        hr = factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder);
    } else {
        HRSRC data = FindResourceW(nullptr, MAKEINTRESOURCEW(resource), RT_RCDATA);
        if (!data) return nullptr;
        BYTE* bytes = static_cast<BYTE*>(LockResource(LoadResource(nullptr, data)));
        if (!bytes || FAILED(factory->CreateStream(&stream)) ||
            FAILED(stream->InitializeFromMemory(bytes, SizeofResource(nullptr, data)))) return nullptr;
        hr = factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder);
    }
    ComPtr<IWICBitmapFrameDecode> frame;
    UINT width = 0, height = 0;
    if (FAILED(hr) || FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&width, &height))) return nullptr;
    if (!width || !height || width > 16384 || height > 16384 || (UINT64)width * height > 32000000) return nullptr;
    int w = box.cx, h = MulDiv((int)height, w, (int)width);
    if (h > box.cy) { h = box.cy; w = MulDiv((int)width, h, (int)height); }
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    ComPtr<IWICFormatConverter> pixels;
    ComPtr<IWICBitmapScaler> scaler;
    if (FAILED(factory->CreateFormatConverter(&pixels)) ||
        FAILED(pixels->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                  nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(factory->CreateBitmapScaler(&scaler)) ||
        FAILED(scaler->Initialize(pixels.Get(), w, h, WICBitmapInterpolationModeFant))) return nullptr;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = box.cx;
    info.bmiHeader.biHeight = -box.cy;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    BYTE* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, (void**)&bits, nullptr, 0);
    if (!bitmap) return nullptr;
    UINT stride = box.cx * 4, bytes = stride * box.cy;
    ZeroMemory(bits, bytes);
    UINT start = (box.cy - h)/2 * stride + (box.cx - w)/2 * 4;
    hr = scaler->CopyPixels(nullptr, stride, bytes - start, bits + start);
    if (SUCCEEDED(hr)) {
        for (UINT i = 3; i < bytes; i += 4)
            if (bits[i]) return bitmap;
    }
    DeleteObject(bitmap);
    return nullptr;
}

bool PaintSticker(HWND window, HBITMAP bitmap, POINT position, SIZE box, BYTE opacity) {
    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc) return false;
    HGDIOBJ old = SelectObject(dc, bitmap);
    BLENDFUNCTION alpha{AC_SRC_OVER, 0, opacity, AC_SRC_ALPHA};
    POINT source{};
    bool ok = UpdateLayeredWindow(window, nullptr, &position, &box, dc, &source, 0, &alpha, ULW_ALPHA) != FALSE;
    SelectObject(dc, old);
    DeleteDC(dc);
    return ok;
}
