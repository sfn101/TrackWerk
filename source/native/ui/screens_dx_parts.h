#pragma once

// What the new look's screen files share (screens_dx*.cpp). Not for other code: the entry is screens_dx.h.

#include "ui/instrument_row_layout.h"
#include "ui/look_dx.h"
#include "ui/screens_dx.h"

namespace pt::ui {

// One frame of a screen of the new look: the canvas, the state, the theme and the space it may use.
struct DxScreen {
    Canvas& c;
    const AppState& s;
    DxLook l;
    const ThemeParts& p;
    Rect r;
    int rowH, cellH, y0;
};

SidebarInfo sidebar_info(const AppState& s, int screen);

// How a grid cell is drawn: under the cursor, selected, playing, empty or plain.
CellState dx_cell_state(const AppState& s, int row, int col, bool cursor, bool empty, bool playing);
bool blank_phrase(const songcore::Project& p, int id);   // no notes or effects in it
bool blank_chain(const songcore::Project& p, int id);    // no phrases in it

// An INSTRUMENT cell: its label, the word of one that opens something (null: a value), how full its bar is (< 0: none).
std::string dx_instrument_label(InstrumentCell cell, int ccSlot);
const char* dx_instrument_button(InstrumentCell cell);
float       dx_instrument_fraction(InstrumentCell cell, int ccSlot, const songcore::Instrument& ins);

void draw_perform_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p);
void draw_table_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p);
void draw_mixer_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p);
void draw_instrument_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p);
// GROOVE, SCALE, CHORD, INST POOL, MODS, EFFECTS and the EQ (ui/screens_dx_editors.cpp); false: none of them is up.
bool draw_editor_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p);

}  // namespace pt::ui
