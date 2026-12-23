// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Michi71
//
// The rest of the common block: equalizer and chorus per tone, reverb per
// patch. The signal path is the one the tone diagram on page 3 of the
// Advanced Course draws -- partials, then equalizer, then chorus -- with the
// reverb sitting behind the patch, after both tones have been mixed.
//
// The equalizer and the chorus follow the panel: the low band is a shelf with
// sixteen frequencies and +/-12 dB, the high band a peak with its own Q from
// 0.3 to 6.0, and the chorus has eight types plus rate, depth and balance.
//
// The reverb does not, and cannot. The D-50 puts it in a dedicated chip
// (M8B7126-006 in the parts list) whose 32 types are 188 coefficients each;
// those live in silicon and in the patch data, not in anything readable here.
// What stands in for it is the reverb of its sister machine: the MT-32's
// board carries a Boss reverb chip (the RRV-10 family) whose data lines
// have been read out and modelled exactly (the munt project's
// BReverbModel, thanks to Lord_Nightmare, balrog and Mok, LGPL-2.1+). The
// topology below follows that model -- an entrance delay with damped
// injection, three series allpasses with half gain, three parallel combs
// carrying one-pole damping and per-time feedback, and left/right read at
// different tap positions inside the three loops, which is where the
// stereo field of these machines comes from. The thirty-two panel types of
// the D-50 map onto the Boss room, hall and plate cores plus a tapped
// delay line for the delay family; the calibrated T60 anchors from the
// reference recordings carry over. It remains a stand-in for the real
// chip, but now a stand-in with a Roland-era circuit in it.
#pragma once

#include <cmath>
#include <cstdint>

#include "d5_engine/d5_fastmath.h"
#include "d5_engine/d5_hot.h"

namespace d5 {

// ------------------------------------------------------------------ biquad

class Biquad {
public:
    // Roland's D-50 VST plays the low EQ as a FIRST-order shelf: pole at
    // the table frequency, zero at freq * 10^(gain/20), unity above -- so
    // +12 dB at 250 Hz is still +9.6 at 262 Hz and +2.2 at 1 kHz, a 3 dB
    // per octave slope across four octaves (measured per harmonic at three
    // notes; a -12 dB cut mirrors it, -6 dB at 131 Hz for lf 8). A second-
    // order shelf at the same corner was a full octave narrower and lost
    // 2-6 dB of level on every boosted patch.
    void set_low_shelf(float freq, float gain_db, float sr) {
        const float g = std::pow(10.0f, gain_db / 20.0f);
        const float wp = std::tan(kPi * freq / sr);
        float fz = freq * g;
        if (fz > 0.45f * sr) fz = 0.45f * sr;
        const float wz = std::tan(kPi * fz / sr);
        // H(s) = (s + wz) / (s + wp), bilinear with s = (1 - z^-1)/(1 + z^-1)
        set(1.0f + wz, wz - 1.0f, 0.0f, 1.0f + wp, wp - 1.0f, 0.0f);
    }

    void set_peaking(float freq, float q, float gain_db, float sr) {
        const float A = std::pow(10.0f, gain_db / 40.0f);
        const float w = 2.0f * kPi * freq / sr;
        const float cs = std::cos(w), sn = std::sin(w);
        const float alpha = sn / (2.0f * (q < 0.05f ? 0.05f : q));
        set(1 + alpha * A, -2 * cs, 1 - alpha * A,
            1 + alpha / A, -2 * cs, 1 - alpha / A);
    }

    void reset() { z1_ = z2_ = 0.0f; }

    float D5_HOT(process)(float x) {
        const float y = b0_ * x + z1_;
        z1_ = b1_ * x - a1_ * y + z2_;
        z2_ = b2_ * x - a2_ * y;
        return y;
    }

private:
    static constexpr float kPi = 3.14159265358979323846f;

    void set(float b0, float b1, float b2, float a0, float a1, float a2) {
        b0_ = b0 / a0; b1_ = b1 / a0; b2_ = b2 / a0;
        a1_ = a1 / a0; a2_ = a2 / a0;
    }

    float b0_ = 1.0f, b1_ = 0.0f, b2_ = 0.0f, a1_ = 0.0f, a2_ = 0.0f;
    float z1_ = 0.0f, z2_ = 0.0f;
};

// --------------------------------------------------------------- equalizer

// Panel value to Hz, the tables printed in the MIDI implementation.
inline constexpr float kLowEqFreq[16] = {
    63, 75, 88, 105, 125, 150, 175, 210, 250, 300, 350, 420, 500, 600, 700, 840};
inline constexpr float kHighEqFreq[22] = {
    250, 300, 350, 420, 500, 600, 700, 840, 1000, 1200, 1400, 1700,
    2000, 2400, 2800, 3400, 4000, 4800, 5700, 6700, 8000, 9500};
inline constexpr float kHighEqQ[9] = {0.3f, 0.5f, 0.7f, 1.0f, 1.4f,
                                      2.0f, 3.0f, 4.2f, 6.0f};

struct EqSpec {
    int low_freq = 8;         // index into kLowEqFreq
    float low_gain_db = 0.0f; // -12 .. +12
    int high_freq = 12;       // index into kHighEqFreq
    int high_q = 3;           // index into kHighEqQ
    float high_gain_db = 0.0f;
};

class Equalizer {
public:
    void configure(const EqSpec& spec, float sr) {
        retune(spec, sr);
        low_.reset();
        high_.reset();
    }

