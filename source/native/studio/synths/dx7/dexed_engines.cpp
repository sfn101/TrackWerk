// DX7 (dexed_engines.h): Dexed's EngineMkI and EngineOpl (asb2m10/dexed commit
// c314161a25409519dcb9eb15011273f6f554dde1, Source/engine/), GPL-3.0-or-later.
//   EngineMkI: Copyright (C) 2015-2017 Pascal Gauthier; based on ppplay (https://github.com/stohrendorf/ppplay)
//   and the opl3 math documentation (https://github.com/gtaylormb/opl3_fpga, docs/opl3math/opl3math.pdf).
//   EngineOpl: Copyright (C) 2014 Pascal Gauthier; original Java code Copyright (C) 2008 Robson Cozendey; some code
//   from forum posts at forums.submarine.org.uk, Copyright (C) 2010-2013 carbon14 and opl3.
// TrackWerk: the two renders as functions over FmNote's operators instead of FmCore subclasses: the levels and
// the engines' gain state are passed in (MSFA's FmOpParams here keeps linear gains), the algorithm table is
// MSFA's own (FmCore::flags), the zero adder is a flag, and phase sums run unsigned (the same low bits, no signed
// overflow). The arithmetic is Dexed's, bit for bit.
#include "dexed_engines.h"

#include <algorithm>
#include <cmath>

