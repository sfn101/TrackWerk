#include "ui/screens_dx_parts.h"

#include <algorithm>

#include "ui/helpers.h"
#include "ui/instrument_row_layout.h"
#include "ui/modules/instrument_editor.h"
#include "ui/modules/modulation.h"
#include "ui/song_pointer.h"
#include "ui/studio.h"

namespace pt::ui {

using Cell = InstrumentCell;

// The page has room for the whole word where the earlier look's rows did not.
std::string dx_instrument_label(Cell cell, int ccSlot) {
    switch (cell) {
        case Cell::TYPE:         return "TYPE";
        case Cell::VOL:          return "VOLUME";
        case Cell::TSP:          return "TRANSPOSE";
        case Cell::DOWNSAMPLE:   return "DOWNSAMPLE";
        case Cell::REV:          return "REVERB";
        case Cell::DEL:          return "DELAY";
        case Cell::MIDI_CHANNEL: return "CHANNEL";
        case Cell::MIDI_PROGRAM: return "PROGRAM";
        case Cell::MIDI_LENGTH:  return "LENGTH";
        case Cell::CC_VALUE:     return "VALUE";
        default:                 return instrument_cell_label(cell, ccSlot);
    }
}

// The words of the cells that open something; null for a value.
const char* dx_instrument_button(Cell cell) {
    switch (cell) {
        case Cell::SOURCE_LOAD: case Cell::PRESET_LOAD: return "LOAD";
        case Cell::SOURCE_EDIT: return "EDIT";
        case Cell::PRESET_SAVE: return "SAVE";
        case Cell::STUDIO:      return "STUDIO";
        case Cell::RECORD:      return "RECORD";
        default:                return nullptr;
    }
}

// How far along its range a value is; negative where a bar says nothing.
float dx_instrument_fraction(Cell cell, int ccSlot, const songcore::Instrument& ins) {
    switch (cell) {
        case Cell::VOL:        return float(ins.volume) / 255.f;
        case Cell::PAN:        return float(ins.pan) / 255.f;
        case Cell::DETUNE:     return float(ins.detune) / 255.f;
        case Cell::DRIVE:      return float(ins.drive) / 255.f;
        case Cell::CRUSH:      return float(ins.crush) / 15.f;
        case Cell::DOWNSAMPLE: return float(ins.downsample) / 15.f;
        case Cell::FREQ:       return float(ins.filterCut) / 255.f;
        case Cell::RES:        return float(ins.filterRes) / 255.f;
        case Cell::REV:        return float(ins.reverbSend) / 255.f;
        case Cell::DEL:        return float(ins.delaySend) / 255.f;
        case Cell::START:      return float(ins.sampleStart) / 255.f;
        case Cell::END:        return float(ins.sampleEnd) / 255.f;
        case Cell::LOOP_START: return float(ins.loopStart) / 255.f;
        case Cell::LOOP_END:   return float(ins.loopEnd) / 255.f;
        case Cell::CC_VALUE:
            return ccSlot >= 0 && ccSlot < static_cast<int>(ins.midiCC.size()) ? float(std::max(0, ins.midiCC[static_cast<size_t>(ccSlot)].value)) / 127.f : -1.f;
        default:               return -1.f;
    }
}

namespace {

// The instrument's mods beside its settings, for reading only.
void draw_mods(Canvas& c, const DxLook& l, const ThemeParts& p, const songcore::Instrument& ins, int x, int y, int right, int track) {
    c.fill_rect(x, y, 1, l.px(400), l.empty_ink());
    x += l.px(12);
    p.text(c, l, "MODS", x, y, ground_ink(l.pal), 12);
    p.text(c, l, "VIEW", right - p.text_width(l, "VIEW", 12), y, l.label_ink(), 12);
    for (int i = 0; i < static_cast<int>(ins.modSlots.size()); ++i) {
        const songcore::ModSlot& m = ins.modSlots[static_cast<size_t>(i)];
        const bool on = m.type != songcore::ModType::NONE;
        const int my = y + l.px(24) + i * l.px(47);
        p.text(c, l, std::to_string(i + 1), x, my, l.label_ink(), 12);
        p.text(c, l, on ? mod_row_value(m, 0, i) : "OFF", x + l.px(18), my, on ? ground_ink(l.pal) : l.label_ink(), 12);
        if (!on) continue;
        const std::string dest = mod_row_value(m, 1, i), amount = hex2(m.amount);
        p.text(c, l, dest, right - p.text_width(l, dest, 12), my, l.label_ink(), 12);
        p.meter(c, l, x + l.px(18), my + l.px(18), right - x - l.px(60), l.px(8), float(m.amount) / 255.f, track);
        p.text(c, l, amount, right - p.text_width(l, amount, 18), my + l.px(15), ground_ink(l.pal), 18);
    }
}

}  // namespace

void draw_instrument_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    if (p.page(c, l, s, DxPage::INSTRUMENT)) return;
    const songcore::Instrument& ins = s.project->instruments[static_cast<size_t>(s.currentInstrument)];
    const songcore::InstrumentType type = ins.instrumentType;
    const int track = std::max(0, pointer_track(s));
    const Rect r = p.frame(c, l, "INSTRUMENT " + hex2(ins.id), s.settings.navSongRelative ? pointer_track(s) : -1, sidebar_info(s, 3));

