// WARP WAVETABLE: two wavetable oscillators on P WAVETABLE's own tables (Plaits' integrated waves, vendor/mutable,
// read in place, never copied) with warp modes, for dubstep, drum & bass and neuro basses. Our own code,
// GPL-3.0-or-later.
//
// Each oscillator scans one bank of 64 waves (banks 1-3 are P WAVETABLE's, bank 4 is its user slot) and bends
// its phase before the read:
//   Bend    the cycle's first half is squeezed into a shorter time (Casio-style phase distortion)
//   Sync    a hidden master at the note's pitch restarts a faster cycle (1x .. 8x): the classic sync sweep
//   FM      the other oscillator moves the phase (A by B, B by A one sample late)
//   Mirror  the cycle plays forward, then backward from the mirror point (all the way: a symmetric wave)
// Band-limited like P WAVETABLE: the tables hold integrated waves, and each sample is the integrated wave's
// difference over the warped phase step divided by that step (a box filter over the step, Franck & Valimaki's
// first-order integrated wavetables, which Plaits uses with a fixed step).
//   macro A  Warp   both warp amounts; centre = as stored
//   macro B  Wave   both wave positions
//   macro C  Mix    osc A against osc B
#pragma once
#include <cmath>
#include <cstdint>
#include <new>
#include "studio/folder_synth.h"
#include "plaits/resources.h"
#include "plaits/dsp/oscillator/wavetable_oscillator.h"
#include "plaits/dsp/oscillator/sine_oscillator.h"

namespace tw_synth_warp_wavetable {

enum K { kBankA, kWaveA, kWarpA, kAmountA, kBankB, kWaveB, kWarpB, kAmountB, kPitchB, kDetuneB, kMix, kSub, kCount };
inline constexpr int kPresets = 14;
enum Warp { kOff, kBend, kSync, kFm, kMirror };
inline constexpr int kPitches[] = {-24, -12, -7, -5, 0, 5, 7, 12, 19, 24};

inline float mix(int byte, float macro) {
    const float v = byte / 255.f + (macro - 0.5f);
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}
inline int choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }

constexpr int kWaveLen = 132;   // 128 samples and 4 for the Hermite read, as in Plaits' resources

// Bank 4: P WAVETABLE's user slot, in the layout of plaits::WavetableEngine::LoadUserData (64 wave numbers,
// then up to 15 custom integrated waves). nullptr gives Plaits' own bank 4, a shuffle of banks 1-3.
// shortcut: no caller passes user data yet; the "your own wavetables" loader (WAV -> integrated frames) hands
// this and P WAVETABLE the same bytes, from outside the audio thread.
struct UserBank { const int16_t* wave[64]; };
inline UserBank& user_bank() { static UserBank bank; return bank; }
inline void load_user_data(const uint8_t* data) {
    for (int wave = 0; wave < 64; ++wave) {
        int w = data ? data[wave] : (192 + wave) * 101 % 192;
        const int16_t* base = plaits::wav_integrated_waves;
        if (w >= 192) {
            base = reinterpret_cast<const int16_t*>(data + 64);
            w = w - 192 < 15 ? w - 192 : 15;
        }
        user_bank().wave[wave] = base + w * kWaveLen;
    }
}

inline const int16_t* table(int bank, int wave) {
    return bank < 3 ? plaits::wav_integrated_waves + (bank * 64 + wave) * kWaveLen : user_bank().wave[wave];
}

