// YM2151: Yamaha's OPM, the arcade and X68000 FM chip (and, as the YM2164, the DX21's), on ymfm
// (native/vendor/ymfm, BSD-3), as a TrackWerk folder synth (studio/folder_synth.h). It plays the DX21's 128
// factory voices from microDX21 (upstream/, MIT) or its own operator knobs. Adapter: GPL-3.0-or-later.
//
// One chip per voice, one of its eight channels played (channel 8, the one with the noise generator; the others
// are never clocked). The chip runs at its own rate (3.58 MHz / 64 = 55930 Hz) and is resampled to 48 kHz
// linearly. The YM3012 DAC's floating-point truncation is kept.
//   macro A  Brightness  the modulators' levels, ±18 dB; centre = as stored
//   macro B  Envelope    every rate up to 16× faster or slower; centre = as stored
//   macro C  Velocity    knobs: the carriers ±12 dB, the modulators ±6 dB; a DX21 voice: each operator by its
//                        own key velocity sensitivity; centre = as stored
//   Voice     Knobs (the operator knobs play), or one of the DX21's 128 voices (the knobs then rest)
// A DX21 voice is converted as microDX21 does: output level, coarse ratio (to MUL), detune, rates, level scaling
// (at the note's key) and key velocity sensitivity. Left out: the global LFO (with AMS / PMS and each operator's
// AM switch: the mods do vibrato and tremolo), the DX21's pitch EG (flat in every factory voice), chorus,
// portamento and mono mode (TrackWerk's own), and the timers.
#pragma once
#include <cmath>
#include <cstdio>
#include <new>
#include "studio/folder_synth.h"
#include "studio/synth_params.h"
#include "ymfm_opm.h"
#include "upstream/patches.h"

