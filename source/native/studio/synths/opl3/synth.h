// OPL3: Yamaha's YMF262, the Sound Blaster 16 / AdLib Gold FM chip, which also plays as its OPL2 (YM3812, the
// AdLib card's), on ymfm (native/vendor/ymfm, BSD-3), as a TrackWerk folder synth (studio/folder_synth.h).
// Adapter: GPL-3.0-or-later.
//
// One chip per voice, one channel played: channel 1, or channels 1 and 4 joined as a 4-operator channel (the
// others are never clocked). The chip runs at its own rate (14.32 MHz / 288 = 49716 Hz) and is resampled to
// 48 kHz linearly. Chip OPL2: the OPL3 in its OPL2 mode (four waveforms, two operators) through the YM3014
// DAC's floating-point truncation, as ymfm's YM3812; chip OPL3: eight waveforms, 4-operator algorithms, 16-bit.
//   macro A  Brightness  the modulators' levels, ±18 dB; centre = as stored
//   macro B  Envelope    every rate up to 16× faster or slower; centre = as stored
//   macro C  Velocity    the carriers' level ±12 dB, the modulators' ±6 dB; centre = as stored
// Left out: the chip's tremolo and vibrato (each operator's AM / VIB switch with the global depths: the mods
// do vibrato and tremolo), the rhythm mode's five drums, the timers. A 4-operator algorithm on chip OPL2 plays
// operators 1 and 2 as a 2-operator FM pair, as the OPL2 can.
#pragma once
#include <cmath>
#include <cstdio>
#include <new>
#include "studio/folder_synth.h"
#include "studio/synth_params.h"
#include "ymfm_opl.h"

