#pragma once
// SID CHIP — Vintage family, model 120 (TrackWerk, Kid Bunka, GPL-3.0).
//
// The sound of the C64's SID as a tracker uses it: one SID voice with every waveform the chip offers,
// tracker arpeggios at the PAL frame rate, pulse-width sweeps and the multimode filter, with the
// character of the 6581 (dark, saturating) or the 8580 (clean). Our own model of the chip's
// behaviour, not a circuit emulation. Three 6581 traits follow measurements published with reSID
// (Dag Lem, GPL-2.0-or-later; see docs/licenses/THIRD-PARTY-NOTICES.md): its waveform DAC's uneven bit
// weights (an R-2R ladder at 2R/R = 2.20, unterminated: even harmonics on Triangle and Saw), its
// waveform zero sitting at 0x380 of 0xFFF (an offset the envelope scales: the 6581's "thump", and an
// asymmetric drive into its saturating filter), and its S-shaped cutoff curve (220 Hz floor, steep
// middle, a step at register 0x400, 18 kHz top). The 8580 stays linear and clean.
//   macro A  Colour      pulse width on pulse waves (square → thin), the modulator ratio on Sync and
//                        Ring, the DAC bit depth (12 → 4 bits) on Triangle, Saw, Saw+Tri and Noise
//   macro B  Arp         Off, Octave, Fifth, Major, Minor, Major 7, Minor 7, Sus 4, Diminished
//   macro C  Cutoff      filter cutoff
//   param 2  Wave        Triangle, Saw, Pulse, Noise, Saw+Tri, Pulse+Saw, Pulse+Tri, Sync, Ring
//   param 3  Chip        6581 or 8580
//   param 4  Filter      Low pass, Band pass, High pass, Off
//   param 5  Resonance
//   param 6  PWM         depth of a slow pulse-width sweep (pulse waves)
//   param 7  Arp speed   1 … 8 frames (50 Hz) per arpeggio step
// Every jump in a waveform — wraps, pulse edges, sync resets, ring flips, noise steps — is smoothed by
// a two-sample polynomial band-limited step (PolyBLEP, one sample of latency), so high notes stay
// free of fold-back. The combined waves (Saw+Tri, Pulse+Saw, Pulse+Tri) are each chip's own, from reSIDfp's
// pull-down model of the real 6581 and 8580 (not a logical AND), played from band-limited tables.
// Fixed size, no allocation, no locks; the shared tables are built once, off the audio thread.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace studio {

class SidChip {
public:
    static constexpr float kRate = 48000.f;
    static constexpr int kWaveCount = 9;
    static constexpr int kChordCount = 9;
    static constexpr int kModeCount = 4;
    enum Wave { kTriangle, kSaw, kPulse, kNoise, kSawTri, kPulseSaw, kPulseTri, kSync, kRing };
    enum Mode { kLowPass, kBandPass, kHighPass, kFilterOff };
    static constexpr const char* kWaveNames[kWaveCount] = {"Triangle", "Saw", "Pulse", "Noise", "Saw+Tri",
                                                          "Pulse+Saw", "Pulse+Tri", "Sync", "Ring"};
    static constexpr const char* kChordNames[kChordCount] = {"Off", "Octave", "Fifth", "Major", "Minor",
                                                            "Major 7", "Minor 7", "Sus 4", "Diminished"};
    static constexpr const char* kModeNames[kModeCount] = {"Low pass", "Band pass", "High pass", "Off"};
    static constexpr int kFrameSamples = 960;   // one PAL frame (50 Hz) at 48 kHz