namespace dexed_engines {
namespace {

constexpr int LG_N = 6;
constexpr int N = 1 << LG_N;
constexpr int OUT_BUS_ADD = 1 << 2;

// ── MARK I ──
constexpr uint16_t NEGATIVE_BIT = 0x8000;
constexpr uint16_t ENV_BITDEPTH = 14;
constexpr uint16_t SINLOG_BITDEPTH = 10;
constexpr uint16_t SINLOG_TABLESIZE = 1 << SINLOG_BITDEPTH;
constexpr uint16_t SINEXP_TABLESIZE = 1 << 10;
constexpr int32_t ENV_MAX = 1 << ENV_BITDEPTH;

struct MkiTables {
    uint16_t sinLog[SINLOG_TABLESIZE];
    uint16_t sinExp[SINEXP_TABLESIZE];
    MkiTables() {   // EngineMkI's constructor
        float bitReso = SINLOG_TABLESIZE;
        for (int i = 0; i < SINLOG_TABLESIZE; i++) {
            float x1 = static_cast<float>(std::sin(((0.5 + i) / bitReso) * 3.14159265358979323846 / 2.0));
            sinLog[i] = static_cast<uint16_t>(std::round(-1024 * std::log2(static_cast<double>(x1))));
        }
        bitReso = SINEXP_TABLESIZE;
        for (int i = 0; i < SINEXP_TABLESIZE; i++) {
            float x1 = static_cast<float>((std::pow(2.0, static_cast<double>(float(i) / bitReso)) - 1) * 4096);
            sinExp[i] = static_cast<uint16_t>(std::round(static_cast<double>(x1)));
        }
    }
};
const MkiTables kMki;   // made at program start, never on the audio thread

inline uint16_t mkiSinLog(uint16_t phi) {
    const uint16_t SINLOG_TABLEFILTER = SINLOG_TABLESIZE - 1;
    const uint16_t index = (phi & SINLOG_TABLEFILTER);
    switch ((phi & (SINLOG_TABLESIZE * 3))) {
        case 0: return kMki.sinLog[index];
        case SINLOG_TABLESIZE: return kMki.sinLog[index ^ SINLOG_TABLEFILTER];
        case SINLOG_TABLESIZE * 2: return kMki.sinLog[index] | NEGATIVE_BIT;
        default: return kMki.sinLog[index ^ SINLOG_TABLEFILTER] | NEGATIVE_BIT;
    }
}

inline int32_t mkiSin(uint32_t phase, uint16_t env) {
    uint16_t expVal = static_cast<uint16_t>(mkiSinLog(static_cast<uint16_t>(phase >> (22 - SINLOG_BITDEPTH))) + env);
    const bool isSigned = expVal & NEGATIVE_BIT;
    expVal &= ~NEGATIVE_BIT;
    const uint16_t SINEXP_FILTER = 0x3FF;
    uint16_t result = static_cast<uint16_t>(4096 + kMki.sinExp[(expVal & SINEXP_FILTER) ^ SINEXP_FILTER]);
    result >>= (expVal >> 10);
    return isSigned ? (-static_cast<int32_t>(result) - 1) * 8192 : static_cast<int32_t>(result) * 8192;
}

void mki_compute(int32_t* output, const int32_t* input, int32_t phase0, int32_t freq, int32_t gain1, int32_t gain2,
                 bool add) {
    int32_t dgain = (gain2 - gain1 + (N >> 1)) >> LG_N;
    int32_t gain = gain1;
    uint32_t phase = static_cast<uint32_t>(phase0);
    for (int i = 0; i < N; i++) {
        gain += dgain;
        int32_t y = mkiSin(phase + static_cast<uint32_t>(input ? input[i] : 0), static_cast<uint16_t>(gain));
        output[i] = y + (add ? output[i] : 0);
        phase += static_cast<uint32_t>(freq);
    }
}

void mki_compute_fb(int32_t* output, int32_t phase0, int32_t freq, int32_t gain1, int32_t gain2, int32_t* fb_buf,
                    int fb_shift, bool add) {
    int32_t dgain = (gain2 - gain1 + (N >> 1)) >> LG_N;
    int32_t gain = gain1;
    uint32_t phase = static_cast<uint32_t>(phase0);
    int32_t y0 = fb_buf[0];
    int32_t y = fb_buf[1];
    for (int i = 0; i < N; i++) {
        gain += dgain;
        int32_t scaled_fb = (y0 + y) >> (fb_shift + 1);
        y0 = y;
        y = mkiSin(phase + static_cast<uint32_t>(scaled_fb), static_cast<uint16_t>(gain));
        output[i] = y + (add ? output[i] : 0);
        phase += static_cast<uint32_t>(freq);
    }
    fb_buf[0] = y0;
    fb_buf[1] = y;
}

// EngineMkI::compute_fb2 (ops = 2, algorithm 6) and compute_fb3 (ops = 3, algorithm 4): the feedback loop runs
// through ops 0..ops-1, the later ones at their block's end gain.
void mki_compute_fb_chain(int ops, int32_t* output, msfa::FmOpParams* parms, const int32_t* levels, int32_t* gainOut,
                          int32_t gain01, int32_t gain02, int32_t* fb_buf, int fb_shift) {
    int32_t dgain[3], gain[3];
    uint32_t phase[3];
    int32_t y0 = fb_buf[0];
    int32_t y = fb_buf[1];
    for (int k = 0; k < ops; ++k) phase[k] = static_cast<uint32_t>(parms[k].phase);
    for (int k = 1; k < ops; ++k) gainOut[k] = (ENV_MAX - (levels[k] >> (28 - ENV_BITDEPTH)));
    gain[0] = gain01;
    dgain[0] = (gain02 - gain01 + (N >> 1)) >> LG_N;
    for (int k = 1; k < ops; ++k) {
        gain[k] = gainOut[k] == 0 ? (ENV_MAX - 1) : gainOut[k];
        dgain[k] = (gainOut[k] - (gainOut[k] == 0 ? (ENV_MAX - 1) : gainOut[k]));
    }
    for (int i = 0; i < N; i++) {
        int32_t scaled_fb = (y0 + y) >> (fb_shift + 1);
        gain[0] += dgain[0];
        y0 = y;
        y = mkiSin(phase[0] + static_cast<uint32_t>(scaled_fb), static_cast<uint16_t>(gain[0]));
        phase[0] += static_cast<uint32_t>(parms[0].freq);
        for (int k = 1; k < ops; ++k) {
            gain[k] += dgain[k];
            y = mkiSin(phase[k] + static_cast<uint32_t>(y), static_cast<uint16_t>(gain[k]));
            phase[k] += static_cast<uint32_t>(parms[k].freq);
        }
        output[i] = y;
    }
    fb_buf[0] = y0;
    fb_buf[1] = y;
}

void render_mki(int32_t* output, msfa::FmOpParams* params, const int32_t* levels, int32_t* gainOut, int algorithm,
                int32_t* fb_buf, int feedback_shift, int32_t* bus1, int32_t* bus2) {
    const int kLevelThresh = ENV_MAX - 100;
    int flagsOf[6];
    for (int op = 0; op < 6; ++op) flagsOf[op] = msfa::FmCore::flags(algorithm, op);
    bool has_contents[3] = {true, false, false};
    bool fb_on = feedback_shift < 16;
    if ((algorithm == 3 || algorithm == 5) && fb_on) flagsOf[0] = 0xc4;
    int32_t* const buses[2] = {bus1, bus2};
    for (int op = 0; op < 6; op++) {
        int flags = flagsOf[op];
        bool add = (flags & OUT_BUS_ADD) != 0;
        msfa::FmOpParams& param = params[op];
        int inbus = (flags >> 4) & 3;
        int outbus = flags & 3;
        int32_t* outptr = (outbus == 0) ? output : buses[outbus - 1];
        int32_t gain1 = gainOut[op] == 0 ? (ENV_MAX - 1) : gainOut[op];
        int32_t gain2 = ENV_MAX - (levels[op] >> (28 - ENV_BITDEPTH));
        gainOut[op] = gain2;
        if (gain1 <= kLevelThresh || gain2 <= kLevelThresh) {
            if (!has_contents[outbus]) add = false;
            if (inbus == 0 || !has_contents[inbus]) {
                if ((flags & 0xc0) == 0xc0 && fb_on) {
                    switch (algorithm) {
                        case 3:   // three-operator feedback, algorithm 4
                            mki_compute_fb_chain(3, outptr, params, levels, gainOut, gain1, gain2, fb_buf,
                                                 std::min(feedback_shift + 2, 16));
                            params[1].phase += params[1].freq << LG_N;
                            params[2].phase += params[2].freq << LG_N;
                            op += 2;
                            break;
                        case 5:   // two-operator feedback, algorithm 6
                            mki_compute_fb_chain(2, outptr, params, levels, gainOut, gain1, gain2, fb_buf,
                                                 std::min(feedback_shift + 2, 16));
                            params[1].phase += params[1].freq << LG_N;
                            op++;
                            break;
                        case 31:
                            mki_compute_fb(outptr, param.phase, param.freq, gain1, gain2, fb_buf,
                                           std::min(feedback_shift + 2, 16), add);
                            break;
                        default:
                            mki_compute_fb(outptr, param.phase, param.freq, gain1, gain2, fb_buf, feedback_shift, add);
                            break;
                    }
                } else {
                    mki_compute(outptr, nullptr, param.phase, param.freq, gain1, gain2, add);
                }
            } else {
                mki_compute(outptr, buses[inbus - 1], param.phase, param.freq, gain1, gain2, add);
            }
            has_contents[outbus] = true;
        } else if (!add) {
            has_contents[outbus] = false;
        }
        param.phase += param.freq << LG_N;
    }
}

// ── OPL ──
const uint16_t kOplSinLog[256] = {
    2137, 1731, 1543, 1419, 1326, 1252, 1190, 1137, 1091, 1050, 1013, 979, 949, 920, 894, 869,
    846, 825, 804, 785, 767, 749, 732, 717, 701, 687, 672, 659, 646, 633, 621, 609,
    598, 587, 576, 566, 556, 546, 536, 527, 518, 509, 501, 492, 484, 476, 468, 461,
    453, 446, 439, 432, 425, 418, 411, 405, 399, 392, 386, 380, 375, 369, 363, 358,
    352, 347, 341, 336, 331, 326, 321, 316, 311, 307, 302, 297, 293, 289, 284, 280,
    276, 271, 267, 263, 259, 255, 251, 248, 244, 240, 236, 233, 229, 226, 222, 219,
    215, 212, 209, 205, 202, 199, 196, 193, 190, 187, 184, 181, 178, 175, 172, 169,
    167, 164, 161, 159, 156, 153, 151, 148, 146, 143, 141, 138, 136, 134, 131, 129,
    127, 125, 122, 120, 118, 116, 114, 112, 110, 108, 106, 104, 102, 100, 98, 96,
    94, 92, 91, 89, 87, 85, 83, 82, 80, 78, 77, 75, 74, 72, 70, 69,
    67, 66, 64, 63, 62, 60, 59, 57, 56, 55, 53, 52, 51, 49, 48, 47,
    46, 45, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 32, 31, 30,
    29, 28, 27, 26, 25, 24, 23, 23, 22, 21, 20, 20, 19, 18, 17, 17,
    16, 15, 15, 14, 13, 13, 12, 12, 11, 10, 10, 9, 9, 8, 8, 7,
    7, 7, 6, 6, 5, 5, 5, 4, 4, 4, 3, 3, 3, 2, 2, 2,
    2, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0};
const uint16_t kOplSinExp[256] = {
    0, 3, 6, 8, 11, 14, 17, 20, 22, 25, 28, 31, 34, 37, 40, 42,
    45, 48, 51, 54, 57, 60, 63, 66, 69, 72, 75, 78, 81, 84, 87, 90,
    93, 96, 99, 102, 105, 108, 111, 114, 117, 120, 123, 126, 130, 133, 136, 139,
    142, 145, 148, 152, 155, 158, 161, 164, 168, 171, 174, 177, 181, 184, 187, 190,
    194, 197, 200, 204, 207, 210, 214, 217, 220, 224, 227, 231, 234, 237, 241, 244,
    248, 251, 255, 258, 262, 265, 268, 272, 276, 279, 283, 286, 290, 293, 297, 300,
    304, 308, 311, 315, 318, 322, 326, 329, 333, 337, 340, 344, 348, 352, 355, 359,
    363, 367, 370, 374, 378, 382, 385, 389, 393, 397, 401, 405, 409, 412, 416, 420,
    424, 428, 432, 436, 440, 444, 448, 452, 456, 460, 464, 468, 472, 476, 480, 484,
    488, 492, 496, 501, 505, 509, 513, 517, 521, 526, 530, 534, 538, 542, 547, 551,
    555, 560, 564, 568, 572, 577, 581, 585, 590, 594, 599, 603, 607, 612, 616, 621,
    625, 630, 634, 639, 643, 648, 652, 657, 661, 666, 670, 675, 680, 684, 689, 693,
    698, 703, 708, 712, 717, 722, 726, 731, 736, 741, 745, 750, 755, 760, 765, 770,
    774, 779, 784, 789, 794, 799, 804, 809, 814, 819, 824, 829, 834, 839, 844, 849,
    854, 859, 864, 869, 874, 880, 885, 890, 895, 900, 906, 911, 916, 921, 927, 932,
    937, 942, 948, 953, 959, 964, 969, 975, 980, 986, 991, 996, 1002, 1007, 1013, 1018};
constexpr uint16_t SignBit = 0x8000;

inline uint16_t oplSinLog(uint16_t phi) {
    const uint8_t index = (phi & 0xff);
    switch ((phi & 0x0300)) {
        case 0x0000: return kOplSinLog[index];
        case 0x0100: return kOplSinLog[index ^ 0xFF];
        case 0x0200: return kOplSinLog[index] | SignBit;
        default: return kOplSinLog[index ^ 0xFF] | SignBit;
    }
}

// phase 0..1023 (wraps), env 0..511: 16 env units are about 3 dB.
inline int32_t oplSin(uint16_t phase, uint16_t env) {
    uint16_t expVal = static_cast<uint16_t>(oplSinLog(phase) + (env << 3));
    const bool isSigned = expVal & SignBit;
    expVal &= ~SignBit;
    uint32_t result = 0x0400 + kOplSinExp[(expVal & 0xff) ^ 0xFF];
    result <<= 1;
    const int shift = expVal >> 8;
    result = shift < 32 ? result >> shift : 0;   // TrackWerk: Dexed shifts unchecked; past 31 the sample is 0
    return static_cast<int16_t>(isSigned ? -static_cast<int32_t>(result) - 1 : static_cast<int32_t>(result));
}

void opl_compute(int32_t* output, const int32_t* input, int32_t phase0, int32_t freq, int32_t gain1, int32_t gain2,
                 bool add) {
    int32_t dgain = (gain2 - gain1 + (N >> 1)) >> LG_N;
    int32_t gain = gain1;
    uint32_t phase = static_cast<uint32_t>(phase0);
    for (int i = 0; i < N; i++) {
        gain += dgain;
        int32_t y = oplSin(static_cast<uint16_t>((phase + static_cast<uint32_t>(input ? input[i] : 0)) >> 14),
                           static_cast<uint16_t>(gain));
        output[i] = y * 16384 + (add ? output[i] : 0);
        phase += static_cast<uint32_t>(freq);
    }
}

void opl_compute_fb(int32_t* output, int32_t phase0, int32_t freq, int32_t gain1, int32_t gain2, int32_t* fb_buf,
                    int fb_shift, bool add) {
    int32_t dgain = (gain2 - gain1 + (N >> 1)) >> LG_N;
    int32_t gain = gain1;
    uint32_t phase = static_cast<uint32_t>(phase0);
    int32_t y0 = fb_buf[0];
    int32_t y = fb_buf[1];
    for (int i = 0; i < N; i++) {
        gain += dgain;
        int32_t scaled_fb = (y0 + y) >> (fb_shift + 1);
        y0 = y;
        y = oplSin(static_cast<uint16_t>((phase + static_cast<uint32_t>(scaled_fb)) >> 14), static_cast<uint16_t>(gain)) *
            16384;
        output[i] = y + (add ? output[i] : 0);
        phase += static_cast<uint32_t>(freq);
    }
    fb_buf[0] = y0;
    fb_buf[1] = y;
}

void render_opl(int32_t* output, msfa::FmOpParams* params, const int32_t* levels, int32_t* gainOut, int algorithm,
                int32_t* fb_buf, int feedback_shift, int32_t* bus1, int32_t* bus2) {
    const int kLevelThresh = 507;
    bool has_contents[3] = {true, false, false};
    int32_t* const buses[2] = {bus1, bus2};
    for (int op = 0; op < 6; op++) {
        int flags = msfa::FmCore::flags(algorithm, op);
        bool add = (flags & OUT_BUS_ADD) != 0;
        msfa::FmOpParams& param = params[op];
        int inbus = (flags >> 4) & 3;
        int outbus = flags & 3;
        int32_t* outptr = (outbus == 0) ? output : buses[outbus - 1];
        int32_t gain1 = gainOut[op] == 0 ? 511 : gainOut[op];
        int32_t gain2 = 512 - (levels[op] >> 19);
        gainOut[op] = gain2;
        if (gain1 <= kLevelThresh || gain2 <= kLevelThresh) {
            if (!has_contents[outbus]) add = false;
            if (inbus == 0 || !has_contents[inbus]) {
                if ((flags & 0xc0) == 0xc0 && feedback_shift < 16)
                    opl_compute_fb(outptr, param.phase, param.freq, gain1, gain2, fb_buf, feedback_shift, add);
                else
                    opl_compute(outptr, nullptr, param.phase, param.freq, gain1, gain2, add);
            } else {
                opl_compute(outptr, buses[inbus - 1], param.phase, param.freq, gain1, gain2, add);
            }
            has_contents[outbus] = true;
        } else if (!add) {
            has_contents[outbus] = false;
        }
        param.phase += param.freq << LG_N;
    }
}

}  // namespace

void render(int engine, int32_t* output, msfa::FmOpParams* ops, const int32_t* levels, int32_t* gainOut,
            int algorithm, int32_t* fbBuf, int fbShift, int32_t* bus1, int32_t* bus2) {
    if (algorithm < 0 || algorithm >= 32) algorithm = 0;
    if (engine == kMarkI) render_mki(output, ops, levels, gainOut, algorithm, fbBuf, fbShift, bus1, bus2);
    else render_opl(output, ops, levels, gainOut, algorithm, fbBuf, fbShift, bus1, bus2);
}

}  // namespace dexed_engines