class Osc {
public:
    void start(int bank, float pos, float amount) {
        phase_ = psi_ = slope_ = 0.f;
        pos_ = pos;
        amount_ = amount;
        set_tables(bank);
        prevW_ = read(0.f);
    }
    // One sample: `f` cycles per sample, `mod` the other oscillator (FM).
    float tick(int bank, int warp, float pos, float amount, float f, float mod) {
        pos_ += (pos - pos_) * 0.002f;   // smoothed: no zipper while a macro moves
        amount_ += (amount - amount_) * 0.002f;
        set_tables(bank);
        phase_ += f;
        const bool wrapped = phase_ >= 1.f;
        if (wrapped) phase_ -= 1.f;
        const float psi = map(warp, phase_, mod);
        const float w = read(psi);
        float num = w - prevW_, d = psi - psi_;
        if (wrapped) {   // the cycle's end and the next one's start: integrated wave and phase over both parts
            const float end = map(warp, 1.f, mod), begin = map(warp, 0.f, mod);
            num += read(end) - read(begin);
            d += end - begin;
        }
        prevW_ = w;
        psi_ = psi;
        const float ad = std::fabs(d);
        if (ad > 1e-6f) {   // a standing phase keeps the last value (the wave doesn't move there)
            const float c = ad * 128.f < 1.f ? ad * 128.f : 1.f;   // Plaits' differentiator low-pass
            slope_ += (num / (d * 131072.f) - slope_) * c;
        }
        return slope_;
    }

private:
    float map(int warp, float p, float mod) const {
        const float a = amount_;
        switch (warp) {
            case kBend: {
                const float k = 0.5f - 0.45f * a;
                return p < k ? 0.5f * p / k : 0.5f + 0.5f * (p - k) / (1.f - k);
            }
            case kSync: return p * (1.f + 7.f * a);
            case kFm: return p + 1.5f * a * mod;
            case kMirror: {
                if (a < 1e-4f) return p;   // (1 - m) would vanish
                const float m = 1.f - 0.5f * a;
                return p < m ? p / m : (1.f - p) / (1.f - m);
            }
            default: return p;
        }
    }
    void set_tables(int bank) {
        const float x = pos_ * 62.999f;
        const int w = static_cast<int>(x);
        blend_ = x - w;
        t0_ = table(bank, w);
        t1_ = table(bank, w + 1);
    }
    float read(float psi) const {
        const float p = (psi - std::floor(psi)) * 128.f;
        int i = static_cast<int>(p);
        float frac = p - i;
        if (i > 127) { i = 127; frac = 1.f; }
        const float a = plaits::InterpolateWaveHermite(t0_, i, frac);
        return a + (plaits::InterpolateWaveHermite(t1_, i, frac) - a) * blend_;
    }
    const int16_t* t0_ = nullptr;
    const int16_t* t1_ = nullptr;
    float phase_ = 0.f, psi_ = 0.f, prevW_ = 0.f, slope_ = 0.f, pos_ = 0.f, amount_ = 0.f, blend_ = 0.f;
};