namespace tw_synth_ym2151 {

struct Op { int tl, mul, ar, d1r, d2r, d1l, rr, dt1, dt2, ks; };   // chip values
struct Patch { const char* name; int voice, alg, fb, noise, nfreq; Op op[4]; };   // op[] in algorithm order M1, C1, M2, C2

enum Field { kVoice, kAlg, kFb, kTl, kMul, kAr, kD1r, kD1l, kD2r, kRr, kDt1, kDt2, kKs, kNoise, kNfreq };
struct Knob { Field field; int op; const char* name; const char* group; int choices; };
inline constexpr Knob kKnobs[] = {
    {kVoice, 0, "Voice", "Voice", 129},
    {kAlg, 0, "Algorithm", "Algorithm", 8}, {kFb, 0, "Feedback", "Algorithm", 8},
    {kTl, 0, "Op 1 level", "Op 1", 128}, {kTl, 1, "Op 2 level", "Op 2", 128},
    {kTl, 2, "Op 3 level", "Op 3", 128}, {kTl, 3, "Op 4 level", "Op 4", 128},
    {kMul, 0, "Op 1 multiple", "Op 1", 16}, {kMul, 1, "Op 2 multiple", "Op 2", 16},
    {kMul, 2, "Op 3 multiple", "Op 3", 16}, {kMul, 3, "Op 4 multiple", "Op 4", 16},
    // hidden from here on
#define TW_OP_KNOBS(n, g)                                                                                         \
    {kAr, n, "Op " #g " attack", "Op " #g, 32}, {kD1r, n, "Op " #g " decay 1", "Op " #g, 32},                     \
    {kD1l, n, "Op " #g " decay 1 level", "Op " #g, 16}, {kD2r, n, "Op " #g " decay 2", "Op " #g, 32},             \
    {kRr, n, "Op " #g " release", "Op " #g, 16}, {kDt1, n, "Op " #g " detune 1", "Op " #g, 8},                   \
    {kDt2, n, "Op " #g " detune 2", "Op " #g, 4}, {kKs, n, "Op " #g " rate scaling", "Op " #g, 4},
    TW_OP_KNOBS(0, 1) TW_OP_KNOBS(1, 2) TW_OP_KNOBS(2, 3) TW_OP_KNOBS(3, 4)
#undef TW_OP_KNOBS
    {kNoise, 0, "Noise (op 4)", "Noise", 2}, {kNfreq, 0, "Noise frequency", "Noise", 32},
};
inline constexpr int kCount = static_cast<int>(sizeof(kKnobs) / sizeof(kKnobs[0]));
inline constexpr int kShown = 11;
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

inline constexpr int kCarriers[8] = {8, 8, 8, 8, 10, 14, 14, 15};   // bit n = op n+1 (M1, C1, M2, C2)
inline constexpr int kSlot[4] = {0, 16, 8, 24};                     // M1, C1, M2, C2 in register order

// The knob voice every DX21 preset rests its knobs on, then the first sounds: DX21 voices (voice = its number
// + 1; the rest of the 128 follow in order) and two made for the chip's own knobs (op = {tl, mul, ar, d1r, d2r, d1l, rr, dt1, dt2, ks}).
inline constexpr Op kRest[4] = {{30, 1, 31, 8, 2, 4, 8, 0, 0, 1}, {4, 1, 31, 6, 2, 3, 8, 0, 0, 1},
                                {34, 3, 31, 10, 3, 6, 8, 3, 0, 1}, {6, 1, 31, 6, 2, 3, 8, 0, 0, 1}};
#define TW_DX21(name, n) {name, n + 1, 4, 5, 0, 0, {kRest[0], kRest[1], kRest[2], kRest[3]}}
inline constexpr Patch kPatches[] = {
    TW_DX21("Deep Grand", 0),   TW_DX21("New Electro", 9),  TW_DX21("Jazz Organ", 17), TW_DX21("Strings", 24),
    TW_DX21("Brite Brass", 33), TW_DX21("Pluck Guitar", 40), TW_DX21("Easy Clav", 49), TW_DX21("Tube Bells", 59),
    TW_DX21("Mamarimba", 61),   TW_DX21("Mono Lead", 75),   TW_DX21("Claranette", 88), TW_DX21("Solid Bass", 96),
    TW_DX21("Fretless", 103),   TW_DX21("Synvox", 121),
    {"Arcade Brass", 0, 4, 6, 0, 0, {{26, 1, 22, 8, 2, 3, 7, 0, 0, 1}, {4, 1, 26, 5, 2, 2, 7, 0, 0, 1},
                                     {30, 1, 20, 8, 2, 4, 7, 3, 1, 1}, {6, 1, 26, 5, 2, 2, 7, 0, 0, 1}}},
    {"Noise Snare", 0, 7, 0, 1, 18, {{127, 1, 31, 0, 0, 0, 15, 0, 0, 0}, {14, 2, 31, 18, 14, 15, 12, 0, 0, 0},
                                     {127, 1, 31, 0, 0, 0, 15, 0, 0, 0}, {6, 1, 31, 16, 12, 15, 12, 0, 0, 0}}},
};
#undef TW_DX21
inline constexpr int kFirst = static_cast<int>(sizeof(kPatches) / sizeof(kPatches[0])), kFirstDx21 = kFirst - 2;
inline constexpr int kPresets = 128 + 2;

inline int field(const Patch& p, const Knob& k) {
    const Op& o = p.op[k.op];
    switch (k.field) {
        case kVoice: return p.voice; case kAlg: return p.alg;   case kFb: return p.fb;     case kTl: return o.tl;
        case kMul: return o.mul;     case kAr: return o.ar;     case kD1r: return o.d1r;   case kD1l: return o.d1l;
        case kD2r: return o.d2r;     case kRr: return o.rr;     case kDt1: return o.dt1;   case kDt2: return o.dt2;
        case kKs: return o.ks;       case kNoise: return p.noise; default: return p.nfreq;
    }
}
inline int choice_byte(int choice, int n) { return (choice * 256 + 128) / n; }
inline int byte_choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }
inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

// The chip, with access to its engine: only channel 7 is clocked and heard.
class Chip : public ymfm::ym2151 {
public:
    explicit Chip(ymfm::ymfm_interface& intf) : ymfm::ym2151(intf) {}
    float tick() {
        m_fm.clock(0x80);
        output_data t;
        m_fm.output(t.clear(), 0, 32767, 0x80);
        t.roundtrip_fp();   // the YM3012 DAC's 10.3 floating point
        return static_cast<float>(t.data[0]) * (1.f / 8192.f);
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
    void release() override { released_ = true; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        const int ma = to_byte(a), mb = to_byte(b), mc = to_byte(c);
        if (strike_) {
            strike_ = false;
            chip_.reset();
            prev_ = cur_ = x1_ = dc_ = 0.f;
            freq_ = -1;
            keyed_ = false;
            for (int& v : last_) v = -1;
        }
        bool changed = ma != last_[kCount] || mb != last_[kCount + 1] || mc != last_[kCount + 2];
        for (int i = 0; i < kCount && !changed; ++i) changed = controls[i] != last_[i];
        const int key = key_for(hz);
        if (changed || (voice_ && key != key_)) {   // a DX21 voice's level scaling follows the key
            for (int i = 0; i < kCount; ++i) last_[i] = controls[i];
            last_[kCount] = ma; last_[kCount + 1] = mb; last_[kCount + 2] = mc;
            key_ = key;
            load(controls, ma, mb, mc);
        }
        pitch(hz);
        if (keyed_ == released_) { keyed_ = !released_; write(0x08, (keyed_ ? 0x78 : 0) | kChannel); }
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
    static constexpr int kChannel = 7;
    static constexpr double kRate = 3579545.0 / 64.0;   // 55930 Hz
    static constexpr float kStep = static_cast<float>(kRate / 48000.0);
    static constexpr float kGain = .5f;
    static int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }
    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }
    static int key_for(float hz) { return clampi(static_cast<int>(std::lround(note_for(hz))), 0, 127); }

    void write(int reg, int data) {
        chip_.write(0, static_cast<uint8_t>(reg));
        chip_.write(1, static_cast<uint8_t>(data));
    }
    int value(const int* controls, Field f, int op) const {
        for (int i = 0; i < kCount; ++i)
            if (kKnobs[i].field == f && kKnobs[i].op == op) return byte_choice(controls[i], kKnobs[i].choices);
        return 0;
    }
    void load(const int* controls, int ma, int mb, int mc) {
        const int v = value(controls, kVoice, 0);
        voice_ = v > 0 ? &dx21_patches[v - 1] : nullptr;
        // The voice as chip values (a DX21 voice converted as microDX21's applyPatchToVoice / applyTL do).
        int alg, fb, kvs[4] = {0, 0, 0, 0};
        Op op[4];
        transpose_ = 0;
        if (voice_) {
            alg = voice_->alg & 7;
            fb = voice_->fb & 7;
            transpose_ = voice_->key_offset;
            for (int j = 0; j < 4; ++j) {   // DX21 operator j sits in register slot j * 8
                const DX21_Operator& o = voice_->op[j];
                const int n = j == 1 ? 2 : j == 2 ? 1 : j;   // slot 8 is M2 (op 3), slot 16 is C1 (op 2)
                const int out = o.out > 99 ? 99 : o.out;
                int tl = (99 - out) * 127 / 99;
                if (o.ls && key_ > 60) tl += o.ls * (key_ - 60) * 127 / (99 * 48);
                if (!dx21_op_enabled(voice_, j)) tl = 127;
                op[n] = {tl, o.crs < 64 ? CRS_TO_MUL[o.crs] : 15, o.ar & 31, o.d1r & 31, o.d2r & 31,
                         15 - (o.d1l & 15), o.rr & 15, o.det <= 6 ? DET_TO_DT1[o.det] : 0, 0, o.rs & 3};
                kvs[n] = o.kvs & 7;
            }
        } else {
            alg = value(controls, kAlg, 0);
            fb = value(controls, kFb, 0);
            for (int n = 0; n < 4; ++n)
                op[n] = {value(controls, kTl, n), value(controls, kMul, n), value(controls, kAr, n),
                         value(controls, kD1r, n), value(controls, kD2r, n), value(controls, kD1l, n),
                         value(controls, kRr, n), value(controls, kDt1, n), value(controls, kDt2, n),
                         value(controls, kKs, n)};
        }
        const int bright = static_cast<int>(std::lround((128 - ma) * 24 / 128.0));
        const int rate = static_cast<int>(std::lround((mb - 128) * 8 / 128.0));
        for (int n = 0; n < 4; ++n) {
            const bool carrier = (kCarriers[alg] >> n) & 1;
            const int vel = static_cast<int>(std::lround((128 - mc) * (voice_ ? kvs[n] * 4 : carrier ? 16 : 8) / 128.0));
            const int s = kSlot[n] + kChannel;
            const Op& o = op[n];
            const auto r5 = [&](int r) { return r == 0 ? 0 : clampi(r - rate, 1, 31); };
            write(0x40 + s, (o.dt1 << 4) | o.mul);
            write(0x60 + s, clampi(o.tl + vel + (carrier ? 0 : bright), 0, 127));
            write(0x80 + s, (o.ks << 6) | r5(o.ar));
            write(0xA0 + s, r5(o.d1r));
            write(0xC0 + s, (o.dt2 << 6) | r5(o.d2r));
            write(0xE0 + s, (o.d1l << 4) | clampi(o.rr - rate / 2, 1, 15));
        }
        write(0x20 + kChannel, 0xC0 | (fb << 3) | alg);
        write(0x38 + kChannel, 0);
        const bool noise = !voice_ && value(controls, kNoise, 0);
        write(0x0F, noise ? 0x80 | value(controls, kNfreq, 0) : 0);
    }
    void pitch(float hz) {
        static constexpr int kKc[12] = {0, 1, 2, 4, 5, 6, 8, 9, 10, 12, 13, 14};   // C#..C, as microDX21's KC_TABLE
        float note = note_for(hz) + static_cast<float>(transpose_);
        note = note < 13.f ? 13.f : note > 108.98f ? 108.98f : note;   // the chip's eight octaves
        const int n = static_cast<int>(note);
        const int kf = static_cast<int>((note - static_cast<float>(n)) * 64.f);
        const int nn = n - 1;
        const int kc = ((clampi(nn / 12 - 1, 0, 7)) << 4) | kKc[nn % 12];
        const int word = (kc << 8) | kf;
        if (word != freq_) {
            freq_ = word;
            write(0x28 + kChannel, kc);
            write(0x30 + kChannel, kf << 2);
        }
    }

    ymfm::ymfm_interface intf_;
    Chip chip_;
    const DX21_Patch* voice_ = nullptr;
    float phase_ = 1.f, prev_ = 0.f, cur_ = 0.f, x1_ = 0.f, dc_ = 0.f;
    int freq_ = -1, key_ = 60, transpose_ = 0;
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
        const char* voiceNames[129];
    };
    static const char* const kAlgNames[] = {"0: 1>2>3>4", "1: (1+2)>3>4", "2: (1+(2>3))>4", "3: ((1>2)+3)>4",
                                            "4: 1>2 + 3>4", "5: 1>(2+3+4)", "6: 1>2 + 3 + 4", "7: 1+2+3+4"};
    static const char* const kDt1Names[] = {"0", "+1", "+2", "+3", "-0", "-1", "-2", "-3"};
    static const char* const kDt2Names[] = {"x1", "x1.41", "x1.57", "x1.73"};
    static const char* const kSwitch[] = {"Off", "On"};
    static Tables t{};   // filled in place: the controls and presets point into it
    static const bool filled = [] {
        for (int n = 0; n < 128; ++n) {
            std::snprintf(t.numbers[n], sizeof(t.numbers[n]), "%d", n);
            t.numberNames[n] = t.numbers[n];
        }
        t.voiceNames[0] = "Knobs";
        for (int n = 0; n < 128; ++n) t.voiceNames[n + 1] = dx21_patches[n].name;
        for (int i = 0; i < kCount; ++i) {
            const Knob& k = kKnobs[i];
            const char* const* names = k.field == kVoice ? t.voiceNames : k.field == kAlg ? kAlgNames
                                     : k.field == kDt1 ? kDt1Names : k.field == kDt2 ? kDt2Names
                                     : k.field == kNoise ? kSwitch : t.numberNames;
            t.controls[i] = {k.name, k.group, "", choice_byte(field(kPatches[0], k), k.choices), k.choices, names};
        }
        int favourites[kFirstDx21], order[128];
        for (int p = 0; p < kFirstDx21; ++p) favourites[p] = kPatches[p].voice - 1;
        studio::favourites_first(favourites, order);
        for (int p = 0; p < kPresets; ++p) {
            Patch patch = kPatches[p < kFirst ? p : 0];
            if (p >= kFirst) { patch.voice = order[p - 2] + 1; patch.name = dx21_patches[order[p - 2]].name; }
            for (int i = 0; i < kCount; ++i) t.values[p][i] = choice_byte(field(patch, kKnobs[i]), kKnobs[i].choices);
            t.presets[p] = {patch.name, {128, 128, 128}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "YM2151", {"Brightness", "Envelope", "Velocity"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,   // plays its own release
    };
    return i;
}

}  // namespace tw_synth_ym2151