    // The chip's own envelope: attack, decay, sustain, and from release() (the note-off) the release.
    // Off: no envelope, as before. Indices 0..15 into the SID's rate table; sustain 0..15 of full level.
    struct Adsr { bool on = false; int attack = 0, decay = 0, sustain = 15, release = 0; bool bug = false; };
    static constexpr int kAttackMs[16] = {2, 8, 16, 24, 38, 56, 68, 80, 100, 250, 500, 800, 1000, 3000, 5000, 8000};
    static constexpr int kDecayMs[16] = {6, 24, 48, 72, 114, 168, 204, 240, 300, 750, 1500, 2400, 3000, 9000, 15000, 24000};
    void set_adsr(const Adsr& a) { adsr_ = a; }
    void release() { envAttack_ = false; envReleasing_ = true; envStep_ = 0.f; }

    SidChip() {
        tables();   // build the shared combined-wave and DAC tables here, never on the audio thread
        dac_table();
        start();
    }

    void start() {
        phase_ = modPhase_ = carrier_ = 0.f;
        lfsr_ = 0x7FFFF8u;
        noiseValue_ = noise_out();
        pending_ = 0.f;
        lp_ = bp_ = 0.f;
        dcIn_ = dcOut_ = 0.f;
        frameCount_ = 0;
        arpStep_ = 0;
        untilFrame_ = kFrameSamples;   // the first note sounds a full frame
        pwmPhase_ = 0.f;
        envLevel_ = 0.f;
        envStep_ = 0.f;
        envAttack_ = true;
        envReleasing_ = false;
        // The ADSR bug: the rate counter keeps running between notes; when it has passed the new attack's
        // period, the attack waits for it to wrap (up to ~33 ms of silence).
        const float period = float(kAttackMs[std::clamp(adsr_.attack, 0, 15)]) * kRate / 1000.f / 255.f;
        envDelay_ = adsr_.bug && counter_ > period ? kCounterWrap - counter_ : 0.f;
    }

