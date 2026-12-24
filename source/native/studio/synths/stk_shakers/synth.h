// SHAKERS: STK's Shakers (Perry R. Cook; PhISEM and PhOLIES; the STK core library native/vendor/stk, MIT-style), as a
// TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// Physically informed stochastic event modelling: many small objects (beans, beads, timbrels, bells, coins, grains)
// collide at random while the shake's energy decays; each collision rings a few resonant filters. 23 instruments, from
// maraca and tambourine to water drops, a guiro and a wrench. Struck: one shake per note, decaying on its own.
//   macro A  Energy   how hard the shake is (the guiro's and wrench's number of scrapes); centre = as stored
//   macro B  Decay    how quickly the shake dies; centre = the instrument's own
//   macro C  Objects  how many objects collide (sparse to dense); centre = the instrument's own
#pragma once
#include "Shakers.h"
#include "tw_stk_folder.h"

namespace tw_synth_stk_shakers {

enum K { kInstrument, kEnergy, kDecay, kObjects, kResonance, kTune, kCount };
inline constexpr int kTypes = 23;
// Each instrument to about the neighbours' level (0.6 peak at Energy 80 %, measured): STK's differ by 8 times.
inline constexpr double kTrim[kTypes] = {0.66, 0.64, 0.47, 0.48, 0.26, 0.33, 0.42, 0.22, 0.42, 0.89, 0.23, 1.26, 0.40, 0.21, 0.23, 0.27, 0.26, 0.25, 0.18, 1.44, 0.98, 1.00, 0.74};

class Voice final : public tw_stk::Voice<Voice> {
public:
    static constexpr int kCount = K::kCount;
    static constexpr double kLow = 20.0, kHigh = 8000.0;
    float gain = 1.f;

    // One Shakers per instrument, made here: STK's Shakers allocates its filters when its type changes.
    Voice() { for (int i = 0; i < kTypes; ++i) s_[i].type(i); }

