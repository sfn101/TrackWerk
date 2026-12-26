#pragma once
// What the synth commands (MCA-MCC, SLE, P01-P16) mean on one synth, in words, for the command list and the Studio.
#include <cstdint>
#include <string>

#include "studio/synth_params.h"

namespace pt::ui {

struct AppState;

// The synth a phrase or table row reaches.
struct SynthTarget {
    static constexpr int kUnknown = -1, kNotSynth = -2;
    int model = kUnknown;
    studio::SynthParams params = studio::default_synth_params();
};
SynthTarget synth_target(const AppState& s);

bool        synth_has_command(int model, int fx);
bool        synth_command_slow(int model, int fx);
std::string synth_command_name(int model, int fx);   // "HARMONICS", "" when the synth has no such knob
int         synth_command_choices(int model, int fx);   // 0 = a plain 00-FF knob
std::string synth_command_value(const SynthTarget& t, int fx, int byte);   // "60 %", "Pulse"
std::string synth_caps(std::string s);   // "60%", "PULSE": as the command list writes them

}  // namespace pt::ui
