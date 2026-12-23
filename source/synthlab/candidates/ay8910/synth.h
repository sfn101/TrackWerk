// AY-3-8910: General Instrument's PSG (ZX Spectrum 128, Amstrad CPC, MSX) and Yamaha's YM2149 (Atari ST), on
// Peter Sovietov's ayumi (upstream/, MIT), as a TrackWerk folder synth (studio/folder_synth.h).
// Adapter: GPL-3.0-or-later.
//
// One chip per voice, channel A played: its square tone, the shared noise, the mixer and the hardware envelope
// (eight shapes). ayumi runs the chip at its clock / 8, interpolates and decimates to 48 kHz itself, through the
// AY's or the YM's own measured DAC levels (one side only: ayumi_build.cpp). The envelope can follow the note ("buzzer": the envelope is the
// waveform, the Spectrum and Atari ST bass sound) or run at a fixed rate (decays, tremolo).
//   macro A  Noise     the noise period ±16; centre = as stored (left = brighter)
//   macro B  Envelope  Fixed: the envelope time ±16 steps (right = slower); following the note: the envelope
//                      detuned ±6 % against the tone (the "sync buzz" phasing); centre = as stored
//   macro C  Volume    the volume ×0..2 (with the envelope on, the envelope sets the level, as on the chip)
#pragma once
#include <cmath>
#include <cstdio>
#include <new>
#include "studio/folder_synth.h"
#include "studio/synth_params.h"

namespace tw_ayumi {
#include "upstream/ayumi.h"
void ayumi_process_left(struct ayumi* ay);   // ayumi_build.cpp: ayumi_process() for the left side only
}

namespace tw_synth_ay8910 {

enum K { kChip, kMixer, kVolume, kEnvelope, kShape, kEnvPitch, kNoise, kEnvTime, kClock, kCount };
inline constexpr int kShown = kEnvTime;   // chip .. noise period
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

inline constexpr int kTimes = 32;
// The fixed envelope period of choice i: 16 .. 23170 (2.3 ms .. 3.3 s a slope at 1.77 MHz).
inline int env_period(int i) { return static_cast<int>(std::lround(16.0 * std::pow(2.0, i * 10.5 / (kTimes - 1)))); }
inline constexpr double kClocks[4] = {1773400.0, 2000000.0, 1000000.0, 1789772.5};
inline constexpr double kEnvRatio[5] = {0.0, 1.0, .5, .25, 2.0};   // Env pitch: Fixed, then × the note

struct Knob { const char* name; const char* group; int n; };
inline constexpr Knob kKnobs[kCount] = {
    {"Chip", "Chip", 2}, {"Mixer", "Mixer", 4}, {"Volume", "Mixer", 16}, {"Envelope", "Envelope", 2},
    {"Env shape", "Envelope", 8}, {"Env pitch", "Envelope", 5}, {"Noise period", "Mixer", 32},
    // hidden from here on
    {"Env time", "Envelope", kTimes}, {"Clock", "Chip", 4},
};
inline int choice_byte(int choice, int n) { return (choice * 256 + 128) / n; }
inline int byte_choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// Presets (choice numbers, in the knobs' order): Spectrum, CPC and Atari ST sounds. Shapes are 8..15 - 8.
struct Patch { const char* name; int v[kCount]; };
//                            chip mix vol env shp pit noi tim clk
inline constexpr Patch kPatches[] = {
    {"Square Lead",          {0, 0, 14, 0, 0, 0, 0, 0, 0}},
    {"Buzz Bass",            {0, 3, 15, 1, 0, 1, 0, 0, 0}},
    {"Sync Buzz",            {0, 0, 15, 1, 4, 1, 0, 0, 0}},   // saw up: the tone (low first) gates the loud half
    {"Triangle Bass",        {0, 3, 15, 1, 2, 1, 0, 0, 0}},
    {"Pluck",                {0, 0, 15, 1, 1, 0, 0, 17, 0}},
    {"Tremolo",              {0, 0, 15, 1, 6, 0, 0, 17, 0}},
    {"Swell",                {0, 0, 15, 1, 5, 0, 0, 24, 0}},
    {"Noise Hat",            {0, 1, 15, 1, 1, 0, 1, 11, 0}},
    {"Snare",                {0, 2, 15, 1, 1, 0, 8, 15, 0}},
    {"Kick",                 {0, 3, 15, 1, 1, 3, 0, 0, 0}},
    {"Noise Wind",           {0, 1, 11, 0, 0, 0, 24, 0, 0}},
    {"Atari Buzz",           {1, 3, 15, 1, 0, 1, 0, 0, 1}},
    {"Atari Lead",           {1, 0, 14, 0, 0, 0, 0, 0, 1}},
    {"Saw Up Bass",          {1, 3, 15, 1, 4, 2, 0, 0, 1}},
    {"CPC Lead",             {0, 0, 14, 0, 0, 0, 0, 0, 2}},
    {"MSX Bell",             {0, 0, 15, 1, 1, 0, 0, 21, 3}},
};
inline constexpr int kPresets = static_cast<int>(sizeof(kPatches) / sizeof(kPatches[0]));
static_assert(kPresets <= 16, "at most 16 presets");

class Voice final : public studio::FolderVoice {
public:
    Voice() { for (int& v : last_) v = -1; }
    // The voice is reused for every note: each start() restarts the chip, as a fresh voice (a trigger: envelope,
    // length counter, sweep and phase from the start).
    void start(float) override { strike_ = true; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        if (strike_) { strike_ = false; restart(); }
        const int ma = to_byte(a), mb = to_byte(b), mc = to_byte(c);
        bool changed = ma != last_[kCount] || mb != last_[kCount + 1] || mc != last_[kCount + 2];
        for (int i = 0; i < kCount && !changed; ++i) changed = controls[i] != last_[i];
        if (changed) {
            for (int i = 0; i < kCount; ++i) last_[i] = controls[i];
            last_[kCount] = ma; last_[kCount + 1] = mb; last_[kCount + 2] = mc;
            load(controls, ma, mb, mc);
        }
        pitch(hz);
        for (int i = 0; i < frames; ++i) {
            tw_ayumi::ayumi_process_left(&ay_);
            // The output coupling: a DC blocker (about 4 Hz), pre-charged with the sound's mean at the start.
            const float x = static_cast<float>(ay_.left);
            out[i] = (x - dc_) * kGain;
            dc_ += (x - dc_) * kLeak;
        }
    }

private:
    void restart() {
        chip_ = -1;             // load() configures a new chip (envelope, phases, filters) and sets it up
        for (int& v : last_) v = -1;   // load() runs again, from the first-note path
    }
    static constexpr float kGain = 1.0f;    // level: like the batch 2 chips and the DX7 (build notes)
    static constexpr float kLeak = .0005f;  // the DC blocker: about 4 Hz
    static int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

