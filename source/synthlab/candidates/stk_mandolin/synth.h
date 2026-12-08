// MANDOLIN: STK's Mandolin (Perry R. Cook, Gary P. Scavone; the STK core library native/vendor/stk, MIT-style), as a
// TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// Two slightly detuned strings (STK's Twang: a waveguide with a pluck-position comb) excited by a recorded body
// impulse, one of twelve (mand1..12, compiled in: the core's rawwaves), played back at a rate that sets the body's size.
// Struck: it decays on its own.
//   macro A  Position  where the strings are plucked (bridge: thin and bright; middle: round); centre = as stored
//   macro B  Sustain   how long the strings ring; centre = as stored
//   macro C  Pluck     how hard (the body impulse's level); centre = as stored
#pragma once
#include "Mandolin.h"
#include "tw_stk_folder.h"

namespace tw_synth_stk_mandolin {

enum K { kPluck, kPosition, kSustain, kBodySize, kDetune, kBody, kCount };

class Voice final : public tw_stk::Voice<Voice> {
public:
    static constexpr int kCount = K::kCount;
    static constexpr double kLow = 40.0, kHigh = 4000.0;
    float gain = 2.2f;   // to the neighbours' level (build notes)

    void apply(const int* k, const int* m) {
        pluck_ = tw_stk::mix(k[kPluck], m[2]);
        m_.setPluckPosition(tw_stk::mix(k[kPosition], m[0]));                  // controlChange 4
        m_.controlChange(11, 128.0 * tw_stk::mix(k[kSustain], m[1]));           // string damping: loop gain .97 .. 1
        m_.setBodySize(2.0 * tw_stk::unit(k[kBodySize]));                         // controlChange 2
        m_.setDetune(1.0 - 0.1 * tw_stk::unit(k[kDetune]));                       // controlChange 1
        m_.controlChange(128, 128.0 * (tw_stk::choice(k[kBody], 12) + 0.5) / 11.0);   // the body impulse (mic)
    }
    void restart(double hz) {
        m_.clear();
        m_.noteOn(hz, pluck_);   // the pitch, then the pluck: the body impulse from its start
    }
    void pitch(double hz) { m_.setFrequency(hz); }
    stk::StkFloat tick() { return m_.tick(); }

private:
    struct Mandolin : stk::Mandolin {
        Mandolin() : stk::Mandolin(kLow) {}
    };
    Mandolin m_;
    double pluck_ = 0.8;
};

struct Synth {
    using V = Voice;
    static constexpr const char* kName = "MANDOLIN";
    static constexpr const char* kMacros[3] = {"Position", "Sustain", "Pluck"};
    static constexpr const char* const kBodies[12] = {"Body 1", "Body 2", "Body 3", "Body 4", "Body 5", "Body 6",
                                                       "Body 7", "Body 8", "Body 9", "Body 10", "Body 11", "Body 12"};
    static constexpr int kCount = K::kCount, kShown = kBody + 1;
    static constexpr tw_stk::Knob kKnobs[kCount] = {
        {"Pluck", "String", "%", 204},
        {"Pick position", "String", "%", 102},     // STK's 0.4
        {"Sustain", "String", "%", 213},           // STK's loop gain 0.995
        {"Body size", "Body", "%", 128},           // the impulse at its own rate (STK's default)
        {"Detune", "String", "%", 13},             // STK's 0.995
        {"Body", "Body", "", 0, 12, kBodies},      // STK's mand1
    };
    //                                                        pl  pos sus size det body
    static constexpr tw_stk::Preset kPresets[] = {
        {"Mandolin",      {128, 128, 128}, {204, 102, 213, 128, 13, 0}},
        {"Bright Pick",   {128, 128, 128}, {230, 30, 200, 150, 13, 2}},
        {"Round Tremolo", {128, 128, 128}, {170, 128, 225, 128, 20, 5}},
        {"Bouzouki",      {128, 128, 128}, {215, 70, 235, 100, 30, 3}},
        {"Small Body",    {128, 128, 128}, {150, 102, 200, 210, 13, 7}},
        {"Big Body",      {128, 128, 128}, {204, 102, 225, 50, 13, 9}},
        {"Muted",         {128, 128, 128}, {200, 102, 80, 128, 10, 0}},
        {"Chorus Strings",{128, 128, 128}, {204, 110, 230, 128, 70, 4}},
        {"Harp Pluck",    {128, 128, 128}, {160, 128, 245, 90, 5, 11}},
    };
    static constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    static constexpr bool kStruck = true;
};

inline const studio::FolderSynthInfo& info() { return tw_stk::folder_info<Synth>(); }

}  // namespace tw_synth_stk_mandolin
