// OPEN303 (TrackWerk adapter, GPL-3.0-or-later): Robin Schmidt's Open303 (upstream/, MIT), the TB-303 voice.
//
// Open303's DSP classes are compiled here unchanged, inside namespace tw_open303 (its headers define global macros
// and an exp2 that clashes with <cmath>; synth.cmake keeps upstream/*.cpp from being compiled on their own). The voice
// is rosic::Open303's own signal path and note logic (rosic_Open303.h / .cpp, kept in upstream/ as the reference),
// without its sequencer and note list (the tracker is the sequencer) and with its two 200 KB wave tables shared by
// every voice. Per output sample: the slide (a slew limiter on the pitch), the main envelope through the two RC
// stages into the cutoff, the amp envelope with the accent's boost, then 4x oversampled: the blended saw / square
// wave tables, a pre-filter high-pass, the TeeBee filter and the elliptic anti-alias filter; then the all-pass,
// post high-pass and notch, the amp.
//   macro A  Cutoff     centre = as stored
//   macro B  Resonance  centre = as stored
//   macro C  Accent     the note's accent: 0 = a plain note; above 0 an accented one (the 303's accent step: short
//                       fixed decay, the accent sweep and the louder note), at Accent x C of the ACCENT pot.
// Slides: TrackWerk's GLD and slides move hz; Slide time smooths every move, as the 303's slide does.
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <new>
#include "studio/folder_synth.h"
#include "synth.h"

#ifdef _MSC_VER
// fft4g.c (Ooura's FFT, included by rosic_FourierTransformerRadix2.cpp below) declares its helpers inside its
// functions; MSVC binds those declarations to the global namespace, not to tw_open303 as the standard says, so on
// MSVC the helpers are also compiled here, at global scope. GCC and Clang find them in tw_open303.
#include "upstream/fft4g.c"
#endif

namespace tw_open303 {
#include "upstream/GlobalFunctions.cpp"
#include "upstream/rosic_RealFunctions.cpp"
#include "upstream/rosic_NumberManipulations.cpp"
#include "upstream/rosic_FunctionTemplates.cpp"
#include "upstream/rosic_Complex.cpp"
#include "upstream/rosic_FourierTransformerRadix2.cpp"
#include "upstream/rosic_MipMappedWaveTable.cpp"
#include "upstream/rosic_BlendOscillator.cpp"
#include "upstream/rosic_TeeBeeFilter.cpp"
#include "upstream/rosic_AnalogEnvelope.cpp"
#include "upstream/rosic_DecayEnvelope.cpp"
#include "upstream/rosic_LeakyIntegrator.cpp"
#include "upstream/rosic_BiquadFilter.cpp"
#include "upstream/rosic_OnePoleFilter.cpp"
#include "upstream/rosic_EllipticQuarterBandFilter.cpp"
}  // namespace tw_open303

