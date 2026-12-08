// CLARINET: STK's Clarinet (Perry R. Cook, Gary P. Scavone; the STK core library native/vendor/stk, MIT-style), as a
// TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// A waveguide clarinet: a bore (one delay line, half the period: odd harmonics), a reed table (the reed as a
// pressure-controlled valve) and a one-zero bell filter, blown by a breath envelope with noise and vibrato in it.
// Blown: it sounds while the note holds; the instrument's envelope plays the release.
//   macro A  Breath   the breath pressure (soft and airy to overblown); centre = as stored
//   macro B  Reed     the reed's stiffness (bright and buzzy to soft and dark); centre = as stored
//   macro C  Vibrato  the breath vibrato's depth; centre = as stored
#pragma once
#include "Clarinet.h"
#include "tw_stk_folder.h"

namespace tw_synth_stk_clarinet {

enum K { kBreath, kReed, kNoise, kVibrato, kRate, kAttack, kAperture, kCount };

class Voice final : public tw_stk::Voice<Voice> {
public:
    static constexpr int kCount = K::kCount;
    static constexpr double kLow = 40.0, kHigh = 3000.0;
    float gain = 1.f;

    void apply(const int* k, const int* m) {
        const double breath = tw_stk::mix(k[kBreath], m[0]);
        target_ = 0.55 + 0.30 * breath;                                       // as Clarinet::noteOn
        rate_ = target_ / (48.0 * tw_stk::expo(tw_stk::unit(k[kAttack]), 1.0, 1000.0));   // reach it in the attack time
        c_.set(-0.44 + 0.26 * tw_stk::mix(k[kReed], m[1]),                       // controlChange 2
               0.4 + 0.6 * tw_stk::unit(k[kAperture]),                          // the reed table's offset
               0.4 * tw_stk::unit(k[kNoise]),                                    // controlChange 4
               0.5 * tw_stk::mix(k[kVibrato], m[2]),                             // controlChange 1
               12.0 * tw_stk::unit(k[kRate]),                                    // controlChange 11
               breath + 0.001);
        c_.startBlowing(target_, rate_);   // a breath that moves glides at the attack rate
    }
    void restart(double hz) {
        c_.restart();
        c_.setFrequency(hz);
        c_.startBlowing(target_, rate_);
    }
    void pitch(double hz) { c_.setFrequency(hz); }
    stk::StkFloat tick() { return c_.tick(); }

private:
    // Clarinet with its parts reachable: the knobs, and a restart that clears every state of the last note.
    struct Clarinet : stk::Clarinet {
        Clarinet() : stk::Clarinet(kLow) {}
        void set(double slope, double offset, double noise, double vibrato, double rate, double out) {
            reedTable_.setSlope(slope);
            reedTable_.setOffset(offset);
            noiseGain_ = noise;
            vibratoGain_ = vibrato;
            vibrato_.setFrequency(rate);
            outputGain_ = out;
        }
        void restart() {
            clear();
            filter_.clear();
            envelope_.setValue(0.0);
            vibrato_.reset();
            noise_.setSeed(1);
        }
    };
    Clarinet c_;
    double target_ = 0.79, rate_ = 0.004;
};

struct Synth {
    using V = Voice;
    static constexpr const char* kName = "CLARINET";
    static constexpr const char* kMacros[3] = {"Breath", "Reed", "Vibrato"};
    static constexpr int kCount = K::kCount, kShown = kAttack;   // breath .. vibrato rate
    static constexpr tw_stk::Knob kKnobs[kCount] = {
        {"Breath", "Breath", "%", 204},
        {"Reed stiffness", "Reed", "%", 137},      // STK's slope -0.3
        {"Breath noise", "Breath", "%", 128},      // STK's 0.2
        {"Vibrato", "Breath", "%", 51},            // STK's 0.1
        {"Vibrato rate", "Breath", "Hz", 122},     // STK's 5.7 Hz
        // hidden from here on
        {"Attack", "Breath", "ms", 59},            // about 5 ms, as Clarinet::noteOn at full breath
        {"Reed aperture", "Reed", "%", 128},       // STK's offset 0.7
    };
    //                                                            br  reed noise vib rate atk aper
    static constexpr tw_stk::Preset kPresets[] = {
        {"Clarinet",      {128, 128, 128}, {204, 137, 128, 51, 122, 59, 128}},
        {"Soft Chalumeau",{128, 128, 128}, {150, 170, 90, 40, 115, 110, 128}},
        {"Bright Reed",   {128, 128, 128}, {220, 115, 110, 45, 122, 40, 150}},
        {"Breathy",       {128, 128, 128}, {170, 150, 230, 50, 110, 120, 128}},
        {"Klezmer",       {128, 128, 128}, {215, 100, 120, 110, 150, 40, 128}},
        {"Straight",      {128, 128, 128}, {200, 137, 60, 0, 122, 59, 128}},
        {"Swell",         {128, 128, 128}, {190, 150, 140, 60, 110, 200, 128}},
        {"Overblown",     {128, 128, 128}, {255, 110, 128, 51, 122, 30, 128}},
    };
    static constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    static constexpr bool kStruck = false;   // blown: holds while the note does
};

inline const studio::FolderSynthInfo& info() { return tw_stk::folder_info<Synth>(); }

}  // namespace tw_synth_stk_clarinet
