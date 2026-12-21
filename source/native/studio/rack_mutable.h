#pragma once
// The Mutable Instruments parts of the instrument effects rack (effects/instrument-rack.h), compiled in
// pt-mutable where the Mutable sources live: Rings' reverb, Warps' quadrature oscillator and Hilbert
// transform (ring modulation and the frequency shifter), and Warps' wavefolder table. The rest of the rack
// is in the engine library, which links this one.
// All three allocate only when made (off the audio thread); process never allocates or locks.
#include <memory>

namespace fxrack {

// Rings' reverb (Griesinger / Dattorro topology, built for 48 kHz), 64 KB of 16-bit delay memory.
class MiReverb {
public:
    MiReverb();
    ~MiReverb();
    void clear();
    // In place; out = the reverb only. time 0..1 (decay), lp 0..1 (1 = brightest), diffusion 0..1.
    void process(float* l, float* r, int n, float time, float lp, float diffusion);
private:
    struct State;
    std::unique_ptr<State> s_;
};

// Ring modulation (mode 0) or frequency shift (mode 1) of a stereo signal by a sine carrier per side.
// hz may be negative for the shifter (down). Warps' all-pass pairs were drawn for 96 kHz: at 48 kHz the
// 90-degree band ends near 10 kHz, so a shift smears above it.
class MiRingShift {
public:
    MiRingShift();
    ~MiRingShift();
    void reset(float sampleRate);
    void process(float* l, float* r, int n, int mode, float hzL, float hzR);
private:
    struct State;
    std::unique_ptr<State> s_;
};

// Warps' bipolar fold curve: x (any size) folded back into -1..1.
void warps_fold(float* x, int n, float gain);

}  // namespace fxrack