    // New coefficients, same filter state: turning an EQ knob while a chord
    // rings must not restart the filters, which would step the output.
    void retune(const EqSpec& spec, float sr) {
        const int lf = clamp_index(spec.low_freq, 16);
        const int hf = clamp_index(spec.high_freq, 22);
        const int hq = clamp_index(spec.high_q, 9);
        low_.set_low_shelf(kLowEqFreq[lf], spec.low_gain_db, sr);
        high_.set_peaking(kHighEqFreq[hf], kHighEqQ[hq], spec.high_gain_db, sr);
        // A boost costs headroom: Roland's D-50 VST pulls the whole signal
        // down by half the boost (+12 dB low shelf: shelf +5.5, the rest
        // -6.2; +6: +2.5 and -3.5), cuts leave the rest alone. Shape,
        // corner frequencies and Q match ours without it.
        const float boost = (spec.low_gain_db > 0.0f ? spec.low_gain_db : 0.0f)
                          + (spec.high_gain_db > 0.0f ? spec.high_gain_db : 0.0f);
        makeup_ = std::pow(10.0f, -0.5f * boost / 20.0f);
    }

    float D5_HOT(process)(float x) { return makeup_ * high_.process(low_.process(x)); }

private:
    float makeup_ = 1.0f;
    static int clamp_index(int v, int n) { return v < 0 ? 0 : (v >= n ? n - 1 : v); }
    Biquad low_{};
    Biquad high_{};
};

// ------------------------------------------------------------------ chorus

// TrackWerk: the chorus is rebuilt on the structure of the chorus chip
// itself (MB87137), as measured on a D-550 by the vhla-synth project
// (github.com/sittner/vhla-synth, GPL-3.0-or-later, Sascha Ittner:
// docs/mb87137.md and model/emu/chorus.h, whose equations this follows).
// Per tone, two delay lines; block 1 reads two taps E1, F1 off line 1,
// block 2 two taps E2, F2 off line 2:
//   w1 = x + DA*e2                    e1, f1 = w1 delayed by E1 - m1, F1 + m1
//   w2 = C*e1 + D*f1 - DF*w1          e2, f2 = w2 delayed by E2 - m2, F2 + m2
//   L = aF*(GL1*f1 + GL2*f2)          R = aE*(GR1*e1 + GR2*e2)      (upper tone)
// m = the sum of a block's two triangle LFOs, added to F and taken from E,
// so the two sides sweep in mirror image; aE/aF the tremolo LFOs (triangle,
// gain 1 - depth*u), R 0.395 of a period behind L. The LFOs step every 5
// samples, 0.097656 Hz per rate unit; a rate unit follows the panel rate
// one for one (unit = type's value + rate - 50, 1..200), a depth unit the
// panel depth (value + depth - 50, 0..127; 2 samples of delay swing or
// 16/2048 of tremolo each). The lower tone takes E taps to the left and F
// to the right, the mirror of the upper (Patch::next_stereo swaps them).
//
// Per type, from the chip's measured static impulse responses (doc tables
// "Signal structure", "Lower tone", "DAC bus check"): tap delays, block
// feeds C/D, DF, feedback DA and the wet gains at balance 50. LFO units:
// Chorus 1 from the documented register state (Fantasia, rate 52, depth
// 53), Tremolo from its measured rate (3.03 Hz at rate 50) and depth law,
// Chorus 2's block-2 tremolo byte from the doc. The other LFO units are
// NOT measured: estimates, marked "est" below.
//
// Balance (doc "Balance", firmware chorus_levels, mixed outputs): with
// f(x) = 1.5x up to 50, 75 + 0.5(x - 50) above, the dry gain is
// f(100 - b)/100 and the wet gains scale by f(b)/75 (measured: dry 1,
// .864, .764, .373, 0 and tap A 0, .234, .496, .574, .675 at 0/25/50/75/100).
struct ChorusBlock {
    short e, f;                 // tap delays, samples at 32 kHz
    float gl, gr;               // wet gains to L (F tap) and R (E tap) at balance 50
    unsigned char r1, r2;       // delay LFO rate units at panel rate 50 (0 = LFO off)
    unsigned char d1, d2;       // delay LFO depth units at panel depth 50 (0 = off)
    unsigned char ar, ad;       // tremolo rate / depth units at panel 50 (ad 0 = off)
};
struct ChorusType {
    ChorusBlock b1, b2;
    float c, d, df, da;         // block feeds into line 2, -line 1 into line 2, feedback
};

inline constexpr ChorusType kChorusTypes[8] = {
    // 1 Chorus 1: two cascaded 15.5 ms lines; L -0.50 @496, +0.62 @992; LFOs from the registers
    {{496, 496, -0.498f, 0.498f, 14, 5, 1, 2, 0, 0}, {496, 496, -0.621f, 0.621f, 10, 4, 4, 37, 0, 0},
     -0.5f, -0.5f, 0.0f, 0.0625f},
    // 2 Chorus 2: taps 880/928 and 912/624, chain 1504/1792; LFO units est (block-2 tremolo byte 6 measured)
    {{880, 928, -0.62f, 0.62f, 12, 5, 1, 3, 0, 0}, {912, 624, -0.62f, 0.62f, 9, 4, 3, 20, 9, 6},
     0.5f, 0.0f, -0.5f, -0.0625f},
    // 3 Flanger 1: 64 and 80, recirculating every 112 at 0.5; LFO units est
    {{64, 64, -0.62f, 0.62f, 3, 0, 14, 0, 0, 0}, {112, 80, -0.5f, 0.5f, 3, 0, 14, 0, 0, 0},
     0.0f, 0.0f, -1.0f, 0.5f},
    // 4 Flanger 2: 80/160 through the block-2 chain, feedback 0.375 every 112; LFO units est
    {{80, 80, 0.0f, 0.0f, 2, 0, 16, 0, 0, 0}, {112, 80, -0.745f, 0.745f, 2, 0, 16, 0, 0, 0},
     0.5f, 0.5f, -0.5f, 0.375f},
    // 5 Feedback Chorus: one 304 tap, recirculating every 336 at -0.125; LFO units est
    {{304, 304, -0.745f, 0.745f, 12, 5, 2, 4, 0, 0}, {336, 336, 0.0f, 0.0f, 8, 0, 6, 0, 0, 0},
     0.0f, 0.0f, -1.0f, -0.125f},
    // 6 Tremolo: one 16 tap, triangle tremolo 3.03 Hz at rate 50, depth law measured; no pitch sweep
    {{16, 16, -0.745f, 0.745f, 0, 0, 0, 0, 31, 102}, {16, 16, 0.0f, 0.0f, 0, 0, 0, 0, 0, 0},
     0.0f, 0.0f, -1.0f, 0.0625f},
    // 7 Chorus Tremolo: the 496 tap swept and tremoloed, a 16 tap beside it; sweep units est
    {{496, 496, -0.745f, 0.745f, 14, 5, 1, 20, 31, 102}, {16, 16, -0.24f, 0.24f, 0, 0, 0, 0, 0, 0},
     0.0f, 0.0f, -1.0f, -0.0625f},
    // 8 Dimension: one 112 tap, a 16-sample echo loop at 0.0625; LFO units est
    {{112, 112, -0.735f, 0.735f, 5, 2, 2, 3, 0, 0}, {16, 16, 0.0f, 0.0f, 0, 0, 0, 0, 0, 0},
     0.0f, 0.0f, -1.0f, 0.0625f},
};

struct ChorusSpec {
    int type = 0;             // 0..7, panel 1..8
    float rate = 0.35f;       // 0..1
    float depth = 0.5f;       // 0..1
    float balance = 0.5f;     // 0..1, dry to wet
};

class Chorus {
public:
    void configure(const ChorusSpec& spec, float sr) {
        sr_ = sr;
        k_ = sr / 32000.0f;
        for (int i = 0; i < kLine; ++i) { w1_[i] = 0.0f; w2_[i] = 0.0f; }
        n_ = 0;
        tick_ = 0;
        // Free-running on the chip, never reset; these are its measured
        // offsets (LFO 2 0.82 / 0.52 behind LFO 1, tremolo R 0.395 behind L).
        ph_[0] = 0.0f; ph_[1] = 0.82f; ph_[2] = 0.0f; ph_[3] = 0.52f;
        tph_[0] = 0.0f; tph_[1] = 0.605f;
        spec_ = spec;
        set_type(spec.type);
        set_balance(spec.balance);
    }

