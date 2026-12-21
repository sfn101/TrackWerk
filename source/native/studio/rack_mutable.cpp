#include "rack_mutable.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "rings/dsp/fx/reverb.h"
#include "warps/dsp/quadrature_oscillator.h"
#include "warps/dsp/quadrature_transform.h"
#include "warps/resources.h"

namespace fxrack {

struct MiReverb::State {
    uint16_t buffer[32768];
    rings::Reverb reverb;
};

MiReverb::MiReverb() : s_(new State) { clear(); }
MiReverb::~MiReverb() = default;

void MiReverb::clear() {
    // Rings' classes leave members unset until Init: zeroed first, as studio/rack.cpp does.
    std::memset(static_cast<void*>(s_.get()), 0, sizeof(State));
    s_->reverb.Init(s_->buffer);
    s_->reverb.set_amount(1.0f);   // the reverb alone: the rack does the dry / wet
    s_->reverb.set_input_gain(0.2f);   // Rings' own
}

void MiReverb::process(float* l, float* r, int n, float time, float lp, float diffusion) {
    s_->reverb.set_time(time);
    s_->reverb.set_lp(lp);
    s_->reverb.set_diffusion(diffusion);
    s_->reverb.Process(l, r, static_cast<size_t>(n));
}

struct MiRingShift::State {
    warps::QuadratureOscillator carrier[2];
    warps::QuadratureTransform hilbert[2];
    float ci[256], cq[256];
};

MiRingShift::MiRingShift() : s_(new State) { reset(48000.0f); }
MiRingShift::~MiRingShift() = default;

void MiRingShift::reset(float sampleRate) {
    std::memset(static_cast<void*>(s_.get()), 0, sizeof(State));
    for (int c = 0; c < 2; ++c) {
        s_->carrier[c].Init(sampleRate);
        s_->hilbert[c].Init(warps::lut_ap_poles, LUT_AP_POLES_SIZE);
    }
}

void MiRingShift::process(float* l, float* r, int n, int mode, float hzL, float hzR) {
    float* side[2] = {l, r};
    const float hz[2] = {hzL, hzR};
    for (int done = 0; done < n;) {
        const int k = std::min(n - done, 256);
        for (int c = 0; c < 2; ++c) {
            float* x = side[c] + done;
            s_->carrier[c].Render(0.0f, hz[c], s_->ci, s_->cq, static_cast<size_t>(k));   // shape 0: sine
            if (mode == 0) {
                for (int i = 0; i < k; ++i) x[i] *= s_->ci[i];
            } else {
                // Single sideband: the input's analytic pair times the carrier's, the upper side kept
                // (a negative carrier frequency turns it into the lower one), as Warps' shifter does.
                for (int i = 0; i < k; ++i) {
                    float in_i, in_q;
                    s_->hilbert[c].Process(x[i], &in_i, &in_q);
                    x[i] = s_->ci[i] * in_i - s_->cq[i] * in_q;
                }
            }
        }
        done += k;
    }
}

void warps_fold(float* x, int n, float gain) {
    // Warps' ALGORITHM_FOLD on one signal: the table spans +-2.25 * 1.02 (its two inputs and their product).
    const float kRange = (1.0f + 1.0f + 0.25f) * 1.02f, kScale = 2048.0f / kRange;
    for (int i = 0; i < n; ++i) {
        const float s = std::clamp(x[i] * gain, -kRange * 0.999f, kRange * 0.999f);
        x[i] = stmlib::Interpolate(warps::lut_bipolar_fold + 2048, s, kScale);
    }
}

}  // namespace fxrack
