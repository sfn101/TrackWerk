// The new look's pickers held open over the tracker (effect, MIDI destination, instrument) and its quick help.
#include <algorithm>
#include <numeric>
#include <sstream>

#include "songcore/effects.h"
#include "ui/first_beat.h"
#include "ui/help_text.h"
#include "ui/helpers.h"
#include "ui/modules/fx_helper_overlay.h"
#include "ui/modules/help_overlay.h"
#include "ui/modules/instrument_picker_overlay.h"
#include "ui/modules/map_picker_overlay.h"
#include "ui/parts_dx.h"
#include "ui/screens_dx.h"

namespace pt::ui {

namespace {

// A line of a picker: the cursor's is filled.
void line(const Dx& d, const std::string& s, int x, int y, int w, int h, bool cursor, bool quiet, int align) {
    const Argb fill = d.p.bar_fill(d.l, d.l.track(0));
    if (cursor) d.p.box(d.c, d.l, x, y, w, h, fill);
    dx_label(d, s, x + 6, y, w - 12, h, cursor ? d.l.ink_on(fill) : quiet ? d.l.pal.label : d.l.pal.text, align);
}

// A card whose top stays where the tallest group puts it, so the text does not move from group to group.
Rect stack_card(const Dx& d, int w, int head, int rows, int maxRows, int& step, const std::string& title, int more = 0) {
    step = std::min(22, (DESIGN_H - 24 - 58 - head) / std::max(1, maxRows));
    draw_modal_backdrop(d.c);
    const int tall = 58 + head + rows * step + more, y = (DESIGN_H - 58 - head - maxRows * step) / 2;
    const Rect r{(DESIGN_W - w) / 2, more ? std::min(y, DESIGN_H - 4 - tall) : y, w, tall};
    d.p.dialog(d.c, d.l, r, title);
    return {r.x + 16, r.y + 42, w - 32, r.h - 58};
}

void group_head(const Dx& d, const std::string& s, int x, int y, int w, int h, bool open) {
    dx_label(d, s, x, y, w, h, open ? d.l.pal.text : d.l.pal.label);
    const int from = d.width(s) + 10;
    if (open) d.c.fill_rect(x + from, y + h / 2, w - from, 1, d.l.pal.label);
}

void draw_fx(const Dx& d, const FxHelperState& s) {
    const FxGroup* group = s.open_group();
    if (!s.isOpen || !group) return;
    const auto knob_text = [](const FxGroup& in, int i) {
        const std::string& name = in.names[static_cast<size_t>(i)];
        return songcore::effect_name(in.codes[static_cast<size_t>(i)]) + (name.empty() ? "" : " " + name);
    };
    const bool named = std::any_of(group->names.begin(), group->names.end(), [](const std::string& n) { return !n.empty(); });
    const int cardW = d.l.kind == ThemeKind::LINE ? 632 : 600, cols = group->cols, listed = s.layout.count() + group->rows();
    std::vector<int> wide(size_t(cols), (cardW - 32) / cols), extra(size_t(group->rows()), 0);
    int more = 0;
    if (named && d.l.kind == ThemeKind::LINE) {   // whole names: each column as wide as it needs, and a name still too long stands on two lines
        std::fill(wide.begin(), wide.end(), 0);
        for (int i = 0; i < group->size(); ++i) wide[size_t(i % cols)] = std::max(wide[size_t(i % cols)], d.width(knob_text(*group, i)) + 16);
        int spare = cardW - 32 - std::accumulate(wide.begin(), wide.end(), 0);
        for (; spare < 0; ++spare) --*std::max_element(wide.begin(), wide.end());
        for (int& w : wide) w += spare / cols;
        for (int i = 0; i < group->size(); ++i) {
            int& e = extra[size_t(i / cols)];
            if (!e && d.width(knob_text(*group, i)) > wide[size_t(i % cols)] - 16 && 58 + 80 + listed * 22 + more + 12 <= DESIGN_H - 8) e = 12, more += e;
        }
    }
    int step = 0;
    const Rect r = stack_card(d, cardW, 80, listed, s.layout.total_rows(), step, fx_helper_title(s), more);
    const std::vector<std::string> about = fx_description_lines(s);
    for (int i = 0; i < 4 && i < static_cast<int>(about.size()); ++i)
        d.text(dx_fit(d, about[static_cast<size_t>(i)], r.w), r.x, r.y + i * 18, i ? d.l.pal.label : d.l.pal.text);
    int y = r.y + 80;
    for (int g = 0; g < s.layout.count(); ++g) {
        const FxGroup& in = s.layout.groups[static_cast<size_t>(g)];
        group_head(d, in.title, r.x, y, r.w, step, g == s.group);
        y += step;
        if (g != s.group) continue;
        const int cw = r.w / in.cols;
        for (int i = 0; i < in.size(); ++i) {
            const int row = i / in.cols, col = i % in.cols, code = in.codes[static_cast<size_t>(i)];
            if (named) {   // a synth's knobs, with its own names
                const bool here = s.cursorRow == row && s.cursorCol == col;
                const int w = wide[size_t(col)], h = step - 2 + extra[size_t(row)], left = r.x + std::accumulate(wide.begin(), wide.begin() + col, 0);
                const int top = y + row * step + std::accumulate(extra.begin(), extra.begin() + row, 0);
                const std::string text = knob_text(in, i);
                const auto two = extra[size_t(row)] && d.width(text) > w - 16 ? dx_wrap(d.p, d.l, text, w - 16) : std::vector<std::string>{};
                line(d, two.empty() ? dx_fit(d, text, w - 16) : "", left, top, w - 4, h, here, code == songcore::FX_NONE, 0);
                for (size_t k = 0; k < two.size() && k < 2; ++k)
                    d.text(k == 1 && two.size() > 2 ? dx_fit(d, two[1] + " " + two[2], w - 16) : two[k], left + 6, top + 5 + int(k) * 12,
                           here ? d.l.ink_on(d.p.bar_fill(d.l, d.l.track(0))) : d.l.pal.text);
                continue;
            }
            if (d.l.kind == ThemeKind::DESKTOP) {   // the codes stand as they do in the phrase
                const bool cur = s.cursorRow == row && s.cursorCol == col;
                d.p.cell(d.c, d.l, songcore::effect_name(code), r.x + col * cw, y + row * step, cw - 4, step - 2,
                         cur ? CellState::CURSOR : code == songcore::FX_NONE ? CellState::EMPTY : CellState::NORMAL, 0);
                continue;
            }
            line(d, songcore::effect_name(code), r.x + col * cw, y + row * step, cw - 4, step - 2,
                 s.cursorRow == row && s.cursorCol == col, code == songcore::FX_NONE, 1);
        }
        y += in.rows() * step + more;
    }
}

void draw_map(const Dx& d, const MapPickerState& s) {
    if (!s.isOpen) return;
    int step = 0;
    const Rect r = stack_card(d, 460, 0, MAP_SECTION_COUNT + map_section_rows(s.map_section()),
                              MAP_SECTION_COUNT + map_picker_max_rows(), step, "DESTINATION");
    const int cw = r.w / MAP_PICKER_COLS;
    int y = r.y;
    for (int g = 0; g < MAP_SECTION_COUNT; ++g) {
        const auto section = static_cast<MapSection>(g);
        group_head(d, map_section_name(section), r.x, y, r.w, step, g == s.section);
        y += step;
        if (g != s.section) continue;
        for (const MapPickerRow& cells : map_section_layout(section)) {
            const int row = static_cast<int>(&cells - map_section_layout(section).data());
            for (int col = 0; col < static_cast<int>(cells.size()); ++col)
                line(d, cells[static_cast<size_t>(col)]->name, r.x + col * cw, y + row * step, cw - 4, step - 2,
                     s.cursorRow == row && s.cursorCol == col, false, 0);
        }
        y += map_section_rows(section) * step;
    }
}

void draw_instruments(const Dx& d, const InstrumentPickerState& s, const std::vector<songcore::Instrument>& instruments) {
    if (!s.isOpen) return;
    constexpr int STEP = 23;
    const Rect r = dx_card(d, 460, 58 + INSTRUMENT_PICKER_ROWS * STEP + 24, "INSTRUMENT");
    const int n = std::min(s.count, static_cast<int>(instruments.size()));
    for (int k = 0; k < INSTRUMENT_PICKER_ROWS && s.top + k < n; ++k) {
        const int i = s.top + k;
        if (i < 0) continue;
        const songcore::Instrument& ins = instruments[static_cast<size_t>(i)];
        line(d, hex2(i) + "  " + instrument_label(ins), r.x, r.y + k * STEP, r.w, STEP - 2, i == s.cursor,
             songcore::instrument_is_free(ins), 0);
    }
    d.text("A CHOOSE   B BACK", r.x + 6, r.y + r.h - 12, d.l.pal.label);
}

}  // namespace

void draw_pickers_dx(Canvas& c, const AppState& s) {
    if (!s.fxHelper.isOpen && !s.mapPicker.isOpen && !s.instrumentPicker.isOpen) return;
    const Dx d = dx_begin(c, s);
    c.reset_clip();
    draw_fx(d, s.fxHelper);
    draw_map(d, s.mapPicker);
    if (s.project) draw_instruments(d, s.instrumentPicker, s.project->instruments);
}

void draw_help_panel_dx(Canvas& c, const AppState& s, HelpTopic topic) {
    const Dx d = dx_begin(c, s);
    c.reset_clip();
    const auto& entry = help_entry(topic);
    std::vector<const char*> actions;   // at most five, without the full help's headings
    for (const char* key : entry.keys)
        if (key && *key && !help_key_is_heading(key) && actions.size() < 5) actions.push_back(key);
    if (actions.empty())
        for (const char* text : {entry.line2, entry.line3}) if (*text) actions.push_back(text);
    const auto titleLength = help_title_length(entry.line1);
    const char* about = entry.line1 + titleLength;
    if (*about == ':') ++about;

    const int w = std::min(592, c.page_w() - 12);
    struct Line { std::string text; Argb ink; int gap; };
    std::vector<Line> lines;
    int high = 0;
    const auto add = [&](const char* text, Argb ink) {   // wrapped: nothing of an entry is cut
        std::istringstream words(dx_keys(text));
        std::string word, at;
        int gap = 6;
        const auto put = [&] { lines.push_back({at, ink, gap}); high += 18 + gap; gap = 0; };
        while (words >> word) {
            if (!at.empty() && d.width(at + " " + word) > w - 32) { put(); at = "  " + word; }
            else at += (at.empty() ? "" : " ") + word;
        }
        if (!at.empty()) put();
    };
    std::string lead = about;
    if (const size_t at = lead.find_first_not_of(' '); d.l.kind == ThemeKind::DESKTOP && at != std::string::npos && lead[at] >= 'a' && lead[at] <= 'z') lead[at] -= 32;
    add(lead.c_str(), d.l.pal.label);
    for (const char* text : actions) add(text, d.l.pal.text);
    // A smaller page shows the start of it; A opens the whole text, which scrolls.
    while (lines.size() > 1 && 58 + high + 30 > c.page_h() - help_overlay_geometry::FOOT_H) high -= 18 + lines.back().gap, lines.pop_back();
    const Rect r = dx_card(d, w, 58 + high + 30, std::string(entry.line1, titleLength));
    if (c.hints) c.hints->place = Canvas::Place::TOP;   // clear of the strip under it
    int y = r.y;
    for (const Line& one : lines) { y += one.gap; d.text(one.text, r.x, y, one.ink); y += 18; }
    const std::string keys = "A DETAILS   B/SELECT BACK";
    d.text(d.width(keys) > r.w ? "A DETAILS   B BACK" : keys, r.x, r.y + r.h - 12, d.l.pal.label);
}

void draw_help_strip_dx(Canvas& c, const AppState& s) {
    const Dx d = dx_begin(c, s);
    const int h = help_overlay_geometry::FOOT_H, y = DESIGN_H - h;   // the full help stays above it
    const FirstBeat& fb = s.firstBeat;
    const bool going = fb.active && fb.step != FirstBeatStep::DONE;
    c.begin_layer(false, Canvas::Place::BOTTOM);
    c.reset_clip();
    if (d.l.kind == ThemeKind::DESKTOP) d.p.box(c, d.l, 0, y, c.page_w(), h, d.l.pal.panel);
    else c.fill_rect(0, y, c.page_w(), h, d.l.pal.panel);
    const std::string start = !fb.active ? "START LEARN THE BASICS STEP BY STEP" : going ? "START END   L STEP BACK" : "START CLOSE THE CARD";
    const int gap = c.hints ? 10 : 24, x = gap + d.width("FIRST BEAT") + gap;
    d.text("FIRST BEAT", gap, y + 8, d.l.pal.text);
    d.text(c.hints ? dx_fit(d, start, c.page_w() - x - 4) : start, x, y + 8, d.l.pal.label);
}

}  // namespace pt::ui
