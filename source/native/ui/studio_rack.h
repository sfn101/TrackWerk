#pragma once

// The instrument effects rack (specs/instrument-effects.md) as settings of the Studio's SYNTH page. Its four slots are
// four pages of the page/row addresses every other setting has, so the cursor, A + D-pad, A + B and the help work alike.

#include <string>

#include "ui/app_state.h"

namespace pt::ui {

inline constexpr int kStudioRackPage = 200;      // slot 1; 201-203 the others. No synth has that many pages.
inline constexpr int kStudioRackControl = 1000;  // StudioSheet::Part::onControl of a slot: this + the slot
// A slot's rows from studioRow 3 on: EFFECT, ON, MIX, its main knob, then what only ADVANCED shows.
inline constexpr int kStudioRackSimpleRows = 4;

inline bool studio_rack_page(int page) { return page >= kStudioRackPage && page < kStudioRackPage + fxrack::kSlots; }

// A sample, SoundFont or grain slot under the SYNTH page: only its rack is there, until a synth is chosen for the slot.
bool studio_sample_view(const AppState& s);
void studio_sample_view_leave(AppState& s);   // a synth was chosen: its draft from here on

const fxrack::Settings& studio_rack(const AppState& s);   // of the slot, or of the synth in the draft

// `track`: a mixer track's rack (specs/track-inserts.md): two slots, COMP too, and the knob TK1 / TK2 move.
int         rack_row_count(const fxrack::Settings& rack, int slot, bool track = false);   // 1 for an empty slot
std::string rack_row_label(const fxrack::Settings& rack, int slot, int row, bool track = false);
std::string rack_row_value(const fxrack::Settings& rack, int slot, int row, bool track = false);
int         rack_row_level(const fxrack::Settings& rack, int slot, int row, bool track = false);   // 0-255
bool        rack_row_main(const fxrack::Settings& rack, int slot, int row, bool track = false);    // RK1-RK4 (TK1, TK2) move this one
// What a row is; DUCK and PICK only on a track. `knob`: which one a KNOB is.
enum class RackRow { EFFECT, ON, MIX, KNOB, TYPE, DUCK, PICK, PLACE };
RackRow     rack_row_kind(const fxrack::Settings& rack, int slot, int row, bool track, int* knob = nullptr);
std::string rack_effect_name(const fxrack::Settings& rack, int slot);          // "Ring / shift"
// One step on a row. Returns the slot the cursor belongs to now: PLACE swaps two slots.
int  rack_row_edit(fxrack::Settings& rack, int slot, int row, int direction, bool coarse, bool track = false);
void rack_row_reset(fxrack::Settings& rack, int slot, int row, bool track = false);

}  // namespace pt::ui