    // None of these touches the delay lines: a knob turn is silent.
    void set_balance(float b) {
        spec_.balance = clamp01(b);
        const float x = spec_.balance * 100.0f;
        dry_ = curve(100.0f - x) / 100.0f;
        wet_ = curve(x) / 75.0f;
    }
    void set_type(int t) { spec_.type = t < 0 ? 0 : (t > 7 ? 7 : t); update(); }
    void set_depth(float d) { spec_.depth = clamp01(d); update(); }
    void set_rate(float r) { spec_.rate = clamp01(r); update(); }

    // Mono is the L/MONO jack of the real unit: dry + wet L.
    float D5_HOT(process)(float x) {
        float l, r;
        process(x, l, r);
        return l;
    }

    void D5_HOT(process)(float x, float& l, float& r) {
        const ChorusType& t = kChorusTypes[spec_.type];
        if (tick_ == 0) lfo_step();                 // the chip updates its LFOs every 5 samples
        if (++tick_ == 5) tick_ = 0;
        const float e2 = read(w2_, e2d_);
        const float w1 = x + t.da * e2;
        w1_[n_] = w1;
        const float e1 = read(w1_, e1d_), f1 = read(w1_, f1d_);
        const float w2 = t.c * e1 + t.d * f1 - t.df * w1;
        w2_[n_] = w2;
        const float f2 = read(w2_, f2d_);
        n_ = (n_ + 1) & (kLine - 1);
        const float dry = x * dry_;
        l = dry + wet_ * (aF1_ * t.b1.gl * f1 + aF2_ * t.b2.gl * f2);
        r = dry + wet_ * (aE1_ * t.b1.gr * e1 + aE2_ * t.b2.gr * e2);
    }

private:
    static constexpr int kLine = 2048;              // power of two; the longest tap plus sweep is ~1450
    static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
    static float curve(float x) { return x <= 50.0f ? 1.5f * x : 75.0f + 0.5f * (x - 50.0f); }
    static float tri(float ph) { return 4.0f * (ph > 0.5f ? ph - 0.5f : 0.5f - ph) - 1.0f; }   // -1..1
    static float wrap(float ph) { return ph >= 1.0f ? ph - 1.0f : ph; }

    // Units at panel 50 plus (panel - 50): rates 1..200, depths 0..127 (0 stays off).
    float rate_inc(int u50) const {
        if (u50 == 0) return 0.0f;
        int u = u50 + rate_ - 50;
        u = u < 1 ? 1 : (u > 200 ? 200 : u);
        return 5.0f * static_cast<float>(u) * (1.0f / 65536.0f) / k_;   // phase per 5-sample step
    }
    int depth_units(int u50) const {
        if (u50 == 0) return 0;
        const int u = u50 + depth_ - 50;
        return u < 0 ? 0 : (u > 127 ? 127 : u);
    }

