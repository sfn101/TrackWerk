#include "ui/modules/chord_editor.h"

#include "songcore/chords.h"
#include "songcore/effects.h"
#include "ui/helpers.h"

#include <cstddef>
#include <algorithm>
#include <string>

namespace pt::ui {

namespace {

// The name runs up to 12 letters from valueX: SAVE and LOAD sit past it.
// A 12-letter name ends at x 339; LOAD ends at 490, clear of the screen's edge on 4:3 and 16:9.
inline constexpr int CHORD_SAVE_X = 346;
inline constexpr int CHORD_LOAD_X = 422;

// "+3", "+14", "+0"; padded so the cursor box keeps its width.
std::string interval_text(int semis) {
    std::string t = "+" + std::to_string(semis);
    while (t.size() < 3) t += ' ';
    return t;
}

}  // namespace

int chord_returning_note(const songcore::Chord& chord, int cleared) {
    while (std::find(chord.notes.begin(), chord.notes.end(), cleared) != chord.notes.end())
        cleared = cleared % songcore::CHORD_NOTE_MAX + 1;
    return cleared;
}

ChordKeyResult chord_toggle_key(songcore::Chord& chord, int semis) {
    if (semis <= 0) return ChordKeyResult::ROOT;
    for (size_t i = 1; i < chord.notes.size(); ++i)
        if (chord.notes[i] == semis) {
            chord.notes.erase(chord.notes.begin() + static_cast<std::ptrdiff_t>(i));
            return ChordKeyResult::REMOVED;
        }
    if (chord.notes.size() >= static_cast<size_t>(songcore::CHORD_MAX_NOTES)) return ChordKeyResult::FULL;
    if (chord.notes.empty()) chord.notes.push_back(0);
    chord.notes.push_back(semis);
    songcore::chord_sort(chord.notes.data() + 1, static_cast<int>(chord.notes.size()) - 1);
    return ChordKeyResult::ADDED;
}

unsigned chord_scale_mask(const songcore::Project& p) {
    if (p.scales.empty()) return 0x0FFFu;
    const songcore::Scale& sc = p.scales[0];
    unsigned mask = 0;
    for (int d = 0; d < 12 && d < static_cast<int>(sc.enabled.size()); ++d)
        if (sc.enabled[static_cast<size_t>(d)]) mask |= 1u << (((p.scaleKey + d) % 12 + 12) % 12);
    return mask;
}

int chord_usage(const songcore::Project& p, int slot) {
    int n = 0;
    for (const songcore::Phrase& ph : p.phrases)
        for (const songcore::PhraseStep& st : ph.steps)
            for (int f = 1; f <= 3; ++f)   // step_fx_type counts its slots from 1
                if (songcore::is_chord_fx(songcore::step_fx_type(st, f)) &&
                    songcore::chord_ref_slot(songcore::chord_ref(songcore::step_fx_type(st, f),
                                                                 songcore::step_fx_value(st, f))) == slot)
                    ++n;
    for (const songcore::Table& t : p.tables)
        for (const songcore::TableRow& r : t.rows) {
            const int types[3]  = {r.fx1Type, r.fx2Type, r.fx3Type};
            const int values[3] = {r.fx1Value, r.fx2Value, r.fx3Value};
            for (int f = 0; f < 3; ++f)
                if (songcore::is_chord_fx(types[f]) &&
                    songcore::chord_ref_slot(songcore::chord_ref(types[f], values[f])) == slot)
                    ++n;
        }
    return n;
}

void ChordModule::draw(Canvas& c, int x, int y, const ChordState& s) const {
    const Theme&           t     = s.theme;
    const songcore::Chord& chord = s.chord;

    c.surface_rect(x, y, WIDTH, HEIGHT, t.background);
    c.panel_rect(x, y, WIDTH, ROW_HEIGHT + 3, t.rowEvery4th, with_alpha(t.textParam, .18f), 4);

    const int labelX = x + 10;
    const int valueX = x + 10 + 7 * CHAR_W + 6;   // clear of the longest label, VOICING

    // ── Header: which chord, and how much of the song an edit reaches ────────────────────────────
    const int headerY = y + TEXT_PADDING;
    const int bank = s.slot / songcore::CHORD_BANK_SIZE, inBank = s.slot % songcore::CHORD_BANK_SIZE;
    const std::string command = songcore::effect_name(songcore::chord_fx_for_bank(bank));
    c.draw_text(command + " CHORD " + hex2(inBank), labelX, headerY, t.textTitle, CHAR_SPACING, FONT_SCALE);
    const std::string used = s.usedOn == 0 ? "NOT USED"
                           : "USED ON " + std::to_string(s.usedOn) + (s.usedOn == 1 ? " STEP" : " STEPS");
    c.draw_text(used, x + WIDTH - 10 - Canvas::text_width(used, CHAR_SPACING, FONT_SCALE), headerY,
                s.usedOn ? t.textParam : t.textEmpty, CHAR_SPACING, FONT_SCALE);

    int rowY = y + ROW_HEIGHT + 14 + TEXT_PADDING;
    auto label = [&](const char* text, int row) {
        c.draw_text(text, labelX, rowY, s.cursorRow == row ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING,
                    FONT_SCALE);
    };

    // ── BANK and SLOT: bank b's command plays chord x as `<command> xy` ──────────────────────────
    label("BANK", CHORD_BANK_ROW);
    draw_cursor_cell(c, std::to_string(bank + 1), valueX, rowY, s.cursorRow == CHORD_BANK_ROW, t.textValue, t);
    c.draw_label("PLAYED BY " + command, valueX + 2 * CHAR_W + 8, rowY + 2, t.textParam, 12);
    rowY += ROW_HEIGHT;
    label("SLOT", CHORD_SLOT_ROW);
    draw_cursor_cell(c, hex2(inBank), valueX, rowY, s.cursorRow == CHORD_SLOT_ROW, t.textValue, t);
    c.draw_label(command + " " + "0123456789ABCDEF"[inBank] + "y PLAYS IT", valueX + 3 * CHAR_W + 8, rowY + 2,
                 t.textParam, 12);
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
        const bool filled = k < static_cast<int>(chord.notes.size());
        const std::string name = "NOTE " + std::to_string(k + 1);
        label(name.c_str(), row);
        if (filled) {
            const int v = chord.notes[static_cast<size_t>(k)];
            draw_cursor_cell(c, interval_text(v), valueX, rowY, s.cursorRow == row, t.textValue, t);
            c.draw_label(songcore::chord_interval_name(v), valueX + 4 * CHAR_W + 8, rowY + 2, t.textParam, 12);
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

    // ── SOUND: what START plays it on; B+UP/DOWN changes it from any row, even while it rings ────
    label("SOUND", CHORD_SOUND_ROW);
    draw_cursor_cell(c, chord_sound_name(s.sound), valueX, rowY, s.cursorRow == CHORD_SOUND_ROW, t.textValue, t);
    if (s.sound == CHORD_SOUND_INST)
        c.draw_label("THE CURRENT INSTRUMENT", valueX + 5 * CHAR_W + 8, rowY + 2, t.textParam, 12);
    rowY += ROW_HEIGHT;

    // ── KEYS: three octaves from the root (C here, as START plays it). The chord's notes are filled,
    //    the song's scale is dotted, the root marked; on this row the key cursor is outlined. ───────
    {
        constexpr int kWhiteW = 22, kWhiteH = 78, kBlackW = 14, kBlackH = 48;
        const int kbX = x + 13, kbY = rowY + 4;
        const bool onKeys = s.cursorRow == CHORD_KEYS_ROW;
        static constexpr bool kBlack[12] = {false, true, false, true, false, false,
                                            true,  false, true, false, true, false};
        bool lit[CHORD_KEY_COUNT] = {};
        for (size_t i = 0; i < chord.notes.size(); ++i)
            if (chord.notes[i] >= 0 && chord.notes[i] < CHORD_KEY_COUNT) lit[chord.notes[i]] = true;
        auto inScale = [&](int k) { return ((s.scaleMask >> (k % 12)) & 1u) != 0; };
        // Each key's white: whites in a row, a black over the line after its white.
        int whiteOf[CHORD_KEY_COUNT] = {};
        for (int k = 0, w = -1; k < CHORD_KEY_COUNT; ++k) {
            if (!kBlack[k % 12]) ++w;
            whiteOf[k] = w;
        }
        auto mark = [&](int k, int kx, int ky, int kw, int kh) {
            if (inScale(k)) c.fill_rect(kx + kw / 2 - 2, ky + kh - 9, 4, 4, lit[k] ? t.background : t.textParam);
            if (k == 0) c.fill_rect(kx + 3, ky + 3, kw - 6, 3, t.background);   // the root
            if (onKeys && k == s.keyCursor) {
                c.stroke_rect(kx - 1, ky - 1, kw + 2, kh + 2, t.rowCursor);
                c.stroke_rect(kx - 2, ky - 2, kw + 4, kh + 4, t.rowCursor);
            }
        };
        for (int k = 0; k < CHORD_KEY_COUNT; ++k) {
            if (kBlack[k % 12]) continue;
            const int kx = kbX + whiteOf[k] * kWhiteW;
            c.fill_rect(kx, kbY, kWhiteW - 2, kWhiteH, lit[k] ? t.textPlayhead : with_alpha(t.textValue, .80f));
            mark(k, kx, kbY, kWhiteW - 2, kWhiteH);
        }
        for (int k = 0; k < CHORD_KEY_COUNT; ++k) {
            if (!kBlack[k % 12]) continue;
            const int kx = kbX + (whiteOf[k] + 1) * kWhiteW - kBlackW / 2 - 1;
            c.fill_rect(kx - 2, kbY, kBlackW + 4, kBlackH + 2, t.background);
            c.fill_rect(kx, kbY, kBlackW, kBlackH, lit[k] ? t.textPlayhead : t.rowEvery4th);
            mark(k, kx, kbY, kBlackW, kBlackH);
        }
        // On KEYS, what A would do on the key under the cursor; elsewhere, what START plays.
        std::string line;
        if (onKeys) {
            const int k = s.keyCursor;
            const bool full = chord.notes.size() >= static_cast<size_t>(songcore::CHORD_MAX_NOTES);
            line = "KEY +" + std::to_string(k) + " " + songcore::chord_interval_name(k) + "    A: " +
                   (k == 0 ? std::string("THE ROOT STAYS") : lit[k] ? std::string("REMOVE IT")
                    : full ? std::string("4 NOTES MAX") : std::string("ADD IT"));
        } else {
            int notes[songcore::CHORD_MAX_NOTES] = {};
            songcore::chord_voicing(songcore::chord_shape(chord), s.voicing, notes);
            line = "START PLAYS:";
            for (int n : notes) line += " " + songcore::note_name(songcore::note_from_midi(60 + n));
        }
        c.draw_label(line, labelX, kbY + kWhiteH + 6, t.textParam, 12);
    }
}

CursorContext ChordModule::cursor_context(const ChordState& s) const {
    switch (s.cursorRow) {
        case CHORD_BANK_ROW: return cc::index_cycle(s.slot / songcore::CHORD_BANK_SIZE, songcore::CHORD_BANKS);
        case CHORD_SLOT_ROW: return cc::index_cycle(s.slot % songcore::CHORD_BANK_SIZE, songcore::CHORD_BANK_SIZE);
        case CHORD_NAME_ROW: {
            // SAVE and LOAD answer a bare A; read-only keeps the cursor box.
            if (s.cursorColumn != CHORD_NAME_COL_NAME) return cc::read_only();
            return cc::index_cycle(songcore::chord_preset_cycle_index(s.chord), songcore::CHORD_PRESET_COUNT);
        }
        case CHORD_VOICING_ROW: return cc::index_cycle(s.voicing, 16);
        case CHORD_SOUND_ROW:   return cc::index_cycle(s.sound, CHORD_SOUND_CHOICES);
        case CHORD_KEYS_ROW:    return cc::read_only();   // A answers it (InputDispatcher::chord_row_action)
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
                                           int cursor_column, const InputAction& action, int sound) const {
    ChordInputResult r;
    // BANK keeps x, SLOT keeps the bank.
    if (cursor_row == CHORD_BANK_ROW || cursor_row == CHORD_SLOT_ROW) {
        if (action.type != ActionType::SET_VALUE) return r;
        constexpr int B = songcore::CHORD_BANK_SIZE, N = songcore::CHORD_BANKS;
        const int bank = cursor_row == CHORD_BANK_ROW ? ((action.value % N) + N) % N : slot / B;
        const int x    = cursor_row == CHORD_SLOT_ROW ? ((action.value % B) + B) % B : slot % B;
        if (bank * B + x != slot) r.newSlot = bank * B + x;
        return r;
    }
    if (cursor_row == CHORD_VOICING_ROW) {
        if (action.type == ActionType::SET_VALUE && action.value != voicing) r.newVoicing = action.value & 0x0F;
        return r;
    }
    if (cursor_row == CHORD_SOUND_ROW) {
        if (action.type == ActionType::SET_VALUE && action.value != sound)
            r.newSound = ((action.value % CHORD_SOUND_CHOICES) + CHORD_SOUND_CHOICES) % CHORD_SOUND_CHOICES;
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
    const int old = chord.notes[static_cast<size_t>(k)];
    int v = action.value < 1 ? 1 : action.value > songcore::CHORD_NOTE_MAX ? songcore::CHORD_NOTE_MAX : action.value;
    // A note the chord already has (the root included) would sound once: step past it, the way the press went.
    const int dir = v >= old ? 1 : -1;
    auto taken = [&](int n) {
        if (n == 0) return true;
        for (size_t i = 0; i < chord.notes.size(); ++i)
            if (static_cast<int>(i) != k && chord.notes[i] == n) return true;
        return false;
    };
    while (taken(v)) {
        v += dir;
        if (v < 1 || v > songcore::CHORD_NOTE_MAX) return r;   // nowhere free that way
    }
    r.modified = old != v;
    chord.notes[static_cast<size_t>(k)] = v;
    return r;
}

}  // namespace pt::ui
