#pragma once

// The components every screen is drawn with, one function each (specs/ui-redesign.md, "Components").
// The colour roles are theme fields: GROUND background, BAND rowEvery4th, ACCENT rowCursor, ACCENT 2
// rowSelection, TITLE textTitle, LABEL textParam, VALUE textValue, DIM textEmpty, PLAY textPlayhead,
// SIGNAL vizWave, METER meterLow/Mid/High.

#include <algorithm>
#include <string>

#include "ui/helpers.h"

namespace pt::ui::style {

// ─── Motion: the only four timings ───────────────────────────────────────────────────────────────

constexpr int FAST_MS  = 120;    // something moves to a new place, ease-out
constexpr int FLASH_MS = 150;    // it happened: an edit, a trigger
constexpr int FADE_MS  = 250;    // something leaves
constexpr int PULSE_MS = 1200;   // the playhead marker, the one thing that is alive

// ─── The grid: 21 px rows, 17 px columns ─────────────────────────────────────────────────────────

constexpr int TITLE_H  = ROW_HEIGHT + 3;    // row 0, its rule included
constexpr int BODY_TOP = TITLE_H;           // row 1
constexpr int ROWS     = 17;                // the rows under the title
constexpr int STATUS_H = 17;                // the status line, under the last row

constexpr int col_x(int x, int col) { return x + SIDE_SPACER + col * CHAR_W; }
constexpr int row_y(int y, int row) { return row <= 0 ? y : y + BODY_TOP + (row - 1) * ROW_HEIGHT; }
constexpr int STATUS_TOP = row_y(0, ROWS + 1);

// ─── The three sizes. VALUE is draw_text at FONT_SCALE ───────────────────────────────────────────

constexpr int LABEL_SCALE = 2, LABEL_SPACING = 1, LABEL_CHAR_W = 5 * LABEL_SCALE + LABEL_SPACING;
constexpr int SMALL = 10;

// UI words are capitals; a name the user gave keeps its case.
inline std::string caps(std::string s) {
    for (char& ch : s) if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    return s;
}
// The mark after a note the scale tunes: an arrow down for flat, up for sharp, nothing for 0. 6 x 8.
inline void tune_mark(Canvas& c, int cents, int x, int y, Argb ink) {
    if (cents == 0) return;
    c.fill_rect(x + 2, y, 2, 8, ink);
    const int head = cents < 0 ? 5 : 1;   // the wide row; the tip is outside it
    c.fill_rect(x, y + head, 6, 1, ink);
    c.fill_rect(x + 1, y + head + (cents < 0 ? 1 : -1), 4, 1, ink);
}
inline int label_w(const std::string& s) { return Canvas::text_width(s, LABEL_SPACING, LABEL_SCALE); }
// Both take the row's top and centre the text in the row.
inline void label(Canvas& c, const std::string& s, int x, int rowY, Argb ink) {
    c.draw_text(caps(s), x, rowY + (ROW_HEIGHT - 5 * LABEL_SCALE) / 2, ink, LABEL_SPACING, LABEL_SCALE);
}
inline void value(Canvas& c, const std::string& s, int x, int rowY, Argb ink) {
    c.draw_text(s, x, rowY + TEXT_PADDING, ink, CHAR_SPACING, FONT_SCALE);
}
inline int small_w(const std::string& s) { return Canvas::label_width(caps(s), SMALL); }
inline void small(Canvas& c, const std::string& s, int x, int y, Argb ink) { c.draw_label(caps(s), x, y, ink, SMALL); }

// ─── Components ──────────────────────────────────────────────────────────────────────────────────

// Row 0's ground: BAND, and a DIM rule under it.
inline void title_ground(Canvas& c, int x, int y, int w, const Theme& t) {
    c.fill_rect(x, y, w, TITLE_H - 1, t.rowEvery4th);
    c.fill_rect(x, y + TITLE_H - 1, w, 1, t.textEmpty);
}

// Row 0: the name, what it is about after it, a rule under both. `contextX` 0: two columns after the name.
inline void title_bar(Canvas& c, int x, int y, int w, const std::string& name, const Theme& t,
                      const std::string& context = "", int contextX = 0) {
    title_ground(c, x, y, w, t);
    value(c, name, x + SIDE_SPACER, y, t.textTitle);
    if (!context.empty())
        value(c, context, contextX ? contextX : x + SIDE_SPACER + (Canvas::glyph_count(name) + 2) * CHAR_W, y, t.textParam);
}

// A section's name and a line to `right`. Sections never nest.
inline void section(Canvas& c, int x, int rowY, int right, const std::string& name, const Theme& t) {
    label(c, name, x, rowY, t.textTitle);
    const int from = x + label_w(name) + 8;
    if (right > from) c.fill_rect(from, rowY + ROW_HEIGHT / 2, right - from, 1, t.textEmpty);
}

// A word that does something on A.
inline void action(Canvas& c, const std::string& word, int x, int rowY, bool cursor, const Theme& t) {
    draw_cursor_cell(c, word, x, rowY + TEXT_PADDING, cursor, t.textValue, t);
    c.draw_text(">", x + Canvas::glyph_count(word) * CHAR_W, rowY + TEXT_PADDING, t.textEmpty, CHAR_SPACING, FONT_SCALE);
}

// The one-row bar of a knob: 12 segments, `amount` of `range` lit.
inline void knob_bar(Canvas& c, int x, int y, int w, int h, int amount, int range, const Theme& t) {
    constexpr int SEGMENTS = 12;
    const int lit = range > 0 ? (std::clamp(amount, 0, range) * SEGMENTS + range - 1) / range : 0;
    const int step = w / SEGMENTS;
    for (int i = 0; i < SEGMENTS; ++i)
        c.fill_rect(x + i * step, y, step - 2, h, i < lit ? t.vizWave : with_alpha(t.textEmpty, .5f));
}

// One row of names under the title bar; the current one is underlined, and the selector glides to it.
inline void tab(Canvas& c, int selector, const std::string& name, int x, int rowY, bool current, const Theme& t) {
    label(c, name, x, rowY, current ? t.textValue : t.textParam);
    if (!current) return;
    c.fill_rect(x, rowY + ROW_HEIGHT - 3, label_w(name), 2, t.rowCursor);
    c.mark_selector(selector, x, rowY, label_w(name), ROW_HEIGHT);
}

// The frame of every picture: GROUND inside, a DIM line around it. The drawing itself is SIGNAL.
inline void picture_box(Canvas& c, int x, int y, int w, int h, const Theme& t) {
    c.fill_rect(x, y, w, h, t.background);
    c.stroke_rect(x, y, w, h, t.textEmpty);
}

// The box and title bar of every dialog. Rows inside start at `dialog_row(y, 0)`.
constexpr int DIALOG_PAD = 8;
constexpr int dialog_x(int x) { return x + 1 + SIDE_SPACER; }   // under the title's first letter
constexpr int dialog_h(int rows) { return TITLE_H + 2 * DIALOG_PAD + rows * ROW_HEIGHT; }
constexpr int dialog_row(int y, int row) { return y + TITLE_H + DIALOG_PAD + row * ROW_HEIGHT; }
inline void dialog(Canvas& c, int x, int y, int w, int h, const std::string& name, const Theme& t,
                   const std::string& context = "") {
    draw_modal_box(c, x, y, w, h, t);
    title_bar(c, x + 1, y + 1, w - 2, name, t, context);
}

// A key as the key bar draws it, then what it does. Returns where the next one starts.
constexpr int KEYS_H = 13;
inline int key_hint_w(const std::string& keys, const std::string& does) { return label_w(keys) + 10 + label_w(does); }
inline int key_hint(Canvas& c, int x, int y, const std::string& keys, const std::string& does, const Theme& t) {
    const int keysW = label_w(keys);
    c.panel_rect(x, y, keysW + 6, KEYS_H, with_alpha(t.textValue, .12f), with_alpha(t.textValue, .35f), 3);
    c.draw_text(keys, x + 3, y + 2, t.textTitle, LABEL_SPACING, LABEL_SCALE);
    c.draw_text(does, x + keysW + 10, y + 2, t.textParam, LABEL_SPACING, LABEL_SCALE);
    return x + key_hint_w(keys, does) + 14;
}

}  // namespace pt::ui::style
