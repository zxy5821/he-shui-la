#include "sound.h"
#include <windows.h>
#include <mmsystem.h>
#include <cmath>

namespace {
constexpr unsigned SampleRate = 16000;
constexpr unsigned Frames = SampleRate * 2;
constexpr double Turn = 6.283185307179586;

struct WaveHeader {
    char riff[4];
    DWORD length;
    char wave[4], fmt[4];
    DWORD fmtLength;
    WORD format, channels;
    DWORD rate, bytesPerSecond;
    WORD blockSize, bits;
    char data[4];
    DWORD dataLength;
};
static_assert(sizeof(WaveHeader) == 44, "PCM header");
struct Wave { WaveHeader header; short samples[Frames]; };
Wave* playing;
Wave* previewing;

struct Note { double start, hz, strength; };
constexpr Note motifs[][3] = {
    // Droplet
    {{.04, 780, .8}, {.25, 1050, .53}, {.69, 850, .32}},
    // Chime
    {{.04, 660, .60}, {.31, 990, .49}, {.60, 1320, .35}},
    // Marimba
    {{.04, 392, .85}, {.25, 494, .70}, {.52, 587, .68}},
    // Kalimba
    {{.03, 523, .78}, {.28, 659, .62}, {.56, 784, .52}},
    // Soft bell
    {{.03, 440, .65}, {.32, 554, .52}, {.66, 659, .40}},
    // Piano
    {{.03, 392, .85}, {.24, 523, .72}, {.52, 659, .58}},
    // Bubble
    {{.02, 620, .55}, {.18, 820, .45}, {.38, 1040, .34}},
};

void Synthesize(Wave& out, Tone tone) {
    out.header = {{'R','I','F','F'}, sizeof(Wave)-8, {'W','A','V','E'}, {'f','m','t',' '},
                  16, 1, 1, SampleRate, SampleRate*2, 2, 16, {'d','a','t','a'}, sizeof(out.samples)};
    const Note* notes = motifs[(int)tone - 1];
    for (unsigned i = 0; i < Frames; ++i) {
        double time = double(i)/SampleRate, sample = 0;
        for (int n = 0; n < 3; ++n) {
            double t = time - notes[n].start;
            if (t < 0) continue;
            double phase = Turn * notes[n].hz * t;
            double voice;
            switch (tone) {
            case Tone::Droplet:
                phase -= Turn * 12 * (1-std::exp(-32*t));
                voice = std::sin(phase) * std::exp(-10*t);
                break;
            case Tone::Chime:
                voice = std::sin(phase)*std::exp(-3.8*t) + .22*std::sin(2.76*phase)*std::exp(-7*t);
                break;
            case Tone::Marimba:
                voice = std::sin(phase)*std::exp(-6.8*t) + .32*std::sin(4*phase)*std::exp(-25*t);
                break;
            case Tone::Kalimba:
                voice = std::sin(phase)*std::exp(-5.2*t) + .28*std::sin(3.01*phase)*std::exp(-9*t);
                break;
            case Tone::SoftBell:
                voice = std::sin(phase)*std::exp(-2.2*t) + .18*std::sin(2.01*phase)*std::exp(-4*t)
                        + .07*std::sin(3.01*phase)*std::exp(-5.5*t);
                break;
            case Tone::Piano:
                voice = std::sin(phase)*std::exp(-4.0*t) + .30*std::sin(2*phase)*std::exp(-6*t)
                        + .12*std::sin(3*phase)*std::exp(-9*t);
                break;
            default:
                phase += Turn * 18 * (1-std::exp(-40*t));
                voice = std::sin(phase)*std::exp(-16*t);
                break;
            }
            sample += notes[n].strength * voice * min(1., t*160.);
        }
        double fade = min(1., (Frames-1-i)/(SampleRate*.035));
        out.samples[i] = (short)(sample * fade * 8800.);
    }
}
}

void StopTone() {
    if (playing) {
        PlaySoundW(nullptr, nullptr, 0);
        HeapFree(GetProcessHeap(), 0, playing);
        playing = nullptr;
    }
    if (previewing) {
        PlaySoundW(nullptr, nullptr, 0);
        HeapFree(GetProcessHeap(), 0, previewing);
        previewing = nullptr;
    }
}

bool StartTone(Tone tone) {
    StopTone();
    if (tone == Tone::Silent) return true;
    if (tone < Tone::Droplet || tone >= Tone::ToneCount) return false;
    Wave* wave = static_cast<Wave*>(HeapAlloc(GetProcessHeap(), 0, sizeof(Wave)));
    if (!wave) return false;
    Synthesize(*wave, tone);
    if (!PlaySoundW((LPCWSTR)wave, nullptr, SND_MEMORY | SND_ASYNC | SND_LOOP | SND_NODEFAULT)) {
        HeapFree(GetProcessHeap(), 0, wave);
        return false;
    }
    playing = wave;
    return true;
}

// A single pass of the chosen tone, used by the settings list so a click is audible.
bool PreviewTone(Tone tone) {
    StopTone();
    if (tone == Tone::Silent) return true;
    if (tone < Tone::Droplet || tone >= Tone::ToneCount) return false;
    Wave* wave = static_cast<Wave*>(HeapAlloc(GetProcessHeap(), 0, sizeof(Wave)));
    if (!wave) return false;
    Synthesize(*wave, tone);
    if (!PlaySoundW((LPCWSTR)wave, nullptr, SND_MEMORY | SND_ASYNC | SND_NODEFAULT)) {
        HeapFree(GetProcessHeap(), 0, wave);
        return false;
    }
    previewing = wave;
    return true;
}
