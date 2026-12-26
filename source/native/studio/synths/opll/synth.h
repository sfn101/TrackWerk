// OPLL: Yamaha's YM2413 (MSX-MUSIC, the Master System's FM unit) and Konami's VRC7 (the NES cartridge chip built
// on it), on ymfm (native/vendor/ymfm, BSD-3), as a TrackWerk folder synth (studio/folder_synth.h).
// Adapter: GPL-3.0-or-later.
//
// One chip per voice, one channel played (the others are never clocked). The chip runs at its own rate
// (3.58 MHz / 72 = 49716 Hz) and is resampled to 48 kHz linearly; its 9-bit DAC is kept. The OPLL plays one
// custom instrument or one of its 15 built-in ones; here every instrument is played through the custom slot,
// loaded with the built-in one's bytes, so the macros reach the built-in instruments too (the chip reads both
// the same way). The two chips differ only in that ROM.
//   macro A  Brightness  the modulator's level, ±18 dB; centre = as stored
//   macro B  Envelope    every rate up to 16× faster or slower; centre = as stored
//   macro C  Velocity    the channel volume (down to -12 dB) and the modulator ±6 dB; centre = as stored
//   Instrument  Custom (the operator knobs play) or a built-in one (the knobs then rest)
// Kept: each operator's AM and VIB switches (the chip's fixed tremolo and vibrato are part of its built-in
// instruments). Left out: the rhythm mode's five drums.
#pragma once
#include <cmath>
#include <cstdio>
#include <new>
#include "studio/folder_synth.h"
#include "studio/synth_params.h"
#include "ymfm_opl.h"

