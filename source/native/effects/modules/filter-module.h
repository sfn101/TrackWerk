#pragma once
#include <cmath>
#include "../glide.h"
#include "../primitives/daisysp/moogladder.h"
#include "../primitives/daisysp/svf.h"
#include "../primitives/k35-filter.h"

// A voice's resonant filter. Types: 0 off, 1 LP, 2 HP, 3 BP, 4 notch, 5 peak, all taps of DaisySP's
// state-variable filter (all outputs at once); 6 K35 (sst-filters' Korg 35) and 7 LD (DaisySP's Moog
// ladder), from PocketTracker fcf75ba3. Cutoff 0-255 → 20 Hz–20 kHz exponential, resonance 0-255 →
// 0..1, drive 0-255 → SetDrive 0..10 (the state-variable filter only). `setParams` once per block when
// one changes.
// ⚠️ The state-variable path is the one every older song plays: K35 and LD sit beside it, never in it.
struct FilterModule {
    static constexpr int TYPE_K35 = 6, TYPE_LADDER = 7;
    static constexpr bool is_extra(int t) { return t == TYPE_K35 || t == TYPE_LADDER; }

    // The glide rule (glide.h): `fresh` until the note's first sample.
    int   type       = 0;
    int   drive      = 150;
    float sampleRate = 44100.0f;
    daisysp::Svf svfL;   // mono or left channel
    daisysp::Svf svfR;   // right channel (SF stereo only)

    // The block's start and end coefficients, interpolated per sample.
    float prevFreqL  = 0.25f, prevDampL  = 0.0f;
    float targetFreqL = 0.25f, targetDampL = 0.0f;
    float prevFreqR  = 0.25f, prevDampR  = 0.0f;
    float targetFreqR = 0.25f, targetDampR = 0.0f;

    bool  fresh = true;
    // The coefficients the last sample used, and a glide away from them: their share, 1 to 0.
    float lastFreqL = 0.25f, lastDampL = 0.0f, lastFreqR = 0.25f, lastDampR = 0.0f;
    float fromFreqL = 0.25f, fromDampL = 0.0f, fromFreqR = 0.25f, fromDampR = 0.0f;
    Ramp  glide;
    // A type change crossfades from the old type's output (0 = the dry input) to the new one's.
    int   prevType = 0;
    Ramp  typeFade;

    // K35 and LD: their own state, and the block's start and end coefficients, interpolated per sample.
    K35Filter           k35L, k35R;
    daisysp::MoogLadder ladL, ladR;
    K35Filter::Coeffs           k35Prev, k35Target;
    daisysp::MoogLadder::Coeffs ladPrev, ladTarget, ladNow;

    void reset() {
        type = 0;
        fresh = true;
        glide = typeFade = Ramp{};
        svfL.Init(sampleRate);
        svfR.Init(sampleRate);
        prevFreqL = targetFreqL = svfL.GetFreq();
        prevDampL = targetDampL = svfL.GetDamp();
        prevFreqR = targetFreqR = svfR.GetFreq();
        prevDampR = targetDampR = svfR.GetDamp();
        initExtra(sampleRate);
    }

    // Call before setParams each block.
    void snapshotCoeffs() {
        prevFreqL = targetFreqL; prevDampL = targetDampL;
        prevFreqR = targetFreqR; prevDampR = targetDampR;
        k35Prev = k35Target;
        ladPrev = ladTarget;
    }

    void setParams(int filterType, int cutoff, int resonance, int filterDrive, float sr) {
        const int oldType = type;
        type  = filterType;
        drive = filterDrive;
        if (sr != sampleRate) {
            sampleRate = sr;
            svfL.Init(sr);
            svfR.Init(sr);
            initExtra(sr);
        } else if (!fresh && (oldType == 0 || is_extra(oldType)) && filterType != 0 && !is_extra(filterType)) {
            // Switched on mid-note: its integrators hold whatever they held when it was last on.
            svfL.Init(sr);
            svfR.Init(sr);
        }
        if (!fresh && is_extra(filterType) && filterType != oldType) {   // likewise K35 and LD
            if (filterType == TYPE_K35) { k35L.reset(); k35R.reset(); }
            else                        { ladL.Init(sr); ladR.Init(sr); }
        }
        float hz  = 20.0f * powf(1000.0f, cutoff / 255.0f);
        hz = fminf(hz, sr * 0.45f);
        float res = resonance / 255.0f;
        float drv = filterDrive / 25.5f;
        svfL.SetFreq(hz);  svfL.SetRes(res);  svfL.SetDrive(drv);
        svfR.SetFreq(hz);  svfR.SetRes(res);  svfR.SetDrive(drv);
        const float newFreqL = svfL.GetFreq(), newDampL = svfL.GetDamp();
        const float newFreqR = svfR.GetFreq(), newDampR = svfR.GetDamp();
        if (!fresh && oldType != 0 && filterType != 0 &&
            (newFreqL != targetFreqL || newDampL != targetDampL)) {
            fromFreqL = lastFreqL; fromDampL = lastDampL;
            fromFreqR = lastFreqR; fromDampR = lastDampR;
            glide.start(1.0f, 0.0f, GLIDE_SAMPLES);
        }
        targetFreqL = newFreqL; targetDampL = newDampL;
        targetFreqR = newFreqR; targetDampR = newDampR;
        if (oldType == 0 && filterType != 0) {   // nothing to glide from: start where it is set
            prevFreqL = lastFreqL = targetFreqL; prevDampL = lastDampL = targetDampL;
            prevFreqR = lastFreqR = targetFreqR; prevDampR = lastDampR = targetDampR;
        }
        if (filterType == TYPE_K35) {
            k35Target = K35Filter::coeffs(hz, res, sr);
            if (oldType != TYPE_K35) k35Prev = k35Target;
        } else if (filterType == TYPE_LADDER) {
            ladTarget = ladL.MakeCoeffs(hz, res);
            if (oldType != TYPE_LADDER) ladPrev = ladTarget;
        }
        if (!fresh && oldType != filterType) {
            prevType = oldType;
            typeFade.start(1.0f, 0.0f, GLIDE_SAMPLES);
        }
    }