    // Macros 0..1; wave, chip (0 = 6581, 1 = 8580), mode as indices; resonance and pwm 0..1; speed 1..8.
    void render(float* out, int frames, float hz, float colour, float arp, float cutoff, int wave, int chip, int mode,
                float resonance, float pwm, int speed, const float* written = nullptr, int writtenCount = 0) {
        // written: a chord command's notes (ratios to hz, at most 4), stepped through instead of the Arp macro's chord.
        wave = std::clamp(wave, 0, kWaveCount - 1);
        mode = std::clamp(mode, 0, kModeCount - 1);
        colour = std::clamp(colour, 0.f, 1.f);
        const int chord = std::min(int(std::clamp(arp, 0.f, 1.f) * kChordCount), kChordCount - 1);
        speed = std::clamp(speed, 1, 8);
        const bool old = chip == 0;

        // Filter coefficients (TPT state-variable filter). The 6581: its measured curve over the 11-bit register.
        const float c = std::clamp(cutoff, 0.f, 1.f);
        const float fc = old ? cutoff_6581(c * 2047.f) : 30.f * std::exp2(8.6f * c);
        const float g = std::tan(3.14159265f * std::min(fc, kRate * .45f) / kRate);
        const float k = 1.f / (.707f * std::exp2(2.2f * std::clamp(resonance, 0.f, 1.f)));
        const float h = 1.f / (1.f + g * (g + k));

        const float bits = (wave == kTriangle || wave == kSaw || wave == kSawTri || wave == kNoise)
                               ? std::exp2(std::round(12.f - 8.f * colour)) : 4096.f;
        const int model = old ? 0 : 1;
        const int combo = wave == kSawTri ? kComboST : wave == kPulseTri ? kComboPT : kComboPS;
        const bool combined = wave == kSawTri || wave == kPulseSaw || wave == kPulseTri;
        const float gain = kWaveGain[wave] * (combined ? tables().gain[model][combo] : 1.f);
        const float ringRatio = .5f * std::exp2(3.f * colour);
        const float bandScale = std::sqrt(k);
        // The arpeggio's pitches only change with the note: worked out once per call, not per sample.
        const int notes = writtenCount > 0 ? std::min(writtenCount, 4) : kChordSize[chord];
        float noteF[4], noteDt[4];
        for (int n = 0; n < notes; ++n) {
            const float semis = chord == 0 ? 0.f : float(kChords[chord][n]);
            noteF[n] = std::clamp(hz * (writtenCount > 0 ? written[n] : std::exp2(semis / 12.f)), 1.f, 8000.f);
            noteDt[n] = std::min(noteF[n] / kRate, .45f);
        }

        for (int i = 0; i < frames; ++i) {
            // Tracker time base: one arpeggio step every `speed` frames of 50 Hz.
            if (untilFrame_ <= 0) {
                untilFrame_ = kFrameSamples;
                if (++frameCount_ >= speed) { frameCount_ = 0; ++arpStep_; }
            }
            --untilFrame_;
            const float f = noteF[arpStep_ % notes];
            const float dt = noteDt[arpStep_ % notes];

            // Pulse width with the slow sweep.
            pwmPhase_ += .6f / kRate;
            pwmPhase_ -= std::floor(pwmPhase_);
            const float tri = pwmPhase_ < .5f ? 4.f * pwmPhase_ - 1.f : 3.f - 4.f * pwmPhase_;
            const float width = std::clamp(.5f - .47f * colour + .45f * std::clamp(pwm, 0.f, 1.f) * tri * .5f, .02f, .98f);
            const float low = 1.f - width;   // the gate opens at this phase and closes at the wrap

            float now = 0.f;
            blepPrev_ = 0.f;
            blepNow_ = 0.f;
            const float p0 = phase_;
            float p1 = p0 + dt;
            const bool wrapped = p1 >= 1.f;
            if (wrapped) p1 -= 1.f;
            phase_ = p1;
            const float wrapAt = wrapped ? (1.f - p0) / dt : -1.f;   // fraction of this sample

            switch (wave) {
            case kTriangle:
                now = triangle(p1);
                break;
            case kSaw:
                now = 2.f * p1 - 1.f;
                if (wrapped) step(wrapAt, -2.f);
                break;
            case kPulse:
                now = p1 >= low ? 1.f : -1.f;
                edge(p0, dt, low, wrapped, wrapAt, 2.f, -2.f);
                break;
            case kNoise: {
                // The LFSR clocks 16 times per cycle (bit 19 of the 24-bit accumulator).
                const float n0 = p0 * 16.f, n1 = (p0 + dt) * 16.f;
                for (float edgeAt = std::floor(n0) + 1.f; edgeAt <= n1; edgeAt += 1.f) {
                    const float before = noiseValue_;
                    clock_lfsr();
                    noiseValue_ = noise_out();
                    step((edgeAt - n0) / (n1 - n0), noiseValue_ - before);
                }
                now = noiseValue_;
                break;
            }
            case kSawTri:
                now = read_table(model, kComboST, tables_level(f), p1);   // the table for the pitch sounding now
                break;
            case kPulseSaw:
            case kPulseTri: {
                // Gated by the pulse: opens −1 → the wave at `low`; closes at the wrap: the wave's end → −1.
                const int level = tables_level(f);
                now = p1 >= low ? read_table(model, combo, level, p1) : -1.f;
                edge(p0, dt, low, wrapped, wrapAt, read_table(model, combo, level, low) + 1.f,
                     -1.f - read_table(model, combo, level, .99999f));
                break;
            }
            case kSync: {
                // A saw at 1 … 8 × the note, reset whenever the note's own cycle wraps.
                const float ratio = 1.f + 7.f * colour;
                const float dc = std::min(dt * ratio, .45f);
                const float c0 = carrier_;
                float c1 = c0 + dc;
                if (wrapped) {
                    // Up to the reset the carrier runs on (wrapping on its own at most once).
                    float atReset = c0 + dc * wrapAt;
                    if (atReset >= 1.f) {
                        step((1.f - c0) / dc, -2.f);
                        atReset -= 1.f;
                    }
                    step(wrapAt, -2.f * atReset);
                    c1 = dc * (1.f - wrapAt);
                } else if (c1 >= 1.f) {
                    step((1.f - c0) / dc, -2.f);
                    c1 -= 1.f;
                }
                carrier_ = c1;
                now = 2.f * c1 - 1.f;
                break;
            }
            case kRing: {
                // The triangle's sign follows a modulator square at 0.5 … 4 × the note.
                const float dm = std::min(dt * ringRatio, .45f);
                const float m0 = modPhase_;
                float m1 = m0 + dm;
                if (m0 < .5f && m1 >= .5f) {
                    const float at = (.5f - m0) / dm;
                    step(at, -2.f * triangle(p0 + dt * at - (p0 + dt * at >= 1.f ? 1.f : 0.f)));
                }
                if (m1 >= 1.f) {
                    const float at = (1.f - m0) / dm;
                    step(at, 2.f * triangle(p0 + dt * at - (p0 + dt * at >= 1.f ? 1.f : 0.f)));
                    m1 -= 1.f;
                }
                modPhase_ = m1;
                now = triangle(p1) * (m1 < .5f ? 1.f : -1.f);
                break;
            }
            default:
                break;
            }
            if (bits < 4096.f) now = std::round(now * bits * .5f) / (bits * .5f);   // the DAC's grit

            // One sample of latency: the step's correction reaches back to the previous sample.
            float voice = pending_ + blepPrev_;
            if (old) voice = dac_6581(voice) + kWaveZero6581;
            voice *= gain;
            if (adsr_.on) voice *= envelope();
            pending_ = now + blepNow_;

            // Filter (6581: the input and the band-pass state saturate).
            float x = voice;
            if (old) x = std::tanh(1.3f * x) / 1.3f;
            float y = x;
            if (mode != kFilterOff) {
                const float hp = (x - (k + g) * bp_ - lp_) * h;
                const float b = g * hp + bp_;
                bp_ = g * hp + b;
                if (old) bp_ = std::tanh(bp_);
                const float l = g * b + lp_;
                lp_ = g * b + l;
                // Band pass scaled by √k: a narrow band keeps about the loudness of a wide one.
                y = mode == kLowPass ? l : mode == kBandPass ? b * bandScale : hp;
            }
            // The output stage blocks DC (combined and pulse waves carry an offset).
            const float dcFree = y - dcIn_ + .9987f * dcOut_;
            dcIn_ = y;
            dcOut_ = dcFree;
            out[i] = dcFree;
        }
        if (!std::isfinite(lp_) || !std::isfinite(bp_) || !std::isfinite(dcOut_)) lp_ = bp_ = dcIn_ = dcOut_ = 0.f;
    }

