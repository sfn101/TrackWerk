// FIELD (specs/themes.md): one big panel in the colour of the track you are on; the rest is calm. The cursor is a
// block of that colour, a control's value a thin bar on or under it. Full-width screens turn the panel into a strip.
// The tools are in field_kit.cpp, the screens with a layout of their own in theme_field_pages.cpp.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

#include "ui/helpers.h"
#include "ui/parts_dx.h"
#include "ui/themes/field_kit.h"
#include "ui/themes/theme_line.h"
#include "ui/themes/tiles_kit.h"

namespace pt::ui {

namespace {

// A value of one word or with a unit, as the drawings write it: "Transient", "0.500 s", "440 Hz". Names stay as they are.
std::string plain(const std::string& s) {
    const std::string first = s.substr(0, s.find(' '));
    const bool number = !first.empty() && std::isdigit(static_cast<unsigned char>(first.back()));
    return number || first == s ? Desk::nice(s) : s;
}
bool dashes(const std::string& s) { return !s.empty() && s.find_first_not_of("-. ") == std::string::npos; }

class FieldTheme : public LineTheme {
public:
    const char* name() const override { return "FIELD"; }
    bool default_side_left() const override { return true; }
    int  sidebar_width(const DxLook&) const override { return Field::PANEL; }
    GridGeom grid(const DxLook&) const override { return {25, 21, 18}; }
    PhraseCols phrase_cols(const DxLook& l, int) const override {
        const int o = l.sideLeft ? 0 : -128;
        return {o + 142, 18, o + 164, 48, o + 218, 32, o + 252, 32, o + 296, 69, 69, 0};
    }
    bool page(Canvas& c, const DxLook& l, const AppState& s, DxPage which) const override { return field_page(c, l, s, which); }

    void light(DxLook& l, int track) const override { l.body = l.track(std::max(0, track)); }   // the panel's colour, where a part names no track

    bool own_parts() const override { return true; }
    void studio_arrange(StudioLayout& at, bool advanced) const override { tiles_studio_arrange(at, advanced, 14, Field::TOP, Field::BOT); }
    void studio_frame(Canvas& c, const DxLook& l, const std::string& title, int track, const SidebarInfo& side, const StudioLayout&, bool) const override {
        SidebarInfo top = side;
        if (const size_t cut = top.page.find('/'); cut != std::string::npos) top.page.replace(cut, 1, " / ");
        const Field k(c, l);
        k.full(title, track, top);
        k.hints(top.hints);
    }
    // Five rows of cells and the strip of tools above the wave: one row more of each than the drawing.
    SamplerBox sampler_box(const Rect&, int) const override { return {14, DESIGN_W - 28, 88, 114, 130, 168, 304, 324, 25}; }
    Argb cursor_fill(const DxLook& l, int track) const override { return track < 0 ? l.body : l.track(track); }
    DxLook wave_look(Canvas& c, const DxLook& l, const Rect& r) const override {
        const Field k(c, l);
        const Argb f = k.low(-1, .86f);
        k.r(r.x, r.y, r.w, r.h, f);
        DxLook in = l;
        in.pal.ground = f;
        in.pal.label = k.quiet(f);
        return in;
    }

    // The screen map in the panel's own ink; the open screen is a block of it.
    void page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const override {
        const Field k(c, l);
        const ScreenMap& m = side.map;
        const Argb f = k.hue(side.currentTrack), q = k.on(f, Desk::INK);
        const int edge = 8, cw = (r.w - 2 * edge) / ScreenMap::COLS, ch = r.h / ScreenMap::ROWS;
        for (int row = 0; row < ScreenMap::ROWS; ++row)
            for (int col = 0; col < ScreenMap::COLS; ++col) {
                const std::string& s = m.label[row][col];
                if (s.empty()) continue;
                const bool lit = row == m.litRow && col == m.litCol;
                const int w = Desk::lw(s), x = r.x + edge + col * cw + (cw - w) / 2, y = r.y + row * ch;
                if (lit) k.r(std::min(x - 4, r.x + edge + col * cw), y - 1, std::max(w + 8, cw), 18, q);
                k.t(s, x, y + 2, lit ? f : q);
            }
        const int mid = r.y + ScreenMap::MAIN * ch + 8;
        if (m.left) k.chev(r.x, mid, false, q);
        if (m.right) k.chev(r.x + r.w - 6, mid, true, q);
    }