    InstrumentEditorState is{ins};
    is.sfPresetName  = s.sfPresetName;
    is.sfPresetCount = s.sfPresetCount;
    is.sfPresetIndex = s.sfPresetIndex;

    const int right = r.x + r.w - (l.wide ? l.px(226) : 0), cw = (right - r.x + l.px(8)) / 3, w = cw - l.px(16), h = l.px(25);
    for (int row = 0; row < instrument_grid_rows(type); ++row) {
        const InstrumentGridRow& g = instrument_grid_row(type, row);
        const int y = r.y + l.px(2) + row * l.px(406) / std::max(14, instrument_grid_rows(type));
        if (g.section) {
            const char* chord = ins.sampleFilePath && std::string(g.section) == "SAMPLE"
                                    ? synth_chord_note(studio::uri_code(ins.sampleFilePath->c_str()), ins.studioSynthParams) : nullptr;
            const int cw = chord ? p.text_width(l, chord, 12) + l.px(16) : 0;   // it ends the header's line
            p.section(c, l, g.section, r.x, y + l.px(9), right - r.x - cw, track);
            if (chord) p.text(c, l, chord, right - cw + l.px(8), y + l.px(9), l.label_ink(), 12);
            continue;
        }
        for (int i = 0; i < 3; ++i) {
            const Cell cell = g.cells[i];
            const int x = r.x + i * cw;
            if (cell == Cell::NONE) {
                if (i == 0 && g.cells[1] == Cell::PRESET_SAVE) p.control(c, l, "PRESET", "", x, y, w, -1.f, false, track);
                continue;
            }
            const InstrumentCursor at = instrument_grid_cursor(type, cell, g.ccSlot);
            const bool cursor = at.row == s.instrumentCursorRow && at.column == s.instrumentCursorColumn;
            if (const char* word = dx_instrument_button(cell)) { p.button(c, l, word, x, y, w, h, cursor, track); continue; }
            std::string value = cell == Cell::EQ ? (ins.eqSlot < 0 ? "--" : hex2(ins.eqSlot)) : instrument_cell_text(cell, g.ccSlot, is);
            if (cell == Cell::NAME || cell == Cell::PATCH) {   // the rest of the row, from the second column
                p.control(c, l, dx_instrument_label(cell, g.ccSlot), "", x, y, w, -1.f, false, track);
                const int room = right - x - cw - l.px(4), size = p.text_width(l, value, 18) > room ? 12 : 18;   // a long one in the small letters
                const int cells = room / l.px(size == 18 ? 17 : 12);
                value = cursor ? c.marquee(value, cells) : Canvas::clip_text(value, cells);
                p.cell(c, l, value, x + cw, y + l.px(3), p.text_width(l, value, size) + l.px(8), l.px(19), cursor ? CellState::CURSOR : CellState::NORMAL, track);
                continue;
            }
            p.control(c, l, dx_instrument_label(cell, g.ccSlot), value, x, y, w, dx_instrument_fraction(cell, g.ccSlot, ins), cursor, track);
        }
    }
    if (l.wide) draw_mods(c, l, p, ins, right + l.px(16), r.y + l.px(2), r.x + r.w - l.px(10), track);
}

}  // namespace pt::ui
