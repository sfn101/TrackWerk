// 808 BASS: ChooChooTracker's "Fatty" 808 bass voice (upstream/, MIT, commit in upstream/COMMIT), as a TrackWerk
// folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// A tuned trap / hip-hop 808: one oscillator (sine, triangle, saw, square), an optional sub an octave down, a tanh
// drive normalised to unity, and a pitch glide that follows `hz` (TrackWerk's GLD and slides move hz; Glide smooths
// every move, as Fatty's per-row glide does). Fatty's own filter and ADSR are its tracker's shared post stage, the
// instrument's filter and envelope here, so the voice holds while the note does (not struck).
//   macro A  Drive      clean sine to grinding 808; centre = as stored
//   macro B  Sub level  the octave-down sub's level (with Sub wave Off it does nothing)
//   macro C  Glide      the glide time; centre = as stored
// Band-limited where Fatty is raw: triangle, saw and square come from Plaits' oscillator (vendor/mutable), the sine
// from Plaits' sine table; Fatty's phase-accumulator shapes alias high up.
#pragma once
#include <cmath>
#include <new>
#include "studio/folder_synth.h"
#include "plaits/dsp/oscillator/oscillator.h"
#include "plaits/dsp/oscillator/sine_oscillator.h"

namespace tw_synth_bass_808 {

enum K { kWave, kSubWave, kSubLevel, kDrive, kGlide, kCount };
inline constexpr int kShown = kCount;
inline constexpr int kPresets = 10;

inline float unit(int byte) { return byte < 0 ? 0.f : byte > 255 ? 1.f : byte / 255.f; }
// A knob moved by its macro: the macro's centre leaves the knob as stored, its ends move it by half the range.
inline float mix(int byte, float macro) {
    const float v = byte / 255.f + (macro - 0.5f);
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}
inline int choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }

// One oscillator of Fatty's four shapes: 0 sine, 1 triangle, 2 saw, 3 square, each about -1..1.
class Osc {
public:
    void reset() { osc_.Init(); primed_ = false; phase_ = 0.f; }
    void render(int shape, float f, float* out, int n) {
        if (shape == 0) {
            for (int i = 0; i < n; ++i) {
                phase_ += f;
                if (phase_ >= 1.f) phase_ -= 1.f;
                out[i] = plaits::Sine(phase_);
            }
            return;
        }
        if (!primed_) {   // Plaits' oscillator starts at 0.001 and sweeps to the first frequency: start it there
            float one;
            primed_ = true;
            run(shape, f, &one, 1);
        }
        run(shape, f, out, n);
    }

private:
    void run(int shape, float f, float* out, int n) {
        switch (shape) {
            case 1: osc_.Render<plaits::OSCILLATOR_SHAPE_TRIANGLE>(f, 0.5f, out, n); break;
            case 2: osc_.Render<plaits::OSCILLATOR_SHAPE_SAW>(f, 0.5f, out, n); break;
            default: osc_.Render<plaits::OSCILLATOR_SHAPE_SQUARE>(f, 0.5f, out, n); break;
        }
    }
    plaits::Oscillator osc_;
    float phase_ = 0.f;
    bool primed_ = false;
};

