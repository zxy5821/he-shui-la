#define NOMINMAX
#include "sticker.h"
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace {

constexpr UINT MaxFrames = 300;
constexpr UINT MaxSide = 16384;
constexpr UINT64 MaxPixels = 32000000;
constexpr ULONGLONG DefaultDelayMs = 100;

HRESULT ReadMetadataUInt(IWICMetadataQueryReader* reader, const wchar_t* name, UINT& value) {
    if (!reader) return E_POINTER;
    PROPVARIANT property{};
    HRESULT result = reader->GetMetadataByName(name, &property);
    if (FAILED(result)) return result;
    switch (property.vt) {
    case VT_UI1: value = property.bVal; break;
    case VT_UI2: value = property.uiVal; break;
    case VT_UI4: value = property.ulVal; break;
    case VT_I2: value = property.iVal < 0 ? 0 : (UINT)property.iVal; break;
    case VT_I4: value = property.lVal < 0 ? 0 : (UINT)property.lVal; break;
    default: result = E_FAIL; break;
    }
    PropVariantClear(&property);
    return result;
}

void ClearRect(std::vector<BYTE>& canvas, UINT canvasWidth, UINT canvasHeight,
               UINT left, UINT top, UINT width, UINT height) {
    if (left >= canvasWidth || top >= canvasHeight) return;
    UINT right = std::min(canvasWidth, left + width);
    UINT bottom = std::min(canvasHeight, top + height);
    for (UINT y = top; y < bottom; ++y) {
        size_t offset = ((size_t)y * canvasWidth + left) * 4;
        ZeroMemory(canvas.data() + offset, (size_t)(right - left) * 4);
    }
}

void BlendFrame(std::vector<BYTE>& canvas, UINT canvasWidth, UINT canvasHeight,
                const std::vector<BYTE>& frame, UINT frameWidth, UINT frameHeight,
                UINT left, UINT top) {
    if (left >= canvasWidth || top >= canvasHeight) return;
    UINT width = std::min(frameWidth, canvasWidth - left);
    UINT height = std::min(frameHeight, canvasHeight - top);
    for (UINT y = 0; y < height; ++y) {
        const BYTE* source = frame.data() + (size_t)y * frameWidth * 4;
        BYTE* target = canvas.data() + ((size_t)(top + y) * canvasWidth + left) * 4;
        for (UINT x = 0; x < width; ++x) {
            UINT alpha = source[x * 4 + 3];
            if (alpha == 255) {
                target[x * 4 + 0] = source[x * 4 + 0];
                target[x * 4 + 1] = source[x * 4 + 1];
                target[x * 4 + 2] = source[x * 4 + 2];
                target[x * 4 + 3] = 255;
            } else if (alpha) {
                UINT inverse = 255 - alpha;
                target[x * 4 + 0] = (BYTE)std::min(255u, source[x * 4 + 0] + (target[x * 4 + 0] * inverse + 127) / 255);
                target[x * 4 + 1] = (BYTE)std::min(255u, source[x * 4 + 1] + (target[x * 4 + 1] * inverse + 127) / 255);
                target[x * 4 + 2] = (BYTE)std::min(255u, source[x * 4 + 2] + (target[x * 4 + 2] * inverse + 127) / 255);
                target[x * 4 + 3] = (BYTE)std::min(255u, alpha + (target[x * 4 + 3] * inverse + 127) / 255);
            }
        }
    }
}

bool ScaleBitmap(IWICImagingFactory* factory, IWICBitmapSource* source, SIZE box,
                 HBITMAP* output, bool allowEmpty = false) {
    if (!factory || !source || !output || box.cx < 1 || box.cy < 1) return false;
    UINT width = 0, height = 0;
    if (FAILED(source->GetSize(&width, &height)) || !width || !height) return false;
    if (width > MaxSide || height > MaxSide || (UINT64)width * height > MaxPixels) return false;
    int w = box.cx, h = MulDiv((int)height, w, (int)width);
    if (h > box.cy) { h = box.cy; w = MulDiv((int)width, h, (int)height); }
    if (w < 1) w = 1;
    if (h < 1) h = 1;
    ComPtr<IWICFormatConverter> pixels;
    ComPtr<IWICBitmapScaler> scaler;
    if (FAILED(factory->CreateFormatConverter(&pixels)) ||
        FAILED(pixels->Initialize(source, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                  nullptr, 0, WICBitmapPaletteTypeCustom)) ||
        FAILED(factory->CreateBitmapScaler(&scaler)) ||
        FAILED(scaler->Initialize(pixels.Get(), w, h, WICBitmapInterpolationModeFant))) return false;
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = box.cx;
    info.bmiHeader.biHeight = -box.cy;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;
    BYTE* bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, (void**)&bits, nullptr, 0);
    if (!bitmap) return false;
    UINT stride = box.cx * 4, bytes = stride * box.cy;
    ZeroMemory(bits, bytes);
    UINT start = (box.cy - h) / 2 * stride + (box.cx - w) / 2 * 4;
    HRESULT result = scaler->CopyPixels(nullptr, stride, bytes - start, bits + start);
    if (SUCCEEDED(result)) {
        for (UINT i = 3; i < bytes; i += 4) {
            if (bits[i]) {
                *output = bitmap;
                return true;
            }
        }
        if (allowEmpty) {
            *output = bitmap;
            return true;
        }
    }
    DeleteObject(bitmap);
    return false;
}

