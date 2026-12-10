#pragma once
#include <windows.h>

// The desktop window owns the single reminder clock and audio device.
// The settings dialog supplies a temporary display surface when previewing.
constexpr UINT BeginPreview = WM_APP + 10; // wp: seconds, lp: Tone
constexpr UINT EndPreview = WM_APP + 11;
constexpr UINT PreviewVisible = WM_APP + 12; // wp: whether the cloud is showing
constexpr UINT PreviewFrame = WM_APP + 13; // wp: opacity, lp: whether the cloud is visible
