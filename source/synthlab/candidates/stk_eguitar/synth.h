// E.GUITAR: an electric guitar and bass on STK's Guitar and StifKarp (Perry R. Cook, Gary P. Scavone; the STK core
// library native/vendor/stk, MIT-style), with a pickup, amp and cabinet of our own, as a TrackWerk folder synth
// (studio/folder_synth.h). Adapter, pickup, amp and cabinet: GPL-3.0-or-later.
//
// Guitar: STK's Guitar, plucked strings (Twang waveguides) coupled through the bridge, each excited by a filtered noise
// burst (the pick); one, two or three strings per note (a power chord). Bass: STK's StifKarp, a stiff plucked string.
// Then, as part of the instrument (an electric guitar's own sound, not a rack effect):
//   pickup  the pickup's place on the string (a comb at that fraction of the period) and its coil resonance (a
//           resonant low-pass); neck, middle or bridge;
//   amp     drive into a soft, slightly asymmetric clipper, worked at twice the rate; a DC blocker after it;
//   cabinet a speaker's band: high-pass and two low-passes (combo 1x12, stack 4x12, bass 1x15, or off: DI);
//   feedback the amp's output back into the strings, 10 ms later (the guitar held near the amp).
// Struck: it decays on its own (a feedback note sustains).
//   macro A  Palm mute  the strings damped at the bridge: short and dark; centre = as stored
//   macro B  Drive      clean to crunch to high gain; centre = as stored
//   macro C  Feedback   the amp's sound back into the strings; centre = as stored
#pragma once
#include "DelayL.h"
#include "Guitar.h"
#include "PoleZero.h"
#include "StifKarp.h"
#include "tw_stk_folder.h"

namespace tw_synth_stk_eguitar {

enum K { kModel, kChord, kPalmMute, kDrive, kFeedback, kPickup, kTone, kCabinet, kLevel,
         kPluck, kPickPosition, kSustain, kPickSoftness, kCoupling, kCouplingTone, kStiffness, kCount };

class Voice final : public tw_stk::Voice<Voice> {
public:
    static constexpr int kCount = K::kCount;
    static constexpr double kLow = 25.0, kHigh = 3000.0;
    float gain = 1.f;

    Voice() : comb_(stk::Stk::sampleRate() / kLow + 2.0, stk::Stk::sampleRate() / kLow + 2.0),
              feedback_(480.0, 512) {
        dc_.setBlockZero();
        g_.prepare();
    }

