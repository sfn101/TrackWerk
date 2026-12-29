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

// MIXER's "ST -14.2  INT -15.8  TP -0.6" (specs/loudness-meter.md), ending at `right`: dimmed while stopped, TP on a
// warning fill above -1 dBTP. Returns its left edge, where the MASTER heading's rule has to end.
// Each track's two effect slots under its fader, in the look's own cells: strips of width `w` every `step` from `x`.
inline constexpr int kMixerSlotStep = 22;
void draw_mixer_slots(Canvas& c, const DxLook& l, const AppState& s, int x, int step, int w, int y);
int draw_mixer_loudness(Canvas& c, const DxLook& l, const AppState& s, int right, int y, Argb ink, Argb soft,
                        const std::function<void(const std::string&, int, int, Argb)>& text,
                        const std::function<int(const std::string&)>& width = [](const std::string& t) { return Canvas::label_width(t, 12); });
// The guide tick at -14 LUFS, as a part of the master meter's height (dx_meter_scale's -42 to +6 dB).
inline constexpr float kMeterGuide = 28.f / 48.f;

// How a grid cell is drawn: under the cursor, selected, playing, empty or plain.
CellState dx_cell_state(const AppState& s, int row, int col, bool cursor, bool empty, bool playing);
bool blank_phrase(const songcore::Project& p, int id);   // no notes or effects in it
bool blank_chain(const songcore::Project& p, int id);    // no phrases in it


// Also for a theme that lays these pages out itself.
std::string dx_instrument_label(InstrumentCell cell, int ccSlot);
const char* dx_instrument_button(InstrumentCell cell);                                                  // null for a value
float dx_instrument_fraction(InstrumentCell cell, int ccSlot, const songcore::Instrument& ins);         // negative: no bar
std::string dx_track_sound(const AppState& s, int track);   // the first sound the track plays from the row it is on, or ""
float dx_meter_scale(float gain);                                                                       // -42 to +6 dB as 0..1

// The sampler's facts, for a theme that lays the page out itself (screens_dx_sampler.cpp).
struct Dx;
int   sampler_slices_dx(const SampleEditorState& s);
bool  sampler_reviewing_dx(const SampleEditorState& s);
std::vector<std::pair<int64_t, int64_t>> sampler_lit_dx(const SampleEditorState& s);   // the frames drawn bright
float sampler_bar_dx(const SampleEditorState& s, const SampleEditorModule::Cell& cell);   // 0..1, or negative for none
void  draw_sampler_boxes_dx(const Dx& d, const AppState& app, int track);   // SAMPLE LEVEL, TIMESTRETCH, the question

void draw_perform_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p);
void draw_table_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p);
void draw_mixer_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p);
void draw_instrument_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p);
// GROOVE, SCALE, CHORD, INST POOL, MODS, EFFECTS and the EQ (ui/screens_dx_editors.cpp); false: none of them is up.
bool draw_editor_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p);

}  // namespace pt::ui
