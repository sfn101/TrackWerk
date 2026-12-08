// BRASS: STK's Brass (Perry R. Cook, Gary P. Scavone; the STK core library native/vendor/stk, MIT-style), as a
// TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// A lip-driven waveguide: the player's lips are a resonant filter tuned near the note, pushed by the mouth pressure
// against the bore's; the bore is one delay line (a slide sets its length) with a DC blocker. The lip tension picks
// which of the bore's modes speaks, as on a trumpet or trombone. Blown: it sounds while the note holds.
//   macro A  Breath   the breath pressure (soft to brassy); centre = as stored
//   macro B  Lips     the lip tension against the note (low: a lower mode or a growl; high: it jumps up)
//   macro C  Vibrato  the breath vibrato's depth; centre = as stored
#pragma once
#include "Brass.h"
#include "tw_stk_folder.h"

namespace tw_synth_stk_brass {

enum K { kBreath, kLips, kSlide, kVibrato, kRate, kAttack, kCount };

class Voice final : public tw_stk::Voice<Voice> {
public:
    static constexpr int kCount = K::kCount;
    static constexpr double kLow = 30.0, kHigh = 2000.0;
    float gain = 16.f;   // STK's Brass is quiet: to the neighbours' level (build notes)

    void apply(const int* k, const int* m) {
        pressure_ = tw_stk::mix(k[kBreath], m[0]);                              // Brass::noteOn's amplitude
        rate_ = 1.0 / (48.0 * tw_stk::expo(tw_stk::unit(k[kAttack]), 1.0, 1000.0));
        lips_ = tw_stk::mix(k[kLips], m[1]);
        slide_ = tw_stk::unit(k[kSlide]);
        b_.set(0.4 * tw_stk::mix(k[kVibrato], m[2]), 12.0 * tw_stk::unit(k[kRate]), pressure_);   // controlChange 1, 11
        tune();
    }
    void restart(double hz) {
        b_.restart();
        b_.setFrequency(hz);
        tune();
        b_.startBlowing(pressure_ > 0.001 ? pressure_ : 0.001, rate_);
    }
    // Brass::setFrequency puts the lips and slide back on the note: set them again.
    void pitch(double hz) { b_.setFrequency(hz); tune(); }
    stk::StkFloat tick() { return b_.tick(); }

private:
    void tune() {
        b_.controlChange(2, lips_ * 128.0);    // the lip tension: the note × 4^(2v - 1)
        b_.controlChange(4, slide_ * 128.0);   // the slide: the bore × (0.5 + v)
    }
    struct Brass : stk::Brass {
        Brass() : stk::Brass(kLow) {}
        void set(double vibrato, double rate, double pressure) {
            vibratoGain_ = vibrato;
            vibrato_.setFrequency(rate);
            maxPressure_ = pressure;   // a moving breath, without a new attack
        }
        void restart() {
            clear();
            adsr_.setValue(0.0);   // also sets the sustain level: put STK's back
            adsr_.setAllTimes(0.005, 0.001, 1.0, 0.010);
            vibrato_.reset();
        }
    };
    Brass b_;
    double pressure_ = 0.8, rate_ = 0.0008, lips_ = 0.5, slide_ = 0.5;
};

struct Synth {
    using V = Voice;
    static constexpr const char* kName = "BRASS";
    static constexpr const char* kMacros[3] = {"Breath", "Lips", "Vibrato"};
    static constexpr int kCount = K::kCount, kShown = kAttack;   // breath .. vibrato rate
    static constexpr tw_stk::Knob kKnobs[kCount] = {
        {"Breath", "Breath", "%", 204},
        {"Lip tension", "Lips", "%", 128},         // on the note
        {"Slide", "Bore", "%", 128},               // the bore at the note's length
        {"Vibrato", "Breath", "%", 0},             // STK's 0
        {"Vibrato rate", "Breath", "Hz", 130},     // STK's 6.1 Hz
        // hidden from here on
        {"Attack", "Breath", "ms", 120},           // about 26 ms, as Brass::noteOn at 0.8
    };
    //                                                        br  lips slide vib rate atk
    static constexpr tw_stk::Preset kPresets[] = {
        {"Trumpet",       {128, 128, 128}, {204, 128, 128, 0, 130, 120}},
        {"Soft Horn",     {128, 128, 128}, {140, 120, 128, 20, 120, 170}},
        {"Bright Brass",  {128, 128, 128}, {225, 135, 128, 0, 130, 90}},
        {"Trombone",      {128, 128, 128}, {210, 118, 140, 15, 115, 140}},
        {"Growl",         {128, 128, 128}, {140, 110, 128, 0, 130, 60}},
        {"Muted Lips",    {128, 128, 128}, {170, 140, 128, 0, 130, 120}},
        {"Vibrato Lead",  {128, 128, 128}, {210, 128, 128, 60, 140, 110}},
        {"Swell Section", {128, 128, 128}, {170, 128, 128, 0, 110, 170}},
        {"Overtone",      {128, 128, 128}, {170, 150, 128, 0, 130, 100}},
    };
    static constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    static constexpr bool kStruck = false;   // blown: holds while the note does
};

inline const studio::FolderSynthInfo& info() { return tw_stk::folder_info<Synth>(); }

}  // namespace tw_synth_stk_brass
