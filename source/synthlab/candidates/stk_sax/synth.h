// SAX: STK's Saxofony (Perry R. Cook, Gary P. Scavone; the STK core library native/vendor/stk, MIT-style), as a
// TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// A "hybrid digital waveguide instrument": a conical bore made of two delay lines (a string-like model that gives
// every harmonic), blown through a reed table at a position along it, with noise and vibrato in the breath.
// Blown: it sounds while the note holds; the instrument's envelope plays the release.
//   macro A  Breath    the breath pressure; centre = as stored
//   macro B  Position  where along the bore it is blown (the tone: hollow to reedy); centre = as stored
//   macro C  Vibrato   the breath vibrato's depth; centre = as stored
#pragma once
#include "Saxofony.h"
#include "tw_stk_folder.h"

namespace tw_synth_stk_sax {

enum K { kBreath, kReed, kPosition, kNoise, kVibrato, kRate, kAttack, kAperture, kCount };

class Voice final : public tw_stk::Voice<Voice> {
public:
    static constexpr int kCount = K::kCount;
    static constexpr double kLow = 40.0, kHigh = 2500.0;
    float gain = 0.6f;   // to the neighbours' level (build notes)

    void apply(const int* k, const int* m) {
        const double breath = tw_stk::mix(k[kBreath], m[0]);
        target_ = 0.55 + 0.30 * breath;                                       // as Saxofony::noteOn
        rate_ = target_ / (48.0 * tw_stk::expo(tw_stk::unit(k[kAttack]), 1.0, 1000.0));
        s_.set(0.1 + 0.4 * tw_stk::unit(k[kReed]),                               // controlChange 2
               0.4 + 0.6 * tw_stk::unit(k[kAperture]),                          // controlChange 26
               0.4 * tw_stk::unit(k[kNoise]),                                    // controlChange 4
               0.5 * tw_stk::mix(k[kVibrato], m[2]),                             // controlChange 1
               12.0 * tw_stk::unit(k[kRate]),                                    // controlChange 29
               breath + 0.001);
        s_.setBlowPosition(tw_stk::mix(k[kPosition], m[1]));                     // controlChange 11
        s_.startBlowing(target_, rate_);
    }
    void restart(double hz) {
        s_.restart();
        s_.setFrequency(hz);
        s_.startBlowing(target_, rate_);
    }
    void pitch(double hz) { s_.setFrequency(hz); }
    stk::StkFloat tick() { return s_.tick(); }

private:
    struct Saxofony : stk::Saxofony {
        Saxofony() : stk::Saxofony(kLow) {}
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
            envelope_.setValue(0.0);
            vibrato_.reset();
            noise_.setSeed(1);
        }
    };
    Saxofony s_;
    double target_ = 0.79, rate_ = 0.004;
};

struct Synth {
    using V = Voice;
    static constexpr const char* kName = "SAX";
    static constexpr const char* kMacros[3] = {"Breath", "Position", "Vibrato"};
    static constexpr int kCount = K::kCount, kShown = kAttack;   // breath .. vibrato rate
    static constexpr tw_stk::Knob kKnobs[kCount] = {
        {"Breath", "Breath", "%", 204},
        {"Reed stiffness", "Reed", "%", 128},      // STK's slope 0.3
        {"Blow position", "Bore", "%", 51},        // STK's 0.2
        {"Breath noise", "Breath", "%", 128},      // STK's 0.2
        {"Vibrato", "Breath", "%", 51},            // STK's 0.1
        {"Vibrato rate", "Breath", "Hz", 122},     // STK's 5.7 Hz
        // hidden from here on
        {"Attack", "Breath", "ms", 59},            // about 5 ms, as Saxofony::noteOn at full breath
        {"Reed aperture", "Reed", "%", 128},       // STK's offset 0.7
    };
    //                                                         br  reed pos noise vib rate atk aper
    static constexpr tw_stk::Preset kPresets[] = {
        {"Alto Sax",      {128, 128, 128}, {204, 128, 51, 128, 51, 122, 59, 128}},
        {"Tenor Growl",   {128, 128, 128}, {235, 170, 70, 170, 45, 118, 40, 110}},
        {"Soft Subtone",  {128, 128, 128}, {150, 90, 40, 200, 40, 115, 120, 140}},
        {"Bright Soprano",{128, 128, 128}, {215, 140, 51, 100, 60, 130, 40, 150}},
        {"Smooth Jazz",   {128, 128, 128}, {190, 110, 55, 120, 80, 110, 90, 128}},
        {"Honker",        {128, 128, 128}, {255, 200, 90, 160, 30, 122, 25, 100}},
        {"Hollow Reed",   {128, 128, 128}, {200, 128, 128, 110, 51, 122, 59, 128}},
        {"Straight Tone", {128, 128, 128}, {204, 128, 51, 80, 0, 122, 59, 128}},
        {"Soft Swell",    {128, 128, 128}, {204, 120, 51, 150, 60, 105, 170, 128}},
    };
    static constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    static constexpr bool kStruck = false;   // blown: holds while the note does
};

inline const studio::FolderSynthInfo& info() { return tw_stk::folder_info<Synth>(); }

}  // namespace tw_synth_stk_sax
