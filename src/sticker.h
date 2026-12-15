#pragma once
#include <windows.h>
#include <vector>

// A decoded sticker: one or more frames already scaled into the same box.
// GIF sources are composited frame by frame, including disposal handling.
struct StickerAnimation {
    std::vector<HBITMAP> frames;
    std::vector<UINT> delays; // Per-frame display time in milliseconds.
    SIZE box{};

    StickerAnimation() = default;
    StickerAnimation(const StickerAnimation&) = delete;
    StickerAnimation& operator=(const StickerAnimation&) = delete;
    StickerAnimation(StickerAnimation&& other) noexcept;
    StickerAnimation& operator=(StickerAnimation&& other) noexcept;
    ~StickerAnimation();

    void Clear();
    bool Empty() const { return frames.empty() || !frames[0]; }
    bool Animated() const { return frames.size() > 1; }
    size_t FrameAt(ULONGLONG elapsedMs) const;
    HBITMAP TakeFirst();
};

// Supply either a file path or an embedded resource ID. Loads the first frame
// for still images. The caller owns the returned DIB.
HBITMAP LoadSticker(const wchar_t* path, int resource, SIZE box);

// Loads every frame of a GIF into a ready-to-paint animation. Still images and
// single-frame GIFs yield one frame with a zero delay.
bool LoadStickerAnimation(const wchar_t* path, int resource, SIZE box, StickerAnimation& out);

bool PaintSticker(HWND window, HBITMAP bitmap, POINT position, SIZE box, BYTE opacity = 255);
