// SPDX-License-Identifier: MIT
// SPDX-FileCopyrightText: 2026 Michi71
//
// The M1's effect tables, read from the user's Rev 19 OS image: a C++ port of tools/m1_extract/m1_fx_tables.py and
// fill_assumed() of m1_make_blob.py (PicoVintageSynthCollection, commit 523cf0d), field for field.
//
// Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
// documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
// rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to the following conditions: The above copyright
// notice and this permission notice shall be included in all copies or substantial portions of the Software.
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
// WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
// COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
// OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//
// Exact from the OS: reverb combs and damping, delay damping, LFO speeds, ER taps, rotary speeds, EQ tables. The OS
// does not hold the chip's LFO waves and a few ensemble / rotary / combination values: those are upstream's
// assumptions (upstream/ENGINE.md, "Effects").
// Included by rom.cpp inside its namespace, after lin(), ds() and Fail.
#pragma once

// Linear offsets in the OS image: the data segment is kDs, the effect compiler F2C3, the chip's microcode F428.
constexpr size_t kFxSeg = 0x12C30, kTplSeg = 0x14280;
using FxWords = std::array<uint64_t, 57>;   // one effect type's 48-bit microcode template

struct FxImg {
    const Set& s;
    void expect(size_t off, const char* bytes, size_t n) const {
        if (std::memcmp(lin(s, off, n), bytes, n) != 0) throw Fail{"the effect code is not where Rev 19 has it"};
    }
    int u8(size_t off) const { return *lin(s, off, 1); }
    int u16(size_t off) const { const uint8_t* p = lin(s, off, 2); return p[0] | p[1] << 8; }
    int ds16(size_t off) const { return u16(kDs + off); }
    // The immediate of the instruction with this opcode at FX:off; a divisor or table index, so never 0.
    int imm16(size_t off, int opcode) const {
        if (u8(kFxSeg + off) != opcode || u16(kFxSeg + off + 1) == 0) throw Fail{"the effect code is not where Rev 19 has it"};
        return u16(kFxSeg + off + 1);
    }
    int imm8(size_t off, int opcode) const {
        if (u8(kFxSeg + off) != opcode) throw Fail{"the effect code is not where Rev 19 has it"};
        return u8(kFxSeg + off + 1);
    }
    FxWords tpl(int type) const {   // DS:836C: 34 near pointers to effect descriptors (+0 = template offset)
        const int o = ds16(static_cast<size_t>(ds16(0x836C + 2 * type)));
        if (o % 0x15C || o >= 22 * 0x15C) throw Fail{"an effect descriptor is out of range"};
        const uint8_t* p = lin(s, kTplSeg + o, 6 * 57);
        FxWords w{};
        for (int k = 0; k < 57; ++k)
            for (int b = 5; b >= 0; --b) w[k] = w[k] << 8 | p[6 * k + b];
        return w;
    }
};

// Coefficient field: bits 16-24 magnitude, bit 25 sign, Q9. Addresses: bits 0-14, a 15-bit ring.
inline float fxCoef(uint64_t w) {
    const int c = static_cast<int>(w >> 16) & 0x3FF;
    return static_cast<float>(c & 0x200 ? -(c & 0x1FF) : (c & 0x1FF)) / 512.f;
}
inline int16_t fxDist(const FxWords& t, int src, int dst) {
    return static_cast<int16_t>((static_cast<int>(t[dst] & 0x7FFF) - static_cast<int>(t[src] & 0x7FFF)) & 0x7FFF);
}

// The firmware's integer arithmetic (FX:09D5..0A56, 0988..09BB).
inline uint32_t fxQ15(uint32_t a, uint32_t b) {
    const uint32_t p = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(a)) * static_cast<int16_t>(b));
    return ((p << 1) >> 16) & 0xFFFF;
}

struct FxRevSrc { int pow[7], wd[32], wf[32]; uint8_t sign[32]; int k1ef, k1ba1; };