class Voice final : public studio::FolderVoice {
public:
    void start(float hz) override {
        main_.reset();
        sub_.reset();
        glide_ = target(hz);
        // Fatty's de-click: a ramp from silence over 3/4 of the note's period (2..12 ms).
        float ramp = 0.75f / hz_clamp(hz);
        ramp = ramp < 0.002f ? 0.002f : ramp > 0.012f ? 0.012f : ramp;
        rampLen_ = rampLeft_ = static_cast<int>(48000.f * ramp);
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        const int wave = choice(k[kWave], 4), subWave = choice(k[kSubWave], 5);
        const float subLevel = mix(k[kSubLevel], b);
        const float drive = 1.f + mix(k[kDrive], a) * 5.5f;   // Fatty: 1 + byte/255 * 5.5
        const float norm = 1.f / std::tanh(drive);
        // Fatty's glide: off at 0, else a one-pole of 5 ms .. 1.05 s (log), per sample; here per block of 24.
        const float g = mix(k[kGlide], c);
        const float to = target(hz);
        float step = 1.f;
        if (g > 0.f) step = 1.f - std::exp(-24.f / (48000.f * 0.005f * std::pow(1.05f / 0.005f, g)));
        float m[24], s[24];
        for (int done = 0; done < frames;) {
            const int n = frames - done < 24 ? frames - done : 24;
            glide_ += (to - glide_) * step;
            const float f = std::exp2(glide_) / 48000.f;
            main_.render(wave, f, m, n);
            if (subWave) sub_.render(subWave - 1, f * 0.5f, s, n);
            for (int i = 0; i < n; ++i) {
                float x = m[i];
                if (subWave) x += s[i] * subLevel;
                x = std::tanh(x * drive) * norm * 0.70f;   // Fatty's drive and its 0.70 calibration
                if (rampLeft_) x *= static_cast<float>(rampLen_ - --rampLeft_) / rampLen_;
                out[done + i] = x;
            }
            done += n;
        }
    }

private:
    static float hz_clamp(float hz) { return hz >= 8.f ? (hz <= 12000.f ? hz : 12000.f) : 8.f; }   // also NaN
    static float target(float hz) { return std::log2(hz_clamp(hz)); }
    Osc main_, sub_;
    float glide_ = 8.f;   // log2 Hz
    int rampLen_ = 1, rampLeft_ = 0;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    static const char* const kWaves[] = {"Sine", "Triangle", "Saw", "Square"};
    static const char* const kSubs[] = {"Off", "Sine", "Triangle", "Saw", "Square"};
    static const studio::FolderControl kControls[kCount] = {
        {"Wave", "Oscillator", "", 0, 4, kWaves},
        {"Sub wave", "Sub", "", 0, 5, kSubs},
        {"Sub level", "Sub", "%", 0},
        {"Drive", "Drive", "%", 24},         // Fatty's default: light saturation
        {"Glide", "Glide", "", 0},           // 0 = off; 5 ms .. 1.05 s
    };
    //  wave sub: choice bytes (n*256+128)/N
    constexpr int S = 32, T = 96, W = 160, Q = 224;           // Wave: sine, triangle, saw, square
    constexpr int OFF = 25, SS = 77, ST = 128, SW = 179;      // Sub: off, sine, triangle, saw
    static const int kValues[kPresets][kCount] = {
        {S, OFF, 0, 24, 0},       // Clean 808
        {S, OFF, 0, 110, 0},      // Warm 808
        {S, OFF, 0, 200, 0},      // Grit 808
        {S, OFF, 0, 255, 0},      // Distorted 808
        {S, OFF, 0, 90, 150},     // Slide 808
        {S, OFF, 0, 60, 215},     // Long Glide
        {S, SS, 150, 60, 0},      // Sub Stack
        {T, ST, 110, 80, 0},      // Triangle 808
        {W, SS, 160, 120, 0},     // Saw Growl
        {Q, SW, 90, 140, 90},     // Square Buzz
    };
    static const studio::FolderPreset kPresetTable[kPresets] = {
        {"Clean 808", {128, 128, 128}, kValues[0]},   {"Warm 808", {128, 128, 128}, kValues[1]},
        {"Grit 808", {128, 128, 128}, kValues[2]},    {"Distorted 808", {128, 128, 128}, kValues[3]},
        {"Slide 808", {128, 128, 128}, kValues[4]},   {"Long Glide", {128, 128, 128}, kValues[5]},
        {"Sub Stack", {128, 128, 128}, kValues[6]},   {"Triangle 808", {128, 128, 128}, kValues[7]},
        {"Saw Growl", {128, 128, 128}, kValues[8]},   {"Square Buzz", {128, 128, 128}, kValues[9]},
    };
    static const studio::FolderSynthInfo i = {
        "808 BASS", {"Drive", "Sub level", "Glide"}, 3, kControls, kCount, kShown, kPresetTable, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
    };
    return i;
}

}  // namespace tw_synth_bass_808
