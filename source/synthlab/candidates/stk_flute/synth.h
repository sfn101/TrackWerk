// FLUTE: STK's Flute (Perry R. Cook, Gary P. Scavone; the STK core library native/vendor/stk, MIT-style), as a
// TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// A jet-driven waveguide: the breath (with noise and vibrato in it) blows a jet across the embouchure (a jet delay and
// a sigmoid jet table) into a bore delay with a one-pole loss filter and a DC blocker. It plays overblown, as STK's
// does. Blown: it sounds while the note holds; the instrument's envelope plays the release.
//   macro A  Breath   the breath pressure (pressure past the jet's limit overblows); centre = as stored
//   macro B  Jet      the jet delay against the bore (the embouchure: octave jumps and edge tones at its ends)
//   macro C  Vibrato  the breath vibrato's depth; centre = as stored
#pragma once
#include "Flute.h"
#include "tw_stk_folder.h"

namespace tw_synth_stk_flute {

enum K { kBreath, kJet, kNoise, kVibrato, kRate, kAttack, kJetReflection, kEndReflection, kCount };

class Voice final : public tw_stk::Voice<Voice> {
public:
    static constexpr int kCount = K::kCount;
    static constexpr double kLow = 60.0, kHigh = 3500.0;
    float gain = 1.4f;   // to the neighbours' level (build notes)

    void apply(const int* k, const int* m) {
        const double breath = tw_stk::mix(k[kBreath], m[0]);
        pressure_ = 1.1 + 0.20 * breath;                                      // as Flute::noteOn
        rate_ = 1.0 / (48.0 * tw_stk::expo(tw_stk::unit(k[kAttack]), 1.0, 1000.0));
        f_.set(0.4 * tw_stk::unit(k[kNoise]),                                    // controlChange 4
               0.4 * tw_stk::mix(k[kVibrato], m[2]),                             // controlChange 1
               12.0 * tw_stk::unit(k[kRate]),                                    // controlChange 11
               tw_stk::unit(k[kJetReflection]), tw_stk::unit(k[kEndReflection]),
               breath + 0.001, pressure_ / 0.8);
        f_.setJetDelay(0.08 + 0.48 * tw_stk::mix(k[kJet], m[1]));               // controlChange 2
    }
    void restart(double hz) {
        f_.restart();
        f_.setFrequency(hz);
        f_.startBlowing(pressure_, rate_);
    }
    void pitch(double hz) { f_.setFrequency(hz); }
    stk::StkFloat tick() { return f_.tick(); }

private:
    struct Flute : stk::Flute {
        Flute() : stk::Flute(kLow) {}
        // The breath sets the pressure directly (Flute::startBlowing's maxPressure), so a moving breath needs no new
        // attack; the jet table and filters are as STK sets them.
        void set(double noise, double vibrato, double rate, double jetReflection, double endReflection, double out, double maxPressure) {
            noiseGain_ = noise;
            vibratoGain_ = vibrato;
            vibrato_.setFrequency(rate);
            jetReflection_ = jetReflection;
            endReflection_ = endReflection;
            outputGain_ = out;
            maxPressure_ = maxPressure;
        }
        void restart() {
            clear();
            adsr_.setValue(0.0);   // also sets the sustain level: put STK's back
            adsr_.setAllTimes(0.005, 0.01, 0.8, 0.010);
            vibrato_.reset();
            noise_.setSeed(1);
        }
    };
    Flute f_;
    double pressure_ = 1.26, rate_ = 0.016;
};

struct Synth {
    using V = Voice;
    static constexpr const char* kName = "FLUTE";
    static constexpr const char* kMacros[3] = {"Breath", "Jet", "Vibrato"};
    static constexpr int kCount = K::kCount, kShown = kAttack;   // breath .. vibrato rate
    static constexpr tw_stk::Knob kKnobs[kCount] = {
        {"Breath", "Breath", "%", 204},
        {"Jet delay", "Jet", "%", 128},            // STK's ratio 0.32
        {"Breath noise", "Breath", "%", 96},       // STK's 0.15
        {"Vibrato", "Breath", "%", 32},            // STK's 0.05
        {"Vibrato rate", "Breath", "Hz", 126},     // STK's 5.9 Hz
        // hidden from here on
        {"Attack", "Breath", "ms", 10},            // about 1.3 ms, as Flute::noteOn at full breath
        {"Jet reflection", "Jet", "%", 128},       // STK's 0.5
        {"End reflection", "Bore", "%", 128},      // STK's 0.5
    };
    //                                                         br  jet noise vib rate atk jref eref
    static constexpr tw_stk::Preset kPresets[] = {
        {"Flute",         {128, 128, 128}, {204, 128, 96, 32, 126, 10, 128, 128}},
        {"Breathy Flute", {128, 128, 128}, {180, 135, 200, 40, 120, 60, 128, 128}},
        {"Pan Pipe",      {128, 128, 128}, {170, 110, 170, 10, 126, 80, 140, 120}},
        {"Shakuhachi",    {128, 128, 128}, {210, 150, 230, 70, 90, 120, 120, 130}},
        {"Piccolo Edge",  {128, 128, 128}, {235, 95, 70, 45, 140, 10, 128, 128}},
        {"Soft Recorder", {128, 128, 128}, {150, 128, 50, 0, 126, 40, 128, 128}},
        {"Overblown",     {128, 128, 128}, {255, 70, 110, 30, 126, 10, 150, 140}},
        {"Ocarina",       {128, 128, 128}, {190, 160, 60, 20, 110, 30, 110, 100}},
    };
    static constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    static constexpr bool kStruck = false;   // blown: holds while the note does
};

inline const studio::FolderSynthInfo& info() { return tw_stk::folder_info<Synth>(); }

}  // namespace tw_synth_stk_flute
