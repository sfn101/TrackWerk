#include "ui/modules/chord_editor.h"

#include "songcore/chords.h"
#include "songcore/effects.h"
#include "ui/helpers.h"

#include <string>

namespace pt::ui {

namespace {

inline constexpr int CHORD_SAVE_X = 335;
inline constexpr int CHORD_LOAD_X = 418;

// "+3", "+14", "+0"; padded so the cursor box keeps its width.
std::string interval_text(int semis) {
    std::string t = "+" + std::to_string(semis);
    while (t.size() < 3) t += ' ';
    return t;
}

}  // namespace

int chord_usage(const songcore::Project& p, int slot) {
    int n = 0;
    for (const songcore::Phrase& ph : p.phrases)
        for (const songcore::PhraseStep& st : ph.steps)
            for (int f = 1; f <= 3; ++f)   // step_fx_type counts its slots from 1
                if (songcore::step_fx_type(st, f) == songcore::FX_CHD &&
                    ((songcore::step_fx_value(st, f) >> 4) & 0x0F) == slot)
                    ++n;
    for (const songcore::Table& t : p.tables)
        for (const songcore::TableRow& r : t.rows) {
            const int types[3]  = {r.fx1Type, r.fx2Type, r.fx3Type};
            const int values[3] = {r.fx1Value, r.fx2Value, r.fx3Value};
            for (int f = 0; f < 3; ++f)
                if (types[f] == songcore::FX_CHD && ((values[f] >> 4) & 0x0F) == slot) ++n;
        }
    return n;
}

void ChordModule::draw(Canvas& c, int x, int y, const ChordState& s) const {
    const Theme&           t     = s.theme;
    const songcore::Chord& chord = s.chord;

    c.surface_rect(x, y, WIDTH, HEIGHT, t.background);
    c.panel_rect(x, y, WIDTH, ROW_HEIGHT + 3, t.rowEvery4th, with_alpha(t.textParam, .18f), 4);

    const int labelX = x + 10;
    const int valueX = x + 10 + 110;

    // ── Header: which chord, and how much of the song an edit reaches ────────────────────────────
    const int headerY = y + TEXT_PADDING;
    c.draw_text("CHORD " + hex2(s.slot), labelX, headerY, t.textTitle, CHAR_SPACING, FONT_SCALE);
    const std::string used = s.usedOn == 0 ? "NOT USED"
                           : "USED ON " + std::to_string(s.usedOn) + (s.usedOn == 1 ? " STEP" : " STEPS");
    c.draw_text(used, x + WIDTH - 10 - Canvas::text_width(used, CHAR_SPACING, FONT_SCALE), headerY,
                s.usedOn ? t.textParam : t.textEmpty, CHAR_SPACING, FONT_SCALE);

    int rowY = y + ROW_HEIGHT + 14 + TEXT_PADDING;
    auto label = [&](const char* text, int row) {
        c.draw_text(text, labelX, rowY, s.cursorRow == row ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING,
                    FONT_SCALE);
    };

    // ── SLOT ─────────────────────────────────────────────────────────────────────────────────────
    label("SLOT", CHORD_SLOT_ROW);
    draw_cursor_cell(c, hex2(s.slot), valueX, rowY, s.cursorRow == CHORD_SLOT_ROW, t.textValue, t);
    rowY += ROW_HEIGHT;

    // ── NAME / SAVE / LOAD: the `*` marks a preset's notes edited ─────────────────────────────────
    {
        const bool onName = s.cursorRow == CHORD_NAME_ROW;
        label("NAME", CHORD_NAME_ROW);
        const bool marked = songcore::chord_differs_from_its_name(chord);
        const bool named  = !chord.name.empty();
        if (marked) c.draw_text("*", valueX - CHAR_W, rowY, t.textPlayhead, CHAR_SPACING, FONT_SCALE);
        draw_cell(c, named ? chord.name : std::string("----"), valueX, rowY,
                  onName && s.cursorColumn == CHORD_NAME_COL_NAME, /*is_selected=*/false, !named, t.textValue, t);
        draw_cursor_cell(c, "SAVE", x + CHORD_SAVE_X, rowY, onName && s.cursorColumn == CHORD_NAME_COL_SAVE,
                         t.textParam, t);
        draw_cursor_cell(c, "LOAD", x + CHORD_LOAD_X, rowY, onName && s.cursorColumn == CHORD_NAME_COL_LOAD,
                         t.textParam, t);
        rowY += ROW_HEIGHT + 14;
    }

    // ── NOTE 1-4: the interval as a number, and its name ─────────────────────────────────────────
    for (int k = 0; k < 4; ++k) {
        const int  row  = CHORD_NOTE_ROW + k;
        const bool used = k < static_cast<int>(chord.notes.size());
        const std::string name = "NOTE " + std::to_string(k + 1);
        label(name.c_str(), row);
        if (used) {
            const int v = chord.notes[static_cast<size_t>(k)];
            draw_cursor_cell(c, interval_text(v), valueX, rowY, s.cursorRow == row, t.textValue, t);
            c.draw_label(songcore::chord_interval_name(v), valueX + 4 * CHAR_W + 6, rowY + 2, t.textParam, 12);
        } else {
            draw_cell(c, "--", valueX, rowY, s.cursorRow == row, /*is_selected=*/false, /*is_empty=*/true,
                      t.textValue, t);
        }
        rowY += ROW_HEIGHT;
    }
    // More notes than the screen edits (a later app's file): kept and saved, not played yet.
    if (chord.notes.size() > 4)
        c.draw_label("+" + std::to_string(chord.notes.size() - 4) + " MORE NOT PLAYED", valueX, rowY + 2,
                     t.textEmpty, 11);
    rowY += 14;

    // ── VOICING: START plays the chord laid out this way; nothing is stored ──────────────────────
    label("VOICING", CHORD_VOICING_ROW);
    draw_cursor_cell(c, songcore::chord_layout_name(s.voicing), valueX, rowY, s.cursorRow == CHORD_VOICING_ROW,
                     t.textValue, t);
    rowY += ROW_HEIGHT;

    // The notes START plays on C-4, from the same voicing CHD uses.
    int notes[songcore::CHORD_MAX_NOTES] = {};
    songcore::chord_voicing(songcore::chord_shape(chord), s.voicing, notes);
    std::string heard = "START PLAYS:";
    for (int n : notes) heard += " " + songcore::note_name(songcore::note_from_midi(60 + n));
    c.draw_label(heard, labelX, rowY + 8, t.textParam, 12);
}

CursorContext ChordModule::cursor_context(const ChordState& s) const {
    switch (s.cursorRow) {
        case CHORD_SLOT_ROW: return cc::index_cycle(s.slot, songcore::POOL_CHORDS);
        case CHORD_NAME_ROW: {
            // SAVE and LOAD answer a bare A; read-only keeps the cursor box.
            if (s.cursorColumn != CHORD_NAME_COL_NAME) return cc::read_only();
            return cc::index_cycle(songcore::chord_preset_cycle_index(s.chord), songcore::CHORD_PRESET_COUNT);
        }
        case CHORD_VOICING_ROW: return cc::index_cycle(s.voicing, 16);
        default: break;
    }
    const int k = chord_row_note(s.cursorRow);
    if (k < 0) return cc::none();
    if (k == 0) return cc::read_only();   // the root
    const int count = static_cast<int>(s.chord.notes.size());
    if (k >= count) {
        CursorContext c = cc::hex_byte(-1, 0, songcore::CHORD_NOTE_MAX, /*empty_value=*/-1);
        c.capabilities.canInsert = true;   // A brings a note back (InputDispatcher::chord_row_action)
        return c;
    }
    // A+LEFT/RIGHT an octave, A+UP/DOWN a semitone; A+B makes the row `--`.
    CursorContext c = cc::hex_byte(s.chord.notes[static_cast<size_t>(k)], 0, songcore::CHORD_NOTE_MAX,
                                   /*empty_value=*/-1, /*can_delete=*/true);
    c.smallStep = 12;
    c.largeStep = 1;
    return c;
}

ChordInputResult ChordModule::handle_input(songcore::Chord& chord, int slot, int voicing, int cursor_row,
                                           int cursor_column, const InputAction& action) const {
    ChordInputResult r;
    if (cursor_row == CHORD_SLOT_ROW) {
        if (action.type == ActionType::SET_VALUE && action.value != slot)
            r.newSlot = ((action.value % songcore::POOL_CHORDS) + songcore::POOL_CHORDS) % songcore::POOL_CHORDS;
        return r;
    }
    if (cursor_row == CHORD_VOICING_ROW) {
        if (action.type == ActionType::SET_VALUE && action.value != voicing) r.newVoicing = action.value & 0x0F;
        return r;
    }
    if (cursor_row == CHORD_NAME_ROW) {
        if (cursor_column != CHORD_NAME_COL_NAME || action.type != ActionType::SET_VALUE) return r;
        songcore::Chord after = chord;
        songcore::chord_apply_preset(after, action.value);
        r.modified = after.name != chord.name || after.notes != chord.notes;
        chord = after;
        return r;
    }
    const int k = chord_row_note(cursor_row);
    if (k <= 0 || k >= static_cast<int>(chord.notes.size())) return r;   // the root, or a `--` row
    if (action.type == ActionType::DELETE) {
        r.cleared  = chord.notes[static_cast<size_t>(k)];
        chord.notes.erase(chord.notes.begin() + k);
        r.modified = true;
        return r;
    }
    if (action.type != ActionType::SET_VALUE) return r;
    const int v = action.value < 0 ? 0 : action.value > songcore::CHORD_NOTE_MAX ? songcore::CHORD_NOTE_MAX
                                                                               : action.value;
    r.modified = chord.notes[static_cast<size_t>(k)] != v;
    chord.notes[static_cast<size_t>(k)] = v;
    return r;
}

}  // namespace pt::ui
