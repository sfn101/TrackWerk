#pragma once
#include <array>
#include <string>
namespace studio {
// Synth-knob slots per instrument. Slots past a model's synth_param_count hold the knobs TrackWerk's
// screens don't show yet (synth_controls.h lists every one). Files store them in the same
// studioSynthParams array; a reader that keeps only the first 16 (upstream) just ignores the rest.
inline constexpr int kSynthParams = 48;
inline constexpr int kSynthParamsWrittenAlways = 16;   // the array's length in every file written before 48
using SynthParams = std::array<int, kSynthParams>;
// Big synths (D500, PICO D5, DX7; big_synth.h) keep the settings past the 48 slots in a byte array: each byte is
// value - min of its setting (0..254), kExtUnset = the sound's own. Other synths never have one.
inline constexpr int kSynthExtMax = 288;
inline constexpr unsigned char kExtUnset = 255;
inline SynthParams default_synth_params() { SynthParams p{};p.fill(-1);return p; }

// Signed octaves per second. Keep a small neutral band around the centre.
inline constexpr float octave_orbit_rate(float normalized) {
    const float direction = 2.f * normalized - 1.f;
    const float magnitude = direction < 0.f ? -direction : direction;
    return magnitude < .025f ? 0.f : direction * magnitude * 2.4f;
}
// -1 retains the authored preset value. Explicit values are normalized bytes.
int synth_param_count(int model);
const char* synth_param_name(int model,int index);
int synth_param_default(int model,int index);
int synth_param_adjust(int model,int index,int value,int direction,bool coarse);
// all: every param's value (the instrument's SynthParams), for names that hang on another control (a bank's programs).
std::string synth_param_value(int model,int index,int value,const int* all=nullptr);
}
