// TILES (specs/themes.md): everything is a flat block. A filled cell is a block in its track's colour, an empty one a
// dark panel block, the cursor a light block; meters are blocks filled as far as they go.
// The tools are in tiles_kit.cpp, the screens with a layout of their own in theme_tiles_pages.cpp.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

#include "ui/parts_dx.h"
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

class TilesTheme : public LineTheme {
public:
    const char* name() const override { return "TILES"; }
    bool default_side_left() const override { return false; }
    int  sidebar_width(const DxLook&) const override { return 105; }
    GridGeom grid(const DxLook&) const override { return {24, 21, 18}; }
    PhraseCols phrase_cols(const DxLook&, int) const override { return {6, 22, 32, 49, 84, 37, 124, 33, 160, 72, 69, 4}; }
    bool page(Canvas& c, const DxLook& l, const AppState& s, DxPage which) const override { return tiles_page(c, l, s, which); }

    bool own_parts() const override { return true; }
    void studio_arrange(StudioLayout& at, bool advanced) const override { tiles_studio_arrange(at, advanced); }
    void studio_frame(Canvas& c, const DxLook& l, const std::string& title, int track, const SidebarInfo& side, const StudioLayout& at, bool advanced) const override {
        tiles_studio_frame(Tiles(c, l), Desk::nice(title), track, side, at, advanced);
    }
    // Five rows of cells and the strip of tools above the wave: one row more of each than the drawing.
    SamplerBox sampler_box(const Rect&, int) const override { return {8, DESIGN_W - 16, 74, 100, 116, 182, 304, 324, 25}; }
    int wave_bars() const override { return 6; }
    Argb cursor_fill(const DxLook& l, int) const override { return l.pal.text; }
    DxLook wave_look(Canvas& c, const DxLook& l, const Rect& r) const override {
        const Tiles k(c, l);
        k.r(r.x, r.y, r.w, r.h, k.pan);
        DxLook in = l;
        in.pal.ground = k.pan;
        in.pal.label = k.quiet();
        return in;
    }

    // The screen map as tiles: the main row is a row of panel tiles, the open screen light; the rows above and below are plain labels.
    void page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const override {
        const Tiles k(c, l);
        const ScreenMap& m = side.map;
        const int edge = l.px(6), cw = (r.w - 2 * edge) / ScreenMap::COLS, ch = r.h / ScreenMap::ROWS;
        for (int row = 0; row < ScreenMap::ROWS; ++row)
            for (int col = 0; col < ScreenMap::COLS; ++col) {
                const std::string& s = m.label[row][col];
                if (s.empty()) continue;
                const bool lit = row == m.litRow && col == m.litCol, main = row == ScreenMap::MAIN;
                const int w = Canvas::label_width(s, 12), cx = r.x + edge + col * cw;
                if (main) {
                    const Argb fill = lit ? l.pal.text : l.pal.panel;
                    c.fill_rect(cx, r.y + row * ch - l.px(1), cw - l.px(3), l.px(18), fill);
                    k.t(s, cx + (cw - l.px(3) - w) / 2, r.y + row * ch + l.px(2), lit ? l.ink_on(fill) : l.pal.label, 12);
                } else
                    k.t(s, cx + (cw - w) / 2 + (s.size() == 1 ? l.px(4) : 0), r.y + row * ch + l.px(2), lit ? l.pal.text : l.pal.label, 12);
            }
        const int mid = r.y + ScreenMap::MAIN * ch + l.px(4), a = l.px(4);
        for (int o = 0; o < 2; ++o) {
            const int lx = r.x + o, rx = r.x + r.w - 1 - o;
            if (m.left)  { c.line(lx + a, mid - a, lx, mid, l.pal.label); c.line(lx, mid, lx + a, mid + a, l.pal.label); }
            if (m.right) { c.line(rx - a, mid - a, rx, mid, l.pal.label); c.line(rx, mid, rx - a, mid + a, l.pal.label); }
        }
    }

    Rect frame(Canvas& c, const DxLook& l, const std::string& title, int track, const SidebarInfo& side) const override {
        const Tiles k(c, l);
        k.r(0, 0, k.W, 480, k.bg);
        c.mark_strip({});
        k.title(Desk::nice(title), sub_title(track, side), k.R);
        k.side_bar(side);
        page_map(c, l, side, {k.rail() - 2, 318, 109, 98});
        k.hints(side.hints);
        page_says(c, Desk::nice(title), track, side, true, {k.X, 46, k.R - k.X, 404});
        return {k.X, 46, k.R - k.X, 404};
    }
    Rect frame_full(Canvas& c, const DxLook& l, const std::string& title, int track, const SidebarInfo& side) const override {
        const Tiles k(c, l);
        c.mark_strip({});
        SidebarInfo top = side;
        top.subtitle = sub_title(track, side);
        k.full(Desk::nice(title), track >= 0 ? track : std::max(0, side.currentTrack), top);
        k.hints(side.hints);
        return {8, 46, k.W - 16, 404};
    }