inline float fxFeedback(const FxRevSrc& r, int comb, int rt) {
    const uint32_t q = static_cast<uint32_t>(r.wf[comb] / ((rt > 0x62 ? 0x62 : rt) + 2)) & 0xFFFF;
    const uint32_t big = q * static_cast<uint32_t>(r.k1ba1);
    const uint32_t n = (big >> 24) & 0xFF, cx = ((big >> 8) & 0xFFFF) >> 1;
    if (n >= 7) throw Fail{"a reverb comb is out of range"};
    uint32_t dx = fxQ15(((cx >> 1) / 24 - 0xAAA) & 0xFFFF, cx);
    dx = fxQ15((dx + 0x2000) & 0xFFFF, cx);
    dx = fxQ15((dx - 0x4000) & 0xFFFF, cx);
    dx = (dx + 0x4000) & 0xFFFF;
    const uint32_t mag16 = (((dx * static_cast<uint32_t>(r.pow[n])) << 1) >> 16) & 0xFFFF;
    const int mag = static_cast<int>(16 * mag16 / 0x1EF);
    return static_cast<float>(mag > 511 ? 511 : mag) * (r.sign[comb] < 0x80 ? -1.f : 1.f) / 512.f;
}
inline float fxDamp(const FxRevSrc& r, int comb, int hd) {
    const uint32_t dx = static_cast<uint32_t>(r.wd[comb]) * static_cast<uint32_t>(r.k1ef) / 0x200;
    return static_cast<float>((dx * static_cast<uint32_t>(hd) / 100) >> 5) / 512.f;
}
inline int fxFloorDiv(int a, int b) { return a >= 0 ? a / b : -((-a + b - 1) / b); }