    void update() {
        const ChorusType& t = kChorusTypes[spec_.type];
        rate_ = static_cast<int>(spec_.rate * 100.0f + 0.5f);
        depth_ = static_cast<int>(spec_.depth * 100.0f + 0.5f);
        const ChorusBlock* b[2] = {&t.b1, &t.b2};
        for (int i = 0; i < 2; ++i) {
            inc_[2 * i] = rate_inc(b[i]->r1);
            inc_[2 * i + 1] = rate_inc(b[i]->r2);
            dep_[2 * i] = 2.0f * k_ * static_cast<float>(depth_units(b[i]->d1));
            dep_[2 * i + 1] = 2.0f * k_ * static_cast<float>(depth_units(b[i]->d2));
            tinc_[i] = rate_inc(b[i]->ar);
            tdep_[i] = static_cast<float>(depth_units(b[i]->ad) * 16) / 2048.0f;
        }
        lfo_step();
        tick_ = 1;
    }

    // Delays and tremolo gains for the next 5 samples.
    void lfo_step() {
        const ChorusType& t = kChorusTypes[spec_.type];
        for (int i = 0; i < 4; ++i) ph_[i] = wrap(ph_[i] + inc_[i]);
        const float ti = tinc_[0] != 0.0f ? tinc_[0] : tinc_[1];   // one tremolo rate per type
        for (int i = 0; i < 2; ++i) tph_[i] = wrap(tph_[i] + ti);
        const float m1 = dep_[0] * tri(ph_[0]) + dep_[1] * tri(ph_[1]);
        const float m2 = dep_[2] * tri(ph_[2]) + dep_[3] * tri(ph_[3]);
        e1d_ = k_ * t.b1.e - m1; f1d_ = k_ * t.b1.f + m1;
        e2d_ = k_ * t.b2.e - m2; f2d_ = k_ * t.b2.f + m2;
        // Tremolo: u a 0..1 triangle; L (F taps) and R (E taps) on their own phases.
        const float uL = 0.5f * (1.0f + tri(tph_[0])), uR = 0.5f * (1.0f + tri(tph_[1]));
        aF1_ = 1.0f - tdep_[0] * uL; aE1_ = 1.0f - tdep_[0] * uR;
        aF2_ = 1.0f - tdep_[1] * uL; aE2_ = 1.0f - tdep_[1] * uR;
    }

    float read(const float* w, float d) const {
        if (d < 1.0f) d = 1.0f;
        if (d > kLine - 2) d = static_cast<float>(kLine - 2);
        const int di = static_cast<int>(d);
        const float fr = d - static_cast<float>(di);
        const int i0 = (n_ - di) & (kLine - 1);
        const int i1 = (i0 - 1) & (kLine - 1);
        return w[i0] + (w[i1] - w[i0]) * fr;
    }