    void load(const int* controls, int ma, int mb, int mc) {
        int v[kCount];
        for (int k = 0; k < kCount; ++k) v[k] = byte_choice(controls[k], kKnobs[k].n);
        // The macros (centre = as stored).
        v[kNoise] = clampi(v[kNoise] + static_cast<int>(std::lround((ma - 128) / 8.0)), 0, 31);
        v[kEnvTime] = clampi(v[kEnvTime] + static_cast<int>(std::lround((mb - 128) / 8.0)), 0, kTimes - 1);
        detune_ = 1.0 + (mb - 128) / 128.0 * .06;
        v[kVolume] = clampi(static_cast<int>(std::lround(v[kVolume] * mc / 128.0)), 0, 15);
        for (int k = 0; k < kCount; ++k) set_[k] = v[k];

        const bool fresh = v[kChip] != chip_ || v[kClock] != clock_;
        if (fresh) {   // a new chip: everything restarts
            chip_ = v[kChip];
            clock_ = v[kClock];
            tw_ayumi::ayumi_configure(&ay_, chip_, kClocks[clock_], 48000);
            for (int ch = 0; ch < 3; ++ch) tw_ayumi::ayumi_set_pan(&ay_, ch, 0., 0);   // all left: mono
            for (int ch = 1; ch < 3; ++ch) tw_ayumi::ayumi_set_mixer(&ay_, ch, 1, 1, 0);   // B and C silent
            shape_ = -1;
            tone_ = env_ = -1;
        }
        const int mixer = v[kMixer];
        tw_ayumi::ayumi_set_mixer(&ay_, 0, mixer == 1 || mixer == 3, mixer == 0 || mixer == 3, v[kEnvelope]);
        tw_ayumi::ayumi_set_volume(&ay_, 0, v[kVolume]);
        tw_ayumi::ayumi_set_noise(&ay_, v[kNoise]);
        const int shape = 8 + v[kShape];
        if (shape != shape_) {   // writing the shape restarts the envelope, as on the chip
            shape_ = shape;
            tw_ayumi::ayumi_set_envelope_shape(&ay_, shape);
        }
        env_ = -1;   // pitch() sets the envelope period
        if (fresh) {
            // The DC blocker starts at the sound's mean: a gated level is on half the time (a quarter with tone
            // and noise); a repeating envelope averages its levels; a one-shot one that starts high, gating a tone
            // or noise, starts at the top; one that is the sound itself (envelope only) or starts low, from nothing.
            const double* dac = ay_.dac_table;
            double level = dac[v[kVolume] * 2 + 1];
            if (v[kEnvelope]) {
                const bool repeats = shape == 8 || shape == 10 || shape == 12 || shape == 14;
                double sum = 0.0;
                for (int i = 0; i < 32; ++i) sum += dac[i];
                const bool high = (shape == 9 || shape == 11) && mixer != 3;
                level = repeats ? sum / 32.0 : high ? dac[31] : 0.0;
            }
            const double gate = mixer == 3 ? 1.0 : mixer == 2 ? .25 : .5;
            dc_ = static_cast<float>(level * gate);
        }
    }