namespace tw_synth_opll {

// The built-in instruments 1..15, as ymfm has them (ymfm_opl.cpp, ym2413 / ds1001 s_default_instruments: dumps by
// David Viens and Hubert Lamontagne). ymfm keeps them private, so they are copied here.
inline constexpr unsigned char kRom[2][15][8] = {
    {{0x71, 0x61, 0x1E, 0x17, 0xEF, 0x7F, 0x00, 0x17}, {0x13, 0x41, 0x1A, 0x0D, 0xF8, 0xF7, 0x23, 0x13},
     {0x13, 0x01, 0x99, 0x00, 0xF2, 0xC4, 0x11, 0x23}, {0x31, 0x61, 0x0E, 0x07, 0x98, 0x64, 0x70, 0x27},
     {0x22, 0x21, 0x1E, 0x06, 0xBF, 0x76, 0x00, 0x28}, {0x31, 0x22, 0x16, 0x05, 0xE0, 0x71, 0x0F, 0x18},
     {0x21, 0x61, 0x1D, 0x07, 0x82, 0x8F, 0x10, 0x07}, {0x23, 0x21, 0x2D, 0x14, 0xFF, 0x7F, 0x00, 0x07},
     {0x41, 0x61, 0x1B, 0x06, 0x64, 0x65, 0x10, 0x17}, {0x61, 0x61, 0x0B, 0x18, 0x85, 0xFF, 0x81, 0x07},
     {0x13, 0x01, 0x83, 0x11, 0xFA, 0xE4, 0x10, 0x04}, {0x17, 0x81, 0x23, 0x07, 0xF8, 0xF8, 0x22, 0x12},
     {0x61, 0x50, 0x0C, 0x05, 0xF2, 0xF5, 0x29, 0x42}, {0x01, 0x01, 0x54, 0x03, 0xC3, 0x92, 0x03, 0x02},
     {0x41, 0x41, 0x89, 0x03, 0xF1, 0xE5, 0x11, 0x13}},
    {{0x03, 0x21, 0x05, 0x06, 0xC8, 0x81, 0x42, 0x27}, {0x13, 0x41, 0x14, 0x0D, 0xF8, 0xF7, 0x23, 0x12},
     {0x31, 0x11, 0x08, 0x08, 0xFA, 0xC2, 0x28, 0x22}, {0x31, 0x61, 0x0C, 0x07, 0xF8, 0x64, 0x60, 0x27},
     {0x22, 0x21, 0x1E, 0x06, 0xFF, 0x76, 0x00, 0x28}, {0x02, 0x01, 0x05, 0x00, 0xAC, 0xF2, 0x03, 0x02},
     {0x21, 0x61, 0x1D, 0x07, 0x82, 0x8F, 0x10, 0x07}, {0x23, 0x21, 0x22, 0x17, 0xFF, 0x73, 0x00, 0x17},
     {0x15, 0x11, 0x25, 0x00, 0x41, 0x71, 0x00, 0xF1}, {0x95, 0x01, 0x10, 0x0F, 0xB8, 0xAA, 0x50, 0x02},
     {0x17, 0xC1, 0x5E, 0x07, 0xFA, 0xF8, 0x22, 0x12}, {0x71, 0x23, 0x11, 0x06, 0x65, 0x74, 0x10, 0x16},
     {0x01, 0x02, 0xD3, 0x05, 0xF3, 0x92, 0x83, 0xF2}, {0x61, 0x63, 0x0C, 0x00, 0xA4, 0xFF, 0x30, 0x06},
     {0x21, 0x62, 0x0D, 0x00, 0xA1, 0xFF, 0x50, 0x08}}};

// A preset: the chip, the instrument (0 = Custom), and for Custom its eight instrument bytes.
struct Patch { const char* name; int chip, inst; unsigned char bytes[8]; };
inline constexpr Patch kPatches[] = {
    {"Violin", 0, 1, {}},       {"Guitar", 0, 2, {}},      {"Piano", 0, 3, {}},       {"Flute", 0, 4, {}},
    {"Clarinet", 0, 5, {}},     {"Trumpet", 0, 7, {}},     {"Organ", 0, 8, {}},       {"Synth Bass", 0, 13, {}},
    {"VRC7 Buzzy Bell", 1, 1, {}}, {"VRC7 Wurly", 1, 3, {}}, {"VRC7 Synth", 1, 6, {}}, {"VRC7 Bells", 1, 9, {}},
    {"VRC7 Fretless", 1, 13, {}},  {"VRC7 Sweep", 1, 15, {}},
    // made for the knobs: a half-sine square-ish lead and a plucked bass
    {"Half Lead", 0, 0, {0x21, 0x21, 0x1C, 0x1D, 0xF0, 0xF0, 0x0F, 0x0F}},
    {"Pluck Bass", 0, 0, {0x01, 0x01, 0x18, 0x05, 0xF6, 0xF4, 0x45, 0x55}},
    // the rest of both chips' instruments
    {"Oboe", 0, 6, {}},         {"Horn", 0, 9, {}},        {"Synth", 0, 10, {}},      {"Harpsichord", 0, 11, {}},
    {"Vibraphone", 0, 12, {}},  {"Acoustic Bass", 0, 14, {}}, {"E.Guitar", 0, 15, {}},
    {"VRC7 Guitar", 1, 2, {}},  {"VRC7 Flute", 1, 4, {}},  {"VRC7 Clarinet", 1, 5, {}}, {"VRC7 Trumpet", 1, 7, {}},
    {"VRC7 Organ", 1, 8, {}},   {"VRC7 Vibes", 1, 10, {}}, {"VRC7 Vibraphone", 1, 11, {}}, {"VRC7 Tutti", 1, 12, {}},
    {"VRC7 Synth Bass", 1, 14, {}},
};
inline constexpr int kPresets = static_cast<int>(sizeof(kPatches) / sizeof(kPatches[0]));

// Knobs: each a bit field of the eight instrument bytes (byte, shift, width), or the chip / instrument choice.
enum Field { kChip, kInst, kBits };
struct Knob { Field field; int byte, shift, bits; const char* name; const char* group; };
inline constexpr Knob kKnobs[] = {
    {kChip, 0, 0, 1, "Chip", "Instrument"}, {kInst, 0, 0, 4, "Instrument", "Instrument"},
    {kBits, 2, 0, 6, "Mod level", "Modulator"}, {kBits, 3, 0, 3, "Feedback", "Modulator"},
    {kBits, 0, 0, 4, "Mod multiple", "Modulator"}, {kBits, 1, 0, 4, "Car multiple", "Carrier"},
    {kBits, 3, 3, 1, "Mod wave", "Modulator"}, {kBits, 3, 4, 1, "Car wave", "Carrier"},
    // hidden from here on
    {kBits, 4, 4, 4, "Mod attack", "Modulator"}, {kBits, 4, 0, 4, "Mod decay", "Modulator"},
    {kBits, 6, 4, 4, "Mod sustain level", "Modulator"}, {kBits, 6, 0, 4, "Mod release", "Modulator"},
    {kBits, 0, 5, 1, "Mod envelope", "Modulator"}, {kBits, 0, 4, 1, "Mod key scale rate", "Modulator"},
    {kBits, 2, 6, 2, "Mod key scale level", "Modulator"}, {kBits, 0, 7, 1, "Mod tremolo", "Modulator"},
    {kBits, 0, 6, 1, "Mod vibrato", "Modulator"},
    {kBits, 5, 4, 4, "Car attack", "Carrier"}, {kBits, 5, 0, 4, "Car decay", "Carrier"},
    {kBits, 7, 4, 4, "Car sustain level", "Carrier"}, {kBits, 7, 0, 4, "Car release", "Carrier"},
    {kBits, 1, 5, 1, "Car envelope", "Carrier"}, {kBits, 1, 4, 1, "Car key scale rate", "Carrier"},
    {kBits, 3, 6, 2, "Car key scale level", "Carrier"}, {kBits, 1, 7, 1, "Car tremolo", "Carrier"},
    {kBits, 1, 6, 1, "Car vibrato", "Carrier"},
};
inline constexpr int kCount = static_cast<int>(sizeof(kKnobs) / sizeof(kKnobs[0]));
inline constexpr int kShown = 8;
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

inline int choices(const Knob& k) { return k.field == kChip ? 2 : k.field == kInst ? 16 : 1 << k.bits; }
inline int choice_byte(int choice, int n) { return (choice * 256 + 128) / n; }
inline int byte_choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
// The eight bytes a preset plays: its own, or its built-in instrument's.
inline const unsigned char* patch_bytes(const Patch& p) { return p.inst ? kRom[p.chip][p.inst - 1] : p.bytes; }
inline int field(const Patch& p, const Knob& k) {
    if (k.field == kChip) return p.chip;
    if (k.field == kInst) return p.inst;
    return (patch_bytes(p)[k.byte] >> k.shift) & ((1 << k.bits) - 1);
}

// The chip, with access to its engine: only channel 1 is clocked and heard.
class Chip : public ymfm::ym2413 {
public:
    explicit Chip(ymfm::ymfm_interface& intf) : ymfm::ym2413(intf) {}
    float tick() {
        m_fm.clock(1);
        output_data t;
        m_fm.output(t.clear(), 5, 256, 1);   // the OPLL's 9-bit DAC
        return static_cast<float>(t.data[0]) * (1.f / 256.f);
    }
};

class Voice final : public studio::FolderVoice {
public:
    Voice() : chip_(intf_) {
        chip_.reset();
        for (int& v : last_) v = -1;
    }
    // A new note starts on a silent chip, as on a free channel: its attack climbs from zero.
    void start(float) override { strike_ = true; released_ = false; }
    void release() override { released_ = true; last_[0] = -1; freq_ = -1; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        const int ma = to_byte(a), mb = to_byte(b), mc = to_byte(c);
        if (strike_) {
            strike_ = false;
            chip_.reset();
            prev_ = cur_ = x1_ = dc_ = 0.f;
            freq_ = -1;
            for (int& v : last_) v = -1;
        }
        bool changed = ma != last_[kCount] || mb != last_[kCount + 1] || mc != last_[kCount + 2];
        for (int i = 0; i < kCount && !changed; ++i) changed = controls[i] != last_[i];
        if (changed) {
            for (int i = 0; i < kCount; ++i) last_[i] = controls[i];
            last_[kCount] = ma; last_[kCount + 1] = mb; last_[kCount + 2] = mc;
            load(controls, ma, mb, mc);
        }
        pitch(hz);
        for (int i = 0; i < frames; ++i) {
            while (phase_ >= 1.f) { prev_ = cur_; cur_ = chip_.tick(); phase_ -= 1.f; }
            // The output coupling: a DC blocker (about 4 Hz), as FM at 1:1 ratios carries DC.
            const float x = prev_ + (cur_ - prev_) * phase_;
            dc_ = x - x1_ + .9995f * dc_;
            x1_ = x;
            out[i] = dc_ * kGain;
            phase_ += kStep;
        }
    }

private:
    static constexpr double kRate = 3579545.0 / 72.0;   // 49716 Hz
    static constexpr float kStep = static_cast<float>(kRate / 48000.0);
    static constexpr float kGain = .7f;
    static int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

