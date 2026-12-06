// What each synth control does to the sound, in one or two plain sentences: the Synth Lab's tooltips today,
// Studio's and the Advanced Synth Studio's help later (specs/synth-lab-to-app.md). Empty when there is no text.
#pragma once
#include <string>

namespace studio {
// Macro `index` (0 = A) of `model`, as it acts in that model's engine.
std::string synth_macro_help(int model, int index);
// The control in parameter slot `slot` of `model` (shown and hidden ones).
std::string synth_control_help(int model, int slot);
}  // namespace studio
