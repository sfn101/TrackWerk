// GAME BOY: the Game Boy's sound chip (DMG APU) on Blargg's Gb_Snd_Emu (upstream/, LGPL-2.1-or-later), as a
// TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// One APU per voice, one of its four channels played: Pulse 1 (with the hardware sweep), Pulse 2, Wave (32 4-bit
// samples of wave RAM) or Noise. The chip runs at its own clock (4.19 MHz) and Blip_Buffer turns its steps into
// band-limited samples at 48 kHz (the core library native/vendor/blip_buffer, on a fixed buffer: no allocation).
// The chip's 4-bit levels and its hardware envelope, sweep and length counter are kept.
//   macro A  Timbre    pulse: duty ±2 steps; wave: the built-in wave ±4; noise: its shift ±4 (lower = brighter)
//   macro B  Envelope  the envelope's speed ±7 steps (right = slower); centre = as stored
//   macro C  Volume    the start volume ×0..2 (wave: its 100 / 50 / 25 % level); centre = as stored
// As on the chip, the envelope, start volume and length are read when the note starts (a trigger); duty, wave,
// sweep and noise settings play at once.
#pragma once
#include <cmath>
#include <cstdio>
#include <new>
#include "studio/folder_synth.h"
#include "studio/synth_params.h"
#include "fixed_blip.h"
#include "upstream/Gb_Apu.h"

