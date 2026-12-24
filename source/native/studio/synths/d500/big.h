// D500's settings past the 48 slots (studio/big_synth.h): every setting of the plugin's patch, by the ids of params.h.
// Extension byte i is entry i of entries(): the nine patch settings, then per tone (Upper, Lower) its 30 settings
// and its two partials' 50 each (269 in all). The value is (min + byte) * step.
#pragma once
#include <cstdio>
#include <cstring>
#include "params.h"
#include "studio/synth_params.h"

namespace tw_synth_d500 {

struct Setting {
    const char* id;
    const char* name;
    const char* group[2];   // a tone setting: Upper's and Lower's tab; a partial or patch one: the first
    const char* unit;
    int min, max;
    float step;
    int def[2];             // P1's and P2's default (a tone or patch setting: the first)
    const char* const* names;
};

inline const char* const kWaveNames[] = {"Saw", "Square", "Sine"};
inline const char* const kLfoSel[] = {"LFO 1", "LFO 2", "LFO 3"};
inline const char* const kLfoWaves[] = {"Triangle", "Saw", "Square", "Random"};
inline const char* const kLfoSyncs[] = {"Free", "Key"};
inline const char* const kOnOff[] = {"Off", "On"};
inline const char* const kBiasNames[] = {"Off", "Above", "Below"};
inline const char* const kKeyModes[] = {"Whole", "Dual", "Split"};
inline const char* const kStructures[] = {"1", "2", "3", "4", "5", "6", "7"};

#define TW_S(id, name, grp, unit, lo, hi, step, d1, d2, names) {id, name, {grp, grp}, unit, lo, hi, step, {d1, d2}, names}

inline constexpr Setting kPatchSettings[] = {
    TW_S("keyMode", "Key mode", "Patch", "", 0, 2, 1.f, 0, 0, kKeyModes),
    TW_S("splitPoint", "Split point", "Patch", "key", 0, 127, 1.f, 60, 60, nullptr),
    TW_S("toneBalance", "Tone balance", "Patch", "", 0, 100, 1.f, 50, 50, nullptr),
    TW_S("bendRange", "Bend range", "Patch", "st", 0, 12, 1.f, 2, 2, nullptr),
    TW_S("portamento", "Portamento", "Patch", "", 0, 1, 1.f, 0, 0, kOnOff),
    TW_S("portaTime", "Porta time", "Patch", "", 0, 100, 1.f, 25, 25, nullptr),
    TW_S("wheelVibrato", "Wheel vibrato", "Patch", "", 0, 100, 1.f, 30, 30, nullptr),
    TW_S("atVibrato", "Aftertouch vibrato", "Patch", "", 0, 100, 1.f, 0, 0, nullptr),
    TW_S("patchLevel", "Patch level", "Patch", "dB", -80, 80, .25f, 0, 0, nullptr),
};

#define TW_T(id, name, gu, gl, unit, lo, hi, step, d, names) {id, name, {gu, gl}, unit, lo, hi, step, {d, d}, names}
inline constexpr Setting kToneSettings[] = {
    TW_T("structure", "Structure", "Upper", "Lower", "", 1, 7, 1.f, 1, kStructures),
    TW_T("ringMode", "Ring mix on", "Upper", "Lower", "", 0, 1, 1.f, 0, kOnOff),
    TW_T("ringMix", "Ring mix", "Upper", "Lower", "", 0, 100, 1.f, 50, nullptr),
    TW_T("balance", "Partial balance", "Upper", "Lower", "", 0, 100, 1.f, 50, nullptr),
    TW_T("level", "Tone level", "Upper", "Lower", "", 0, 100, 1.f, 100, nullptr),
    TW_T("keyShift", "Key shift", "Upper", "Lower", "st", -24, 24, 1.f, 0, nullptr),
    TW_T("fine", "Tone fine", "Upper", "Lower", "cents", -50, 50, 1.f, 0, nullptr),
    TW_T("lfo1Wave", "LFO 1 wave", "Upper LFO", "Lower LFO", "", 0, 3, 1.f, 0, kLfoWaves),
    TW_T("lfo1Rate", "LFO 1 rate", "Upper LFO", "Lower LFO", "", 0, 100, 1.f, 72, nullptr),
    TW_T("lfo1Delay", "LFO 1 delay", "Upper LFO", "Lower LFO", "", 0, 100, 1.f, 45, nullptr),
    TW_T("lfo1Sync", "LFO 1 sync", "Upper LFO", "Lower LFO", "", 0, 1, 1.f, 1, kLfoSyncs),
    TW_T("lfo2Wave", "LFO 2 wave", "Upper LFO", "Lower LFO", "", 0, 3, 1.f, 0, kLfoWaves),
    TW_T("lfo2Rate", "LFO 2 rate", "Upper LFO", "Lower LFO", "", 0, 100, 1.f, 45, nullptr),
    TW_T("lfo2Delay", "LFO 2 delay", "Upper LFO", "Lower LFO", "", 0, 100, 1.f, 0, nullptr),
    TW_T("lfo2Sync", "LFO 2 sync", "Upper LFO", "Lower LFO", "", 0, 1, 1.f, 1, kLfoSyncs),
    TW_T("lfo3Wave", "LFO 3 wave", "Upper LFO", "Lower LFO", "", 0, 3, 1.f, 0, kLfoWaves),
    TW_T("lfo3Rate", "LFO 3 rate", "Upper LFO", "Lower LFO", "", 0, 100, 1.f, 30, nullptr),
    TW_T("lfo3Delay", "LFO 3 delay", "Upper LFO", "Lower LFO", "", 0, 100, 1.f, 0, nullptr),
    TW_T("lfo3Sync", "LFO 3 sync", "Upper LFO", "Lower LFO", "", 0, 1, 1.f, 1, kLfoSyncs),
    TW_T("penvL0", "P-env level 0", "Upper P-env", "Lower P-env", "", -50, 50, 1.f, 0, nullptr),
    TW_T("penvL1", "P-env level 1", "Upper P-env", "Lower P-env", "", -50, 50, 1.f, 0, nullptr),
    TW_T("penvL2", "P-env level 2", "Upper P-env", "Lower P-env", "", -50, 50, 1.f, 0, nullptr),
    TW_T("penvSus", "P-env sustain", "Upper P-env", "Lower P-env", "", -50, 50, 1.f, 0, nullptr),
    TW_T("penvEnd", "P-env end", "Upper P-env", "Lower P-env", "", -50, 50, 1.f, 0, nullptr),
    TW_T("penvT1", "P-env time 1", "Upper P-env", "Lower P-env", "", 0, 100, 1.f, 20, nullptr),
    TW_T("penvT2", "P-env time 2", "Upper P-env", "Lower P-env", "", 0, 100, 1.f, 30, nullptr),
    TW_T("penvT3", "P-env time 3", "Upper P-env", "Lower P-env", "", 0, 100, 1.f, 30, nullptr),
    TW_T("penvT4", "P-env time 4", "Upper P-env", "Lower P-env", "", 0, 100, 1.f, 30, nullptr),
    TW_T("penvVelo", "P-env velocity", "Upper P-env", "Lower P-env", "", 0, 100, 1.f, 0, nullptr),
    TW_T("penvTimeKf", "P-env time keyfollow", "Upper P-env", "Lower P-env", "", 0, 100, 1.f, 0, nullptr),
};

// P1 / P2 differ in the defaults of a few: the plugin's kPartialDefaults (params.h init_patch).
#define TW_P(id, name, grp, unit, lo, hi, step, d1, d2, names) {id, name, {grp, grp}, unit, lo, hi, step, {d1, d2}, names}
inline constexpr Setting kPartialSettings[] = {
    TW_P("wave", "Wave", "Wave", "", 0, 2, 1.f, 0, 1, kWaveNames),
    TW_P("pw", "Pulse width", "Wave", "", 0, 100, 1.f, 0, 40, nullptr),
    TW_P("pwVelo", "PW velocity", "Wave", "", 0, 100, 1.f, 0, 0, nullptr),
    TW_P("pwLfo", "PW LFO", "Wave", "", 0, 2, 1.f, 1, 1, kLfoSel),
    TW_P("pwLfoDepth", "PW LFO depth", "Wave", "", 0, 100, 1.f, 0, 0, nullptr),
    TW_P("sample", "Sample", "Wave", "", 0, 127, 1.f, 0, 0, nullptr),
    TW_P("coarse", "Coarse", "Pitch", "st", -48, 48, 1.f, 0, 0, nullptr),
    TW_P("fine", "Fine", "Pitch", "cents", -100, 100, 1.f, 0, 8, nullptr),
    TW_P("keyfollow", "Key follow", "Pitch", "", -16, 32, .125f, 8, 8, nullptr),
    TW_P("pitchEnv", "Pitch env", "Pitch", "", 0, 1, 1.f, 1, 1, kOnOff),
    TW_P("bender", "Bender", "Pitch", "", 0, 1, 1.f, 1, 1, kOnOff),
    TW_P("pitchLfo", "Pitch LFO", "Pitch", "", 0, 2, 1.f, 0, 0, kLfoSel),
    TW_P("pitchLfoDepth", "Pitch LFO depth", "Pitch", "", 0, 100, 1.f, 0, 0, nullptr),
    TW_P("tvfOn", "Filter", "Filter", "", 0, 1, 1.f, 1, 1, kOnOff),
    TW_P("cutoff", "Cutoff", "Filter", "", 0, 100, 1.f, 55, 65, nullptr),
    TW_P("reso", "Resonance", "Filter", "", 0, 100, 1.f, 20, 10, nullptr),
    TW_P("tvfKf", "Cutoff key follow", "Filter", "", -8, 16, .125f, 4, 4, nullptr),
    TW_P("tvfVelo", "Filter velocity", "Filter", "", 0, 100, 1.f, 25, 25, nullptr),
    TW_P("envDepth", "Filter env depth", "Filter", "", 0, 100, 1.f, 20, 10, nullptr),
    TW_P("tvfT1", "Filter time 1", "Filter", "", 0, 100, 1.f, 10, 5, nullptr),
    TW_P("tvfT2", "Filter time 2", "Filter", "", 0, 100, 1.f, 55, 45, nullptr),
    TW_P("tvfT3", "Filter time 3", "Filter", "", 0, 100, 1.f, 60, 55, nullptr),
    TW_P("tvfT4", "Filter time 4", "Filter", "", 0, 100, 1.f, 65, 65, nullptr),
    TW_P("tvfT5", "Filter time 5", "Filter", "", 0, 100, 1.f, 55, 50, nullptr),
    TW_P("tvfL1", "Filter level 1", "Filter", "", 0, 100, 1.f, 100, 100, nullptr),
    TW_P("tvfL2", "Filter level 2", "Filter", "", 0, 100, 1.f, 55, 50, nullptr),
    TW_P("tvfL3", "Filter level 3", "Filter", "", 0, 100, 1.f, 40, 35, nullptr),
    TW_P("tvfSus", "Filter sustain", "Filter", "", 0, 100, 1.f, 30, 25, nullptr),
    TW_P("tvfEnd", "Filter end", "Filter", "", 0, 100, 1.f, 0, 0, nullptr),
    TW_P("tvfTimeKf", "Filter time key follow", "Filter", "", 0, 100, 1.f, 0, 0, nullptr),
    TW_P("bias", "Bias", "Filter", "", 0, 2, 1.f, 0, 0, kBiasNames),
    TW_P("biasPoint", "Bias point", "Filter", "key", 0, 127, 1.f, 60, 60, nullptr),
    TW_P("biasLevel", "Bias level", "Filter", "", 0, 100, 1.f, 0, 0, nullptr),
    TW_P("tvfLfo", "Filter LFO", "Filter", "", 0, 2, 1.f, 0, 0, kLfoSel),
    TW_P("tvfLfoDepth", "Filter LFO depth", "Filter", "", 0, 100, 1.f, 0, 0, nullptr),
    TW_P("level", "Level", "Amp", "", 0, 100, 1.f, 100, 80, nullptr),
    TW_P("velo", "Velocity", "Amp", "", -50, 100, 1.f, 25, 25, nullptr),
    TW_P("tvaT1", "Amp time 1", "Amp", "", 0, 100, 1.f, 5, 5, nullptr),
    TW_P("tvaT2", "Amp time 2", "Amp", "", 0, 100, 1.f, 55, 45, nullptr),
    TW_P("tvaT3", "Amp time 3", "Amp", "", 0, 100, 1.f, 60, 55, nullptr),
    TW_P("tvaT4", "Amp time 4", "Amp", "", 0, 100, 1.f, 70, 65, nullptr),
    TW_P("tvaT5", "Amp time 5", "Amp", "", 0, 100, 1.f, 50, 50, nullptr),
    TW_P("tvaL1", "Amp level 1", "Amp", "", 0, 100, 1.f, 100, 100, nullptr),
    TW_P("tvaL2", "Amp level 2", "Amp", "", 0, 100, 1.f, 75, 60, nullptr),
    TW_P("tvaL3", "Amp level 3", "Amp", "", 0, 100, 1.f, 65, 45, nullptr),
    TW_P("tvaSus", "Amp sustain", "Amp", "", 0, 100, 1.f, 60, 35, nullptr),
    TW_P("tvaTimeKf", "Amp time key follow", "Amp", "", 0, 100, 1.f, 0, 0, nullptr),
    TW_P("tvaLfo", "Amp LFO", "Amp", "", 0, 2, 1.f, 0, 0, kLfoSel),
    TW_P("tvaLfoDepth", "Amp LFO depth", "Amp", "", 0, 100, 1.f, 0, 0, nullptr),
    TW_P("On", "Partial on", "Wave", "", 0, 1, 1.f, 1, 1, kOnOff),
};
#undef TW_S
#undef TW_T
#undef TW_P

inline constexpr int kPatchCount = static_cast<int>(sizeof(kPatchSettings) / sizeof(Setting));
inline constexpr int kToneCount = static_cast<int>(sizeof(kToneSettings) / sizeof(Setting));
inline constexpr int kPartialCount = static_cast<int>(sizeof(kPartialSettings) / sizeof(Setting));
inline constexpr int kExtCount = kPatchCount + 2 * (kToneCount + 2 * kPartialCount);
static_assert(kExtCount <= studio::kSynthExtMax, "D500's settings must fit the extension bytes");

// One extension byte: which setting, of which tone (-1: patch) and partial (-1: tone or patch), and its plugin id.
struct Entry {
    char id[32];
    const Setting* s;
    int tone, partial;
};

inline const Entry* entries() {
    static Entry e[kExtCount];
    static const bool built = [] {
        int n = 0;
        for (const Setting& st : kPatchSettings) { Entry& x = e[n++]; std::snprintf(x.id, sizeof(x.id), "%s", st.id); x.s = &st; x.tone = x.partial = -1; }
        for (int t = 0; t < 2; ++t) {
            const char* pre = t ? "l_" : "u_";
            for (const Setting& st : kToneSettings) { Entry& x = e[n++]; std::snprintf(x.id, sizeof(x.id), "%s%s", pre, st.id); x.s = &st; x.tone = t; x.partial = -1; }
            for (int pi = 0; pi < 2; ++pi)
                for (const Setting& st : kPartialSettings) {
                    Entry& x = e[n++];
                    if (std::strcmp(st.id, "On") == 0) std::snprintf(x.id, sizeof(x.id), "%sp%dOn", pre, pi + 1);
                    else std::snprintf(x.id, sizeof(x.id), "%sp%d_%s", pre, pi + 1, st.id);
                    x.s = &st;
                    x.tone = t;
                    x.partial = pi;
                }
        }
        return n == kExtCount;
    }();
    (void)built;
    return e;
}

// The value of extension byte `byte` of setting `s`, as the plugin's panel value.
inline float panel_value(const Setting& s, int byte) {
    int raw = s.min + byte;
    if (raw > s.max) raw = s.max;
    return static_cast<float>(raw) * s.step;
}

// The set extension bytes over a patch (after the knobs of shape()): each by the plugin's own id, so the curves are
// the plugin's. `samples` is the sample bank's size; a sample past it is left as stored.
inline void apply_ext(Patch& p, const uint8_t* ext, int samples) {
    if (!ext) return;
    const Entry* e = entries();
    for (int i = 0; i < kExtCount; ++i) {
        if (ext[i] == studio::kExtUnset) continue;
        float v = panel_value(*e[i].s, ext[i]);
        if (std::strcmp(e[i].s->id, "sample") == 0 && static_cast<int>(v) >= samples) continue;
        apply(p, e[i].id, v);
    }
}

}  // namespace tw_synth_d500
