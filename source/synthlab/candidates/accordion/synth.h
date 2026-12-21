// ACCORDION / HARMONICA: free reeds through a formant body. Our own code, GPL-3.0-or-later.
//
// Up to five reeds per note, as an accordion's registers stack them: a low reed (16', an octave down), the
// middle reed (8'), a musette pair (two more 8' reeds, one sharp and one flat, beating against the middle one:
// the "wet" French tuning) and a high reed (4', an octave up). Each reed is a band-limited pulse (Plaits'
// Oscillator, vendor/mutable), narrower and brighter as Tone rises. The reeds sound through a body: three
// fixed resonances (stmlib's Svf) for an accordion's reed blocks, a bandoneon's darker box, a harmonica's
// cupped hands or a melodica, with a little breath noise. Held: the bellows are the instrument's envelope,
// and a reed stops as soon as its air does, so the instrument's release is the right one (no ownsRelease).
//   macro A  Musette  the pair's detune (dry to wet); centre = as stored
//   macro B  Tone     reed brightness
//   macro C  Body     dry reeds against the body's resonances
#pragma once
#include <cmath>
#include <cstdint>
#include <new>
#include "studio/folder_synth.h"
#include "plaits/dsp/oscillator/oscillator.h"
#include "stmlib/dsp/filter.h"

namespace tw_synth_accordion {

enum K { kLow, kMiddle, kMusette, kHigh, kDetune, kTone, kBody, kBodyAmount, kAir, kCount };
inline constexpr int kPresets = 12;
enum Reed { kLowReed, kMidReed, kSharpReed, kFlatReed, kHighReed, kReeds };

inline float mix(int byte, float macro) {
    const float v = byte / 255.f + (macro - 0.5f);
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}
inline int choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }

struct Formant { float hz, q, gain; };
// Accordion, Bandoneon, Harmonica, Melodica: three resonances each, by ear from the instruments' spectra.
inline constexpr Formant kBodies[4][3] = {
    {{700.f, 2.0f, 1.0f}, {1500.f, 2.5f, 0.8f}, {3100.f, 3.0f, 0.5f}},
    {{450.f, 1.8f, 1.0f}, {1150.f, 2.2f, 0.7f}, {2400.f, 2.5f, 0.4f}},
    {{950.f, 3.0f, 1.0f}, {1900.f, 4.0f, 0.9f}, {3600.f, 4.0f, 0.6f}},
    {{1200.f, 2.0f, 1.0f}, {2600.f, 3.0f, 0.6f}, {4500.f, 3.0f, 0.3f}},
};

