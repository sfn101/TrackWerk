#include "ui/synth_commands.h"

#include <algorithm>
#include <cctype>

#include "songcore/effects.h"
#include "studio/synth.h"
#include "studio/synth_controls.h"
#include "ui/app_state.h"
#include "ui/perform.h"
#include "ui/song_pointer.h"

namespace pt::ui {

std::string synth_caps(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (s.size() > 2 && s.compare(s.size() - 2, 2, " %") == 0) s.erase(s.size() - 2, 1);
    return s;
}

namespace {
bool is_macro(int fx) { return fx >= songcore::FX_MCA && fx <= songcore::FX_MCC; }
// The knob a command turns, as synth_control counts them; -1 for the others.
int knob_of(int model, int fx) {
    const int k = fx - songcore::FX_P01;
    return model >= 0 && k >= 0 && fx <= songcore::FX_P16 && k < studio::synth_control_count(model) ? k : -1;
}
// TK1, TK2: slot 1, 2 of the track's rack and its knob; TK3, TK4: the same slots' MIX.
const fxrack::SlotSettings& track_slot(const SynthTarget& t, int fx) { return t.trackRack[static_cast<size_t>((fx - songcore::FX_TK1) % fxrack::kTrackSlots)]; }
int track_knob(const fxrack::SlotSettings& slot, int fx) {
    return fx - songcore::FX_TK1 >= fxrack::kTrackSlots ? -1 : slot.pick ? slot.pick - 1 : fxrack::main_knob(slot.effect);
}
}  // namespace

SynthTarget synth_target(const AppState& s) {
    SynthTarget out;
    if (!s.project) return out;
    const songcore::Project& p = *s.project;
    int instrument = -1;
    if (s.currentScreen == ScreenType::PHRASE) {
        if (const int track = pointer_track(s); track >= 0 && track < static_cast<int>(p.tracks.size())) {
            out.onTrack = true;
            out.trackRack = p.tracks[static_cast<size_t>(track)].rack;
        }
        // The row's note, or the last one above it; a phrase without one takes the instrument in hand.
        const auto& steps = p.phrases[static_cast<size_t>(s.currentPhrase)].steps;
        for (int row = std::min(s.cursorRow, static_cast<int>(steps.size()) - 1); row >= 0 && instrument < 0; --row)
            if (steps[static_cast<size_t>(row)].note.pitch >= 0) instrument = steps[static_cast<size_t>(row)].instrument;
        if (instrument < 0) instrument = s.currentInstrument;
    } else if (s.currentScreen == ScreenType::TABLE) {
        // An instrument that plays this table: the one in hand first, then the first synth.
        const auto plays = [&](int i) {
            return i >= 0 && i < static_cast<int>(p.instruments.size()) && p.instruments[static_cast<size_t>(i)].tableId == s.currentTable;
        };
        if (plays(s.currentInstrument)) instrument = s.currentInstrument;
        for (int i = 0; i < static_cast<int>(p.instruments.size()) && instrument < 0; ++i)
            if (plays(i) && synth_code(p, i) >= 0) instrument = i;
    }
    if (instrument < 0 || instrument >= static_cast<int>(p.instruments.size())) return out;
    const int code = synth_code(p, instrument);
    out.rack = p.instruments[static_cast<size_t>(instrument)].rack;
    out.model = code < 0 ? SynthTarget::kNotSynth : studio::preset_model(code);
    if (code >= 0) out.params = p.instruments[static_cast<size_t>(instrument)].studioSynthParams;
    return out;
}

bool synth_has_command(int model, int fx) {
    if (fx == songcore::FX_SLE || model < 0) return true;
    return is_macro(fx) ? fx - songcore::FX_MCA < studio::macro_count(model) : knob_of(model, fx) >= 0;
}

bool synth_command_slow(int model, int fx) {
    const int k = knob_of(model, fx);
    return k >= 0 && studio::synth_control(model, k).slow;
}

std::string synth_command_name(const SynthTarget& t, int fx) {
    if (songcore::is_track_cmd(fx)) {
        if (!t.onTrack) return "";
        const fxrack::SlotSettings& slot = track_slot(t, fx);
        if (slot.effect == fxrack::NONE) return "EMPTY";
        const int k = track_knob(slot, fx);
        return std::string(fxrack::effect_name(slot.effect)) + " " + (k < 0 ? "MIX" : fxrack::knob_name(slot.effect, slot.mode, k));
    }
    if (!songcore::is_rack_cmd(fx)) return synth_command_name(t.model, fx);
    if (t.model == SynthTarget::kUnknown) return "";
    const fxrack::SlotSettings& slot = t.rack[static_cast<size_t>(fx - songcore::FX_RK1)];
    if (slot.effect == fxrack::NONE) return "EMPTY";
    const int k = fxrack::main_knob(slot.effect);
    return std::string(fxrack::effect_name(slot.effect)) + " " + (k < 0 ? "MIX" : fxrack::knob_name(slot.effect, slot.mode, k));
}

std::string synth_command_name(int model, int fx) {
    if (model < 0) return "";
    if (is_macro(fx)) return synth_caps(studio::macro_name(model, fx - songcore::FX_MCA));
    const int k = knob_of(model, fx);
    return k < 0 ? "" : synth_caps(studio::synth_control(model, k).name);
}

int synth_command_choices(int model, int fx) {
    int values[studio::kMaxChoices];
    const int k = knob_of(model, fx);
    return k < 0 ? 0 : studio::synth_control_choices(model, k, values);
}

std::string synth_command_value(const SynthTarget& t, int fx, int byte) {
    byte = std::clamp(byte, 0, 255);
    if (songcore::is_track_cmd(fx)) {
        const fxrack::SlotSettings& slot = track_slot(t, fx);
        if (const int knob = track_knob(slot, fx); knob >= 0) return fxrack::knob_text(slot.effect, slot.mode, knob, byte);
    }
    if (songcore::is_rack_cmd(fx)) {
        const fxrack::SlotSettings& slot = t.rack[static_cast<size_t>(fx - songcore::FX_RK1)];
        if (const int knob = fxrack::main_knob(slot.effect); knob >= 0) return fxrack::knob_text(slot.effect, slot.mode, knob, byte);
    }
    const int k = knob_of(t.model, fx);
    if (k < 0) return std::to_string((byte * 100 + 127) / 255) + "%";
    int values[studio::kMaxChoices];
    const int n = studio::synth_control_choices(t.model, k, values);
    return studio::synth_control_value(t.model, k, n > 0 ? values[std::min(byte, n - 1)] : byte, t.params.data());
}

}  // namespace pt::ui
