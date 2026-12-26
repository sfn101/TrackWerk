// JUNO-60 adapter (synth.h says what it is). GPL-3.0-or-later.
//
// One TrackWerk voice is one Juno with one key down: a voice card, the LFO, the high-pass, the chorus and the output
// stage. The Juno's contour has its own release, so the voice owns its note-off. The chorus is part of the Juno's
// sound, so it stays, as the panel's switch (Off / I / II / I+II); it is stereo, heard here as its mid.
//
// Patch: Knobs plays the knobs; any of the 56 factory patches (the owner's manual's chart) plays that patch, and the
// patch knobs rest. The arpeggiator and the volume are the instrument's, not the patch's (as on the Juno), so they
// play in both. With one key down the arpeggiator runs that key over its octave range; a chord command holds its keys.
// Macros move the patch or the knobs, centre = as stored: A the VCF frequency, B the resonance, C the contour's
// attack, decay and release together.
#include "synth.h"

#include <cmath>
#include <cstring>
#include <new>

#include "juno/juno.h"
#include "studio/synth_params.h"

namespace tw_synth_pico_j6 {
namespace {

struct Knob { int param; const char* name; const char* group; };
inline constexpr int kPatch = -1;   // not an engine parameter: the patch picker
inline constexpr Knob kKnobs[] = {
    {kPatch, "Patch", "Patch"},
    {JUNO_ARP_ON, "Arpeggio", "Arpeggio"},          {JUNO_ARP_MODE, "Arp mode", "Arpeggio"},
    {JUNO_ARP_RANGE, "Arp range", "Arpeggio"},      {JUNO_ARP_RATE, "Arp rate", "Arpeggio"},
    {JUNO_CHORUS, "Chorus", "Chorus"},              {JUNO_DCO_RANGE, "DCO range", "DCO"},
    {JUNO_DCO_SAW, "Saw", "DCO"},                   {JUNO_DCO_PULSE, "Pulse", "DCO"},
    {JUNO_DCO_PWM, "PWM", "DCO"},                   {JUNO_DCO_SUB_LEVEL, "Sub level", "DCO"},
    {JUNO_VCF_ENV, "VCF env", "VCF"},
    // hidden from here on
    {JUNO_LFO_RATE, "LFO rate", "LFO"},             {JUNO_LFO_DELAY, "LFO delay", "LFO"},
    {JUNO_DCO_LFO, "DCO LFO", "DCO"},               {JUNO_DCO_PWM_MODE, "PWM mode", "DCO"},
    {JUNO_DCO_SUB, "Sub", "DCO"},                   {JUNO_DCO_NOISE, "Noise", "DCO"},
    {JUNO_HPF, "HPF", "HPF"},                       {JUNO_VCF_FREQ, "VCF freq", "VCF"},
    {JUNO_VCF_RES, "VCF res", "VCF"},               {JUNO_VCF_POLARITY, "VCF env polarity", "VCF"},
    {JUNO_VCF_LFO, "VCF LFO", "VCF"},               {JUNO_VCF_KYBD, "VCF kybd", "VCF"},
    {JUNO_VCA_LEVEL, "VCA level", "VCA"},           {JUNO_VCA_MODE, "VCA mode", "VCA"},
    {JUNO_ENV_ATTACK, "Attack", "ENV"},             {JUNO_ENV_DECAY, "Decay", "ENV"},
    {JUNO_ENV_SUSTAIN, "Sustain", "ENV"},           {JUNO_ENV_RELEASE, "Release", "ENV"},
    {JUNO_TUNE, "Tune", "Output"},                  {JUNO_MASTER, "Volume", "Output"},
};
inline constexpr int kCount = static_cast<int>(sizeof(kKnobs) / sizeof(kKnobs[0]));
inline constexpr int kShown = 12;
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

// The presets: 15 favourites, one with the arpeggiator on, then the rest of the 56 factory patches in order.
struct PresetDef { int patch; bool arp; int arpMode, arpRange; const char* name; };
inline constexpr PresetDef kPresetDefs[] = {
    {0, false, 0, 0, nullptr},  {3, false, 0, 0, nullptr},  {6, false, 0, 0, nullptr},  {8, false, 0, 0, nullptr},
    {12, false, 0, 0, nullptr}, {15, false, 0, 0, nullptr}, {16, false, 0, 0, nullptr}, {18, false, 0, 0, nullptr},
    {20, false, 0, 0, nullptr}, {25, false, 0, 0, nullptr}, {28, false, 0, 0, nullptr}, {32, false, 0, 0, nullptr},
    {39, false, 0, 0, nullptr}, {43, false, 0, 0, nullptr}, {55, false, 0, 0, nullptr},
    {36, true, JUNO_ARP_UPDOWN, 1, "Popcorn Arp"},
};
inline constexpr int kFirst = static_cast<int>(sizeof(kPresetDefs) / sizeof(kPresetDefs[0]));
inline constexpr int kPresets = JUNO_NPROGRAMS + 1;   // + Popcorn Arp
// One voice card's level, brought to its neighbours' (Strings 1 at 220 Hz near DCO POLY's).
inline constexpr float kTrim = 7.f;   // first sound peaks about 0.5 at 220 Hz, 3 dB under the DX7, as its neighbours

int steps_of(int param) {
    if (param == kPatch) return JUNO_NPROGRAMS + 1;
    const JunoParamDesc& d = kJunoParams[param];
    return d.type == JUNO_T_ENUM || d.type == JUNO_T_SWITCH ? d.steps : 0;
}
int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }
// An engine value as a knob byte, and back: a switch or rotary knob reads by equal parts (choices), the engine
// wants the middle of its step.
int value_to_byte(int param, float v) {
    const int n = steps_of(param);
    return n ? (junoParamStep(v, n) * 256 + 128) / n : to_byte(v);
}
float byte_to_value(int param, int byte) {
    const int n = steps_of(param);
    return n ? junoParamFromStep(byte * n / 256, n) : byte / 255.f;
}
float clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }

