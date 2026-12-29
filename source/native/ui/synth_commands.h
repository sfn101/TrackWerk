#pragma once
// What the synth commands (MCA-MCC, SLE, P01-P16) mean on one synth, RK1-RK4 on one instrument's rack and TK1-TK4 on a track's, in words, for the command list and the Studio.
#include <cstdint>
#include <string>

#include "effects/instrument-rack.h"
#include "studio/synth_params.h"

namespace pt::ui {

struct AppState;

// The synth a phrase or table row reaches.
struct SynthTarget {
    static constexpr int kUnknown = -1, kNotSynth = -2;
    int model = kUnknown;
    studio::SynthParams params = studio::default_synth_params();
    fxrack::Settings rack{};
    bool onTrack = false;             // whether the row's track is known (a table runs on any)
    fxrack::Settings trackRack{};
};
SynthTarget synth_target(const AppState& s);

bool        synth_has_command(int model, int fx);
bool        synth_command_slow(int model, int fx);
std::string synth_command_name(int model, int fx);   // "HARMONICS", "" when the synth has no such knob
std::string synth_command_name(const SynthTarget& t, int fx);   // also RK1's and TK1's "CHORUS DEPTH", "EMPTY" for an empty slot
int         synth_command_choices(int model, int fx);   // 0 = a plain 00-FF knob
std::string synth_command_value(const SynthTarget& t, int fx, int byte);   // "60 %", "Pulse"
std::string synth_caps(std::string s);   // "60%", "PULSE": as the command list writes them

}  // namespace pt::ui