    Rect frame(Canvas& c, const DxLook& l, const std::string& title, int track, const SidebarInfo& side) const override {
        const Field k(c, l);
        c.mark_strip({});
        k.panel(title, track, side);
        k.hints(side.hints);
        return {k.X, 14, k.R - k.X, 438};
    }
    Rect frame_full(Canvas& c, const DxLook& l, const std::string& title, int track, const SidebarInfo& side) const override {
        const Field k(c, l);
        c.mark_strip({});
        k.full(title, track, side);
        k.hints(side.hints);
        return {14, Field::TOP, k.W - 28, Field::BOT - Field::TOP};
    }

    // The callers count y from the top of the capitals; the font's box starts 2 or 3 above them.
    int text_width(const DxLook&, const std::string& s, int size) const override { return Desk::lw(size < 15 ? Desk::nice(s) : s, size >= 40 ? 26 : size >= 15 ? 18 : 12); }
    int text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size) const override {
        Field(c, l).t(size < 15 ? Desk::nice(s) : s, x, y - (size < 15 ? 2 : 3), ink, size >= 40 ? 26 : size >= 15 ? 18 : 12);
        return text_width(l, s, size);
    }

    void column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track, bool current) const override {
        const Field k(c, l);
        if (track < 0) { k.t(Desk::nice(s), x, y - 2, current ? k.ink : k.soft); return; }
        k.r(x, y - 12, w, 4, current ? k.ink : k.tk(track));
        k.tc(s, x, w, y - 2, k.ink);
    }

