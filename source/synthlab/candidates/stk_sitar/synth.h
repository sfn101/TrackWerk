// SITAR: STK's Sitar (Perry R. Cook, Gary P. Scavone; the STK core library native/vendor/stk, MIT-style), as a
// TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// A plucked string (a delay line, a one-zero loss filter) excited by a burst of enveloped noise, that starts a little
// off its pitch and glides to it: the jawari bridge's pitch bend. Struck: it decays on its own.
//   macro A  Pluck    how hard the string is plucked (the noise burst's level); centre = as stored
//   macro B  Sustain  how long the string rings; centre = STK's (it rings longer high up)
//   macro C  Bend     how far off pitch the pluck starts (STK's 5 % at the centre)
#pragma once
#include "Sitar.h"
#include "tw_stk_folder.h"

namespace tw_synth_stk_sitar {

enum K { kPluck, kSustain, kBend, kBurst, kCount };

class Voice final : public tw_stk::Voice<Voice> {
public:
    static constexpr int kCount = K::kCount;
    static constexpr double kLow = 30.0, kHigh = 4000.0;
    float gain = 2.2f;   // to the neighbours' level (build notes)

    void apply(const int* k, const int* m) {
        pluck_ = tw_stk::mix(k[kPluck], m[0]);
        sustain_ = tw_stk::mix(k[kSustain], m[1]);
        bend_ = 0.1 * tw_stk::mix(k[kBend], m[2]);
        s_.burst(tw_stk::expo(tw_stk::unit(k[kBurst]), 0.005, 0.5));
        s_.sustain(sustain_);
    }
    void restart(double hz) {
        s_.restart();
        s_.play(hz, bend_);
        s_.strike(pluck_);   // Sitar::noteOn's pluck and level, the pitch already set by play()
        s_.sustain(sustain_);
    }
    void pitch(double hz) { s_.retune(hz); s_.sustain(sustain_); }
    stk::StkFloat tick() { return s_.tick(); }

private:
    struct Sitar : stk::Sitar {
        Sitar() : stk::Sitar(kLow) {}
        // Sitar::noteOn without its setFrequency (play() sets the pitch).
        void strike(double amplitude) { pluck(amplitude); amGain_ = 0.1 * amplitude; }
        // Sitar::setFrequency with the bend as a knob (STK: 5 %): the pluck starts off pitch and glides to it.
        void play(double hz, double bend) {
            targetDelay_ = stk::Stk::sampleRate() / hz;
            delay_ = targetDelay_ * (1.0 + bend * noise_.tick());
            delayLine_.setDelay(delay_);
            base_ = 0.995 + hz * 0.0000005;
            if (base_ > 0.9995) base_ = 0.9995;
        }
        // A pitch move during the note keeps the glide where it is.
        void retune(double hz) {
            const double target = stk::Stk::sampleRate() / hz;
            delay_ *= target / targetDelay_;
            targetDelay_ = target;
            delayLine_.setDelay(delay_);
            base_ = 0.995 + hz * 0.0000005;
            if (base_ > 0.9995) base_ = 0.9995;
        }
        // The loop gain: STK's at the centre, half or twice the ring time at the ends.
        void sustain(double v) { loopGain_ = 1.0 - (1.0 - base_) * std::pow(4.0, 0.5 - v); }
        void burst(double decay) { envelope_.setDecayTime(decay); }
        void restart() {
            clear();
            envelope_.setValue(0.0);   // also sets the sustain level: put STK's back
            envelope_.setSustainLevel(0.0);
            noise_.setSeed(1);
        }
        double base_ = 0.995;
    };
    Sitar s_;
    double pluck_ = 0.8, sustain_ = 0.5, bend_ = 0.05;
};

struct Synth {
    using V = Voice;
    static constexpr const char* kName = "SITAR";
    static constexpr const char* kMacros[3] = {"Pluck", "Sustain", "Bend"};
    static constexpr int kCount = K::kCount, kShown = kCount;
    static constexpr tw_stk::Knob kKnobs[kCount] = {
        {"Pluck", "String", "%", 204},
        {"Sustain", "String", "%", 128},           // STK's loop gain
        {"Bend", "String", "%", 128},              // STK's 5 %
        {"Pluck length", "String", "ms", 115},     // STK's 40 ms noise burst
    };
    //                                                        pl  sus bend len
    static constexpr tw_stk::Preset kPresets[] = {
        {"Sitar",         {128, 128, 128}, {204, 128, 128, 115}},
        {"Long Drone",    {128, 128, 128}, {190, 220, 100, 115}},
        {"Short Pluck",   {128, 128, 128}, {220, 50, 128, 90}},
        {"Deep Bend",     {128, 128, 128}, {210, 150, 255, 115}},
        {"Straight",      {128, 128, 128}, {204, 140, 0, 115}},
        {"Soft Tanpura",  {128, 128, 128}, {120, 235, 60, 170}},
        {"Hard Strike",   {128, 128, 128}, {255, 128, 160, 60}},
        {"Noisy Buzz",    {128, 128, 128}, {120, 170, 128, 220}},
    };
    static constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    static constexpr bool kStruck = true;
};

inline const studio::FolderSynthInfo& info() { return tw_stk::folder_info<Synth>(); }

}  // namespace tw_synth_stk_sitar
