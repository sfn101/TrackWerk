// NES: the Famicom / NES sound chip (the 2A03's APU) on Blargg's Nes_Snd_Emu (upstream/, LGPL-2.1-or-later), as a
// TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// One APU per voice, one of its channels played: Pulse 1, Pulse 2 (each with the hardware sweep), Triangle or
// Noise. The chip runs at the CPU clock (1.79 MHz NTSC, 1.66 MHz PAL) and Blip_Buffer turns its steps into
// band-limited samples at 48 kHz (the core library native/vendor/blip_buffer, on a fixed buffer: no allocation).
// Kept: the 4-bit levels, the 32-step triangle, the hardware envelope, sweep, length counter and the noise's two
// modes. Left out: the DMC (the sample channel, which plays from cartridge memory: a sample instrument does that).
//   macro A  Timbre    pulse: duty ±2 steps; noise: its period ±4 steps (left = brighter); centre = as stored
//   macro B  Envelope  the decay's speed ±8 steps (right = slower); centre = as stored
//   macro C  Volume    the constant volume ×0..2; centre = as stored (a decay always starts at 15, as on the chip)
// As on the chip, a pitch change that crosses a high-byte boundary rewrites $4003, which restarts the envelope,
// the length counter and the pulse's phase.
#pragma once
#include <cmath>
#include <cstdio>
#include <new>
#include "studio/folder_synth.h"
#include "studio/synth_params.h"
#include "fixed_blip.h"
#include "upstream/Nes_Apu.h"