namespace tw_synth_open303 {
namespace {

using namespace tw_open303;
using namespace tw_open303::rosic;

enum K {
    kWave, kCutoff, kResonance, kEnvMod, kDecay, kAccent, kSlide, kFilter,   // shown
    kVolume, kAmpDecay, kAmpSustain, kAccentDecay, kAttack, kAccentAttack, kPreHpf, kFeedbackHpf, kPostHpf,
    kCount
};
constexpr int kShown = kFilter + 1;
constexpr double kRate = 48000.0;
constexpr int kOversampling = 4;   // rosic::Open303::oversampling

double unit(int byte) { return byte < 0 ? 0.0 : byte > 255 ? 1.0 : byte / 255.0; }
double expo(double v, double lo, double hi) { return lo * pow(hi / lo, v); }
// A knob moved by its macro: the macro's centre leaves the knob as stored, its ends move it by half the range.
double mix(int byte, float macro) {
    const double v = byte / 255.0 + (macro - 0.5);
    return v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v;
}

// The saw and the 303 square: read-only once made, shared by every voice (Open303 keeps a pair per instance).
struct Tables {
    MipMappedWaveTable saw, square;
    Tables() {
        saw.setWaveform(MipMappedWaveTable::SAW303);
        square.setWaveform(MipMappedWaveTable::SQUARE303);   // the shipped plugin's shaper: 36.9 dB, 4.37, 180 deg
    }
};
Tables& tables() {
    static Tables t;
    return t;
}

class Voice final : public studio::FolderVoice {
public:
    // rosic::Open303::Open303() and setSampleRate(), without the sequencer.
    Voice() {
        Tables& t = tables();
        osc_.setWaveTable1(&t.saw);
        osc_.setWaveTable2(&t.square);
        mainEnv_.setNormalizeSum(false);
        ampEnv_.setAttack(0.0);
        ampEnv_.setDecay(1230.0);
        ampEnv_.setSustainLevel(0.0);
        ampEnv_.setRelease(0.5);
        ampEnv_.setTauScale(1.0);
        pitchSlew_.setTimeConstant(60.0);
        ampDeClicker_.setMode(BiquadFilter::LOWPASS12);
        ampDeClicker_.setGain(amp2dB(sqrt(0.5)));
        ampDeClicker_.setFrequency(200.0);
        rc1_.setTimeConstant(0.0);
        rc2_.setTimeConstant(15.0);
        highpass1_.setMode(OnePoleFilter::HIGHPASS);
        highpass2_.setMode(OnePoleFilter::HIGHPASS);
        allpass_.setMode(OnePoleFilter::ALLPASS);
        notch_.setMode(BiquadFilter::BANDREJECT);

        mainEnv_.setSampleRate(kRate);
        ampEnv_.setSampleRate(kRate);
        pitchSlew_.setSampleRate(static_cast<float>(kRate));
        ampDeClicker_.setSampleRate(static_cast<float>(kRate));
        rc1_.setSampleRate(static_cast<float>(kRate));
        rc2_.setSampleRate(static_cast<float>(kRate));
        highpass2_.setSampleRate(kRate);
        allpass_.setSampleRate(kRate);
        notch_.setSampleRate(kRate);
        highpass1_.setSampleRate(kOversampling * kRate);
        osc_.setSampleRate(kOversampling * kRate);
        filter_.setSampleRate(kOversampling * kRate);

        osc_.setPulseWidth(50.0);
        allpass_.setCutoff(14.008);
        notch_.setFrequency(7.5164);
        notch_.setBandwidth(4.7);
        for (int& v : last_) v = -1;
    }
    void start(float) override { fresh_ = true; released_ = false; }
    void release() override { released_ = true; if (!fresh_) ampEnv_.noteOff(); }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        const int cByte = static_cast<int>(lround((c < 0.f ? 0.f : c > 1.f ? 1.f : c) * 255.f));
        apply(k, a, b, cByte);
        const double f = hz >= 8.f ? (hz <= 12000.f ? hz : 12000.f) : 8.f;   // also NaN
        if (fresh_) {
            trigger(f, cByte > 0);
            if (released_) ampEnv_.noteOff();
        }
        oscFreq_ = f;
        for (int i = 0; i < frames; ++i) out[i] = static_cast<float>(sample());
    }

private:
    // Push what changed (the knobs, and the macros' A and B as moved knobs) to the engine, as Open303VST does.
    void apply(const int* k, float a, float b, int cByte) {
        const int cutoff = static_cast<int>(lround(mix(k[kCutoff], a) * 255.0));
        const int reso = static_cast<int>(lround(mix(k[kResonance], b) * 255.0));
        bool envChanged = false;
        if (cutoff != lastCutoff_) { lastCutoff_ = cutoff; cutoff_ = expo(unit(cutoff), 314.0, 2394.0); envChanged = true; }
        if (reso != lastReso_) { lastReso_ = reso; filter_.setResonance(100.0 * unit(reso)); }
        for (int i = 0; i < kCount; ++i) {
            if (k[i] == last_[i]) continue;
            last_[i] = k[i];
            const double v = unit(k[i]);
            switch (i) {
                case kWave: osc_.setBlendFactor(v); break;
                case kEnvMod: envMod_ = 100.0 * v; envChanged = true; break;
                case kDecay: normalDecay_ = expo(v, 200.0, 2000.0); break;
                case kSlide: pitchSlew_.setTimeConstant(static_cast<float>(0.2 * 500.0 * v)); break;   // setSlideTime
                case kFilter: filter_.setMode(std::min(k[i] * TeeBeeFilter::NUM_MODES / 256, TeeBeeFilter::NUM_MODES - 1)); break;
                case kVolume: ampScaler_ = dB2amp(-60.0 + 60.0 * v); break;
                case kAmpDecay: ampEnv_.setDecay(expo(v, 16.0, 3000.0)); break;
                case kAmpSustain: ampEnv_.setSustainLevel(k[i] <= 0 ? 0.0 : dB2amp(-60.0 + 60.0 * v)); break;
                case kAccentDecay: accentDecay_ = expo(v, 30.0, 3000.0); break;
                case kAttack: rc1_.setTimeConstant(expo(v, 0.3, 30.0)); break;        // setNormalAttack
                case kAccentAttack: rc2_.setTimeConstant(expo(v, 0.3, 30.0)); break;  // setAccentAttack
                case kPreHpf: highpass1_.setCutoff(expo(v, 10.0, 500.0)); break;
                case kFeedbackHpf: filter_.setFeedbackHighpassCutoff(expo(v, 10.0, 500.0)); break;
                case kPostHpf: highpass2_.setCutoff(expo(v, 10.0, 500.0)); break;
                default: break;   // kResonance, kCutoff (with their macros, above); kAccent (below)
            }
        }
        if (envChanged) envScalerAndOffset();
        accent_ = unit(k[kAccent]) * cByte / 255.0;   // setAccent: the pot, scaled by the note's accent
        if (!fresh_ && (cByte > 0) != accented_) {   // Open303::slideToNote: a slid note takes its accent, no retrigger
            accented_ = cByte > 0;
            ampEnv_.setRelease(accented_ ? 50.0 : 1.0);
            mainEnv_.setDecayTimeConstant(accented_ ? accentDecay_ : normalDecay_);
        }
        accentGain_ = accented_ ? accent_ : 0.0;
    }
    // Open303::triggerNote, from silence every time: a voice is reused, so every note starts as a fresh one
    // (Open303 only resets the oscillator and filters when it was idle; the RC stages and the amp envelope too here).
    void trigger(double f, bool accented) {
        fresh_ = false;
        osc_.resetPhase();
        filter_.reset();
        highpass1_.reset();
        highpass2_.reset();
        allpass_.reset();
        notch_.reset();
        antiAlias_.reset();
        ampDeClicker_.reset();
        rc1_.reset();
        rc2_.reset();
        ampEnv_.setInternalState(0.0);
        accented_ = accented;
        accentGain_ = accented ? accent_ : 0.0;
        ampEnv_.setRelease(accented ? 50.0 : 1.0);   // accentAmpRelease, normalAmpRelease
        mainEnv_.setDecayTimeConstant(accented ? accentDecay_ : normalDecay_);   // setMainEnvDecay (n1 = n2 = 1)
        pitchSlew_.setState(f);
        mainEnv_.trigger();
        ampEnv_.noteOn(true, 64, 64);
    }
    // Open303::calculateEnvModScalerAndOffset, the measured mapping.
    void envScalerAndOffset() {
        const double c0 = 3.138152786059267e+002, c1 = 2.394411986817546e+003;
        const double oF = 0.048292930943553, oC = 0.294391201442418;
        const double sLoF = 3.773996325111173, sLoC = 0.736965594166206;
        const double sHiF = 4.194548788411135, sHiC = 0.864344900642434;
        const double e = linToLin(envMod_, 0.0, 100.0, 0.0, 1.0);
        const double c = expToLin(cutoff_, c0, c1, 0.0, 1.0);
        envScaler_ = (1 - c) * (sLoF * e + sLoC) + c * (sHiF * e + sHiC);
        envOffset_ = oF * c + oC;
    }
    // Open303::getSample, without the sequencer (pitchWheelFactor = 1: hz carries the bends).
    double sample() {
        osc_.setFrequency(pitchSlew_.getSample(oscFreq_));
        osc_.calculateIncrement();
        const double mainEnvOut = mainEnv_.getSample();
        double tmp1 = rc1_.getSample(mainEnvOut);
        double tmp2 = rc2_.getSample(accentGain_ > 0.0 ? mainEnvOut : 0.0);
        tmp1 = envScaler_ * (tmp1 - envOffset_);
        tmp2 = accentGain_ * tmp2;
        filter_.setCutoff(cutoff_ * pow(2.0, tmp1 + tmp2));
        double ampEnvOut = ampEnv_.getSample();
        if (ampEnv_.isNoteOn()) ampEnvOut += 0.45 * mainEnvOut + accentGain_ * 4.0 * mainEnvOut;
        ampEnvOut = ampDeClicker_.getSample(ampEnvOut);
        double tmp = 0.0;
        for (int i = 0; i < kOversampling; ++i) {
            tmp = -osc_.getSample();
            tmp = highpass1_.getSample(tmp);
            tmp = filter_.getSample(tmp);
            tmp = antiAlias_.getSample(tmp);
        }
        tmp = allpass_.getSample(tmp);
        tmp = highpass2_.getSample(tmp);
        tmp = notch_.getSample(tmp);
        return tmp * ampEnvOut * ampScaler_;
    }