    // The callers count y from the top of the capitals; the font's box starts 2 or 3 above them.
    int text_width(const DxLook&, const std::string& s, int size) const override { return Desk::lw(size < 15 ? Desk::nice(s) : s, size >= 40 ? 26 : size >= 15 ? 18 : 12); }
    int text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size) const override {
        const Tiles k(c, l);
        k.t(size < 15 ? Desk::nice(s) : s, x, y - (size < 15 ? 2 : 3), ink, size >= 40 ? 26 : size >= 15 ? 18 : 12);
        return text_width(l, s, size);
    }

    void column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track, bool current) const override {
        const Tiles k(c, l);
        if (track < 0) { k.t(Desk::nice(s), x, y - 2, current ? k.ink : k.soft); return; }
        if (current) k.r(x, y - 4, w, 15, k.ink);
        k.tc(s, x, w, y - 2, current ? k.bg : k.ink);
    }

    void cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track) const override {
        level_cell(c, l, s, x, y, w, h, st, track, -1.f);
    }
    // A volume fills its block as far as it is loud.
    void level_cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track, float level) const override {
        const Tiles k(c, l);
        const Argb tr = track >= 0 ? k.tk(track) : k.soft;
        Argb f = k.pan, q = k.ink;
        if (st == CellState::CURSOR) f = k.ink, q = k.bg;
        else if (st == CellState::SELECTED) f = Desk::mix(tr, k.ink, .6f), q = k.on(f, k.bg);
        else if ((st == CellState::NORMAL || st == CellState::PLAYING) && level < 0.f && track >= 0) f = tr, q = k.on(f, Desk::INK);
        else if (st == CellState::DIM) q = k.quiet();
        k.r(x, y, w, h, f);
        if (level >= 0.f && (st == CellState::NORMAL || st == CellState::SOFT || st == CellState::PLAYING))
            k.r(x, y, int(float(w) * std::clamp(level, 0.f, 1.f)), h, k.under(tr, k.pan, .45f, q));
        k.r(x, y + h - 2, k.laid(st == CellState::PLAYING, x, y + h - 2, w), 3, k.ink);
        k.mark(st == CellState::CURSOR, x, y, w, h);
        if (st == CellState::EMPTY && dashes(s)) return;   // an empty step is a blank block
        if (dashes(s)) { k.r(x + w / 2 - 4, y + h / 2 - 1, 8, 2, st == CellState::CURSOR ? k.bg : k.dim); return; }
        const int n = Desk::vw(s);
        if (n <= w && Canvas::glyph_count(s) <= 4) k.v(s, x + (w - n) / 2, y, h, q);
        else k.tc(k.fit(s, w - 4), x, w, y + (h - 12) / 2, q);
    }

    void effect(Canvas& c, const DxLook& l, const std::string& name, const std::string& value, int x, int y, int w, int h,
                CellState ns, CellState vs, int track) const override {
        const Tiles k(c, l);
        const bool none = ns == CellState::EMPTY || vs == CellState::EMPTY || dashes(name);
        const Argb sel = Desk::mix(k.tk(std::max(0, track)), k.ink, .6f);
        const auto fill = [&](CellState st, Argb plain) { return st == CellState::CURSOR ? k.ink : st == CellState::SELECTED ? sel : plain; };
        const Argb nf = fill(ns, none ? k.pan : k.tk(5)), vf = fill(vs, k.pan);
        k.r(x, y, w, h, k.pan);
        k.r(x, y, 37, h, nf);
        k.mark(ns == CellState::CURSOR, x, y, 37, h);
        k.mark(vs == CellState::CURSOR, x + 39, y, w - 39, h);
        if (vf != k.pan) k.r(x + 39, y, w - 39, h, vf);
        if (none) return;
        k.tc(name, x, 37, y + (h - 12) / 2, k.on(nf, Desk::INK));
        k.v(value, x + 43, y, h, k.on(vf, vf == k.ink ? k.bg : vs == CellState::SOFT ? k.quiet() : k.ink));
    }

    void signed_bar(Canvas& c, const DxLook& l, int v, int x, int y, int h, int left, int right, int track) const override {
        const Tiles k(c, l);
        if (!v) { k.r(x - 3, y + h / 2 - 1, 7, 3, k.soft); return; }
        const std::string n = (v > 0 ? "+" : "") + std::to_string(v);
        const int nw = Desk::lw(n), len = std::max(1, std::min(std::abs(v) * 3, v > 0 ? right - nw - 10 : left - 5));
        k.r(v > 0 ? x + 1 : x - len, y + h / 2 - 4, len, 8, k.tk(std::max(0, track)));
        k.t(n, v > 0 ? x + len + 6 : len + nw + 10 <= left ? x - len - 5 - nw : x + 6, y + (h - 12) / 2, k.soft);
    }

    void side_view(Canvas& c, const DxLook& l, const std::string& title, int x, int y, int w, int) const override {
        const Tiles k(c, l);
        if (title.empty()) return;
        k.t(k.fit(Desk::nice(title), w - 64), x, y - 16, k.ink);
        k.tr("view only", x + w, y - 16, k.soft);
    }

    void row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool cursorRow, bool playing, bool) const override {
        const Tiles k(c, l);
        k.row_number(s, x, y + 1, w, 19, y + 4, playing, beat || cursorRow);
    }

    void value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float f, int track) const override {
        const Tiles k(c, l);
        k.r(x, y, w, 3, Desk::mix(k.pan, k.ink, .12f));
        k.r(x, y, int(float(w) * std::clamp(f, 0.f, 1.f)), 3, track >= 0 ? k.tk(track) : k.soft);
    }

    void control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, float bar, bool cursor, int track) const override {
        Tiles(c, l).cell(x - 4, y, w + 8, 21, label, plain(value), bar, cursor, value.empty() ? Desk::BUTTON : Desk::FIELD, std::max(0, track));
    }

    void channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const override {
        const Tiles k(c, l);
        const bool all = s.track < 0;
        const Argb q = all ? k.soft : s.audible ? k.tk(s.track) : Desk::mix(k.tk(s.track), k.bg, .6f);
        if (s.cursor) k.r(x, y, w, 17, k.ink);
        k.tc(all ? Desk::nice(s.name) : s.name, x, w, y + 3, s.cursor ? k.bg : k.ink);
        const int fy = y + 22, fh = h - 22 - 48, bottom = fy + fh, vh = int(float(fh) * std::clamp(s.fader, 0.f, 1.f)), bw = (w - 14) / 2;
        k.r(x, fy, w, fh, k.pan);
        k.r(x, bottom - vh, w, vh, Desk::mix(q, k.bg, .45f));
        for (int ch = 0; ch < 2; ++ch) {
            const int lh = int(float(fh) * std::clamp(s.level[ch], 0.f, 1.f));
            k.r(x + 6 + ch * (bw + 2), bottom - lh, bw, lh, q);
        }
        k.r(x, bottom - vh, w, 3, k.ink);
        const int vw = Desk::vw(s.value), vx = x + (w - vw) / 2, vy = bottom + 6;
        if (s.cursor) k.r(vx - 6, vy - 1, vw + 12, 20, k.ink);
        k.mark(s.cursor, vx - 6, vy - 1, vw + 12, 20);
        k.v(s.value, vx, vy, 18, s.cursor ? k.bg : s.audible ? k.ink : k.soft);
        if (!s.note.empty()) k.tc(k.fit(s.note, w + 4), x, w, vy + 23, k.soft);
    }

    void button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int track) const override {
        Tiles(c, l).cell(x, y, w, h, "", s, -1.f, cursor, Desk::BUTTON, std::max(0, track));
    }
    void section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track) const override {
        Tiles(c, l).head(x, y - 4, Desk::nice(s), x + w, std::max(0, track));
    }

    void scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const override {
        const Tiles k(c, l);
        const int n = Desk::lw(s), ax = x + 7 + n + 7;
        k.r(x, y, n + 28, 18, k.pan);
        k.t(s, x + 7, y + 3, k.ink);
        if (dir == 'v') k.chev_down(ax + 4, y + 6, k.ink);
        else if (dir == '^') for (int j = 0; j < 5; ++j) for (int e = -1; e < 2; e += 2) k.r(ax + 4 + e * (4 - j), y + 10 - j, 2, 2, k.ink);
        else k.chev(ax, y + 8, dir == '>', k.ink);
    }

    void picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const override {
        const Tiles k(c, l);
        k.r(x, y, w, h, k.pan);
        if (!title.empty()) k.t(k.fit(Desk::nice(title), w - 16), x + 8, y + 4, k.quiet());
    }

    Argb icon_frame(Canvas& c, const DxLook& l, const Rect& r, const std::string&) const override {
        const Tiles k(c, l);
        k.r(r.x, r.y, r.w, r.h, k.pan);   // a tile
        return k.pan;
    }

    void meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const override {
        const Tiles k(c, l);
        v = std::clamp(v, 0.f, 1.f);
        const Argb q = track < 0 ? k.ink : k.tk(track);
        k.r(x, y, w, h, k.pan);
        if (h > w) { const int n = int(float(h) * v); k.r(x, y + h - n, w, n, q); }
        else k.r(x, y, int(float(w) * v), h, q);
    }

    void tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int current, int x, int y, int w, bool cursor, int track) const override {
        Tiles(c, l).tabs(y, names, current, x, x + w, std::max(0, track), cursor);
    }
    int next_tab(Canvas& c, const DxLook& l, const std::string& s, int right, int y, int track) const override {
        const Tiles k(c, l);
        k.tab_right(right, y, Desk::nice(s), std::max(0, track));
        return right - k.tab_right_w(Desk::nice(s));
    }
    void field(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, int h, bool cursor, int track) const override {
        const Tiles k(c, l);
        const bool named = Desk::lw(Desk::nice(label)) + 30 + Desk::lw(value) <= w;   // a long value stands alone
        k.cell(x, y, w, std::min(h, 24), named ? label : "", value, -1.f, cursor, Desk::FIELD, std::max(0, track));
    }
    void macro(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, bool cursor, int track) const override {
        Tiles(c, l).knob(r.x, r.y, r.w, r.h, label, value, level, cursor, r.h >= 74, track);
    }
    void knob(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, int on, bool cursor, int track) const override {
        const Tiles k(c, l);
        if (on >= 0 && Desk::nice(value).size() <= 3) k.toggle(r.x, r.y, r.w, r.h, label, on != 0, cursor, track);
        else if (on >= 0) k.cell(r.x, r.y + (r.h - 22) / 2, r.w, 22, label, value, -1.f, cursor, Desk::FIELD, track);   // two named choices: a switch would not say which
        else k.knob(r.x, r.y, r.w, r.h, label, value, level, cursor, false, track);
    }
    void plot(Canvas& c, const DxLook& l, const DxPlot& p, const Rect& r, int track) const override { Tiles(c, l).plot(r.x, r.y, r.w, r.h, p, std::max(0, track)); }

    void part_row(Canvas& c, const DxLook& l, const std::vector<DxPart>& parts, int current, const Rect& r, bool cursor) const override {
        const Tiles k(c, l);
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

    // A box over a page: the ground again, so its blocks look as they do on a page, inside a light edge.
    void dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const override {
        const Tiles k(c, l);
        k.outline(r.x, r.y, r.w, r.h, k.ink, k.bg);
        k.t(k.fit(Desk::nice(title), r.w - 32, 18), r.x + 16, r.y + 9, k.ink, 18);
    }
    void key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const override {
        const Tiles k(c, l);
        k.t(Desk::nice(hints), x, y - 2, k.soft);
    }

    void blocks(Canvas& c, const DxLook& l, const std::vector<DxBlock>& b, const Rect& r, int track) const override {
        const Tiles k(c, l);
        for (const DxBlock& q : b) {
            const auto at = [](float v, int from, int size) { return from + int(std::clamp(v, 0.f, 1.f) * float(size)); };
            const int x0 = at(q.x, r.x, r.w), x1 = at(q.x + q.w, r.x, r.w), y0 = at(q.y, r.y, r.h), y1 = at(q.y + q.h, r.y, r.h);
            k.r(x0, y0, std::max(1, x1 - x0 - 1), std::max(1, y1 - y0 - 1),
                q.tone == BlockTone::QUIET ? k.dim : q.tone == BlockTone::LIT ? k.ink : k.tk(std::max(0, track)));
        }
    }

    void keyboard(Canvas& c, const DxLook& l, const std::vector<DxPianoKey>& keys, const Rect& r, int track) const override {
        static constexpr int WHITE[12] = {1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1}, BEFORE[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
        const Tiles k(c, l);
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
            const Argb tr = k.tk(std::max(0, track));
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

private:
    static std::string sub_title(int track, const SidebarInfo& side) {
        std::string s = track >= 0 ? "Track " + std::to_string(track + 1) : "";
        if (!side.subtitle.empty()) s += (s.empty() ? "" : "   ") + side.subtitle;
        return s;
    }
};
}  // namespace

const ThemeParts& theme_tiles() { static const TilesTheme t; return t; }

}  // namespace pt::ui
