#include "ui/screens_dx_parts.h"

#include <algorithm>

#include "songcore/table_automation.h"
#include "ui/helpers.h"
#include "ui/song_pointer.h"

namespace pt::ui {

void draw_table_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    constexpr int LANES = 3;
    const songcore::Table& table = s.project->tables[static_cast<size_t>(s.currentTable)];
    const int track = std::max(0, pointer_track(s));
    const Rect r = p.frame(c, l, "TABLE " + hex2(s.currentTable), s.settings.navSongRelative ? pointer_track(s) : -1, sidebar_info(s, 3));
    // The tic rate is the instrument's; it stands here because this is where it is heard.
    const std::string tic = "TIC " + hex2(s.project->instruments[static_cast<size_t>(s.currentInstrument)].tableTicRate);
    const bool desk = l.kind == ThemeKind::DESKTOP;   // in the title bar, left of the window's buttons
    const int ticX = r.x + r.w - l.px(desk ? 44 : 8) - p.text_width(l, tic, 12);
    p.text(c, l, tic, ticX, l.px(desk ? 16 : 24), desk ? l.ink_on(l.track(track)) : l.label_ink(), 12);
    const Rect strip = c.strip_mark();
    if (strip.w > 0) c.mark_strip({strip.x, strip.y, ticX - l.px(12) - strip.x, strip.h});

    // Cursor columns: 0 row, 1 transpose, 2 volume, then name and value of each effect.
    const int rowH = l.px(22), h = l.px(19), y0 = r.y + l.px(24);
    const int tx = r.x + l.px(50), vx = r.x + l.px(118), f0 = r.x + l.px(194), pitch = l.px(l.wide ? 104 : 86), ax = r.x + l.px(590);
    p.column_head(c, l, "TSP", tx, r.y, 0, -1, s.tableCursorColumn == 1);
    p.column_head(c, l, "VOL", vx, r.y, 0, -1, s.tableCursorColumn == 2);
    for (int f = 0; f < LANES; ++f)
        p.column_head(c, l, "FX" + std::to_string(f + 1), f0 + f * pitch, r.y, 0, -1, s.tableCursorColumn == 3 + 2 * f || s.tableCursorColumn == 4 + 2 * f);
    if (l.wide) c.fill_rect(ax, y0, 1, 15 * rowH + h, l.empty_ink());

    const int count = std::min(16, static_cast<int>(table.rows.size()));
    c.say_rows(r.y - l.px(3), y0, rowH, count);
    c.say_column(r.x - l.px(3), l.px(21), "", true);
    c.say_column(tx - l.px(4), l.px(40), "", true);
    c.say_column(vx - l.px(4), l.px(40), "", true);
    for (int f = 0; f < LANES; ++f) c.say_column(f0 + f * pitch, l.px(76), "FX" + std::to_string(f + 1));
    songcore::TableRow played[16];
    for (int i = 0; i < count; ++i) played[i] = songcore::as_played(table.rows[static_cast<size_t>(i)]);
    const auto ramps = table_automation::find_table_ramp_cells(played, count);
    for (int i = 0; i < count; ++i) {
        const songcore::TableRow& row = table.rows[static_cast<size_t>(i)];
        const int y = y0 + i * rowH;
        const auto state = [&](int k, bool empty) { return dx_cell_state(s, i, k, i == s.tableCursorRow && s.tableCursorColumn == k, empty, false); };
        const auto soft = [](CellState st, bool quiet) { return quiet && st == CellState::NORMAL ? CellState::SOFT : st; };
        p.row_label(c, l, hex1(i), r.x - l.px(3), y, l.px(21), i % 4 == 0, i == s.tableCursorRow, s.tablePlaybackRows[0] == i, true);
        p.cell(c, l, hex2(row.transpose & 0xFF), tx - l.px(4), y, l.px(40), h, soft(state(1, false), row.transpose == 0), track);
        p.cell(c, l, row.volume == -1 ? "--" : hex2(row.volume), vx - l.px(4), y, l.px(40), h, state(2, row.volume == -1), track);
        const int type[LANES] = {row.fx1Type, row.fx2Type, row.fx3Type}, value[LANES] = {row.fx1Value, row.fx2Value, row.fx3Value};
        for (int f = 0; f < LANES; ++f) {
            // Quiet: unset, switched off, or an AUS/AUF no ramp uses.
            const bool quiet = songcore::fx_off(row, f) || !ramps.active(type[f], i, f);
            p.effect(c, l, type[f] ? songcore::effect_name(type[f]) : "---", hex2(value[f]), f0 + f * pitch, y, l.px(76), h,
                     state(3 + 2 * f, !type[f]), soft(state(4 + 2 * f, !type[f]), quiet), track);
            // Each effect column runs through the table at its own speed.
            if (s.tablePlaybackRows[f] == i) c.fill_rect(f0 + f * pitch, y + h, l.px(76), 2, ground_ink(l.pal));
        }
        if (l.wide) p.signed_bar(c, l, static_cast<int8_t>(row.transpose), ax, y, h, l.px(50), l.px(110), track);
    }
}

}  // namespace pt::ui