    void apply(const int* k, const int* m) {
        bass_ = tw_stk::choice(k[kModel], 2) == 1;
        chord_ = tw_stk::choice(k[kChord], 4);
        mute_ = tw_stk::mix(k[kPalmMute], m[0]);
        const double drive = tw_stk::mix(k[kDrive], m[1]);
        const double fb = tw_stk::mix(k[kFeedback], m[2]);
        feedbackGain_ = 0.08 * fb * fb;
        pre_ = tw_stk::expo(drive, 0.5, 80.0);
        bias_ = 0.2 * drive;
        // About the same loudness at any drive; StifKarp's bass string is louder than the guitar's strings.
        level_ = (bass_ ? 0.7 : 1.0) * 0.9 * tw_stk::unit(k[kLevel]) / clip(0.25 * pre_);
        pickup_ = tw_stk::choice(k[kPickup], 3);
        tone_ = tw_stk::unit(k[kTone]);
        pluck_ = 0.25 + 0.75 * tw_stk::unit(k[kPluck]);
        position_ = tw_stk::unit(k[kPickPosition]);
        sustain_ = 0.97 + 0.0299 * tw_stk::unit(k[kSustain]);
        const double softness = 0.95 * tw_stk::unit(k[kPickSoftness]);
        if (softness != softness_) { softness_ = softness; g_.pick(softness); }
        g_.controlChange(2, 128.0 * tw_stk::unit(k[kCoupling]));                // the bridge coupling
        g_.controlChange(1, 128.0 * tw_stk::unit(k[kCouplingTone]));            // its filter
        g_.setPluckPosition(position_);
        b_.setPickupPosition(position_);
        b_.setStretch(0.9 + 0.1 * (1.0 - tw_stk::unit(k[kStiffness])));       // controlChange 1
        cabinet(tw_stk::choice(k[kCabinet], 4));
        damp();
        voicing();
    }
    void restart(double hz) {
        hz_ = hz;
        g_.restart();
        b_.restart();
        comb_.clear();
        pickupFilter_.clear();
        dc_.clear();
        for (auto& f : cab_) f.clear();
        feedback_.clear();
        last_ = 0.0;
        fed_ = 0.0;
        if (bass_) {
            b_.noteOn(hz, pluck_);
        } else {
            for (int s = 0; s < strings(); ++s) g_.noteOn(guitar(hz) * kInterval[chord_][s], pluck_, s);
        }
        damp();
        voicing();
    }
    void pitch(double hz) {
        hz_ = hz;
        if (bass_) b_.setFrequency(hz);
        else for (int s = 0; s < strings(); ++s) g_.setFrequency(guitar(hz) * kInterval[chord_][s], s);
        damp();
        voicing();
    }
    stk::StkFloat tick() {
        const double s = bass_ ? b_.tick() : g_.tick(fed_);
        // The pickup: where it sits on the string, then its coil's resonance.
        const double p = pickupFilter_.tick(s - comb_.tick(s));
        // The amp, at twice the rate (the midpoint, then the sample), averaged back down.
        const double a = 0.5 * (clip(pre_ * 0.5 * (p + last_) + bias_) + clip(pre_ * p + bias_)) - clip(bias_);
        last_ = p;
        double y = dc_.tick(a);
        if (cabinet_) for (auto& f : cab_) y = f.tick(y);
        fed_ = feedbackGain_ * feedback_.tick(y);
        return y * level_;
    }

private:
    static constexpr double kInterval[4][3] = {{1.0, 1.0, 1.0}, {1.0, 1.4983070768766815, 1.0},
                                               {1.0, 1.4983070768766815, 2.0}, {1.0, 2.0, 1.0}};
    static constexpr int kStrings[4] = {1, 2, 3, 2};
    int strings() const { return kStrings[chord_]; }
    static double guitar(double hz) { return hz < 55.0 ? 55.0 : hz; }   // STK's Twang strings reach 50 Hz
    // A soft clipper: tanh's shape (a rational approximation), flat past ±3.
    static double clip(double x) {
        if (x > 3.0) return 1.0;
        if (x < -3.0) return -1.0;
        const double x2 = x * x;
        return x * (27.0 + x2) / (27.0 + 9.0 * x2);
    }
    // The strings' damping: the sustain, less with the palm on them.
    void damp() {
        double g = sustain_ - 0.035 * mute_;
        if (g < 0.9) g = 0.9;
        if (bass_) b_.setBaseLoopGain(g);
        else for (int s = 0; s < strings(); ++s) g_.setLoopGain(g, s);
    }
    // The pickup at the note: the comb at its place on the string, its resonance darkened by the tone and the mute.
    void voicing() {
        static constexpr double kPlace[3] = {0.25, 0.16, 0.08}, kHz[3] = {2800.0, 3500.0, 4300.0}, kQ[3] = {1.8, 2.2, 2.6};
        double d = kPlace[pickup_] * stk::Stk::sampleRate() / (hz_ > 0.0 ? hz_ : 220.0);   // hz_: 0 before the first note
        if (d < 1.0) d = 1.0;
        comb_.setDelay(d);
        const double fc = kHz[pickup_] * std::pow(2.0, 1.5 * (tone_ - 0.5)) * (1.0 - 0.45 * mute_);
        pickupFilter_.setLowPass(fc, kQ[pickup_] * (1.0 - 0.4 * mute_));
    }
    void cabinet(int c) {
        if (c == cabinetType_) return;
        cabinetType_ = c;
        cabinet_ = c != 0;
        static constexpr double kHp[4] = {0, 80.0, 70.0, 40.0}, kHpQ[4] = {0, 0.7, 1.0, 0.8};
        static constexpr double kLp1[4] = {0, 5000.0, 3800.0, 2500.0}, kLp1Q[4] = {0, 1.2, 1.5, 0.9};
        static constexpr double kLp2[4] = {0, 6500.0, 5500.0, 4000.0};
        if (!cabinet_) return;
        cab_[0].setHighPass(kHp[c], kHpQ[c]);
        cab_[1].setLowPass(kLp1[c], kLp1Q[c]);
        cab_[2].setLowPass(kLp2[c]);
    }

