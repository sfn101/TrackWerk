// DESKTOP's own pages: the ones its drawings lay out as windows (specs/themes/pages16-5-desktop.png, final16-5,
// screens19-3 and screens20-*). Everything else is the shared layout drawn with theme_desktop.cpp's parts.

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "ui/synth_list.h"
#include "ui/helpers.h"
#include "ui/mixer_cell_layout.h"
#include "ui/modules/instrument_editor.h"
#include "ui/modules/mixer.h"
#include "ui/modules/modulation.h"
#include "ui/screens_dx_parts.h"
#include "ui/screens_dx.h"
#include "studio/synth.h"
#include "ui/modules/oscilloscope.h"
#include "ui/parts_dx.h"
#include "ui/song_pointer.h"
#include "ui/style.h"
#include "ui/sound_browser.h"
#include "ui/studio.h"
#include "ui/studio_sheet.h"
#include "ui/studio_synth_picker.h"
#include "ui/themes/desktop_kit.h"

namespace pt::ui {

namespace {

constexpr int ROWS = 16, SONG_ROWS = 256, TRACKS = 8, FX = 3;


struct Page {
    Desk k;
    const AppState& s;
    SidebarInfo side;
    int X, R;   // the windows' content, left and right

    Page(Canvas& c, const DxLook& l, const AppState& state, int screen)
        : k(c, l), s(state), side(sidebar_info(state, screen)), X(k.win_x() + 6), R(k.win_r() - 6) {
        k.desktop();
        k.side_bar(side);
        theme_desktop().page_map(c, l, side, {k.bar_x() + 5, 324, 101, 100});
    }