class Voice final : public studio::FolderVoice {
public:
    void start(float) override { started_ = false; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        const int bankA = choice(k[kBankA], 4), bankB = choice(k[kBankB], 4);
        const int warpA = choice(k[kWarpA], 5), warpB = choice(k[kWarpB], 5);
        const float posA = mix(k[kWaveA], b), posB = mix(k[kWaveB], b);
        const float amtA = mix(k[kAmountA], a), amtB = mix(k[kAmountB], a);
        const float m = mix(k[kMix], c), sub = k[kSub] / 255.f;
        const float cents = (k[kDetuneB] - 128) * (50.f / 127.f);
        float fA = (hz > 1.f ? hz : 1.f) / 48000.f;
        if (!(fA < 0.45f)) fA = 0.45f;   // also NaN
        float fB = fA * std::exp2((kPitches[choice(k[kPitchB], 10)] + cents / 100.f) / 12.f);
        if (fB > 0.45f) fB = 0.45f;
        if (!started_) {
            started_ = true;
            oscA_.start(bankA, posA, amtA);
            oscB_.start(bankB, posB, amtB);
            subPhase_ = lastA_ = dcIn_ = dcOut_ = 0.f;
        }
        for (int i = 0; i < frames; ++i) {
            const float vb = oscB_.tick(bankB, warpB, posB, amtB, fB, lastA_);
            const float va = oscA_.tick(bankA, warpA, posA, amtA, fA, vb);
            lastA_ = va;
            subPhase_ += fA * 0.5f;
            if (subPhase_ >= 1.f) subPhase_ -= 1.f;
            const float x = (va + (vb - va) * m) * 0.5f + plaits::Sine(subPhase_) * sub * 0.45f;
            dcOut_ = x - dcIn_ + 0.9987f * dcOut_;   // ~10 Hz DC blocker: Bend and Sync can leave an offset
            dcIn_ = x;
            out[i] = dcOut_;
        }
    }

private:
    Osc oscA_, oscB_;
    float subPhase_ = 0.f, lastA_ = 0.f, dcIn_ = 0.f, dcOut_ = 0.f;
    bool started_ = false;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    static const bool userBank = (load_user_data(nullptr), true);
    (void)userBank;
    static const char* const kBanks[] = {"Bank 1", "Bank 2", "Bank 3", "User (4)"};
    static const char* const kWarps[] = {"Off", "Bend", "Sync", "FM", "Mirror"};
    static const char* const kPitchNames[] = {"-24 st", "-12 st", "-7 st", "-5 st", "0 st",
                                              "+5 st", "+7 st", "+12 st", "+19 st", "+24 st"};
    static const studio::FolderControl kControls[kCount] = {
        {"A bank", "Osc A", "", 0, 4, kBanks},
        {"A wave", "Osc A", "%", 0},
        {"A warp", "Osc A", "", 0, 5, kWarps},
        {"A amount", "Osc A", "%", 0},
        {"B bank", "Osc B", "", 0, 4, kBanks},
        {"B wave", "Osc B", "%", 64},
        {"B warp", "Osc B", "", 0, 5, kWarps},
        {"B amount", "Osc B", "%", 0},
        {"B pitch", "Osc B", "", 115, 10, kPitchNames},
        {"B detune", "Osc B", "%", 128},   // 50 % = in tune; the ends are -50 / +50 cents
        {"Mix", "Mixer", "%", 128},
        {"Sub", "Mixer", "%", 0},
    };
    // choice bytes (n*256+128)/N
    constexpr int B1 = 32, B2 = 96, B3 = 160, BU = 224;                    // banks
    constexpr int OFF = 25, BEND = 76, SYNC = 128, FM = 179, MIR = 230;    // warps
    constexpr int P0 = 115, PM12 = 38, P12 = 192, P7 = 166, PM24 = 12;     // B pitch
    static const int kValues[kPresets][kCount] = {
        //A bank wave warp amt  B bank wave warp amt  pitch det  mix  sub
        {B1, 0, OFF, 0,        B1, 64, OFF, 0,       P0, 128, 128, 0},       // Init Scan
        {B1, 40, FM, 150,      B1, 30, OFF, 0,       PM12, 128, 60, 140},    // Neuro FM
        {B3, 120, SYNC, 140,   B3, 120, SYNC, 110,   P0, 138, 128, 120},     // Sync Growl
        {B2, 90, BEND, 170,    B2, 140, BEND, 120,   P0, 120, 128, 110},     // Bend Wobble
        {B1, 200, MIR, 255,    B2, 60, MIR, 180,     P0, 140, 128, 90},      // Mirror Bass
        {B3, 60, OFF, 0,       B3, 60, OFF, 0,       P0, 142, 128, 130},     // Reese
        {B2, 180, FM, 210,     B1, 20, BEND, 90,     P7, 128, 70, 0},        // Screech
        {B3, 200, SYNC, 200,   B1, 100, FM, 120,     P12, 128, 110, 60},     // Hoover Sync
        {B1, 10, BEND, 80,     B1, 10, OFF, 0,       PM12, 128, 90, 200},    // Sub Warp
        {B2, 30, MIR, 120,     B2, 200, MIR, 160,    P12, 135, 128, 0},      // Glass Lead
        {B1, 128, OFF, 0,      B2, 128, OFF, 0,      P0, 134, 128, 0},       // Pad Scan
        {B3, 240, FM, 255,     B3, 10, SYNC, 255,    PM24, 128, 100, 80},    // Metal Riddim
        {BU, 0, OFF, 0,        BU, 64, OFF, 0,       P0, 128, 128, 0},       // User Scan
        {BU, 100, BEND, 140,   BU, 160, SYNC, 120,   P0, 138, 128, 120},     // User Warp
    };
    static const studio::FolderPreset kPresetTable[kPresets] = {
        {"Init Scan", {128, 128, 128}, kValues[0]},    {"Neuro FM", {128, 128, 128}, kValues[1]},
        {"Sync Growl", {128, 128, 128}, kValues[2]},   {"Bend Wobble", {128, 128, 128}, kValues[3]},
        {"Mirror Bass", {128, 128, 128}, kValues[4]},  {"Reese", {128, 128, 128}, kValues[5]},
        {"Screech", {128, 128, 128}, kValues[6]},      {"Hoover Sync", {128, 128, 128}, kValues[7]},
        {"Sub Warp", {128, 128, 128}, kValues[8]},     {"Glass Lead", {128, 128, 128}, kValues[9]},
        {"Pad Scan", {128, 128, 128}, kValues[10]},    {"Metal Riddim", {128, 128, 128}, kValues[11]},
        {"User Scan", {128, 128, 128}, kValues[12]},   {"User Warp", {128, 128, 128}, kValues[13]},
    };
    static const studio::FolderSynthInfo i = {
        "WARP WAVETABLE", {"Warp", "Wave", "Mix"}, 3, kControls, kCount, kCount, kPresetTable, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
    };
    return i;
}

}  // namespace tw_synth_warp_wavetable
