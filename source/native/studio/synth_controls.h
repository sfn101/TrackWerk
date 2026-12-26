#pragma once
// Control lists: every knob a synth model has, the ones TrackWerk's screens show (synth_param_*) and
// the hidden ones after them, each with a group for the Synth Lab's pages and the Advanced Synth Studio.
// A control's value lives in the instrument's synth parameter slot `slot` (-1 there = the sound's own).
#include <string>

namespace studio {

// What a control does, for the pictures beside it (specs/synth-visuals.md): a group of controls draws
// the picture its roles call for (an envelope from ENV_*, a filter from FILTER_*...).
enum class ControlRole {
    NONE, ENV_ATTACK, ENV_HOLD, ENV_DECAY, ENV_SUSTAIN, ENV_RELEASE,
    FILTER_CUTOFF, FILTER_RES, FILTER_TYPE, LFO_RATE, LFO_SHAPE, WAVE_SHAPE, DRIVE, FOLD,
};
// The role a control's name implies ("Filter attack" -> ENV_ATTACK, "Emphasis" -> FILTER_RES...): the
// table for the built-in models, and the fallback for a folder synth control that names none.
ControlRole control_role_from_name(const char* name);

struct SynthControl {
    const char* name = "";
    const char* group = "";
    int  slot = -1;
    int  def = 0;          // 0..255, what -1 plays as
    bool shown = false;    // on TrackWerk's own screens today
    ControlRole role = ControlRole::NONE;
    // A change loads or rebuilds something (a patch, a bank, a wavetable) instead of moving a number: a phrase or
    // table command changes it at most once a step, and SLE does not glide it.
    bool slow = false;
};
// A macro's role (MD's Cutoff and Emphasis make a filter picture beside the macros).
ControlRole synth_macro_role(int model, int index);

// How a control is shown and stepped, on a gamepad as on the Synth Lab: CONTINUOUS (a knob or bar, fine and
// coarse steps), LIST (named choices, one press each; a picker when long), SWITCH (two choices, A toggles)
// TEXT (FROGGY's words, typed on the keyboard) or NOTCHED (a LIST whose choices are one hardware dial's clicks, such
// as Braids' 0..15 settings: a knob that turns in those clicks; its choices and values are the LIST's).
enum class ControlKind { CONTINUOUS, LIST, SWITCH, TEXT, NOTCHED };
inline constexpr int kMaxChoices = 256;   // one per stored value: M1 has 100 programs
ControlKind synth_control_kind(int model, int index);
// A LIST or SWITCH control's choices: the stored value of each (0..255), lowest first; returns how many
// (0 for CONTINUOUS and TEXT). `values` holds at least kMaxChoices.
int synth_control_choices(int model, int index, int* values);
// The same for a macro the engine quantises itself (Plaits' DX patch, its chord): the value at the middle
// of each choice and its name. 0 = a plain continuous macro.
int synth_macro_choices(int model, int index, int* values);
std::string synth_macro_choice_name(int model, int index, int choice);

int          synth_control_count(int model);
SynthControl synth_control(int model, int index);
// The value as text ("40 %", "Pulse", "1.20 s"); -1 = the sound's own.
std::string  synth_control_value(int model, int index, int value, const int* all = nullptr);
// One step up or down (coarse: a big step), as TrackWerk's screens step it.
int          synth_control_adjust(int model, int index, int value, int direction, bool coarse);

// The hidden knobs of Plaits' struck models (2-4, 19-23): how far the internal decay envelope moves FM,
// timbre and morph. 128 = none, 0 = full negative, 255 = full positive.
inline constexpr int kPlaitsEnvFmSlot = 4;
inline constexpr int kPlaitsEnvTimbreSlot = 5;
inline constexpr int kPlaitsEnvMorphSlot = 6;
// Whether a control acts with the other values as they are: Plaits' Decay and envelope amounts need Trigger on Pluck
// (or a struck engine), the DX engines' Aux mix is the same signal, Braids' envelope times need an amount. A control
// that doesn't act is drawn greyed, with the reason (synth_control_inactive_reason).
bool synth_control_active(int model, int slot, const SynthParams& params);
const char* synth_control_inactive_reason(int model, int slot);
// Hidden knobs past the 16 slots upstream reads (specs/synth-envelopes-and-mods.md); unset (-1) plays as today.
inline constexpr int kHiddenSlot0 = 16;

}  // namespace studio
