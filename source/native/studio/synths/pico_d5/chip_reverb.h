// PICO D5's reverb for a memory card's own types 17-32 (specs/d50-cards.md); everything else plays upstream's reverb.
// The D-50's reverb chip (MB87126) run from its type programs. A port of the behavioural model in
// sittner/vhla-synth (model/emu/reverb.h, Copyright (C) 2026 Sascha Ittner, GPL-3.0-or-later; docs/mb87126.md "Reverb
// signal flow", fitted to impulse responses of a D-550), in floats and fixed memory for a voice. The programs are not
// here: they are read from the user's card image (rom.cpp).
//
// A type program is 94 words: the memory address (word1) of 39 chip steps, then the coefficient (word2) of 55 steps.
// The chip runs on a 16 K-word ring, address a at frame n = cell (a + n) mod 16384.
//   hall, room and gate types: a first section w = c02 x + fb w[-M], y = d w + w[-M] feeds an input line (9 early taps,
//     one side each) and 4 allpasses into 6 combs v = u - g LP(v[-N]) (L = combs 1/3/5, R = 2/4/6), each read at its end
//     and its middle, all x step 3F. Gate types: the combs' g is 0.
//   delay types (c02 = 0, c7A = c3F = 1): R = u delayed, L = c19 x R delayed again, fed back through c05.
// Output (output mode 0): wet x K x 2.598 b, dry x min(1, 2 (1 - b)), b the reverb balance 0..1 (docs/mb87126.md,
// "Balance": the wet rises with the balance to 100, the dry falls above 50).
// Not modelled: the chip's 24-bit integer arithmetic (vhla's mb87126_core.h is bit-exact but needs the whole chip's
// state, its EQ and dry path included); this model's response matches the hardware's measured impulse responses.
// Real-time safe: no allocation, fixed arrays. A card is untrusted: whatever its program asks for, what is stored stays
// within lim(), so a feedback above 1 cannot run away to infinity.
#pragma once
#include <cstdint>
#include <cstring>

namespace tw_synth_pico_d5 {

inline constexpr int kReverbWords = 94;   // one type's program record

class ChipReverb {
public:
    // The steps whose word1 / word2 a type record carries, in record order (vhla model/tools/reverbprog.py).
    static constexpr uint8_t kW1[39] = {0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x09, 0x0A, 0x0B, 0x0C, 0x0E, 0x10,
                                        0x15, 0x17, 0x1B, 0x26, 0x28, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3D, 0x41,
                                        0x42, 0x44, 0x48, 0x4A, 0x4B, 0x4E, 0x51, 0x52, 0x54, 0x59, 0x60, 0x77, 0x78};
    static constexpr uint8_t kW2[55] = {0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
                                        0x0F, 0x12, 0x13, 0x16, 0x19, 0x1D, 0x2D, 0x2F, 0x38, 0x3A, 0x3B, 0x3C, 0x3D,
                                        0x3E, 0x3F, 0x40, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B,
                                        0x4C, 0x4D, 0x4E, 0x4F, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x5A, 0x5B,
                                        0x5E, 0x7A, 0x7D};

    // A type's record (94 words), or nullptr: silent. Clears the memory (a patch change).
    void program(const uint16_t* rec) {
        std::memset(addr_, 0, sizeof addr_);
        std::memset(word_, 0, sizeof word_);
        on_ = rec != nullptr;
        if (on_) {
            for (int i = 0; i < 39; ++i) addr_[kW1[i]] = rec[i] & 0x3fff;
            for (int i = 0; i < 55; ++i) word_[kW2[i]] = rec[39 + i] & 0x3fff;
            setup();
        }
        std::memset(mem_, 0, sizeof mem_);
        std::memset(sec_, 0, sizeof sec_);
        for (Comb& k : comb_) k.s = 0.f;
        p_ = 0;
    }
    void set_balance(float b) { balance_ = b < 0.f ? 0.f : b > 1.f ? 1.f : b; }
    void note_activity() {}   // the chip's gates are in its programs

    // d5::Reverb's interface: `send` feeds the chip (the tones' L/MONO mix), xl / xr pass dry.
    void process(float send, float xl, float xr, float& l, float& r) {
        const float dry = balance_ > .5f ? 2.f * (1.f - balance_) : 1.f;
        if (!on_ || balance_ <= 0.f) { l = xl * dry; r = xr * dry; return; }
        float wl = 0.f, wr = 0.f;
        if (delay_) delay(send, wl, wr);
        else space(send, wl, wr);
        p_ = (p_ + 1) & kMask;
        const float wet = kk_ * 2.598f * balance_;
        l = xl * dry + wet * wl;
        r = xr * dry + wet * wr;
    }

private:
    static constexpr int kSize = 16384, kMask = kSize - 1, kIn = 2;
    struct Er { int a, side; float k; };
    struct Comb { int r, w, m; float g, a, ge, gm, s; };
    struct Ap { int r, w; float fb, d; };

    float c(int s) const {   // coefficient: 12-bit signed mantissa x 4^(e - 1) / 2048
        const int w = word_[s], e = w >> 12 & 3;
        int m = w & 0xfff;
        if (m & 0x800) m -= 4096;
        static const float kScale[4] = {.25f / 2048.f, 1.f / 2048.f, 4.f / 2048.f, 16.f / 2048.f};
        return m * kScale[e];
    }
    static float lim(float v) { return v < -8.f ? -8.f : v > 8.f ? 8.f : v; }   // far above any real program's signal
    float& at(int a) { return mem_[(a + p_) & kMask]; }

