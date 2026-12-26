// YM2612: the Sega Mega Drive / Genesis FM chip (OPN2), on ymfm (native/vendor/ymfm, BSD-3), as a TrackWerk
// folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// One chip per voice, one of its six channels played (the others are never clocked). The chip runs at its own
// rate (7.67 MHz / 144 = 53267 Hz) and is resampled to 48 kHz linearly. Its 9-bit DAC and the YM2612's
// crossover step ("ladder effect") are kept: that grit is the Genesis sound.
//   macro A  Brightness  the modulators' levels, ±18 dB; centre = as stored
//   macro B  Envelope    every rate up to 16× faster or slower; centre = as stored
//   macro C  Velocity    the carriers' level ±12 dB, the modulators' ±6 dB; centre = as stored
// Left out: the global LFO (with each operator's AM switch and the channel's AMS / PMS: the mods do vibrato
// and tremolo), channel 3's per-operator frequencies, the DAC sample channel, CSM and the timers.
#pragma once
#include <cmath>
#include <cstdio>
#include <new>
#include "studio/folder_synth.h"
#include "studio/synth_params.h"
#include "ymfm_opn.h"

namespace tw_synth_ym2612 {

struct Op { int tl, mul, ar, dr, sr, sl, rr, dt, ks, ssg; };   // chip values; ssg 0 = off, 8..15
struct Patch { const char* name; int alg, fb; Op op[4]; };       // op[] in algorithm order S1..S4

// Knobs: for each, which field and its number of chip values (the knob shows the chip's own numbers).
enum Field { kAlg, kFb, kTl, kMul, kAr, kDr, kSr, kSl, kRr, kDt, kKs, kSsg };
struct Knob { Field field; int op; const char* name; const char* group; int choices; };
inline constexpr Knob kKnobs[] = {
    {kAlg, 0, "Algorithm", "Algorithm", 8}, {kFb, 0, "Feedback", "Algorithm", 8},
    {kTl, 0, "Op 1 level", "Op 1", 128}, {kTl, 1, "Op 2 level", "Op 2", 128},
    {kTl, 2, "Op 3 level", "Op 3", 128}, {kTl, 3, "Op 4 level", "Op 4", 128},
    {kMul, 0, "Op 1 multiple", "Op 1", 16}, {kMul, 1, "Op 2 multiple", "Op 2", 16},
    {kMul, 2, "Op 3 multiple", "Op 3", 16}, {kMul, 3, "Op 4 multiple", "Op 4", 16},
    // hidden from here on
#define TW_OP_KNOBS(n, g)                                                                                         \
    {kAr, n, "Op " #g " attack", "Op " #g, 32}, {kDr, n, "Op " #g " decay", "Op " #g, 32},                        \
    {kSl, n, "Op " #g " sustain level", "Op " #g, 16}, {kSr, n, "Op " #g " sustain rate", "Op " #g, 32},          \
    {kRr, n, "Op " #g " release", "Op " #g, 16}, {kDt, n, "Op " #g " detune", "Op " #g, 8},                      \
    {kKs, n, "Op " #g " rate scaling", "Op " #g, 4}, {kSsg, n, "Op " #g " SSG-EG", "Op " #g, 9},
    TW_OP_KNOBS(0, 1) TW_OP_KNOBS(1, 2) TW_OP_KNOBS(2, 3) TW_OP_KNOBS(3, 4)
#undef TW_OP_KNOBS
};
inline constexpr int kCount = static_cast<int>(sizeof(kKnobs) / sizeof(kKnobs[0]));
inline constexpr int kShown = 10;
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

// Carriers of each algorithm (bit n = S(n+1)).
inline constexpr int kCarriers[8] = {8, 8, 8, 8, 10, 14, 14, 15};

// Factory sounds, made for this synth (op = {tl, mul, ar, dr, sr, sl, rr, dt, ks, ssg}).
inline constexpr Patch kPatches[] = {
    {"Slap Bass", 4, 6, {{28, 1, 31, 12, 0, 5, 8, 0, 1, 0}, {8, 1, 31, 6, 2, 3, 8, 0, 1, 0},
                         {34, 3, 31, 18, 0, 10, 8, 3, 1, 0}, {14, 1, 31, 8, 3, 4, 8, 0, 1, 0}}},
    {"Brass", 4, 5, {{24, 1, 20, 6, 2, 2, 8, 0, 1, 0}, {12, 1, 26, 4, 1, 1, 8, 0, 1, 0},
                     {30, 1, 18, 6, 2, 3, 8, 7, 1, 0}, {14, 1, 26, 4, 1, 1, 8, 3, 1, 0}}},
    {"E.Piano", 4, 3, {{44, 14, 31, 18, 6, 15, 8, 0, 2, 0}, {10, 1, 31, 7, 3, 4, 7, 0, 1, 0},
                       {36, 1, 31, 10, 3, 6, 7, 3, 1, 0}, {12, 1, 31, 7, 3, 4, 7, 7, 1, 0}}},
    {"Saw Lead", 4, 7, {{20, 1, 31, 0, 0, 0, 8, 0, 0, 0}, {14, 1, 31, 2, 0, 1, 8, 0, 0, 0},
                        {22, 1, 31, 0, 0, 0, 8, 2, 0, 0}, {16, 1, 31, 2, 0, 1, 8, 6, 0, 0}}},
    {"Organ", 7, 3, {{10, 1, 31, 0, 0, 0, 10, 0, 0, 0}, {14, 2, 31, 0, 0, 0, 10, 0, 0, 0},
                     {18, 4, 31, 0, 0, 0, 10, 0, 0, 0}, {22, 6, 31, 0, 0, 0, 10, 0, 0, 0}}},
    {"Bell", 4, 0, {{30, 7, 31, 10, 4, 6, 4, 3, 1, 0}, {12, 2, 31, 5, 2, 4, 4, 0, 1, 0},
                    {34, 13, 31, 12, 5, 8, 4, 1, 1, 0}, {16, 4, 31, 6, 2, 5, 4, 5, 1, 0}}},
    {"Strings", 4, 2, {{34, 1, 12, 4, 0, 1, 6, 2, 0, 0}, {8, 1, 11, 3, 0, 1, 6, 0, 0, 0},
                       {36, 2, 12, 4, 0, 1, 6, 6, 0, 0}, {10, 1, 11, 3, 0, 1, 6, 3, 0, 0}}},
    {"Square Lead", 4, 4, {{24, 2, 31, 0, 0, 0, 8, 0, 0, 0}, {12, 1, 31, 2, 0, 1, 8, 0, 0, 0},
                           {26, 2, 31, 0, 0, 0, 8, 1, 0, 0}, {14, 1, 31, 2, 0, 1, 8, 5, 0, 0}}},
    {"Clav", 4, 6, {{26, 3, 31, 16, 4, 8, 9, 0, 2, 0}, {14, 1, 31, 10, 5, 6, 9, 0, 2, 0},
                    {30, 5, 31, 18, 5, 9, 9, 2, 2, 0}, {16, 1, 31, 10, 5, 6, 9, 6, 2, 0}}},
    {"Marimba", 4, 0, {{36, 4, 31, 20, 8, 15, 8, 0, 2, 0}, {6, 1, 31, 12, 6, 15, 8, 0, 2, 0},
                       {40, 10, 31, 22, 8, 15, 8, 0, 2, 0}, {10, 2, 31, 14, 7, 15, 8, 0, 2, 0}}},
    {"Flute", 4, 0, {{46, 1, 14, 0, 0, 0, 7, 0, 0, 0}, {6, 1, 16, 2, 0, 1, 7, 0, 0, 0},
                     {127, 1, 31, 0, 0, 0, 7, 0, 0, 0}, {127, 1, 31, 0, 0, 0, 7, 0, 0, 0}}},
    {"Grit Lead", 0, 7, {{18, 1, 31, 0, 0, 0, 8, 0, 0, 0}, {28, 3, 31, 0, 0, 0, 8, 0, 0, 0},
                         {30, 1, 31, 4, 0, 2, 8, 3, 0, 0}, {4, 1, 31, 2, 0, 1, 8, 0, 0, 0}}},
    {"SSG Wobble", 4, 4, {{24, 1, 31, 14, 14, 6, 8, 0, 0, 10}, {12, 1, 31, 2, 0, 1, 8, 0, 0, 0},
                          {28, 2, 31, 12, 12, 6, 8, 0, 0, 8}, {14, 1, 31, 2, 0, 1, 8, 3, 0, 0}}},
    {"Metal Pad", 5, 3, {{30, 5, 10, 3, 0, 2, 5, 3, 0, 0}, {14, 1, 10, 2, 0, 1, 5, 0, 0, 0},
                         {16, 2, 10, 2, 0, 1, 5, 7, 0, 0}, {16, 3, 10, 2, 0, 1, 5, 4, 0, 0}}},
    {"Pluck", 4, 5, {{24, 2, 31, 14, 6, 10, 9, 0, 1, 0}, {12, 1, 31, 9, 5, 8, 9, 0, 1, 0},
                     {32, 3, 31, 16, 6, 12, 9, 3, 1, 0}, {14, 1, 31, 9, 5, 8, 9, 7, 1, 0}}},
    {"Sub Bass", 4, 0, {{40, 1, 31, 8, 0, 4, 8, 0, 0, 0}, {10, 1, 31, 4, 1, 2, 8, 0, 0, 0},
                        {127, 1, 31, 0, 0, 0, 8, 0, 0, 0}, {18, 1, 31, 4, 1, 2, 8, 0, 0, 0}}},
};
inline constexpr int kPresets = static_cast<int>(sizeof(kPatches) / sizeof(kPatches[0]));

inline int field(const Patch& p, const Knob& k) {
    const Op& o = p.op[k.op];
    switch (k.field) {
        case kAlg: return p.alg;   case kFb: return p.fb;    case kTl: return o.tl;   case kMul: return o.mul;
        case kAr: return o.ar;     case kDr: return o.dr;    case kSr: return o.sr;   case kSl: return o.sl;
        case kRr: return o.rr;     case kDt: return o.dt;    case kKs: return o.ks;
        default: return o.ssg >= 8 ? o.ssg - 7 : 0;   // kSsg: choice 0 = off, 1..8 = modes 8..15
    }
}
inline int choice_byte(int choice, int n) { return (choice * 256 + 128) / n; }
inline int byte_choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// The chip, with access to its engine: only channel 0 is clocked and heard.
class Chip : public ymfm::ym2612 {
public:
    explicit Chip(ymfm::ymfm_interface& intf) : ymfm::ym2612(intf) {}
    float tick() {
        m_fm.clock(1);
        output_data t;
        m_fm.output(t.clear(), 5, 256, 1);
        const int32_t v = t.data[0];
        // The YM2612's DAC step at zero crossing, centred (the chip's own +4 / -3 is half a step off centre).
        return (static_cast<float>(v < 0 ? v - 3 : v + 4) - .5f) * (1.f / 256.f);
    }
};

class Voice final : public studio::FolderVoice {
public:
    Voice() : chip_(intf_) {
        chip_.reset();
        write(0xB4, 0xC0);   // left and right on, no LFO sensitivity
        for (int& v : last_) v = -1;
    }
    // A new note starts on a silent chip, as on a free channel: its attack climbs from zero.
    void start(float) override { strike_ = true; released_ = false; }
    void release() override { released_ = true; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        const int ma = to_byte(a), mb = to_byte(b), mc = to_byte(c);
        if (strike_) {
            strike_ = false;
            chip_.reset();
            prev_ = cur_ = x1_ = dc_ = 0.f;
            write(0xB4, 0xC0);
            freq_ = -1;
            keyed_ = false;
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
        if (keyed_ == released_) { keyed_ = !released_; write(0x28, keyed_ ? 0xF0 : 0x00); }
        for (int i = 0; i < frames; ++i) {
            while (phase_ >= 1.f) { prev_ = cur_; cur_ = chip_.tick(); phase_ -= 1.f; }
            // The console's output coupling: a DC blocker (about 4 Hz), as FM at 1:1 ratios carries DC.
            const float x = prev_ + (cur_ - prev_) * phase_;
            dc_ = x - x1_ + .9995f * dc_;
            x1_ = x;
            out[i] = dc_ * kGain;
            phase_ += kStep;
        }
    }

private:
    static constexpr double kClock = 7670453.0;          // NTSC Mega Drive
    static constexpr double kRate = kClock / 144.0;      // 53267 Hz
    static constexpr float kStep = static_cast<float>(kRate / 48000.0);
    static constexpr float kGain = .9f;
    static int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

    void write(int reg, int data) {
        chip_.write(0, static_cast<uint8_t>(reg));
        chip_.write(1, static_cast<uint8_t>(data));
    }
    int value(const int* controls, Field f, int op) const {
        for (int i = 0; i < kCount; ++i)
            if (kKnobs[i].field == f && kKnobs[i].op == op) return byte_choice(controls[i], kKnobs[i].choices);
        return 0;
    }
    // Every register of channel 0 from the knobs and the macros.
    void load(const int* controls, int ma, int mb, int mc) {
        static constexpr int kSlot[4] = {0, 8, 4, 12};   // S1..S4 in register order (S1, S3, S2, S4)
        const int alg = value(controls, kAlg, 0), fb = value(controls, kFb, 0);
        const int bright = static_cast<int>(std::lround((128 - ma) * 24 / 128.0));   // TL steps of .75 dB
        const int rate = static_cast<int>(std::lround((mb - 128) * 8 / 128.0));      // +1 = 2x slower
        const int vel = static_cast<int>(std::lround((128 - mc) * 16 / 128.0));
        for (int n = 0; n < 4; ++n) {
            const bool carrier = (kCarriers[alg] >> n) & 1;
            const int s = kSlot[n];
            int tl = value(controls, kTl, n) + (carrier ? vel : vel / 2 + bright);
            const auto r5 = [&](int r) { return r == 0 ? 0 : clampi(r - rate, 1, 31); };
            const auto r4 = [&](int r) { return clampi(r - rate / 2, 1, 15); };
            const int ssg = value(controls, kSsg, n);
            write(0x30 + s, (value(controls, kDt, n) << 4) | value(controls, kMul, n));
            write(0x40 + s, clampi(tl, 0, 127));
            write(0x50 + s, (value(controls, kKs, n) << 6) | r5(value(controls, kAr, n)));
            write(0x60 + s, r5(value(controls, kDr, n)));
            write(0x70 + s, r5(value(controls, kSr, n)));
            write(0x80 + s, (value(controls, kSl, n) << 4) | r4(value(controls, kRr, n)));
            write(0x90 + s, ssg ? ssg + 7 : 0);
        }
        write(0xB0, (fb << 3) | alg);
    }
    void pitch(float hz) {
        double f = hz < 1.f ? 1.0 : hz;
        int block = 0;
        double fnum = f * 2097152.0 / kRate;   // 2^21: block 0
        while (fnum >= 2047.5 && block < 7) { fnum *= .5; ++block; }
        const int fn = clampi(static_cast<int>(std::lround(fnum)), 0, 2047);
        const int word = (block << 11) | fn;
        if (word != freq_) {
            freq_ = word;
            write(0xA4, (block << 3) | (fn >> 8));
            write(0xA0, fn & 0xFF);
        }
    }

    ymfm::ymfm_interface intf_;
    Chip chip_;
    float phase_ = 1.f, prev_ = 0.f, cur_ = 0.f, x1_ = 0.f, dc_ = 0.f;
    int freq_ = -1;
    bool released_ = false, keyed_ = false, strike_ = false;
    int last_[kCount + 3];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
        char numbers[128][4];
        const char* numberNames[128];
    };
    static const char* const kAlgNames[] = {"0: 1>2>3>4", "1: (1+2)>3>4", "2: (1+(2>3))>4", "3: ((1>2)+3)>4",
                                            "4: 1>2 + 3>4", "5: 1>(2+3+4)", "6: 1>2 + 3 + 4", "7: 1+2+3+4"};
    static const char* const kDtNames[] = {"0", "+1", "+2", "+3", "-0", "-1", "-2", "-3"};
    static const char* const kSsgNames[] = {"Off", "Saw down", "Once down", "Tri down", "Down hold",
                                            "Saw up", "Once up", "Tri up", "Up hold"};
    // Filled in place: the controls and presets point into the same tables, so a copy would leave them dangling.
    static Tables t{};
    static const bool filled = [] {
        for (int n = 0; n < 128; ++n) {
            std::snprintf(t.numbers[n], sizeof(t.numbers[n]), "%d", n);
            t.numberNames[n] = t.numbers[n];
        }
        for (int i = 0; i < kCount; ++i) {
            const Knob& k = kKnobs[i];
            const char* const* names = k.field == kAlg ? kAlgNames : k.field == kDt ? kDtNames
                                     : k.field == kSsg ? kSsgNames : t.numberNames;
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
        "YM2612", {"Brightness", "Envelope", "Velocity"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,   // plays its own release
    };
    return i;
}

}  // namespace tw_synth_ym2612