    ChorusSpec spec_{};
    float sr_ = 32000.0f, k_ = 1.0f;
    int rate_ = 50, depth_ = 50;
    float dry_ = 1.0f, wet_ = 0.0f;
    float ph_[4] = {}, inc_[4] = {}, dep_[4] = {};
    float tph_[2] = {}, tinc_[2] = {}, tdep_[2] = {};
    float e1d_ = 1, f1d_ = 1, e2d_ = 1, f2d_ = 1;
    float aE1_ = 1, aF1_ = 1, aE2_ = 1, aF2_ = 1;
    int n_ = 0, tick_ = 0;
    float w1_[kLine] = {};
    float w2_[kLine] = {};
};

// ------------------------------------------------------------------ reverb

// The thirty-two panel types, mapped onto the Boss core of the sister
// machine (see the file header) plus a tapped delay line for the delay
// family. Type names follow the panel list; rows are zero-based (pb30),
// the panel shows row + 1. Decay times are calibrated on Roland's D-50
// VST (one note, reverb balance 100, per type), as the slope of the late
// tail 0.8 to 2.6 s after the note -- the same metric on both sides; an
// energy-decay fit from the first 100 ms reads 30 % shorter on this
// core: Small Hall 1.6 s, Medium Hall 2.9, Large Hall 3.2, Chapel 6.4,
// Medium Large Room 2.0, Large Room 2.1 (its sides inverted, correlation
// -0.95); the VST's tail decays alike in every band; the short rooms and the
// gates hide under the source's own 55 dB/s release there, so they only
// carry an upper bound of about a second. The delays showed the direct
// copy on the right and the delayed tap on the left, at 0.35..0.5 of it,
// Delay 248 with the left side inverted; the feedback follows the measured
// tails (2.7 s at 248 ms, 2.4 s at 252 ms). The Boss loop is stable only
// below fb 0.625 (DC loop gain fb/(1 - 0.375)); the wet column holds the
// steady-state level of the wet part near -3 dB re the send at balance 1,
// the delays' right side included.
struct ReverbType {
    int mode;               // 0 room, 1 hall, 2 plate, 3 tapped delay
    int time;               // Boss feedback index 0..7 (modes 0..2)
    float wet;              // steady-state level normalization
    float tap_l_ms;         // mode 3: echo positions
    float tap_r_ms;
    float fb;               // mode 3: feedback of the trailing echo
    float gate_ms;          // >0: wet is cut this long after the note starts
    float reverse_ms;       // >0: wet rises over this window, then cuts
    float fb_ov;            // >0, modes 0..2: fine feedback override. The Boss
                            // chip quantizes time to eight steps; the D-50
                            // decay anchors (measured tail dB/s of the
                            // reference recordings) land between them, so
                            // these interpolate while keeping the geometry.
    float echo = 1.0f;      // mode 3: gain of the left (delayed) tap, sign =
                            // its polarity; the right tap is the direct copy
    float pol_r = 1.0f;     // polarity of the right wet side (-1 inverts)
};

inline constexpr ReverbType kReverbTypes[32] = {
    {1, 1, 1.23f,   0,   0, 0.0f,   0.0f,   0.0f, 0.3550f}, //  1 Small Hall   (VST late tail 1.6 s)
    {1, 6, 0.85f,   0,   0, 0.0f,   0.0f,   0.0f, 0.4680f}, //  2 Medium Hall  (VST late tail 2.9 s)
    {1, 5, 0.89f,   0,   0, 0.0f,   0.0f,   0.0f, 0.4830f}, //  3 Large Hall   (VST late tail 3.2 s)
    {1, 5, 0.95f,   0,   0, 0.0f,   0.0f,   0.0f, 0.5620f}, //  4 Chapel       (VST late tail 6.4 s)
    {0, 0, 1.26f,   0,   0, 0.0f,   0.0f,   0.0f, 0.0000f}, //  5 Box
    {2, 2, 1.02f,   0,   0, 0.0f,   0.0f,   0.0f, 0.0000f}, //  6 Small Metal Room (plate ring)
    {0, 1, 1.20f,   0,   0, 0.0f,   0.0f,   0.0f, 0.0000f}, //  7 Small Room   (T60 0.9)
    {0, 3, 1.00f,   0,   0, 0.0f,   0.0f,   0.0f, 0.3000f}, //  8 Medium Room  (VST: under the 55 dB/s source; 1.0 s)
    {1, 2, 1.15f,   0,   0, 0.0f,   0.0f,   0.0f, 0.4000f}, //  9 Medium Large Room (VST late tail 2.0 s)
    {0, 3, 0.92f,   0,   0, 0.0f,   0.0f,   0.0f, 0.4450f, 1.0f, -1.0f}, // 10 Large Room (VST late tail 2.1 s, sides inverted, corr -0.95)
    {3, 0, 1.20f, 102,   0, 0.50f,  0.0f,   0.0f, 0.0000f, -0.5f}, // 11 Single Delay (102 ms; as 20)
    {3, 0, 1.20f, 180,   0, 0.30f,  0.0f,   0.0f, 0.0000f,  0.35f}, // 12 Cross Delay (180 ms; VST: right direct, left 180, tail under the source)
    {3, 0, 1.20f, 224,   0, 0.40f,  0.0f,   0.0f, 0.0000f,  0.40f}, // 13 Cross Delay (224 ms; as 23)
    {3, 0, 1.20f, 148,   0, 0.40f,  0.0f,   0.0f, 0.0000f,  0.40f}, // 14 Cross Delay (148 ms; as 23)
    {1, 3, 1.05f,   0,   0, 0.0f, 200.0f,   0.0f, 0.0000f}, // 15 Short Gate (200 ms)
    {1, 3, 1.05f,   0,   0, 0.0f, 480.0f,   0.0f, 0.0000f}, // 16 Long Gate (480 ms)
    {1, 5, 0.89f,   0,   0, 0.0f,   0.0f,   0.0f, 0.5000f}, // 17 Bright Hall (2.7 s, easier damping)
    {1, 6, 0.80f,   0,   0, 0.0f,   0.0f,   0.0f, 0.4600f}, // 18 Large Cave (dark: loop damping x1.25, T60 4.4; fb < 0.53 or it rings)
    {2, 5, 0.77f,   0,   0, 0.0f,   0.0f,   0.0f, 0.0000f}, // 19 Steel Pan (plate, metallic)
    {3, 0, 1.20f, 248,   0, 0.53f,  0.0f,   0.0f, 0.0000f, -0.5f}, // 20 Delay (248 ms; VST: right direct, left inverted, T60 2.7)
    {3, 0, 1.20f, 338,   0, 0.53f,  0.0f,   0.0f, 0.0000f, -0.5f}, // 21 Delay (338 ms; as 20)
    {3, 0, 1.20f, 157,   0, 0.40f,  0.0f,   0.0f, 0.0000f,  0.40f}, // 22 Cross Delay (157 ms; as 23)
    {3, 0, 1.20f, 252,   0, 0.48f,  0.0f,   0.0f, 0.0000f,  0.45f}, // 23 Cross Delay (252 ms; VST: right direct, left 252 in phase, T60 2.4)
    {3, 0, 1.20f, 274,   0, 0.40f,  0.0f,   0.0f, 0.0000f,  0.40f}, // 24 Cross Delay (274 ms; as 23)
    {1, 4, 0.98f,   0,   0, 0.0f, 300.0f,   0.0f, 0.0000f}, // 25 Gate Reverb
    {1, 4, 0.98f,   0,   0, 0.0f,   0.0f, 360.0f, 0.0000f}, // 26 Reverse Gate (360 ms)
    {1, 4, 0.98f,   0,   0, 0.0f,   0.0f, 480.0f, 0.0000f}, // 27 Reverse Gate (480 ms)
    {3, 0, 1.20f,  80,   0, 0.00f,  0.0f,   0.0f, 0.0000f,  0.50f}, // 28 Slap Back (short)
    {3, 0, 1.20f, 160,   0, 0.00f,  0.0f,   0.0f, 0.0000f,  0.50f}, // 29 Slap Back (mid)
    {3, 0, 1.20f, 240,   0, 0.00f,  0.0f,   0.0f, 0.0000f,  0.50f}, // 30 Slap Back (long)
    {1, 7, 0.65f,   0,   0, 0.0f,   0.0f,   0.0f, 0.0000f}, // 31 Twisted Space (T60 ~14 s)
    {1, 6, 0.84f,   0,   0, 0.0f,   0.0f,   0.0f, 0.5600f}, // 32 Space (6.2 s)
};

struct ReverbSpec {
    int type = 4;             // 0..31, panel 1..32
    float balance = 0.3f;     // 0..1, panel "Reverb Balance"
};

// Delay-line slices carved from one pool, so the tapped-delay types can use
// the same memory as the comb banks (only one mode is ever live).
class ReverbLine {
public:
    void bind(float* buf, int size) { buf_ = buf; size_ = size; i_ = 0; }
    void clear() { for (int i = 0; i < size_; ++i) buf_[i] = 0.0f; i_ = 0; }
    float next() {
        if (++i_ >= size_) i_ = 0;
        return buf_[i_];
    }
    float at(int pos) const {
        int j = i_ - pos;
        if (j < 0) j += size_;
        return buf_[j];
    }
    float* buf_ = nullptr;
    int size_ = 0;
    int i_ = 0;
};

// Boss allpass, both gains one half: store in - out/2, emit out + stored/2.
class ReverbAllpass {
public:
    void bind(float* buf, int size) { line_.bind(buf, size); line_.clear(); }
    float process(float in) {
        const float out = line_.next();
        line_.buf_[line_.i_] = in - 0.5f * out;
        return out + 0.5f * line_.buf_[line_.i_];
    }
private:
    ReverbLine line_;
};

// Boss comb: one-pole damped feedback loop; the output taps can read any
// position, and the two channels read different ones.
class ReverbComb {
public:
    void bind(float* buf, int size, float filter, float feedback) {
        line_.bind(buf, size);
        line_.clear();
        filt_ = filter;
        fb_ = feedback;
    }
    void process(float in) {
        const float last = line_.buf_[line_.i_];
        const float filter_in = in + fb_ * line_.next();
        line_.buf_[line_.i_] = filt_ * last - filter_in;
    }
    float out_at(int pos) const { return line_.at(pos); }
private:
    ReverbLine line_;
    float filt_ = 0.375f, fb_ = 0.5f;
};

// Entrance: delay with a damped injection (what the chip does with one of
// its combs).
class ReverbEntrance {
public:
    void bind(float* buf, int size, float filter, float amp) {
        line_.bind(buf, size);
        line_.clear();
        filt_ = filter;
        amp_ = amp;
    }
    void process(float in) {
        const float last = line_.buf_[line_.i_];
        line_.next();
        line_.buf_[line_.i_] = amp_ * (filt_ * last + in);
    }
    float out_at(int pos) const { return line_.at(pos); }
private:
    ReverbLine line_;
    float filt_ = 0.5f, amp_ = 0.375f;
};

// CM-32L / LAPC-I geometry, the newer revision of the Boss chip: three
// modes (0 room, 1 hall, 2 plate), feedback by time index 0..7.
struct BossMode {
    int all_sizes[3];
    int comb_sizes[4];        // entrance + three tail loops
    int out_l[3];
    int out_r[3];
    uint8_t filter[4];        // per loop, /256
    uint8_t feedback[8];      // by time index (same for the three loops)
    uint8_t lpf_amp;
};

inline const BossMode& boss_mode(int mode) {
    static constexpr BossMode kModes[3] = {
        {{994, 729, 78}, {706, 2349, 2839, 3632}, {2349, 141, 1960},
         {1174, 1570, 145}, {0xA0, 0x60, 0x60, 0x60},
         {0x28, 0x48, 0x60, 0x78, 0x80, 0x88, 0x90, 0x98}, 0x60},
        {{1324, 809, 176}, {962, 2619, 3545, 4519}, {2618, 1760, 4518},
         {1300, 3532, 2274}, {0x80, 0x60, 0x60, 0x60},
         {0x28, 0x48, 0x60, 0x70, 0x78, 0x80, 0x90, 0x98}, 0x60},
        {{969, 644, 157}, {117, 2259, 2839, 3539}, {2259, 718, 1769},
         {1136, 2128, 1}, {0, 0x20, 0x20, 0x20},
         {0x30, 0x58, 0x78, 0x88, 0xA0, 0xB8, 0xC0, 0xD0}, 0x80},
    };
    return kModes[(mode < 0 || mode > 2) ? 1 : mode];
}

class Reverb {
public:
    void configure(const ReverbSpec& spec, float sr) {
        spec_ = spec;
        sr_ = sr;
        const ReverbType& t = kReverbTypes[clamp_index(spec.type, 32)];
        wet_ = t.wet;
        echo_ = t.echo;
        pol_r_ = t.pol_r;
        mode_ = t.mode < 3 ? t.mode : 3;
        age_ = 0;
        follow_ = 0.0f;
        hold_ = 0;
        gain_ = 0.0f;
        gate_ = static_cast<int>(t.gate_ms * 0.001f * sr);
        reverse_ = static_cast<int>(t.reverse_ms * 0.001f * sr);
        if (mode_ < 3) {
            const BossMode& m = boss_mode(mode_);
            // Panel types 17 and 18 (rows 16/17) tune the damping: the bright
            // hall eases both, the cave tightens the loop. Rows, not panel
            // numbers: the swapped comparison once gave Bright Hall the
            // cave's damping, and it rang at 140 Hz forever.
            const float filt_scale = spec.type == 16 ? 0.85f
                                   : (spec.type == 17 ? 1.25f : 1.0f);
            const float lpf = (spec.type == 16 ? 0x80 : m.lpf_amp) / 256.0f;
            const float scale = sr / 32000.0f;  // geometry is 32 kHz native
            for (int a = 0; a < 3; ++a) {
                ap_[a].bind(pool_ + 1950 * a,
                            static_cast<int>(m.all_sizes[a] * scale));
            }
            entr_.bind(pool_ + 5850, static_cast<int>(m.comb_sizes[0] * scale),
                       m.filter[0] / 256.0f, lpf);
            const float fb = t.fb_ov > 0.0f
                ? t.fb_ov
                : m.feedback[t.time < 0 ? 0 : (t.time > 7 ? 7 : t.time)] / 256.0f;
            for (int c = 0; c < 3; ++c) {
                comb_[c].bind(pool_ + 6900 + 4600 * c,
                              static_cast<int>(m.comb_sizes[1 + c] * scale),
                              m.filter[1 + c] / 256.0f * filt_scale, fb);
            }
            boss_ = &m;
            sr_scale_ = scale;
        } else {
            // at(1) is the word just written: a 0 ms tap is the direct copy
            tap_l_ = static_cast<int>(t.tap_l_ms * 0.001f * sr) + 1;
            tap_r_ = static_cast<int>(t.tap_r_ms * 0.001f * sr) + 1;
            tap_fb_ = t.fb;
            tap_line_.bind(pool_, 16200);
            tap_line_.clear();
        }
    }

