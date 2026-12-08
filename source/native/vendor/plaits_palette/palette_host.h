// TrackWerk: plays one Plaits Palette engine as one note, as Plaits' voice (plaits/dsp/voice.cc) does: the trigger,
// the low-pass gate (stock Plaits' LPGEnvelope and LowPassGate), the output gain or limiter. GPL-3.0-or-later.
//
// Palette's engines are built on stock Plaits (vendor/mutable/plaits): this header adds, without changing any stock
// file, the little Palette added to Plaits' engine interface that these engines use: a fourth knob and three more
// fields in EngineParameters (PaletteParameters), a base class whose Render takes them (PaletteEngine), two helper
// functions and the build switches. A Palette engine's own engine.cpp includes this first, then compiles the engine
// with `Engine` and `EngineParameters` defined to the two Palette names (palette_engine_begin.h / _end.h).
// Mono, 48 kHz, blocks of kBlockSize (12) samples. The engine's stereo mode (stereo) is left off.
#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "plaits/dsp/dsp.h"
#include "plaits/dsp/engine/engine.h"
#include "plaits/dsp/envelope.h"
#include "plaits/dsp/fx/low_pass_gate.h"
#include "stmlib/dsp/limiter.h"
#include "stmlib/dsp/units.h"
#include "stmlib/utils/random.h"

#include "palette_settings.h"

// Palette's build switches, as its desktop host builds the engines: no audio-rate FM, no sync input, the stereo
// paths compiled in (and left off at run time).
#define PLAITS_BUILD_EXTENDED_TZFM 0
#define PLAITS_BUILD_LINEAR_TZFM 0
#define PLAITS_BUILD_FAST_FM 0
#define PLAITS_BUILD_FREQUENCY_OFFSET_FM 0
#define PLAITS_BUILD_ENABLE_SYNC_INPUT 0
#define PLAITS_STEREO_CLAP 1
#define PLAITS_STEREO_ANALOG_PERCUSSION 1
#define PLAITS_STEREO_UNDERTOW 1
#define PLAITS_STEREO_SCANNED 1
#define PLAITS_STEREO_PHASE_FLOCK 1

#include "plaits/dsp/extended_tzfm.h"   // Palette's phase helpers (TzfmWrap), which its engine.h includes

namespace plaits {

// Palette's EngineParameters: stock Plaits' six fields, then what Palette added that these engines read.
struct PaletteParameters : EngineParameters {
    float macro = .5f;                        // the fourth knob (TWIST)
    bool stereo = false;                      // OUT / AUX as left / right
    bool aux_discarded = false;               // AUX unused: an engine may skip work that only feeds it
    const float* frequency_offset = nullptr;  // audio-rate FM, per sample; off (Palette builds it out without FM)
};

// Palette's Engine: stock Plaits' Engine (Init, Reset, LoadUserData, post_processing_settings), with Render taking
// PaletteParameters. Stock's own Render is closed off: a Palette engine is only ever called through the host.
class PaletteEngine : public Engine {
public:
    void Render(const EngineParameters&, float*, float*, size_t, bool*) final { }
    virtual void Render(const PaletteParameters& parameters, float* out, float* aux, size_t size,
                        bool* already_enveloped) = 0;
};

// From Palette's engine.h (Lyle Mills, MIT): a fourth macro around an engine's stock value (exactly neutral at
// the midpoint), and equal-power pan gains (0 left, 0.5 centre, 1 right).
inline float ApplyMacro(float stock_value, float minimum_value, float maximum_value, float macro) {
    const float amount = macro * 2.0f;
    return macro < 0.5f ? minimum_value + (stock_value - minimum_value) * amount
                        : stock_value + (maximum_value - stock_value) * (amount - 1.0f);
}
inline void StereoPanGains(float position, float* left, float* right) {
    CONSTRAIN(position, 0.0f, 1.0f);
    *left = stmlib::Sqrt(1.0f - position);
    *right = stmlib::Sqrt(position);
}

// Each voice its own noise. The Palette engines call Random::GetFloat() from inside namespace plaits (with `using
// namespace stmlib`), so this class hides stmlib's one global generator for them: the same generator (stmlib's
// LCG), its state in the Host that is rendering, seeded at every note, so a struck note sounds the same whatever
// played before it, as a fresh voice would. Stock Plaits' own files never see it.
class Random {
public:
    static inline uint32_t GetWord() { return *state_ = *state_ * 1664525u + 1013904223u; }
    static inline int16_t GetSample() { return static_cast<int16_t>(GetWord() >> 16); }
    static inline float GetFloat() { return static_cast<float>(GetWord()) / 4294967296.0f; }
    static inline thread_local uint32_t* state_ = nullptr;   // the rendering Host's, set around Render()
};

}  // namespace plaits

