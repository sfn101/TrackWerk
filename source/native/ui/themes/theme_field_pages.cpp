// FIELD's own pages, laid out as its drawings are (specs/themes/sketch/: fourteenth to twentieth.cpp, th == FI).
// Everything else is the shared layout drawn with theme_field.cpp's parts.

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
#include "ui/themes/field_kit.h"

namespace pt::ui {

namespace {

constexpr int ROWS = 16, SONG_ROWS = 256, TRACKS = 8, FX = 3;
constexpr int Y = 52, PY = 25, H = 21, HEAD = 25;   // the grids: first row, row pitch, cell height, column heads

struct Page {
    Field k;
    const AppState& s;
    SidebarInfo side;
    int X, R;

    Page(Canvas& c, const DxLook& l, const AppState& state, int screen, const std::string& title)
        : k(c, l), s(state), side(sidebar_info(state, screen)), X(k.X), R(k.R) {
        k.panel(title, -1, side);
    }

    void none(int x, int w, int y, Argb q) const { k.r(x + w / 2 - 4, y + H / 2 - 1, 8, 2, q); }
    void number(const std::string& n, int x, int w, int row, int y, bool playing) const {
        k.row_number(n, x, y + 1, w, H - 2, y + (H - 12) / 2, playing, row % 4 == 0);
    }
    // A chain or phrase number: its colour sunk into the ground, a bar of it on top where it changes, an outline with nothing in it.
    void ref(int id, int x, int w, int y, int track, CellState st, bool fresh, bool hollow, bool playing) const {
        const bool cursor = st == CellState::CURSOR, chosen = st == CellState::SELECTED;
        const Argb c = k.tk(track), lit = k.on(c, Desk::INK);
        k.mark(cursor, x, y - 2, w, H + 4);
        if (cursor) k.r(x, y - 2, w, H + 4, c);
        else if (chosen) k.r(x, y - 2, w, H + 4, k.low(track, .6f));
        else if (id >= 0 && hollow) k.outline(x, y - 1, w, H + 2, k.dim, k.bg);
        else if (id >= 0) {
            k.r(x, y - 2, w, PY, k.low(track));
            if (fresh) k.r(x, y - 2, w, 3, c);
        }
        if (id < 0) none(x, w, y, cursor ? lit : k.dim);
        else k.v(hex2(id), x + (w - 24) / 2, y, H, cursor ? lit : hollow && !chosen ? k.soft : k.ink);
        k.r(x, y + H - 2, playing ? w : 0, 3, cursor ? lit : k.ink);
    }
    // The row it leads to, in the narrow column at the right of a grid.
    void row_tab(const std::string& to, bool up, int x, int y, int track) const {
        const Argb q = k.on(k.tk(track), Desk::INK);
        k.r(x, y, 26, 34, k.tk(track));
        k.tc(to, x, 26, up ? y + 17 : y + 5, q);
        if (up) for (int j = 0; j < 5; ++j) for (int e = -1; e < 2; e += 2) k.r(x + 12 + e * (4 - j), y + 12 - j, 2, 2, q);
        else k.chev_down(x + 12, y + 22, q);
    }
    // The page this one leads to, for reading, on a quiet panel.
    void view(const std::string& s, int x) const {
        k.r(x - 8, 2, R - x + 12, 452, k.pan);
        k.t(s, x, 7, k.ink);
        k.tr("view only", R - 4, 7, k.quiet(k.pan));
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
std::string track_name(const AppState& s, int t) { return Desk::nice(dx_track_sound(s, t)); }

// The chain's phrases and transposes: the CHAIN page and, for reading, beside SONG. `own`: the page's own.
void chain_rows(const Page& p, const songcore::Chain& ch, int nx, int track, bool own) {
    const Field& k = p.k;
    const AppState& s = p.s;
    const int cx = nx + 26, cw = 48, tx = cx + 64, ax = tx + 84;
    const Argb soft = own ? k.soft : k.quiet(k.pan), c = k.tk(track), lit = k.on(c, Desk::INK);
    k.t("Phrase", cx, HEAD, soft);
    k.t("Transpose", tx, HEAD, soft);
    k.r(ax, Y, 1, 15 * PY + H, k.dim);
    for (int i = 0; i < ROWS; ++i) {
        const int y = Y + i * PY, id = songcore::chain_phrase_ref(ch, i), t = transpose_of(ch, i);
        bool playing = false;
        if (s.isPlaying) for (const TrackPlayhead& h : s.playheads) playing |= h.chainId == ch.id && h.chainRow == i;
        p.number(hex1(i), nx, 20, i, y, playing);
        const auto state = [&](int col) {
            return own ? dx_cell_state(s, i, col, i == s.cursorRow && s.cursorColumn == col, id < 0, false) : id < 0 ? CellState::EMPTY : CellState::NORMAL;
        };
        p.ref(id, cx, cw, y, track, state(1), id != (i ? songcore::chain_phrase_ref(ch, i - 1) : -1), phrase_empty(s, id), false);
        const CellState ts = state(2);
        const bool cur = ts == CellState::CURSOR, chosen = ts == CellState::SELECTED;
        if (cur || chosen) k.r(tx - 5, y - 2, 34, H + 4, cur ? c : k.low(track, .6f));
        k.mark(cur, tx - 5, y - 2, 34, H + 4);
        if (id < 0) { p.none(tx, 24, y, cur ? lit : k.dim); continue; }
        k.v(hex2(t & 0xFF), tx, y, H, cur ? lit : t || chosen ? k.ink : soft);
        if (!t) { k.r(ax - 3, y + H / 2 - 1, 7, 3, soft); continue; }
        const int len = std::min(t > 0 ? 40 : 34, std::abs(t) * 3);
        const std::string word = (t > 0 ? "+" : "") + std::to_string(t);
        k.r(t > 0 ? ax + 1 : ax - len, y + H / 2 - 4, len, 8, c);
        if (t > 0) k.t(word, ax + len + 6, y + 4, soft); else k.t(word, ax + 6, y + 4, soft);
    }
}

void song(Canvas& c, const DxLook& l, const AppState& s) {
    const Page p(c, l, s, 0, "Song");
    const Field& k = p.k;
    const int X = p.X, R = p.R, ct = std::clamp(s.cursorColumn - 1, 0, TRACKS - 1);
    const int first = std::clamp(s.songScrollPosition, 0, SONG_ROWS - ROWS);
    // Wide: the columns the drawing gives sixteen tracks; the chain under the cursor takes the room of 9 to 16.
    const int x0 = X + (l.wide ? 32 : 36);
    const float cw = l.wide ? float(R - x0 - 8) / 16.f : float(R - 26 - x0) / 8.f;
    const int cell = l.wide ? int(cw) - 5 : 46, tabs = l.wide ? x0 + int(8.f * cw) : R - 26;
    const auto id_at = [&](int t, int row) {
        const auto& refs = s.project->tracks[size_t(t)].chainRefs;
        return row >= 0 && row < int(refs.size()) ? refs[size_t(row)] : -1;
    };
    c.say_rows(10, Y, PY, 16, first, 2);
    song_says(c, first, SONG_ROWS);
    c.say_column(X, 24, "", true);
    for (int t = 0; t < 8; ++t) c.say_column(x0 + int(float(t) * cw), cell, std::to_string(t + 1));
    for (int t = 0; t < TRACKS; ++t) {
        const int x = x0 + int(float(t) * cw);
        k.r(x, 14, cell, 4, k.tk(t));
        k.tc(std::to_string(t + 1), x, cell, 24, k.ink);
    }
    for (int i = 0; i < ROWS; ++i) {
        const int row = first + i, y = Y + i * PY;
        p.number(hex2(row), X, 24, row, y, false);
        for (int t = 0; t < TRACKS; ++t) {
            const int id = id_at(t, row);
            const bool playing = s.isPlaying && s.playheads[t].songRow == row && id >= 0;
            const CellState st = dx_cell_state(s, row, t + 1, row == s.cursorRow && t == s.cursorColumn - 1, id < 0, false);
            p.ref(id, x0 + int(float(t) * cw), cell, y, t, st, id != id_at(t, row - 1), chain_empty(s, id), playing);
        }
    }
    if (first > 0) p.row_tab(hex2(first - 1), true, tabs, Y, ct);
    if (first + ROWS < SONG_ROWS) p.row_tab(hex2(first + ROWS), false, tabs, Y + 15 * PY + H - 34, ct);
    if (!l.wide) return;
    const int id = id_at(ct, s.cursorRow), side = tabs + 48;
    const bool any = id >= 0 && id < int(s.project->chains.size());
    p.view(any ? "Chain " + hex2(id) : "No chain here", side);
    if (any) chain_rows(p, s.project->chains[size_t(id)], side, ct, false);
}

void chain(Canvas& c, const DxLook& l, const AppState& s) {
    const songcore::Chain& ch = s.project->chains[size_t(s.currentChain)];
    const Page p(c, l, s, 1, "Chain " + hex2(ch.id));
    const Field& k = p.k;
    const int R = p.R, px = p.X + 262;
    const int id = songcore::chain_phrase_ref(ch, std::clamp(s.cursorRow, 0, ROWS - 1));
    const bool any = id >= 0 && id < int(s.project->phrases.size());
    c.say_rows(HEAD - 2, Y, PY, ROWS);
    c.say_column(p.X, 246, "", true);
    chain_rows(p, ch, p.X, std::max(0, pointer_track(s)), true);
    p.view(any ? "Phrase " + hex2(id) : "No phrase here", px);

    const Argb soft = k.quiet(k.pan);
    const int c0 = px + (l.wide ? 28 : 36), c1 = px + (l.wide ? 90 : 108), c2 = px + (l.wide ? 134 : 168), f0 = px + 184, fp = (R - f0) / 3;
    k.t("Note", c0, HEAD, soft);
    k.t("Vol", c1, HEAD, soft);
    k.t("Inst", c2, HEAD, soft);
    if (l.wide) for (int f = 0; f < FX; ++f) k.t("FX" + std::to_string(f + 1), f0 + f * fp, HEAD, soft);
    for (int i = 0; i < ROWS; ++i) {
        const int y = Y + i * PY;
        k.tc(hex1(i), px, 16, y + 4, i % 4 ? soft : k.ink);
        const auto* st = any && i < int(s.project->phrases[size_t(id)].steps.size()) ? &s.project->phrases[size_t(id)].steps[size_t(i)] : nullptr;
        if (st && st->note.pitch != -1) {
            k.v(songcore::note_name(st->note), c0, y, H, k.ink);
            if (!songcore::note_is_off(st->note)) {
                k.v(hex2(st->volume), c1, y, H, soft);
                k.v(hex2(st->instrument), c2, y, H, soft);
            }
        } else k.r(c0 + 4, y + 10, 5, 2, k.dim);
        if (l.wide) for (int f = 0; f < FX; ++f) {
            const int x = f0 + f * fp;
            if (!st || !fx_type(*st, f)) { k.r(x + 8, y + 10, 5, 2, k.dim); continue; }
            k.t(songcore::effect_name(fx_type(*st, f)), x, y + 4, k.on(k.pan, k.hue(-1)));
            k.v(hex2(fx_value(*st, f)), x + 33, y, H, soft);
        }
    }
}

void phrase(Canvas& c, const DxLook& l, const AppState& s) {
    const songcore::Phrase& ph = s.project->phrases[size_t(s.currentPhrase)];
    const int track = std::max(0, pointer_track(s));
    const Page p(c, l, s, 2, "Phrase " + hex2(ph.id));
    const Field& k = p.k;
    const int o = p.X - 140;   // the drawing's own x
    const Argb own = k.tk(track), lit = k.on(own, Desk::INK), fxInk = k.on(k.bg, own);
    static constexpr int AT[6] = {170, 222, 256, 296, 365, 434};
    static const char* const NAME[6] = {"Note", "Vol", "Inst", "FX1", "FX2", "FX3"};
    c.say_rows(HEAD - 2, Y - 3, PY, ROWS);
    c.say_column(o + 140, 18, "", true);
    for (int i = 0; i < 6; ++i) c.say_column(o + AT[i] - 6, i > 2 ? 66 : i ? 34 : 48, NAME[i], i < 3);
    for (int i = 0; i < 6; ++i) k.t(NAME[i], o + AT[i], HEAD, k.soft);
    for (int i = 0; i < ROWS && i < int(ph.steps.size()); ++i) {
        const songcore::PhraseStep& st = ph.steps[size_t(i)];
        const int y = Y + i * PY;
        const bool on = st.note.pitch != -1, off = songcore::note_is_off(st.note);
        if (i % 4 == 0) k.r(p.X, y - 3, k.W - 152, 1, k.pan);
        bool playing = false;
        if (s.isPlaying) for (const TrackPlayhead& h : s.playheads) playing |= h.phraseId == ph.id && h.step == i;
        p.number(hex1(i), o + 140, 18, i, y, playing);
        // The block under a marked cell, and the ink of what stands on it.
        const auto cell = [&](int col, int x, int w, Argb wanted) {
            const CellState cs = dx_cell_state(s, i, col, i == s.cursorRow && s.cursorColumn == col, false, false);
            const bool cur = cs == CellState::CURSOR;
            if (cur || cs == CellState::SELECTED) k.r(o + x, y - 2, w, 24, cur ? own : k.low(track, .6f));
            k.mark(cur, o + x, y - 2, w, 24);
            return cur ? lit : cs == CellState::SELECTED ? k.ink : wanted;
        };
        const auto none = [&](int x, Argb q) { k.r(o + x, y + 10, 5, 2, q == lit ? lit : k.dim); };
        const Argb nk = cell(1, AT[0] - 6, 48, k.ink);
        if (on) k.v(songcore::note_name(st.note), o + AT[0], y, H, nk); else none(AT[0] + 4, nk);
        style::tune_mark(c, songcore::phrase_note_cents(*s.project, ph, i), o + AT[0] + 34, y + H / 2 - 4, nk);
        const Argb vk = cell(2, AT[1] - 4, 32, k.soft), ik = cell(3, AT[2] - 4, 32, k.soft);
        if (on && !off) {
            k.v(hex2(st.volume), o + AT[1], y, H, vk);
            k.v(hex2(st.instrument), o + AT[2], y, H, ik);
        }
        for (int f = 0; f < FX; ++f) {
            const int x = AT[3 + f];
            const Argb nq = cell(4 + 2 * f, x - 3, 34, fxInk), vq = cell(5 + 2 * f, x + 31, 30, k.ink);
            if (!fx_type(st, f)) { none(x + 8, nq); continue; }
            k.t(songcore::effect_name(fx_type(st, f)), o + x, y + 4, nq);
            k.v(hex2(fx_value(st, f)), o + x + 33, y, H, vq);
        }
    }
    if (!l.wide) return;
    // What sounds beside this phrase: the phrase the same chain row of each other track holds.
    int x = o + 652;
    for (int t = 0; t < TRACKS; ++t) {
        if (t == track) continue;
        k.r(x, 18, 22, 3, k.tk(t));
        k.tc(std::to_string(t + 1), x, 22, HEAD, k.soft);
        const int pid = songcore::phrase_at(*s.project, songcore::chain_at(*s.project, t, pointer_song_row(s)), pointer_chain_row(s));
        const auto* steps = pid >= 0 && pid < int(s.project->phrases.size()) ? &s.project->phrases[size_t(pid)].steps : nullptr;
        for (int i = 0; i < ROWS; ++i)
            if (steps && i < int(steps->size()) && (*steps)[size_t(i)].note.pitch != -1)
                k.tc(songcore::note_name((*steps)[size_t(i)].note), x - 3, 28, Y + i * PY + 4, k.soft);
        x += 28;
    }
}

void instrument(Canvas& c, const DxLook& l, const AppState& s) {
    const songcore::Instrument& ins = s.project->instruments[size_t(s.currentInstrument)];
    const songcore::InstrumentType type = ins.instrumentType;
    const Page p(c, l, s, 3, "Instrument " + hex2(ins.id));
    const Field& k = p.k;
    const int track = std::max(0, pointer_track(s));
    InstrumentEditorState is{ins};
    is.sfPresetName = s.sfPresetName;
    is.sfPresetCount = s.sfPresetCount;
    is.sfPresetIndex = s.sfPresetIndex;

    const int gx = p.X, gr = l.wide ? p.R - 226 : p.R, top = 14, rows = instrument_grid_rows(type);
    const float step = float(466 - top) / float(std::max(14, rows));
    const int cw = (gr - gx + 8) / 3, w = cw - 8, h = int(step) - 4;
    for (int row = 0; row < rows; ++row) {
        const InstrumentGridRow& g = instrument_grid_row(type, row);
        const int y = top + int(float(row) * step);
        if (g.section) { k.head(gx, y + 6, Desk::nice(g.section), gr, track); continue; }
        for (int i = 0; i < 3; ++i) {
            const InstrumentCell cell = g.cells[i];
            const int x = gx + i * cw, ty = y + (h - 12) / 2;
            if (cell == InstrumentCell::NONE) {
                if (i == 0 && g.cells[1] == InstrumentCell::PRESET_SAVE) k.t("Preset", x, ty, k.soft);
                continue;
            }
            const InstrumentCursor at = instrument_grid_cursor(type, cell, g.ccSlot);
            const bool cur = at.row == s.instrumentCursorRow && at.column == s.instrumentCursorColumn;
            if (const char* word = dx_instrument_button(cell)) { k.cell(x, y, w, h, "", word, -1.f, cur, Desk::BUTTON, track); continue; }
            const bool wide = cell == InstrumentCell::NAME || cell == InstrumentCell::PATCH;
            const std::string value = cell == InstrumentCell::EQ ? (ins.eqSlot < 0 ? "--" : hex2(ins.eqSlot)) : instrument_cell_text(cell, g.ccSlot, is);
            const std::string label = dx_instrument_label(cell, g.ccSlot);
            if (!wide) { k.cell(x, y, w, h, label, value, dx_instrument_fraction(cell, g.ccSlot, ins), cur, Desk::FIELD, track); continue; }
            const int cellW = 2 * cw - 8, cells = (cellW - 84) / 11;
            const Argb q = cur ? k.on(k.hue(track), Desk::INK) : k.ink;
            k.mark(cur, x - 4, y - 1, cellW + 4, h + 2);
            if (cur) k.r(x - 4, y - 1, cellW + 4, h + 2, k.hue(track));
            k.t(Desk::nice(label), x, ty, cur ? q : k.soft);
            k.t(k.fit(cur ? c.marquee(value, cells) : value, cellW - 84, 18), x + 68, y + (h - 18) / 2, q, 18);
        }
    }
    if (!l.wide) return;
    const int mx0 = gr + 16, mx = mx0 + 12, mr = p.R - 10, my = 36;
    k.r(mx0, 6, p.R - mx0, 446, k.pan);
    k.t("Mods, live", mx, 16, k.ink);
    k.tr("view only", mr, 16, k.quiet(k.pan));
    const float ms = float(452 - my - 4) / float(std::max<size_t>(8, ins.modSlots.size()));
    for (int i = 0; i < int(ins.modSlots.size()); ++i) {
        const songcore::ModSlot& m = ins.modSlots[size_t(i)];
        const bool on = m.type != songcore::ModType::NONE;
        const int y = my + int(float(i) * ms) + 4;
        k.t(std::to_string(i + 1), mx, y, on ? k.ink : k.quiet(k.pan));
        k.t(on ? mod_row_value(m, 0, i) : "Off", mx + 18, y, on ? k.ink : k.quiet(k.pan));
        if (!on) continue;
        k.tr(k.fit(Desk::nice(mod_row_value(m, 1, i)), 100), mr, y, k.quiet(k.pan));
        const int bw = mr - mx - 60;
        k.r(mx + 18, y + 20, bw, 8, Desk::mix(k.pan, k.ink, .12f));
        k.r(mx + 18, y + 20, bw * m.amount / 255, 8, k.tk(track));
        k.v(hex2(m.amount), mr - 24, y + 15, 18, k.ink);
    }
}

void mixer(Canvas& c, const DxLook& l, const AppState& s) {
    const songcore::Project& project = *s.project;
    const Page p(c, l, s, 4, "Mixer");
    const Field& k = p.k;
    const MixerCell cur = mixer_cell_at(s.mixerMasterRow, s.mixerCursorColumn);
    const int X = p.X, R = p.R, tint = mixer_cursor_track(s.mixerMasterRow, s.mixerCursorColumn) >= 0 ? s.mixerCursorColumn : std::max(0, pointer_track(s));
    int y = 14;
    const int fh = 452 - y - 22 - 54 - 94 - 4 - 2 * kMixerSlotStep;

    const auto strip = [&](int t, int x, int w, int volume, const float* peaks, bool audible, bool cursor) {
        const bool all = t < 0;
        float level[2] = {};
        for (int ch = 0; ch < 2; ++ch) if (audible && peaks && peaks[ch] > 0.f) level[ch] = dx_meter_scale(peaks[ch]);
        k.strip(x, y, w, fh, all ? "All" : std::to_string(t + 1), all ? "MIX" : Desk::nice(dx_track_sound(s, t)), hex2(volume),
                volume == 255 ? "0 dB" : mixer_fader_db(volume), float(volume) / 255.f, level, audible, cursor, t);
    };
    const int cw = (R - X - 48 - 16) / TRACKS;
    for (int t = 0; t < TRACKS; ++t)
        strip(t, X + t * cw, cw - 3, project.tracks[size_t(t)].volume, s.trackPeaks + t * 2,
              songcore::track_audible(project, t) && songcore::dry_audible(project), cur == MixerCell::TRACK_VOL && s.mixerCursorColumn == t);
    strip(-1, R - 48, 48, project.masterVolume, s.masterPeaks, true, cur == MixerCell::MASTER_VOL);
    k.r(R - 48, y + 22 + fh - int(float(fh) * kMeterGuide), 48, 1, k.ink);   // -14 LUFS

    draw_mixer_slots(c, l, s, X, cw, cw - 3, y + 22 + fh + 57);

    y += 22 + fh + 58 + 2 * kMixerSlotStep;
    const int lx = draw_mixer_loudness(c, l, s, R, y, k.ink, k.soft, [&](const std::string& t, int tx, int ty, Argb q) { k.t(t, tx, ty, q); });
    k.head(X, y, "Master", lx - 8, tint);
    y += 22;
    const int pw = (R - X + 8) / 3;
    const auto cell = [&](int at, const char* label, int v, MixerCell mine) {
        k.cell(X + at % 3 * pw, y + at / 3 * 25, pw - 8, H, label, v < 0 ? "--" : hex2(v), mine == MixerCell::MASTER_EQ ? -1.f : float(v) / 255.f, cur == mine, Desk::FIELD, tint);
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
    constexpr int COUNT = 11, RH = 25, LY = Field::TOP + 32, LB = LY + COUNT * RH;
    const Field k(c, l);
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
    top.subtitle = "for Instrument " + hex2(s.currentInstrument) + (studio_synth_live(s) ? "" : " (draft)");
    k.full("Sounds", track, top);
    k.hints(top.hints);
    const int kind = static_cast<int>(pick.tab), all = static_cast<int>(SoundTab::ALL);
    k.tabs(Field::TOP, {"Model", "Stars", "Recent", "Factory"}, std::min(kind, all), X, R, track);

    // The kinds, LEFT / RIGHT walks the tabs and then these.
    const int lx = X + 114, rw = R - lx;
    for (int i = all; i < kSoundTabCount; ++i) {
        const int y = LY + (i - all) * RH;
        if (i == kind) k.r(X, y, 100, RH - 3, k.low(track, .6f));
        k.t(Desk::nice(sound_tab_name(static_cast<SoundTab>(i))), X + 8, y + 5, i == kind ? k.ink : k.soft);
    }
    k.r(lx - 9, LY, 1, COUNT * RH - 4, k.dim);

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
        const int y = LY + (i - first) * RH, h = RH - 3, ty = y + 5;
        const bool on = i == row;
        if (on) { k.r(lx, y, rw, h, q); c.mark_focus(lx, y, rw, h); current = name; }
        const Argb lit = k.on(q, Desk::INK), a = on ? lit : k.ink, b = on ? k.on(q, Desk::mix(lit, q, .25f)) : k.soft;
        if (star) k.star(lx + 15, y + h / 2, 6.5f, on ? lit : q);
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
        else theme_field().scroll_tab(c, l, t, dir, right - Desk::lw(t) - 24, LB + 4);
    };
    if (last < count) tab(last + 1, 'v', R);
    if (first > 0) tab(first, '^', R - 64);
    k.t(count ? std::to_string(first + 1) + "-" + std::to_string(last) + " of " + std::to_string(count) : "0 sounds", lx + 30, LB + 7, k.soft);

    // The listening window.
    const int y = LB + 30, h = std::min(100, Field::BOT - y), w = (R - X) * 46 / 100, tx = X + w + 16, step = std::min(24, (h - 12) / 2);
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
    constexpr int RH = 25, LY = Field::TOP + 32;
    const Field k(c, l);
    const int X = 14, R = k.W - 14, track = s.project ? std::clamp(pointer_track(s), 0, 7) : 0;
    const Argb q = k.tk(track);
    const SynthList v = synth_list(s);
    SidebarInfo top = top_line(s, "");
    top.hints = s.studioMessage.empty() ? style::caps(v.keys) : s.studioMessage;
    top.subtitle = v.subtitle;
    k.full(v.engines ? "Engines" : "Synths", track, top);
    k.hints(top.hints);
    k.tabs(Field::TOP, {v.title}, 0, X, R, track);
    draw_synth_list(c, theme_field(), l, v, {X, R, LY, RH, RH - 3, 5, k.ink, k.soft, k.dim,
        [&](int x, int y, int w, int h, bool on) -> std::pair<Argb, Argb> {
            if (!on) return {k.ink, k.soft};
            k.r(x, y, w, h, q);
            c.mark_focus(x, y, w, h);
            const Argb lit = k.on(q, Desk::INK);
            return {lit, k.on(q, Desk::mix(lit, q, .25f))};
        },
        [&](int x, int y, int w, int h) { k.r(x, y, w, h, k.low(track, .6f)); return k.ink; },
        [&](int n, char dir, int right, int y) {
            const std::string t = std::to_string(n);
            if (dir == 'v') k.tab_down(right - 54, y, 54, t, track);
            else theme_field().scroll_tab(c, l, t, dir, right - Desk::lw(t) - 24, y);
        }});
}

}  // namespace

bool field_page(Canvas& c, const DxLook& l, const AppState& s, DxPage which) {
    c.mark_strip({});   // no wave line in the title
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
