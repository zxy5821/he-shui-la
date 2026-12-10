#pragma once

enum class Tone { Silent, Droplet, Chime, Marimba };

bool StartTone(Tone tone);
void StopTone();
