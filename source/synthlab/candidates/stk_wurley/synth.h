// WURLEY: STK's Wurley (Perry R. Cook, Gary P. Scavone; the STK core library native/vendor/stk, MIT-style), as a
// TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// A Wurlitzer electric piano by FM, from STK's FM base: two sine pairs (a 1:4 pair at the note, and a pair at a fixed
// 510 Hz with a feedback wave: the reed's bark), each operator with its own decaying envelope. The waves (sinewave,
// fwavblnk) are compiled in (the core's rawwaves). Struck: it decays on its own.
//   macro A  Bark      the 1:4 pair's modulation index (round to biting); centre = as stored
//   macro B  Tine      the fixed 510 Hz pair against the note's pair; centre = as stored
//   macro C  Velocity  how hard the key is struck (each operator's level); centre = as stored
#pragma once
#include "Wurley.h"
#include "tw_stk_folder.h"

namespace tw_synth_stk_wurley {

enum K { kVelocity, kBark, kTine, kDecay, kTremolo, kRate, kCount };

class Voice final : public tw_stk::Voice<Voice> {
public:
    static constexpr int kCount = K::kCount;
    static constexpr double kLow = 25.0, kHigh = 4200.0;
    float gain = 3.5f;   // to the neighbours' level (build notes)

    void apply(const int* k, const int* m) {
        velocity_ = tw_stk::mix(k[kVelocity], m[2]);
        w_.setControl1(2.0 * tw_stk::mix(k[kBark], m[0]));     // controlChange 2 (STK's 1.0 at the centre)
        w_.setControl2(2.0 * tw_stk::mix(k[kTine], m[1]));     // controlChange 4 (STK's 1.0 at the centre)
        decay_ = std::pow(4.0, 2.0 * (tw_stk::unit(k[kDecay]) - 0.5));
        w_.setModulationDepth(tw_stk::unit(k[kTremolo]));      // controlChange 1
        w_.setModulationSpeed(16.0 * tw_stk::unit(k[kRate]));  // controlChange 11 (STK's 8 Hz at the centre)
        w_.times(decay_);
    }
    void restart(double hz) {
        w_.restart(decay_);
        w_.noteOn(hz, velocity_);
    }
    void pitch(double hz) { w_.setFrequency(hz); }
    stk::StkFloat tick() { return w_.tick(); }

private:
    struct Wurley : stk::Wurley {
        // STK's envelopes, their decays scaled (1 = STK's).
        void times(double scale) {
            adsr_[0]->setAllTimes(0.001, 1.50 * scale, 0.0, 0.04);
            adsr_[1]->setAllTimes(0.001, 1.50 * scale, 0.0, 0.04);
            adsr_[2]->setAllTimes(0.001, 0.25 * scale, 0.0, 0.04);
            adsr_[3]->setAllTimes(0.001, 0.15 * scale, 0.0, 0.04);
        }
        void restart(double scale) {
            for (int i = 0; i < 4; ++i) {
                adsr_[i]->setValue(0.0);
                waves_[i]->reset();
                waves_[i]->addPhaseOffset(0.0);
            }
            times(scale);   // setValue set the sustain levels: put them back
            twozero_.clear();
            vibrato_.reset();
        }
    };
    Wurley w_;
    double velocity_ = 0.8, decay_ = 1.0;
};

struct Synth {
    using V = Voice;
    static constexpr const char* kName = "WURLEY";
    static constexpr const char* kMacros[3] = {"Bark", "Tine", "Velocity"};
    static constexpr int kCount = K::kCount, kShown = kTremolo;   // velocity .. decay
    static constexpr tw_stk::Knob kKnobs[kCount] = {
        {"Velocity", "Keys", "%", 204},
        {"Bark", "Operators", "%", 128},           // STK's control 1 = 1.0
        {"Tine", "Operators", "%", 128},           // STK's control 2 = 1.0
        {"Decay", "Keys", "%", 128},               // STK's envelopes
        // hidden from here on: STK's tremolo, an effect: off here, the rack's tremolo does it
        {"Tremolo", "Tremolo", "%", 0},
        {"Tremolo rate", "Tremolo", "Hz", 128},    // STK's 8 Hz
    };
    //                                                        vel bark tine decay trem rate
    static constexpr tw_stk::Preset kPresets[] = {
        {"Wurlitzer",     {128, 128, 128}, {204, 128, 128, 128, 0, 128}},
        {"Soft Keys",     {128, 128, 128}, {140, 80, 100, 150, 0, 128}},
        {"Barking",       {128, 128, 128}, {240, 210, 128, 120, 0, 128}},
        {"Mellow Ballad", {128, 128, 128}, {170, 60, 70, 190, 0, 128}},
        {"Bell Tine",     {128, 128, 128}, {170, 110, 140, 150, 0, 128}},
        {"Short Stab",    {128, 128, 128}, {220, 160, 128, 40, 0, 128}},
        {"Long Sustain",  {128, 128, 128}, {190, 120, 110, 240, 0, 128}},
        {"Dirty Reed",    {128, 128, 128}, {255, 255, 140, 110, 0, 128}},
    };
    static constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    static constexpr bool kStruck = true;
};

inline const studio::FolderSynthInfo& info() { return tw_stk::folder_info<Synth>(); }

}  // namespace tw_synth_stk_wurley
