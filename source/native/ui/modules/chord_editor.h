#pragma once

// The CHORD screen (specs/chord-editor.md): one of the song's 64 chords, four banks of 16 that CHD, CH2,
// CH3 and CH4 play. Row 0 BANK, row 1 SLOT (x within the bank), row 2 NAME (preset cycle, SAVE, LOAD),
// rows 3-6 NOTE 1-4, row 7 VOICING and row 8 SOUND (how START plays it, never saved), row 9 KEYS:
// three octaves of keys from the root, where A adds or removes the note under the key cursor.
// ⚠️ NOTE 1 is the root and read-only. A cleared note row (`--`) takes the notes below it up one, so
// the list never has a gap: rows past the chord's last note are all `--`.
// Only the NAME row has columns (`ui/cursor_move.h`).

#include "chord-preview.h"
#include "songcore/model.h"
#include "ui/canvas.h"
#include "ui/cursor.h"
#include "ui/theme.h"

namespace pt::ui {

inline constexpr int CHORD_BANK_ROW    = 0;
inline constexpr int CHORD_SLOT_ROW    = 1;
inline constexpr int CHORD_NAME_ROW    = 2;
inline constexpr int CHORD_NOTE_ROW    = 3;   // NOTE 1; NOTE k is row 2 + k
inline constexpr int CHORD_VOICING_ROW = 7;
inline constexpr int CHORD_SOUND_ROW   = 8;
inline constexpr int CHORD_KEYS_ROW    = 9;
inline constexpr int CHORD_ROW_COUNT   = 10;
// The SOUND row's choices: the built-in sounds, then INST, the current instrument.
inline constexpr int CHORD_SOUND_INST  = pt::CHORD_SOUND_COUNT;
inline constexpr int CHORD_SOUND_CHOICES = pt::CHORD_SOUND_COUNT + 1;
inline const char* chord_sound_name(int sound) {
    return sound >= 0 && sound < pt::CHORD_SOUND_COUNT ? pt::CHORD_SOUND_NAMES[sound] : "INST";
}
inline constexpr int CHORD_KEY_COUNT   = songcore::CHORD_NOTE_MAX + 1;   // +0 to +36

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
    int   slot         = 0;    // 0-63: bank * 16 + x
    int   voicing      = 0;    // the VOICING row's layout, 0-15
    int   sound        = 0;    // the SOUND row, 0..CHORD_SOUND_CHOICES-1
    int   usedOn       = 0;    // CHD steps and table rows naming this slot
    int   keyCursor    = 0;    // the KEYS row's key, 0..CHORD_KEY_COUNT-1
    // The song's default scale (slot 00 in its KEY) as pitch classes from C, for the keyboard's dots.
    unsigned scaleMask = 0x0FFFu;
    int   cursorRow    = 0;
    int   cursorColumn = 0;    // NAME row only
    Theme theme        = theme_classic();
};

struct ChordInputResult {
    bool modified = false;
    int  newSlot    = -1;   // BANK and SLOT move the screen, not the chord
    int  newVoicing = -1;
    int  newSound   = -1;
    int  cleared    = -1;   // the value a NOTE row held before A+B, for A to bring back
};

class ChordModule {
public:
    static constexpr int WIDTH  = 510;
    static constexpr int HEIGHT = 392;

    void draw(Canvas& c, int x, int y, const ChordState& s) const;

    CursorContext cursor_context(const ChordState& s) const;

    ChordInputResult handle_input(songcore::Chord& chord, int slot, int voicing, int cursor_row,
                                  int cursor_column, const InputAction& action, int sound = 0) const;
};

// A on the KEYS row: the note `semis` above the root goes in or out of the chord. The root stays, a
// fifth note is refused, and the notes are kept low to high.
enum class ChordKeyResult { ADDED, REMOVED, ROOT, FULL };
ChordKeyResult chord_toggle_key(songcore::Chord& chord, int semis);

// The note A brings back on a `--` row: the one last cleared, or the next one up the chord does not have.
int chord_returning_note(const songcore::Chord& chord, int cleared);

// The song's default scale (slot 00 in the song KEY) as pitch classes from C: bit n = n semitones above C.
unsigned chord_scale_mask(const songcore::Project& p);

// How many CHD commands in phrases and tables name chord `slot` — what an edit changes.
int chord_usage(const songcore::Project& p, int slot);

}  // namespace pt::ui
