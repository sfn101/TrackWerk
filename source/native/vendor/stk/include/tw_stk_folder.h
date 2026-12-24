// TrackWerk (GPL-3.0-or-later): what every STK folder synth shares (studio/folder_synth.h): the knob and preset
// tables built in place, and a voice that sets STK up, watches the knobs and macros, follows the pitch and restarts
// at every note. A synth folder gives a traits struct and its voice; it never depends on another synth folder.
#ifndef TW_STK_FOLDER_H
#define TW_STK_FOLDER_H
#include <cmath>
#include <cstdint>
#include <new>
#include <type_traits>
#include "studio/folder_synth.h"
#include "studio/synth_params.h"
#include "tw_stk.h"

namespace tw_stk {

inline constexpr int kMaxKnobs = 24;

struct Knob {
    const char* name;
    const char* group;
    const char* unit;
    int def;                              // 0..255; for a choice knob, the choice number
    int choices = 0;                      // 0: continuous; N: N named choices
    const char* const* names = nullptr;
};
// A preset: its macros (0..255, 128 = centre) and every knob (a byte, or a choice number for a choice knob;
// -1: the knob's default).
struct Preset { const char* name; int macros[3]; int v[kMaxKnobs]; };

inline double clamp01(double v) { return v < 0.0 ? 0.0 : v > 1.0 ? 1.0 : v; }
inline double unit(int byte) { return clamp01(byte / 255.0); }
// A knob moved by its macro: the macro's centre leaves the knob as stored, its ends move it by half the range.
inline double mix(int byte, int macro) { return clamp01(byte / 255.0 + (macro - 128) / 255.0); }
inline int choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }
inline int choice_byte(int c, int n) { return (c * 256 + 128) / n; }
// 0..1 to lo..hi on a log scale.
inline double expo(double v, double lo, double hi) { return lo * std::pow(hi / lo, v); }

// The voice: D gives
//   static constexpr int kCount;  static constexpr double kLow, kHigh (Hz, the pitch range it plays); float gain;
//   void apply(const int* k, const int* m)   knobs (bytes) and macros (bytes): push what changed to STK
//   void restart(double hz)                  a new note: clear every state left from the last one, then play
//   void pitch(double hz)                    the pitch moved during the note
//   stk::StkFloat tick()                     one sample
template <class D>
class Voice : public studio::FolderVoice {
public:
    Voice() { for (int& v : last_) v = -1; }
    void start(float) override { strike_ = true; ++notes_; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        D& d = static_cast<D&>(*this);
        double f = hz;
        if (!(f >= D::kLow)) f = D::kLow;   // also NaN
        if (f > D::kHigh) f = D::kHigh;
        const int m[3] = {byte(a), byte(b), byte(c)};
        bool changed = strike_;
        for (int i = 0; i < D::kCount && !changed; ++i) changed = controls[i] != last_[i];
        for (int i = 0; i < 3 && !changed; ++i) changed = m[i] != last_[D::kCount + i];
        if (changed) {
            for (int i = 0; i < D::kCount; ++i) last_[i] = controls[i];
            for (int i = 0; i < 3; ++i) last_[D::kCount + i] = m[i];
            d.apply(controls, m);
        }
        if (strike_) {
            strike_ = false;
            hz_ = f;
            d.restart(f);
        } else if (f != hz_) {
            hz_ = f;
            d.pitch(f);
        }
        const float g = d.gain;
        for (int i = 0; i < frames; ++i) out[i] = static_cast<float>(d.tick()) * g;
    }

protected:
    // This note's noise seed: differs note by note (the voice's own note count, hashed), the same in every render,
    // never 0. A synth that uses it sets kVariesPerNote.
    unsigned seed() const {
        uint32_t x = notes_ * 2654435761u + 0x9E3779B9u;
        x ^= x >> 16;
        x *= 0x85EBCA6Bu;
        x ^= x >> 13;
        return x ? x : 1u;
    }
    Init init_;   // first: STK at 48 kHz before any STK member is made
    double hz_ = 0.0;
    bool strike_ = true;
    uint32_t notes_ = 0;

private:
    static int byte(float v) { return static_cast<int>(std::lround(clamp01(v) * 255.0)); }
    int last_[kMaxKnobs + 3];
};

// Optional trait kVariesPerNote: its noise is seeded per note (seed()); false when a synth doesn't give it.
template <class S, class = void> struct varies_per_note : std::false_type {};
template <class S> struct varies_per_note<S, std::void_t<decltype(S::kVariesPerNote)>> : std::bool_constant<S::kVariesPerNote> {};

// The synth's info, its tables built in place. S gives: kName, kMacros[3], kKnobs[], kCount, kShown, kPresets[],
// kPresetCount, kStruck, and the voice type S::V; optionally kVariesPerNote.
template <class S>
const studio::FolderSynthInfo& folder_info() {
    static_assert(S::kCount <= kMaxKnobs && S::kCount <= studio::kSynthParams, "too many knobs");
    static_assert(S::kPresetCount >= 1 && S::kPresetCount <= studio::kMaxVariations, "a sound at least");
    static_assert(sizeof(typename S::V) <= studio::kFolderVoiceBytes && alignof(typename S::V) <= 16, "the voice must fit");
    struct Tables {
        studio::FolderControl controls[S::kCount];
        int values[S::kPresetCount][S::kCount];
        studio::FolderPreset presets[S::kPresetCount];
    };
    static Tables t{};
    static const bool filled = [] {
        const auto value = [](int k, int v) {
            const Knob& n = S::kKnobs[k];
            if (v < 0) v = n.def;
            return n.choices ? choice_byte(v, n.choices) : (v > 255 ? 255 : v);
        };
        for (int k = 0; k < S::kCount; ++k) {
            const Knob& n = S::kKnobs[k];
            t.controls[k] = {n.name, n.group, n.unit, value(k, -1), n.choices, n.names};
        }
        for (int p = 0; p < S::kPresetCount; ++p) {
            for (int k = 0; k < S::kCount; ++k) t.values[p][k] = value(k, S::kPresets[p].v[k]);
            const auto& m = S::kPresets[p].macros;
            t.presets[p] = {S::kPresets[p].name, {m[0], m[1], m[2]}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        S::kName, {S::kMacros[0], S::kMacros[1], S::kMacros[2]}, 3, t.controls, S::kCount, S::kShown, t.presets,
        S::kPresetCount, S::kStruck, sizeof(typename S::V), alignof(typename S::V),
        [](void* memory) -> studio::FolderVoice* { return new (memory) typename S::V; },
        {0, 0, 0}, false, varies_per_note<S>::value,
    };
    return i;
}

}  // namespace tw_stk

#endif
