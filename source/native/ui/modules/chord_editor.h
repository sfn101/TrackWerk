#pragma once

// The CHORD screen (specs/chord-editor.md): one of the song's 16 chords, which CHD x plays. Row 0 SLOT,
// row 1 NAME (preset cycle, SAVE, LOAD), rows 2-5 NOTE 1-4, row 6 VOICING (preview only).
// ⚠️ NOTE 1 is the root and read-only. A cleared note row (`--`) takes the notes below it up one, so
// the list never has a gap: rows past the chord's last note are all `--`.
// Only the NAME row has columns (`ui/cursor_move.h`).

#include "songcore/model.h"
#include "ui/canvas.h"
#include "ui/cursor.h"
#include "ui/theme.h"

namespace pt::ui {

inline constexpr int CHORD_SLOT_ROW    = 0;
inline constexpr int CHORD_NAME_ROW    = 1;
inline constexpr int CHORD_NOTE_ROW    = 2;   // NOTE 1; NOTE k is row 1 + k
inline constexpr int CHORD_VOICING_ROW = 6;
inline constexpr int CHORD_ROW_COUNT   = 7;

inline constexpr int CHORD_NAME_COL_NAME  = 0;
inline constexpr int CHORD_NAME_COL_SAVE  = 1;
inline constexpr int CHORD_NAME_COL_LOAD  = 2;
inline constexpr int CHORD_NAME_COL_COUNT = 3;

// 0-3 on a NOTE row, else −1.
inline int chord_row_note(int row) {
    return row >= CHORD_NOTE_ROW && row < CHORD_NOTE_ROW + 4 ? row - CHORD_NOTE_ROW : -1;
}

struct ChordState {
    const songcore::Chord& chord;
    int   slot         = 0;
    int   voicing      = 0;    // the VOICING row's layout, 0-15
    int   usedOn       = 0;    // CHD steps and table rows naming this slot
    int   cursorRow    = 0;
    int   cursorColumn = 0;    // NAME row only
    Theme theme        = theme_classic();
};

struct ChordInputResult {
    bool modified = false;
    int  newSlot    = -1;   // the SLOT row moves the screen, not the chord
    int  newVoicing = -1;
    int  cleared    = -1;   // the value a NOTE row held before A+B, for A to bring back
};

class ChordModule {
public:
    static constexpr int WIDTH  = 510;
    static constexpr int HEIGHT = 392;

    void draw(Canvas& c, int x, int y, const ChordState& s) const;

    CursorContext cursor_context(const ChordState& s) const;

    ChordInputResult handle_input(songcore::Chord& chord, int slot, int voicing, int cursor_row,
                                  int cursor_column, const InputAction& action) const;
};

// How many CHD commands in phrases and tables name chord `slot` — what an edit changes.
int chord_usage(const songcore::Project& p, int slot);

}  // namespace pt::ui