    // Per sample, before process*: blends the coefficients without recomputing them.
    inline void setInterpolatedCoeffs(float t) {
        if (!enabled() && !typeFade.moving()) return;
        float fL = prevFreqL + (targetFreqL - prevFreqL) * t, dL = prevDampL + (targetDampL - prevDampL) * t;
        float fR = prevFreqR + (targetFreqR - prevFreqR) * t, dR = prevDampR + (targetDampR - prevDampR) * t;
        if (glide.moving()) {
            const float k = glide.next();
            fL = fromFreqL * k + fL * (1.0f - k); dL = fromDampL * k + dL * (1.0f - k);
            fR = fromFreqR * k + fR * (1.0f - k); dR = fromDampR * k + dR * (1.0f - k);
        }
        lastFreqL = fL; lastDampL = dL; lastFreqR = fR; lastDampR = dR;
        svfL.SetCoeffs(fL, dL);
        svfR.SetCoeffs(fR, dR);
        if (uses(TYPE_K35)) {
            const K35Filter::Coeffs k{k35Prev.G + (k35Target.G - k35Prev.G) * t,
                                      k35Prev.k + (k35Target.k - k35Prev.k) * t,
                                      k35Prev.alpha + (k35Target.alpha - k35Prev.alpha) * t};
            k35L.c = k35R.c = k;
        }
        if (uses(TYPE_LADDER)) {
            ladNow.tune = ladPrev.tune + (ladTarget.tune - ladPrev.tune) * t;
            ladNow.res4 = ladPrev.res4 + (ladTarget.res4 - ladPrev.res4) * t;
        }
    }

    bool enabled() const { return type != 0; }

    static inline float tap(daisysp::Svf& s, int t, float in, float extraOut) {
        switch (t) {
            case 1: return s.Low();
            case 2: return s.High();
            case 3: return s.Band();
            case 4: return s.Notch();
            case 5: return s.Peak();
            case TYPE_K35: case TYPE_LADDER: return extraOut;
            default: return in;
        }
    }

    inline float processMono(float in) {
        fresh = false;
        if (!enabled() && !typeFade.moving()) return in;
        const bool fading = typeFade.moving();
        if (runsSvf(fading)) svfL.Process(in);
        const float y = runExtra(type, k35L, ladL, in);
        float out = tap(svfL, type, in, y);
        if (fading) {
            const float k = typeFade.next();
            const float yp = prevType == type ? y : runExtra(prevType, k35L, ladL, in);
            out = tap(svfL, prevType, in, yp) * k + out * (1.0f - k);
        }
        return out;
    }

    inline void processStereo(float& L, float& R) {
        fresh = false;
        if (!enabled() && !typeFade.moving()) return;
        const bool fading = typeFade.moving();
        if (runsSvf(fading)) {
            svfL.Process(L);
            svfR.Process(R);
        }
        const float yL = runExtra(type, k35L, ladL, L), yR = runExtra(type, k35R, ladR, R);
        float outL = tap(svfL, type, L, yL), outR = tap(svfR, type, R, yR);
        if (fading) {
            const float k = typeFade.next();
            const float pL = prevType == type ? yL : runExtra(prevType, k35L, ladL, L);
            const float pR = prevType == type ? yR : runExtra(prevType, k35R, ladR, R);
            outL = tap(svfL, prevType, L, pL) * k + outL * (1.0f - k);
            outR = tap(svfR, prevType, R, pR) * k + outR * (1.0f - k);
        }
        L = outL;
        R = outR;
    }

private:
    // The ladder's stages saturate near ±1/THERMAL: a ±1 signal is scaled into that range and back.
    static constexpr float LADDER_SCALE = 30000.0f;

    bool uses(int t) const { return type == t || (prevType == t && typeFade.moving()); }

    // The state-variable filter runs unless only K35 or LD is heard (OFF counts as it, so an older song
    // fading to or from OFF reads it exactly as before).
    bool runsSvf(bool fading) const { return !is_extra(type) || (fading && !is_extra(prevType)); }

    inline float runExtra(int t, K35Filter& k35, daisysp::MoogLadder& lad, float in) const {
        if (t == TYPE_K35)    return k35.process(in);
        if (t == TYPE_LADDER) return lad.Process(in * LADDER_SCALE, ladNow) * (1.0f / LADDER_SCALE);
        return in;
    }

    void initExtra(float sr) {
        k35L.reset(); k35R.reset();
        ladL.Init(sr); ladR.Init(sr);
    }
};