    int arp_step() const { return arpStep_; }

private:
    // Level per wave so that each sits near the same loudness before the filter.
    static constexpr float kWaveGain[kWaveCount] = {.42f, .42f, .26f, .42f, .555f, .3f, .51f, .44f, .42f};
    static constexpr int kChordSize[kChordCount] = {1, 2, 3, 3, 3, 4, 4, 3, 4};
    static constexpr int kChords[kChordCount][4] = {{0, 0, 0, 0},  {0, 12, 0, 0}, {0, 7, 12, 0},
                                                    {0, 4, 7, 0},  {0, 3, 7, 0},  {0, 4, 7, 11},
                                                    {0, 3, 7, 10}, {0, 5, 7, 0},  {0, 3, 6, 9}};

    // The SID's 15-bit rate counter at 1 MHz wraps every 32768 cycles: in 48 kHz samples.
    static constexpr float kCounterWrap = 32768.f * kRate / 985248.f;
    // One sample of the envelope, 0..1: a linear attack to 255, then the chip's piecewise exponential decay
    // (slower below 93, 54, 26, 14 and 6) down to the sustain level, held.
    float envelope() {
        counter_ += 1.f;
        if (counter_ >= kCounterWrap) counter_ -= kCounterWrap;
        if (envDelay_ > 0.f) { envDelay_ -= 1.f; return 0.f; }
        const int a = std::clamp(adsr_.attack, 0, 15), d = std::clamp(adsr_.decay, 0, 15);
        const float level = envLevel_;
        if (envAttack_) {
            const float period = float(kAttackMs[a]) * kRate / 1000.f / 255.f;
            envStep_ += 1.f;
            while (envStep_ >= period && envLevel_ < 255.f) { envStep_ -= period; envLevel_ += 1.f; }
            if (envLevel_ >= 255.f) { envLevel_ = 255.f; envAttack_ = false; envStep_ = 0.f; }
        } else {
            const float floor = envReleasing_ ? 0.f : float(std::clamp(adsr_.sustain, 0, 15) * 17);
            const int rate = envReleasing_ ? std::clamp(adsr_.release, 0, 15) : d;
            if (envLevel_ > floor) {
                const float divider = level >= 94.f ? 1.f : level >= 55.f ? 2.f : level >= 27.f ? 4.f : level >= 15.f ? 8.f : level >= 7.f ? 16.f : 30.f;
                // The decay times are the chip's to zero: its rate table is the attack's, times three.
                const float period = float(kDecayMs[rate]) * kRate / 1000.f / 255.f / 3.f * divider;
                envStep_ += 1.f;
                if (envStep_ >= period) { envStep_ -= period; envLevel_ = std::max(floor, envLevel_ - 1.f); }
            }
        }
        return envLevel_ / 255.f;
    }

