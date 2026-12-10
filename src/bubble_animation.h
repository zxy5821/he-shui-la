#pragma once
#include <windows.h>

namespace bubble_animation {

struct Frame {
    BYTE alpha;
    bool visible;
};

inline double Ease(double value) {
    if (value < 0.0) value = 0.0;
    if (value > 1.0) value = 1.0;
    return value * value * (3.0 - 2.0 * value);
}

inline Frame At(ULONGLONG elapsed, int effect, int animationMs) {
    if (effect == 3) return {255, true};
    ULONGLONG fade = (ULONGLONG)(animationMs < 200 ? 200 : animationMs > 3000 ? 3000 : animationMs);
    ULONGLONG fadeIn = effect == 1 ? (fade < 420 ? fade : 420) : fade;
    ULONGLONG fadeOut = fadeIn;
    ULONGLONG visible = effect == 1 ? 520 : effect == 2 ? 2600 : 1500;
    ULONGLONG hidden = effect == 1 ? 160 : effect == 2 ? 420 : 260;
    ULONGLONG cycle = fadeIn + visible + fadeOut + hidden;
    ULONGLONG phase = elapsed % cycle;
    if (phase < fadeIn)
        return {(BYTE)(255.0 * Ease((double)phase / (double)fadeIn)), true};
    if (phase < fadeIn + visible) return {255, true};
    if (phase < fadeIn + visible + fadeOut) {
        double progress = (double)(phase - fadeIn - visible) / (double)fadeOut;
        BYTE alpha = (BYTE)(255.0 * (1.0 - Ease(progress)));
        return {alpha, alpha > 0};
    }
    return {0, false};
}

}
