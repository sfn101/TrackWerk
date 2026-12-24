// OB POLY adapter (synth.h says what it is). GPL-3.0-or-later.
//
// One TrackWerk voice is one OB engine with one key down: a voice card (two oscillators, the 2 / 4-pole filter, two
// envelopes) and the global LFO. The engine has no effects to leave out. Its amp envelope has a release, so the voice
// owns its note-off. Macros A, B, C are the panel's Cutoff, Resonance and filter Env amount (absolute, as stored in
// each preset); every other panel control is a knob except Portamento and the bend range (TrackWerk's slides do them).
#include "synth.h"

// The engine's own standard headers first, at global scope, so their include guards keep them out of the namespace.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <math.h>
#include <new>
#include <stdint.h>

#include "studio/synth_params.h"

#ifdef _MSC_VER
// MSVC has no __builtin_ctz (Noise.h uses it for the pink-noise row); a shim instead of a vendor edit.
#include <intrin.h>
static inline int tw_obxf_ctz(uint32_t v) {
  unsigned long i = 0;
  _BitScanForward(&i, v);
  return static_cast<int>(i);
}
#define __builtin_ctz tw_obxf_ctz
#endif

namespace tw_obxf {
#include "upstream/include/OB_Engine.h"
#include "upstream/src/OB_Engine.cpp"
}  // namespace tw_obxf