    // The 6581's waveform zero: 0x380 of 0xFFF, so the wave rides on +0.5625 (in -1..1 units) times the envelope.
    static constexpr float kWaveZero6581 = 1.f - 896.f / 2047.5f;
    // The 6581 waveform DAC (-1..1 in and out), read with linear interpolation; beyond the ends it extends the
    // end slope, so band-limiting overshoots pass through.
    static float dac_6581(float v) {
        const float* t = dac_table().v;
        const float x = (v + 1.f) * 2047.5f;
        const int i = std::clamp(int(std::floor(x)), 0, 4094);
        return t[i] + (t[i + 1] - t[i]) * (x - float(i));
    }
    struct Dac {
        float v[4096];
        Dac() {
            // Bit voltages of an R-2R ladder with 2R/R = 2.20 and no terminating resistor (reSID's 6581
            // model, build_dac_table), summed per code and scaled so 0 -> -1 and 0xFFF -> +1.
            constexpr int kBits = 12;
            const double r = 1.0, r2 = 2.20;
            double vbit[kBits];
            for (int set = 0; set < kBits; ++set) {
                double vn = 1.0, rn = -1.0;   // -1: infinite (no termination)
                int bit = 0;
                for (; bit < set; ++bit) rn = rn < 0.0 ? r + r2 : r + r2 * rn / (r2 + rn);
                if (rn < 0.0) rn = r2;
                else { rn = r2 * rn / (r2 + rn); vn = vn * rn / r2; }
                for (++bit; bit < kBits; ++bit) {
                    rn += r;
                    const double current = vn / rn;
                    rn = r2 * rn / (r2 + rn);
                    vn = rn * current;
                }
                vbit[set] = vn;
            }
            double top = 0.0;
            for (double b : vbit) top += b;
            for (int code = 0; code < 4096; ++code) {
                double out = 0.0;
                for (int b = 0; b < kBits; ++b) if (code >> b & 1) out += vbit[b];
                v[code] = float(2.0 * out / top - 1.0);
            }
        }
    };
    static const Dac& dac_table() {
        static const Dac shared;
        return shared;
    }
    // The 6581 cutoff in Hz for an 11-bit register value (reSID's measured f0 points, one chip).
    static float cutoff_6581(float reg) {
        static constexpr float kPoints[][2] = {
            {0, 220},     {128, 230},   {256, 250},   {384, 300},   {512, 420},   {640, 780},   {768, 1600},
            {832, 2300},  {896, 3200},  {960, 4300},  {992, 5000},  {1008, 5400}, {1016, 5700}, {1023, 6000},
            {1023.5f, 4600}, {1032, 4800}, {1056, 5300}, {1088, 6000}, {1120, 6600}, {1152, 7200}, {1280, 9500},
            {1408, 12000}, {1536, 14500}, {1664, 16000}, {1792, 17100}, {1920, 17700}, {2047, 18000}};
        constexpr int n = int(std::size(kPoints));
        int i = 1;
        while (i < n - 1 && reg > kPoints[i][0]) ++i;
        const float t = std::clamp((reg - kPoints[i - 1][0]) / (kPoints[i][0] - kPoints[i - 1][0]), 0.f, 1.f);
        return kPoints[i - 1][1] + (kPoints[i][1] - kPoints[i - 1][1]) * t;
    }