class Voice final : public studio::FolderVoice {
public:
    void start(float) override { started_ = false; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        float f = (hz > 1.f ? hz : 1.f) / 48000.f;
        if (!(f < 0.2f)) f = 0.2f;   // the high reed doubles it; also NaN
        const float cents = mix(k[kDetune], a) * 40.f;
        const float up = std::exp2(cents / 1200.f);
        const float freq[kReeds] = {f * 0.5f, f, f * up, f / up, f * 2.f};
        const float lowL = k[kLow] / 255.f, midL = k[kMiddle] / 255.f, musL = k[kMusette] / 255.f;
        const float level[kReeds] = {lowL, midL, musL, musL, k[kHigh] / 255.f};
        const float total = lowL + midL + 2.f * musL + level[kHighReed];
        const float gain = 0.5f / (0.4f + 0.6f * (total > 1.f ? total : 1.f));
        const float tone = mix(k[kTone], b);
        const float pw = 0.42f - 0.3f * tone;
        float lp = 6.2832f * f * (2.f + 30.f * tone);   // reed brightness: 2 .. 32 harmonics, one pole
        if (lp > 1.f) lp = 1.f;
        const float bodyTo = mix(k[kBodyAmount], c), air = k[kAir] / 255.f * 0.08f;
        const Formant* body = kBodies[choice(k[kBody], 4)];
        for (int i = 0; i < 3; ++i) svf_[i].set_f_q<stmlib::FREQUENCY_FAST>(body[i].hz / 48000.f, body[i].q);
        if (!started_) {
            started_ = true;
            for (int r = 0; r < kReeds; ++r) {
                reed_[r].Init();
                float one;   // Plaits' oscillator sweeps from 0.001 to its first frequency: start it there
                reed_[r].Render<plaits::OSCILLATOR_SHAPE_SQUARE>(freq[r], pw, &one, 1);
            }
            for (auto& s : svf_) s.Init();
            for (int i = 0; i < 3; ++i) svf_[i].set_f_q<stmlib::FREQUENCY_FAST>(body[i].hz / 48000.f, body[i].q);
            tone_ = dcIn_ = dcOut_ = 0.f;
            bodyAmount_ = bodyTo;
            noise_ = 1u;
        }
        float buf[32], sum[32];
        for (int done = 0; done < frames;) {
            const int n = frames - done < 32 ? frames - done : 32;
            for (int i = 0; i < n; ++i) sum[i] = 0.f;
            for (int r = 0; r < kReeds; ++r) {
                if (level[r] <= 0.f) continue;   // a register that's off costs nothing
                reed_[r].Render<plaits::OSCILLATOR_SHAPE_SQUARE>(freq[r], pw, buf, n);
                for (int i = 0; i < n; ++i) sum[i] += buf[i] * level[r];
            }
            for (int i = 0; i < n; ++i) {
                tone_ += (sum[i] * gain - tone_) * lp;
                noise_ = noise_ * 1664525u + 1013904223u;
                const float breath = (static_cast<int32_t>(noise_) * (1.f / 2147483648.f)) * air;
                const float x = tone_ + breath;
                float shaped = 0.f;
                for (int j = 0; j < 3; ++j)
                    shaped += svf_[j].Process<stmlib::FILTER_MODE_BAND_PASS_NORMALIZED>(x) * body[j].gain;
                bodyAmount_ += (bodyTo - bodyAmount_) * 0.002f;
                const float y = tone_ + (shaped * 0.8f - tone_) * bodyAmount_ + breath * (1.f - bodyAmount_) * 0.3f;
                dcOut_ = y - dcIn_ + 0.9987f * dcOut_;   // ~10 Hz DC blocker: a narrow pulse carries an offset
                dcIn_ = y;
                out[done + i] = dcOut_;
            }
            done += n;
        }
    }

private:
    plaits::Oscillator reed_[kReeds];
    stmlib::Svf svf_[3];
    float tone_ = 0.f, bodyAmount_ = 0.f, dcIn_ = 0.f, dcOut_ = 0.f;
    uint32_t noise_ = 1u;
    bool started_ = false;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    static const char* const kBodyNames[] = {"Accordion", "Bandoneon", "Harmonica", "Melodica"};
    static const studio::FolderControl kControls[kCount] = {
        {"Low reed 16'", "Reeds", "%", 0},
        {"Middle reed 8'", "Reeds", "%", 255},
        {"Musette pair", "Reeds", "%", 200},
        {"High reed 4'", "Reeds", "%", 0},
        {"Musette detune", "Reeds", "%", 110},   // 0 .. 40 cents each way
        {"Tone", "Reeds", "%", 140},
        {"Body", "Body", "", 32, 4, kBodyNames},
        {"Body amount", "Body", "%", 160},
        {"Air", "Body", "%", 20},
    };
    constexpr int ACC = 32, BAN = 96, HAR = 160, MEL = 224;
    static const int kValues[kPresets][kCount] = {
        // low mid  mus  high det  tone body amt  air
        {0, 255, 0, 200, 0, 120, BAN, 170, 15},        // Bandoneon Tango
        {180, 255, 0, 0, 0, 80, BAN, 190, 10},         // Bandoneon Dark
        {0, 255, 255, 0, 170, 150, ACC, 160, 20},      // Musette Wet
        {0, 255, 220, 0, 70, 140, ACC, 160, 20},       // Musette Swing
        {0, 255, 200, 0, 110, 170, ACC, 150, 25},      // Folk Accordion
        {255, 255, 255, 255, 120, 150, ACC, 150, 20},  // Master
        {255, 0, 0, 0, 0, 100, ACC, 150, 15},          // Bassoon
        {0, 255, 0, 0, 0, 60, ACC, 140, 15},           // Clarinet
        {0, 255, 0, 255, 0, 200, ACC, 140, 15},        // Oboe Piccolo
        {0, 255, 0, 0, 0, 200, HAR, 220, 45},          // Harmonica Blues
        {0, 255, 150, 0, 45, 170, HAR, 200, 35},       // Tremolo Harmonica
        {0, 255, 0, 0, 0, 130, MEL, 180, 30},          // Melodica
    };
    static const studio::FolderPreset kPresetTable[kPresets] = {
        {"Bandoneon Tango", {128, 128, 128}, kValues[0]},  {"Bandoneon Dark", {128, 128, 128}, kValues[1]},
        {"Musette Wet", {128, 128, 128}, kValues[2]},      {"Musette Swing", {128, 128, 128}, kValues[3]},
        {"Folk Accordion", {128, 128, 128}, kValues[4]},   {"Master", {128, 128, 128}, kValues[5]},
        {"Bassoon", {128, 128, 128}, kValues[6]},          {"Clarinet", {128, 128, 128}, kValues[7]},
        {"Oboe Piccolo", {128, 128, 128}, kValues[8]},     {"Harmonica Blues", {128, 128, 128}, kValues[9]},
        {"Tremolo Harmonica", {128, 128, 128}, kValues[10]}, {"Melodica", {128, 128, 128}, kValues[11]},
    };
    static const studio::FolderSynthInfo i = {
        "ACCORDION", {"Musette", "Tone", "Body"}, 3, kControls, kCount, kCount, kPresetTable, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
    };
    return i;
}

}  // namespace tw_synth_accordion