inline void read_fx_tables(const Set& s, m1::FxTables& out) {
    const FxImg m{s};
    m.expect(kFxSeg + 0x0A64, "\x81\xff\x7d\xc6", 4);
    const float G = static_cast<float>(m.imm16(0x0990, 0xB8)) / 512.f;

    // Reverbs 0-5, and the tables every comb reverb shares.
    m.expect(kFxSeg + 0x098C, "\x8b\x97\xd6\x84", 4);
    m.expect(kFxSeg + 0x09D9, "\x8b\x87\x16\x85", 4);
    m.expect(kFxSeg + 0x0A2F, "\x8b\x8f\xc8\x84", 4);
    m.expect(kFxSeg + 0x0A47, "\x8a\x8f\x56\x85", 4);
    FxRevSrc rs{};
    rs.k1ef = m.imm16(0x0990, 0xB8);
    rs.k1ba1 = m.imm16(0x09EE, 0xB9);
    if (rs.k1ef != 0x1EF) throw Fail{"the effect code is not where Rev 19 has it"};
    for (int i = 0; i < 7; ++i) rs.pow[i] = m.ds16(0x84C8 + 2 * i);
    for (int i = 0; i < 32; ++i) {
        rs.wd[i] = m.ds16(0x84D6 + 2 * i);
        rs.wf[i] = m.ds16(0x8516 + 2 * i);
        rs.sign[i] = static_cast<uint8_t>(m.u8(kDs + 0x8556 + i));
    }
    m.expect(kFxSeg + 0x0B0F, "\x81\xc5\x76\x85", 4);
    m.expect(kFxSeg + 0x0AA3, "\x81\xc5\xa2\x85", 4);
    auto combs = [&rs](int first, float (&fb)[4][98], float (&damp)[4][100]) {
        if (first < 0 || first > 28) throw Fail{"a reverb comb is out of range"};
        for (int k = 0; k < 4; ++k) {
            for (int rt = 0; rt < 98; ++rt) fb[k][rt] = fxFeedback(rs, first + k, rt);
            for (int h = 0; h < 100; ++h) damp[k][h] = fxDamp(rs, first + k, h);
        }
    };
    auto dists = [](const FxWords& T, const int (*pairs)[2], int16_t* to, int n) {
        for (int i = 0; i < n; ++i) to[i] = fxDist(T, pairs[i][0], pairs[i][1]);
    };
    for (int t = 0; t < 6; ++t) {
        const FxWords T = m.tpl(t);
        m1::FxRevType& r = out.rev[t];
        static const int kG[4] = {11, 16, 37, 49}, kOut[8] = {32, 44, 34, 46, 35, 47, 36, 48};
        for (int i = 0; i < 4; ++i) r.g[i] = fxCoef(T[kG[i]]);
        for (int i = 0; i < 8; ++i) r.comb_out[i] = fxCoef(T[kOut[i]]);
        static const int kAp[4][2] = {{14, 13}, {18, 17}, {39, 36}, {51, 48}}, kComb[4][2] = {{23, 19}, {26, 22}, {27, 25}, {30, 28}},
                         kTapL[4][2] = {{23, 31}, {24, 33}, {29, 34}, {32, 35}}, kTapR[4][2] = {{23, 43}, {26, 45}, {29, 46}, {30, 47}};
        dists(T, kAp, r.ap_d, 4);
        dists(T, kComb, r.comb_d, 4);
        dists(T, kTapL, r.tap_l, 4);
        dists(T, kTapR, r.tap_r, 4);
        r.g_in = 1.f;
        combs(4 * t, r.fb, r.damp);
        r.base_ap = static_cast<int16_t>(m.ds16(0x8576 + 6 * t));
        r.base_erl = static_cast<int16_t>(m.ds16(0x8578 + 6 * t));
        r.base_err = static_cast<int16_t>(m.ds16(0x857A + 6 * t));
        r.base_erc = 0;
        r.er_scale[0] = static_cast<float>(m.ds16(0x85A6 + 6 * t)) / 512.f;
        r.er_scale[1] = static_cast<float>(m.ds16(0x85A2 + 6 * t)) / 512.f;
        r.er_scale[2] = static_cast<float>(m.ds16(0x85A4 + 6 * t)) / 512.f;
    }

    // Delay damping (FX:05EE).
    const int cE1 = m.imm16(0x05F7, 0xB9), c1ef = m.imm16(0x05FC, 0xB8), cE1b = m.imm16(0x0601, 0xB9),
              c1ef2 = m.imm16(0x0641, 0xB9), c12c = m.imm16(0x0646, 0xB9);
    for (int h = 0; h < 100; ++h) {
        out.dly_a[h] = static_cast<float>(h * c1ef2 / c12c) / 512.f;
        out.dly_b[h] = static_cast<float>(-fxFloorDiv(c1ef * (cE1 - h), cE1b)) / 512.f;
    }

    // LFO speed byte -> phase increment (FX:0671). The waves are upstream's assumption.
    m.expect(kFxSeg + 0x0671, "\xac\x32\xe4\x3d\x63\x00", 6);
    const int seg1 = m.imm16(0x0674, 0x3D), mul2 = m.imm16(0x068B, 0xB9), off2 = m.imm16(0x0690, 0x05),
              seg2 = m.imm16(0x0683, 0x3D), mul3 = m.imm16(0x0696, 0xB9), off3 = m.imm16(0x069E, 0x05),
              num = m.imm16(0x06A1, 0xB9), den = m.imm16(0x06A6, 0xB9);
    for (int v = 0; v < 217; ++v) {
        const int a = v <= seg1 ? (v + 1) * 3 : v <= seg2 ? (v - seg1) * mul2 + off2 : (v - seg2) * mul3 + off3;
        out.lfo_inc[v] = static_cast<int32_t>(static_cast<int64_t>(a) * num / den);
    }
    for (int i = 0; i < 130; ++i) {
        const int k = i % 128;
        const double half = 3.14159265358979323846 * (k + 0.5) / 128.0;
        const double sine = std::sin(half), twice = std::sin(2.0 * half);
        out.wt[i] = static_cast<float>(std::nearbyint(511.0 * sine * sine) / 512.0);
        out.wt[0x102 + i] = static_cast<float>(8 * (k < 127 - k ? k : 127 - k)) / 512.f;
        out.wt2[i] = static_cast<float>(std::nearbyint(511.0 * twice * twice) / 512.0);
    }

    // Early reflections 6-8.
    m.expect(kFxSeg + 0x0CCC, "\x8b\x8d\x46\x88", 4);
    const double kMs = static_cast<double>(m.imm16(0x0CC2, 0xB9)) / m.imm16(0x0CC7, 0xB9);
    const int kT = m.imm16(0x0CD2, 0xB9), kAp = m.imm16(0x0D0A, 0xB9);
    out.er_T[0] = 0.f;
    for (int i = 0; i < 24; ++i) out.er_T[i + 1] = static_cast<float>(m.ds16(0x8846 + 2 * i) * kMs / kT / 31.25);
    static const int kSlopeAt[4] = {0x0D05, 0x0D26, 0x0D47, 0x0D70};
    for (int i = 0; i < 4; ++i) out.er_A[i] = static_cast<float>(m.imm16(kSlopeAt[i], i < 3 ? 0xB9 : 0xB8) * kMs / kAp);
    for (int t = 6; t <= 8; ++t) {
        const FxWords T = m.tpl(t);
        m1::FxErType& e = out.er[t - 6];
        static const int kApG[4] = {37, 41, 45, 50};
        for (int i = 0; i < 4; ++i) e.g[i] = fxCoef(T[kApG[i]]) * G;
        e.tg[0] = fxCoef(T[11]);
        for (int k = 1; k < 25; ++k) e.tg[k] = fxCoef(T[12 + k]);
    }

    out.trem_k = static_cast<float>(m.imm16(0x1160, 0xB9)) / m.imm16(0x1165, 0xB9) / 512.f;
    out.exc_k = -static_cast<float>(m.imm16(0x057F, 0xB9)) / m.imm16(0x0584, 0xB9) / 512.f;

    // Rotary speaker.
    {
        const FxWords T = m.tpl(24);
        m1::FxRotary& r = out.rot;
        const int slowK = m.imm16(0x0F4C, 0xB9), slow0 = m.imm16(0x0F51, 0x05), fastK = m.imm16(0x0F5F, 0xB9),
                  fast0 = m.imm16(0x0F64, 0x05), div = m.imm16(0x0F68, 0xB9);
        const int tick = m.u8(0x05C5) | m.u8(0x05C9) << 8;   // TCU counter 2 reload
        m.expect(0x05C0, "\xb0\xb0\xe6\x0e\xb0", 5);
        const double tickSamples = tick / 2e6 * 31250.0;
        const int hornTicks = m.imm8(0x0FB0, 0x24) + 1, drumTicks = m.imm8(0x0FAC, 0x3C);
        r.c20 = fxCoef(T[3]); r.c24 = fxCoef(T[11]); r.c28 = fxCoef(T[6]); r.c30 = fxCoef(T[10]);
        r.c38 = fxCoef(T[7]); r.c40 = fxCoef(T[4]); r.c44 = fxCoef(T[12]);
        r.c2c = 1.f - r.c44 * (1.f + r.c24);   // assumed: unity DC gain
        r.h_fb_tap = static_cast<int16_t>(fxDist(T, 4, 6) + 1);
        r.h_w = 0;
        r.h_fix = static_cast<int16_t>(fxDist(T, 4, 11) + 1);
        r.h_base = fxDist(T, 4, 18);
        r.d_w = 0;
        r.d_base = fxDist(T, 12, 27);
        static const int kMicL[5][2] = {{39, 41}, {39, 42}, {39, 43}, {32, 38}, {32, 40}},
                         kMicR[5][2] = {{39, 49}, {39, 50}, {39, 51}, {32, 46}, {32, 48}};
        dists(T, kMicL, r.micL, 5);
        dists(T, kMicR, r.micR, 5);
        r.g120 = fxCoef(T[42]); r.g124 = fxCoef(T[43]); r.g130 = fxCoef(T[39]); r.g134 = fxCoef(T[41]);
        r.accel[0] = static_cast<int16_t>(std::nearbyint(hornTicks * tickSamples));
        r.accel[1] = static_cast<int16_t>(std::nearbyint(drumTicks * tickSamples));
        for (int i = 0; i <= 20; ++i) {
            r.slow[i] = static_cast<int16_t>(fxFloorDiv(slowK * (i - 10) + slow0, div));
            r.fast[i] = static_cast<int16_t>(fxFloorDiv(fastK * (i - 10) + fast0, div));
        }
        r.depth_k[0] = r.depth_k[1] = 0.99f;               // assumed
        r.depth_k[2] = r.depth_k[3] = 99.f * 0.512f;
    }

    // Symphonic ensemble: the LFO speeds are the firmware's, the rest assumed.
    out.sym = {{0.1f, 0.1f, 0.1f}, {454, 457, 300}, {394, 517, 360},
               {static_cast<int16_t>(m.imm16(0x1290, 0xB8)), static_cast<int16_t>(m.imm16(0x1296, 0xB8))}, {80, 96, 112}};

    // Delay/Hall (25) and Delay/Room (26): the reverb halves.
    m.expect(kFxSeg + 0x0BD0, "\x81\xc5\x9a\x85", 4);
    for (int k = 0; k < 2; ++k) {
        const FxWords T = m.tpl(25 + k);
        m1::FxComboRev& r = out.crev[k];
        static const int kGa[3] = {10, 36, 15}, kOut[4] = {31, 33, 34, 35};
        for (int i = 0; i < 3; ++i) r.g[i] = fxCoef(T[kGa[i]]);
        r.ger[0] = fxCoef(T[40]);
        r.ger[1] = fxCoef(T[41]);
        for (int i = 0; i < 4; ++i) r.cout[i] = fxCoef(T[kOut[i]]);
        static const int kAps[3][2] = {{13, 12}, {38, 37}, {17, 16}}, kComb[4][2] = {{22, 18}, {23, 21}, {28, 24}, {29, 27}},
                         kTap[4][2] = {{22, 30}, {23, 32}, {26, 33}, {31, 34}};
        dists(T, kAps, r.ap_d, 3);
        dists(T, kComb, r.comb_d, 4);
        dists(T, kTap, r.comb_tap, 4);
        // Assumed: the template's unpatched pre-filter words in the reverb-EQ layout.
        r.eq[0] = fxCoef(T[2]); r.eq[1] = fxCoef(T[4]) * fxCoef(T[5]);
        r.eq[2] = fxCoef(T[6]); r.eq[3] = fxCoef(T[8]) * fxCoef(T[9]);
        r.eq[4] = 1.f + fxCoef(T[3]); r.eq[5] = 1.f + fxCoef(T[7]);
        r.g_in = 1.f;
        combs(m.imm16(k ? 0x0C66 : 0x0C3B, 0xBB), r.fb, r.damp);
        r.base_ap = static_cast<int16_t>(m.ds16(0x859A + 4 * k));
        r.base_b = static_cast<int16_t>(m.ds16(0x859C + 4 * k));
        r.base_c = 0;
    }

    // Delay/Early Reflections (27): the ER half.
    {
        const FxWords T = m.tpl(27);
        m1::FxComboEr& e = out.cer;
        e.g[0] = fxCoef(T[30]) * G;
        e.g[1] = fxCoef(T[34]) * G;
        e.g[2] = e.g[3] = fxCoef(T[38]) * G;
        e.tg[0] = fxCoef(T[4]);
        for (int k = 1; k < 25; ++k) e.tg[k] = fxCoef(T[5 + k]);
        for (int k = 0; k < 25; ++k) e.T[k] = out.er_T[k];
        for (int k = 0; k < 3; ++k) e.A[k] = out.er_A[k];
        e.A[3] = out.er_A[2];
        e.g_in = fxCoef(T[2]) * fxCoef(T[3]);
    }

    // The effects' EQ: shelf corners (Q13) and gains (Q15).
    for (int i = 0; i < 5; ++i) out.eq_k[i] = static_cast<int16_t>(m.ds16(0x8966 + 2 * i));
    for (int i = 0; i < 13; ++i) out.eq_gain[i] = static_cast<int16_t>(m.ds16(0x8970 + 2 * i));
}