namespace tw_synth_nes {

enum K {
    kChannel, kDuty, kVolume, kEnvelope, kEnvSpeed, kNoiseMode, kSweep, kSweepSpeed, kSweepShift,
    kNoisePitch, kNoisePeriod, kLength, kClock, kCount
};
inline constexpr int kShown = kNoisePitch;   // channel .. sweep shift
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

// The length counter's values (in 1/120 s, NTSC), sorted, with the index the chip's table has them at.
inline constexpr int kLengths = 25;
inline constexpr int kLengthValue[kLengths] = {2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30, 32, 40, 48, 60,
                                               72, 80, 96, 160, 192, 254};
inline constexpr int kLengthIndex[kLengths] = {3, 5, 7, 9, 0, 13, 12, 17, 19, 2, 23, 18, 14, 29, 31, 30, 4, 20, 10,
                                               26, 6, 22, 8, 24, 1};
inline constexpr int kNoisePeriods[16] = {4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068};

struct Knob { const char* name; const char* group; int n; };
inline constexpr Knob kKnobs[kCount] = {
    {"Channel", "Channel", 4}, {"Duty", "Pulse", 4}, {"Volume", "Envelope", 16}, {"Envelope", "Envelope", 3},
    {"Env speed", "Envelope", 16}, {"Noise mode", "Noise", 2}, {"Sweep", "Sweep", 3}, {"Sweep speed", "Sweep", 8},
    {"Sweep shift", "Sweep", 8},
    // hidden from here on
    {"Noise pitch", "Noise", 2}, {"Noise period", "Noise", 16}, {"Length", "Envelope", kLengths + 1},
    {"Clock", "Channel", 2},
};
inline int choice_byte(int choice, int n) { return (choice * 256 + 128) / n; }
inline int byte_choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// Presets (choice numbers, in the knobs' order): FamiTracker-style sounds.
struct Patch { const char* name; int v[kCount]; };
//                            ch duty vol env spd nm sw sws swh np npd len clk
inline constexpr Patch kPatches[] = {
    {"Pulse Lead",           {0, 2, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Quarter Lead",         {0, 1, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Thin Pulse",           {1, 0, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Pluck",                {1, 1, 15, 1, 3, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Bell Decay",           {1, 0, 15, 1, 8, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Tremolo Loop",         {0, 2, 15, 2, 1, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Laser",                {0, 2, 15, 1, 4, 0, 2, 0, 2, 0, 0, 0, 0}},
    {"Pitch Rise",           {0, 1, 12, 0, 0, 0, 1, 2, 4, 0, 0, 0, 0}},
    {"Triangle Bass",        {2, 2, 15, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"Triangle Kick",        {2, 2, 15, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0}},
    {"Noise Hat",            {3, 2, 10, 1, 1, 0, 0, 0, 0, 1, 1, 0, 0}},
    {"Noise Snare",          {3, 2, 15, 1, 3, 0, 0, 0, 0, 1, 6, 0, 0}},
    {"Noise Crash",          {3, 2, 15, 1, 10, 0, 0, 0, 0, 1, 3, 0, 0}},
    {"Metal Noise",          {3, 2, 13, 1, 5, 1, 0, 0, 0, 0, 0, 0, 0}},
    {"Pitched Noise",        {3, 2, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
    {"PAL Pulse",            {0, 2, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}},
};
inline constexpr int kPresets = static_cast<int>(sizeof(kPatches) / sizeof(kPatches[0]));
static_assert(kPresets <= 16, "at most 16 presets");

class Voice final : public studio::FolderVoice {
public:
    Voice() : blip_(kNtsc) {
        blip_.bass_freq(0);   // no high-pass in Blip_Buffer: the adapter's DC blocker does it
        apu_.output(&blip_);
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
        ch_ = -1;               // load() resets the APU, clears the buffer and triggers the channel
        for (int& v : last_) v = -1;   // load() runs again, from the first-note path
    }
    static constexpr long kNtsc = 1789773, kPal = 1662607;
    static constexpr float kGain = 5.5f / 32768.f;   // level: like the batch 2 chips and the DX7 (build notes)
    static constexpr float kLeak = .0005f;           // the DC blocker: about 4 Hz
    // One amplitude step per channel at apu volume 1.0, in Blip_Buffer's 16-bit units (Nes_Apu::volume()).
    static constexpr float kPulseUnit = static_cast<float>(.1128 / 15 * 65536);
    static constexpr float kTriangleUnit = static_cast<float>(.12765 / 15 * 65536);
    static constexpr float kNoiseUnit = static_cast<float>(.0741 / 15 * 65536);
    static constexpr int kChunk = 512;
    static int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

    void write(int addr, int data) { apu_.write_register(0, static_cast<nes_addr_t>(addr), data & 0xFF); }

    void load(const int* controls, int ma, int mb, int mc) {
        int v[kCount];
        for (int k = 0; k < kCount; ++k) v[k] = byte_choice(controls[k], kKnobs[k].n);
        // The macros (centre = as stored).
        const int ta = static_cast<int>(std::lround((ma - 128) / 64.0));
        v[kDuty] = clampi(v[kDuty] + ta, 0, 3);
        noise_offset_ = static_cast<int>(std::lround((ma - 128) / 32.0));
        v[kNoisePeriod] = clampi(v[kNoisePeriod] + noise_offset_, 0, 15);
        v[kEnvSpeed] = clampi(v[kEnvSpeed] + static_cast<int>(std::lround((mb - 128) * 8 / 128.0)), 0, 15);
        v[kVolume] = clampi(static_cast<int>(std::lround(v[kVolume] * mc / 128.0)), 0, 15);
        for (int k = 0; k < kCount; ++k) set_[k] = v[k];

        const bool retrigger = v[kChannel] != ch_ || v[kClock] != pal_;
        if (retrigger) {
            ch_ = v[kChannel];
            pal_ = v[kClock];
            apu_.reset(pal_ != 0);
            blip_.clear();
            blip_.clock_rate(static_cast<uint32_t>(pal_ ? kPal : kNtsc));
            write(0x4017, 0x40);             // 4-step frame sequence, no IRQ
            write(0x4015, 1 << ch_);          // this channel only
            hi_ = -1;
            period_ = -1;
        }
        // Length: Off halts the counter, except a non-looping decay, which runs out before the longest length.
        const int len = v[kLength];
        const bool constant = v[kEnvelope] == 0, loop = v[kEnvelope] == 2;
        const bool halt = loop || (len == 0 && constant);
        len_bits_ = (len ? kLengthIndex[len - 1] : 1) << 3;   // index 1: 254 steps
        const int ctrl = (halt ? 0x20 : 0) | (constant ? 0x10 : 0) | (constant ? v[kVolume] : v[kEnvSpeed]);
        switch (ch_) {
        case 0:
        case 1: {
            const int base = 0x4000 + ch_ * 4;
            write(base, (v[kDuty] << 6) | ctrl);
            // Sweep off still mutes low notes on the chip unless negate is set, so off writes $08 (as games do).
            const int sw = v[kSweep] == 0 ? 0x08 : 0x80 | (v[kSweepSpeed] << 4) | (v[kSweep] == 1 ? 0x08 : 0) | v[kSweepShift];
            write(base + 1, sw);
            break;
        }
        case 2:
            write(0x4008, len == 0 ? 0xFF : 0x7F);   // control (halts the length) + linear counter reload
            break;
        default:
            write(0x400C, ctrl);
            noise_reg_ = -1;
            break;
        }
        if (retrigger) {
            trigger_ = true;
            // The DC blocker starts at the channel's mean (the 2A03's outputs are 0..level): pulse at its duty
            // (a decay starts at 15), the triangle's 16 steps below zero, the noise half the time on.
            static const float kDutyFrac[4] = {1.f / 8, 2.f / 8, 4.f / 8, 6.f / 8};
            const int level = constant ? v[kVolume] : 15;
            dc_ = ch_ < 2 ? level * kDutyFrac[v[kDuty]] * kPulseUnit : ch_ == 2 ? -7.5f * kTriangleUnit : level * .5f * kNoiseUnit;
        }
    }

    void pitch(float hz) {
        const double f = hz < 1.f ? 1.0 : hz;
        const double clock = pal_ ? kPal : kNtsc;
        if (ch_ == 3) {
            int index = set_[kNoisePeriod];
            if (set_[kNoisePitch] == 0) {   // the period nearest the note: short mode's 93-step loop in tune
                const double target = std::log(clock / (f * (set_[kNoiseMode] ? 93.0 : 32.0)));
                double best = 1e9;
                for (int i = 0; i < 16; ++i) {
                    const double e = std::fabs(std::log(static_cast<double>(kNoisePeriods[i])) - target);
                    if (e < best) { best = e; index = i; }
                }
                index = clampi(index + noise_offset_, 0, 15);   // macro A
            }
            const int reg = (set_[kNoiseMode] << 7) | index;
            if (reg != noise_reg_) { noise_reg_ = reg; write(0x400E, reg); }
            if (trigger_) { trigger_ = false; write(0x400F, len_bits_); }
            return;
        }
        const int p = clampi(static_cast<int>(std::lround(clock / ((ch_ == 2 ? 32.0 : 16.0) * f) - 1.0)), 0, 2047);
        if (p == period_ && !trigger_) return;
        period_ = p;
        const int base = 0x4000 + ch_ * 4;
        write(base + 2, p & 0xFF);
        if (trigger_ || (p >> 8) != hi_) {
            hi_ = p >> 8;
            write(base + 3, len_bits_ | hi_);
            trigger_ = false;
        }
    }

    Nes_Apu apu_;
    FixedBlip<48000, 50> blip_;
    blip_sample_t tmp_[kChunk];
    int set_[kCount] = {};
    int ch_ = -1, pal_ = -1, period_ = -1, hi_ = -1, noise_reg_ = -1, len_bits_ = 0, noise_offset_ = 0;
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
        char numbers[16][4];
        const char* numberNames[16];
        char lengths[kLengths + 1][10];
        const char* lengthNames[kLengths + 1];
    };
    static const char* const kChannelNames[] = {"Pulse 1", "Pulse 2", "Triangle", "Noise"};
    static const char* const kDutyNames[] = {"12.5%", "25%", "50%", "75%"};
    static const char* const kEnvNames[] = {"Constant", "Decay", "Decay loop"};
    static const char* const kModeNames[] = {"Long", "Short (metal)"};
    static const char* const kSweepNames[] = {"Off", "Up", "Down"};
    static const char* const kPitchNames[] = {"Note", "Fixed"};
    static const char* const kClockNames[] = {"NTSC", "PAL"};
    static Tables t{};   // filled in place: the controls and presets point into it
    static const bool filled = [] {
        for (int n = 0; n < 16; ++n) {
            std::snprintf(t.numbers[n], sizeof(t.numbers[n]), "%d", n);
            t.numberNames[n] = t.numbers[n];
        }
        std::snprintf(t.lengths[0], sizeof(t.lengths[0]), "Off");
        for (int n = 0; n < kLengths; ++n) std::snprintf(t.lengths[n + 1], sizeof(t.lengths[0]), "%d ms", kLengthValue[n] * 1000 / 120);
        for (int n = 0; n <= kLengths; ++n) t.lengthNames[n] = t.lengths[n];
        for (int k = 0; k < kCount; ++k) {
            const char* const* names = t.numberNames;
            switch (k) {
            case kChannel: names = kChannelNames; break;
            case kDuty: names = kDutyNames; break;
            case kEnvelope: names = kEnvNames; break;
            case kNoiseMode: names = kModeNames; break;
            case kSweep: names = kSweepNames; break;
            case kNoisePitch: names = kPitchNames; break;
            case kLength: names = t.lengthNames; break;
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
        "NES", {"Timbre", "Envelope", "Volume"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
    };
    return i;
}

}  // namespace tw_synth_nes