    void setup() {
        delay_ = c(0x02) == 0.f && c(0x7A) == 1.f && c(0x3F) == 1.f;
        if (delay_) {
            dw_ = addr_[0x15]; dr_ = addr_[0x03] - 1; dl_ = addr_[0x37];
            fb_ = c(0x05); gl_ = c(0x19);
            kk_ = .335f;
            return;
        }
        static const int kEr[9][3] = {{0x36, 0x3A, 0}, {0x37, 0x38, 1}, {0x28, 0x2F, 0}, {0x26, 0x2D, 1}, {0x17, 0x1D, 0},
                                      {0x0B, 0x0F, 1}, {0x07, 0x0C, 0}, {0x04, 0x0B, 1}, {0x78, 0x7D, 0}};
        for (int i = 0; i < 9; ++i) er_[i] = {addr_[kEr[i][0]] - (kEr[i][0] == 0x78 ? 1 : 0), kEr[i][2], c(kEr[i][1])};
        dp_ = (kIn - addr_[0x02]) & kMask;
        ap_[0] = {addr_[0x01], addr_[0x05], c(0x03), c(0x06)};
        m_ = (addr_[0x05] - addr_[0x01]) & kMask;
        c02_ = c(0x02); c05_ = c(0x05); c09_ = c(0x09);
        static const int kAr[4] = {0x03, 0x06, 0x0A, 0x0E}, kAw[4] = {0x09, 0x0C, 0x10, 0x15},
                         kAf[4] = {0x07, 0x08, 0x0E, 0x13}, kAd[4] = {0x0A, 0x0D, 0x12, 0x16};
        for (int i = 0; i < 4; ++i) ap_[i + 1] = {addr_[kAr[i]], addr_[kAw[i]], c(kAf[i]), c(kAd[i])};
        static const int kCr[6] = {0x3D, 0x41, 0x42, 0x44, 0x4B, 0x4E}, kCw[6] = {0x48, 0x4A, 0x51, 0x54, 0x59, 0x60},
                         kCm[6] = {0x52, 0x3A, 0x39, 0x3B, 0x38, 0x77}, kCg[6] = {0x46, 0x48, 0x4F, 0x52, 0x57, 0x5E},
                         kCa[6] = {0x43, 0x44, 0x4A, 0x4E, 0x53, 0x5B}, kGe[6] = {0x40, 0x47, 0x4B, 0x4C, 0x55, 0x56},
                         kGm[6] = {0x58, 0x3D, 0x3C, 0x3E, 0x3B, 0x7A};
        for (int i = 0; i < 6; ++i)
            comb_[i] = {addr_[kCr[i]], addr_[kCw[i]], addr_[kCm[i]], -c(kCg[i]), c(kCa[i]), c(kGe[i]), c(kGm[i]), 0.f};
        out_ = c(0x3F);
        kk_ = .955f / 2.6504f;
    }

    void space(float x, float& wl, float& wr) {
        const float ws = lim(c02_ * x + ap_[0].fb * sec_[(p_ - m_) & kMask]);
        sec_[p_] = ws;
        at(kIn) = lim(c09_ * ws);
        for (const Er& e : er_) (e.side ? wr : wl) += e.k * at(e.a);
        float u = c05_ * (ap_[0].d * sec_[(p_ - dp_) & kMask] + sec_[(p_ - dp_ - m_) & kMask]);
        for (int i = 1; i < 5; ++i) {
            const Ap& a = ap_[i];
            const float wd = at(a.r), w = lim(u + a.fb * wd);
            at(a.w) = w;
            u = a.d * w + wd;
        }
        float sl = 0.f, sr = 0.f;
        for (int i = 0; i < 6; ++i) {
            Comb& k = comb_[i];
            const float rd = at(k.r), md = at(k.m);
            k.s = lim((1.f - k.a) * rd + k.a * k.s);
            at(k.w) = lim(u - k.g * k.s);
            (i & 1 ? sr : sl) += k.ge * rd + k.gm * md;
        }
        wl += out_ * sl;
        wr += out_ * sr;
    }

    void delay(float x, float& wl, float& wr) {
        const float rd = at(dr_);
        wl += gl_ * at(dl_);
        wr += rd;
        const float lf = gl_ * at(dl_ + 3);
        at(-3) = rd;
        at(dw_) = lim(x + fb_ * lf);
    }

    uint16_t addr_[128] = {}, word_[128] = {};
    float mem_[kSize] = {}, sec_[kSize] = {};
    int p_ = 0;
    bool on_ = false, delay_ = false;
    float balance_ = 0.f, kk_ = 0.f, out_ = 0.f, c02_ = 1.f, c05_ = 1.f, c09_ = 1.f, fb_ = 0.f, gl_ = 0.f;
    Er er_[9] = {};
    Comb comb_[6] = {};
    Ap ap_[5] = {};
    int dp_ = 0, m_ = 1, dw_ = 0, dr_ = 0, dl_ = 0;
};

}  // namespace tw_synth_pico_d5