    void pitch(float hz) {
        const double f = hz < 1.f ? 1.0 : hz, clock = kClocks[clock_];
        const int tone = clampi(static_cast<int>(std::lround(clock / (16.0 * f))), 1, 4095);
        if (tone != tone_) { tone_ = tone; tw_ayumi::ayumi_set_tone(&ay_, 0, tone); }
        int env;
        if (set_[kEnvPitch] == 0) {
            env = env_period(set_[kEnvTime]);
        } else {
            // One saw cycle is 32 steps of the period at clock / 8; a triangle's is twice that.
            const bool triangle = shape_ == 10 || shape_ == 14;
            env = static_cast<int>(std::lround(clock / ((triangle ? 512.0 : 256.0) * f * kEnvRatio[set_[kEnvPitch]] * detune_)));
        }
        env = clampi(env, 1, 65535);
        if (env != env_) { env_ = env; tw_ayumi::ayumi_set_envelope(&ay_, env); }
    }

    tw_ayumi::ayumi ay_;
    int set_[kCount] = {};
    int chip_ = -1, clock_ = -1, shape_ = -1, tone_ = -1, env_ = -1;
    double detune_ = 1.0;
    float dc_ = 0.f;
    bool strike_ = true;
    int last_[kCount + 3];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
        char numbers[32][4];
        const char* numberNames[32];
        char times[kTimes][10];
        const char* timeNames[kTimes];
    };
    static const char* const kChipNames[] = {"AY-3-8910", "YM2149"};
    static const char* const kMixerNames[] = {"Tone", "Noise", "Tone + noise", "Envelope only"};
    static const char* const kSwitch[] = {"Off", "On"};
    static const char* const kShapeNames[] = {"\\\\\\\\ saw down", "\\___ decay", "\\/\\/ triangle", "\\--- decay, hold",
                                              "//// saw up", "/--- attack, hold", "/\\/\\ triangle", "/___ attack, drop"};
    static const char* const kPitchNames[] = {"Fixed", "Note", "Note -1 oct", "Note -2 oct", "Note +1 oct"};
    static const char* const kClockNames[] = {"ZX Spectrum 1.77 MHz", "Atari ST 2 MHz", "Amstrad CPC 1 MHz", "MSX 1.79 MHz"};
    static Tables t{};   // filled in place: the controls and presets point into it
    static const bool filled = [] {
        for (int n = 0; n < 32; ++n) {
            std::snprintf(t.numbers[n], sizeof(t.numbers[n]), "%d", n);
            t.numberNames[n] = t.numbers[n];
        }
        for (int n = 0; n < kTimes; ++n) {   // one slope: 32 steps of the period at clock / 8 (Spectrum clock)
            std::snprintf(t.times[n], sizeof(t.times[n]), "%d ms", static_cast<int>(std::lround(env_period(n) * 256.0 / kClocks[0] * 1000.0)));
            t.timeNames[n] = t.times[n];
        }
        for (int k = 0; k < kCount; ++k) {
            const char* const* names = t.numberNames;
            switch (k) {
            case kChip: names = kChipNames; break;
            case kMixer: names = kMixerNames; break;
            case kEnvelope: names = kSwitch; break;
            case kShape: names = kShapeNames; break;
            case kEnvPitch: names = kPitchNames; break;
            case kEnvTime: names = t.timeNames; break;
            case kClock: names = kClockNames; break;
            default: break;
            }
            t.controls[k] = {kKnobs[k].name, kKnobs[k].group, "", choice_byte(kPatches[0].v[k], kKnobs[k].n), kKnobs[k].n, names};
        }
        for (int p = 0; p < kPresets; ++p) {
            for (int k = 0; k < kCount; ++k) t.values[p][k] = choice_byte(kPatches[p].v[k], kKnobs[k].n);
            t.presets[p] = {kPatches[p].name, {128, 128, 128}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "AY-3-8910", {"Noise", "Envelope", "Volume"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
    };
    return i;
}

}  // namespace tw_synth_ay8910