namespace tw_synth_opl3 {

struct Op { int tl, mul, ar, dr, sl, rr, ws, ksl, ksr, egt; };   // chip values; egt 1 = holds the sustain level
struct Patch { const char* name; int chip, alg, fb; Op op[4]; };

enum Field { kChip, kAlg, kFb, kTl, kMul, kWs, kAr, kDr, kSl, kRr, kKsl, kKsr, kEgt };
struct Knob { Field field; int op; const char* name; const char* group; int choices; };
inline constexpr Knob kKnobs[] = {
    {kChip, 0, "Chip", "Algorithm", 2}, {kAlg, 0, "Algorithm", "Algorithm", 6}, {kFb, 0, "Feedback", "Algorithm", 8},
    {kTl, 0, "Op 1 level", "Op 1", 64}, {kTl, 1, "Op 2 level", "Op 2", 64},
    {kTl, 2, "Op 3 level", "Op 3", 64}, {kTl, 3, "Op 4 level", "Op 4", 64},
    {kMul, 0, "Op 1 multiple", "Op 1", 16}, {kMul, 1, "Op 2 multiple", "Op 2", 16},
    {kMul, 2, "Op 3 multiple", "Op 3", 16}, {kMul, 3, "Op 4 multiple", "Op 4", 16},
    {kWs, 0, "Op 1 wave", "Op 1", 8}, {kWs, 1, "Op 2 wave", "Op 2", 8},
    {kWs, 2, "Op 3 wave", "Op 3", 8}, {kWs, 3, "Op 4 wave", "Op 4", 8},
    // hidden from here on
#define TW_OP_KNOBS(n, g)                                                                                         \
    {kAr, n, "Op " #g " attack", "Op " #g, 16}, {kDr, n, "Op " #g " decay", "Op " #g, 16},                        \
    {kSl, n, "Op " #g " sustain level", "Op " #g, 16}, {kRr, n, "Op " #g " release", "Op " #g, 16},              \
    {kKsl, n, "Op " #g " key scale level", "Op " #g, 4}, {kKsr, n, "Op " #g " key scale rate", "Op " #g, 2},     \
    {kEgt, n, "Op " #g " envelope", "Op " #g, 2},
    TW_OP_KNOBS(0, 1) TW_OP_KNOBS(1, 2) TW_OP_KNOBS(2, 3) TW_OP_KNOBS(3, 4)
#undef TW_OP_KNOBS
};
inline constexpr int kCount = static_cast<int>(sizeof(kKnobs) / sizeof(kKnobs[0]));
inline constexpr int kShown = 15;
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

// Algorithms: 2-op FM (1>2), 2-op AM (1+2), 4-op FM-FM (1>2>3>4), AM-FM (1 + 2>3>4), FM-AM (1>2 + 3>4),
// AM-AM (1 + 2>3 + 4). Carriers (bit n = op n+1), and the CNT bits of channels 1 and 4.
inline constexpr int kCarriers[6] = {2, 3, 8, 9, 10, 13};
inline constexpr int kCnt1[6] = {0, 1, 0, 1, 0, 1};
inline constexpr int kCnt4[6] = {0, 0, 0, 0, 1, 1};

// Factory sounds, made for this synth (op = {tl, mul, ar, dr, sl, rr, ws, ksl, ksr, egt}).
inline constexpr Op kOff = {63, 1, 15, 0, 0, 8, 0, 0, 0, 1};
inline constexpr Patch kPatches[] = {
    {"AdLib Piano", 0, 0, 3, {{30, 1, 15, 3, 6, 4, 0, 1, 0, 0}, {0, 1, 15, 2, 5, 3, 0, 0, 0, 0}, kOff, kOff}},
    {"Bass", 0, 0, 5, {{20, 1, 15, 4, 4, 6, 0, 0, 0, 1}, {0, 1, 15, 3, 3, 6, 0, 0, 0, 1}, kOff, kOff}},
    {"Organ", 0, 1, 0, {{10, 2, 15, 0, 0, 6, 0, 0, 0, 1}, {0, 1, 15, 0, 0, 6, 0, 0, 0, 1}, kOff, kOff}},
    {"Brass", 0, 0, 6, {{18, 1, 9, 2, 2, 5, 0, 0, 0, 1}, {0, 1, 10, 1, 1, 5, 0, 0, 0, 1}, kOff, kOff}},
    {"Harpsichord", 0, 0, 4, {{24, 4, 15, 4, 10, 6, 1, 0, 1, 0}, {2, 1, 15, 3, 7, 5, 0, 0, 1, 0}, kOff, kOff}},
    {"Marimba", 0, 0, 0, {{32, 4, 15, 6, 15, 7, 0, 0, 1, 0}, {2, 1, 15, 5, 15, 6, 0, 0, 1, 0}, kOff, kOff}},
    {"Flute", 0, 0, 0, {{44, 1, 8, 0, 0, 6, 0, 0, 0, 1}, {2, 1, 9, 0, 1, 6, 0, 0, 0, 1}, kOff, kOff}},
    {"Metal Hit", 0, 0, 7, {{0, 15, 15, 7, 15, 7, 0, 0, 0, 0}, {0, 1, 15, 6, 15, 6, 0, 0, 0, 0}, kOff, kOff}},
    {"Square Lead", 1, 0, 0, {{40, 1, 15, 0, 0, 6, 0, 0, 0, 1}, {0, 1, 15, 0, 0, 6, 6, 0, 0, 1}, kOff, kOff}},
    {"Buzz Lead", 1, 0, 5, {{22, 1, 15, 0, 0, 6, 1, 0, 0, 1}, {0, 1, 15, 1, 1, 6, 4, 0, 0, 1}, kOff, kOff}},
    {"Bell", 1, 0, 0, {{28, 7, 15, 3, 8, 3, 0, 0, 1, 0}, {0, 2, 15, 2, 6, 3, 0, 0, 1, 0}, kOff, kOff}},
    {"Reed", 1, 0, 2, {{38, 1, 10, 0, 0, 6, 0, 0, 0, 1}, {2, 1, 11, 0, 1, 6, 6, 0, 0, 1}, kOff, kOff}},
    {"E.Piano 4op", 1, 4, 2, {{40, 14, 15, 6, 15, 5, 0, 1, 1, 0}, {10, 1, 15, 3, 6, 4, 0, 0, 1, 0},
                              {30, 1, 15, 3, 6, 4, 0, 0, 1, 0}, {8, 1, 15, 2, 5, 4, 0, 0, 1, 0}}},
    {"Strings 4op", 1, 4, 3, {{32, 1, 6, 1, 1, 4, 0, 0, 0, 1}, {8, 1, 6, 1, 1, 4, 0, 0, 0, 1},
                              {34, 2, 6, 1, 1, 4, 0, 0, 0, 1}, {12, 1, 6, 1, 1, 4, 0, 0, 0, 1}}},
    {"Synth Bass 4op", 1, 2, 4, {{30, 1, 15, 4, 6, 6, 0, 0, 0, 1}, {28, 1, 15, 3, 5, 6, 0, 0, 0, 1},
                                 {24, 1, 15, 2, 4, 6, 0, 0, 0, 1}, {0, 1, 15, 2, 3, 6, 0, 0, 0, 1}}},
    {"Pulse Pad 4op", 1, 5, 2, {{12, 1, 6, 1, 2, 4, 4, 0, 0, 1}, {30, 2, 6, 1, 2, 4, 0, 0, 0, 1},
                                {8, 1, 6, 1, 2, 4, 0, 0, 0, 1}, {10, 2, 6, 1, 2, 4, 5, 0, 0, 1}}},
};
inline constexpr int kPresets = static_cast<int>(sizeof(kPatches) / sizeof(kPatches[0]));

inline int field(const Patch& p, const Knob& k) {
    const Op& o = p.op[k.op];
    switch (k.field) {
        case kChip: return p.chip;  case kAlg: return p.alg;  case kFb: return p.fb;    case kTl: return o.tl;
        case kMul: return o.mul;    case kWs: return o.ws;    case kAr: return o.ar;    case kDr: return o.dr;
        case kSl: return o.sl;      case kRr: return o.rr;    case kKsl: return o.ksl;  case kKsr: return o.ksr;
        default: return o.egt;
    }
}
inline int choice_byte(int choice, int n) { return (choice * 256 + 128) / n; }
inline int byte_choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// The chip, with access to its engine: only channels 1 and 4 are clocked and heard.
class Chip : public ymfm::ymf262 {
public:
    explicit Chip(ymfm::ymfm_interface& intf) : ymfm::ymf262(intf) {}
    // ymfm pairs channels 1 and 4 into a 4-operator channel at its next clock; a key-on written before that
    // would miss operators 3 and 4.
    void pair() { m_fm.clock(0x09); }
    float tick(bool opl2) {
        m_fm.clock(0x09);
        output_data t;
        if (opl2) {   // as ymfm's YM3812: the YM3014 DAC
            m_fm.output(t.clear(), 1, 32767, 0x09);
            t.roundtrip_fp();
            return static_cast<float>(t.data[0]) * (1.f / 4096.f);
        }
        m_fm.output(t.clear(), 0, 32767, 0x09);
        t.clamp16();
        return static_cast<float>(t.data[0]) * (1.f / 8192.f);
    }
};

class Voice final : public studio::FolderVoice {
public:
    Voice() : chip_(intf_) {
        chip_.reset();
        write(0x01, 0x20);   // waveform select on (OPL2 mode)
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
            write(0x01, 0x20);
            four_ = freq_ = -1;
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
            while (phase_ >= 1.f) { prev_ = cur_; cur_ = chip_.tick(opl2_); phase_ -= 1.f; }
            // The card's output coupling: a DC blocker (about 4 Hz), as FM at 1:1 ratios carries DC.
            const float x = prev_ + (cur_ - prev_) * phase_;
            dc_ = x - x1_ + .9995f * dc_;
            x1_ = x;
            out[i] = dc_ * kGain;
            phase_ += kStep;
        }
    }

private:
    static constexpr double kRate = 14318181.0 / 288.0;   // 49716 Hz
    static constexpr float kStep = static_cast<float>(kRate / 48000.0);
    static constexpr float kGain = .7f;
    static constexpr int kOpReg[4] = {0x00, 0x03, 0x08, 0x0B};   // ops 1, 2 (channel 1), 3, 4 (channel 4)
    static int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

    void write(int reg, int data) {
        chip_.write(reg >= 0x100 ? 2 : 0, static_cast<uint8_t>(reg));
        chip_.write(reg >= 0x100 ? 3 : 1, static_cast<uint8_t>(data));
    }
    int value(const int* controls, Field f, int op) const {
        for (int i = 0; i < kCount; ++i)
            if (kKnobs[i].field == f && kKnobs[i].op == op) return byte_choice(controls[i], kKnobs[i].choices);
        return 0;
    }
    void load(const int* controls, int ma, int mb, int mc) {
        opl2_ = value(controls, kChip, 0) == 0;
        int alg = value(controls, kAlg, 0);
        if (opl2_ && alg >= 2) alg = 0;   // the OPL2 has no 4-operator channels
        const bool four = alg >= 2;
        write(0x105, opl2_ ? 0 : 1);
        write(0x104, four ? 1 : 0);
        if (four != four_) {   // newly paired or split: key the channel's operators on again
            four_ = four;
            chip_.pair();
            freq_ = -1;
        }
        const int bright = static_cast<int>(std::lround((128 - ma) * 24 / 128.0));
        const int rate = static_cast<int>(std::lround((mb - 128) * 4 / 128.0));
        const int vel = static_cast<int>(std::lround((128 - mc) * 16 / 128.0));
        for (int n = 0; n < 4; ++n) {
            const bool carrier = (kCarriers[alg] >> n) & 1;
            const int r = kOpReg[n];
            const auto r4 = [&](int v) { return v == 0 ? 0 : clampi(v - rate, 1, 15); };
            const int tl = value(controls, kTl, n) + (carrier ? vel : vel / 2 + bright);
            write(0x20 + r, (value(controls, kEgt, n) << 5) | (value(controls, kKsr, n) << 4) | value(controls, kMul, n));
            write(0x40 + r, (value(controls, kKsl, n) << 6) | clampi(n >= 2 && !four ? 63 : tl, 0, 63));
            write(0x60 + r, (r4(value(controls, kAr, n)) << 4) | r4(value(controls, kDr, n)));
            write(0x80 + r, (value(controls, kSl, n) << 4) | std::max(released_ ? 1 : 0, r4(value(controls, kRr, n))));   // 0 would never end
            write(0xE0 + r, value(controls, kWs, n) & (opl2_ ? 3 : 7));
        }
        write(0xC0, 0x30 | (value(controls, kFb, 0) << 1) | kCnt1[alg]);   // outputs A and B
        write(0xC3, 0x30 | kCnt4[alg]);
    }
    void pitch(float hz) {
        double fnum = (hz < 1.f ? 1.0 : hz) * 1048576.0 / kRate;   // 2^20: block 0
        int block = 0;
        while (fnum >= 1023.5 && block < 7) { fnum *= .5; ++block; }
        const int fn = clampi(static_cast<int>(std::lround(fnum)), 0, 1023);
        const int word = (block << 10) | fn;
        if (word != freq_) {
            freq_ = word;
            write(0xA0, fn & 0xFF);
            write(0xB0, (released_ ? 0 : 0x20) | (block << 2) | (fn >> 8));   // key on or off
        }
    }

    ymfm::ymfm_interface intf_;
    Chip chip_;
    float phase_ = 1.f, prev_ = 0.f, cur_ = 0.f, x1_ = 0.f, dc_ = 0.f;
    int freq_ = -1;
    bool strike_ = false, released_ = false;
    bool opl2_ = true;
    int four_ = -1;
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
    static const char* const kChipNames[] = {"OPL2", "OPL3"};
    static const char* const kAlgNames[] = {"2-op FM: 1>2", "2-op AM: 1+2", "4-op FM-FM: 1>2>3>4",
                                            "4-op AM-FM: 1 + 2>3>4", "4-op FM-AM: 1>2 + 3>4", "4-op AM-AM: 1 + 2>3 + 4"};
    static const char* const kWaveNames[] = {"Sine", "Half sine", "Abs sine", "Quarter sine",
                                             "Alt sine (OPL3)", "Camel sine (OPL3)", "Square (OPL3)", "Log saw (OPL3)"};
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
            const char* const* names = k.field == kChip ? kChipNames : k.field == kAlg ? kAlgNames
                                     : k.field == kWs ? kWaveNames : k.field == kEgt ? kEgtNames
                                     : k.field == kKsr ? kSwitch : t.numberNames;
            t.controls[i] = {k.name, k.group, "", choice_byte(field(kPatches[0], k), k.choices), k.choices, names};
        }
        for (int p = 0; p < kPresets; ++p) {
            for (int i = 0; i < kCount; ++i) t.values[p][i] = choice_byte(field(kPatches[p], kKnobs[i]), kKnobs[i].choices);
            t.presets[p] = {kPatches[p].name, {128, 128, 128}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "OPL3", {"Brightness", "Envelope", "Velocity"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,   // plays its own release
    };
    return i;
}

}  // namespace tw_synth_opl3
