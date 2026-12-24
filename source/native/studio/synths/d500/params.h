// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 Michi71
//
// D500 (synth.h): Donald D500's patch parameters, without JUCE: plugin/Parameters.cpp's ids, defaults and
// value curves (upstream/COMMIT), ported for TrackWerk to plain functions. Only the patch and its two tones;
// the output effects, master and player settings are left out (TrackWerk's instrument side does those).
#pragma once
#include <cstring>
#include "upstream/include/la/voice.h"

namespace tw_synth_d500 {

// A patch as the plugin's parameters make it: the engine's PatchSpec and the preset's own level.
struct Patch {
    la::PatchSpec spec{};
    float level_db = 0.f;
};

namespace detail {
namespace c = la::curves;

inline bool is(const char* a, const char* b) { return std::strcmp(a, b) == 0; }
// "T1".."T5" after `stem`: 0..4, else -1.
inline int stage(const char* id, const char* stem) {
    const size_t n = std::strlen(stem);
    if (std::strncmp(id, stem, n) != 0 || id[n] < '1' || id[n] > '5' || id[n + 1]) return -1;
    return id[n] - '1';
}

inline bool partial(la::PartialSpec& p, const char* id, float v) {
    int k;
    if (is(id, "wave")) p.waveform = static_cast<la::Waveform>(static_cast<int>(v));
    else if (is(id, "pw")) p.duty = c::pulse_duty(v);
    else if (is(id, "pwVelo")) p.duty_velo = v * 0.008f;
    else if (is(id, "pwLfo")) p.pw_lfo.lfo = static_cast<int>(v);
    else if (is(id, "pwLfoDepth")) p.pw_lfo.depth = v * 0.008f;
    else if (is(id, "sample")) p.sample = static_cast<int>(v);
    else if (is(id, "coarse")) p.coarse = v;
    else if (is(id, "fine")) p.fine_cents = v;
    else if (is(id, "keyfollow")) p.pitch_keyfollow = v;
    else if (is(id, "pitchEnv")) p.pitch_env = v > .5f;
    else if (is(id, "bender")) p.bender = v > .5f;
    else if (is(id, "pitchLfo")) p.pitch_lfo.lfo = static_cast<int>(v);
    else if (is(id, "pitchLfoDepth")) p.pitch_lfo.depth = c::pitch_mod_cents(v);
    else if (is(id, "tvfOn")) p.tvf.on = v > .5f;
    else if (is(id, "cutoff")) p.tvf.cutoff_hz = c::cutoff_hz(v);
    else if (is(id, "reso")) p.tvf.q = c::resonance_q(v);
    else if (is(id, "tvfKf")) p.tvf.keyfollow = v;
    else if (is(id, "tvfVelo")) p.tvf.velo_octaves = v * .04f;
    else if (is(id, "envDepth")) p.tvf.env_octaves = v * .16f;
    else if ((k = stage(id, "tvfT")) >= 0) p.tvf.env.time[k] = c::env_time_seconds(v);
    else if (is(id, "tvfL1")) p.tvf.env.level[0] = v * .01f;
    else if (is(id, "tvfL2")) p.tvf.env.level[1] = v * .01f;
    else if (is(id, "tvfL3")) p.tvf.env.level[2] = v * .01f;
    else if (is(id, "tvfSus")) p.tvf.env.sustain = v * .01f;
    else if (is(id, "tvfEnd")) p.tvf.env.end = v * .01f;
    else if (is(id, "tvfTimeKf")) p.tvf.env_time_kf = v * .01f;
    else if (is(id, "bias")) p.tvf.bias = static_cast<la::BiasDirection>(static_cast<int>(v));
    else if (is(id, "biasPoint")) p.tvf.bias_point = static_cast<int>(v);
    else if (is(id, "biasLevel")) p.tvf.bias_octaves_per_octave = v * .04f;
    else if (is(id, "tvfLfo")) p.tvf.lfo.lfo = static_cast<int>(v);
    else if (is(id, "tvfLfoDepth")) p.tvf.lfo.depth = v * .04f;
    else if (is(id, "level")) p.level = c::level_gain(v);
    else if (is(id, "velo")) p.velo_sens = v / 50.f;
    else if ((k = stage(id, "tvaT")) >= 0) p.tva.time[k] = c::env_time_seconds(v);
    else if (is(id, "tvaL1")) p.tva.level[0] = v * .01f;
    else if (is(id, "tvaL2")) p.tva.level[1] = v * .01f;
    else if (is(id, "tvaL3")) p.tva.level[2] = v * .01f;
    else if (is(id, "tvaSus")) p.tva.sustain = v * .01f;
    else if (is(id, "tvaTimeKf")) p.tva_time_kf = v * .01f;
    else if (is(id, "tvaLfo")) p.tva_lfo.lfo = static_cast<int>(v);
    else if (is(id, "tvaLfoDepth")) p.tva_lfo.depth = v * .24f;
    else return false;
    return true;
}

inline bool tone(la::ToneSpec& t, const char* id, float v) {
    if (id[0] == 'p' && (id[1] == '1' || id[1] == '2') && id[2] == '_') return partial(t.partial[id[1] - '1'], id + 3, v);
    if (std::strncmp(id, "lfo", 3) == 0 && id[3] >= '1' && id[3] <= '3') {
        la::LfoSpec& l = t.lfo[id[3] - '1'];
        const char* f = id + 4;
        if (is(f, "Wave")) l.wave = static_cast<la::LfoWave>(static_cast<int>(v));
        else if (is(f, "Rate")) l.rate_hz = c::lfo_rate_hz(v);
        else if (is(f, "Delay")) l.delay_s = l.fade_s = c::lfo_delay_seconds(v);
        else if (is(f, "Sync")) l.sync = static_cast<la::LfoSync>(static_cast<int>(v));
        else return false;
        return true;
    }
    if (is(id, "structure")) t.structure = static_cast<int>(v);
    else if (is(id, "ringMode")) t.ring_override = v > .5f;
    else if (is(id, "ringMix")) t.ring_mix = v * .01f;
    else if (is(id, "balance")) t.balance = v * .01f;
    else if (is(id, "level")) t.level = c::level_gain(v);
    else if (is(id, "keyShift")) t.key_shift = v;
    else if (is(id, "fine")) t.fine_cents = v;
    else if (is(id, "p1On")) t.partial_on[0] = v > .5f;
    else if (is(id, "p2On")) t.partial_on[1] = v > .5f;
    else if (is(id, "penvL0")) t.penv.l0 = c::pitch_env_semitones(v);
    else if (is(id, "penvL1")) t.penv.l1 = c::pitch_env_semitones(v);
    else if (is(id, "penvL2")) t.penv.l2 = c::pitch_env_semitones(v);
    else if (is(id, "penvSus")) t.penv.sustain = c::pitch_env_semitones(v);
    else if (is(id, "penvEnd")) t.penv.end = c::pitch_env_semitones(v);
    else if (is(id, "penvT1")) t.penv.t1 = c::env_time_seconds(v);
    else if (is(id, "penvT2")) t.penv.t2 = c::env_time_seconds(v);
    else if (is(id, "penvT3")) t.penv.t3 = c::env_time_seconds(v);
    else if (is(id, "penvT4")) t.penv.t4 = c::env_time_seconds(v);
    else if (is(id, "penvVelo")) t.penv_velo = v * .01f;
    else if (is(id, "penvTimeKf")) t.penv_time_kf = v * .01f;
    else return false;
    return true;
}
}  // namespace detail

// Sets one parameter by the plugin's id ("u_p1_cutoff", "keyMode"...); false for an id it doesn't know (an effect).
inline bool apply(Patch& p, const char* id, float v) {
    using namespace detail;
    if ((id[0] == 'u' || id[0] == 'l') && id[1] == '_') return tone(p.spec.tone[id[0] == 'u' ? la::kUpper : la::kLower], id + 2, v);
    if (is(id, "keyMode")) p.spec.key_mode = static_cast<la::KeyMode>(static_cast<int>(v));
    else if (is(id, "splitPoint")) p.spec.split_point = static_cast<int>(v);
    else if (is(id, "toneBalance")) p.spec.tone_balance = v * .01f;
    else if (is(id, "bendRange")) p.spec.bend_range = v;
    else if (is(id, "portamento")) p.spec.portamento = v > .5f;
    else if (is(id, "portaTime")) p.spec.porta_time_s = c::porta_time_seconds(v);
    else if (is(id, "wheelVibrato")) p.spec.wheel_vibrato_cents = c::pitch_mod_cents(v);
    else if (is(id, "atVibrato")) p.spec.at_vibrato_cents = c::pitch_mod_cents(v);
    else if (is(id, "patchLevel")) p.level_db = v;
    else return false;
    return true;
}

// The plugin's init patch: every parameter at its default (Parameters.cpp), samples by their bank index.
inline Patch init_patch(int p1Sample, int p2Sample) {
    Patch p;
    struct D { const char* id; float v; };
    static const D kPatch[] = {{"keyMode", 0}, {"splitPoint", 60}, {"toneBalance", 50}, {"bendRange", 2},
                               {"portamento", 0}, {"portaTime", 25}, {"wheelVibrato", 30}, {"atVibrato", 0},
                               {"patchLevel", 0}};
    for (const D& d : kPatch) apply(p, d.id, d.v);
    static const D kTone[] = {
        {"structure", 1}, {"ringMode", 0}, {"ringMix", 50}, {"balance", 50}, {"level", 100}, {"keyShift", 0},
        {"fine", 0}, {"p1On", 1}, {"p2On", 1},
        {"lfo1Wave", 0}, {"lfo1Rate", 72}, {"lfo1Delay", 45}, {"lfo1Sync", 1},
        {"lfo2Wave", 0}, {"lfo2Rate", 45}, {"lfo2Delay", 0}, {"lfo2Sync", 1},
        {"lfo3Wave", 0}, {"lfo3Rate", 30}, {"lfo3Delay", 0}, {"lfo3Sync", 1},
        {"penvL0", 0}, {"penvL1", 0}, {"penvL2", 0}, {"penvSus", 0}, {"penvEnd", 0},
        {"penvT1", 20}, {"penvT2", 30}, {"penvT3", 30}, {"penvT4", 30}, {"penvVelo", 0}, {"penvTimeKf", 0}};
    // Per partial: what Parameters.cpp's kPartialDefaults and its fixed defaults give P1 and P2.
    static const D kPartial[2][47] = {
        {{"wave", 0}, {"pw", 0}, {"pwVelo", 0}, {"pwLfo", 1}, {"pwLfoDepth", 0}, {"coarse", 0}, {"fine", 0},
         {"keyfollow", 1}, {"pitchEnv", 1}, {"bender", 1}, {"pitchLfo", 0}, {"pitchLfoDepth", 0}, {"tvfOn", 1},
         {"cutoff", 55}, {"reso", 20}, {"tvfKf", .5f}, {"tvfVelo", 25}, {"envDepth", 20},
         {"tvfT1", 10}, {"tvfT2", 55}, {"tvfT3", 60}, {"tvfT4", 65}, {"tvfT5", 55},
         {"tvfL1", 100}, {"tvfL2", 55}, {"tvfL3", 40}, {"tvfSus", 30}, {"tvfEnd", 0}, {"tvfTimeKf", 0},
         {"bias", 0}, {"biasPoint", 60}, {"biasLevel", 0}, {"tvfLfo", 0}, {"tvfLfoDepth", 0},
         {"level", 100}, {"velo", 25}, {"tvaT1", 5}, {"tvaT2", 55}, {"tvaT3", 60}, {"tvaT4", 70}, {"tvaT5", 50},
         {"tvaL1", 100}, {"tvaL2", 75}, {"tvaL3", 65}, {"tvaSus", 60}, {"tvaTimeKf", 0}, {"tvaLfo", 0}},
        {{"wave", 1}, {"pw", 40}, {"pwVelo", 0}, {"pwLfo", 1}, {"pwLfoDepth", 0}, {"coarse", 0}, {"fine", 8},
         {"keyfollow", 1}, {"pitchEnv", 1}, {"bender", 1}, {"pitchLfo", 0}, {"pitchLfoDepth", 0}, {"tvfOn", 1},
         {"cutoff", 65}, {"reso", 10}, {"tvfKf", .5f}, {"tvfVelo", 25}, {"envDepth", 10},
         {"tvfT1", 5}, {"tvfT2", 45}, {"tvfT3", 55}, {"tvfT4", 65}, {"tvfT5", 50},
         {"tvfL1", 100}, {"tvfL2", 50}, {"tvfL3", 35}, {"tvfSus", 25}, {"tvfEnd", 0}, {"tvfTimeKf", 0},
         {"bias", 0}, {"biasPoint", 60}, {"biasLevel", 0}, {"tvfLfo", 0}, {"tvfLfoDepth", 0},
         {"level", 80}, {"velo", 25}, {"tvaT1", 5}, {"tvaT2", 45}, {"tvaT3", 55}, {"tvaT4", 65}, {"tvaT5", 50},
         {"tvaL1", 100}, {"tvaL2", 60}, {"tvaL3", 45}, {"tvaSus", 35}, {"tvaTimeKf", 0}, {"tvaLfo", 0}}};
    for (la::ToneSpec& t : p.spec.tone) {
        for (const D& d : kTone) detail::tone(t, d.id, d.v);
        for (int pi = 0; pi < 2; ++pi) {
            for (const D& d : kPartial[pi]) detail::partial(t.partial[pi], d.id, d.v);
            detail::partial(t.partial[pi], "tvaLfoDepth", 0);
            t.partial[pi].sample = pi == 0 ? p1Sample : p2Sample;
        }
    }
    return p;
}

}  // namespace tw_synth_d500
