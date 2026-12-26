#pragma once
// Loudness after ITU-R BS.1770-4 / EBU R128: short-term and integrated LUFS and 4x true peak.
// Fixed state, no allocation: the audio thread runs it on every sample (specs/loudness-meter.md).

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace songcore {

inline constexpr float kNoLoudness = -200.0f;   // nothing measured (silence, or not yet 400 ms)

struct LoudnessReading {
    float shortTerm  = kNoLoudness;   // LUFS, the last 3 s
    float integrated = kNoLoudness;   // LUFS, gated, since reset()
    float truePeak   = kNoLoudness;   // dBTP, held since reset()
};

class LoudnessMeter {
public:
    // `rate` > 0. Clears everything.
    void reset(double rate) {
        *this = LoudnessMeter();
        rate_ = rate;
        const double pi = 3.14159265358979323846;
        double K = std::tan(pi * 1681.974450955533 / rate), Q = 0.7071752369554196;
        const double Vh = std::pow(10.0, 3.999843853973347 / 20.0), Vb = std::pow(Vh, 0.4996667741545416);
        double a0 = 1.0 + K / Q + K * K;
        shelf_ = {(Vh + Vb * K / Q + K * K) / a0, 2.0 * (K * K - Vh) / a0, (Vh - Vb * K / Q + K * K) / a0,
                  2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0};
        K = std::tan(pi * 38.13547087602444 / rate), Q = 0.5003270373238773;
        a0 = 1.0 + K / Q + K * K;
        high_ = {1.0, -2.0, 1.0, 2.0 * (K * K - 1.0) / a0, (1.0 - K / Q + K * K) / a0};
        step_ = std::max(1, int(rate / 10.0 + 0.5));
    }

    double rate() const { return rate_; }

    // Interleaved frames; the first two channels count. True when a 100 ms step ended (reading() moved).
    bool process(const float* in, int frames, int channels) {
        bool moved = false;
        const int ch = std::min(channels, 2);
        for (int i = 0; i < frames; ++i) {
            for (int c = 0; c < ch; ++c) {
                const float x = in[i * channels + c];
                const double y = high_.run(shelf_.run(x, state_[c][0]), state_[c][1]);
                sum_ += y * y;
                true_peak(x, c);
            }
            pos_ = (pos_ + 1) % TAPS;
            if (++filled_ < step_) continue;
            end_step();
            moved = true;
        }
        return moved;
    }

    LoudnessReading reading() const {
        LoudnessReading r;
        r.shortTerm  = short_;
        r.integrated = integrated_;
        if (peak_ > 0.0f) r.truePeak = 20.0f * std::log10(peak_);
        return r;
    }

private:
    struct Biquad {
        double b0, b1, b2, a1, a2;
        double run(double x, double* z) const {
            const double y = b0 * x + z[0];
            z[0] = b1 * x - a1 * y + z[1];
            z[1] = b2 * x - a2 * y;
            return y;
        }
    };
    static constexpr int TAPS = 12, STEPS = 30, BINS = 800;   // 3 s of 100 ms steps; -70..+10 LUFS by 0.1

    static float lufs(double energy) { return energy > 0.0 ? float(-0.691 + 10.0 * std::log10(energy)) : kNoLoudness; }

    // BS.1770-4 annex 2's 48-tap interpolator; phases 2 and 3 are 1 and 0 reversed.
    void true_peak(float x, int c) {
        static constexpr float H[2][TAPS] = {
            {0.0017089843750f, 0.0109863281250f, -0.0196533203125f, 0.0332031250000f, -0.0594482421875f, 0.1373291015625f,
             0.9721679687500f, -0.1022949218750f, 0.0476074218750f, -0.0266113281250f, 0.0148925781250f, -0.0083007812500f},
            {-0.0291748046875f, 0.0292968750000f, -0.0517578125000f, 0.0891113281250f, -0.1665039062500f, 0.4650878906250f,
             0.7797851562500f, -0.2003173828125f, 0.1015625000000f, -0.0582275390625f, 0.0330810546875f, -0.0189208984375f}};
        float* h = hist_[c];
        h[pos_] = h[pos_ + TAPS] = x;
        const float* newest = h + pos_ + TAPS;
        float y[4] = {};
        for (int k = 0; k < TAPS; ++k) {
            y[0] += H[0][k] * newest[-k];
            y[1] += H[1][k] * newest[-k];
            y[2] += H[1][TAPS - 1 - k] * newest[-k];
            y[3] += H[0][TAPS - 1 - k] * newest[-k];
        }
        peak_ = std::max(peak_, std::fabs(x));
        for (const float v : y) peak_ = std::max(peak_, std::fabs(v));
    }

    void end_step() {
        steps_[at_] = sum_ / step_;
        at_ = (at_ + 1) % STEPS;
        count_ = std::min(count_ + 1, STEPS);
        sum_ = 0.0;
        filled_ = 0;
        if (count_ < 4) return;
        const auto mean = [this](int n) {
            double s = 0.0;
            for (int k = 1; k <= n; ++k) s += steps_[(at_ - k + STEPS) % STEPS];
            return s / n;
        };
        short_ = lufs(mean(count_));   // until 3 s have passed, what there is
        // The 400 ms block ending here (75 % overlap), past the absolute gate of -70 LUFS.
        const double block = mean(4);
        const float l = lufs(block);
        if (!(l >= -70.0f)) return;
        const int bin = std::min(BINS - 1, int((l + 70.0f) * 10.0f));
        ++counts_[bin];
        energies_[bin] += block;
        double total = 0.0;
        uint64_t n = 0;
        for (int i = 0; i < BINS; ++i) total += energies_[i], n += counts_[i];
        // The relative gate, 10 LU under that mean; the histogram's 0.1 LU is its resolution.
        const int gate = std::max(0, int((lufs(total / double(n)) - 10.0f + 70.0f) * 10.0f));
        total = 0.0, n = 0;
        for (int i = gate; i < BINS; ++i) total += energies_[i], n += counts_[i];
        integrated_ = n ? lufs(total / double(n)) : kNoLoudness;
    }

    double rate_ = 0.0, sum_ = 0.0, steps_[STEPS] = {}, state_[2][2][2] = {}, energies_[BINS] = {};
    uint32_t counts_[BINS] = {};
    Biquad shelf_ = {}, high_ = {};
    float hist_[2][2 * TAPS] = {};
    float peak_ = 0.0f, short_ = kNoLoudness, integrated_ = kNoLoudness;
    int step_ = 4800, filled_ = 0, at_ = 0, count_ = 0, pos_ = 0;
};

}  // namespace songcore
