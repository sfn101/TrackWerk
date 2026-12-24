#include "ui/screens_dx.h"

#include <algorithm>

#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/song_pointer.h"

namespace pt::ui {

namespace {

constexpr int ROWS = 16, SONG_ROWS = 256;   // SONG_ROWS: hex2 row numbers, as the old SONG editor *(default)*

struct Ctx {
    Canvas& c;
    const AppState& s;
    DxLook l;
    const ThemeParts& p;
    Rect r;
    int rowH, y0;
};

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
    return si;
}

CellState state_of(const AppState& s, int row, int col, bool cursor, bool empty, bool playing) {
    if (cursor) return CellState::CURSOR;
    if (s.selection_mode() && s.is_cell_selected(row, col)) return CellState::SELECTED;
    if (playing) return CellState::PLAYING;
    return empty ? CellState::EMPTY : CellState::NORMAL;
}

void scroll_tabs(Ctx& x, int first, int total) {
    const int px = x.r.x + x.r.w - x.l.px(72);   // right end of the content: the title row above, below the last row
    if (first > 0) x.p.scroll_tab(x.c, x.l, hex2(first), '^', px, x.l.px(12));
    if (first + ROWS < total) x.p.scroll_tab(x.c, x.l, hex2(first + ROWS), 'v', px, x.y0 + ROWS * x.rowH + x.l.px(2));
}

void draw_song(Ctx& x) {
    const AppState& s = x.s;
    const int first = std::clamp(s.songScrollPosition, 0, SONG_ROWS - ROWS);
    const int labelW = x.l.px(36), colW = x.l.px(56);
    for (int t = 0; t < 8; ++t)
        x.p.column_head(x.c, x.l, std::to_string(t + 1), x.r.x + labelW + t * colW + x.l.px(4), x.r.y - x.l.px(8), t,
                        t == s.cursorColumn - 1);
    for (int i = 0; i < ROWS; ++i) {
        const int row = first + i, y = x.y0 + i * x.rowH;
        x.p.row_label(x.c, x.l, hex2(row), x.r.x, y, row % 4 == 0, row == s.cursorRow);
        for (int t = 0; t < 8; ++t) {
            const auto& refs = s.project->tracks[static_cast<size_t>(t)].chainRefs;
            const int id = row < static_cast<int>(refs.size()) ? refs[static_cast<size_t>(row)] : -1;
            bool playing = false;
            for (const TrackPlayhead& ph : s.playheads) playing |= ph.songRow == row && &ph == &s.playheads[t];
            x.p.cell(x.c, x.l, id < 0 ? "--" : hex2(id), x.r.x + labelW + t * colW, y, colW, x.rowH,
                     state_of(s, row, t + 1, row == s.cursorRow && t == s.cursorColumn - 1, id < 0, playing), t);
        }
    }
    scroll_tabs(x, first, SONG_ROWS);
    if (!x.l.wide) return;
    // Wide: the chain under the cursor, beside the grid.
    const int px = x.r.x + labelW + 8 * colW + x.l.px(24);
    const auto& refs = s.project->tracks[static_cast<size_t>(std::clamp(s.cursorColumn - 1, 0, 7))].chainRefs;
    const int id = s.cursorRow < static_cast<int>(refs.size()) ? refs[static_cast<size_t>(s.cursorRow)] : -1;
    x.p.section(x.c, x.l, id < 0 ? "CHAIN" : "CHAIN " + hex2(id), px, x.r.y - x.l.px(8), x.r.x + x.r.w - px);
    if (id < 0 || id >= static_cast<int>(s.project->chains.size())) return;
    const songcore::Chain& ch = s.project->chains[static_cast<size_t>(id)];
    for (int i = 0; i < ROWS; ++i) {
        const int ref = songcore::chain_phrase_ref(ch, i), y = x.y0 + i * x.rowH;
        x.p.row_label(x.c, x.l, hex1(i), px, y, i % 4 == 0, false);
        x.p.cell(x.c, x.l, ref < 0 ? "--" : hex2(ref), px + x.l.px(24), y, x.l.px(48), x.rowH,
                 ref < 0 ? CellState::EMPTY : CellState::NORMAL, std::clamp(s.cursorColumn - 1, 0, 7));
    }
}

void draw_chain(Ctx& x) {
    const AppState& s = x.s;
    const songcore::Chain& ch = s.project->chains[static_cast<size_t>(s.currentChain)];
    const int track = std::max(0, pointer_track(s));
    x.p.column_head(x.c, x.l, "PH", x.r.x + x.l.px(40), x.r.y - x.l.px(8), -1, s.cursorColumn == 1);
    x.p.column_head(x.c, x.l, "TSP", x.r.x + x.l.px(104), x.r.y - x.l.px(8), -1, s.cursorColumn == 2);
    for (int i = 0; i < ROWS; ++i) {
        const int ref = songcore::chain_phrase_ref(ch, i), y = x.y0 + i * x.rowH;
        const int tsp = i < static_cast<int>(ch.transposeValues.size()) ? ch.transposeValues[static_cast<size_t>(i)] : 0;
        bool playing = false;
        for (const TrackPlayhead& ph : s.playheads) playing |= ph.chainId == ch.id && ph.chainRow == i;
        x.p.row_label(x.c, x.l, hex1(i), x.r.x, y, i % 4 == 0, i == s.cursorRow);
        x.p.cell(x.c, x.l, ref < 0 ? "--" : hex2(ref), x.r.x + x.l.px(36), y, x.l.px(60), x.rowH,
                 state_of(s, i, 1, i == s.cursorRow && s.cursorColumn == 1, ref < 0, playing), track);
        x.p.cell(x.c, x.l, ref < 0 ? "--" : hex2(tsp), x.r.x + x.l.px(100), y, x.l.px(60), x.rowH,
                 state_of(s, i, 2, i == s.cursorRow && s.cursorColumn == 2, ref < 0, false), track);
    }
    if (!x.l.wide) return;
    // Wide: the phrase under the cursor row, beside the grid.
    const int ref = songcore::chain_phrase_ref(ch, std::clamp(s.cursorRow, 0, ROWS - 1));
    const int px = x.r.x + x.l.px(200);
    x.p.section(x.c, x.l, ref < 0 ? "PHRASE" : "PHRASE " + hex2(ref), px, x.r.y - x.l.px(8), x.r.x + x.r.w - px);
    if (ref < 0) return;
    const auto& steps = s.project->phrases[static_cast<size_t>(ref)].steps;
    for (int i = 0; i < ROWS && i < static_cast<int>(steps.size()); ++i) {
        const int y = x.y0 + i * x.rowH;
        x.p.row_label(x.c, x.l, hex1(i), px, y, i % 4 == 0, false);
        x.p.cell(x.c, x.l, songcore::note_name(steps[static_cast<size_t>(i)].note), px + x.l.px(24), y, x.l.px(60), x.rowH,
                 steps[static_cast<size_t>(i)].note.pitch == -1 ? CellState::EMPTY : CellState::NORMAL, track);
    }
}

void draw_phrase(Ctx& x) {
    const AppState& s = x.s;
    const songcore::Phrase& ph = s.project->phrases[static_cast<size_t>(s.currentPhrase)];
    const int track = std::max(0, pointer_track(s));
    // Columns: step, note, vol, inst, then three effects (name + value). Cursor columns 0..9.
    const int xs[10] = {0, 36, 100, 152, 204, 260, 312, 368, 420, 476};
    const int ws[10] = {30, 60, 48, 48, 52, 44, 52, 44, 52, 44};
    const char* heads[10] = {"", "NOTE", "VOL", "INS", "FX1", "", "FX2", "", "FX3", ""};
    for (int k = 1; k < 10; ++k)
        if (*heads[k]) x.p.column_head(x.c, x.l, heads[k], x.r.x + x.l.px(xs[k]) + x.l.px(4), x.r.y - x.l.px(8), -1,
                                      s.cursorColumn == k || s.cursorColumn == k + 1);
    for (int i = 0; i < ROWS && i < static_cast<int>(ph.steps.size()); ++i) {
        const songcore::PhraseStep& st = ph.steps[static_cast<size_t>(i)];
        const int y = x.y0 + i * x.rowH;
        const bool on = st.note.pitch != -1;
        bool playing = false;
        for (const TrackPlayhead& h : s.playheads) playing |= h.phraseId == ph.id && h.step == i;
        const int fx[3][2] = {{st.fx1Type, st.fx1Value}, {st.fx2Type, st.fx2Value}, {st.fx3Type, st.fx3Value}};
        std::string text[10] = {"", songcore::note_name(st.note), on ? hex2(st.volume) : "--", on ? hex2(st.instrument) : "--"};
        bool empty[10] = {};
        empty[1] = !on; empty[2] = empty[3] = !on;
        for (int f = 0; f < 3; ++f) {
            text[4 + 2 * f] = fx[f][0] ? songcore::effect_name(fx[f][0]) : "---";
            text[5 + 2 * f] = fx[f][0] ? hex2(fx[f][1]) : "--";
            empty[4 + 2 * f] = empty[5 + 2 * f] = !fx[f][0];
        }
        x.p.row_label(x.c, x.l, hex1(i), x.r.x, y, i % 4 == 0, i == s.cursorRow && s.cursorColumn == 0);
        for (int k = 1; k < 10; ++k)
            x.p.cell(x.c, x.l, text[k], x.r.x + x.l.px(xs[k]), y, x.l.px(ws[k]), x.rowH,
                     state_of(s, i, k, i == s.cursorRow && s.cursorColumn == k, empty[k], playing && k == 1), track);
    }
}

}  // namespace