    void set_balance(float b) { spec_.balance = clamp01(b); }

    // Rebind the three tail loops with another feedback, geometry and
    // damping unchanged. Calibration and tests only: it clears the loops.
    void set_feedback(float fb, float damp_scale = 1.0f) {
        if (mode_ >= 3) return;
        const BossMode& m = *boss_;
        const float filt_scale = (spec_.type == 16 ? 0.85f : (spec_.type == 17 ? 1.25f : 1.0f)) * damp_scale;
        for (int c = 0; c < 3; ++c) {
            comb_[c].bind(pool_ + 6900 + 4600 * c,
                          static_cast<int>(m.comb_sizes[1 + c] * sr_scale_),
                          m.filter[1 + c] / 256.0f * filt_scale, fb);
        }
    }

    void note_activity() { age_ = 0; }      // a gate restarts with the note

    float D5_HOT(process)(float x) {
        float l, r;
        process(x, x, x, l, r);
        return l;
    }

    // The chip folds its stereo input to mono and builds the field of the
    // reverb from tap positions; the dry side passes straight through, so
    // the chorus width of the tones lives in the dry part of the mix.
    // `send` feeds the room (the tones' L/MONO signals, dry + chorus wet,
    // summed by the patch); xl and xr are what passes to the outputs dry.
    // The Boss chip folds to mono at its input, and so does this -- but
    // from a send that cannot cancel, not from the stereo pair, whose
    // chorus halves are exact inverses now.
    void D5_HOT(process)(float send, float xl, float xr, float& l, float& r) {
        float wl, wr;
        // 0.316: the VST's wet-only sits 7.5 dB under the dry alone (Medium
        // Hall on a held C4, Arco Upper P1), which 0.595 reproduced -- at
        // 262 Hz. Three combs at a loop gain near 0.75 give this core a
        // steady-state gain that swings 22 dB between neighbouring
        // frequencies (sines 50..1000 Hz: mean -2.4 dB, 262 Hz -7.9), so a
        // one-note calibration lands on a dip; the send is set 5.5 dB lower
        // to put the mean where the VST's C4 sits. A sweep of the loop
        // length by a few samples did nothing to the ripple (the modes move
        // 0.3 %); smoothing it would take tens of samples, audible chorusing.
        const float x = 0.316f * send;
        if (mode_ < 3) {
            const BossMode& m = *boss_;
            entr_.process(x);
            float link = entr_.out_at(static_cast<int>(m.comb_sizes[0] * sr_scale_) - 1);
            link = ap_[0].process(link);
            link = ap_[1].process(link);
            const float early_r = link;
            link = ap_[2].process(link);
            const float out_l1 = comb_[0].out_at(static_cast<int>(m.out_l[0] * sr_scale_) - 1);
            for (int c = 0; c < 3; ++c) comb_[c].process(link);
            // Early part plus tail. Roland's D-50 VST puts most of the wet
            // energy into the first tens of milliseconds and keeps the
            // diffuse tail some 20 dB below it (Medium Hall on a held Arco
            // note: the wet follows the dry's own release for 0.4 s before
            // the 20 dB/s tail shows; a plucked Jazz Guitar Duo leaves a
            // tail 28 dB under its peak). The Boss core alone is all tail
            // -- normalized to the same steady level it rang 15-20 dB too
            // loud after every note. The early signal is the diffused
            // input: after three allpasses on the left, two on the right.
            wl = kTailMix * (1.5f * (out_l1 + comb_[1].out_at(static_cast<int>(m.out_l[1] * sr_scale_)))
                             + comb_[2].out_at(static_cast<int>(m.out_l[2] * sr_scale_)))
               + kEarlyMix * link;
            wr = kTailMix * (1.5f * (comb_[0].out_at(static_cast<int>(m.out_r[0] * sr_scale_))
                                     + comb_[1].out_at(static_cast<int>(m.out_r[1] * sr_scale_)))
                             + comb_[2].out_at(static_cast<int>(m.out_r[2] * sr_scale_)))
               + kEarlyMix * early_r;
            // A type with an inverted right side sends the same wet to both
            // outputs (the VST's Large Room: L/R correlation -0.95); the
            // chip's own tap pairs are decorrelated and would stay so.
            if (pol_r_ < 0.0f) wr = wl;
        } else {
            // Tapped delay: one line, two read positions, the left tap feeds
            // back so cross delays alternate sides.
            tap_line_.buf_[tap_line_.i_] = x + tap_fb_ * tap_line_.at(tap_l_);
            tap_line_.next();
            wl = echo_ * tap_line_.at(tap_l_);
            wr = tap_line_.at(tap_r_);
        }

        // Gates work on the wet part, the way a gated reverb does: Short
        // and Long Gate hold full level and then cut; the reverse gates
        // rise over their window and cut at its end. The cut is a 5 ms
        // close, not a switch: the analog gate has a closing time, and a
        // one-sample cut of a sounding tail reads as a pop.
        float g = 1.0f;
        if (gate_ > 0) {
            // The gate follows the send, not the note: a gated reverb opens
            // while its input is above the threshold and closes the gate
            // time after it fell below. Intruder FX is the proof -- Long
            // Gate at balance 100 (no dry at all) under an Upper tone that
            // swells in over seconds and releases over more: cut 480 ms
            // after the note starts, the patch was a half-second blip and
            // then digital silence under the held key. Followed, the tail
            // rides through, and the release is cut 480 ms after it sinks
            // under the threshold -- the tone after the key that the VST
            // plays. Threshold and hold are PLAUSIBLE, not measured.
            const float a = x < 0.0f ? -x : x;
            follow_ = a > follow_ ? a : follow_ * kFollowDecay;
            if (follow_ > kGateThreshold) {
                hold_ = gate_;
            } else if (hold_ > 0) {
                --hold_;
            }
            const float step = 1.0f / (sr_ * 0.005f);   // 5 ms ramps
            const float target = hold_ > 0 ? 1.0f : 0.0f;
            gain_ += gain_ < target ? (target - gain_ < step ? target - gain_ : step)
                                    : (gain_ - target < step ? target - gain_ : -step);
            g = gain_;
        } else if (reverse_ > 0) {
            const int fade = static_cast<int>(sr_ * 0.005f);
            g = age_ < reverse_ ? static_cast<float>(age_) / reverse_
                : (age_ < reverse_ + fade
                       ? static_cast<float>(reverse_ + fade - age_) / fade
                       : 0.0f);
            ++age_;
        }

        // The D-50's crossfade (EPROM page 2, the send rows at 0xB64C with
        // R6 from the balance): below 50 the wet rises linearly and the dry
        // stays, above 50 the dry falls linearly and the wet stays. Roland's
        // D-50 VST measures the same, Medium Hall on one note: wet -6.8 dB
        // at 25 re 50, dry -7 dB at 75 re 0, both flat on their other half.
        // The old x^1.8 amount curve on a 1-b/b mix was 15 dB short of wet
        // at 25 and 50 -- the bank's median balance is 40.
        const float b = clamp01(spec_.balance);
        const float dry = b > 0.5f ? 2.0f * (1.0f - b) : 1.0f;
        const float wet = b < 0.5f ? 2.0f * b : 1.0f;
        l = xl * dry + wl * wet * wet_ * g;
        r = xr * dry + pol_r_ * wr * wet * wet_ * g;
    }

private:
    static constexpr int kPool = 21000;  // floats: 3x1950 allpass, 1050 entrance, 3x4600 combs (up to 20700), or 16.2k tap line
#ifndef D5_REV_EARLY
#define D5_REV_EARLY 2.2f
#endif
#ifndef D5_REV_TAIL
#define D5_REV_TAIL 0.6f
#endif
    static constexpr float kEarlyMix = D5_REV_EARLY;
    static constexpr float kTailMix = D5_REV_TAIL;

