#include "ui/screens_dx.h"

#include <algorithm>
#include <cstdint>

#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/navigation.h"
#include "ui/parts_dx.h"
#include "ui/screens_dx_parts.h"
#include "ui/song_pointer.h"
#include "ui/style.h"

namespace pt::ui {

namespace {

ScreenMap screen_map(const AppState& s) {
    static_assert(ScreenMap::ROWS == NAV_ROWS && ScreenMap::COLS == NAV_COLUMNS && ScreenMap::MAIN == NAV_MAIN_ROW);
    ScreenMap m;
    // VISUALIZER is one column left of the grid: there the row slides by one (V S C P I).
    const bool vis = s.currentScreen == ScreenType::VISUALIZER;
    const int first = vis ? -1 : 0;
    for (int i = 0; i < NAV_COLUMNS; ++i)
        m.label[NAV_MAIN_ROW][i] = screen_map_label(first + i < 0 ? ScreenType::VISUALIZER : *SCREEN_GRID[NAV_MAIN_ROW][first + i], true);
    m.left = first > -1;
    m.right = first < 0;
    if (vis) { m.litRow = NAV_MAIN_ROW; m.litCol = 0; return m; }
    // A screen of several columns (PROJECT, MIXER...) and a pop-up stand in the column they were entered from.
    const int own = screen_column(s.currentScreen), from = own < 0 ? s.previousColumn : own;
    const int col = from < 0 || from >= NAV_COLUMNS ? 2 : from;
    for (int row = 0; row < NAV_ROWS; ++row) {
        if (row != NAV_MAIN_ROW) m.label[row][col] = screen_map_label(*SCREEN_GRID[row][col], false);
        if (*SCREEN_GRID[row][col] == s.currentScreen) { m.litRow = row; m.litCol = col; }
    }
    // The pool has its INSTRUMENT beside it.
    const bool poolIns = s.currentScreen == ScreenType::INSTRUMENT && s.instrumentFromPool;
    if (poolIns || s.currentScreen == ScreenType::INST_POOL) m.label[0][4] = screen_map_label(ScreenType::INSTRUMENT, true);
    if (poolIns) { m.litRow = 0; m.litCol = 4; }
    return m;
}

}  // namespace

SidebarInfo sidebar_info(const AppState& s, int screen) {
    SidebarInfo si;
    si.tempo = s.project->tempo;
    si.playing = s.isPlaying;
    si.tracks = 8;
    for (int t = 0; t < 8; ++t) {
        si.note[t] = s.isPlaying && s.trackNotes[t].pitch >= 0 ? songcore::note_name(s.trackNotes[t]) : "";
        si.audible[t] = songcore::track_audible(*s.project, t);
    }
    si.currentTrack = std::clamp(pointer_track(s), -1, 7);
    si.screen = screen;
    dx_live(s, si);
    si.map = screen_map(s);
    return si;
}

// Nothing in it yet: a chain without phrases, a phrase without notes or effects.
bool blank_phrase(const songcore::Project& p, int id) {
    if (id < 0 || id >= static_cast<int>(p.phrases.size())) return true;
    for (const songcore::PhraseStep& st : p.phrases[static_cast<size_t>(id)].steps)
        if (st.note.pitch != -1 || st.fx1Type || st.fx2Type || st.fx3Type) return false;
    return true;
}
bool blank_chain(const songcore::Project& p, int id) {
    if (id < 0 || id >= static_cast<int>(p.chains.size())) return true;
    for (int i = 0; i < 16; ++i) if (songcore::chain_phrase_ref(p.chains[static_cast<size_t>(id)], i) >= 0) return false;
    return true;
}

CellState dx_cell_state(const AppState& s, int row, int col, bool cursor, bool empty, bool playing) {
    if (cursor) return CellState::CURSOR;
    if (s.selection_mode() && s.is_cell_selected(row, col)) return CellState::SELECTED;
    if (playing) return CellState::PLAYING;
    return empty ? CellState::EMPTY : CellState::NORMAL;
}

namespace {

constexpr int FX = 3;   // effects of a phrase step
constexpr int ROWS = 16, SONG_ROWS = 256;   // SONG_ROWS: hex2 row numbers, as the old SONG editor *(default)*

int transpose_of(const songcore::Chain& ch, int i) {
    return i < static_cast<int>(ch.transposeValues.size()) ? static_cast<int8_t>(ch.transposeValues[static_cast<size_t>(i)]) : 0;
}

// Up at the right of the title line, down under the last row; `w`: the grid's width.
void scroll_tabs(DxScreen& x, int first, int total, int w) {
    const int px = x.r.x + w - x.l.px(50);
    if (first > 0) x.p.scroll_tab(x.c, x.l, hex2(first - 1), '^', px, x.l.px(18));
    if (first + ROWS < total) x.p.scroll_tab(x.c, x.l, hex2(first + ROWS), 'v', px, x.y0 + ROWS * x.rowH + x.l.px(4));
}

void draw_song(DxScreen& x) {
    const AppState& s = x.s;
    const DxLook& l = x.l;
    const int first = std::clamp(s.songScrollPosition, 0, SONG_ROWS - ROWS);
    const int gridX = x.r.x + l.px(46), cellW = l.px(48);
    const auto col = [&](int t) { return gridX + t * l.px(444) / 8; };
    x.c.say_rows(x.r.y, x.y0, x.rowH, ROWS, first, 2);
    song_says(x.c, first, SONG_ROWS);
    x.c.say_column(x.r.x, l.px(34), "", true);
    for (int t = 0; t < 8; ++t) x.c.say_column(col(t), cellW, std::to_string(t + 1));
    for (int t = 0; t < 8; ++t)
        x.p.column_head(x.c, l, std::to_string(t + 1), col(t), x.r.y, cellW, t, t == s.cursorColumn - 1);
    for (int i = 0; i < ROWS; ++i) {
        const int row = first + i, y = x.y0 + i * x.rowH;
        x.p.row_label(x.c, l, hex2(row), x.r.x, y, l.px(34), row % 4 == 0, row == s.cursorRow);
        for (int t = 0; t < 8; ++t) {
            const auto& refs = s.project->tracks[static_cast<size_t>(t)].chainRefs;
            const int id = row < static_cast<int>(refs.size()) ? refs[static_cast<size_t>(row)] : -1;
            CellState st = dx_cell_state(s, row, t + 1, row == s.cursorRow && t == s.cursorColumn - 1, id < 0, false);
            if (st == CellState::NORMAL && blank_chain(*s.project, id)) st = CellState::HOLLOW;
            else if (st == CellState::NORMAL && i > 0 && refs[static_cast<size_t>(row - 1)] == id) st = CellState::SOFT;
            x.p.cell(x.c, l, id < 0 ? "--" : hex2(id), col(t), y, cellW, x.cellH, st, t);
            if (s.isPlaying && s.playheads[t].songRow == row && id >= 0) x.p.play_mark(x.c, l, col(t), y, cellW, x.cellH);
        }
    }
    scroll_tabs(x, first, SONG_ROWS, l.px(490));
    const Rect strip = x.c.strip_mark();   // it ends before the tab above the grid
    x.c.mark_strip({strip.x, strip.y, x.r.x + l.px(490 - 64) - strip.x, strip.h});
    if (!l.wide) return;
    // Wide: the chain under the cursor, beside the grid.
    const int px = x.r.x + l.px(544), track = std::clamp(s.cursorColumn - 1, 0, 7);
    const auto& refs = s.project->tracks[static_cast<size_t>(track)].chainRefs;
    const int id = s.cursorRow < static_cast<int>(refs.size()) ? refs[static_cast<size_t>(s.cursorRow)] : -1;
    const bool any = id >= 0 && id < static_cast<int>(s.project->chains.size());
    x.p.side_view(x.c, l, any ? "CHAIN " + hex2(id) : "CHAIN --", px, x.r.y, x.r.x + x.r.w - l.px(6) - px, l.px(370));
    x.p.column_head(x.c, l, "PHR", px + l.px(34), x.r.y, 0, -1, false);
    x.p.column_head(x.c, l, "TSP", px + l.px(100), x.r.y, 0, -1, false);
    for (int i = 0; i < ROWS; ++i) {
        const int ref = any ? songcore::chain_phrase_ref(s.project->chains[static_cast<size_t>(id)], i) : -1, y = x.y0 + i * x.rowH;
        const int tsp = any ? transpose_of(s.project->chains[static_cast<size_t>(id)], i) : 0;
        x.p.row_label(x.c, l, hex1(i), px, y, l.px(20), i % 4 == 0, false);
        x.p.cell(x.c, l, ref < 0 ? "--" : hex2(ref), px + l.px(30), y, l.px(52), x.cellH,
                 ref < 0 ? CellState::EMPTY : blank_phrase(*s.project, ref) ? CellState::HOLLOW : CellState::NORMAL, track);
        x.p.cell(x.c, l, ref < 0 ? "--" : hex2(tsp & 0xFF), px + l.px(92), y, l.px(48), x.cellH,
                 ref < 0 ? CellState::EMPTY : tsp ? CellState::NORMAL : CellState::SOFT, track);
    }
}

struct Fx { int type, value; };
Fx effect_of(const songcore::PhraseStep& st, int f) {
    return f == 0 ? Fx{st.fx1Type, st.fx1Value} : f == 1 ? Fx{st.fx2Type, st.fx2Value} : Fx{st.fx3Type, st.fx3Value};
}

void draw_chain(DxScreen& x) {
    const AppState& s = x.s;
    const DxLook& l = x.l;
    const songcore::Chain& ch = s.project->chains[static_cast<size_t>(s.currentChain)];
    const int track = std::max(0, pointer_track(s));
    const int cx = x.r.x + l.px(26), tx = x.r.x + l.px(86), ax = x.r.x + l.px(186);
    x.c.say_rows(x.r.y, x.y0, x.rowH, ROWS);
    x.c.say_column(x.r.x, l.px(262), "", true);
    x.p.column_head(x.c, l, "PHR", cx, x.r.y, 0, -1, s.cursorColumn == 1);
    x.p.column_head(x.c, l, "TSP", tx + l.px(10), x.r.y, 0, -1, s.cursorColumn == 2);
    x.c.fill_rect(ax, x.y0, 1, 15 * x.rowH + x.cellH, l.empty_ink());
    for (int i = 0; i < ROWS; ++i) {
        const int ref = songcore::chain_phrase_ref(ch, i), y = x.y0 + i * x.rowH;
        const int tsp = transpose_of(ch, i);
        bool playing = false;
        if (s.isPlaying) for (const TrackPlayhead& ph : s.playheads) playing |= ph.chainId == ch.id && ph.chainRow == i;
        x.p.row_label(x.c, l, hex1(i), x.r.x, y, l.px(20), i % 4 == 0, i == s.cursorRow, playing);
        const CellState ps = dx_cell_state(s, i, 1, i == s.cursorRow && s.cursorColumn == 1, ref < 0, false);
        x.p.cell(x.c, l, ref < 0 ? "--" : hex2(ref), cx, y, l.px(52), x.cellH,
                 ps == CellState::NORMAL && blank_phrase(*s.project, ref) ? CellState::HOLLOW : ps, track);
        const CellState ts = dx_cell_state(s, i, 2, i == s.cursorRow && s.cursorColumn == 2, ref < 0, false);
        x.p.cell(x.c, l, ref < 0 ? "--" : hex2(tsp & 0xFF), tx, y, l.px(48), x.cellH, ts == CellState::NORMAL && !tsp ? CellState::SOFT : ts, track);
        if (ref >= 0) x.p.signed_bar(x.c, l, tsp, ax, y, x.cellH, l.px(50), l.px(82), track);
    }
    // The phrase under the cursor row, beside the grid.
    const int ref = songcore::chain_phrase_ref(ch, std::clamp(s.cursorRow, 0, ROWS - 1));
    const bool any = ref >= 0 && ref < static_cast<int>(s.project->phrases.size());
    const int px = x.r.x + l.px(282), right = x.r.x + x.r.w - l.px(6);
    const int c0 = px + l.px(l.wide ? 28 : 36), c1 = px + l.px(l.wide ? 90 : 108), c2 = px + l.px(l.wide ? 134 : 168), f0 = px + l.px(184);
    const int pitch = (x.r.x + x.r.w - f0) / FX;
    x.p.side_view(x.c, l, any ? "PHRASE " + hex2(ref) : "PHRASE --", px, x.r.y, right - px, l.px(370));
    const Rect strip = x.c.strip_mark();   // it ends before that title
    x.c.mark_strip({strip.x, strip.y, px - l.px(16) - strip.x, strip.h});
    x.p.column_head(x.c, l, "NOTE", c0, x.r.y, 0, -1, false);
    x.p.column_head(x.c, l, "VOL", c1, x.r.y, 0, -1, false);
    x.p.column_head(x.c, l, "IN", c2, x.r.y, 0, -1, false);
    if (l.wide) for (int f = 0; f < FX; ++f) x.p.column_head(x.c, l, "FX" + std::to_string(f + 1), f0 + f * pitch, x.r.y, 0, -1, false);
    for (int i = 0; i < ROWS; ++i) {
        const int y = x.y0 + i * x.rowH;
        const songcore::PhraseStep* st = any && i < static_cast<int>(s.project->phrases[static_cast<size_t>(ref)].steps.size())
                                             ? &s.project->phrases[static_cast<size_t>(ref)].steps[static_cast<size_t>(i)] : nullptr;
        const bool on = st && st->note.pitch != -1;
        x.p.row_label(x.c, l, hex1(i), px, y, l.px(15), i % 4 == 0, false, false, true);
        x.p.cell(x.c, l, on ? songcore::note_name(st->note) : "--", c0, y, l.px(on ? 49 : 36), x.cellH, on ? CellState::NORMAL : CellState::EMPTY, track);
        if (on) {
            x.p.level_cell(x.c, l, hex2(st->volume), c1, y, l.px(32), x.cellH, CellState::SOFT, track, float(st->volume) / 127.f);
            x.p.cell(x.c, l, hex2(st->instrument), c2, y, l.px(32), x.cellH, CellState::SOFT, track);
        }
        if (l.wide) for (int f = 0; f < FX; ++f)
            if (const Fx fx = st ? effect_of(*st, f) : Fx{0, 0}; !fx.type) x.p.cell(x.c, l, "--", f0 + f * pitch, y, l.px(24), x.cellH, CellState::EMPTY, track);
            else x.p.effect(x.c, l, songcore::effect_name(fx.type), hex2(fx.value), f0 + f * pitch, y, l.px(76), x.cellH, CellState::NORMAL, CellState::SOFT, track);
    }
}

void draw_phrase(DxScreen& x) {
    const AppState& s = x.s;
    const DxLook& l = x.l;
    const songcore::Phrase& ph = s.project->phrases[static_cast<size_t>(s.currentPhrase)];
    const int track = std::max(0, pointer_track(s));
    // Cursor columns: 0 step, 1 note, 2 volume, 3 instrument, then name and value of each effect.
    const ThemeParts::PhraseCols pc = x.p.phrase_cols(l, x.r.x);
    const int nx = pc.nx + l.px(4), vx = pc.vx + l.px(4), ix = pc.ix + l.px(4), f0 = pc.f0, pitch = pc.pitch;
    x.c.say_rows(x.r.y, x.y0, x.rowH, ROWS);
    x.c.say_column(pc.labX, pc.labW, "", true);
    x.c.say_column(pc.nx, pc.nw, "", true);
    x.c.say_column(pc.vx, pc.vw, "", true);
    x.c.say_column(pc.ix, pc.iw, "", true);
    for (int f = 0; f < FX; ++f) x.c.say_column(f0 + f * pitch, pc.fw, "FX" + std::to_string(f + 1));
    x.p.column_head(x.c, l, "NOTE", nx, x.r.y, 0, -1, s.cursorColumn == 1);
    x.p.column_head(x.c, l, "VOL", vx, x.r.y, 0, -1, s.cursorColumn == 2);
    x.p.column_head(x.c, l, "IN", ix, x.r.y, 0, -1, s.cursorColumn == 3);
    for (int f = 0; f < FX; ++f)
        x.p.column_head(x.c, l, "FX" + std::to_string(f + 1), f0 + f * pitch + pc.fxHeadDx, x.r.y, 0, -1, s.cursorColumn == 4 + 2 * f || s.cursorColumn == 5 + 2 * f);
    int lastVol = -1;
    for (int i = 0; i < ROWS && i < static_cast<int>(ph.steps.size()); ++i) {
        const songcore::PhraseStep& st = ph.steps[static_cast<size_t>(i)];
        const int y = x.y0 + i * x.rowH;
        const bool on = st.note.pitch != -1;
        bool playing = false;
        if (s.isPlaying) for (const TrackPlayhead& h : s.playheads) playing |= h.phraseId == ph.id && h.step == i;
        const auto state = [&](int k, bool empty, bool repeats) {
            const CellState st2 = dx_cell_state(s, i, k, i == s.cursorRow && s.cursorColumn == k, empty, false);
            return st2 == CellState::NORMAL && repeats ? CellState::SOFT : st2;
        };
        x.p.row_label(x.c, l, hex1(i), pc.labX, y, pc.labW, i % 4 == 0, i == s.cursorRow, playing, true);
        x.p.cell(x.c, l, on ? songcore::note_name(st.note) : "---", pc.nx, y, pc.nw, x.cellH, state(1, !on, false), track);
        style::tune_mark(x.c, songcore::phrase_note_cents(*s.project, ph, i), pc.nx + pc.nw - 6, y + x.cellH / 2 - 4,
                         i == s.cursorRow && s.cursorColumn == 1 ? l.pal.ground : l.pal.label);
        x.p.level_cell(x.c, l, on ? hex2(st.volume) : "--", pc.vx, y, pc.vw, x.cellH, state(2, !on, st.volume == lastVol), track,
                       float(st.volume) / 127.f);
        x.p.cell(x.c, l, on ? hex2(st.instrument) : "--", pc.ix, y, pc.iw, x.cellH, state(3, !on, true), track);
        if (on) lastVol = st.volume;
        for (int f = 0; f < FX; ++f) {
            const Fx fx = effect_of(st, f);
            x.p.effect(x.c, l, fx.type ? songcore::effect_name(fx.type) : "---", hex2(fx.value), f0 + f * pitch, y, pc.fw, x.cellH,
                       state(4 + 2 * f, !fx.type, false), state(5 + 2 * f, !fx.type, false), track);
        }
    }
}

}  // namespace

void draw_song_dx(Canvas& c, const AppState& s, const DxLook& l) {
    if (!s.project) return;
    c.set_palette_font(l.pal.font);
    const ThemeParts& p = theme_parts(l.kind);
    if (p.page(c, l, s, DxPage::SONG)) return;
    SidebarInfo si = sidebar_info(s, 0);
    si.subtitle = s.project->name;
    const Rect r = p.frame(c, l, "SONG", -1, si);
    const ThemeParts::GridGeom g = p.grid(l);
    DxScreen x{c, s, l, p, r, g.rowH, g.cellH, r.y + g.headGap};
    draw_song(x);
}

bool draw_screen_dx(Canvas& c, const AppState& s) {
    if (!s.project || s.settings.look == LOOK_OLD) return false;
    const ScreenType sc = s.currentScreen;
    DxLook l = make_look(s.settings);
    l.tint = std::max(0, pointer_track(s));
    c.set_palette_font(l.pal.font);
    const ThemeParts& p = theme_parts(l.kind);
    if (draw_editor_dx(c, s, l, p)) return true;   // first: the EQ opens over any screen
    if (sc == ScreenType::INSTRUMENT) return draw_instrument_dx(c, s, l, p), true;
    if (sc == ScreenType::TABLE) return draw_table_dx(c, s, l, p), true;
    if (sc == ScreenType::MIXER) return draw_mixer_dx(c, s, l, p), true;
    if (sc == ScreenType::PERFORM) return draw_perform_dx(c, s, l, p), true;
    if (sc == ScreenType::VISUALIZER) {   // the page; the layout draws the picture into the marked room
        const Rect r = p.frame(c, l, "VISUALIZER", -1, sidebar_info(s, -1));
        return c.mark_strip(r), true;
    }
    if (sc != ScreenType::SONG && sc != ScreenType::CHAIN && sc != ScreenType::PHRASE) return false;
    const int screen = sc == ScreenType::SONG ? 0 : sc == ScreenType::CHAIN ? 1 : 2;
    const char* name = sc == ScreenType::SONG ? "SONG" : sc == ScreenType::CHAIN ? "CHAIN" : "PHRASE";
    if (p.page(c, l, s, sc == ScreenType::SONG ? DxPage::SONG : sc == ScreenType::CHAIN ? DxPage::CHAIN : DxPage::PHRASE)) return true;
    const int id = sc == ScreenType::CHAIN ? s.currentChain : sc == ScreenType::PHRASE ? s.currentPhrase : -1;
    const int track = s.settings.navSongRelative || sc == ScreenType::SONG ? pointer_track(s) : -1;
    SidebarInfo si = sidebar_info(s, screen);
    if (sc == ScreenType::SONG) si.subtitle = s.project->name;
    // SONG's columns are the tracks: its title carries the song's name instead.
    const std::string title = id >= 0 ? std::string(name) + " " + hex2(id) : name;
    Rect r = p.frame(c, l, title, sc == ScreenType::SONG ? -1 : track, si);
    const ThemeParts::GridGeom g = p.grid(l);
    DxScreen x{c, s, l, p, r, g.rowH, g.cellH, r.y + g.headGap};
    if (sc == ScreenType::SONG) draw_song(x);
    else if (sc == ScreenType::CHAIN) draw_chain(x);
    else draw_phrase(x);
    return true;
}

}  // namespace pt::ui
