// POCKET's SONG, CHAIN, PHRASE, INSTRUMENT and MIXER (theme_pocket.h), placed as in the approved drawings
// (specs/themes/pages16-4-pocket.png, final16-4-pocket.png, screens19-*).

#include <algorithm>
#include <cctype>
#include <cmath>

#include "songcore/effects.h"
#include "songcore/traversal.h"
#include "studio/synth.h"
#include "studio/folder_synth.h"
#include "studio/synth_groups.h"
#include "ui/sample_granular_ui.h"
#include "ui/app_state.h"
#include "ui/helpers.h"
#include "ui/mixer_cell_layout.h"
#include "ui/modules/instrument_editor.h"
#include "ui/modules/mixer.h"
#include "ui/modules/modulation.h"
#include "ui/modules/oscilloscope.h"
#include "ui/parts_dx.h"
#include "ui/screens_dx_parts.h"
#include "ui/song_pointer.h"
#include "ui/studio.h"
#include "ui/studio_sheet.h"
#include "ui/studio_synth_picker.h"
#include "ui/themes/theme_pocket.h"

namespace pt::ui {

namespace {
constexpr int X = 18, ROW_H = 18;   // the first column, and a cell of SONG and CHAIN (rows are 20 apart)

int transpose_at(const songcore::Chain& ch, int i) {
    return i < static_cast<int>(ch.transposeValues.size()) ? static_cast<int8_t>(ch.transposeValues[static_cast<size_t>(i)]) : 0;
}

// A chain or phrase number in SONG and CHAIN. pad: the first of a run stands on a block.
void ref(const PocketPen& d, int x, int y, int w, const std::string& s, CellState st, bool pad) {
    const bool cur = st == CellState::CURSOR;
    if (cur) d.cursor(x, y, w, ROW_H + 1, 4);
    else if (st == CellState::SELECTED) d.rr(x, y, w, ROW_H, 4, d.tint(.3f));
    if (s.empty()) { cur ? d.r(x + w / 2 - 4, y + ROW_H / 2 - 1, 8, 2, d.bg) : d.none(x, w, y, ROW_H); return; }
    if (st == CellState::HOLLOW) { d.rr(x, y, w, ROW_H, 4, d.dim); d.rr(x + 1, y + 1, w - 2, ROW_H - 2, 3, d.bg); pad = false; }
    else if (pad && !cur && st != CellState::SELECTED) d.rr(x, y, w, ROW_H, 4, PocketPen::mix(d.bg, d.ink, .16f));
    d.v(s, x + (w - PocketPen::vw(s)) / 2, y, ROW_H, cur ? d.bg : pad || st == CellState::SELECTED ? d.ink : d.soft);
}

void number(const PocketPen& d, const std::string& s, int w, int row, int y, bool playing, bool lead = true) {
    if (playing) d.playing(X, y + 1, w, ROW_H - 2, lead);
    d.lc(s, X, w, y + (ROW_H - 12) / 2, playing ? d.bg : row % 4 ? d.soft : d.ink);
}

// The phrase a chain row plays, beside SONG and CHAIN: read only.
void phrase_panel(const PocketPen& d, const AppState& s, int phrase, int px, int right, bool wide) {
    d.rr(px - 8, 68, right - px + 8, 338, 6, d.pan);
    d.l(phrase >= 0 ? "Phrase " + hex2(phrase) : "Phrase", px, 71, d.ink);
    d.lr("view only", right - 6, 71, d.soft);
    const int c0 = px + (wide ? 28 : 36), c1 = px + (wide ? 90 : 108), c2 = px + (wide ? 134 : 168), f0 = px + 184, fp = (right - f0) / 3;
    d.l("Note", c0, 86, d.soft);
    d.l("Vol", c1, 86, d.soft);
    d.l("Inst", c2, 86, d.soft);
    if (wide) for (int f = 0; f < 3; ++f) d.l("FX" + std::to_string(f + 1), f0 + f * fp, 86, d.soft);
    const bool known = phrase >= 0 && phrase < static_cast<int>(s.project->phrases.size());
    for (int i = 0; i < 16; ++i) {
        const int y = 101 + i * 19;
        d.lc(hex1(i), px, 16, y + 3, i % 4 ? d.soft : d.ink);
        const songcore::PhraseStep* st = known ? &s.project->phrases[static_cast<size_t>(phrase)].steps[static_cast<size_t>(i)] : nullptr;
        if (st && st->note.pitch != -1) {
            d.v(songcore::note_name(st->note), c0, y, 18, d.ink);
            d.v(hex2(st->volume), c1, y, 18, d.soft);
            d.v(hex2(st->instrument), c2, y, 18, d.soft);
        } else {
            d.none(c0, 36, y, 18);
            d.none(c1, 24, y, 18);
            d.none(c2, 24, y, 18);
        }
        if (!wide) continue;
        const int fx[3][2] = {{st ? st->fx1Type : 0, st ? st->fx1Value : 0}, {st ? st->fx2Type : 0, st ? st->fx2Value : 0}, {st ? st->fx3Type : 0, st ? st->fx3Value : 0}};
        for (int f = 0; f < 3; ++f) {
            const int x = f0 + f * fp;
            if (!fx[f][0]) { d.none(x, 24, y, 18); continue; }
            d.l(songcore::effect_name(fx[f][0]), x, y + 3, d.ink);
            d.v(hex2(fx[f][1]), x + 36, y, 18, d.soft);
        }
    }
}

float scale_of_gain(float g) { return (std::clamp(20.f * std::log10(std::max(g, .00001f)), -42.f, 6.f) + 42.f) / 48.f; }
}  // namespace

bool PocketTheme::page(Canvas& c, const DxLook& l, const AppState& s, DxPage which) const {
    if (which == DxPage::SOUNDS) return sounds(c, s, l);
    if (which == DxPage::SYNTHS) return synths(c, s, l);
    if (!s.project) return false;
    Canvas::OriginScope at(c, c.origin_x() + shift(l));
    const Head kept = head_;
    switch (which) {
        case DxPage::SONG:
            song(c, s, l);
            if (s.themePicker.isOpen) head_ = kept;   // the picker's small picture, not the page
            break;
        case DxPage::CHAIN:      chain(c, s, l); break;
        case DxPage::PHRASE:     phrase(c, s, l); break;
        case DxPage::INSTRUMENT: instrument(c, s, l); break;
        case DxPage::MIXER:      mixer(c, s, l); break;
        default: return false;
    }
    return true;
}

void PocketTheme::song(Canvas& c, const AppState& s, const DxLook& l) const {
    const PocketPen d(c, l);
    const auto& tracks = s.project->tracks;
    const int R = DESIGN_W - 122, first = std::clamp(s.songScrollPosition, 0, 256 - 16), here = s.cursorColumn - 1;
    const auto id_at = [&](int row, int t) {
        const auto& refs = tracks[static_cast<size_t>(t)].chainRefs;
        return row >= 0 && row < static_cast<int>(refs.size()) ? refs[static_cast<size_t>(row)] : -1;
    };
    {
        Canvas::OriginScope back(c, c.origin_x() - shift(l));
        shell(c, l, "SONG", sidebar_info(s, 0), false, false, "");
    }
    const int under = here >= 0 && here < 8 ? id_at(s.cursorRow, here) : -1;
    show(c, l, (here >= 0 ? "Chain, row " : "Row ") + hex2(s.cursorRow), here < 0 ? hex2(s.cursorRow) : under < 0 ? "--" : hex2(under));

    // Square: eight wide columns. Wide: columns for sixteen tracks, and the chain under the cursor beside them.
    const bool wide = l.wide;
    const int x0 = wide ? X + 24 + 8 : X + 24 + 12, right = wide ? R : R - 12;
    const double cw = wide ? (right - x0 - 8) / 16. : (right - x0) / 8.;
    const int w = wide ? int(cw) - 7 : 46, hy = 69;
    for (int t = 0; t < 8; ++t) {
        const int x = x0 + int(t * cw);
        if (t == here) d.rr(x, hy - 1, w, 14, 4, d.ink);
        d.lc(std::to_string(t + 1), x, w, hy, t == here ? d.bg : d.ink);
    }
    for (int i = 0; i < 16; ++i) {
        const int row = first + i, y = 86 + i * 20;
        number(d, hex2(row), 24, row, y, false);
        if (here < 0 && row == s.cursorRow) c.mark_focus(X, y, 24, ROW_H);
        for (int t = 0; t < 8; ++t) {
            const int id = id_at(row, t), x = x0 + int(t * cw);
            const bool plays = s.isPlaying && s.playheads[t].songRow == row && id >= 0;
            CellState st = dx_cell_state(s, row, t + 1, row == s.cursorRow && t == here, id < 0, false);
            if (st == CellState::NORMAL && blank_chain(*s.project, id)) st = CellState::HOLLOW;
            ref(d, x, y, w, id < 0 ? "" : hex2(id), st, i == 0 || id_at(row - 1, t) != id);
            if (!plays) continue;
            d.r(x, y + ROW_H - 2, w, 3, d.ink);
            if (!wide) for (int j = 0; j < 5; ++j) d.r(x - 7 + j, y + ROW_H / 2 - 5 + j, 1, 11 - 2 * j, d.ink);
        }
    }
    // More rows above or below: arrows beside the track numbers, the 16 rows leave no other room.
    if (first > 0 || first + 16 < 256) {
        d.rr(X - 6, hy - 1, 32, 14, 5, d.ink);
        if (first > 0) d.down(X + 3, hy + 3, '^', d.bg);
        if (first + 16 < 256) d.down(X + 16, hy + 3, 'v', d.bg);
    }
    if (!wide) return;
    const int px = x0 + int(8 * cw) + 16;
    d.rr(px - 8, 68, R - px + 8, 338, 6, d.pan);
    d.l(under < 0 ? "Chain" : "Chain " + hex2(under), px, 71, d.ink);
    d.lr("view only", R - 6, 71, d.soft);
    const int a = px + 36, b = px + 108;
    d.l("Phrase", a, 86, d.soft);
    d.l("Tsp", b, 86, d.soft);
    const bool known = under >= 0 && under < static_cast<int>(s.project->chains.size());
    for (int i = 0; i < 16; ++i) {
        const int y = 101 + i * 19;
        d.lc(hex1(i), px, 16, y + 3, i % 4 ? d.soft : d.ink);
        const int ph = known ? songcore::phrase_at(*s.project, under, i) : -1;
        if (ph < 0) { d.none(a, 24, y, 18); d.none(b, 24, y, 18); continue; }
        const int tsp = transpose_at(s.project->chains[static_cast<size_t>(under)], i);
        d.v(hex2(ph), a, y, 18, d.ink);
        d.v(hex2(tsp & 0xFF), b, y, 18, tsp ? d.ink : d.soft);
    }
}

void PocketTheme::chain(Canvas& c, const AppState& s, const DxLook& l) const {
    if (s.currentChain < 0 || s.currentChain >= static_cast<int>(s.project->chains.size())) return;
    const PocketPen d(c, l);
    const songcore::Chain& ch = s.project->chains[static_cast<size_t>(s.currentChain)];
    const int R = DESIGN_W - 122, row = std::clamp(s.cursorRow, 0, 15);
    {
        Canvas::OriginScope back(c, c.origin_x() - shift(l));
        shell(c, l, "CHAIN " + hex2(ch.id), sidebar_info(s, 1), false, false, "");
    }
    const int under = songcore::chain_phrase_ref(ch, row);
    const std::string at = ", row " + hex1(row);
    if (s.cursorColumn == 2) show(c, l, "Transpose" + at, under < 0 ? "--" : hex2(transpose_at(ch, row) & 0xFF));
    else if (s.cursorColumn == 1) show(c, l, "Phrase" + at, under < 0 ? "--" : hex2(under));
    else show(c, l, "Row " + hex1(row), hex1(row));
    const int px = X + 262, cx = X + 26, cw = 48, tx = cx + 64, ax = tx + 84, hy = 70;
    d.lc("Phrase", cx, cw, hy, d.soft);
    d.l("Tsp", tx + 2, hy, d.soft);
    d.r(ax, 86, 1, 15 * 20 + 18, d.dim);
    bool led = false;
    for (int i = 0; i < 16; ++i) {
        const int y = 86 + i * 20, id = songcore::chain_phrase_ref(ch, i), t = transpose_at(ch, i);
        bool playing = false;
        if (s.isPlaying) for (const auto& ph : s.playheads) playing |= ph.chainId == ch.id && ph.chainRow == i;
        number(d, hex1(i), 20, i, y, playing, !led);   // tracks may play this chain at different rows; one leaves a ghost
        led |= playing;
        if (s.cursorColumn == 0 && i == row) c.mark_focus(X, y, 20, ROW_H);
        CellState cs = dx_cell_state(s, i, 1, i == row && s.cursorColumn == 1, id < 0, false);
        if (cs == CellState::NORMAL && blank_phrase(*s.project, id)) cs = CellState::HOLLOW;
        ref(d, cx, y, cw, id < 0 ? "" : hex2(id), cs, true);
        const CellState st = dx_cell_state(s, i, 2, i == row && s.cursorColumn == 2, id < 0, playing);
        if (st == CellState::CURSOR) d.cursor(tx - 5, y, 34, ROW_H + 1, 4);
        else if (st == CellState::SELECTED) d.rr(tx - 5, y, 34, ROW_H, 4, d.tint(.3f));
        if (id < 0) { st == CellState::CURSOR ? d.r(tx + 8, y + 8, 8, 2, d.bg) : d.none(tx, 24, y, ROW_H); continue; }
        d.v(hex2(t & 0xFF), tx, y, ROW_H, st == CellState::CURSOR ? d.bg : t ? d.ink : d.soft);
        if (!t) { d.r(ax - 3, y + ROW_H / 2 - 1, 7, 3, d.soft); continue; }
        const std::string text = (t > 0 ? "+" : "") + std::to_string(t);
        const int n = std::min(std::abs(t) * 3, 40);   // up to 13 semitones is to scale
        d.r(t > 0 ? ax + 1 : ax - n, y + ROW_H / 2 - 4, n, 8, d.ink);
        // Left of the axis there is room for a short bar and its number; a longer one has it on the right.
        if (t < 0 && n + 5 + PocketPen::lw(text) <= 52) d.lr(text, ax - n - 5, y + 3, d.soft);
        else d.l(text, ax + (t > 0 ? n : 0) + 6, y + 3, d.soft);
    }
    phrase_panel(d, s, under, px, R, l.wide);
}

void PocketTheme::phrase(Canvas& c, const AppState& s, const DxLook& l) const {
    if (s.currentPhrase < 0 || s.currentPhrase >= static_cast<int>(s.project->phrases.size())) return;
    const PocketPen d(c, l);
    const songcore::Phrase& phr = s.project->phrases[static_cast<size_t>(s.currentPhrase)];
    const int row = std::clamp(s.cursorRow, 0, 15), col = s.cursorColumn;
    {   // wide keeps the square screen and puts the other tracks beside it
        Canvas::OriginScope back(c, c.origin_x() - shift(l));
        shell(c, l, "PHRASE " + hex2(phr.id), sidebar_info(s, 2), false, false, "");
    }
    if (l.wide) {
        const DxLook body = body_look(l);
        d.r(526, 0, DESIGN_W - 122 + 8 - 526 + 8, 421, body.pal.ground);
        d.rr(516, 12, 10, 396, 9, d.bg);
        head_.width = 518;
    }
    const auto fx_of = [](const songcore::PhraseStep& st, int f) { return f == 0 ? std::make_pair(int(st.fx1Type), int(st.fx1Value)) : f == 1 ? std::make_pair(int(st.fx2Type), int(st.fx2Value)) : std::make_pair(int(st.fx3Type), int(st.fx3Value)); };
    const songcore::PhraseStep& cur = phr.steps[static_cast<size_t>(row)];
    const std::string at = ", step " + hex1(row);
    const bool has = cur.note.pitch != -1;
    const int f_ = std::clamp((col - 4) / 2, 0, 2);
    const auto fx = fx_of(cur, f_);
    if (col <= 0) show(c, l, "Step " + hex1(row), hex1(row));
    else if (col == 1) show(c, l, "Note" + at, has ? songcore::note_name(cur.note) : "--");
    else if (col == 2) show(c, l, "Volume" + at, has ? hex2(cur.volume) : "--");
    else if (col == 3) show(c, l, "Instrument" + at, has ? hex2(cur.instrument) : "--");
    else if (col % 2 == 0) show(c, l, "FX" + std::to_string(f_ + 1) + at, fx.first ? songcore::effect_name(fx.first) : "--");
    else show(c, l, (fx.first ? std::string(songcore::effect_name(fx.first)) : "FX" + std::to_string(f_ + 1)) + at, fx.first ? hex2(fx.second) : "--");

    const int nx = 52, vx = 102, ix = 136, f0 = 174, pi = 69;   // as drawn: the last two of its five effects stay empty
    d.l("Note", nx, 69, d.soft);
    d.l("Vol", vx, 69, d.soft);
    d.l("Inst", ix, 69, d.soft);
    for (int f = 0; f < 3; ++f) d.l("FX" + std::to_string(f + 1), f0 + f * pi, 69, d.soft);
    bool led = false;
    for (int i = 0; i < 16; ++i) {
        const int y = 84 + i * 20;
        const songcore::PhraseStep& st = phr.steps[static_cast<size_t>(i)];
        const bool note = st.note.pitch != -1;
        if (i % 4 == 0) d.r(16, y - 1, 502, 20, d.pan);
        bool playing = false;   // the row that plays, as in CHAIN *(default)*
        if (s.isPlaying) for (const auto& ph : s.playheads) playing |= ph.phraseId == s.currentPhrase && ph.step == i;
        if (playing) d.playing(18, y, 22, 18, !led);
        led |= playing;
        d.lc(hex1(i), 18, 22, y + 3, playing ? d.bg : i % 4 ? d.soft : d.ink);
        if (col == 0 && i == row) c.mark_focus(18, y, 22, 18);
        // One cell: its block when it is under the cursor or marked, then the ink to write in.
        const auto block = [&](int column, int x, int w, bool empty) {
            const CellState cs = dx_cell_state(s, i, column, i == row && col == column, empty, false);
            if (cs == CellState::CURSOR) d.cursor(x, y - 1, w, 20, 4);
            else if (cs == CellState::SELECTED) d.rr(x, y - 1, w, 20, 4, d.tint(.3f));
            return cs == CellState::CURSOR;
        };
        const bool n = block(1, nx - 6, 48, !note), v = block(2, vx - 5, 34, !note), in = block(3, ix - 5, 34, !note);
        if (note) {
            d.m(songcore::note_name(st.note), nx, y, n ? d.bg : d.ink);
            d.m(hex2(st.volume), vx, y, v ? d.bg : d.ink);
            d.m(hex2(st.instrument), ix, y, in ? d.bg : d.soft);
        } else {
            d.r(nx + 14, y + 8, 8, 2, n ? d.bg : d.dim);
            if (v) d.r(vx + 8, y + 8, 8, 2, d.bg);
            if (in) d.r(ix + 8, y + 8, 8, 2, d.bg);
        }
        for (int f = 0; f < 3; ++f) {
            const int x = f0 + f * pi;
            const auto e = fx_of(st, f);
            const bool name = block(4 + 2 * f, x - 4, 36, !e.first), value = block(5 + 2 * f, x + 31, 32, !e.first);
            if (!e.first) {
                d.r(x + 8, y + 8, 8, 2, name ? d.bg : d.dim);
                if (value) d.r(x + 42, y + 8, 8, 2, d.bg);
                continue;
            }
            d.l(songcore::effect_name(e.first), x, y + 3, name ? d.bg : d.ink);
            d.m(hex2(e.second), x + 34, y, value ? d.bg : d.ink);
        }
    }
    if (!l.wide) return;
    d.rr(532, 12, 210, 396, 9, d.bg);
    d.l("Other tracks", 542, 24, d.ink, 18);
    d.l("view only", 542, 47, d.soft);
    for (int i = 0; i < 16; i += 4) d.r(536, 83 + i * 20, 202, 20, d.pan);
    const int mine = std::max(0, pointer_track(s));
    for (int t = 0, k = 0; t < 8; ++t) {
        if (t == mine) continue;
        const int x = 536 + 29 * k++;
        d.lc(std::to_string(t + 1), x, 28, 69, d.ink);
        int id = s.isPlaying ? s.playheads[t].phraseId : -1;
        if (id < 0) {
            const int chainId = songcore::chain_at(*s.project, t, pointer_song_row(s));
            if (chainId >= 0) id = songcore::phrase_at(*s.project, chainId, pointer_chain_row(s));
        }
        const songcore::Phrase* p = id >= 0 && id < static_cast<int>(s.project->phrases.size()) ? &s.project->phrases[static_cast<size_t>(id)] : nullptr;
        for (int i = 0; i < 16; ++i) {
            const int y = 84 + i * 20;
            if (p && p->steps[static_cast<size_t>(i)].note.pitch != -1) d.lc(songcore::note_name(p->steps[static_cast<size_t>(i)].note), x, 28, y + 3, d.soft);
            else d.r(x + 10, y + 8, 8, 2, d.dim);
        }
    }
}

void PocketTheme::instrument(Canvas& c, const AppState& s, const DxLook& l) const {
    if (s.currentInstrument < 0 || s.currentInstrument >= static_cast<int>(s.project->instruments.size())) return;
    const PocketPen d(c, l);
    const songcore::Instrument& ins = s.project->instruments[static_cast<size_t>(s.currentInstrument)];
    const songcore::InstrumentType type = ins.instrumentType;
    {
        Canvas::OriginScope back(c, c.origin_x() - shift(l));
        shell(c, l, "INSTRUMENT " + hex2(ins.id), sidebar_info(s, 3), false, false, "");
    }
    InstrumentEditorState is{ins};
    is.sfPresetName = s.sfPresetName;
    is.sfPresetCount = s.sfPresetCount;
    is.sfPresetIndex = s.sfPresetIndex;

    const int R = DESIGN_W - 122, gx = X + 2, gr = l.wide ? R - 226 : R, top = 72, bot = 404, rows = instrument_grid_rows(type);
    int heads = 0;
    for (int row = 0; row < rows; ++row) heads += instrument_grid_row(type, row).section != nullptr;
    const bool tight = rows > 14;   // the headings give up height, not the values
    const double step = tight ? (bot - top - heads * 18) / double(rows - heads) : (bot - top) / 14.;
    double at_y = top;
    const int cw = (gr - gx + 8) / 3, w = cw - 8, h = int(step) - 4;
    std::string what, big;
    for (int row = 0; row < rows; ++row) {
        const InstrumentGridRow& g = instrument_grid_row(type, row);
        const int y = int(at_y);
        at_y += tight && g.section ? 18 : step;
        if (g.section) { d.head(say(g.section), gx, y + (tight ? 2 : 6), gr); continue; }
        for (int i = 0; i < 3; ++i) {
            const InstrumentCell cell = g.cells[i];
            const int x = gx + i * cw;
            if (cell == InstrumentCell::NONE) {
                if (i == 0 && g.cells[1] == InstrumentCell::PRESET_SAVE) d.l("Preset", x, y + (h - 12) / 2, d.soft);
                continue;
            }
            const InstrumentCursor at = instrument_grid_cursor(type, cell, g.ccSlot);
            const bool cursor = at.row == s.instrumentCursorRow && at.column == s.instrumentCursorColumn;
            if (const char* word = dx_instrument_button(cell)) {
                if (cursor) what = say(word);
                d.button(x, y, w, h, say(word), cursor);
                continue;
            }
            const std::string label = say(dx_instrument_label(cell, g.ccSlot));
            std::string value = cell == InstrumentCell::EQ ? (ins.eqSlot < 0 ? "--" : hex2(ins.eqSlot)) : instrument_cell_text(cell, g.ccSlot, is);
            const bool filter = cell == InstrumentCell::FREQ || cell == InstrumentCell::RES;
            if (cursor) what = filter ? (cell == InstrumentCell::FREQ ? "Filter frequency" : "Filter resonance") : label, big = value;
            if (cell == InstrumentCell::NAME || cell == InstrumentCell::PATCH) {   // the rest of the row
                const int full = gr - x;
                if (cursor) d.cursor(x - 4, y - 1, full + 4, h + 2, 5);
                d.l(label, x, y + (h - 12) / 2, cursor ? d.bg : d.soft);
                const std::string shown = cursor ? c.marquee(value, (full - 90) / 13) : value;
                d.l(d.fit(shown, full - 82, 18), x + 76, y + (h - 18) / 2, cursor ? d.bg : d.ink, 18);
                continue;
            }
            const bool word = Canvas::glyph_count(value) > 3;
            d.cell(x, y, w, h, label, word ? say(value) : value, dx_instrument_fraction(cell, g.ccSlot, ins), cursor, word && value.find('-') == std::string::npos);
        }
    }
    show(c, l, what, big);
    if (!l.wide) return;
    const int mx = gr + 28, mr = R - 10;
    d.rr(gr + 16, 68, R - gr - 16, 336, 6, d.pan);
    d.l("Mods, live", mx, 78, d.ink);
    d.lr("view only", mr, 78, d.soft);
    const int n = static_cast<int>(ins.modSlots.size());
    const double ms = (404 - 98 - 4) / 8.;
    for (int i = 0; i < std::min(n, 8); ++i) {
        const songcore::ModSlot& m = ins.modSlots[static_cast<size_t>(i)];
        const bool on = m.type != songcore::ModType::NONE;
        const int y = 98 + int(i * ms) + 4, bw = mr - mx - 60;
        d.l(std::to_string(i + 1), mx, y, on ? d.ink : d.soft);
        d.l(on ? say(mod_row_value(m, 0, i)) : "Off", mx + 18, y, on ? d.ink : d.soft);
        if (!on) continue;
        d.lr(say(mod_row_value(m, 1, i)), mr, y, d.soft);
        d.r(mx + 18, y + 20, bw, 8, PocketPen::mix(d.pan, d.ink, .12f));
        d.r(mx + 18, y + 20, bw * std::clamp(int(m.amount), 0, 255) / 255, 8, d.ink);
        d.v(hex2(m.amount), mr - 24, y + 15, 18, d.ink);
    }
}

void PocketTheme::mixer(Canvas& c, const AppState& s, const DxLook& l) const {
    const PocketPen d(c, l);
    const songcore::Project& project = *s.project;
    const int column = s.mixerCursorColumn;
    const MixerCell cur = mixer_cell_at(s.mixerMasterRow, column);
    const SidebarInfo side = sidebar_info(s, 4);
    {
        Canvas::OriginScope back(c, c.origin_x() - shift(l));
        shell(c, l, "MIXER", side, false, false, cur == MixerCell::MASTER_VOL ? "A clear  L+A trim" : "");
    }
    // 34: the drawing's tab for tracks 9 to 16 stays empty.
    const int R = DESIGN_W - 122, y = 72, bot = 404, bh = 94, mw = 48, gap = 6, fh = bot - y - 22 - 54 - bh - 4;
    const int cw = (R - X - mw - 34 - 6) / 8, foot = y + 22 + fh, n = fh / 8;
    const Argb off = PocketPen::mix(d.bg, d.ink, .14f);
    const auto strip = [&](const std::string& no, const std::string& name, int x, int w, int volume, const float* peaks, bool audible, bool cursor) {
        const float gain = songcore::hex_to_float(volume), fader = gain > 0.f ? scale_of_gain(gain) : 0.f;
        float level[2] = {0.f, 0.f};
        for (int k = 0; k < 2; ++k) if (audible && peaks[k] > 0.f) level[k] = scale_of_gain(peaks[k]);
        if (cursor) d.rr(x, y, w, 16, 4, d.ink);
        d.lc(no, x, w, y + 2, cursor ? d.bg : d.ink);
        for (int j = 0; j < n; ++j) {
            const int yy = foot - (j + 1) * 8 + 2;
            d.r(x + 2, yy, w - 22, 6, float(j) < float(n) * fader ? d.ink : off);
            d.r(x + w - 17, yy, 7, 6, float(j) < float(n) * level[0] ? d.soft : off);
            d.r(x + w - 8, yy, 7, 6, float(j) < float(n) * level[1] ? d.soft : off);
        }
        d.lc(audible ? Canvas::clip_label(name, w + 2, 12) : "Off", x - 4, w + 8, foot + 6, audible ? d.soft : d.ink);
        const std::string value = hex2(volume);
        const int vw = PocketPen::vw(value), mid = x + w / 2;
        if (cursor) d.cursor(mid - (vw + 12) / 2, foot + 21, vw + 12, 20, 4);
        d.v(value, mid - vw / 2, foot + 22, 18, cursor ? d.bg : d.ink);
        const std::string db = mixer_fader_db(volume);
        d.lc(db == "0.0" || db == "+0.0" ? "0 dB" : db, x - 4, w + 8, foot + 43, d.soft);
    };
    for (int t = 0; t < 8; ++t)
        strip(std::to_string(t + 1), side.name[t], X + t * cw, cw - gap, project.tracks[static_cast<size_t>(t)].volume, s.trackPeaks + t * 2,
              songcore::track_audible(project, t) && songcore::dry_audible(project), cur == MixerCell::TRACK_VOL && column == t);
    strip("All", "MIX", R - mw, mw, project.masterVolume, s.masterPeaks, true, cur == MixerCell::MASTER_VOL);
    d.r(R - 19, foot - int(float(n * 8) * kMeterGuide), 19, 1, d.ink);   // -14 LUFS

    int my = foot + 58;
    const int lx = draw_mixer_loudness(c, l, s, R, my + 2, d.ink, d.soft, [&](const std::string& t, int tx, int ty, Argb q) { d.l(t, tx, ty, q); });
    d.head("Master", X, my, lx - 8);
    my += 22;
    const int w = (R - X + 8) / 3;
    const auto cell = [&](int i, const char* label, int value, bool bar, bool cursor) {
        d.cell(X + i % 3 * w, my + i / 3 * 25, w - 8, 21, label, value < 0 ? "--" : hex2(value), bar ? float(value) / 255.f : -1.f, cursor, false);
        if (cursor) show(c, l, label, value < 0 ? "--" : hex2(value));
    };
    const bool ott = project.masterBusFx == 0;
    cell(0, "Reverb", project.reverbWet, true, cur == MixerCell::REV_WET);
    cell(1, "Delay", project.delayWet, true, cur == MixerCell::DLY_WET);
    cell(2, "EQ", project.masterEqSlot, false, cur == MixerCell::MASTER_EQ);
    cell(3, ott ? "OTT" : "Dust", ott ? project.ottDepth : project.dustDepth, true, cur == MixerCell::MASTER_FX);
    cell(4, "Limiter", project.limiterPreGain, true, cur == MixerCell::LIMITER);
    cell(5, "Mix", project.masterVolume, true, cur == MixerCell::MASTER_VOL);
    if (cur == MixerCell::TRACK_VOL && column >= 0 && column < 8) show(c, l, "Volume", hex2(project.tracks[static_cast<size_t>(column)].volume));
    my += 52;
    // Since the last CLEAR (A on MIX).
    const std::string loud = mixer_peak_db(std::max(s.masterMaximum[0], s.masterMaximum[1])), room = mixer_headroom(s.limiterInputMaximum);
    const bool number = !room.empty() && std::isdigit(static_cast<unsigned char>(room.back()));
    d.l("Loudest " + (loud == "OVER" ? "over" : loud) + (loud == "--" || loud == "OVER" ? "" : " dB"), X, my, d.soft);
    d.lr(number ? "Room left " + room + " dB" : say(room), R, my, d.soft);
}

// ── The sound browser (specs/themes/screens20-*) ─────────────────────────────────────────────────

bool PocketTheme::sounds(Canvas& c, const AppState& s, const DxLook& l) const {
    const auto& pick = s.studioSynthPicker;
    constexpr int ROWS = 11, RH = 20, H = RH - 3;
    const int R = DESIGN_W - 18, W = R - X;
    SidebarInfo side = top_line(s, "for Instrument " + hex2(s.currentInstrument) + (studio_synth_live(s) ? "" : " (draft)"));
    frame_full(c, l, "SOUNDS", 0, side);
    const PocketPen d(c, l);

    // The four lists across the top, the kinds of ALL at the left; LEFT / RIGHT walks through both.
    const int tab = static_cast<int>(pick.tab), all = static_cast<int>(SoundTab::ALL);
    std::vector<std::string> lists;
    for (int i = 0; i <= all; ++i) lists.push_back(sound_tab_name(static_cast<SoundTab>(i)));
    tabs(c, l, lists, std::min(tab, all), X, 72, W, false, 0);
    static_assert(kSoundTabCount - static_cast<int>(SoundTab::ALL) <= ROWS, "a row for each kind");
    const int ly = 104, cw = 100, lx = X + cw + 14, rw = R - lx;
    for (int i = all; i < kSoundTabCount; ++i) {
        const int y = ly + (i - all) * RH;
        if (i == tab) d.rr(X, y, cw, H, 5, PocketPen::mix(d.bg, d.ink, .18f));
        d.l(say(sound_tab_name(static_cast<SoundTab>(i))), X + 8, y + 2, i == tab ? d.ink : d.soft);
    }
    d.r(lx - 9, ly, 1, ROWS * RH - 4, d.dim);

    const auto star = [&](int cx, int cy, double radius, Argb k) {
        for (int j = -8; j <= 8; ++j) for (int i = -8; i <= 8; ++i) {
            double z = std::fmod(std::atan2(double(i), double(-j)) + 12.566370614, 1.2566370614);
            z = std::min(z, 1.2566370614 - z);
            const double e = .42, a = .6283185307, edge = radius * e * std::sin(a) / (std::sin(z) * (1 - e * std::cos(a)) + e * std::sin(a) * std::cos(z));
            d.px(cx + i, cy + j, edge - std::hypot(double(i), double(j)) + .5, k);
        }
    };
    const bool presets = pick.tab == SoundTab::MODEL;
    static const std::vector<SoundEntry> none;
    const auto& list = presets ? none : browser_rows(s, pick.tab);
    const int count = presets ? studio::variation_count(s.studioModel) : static_cast<int>(list.size());
    const int row = std::clamp(presets ? pick.item : pick.rows[static_cast<size_t>(pick.tab)], 0, std::max(0, count - 1));
    const int first = std::clamp(row - ROWS / 2, 0, std::max(0, count - ROWS)), last = std::min(count, first + ROWS);
    const int nameX = lx + 30, typeX = nameX + int(rw * .34), kindX = nameX + int(rw * .65);
    std::string current;
    for (int i = first; i < last; ++i) {
        std::string name, type, kind, note;
        bool starred = false;
        if (presets) {
            name = studio_synth_preset_label(s.studioModel, i), type = studio::model_name(s.studioModel);
            if (!s.studioSynthCustom && i == s.studioVariation) note = "in use";
        } else {
            const SoundEntry& e = list[static_cast<size_t>(i)];
            name = e.variant, type = e.family, kind = e.group;
            if (e.key == pick.usedKey) note = "in use";
            starred = sound_is_favorite(s.settings.soundFavorites, e.key);
        }
        const int y = ly + (i - first) * RH, ty = y + (H - 12) / 2;
        const bool on = i == row;
        if (on) d.cursor(lx, y, rw, H, 5), current = say(name);
        const Argb k = on ? d.bg : d.ink, q = on ? d.tint(.25f) : d.soft;
        if (starred) star(lx + 15, y + H / 2, 6.5, k);
        const int end = R - 10 - (note.empty() ? 0 : PocketPen::lw(note) + 8);
        d.l(d.fit(say(name), typeX - 8 - nameX), nameX, ty, k);
        d.l(d.fit(say(type), (kind.empty() ? end : kindX - 8) - typeX), typeX, ty, q);
        d.l(d.fit(say(kind), end - kindX), kindX, ty, q);
        d.lr(note, R - 10, ty, k);
    }
    if (count == 0) {
        std::string a = "No sounds in this kind", b;
        if (pick.tab == SoundTab::FAV) a = "No stars yet", b = "R on a sound stars it";
        else if (pick.tab == SoundTab::RECENT) a = "Nothing used yet", b = "A on a sound uses it";
        else if (!s.soundLibrary.found) a = "Factory sounds not found", b = "Instrument > Load opens .pti files";
        d.lc(a, lx, rw, ly + 90, d.ink);
        d.lc(b, lx, rw, ly + 112, d.soft);
    }
    if (count) show(c, l, current, (row < 9 ? "0" : "") + std::to_string(row + 1));

    int y = ly + ROWS * RH + 4;
    d.l(count ? std::to_string(first + 1) + "-" + std::to_string(last) + " of " + std::to_string(count) : "0 sounds", nameX, y + 3, d.soft);
    int right = R;
    if (last < count) {
        const std::string next = std::to_string(last + 1);
        right -= 54;
        d.rr(right, y, 54, 18, 6, d.ink);
        d.l(next, right + 12, y + 3, d.bg);
        d.down(right + 17 + PocketPen::lw(next), y + 6, 'v', d.bg);
        right -= 8;
    }
    if (first > 0) scroll_tab(c, l, std::to_string(first), '^', right - PocketPen::lw(std::to_string(first)) - 28, y - 1);
    y += 26;

    // What is heard, and what the buttons do with it.
    const int ph = std::min(100, 398 - y), pw = int(W * .46), tx = X + pw + 16, line = std::min(24, (ph - 12) / 2);
    DxPlot wave;
    wave.middle = true;
    for (int i = 0; i <= 64; ++i)
        wave.line.push_back({float(i) / 64.f, pick.previewSounding && s.waveform ? .5f + .5f * std::clamp(s.waveform[i * (WAVEFORM_SIZE - 1) / 64], -1.f, 1.f) : .5f});
    plot(c, l, wave, {X, y, pw, ph}, 0);
    std::string level = "Hold L to listen";
    if (!presets) {
        const int ceiling = pick.previewCeiling;
        level += ", " + std::to_string(s.settings.soundPreviewLevel) + "%";
        if (ceiling > 0 && s.settings.soundPreviewLevel > ceiling) level += ", at most " + std::to_string(ceiling);
    }
    const char* keys = pick.confirmReplace ? "A replaces, B keeps" : presets ? "A chooses it, B goes back"
                       : pick.usedKey.empty() ? "A loads it, R stars it" : pick.original ? "A keeps it, R stars it, B undoes" : "A keeps it, R stars it, B closes";
    d.l(d.fit(current, R - tx), tx, y, d.ink);
    d.l(d.fit(level, R - tx), tx, y + line, d.soft);
    d.l(d.fit(keys, R - tx), tx, y + 2 * line, pick.confirmReplace ? d.ink : d.soft);

    const PocketPen b(c, body_look(l));
    const std::string foot = !s.studioMessage.empty() ? say(s.studioMessage)
                             : s.settings.helpMode != static_cast<int>(HelpMode::OFF) ? "A load     B back     Select help" : "";
    b.l(b.fit(foot, W), 18, 460, s.studioMessage.empty() ? b.soft : b.ink);
    return true;
}

// The synths by group, or the engines of a multi-engine synth (specs/themes.md, screens22-1 and -2). The frame at the
// right waits for the synth's icon; until then it shows what is heard. (default)
bool PocketTheme::synths(Canvas& c, const AppState& s, const DxLook& l) const {
    const auto& pick = s.studioSynthPicker;
    const auto* multi = studio::multi_engine_of(s.studioModel);
    const bool eng = pick.mode == StudioSynthPickerMode::Engine && multi;
    const std::string inst = hex2(s.currentInstrument), draft = studio_synth_live(s) ? "" : " (draft)";
    frame_full(c, l, eng ? "ENGINES" : "SYNTHS", 0, top_line(s, eng ? multi->name : "for Instrument " + inst + draft));
    show(c, l, eng ? multi->name : "Synths", inst);
    const PocketPen d(c, l);

    const auto& groups = studio_synth_model_groups();
    const int shown = studio_synth_model_group_count(), group = std::clamp(pick.group, 0, shown - 1);
    std::vector<int> ids;
    if (eng) for (int id : studio_synth_engines(s.studioModel)) ids.push_back(id);
    else for (int i = 0; i < groups[size_t(group)].count; ++i) ids.push_back(studio_synth_group_model(groups[size_t(group)], i));
    const int n = int(ids.size());
    if (!n) return true;
    const auto name = [&](int id) -> std::string {
        if (id == kSampleGranularModel) return "Sample Granular";
        if (!eng) if (const auto* m = studio::multi_engine_of(id)) return m->name;
        return std::string(eng ? studio::engine_name(id) : studio::model_name(id)) + studio::extra_mark(id);
    };

    constexpr int ROWS = 13, RH = 22, H = RH - 3, PW = 212, y = 76;
    const int right = DESIGN_W - 18, cw = eng ? 0 : 150, px = right - PW, lx = X + cw + (cw ? 14 : 0), lw = px - 14 - lx;
    static_assert(kStudioSynthTabs <= ROWS, "a row for each group");
    if (cw) {
        for (int i = 0; i < shown; ++i) {
            std::string t = groups[size_t(i)].name;
            for (size_t k = 1; k < t.size(); ++k) if (t[k - 1] != ' ') t[k] = char(std::tolower(static_cast<unsigned char>(t[k])));
            if (t.rfind("Fm ", 0) == 0) t[1] = 'M';
            if (i == group) d.rr(X, y + i * RH, cw - 4, H, 5, PocketPen::mix(d.bg, d.ink, .18f));
            d.l(d.fit(t, cw - 20), X + 8, y + i * RH + 3, i == group ? d.ink : d.soft);
        }
        d.r(lx - 9, y, 1, ROWS * RH - 4, d.dim);
    }
    const int cur = std::clamp(pick.item, 0, n - 1), first = std::clamp(cur - ROWS / 2, 0, std::max(0, n - ROWS));
    const int active = sample_granular_studio(s) ? kSampleGranularModel : eng ? s.studioModel : studio_synth_entry(s.studioModel);
    for (int i = first; i < std::min(n, first + ROWS); ++i) {
        const int ry = y + (i - first) * RH, id = ids[size_t(i)];
        const bool on = i == cur;
        if (on) d.cursor(lx, ry, lw, H, 5);
        const std::string note = id == active ? "in use" : eng ? studio::synth_group_name(studio::synth_group(id)) : "";
        d.lr(note, lx + lw - 10, ry + 3, on ? d.tint(.25f) : d.soft);
        d.l(d.fit(name(id), lw - 28 - (note.empty() ? 0 : PocketPen::lw(note))), lx + 10, ry + 3, on ? d.bg : d.ink);
    }
    const int fy = y + ROWS * RH + 2, below = n - first - ROWS;
    d.l(std::to_string(cur + 1) + " of " + std::to_string(n), lx + 10, fy + 3, d.soft);
    if (below > 0) {
        d.rr(lx + lw - 54, fy, 54, 18, 6, d.ink);
        d.l(std::to_string(below), lx + lw - 38, fy + 3, d.bg);
        d.down(lx + lw - 33 + PocketPen::lw(std::to_string(below)), fy + 6, 'v', d.bg);
    }
    if (first > 0) scroll_tab(c, l, std::to_string(first), '^', lx + lw - 90 - PocketPen::lw(std::to_string(first)), fy - 1);

    // The one under the cursor.
    const int id = ids[size_t(cur)];
    DxPlot wave;
    wave.middle = true;
    for (int i = 0; i <= 64; ++i)
        wave.line.push_back({float(i) / 64.f, s.waveform ? .5f + .5f * std::clamp(s.waveform[i * (WAVEFORM_SIZE - 1) / 64], -1.f, 1.f) : .5f});
    d.ol(px, y, PW, PW - 18, 8, d.ink, d.bg);
    plot(c, l, wave, {px + 18, y + 18, PW - 36, PW - 54}, 0);
    int ty = y + PW - 18 + 14;
    d.l(d.fit(name(id), PW, 18), px, ty, d.ink, 18);
    ty += 30;
    const char* label = eng ? studio::synth_label(id) : nullptr;
    std::string about = label ? label : id == kSampleGranularModel ? "Granulate a loaded sample. Load or crop the source in its editor." : studio_model_about(id);
    std::string line, word;
    const auto put = [&] { if (!line.empty()) d.l(d.fit(line, PW), px, ty, d.ink), ty += 20; line.clear(); };
    for (char ch : about + " ") {
        if (ch != ' ') { word += ch; continue; }
        if (word.empty()) continue;
        if (!line.empty() && PocketPen::lw(line + " " + word) > PW) put();
        line += (line.empty() ? "" : " ") + word;
        word.clear();
    }
    put();
    ty += 6;
    std::string count;
    if (eng) count = std::string("CPU ") + studio::engine_cpu_name(studio::multi_engine_item(id)->cpu);
    else if (id != kSampleGranularModel) {
        if (studio::multi_engine_of(id)) count = std::to_string(studio_synth_engines(id).size()) + " engines";
        else if (const auto* f = studio::folder_synth(id)) count = std::to_string(f->presetCount) + " presets";
    }
    d.l(count, px, ty, d.soft);

    const PocketPen b(c, body_look(l));
    const std::string foot = !s.studioMessage.empty() ? say(s.studioMessage)
                             : eng ? "A use     B back     Hold L listen"
                             : id == kSampleGranularModel ? "A open editor     B back" : "A presets     B back     Hold L listen";
    b.l(b.fit(foot, right - X), 18, 460, s.studioMessage.empty() ? b.soft : b.ink);
    return true;
}

// ── The Studio's synth page: the shared pieces (studio_sheet.cpp) where the drawing has them ────

void PocketTheme::studio_arrange(StudioLayout& at, bool advanced) const {
    constexpr int TH = 22, BOT = 398;
    const int W = DESIGN_W - 2 * X, a = W * 33 / 100, e = W * 23 / 100;
    const auto tabs = [&](int row, Rect r) { for (StudioSpot& p : at.spots) if (p.kind == StudioSpotKind::TABS && p.row == row) p.r = r; };
    int fx = X;
    for (StudioSpot& p : at.spots) {
        if (p.page >= 0 || p.kind == StudioSpotKind::TABS) continue;
        const int y = advanced ? 72 : 100;
        if (p.row == 1) p.r = {X, y, a - 8, TH};
        else if (p.row == 2) p.r = {X + a, y, W - a - e - 8, TH};
        else if (p.row == kStudioAdvancedRow) p.r = {X + W - e, y, e, TH};
        else {   // the row at the foot: slot, engine, apply, compare
            p.r = {fx, 376, p.compare ? 60 : p.row == 0 ? 66 : p.row == kStudioEngineRow ? 230 : 74, 20};
            fx += p.r.w + 8;
        }
    }

    if (advanced) {
        tabs(kStudioTabsRow, {X, 102, W, TH});
        int y = 132;
        if (at.parts.w > 0) {
            at.parts = {X, 128, W, 42};
            tabs(kStudioPartsRow, {X, 150, W, 20});
            y = 176;
        }
        std::vector<StudioSpot*> own;
        for (StudioSpot& p : at.spots) if (p.page >= 0) own.push_back(&p);
        const int n = static_cast<int>(own.size());
        const bool part = y > 132, dense = n > (part ? 12 : 16);
        constexpr int GAP = 10;
        const int cols = dense ? (n > 36 ? 4 : 3) : 4, rows = std::max(dense ? 1 : 3, (n + cols - 1) / cols), room = BOT - y;
        const int pitch = part ? dense ? (room - 62) / rows >= 20 ? std::min(25, (room - 62) / rows) : std::min(24, (room + 4) / rows) : std::min(54, (room - 72) / rows)
                               : dense ? std::min(24, (room + 4) / rows) : std::min(56, (room - (rows < 4 ? 92 : 0)) / rows);
        const int plot = room - rows * pitch - 10, w = (W - (cols - 1) * GAP) / cols;
        at.plot = plot >= 44 ? Rect{X, y, W, plot} : Rect{};
        if (plot >= 44) y += plot + 12;
        for (int i = 0; i < n; ++i) {   // lists read down the columns, knobs along the rows
            const int col = dense ? i / rows : i % cols, row = dense ? i % rows : i / cols;
            own[size_t(i)]->kind = dense ? StudioSpotKind::CONTROL : StudioSpotKind::KNOB;
            own[size_t(i)]->r = {X + col * (w + GAP), y + row * pitch, w, pitch - (dense ? 0 : 5)};
        }
        return;
    }

    tabs(kStudioTabsRow, {X, 72, W, TH});
    at.head = {X, 130, W, 20};
    tabs(kStudioPartsRow, {X, 241, W, TH});
    const int cw = (W - 24) / 3, col = W * 29 / 100;
    int macro = 0, page = -1, column = 0, line = 0;
    for (StudioSpot& p : at.spots) {
        if (p.kind == StudioSpotKind::MACRO) p.r = {X + macro++ * (cw + 12), 154, cw, 79};
        if (p.kind != StudioSpotKind::CONTROL) continue;
        if (page >= 0 && p.page != page) column = 1, line = 0;   // the second page fills the second column
        page = p.page;
        p.r = {X + column * col, 268 + line++ * 21, (at.low == 1 ? col : 2 * col) - 8, 21};
    }
    at.plot = {X + 2 * col + 4, 269, W - 2 * col - 4, 100};
}

}  // namespace pt::ui