    void apply(const int* k, const int* m) {
        type_ = tw_stk::choice(k[kInstrument], kTypes);
        energy_ = tw_stk::mix(k[kEnergy], m[0]);
        decay_ = tw_stk::mix(k[kDecay], m[1]);
        objects_ = tw_stk::mix(k[kObjects], m[2]);
        resonance_ = tw_stk::unit(k[kResonance]);
        note_ = tw_stk::choice(k[kTune], 2) == 1;
        push();
    }
    void restart(double hz) {
        hz_ = hz;
        s_[type_].restart(seed());
        push();
        s_[type_].shake(energy_);
    }
    void pitch(double) { push(); }
    stk::StkFloat tick() { return s_[type_].tick() * kTrim[type_]; }

private:
    // The knobs through STK's controls: decay (11, __SK_ModFrequency_), objects (4, __SK_FootControl_; STK's own
    // comments in Shakers.cpp swap the two), resonance (1, ±2 octaves; Tune = Note moves it with the note, C4 = the
    // instrument's own).
    void push() {
        Shaker& s = s_[type_];
        s.controlChange(11, 128.0 * decay_);
        s.controlChange(4, 128.0 * objects_);
        double v = resonance_;
        if (note_) v += std::log(hz_ / 261.6255653) / std::log(4.0);
        s.controlChange(1, 128.0 * v);
    }
    struct Shaker : stk::Shakers {
        void type(int t) { setType(t); }
        static void clear(BiQuad& f) { for (int i = 0; i < 3; ++i) f.inputs[i] = f.outputs[i] = 0.0; }
        // A fresh instrument: its type set up again (filter gains, ratchet) and every state cleared.
        void restart(unsigned seed) {
            const int t = shakerType_;
            shakerType_ = -1;
            setType(t);
            for (unsigned int i = 0; i < nResonances_; ++i) clear(filters_[i]);
            clear(equalizer_);
            lastFrame_[0] = 0.0;
            twState_ = seed;   // this shake's collisions: differ note by note, the same in every render
        }
        // Shakers::noteOn's shake without its pitch-to-instrument mapping. The guiro and wrench scrape: 2..16 ratchets,
        // as its energy control does.
        void shake(double energy) {
            if (shakerType_ == 19 || shakerType_ == 20) {
                ratchetCount_ = 2 + static_cast<int>(energy * 14.0 + 0.5);
                ratchetDelta_ = baseRatchetDelta_ * ratchetCount_;
            } else {
                shakeEnergy_ = energy;
            }
        }
    };
    Shaker s_[kTypes];
    int type_ = 0;
    double energy_ = 0.8, decay_ = 0.5, objects_ = 0.5, resonance_ = 0.5;
    bool note_ = false;
};

struct Synth {
    using V = Voice;
    static constexpr const char* kName = "SHAKERS";
    static constexpr const char* kMacros[3] = {"Energy", "Decay", "Objects"};
    static constexpr const char* const kNames[kTypes] = {
        "Maraca", "Cabasa", "Sekere", "Tambourine", "Sleigh bells", "Bamboo chimes", "Sand paper", "Coke can",
        "Sticks", "Crunch", "Big rocks", "Little rocks", "Next mug", "Penny + mug", "Nickel + mug", "Dime + mug",
        "Quarter + mug", "Franc + mug", "Peso + mug", "Guiro", "Wrench", "Water drops", "Tuned bamboo"};
    static constexpr const char* const kTunes[2] = {"Fixed", "Note"};
    static constexpr int kCount = K::kCount, kShown = kCount;
    static constexpr tw_stk::Knob kKnobs[kCount] = {
        {"Instrument", "Shaker", "", 0, kTypes, kNames},
        {"Energy", "Shake", "%", 204},
        {"Decay", "Shake", "%", 128},              // the instrument's own
        {"Objects", "Shake", "%", 128},            // the instrument's own (+1)
        {"Resonance", "Shaker", "%", 128},         // the instrument's own, ±2 octaves
        {"Tune", "Shaker", "", 0, 2, kTunes},
    };
    //                                                        inst energy decay obj res tune
    static constexpr tw_stk::Preset kPresets[] = {
        {"Maraca",        {128, 128, 128}, {0, 204, 128, 128, 128, 0}},
        {"Cabasa",        {128, 128, 128}, {1, 204, 128, 128, 128, 0}},
        {"Sekere",        {128, 128, 128}, {2, 204, 128, 128, 128, 0}},
        {"Tambourine",    {128, 128, 128}, {3, 204, 128, 128, 128, 0}},
        {"Sleigh Bells",  {128, 128, 128}, {4, 204, 128, 128, 128, 0}},
        {"Bamboo Chimes", {128, 128, 128}, {5, 204, 128, 128, 128, 0}},
        {"Sand Paper",    {128, 128, 128}, {6, 204, 128, 128, 128, 0}},
        {"Coke Can",      {128, 128, 128}, {7, 204, 128, 128, 128, 0}},
        {"Sticks",        {128, 128, 128}, {8, 204, 128, 128, 128, 0}},
        {"Crunch",        {128, 128, 128}, {9, 204, 128, 128, 128, 0}},
        {"Little Rocks",  {128, 128, 128}, {11, 204, 128, 128, 128, 0}},
        {"Nickel Mug",    {128, 128, 128}, {14, 204, 128, 128, 128, 0}},
        {"Guiro",         {128, 128, 128}, {19, 204, 128, 128, 128, 0}},
        {"Wrench",        {128, 128, 128}, {20, 204, 128, 128, 128, 0}},
        {"Water Drops",   {128, 128, 128}, {21, 255, 255, 255, 128, 0}},
        {"Tuned Bamboo",  {128, 128, 128}, {22, 204, 128, 128, 128, 1}},
        {"Big Rocks",     {128, 128, 128}, {10, 204, 128, 128, 128, 0}},
        {"Next Mug",      {128, 128, 128}, {12, 204, 128, 128, 128, 0}},
        {"Penny Mug",     {128, 128, 128}, {13, 204, 128, 128, 128, 0}},
        {"Dime Mug",      {128, 128, 128}, {15, 204, 128, 128, 128, 0}},
        {"Quarter Mug",   {128, 128, 128}, {16, 204, 128, 128, 128, 0}},
        {"Franc Mug",     {128, 128, 128}, {17, 204, 128, 128, 128, 0}},
        {"Peso Mug",      {128, 128, 128}, {18, 204, 128, 128, 128, 0}},
    };
    static constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    static constexpr bool kStruck = true;
    static constexpr bool kVariesPerNote = true;   // each shake's noise, seeded per note
};

inline const studio::FolderSynthInfo& info() { return tw_stk::folder_info<Synth>(); }

}  // namespace tw_synth_stk_shakers