    void write(int reg, int data) {
        chip_.write(0, static_cast<uint8_t>(reg));
        chip_.write(1, static_cast<uint8_t>(data));
    }
    void load(const int* controls, int ma, int mb, int mc) {
        const int chip = byte_choice(controls[0], 2), inst = byte_choice(controls[1], 16);
        unsigned char b[8] = {0, 0, 0, 0, 0, 0, 0, 0};
        if (inst > 0) {
            for (int k = 0; k < 8; ++k) b[k] = kRom[chip][inst - 1][k];
        } else {
            for (int i = 2; i < kCount; ++i) {
                const Knob& k = kKnobs[i];
                b[k.byte] = static_cast<unsigned char>(b[k.byte] | (byte_choice(controls[i], 1 << k.bits) << k.shift));
            }
        }
        // The macros on the bytes: the modulator's level, every rate, the channel volume.
        const int bright = static_cast<int>(std::lround((128 - ma) * 24 / 128.0));
        const int rate = static_cast<int>(std::lround((mb - 128) * 4 / 128.0));
        const int vel = static_cast<int>(std::lround((128 - mc) * 8 / 128.0));
        b[2] = static_cast<unsigned char>((b[2] & 0xC0) | clampi((b[2] & 0x3F) + bright + vel, 0, 63));
        const auto rr = [&](int v) { return v == 0 ? 0 : clampi(v - rate, 1, 15); };
        for (int k = 4; k < 8; ++k) {
            const int hi = k < 6 ? rr(b[k] >> 4) : b[k] >> 4;   // attack, decay; sustain level stays
            b[k] = static_cast<unsigned char>((hi << 4) | rr(b[k] & 15));
            if (released_ && k >= 6 && (b[k] & 15) == 0) b[k] |= 1;   // a release of 0 would never end
        }
        for (int k = 0; k < 8; ++k) write(k, b[k]);
        write(0x30, clampi((128 - mc) * 4 / 128, 0, 15));   // instrument 0 (custom), volume
    }
    void pitch(float hz) {
        double fnum = (hz < 1.f ? 1.0 : hz) * 524288.0 / kRate;   // 2^19: block 0
        int block = 0;
        while (fnum >= 511.5 && block < 7) { fnum *= .5; ++block; }
        const int fn = clampi(static_cast<int>(std::lround(fnum)), 0, 511);
        const int word = (block << 9) | fn;
        if (word != freq_) {
            freq_ = word;
            write(0x10, fn & 0xFF);
            write(0x20, (released_ ? 0 : 0x10) | (block << 1) | (fn >> 8));   // key on or off
        }
    }