    void none(int x, int w, int y, int h, bool cursor = false) const { k.r(x + w / 2 - 4, y + h / 2 - 1, 8, 2, cursor ? k.bg : k.dim); }
    void number(const std::string& n, int x, int w, int row, int y, int h, bool playing, bool glides = false) const {
        if (playing) k.play_chip(x, y + 1, w, h - 2, glides);
        k.tc(n, x, w, y + (h - 12) / 2, playing ? k.bg : row % 4 ? k.soft : k.ink);
    }
    // A chain or phrase number as a key: full colour where it changes, paler where it repeats, hollow with nothing in it.
    void ref(int id, int x, int w, int y, int h, int track, CellState st, bool fresh, bool hollow, int step = -1) const {
        const bool cursor = st == CellState::CURSOR;
        const Argb c = k.tk(track);
        Argb q = Desk::INK;
        if (cursor) { k.bev(x, y, w, h, k.ink, true); q = k.bg; }
        else if (st == CellState::SELECTED) { k.bev(x, y, w, h, Desk::mix(c, k.ink, .6f), true); q = k.on(Desk::mix(c, k.ink, .6f), k.bg); }
        if (id < 0) { none(x, w, y, h, cursor || st == CellState::SELECTED); return; }
        if (!cursor && st != CellState::SELECTED) {
            if (hollow) { k.outline(x, y, w, h, k.dim, k.bg); q = k.soft; }
            else { const Argb f = fresh ? c : Desk::mix(c, k.bg, .55f); k.bev(x, y, w, h, f); q = k.on(f, Desk::INK); }
        }
        k.v(hex2(id), x + (w - 24) / 2, y, h, q);
        if (step < 0) return;   // it plays: how far its phrase is
        k.r(x, y + h - 2, w, 3, k.dim);
        k.r(x, y + h - 2, k.c.tween(0xD1000000u | uint32_t(x), w * (std::min(step, 15) + 1) / 16, true), 3, k.ink);
    }
    // An arrow with the row it leads to, in the narrow column at the right of a grid.
    void row_tab(const std::string& to, bool up, int x, int y, int track) const {
        const int w = 26;
        k.bev(x, y, w, 34, k.tk(track));
        const Argb q = k.on(k.tk(track), Desk::INK);
        k.tc(to, x, w, up ? y + 17 : y + 5, q);
        if (up) for (int j = 0; j < 5; ++j) for (int e = -1; e < 2; e += 2) k.r(x + w / 2 - 1 + e * (4 - j), y + 12 - j, 2, 2, q);
        else k.chev_down(x + w / 2 - 1, y + 22, q);
    }
};

bool chain_empty(const AppState& s, int id) {
    if (id < 0 || id >= int(s.project->chains.size())) return true;
    for (int i = 0; i < ROWS; ++i) if (songcore::chain_phrase_ref(s.project->chains[size_t(id)], i) >= 0) return false;
    return true;
}
bool phrase_empty(const AppState& s, int id) {
    if (id < 0 || id >= int(s.project->phrases.size())) return true;
    for (const auto& st : s.project->phrases[size_t(id)].steps) if (st.note.pitch != -1 || st.fx1Type || st.fx2Type || st.fx3Type) return false;
    return true;
}
int transpose_of(const songcore::Chain& ch, int i) { return i < int(ch.transposeValues.size()) ? int8_t(ch.transposeValues[size_t(i)]) : 0; }
int fx_type(const songcore::PhraseStep& st, int f) { return songcore::step_fx_type(st, f + 1); }
int fx_value(const songcore::PhraseStep& st, int f) { return songcore::step_fx_value(st, f + 1); }
std::string on_track(const AppState& s) {
    return s.settings.navSongRelative && pointer_track(s) >= 0 ? " - Track " + std::to_string(pointer_track(s) + 1) : "";
}

// The chain's phrases and transposes: the CHAIN page and, for reading, beside SONG. `cursor`: the page's own.
void chain_rows(const Page& p, const songcore::Chain& ch, int nx, int track, bool own) {
    const Desk& k = p.k;
    const AppState& s = p.s;
    const int cx = nx + 26, cw = 48, tx = nx + 90, ax = tx + 84, Y = 60, PY = 25, H = 22;
    k.t("Phrase", cx, 41, k.soft);
    k.t("Tsp", tx + 2, 41, k.soft);
    k.r(ax, Y, 1, 15 * PY + H, k.dim);
    for (int i = 0; i < ROWS; ++i) {
        const int y = Y + i * PY, id = songcore::chain_phrase_ref(ch, i), t = transpose_of(ch, i);
        bool playing = false;
        int lead = -1;   // tracks may play this chain at different rows; one of them glides
        if (s.isPlaying) for (const TrackPlayhead& h : s.playheads) if (h.chainId == ch.id) { playing |= h.chainRow == i; if (lead < 0) lead = h.chainRow; }
        p.number(hex1(i), nx, 20, i, y, H, playing, lead == i);
        const auto state = [&](int col) {
            return own ? dx_cell_state(s, i, col, i == s.cursorRow && s.cursorColumn == col, id < 0, false) : id < 0 ? CellState::EMPTY : CellState::NORMAL;
        };
        p.ref(id, cx, cw, y, H, track, state(1), true, phrase_empty(s, id));
        const CellState ts = state(2);
        if (ts == CellState::CURSOR) k.bev(tx - 5, y, 34, H, k.ink, true);
        else if (ts == CellState::SELECTED) k.r(tx - 5, y, 34, H, k.marked(track));
        if (id < 0) { p.none(tx, 24, y, H, ts == CellState::CURSOR); continue; }
        k.v(hex2(t & 0xFF), tx, y, H, ts == CellState::CURSOR ? k.bg : ts == CellState::SELECTED ? k.on(k.marked(track), k.ink) : t ? k.ink : k.soft);
        if (!t) { k.r(ax - 3, y + 10, 7, 3, k.soft); continue; }
        const int len = std::min(t > 0 ? 44 : 38, std::abs(t) * 3);
        const std::string word = (t > 0 ? "+" : "") + std::to_string(t);
        k.r(t > 0 ? ax + 1 : ax - len, y + 7, len, 8, k.tk(track));
        if (t > 0) k.t(word, ax + len + 6, y + 5, k.soft); else k.tr(word, ax - len - 5, y + 5, k.soft);
    }
}

void song(Canvas& c, const DxLook& l, const AppState& s) {
    const Page p(c, l, s, 0);
    const Desk& k = p.k;
    const int X = p.X, R = p.R, Y = 60, PY = 25, H = 22, ct = std::clamp(s.cursorColumn - 1, 0, TRACKS - 1);
    const int first = std::clamp(s.songScrollPosition, 0, SONG_ROWS - ROWS);
    // Wide: the columns the drawing gives sixteen tracks; the chain under the cursor takes the room of 9 to 16.
    const int x0 = X + (l.wide ? 32 : 36), side = l.wide ? x0 + (R - x0 - 8) / 2 + 40 : 0;
    const int right = l.wide ? side - 14 - 28 : R - 26, end = l.wide ? side - 6 : k.win_r();
    const float cw = float(right - x0) / float(TRACKS);
    const int cell = l.wide ? int(cw) - 5 : 46;
    k.window(k.win_x(), 10, end - k.win_x(), 454, "Song - " + s.project->name, k.tk(ct));
    const auto id_at = [&](int t, int row) {
        const auto& refs = s.project->tracks[size_t(t)].chainRefs;
        return row >= 0 && row < int(refs.size()) ? refs[size_t(row)] : -1;
    };
    c.say_rows(36, Y, PY, 16, first, 2);
    song_says(c, first, SONG_ROWS);
    c.say_column(X, 24, "", true);
    for (int t = 0; t < 8; ++t) c.say_column(x0 + int(float(t) * cw), cell, std::to_string(t + 1));
    for (int t = 0; t < TRACKS; ++t) {
        const int x = x0 + int(float(t) * cw);
        k.bev(x, 37, cell, 17, k.tk(t), t == ct);
        k.tc(std::to_string(t + 1), x, cell, 40, k.on(k.tk(t), Desk::INK));
    }
    for (int i = 0; i < ROWS; ++i) {
        const int row = first + i, y = Y + i * PY;
        p.number(hex2(row), X, 24, row, y, H, false);
        for (int t = 0; t < TRACKS; ++t) {
            const int id = id_at(t, row);
            const bool playing = s.isPlaying && s.playheads[t].songRow == row && id >= 0;
            const CellState st = dx_cell_state(s, row, t + 1, row == s.cursorRow && t == s.cursorColumn - 1, id < 0, false);
            p.ref(id, x0 + int(float(t) * cw), cell, y, H, t, st, id != id_at(t, row - 1), chain_empty(s, id), playing ? std::max(0, s.playheads[t].step) : -1);
        }
    }
    if (first > 0) p.row_tab(hex2(first - 1), true, right + 4, Y, ct);
    if (first + ROWS < SONG_ROWS) p.row_tab(hex2(first + ROWS), false, right + 4, Y + 15 * PY + H - 34, ct);
    if (!l.wide) return;
    const int id = id_at(ct, s.cursorRow);
    const bool any = id >= 0 && id < int(s.project->chains.size());
    k.window(side, 10, k.win_r() - side, 454, any ? "Chain " + hex2(id) + " - view only" : "Chain - none here", k.tk(ct), false);
    if (any) chain_rows(p, s.project->chains[size_t(id)], side + 6, ct, false);
}

void chain(Canvas& c, const DxLook& l, const AppState& s) {
    const Page p(c, l, s, 1);
    const Desk& k = p.k;
    const songcore::Chain& ch = s.project->chains[size_t(s.currentChain)];
    const int X = p.X, R = p.R, Y = 60, PY = 25, H = 22, px = X + 262, track = std::max(0, pointer_track(s));
    k.window(k.win_x(), 10, px - 10 - k.win_x(), 454, "Chain " + hex2(ch.id) + on_track(s), k.tk(track));
    const int id = songcore::chain_phrase_ref(ch, std::clamp(s.cursorRow, 0, ROWS - 1));
    const bool any = id >= 0 && id < int(s.project->phrases.size());
    k.window(px - 2, 10, k.win_r() - px + 2, 454, any ? "Phrase " + hex2(id) + " - view only" : "Phrase - none here", k.tk(track), false);
    c.say_rows(37, Y, PY, ROWS);
    c.say_column(X, 240, "", true);
    chain_rows(p, ch, X, track, true);

    const int c0 = px + (l.wide ? 28 : 36), c1 = px + (l.wide ? 90 : 108), c2 = px + (l.wide ? 134 : 168), f0 = px + 184, fp = (R - f0) / 3;
    k.t("Note", c0, 41, k.soft);
    k.t("Vol", c1, 41, k.soft);
    k.t("Inst", c2, 41, k.soft);
    if (l.wide) for (int f = 0; f < FX; ++f) k.t("FX" + std::to_string(f + 1), f0 + f * fp, 41, k.soft);
    for (int i = 0; i < ROWS; ++i) {
        const int y = Y + i * PY;
        if (i && i % 4 == 0) k.r(px, y - 2, R - px - 6, 1, k.dim);
        k.tc(hex1(i), px, 16, y + 5, i % 4 ? k.soft : k.ink);
        const auto* st = any && i < int(s.project->phrases[size_t(id)].steps.size()) ? &s.project->phrases[size_t(id)].steps[size_t(i)] : nullptr;
        if (st && st->note.pitch != -1) {
            k.v(songcore::note_name(st->note), c0, y, H, k.ink);
            if (!songcore::note_is_off(st->note)) {
                k.v(hex2(st->volume), c1, y, H, k.soft);
                k.v(hex2(st->instrument), c2, y, H, k.soft);
            }
        } else p.none(c0, 36, y, H);
        if (l.wide) for (int f = 0; f < FX; ++f) {
            const int x = f0 + f * fp;
            if (!st || !fx_type(*st, f)) { p.none(x, 24, y, H); continue; }
            k.t(songcore::effect_name(fx_type(*st, f)), x, y + 5, k.ink);
            k.v(hex2(fx_value(*st, f)), x + 36, y, H, k.soft);
        }
    }
}

void phrase(Canvas& c, const DxLook& l, const AppState& s) {
    const Page p(c, l, s, 2);
    const Desk& k = p.k;
    const songcore::Phrase& ph = s.project->phrases[size_t(s.currentPhrase)];
    const int o = k.win_x() - 118, track = std::max(0, pointer_track(s));   // the drawing has the taskbar at the left
    const Argb alt = Desk::mix(k.bg, k.ink, .06f), sel = k.marked(track);
    std::string voice;   // the instrument at the cursor, or the last one above it
    for (int i = 0; i <= s.cursorRow && i < int(ph.steps.size()); ++i)
        if (const int n = ph.steps[size_t(i)].instrument; ph.steps[size_t(i)].note.pitch != -1 && n >= 0 && n < int(s.project->instruments.size()))
            voice = s.project->instruments[size_t(n)].name;
    k.window(o + 118, 10, 508, 454, "Phrase " + hex2(ph.id) + on_track(s) + (voice.empty() ? "" : " - " + voice), k.tk(track));
    static constexpr int EDGE[7] = {144, 198, 236, 274, 343, 412, 481};
    static const char* const HEAD[6] = {"Note", "Vol", "Inst", "FX1", "FX2", "FX3"};
    c.say_rows(37, 60, 25, ROWS);
    c.say_column(o + 121, 22, "", true);
    for (int i = 0; i < 6; ++i) c.say_column(o + EDGE[i], EDGE[i + 1] - EDGE[i] - 1, HEAD[i], i < 3);
    for (int i = 0; i < 6; ++i) {
        k.bev(o + EDGE[i], 38, EDGE[i + 1] - EDGE[i] - 1, 20, Desk::sh(k.bg, -.07f));
        k.t(HEAD[i], o + EDGE[i] + 6, 41, k.ink);
    }
    for (int i = 0; i < ROWS && i < int(ph.steps.size()); ++i) {
        const songcore::PhraseStep& st = ph.steps[size_t(i)];
        const int y = 60 + i * 25;
        const bool on = st.note.pitch != -1;
        if (i % 4 == 0) k.r(o + 122, y, 500, 24, alt);
        bool playing = false;
        int lead = -1;
        if (s.isPlaying) for (const TrackPlayhead& h : s.playheads) if (h.phraseId == ph.id) { playing |= h.step == i; if (lead < 0) lead = h.step; }
        if (playing) k.play_chip(o + 122, y + 1, 20, 22, lead == i);
        k.tc(hex1(i), o + 122, 20, y + 5, playing ? k.bg : i % 4 ? k.soft : k.ink);
        // The cell's ground; true: the cursor is on it.
        const auto cell = [&](int col, int x, int w) {
            const CellState cs = dx_cell_state(s, i, col, i == s.cursorRow && s.cursorColumn == col, false, false);
            if (cs == CellState::CURSOR) k.bev(x, y, w, 24, k.ink, true);
            else if (cs == CellState::SELECTED) k.r(x, y, w, 24, sel);
            return cs == CellState::CURSOR;
        };
        const auto ink = [&](int col, bool cur, Argb wanted) {
            return cur ? k.bg : dx_cell_state(s, i, col, false, false, false) == CellState::SELECTED ? k.on(sel, wanted) : wanted;
        };
        const auto dash = [&](int x, bool cur) { k.r(x, y + 11, 6, 2, cur ? k.bg : k.dim); };
        const int n0 = o + EDGE[0], v0 = o + EDGE[1], i0 = o + EDGE[2];
        const bool nc = cell(1, n0, 53), vc = cell(2, v0, 37), ic = cell(3, i0, 37), off = songcore::note_is_off(st.note);
        if (on) {
            if (!nc && !off) k.r(n0 + 2, y + 5, 5, 14, k.tk(track));
            k.v(songcore::note_name(st.note), n0 + 10, y, 22, ink(1, nc, k.ink));
            style::tune_mark(c, songcore::phrase_note_cents(*s.project, ph, i), n0 + 45, y + 8, ink(1, nc, k.soft));
            if (!off || vc) k.m(hex2(st.volume), v0 + 6, y + 2, ink(2, vc, k.ink));
            if (!off || ic) k.m(hex2(st.instrument), i0 + 6, y + 2, ink(3, ic, k.soft));
        } else {
            dash(n0 + 25, nc);
            if (vc) dash(v0 + 16, true);
            if (ic) dash(i0 + 16, true);
        }
        for (int f = 0; f < FX; ++f) {
            const int x = o + EDGE[3 + f];
            const bool cn = cell(4 + 2 * f, x, 38), cv = cell(5 + 2 * f, x + 38, 30);
            if (!fx_type(st, f)) { dash(x + 16, cn); if (cv) dash(x + 50, true); continue; }
            if (!cn) k.bev(x + 1, y + 2, 36, 20, Desk::sh(k.bg, -.05f));
            k.tc(songcore::effect_name(fx_type(st, f)), x + 1, 36, y + 5, cn ? k.bg : k.ink);
            k.m(hex2(fx_value(st, f)), x + 41, y + 2, ink(5 + 2 * f, cv, k.ink));
        }
    }
    if (!l.wide) return;
    k.window(o + 634, 10, 212, 454, "Other tracks - view only", k.tk(track), false);
    for (int i = 0; i < ROWS; i += 4) k.r(o + 637, 60 + i * 25, 206, 24, alt);
    int x = o + 639;
    for (int t = 0; t < TRACKS; ++t) {
        if (t == track) continue;
        k.bev(x, 38, 28, 20, k.tk(t));
        k.tc(std::to_string(t + 1), x, 28, 41, k.on(k.tk(t), Desk::INK));
        // What sounds beside this phrase: the phrase the same chain row of that track holds.
        const int pid = songcore::phrase_at(*s.project, songcore::chain_at(*s.project, t, pointer_song_row(s)), pointer_chain_row(s));
        const auto* steps = pid >= 0 && pid < int(s.project->phrases.size()) ? &s.project->phrases[size_t(pid)].steps : nullptr;
        for (int i = 0; i < ROWS; ++i) {
            const int y = 60 + i * 25;
            if (steps && i < int(steps->size()) && (*steps)[size_t(i)].note.pitch != -1) k.tc(songcore::note_name((*steps)[size_t(i)].note), x, 28, y + 5, k.soft);
            else k.r(x + 11, y + 11, 6, 2, k.dim);
        }
        x += 29;
    }
}

// Where a modulator goes, in full: there is room for it here.
std::string mod_target(const songcore::ModSlot& m, int i) {
    using D = songcore::ModDest;
    switch (m.dest) {
        case D::VOLUME:        return "Volume";
        case D::PITCH:         return "Pitch";
        case D::FINE_PITCH:    return "Fine pitch";
        case D::FILTER_CUTOFF: return "Cutoff";
        case D::FILTER_RES:    return "Resonance";
        case D::SAMPLE_START:  return "Start";
        default:               return Desk::nice(mod_row_value(m, 1, i));
    }
}

void instrument(Canvas& c, const DxLook& l, const AppState& s) {
    const Page p(c, l, s, 3);
    const Desk& k = p.k;
    const songcore::Instrument& ins = s.project->instruments[size_t(s.currentInstrument)];
    const songcore::InstrumentType type = ins.instrumentType;
    const int track = std::max(0, pointer_track(s));
    InstrumentEditorState is{ins};
    is.sfPresetName = s.sfPresetName;
    is.sfPresetCount = s.sfPresetCount;
    is.sfPresetIndex = s.sfPresetIndex;

    const int gx = p.X + 4, gr = l.wide ? p.R - 226 : p.R, top = 38, rows = instrument_grid_rows(type);
    const float step = float(460 - top) / float(std::max(14, rows));
    const int cw = (gr - gx + 8) / 3, w = cw - 8, h = int(step) - 4;
    k.window(k.win_x(), 10, (l.wide ? gr + 8 : k.win_r()) - k.win_x(), 454, "Instrument " + hex2(ins.id) + " - " + ins.name, k.tk(track));
    for (int row = 0; row < rows; ++row) {
        const InstrumentGridRow& g = instrument_grid_row(type, row);
        const int y = top + int(float(row) * step);
        if (g.section) { k.head(gx, y + 6, Desk::nice(g.section), gr); continue; }
        for (int i = 0; i < 3; ++i) {
            const InstrumentCell cell = g.cells[i];
            const int x = gx + i * cw, ty = y + (h - 12) / 2;
            if (cell == InstrumentCell::NONE) {
                if (i == 0 && g.cells[1] == InstrumentCell::PRESET_SAVE) k.t("Preset", x + 8, ty, k.soft);
                continue;
            }
            const InstrumentCursor at = instrument_grid_cursor(type, cell, g.ccSlot);
            const bool cur = at.row == s.instrumentCursorRow && at.column == s.instrumentCursorColumn;
            if (const char* word = dx_instrument_button(cell)) { k.cell(x, y, w, h, "", word, -1.f, cur, Desk::BUTTON, track); continue; }
            const bool wide = cell == InstrumentCell::NAME || cell == InstrumentCell::PATCH;
            std::string value = cell == InstrumentCell::EQ ? (ins.eqSlot < 0 ? "--" : hex2(ins.eqSlot)) : instrument_cell_text(cell, g.ccSlot, is);
            const int cellW = wide ? 2 * cw - 8 : w;
            const float bar = wide ? -1.f : dx_instrument_fraction(cell, g.ccSlot, ins);
            const Argb kl = cur ? Desk::mix(k.bg, k.ink, .15f) : k.soft, kv = cur ? k.bg : k.ink;
            k.bev(x, y, cellW, h, cur ? k.ink : k.field_fill(), true);
            if (bar >= 0.f) k.r(x + 2, y + h - 5, int(float(cellW - 4) * std::min(1.f, bar)), 3, k.tk(track));
            const std::string label = Desk::nice(dx_instrument_label(cell, g.ccSlot));
            k.t(k.fit(label, cellW - 44), x + 8, ty - (bar >= 0.f ? 2 : 0), kl);
            if (wide) {
                const int cells = (cellW - 84) / 11;
                k.t(k.fit(cur ? c.marquee(value, cells) : value, cellW - 84, 18), x + 76, y + (h - 18) / 2, kv, 18);
                continue;
            }
            const bool digits = Canvas::glyph_count(value) <= 3;
            if (digits && Desk::lw(label) + Desk::vw(value) + 20 <= cellW) k.v(value, x + cellW - 6 - Desk::vw(value), y - (bar >= 0.f ? 2 : 0), h, kv);
            else k.tr(k.fit(value, cellW - Desk::lw(label) - 24), x + cellW - 8, ty - (bar >= 0.f ? 2 : 0), kv);
        }
    }
    if (!l.wide) return;
    const int mx0 = gr + 16, mx = mx0 + 10, mr = k.win_r() - 10, my = 34;
    k.window(mx0, 10, k.win_r() - mx0, 454, "Mods - live, view only", k.tk(track), false);
    const float ms = float(466 - my - 4) / float(std::max<size_t>(8, ins.modSlots.size()));
    for (int i = 0; i < int(ins.modSlots.size()); ++i) {
        const songcore::ModSlot& m = ins.modSlots[size_t(i)];
        const bool on = m.type != songcore::ModType::NONE;
        const int y = my + int(float(i) * ms) + 4;
        k.t(std::to_string(i + 1), mx, y, on ? k.ink : k.soft);
        k.t(on ? mod_row_value(m, 0, i) : "Off", mx + 18, y, on ? k.ink : k.soft);
        if (!on) continue;
        k.tr(k.fit(mod_target(m, i), 100), mr, y, k.soft);
        k.r(mx + 18, y + 20, mr - mx - 60, 8, Desk::mix(k.bg, k.ink, .12f));
        k.r(mx + 18, y + 20, (mr - mx - 60) * m.amount / 255, 8, k.tk(track));
        k.v(hex2(m.amount), mr - 24, y + 15, 18, k.ink);
    }
}

void mixer(Canvas& c, const DxLook& l, const AppState& s) {
    const Page p(c, l, s, 4);
    const Desk& k = p.k;
    const songcore::Project& project = *s.project;
    const MixerCell cur = mixer_cell_at(s.mixerMasterRow, s.mixerCursorColumn);
    const int X = p.X, R = p.R, tint = mixer_cursor_track(s.mixerMasterRow, s.mixerCursorColumn) >= 0 ? s.mixerCursorColumn : std::max(0, pointer_track(s));
    int y = 38;
    const int fh = 456 - y - 22 - 54 - 94 - 20 - 4 - 2 * kMixerSlotStep;
    k.window(k.win_x(), 10, k.win_r() - k.win_x(), y + 22 + fh + 62 - 10 + 2 * kMixerSlotStep, "Mixer - " + project.name, k.tk(tint));

    const auto strip = [&](int t, int x, int w, int volume, const float* peaks, bool audible, bool cursor) {
        const bool all = t < 0;
        const Argb q = all ? k.soft : audible ? k.tk(t) : Desk::mix(k.tk(t), k.bg, .6f), head = all ? Desk::sh(k.bg, -.08f) : q;
        k.bev(x, y, w, 18, head, cursor);
        k.tc(all ? "All" : std::to_string(t + 1), x, w, y + 3, all ? k.ink : k.on(head, Desk::INK));
        const int fy = y + 22, bottom = fy + fh, mid = x + w / 2, kx = mid - 21, ky = std::min(bottom - 20, std::max(fy, bottom - fh * volume / 255 - 10));
        k.bev(mid - 13, fy, 6, fh, Desk::sh(k.bg, -.45f), true);
        k.r(kx + 2, ky + 3, 22, 20, Desk::sh(k.bg, -.3f));
        k.bev(kx, ky, 22, 20, cursor ? k.ink : Desk::sh(k.bg, -.05f));
        k.r(kx + 3, ky + 9, 16, 3, q);
        k.bev(mid + 5, fy, 15, fh, k.well(), true);
        const int n = (fh - 4) / 5;
        for (int ch = 0; ch < 2; ++ch) {
            const float v = audible && peaks && peaks[ch] > 0.f ? dx_meter_scale(peaks[ch]) : 0.f;
            for (int j = 0; j < n; ++j) if (float(j) / float(n) < v) k.r(mid + 7 + 6 * ch, bottom - 3 - (j + 1) * 5 + 1, 5, 4, all ? k.pale() : q);
        }
        const int ty = bottom + 6;
        if (cursor) k.bev(mid - 18, ty + 15, 36, 20, k.ink, true);
        k.v(hex2(volume), mid - 12, ty + 16, 18, cursor ? k.bg : audible ? k.ink : k.soft);
        if (all) k.tc("Mix", x, w, ty, k.soft);
        k.tc(volume == 255 ? "0 dB" : mixer_fader_db(volume), x, w, ty + 37, k.soft);
    };
    const int cw = (R - X - 88) / TRACKS;
    for (int t = 0; t < TRACKS; ++t)
        strip(t, X + t * cw, cw - 6, project.tracks[size_t(t)].volume, s.trackPeaks + t * 2,
              songcore::track_audible(project, t) && songcore::dry_audible(project), cur == MixerCell::TRACK_VOL && s.mixerCursorColumn == t);
    strip(-1, R - 48, 48, project.masterVolume, s.masterPeaks, true, cur == MixerCell::MASTER_VOL);
    k.r(R - 19, y + 22 + fh - 3 - int(float((fh - 4) / 5 * 5) * kMeterGuide), 15, 1, k.ink);   // -14 LUFS

    draw_mixer_slots(c, l, s, X, cw, cw - 6, y + 22 + fh + 59);

    y += 22 + fh + 58 + 12 + 2 * kMixerSlotStep;
    k.window(k.win_x(), y, k.win_r() - k.win_x(), 466 - y, "Master", k.tk(tint), false);
    const Argb title = Desk::mix(k.tk(tint), k.bg, .55f), on_title = k.on(title, Desk::INK);   // the inactive bar's inks
    draw_mixer_loudness(c, l, s, k.win_r() - 44, y + 6, on_title, Desk::mix(on_title, title, .4f),
                        [&](const std::string& t, int tx, int ty, Argb q) { k.t(t, tx, ty, q); });
    y += 30;
    const int pw = (R - X + 8) / 3;
    const auto cell = [&](int at, const char* label, int v, MixerCell mine) {
        k.cell(X + at % 3 * pw, y + at / 3 * 25, pw - 8, 21, label, v < 0 ? "--" : hex2(v), mine == MixerCell::MASTER_EQ ? -1.f : float(v) / 255.f, cur == mine, Desk::FIELD, tint);
    };
    const bool ott = project.masterBusFx == 0;
    cell(0, "Reverb", project.reverbWet, MixerCell::REV_WET);
    cell(1, "Delay", project.delayWet, MixerCell::DLY_WET);
    cell(2, "EQ", project.masterEqSlot, MixerCell::MASTER_EQ);
    cell(3, ott ? "OTT" : "Dust", ott ? project.ottDepth : project.dustDepth, MixerCell::MASTER_FX);
    cell(4, "Limiter", project.limiterPreGain, MixerCell::LIMITER);
    cell(5, "Mix", project.masterVolume, MixerCell::MASTER_VOL);
    y += 52;
    // Since the last CLEAR (A on MIX).
    const std::string loud = mixer_peak_db(std::max(s.masterMaximum[0], s.masterMaximum[1])), room = mixer_headroom(s.limiterInputMaximum);
    const bool number = !room.empty() && std::isdigit(static_cast<unsigned char>(room.back()));
    k.t("Loudest " + (loud == "OVER" ? std::string("over") : loud + (loud == "--" ? "" : " dB")), X, y, k.soft);
    k.tr(number ? "Room left " + room + " dB" : Desk::nice(room), R, y, k.soft);
    if (cur == MixerCell::MASTER_VOL) k.tc("A clear  L+A trim", X, R - X, y, k.soft);
}

// ── The sound browser ───────────────────────────────────────────────────────────────────────────

void sounds(Canvas& c, const DxLook& l, const AppState& s) {
    constexpr int COUNT = 11, H = 22, LY = 96, LB = LY + COUNT * H;
    const Desk k(c, l);
    const int X = 14, R = k.W - 14, track = s.project ? std::clamp(pointer_track(s), 0, 7) : 0;
    const auto& pick = s.studioSynthPicker;
    const Argb q = k.tk(track);
    const bool presets = pick.tab == SoundTab::MODEL;

    // Where the list is.
    static const std::vector<SoundEntry> none;
    const auto& rows = presets ? none : browser_rows(s, pick.tab);
    const int count = presets ? studio::variation_count(s.studioModel) : static_cast<int>(rows.size());
    const int row = std::clamp(presets ? pick.item : pick.rows[static_cast<size_t>(pick.tab)], 0, std::max(0, count - 1));
    const int first = std::clamp(row - COUNT / 2, 0, std::max(0, count - COUNT)), last = std::min(count, first + COUNT);

    SidebarInfo top = top_line(s, "");
    top.hints = pick.confirmReplace ? "A REPLACE     B KEEP" : presets ? "A CHOOSE     B BACK     SELECT HELP" : pick.usedKey.empty() ? "A LOAD     B BACK     SELECT HELP"
                : pick.original ? "A LOAD, KEEP     B UNDO     SELECT HELP" : "A LOAD, KEEP     B CLOSE     SELECT HELP";
    if (!s.studioMessage.empty()) top.hints = s.studioMessage;
    k.desktop();
    k.top_bar(top, "");
    k.window(8, 36, k.W - 16, LB + 30 - 36, "Sounds - for Instrument " + hex2(s.currentInstrument) + (studio_synth_live(s) ? "" : " (draft)"), q);
    const int kind = static_cast<int>(pick.tab), all = static_cast<int>(SoundTab::ALL);
    k.tabs(64, {"Model", "Stars", "Recent", "Factory"}, std::min(kind, all), X, R, track);

    // The kinds, LEFT / RIGHT walks the tabs and then these.
    const int lx = X + 114, rw = R - lx;
    for (int i = all; i < kSoundTabCount; ++i) {
        const int y = LY + (i - all) * H;
        if (i == kind) k.bev(X, y, 100, H - 3, Desk::mix(q, k.bg, .4f), true);
        k.t(Desk::nice(sound_tab_name(static_cast<SoundTab>(i))), X + 8, y + 3, i == kind ? k.on(Desk::mix(q, k.bg, .4f), k.ink) : k.soft);
    }
    k.r(lx - 9, LY, 1, COUNT * H - 4, k.dim);

    std::string current;
    for (int i = first; i < last; ++i) {
        std::string name, type, group;
        bool star = false, used = false;
        if (presets) {
            name = studio_synth_preset_label(s.studioModel, i), type = studio::model_name(s.studioModel);
            used = !s.studioSynthCustom && i == s.studioVariation;
        } else {
            const SoundEntry& e = rows[static_cast<size_t>(i)];
            name = e.variant, type = e.family, group = Desk::nice(e.group);
            used = e.key == pick.usedKey, star = sound_is_favorite(s.settings.soundFavorites, e.key);
        }
        const int y = LY + (i - first) * H, h = H - 3, ty = y + 3;
        const bool on = i == row;
        if (on) { k.bev(lx, y, rw, h, k.ink, true); c.mark_focus(lx, y, rw, h); current = name; }
        const Argb a = on ? k.bg : k.ink, b = on ? Desk::mix(k.bg, k.ink, .25f) : k.soft;
        if (star) k.star(lx + 15, y + h / 2, 6.5f, q);
        const std::string here = used ? "in use" : "";
        const int x1 = lx + 30 + rw * 34 / 100, x2 = lx + 30 + rw * 65 / 100, end = used ? R - 18 - Desk::lw(here) : R - 10;
        k.t(k.fit(name, x1 - 8 - lx - 30), lx + 30, ty, a);
        k.t(k.fit(type, x2 - 8 - x1), x1, ty, b);
        k.t(k.fit(group, end - x2), x2, ty, b);
        if (used) k.tr(here, R - 10, ty, a);
    }
    if (count == 0) {
        const char *a = "No sounds in this kind", *b = "";
        if (pick.tab == SoundTab::FAV) a = "No stars yet", b = "R on a sound stars it";
        else if (pick.tab == SoundTab::RECENT) a = "Nothing used yet", b = "A on a sound uses it";
        else if (!s.soundLibrary.found) a = "Factory sounds not found", b = "Instrument, Load opens .pti files";
        k.tc(a, lx, rw, LY + 90, k.ink);
        k.tc(b, lx, rw, LY + 114, k.soft);
    }
    const auto tab = [&](int n, char dir, int right) {
        const std::string t = std::to_string(n);
        if (dir == 'v') k.tab_down(right - 54, LB + 4, 54, t, track);
        else theme_desktop().scroll_tab(c, l, t, dir, right - Desk::lw(t) - 28, LB + 3);
    };
    if (last < count) tab(last + 1, 'v', R);
    if (first > 0) tab(first, '^', R - 64);
    k.t(count ? std::to_string(first + 1) + "-" + std::to_string(last) + " of " + std::to_string(count) : "0 sounds", lx + 30, LB + 7, k.soft);

    // The listening window.
    const int y = LB + 62, h = std::min(100, 462 - y), w = (R - X) * 46 / 100, tx = X + w + 16, step = std::min(24, (h - 12) / 2);
    k.window(8, LB + 32, k.W - 16, 472 - LB - 32, "Listen", q, false);
    DxPlot wave;
    wave.middle = true;
    for (int i = 0; i <= 256; ++i) {
        const float v = pick.previewSounding && s.waveform ? s.waveform[i * (WAVEFORM_SIZE - 1) / 256] : 0.f;
        wave.line.push_back({float(i) / 256.f, .5f + .46f * (std::isfinite(v) ? std::clamp(v, -1.f, 1.f) : 0.f)});
    }
    k.plot(X, y, w, h, wave, track);
    std::string level = "Hold L to listen";
    if (!presets) {
        level += "  " + std::to_string(s.settings.soundPreviewLevel) + "%";
        if (pick.previewCeiling > 0 && s.settings.soundPreviewLevel > pick.previewCeiling) level += ", max " + std::to_string(pick.previewCeiling);
    }
    k.t(k.fit(current, R - tx), tx, y, k.ink);
    k.t(k.fit(level, R - tx), tx, y + step, k.soft);
    k.t(presets ? "A chooses it" : "A loads it, R stars it", tx, y + 2 * step, k.soft);
}

// The synths and a synth's engines: the sound browser's page with the icon beside the list.
void synths(Canvas& c, const DxLook& l, const AppState& s) {
    constexpr int H = 22, LY = 96;
    const Desk k(c, l);
    const int X = 14, R = k.W - 14, track = s.project ? std::clamp(pointer_track(s), 0, 7) : 0;
    const Argb q = k.tk(track);
    const SynthList v = synth_list(s);
    SidebarInfo top = top_line(s, "");
    top.hints = s.studioMessage.empty() ? style::caps(v.keys) : s.studioMessage;
    k.desktop();
    k.top_bar(top, "");
    k.window(8, 36, k.W - 16, 472 - 36, std::string(v.engines ? "Engines - " : "Synths - ") + v.subtitle, q);
    k.tabs(64, {v.title}, 0, X, R, track);
    draw_synth_list(c, theme_desktop(), l, v, {X, R, LY, H, H - 3, 3, k.ink, k.soft, k.dim,
        [&](int x, int y, int w, int h, bool on) -> std::pair<Argb, Argb> {
            if (!on) return {k.ink, k.soft};
            k.bev(x, y, w, h, k.ink, true);
            c.mark_focus(x, y, w, h);
            return {k.bg, Desk::mix(k.bg, k.ink, .25f)};
        },
        [&](int x, int y, int w, int h) {
            const Argb g = Desk::mix(q, k.bg, .4f);
            k.bev(x, y, w, h, g, true);
            return k.on(g, k.ink);
        },
        [&](int n, char dir, int right, int y) {
            const std::string t = std::to_string(n);
            if (dir == 'v') k.tab_down(right - 54, y, 54, t, track);
            else theme_desktop().scroll_tab(c, l, t, dir, right - Desk::lw(t) - 28, y - 1);
        }});
}

}  // namespace

// ── The Studio's synth page: the shared pieces (studio_sheet.cpp) where the drawing has them ────

void desktop_studio_arrange(StudioLayout& at, bool advanced) {
    constexpr int TH = 22, TOP = 64, BOT = 462;
    const int X = 14, W0 = DESIGN_W - 28, R = X + W0;
    int y = TOP;
    // Fields and small cells draw 4 px left of their rect (they line up with bare text in the shared screens).
    const auto fields = [&](int top) {
        const int a = W0 * 33 / 100, e = W0 * 23 / 100;
        for (StudioSpot& p : at.spots) {
            if (p.page >= 0) continue;
            if (p.row == 1) p.r = {X + 4, top, a - 8, 22};
            else if (p.row == 2) p.r = {X + a + 4, top, W0 - a - e - 8, 22};
            else if (p.row == kStudioAdvancedRow) p.r = {R - e, top, e, 22};
        }
    };
    const auto tabs = [&](int row, int top) { for (StudioSpot& p : at.spots) if (p.kind == StudioSpotKind::TABS && p.row == row) p.r = {X, top, W0, TH}; };

    if (advanced) {
        fields(y);
        y += 30;
        tabs(kStudioTabsRow, y);
        y += TH + 8;
        if (at.parts.w > 0) {
            at.parts = {X, y, W0, 46};
            tabs(kStudioPartsRow, y + 22);
            y += 56;
        }
        std::vector<StudioSpot*> own;
        for (StudioSpot& p : at.spots) if (p.page >= 0) own.push_back(&p);
        const int n = static_cast<int>(own.size());
        if (n <= 12) {   // knobs, and the curves in what is left
            constexpr int G = 10;
            const int kh = std::min(56, (BOT - y - 74) / 3), rows = std::max(1, (n + 3) / 4), ph = std::min(BOT - y - rows * kh - 10, 160), w = (W0 - 3 * G) / 4;
            at.plot = {X, y, W0, ph};
            y += ph + 12;
            for (int i = 0; i < n; ++i) own[size_t(i)]->r = {X + i % 4 * (w + G) + 4, y + i / 4 * kh + 2, w - 8, kh - 5};
        } else {         // a long list, down the columns
            const int cols = (n + 2) / 3 * 23 > BOT - y ? 4 : 3, rows = (n + cols - 1) / cols, pitch = std::min(26, (BOT - y) / rows), w = (W0 + 8) / cols;
            const int room = BOT - y - rows * pitch;
            if (room >= 70) { at.plot = {X, y, W0, room - 12}; y += room; } else at.plot = {};
            for (int i = 0; i < n; ++i) own[size_t(i)]->r = {X + i / rows * w + 4, y + i % rows * pitch, w - 16, pitch};
        }
        return;
    }

    constexpr int RH = 24, G = 12;
    const int kh = std::min(122, BOT - y - 2 * (TH + 6) - 86 - 34 - 5 * RH), slack = std::max(0, BOT - y - 2 * (TH + 6) - 86 - 34 - 5 * RH - kh) / 4;
    tabs(kStudioTabsRow, y);
    y += TH + 6 + slack;
    fields(y);
    y += 30 + slack;
    at.head = {X, y - 1, W0, 20};
    y += 24;
    const int w = (W0 - 2 * G) / 3;
    int i = 0;
    for (StudioSpot& p : at.spots) if (p.kind == StudioSpotKind::MACRO) p.r = {X + i++ * (w + G), y, w, kh};
    y += kh + 8 + slack + 34;
    tabs(kStudioPartsRow, y);
    y += TH + 6;
    const int cw = W0 * 29 / 100;
    int firstPage = -1, line = 0;
    for (StudioSpot& p : at.spots) {
        if (p.kind != StudioSpotKind::CONTROL) continue;
        if (firstPage < 0) firstPage = p.page;
        else if (p.page != firstPage && line >= 0) firstPage = p.page, line = -100;   // the second page fills the second column
        const int col = line < 0 ? 1 : 0, at_ = line < 0 ? line + 100 : line;
        p.r = {X + col * cw + 4, y + at_ * RH, (at.low == 1 ? cw : 2 * cw) - 16, RH};
        ++line;
    }
    at.plot = {X + 2 * cw + 4, y, W0 - 2 * cw - 4, 5 * RH - 5};
    y = std::min(y + 5 * RH + 4 + slack, BOT - 18);
    int fx = X;
    for (StudioSpot& p : at.spots) {
        if (p.page >= 0 || p.kind == StudioSpotKind::TABS || p.row == 1 || p.row == 2 || p.row == kStudioAdvancedRow) continue;
        const bool field = p.kind == StudioSpotKind::FIELD;
        p.r = {fx + (field ? 4 : 0), y, p.r.w, 22};
        fx += p.r.w + 8;
    }
}

void desktop_studio_frame(const Desk& k, const std::string& title, int track, const SidebarInfo& side, const StudioLayout& at, bool advanced) {
    SidebarInfo top = side;
    if (const size_t cut = top.page.find('/'); cut != std::string::npos) top.page.replace(cut, 1, " / ");
    const Argb q = k.tk(track >= 0 ? track : std::max(0, side.currentTrack));
    const std::string name = title + " - " + side.subtitle;
    k.desktop();
    k.top_bar(top, "");
    int foot = 472;
    if (!advanced)
        for (const StudioSpot& p : at.spots) if (p.kind == StudioSpotKind::MACRO) foot = p.r.y + p.r.h + 6;
    k.window(8, 36, k.W - 16, foot - 36, advanced ? name + " - every control" : name, q);
    if (foot < 472) k.window(8, foot + 4, k.W - 16, 472 - foot - 4, "Shared by every synth and sample", q, false);
}

bool desktop_page(Canvas& c, const DxLook& l, const AppState& s, DxPage which) {
    c.mark_strip({});   // no wave line in a title bar
    switch (which) {
        case DxPage::SONG:       return song(c, l, s), true;
        case DxPage::CHAIN:      return chain(c, l, s), true;
        case DxPage::PHRASE:     return phrase(c, l, s), true;
        case DxPage::INSTRUMENT: return instrument(c, l, s), true;
        case DxPage::MIXER:      return mixer(c, l, s), true;
        case DxPage::SOUNDS:     return sounds(c, l, s), true;
        case DxPage::SYNTHS:     return synths(c, l, s), true;
        default:                 return false;
    }
}

}  // namespace pt::ui
