// SN76489: Texas Instruments' PSG (Sega Master System, Game Gear, Mega Drive, BBC Micro, ColecoVision), on
// Mitsutaka Okazaki's emu76489 (upstream/, MIT), as a TrackWerk folder synth (studio/folder_synth.h).
// Adapter: GPL-3.0-or-later.
//
// One chip per voice: tone 1 plays the note, or the noise does (periodic or white, at one of its three fixed
// rates or driven by tone 3 at the note, the Master System's tuned-noise trick, tone 3 itself silent). Tone 2 can
// double the note, detuned, as Master System tunes do. emu76489 steps the chip at clock / 16 and the voice averages
// those steps down to 48 kHz. The chip has no envelope: its 16 levels of 2 dB are the knob and the macros.
//   macro A  Noise   the noise pitch: following the note ±12 semitones, or the fixed rate ±1; centre = as stored
//   macro B  Detune  the second tone ±25 cents; centre = as stored (from Off, it turns the second tone on)
//   macro C  Volume  ±8 steps of 2 dB; centre = as stored
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <new>
#include "studio/folder_synth.h"
#include "studio/synth_params.h"

namespace tw_emu76489 {
#include "upstream/emu76489.h"
}

namespace tw_synth_sn76489 {

enum K { kChannel, kVolume, kNoiseType, kNoisePitch, kDetune, kClock, kCount };
inline constexpr int kShown = kClock;   // channel .. detune
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

inline constexpr int kDetunes = 26;   // Off, then 2..50 cents
inline constexpr double kClocks[3] = {3579545.0, 3546893.0, 4000000.0};

struct Knob { const char* name; const char* group; int n; };
inline constexpr Knob kKnobs[kCount] = {
    {"Channel", "Channel", 2}, {"Volume", "Channel", 16}, {"Noise type", "Noise", 2}, {"Noise pitch", "Noise", 4},
    {"Detune", "Channel", kDetunes},
    // hidden from here on
    {"Clock", "Chip", 3},
};
inline int choice_byte(int choice, int n) { return (choice * 256 + 128) / n; }
inline int byte_choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// Presets (choice numbers, in the knobs' order): Master System, Game Gear and BBC Micro sounds.
struct Patch { const char* name; int v[kCount]; };
//                            ch vol nt np det clk
inline constexpr Patch kPatches[] = {
    {"Square Lead",          {0, 14, 0, 0, 0, 0}},
    {"Detuned Lead",         {0, 14, 0, 0, 4, 0}},
    {"Chorus Pad",           {0, 12, 0, 0, 10, 0}},
    {"Soft Square",          {0, 9, 0, 0, 0, 0}},
    {"Periodic Bass",        {1, 15, 0, 0, 0, 0}},
    {"Buzz Lead",            {1, 13, 0, 0, 0, 0}},
    {"Tuned Noise",          {1, 13, 1, 0, 0, 0}},
    {"Noise Hat",            {1, 12, 1, 1, 0, 0}},
    {"Noise Snare",          {1, 14, 1, 2, 0, 0}},
    {"Noise Rumble",         {1, 14, 1, 3, 0, 0}},
    {"Periodic Hum",         {1, 13, 0, 2, 0, 0}},
    {"PAL Lead",             {0, 14, 0, 0, 0, 1}},
    {"BBC Beep",             {0, 14, 0, 0, 0, 2}},
    {"BBC Chorus",           {0, 13, 0, 0, 6, 2}},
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
            // The output coupling: a DC blocker (about 4 Hz), pre-charged with the sound's mean at the start.
            // One chip step per SNG_calc (rate = clock / 16), averaged over the output period: emu76489's own
            // converter keeps one raw step per frame, so the square edges alias into hiss on high notes.
            sub_ += step_;
            const int n = static_cast<int>(sub_);
            sub_ -= n;
            int32_t sum = 0;
            for (int k = 0; k < n; ++k) sum += tw_emu76489::SNG_calc(&sng_);
            const float x = static_cast<float>(sum) / static_cast<float>(n > 0 ? n : 1);
            out[i] = (x - dc_) * kGain;
            dc_ += (x - dc_) * kLeak;
        }
    }