    ymfm::ymfm_interface intf_;
    Chip chip_;
    float phase_ = 1.f, prev_ = 0.f, cur_ = 0.f, x1_ = 0.f, dc_ = 0.f;
    int freq_ = -1;
    bool strike_ = false, released_ = false;
    int last_[kCount + 3];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
        char numbers[64][4];
        const char* numberNames[64];
    };
    static const char* const kChipNames[] = {"OPLL (YM2413)", "VRC7"};
    static const char* const kInstNames[] = {"Custom", "1 Violin / Buzzy Bell", "2 Guitar", "3 Piano / Wurly",
        "4 Flute", "5 Clarinet", "6 Oboe / Synth", "7 Trumpet", "8 Organ", "9 Horn / Bells", "10 Synth / Vibes",
        "11 Harpsichord / Vibraphone", "12 Vibraphone / Tutti", "13 Synth Bass / Fretless", "14 Acoustic Bass / Synth Bass",
        "15 E.Guitar / Sweep"};
    static const char* const kWaveNames[] = {"Sine", "Half sine"};
    static const char* const kEgtNames[] = {"Decays", "Holds"};
    static const char* const kSwitch[] = {"Off", "On"};
    static Tables t{};   // filled in place: the controls and presets point into it
    static const bool filled = [] {
        for (int n = 0; n < 64; ++n) {
            std::snprintf(t.numbers[n], sizeof(t.numbers[n]), "%d", n);
            t.numberNames[n] = t.numbers[n];
        }
        for (int i = 0; i < kCount; ++i) {
            const Knob& k = kKnobs[i];
            const bool wave = k.field == kBits && k.byte == 3 && (k.shift == 3 || k.shift == 4);
            const bool egt = k.field == kBits && k.byte < 2 && k.shift == 5;
            const bool sw = k.field == kBits && k.byte < 2 && (k.shift == 4 || k.shift >= 6);
            const char* const* names = k.field == kChip ? kChipNames : k.field == kInst ? kInstNames : wave ? kWaveNames
                                     : egt ? kEgtNames : sw ? kSwitch : t.numberNames;
            t.controls[i] = {k.name, k.group, "", choice_byte(field(kPatches[0], k), choices(k)), choices(k), names};
        }
        for (int p = 0; p < kPresets; ++p) {
            for (int i = 0; i < kCount; ++i) t.values[p][i] = choice_byte(field(kPatches[p], kKnobs[i]), choices(kKnobs[i]));
            t.presets[p] = {kPatches[p].name, {128, 128, 128}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "OPLL", {"Brightness", "Envelope", "Velocity"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,   // plays its own release
    };
    return i;
}

}  // namespace tw_synth_opll