    static float triangle(float p) { return p < .5f ? 4.f * p - 1.f : 3.f - 4.f * p; }

    // A jump of `height` at `at` (0..1) of the way from the previous sample to this one.
    void step(float at, float height) {
        // Residual of a two-sample band-limited step, t measured from the jump in samples:
        // (t+1)²/2 for the sample before (t = −at), −(1−t)²/2 for the sample after (t = 1−at).
        at = std::clamp(at, 0.f, 1.f);
        blepPrev_ += height * .5f * (1.f - at) * (1.f - at);
        blepNow_ -= height * .5f * at * at;
    }
    // The pulse gate: opens (+open) when the phase crosses `low`, closes (+close) at the wrap.
    void edge(float p0, float dt, float low, bool wrapped, float wrapAt, float open, float close) {
        const float end = p0 + dt;
        if (p0 < low && end >= low) step((low - p0) / dt, open);
        if (wrapped) {
            step(wrapAt, close);
            if (low < end - 1.f) step((1.f + low - p0) / dt, open);   // a very thin gap: both in one sample
        }
    }

    void clock_lfsr() {
        const uint32_t bit = ((lfsr_ >> 22) ^ (lfsr_ >> 17)) & 1u;
        lfsr_ = ((lfsr_ << 1) | bit) & 0x7FFFFFu;
    }
    // The chip's noise output: eight register bits as one byte.
    float noise_out() const {
        const uint32_t r = lfsr_;
        const uint32_t byte = ((r >> 22) & 1u) << 7 | ((r >> 20) & 1u) << 6 | ((r >> 16) & 1u) << 5 |
                              ((r >> 13) & 1u) << 4 | ((r >> 11) & 1u) << 3 | ((r >> 7) & 1u) << 2 |
                              ((r >> 4) & 1u) << 1 | ((r >> 2) & 1u);
        return float(byte) / 127.5f - 1.f;
    }