namespace tw_synth_pico_ob {
namespace {

using namespace tw_obxf;

struct Knob { int param; const char* name; const char* group; };
inline constexpr Knob kKnobs[] = {
    {OB_OSC1_MIX, "Osc 1 level", "Oscillators"},     {OB_OSC2_MIX, "Osc 2 level", "Oscillators"},
    {OB_OSC2_DETUNE, "Osc 2 detune", "Oscillators"}, {OB_PULSE_WIDTH, "Pulse width", "Oscillators"},
    {OB_OSC_SYNC, "Sync", "Oscillators"},            {OB_NOISE_MIX, "Noise", "Oscillators"},
    {OB_FOUR_POLE, "4 pole", "Filter"},              {OB_FILT_DECAY, "Filter decay", "Filter envelope"},
    {OB_AMP_ATTACK, "Attack", "Amp envelope"},       {OB_AMP_DECAY, "Decay", "Amp envelope"},
    {OB_AMP_SUSTAIN, "Sustain", "Amp envelope"},     {OB_AMP_RELEASE, "Release", "Amp envelope"},
    // hidden from here on
    {OB_OSC1_SAW, "Osc 1 saw", "Oscillators"},       {OB_OSC1_PULSE, "Osc 1 pulse", "Oscillators"},
    {OB_OSC2_SAW, "Osc 2 saw", "Oscillators"},       {OB_OSC2_PULSE, "Osc 2 pulse", "Oscillators"},
    {OB_PW_OFFSET, "Osc 2 PW offset", "Oscillators"}, {OB_CROSSMOD, "Cross mod", "Oscillators"},
    {OB_NOISE_COLOR, "Noise colour", "Oscillators"}, {OB_RINGMOD_MIX, "Ring mod", "Oscillators"},
    {OB_OSC1_PITCH, "Osc 1 pitch", "Oscillators"},   {OB_OSC2_PITCH, "Osc 2 pitch", "Oscillators"},
    {OB_BRIGHTNESS, "Brightness", "Oscillators"},    {OB_FILTER_KEYTRACK, "Key track", "Filter"},
    {OB_MULTIMODE, "Multimode", "Filter"},           {OB_PUSH_2POLE, "2-pole push", "Filter"},
    {OB_BP_BLEND, "BP blend", "Filter"},             {OB_XPANDER, "Xpander", "Filter"},
    {OB_XPANDER_MODE, "Xpander mode", "Filter"},     {OB_FILT_ATTACK, "Filter attack", "Filter envelope"},
    {OB_FILT_SUSTAIN, "Filter sustain", "Filter envelope"}, {OB_FILT_RELEASE, "Filter release", "Filter envelope"},
    {OB_ENV_TO_PITCH, "Env > pitch", "Filter envelope"}, {OB_ENV_PITCH_BOTH, "Env > pitch both", "Filter envelope"},
    {OB_ENV_TO_PW, "Env > PW", "Filter envelope"},   {OB_ENV_PW_BOTH, "Env > PW both", "Filter envelope"},
    {OB_LFO_RATE, "LFO rate", "LFO"},                {OB_LFO_WAVE, "LFO wave", "LFO"},
    {OB_LFO_TO_PITCH, "LFO > pitch", "LFO"},         {OB_LFO_TO_PW, "LFO > PW", "LFO"},
    {OB_LFO_TO_CUTOFF, "LFO > cutoff", "LFO"},       {OB_LFO_TO_VOL, "LFO > volume", "LFO"},
    {OB_VOICE_SLOP, "Slop", "Output"},               {OB_VOLUME, "Volume", "Output"},
};
inline constexpr int kCount = static_cast<int>(sizeof(kKnobs) / sizeof(kKnobs[0]));
inline constexpr int kShown = 12;
inline constexpr float kTrim = 1.6f;   // first sound peaks about 0.5 at 220 Hz, 3 dB under the DX7, as its neighbours
inline constexpr int kMacroParam[3] = {OB_CUTOFF, OB_RESONANCE, OB_FILTER_ENV_AMT};
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");
// All 351 factory patches (OB-Xf's, converted by upstream): 16 favourites across its categories, then the rest in order.
inline constexpr int kFavourites[] = {172, 22, 42, 54, 57, 272, 267, 284, 328, 214, 226, 229, 300, 152, 109, 238};
inline constexpr int kPresets = OB_NPRESETS;
static_assert(kFavourites[0] < OB_NPRESETS && kFavourites[8] < OB_NPRESETS, "a preset outside the patch table");

int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }
int steps_of(int param) { return obParams[param].steps; }
// A switch or rotary knob reads by equal parts (choices); the engine gets the middle of the step.
int value_to_byte(int param, float v) {
    const int n = steps_of(param);
    if (!n) return to_byte(v);
    int s = static_cast<int>(v * n);
    s = s < 0 ? 0 : s >= n ? n - 1 : s;
    return (s * 256 + 128) / n;
}
float byte_to_value(int param, int byte) {
    const int n = steps_of(param);
    return n ? (byte * n / 256 + 0.5f) / n : byte / 255.f;
}

class Voice final : public studio::FolderVoice {
public:
    Voice() {
        engine_.init(48000.f);
        engine_.setParam(OB_PORTAMENTO, 0.f);
        engine_.setParam(OB_BEND_RANGE, 0.f);   // 2 semitones
        for (int& v : last_) v = -1;
    }
    void start(float hz) override {
        if (held_) engine_.noteOff(static_cast<uint8_t>(key_));
        key_ = key_for(hz);
        held_ = true;
        strike_ = true;   // the key goes down in render(), once the engine has this patch
    }
    void release() override {
        if (held_ && !strike_) engine_.noteOff(static_cast<uint8_t>(key_));
        held_ = false;
        strike_ = false;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        const float macro[3] = {a, b, c};
        for (int m = 0; m < 3; ++m) {
            const int byte = to_byte(macro[m]);
            if (byte != last_[kCount + m]) { last_[kCount + m] = byte; engine_.setParam(static_cast<uint8_t>(kMacroParam[m]), byte / 255.f); }
        }
        for (int i = 0; i < kCount; ++i)
            if (controls[i] != last_[i]) {
                last_[i] = controls[i];
                engine_.setParam(static_cast<uint8_t>(kKnobs[i].param), byte_to_value(kKnobs[i].param, controls[i]));
            }
        if (strike_) {
            strike_ = false;
            key_ = key_for(hz);
            engine_.noteOn(static_cast<uint8_t>(key_), 100);
        }
        if (std::fabs(note_for(hz) - key_) > 1.9f && held_) {   // a slide past the bender's reach: the nearer key
            const int old = key_;
            key_ = key_for(hz);
            engine_.noteOn(static_cast<uint8_t>(key_), 100);
            engine_.noteOff(static_cast<uint8_t>(old));
        }
        bend(hz);
        engine_.renderBlock(out, frames);
        for (int i = 0; i < frames; ++i) out[i] *= kTrim;
    }

private:
    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }
    static int key_for(float hz) {
        const int k = static_cast<int>(std::lround(note_for(hz)));
        return k < 0 ? 0 : k > 127 ? 127 : k;
    }
    void bend(float hz) {
        const float semis = note_for(hz) - key_;
        engine_.setPitchBend(semis < -2.f ? -1.f : semis > 2.f ? 1.f : semis / 2.f);
    }
    OB_Engine engine_;
    int key_ = 60;
    bool held_ = false;
    bool strike_ = false;
    int last_[kCount + 3];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

const char* const kSwitch[] = {"Off", "On"};
const char* const kNoise[] = {"White", "Pink", "Red"};
const char* const kLfoWaves[] = {"Sine", "Triangle", "Saw", "Square", "S&H"};
const char* const kXpander[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15"};
const char* const* names_of(int param) {
    switch (steps_of(param)) {
        case 2: return kSwitch;
        case 3: return kNoise;
        case 5: return kLfoWaves;
        case 15: return kXpander;
        default: return nullptr;
    }
}

}  // namespace

const studio::FolderSynthInfo& info() {
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
    };
    static Tables t{};   // filled in place: the presets point into it
    static const bool filled = [] {
        for (int i = 0; i < kCount; ++i) {
            const int p = kKnobs[i].param;
            t.controls[i] = {kKnobs[i].name, kKnobs[i].group, "", value_to_byte(p, obPresets[kFavourites[0]].value[p]),
                             steps_of(p), names_of(p)};
        }
        int order[kPresets];
        studio::favourites_first(kFavourites, order);
        for (int k = 0; k < kPresets; ++k) {
            const ObPreset& pr = obPresets[order[k]];
            for (int i = 0; i < kCount; ++i) t.values[k][i] = value_to_byte(kKnobs[i].param, pr.value[kKnobs[i].param]);
            t.presets[k] = {pr.name, {to_byte(pr.value[kMacroParam[0]]), to_byte(pr.value[kMacroParam[1]]),
                                      to_byte(pr.value[kMacroParam[2]])}, t.values[k]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "OB POLY", {"Cutoff", "Resonance", "Env amount"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,
    };
    return i;
}

}  // namespace tw_synth_pico_ob