    BlendOscillator osc_;
    TeeBeeFilter filter_;
    AnalogEnvelope ampEnv_;
    DecayEnvelope mainEnv_;
    LeakyIntegrator pitchSlew_, rc1_, rc2_;
    BiquadFilter ampDeClicker_, notch_;
    OnePoleFilter highpass1_, highpass2_, allpass_;
    EllipticQuarterBandFilter antiAlias_;
    double oscFreq_ = 440.0, cutoff_ = 1000.0, envMod_ = 25.0, envScaler_ = 1.0, envOffset_ = 0.0;
    double normalDecay_ = 1000.0, accentDecay_ = 200.0, accent_ = 0.0, accentGain_ = 0.0, ampScaler_ = 1.0;
    bool fresh_ = true, accented_ = false, released_ = false;
    int lastCutoff_ = -1, lastReso_ = -1;
    int last_[kCount];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

constexpr int kPresets = 10;

}  // namespace

const studio::FolderSynthInfo& info() {
    tables();   // made here, off the audio thread, before any voice
    static const char* const kModes[] = {"Flat", "LP 6", "LP 12", "LP 18", "LP 24", "HP 6", "HP 12", "HP 18",
                                         "HP 24", "BP 12/12", "BP 6/18", "BP 18/6", "BP 6/12", "BP 12/6",
                                         "BP 6/6", "TB-303"};
    // The defaults are Open303VST's Init program (and Open303's own for the hidden knobs).
    static const studio::FolderControl kControls[kCount] = {
        {"Waveform", "Oscillator", "", 217},          // 0 saw .. 255 square; 0.85
        {"Cutoff", "Filter", "Hz", 58},               // 314 .. 2394 Hz; 500
        {"Resonance", "Filter", "%", 128},            // 50 %
        {"Env mod", "Filter", "%", 64},               // 25 %
        {"Decay", "Envelope", "ms", 77},              // 200 .. 2000 ms; 400
        {"Accent", "Accent", "%", 128},               // the ACCENT pot, 50 %
        {"Slide time", "Slide", "ms", 31},            // 0 .. 500 ms; 60 (the 303's)
        {"Filter type", "Filter", "", 3 * 16 + 8, 16, kModes},   // LP 18, the Init program's
        {"Volume", "Output", "dB", 230},              // -60 .. 0 dB; -6
        {"Amp decay", "Envelope", "ms", 212},         // 16 .. 3000 ms; 1230
        {"Amp sustain", "Envelope", "dB", 0},         // 0 = none (the 303), else -60 .. 0 dB
        {"Accent decay", "Accent", "ms", 105},        // 30 .. 3000 ms; 200
        {"Attack", "Envelope", "ms", 128},            // 0.3 .. 30 ms; 3
        {"Accent attack", "Accent", "ms", 128},       // 0.3 .. 30 ms; 3
        {"Pre-filter HP", "Filter", "Hz", 97},        // 10 .. 500 Hz; 44.5
        {"Feedback HP", "Filter", "Hz", 177},         // 150
        {"Post-filter HP", "Filter", "Hz", 58},       // 24
    };
    constexpr int L18 = 3 * 16 + 8, TB = 15 * 16 + 8;   // filter type choice bytes
    //                                       wave cut reso env dec acc sld filt  vol adec asus accd att aatt pre fb post
    static const int kValues[kPresets][kCount] = {
        {217, 58, 128, 64, 77, 128, 31, L18, 230, 212, 0, 105, 128, 128, 97, 177, 58},    // Init
        {0, 30, 217, 179, 45, 204, 31, L18, 230, 212, 0, 105, 128, 128, 97, 177, 58},     // Acid Squelch
        {0, 30, 217, 179, 45, 204, 31, L18, 204, 212, 0, 105, 128, 128, 97, 177, 58},     // Accent Squelch (-12 dB)
        {255, 81, 102, 77, 101, 128, 31, L18, 230, 212, 0, 105, 128, 128, 97, 177, 58},   // Square Bass
        {0, 0, 51, 38, 154, 128, 31, L18, 230, 212, 0, 105, 128, 128, 97, 177, 58},       // Dark Sub
        {0, 168, 242, 204, 25, 255, 31, L18, 196, 212, 0, 105, 128, 128, 97, 177, 58},    // Screamer (-14 dB)
        {128, 14, 179, 128, 223, 128, 31, L18, 230, 212, 0, 105, 128, 128, 97, 177, 58},  // Rubber
        {0, 101, 153, 153, 0, 128, 31, L18, 230, 212, 0, 105, 128, 128, 97, 177, 58},     // Pluck
        {0, 81, 191, 102, 198, 128, 102, L18, 230, 212, 0, 105, 128, 128, 97, 177, 58},   // Long Slide
        {0, 120, 191, 128, 60, 179, 31, TB, 217, 212, 0, 105, 128, 128, 97, 177, 58},     // TB Filter (-9 dB)
    };
    static const studio::FolderPreset kPresetTable[kPresets] = {
        {"Init", {128, 128, 0}, kValues[0]},          {"Acid Squelch", {128, 128, 0}, kValues[1]},
        {"Accent Squelch", {128, 128, 255}, kValues[2]}, {"Square Bass", {128, 128, 0}, kValues[3]},
        {"Dark Sub", {128, 128, 0}, kValues[4]},      {"Screamer", {128, 128, 255}, kValues[5]},
        {"Rubber", {128, 128, 0}, kValues[6]},        {"Pluck", {128, 128, 0}, kValues[7]},
        {"Long Slide", {128, 128, 0}, kValues[8]},    {"TB Filter", {128, 128, 128}, kValues[9]},
    };
    static const studio::FolderSynthInfo i = {
        "OPEN303", {"Cutoff", "Resonance", "Accent"}, 3, kControls, kCount, kShown, kPresetTable, kPresets,
        true, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true, false, nullptr, false, false, -1, nullptr, nullptr, true,   // monophonic
    };
    return i;
}

}  // namespace tw_synth_open303