    // The combined waves, as the chip plays them: selecting two waveforms ties their output bits together and the
    // stronger bits pull the weaker ones down, so the result is not the logical AND. reSIDfp's model of that
    // pull-down (libsidplayfp 2.16 WaveformCalculator.cpp, GPL-2.0-or-later, Leandro Nini and Antti Lankila;
    // see docs/licenses/THIRD-PARTY-NOTICES.md), with its parameters fitted to samplings of a 6581 R3 and an
    // 8580 R5 ("configAverage"). The input bit pattern: Saw+Tri the saw ANDed with itself shifted (the chip
    // turns the triangle's fold off when the saw is on), Pulse+Tri the triangle, Pulse+Saw the saw; the pulse
    // then gates it (open: the pattern, closed: zero).
    enum Combo { kComboST, kComboPT, kComboPS, kCombos };
    struct ComboConfig { int distance; float threshold, topbit, pulsestrength, distance1, distance2; };   // 0 exp, 1 lin, 2 quad
    static constexpr ComboConfig kComboConfig[2][kCombos] = {
        {{0, .877322257f, 1.11349654f, 0.f, 2.14537621f, 9.08618164f},          // 6581 R3 0486S
         {1, .941692829f, 1.f, 1.80072665f, .033124879f, .232303441f},
         {1, 1.66494179f, 1.03760982f, 5.62705326f, .291590303f, .283631504f}},
        {{0, .853578329f, 1.09615636f, 0.f, 1.8819375f, 6.80794907f},           // 8580 R5 1088
         {0, .929835618f, 1.f, 1.12836814f, 1.10453653f, 1.48065746f},
         {2, .911938608f, .996440411f, 1.2278074f, .000117214302f, .18948476f}},
    };
    static int pulldown(const ComboConfig& c, unsigned pattern) {
        float distance[25];
        distance[12] = 1.f;
        for (int i = 12; i > 0; --i) {
            const auto d = [&](float x) {
                return c.distance == 0 ? std::pow(x, -float(i)) : c.distance == 1 ? 1.f / (1.f + i * x) : 1.f / (1.f + i * i * x);
            };
            distance[12 - i] = d(c.distance1);
            distance[12 + i] = d(c.distance2);
        }
        float bit[12];
        for (int i = 0; i < 12; ++i) bit[i] = (pattern >> i & 1u) ? 1.f : 0.f;
        bit[11] *= c.topbit;
        int value = 0;
        for (int sb = 0; sb < 12; ++sb) {
            float avg = 0.f, n = 0.f;
            for (int cb = 0; cb < 12; ++cb) {
                if (cb == sb) continue;
                avg += (1.f - bit[cb]) * distance[sb - cb + 12];
                n += distance[sb - cb + 12];
            }
            const float bitValue = bit[sb] > 0.f ? 1.f - (avg - c.pulsestrength) / n : 0.f;
            if (bitValue > c.threshold) value |= 1 << sb;
        }
        return value;
    }
    // Band-limited tables of each combined wave per chip. Level l keeps the harmonics up to 512 >> l (l = 0 â€¦ 9) in
    // 2048 >> l points (at least 512), as 16-bit, read with linear interpolation: 86 KB in all. A gated wave's
    // jump at the wrap (where the pulse closes it anyway) is taken out of its table as a saw of height `jump` and
    // put back with the pulse edges' band-limited steps.
    static constexpr int kTableLevels = 10;
    static constexpr int kLevelSize[kTableLevels] = {2048, 1024, 512, 512, 512, 512, 512, 512, 512, 512};
    static constexpr int kLevelStart[kTableLevels + 1] = {0, 2049, 3074, 3587, 4100, 4613, 5126, 5639, 6152, 6665, 7178};
    static constexpr int kTableTotal = kLevelStart[kTableLevels];   // each level keeps one guard point
    static int level_size(int l) { return kLevelSize[l]; }
    static int level_start(int l) { return kLevelStart[l]; }
    struct Tables {
        int16_t data[2][kCombos][kTableTotal];
        float jump[2][kCombos], gain[2][kCombos];
        Tables() {
            constexpr int kN = 4096;
            static float wave[kN], cosTable[kN];
            static double sum[kTableTotal];
            for (int n = 0; n < kN; ++n) cosTable[n] = float(std::cos(6.283185307179586 * n / kN));
            for (int chip = 0; chip < 2; ++chip)
                for (int combo = 0; combo < kCombos; ++combo) {
                    double rmsNew = 0, rmsOld = 0, meanNew = 0, meanOld = 0;
                    for (unsigned n = 0; n < unsigned(kN); ++n) {
                        const unsigned tri = ((n & 0x800u) ? n ^ 0xFFFu : n) << 1 & 0xFFFu;
                        const unsigned pattern = combo == kComboST ? n & (n << 1) : combo == kComboPT ? tri : n;
                        wave[n] = float(pulldown(kComboConfig[chip][combo], pattern)) / 2047.5f - 1.f;
                        // The level the old AND wave had (gated half the cycle for the pulse ones), to keep each
                        // wave's loudness where kWaveGain set it.
                        const bool open = combo == kComboST || n >= 2048u;
                        const float now = open ? wave[n] : -1.f;
                        const float old = open ? float(combo == kComboST ? n & tri : pattern) / 2047.5f - 1.f : -1.f;
                        meanNew += now; rmsNew += double(now) * now; meanOld += old; rmsOld += double(old) * old;
                    }
                    meanNew /= kN; meanOld /= kN;
                    const double level = std::sqrt(rmsOld / kN - meanOld * meanOld) / std::sqrt(rmsNew / kN - meanNew * meanNew + 1e-12);
                    gain[chip][combo] = float(std::clamp(level, .5, 2.));
                    const float j = combo == kComboST ? 0.f : wave[kN - 1] - wave[0];
                    jump[chip][combo] = j;
                    for (int n = 0; n < kN; ++n) wave[n] -= j * (float(n) / kN - .5f);
                    std::fill(std::begin(sum), std::end(sum), 0.0);
                    for (int harmonic = 0; harmonic <= 512; ++harmonic) {
                        double re = 0, im = 0;
                        for (int n = 0; n < kN; ++n) {
                            const int index = (harmonic * n) % kN;
                            re += wave[n] * cosTable[index];
                            im += wave[n] * cosTable[(index + kN - kN / 4) % kN];
                        }
                        const double a = (harmonic ? 2.0 : 1.0) * re / kN, b = (harmonic ? 2.0 : 1.0) * im / kN;
                        for (int l = 0; l < kTableLevels && harmonic <= (512 >> l); ++l) {
                            const int size = level_size(l), stride = kN / size;
                            double* t = sum + level_start(l);
                            for (int n = 0; n < size; ++n) {
                                const int index = (harmonic * n * stride) % kN;
                                t[n] += a * cosTable[index] + b * cosTable[(index + kN - kN / 4) % kN];
                            }
                        }
                    }
                    for (int l = 0; l < kTableLevels; ++l) sum[level_start(l) + level_size(l)] = sum[level_start(l)];
                    for (int n = 0; n < kTableTotal; ++n)
                        data[chip][combo][n] = int16_t(std::lround(std::clamp(sum[n], -1.99, 1.99) * 16384.0));
                }
        }
    };
    static const Tables& tables() {
        static const Tables shared;
        return shared;
    }
    // The finest table whose highest harmonic stays below 0.45 of the rate at this pitch.
    static int tables_level(float hz) {
        const float allowed = kRate * .45f / std::max(hz, 1.f);
        int l = 0;
        while (l < kTableLevels - 1 && float(512 >> l) > allowed) ++l;
        return l;
    }
    // A combined wave at phase p (0..1), jump included: -1..1.
    static float read_table(int chip, int combo, int level, float p) {
        const int size = level_size(level);
        const int16_t* t = tables().data[chip][combo] + level_start(level);
        const float x = p * float(size);
        const int i = std::min(int(x), size - 1);
        const float v = (float(t[i]) + float(t[i + 1] - t[i]) * (x - float(i))) * (1.f / 16384.f);
        return v + tables().jump[chip][combo] * (p - .5f);
    }

    float phase_ = 0.f, modPhase_ = 0.f, carrier_ = 0.f;
    uint32_t lfsr_ = 0x7FFFF8u;
    float noiseValue_ = 0.f, pending_ = 0.f, blepPrev_ = 0.f, blepNow_ = 0.f;
    float lp_ = 0.f, bp_ = 0.f, dcIn_ = 0.f, dcOut_ = 0.f, pwmPhase_ = 0.f;
    int frameCount_ = 0, arpStep_ = 0, untilFrame_ = 0;
    Adsr adsr_{};
    float envLevel_ = 0.f, envStep_ = 0.f, envDelay_ = 0.f, counter_ = 0.f;
    bool envAttack_ = true, envReleasing_ = false;
};

}  // namespace studio