    // STK's Guitar, three strings, its pick reachable.
    struct Guitar : stk::Guitar {
        Guitar() : stk::Guitar(3) {}
        // STK filters its noise-burst pick once, when it's made; keep the burst unfiltered, to filter it again when the
        // pick's softness moves (STK's own setBodyFile would make a Noise: an allocation).
        void prepare() {
            pickFilter_.setPole(0.0);
            setBodyFile("");
            n_ = excitation_.frames() < kBurst ? static_cast<unsigned int>(excitation_.frames()) : kBurst;
            for (unsigned int i = 0; i < n_; ++i) raw_[i] = excitation_[i];
        }
        void pick(double pole) {
            pickFilter_.setPole(pole);
            pickFilter_.clear();
            for (unsigned int i = 0; i < n_; ++i) excitation_[i] = pickFilter_.tick(raw_[i]);
            double mean = 0.0;
            for (unsigned int i = 0; i < n_; ++i) mean += excitation_[i];
            mean /= n_ ? n_ : 1;
            for (unsigned int i = 0; i < n_; ++i) excitation_[i] -= mean;
        }
        void restart() {
            clear();
            couplingFilter_.clear();
            lastFrame_[0] = 0.0;
            for (auto& d : decayCounter_) d = 0;
        }
        static constexpr unsigned int kBurst = 256;
        double raw_[kBurst] = {};
        unsigned int n_ = 0;
    };
    // STK's StifKarp, its pluck noise from the start at every note.
    struct Bass : stk::StifKarp {
        Bass() : stk::StifKarp(20.0) {}
        void restart() {
            clear();
            for (auto& b : biquad_) b.clear();
            noise_.setSeed(1);
        }
    };

