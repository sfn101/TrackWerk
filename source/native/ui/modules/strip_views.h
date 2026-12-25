#pragma once

// The top strip's own view on each screen (specs/top-strip-views.md), drawn in the oscilloscope's place:
// CHAIN's melody, SONG's map, INSTRUMENT's sample, MODS' curve, TABLE's graphs, SCALE's keyboard.
// PHRASE's NOTES and VELOCITY are in phrase_editor.cpp. Drawing only: nothing here edits the project.

#include <vector>

#include "songcore/model.h"
#include "ui/canvas.h"
#include "ui/modules/scale_editor.h"
#include "ui/modules/table_editor.h"
#include "ui/playhead.h"
#include "ui/screen.h"
#include "ui/theme.h"

namespace pt::ui {

// The screens with one view of their own beside AUDIO.
inline bool strip_view_screen(ScreenType s) {
    return s == ScreenType::SONG || s == ScreenType::CHAIN || s == ScreenType::INSTRUMENT ||
           s == ScreenType::TABLE || s == ScreenType::SCALE || s == ScreenType::MODS;
}

// A view's graph; the readout sits in the STRIP_READOUT_W to its right.
inline constexpr int STRIP_READOUT_W = 172;
inline int strip_plot_width() { return DESIGN_W - 20 - STRIP_READOUT_W; }   // 448 / 662

// Where a view draws, shared with PHRASE's overview. At 70 px the plot is 33 px high.
struct StripFrame {
    int x, y, width, height;
    bool plain = false;   // the new look: the graph alone, over the whole frame, on the theme's ground
    int left() const { return plain ? x : x + 10; }
    int plot_width() const { return plain ? width : width - STRIP_READOUT_W; }
    int top() const { return plain ? y + 2 : y + height * 28 / 70; }
    int baseline() const { return y + height - (plain ? 8 : 9); }
};

// A phrase's note as it sounds: from its step until the next note, OFF, KIL, HOP or the phrase's end.
struct NoteBar {
    int step  = 0;
    int start = 0, end = 0;   // tics from the phrase's start, 12 to a step
    int midi  = 0;
};
int phrase_note_bars(const songcore::Phrase& phrase, NoteBar out[songcore::PHRASE_ROWS]);

// A mod slot's place in a sounding voice, read back from the engine. `stage` 0 = nothing to show.
struct ModDot {
    int   stage    = 0;
    float progress = 0.f;   // 0..1 through the stage, or through the LFO's cycle
    float value    = 0.f;   // the envelope 0..1, the LFO −1..1
};

struct SampleStripState {
    const songcore::Instrument& instrument;
    const std::vector<float>& wave;   // (min, max) per column; empty = no sample
    int   frames   = 0;
    float position = -1.f;            // 0..1 while it sounds
};

// The phrase of one chain row, its notes moved by the row's TSP; no steps: none is there.
songcore::Phrase chain_row_phrase(const songcore::Project& p, const songcore::Chain& chain, int row);

void draw_chain_strip(Canvas& c, const StripFrame& f, const Theme& t, const songcore::Project& p, int chainId,
                      int cursorRow, const TrackPlayhead (&heads)[8]);
void draw_song_strip(Canvas& c, const StripFrame& f, const Theme& t, const songcore::Project& p, int cursorRow,
                     int cursorTrack, const TrackPlayhead (&heads)[8]);
void draw_sample_strip(Canvas& c, const StripFrame& f, const Theme& t, const SampleStripState& s);
void draw_mod_strip(Canvas& c, const StripFrame& f, const Theme& t, const songcore::ModSlot& slot, int slotIndex,
                    const ModDot& dot);
void draw_table_strip(Canvas& c, const StripFrame& f, const TableState& s, const Theme& t);
void draw_scale_strip(Canvas& c, const StripFrame& f, const ScaleState& s, const Theme& t);

}  // namespace pt::ui