class Voice final : public studio::FolderVoice {
public:
    Voice() {
        juno_.setSampleRate(48000.f);
        // Not on the panel and not TrackWerk's: the bender reaches 2 semitones, no octave shift, the LFO delay
        // starts with each note.
        juno_.setParameter(JUNO_BEND_RANGE, junoParamFromStep(2, 8));
        juno_.setParameter(JUNO_TRANSPOSE, junoParamFromStep(2, 5));
        juno_.setParameter(JUNO_LFO_TRIG, junoParamFromStep(0, 2));
        for (float& v : applied_) v = -1.f;
    }
    void start(float hz) override {
        if (held_) lift();
        key_ = key_for(hz);
        held_ = true;
        strike_ = true;   // the key goes down in render(), once the engine has this patch
    }
    void release() override {
        if (held_ && !strike_) lift();
        held_ = false;
        strike_ = false;
    }
    void set_chord(const float* ratios, int count) override {
        chordKeys_ = count < 1 ? 1 : count;
        for (int i = 1; i < chordKeys_; ++i) {   // the nearest key, and what is left as that key's tuning
            const float semis = 12.f * std::log2(ratios[i]);
            semis_[i] = static_cast<int>(std::lround(semis));
            cents_[i] = std::fabs(semis - semis_[i]) < 0.001f ? 0.f : semis - semis_[i];
        }
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        // The patch half: from the factory patch or from the knobs.
        const int patch = controls[0] * (JUNO_NPROGRAMS + 1) / 256;
        float p[JUNO_TOTAL_COUNT];
        for (int i = 0; i < JUNO_PARAM_COUNT; ++i) p[i] = patch > 0 ? junoPrograms[patch - 1].param[i] : 0.f;
        for (int k = 1; k < kCount; ++k) {
            const int param = kKnobs[k].param;
            if (param >= JUNO_PARAM_COUNT || patch == 0) p[param] = byte_to_value(param, controls[k]);
        }
        const float centre = 128.f / 255.f;
        p[JUNO_VCF_FREQ] = clamp01(p[JUNO_VCF_FREQ] + a - centre);
        p[JUNO_VCF_RES] = clamp01(p[JUNO_VCF_RES] + b - centre);
        for (int t : {JUNO_ENV_ATTACK, JUNO_ENV_DECAY, JUNO_ENV_RELEASE}) p[t] = clamp01(p[t] + c - centre);
        p[JUNO_BEND_RANGE] = junoParamFromStep(2, 8);
        p[JUNO_TRANSPOSE] = junoParamFromStep(2, 5);
        p[JUNO_LFO_TRIG] = junoParamFromStep(0, 2);
        p[JUNO_HOLD] = 0.f;
        const bool arpWas = applied_[JUNO_ARP_ON] >= 0.5f;
        for (int i = 0; i < JUNO_TOTAL_COUNT; ++i)
            if (p[i] != applied_[i]) { applied_[i] = p[i]; juno_.setParameter(i, p[i]); }
        // Switching the arpeggiator lets go of the keys (the engine's rule); the held key goes down again.
        if ((applied_[JUNO_ARP_ON] >= 0.5f) != arpWas && held_ && !strike_) { downCount_ = 0; press(); }
        if (strike_) {
            strike_ = false;
            key_ = key_for(hz);
            downCount_ = 0;
            press();
        }
        // A slide past the bender's reach moves to the nearer key, as a player would.
        if (std::fabs(note_for(hz) - key_) > 1.9f) key_ = key_for(hz);
        if (held_) press();
        bend(hz);
        float l[JUNO_BLOCK], r[JUNO_BLOCK];
        const int total = frames;
        while (frames > 0) {
            const int n = frames < JUNO_BLOCK ? frames : JUNO_BLOCK;
            juno_.processFloat(l, r, n);
            for (int i = 0; i < n; ++i) out[i] = (l[i] + r[i]) * 0.5f * kTrim;
            out += n;
            frames -= n;
        }
        // The engine's analog hiss (JUNO_HISS_LEVEL) never stops: once the key is up and no voice card sounds, silence,
        // so the voice can end.
        if (!held_ && juno_.activeVoices() == 0)
            for (float* o = out - total; o < out; ++o) *o = 0.f;
    }

private:
    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }
    static int key_for(float hz) {
        const int k = static_cast<int>(std::lround(note_for(hz)));
        return k < 0 ? 0 : k > 127 ? 127 : k;
    }
    int chord_key(int i) const {
        const int k = key_ + semis_[i];
        return k < 0 ? 0 : k > 127 ? 127 : k;
    }
    // The hand on the note's keys: those not down yet go down, those no longer in it come up.
    void press() {
        float tune[12] = {};
        for (int i = 1; i < chordKeys_; ++i) tune[chord_key(i) % 12] = cents_[i];
        if (std::memcmp(tune, tune_, sizeof tune) != 0) { std::memcpy(tune_, tune, sizeof tune); juno_.setKeyTune(tune); }
        int old[4], olds = downCount_;
        for (int i = 0; i < olds; ++i) old[i] = down_[i];
        downCount_ = 0;
        for (int i = 0; i < chordKeys_; ++i) {
            const int k = chord_key(i);
            if (has(down_, downCount_, k)) continue;
            down_[downCount_++] = k;
            if (!has(old, olds, k)) juno_.noteOn(k, 100);
        }
        for (int i = 0; i < olds; ++i) if (!has(down_, downCount_, old[i])) juno_.noteOff(old[i]);
    }
    void lift() {
        for (int i = 0; i < downCount_; ++i) juno_.noteOff(down_[i]);
        downCount_ = 0;
    }
    static bool has(const int* keys, int n, int k) {
        for (int i = 0; i < n; ++i) if (keys[i] == k) return true;
        return false;
    }
    void bend(float hz) {
        float semis = note_for(hz) - key_;
        semis = semis < -2.f ? -2.f : semis > 2.f ? 2.f : semis;
        const int b14 = static_cast<int>(std::lround(8192.f + semis * 4096.f));
        if (b14 != bend_) { bend_ = b14; juno_.setPitchBend(b14 > 16383 ? 16383 : b14); }
    }
    Juno juno_;
    int key_ = 60;               // the note's own key: the lowest of a chord
    int semis_[4] = {};          // a chord's keys above it
    float cents_[4] = {};        // and how far each is from its key, in semitones
    float tune_[12] = {};        // as the engine has them, by key of the octave
    int chordKeys_ = 1;
    int down_[4] = {}, downCount_ = 0;
    int bend_ = -1;
    bool held_ = false;
    bool strike_ = false;
    float applied_[JUNO_TOTAL_COUNT];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

}  // namespace

