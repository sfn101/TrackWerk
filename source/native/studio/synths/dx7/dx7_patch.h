#pragma once
// A DX7 voice in its 128-byte packed bank layout into the FmPatch the FM core plays. From PocketTracker
// (7c34f266, native/songcore/fm_formats.h: dx7_unpack and dx7_voice), GPL-3.0.
// TrackWerk: only the DX7 part, and the patch without its name, so the audio thread can convert a voice
// without allocating. Every field is masked and clamped to its range: the bytes may come from any .syx file.
#include <cmath>
#include <cstdint>

#include "fm_patch.h"

namespace dx7_patch {

inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int32_t log2_q24(double ratio) { return static_cast<int32_t>(std::lround(std::log2(ratio) * 16777216.0)); }
// The DX7's detune: 7 is none, a step about a cent.
inline int32_t dx7_detune(int steps) { return 12606 * steps; }

// A bank voice: 128 packed bytes into the 155-byte single-voice layout.
inline void unpack(const uint8_t* b, uint8_t* v) {
    for (int k = 0; k < 6; ++k) {
        const uint8_t* o = b + 17 * k;
        uint8_t*       u = v + 21 * k;
        for (int i = 0; i < 11; ++i) u[i] = o[i] & 127;
        u[11] = o[11] & 3;
        u[12] = (o[11] >> 2) & 3;
        u[13] = o[12] & 7;
        u[20] = (o[12] >> 3) & 15;
        u[14] = o[13] & 3;
        u[15] = (o[13] >> 2) & 7;
        u[16] = o[14] & 127;
        u[17] = o[15] & 1;
        u[18] = (o[15] >> 1) & 31;
        u[19] = o[16] & 127;
    }
    for (int i = 0; i < 9; ++i) v[126 + i] = b[102 + i] & 127;   // pitch envelope, algorithm
    v[135] = b[111] & 7;
    v[136] = (b[111] >> 3) & 1;
    for (int i = 0; i < 4; ++i) v[137 + i] = b[112 + i] & 127;
    v[141] = b[116] & 1;
    v[142] = (b[116] >> 1) & 7;
    v[143] = (b[116] >> 4) & 7;
    for (int i = 0; i < 11; ++i) v[144 + i] = b[117 + i] & 127;   // transpose, name
}

// One voice in the 155-byte layout, operators OP6 first (the core's order), into `p`.
inline void to_patch(const uint8_t* v, songcore::FmPatch& p) {
    using namespace songcore;
    p = FmPatch{};
    for (int k = 0; k < FM_OPS; ++k) {
        const uint8_t* o = v + 21 * k;
        FmOperator& op = p.op[k];
        for (int i = 0; i < 4; ++i) {
            op.rate[i]  = static_cast<uint8_t>(clampi(o[i], 0, 99));
            op.level[i] = static_cast<uint8_t>(clampi(o[4 + i], 0, 99));
        }
        op.breakPoint   = static_cast<uint8_t>(clampi(o[8], 0, 99));
        op.leftDepth    = static_cast<uint8_t>(clampi(o[9], 0, 99));
        op.rightDepth   = static_cast<uint8_t>(clampi(o[10], 0, 99));
        op.leftCurve    = o[11] & 3;
        op.rightCurve   = o[12] & 3;
        op.rateScaling  = o[13] & 7;
        op.ampModSens   = o[14] & 3;
        op.velocitySens = o[15] & 7;
        op.out          = static_cast<uint8_t>(fm_dx7_out(o[16]));
        op.fixed        = o[17] & 1;
        const int coarse = o[18] & 31, fine = clampi(o[19], 0, 99), detune = clampi(o[20], 0, 14);
        // MSFA's own arithmetic (osc_freq), less the note.
        if (!op.fixed) {
            int32_t f = coarse == 0 ? -16777216 : log2_q24(coarse);
            if (fine) f += static_cast<int32_t>(std::floor(24204406.323123 * std::log(1 + 0.01 * fine) + 0.5));
            op.freq = f + dx7_detune(detune - 7);
        } else {
            op.freq = (4458616 * ((coarse & 3) * 100 + fine)) >> 3;
            op.freq += detune > 7 ? 13457 * (detune - 7) : 0;
        }
    }
    for (int i = 0; i < 4; ++i) {
        p.pitchRate[i]  = static_cast<uint8_t>(clampi(v[126 + i], 0, 99));
        p.pitchLevel[i] = static_cast<uint8_t>(clampi(v[130 + i], 0, 99));
    }
    p.algorithm = static_cast<uint8_t>(FM_ALG_DX7 + (v[134] & 31));
    p.feedback  = v[135] & 7;
    p.lfoSpeed  = static_cast<uint8_t>(clampi(v[137], 0, 99));
    p.lfoDelay  = static_cast<uint8_t>(clampi(v[138], 0, 99));
    p.lfoPmd    = static_cast<uint8_t>(clampi(v[139], 0, 99));
    p.lfoAmd    = static_cast<uint8_t>(clampi(v[140], 0, 99));
    p.lfoSync   = v[141] & 1;
    p.lfoWave   = static_cast<uint8_t>(clampi(v[142], 0, 5));
    p.lfoPms    = v[143] & 7;
    p.transpose = static_cast<int8_t>(clampi(v[144], 0, 48) - 24);
}

}  // namespace dx7_patch
