// ACCORDION / HARMONICA: free reeds through a formant body. Our own code, GPL-3.0-or-later.
//
// Up to five reeds per note, as an accordion's registers stack them: a low reed (16', an octave down), the
// middle reed (8'), a musette pair (two more 8' reeds, one sharp and one flat, beating against the middle one:
// the "wet" French tuning) and a high reed (4', an octave up). Each reed is a band-limited pulse (Plaits'
// Oscillator, vendor/mutable), brightened by Tone. The reeds sound through a body: three
// fixed resonances (stmlib's Svf) for an accordion's reed blocks, a bandoneon's darker box, a harmonica's
// cupped hands or a melodica, with breath noise the reeds chop into a buzz. A reed radiates the change in its
// air flow, so the fundamental is weak and the mids strong (two high-pass poles below the body). The bellows
// swell each note in (Bellows: 25 ms .. 1 s; the reeds brighten as the pressure builds) and never hold
// perfectly still: a slow, small wobble of level and pitch. The musette pair beats in Hz (about 5 Hz at C5 when
// wet, slower down the keyboard), not in cents. At the note-off the pallet closes: the air stops in about 20 ms
// and the reeds die with it, a hair sharp and darker (ownsRelease).
//   macro A  Musette  the pair's level and beat (dry to wet); centre = as stored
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

enum K { kLow, kMiddle, kMusette, kHigh, kDetune, kTone, kBody, kBodyAmount, kAir, kBellows, kCount };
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
    // Accordion: fitted to a Paolo Soprani's dry D4/D5 and a Hohner's C5 (strong fundamental, a bump near 1.5 kHz,
    // the reed-slot ring near 5 kHz).
    {{320.f, 0.9f, 1.1f}, {1200.f, 2.0f, 1.0f}, {4800.f, 4.5f, 3.0f}},
    {{450.f, 1.8f, 1.0f}, {1150.f, 2.2f, 0.7f}, {2400.f, 2.5f, 0.4f}},
    {{950.f, 3.0f, 1.0f}, {1900.f, 4.0f, 0.9f}, {3600.f, 4.0f, 0.6f}},
    {{1200.f, 2.0f, 1.0f}, {2600.f, 3.0f, 0.6f}, {4500.f, 3.0f, 0.3f}},
};
// Reed brightness per body: the accordion's reeds measured half again brighter than the others were tuned.
inline constexpr float kBright[4] = {2.2f, 1.f, 1.f, 1.f};

