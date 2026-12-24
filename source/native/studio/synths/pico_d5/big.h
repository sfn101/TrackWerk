// PICO D5's settings past the 48 slots (studio/big_synth.h): the fields of the patch (d5::PatchSpec) the macros do
// not reach. One list serves both the lists the UI reads and the write onto the patch: visit() walks the fields in a
// fixed order and the n-th one it meets is extension byte n. The value is (min + byte) * 1 (scale: see fl()).
// Not listed (the D-50's chorus, EQ, reverb, lever / aftertouch gates, output mode): reported as not done.
#pragma once
#include <cmath>
#include <cstdint>
#include "d5_engine/d5_patch.h"
#include "d5_engine/d5_patch_map.h"
#include "studio/synth_params.h"

namespace tw_synth_pico_d5 {

struct Meta {
    const char* name;
    const char* group;
    const char* unit;
    int min, max, def;
    int part;       // 0..3 (Upper P1, Upper P2, Lower P1, Lower P2), -1: tone or patch
    int setting;    // the same number = the same setting in every partial
    const char* const* names;
    int tone;       // 0 upper, 1 lower, -1 patch
};

inline const char* const kWaveNames[] = {"Square", "Sawtooth"};
inline const char* const kLfoNames[] = {"Triangle", "Sawtooth", "Square", "Random"};
inline const char* const kKeyModes[] = {"Whole", "Dual", "Split"};
inline const char* const kEnvEnd[] = {"To silence", "To full"};
inline const char* const kPEnvModes[] = {"Off", "Positive", "Negative"};
inline const char* const kStructures[] = {"1", "2", "3", "4", "5", "6", "7"};
// The ratios of d5::kKeyfollow (the D-50's key follow steps; s1, s2 are its two stretched ones).
inline const char* const kKfNames[] = {"-1", "-1/2", "-1/4", "0", "1/8", "1/4", "3/8", "1/2", "5/8", "3/4", "7/8", "1",
                                       "5/4", "3/2", "2", "s1", "s2"};

// The P-env levels as the panel's -50..+50 (the ROM's curve, penv_level).
inline const float* penv_table() {
    static const struct T { float v[101]; T() { for (int i = 0; i < 101; ++i) v[i] = d5::penv_level(static_cast<uint8_t>(i)); } } t;
    return t.v;
}

// A visitor v has u8(uint8_t&, Meta), in(int&, Meta), fl(float&, Meta, scale): the field takes raw * scale, and
// tab(float&, Meta, table): the field takes table[raw - min]. The patch holds ROM bytes through curves; each control
// has the ROM's own steps, so the patch's value is one of them.
template <class V>
void visit(d5::PatchSpec& s, V& v) {
    auto env = [&](d5::EnvBytes& e, const char* g, int part, int& set, int tone, bool vel) {
        static const char* const tn[5] = {"time 1", "time 2", "time 3", "time 4", "time 5"};
        static const char* const ln[4] = {"level 1", "level 2", "level 3", "sustain"};
        for (int i = 0; i < 5; ++i) v.u8(e.t[i], Meta{tn[i], g, "", 0, 100, 50, part, set++, nullptr, tone});
        for (int i = 0; i < 4; ++i) v.u8(e.l[i], Meta{ln[i], g, "", 0, 100, i == 0 ? 100 : 50, part, set++, nullptr, tone});
        v.u8(e.end, Meta{"end", g, "", 0, 1, 0, part, set++, kEnvEnd, tone});
        v.u8(e.time_kf, Meta{"time keyfollow", g, "", 0, 4, 0, part, set++, nullptr, tone});
        if (vel) v.u8(e.vel_kf, Meta{"velocity keyfollow", g, "", 0, 4, 0, part, set++, nullptr, tone});
    };
    v.u8(reinterpret_cast<uint8_t&>(s.key_mode), Meta{"Key mode", "Patch", "", 0, 2, 0, -1, -1, kKeyModes, -1});
    v.in(s.split_point, Meta{"Split point", "Patch", "key", 0, 127, 60, -1, -1, nullptr, -1});
    v.fl(s.balance, Meta{"Tone balance", "Patch", "", 0, 100, 50, -1, -1, nullptr, -1}, 0.01f);
    v.in(s.bend_range, Meta{"Bend range", "Patch", "st", 0, 12, 2, -1, -1, nullptr, -1});
    for (int t = 0; t < 2; ++t) {
        d5::ToneSpec& tn = t ? s.lower : s.upper;
        d5::VoiceSpec& vo = tn.voice;
        const char* gt = t ? "Lower" : "Upper";
        v.in(vo.structure, Meta{"Structure", gt, "", 1, 7, 1, -1, -1, kStructures, t});
        v.fl(vo.balance, Meta{"Partial balance", gt, "", 0, 100, 50, -1, -1, nullptr, t}, 0.01f);
        v.in(vo.key_shift, Meta{"Key shift", gt, "st", -48, 48, 0, -1, -1, nullptr, t});
        v.u8(vo.partials_on, Meta{"Partials on", gt, "", 0, 3, 3, -1, -1, nullptr, t});
        v.fl(tn.level, Meta{"Tone level", gt, "", 0, 100, 100, -1, -1, nullptr, t}, 0.01f);
        for (int l = 0; l < 3; ++l) {
            const char* g = t ? (l == 0 ? "Lower LFO 1" : l == 1 ? "Lower LFO 2" : "Lower LFO 3")
                              : (l == 0 ? "Upper LFO 1" : l == 1 ? "Upper LFO 2" : "Upper LFO 3");
            v.u8(reinterpret_cast<uint8_t&>(vo.lfo[l].wave), Meta{"Wave", g, "", 0, 3, 0, -1, -1, kLfoNames, t});
            v.fl(vo.lfo[l].rate, Meta{"Rate", g, "", 0, 100, 50, -1, -1, nullptr, t}, 0.01f);
            v.u8(vo.lfo[l].delay_byte, Meta{"Delay", g, "", 0, 100, 0, -1, -1, nullptr, t});
            v.u8(vo.lfo[l].sync, Meta{"Sync", g, "", 0, 2, 1, -1, -1, nullptr, t});
        }
        const char* gp = t ? "Lower P-env" : "Upper P-env";
        for (int i = 0; i < 4; ++i) {
            static const char* const pn[4] = {"time 1", "time 2", "time 3", "time 4"};
            v.u8(vo.penv.t_idx[i], Meta{pn[i], gp, "", 0, 50, 0, -1, -1, nullptr, t});
        }
        v.u8(vo.penv.time_kf, Meta{"time keyfollow", gp, "", 0, 4, 0, -1, -1, nullptr, t});
        v.u8(vo.penv.velo_mode, Meta{"velocity mode", gp, "", 0, 2, 0, -1, -1, nullptr, t});
        v.tab(vo.penv.l0, Meta{"level 0", gp, "", -50, 50, 0, -1, -1, nullptr, t}, penv_table());
        v.tab(vo.penv.l1, Meta{"level 1", gp, "", -50, 50, 0, -1, -1, nullptr, t}, penv_table());
        v.tab(vo.penv.l2, Meta{"level 2", gp, "", -50, 50, 0, -1, -1, nullptr, t}, penv_table());
        v.tab(vo.penv.sustain, Meta{"sustain", gp, "", -50, 50, 0, -1, -1, nullptr, t}, penv_table());
        v.tab(vo.penv.end, Meta{"end", gp, "", -50, 50, 0, -1, -1, nullptr, t}, penv_table());
        for (int p = 0; p < 2; ++p) {
            const int part = t * 2 + p, tone = t;
            int set = 0;
            d5::SynthSpec& y = vo.synth[p];
            v.u8(reinterpret_cast<uint8_t&>(y.waveform), Meta{"Wave", "Wave", "", 0, 1, 1, part, set++, kWaveNames, tone});
            v.fl(y.pulse_width, Meta{"Pulse width", "Wave", "", 0, 100, 50, part, set++, nullptr, tone}, 0.01f);
            v.fl(y.pw_velo, Meta{"PW velocity", "Wave", "", -7, 7, 0, part, set++, nullptr, tone}, 1.f);
            v.in(vo.coarse[p], Meta{"Coarse", "Pitch", "st", -48, 48, 0, part, set++, nullptr, tone});
            v.fl(vo.fine_cents[p], Meta{"Fine", "Pitch", "cents", -50, 50, 0, part, set++, nullptr, tone}, 1.f);
            v.tab(vo.keyfollow[p], Meta{"Key follow", "Pitch", "", 0, 16, 11, part, set++, kKfNames, tone}, d5::kKeyfollow);
            v.tab(y.pitch_keyfollow, Meta{"Filter pitch follow", "Filter", "", 0, 16, 11, part, set++, kKfNames, tone}, d5::kKeyfollow);
            v.u8(reinterpret_cast<uint8_t&>(vo.penv_mode[p]), Meta{"P-env mode", "Pitch", "", 0, 2, 0, part, set++, kPEnvModes, tone});
            v.fl(y.cutoff, Meta{"Cutoff", "Filter", "", 0, 100, 70, part, set++, nullptr, tone}, 0.01f);
            v.fl(y.resonance, Meta{"Resonance", "Filter", "", 0, 30, 9, part, set++, nullptr, tone}, 1.f / 30.f);
            v.fl(y.tvf_env_depth, Meta{"Filter env depth", "Filter", "", 0, 100, 40, part, set++, nullptr, tone}, 0.01f);
            v.tab(y.cutoff_keyfollow, Meta{"Cutoff key follow", "Filter", "", 0, 14, 3, part, set++, kKfNames, tone}, d5::kKeyfollow);
            v.fl(y.tvf_velo, Meta{"Filter velocity", "Filter", "", 0, 100, 0, part, set++, nullptr, tone}, 0.01f);
            v.u8(y.tvf_depth_kf, Meta{"Env depth key follow", "Filter", "", 0, 4, 0, part, set++, nullptr, tone});
            env(y.tvf_bytes, "Filter", part, set, tone, false);
            env(y.tva_bytes, "Amp", part, set, tone, true);
        }
    }
}

// The count of settings visit() meets (the extension bytes used).
struct Counter {
    int n = 0;
    void u8(uint8_t&, const Meta&) { ++n; }
    void in(int&, const Meta&) { ++n; }
    void fl(float&, const Meta&, float) { ++n; }
    void tab(float&, const Meta&, const float*) { ++n; }
};

// Writes the set bytes onto a patch.
struct Writer {
    const uint8_t* ext;
    int n = 0;
    static int raw(const Meta& m, uint8_t b) { const int r = m.min + b; return r > m.max ? m.max : r; }
    void u8(uint8_t& f, const Meta& m) { const uint8_t b = ext[n++]; if (b != studio::kExtUnset) f = static_cast<uint8_t>(raw(m, b)); }
    void in(int& f, const Meta& m) { const uint8_t b = ext[n++]; if (b != studio::kExtUnset) f = raw(m, b); }
    void fl(float& f, const Meta& m, float scale) { const uint8_t b = ext[n++]; if (b != studio::kExtUnset) f = static_cast<float>(raw(m, b)) * scale; }
    void tab(float& f, const Meta& m, const float* t) { const uint8_t b = ext[n++]; if (b != studio::kExtUnset) f = t[raw(m, b) - m.min]; }
};

// Reads the patch's own values: raw[n] for extension byte n, ok[n] = 0 when the patch holds a value the control cannot
// show exactly (out of its range, or between its steps).
struct Reader {
    int* raw;
    uint8_t* ok;
    int n = 0;
    void put(const Meta& m, double v, double scale) {
        int r = static_cast<int>(std::lround(v / scale));
        ok[n] = std::fabs(r * scale - v) < 1e-4 && r >= m.min && r <= m.max;
        raw[n++] = r < m.min ? m.min : r > m.max ? m.max : r;
    }
    void u8(uint8_t& f, const Meta& m) { put(m, f, 1.0); }
    void in(int& f, const Meta& m) { put(m, f, 1.0); }
    void fl(float& f, const Meta& m, float scale) { put(m, f, scale); }
    void tab(float& f, const Meta& m, const float* t) {
        int best = 0;
        for (int i = 1; i <= m.max - m.min; ++i) if (std::fabs(t[i] - f) < std::fabs(t[best] - f)) best = i;
        ok[n] = std::fabs(t[best] - f) < 1e-6f;
        raw[n++] = m.min + best;
    }
};

inline void apply_ext(d5::PatchSpec& s, const uint8_t* ext) {
    if (!ext) return;
    Writer w{ext};
    visit(s, w);
}

}  // namespace tw_synth_pico_d5
