// MODAL BAR: STK's ModalBar (Perry R. Cook, Gary P. Scavone; the STK core library native/vendor/stk, MIT-style), as
// a TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// Four resonant modes (two-pole filters at the bar's mode ratios, some at fixed frequencies) struck by a recorded mallet
// (marmstk1, compiled in: the core's rawwaves), played faster for a harder stick, through a one-pole that darkens a soft
// strike. STK's nine bars: marimba, vibraphone, agogo, two woods, a resonant bar, beating modes, fixed modes, clump.
// Struck: it decays on its own.
//   macro A  Hardness  the stick's hardness (soft yarn to hard plastic); centre = as stored
//   macro B  Position  where the bar is struck (the modes' mix); centre = as stored
//   macro C  Strike    how hard (the level and brightness of the strike); centre = as stored
#pragma once
#include "ModalBar.h"
#include "tw_stk_folder.h"

namespace tw_synth_stk_modalbar {

enum K { kBar, kHardness, kPosition, kStrike, kDirect, kTremolo, kRate, kCount };

class Voice final : public tw_stk::Voice<Voice> {
public:
    static constexpr int kCount = K::kCount;
    static constexpr double kLow = 30.0, kHigh = 5000.0;
    float gain = 0.85f;   // to the neighbours' level (build notes)

    void apply(const int* k, const int* m) {
        const int bar = tw_stk::choice(k[kBar], 9);
        if (bar != bar_) { bar_ = bar; b_.setPreset(bar); }   // STK's bar: its modes, then the knobs below
        b_.setStickHardness(tw_stk::mix(k[kHardness], m[0]));                 // controlChange 2
        b_.setStrikePosition(tw_stk::mix(k[kPosition], m[1]));                // controlChange 4
        strike_ = 0.05 + 0.95 * tw_stk::mix(k[kStrike], m[2]);
        b_.set(tw_stk::unit(k[kDirect]), 0.3 * tw_stk::unit(k[kTremolo]), 12.0 * tw_stk::unit(k[kRate]));   // 8, 1, 11
    }
    void restart(double hz) {
        b_.restart();
        b_.noteOn(hz, strike_);   // the strike (the mallet from its start), then the modes at the note
    }
    void pitch(double hz) { b_.setFrequency(hz); }
    stk::StkFloat tick() { return b_.tick(); }

private:
    struct ModalBar : stk::ModalBar {
        void set(double direct, double tremolo, double rate) {
            directGain_ = direct;
            vibratoGain_ = tremolo;
            vibrato_.setFrequency(rate);
        }
        void restart() {
            clear();
            envelope_.setValue(0.0);
            vibrato_.reset();
        }
    };
    ModalBar b_;
    int bar_ = 0;   // ModalBar's constructor sets bar 0
    double strike_ = 0.8;
};

struct Synth {
    using V = Voice;
    static constexpr const char* kName = "MODAL BAR";
    static constexpr const char* kMacros[3] = {"Hardness", "Position", "Strike"};
    static constexpr const char* const kBars[9] = {"Marimba", "Vibraphone", "Agogo", "Wood 1", "Reso", "Wood 2",
                                                    "Beats", "Two fixed", "Clump"};
    static constexpr int kCount = K::kCount, kShown = kTremolo;   // bar .. direct
    static constexpr tw_stk::Knob kKnobs[kCount] = {
        {"Bar", "Bar", "", 0, 9, kBars},
        {"Stick hardness", "Mallet", "%", 110},    // the marimba's 0.43
        {"Strike position", "Mallet", "%", 114},   // the marimba's 0.45
        {"Strike", "Mallet", "%", 204},
        {"Direct", "Bar", "%", 24},                // the marimba's 0.09: the mallet heard directly
        // hidden from here on: STK's tremolo (the vibraphone's motor), an effect: off here, the rack's tremolo does it
        {"Tremolo", "Tremolo", "%", 0},
        {"Tremolo rate", "Tremolo", "Hz", 128},    // STK's 6 Hz
    };
    // The nine bars with STK's own hardness, position and direct mix, then variations.
    //                                                     bar hard pos strike dir trem rate
    static constexpr tw_stk::Preset kPresets[] = {
        {"Marimba",       {128, 128, 128}, {0, 110, 114, 204, 24, 0, 128}},
        {"Vibraphone",    {128, 128, 128}, {1, 100, 145, 204, 20, 0, 128}},
        {"Agogo",         {128, 128, 128}, {2, 155, 92, 204, 36, 0, 128}},
        {"Wood Block",    {128, 128, 128}, {3, 118, 96, 204, 12, 0, 128}},
        {"Reso Bar",      {128, 128, 128}, {4, 116, 64, 204, 26, 0, 128}},
        {"Log Drum",      {128, 128, 128}, {5, 80, 114, 204, 28, 0, 128}},
        {"Fixed Modes",   {128, 128, 128}, {7, 116, 116, 204, 18, 0, 128}},
        {"Clump",         {128, 128, 128}, {8, 100, 145, 204, 20, 0, 128}},
        {"Soft Marimba",  {128, 128, 128}, {0, 40, 128, 150, 10, 0, 128}},
        {"Hard Xylo",     {128, 128, 128}, {4, 230, 90, 240, 40, 0, 128}},
        {"Bowl Vibes",    {128, 128, 128}, {1, 50, 160, 170, 5, 0, 128}},
        {"Kalimba",       {128, 128, 128}, {7, 160, 60, 200, 50, 0, 128}},
    };
    static constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    static constexpr bool kStruck = true;
};

inline const studio::FolderSynthInfo& info() { return tw_stk::folder_info<Synth>(); }

}  // namespace tw_synth_stk_modalbar