namespace tw_palette {

template <typename E>
class Host {
public:
    // out_gain, aux_gain: the engine's post-processing gains in Palette's registry (negative: limiter at that
    // gain). enveloped: the engine envelopes itself, so the low-pass gate never runs (already_enveloped).
    Host(float out_gain, float aux_gain, bool enveloped) : out_gain_(out_gain), aux_gain_(aux_gain), enveloped_(enveloped) {
        engine_.Init(nullptr);   // none of these engines asks for buffer memory
        Start();
    }

    // A new note: everything the last note left is cleared, as a fresh voice.
    void Start() {
        engine_.Reset();
        envelope_.Init();
        lpg_[0].Init();
        lpg_[1].Init();
        limiter_[0].Init();
        limiter_[1].Init();
        edge_ = true;
        rng_ = 0x21;                 // stmlib's own first state
        pos_ = plaits::kBlockSize;   // the first render makes a block
        hz_ = -1.f;
    }

    void Render(float* out, int frames, float hz, const Settings& s) {
        while (frames > 0) {
            if (pos_ == plaits::kBlockSize) { Block(hz, s); pos_ = 0; }
            int n = static_cast<int>(plaits::kBlockSize - pos_);
            if (n > frames) n = frames;
            for (int i = 0; i < n; ++i) out[i] = block_[pos_ + i];
            pos_ += n;
            out += n;
            frames -= n;
        }
    }

private:
    void Block(float hz, const Settings& s) {
        using namespace plaits;
        const size_t size = kBlockSize;
        if (hz != hz_) {   // the note whose NoteToFrequency() is hz at 48 kHz
            hz_ = hz;
            const double f = (hz < 1.f ? 1.0 : static_cast<double>(hz)) / kSampleRate;
            // NoteToFrequency's table steps in 1/256 semitone and truncates: half a step up makes it round, so a
            // note is at most 0.2 cent off (stock Plaits' a0 is the module's 47872 Hz, so notes fall between steps).
            note_ = static_cast<float>(9.0 + 12.0 * std::log2(f / (a0 * .25)) + .5 / 256.0);
        }
        PaletteParameters p;
        p.note = note_;
        p.harmonics = s.harmonics;
        p.timbre = s.timbre;
        p.morph = s.morph;
        p.macro = s.macro;
        p.accent = s.accent;
        p.aux_discarded = s.aux <= 0.f;   // OUT is the same either way
        const bool edge = edge_ && s.strike;
        edge_ = false;
        p.trigger = !s.strike ? TRIGGER_UNPATCHED : edge ? (TRIGGER_RISING_EDGE | TRIGGER_HIGH) : TRIGGER_LOW;

        bool enveloped = enveloped_;
        plaits::Random::state_ = &rng_;
        engine_.Render(p, buf_[0], buf_[1], size, &enveloped);
        plaits::Random::state_ = nullptr;

        // The low-pass gate: TRIG patched, LEVEL unpatched, so the trigger pings it (voice.cc's ProcessPing).
        const bool lpg = !enveloped && s.strike;
        if (lpg) {
            if (edge) envelope_.Trigger();
            const float short_decay = (200.f * kBlockSize) / kSampleRate * stmlib::SemitonesToRatio(-96.f * s.decay);
            const float decay_tail = (20.f * kBlockSize) / kSampleRate *
                stmlib::SemitonesToRatio(-72.f * s.decay + 12.f * s.colour) - short_decay;
            const float attack = NoteToFrequency(p.note) * static_cast<float>(kBlockSize) * 2.f;
            envelope_.ProcessPing(attack, short_decay, decay_tail, s.colour);
        }
        const float gains[2] = {out_gain_, aux_gain_};
        for (int c = 0; c < 2; ++c) {
            if (c == 1 && p.aux_discarded) break;
            float* x = buf_[c];
            if (gains[c] < 0.f) limiter_[c].Process(-gains[c], x, size);
            const float post = gains[c] < 0.f ? 1.f : gains[c];
            if (lpg) {
                lpg_[c].Process(post * envelope_.gain(), envelope_.frequency(), envelope_.hf_bleed(), x, size);
            } else {
                for (size_t i = 0; i < size; ++i) x[i] *= post;
            }
        }
        for (size_t i = 0; i < size; ++i) {
            float v = p.aux_discarded ? buf_[0][i] : buf_[0][i] + (buf_[1][i] - buf_[0][i]) * s.aux;
            block_[i] = v < -1.f ? -1.f : v > 1.f ? 1.f : v;   // the module's 16-bit DAC clips here
        }
    }

    E engine_;
    plaits::LPGEnvelope envelope_;
    plaits::LowPassGate lpg_[2];
    stmlib::Limiter limiter_[2];
    float buf_[2][plaits::kMaxBlockSize];
    float block_[plaits::kMaxBlockSize];
    float out_gain_, aux_gain_;
    bool enveloped_;
    bool edge_ = true;
    uint32_t rng_ = 0x21;
    size_t pos_ = 0;
    float hz_ = -1.f, note_ = 60.f;
};

}  // namespace tw_palette
