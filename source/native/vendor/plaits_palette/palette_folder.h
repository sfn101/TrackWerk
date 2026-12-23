// TrackWerk: a Plaits Palette engine as a folder synth (studio/folder_synth.h). GPL-3.0-or-later.
//
// A synth folder's synth.h describes its engine with a traits struct T and calls folder_info<T>(); its engine .cpp
// (built by palette.cmake) defines T::construct / start / render on a tw_palette::Host (palette_host.h). This
// header carries no Plaits code, so synth.h compiles beside the stock Plaits headers.
//
// Macros A, B, C are the module's HARMONICS, TIMBRE and MORPH. The knobs are what the module does elsewhere:
// Palette's fourth knob (TWIST), the strike's level (LEVEL), TRIG patched or not, the low-pass gate's DECAY and
// COLOUR, and OUT / AUX.
//
// T has: name, macro names[3], twist name, struck (decays on its own), strike (the Trigger knob's default),
// enveloped (no low-pass gate: Decay and Colour do nothing), presets (Preset[], at most 16), kHostBytes, and
// static void construct(void*), start(void*), render(void*, float* out, int frames, float hz, const Settings&).
#pragma once

#include <cmath>
#include <cstddef>
#include <new>

#include "palette_settings.h"
#include "studio/folder_synth.h"

namespace tw_palette {

enum Knob { kTwist, kAccent, kTrigger, kDecay, kColour, kAux, kCount };
inline constexpr int kShown = kTrigger;   // Twist and Accent on TrackWerk's screens; the rest are hidden knobs

// A preset: the three macros and every knob, as bytes 0..255 (Trigger: 0 Strike, 1 Free run).
struct Preset { const char* name; int macros[3]; int knobs[kCount]; };

// Twist's byte, with 128 exactly the engine's stock sound (ApplyMacro's neutral point).
inline float twist(int byte) { return byte <= 128 ? byte / 256.f : .5f + (byte - 128) / 254.f; }
inline int trigger_byte(bool strike) { return strike ? 64 : 192; }

template <typename T>
class Voice final : public studio::FolderVoice {
public:
    Voice() { T::construct(host_); }
    // The voice is reused for every note: start() clears what the last note left (palette_host.h Start).
    void start(float) override { T::start(host_); }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        Settings s;
        s.harmonics = a;
        s.timbre = b;
        s.morph = c;
        s.macro = twist(k[kTwist]);
        s.accent = k[kAccent] / 255.f;
        s.strike = k[kTrigger] < 128;
        s.decay = k[kDecay] / 255.f;
        s.colour = k[kColour] / 255.f;
        s.aux = k[kAux] / 255.f;
        T::render(host_, out, frames, hz, s);
    }

private:
    alignas(16) unsigned char host_[T::kHostBytes];
};

template <typename T>
const studio::FolderSynthInfo& folder_info() {
    static constexpr int kPresets = static_cast<int>(sizeof(T::presets) / sizeof(T::presets[0]));
    static_assert(kPresets >= 1 && kPresets <= 16, "1 to 16 presets");
    static_assert(sizeof(Voice<T>) <= studio::kFolderVoiceBytes && alignof(Voice<T>) <= 16, "the voice must fit");
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
    };
    static const char* const kTriggerNames[] = {"Strike", "Free run"};
    static Tables t{};   // filled in place: the controls and presets point into it
    static const bool filled = [] {
        const Preset& first = T::presets[0];
        t.controls[kTwist] = {T::twist, "Engine", "", first.knobs[kTwist]};
        t.controls[kAccent] = {"Accent", "Engine", "", first.knobs[kAccent]};
        t.controls[kTrigger] = {"Trigger", "Engine", "", trigger_byte(T::strike), 2, kTriggerNames};
        t.controls[kDecay] = {"LPG decay", "Low-pass gate", "", first.knobs[kDecay]};
        t.controls[kColour] = {"LPG colour", "Low-pass gate", "", first.knobs[kColour]};
        t.controls[kAux] = {"Out / Aux", "Output", "", first.knobs[kAux]};
        for (int p = 0; p < kPresets; ++p) {
            for (int k = 0; k < kCount; ++k) t.values[p][k] = T::presets[p].knobs[k];
            t.presets[p] = {T::presets[p].name, {T::presets[p].macros[0], T::presets[p].macros[1], T::presets[p].macros[2]}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        T::name, {T::macros[0], T::macros[1], T::macros[2]}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        T::struck, sizeof(Voice<T>), alignof(Voice<T>),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice<T>; },
    };
    return i;
}

}  // namespace tw_palette