bool LoadGif(IWICImagingFactory* factory, IWICBitmapDecoder* decoder, SIZE box, StickerAnimation& out) {
    UINT frameCount = 0;
    if (FAILED(decoder->GetFrameCount(&frameCount)) || !frameCount || frameCount > MaxFrames) return false;

    UINT canvasWidth = 0, canvasHeight = 0;
    ComPtr<IWICMetadataQueryReader> decoderReader;
    if (SUCCEEDED(decoder->GetMetadataQueryReader(&decoderReader)) && decoderReader) {
        ReadMetadataUInt(decoderReader.Get(), L"/logscrdesc/Width", canvasWidth);
        ReadMetadataUInt(decoderReader.Get(), L"/logscrdesc/Height", canvasHeight);
    }
    if (!canvasWidth || !canvasHeight) {
        ComPtr<IWICBitmapFrameDecode> first;
        if (FAILED(decoder->GetFrame(0, &first))) return false;
        if (FAILED(first->GetSize(&canvasWidth, &canvasHeight))) return false;
    }
    if (!canvasWidth || !canvasHeight || canvasWidth > MaxSide || canvasHeight > MaxSide ||
        (UINT64)canvasWidth * canvasHeight > MaxPixels) return false;

    std::vector<BYTE> canvas((size_t)canvasWidth * canvasHeight * 4, 0);
    std::vector<BYTE> savedCanvas;
    UINT previousLeft = 0, previousTop = 0, previousWidth = 0, previousHeight = 0;
    UINT previousDisposal = 0;
    bool anyVisible = false;

    for (UINT index = 0; index < frameCount; ++index) {
        ComPtr<IWICBitmapFrameDecode> frame;
        if (FAILED(decoder->GetFrame(index, &frame))) return false;
        UINT frameWidth = 0, frameHeight = 0;
        if (FAILED(frame->GetSize(&frameWidth, &frameHeight)) || !frameWidth || !frameHeight) return false;
        if (frameWidth > MaxSide || frameHeight > MaxSide ||
            (UINT64)frameWidth * frameHeight > MaxPixels) return false;

        UINT left = 0, top = 0, delay = 10, disposal = 0;
        ComPtr<IWICMetadataQueryReader> reader;
        if (SUCCEEDED(frame->GetMetadataQueryReader(&reader)) && reader) {
            ReadMetadataUInt(reader.Get(), L"/imgdesc/Left", left);
            ReadMetadataUInt(reader.Get(), L"/imgdesc/Top", top);
            ReadMetadataUInt(reader.Get(), L"/grctlext/Delay", delay);
            ReadMetadataUInt(reader.Get(), L"/grctlext/Disposal", disposal);
        }
        if (index > 0) {
            if (previousDisposal == 2) {
                ClearRect(canvas, canvasWidth, canvasHeight, previousLeft, previousTop, previousWidth, previousHeight);
            } else if (previousDisposal == 3 && !savedCanvas.empty()) {
                canvas = savedCanvas;
            }
        }
        if (disposal == 3) savedCanvas = canvas;

        ComPtr<IWICFormatConverter> converter;
        if (FAILED(factory->CreateFormatConverter(&converter)) ||
            FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                                         WICBitmapDitherTypeNone, nullptr, 0,
                                         WICBitmapPaletteTypeCustom))) return false;
        std::vector<BYTE> pixels((size_t)frameWidth * frameHeight * 4);
        if (FAILED(converter->CopyPixels(nullptr, frameWidth * 4, (UINT)pixels.size(), pixels.data())))
            return false;
        BlendFrame(canvas, canvasWidth, canvasHeight, pixels, frameWidth, frameHeight, left, top);

        ComPtr<IWICBitmap> snapshot;
        if (FAILED(factory->CreateBitmapFromMemory(canvasWidth, canvasHeight,
                                                   GUID_WICPixelFormat32bppPBGRA,
                                                   canvasWidth * 4, (UINT)canvas.size(),
                                                   canvas.data(), &snapshot))) return false;
        HBITMAP bitmap = nullptr;
        if (!ScaleBitmap(factory, snapshot.Get(), box, &bitmap, true)) return false;
        out.frames.push_back(bitmap);
        UINT delayMs = delay * 10;
        if (delayMs < 20) delayMs = (UINT)DefaultDelayMs;
        if (delayMs > 10000) delayMs = 10000;
        out.delays.push_back(delayMs);
        bool frameVisible = false;
        for (size_t pixel = 3; pixel < canvas.size(); pixel += 4) {
            if (canvas[pixel]) { frameVisible = true; break; }
        }
        anyVisible = anyVisible || frameVisible;

        previousLeft = left;
        previousTop = top;
        previousWidth = frameWidth;
        previousHeight = frameHeight;
        previousDisposal = disposal;
    }
    out.box = box;
    return anyVisible && !out.frames.empty();
}