    Guitar g_;
    Bass b_;
    stk::DelayL comb_;
    stk::BiQuad pickupFilter_;
    stk::PoleZero dc_;
    stk::BiQuad cab_[3];
    stk::DelayL feedback_;
    bool bass_ = false, cabinet_ = false;
    int chord_ = 0, pickup_ = 0, cabinetType_ = -1;
    double mute_ = 0.0, pre_ = 1.0, bias_ = 0.0, level_ = 1.0, tone_ = 0.5, pluck_ = 0.8, position_ = 0.4;
    double sustain_ = 0.995, softness_ = -1.0, feedbackGain_ = 0.0, last_ = 0.0, fed_ = 0.0;
};

struct Synth {
    using V = Voice;
    static constexpr const char* kName = "E.GUITAR";
    static constexpr const char* kMacros[3] = {"Palm mute", "Drive", "Feedback"};
    static constexpr const char* const kModels[2] = {"Guitar", "Bass"};
    static constexpr const char* const kChords[4] = {"Single", "Power (5th)", "Power + octave", "Octave"};
    static constexpr const char* const kPickups[3] = {"Neck", "Middle", "Bridge"};
    static constexpr const char* const kCabinets[4] = {"Off (DI)", "Combo 1x12", "Stack 4x12", "Bass 1x15"};
    static constexpr int kCount = K::kCount, kShown = kPluck;   // model .. level
    static constexpr tw_stk::Knob kKnobs[kCount] = {
        {"Model", "Instrument", "", 0, 2, kModels},
        {"Chord", "Instrument", "", 0, 4, kChords},
        {"Palm mute", "Strings", "%", 0},
        {"Drive", "Amp", "%", 110},
        {"Feedback", "Amp", "%", 0},
        {"Pickup", "Pickup", "", 2, 3, kPickups},
        {"Tone", "Pickup", "%", 128},
        {"Cabinet", "Amp", "", 1, 4, kCabinets},
        {"Level", "Amp", "%", 128},
        // hidden from here on
        {"Pluck", "Strings", "%", 187},            // STK's 0.8 into the strings
        {"Pick position", "Strings", "%", 102},    // STK's 0.4
        {"Sustain", "Strings", "%", 213},          // STK's loop gain 0.995
        {"Pick softness", "Strings", "%", 255},    // STK's pick filter 0.95
        {"Body coupling", "Strings", "%", 170},    // STK's 0.01
        {"Coupling tone", "Strings", "%", 234},    // STK's 0.9
        {"Stiffness", "Bass", "%", 0},             // StifKarp's 0.9999
    };
    //                                                       model chord mute drive fb pickup tone cab level pluck pos sus soft coup ctone stiff
    static constexpr tw_stk::Preset kPresets[] = {
        {"Crunch",        {128, 128, 128}, {0, 0, 0, 110, 0, 2, 128, 1, 128, -1, -1, -1, -1, -1, -1, -1}},
        {"Clean Neck",    {128, 128, 128}, {0, 0, 0, 10, 0, 0, 140, 1, 200, -1, -1, 225, -1, -1, -1, -1}},
        {"Funk Chop",     {128, 128, 128}, {0, 0, 60, 25, 0, 1, 170, 1, 70, -1, 70, 190, 160, -1, -1, -1}},
        {"Power Chord",   {128, 128, 128}, {0, 1, 0, 170, 0, 2, 120, 2, 128, -1, -1, -1, -1, -1, -1, -1}},
        {"Chug",          {128, 128, 128}, {0, 1, 170, 200, 0, 2, 120, 2, 128, -1, -1, -1, -1, -1, -1, -1}},
        {"Metal Octaves", {128, 128, 128}, {0, 2, 40, 235, 0, 2, 130, 2, 128, -1, -1, -1, -1, -1, -1, -1}},
        {"Lead",          {128, 128, 128}, {0, 0, 0, 215, 60, 0, 120, 2, 128, -1, -1, 235, -1, -1, -1, -1}},
        {"Feedback Lead", {128, 128, 128}, {0, 0, 0, 230, 200, 2, 128, 2, 128, -1, -1, 245, -1, -1, -1, -1}},
        {"Blues Neck",    {128, 128, 128}, {0, 0, 0, 140, 20, 0, 100, 1, 128, -1, 120, 225, -1, -1, -1, -1}},
        {"Octave Clean",  {128, 128, 128}, {0, 3, 0, 30, 0, 1, 150, 1, 128, -1, -1, 225, -1, -1, -1, -1}},
        {"DI Pluck",      {128, 128, 128}, {0, 0, 0, 0, 0, 1, 128, 0, 200, -1, -1, -1, -1, -1, -1, -1}},
        {"Finger Bass",   {128, 128, 128}, {1, 0, 0, 20, 0, 0, 100, 3, 128, 170, 128, 215, -1, -1, -1, 30}},
        {"Pick Bass",     {128, 128, 128}, {1, 0, 0, 60, 0, 2, 150, 3, 128, 230, 40, 215, -1, -1, -1, 50}},
        {"Muted Bass",    {128, 128, 128}, {1, 0, 180, 30, 0, 0, 110, 3, 128, 200, 100, 200, -1, -1, -1, 20}},
        {"Fuzz Bass",     {128, 128, 128}, {1, 0, 0, 220, 0, 2, 110, 3, 128, 220, 60, 220, -1, -1, -1, 40}},
        {"Stiff Bass DI", {128, 128, 128}, {1, 0, 0, 0, 0, 1, 128, 0, 128, 200, 90, 225, -1, -1, -1, 120}},
    };
    static constexpr int kPresetCount = static_cast<int>(sizeof(kPresets) / sizeof(kPresets[0]));
    static constexpr bool kStruck = true;
};

inline const studio::FolderSynthInfo& info() { return tw_stk::folder_info<Synth>(); }

}  // namespace tw_synth_stk_eguitar