private:
    void restart() {
        clock_ = -1;            // load() resets the chip and sets it up
        ch_ = -1;               // and pre-charges the DC blocker
        for (int& v : last_) v = -1;   // load() runs again, from the first-note path
    }
    static constexpr float kGain = .55f / 2040.f;  // a full-level square ±.55 (level: build notes)
    static constexpr float kLeak = .0005f;         // the DC blocker: about 4 Hz
    static int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

    void write(int data) { tw_emu76489::SNG_writeIO(&sng_, static_cast<uint32_t>(data & 0xFF)); }
    void period(int ch, int n) {   // a tone channel's 10-bit period
        write(0x80 | (ch << 5) | (n & 0x0F));
        write((n >> 4) & 0x3F);
    }

    void load(const int* controls, int ma, int mb, int mc) {
        int v[kCount];
        for (int k = 0; k < kCount; ++k) v[k] = byte_choice(controls[k], kKnobs[k].n);
        // The macros (centre = as stored).
        semis_ = (ma - 128) * 12.0 / 128.0;
        const int rate = v[kNoisePitch] == 0 ? 0 : clampi(v[kNoisePitch] + static_cast<int>(std::lround((ma - 128) / 128.0)), 1, 3);
        cents_ = v[kDetune] == 0 ? 0.0 : v[kDetune] * 2.0;
        cents_ += (mb - 128) * 25.0 / 128.0;
        if (cents_ < 0.0) cents_ = 0.0;
        const bool second = cents_ > .5 && v[kChannel] == 0;
        int vol = clampi(v[kVolume] + static_cast<int>(std::lround((mc - 128) / 16.0)), 0, 15);
        if (second) vol = clampi(vol - 3, 0, 15);   // two tones: each 6 dB down, so the pair is as loud as one
        for (int k = 0; k < kCount; ++k) set_[k] = v[k];

        const bool fresh = v[kClock] != clock_;
        if (fresh) {   // set up as SNG_new() does, in the voice's own memory
            clock_ = v[kClock];
            sng_.clk = static_cast<uint32_t>(kClocks[clock_]);
            sng_.rate = sng_.clk / 16;                // each SNG_calc is one chip step; render() averages them
            tw_emu76489::SNG_set_quality(&sng_, 1);
            step_ = static_cast<double>(sng_.clk) / (16.0 * 48000.0);
            tw_emu76489::SNG_reset(&sng_);
            noise_ = n0_ = n1_ = n2_ = -1;
            ch_ = -1;
        }
        const int att = 15 - vol;
        const bool tone = v[kChannel] == 0;
        write(0x90 | (tone ? att : 15));                    // tone 1
        write(0xB0 | (second ? att : 15));                  // tone 2: the detuned double
        write(0xD0 | 15);                                   // tone 3: silent (it may drive the noise)
        write(0xF0 | (tone ? 15 : att));                    // noise
        const int noise = (v[kNoiseType] << 2) | (rate == 0 ? 3 : rate - 1);
        if (!tone && noise != noise_) { noise_ = noise; write(0xE0 | noise); }   // resets its shift register
        second_ = second;
        if (ch_ != v[kChannel]) {
            ch_ = v[kChannel];
            // The DC blocker starts at the sound's mean: a tone or white noise is on half the time, periodic noise
            // one shift in 16.
            static const int kLevel[16] = {0xff, 0xcb, 0xa1, 0x80, 0x65, 0x50, 0x40, 0x33, 0x28, 0x20, 0x19, 0x14, 0x10, 0x0c, 0x0a, 0x00};
            const float on = tone || v[kNoiseType] ? .5f : 1.f / 16.f;
            dc_ = kLevel[att] * 16 * on * (second ? 2.f : 1.f);   // emu76489's voltbl, << 4
        }
    }

    void pitch(float hz) {
        const double f = hz < 1.f ? 1.0 : hz, clock = kClocks[clock_];
        if (set_[kChannel] == 0) {
            const int n = clampi(static_cast<int>(std::lround(clock / (32.0 * f))), 1, 1023);
            if (n != n0_) { n0_ = n; period(0, n); }
            const int n1 = second_ ? clampi(static_cast<int>(std::lround(clock / (32.0 * f * std::pow(2.0, cents_ / 1200.0)))), 1, 1023) : 0;
            if (n1 != n1_) { n1_ = n1; period(1, n1); }
            return;
        }
        // Noise driven by tone 3: periodic noise loops 16 shifts, so its pitch is clock / (256 n); white noise
        // shifts at 32× the note.
        const double g = f * std::pow(2.0, semis_ / 12.0);
        const int n = clampi(static_cast<int>(std::lround(clock / ((set_[kNoiseType] ? 512.0 : 256.0) * g))), 1, 1023);
        if (n != n2_) { n2_ = n; period(2, n); }
    }

    tw_emu76489::SNG sng_;
    int set_[kCount] = {};
    int clock_ = -1, ch_ = -1, noise_ = -1, n0_ = -1, n1_ = -1, n2_ = -1;
    double semis_ = 0.0, cents_ = 0.0;
    bool second_ = false;
    float dc_ = 0.f;
    double step_ = 1.0, sub_ = 0.0;   // chip steps per output sample, and the carried fraction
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
        char detunes[kDetunes][12];
        const char* detuneNames[kDetunes];
    };
    static const char* const kChannelNames[] = {"Tone", "Noise"};
    static const char* const kTypeNames[] = {"Periodic", "White"};
    static const char* const kPitchNames[] = {"Note (tone 3)", "High", "Mid", "Low"};
    static const char* const kClockNames[] = {"NTSC 3.58 MHz", "PAL 3.55 MHz", "BBC Micro 4 MHz"};
    static Tables t{};   // filled in place: the controls and presets point into it
    static const bool filled = [] {
        for (int n = 0; n < 16; ++n) {
            std::snprintf(t.numbers[n], sizeof(t.numbers[n]), "%d", n);
            t.numberNames[n] = t.numbers[n];
        }
        std::snprintf(t.detunes[0], sizeof(t.detunes[0]), "Off");
        for (int n = 1; n < kDetunes; ++n) std::snprintf(t.detunes[n], sizeof(t.detunes[n]), "%d cents", n * 2);
        for (int n = 0; n < kDetunes; ++n) t.detuneNames[n] = t.detunes[n];
        for (int k = 0; k < kCount; ++k) {
            const char* const* names = t.numberNames;
            switch (k) {
            case kChannel: names = kChannelNames; break;
            case kNoiseType: names = kTypeNames; break;
            case kNoisePitch: names = kPitchNames; break;
            case kDetune: names = t.detuneNames; break;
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
        "SN76489", {"Noise", "Detune", "Volume"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
    };
    return i;
}

}  // namespace tw_synth_sn76489
