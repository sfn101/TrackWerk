#include "ui/modules/instrument_editor.h"

#include <algorithm>

#include "ui/helpers.h"
#include "ui/instrument_row_layout.h"
#include "ui/studio.h"
#include "ui/style.h"
#include "studio/synth.h"

namespace pt::ui {

using songcore::Instrument;
using songcore::InstrumentType;
using songcore::Note;
using Cell = InstrumentCell;

namespace {

// Column offsets for the TRIPLE rows: three pairs do not fit the two-column grid.
constexpr int TRIPLE_V1 = style::col_x(0, 5);    // first value  (ROOT / VOL), and TYPE's
constexpr int TRIPLE_N2 = style::col_x(0, 10);   // second label (DETUNE / TSP)
constexpr int TRIPLE_V2 = style::col_x(0, 17);
constexpr int TRIPLE_N3 = style::col_x(0, 21);   // third label  (TIC / PAN)
constexpr int TRIPLE_V3 = style::col_x(0, 25);

// TYPE (row 0) and INST PRESET (row 5) share their two action columns, so the words line up.
constexpr int BTN_COL2 = style::col_x(0, 17);    // cursor column 2: TYPE-row LOAD, PRESET-row SAVE
constexpr int BTN_COL3 = style::col_x(0, 23);    // cursor column 3: TYPE-row EDIT, PRESET-row LOAD

// The list layout's two pairs.
constexpr int DUAL_V1 = style::col_x(0, 9);
constexpr int DUAL_N2 = style::col_x(0, 15);
constexpr int DUAL_V2 = style::col_x(0, 24);

// "--" for an unset MIDI byte: −1 sends nothing, 00 is a real program change.
std::string midi_opt(int v) { return v < 0 ? "--" : hex2(v); }

// Null past the slots the instrument carries.
template <typename Ins>
auto* cc_slot(Ins& ins, int slot) {
    return (slot >= 0 && slot < static_cast<int>(ins.midiCC.size()))
               ? &ins.midiCC[static_cast<size_t>(slot)]
               : nullptr;
}

const char* cell_label(Cell cell, int cc_slot_index) {
    static const char* const CC_LABELS[] = {"CC A", "CC B", "CC C", "CC D"};
    switch (cell) {
        case Cell::NAME:         return "NAME";
        case Cell::VOL:          return "VOL";
        case Cell::PAN:          return "PAN";
        case Cell::TSP:          return "TSP";
        case Cell::TIC:          return "TIC";
        case Cell::ROOT:         return "ROOT";
        case Cell::DETUNE:       return "DETUNE";
        case Cell::DRIVE:        return "DRIVE";
        case Cell::FILTER:       return "FILTER";
        case Cell::CRUSH:        return "CRUSH";
        case Cell::FREQ:         return "FREQ";
        case Cell::DOWNSAMPLE:   return "DWNSMPL";
        case Cell::RES:          return "RES";
        case Cell::REV:          return "REV";
        case Cell::DEL:          return "DEL";
        case Cell::EQ:           return "EQ";
        case Cell::PATCH:        return "PATCH";
        case Cell::SLICE:        return "SLICE";
        case Cell::LOOP:         return "LOOP";
        case Cell::START:        return "START";
        case Cell::LOOP_START:   return "LOOP ST";
        case Cell::END:          return "END";
        case Cell::LOOP_END:     return "LOOP END";
        case Cell::REVERSE:      return "REVERSE";
        case Cell::NNA:          return "NNA";
        case Cell::DUP:          return "DUP";
        case Cell::MIDI_CHANNEL: return "CHAN";
        case Cell::MIDI_BANK:    return "BANK";
        case Cell::MIDI_PROGRAM: return "PROG";
        case Cell::MIDI_LENGTH:  return "LEN";
        case Cell::CC_NUMBER:    return CC_LABELS[clamp(cc_slot_index, 0, 3)];
        case Cell::CC_VALUE:     return "VAL";
        case Cell::MIDI_BEND:    return "BEND";
        case Cell::MIDI_CHORD:   return "CHORD CH";
        // drawn by their own rows
        case Cell::NONE:
        case Cell::TYPE:
        case Cell::SOURCE_LOAD:
        case Cell::SOURCE_EDIT:
        case Cell::PRESET_SAVE:
        case Cell::PRESET_LOAD:
        case Cell::STUDIO:
        case Cell::RECORD:
            return "";
    }
    return "";
}

constexpr const char* NNA_NAMES[] = {"CUT", "OFF", "FADE", "CONT"};
constexpr const char* DUP_NAMES[] = {"--", "CUT", "OFF", "FADE"};

const char* on_off(bool v) { return v ? "ON" : "OFF"; }

// The model keeps "off"/"lp"/"fwd" lower-case (project files, presets); the page shows every enum in
// one case, as SLICE already did.
std::string shown_upper(std::string v) {
    for (char& ch : v) if (ch >= 'a' && ch <= 'z') ch = char(ch - 'a' + 'A');
    return v;
}

const char* type_text(const Instrument& ins) {
    switch (ins.instrumentType) {
        case InstrumentType::SOUNDFONT: return "SOUNDFONT";
        case InstrumentType::EXTERNAL:  return "EXTERNAL";
        case InstrumentType::SAMPLER:   break;
    }
    return ins.sampleFilePath && studio::uri_code(ins.sampleFilePath->c_str()) >= 0 ? "SYNTH" : "SAMPLER";
}

std::string cell_text(Cell cell, int cc_slot_index, const InstrumentEditorState& s) {
    const Instrument& ins = s.instrument;
    switch (cell) {
        case Cell::NAME:
            // "______" until something is loaded or named; the generated "INSTxx" is never shown.
            return songcore::instrument_has_default_name(ins) ? "______" : ins.name;
        case Cell::VOL:        return hex2(ins.volume);
        case Cell::PAN:        return hex2(ins.pan);
        case Cell::TSP:        return on_off(ins.transposeEnabled);
        case Cell::TIC:        return hex2(ins.tableTicRate);
        case Cell::ROOT:       return note_name(ins.root);
        case Cell::DETUNE:     return hex2(ins.detune);
        case Cell::DRIVE:      return hex2(ins.drive);
        case Cell::FILTER:     return shown_upper(ins.filterType);
        case Cell::CRUSH:      return hex1(ins.crush);
        case Cell::FREQ:       return hex2(ins.filterCut);
        case Cell::DOWNSAMPLE: return hex1(ins.downsample);
        case Cell::RES:        return hex2(ins.filterRes);
        case Cell::REV:        return hex2(ins.reverbSend);
        case Cell::DEL:        return hex2(ins.delaySend);
        case Cell::PATCH: {
            // "3/128 Acoustic Grand": the 1-based position in the patch list, then its name.
            const std::string num = (s.sfPresetCount > 0) ? std::to_string(s.sfPresetIndex + 1) + "/" +
                                                                std::to_string(s.sfPresetCount)
                                                          : "--";
            return s.sfPresetName.empty() ? num : num + " " + s.sfPresetName;
        }
        case Cell::SLICE:      return slice_modes()[static_cast<size_t>(clamp(ins.slicingMode, 0, 2))];
        case Cell::LOOP:       return shown_upper(ins.loopMode);
        case Cell::START:      return hex2(ins.sampleStart);
        case Cell::LOOP_START: return hex2(ins.loopStart);
        case Cell::END:        return hex2(ins.sampleEnd);
        case Cell::LOOP_END:   return hex2(ins.loopEnd);
        case Cell::REVERSE:    return on_off(ins.reverse);
        case Cell::NNA:        return NNA_NAMES[clamp(ins.nna, 0, 3)];
        case Cell::DUP:        return DUP_NAMES[clamp(ins.dup, 0, 3)];
        // CHAN is stored 0-15 and shown 1-16.
        case Cell::MIDI_CHANNEL: return dec2(clamp(ins.midiChannel, 0, 15) + 1);
        // 14-bit, so four hex digits.
        case Cell::MIDI_BANK:    return ins.midiBank < 0 ? "----" : hex_padded(ins.midiBank, 4);
        case Cell::MIDI_PROGRAM: return midi_opt(ins.midiProgram);
        case Cell::MIDI_LENGTH:  return hex2(ins.midiLen);
        // Semitones, in decimal like the device's own menu, so the two can be set alike.
        case Cell::MIDI_BEND:    return dec2(ins.midiBendRange);
        case Cell::MIDI_CHORD:   return std::to_string(ins.midiChordChannels);
        case Cell::CC_NUMBER: {
            const auto* slot = cc_slot(ins, cc_slot_index);
            return slot ? midi_opt(slot->cc) : "";
        }
        case Cell::CC_VALUE: {
            const auto* slot = cc_slot(ins, cc_slot_index);
            return slot ? midi_opt(slot->value) : "";
        }
        // EQ has its own painter; the rest are drawn by their own rows
        case Cell::EQ:
        case Cell::NONE:
        case Cell::TYPE:
        case Cell::SOURCE_LOAD:
        case Cell::SOURCE_EDIT:
        case Cell::PRESET_SAVE:
        case Cell::PRESET_LOAD:
        case Cell::STUDIO:
        case Cell::RECORD:
            return "";
    }
    return "";
}

}  // namespace

std::string instrument_cell_label(Cell cell, int cc) { return cell_label(cell, cc); }
std::string instrument_cell_text(Cell cell, int cc, const InstrumentEditorState& s) {
    // The column holds eight small letters beside TYPE.
    if (cell == Cell::TYPE && s.instrument.instrumentType == InstrumentType::SOUNDFONT) return "SF2";
    return cell == Cell::TYPE ? type_text(s.instrument) : cell_text(cell, cc, s);
}

// ─── Draw ────────────────────────────────────────────────────────────────────────────────────────

void InstrumentEditorModule::draw(Canvas& c, int x, int y, const InstrumentEditorState& s) const {
    const Theme&         t    = s.theme;
    const Instrument&    ins  = s.instrument;
    const InstrumentType type = ins.instrumentType;

    c.surface_rect(x, y, WIDTH, HEIGHT, t.background);
    style::title_ground(c, x, y, WIDTH, t);

    const int nameX  = x + 10;
    const int valueX = x + DUAL_V1;

    int rowY = y + TEXT_PADDING;

    const std::string title = "INSTRUMENT " + hex2(ins.id);
    c.draw_text(title, nameX, rowY, t.textTitle, CHAR_SPACING, FONT_SCALE);
    // The instrument's colour (PHRASE and the pool use it too): filled when it has a sound.
    {
        const Argb ink = inst_color(t, ins.id);
        const int chipX = nameX + Canvas::text_width(title, CHAR_SPACING, FONT_SCALE) + 10;
        if (songcore::instrument_is_free(ins)) c.stroke_rect(chipX, rowY, 12, 12, with_alpha(ink, .7f));
        else c.fill_rect(chipX, rowY, 12, 12, ink);
    }
    rowY = y + style::BODY_TOP;

    const int rows = instrument_row_count(type);
    // 17 rows stand above the key bar. With 18, the three headings give up a third of a row each.
    const auto height = [&](int row) {
        return rows > 17 && instrument_row(type, row).kind == InstrumentRowKind::SPACER ? ROW_HEIGHT * 2 / 3 : ROW_HEIGHT;
    };
    for (int row = 0; row < rows; rowY += height(row), ++row) {
        const InstrumentRow r     = instrument_row(type, row);
        const int           textY = rowY + TEXT_PADDING;
        const auto on = [&](int i) {
            return s.cursorRow == row && s.cursorColumn == instrument_row_column(r.kind, i);
        };
        const auto pair = [&](int i, int label_x, int value_x) {
            draw_cell(c, label_x, value_x, textY, r.cells[i], r.ccSlot, on(i), s);
        };

        // A CC row past the slots the instrument carries stays blank.
        if (r.ccSlot >= static_cast<int>(ins.midiCC.size())) continue;

        switch (r.kind) {
            case InstrumentRowKind::NAME:
                draw_type_load_row(c, x, rowY, nameX, ins, s.cursorRow, s.cursorColumn, row, t);
                break;
            case InstrumentRowKind::SOURCE:
                draw_section_source_row(c, x, rowY, nameX, s.cursorRow, s.cursorColumn, row, t);
                break;
            case InstrumentRowKind::SINGLE:
                pair(0, nameX, valueX);
                break;
            case InstrumentRowKind::DUAL:
                pair(0, nameX, valueX);
                pair(1, x + DUAL_N2, x + DUAL_V2);
                break;
            case InstrumentRowKind::TRIPLE:
                pair(0, nameX, x + TRIPLE_V1);
                pair(1, x + TRIPLE_N2, x + TRIPLE_V2);
                pair(2, x + TRIPLE_N3, x + TRIPLE_V3);
                break;
            case InstrumentRowKind::SPACER: {
                const auto& path = s.instrument.sampleFilePath;
                const char* chord = path && std::string(r.section) == "SAMPLE" ? synth_chord_note(studio::uri_code(path->c_str()), s.instrument.studioSynthParams) : nullptr;
                const int right = x + WIDTH - SIDE_SPACER, chordX = chord ? right - 8 - style::small_w(chord) : right;
                style::section(c, nameX, rowY, chord ? chordX - 8 : right, r.section, t);
                if (chord) style::small(c, chord, chordX, rowY + 5, t.textParam);
                break;
            }
        }
    }

    // Status messages are the global overlay's, drawn on the visualizer header.
}

// ─── Draw helpers ────────────────────────────────────────────────────────────────────────────────

// ⚠️ No row background on this screen: the cursor is the cell, and the label beside it takes
// `cursor_mark_ink`. A label is filled only where the cursor can land on it.

void InstrumentEditorModule::draw_cell(Canvas& c, int label_x, int value_x, int text_y, Cell cell,
                                       int cc_slot_index, bool is_cursor,
                                       const InstrumentEditorState& s) const {
    const Theme& t = s.theme;
    if (cell == Cell::STUDIO || cell == Cell::RECORD) {
        style::action(c, cell == Cell::RECORD ? "RECORD" : "STUDIO", label_x, text_y - TEXT_PADDING, is_cursor, t);
        return;
    }
    c.draw_text(cell_label(cell, cc_slot_index), label_x, text_y,
                is_cursor ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING, FONT_SCALE);
    // The shared EQ-cell painter: "--" when unassigned, ">" for "opens the editor".
    if (cell == Cell::EQ) {
        draw_eq_cell(c, value_x, text_y, s.instrument.eqSlot, is_cursor, t);
        return;
    }
    std::string value = cell_text(cell, cc_slot_index, s);
    if (cell == Cell::NAME) {   // 19 letters fit; a longer name walks while the cursor is on it
        constexpr int CELLS = (WIDTH - DUAL_V1) / CHAR_W;
        value = is_cursor ? c.marquee(value, CELLS) : Canvas::clip_text(value, CELLS);
    }
    draw_cursor_cell(c, value, value_x, text_y, is_cursor, t.textValue, t);
}

void InstrumentEditorModule::draw_type_load_row(Canvas& c, int x, int y, int name_x,
                                                const Instrument& ins, int cursor_row,
                                                int cursor_column, int this_row,
                                                const Theme& t) const {
    const int  textY = y + TEXT_PADDING;
    const bool onRow = (cursor_row == this_row);

    const InstrumentType type = ins.instrumentType;

    const bool c1 = onRow && cursor_column == 1;
    const bool c2 = onRow && cursor_column == 2;
    const bool c3 = onRow && cursor_column == 3;

    const char* typeText = type_text(ins);

    c.draw_text("TYPE", name_x, textY, c1 ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING, FONT_SCALE);
    draw_cursor_cell(c, typeText, x + TRIPLE_V1, textY, c1, t.textValue, t);

    // Drawn only where the type has them, which is also where the cursor stops.
    if (instrument_cell_at(type, this_row, 2) == Cell::SOURCE_LOAD) {
        style::action(c, "LOAD", x + BTN_COL2, y, c2, t);
    }
    if (instrument_cell_at(type, this_row, 3) == Cell::SOURCE_EDIT) {
        style::action(c, "EDIT", x + BTN_COL3, y, c3, t);
    }
}

void InstrumentEditorModule::draw_section_source_row(Canvas& c, int x, int y, int name_x,
                                                     int cursor_row, int cursor_column, int this_row,
                                                     const Theme& t) const {
    const int  textY = y + TEXT_PADDING;
    const bool onRow = (cursor_row == this_row);

    // INST PRESET: SAVE / LOAD a .pti, under TYPE's LOAD / EDIT.
    c.draw_text("INST PRESET", name_x, textY, onRow ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING,
                FONT_SCALE);
    style::action(c, "SAVE", x + BTN_COL2, y, onRow && cursor_column == 2, t);
    style::action(c, "LOAD", x + BTN_COL3, y, onRow && cursor_column == 3, t);
}

// ─── Cursor context ──────────────────────────────────────────────────────────────────────────────

// A MIDI byte that can be OFF (−1): A on empty inserts 0, A+B deletes back to −1.
static CursorContext midi_opt_context(int current, int max) {
    return cc::hex_byte(current, /*min=*/0, /*max=*/max, /*empty_value=*/-1,
                        /*can_delete=*/current >= 0, /*can_insert=*/current < 0);
}


CursorContext InstrumentEditorModule::cursor_context(const InstrumentEditorState& s) const {
    const Instrument&   ins  = s.instrument;
    const InstrumentRow r    = instrument_row(ins.instrumentType, s.cursorRow);
    const Cell          cell = instrument_cell_at(ins.instrumentType, s.cursorRow, s.cursorColumn);

    switch (cell) {
        case Cell::NONE:
            return cc::none();

        // Read-only to the generic handlers: the dispatcher owns TYPE, NAME and the buttons.
        case Cell::TYPE:
        case Cell::SOURCE_LOAD:
        case Cell::SOURCE_EDIT:
        case Cell::NAME:
        case Cell::PRESET_SAVE:
        case Cell::PRESET_LOAD:
        case Cell::STUDIO:
        case Cell::RECORD:
            return cc::read_only();

        case Cell::ROOT: {
            const bool empty = (ins.root == Note::EMPTY());
            return cc::note(empty ? 0 : songcore::note_to_midi(ins.root), empty);
        }
        case Cell::DETUNE: return cc::plain_byte(ins.detune, 0x80);
        case Cell::TIC:    return cc::plain_byte(ins.tableTicRate, 0x06);
        case Cell::VOL:    return cc::plain_byte(ins.volume, 0xFF);
        case Cell::TSP:    return cc::toggle_binary(ins.transposeEnabled);
        case Cell::PAN:    return cc::plain_byte(ins.pan, 0x80);

        case Cell::PATCH: {
            // The SF2's own list length; 0 with no SoundFont.
            const int maxIdx = (s.sfPresetCount - 1) < 0 ? 0 : (s.sfPresetCount - 1);
            return cc::hex_byte(s.sfPresetIndex, 0, maxIdx);
        }

        case Cell::DRIVE:      return cc::plain_byte(ins.drive, 0x00);
        case Cell::FILTER:     return cc::toggle_ternary(ins.filterType, filter_types());
        case Cell::CRUSH:      return cc::hex_nibble(ins.crush, /*def=*/0);
        case Cell::FREQ:       return cc::plain_byte(ins.filterCut, 0x00);
        case Cell::DOWNSAMPLE: return cc::hex_nibble(ins.downsample, /*def=*/0);
        case Cell::RES:        return cc::plain_byte(ins.filterRes, 0x00);
        case Cell::REV:        return cc::plain_byte(ins.reverbSend, 0x00);
        case Cell::DEL:        return cc::plain_byte(ins.delaySend, 0x00);

        case Cell::EQ:         return cc::eq_slot(ins.eqSlot);

        case Cell::SLICE:
            return cc::toggle_ternary(slice_modes()[static_cast<size_t>(clamp(ins.slicingMode, 0, 2))],
                                      slice_modes());

        case Cell::LOOP: {
            CursorContext c = cc::toggle_ternary(ins.loopMode, loop_modes());
            // A ceiling keeps `loop_modes()` the one list; a saved `osc` still reads `osc`, and the
            // cursor can step out of it but not back.
            if (!s.allowOscLoop) c.maxValue = static_cast<int>(loop_modes().size()) - 2;
            return c;
        }
        // ⚠️ START and END are not bounded against each other: a HEX_BYTE wraps at its limits, so a
        // floor would fling END to FF mid-trim. An inverted pair has a defined sound.
        case Cell::START:      return cc::plain_byte(ins.sampleStart, 0x00);
        case Cell::LOOP_START: return cc::plain_byte(ins.loopStart, 0x00);
        case Cell::END:        return cc::plain_byte(ins.sampleEnd, 0xFF);
        case Cell::LOOP_END:   return cc::plain_byte(ins.loopEnd, 0xFF);
        case Cell::REVERSE:    return cc::toggle_binary(ins.reverse);
        case Cell::NNA:
        case Cell::DUP: {
            CursorContext c = cc::enum_cycle(cell == Cell::NNA ? ins.nna : ins.dup, 4);
            c.defaultValue  = 0;
            return c;
        }

        // Steps the stored 0-15, wrapping as the wire does.
        case Cell::MIDI_CHANNEL:
            return cc::hex_byte(clamp(ins.midiChannel, 0, 15), 0, 15, -1, false, false, false, /*def=*/0);
        case Cell::MIDI_BANK: {
            // 14-bit, so the large step is a whole MSB.
            CursorContext c = midi_opt_context(ins.midiBank, 16383);
            c.largeStep     = 128;
            return c;
        }
        case Cell::MIDI_PROGRAM: return midi_opt_context(ins.midiProgram, 127);
        // LEN 00 is gate-to-next, a mode, not empty: A+B resets to it.
        case Cell::MIDI_LENGTH:  return cc::plain_byte(ins.midiLen, 0x00);
        case Cell::MIDI_BEND: {
            CursorContext c = cc::hex_byte(ins.midiBendRange, songcore::MIDI_BEND_RANGE_MIN,
                                           songcore::MIDI_BEND_RANGE_MAX, -1, false, false, false,
                                           songcore::MIDI_BEND_RANGE_DEFAULT);
            c.largeStep = 12;   // an octave
            return c;
        }
        case Cell::MIDI_CHORD: {
            CursorContext c = cc::hex_byte(ins.midiChordChannels, 1, songcore::CHORD_MAX_NOTES, -1, false, false, false, 1);
            c.largeStep = 1;
            return c;
        }
        case Cell::CC_NUMBER: {
            const auto* slot = cc_slot(ins, r.ccSlot);
            return slot ? midi_opt_context(slot->cc, 127) : cc::none();
        }
        case Cell::CC_VALUE: {
            const auto* slot = cc_slot(ins, r.ccSlot);
            return slot ? midi_opt_context(slot->value, 127) : cc::none();
        }
    }
    return cc::none();
}

// ─── What the cursor is standing on, by NAME ─────────────────────────────────────────────────────

songcore::MapTarget InstrumentEditorModule::map_target(const InstrumentEditorState& s) const {
    using songcore::MapDestId;
    switch (instrument_cell_at(s.type(), s.cursorRow, s.cursorColumn)) {
        case Cell::DETUNE:     return {MapDestId::INS_DETUNE, 0};
        // On EXTERNAL: velocity and CC 10, the two that survive the cable.
        case Cell::VOL:        return {MapDestId::INS_VOL, 0};
        case Cell::PAN:        return {MapDestId::INS_PAN, 0};
        case Cell::DRIVE:      return {MapDestId::INS_DRIVE, 0};
        case Cell::CRUSH:      return {MapDestId::INS_CRUSH, 0};
        case Cell::FREQ:       return {MapDestId::INS_CUT, 0};
        case Cell::DOWNSAMPLE: return {MapDestId::INS_DWN, 0};
        case Cell::RES:        return {MapDestId::INS_RES, 0};
        case Cell::REV:        return {MapDestId::INS_REV, 0};
        case Cell::DEL:        return {MapDestId::INS_DLY, 0};

        // Switches, modes, slots and boundaries — nothing a knob sweeps.
        case Cell::NONE:
        case Cell::TYPE:
        case Cell::SOURCE_LOAD:
        case Cell::SOURCE_EDIT:
        case Cell::NAME:
        case Cell::PRESET_SAVE:
        case Cell::PRESET_LOAD:
        case Cell::STUDIO:
        case Cell::RECORD:
        case Cell::TSP:
        case Cell::TIC:
        case Cell::ROOT:
        case Cell::FILTER:
        case Cell::EQ:
        case Cell::PATCH:
        case Cell::SLICE:
        case Cell::LOOP:
        case Cell::START:
        case Cell::LOOP_START:
        case Cell::END:
        case Cell::LOOP_END:
        case Cell::REVERSE:
        case Cell::NNA:
        case Cell::DUP:
        case Cell::MIDI_CHANNEL:
        case Cell::MIDI_BANK:
        case Cell::MIDI_PROGRAM:
        case Cell::MIDI_LENGTH:
        case Cell::MIDI_BEND:
        case Cell::MIDI_CHORD:
        case Cell::CC_NUMBER:
        case Cell::CC_VALUE:
            return {};
    }
    return {};
}

// ─── Input ───────────────────────────────────────────────────────────────────────────────────────

InstrumentInputResult InstrumentEditorModule::handle_input(Instrument& ins, int row, int col,
                                                           const InputAction& action) const {
    InstrumentInputResult r;
    r.modified = (action.type != ActionType::NONE);

    const bool isSet = (action.type == ActionType::SET_VALUE);
    const int  v     = action.value;

    const auto b255 = [&](int& field) { if (isSet) field = clamp(v, 0, 255); };
    const auto b15  = [&](int& field) { if (isSet) field = clamp(v, 0, 15); };
    const auto flag = [&](bool& field) { if (isSet) field = (v == 1); };
    const auto pick = [&](std::string& field, const std::vector<std::string>& list) {
        if (isSet && v >= 0 && v < static_cast<int>(list.size())) field = list[static_cast<size_t>(v)];
    };
    const auto optional = [&](int& field, int max) { apply_optional_byte(field, max, action); };

    const int ccSlot = instrument_row(ins.instrumentType, row).ccSlot;

    switch (instrument_cell_at(ins.instrumentType, row, col)) {
        case Cell::ROOT:
            if (isSet) ins.root = songcore::note_from_midi(v);
            else if (action.type == ActionType::DELETE) ins.root = Note::C4();
            break;
        case Cell::DETUNE:     b255(ins.detune);       break;
        case Cell::TIC:        b255(ins.tableTicRate); break;
        case Cell::VOL:        b255(ins.volume);       break;
        case Cell::TSP:        flag(ins.transposeEnabled); break;
        case Cell::PAN:        b255(ins.pan);          break;

        // Only the engine has read the SF2's list, so the dispatcher resolves index `v`.
        case Cell::PATCH:
            if (isSet) {
                r.presetIndexChanged = true;
                r.presetIndex        = v;
            }
            break;

        case Cell::DRIVE:      b255(ins.drive);                    break;
        case Cell::FILTER:     pick(ins.filterType, filter_types()); break;
        case Cell::CRUSH:      b15(ins.crush);                     break;
        case Cell::FREQ:       b255(ins.filterCut);                break;
        case Cell::DOWNSAMPLE: b15(ins.downsample);                break;
        case Cell::RES:        b255(ins.filterRes);                break;
        case Cell::REV:        b255(ins.reverbSend);               break;
        case Cell::DEL:        b255(ins.delaySend);                break;
        case Cell::EQ:         optional(ins.eqSlot, 127);          break;
        case Cell::SLICE:      if (isSet) ins.slicingMode = clamp(v, 0, 2); break;
        case Cell::LOOP:       pick(ins.loopMode, loop_modes());   break;
        case Cell::START:      b255(ins.sampleStart);              break;
        case Cell::LOOP_START: b255(ins.loopStart);                break;
        case Cell::END:        b255(ins.sampleEnd);                break;
        case Cell::LOOP_END:   b255(ins.loopEnd);                  break;
        case Cell::REVERSE:    flag(ins.reverse);                  break;
        case Cell::NNA:        if (isSet) ins.nna = clamp(v, 0, 3); break;
        case Cell::DUP:        if (isSet) ins.dup = clamp(v, 0, 3); break;

        case Cell::MIDI_CHANNEL: if (isSet) ins.midiChannel = clamp(v, 0, 15); break;  // stored 0-15
        case Cell::MIDI_BANK:    optional(ins.midiBank, 16383);   break;
        case Cell::MIDI_PROGRAM: optional(ins.midiProgram, 127);  break;
        case Cell::MIDI_LENGTH:  b255(ins.midiLen);               break;
        case Cell::MIDI_BEND:
            if (isSet) ins.midiBendRange = clamp(v, songcore::MIDI_BEND_RANGE_MIN, songcore::MIDI_BEND_RANGE_MAX);
            break;
        case Cell::MIDI_CHORD:
            if (isSet) ins.midiChordChannels = clamp(v, 1, songcore::CHORD_MAX_NOTES);
            break;
        case Cell::CC_NUMBER:
            if (auto* slot = cc_slot(ins, ccSlot)) optional(slot->cc, 127);
            break;
        case Cell::CC_VALUE:
            if (auto* slot = cc_slot(ins, ccSlot)) optional(slot->value, 127);
            break;

        // The dispatcher's: host verbs, not field writes.
        case Cell::NONE:
        case Cell::TYPE:
        case Cell::SOURCE_LOAD:
        case Cell::SOURCE_EDIT:
        case Cell::NAME:
        case Cell::PRESET_SAVE:
        case Cell::PRESET_LOAD:
        case Cell::STUDIO:
        case Cell::RECORD:
            break;
    }
    return r;
}

}  // namespace pt::ui