    static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
    static int clamp_index(int v, int n) { return v < 0 ? 0 : (v >= n ? n - 1 : v); }

    ReverbSpec spec_{};
    float sr_ = 32000.0f;
    float sr_scale_ = 1.0f;
    int mode_ = 1;
    float wet_ = 1.0f;
    int gate_ = 0;
    int reverse_ = 0;
    int age_ = 0;
    // Gate follower state: rectified send with a 30 ms decay, the hold
    // countdown, and the ramped gain.
    static constexpr float kGateThreshold = 1e-5f;     // -100 dBFS on x: the VST's Long Gate cuts Intruder FX only at -106 dB, i.e. when the input is gone
    static constexpr float kFollowDecay = 0.99896f;    // exp(-1/(0.03*32000))
    float follow_ = 0.0f;
    int hold_ = 0;
    float gain_ = 0.0f;

    float pool_[kPool] = {};
    ReverbAllpass ap_[3];
    ReverbEntrance entr_;
    ReverbComb comb_[3];
    const BossMode* boss_ = &boss_mode(1);
    ReverbLine tap_line_;
    int tap_l_ = 0, tap_r_ = 0;
    float tap_fb_ = 0.0f;
    float echo_ = 1.0f;
    float pol_r_ = 1.0f;
};

}  // namespace d5