class Voice final : public studio::FolderVoice {
public:
    void start(float) override { started_ = false; releasing_ = false; }
    void set_velocity(float v) override { vel_ = v; }
    // The key lets go: the pallet closes and the air stops in about 20 ms; the reeds die with it, a touch sharp
    // and darker as the pressure falls (ownsRelease, so the instrument's own release doesn't stretch it).
    void release() override { releasing_ = true; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        float f = (hz > 1.f ? hz : 1.f) / 48000.f;
        if (!(f < 0.2f)) f = 0.2f;   // the high reed doubles it; also NaN
        // The pair beats about 8 Hz at full detune at C5, scaled by the square root of the pitch below and above.
        const float beat = mix(k[kDetune], a) * 8.f * std::sqrt(f * 48000.f / 523.25f);
        const float up = 1.f + beat / (f * 48000.f);
        // The flat reed sits half as far off and softer: one clear beat, as a real musette, not two.
        const float freq[kReeds] = {f * 0.5f, f, f * up, f / (1.f + 0.5f * (up - 1.f)), f * 2.f};
        const float lowL = k[kLow] / 255.f, midL = k[kMiddle] / 255.f, musL = mix(k[kMusette], a);
        const float level[kReeds] = {lowL, midL, musL, 0.5f * musL, k[kHigh] / 255.f};
        const float total = lowL + midL + 1.5f * musL + level[kHighReed];
        const float gain = 0.97f / (0.4f + 0.6f * (total > 1.f ? total : 1.f));   // 0.97: the radiation high-pass and the body take ~5 dB
        const float tone = mix(k[kTone], b);
        // A reed opens briefly each cycle: a narrow pulse, wider up the keyboard (0.087 of the cycle at D4, as the
        // real reeds' spectral dips sit: H11 at D3, H7 at D4, H4 at D5).
        // Reed brightness: two poles at 300 Hz .. 6.3 kHz, as a reed's spectrum falls off in Hz, not in harmonics.
        const int bodyIndex = choice(k[kBody], 4);
        const float lpFull = 6.2832f * (300.f + 6000.f * tone * tone) * kBright[bodyIndex] / 48000.f;
        const float bodyTo = mix(k[kBodyAmount], c), air = k[kAir] / 255.f * 0.2f;
        const Formant* body = kBodies[bodyIndex];
        const float hp = 6.2832f * body[0].hz * 0.35f / 48000.f;   // radiation: two poles well below the first formant
        // Bellows pressure 0 -> 1: about 95% after 25 ms .. 1 s.
        // Velocity is the bellows pressure: a harder push swells in faster and settles higher (louder, brighter reeds).
        const float swell = 1.f - std::exp(-3.f * (0.25f + 0.75f * vel_) / (48.f * 25.f * std::exp2(5.3f * k[kBellows] / 255.f)));
        for (int i = 0; i < 3; ++i) svf_[i].set_f_q<stmlib::FREQUENCY_FAST>(body[i].hz / 48000.f, body[i].q);
        if (!started_) {
            started_ = true;
            for (int r = 0; r < kReeds; ++r) {
                reed_[r].Init();
                float one;   // Plaits' oscillator sweeps from 0.001 to its first frequency: start it there
                reed_[r].Render<plaits::OSCILLATOR_SHAPE_SQUARE>(freq[r], width(freq[r]), &one, 1);
            }
            for (auto& s : svf_) s.Init();
            for (int i = 0; i < 3; ++i) svf_[i].set_f_q<stmlib::FREQUENCY_FAST>(body[i].hz / 48000.f, body[i].q);
            tone_ = dcIn_ = dcOut_ = tone2_ = hp1_ = hp2_ = pressure_ = 0.f;
            wobble_ = 0.f;
            bodyAmount_ = bodyTo;
            noise_ = 1u;
        }
        float buf[32], sum[32];
        if (releasing_ && pressure_ < 1e-4f) {   // the air has stopped: silence, and nothing to compute
            for (int i = 0; i < frames; ++i) out[i] = 0.f;
            return;
        }
        // Release: the pressure falls with a 20 ms time constant.
        const float target = releasing_ ? 0.f : vel_;
        const float rate = releasing_ ? 1.f / (48.f * 20.f) : swell;
        for (int done = 0; done < frames;) {
            const int n = frames - done < 32 ? frames - done : 32;
            // Per block: the bellows never hold still (two slow, unrelated waves), and more air bends a free reed
            // a little flat.
            wobble_ += n * (1.f / 48000.f);
            if (wobble_ > 1000.f) wobble_ -= 1000.f;
            const float w = 0.6f * std::sin(6.2832f * 0.83f * wobble_) + 0.4f * std::sin(6.2832f * 2.1f * wobble_ + 1.f);
            // Less air than the note settled at bends a free reed a little sharp (up to ~5 cents as it dies).
            const float bend = (1.f - 0.0008f * w) * (1.f + 0.003f * (1.f - pressure_ / (vel_ > .05f ? vel_ : .05f)));
            for (int i = 0; i < n; ++i) sum[i] = 0.f;
            for (int r = 0; r < kReeds; ++r) {
                if (level[r] <= 0.f) continue;   // a register that's off costs nothing
                const float fr = freq[r] * bend;
                reed_[r].Render<plaits::OSCILLATOR_SHAPE_SQUARE>(fr < 0.2f ? fr : 0.2f, width(freq[r]), buf, n);
                for (int i = 0; i < n; ++i) sum[i] += buf[i] * level[r];
            }
            pressure_ += (target - pressure_) * (1.f - std::pow(1.f - rate, float(n)));
            // A reed speaks only above some pressure, then grows brighter with it.
            const float amp = pressure_ * std::sqrt(pressure_) * (1.f + 0.035f * w) * gain;
            float lp = lpFull * (0.35f + 0.65f * pressure_);
            if (lp > 1.f) lp = 1.f;
            for (int i = 0; i < n; ++i) {
                tone_ += (sum[i] * amp - tone_) * lp;
                tone2_ += (tone_ - tone2_) * lp;
                hp1_ += (tone2_ - hp1_) * hp;
                hp2_ += ((tone2_ - hp1_) - hp2_) * hp;
                const float reed = (tone2_ - hp1_) - hp2_;
                noise_ = noise_ * 1664525u + 1013904223u;
                // Air through the reed slot: chopped by the reed, so it buzzes with the note.
                const float breath = (static_cast<int32_t>(noise_) * (1.f / 2147483648.f)) * air * (0.02f * amp + std::fabs(reed));
                const float x = reed + breath;
                float shaped = 0.f;
                for (int j = 0; j < 3; ++j)
                    shaped += svf_[j].Process<stmlib::FILTER_MODE_BAND_PASS_NORMALIZED>(x) * body[j].gain;
                bodyAmount_ += (bodyTo - bodyAmount_) * 0.002f;
                const float y = x + (shaped * 0.8f - x) * bodyAmount_;
                dcOut_ = y - dcIn_ + 0.9987f * dcOut_;   // ~10 Hz DC blocker: a narrow pulse carries an offset
                dcIn_ = y;
                out[done + i] = dcOut_;
            }
            done += n;
        }
    }

private:
    static float width(float f) {   // f: cycles per sample
        const float w = 0.087f * std::sqrt(f * (48000.f / 294.f));
        return w < 0.05f ? 0.05f : w > 0.3f ? 0.3f : w;
    }
    plaits::Oscillator reed_[kReeds];
    stmlib::Svf svf_[3];
    float tone_ = 0.f, bodyAmount_ = 0.f, dcIn_ = 0.f, dcOut_ = 0.f, tone2_ = 0.f, hp1_ = 0.f, hp2_ = 0.f;
    float pressure_ = 0.f, wobble_ = 0.f, vel_ = 1.f;
    uint32_t noise_ = 1u;
    bool started_ = false, releasing_ = false;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    static const char* const kBodyNames[] = {"Accordion", "Bandoneon", "Harmonica", "Melodica"};
    static const studio::FolderControl kControls[kCount] = {
        {"Low reed 16'", "Reeds", "%", 0},
        {"Middle reed 8'", "Reeds", "%", 255},
        {"Musette pair", "Reeds", "%", 0},
        {"High reed 4'", "Reeds", "%", 0},
        {"Musette detune", "Reeds", "%", 110},   // the beat: 0 .. 8 Hz at C5
        {"Tone", "Reeds", "%", 140},
        {"Body", "Body", "", 32, 4, kBodyNames},
        {"Body amount", "Body", "%", 160},
        {"Air", "Body", "%", 40},
        {"Bellows", "Body", "%", 120},   // the swell into each note: 25 ms .. 1 s
    };
    constexpr int ACC = 32, BAN = 96, HAR = 160, MEL = 224;
    static const int kValues[kPresets][kCount] = {
        // low mid  mus  high det  tone body amt  air bellows
        {0, 255, 0, 200, 0, 120, BAN, 170, 30, 70},          // Bandoneon Tango
        {180, 255, 0, 0, 0, 80, BAN, 190, 25, 120},          // Bandoneon Dark
        {0, 255, 255, 0, 170, 150, ACC, 240, 40, 100},       // Musette Wet: about 5 Hz at C5
        {0, 255, 220, 0, 70, 140, ACC, 240, 40, 90},         // Musette Swing
        {0, 255, 0, 0, 60, 120, ACC, 240, 45, 120},          // Folk Accordion: dry, one 8' reed
        {255, 255, 255, 255, 120, 150, ACC, 240, 40, 120},   // Master
        {255, 0, 0, 0, 0, 100, ACC, 240, 35, 130},           // Bassoon
        {0, 255, 0, 0, 0, 60, ACC, 240, 35, 110},            // Clarinet
        {0, 255, 0, 255, 0, 200, ACC, 240, 35, 100},         // Oboe Piccolo
        {0, 255, 0, 0, 0, 200, HAR, 220, 70, 60},            // Harmonica Blues
        {0, 255, 150, 0, 150, 170, HAR, 200, 60, 70},       // Tremolo Harmonica
        {0, 255, 0, 0, 0, 130, MEL, 180, 55, 50},            // Melodica
    };
    static const studio::FolderPreset kPresetTable[kPresets] = {
        {"Bandoneon Tango", {128, 128, 128}, kValues[0]},  {"Bandoneon Dark", {128, 128, 128}, kValues[1]},
        {"Musette Wet", {128, 128, 128}, kValues[2]},      {"Musette Swing", {128, 128, 128}, kValues[3]},
        {"Folk Accordion", {128, 128, 128}, kValues[4]},   {"Master", {128, 128, 128}, kValues[5]},
        {"Bassoon", {128, 128, 128}, kValues[6]},          {"Clarinet", {128, 128, 128}, kValues[7]},
        {"Oboe Piccolo", {128, 128, 128}, kValues[8]},     {"Harmonica Blues", {128, 128, 128}, kValues[9]},
        {"Tremolo Harmonica", {128, 128, 128}, kValues[10]}, {"Melodica", {128, 128, 128}, kValues[11]},
    };
    static const studio::FolderSynthInfo i = [] {
        studio::FolderSynthInfo x = {
            "ACCORDION", {"Musette", "Tone", "Body"}, 3, kControls, kCount, kCount, kPresetTable, kPresets,
            false, sizeof(Voice), alignof(Voice),
            [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        };
        x.ownsVelocity = true;
        x.ownsRelease = true;   // the air stops at the note-off: a short, natural reed stop   // velocity = bellows pressure: level, brightness and swell
        return x;
    }();
    return i;
}

}  // namespace tw_synth_accordion