namespace tw_synth_gameboy {

enum K {
    kChannel, kDuty, kVolume, kEnvDir, kEnvSpeed, kWave, kNoiseWidth, kSweepSpeed, kSweepShift, kSweepDir,
    kWaveLevel, kNoisePitch, kNoiseShift, kNoiseDiv, kLength, kSample0,
    kCount = kSample0 + 32
};
inline constexpr int kShown = kWaveLevel;   // channel .. sweep direction
inline constexpr int kHead = kSample0;      // the knobs a preset sets; the 32 samples default to a triangle
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

inline constexpr int kWaves = 8;            // built-in waves; choice kWaves = Custom (the 32 sample knobs)
inline const char* const kWaveNames[kWaves + 1] = {"Triangle", "Saw", "Square", "Pulse 25%", "Pulse 12.5%", "Sine",
                                                   "Organ", "Half sine", "Custom"};
// Sample i (0..31) of built-in wave w, 0..15.
inline int wave_sample(int w, int i) {
    const double pi = 3.14159265358979323846, x = 2.0 * pi * i / 32.0;
    switch (w) {
    case 0: return i < 16 ? i : 31 - i;
    case 1: return i / 2;
    case 2: return i < 16 ? 15 : 0;
    case 3: return i < 8 ? 15 : 0;
    case 4: return i < 4 ? 15 : 0;
    case 5: return static_cast<int>(std::lround(7.5 + 7.5 * std::sin(x)));
    case 6: return static_cast<int>(std::lround(7.5 + 7.5 * (std::sin(x) * .6 + std::sin(2 * x) * .3 + std::sin(4 * x) * .1) / .82));
    default: return i < 16 ? static_cast<int>(std::lround(15.0 * std::sin(pi * i / 16.0))) : 0;
    }
}

// Each knob: its choices (values 0..n-1 spread over 0..255).
struct Knob { const char* name; const char* group; int n; };
inline constexpr Knob kHeadKnobs[kHead] = {
    {"Channel", "Channel", 4}, {"Duty", "Pulse", 4}, {"Volume", "Envelope", 16}, {"Env direction", "Envelope", 2},
    {"Env speed", "Envelope", 8}, {"Wave", "Wave", kWaves + 1}, {"Noise width", "Noise", 2},
    {"Sweep speed", "Sweep", 8}, {"Sweep shift", "Sweep", 8}, {"Sweep direction", "Sweep", 2},
    // hidden from here on
    {"Wave level", "Wave", 4}, {"Noise pitch", "Noise", 2}, {"Noise shift", "Noise", 14}, {"Noise divisor", "Noise", 8},
    {"Length", "Envelope", 65},
};
inline int choices(int k) { return k < kHead ? kHeadKnobs[k].n : 16; }
inline int choice_byte(int choice, int n) { return (choice * 256 + 128) / n; }
inline int byte_choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// Presets, in the head knobs' order (choice numbers): LSDJ-style sounds, one or more per channel.
struct Patch { const char* name; int v[kHead]; };
//                                 ch duty vol dir spd wave nw  sws swh swd wlv np nsh ndv len
inline constexpr Patch kPatches[] = {
    {"Square Lead",               {0, 2, 13, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
    {"Thin Lead",                 {1, 0, 13, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
    {"Pluck",                     {1, 1, 15, 0, 2, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
    {"Bell",                      {1, 0, 15, 0, 5, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
    {"Swell",                     {1, 2, 1, 1, 4, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
    {"Laser",                     {0, 2, 15, 0, 3, 0, 0, 1, 2, 1, 1, 0, 0, 0, 0}},
    {"Sweep Kick",                {0, 2, 15, 0, 1, 0, 0, 1, 1, 1, 1, 0, 0, 0, 0}},
    {"Rise",                      {0, 1, 12, 0, 0, 0, 0, 3, 4, 0, 1, 0, 0, 0, 0}},
    {"Wave Bass",                 {2, 2, 15, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
    {"Saw Wave",                  {2, 2, 15, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
    {"Sine Flute",                {2, 2, 15, 0, 0, 5, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
    {"Organ Wave",                {2, 2, 15, 0, 0, 6, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
    {"Noise Hat",                 {3, 2, 10, 0, 1, 0, 0, 0, 0, 0, 1, 1, 0, 1, 0}},
    {"Noise Snare",               {3, 2, 15, 0, 2, 0, 0, 0, 0, 0, 1, 1, 3, 1, 0}},
    {"Metal",                     {3, 2, 13, 0, 3, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0}},
    {"Noise Tom",                 {3, 2, 15, 0, 2, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0}},
};
inline constexpr int kPresets = static_cast<int>(sizeof(kPatches) / sizeof(kPatches[0]));
static_assert(kPresets <= 16, "at most 16 presets");

inline int patch_choice(const Patch& p, int k) { return k < kHead ? p.v[k] : wave_sample(0, k - kSample0); }

class Voice final : public studio::FolderVoice {
public:
    Voice() : blip_(kClock) {
        blip_.bass_freq(0);   // no high-pass in Blip_Buffer: the adapter's DC blocker does it
        apu_.volume(1.0);   // above about 1, Blip_Synth's 16-bit kernel overflows: the gain is applied after
        for (int& v : last_) v = -1;
    }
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
        while (frames > 0) {
            const int n = frames < kChunk ? frames : kChunk;
            const blip_time_t t = blip_.count_clocks(n);
            apu_.end_frame(t);
            blip_.end_frame(t);
            const long got = blip_.read_samples(tmp_, n);
            for (long i = 0; i < got; ++i) {
                // The output coupling: a DC blocker (about 4 Hz), pre-charged at the trigger with the channel's
                // mean, as a song's long-running chip would be, so a fresh chip per note doesn't thump.
                const float x = tmp_[i];
                out[i] = (x - dc_) * kGain;
                dc_ += (x - dc_) * kLeak;
            }
            for (long i = got; i < n; ++i) out[i] = 0.f;
            out += n;
            frames -= n;
        }
    }

private:
    void restart() {
        apu_.reset();
        apu_.output(nullptr);   // connected again by load(), after NR50 (see there)
        blip_.clear();
        ch_ = -1;               // load() powers on, routes and triggers the channel
        for (int& v : last_) v = -1;   // load() runs again, from the first-note path
    }
    static constexpr long kClock = 4194304;
    static constexpr float kGain = 4.0f / 32768.f;   // level: like the batch 2 chips and the DX7 (build notes)
    static constexpr float kLeak = .0005f;           // the DC blocker: about 4 Hz
    // One amplitude step of a channel at apu volume 1.0 and master volume 7, in Blip_Buffer's 16-bit units
    // (Gb_Apu::volume(): .6 / 4 / 15 / 2 / 8 per step, x8 for the master volume, x65536).
    static constexpr float kUnit = static_cast<float>(.6 / 4 / 15 / 2 / 8 * 8 * 65536);
    static constexpr int kChunk = 512;
    static int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

    void write(int addr, int data) { apu_.write_register(0, static_cast<unsigned>(addr), data & 0xFF); }
    int base() const { return 0xFF10 + ch_ * 5; }

    void load(const int* controls, int ma, int mb, int mc) {
        int v[kCount];
        for (int k = 0; k < kCount; ++k) v[k] = byte_choice(controls[k], choices(k));
        // The macros (centre = as stored).
        const int ta = static_cast<int>(std::lround((ma - 128) / 64.0)), tw = static_cast<int>(std::lround((ma - 128) / 32.0));
        v[kDuty] = clampi(v[kDuty] + ta, 0, 3);
        if (v[kWave] < kWaves) v[kWave] = clampi(v[kWave] + tw, 0, kWaves - 1);
        v[kNoiseShift] = clampi(v[kNoiseShift] - tw, 0, 13);
        noise_offset_ = -tw;
        if (v[kEnvSpeed] > 0) v[kEnvSpeed] = clampi(v[kEnvSpeed] + static_cast<int>(std::lround((mb - 128) * 7 / 128.0)), 1, 7);
        v[kVolume] = clampi(static_cast<int>(std::lround(v[kVolume] * mc / 128.0)), 0, 15);
        if (v[kWaveLevel] > 0) v[kWaveLevel] = clampi(v[kWaveLevel] + static_cast<int>(std::lround((128 - mc) / 64.0)), 1, 3);
        for (int k = 0; k < kHead; ++k) set_[k] = v[k];

        const bool retrigger = v[kChannel] != ch_;
        if (retrigger) {
            ch_ = v[kChannel];
            write(0xFF26, 0x80);                 // power on
            // Master volume, before the output is connected: Gb_Apu models the wave channel's DC on a master
            // volume change, and the power-up registers set it to 0, so writing it while connected leaves a step.
            write(0xFF24, 0x77);
            apu_.output(&blip_);
            write(0xFF25, 0x11 << ch_);          // this channel to both sides
            freq_ = -1;
        }
        const int len = v[kLength];              // 0: off; else 1..64 steps of 1/256 s (wave: 4 each)
        const int env = (v[kVolume] << 4) | ((v[kEnvDir] ? 1 : 0) << 3) | v[kEnvSpeed];
        const int b = base();
        switch (ch_) {
        case 0:
            write(0xFF10, (v[kSweepSpeed] << 4) | ((v[kSweepDir] ? 1 : 0) << 3) | v[kSweepShift]);
            // fall through
        case 1:
            write(b + 1, (v[kDuty] << 6) | (len ? 64 - len : 0));
            write(b + 2, env);
            break;
        case 2: {
            unsigned char s[32];
            for (int i = 0; i < 32; ++i) s[i] = static_cast<unsigned char>(v[kWave] < kWaves ? wave_sample(v[kWave], i) : v[kSample0 + i]);
            for (int i = 0; i < 16; ++i) write(0xFF30 + i, (s[2 * i] << 4) | s[2 * i + 1]);
            write(0xFF1A, 0x80);
            write(0xFF1B, len ? 256 - len * 4 < 0 ? 0 : 256 - len * 4 : 0);
            write(0xFF1C, v[kWaveLevel] << 5);
            break;
        }
        default:
            write(0xFF20, len ? 64 - len : 0);
            write(0xFF21, env);
            noise_reg_ = -1;
            break;
        }
        len_on_ = len ? 0x40 : 0;
        if (retrigger) {
            trigger_ = true;
            // The DC blocker starts at the channel's mean: pulse ±volume at its duty; wave its samples' mean.
            static const float kDutyFrac[4] = {1.f / 8, 2.f / 8, 4.f / 8, 6.f / 8};
            float mean = 0.f;
            if (ch_ < 2) mean = v[kVolume] * (2.f * kDutyFrac[v[kDuty]] - 1.f);
            if (ch_ == 2) {
                const int shift = (v[kWaveLevel] - 1) & 7;
                int sum = 0;
                for (int i = 0; i < 32; ++i) sum += ((v[kWave] < kWaves ? wave_sample(v[kWave], i) : v[kSample0 + i]) >> shift) * 2;
                mean = sum / 32.f;
            }
            dc_ = mean * kUnit;
        }
    }

    void pitch(float hz) {
        const double f = hz < 1.f ? 1.0 : hz;
        int word;
        if (ch_ == 3) {
            // NR43: the noise clock nearest the note (7-bit: its 127-step loop in tune; 15-bit: 32× the note),
            // or the fixed shift and divisor.
            int shift = set_[kNoiseShift], div = set_[kNoiseDiv];
            if (set_[kNoisePitch] == 0) {
                static const int kDiv[8] = {8, 16, 32, 48, 64, 80, 96, 112};
                const double target = std::log(kClock / (f * (set_[kNoiseWidth] ? 127.0 : 32.0)));
                double best = 1e9;
                for (int d = 0; d < 8; ++d)
                    for (int s = 0; s < 14; ++s) {
                        const double e = std::fabs(std::log(static_cast<double>(kDiv[d] << s)) - target);
                        if (e < best) { best = e; div = d; shift = s; }
                    }
                shift = clampi(shift + noise_offset_, 0, 13);   // macro A
            }
            word = (shift << 4) | (set_[kNoiseWidth] << 3) | div;
            if (word != noise_reg_) { noise_reg_ = word; write(0xFF22, word); }
            if (trigger_) { trigger_ = false; write(0xFF23, 0x80 | len_on_); }
            return;
        }
        const double x = 2048.0 - (ch_ == 2 ? 65536.0 : 131072.0) / f;
        word = clampi(static_cast<int>(std::lround(x)), 1, 2047);   // 1: the lowest note (64 Hz pulse, 32 Hz wave)
        if (word != freq_ || trigger_) {
            freq_ = word;
            const int b = base();
            write(b + 3, word & 0xFF);
            write(b + 4, (trigger_ ? 0x80 : 0) | len_on_ | (word >> 8));
            trigger_ = false;
        }
    }
    Gb_Apu apu_;
    FixedBlip<48000, 50> blip_;
    blip_sample_t tmp_[kChunk];
    int set_[kHead] = {};
    int ch_ = -1, freq_ = -1, noise_reg_ = -1, len_on_ = 0, noise_offset_ = 0;
    bool trigger_ = false;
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
        char numbers[65][4];
        const char* numberNames[65];
        char lengths[65][10];
        const char* lengthNames[65];
        char sampleNames[32][12];
    };
    static const char* const kChannelNames[] = {"Pulse 1", "Pulse 2", "Wave", "Noise"};
    static const char* const kDutyNames[] = {"12.5%", "25%", "50%", "75%"};
    static const char* const kDirNames[] = {"Down", "Up"};
    static const char* const kSweepDirNames[] = {"Up", "Down"};
    static const char* const kWidthNames[] = {"15-bit", "7-bit"};
    static const char* const kLevelNames[] = {"Mute", "100%", "50%", "25%"};
    static const char* const kPitchNames[] = {"Note", "Fixed"};
    static const char* const kSpeedNames[] = {"Hold", "1", "2", "3", "4", "5", "6", "7"};
    static const char* const kSweepNames[] = {"Off", "1", "2", "3", "4", "5", "6", "7"};
    static Tables t{};   // filled in place: the controls and presets point into it
    static const bool filled = [] {
        for (int n = 0; n < 65; ++n) {
            std::snprintf(t.numbers[n], sizeof(t.numbers[n]), "%d", n);
            t.numberNames[n] = t.numbers[n];
            if (n == 0) std::snprintf(t.lengths[n], sizeof(t.lengths[n]), "Off");
            else std::snprintf(t.lengths[n], sizeof(t.lengths[n]), "%d ms", n * 1000 / 256);
            t.lengthNames[n] = t.lengths[n];
        }
        for (int k = 0; k < kCount; ++k) {
            const char* const* names = t.numberNames;
            switch (k) {
            case kChannel: names = kChannelNames; break;
            case kDuty: names = kDutyNames; break;
            case kEnvDir: names = kDirNames; break;
            case kEnvSpeed: names = kSpeedNames; break;
            case kWave: names = kWaveNames; break;
            case kNoiseWidth: names = kWidthNames; break;
            case kSweepSpeed: names = kSweepNames; break;
            case kSweepDir: names = kSweepDirNames; break;
            case kWaveLevel: names = kLevelNames; break;
            case kNoisePitch: names = kPitchNames; break;
            case kLength: names = t.lengthNames; break;
            default: break;
            }
            if (k >= kSample0) std::snprintf(t.sampleNames[k - kSample0], sizeof(t.sampleNames[0]), "Sample %d", k - kSample0 + 1);
            const char* name = k < kHead ? kHeadKnobs[k].name : t.sampleNames[k - kSample0];
            t.controls[k] = {name, k < kHead ? kHeadKnobs[k].group : "Wave RAM", "",
                             choice_byte(patch_choice(kPatches[0], k), choices(k)), choices(k), names};
        }
        for (int p = 0; p < kPresets; ++p) {
            for (int k = 0; k < kCount; ++k) t.values[p][k] = choice_byte(patch_choice(kPatches[p], k), choices(k));
            t.presets[p] = {kPatches[p].name, {128, 128, 128}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "GAME BOY", {"Timbre", "Envelope", "Volume"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
    };
    return i;
}

}  // namespace tw_synth_gameboy