void draw_song_dx(Canvas& c, const AppState& s, const DxLook& l) {
    if (!s.project) return;
    c.set_palette_font(l.pal.font);
    const ThemeParts& p = theme_parts(l.kind);
    const int track = pointer_track(s);
    Ctx x{c, s, l, p, p.frame(c, l, "SONG", track >= 0 ? track : -1, sidebar_info(s, 0)), l.px(23), l.px(66)};
    draw_song(x);
}

bool draw_screen_dx(Canvas& c, const AppState& s) {
    if (!s.project || s.settings.look == LOOK_OLD) return false;
    const ScreenType sc = s.currentScreen;
    if (sc != ScreenType::SONG && sc != ScreenType::CHAIN && sc != ScreenType::PHRASE) return false;
    DxLook l = make_look(s.settings);
    c.set_palette_font(l.pal.font);
    const ThemeParts& p = theme_parts(l.kind);
    const int screen = sc == ScreenType::SONG ? 0 : sc == ScreenType::CHAIN ? 1 : 2;
    const char* name = sc == ScreenType::SONG ? "SONG" : sc == ScreenType::CHAIN ? "CHAIN" : "PHRASE";
    const int id = sc == ScreenType::CHAIN ? s.currentChain : sc == ScreenType::PHRASE ? s.currentPhrase : -1;
    const int track = s.settings.navSongRelative || sc == ScreenType::SONG ? pointer_track(s) : -1;
    const SidebarInfo si = sidebar_info(s, screen);
    const std::string title = id >= 0 ? std::string(name) + " " + hex2(id) : name;
    Rect r = p.frame(c, l, title, track >= 0 ? track : -1, si);
    Ctx x{c, s, l, p, r, l.px(23), l.px(66)};
    if (sc == ScreenType::SONG) draw_song(x);
    else if (sc == ScreenType::CHAIN) draw_chain(x);
    else draw_phrase(x);
    return true;
}

}  // namespace pt::ui
