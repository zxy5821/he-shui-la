#pragma once

enum class Tone { Silent, Droplet, Chime, Marimba, Kalimba, SoftBell, Piano, Bubble, ToneCount };

bool StartTone(Tone tone);
bool PreviewTone(Tone tone);
void StopTone();
