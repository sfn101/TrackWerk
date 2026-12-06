#pragma once
// Control lists: every knob a synth model has, the ones TrackWerk's screens show (synth_param_*) and
// the hidden ones after them, each with a group for the Synth Lab's pages and the Advanced Synth Studio.
// A control's value lives in the instrument's synth parameter slot `slot` (-1 there = the sound's own).
#include <string>

namespace studio {

struct SynthControl {
    const char* name = "";
    const char* group = "";
    int  slot = -1;
    int  def = 0;          // 0..255, what -1 plays as
    bool shown = false;    // on TrackWerk's own screens today
};

int          synth_control_count(int model);
SynthControl synth_control(int model, int index);
// The value as text ("40 %", "Pulse", "1.20 s"); -1 = the sound's own.
std::string  synth_control_value(int model, int index, int value);
// One step up or down (coarse: a big step), as TrackWerk's screens step it.
int          synth_control_adjust(int model, int index, int value, int direction, bool coarse);

// The hidden knobs of Plaits' struck models (2-4, 19-23): how far the internal decay envelope moves FM,
// timbre and morph. 128 = none, 0 = full negative, 255 = full positive.
inline constexpr int kPlaitsEnvFmSlot = 4;
inline constexpr int kPlaitsEnvTimbreSlot = 5;
inline constexpr int kPlaitsEnvMorphSlot = 6;
bool plaits_envelope_routed(int model);

}  // namespace studio