    void cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track) const override {
        level_cell(c, l, s, x, y, w, h, st, track, -1.f);
    }
    // A chain, a value: its colour sunk into the ground. A volume fills its cell as far as it is loud.
    void level_cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track, float level) const override {
        const Field k(c, l);
        const Argb tr = track >= 0 ? k.tk(track) : k.soft;
        const bool cursor = st == CellState::CURSOR, filled = track >= 0 && (st == CellState::NORMAL || st == CellState::PLAYING);
        Argb f = k.bg, q = st == CellState::DIM || st == CellState::SOFT || st == CellState::HOLLOW ? k.soft : k.ink;
        if (cursor) f = tr, q = k.on(tr, Desk::INK);
        else if (st == CellState::SELECTED) f = k.sunk(tr, .6f), q = k.ink;
        else if (filled) f = k.sunk(tr, .74f);
        if (f != k.bg) k.r(x, y - 1, w, h + 2, f);
        if (st == CellState::HOLLOW) k.outline(x, y - 1, w, h + 2, k.dim, k.bg);
        if (level >= 0.f && (filled || st == CellState::SOFT)) {
            k.r(x, y - 1, w, h + 2, k.sunk(tr, .84f));
            k.r(x, y - 1, int(float(w) * std::clamp(level, 0.f, 1.f)), h + 2, k.sunk(tr, .6f));
        }
        k.r(x, y + h - 2, st == CellState::PLAYING ? w : 0, 3, k.ink);
        k.mark(cursor, x, y - 1, w, h + 2);
        if (dashes(s)) { k.r(x + w / 2 - 4, y + h / 2 - 1, 8, 2, cursor ? q : k.dim); return; }
        const int n = Desk::vw(s);
        if (n <= w && Canvas::glyph_count(s) <= 4) k.v(s, x + (w - n) / 2, y, h, q);
        else k.tc(k.fit(s, w - 4), x, w, y + (h - 12) / 2, q);
    }

    void effect(Canvas& c, const DxLook& l, const std::string& name, const std::string& value, int x, int y, int w, int h,
                CellState ns, CellState vs, int track) const override {
        const Field k(c, l);
        const bool none = ns == CellState::EMPTY || vs == CellState::EMPTY || dashes(name);
        const Argb own = k.hue(track), sel = k.low(track, .6f);
        const auto ground = [&](CellState st, int at, int wide) {
            if (st == CellState::CURSOR || st == CellState::SELECTED) k.r(at, y - 1, wide, h + 2, st == CellState::CURSOR ? own : sel);
            k.mark(st == CellState::CURSOR, at, y - 1, wide, h + 2);
        };
        ground(ns, x - 2, 33);
        ground(vs, x + 31, std::min(30, w - 31));
        if (none) { k.r(x + 8, y + h / 2, 5, 2, ns == CellState::CURSOR ? k.on(own, Desk::INK) : k.dim); return; }
        k.t(name, x, y + (h - 12) / 2, ns == CellState::CURSOR ? k.on(own, Desk::INK) : k.on(ns == CellState::SELECTED ? sel : k.bg, own));
        k.v(value, x + 33, y, h, vs == CellState::CURSOR ? k.on(own, Desk::INK) : vs == CellState::SOFT ? k.soft : k.ink);
    }

    void signed_bar(Canvas& c, const DxLook& l, int v, int x, int y, int h, int left, int right, int track) const override {
        const Field k(c, l);
        if (!v) { k.r(x - 3, y + h / 2 - 1, 7, 3, k.soft); return; }
        const std::string n = (v > 0 ? "+" : "") + std::to_string(v);
        const int nw = Desk::lw(n), len = std::max(1, std::min(std::abs(v) * 3, v > 0 ? right - nw - 10 : left - 5));
        k.r(v > 0 ? x + 1 : x - len, y + h / 2 - 4, len, 8, k.hue(track));
        k.t(n, v > 0 ? x + len + 6 : len + nw + 10 <= left ? x - len - 5 - nw : x + 6, y + (h - 12) / 2, k.soft);
    }

    void side_view(Canvas& c, const DxLook& l, const std::string& title, int x, int y, int w, int h) const override {
        const Field k(c, l);
        k.r(x - 8, y - 20, w + 14, h + 24, k.pan);
        if (title.empty()) return;
        k.t(k.fit(Desk::nice(title), w - 64), x, y - 16, k.ink);
        k.tr("view only", x + w, y - 16, k.quiet(k.pan));
    }

    void row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool cursorRow, bool playing, bool) const override {
        Field(c, l).row_number(s, x, y + 1, w, 19, y + 4, playing, beat || cursorRow);
    }
    void play_mark(Canvas& c, const DxLook& l, int x, int y, int w, int h) const override { Field(c, l).r(x, y + h - 2, w, 3, l.pal.text); }

    void value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float f, int track) const override {
        const Field k(c, l);
        k.r(x, y, w, 2, k.pan);
        k.r(x, y, int(float(w) * std::clamp(f, 0.f, 1.f)), 2, k.tk(track));
    }

    void control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, float bar, bool cursor, int track) const override {
        Field(c, l).cell(x, y, w + 4, 21, label, plain(value), bar, cursor, value.empty() ? Desk::BUTTON : Desk::FIELD, track);
    }

    void channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const override {
        Field(c, l).strip(x, y, w, h - 22 - 48, s.track < 0 ? Desk::nice(s.name) : s.name, "", s.value, s.note, s.fader, s.level, s.track < 0 || s.audible, s.cursor, s.track);
    }

    void button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int track) const override {
        Field(c, l).cell(x, y, w, h, "", s, -1.f, cursor, Desk::BUTTON, track);
    }
    void section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track) const override {
        Field(c, l).head(x, y - 4, Desk::nice(s), x + w, track);
    }

    void scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const override {
        const Field k(c, l);
        const Argb f = k.low(-1), q = k.ink;
        const int n = Desk::lw(s), ax = x + 7 + n + 7;
        k.r(x, y, n + 28, 18, f);
        k.t(s, x + 7, y + 3, q);
        if (dir == 'v') k.chev_down(ax + 4, y + 6, q);
        else if (dir == '^') for (int j = 0; j < 5; ++j) for (int e = -1; e < 2; e += 2) k.r(ax + 4 + e * (4 - j), y + 10 - j, 2, 2, q);
        else k.chev(ax, y + 8, dir == '>', q);
    }

    void picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const override {
        const Field k(c, l);
        const auto reads = [&](Argb on) { return contrast_ratio(l.pal.label, on) >= 3.05f; };   // the callers write in the palette's label
        const Argb low = k.low(-1, .86f), f = reads(low) ? low : reads(k.pan) ? k.pan : k.bg;
        k.r(x, y, w, h, f);
        if (!title.empty()) k.t(k.fit(Desk::nice(title), w - 16), x + 8, y + 4, k.quiet(f));
    }

    Argb icon_frame(Canvas& c, const DxLook& l, const Rect& r, const std::string&) const override {
        const Field k(c, l);
        const Argb f = k.low(l.tint);   // a colour panel of the track
        k.r(r.x, r.y, r.w, r.h, f);
        return f;
    }

    void meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const override {
        const Field k(c, l);
        v = std::clamp(v, 0.f, 1.f);
        const Argb q = track < 0 ? k.ink : k.tk(track);
        k.r(x, y, w, h, track < 0 ? k.pan : Desk::mix(q, k.bg, .84f));
        if (h > w) { const int n = int(float(h) * v); k.r(x, y + h - n, w, n, q); }
        else k.r(x, y, int(float(w) * v), h, q);
    }

    void tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int current, int x, int y, int w, bool cursor, int track) const override {
        Field(c, l).tabs(y, names, current, x, x + w, track, cursor);
    }
    int page_tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int open, int x, int y, int w, Argb mark) const override {
        const Field k(c, l);
        k.r(x, y + 17, w, 1, k.pan);
        for (int i = 0; i < int(names.size()); ++i) {
            const std::string s = Desk::nice(names[size_t(i)]);
            const int n = Desk::lw(s) + 18;
            if (i == open) { k.r(x, y, n, 18, k.sunk(mark, .74f)); k.r(x, y, n, 3, mark); }
            k.tc(s, x, n, y + 4, i == open ? k.ink : k.soft);
            x += n;
        }
        return 18;
    }
    int next_tab(Canvas& c, const DxLook& l, const std::string& s, int right, int y, int track) const override {
        const Field k(c, l);
        k.tab_right(right, y, Desk::nice(s), track);
        return right - k.tab_right_w(Desk::nice(s));
    }
    void field(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, int h, bool cursor, int track) const override {
        const bool named = Desk::lw(Desk::nice(label)) + 30 + Desk::lw(value) <= w;   // a long value stands alone
        Field(c, l).cell(x + 4, y, w - 4, std::min(h, 24), named ? label : "", value, -1.f, cursor, Desk::FIELD, track);
    }
    void macro(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, bool cursor, int track) const override {
        Field(c, l).knob(r.x, r.y, r.w, r.h, label, value, level, cursor, r.h >= 74, track);
    }
    void knob(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, int on, bool cursor, int track) const override {
        const Field k(c, l);
        if (on >= 0 && Desk::nice(value).size() <= 3) k.toggle(r.x, r.y, r.w, r.h, label, on != 0, cursor, track);
        else if (on >= 0) k.cell(r.x + 4, r.y + (r.h - 22) / 2, r.w - 4, 22, label, value, -1.f, cursor, Desk::FIELD, track);   // two named choices: a switch would not say which
        else k.knob(r.x, r.y, r.w, r.h, label, value, level, cursor, false, track);
    }
    void plot(Canvas& c, const DxLook& l, const DxPlot& p, const Rect& r, int track) const override { Field(c, l).plot(r.x, r.y, r.w, r.h, p, track); }

    void part_row(Canvas& c, const DxLook& l, const std::vector<DxPart>& parts, int current, const Rect& r, bool cursor) const override {
        const Field k(c, l);
        const int n = std::max(1, int(parts.size())), gap = 10, each = std::min(150, (r.w + gap) / n - gap), h = 24, y = r.y + r.h - h;
        const auto middle = [&](int i) { return float(r.x + i * (each + gap) + each / 2); };
        for (int i = 0; i < int(parts.size()); ++i) {
            const DxPart& part = parts[size_t(i)];
            for (int to = 0; to < int(parts.size()); ++to) {   // up from the part, along its own lane, down onto the other
                if (to == i || !(part.feeds >> to & 1u)) continue;
                const float lane = float(y - 18 + (i % 4) * 4), x0 = middle(i) - 5, x1 = middle(to) + 5;
                k.stroke({{x0, float(y)}, {x0, lane}, {x1, lane}, {x1, float(y - 3)}}, 2.4f, part.ink);
                for (int j = 0; j < 5; ++j) k.r(int(x1) - j, y - 1 - j, 2 * j + 1, 1, part.ink);
            }
            if (!part.pair.empty() && i + 1 < int(parts.size())) {   // two parts joined: what joins them stands between
                const float a = middle(i), b = middle(i + 1), m = (a + b) / 2.f, half = float(Desk::lw(part.pair)) / 2.f + 8.f;
                k.tc(part.pair, int(a), int(b - a), y - 19, k.ink);
                k.stroke({{a, y - 2.f}, {a, y - 13.f}, {m - half, y - 13.f}}, 2.4f, part.ink);
                k.stroke({{m + half, y - 13.f}, {b, y - 13.f}, {b, y - 2.f}}, 2.4f, parts[size_t(i) + 1].ink);
            }
            const int x = r.x + i * (each + gap);
            const std::string name = Desk::nice(part.name) + (part.on ? "" : " off");
            const bool chosen = i == current;
            if (chosen) k.r(x, y, each, h, part.ink); else k.outline(x, y, each, h, part.ink, k.bg);
            k.mark(chosen && cursor, x, y, each, h);
            if (chosen && cursor) c.stroke_rect(x - 3, y - 3, each + 6, h + 6, k.ink, 2);
            k.tc(k.fit(name, each - 8), x, each, y + 6, chosen ? k.on(part.ink, Desk::INK) : part.on ? k.ink : k.soft);
        }
    }

    // A box over a page: the ground again, under a strip of the track's colour, as a full-width page.
    void dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const override {
        const Field k(c, l);
        const Argb f = k.hue(-1);
        k.outline(r.x, r.y, r.w, r.h, k.dim, k.bg);
        k.r(r.x, r.y, r.w, 30, f);
        k.t(k.fit(Desk::nice(title), r.w - 32, 18), r.x + 16, r.y + 7, k.on(f, Desk::INK), 18);
    }
    void key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const override {
        const Field k(c, l);
        k.t(Desk::nice(hints), x, y - 2, k.soft);
    }

    void blocks(Canvas& c, const DxLook& l, const std::vector<DxBlock>& b, const Rect& r, int track) const override {
        const Field k(c, l);
        for (const DxBlock& q : b) {
            const auto at = [](float v, int from, int size) { return from + int(std::clamp(v, 0.f, 1.f) * float(size)); };
            const int x0 = at(q.x, r.x, r.w), x1 = at(q.x + q.w, r.x, r.w), y0 = at(q.y, r.y, r.h), y1 = at(q.y + q.h, r.y, r.h);
            k.r(x0, y0, std::max(1, x1 - x0 - 1), std::max(1, y1 - y0 - 1),
                q.tone == BlockTone::QUIET ? k.dim : q.tone == BlockTone::LIT ? k.ink : k.hue(track));
        }
    }

    // The XY pad: a tinted field, the finger a block where two bars of the track's colour cross.
    void pad(Canvas& c, const DxLook& l, const Rect& r, int x, int y, int track) const override {
        const Field k(c, l);
        k.r(r.x, r.y, r.w, r.h, k.pan);
        for (int i = 1; i < 4; ++i) {
            k.r(r.x + 8 + i * (r.w - 16) / 4, r.y + 8, 1, r.h - 16, k.dim);
            k.r(r.x + 8, r.y + 8 + i * (r.h - 16) / 4, r.w - 16, 1, k.dim);
        }
        k.r(r.x + 8, y - 1, r.w - 16, 3, k.hue(track));
        k.r(x - 1, r.y + 8, 3, r.h - 16, k.hue(track));
        k.r(x - 6, y - 6, 13, 13, k.ink);
    }

    void keyboard(Canvas& c, const DxLook& l, const std::vector<DxPianoKey>& keys, const Rect& r, int track) const override {
        static constexpr int WHITE[12] = {1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1}, BEFORE[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
        const Field k(c, l);
        const int n = int(keys.size()), last = n - 1;
        if (n <= 0) return;
        const int whites = last / 12 * 7 + BEFORE[last % 12] + WHITE[last % 12];
        const auto edge = [&](int i) { return r.x + i * r.w / whites; };
        const int bw = std::max(5, r.w / whites * 6 / 10), bh = r.h * 6 / 10;
        for (const bool black : {false, true}) for (int i = 0; i < n; ++i) {
            if (bool(WHITE[i % 12]) == black) continue;
            const DxPianoKey& q = keys[size_t(i)];
            const int at = i / 12 * 7 + BEFORE[i % 12];
            const int x = black ? edge(at) - bw / 2 : edge(at), w = black ? bw : edge(at + 1) - edge(at) - 1, h = black ? bh : r.h;
            const Argb tr = k.hue(track);
            const Argb fill = q.lit ? k.ink : q.on ? tr : black ? k.pan : Desk::mix(k.bg, k.ink, .55f), mark = l.ink_on(fill);
            if (black) k.r(x - 1, r.y, w + 2, h + 1, k.bg);
            k.r(x, r.y, w, h, fill);
            const int dot = std::min(4, w - 2);
            if (q.root) k.r(x + 2, r.y + h - 6, w - 4, 3, mark);                                 // a bar: the root
            else if (q.dot) k.r(x + (w - dot) / 2, r.y + h - 4 - dot, dot, dot, mark);            // a dot: in the scale
            k.mark(q.cursor, x, r.y, w, h);
            if (q.cursor) c.stroke_rect(x - 2, r.y - 2, w + 4, h + 4, k.ink, 2);
        }
    }

    // The cursor in flight: a veil of its colour under a solid bar. An edited value: the bar runs down through the cell.
    bool cursor_trail(Canvas& c, const DxLook& l, int x, int y, int w, int h, float fade) const override {
        c.fill_rect(x, y, w, h, with_alpha(l.pal.text, .22f * fade));
        c.fill_rect(x, y, w, 3, with_alpha(l.pal.text, fade));
        return true;
    }
    bool edit_flash(Canvas& c, const DxLook& l, int x, int y, int w, int h, float a) const override {
        const float left = std::sqrt(std::clamp(a / .38f, 0.f, 1.f));   // 1 to 0
        const int at = int(float(h) * (1.f - left));
        c.fill_rect(x, y + at, w, h - at, with_alpha(l.pal.text, a));
        c.fill_rect(x, y + std::min(at, h - 2), w, 2, l.pal.text);
        return true;
    }
};
}  // namespace

const ThemeParts& theme_field() { static const FieldTheme t; return t; }

}  // namespace pt::ui