const studio::FolderSynthInfo& info() {
    static const char* const kSwitch[] = {"Off", "On"};
    struct Tables {
        studio::FolderControl controls[kCount];
        const char* patchNames[JUNO_NPROGRAMS + 1];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
    };
    static Tables t{};   // filled in place: the presets point into it
    static const bool filled = [] {
        t.patchNames[0] = "Knobs";
        for (int i = 0; i < JUNO_NPROGRAMS; ++i) t.patchNames[i + 1] = junoPrograms[i].name;
        // A knob's value as stored in patch `patch`, the arpeggiator and volume at the instrument's defaults.
        auto stored = [](int k, int patch) {
            const int param = kKnobs[k].param;
            if (param == kPatch) return (patch * 256 + 128) / (JUNO_NPROGRAMS + 1);
            return value_to_byte(param, param < JUNO_PARAM_COUNT ? junoPrograms[patch - 1].param[param]
                                                                 : junoInstrumentDefault(param));
        };
        for (int k = 0; k < kCount; ++k) {
            const int param = kKnobs[k].param;
            const int n = steps_of(param);
            const char* const* names = param == kPatch ? t.patchNames
                                       : n == 0 ? nullptr
                                       : kJunoParams[param].type == JUNO_T_SWITCH ? kSwitch : kJunoParams[param].labels;
            t.controls[k] = {kKnobs[k].name, kKnobs[k].group, "", stored(k, 1), n, names};
        }
        int favourites[kFirst - 1], order[JUNO_NPROGRAMS];
        for (int p = 0; p < kFirst - 1; ++p) favourites[p] = kPresetDefs[p].patch;
        studio::favourites_first(favourites, order);
        for (int p = 0; p < kPresets; ++p) {
            const PresetDef d = p < kFirst ? kPresetDefs[p] : PresetDef{order[p - 1], false, 0, 0, nullptr};
            for (int k = 0; k < kCount; ++k) t.values[p][k] = stored(k, d.patch + 1);
            if (d.arp) {
                for (int k = 0; k < kCount; ++k) {
                    const int param = kKnobs[k].param;
                    if (param == JUNO_ARP_ON) t.values[p][k] = 192;
                    if (param == JUNO_ARP_MODE) t.values[p][k] = (d.arpMode * 256 + 128) / JUNO_ARP_MODES;
                    if (param == JUNO_ARP_RANGE) t.values[p][k] = (d.arpRange * 256 + 128) / JUNO_ARP_RANGES;
                }
            }
            t.presets[p] = {d.name ? d.name : junoPrograms[d.patch].name, {128, 128, 128}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "JUNO-60", {"Cutoff", "Resonance", "Envelope"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true, false, nullptr, false, false, -1, nullptr, nullptr, false,
        [](const int* controls) {   // the arpeggiator runs over the keys held, so it plays a chord itself
            for (int k = 0; k < kCount; ++k)
                if (kKnobs[k].param == JUNO_ARP_ON) return byte_to_value(JUNO_ARP_ON, controls[k]) >= 0.5f;
            return false;
        },
    };
    return i;
}

}  // namespace tw_synth_pico_j6