bool OpenDecoder(IWICImagingFactory* factory, const wchar_t* path, int resource,
                 ComPtr<IWICBitmapDecoder>& decoder, ComPtr<IWICStream>& stream) {
    if (path && path[0]) {
        return SUCCEEDED(factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ,
                                                            WICDecodeMetadataCacheOnDemand, &decoder));
    }
    HRSRC data = FindResourceW(nullptr, MAKEINTRESOURCEW(resource), RT_RCDATA);
    if (!data) return false;
    BYTE* bytes = static_cast<BYTE*>(LockResource(LoadResource(nullptr, data)));
    if (!bytes || FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(bytes, SizeofResource(nullptr, data)))) return false;
    return SUCCEEDED(factory->CreateDecoderFromStream(stream.Get(), nullptr,
                                                       WICDecodeMetadataCacheOnDemand, &decoder));
}

} // namespace

StickerAnimation::StickerAnimation(StickerAnimation&& other) noexcept
    : frames(std::move(other.frames)), delays(std::move(other.delays)), box(other.box) {
    other.frames.clear();
    other.delays.clear();
}

StickerAnimation& StickerAnimation::operator=(StickerAnimation&& other) noexcept {
    if (this != &other) {
        Clear();
        frames = std::move(other.frames);
        delays = std::move(other.delays);
        box = other.box;
        other.frames.clear();
        other.delays.clear();
    }
    return *this;
}

StickerAnimation::~StickerAnimation() { Clear(); }

void StickerAnimation::Clear() {
    for (HBITMAP bitmap : frames) {
        if (bitmap) DeleteObject(bitmap);
    }
    frames.clear();
    delays.clear();
    box = {};
}

size_t StickerAnimation::FrameAt(ULONGLONG elapsedMs) const {
    if (frames.size() <= 1) return 0;
    ULONGLONG total = 0;
    for (UINT delay : delays) total += delay ? delay : DefaultDelayMs;
    if (!total) return 0;
    ULONGLONG phase = elapsedMs % total;
    for (size_t i = 0; i < delays.size(); ++i) {
        ULONGLONG delay = delays[i] ? delays[i] : DefaultDelayMs;
        if (phase < delay) return i;
        phase -= delay;
    }
    return frames.size() - 1;
}

HBITMAP StickerAnimation::TakeFirst() {
    if (frames.empty()) return nullptr;
    HBITMAP first = frames[0];
    for (size_t i = 1; i < frames.size(); ++i) {
        if (frames[i]) DeleteObject(frames[i]);
    }
    frames.clear();
    delays.clear();
    return first;
}

bool LoadStickerAnimation(const wchar_t* path, int resource, SIZE box, StickerAnimation& out) {
    out.Clear();
    if (box.cx < 1 || box.cy < 1) return false;
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory)))) return false;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICStream> stream;
    if (!OpenDecoder(factory.Get(), path, resource, decoder, stream)) return false;

    GUID container{};
    bool gif = SUCCEEDED(decoder->GetContainerFormat(&container)) &&
               IsEqualGUID(container, GUID_ContainerFormatGif);
    if (gif) {
        if (LoadGif(factory.Get(), decoder.Get(), box, out)) return true;
        out.Clear();
    }

    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return false;
    HBITMAP bitmap = nullptr;
    if (!ScaleBitmap(factory.Get(), frame.Get(), box, &bitmap)) return false;
    out.frames.push_back(bitmap);
    out.delays.push_back(0);
    out.box = box;
    return true;
}

HBITMAP LoadSticker(const wchar_t* path, int resource, SIZE box) {
    StickerAnimation animation;
    if (!LoadStickerAnimation(path, resource, box, animation)) return nullptr;
    return animation.TakeFirst();
}

bool PaintSticker(HWND window, HBITMAP bitmap, POINT position, SIZE box, BYTE opacity) {
    if (!bitmap) return false;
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
