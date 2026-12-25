#include <algorithm>
#include <cstdlib>

#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/parts_dx.h"
#include "ui/themes/theme_line.h"

// TILES (specs/themes.md): everything is a flat block. A filled cell is a block in its track's colour, an empty
// one a dark panel block, the cursor a light block. Level meters, plots and strips are rows of small blocks.
// Derived from LINE: what is not overridden here (row numbers, small headings, key hints, scroll tabs, the keyboard) is LINE's.
namespace pt::ui {
namespace {

Argb mix(Argb a, Argb b, float t) {
    const auto ch = [&](int sh) { return unsigned(float(a >> sh & 0xFF) * (1.f - t) + float(b >> sh & 0xFF) * t + .5f) & 0xFF; };
    return 0xFF000000u | ch(16) << 16 | ch(8) << 8 | ch(0);
}
void tile(Canvas& c, int x, int y, int w, int h, Argb fill) { if (w > 0 && h > 0) c.fill_rect(x, y, w, h, fill); }
// Text heights as LINE has them: a small text is 10 px of ink, the others 15.
int th(const DxLook& l, int size) { return 5 * l.size * (size >= 40 ? 6 : size >= 15 ? 3 : 2); }
bool is_num(const std::string& s) { return !s.empty() && (s[0] == '+' || s[0] == '-' || (s[0] >= '0' && s[0] <= '9')); }

void chevron(Canvas& c, char dir, int x, int y, Argb ink) {   // 9 x 9, open
    for (int o = 0; o < 2; ++o) {
        if (dir == '>') { c.line(x + 2 + o, y, x + 6 + o, y + 4, ink); c.line(x + 6 + o, y + 4, x + 2 + o, y + 8, ink); }
        if (dir == '<') { c.line(x + 6 + o, y, x + 2 + o, y + 4, ink); c.line(x + 2 + o, y + 4, x + 6 + o, y + 8, ink); }
    }
}

class TilesTheme : public LineTheme {
public:
    const char* name() const override { return "TILES"; }
    bool default_side_left() const override { return false; }

    // `s` in `w`: a number first loses its unit, then the end goes and ".." says so.
    std::string fit(const DxLook& l, std::string s, int w, int size) const {
        if (text_width(l, s, size) <= w) return s;
        if (const size_t unit = s.rfind(' '); unit != std::string::npos && is_num(s) && s.find_first_of("0123456789", unit) == std::string::npos) {
            s.erase(unit);
            if (text_width(l, s, size) <= w) return s;
        }
        while (!s.empty() && text_width(l, s + "..", size) > w) s.pop_back();
        return s + "..";
    }
    // Text as the approved drawings have it: the label font at its own size, no capitals forced, `y` is the top of the ink box.
    static void lab(Canvas& c, const std::string& s, int x, int y, Argb ink, int size) {
        c.set_themed(true);
        c.draw_label(s, x, y, ink, size);
        c.set_themed(false);
    }
    // Digits and notes in fixed 12 px cells of size 18, starting at x (the drawings' value font).
    void mono(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink) const {
        for (size_t i = 0; i < s.size(); ++i) {
            const std::string ch(1, s[i]);
            lab(c, ch, x + int(i) * l.px(12) + (l.px(12) - Canvas::label_width(ch, 18)) / 2, y, ink, 18);
        }
    }
    int text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size) const override {
        c.set_themed(true);
        c.draw_label(s, x, y - (size < 15 ? 2 : 3), ink, size >= 40 ? 26 : size >= 15 ? 18 : 12);
        c.set_themed(false);
        return text_width(l, s, size);
    }
    GridGeom grid(const DxLook& l) const override { return {l.px(24), l.px(21), l.px(18)}; }
    PhraseCols phrase_cols(const DxLook& l, int) const override {
        return {l.px(6), l.px(22), l.px(32), l.px(49), l.px(84), l.px(37), l.px(124), l.px(33), l.px(160), l.px(72), l.px(69), l.px(4)};
    }
    int sidebar_width(const DxLook& l) const override { return l.px(105); }
    void row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool cursorRow, bool playing, bool) const override {
        lab(c, s, x + (w - Canvas::label_width(s, 12)) / 2, y + l.px(4), playing || cursorRow || beat ? l.pal.text : l.pal.label, 12);
    }
    // Text in the middle of a tile.
    void centred(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, Argb ink, int size) const {
        const std::string t = fit(l, s, w - l.px(4), size);
        text(c, l, t, x + (w - text_width(l, t, size)) / 2, y + (h - th(l, size)) / 2, ink, size);
    }

    // The screen map as tiles: the main row is a row of panel tiles, the open screen light; the rows above and below are plain labels.
    void page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const override {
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
                    tile(c, cx, r.y + row * ch - l.px(1), cw - l.px(3), l.px(18), fill);
                    lab(c, s, cx + (cw - l.px(3) - w) / 2, r.y + row * ch + l.px(2), lit ? l.ink_on(fill) : l.pal.label, 12);
                } else
                    lab(c, s, cx + (cw - w) / 2 + (s.size() == 1 ? l.px(4) : 0), r.y + row * ch + l.px(2), lit ? l.pal.text : l.pal.label, 12);
            }
        const int mid = r.y + ScreenMap::MAIN * ch + l.px(4), a = l.px(4);
        for (int o = 0; o < 2; ++o) {
            const int lx = r.x + o, rx = r.x + r.w - 1 - o;
            if (m.left)  { c.line(lx + a, mid - a, lx, mid, l.pal.label); c.line(lx, mid, lx + a, mid + a, l.pal.label); }
            if (m.right) { c.line(rx - a, mid - a, rx, mid, l.pal.label); c.line(rx, mid, rx - a, mid + a, l.pal.label); }
        }
    }

    Rect frame(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const override {
        const int sw = sidebar_width(l);
        const int nx = l.sideLeft ? l.px(2) : DESIGN_W - l.px(2) - sw;
        Rect r{l.sideLeft ? nx + sw + l.px(8) : l.px(24), l.px(46), DESIGN_W - sw - l.px(43), l.px(462 - 46)};
        // "Phrase 1A  Track 3  Lead": the name in capitals-and-lower case at 18, the rest small beside it.
        std::string name = title;
        for (size_t i = 1; i < name.size(); ++i) if (name[i - 1] != ' ' && name[i] >= 'A' && name[i] <= 'Z') name[i] = char(name[i] + 32);
        const int tx0 = l.sideLeft ? nx + sw + l.px(8) : l.px(8);
        lab(c, name, tx0, l.px(12), l.pal.text, 18);
        int free = tx0 + Canvas::label_width(name, 18) + l.px(14);
        std::string sub = titleTrack >= 0 ? "Track " + std::to_string(titleTrack + 1) : "";
        if (!side.subtitle.empty()) sub += (sub.empty() ? "" : "   ") + side.subtitle;
        if (!sub.empty()) { lab(c, sub, free, l.px(17), l.pal.label, 12); free += Canvas::label_width(sub, 12) + l.px(14); }
        const std::string bpm = std::to_string(side.tempo) + " BPM";   // the tempo sits left of the track tiles
        const int bx = nx - l.px(8) - Canvas::label_width(bpm, 18);
        lab(c, bpm, bx, l.px(12), l.pal.text, 18);
        c.mark_strip({free, l.px(8), bx - l.px(6) - free, l.px(33)});
        // A tile per track: in its colour while it plays, dark while it is silent.
        const int h = l.px(21), pitch = l.px(23), pad = l.px(5);
        for (int t = 0; t < side.tracks; ++t) {
            const int y = l.px(12) + t * pitch;
            const bool on = !side.note[t].empty();
            const Argb fill = on ? l.track(t) : l.pal.panel;
            const Argb ink = on ? l.ink_on(fill) : l.pal.label;
            tile(c, nx, y, sw, h, fill);
            lab(c, std::to_string(t + 1), nx + pad, y + l.px(4), ink, 12);
            const std::string n = on ? side.note[t] : "-";
            lab(c, n, nx + sw - l.px(4) - Canvas::label_width(n, 12), y + l.px(4), ink, 12);
        }
        page_map(c, l, side, {nx - l.px(2), l.px(382), sw + l.px(4), l.px(98)});
        return r;
    }

    Rect frame_full(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const override {
        const int x = l.px(24), right = DESIGN_W - x;
        const std::string bpm = std::to_string(side.tempo);
        const int bx = right - text_width(l, "BPM", 12), tx = bx - l.px(8) - text_width(l, bpm, 18);
        title_line(c, l, title, titleTrack, side.subtitle, x, tx - l.px(48) - (side.page.empty() ? 0 : text_width(l, side.page, 12) + l.px(10)));
        tile(c, tx - l.px(6), l.px(14), right - tx + l.px(12), l.px(30), l.pal.panel);
        text(c, l, "BPM", bx, l.px(25), l.pal.label, 12);
        text(c, l, bpm, tx, l.px(20), l.pal.text, 18);
        if (!side.page.empty()) text(c, l, side.page, tx - l.px(38) - text_width(l, side.page, 12), l.px(25), l.pal.label, 12);
        if (side.playing)   // two blocks, as a level meter has them: a triangle would look like a button
            for (int i = 0; i < 2; ++i)
                tile(c, tx - l.px(24) + i * l.px(6), l.px(i ? 20 : 25), l.px(4), l.px(i ? 14 : 9), side.currentTrack >= 0 ? l.track(side.currentTrack) : ground_ink(l.pal));
        return {x, l.px(54), right - x, l.px(462 - 54)};
    }

    void column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track, bool current) const override {
        if (track < 0) {   // "Note", not "NOTE"; a digit keeps its form
            std::string t = s;
            for (size_t i = 1; i < t.size(); ++i) if (t[i - 1] != ' ' && t[i] >= 'A' && t[i] <= 'Z' && s.find_first_of("0123456789") == std::string::npos) t[i] = char(t[i] + 32);
            lab(c, t, x, y, current ? l.pal.text : l.pal.label, 12);
            return;
        }
        const Argb fill = l.track(track);
        tile(c, x, y - l.px(4), w, l.px(21), fill);
        centred(c, l, s, x, y - l.px(4), w, l.px(21), l.ink_on(fill), 18);
    }

    void cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track) const override {
        level_cell(c, l, s, x, y, w, h, st, track, -1.f);
    }

    void level_cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track, float level) const override {
        const Argb tr = track >= 0 ? l.track(track) : l.pal.label, panel = l.pal.panel;
        Argb fill = panel, ink = l.pal.text;
        switch (st) {
            case CellState::CURSOR: fill = l.pal.text; ink = l.ink_on(fill); break;
            case CellState::SELECTED: fill = mix(panel, l.pal.text, .4f); ink = l.ink_on(fill); break;
            case CellState::PLAYING: case CellState::NORMAL: fill = tr; ink = l.ink_on(fill); break;
            case CellState::EMPTY: case CellState::DIM: ink = l.pal.empty; break;
            case CellState::SOFT: ink = l.pal.text; break;
        }
        const bool filled = level >= 0.f && (st == CellState::NORMAL || st == CellState::SOFT || st == CellState::PLAYING);
        if (filled) fill = panel, ink = l.pal.text;   // a volume: dark tile, the loud part lit
        tile(c, x, y, w, h, fill);
        if (level >= 0.f && st != CellState::CURSOR && st != CellState::EMPTY && st != CellState::DIM)   // a volume: the tile fills as far as it is loud
            {
                Argb bar = mix(tr, panel, .45f);
                for (float t = .45f; t < 1.f && contrast_ratio(ink, bar) < 4.5f; t += .05f) bar = mix(tr, panel, t);
                tile(c, x, y, int(float(w) * std::clamp(level, 0.f, 1.f)), h, bar);
            }
        if (st == CellState::PLAYING) for (int o = 0; o < l.px(2); ++o) c.stroke_rect(x + o, y + o, w - 2 * o, h - 2 * o, l.pal.text);
        if (st == CellState::EMPTY) return;   // an empty step is a blank tile
        const int n = int(s.size());
        if (n * l.px(12) + l.px(4) <= w) mono(c, l, s, x + (w - n * l.px(12)) / 2, y, ink);
        else centred(c, l, s, x, y, w, h, ink, 18);
    }

    void effect(Canvas& c, const DxLook& l, const std::string& name, const std::string& value, int x, int y, int w, int h,
                CellState ns, CellState vs, int track) const override {
        (void)track;
        tile(c, x, y, w, h, l.pal.panel);
        const bool none = ns == CellState::EMPTY || vs == CellState::EMPTY;
        const int nw = l.px(37);   // the name's own tile at the left, the value in fixed cells beside it
        const auto hot = [&](CellState k) { return k == CellState::CURSOR ? l.pal.text : k == CellState::SELECTED ? mix(l.pal.panel, l.pal.text, .4f) : 0u; };
        if (!none || ns == CellState::CURSOR) {
            const Argb fill = hot(ns) ? hot(ns) : l.track(5);
            tile(c, x, y, nw, h, fill);
            lab(c, name, x + (nw - Canvas::label_width(name, 12)) / 2, y + l.px(4), l.ink_on(fill), 12);
        }
        if (hot(vs)) tile(c, x + nw, y, w - nw, h, hot(vs));
        if (!none || vs == CellState::CURSOR) mono(c, l, none ? "--" : value, x + l.px(43), y, hot(vs) ? l.ink_on(hot(vs)) : vs == CellState::SOFT ? l.pal.label : l.pal.text);
    }

    void signed_bar(Canvas& c, const DxLook& l, int v, int x, int y, int h, int left, int right, int track) const override {
        const int mid = y + h / 2, pitch = l.px(6);
        if (!v) { tile(c, x - l.px(3), mid - l.px(1), l.px(7), l.px(3), l.label_ink()); return; }
        const std::string n = (v > 0 ? "+" : "") + std::to_string(v);
        const int nw = text_width(l, n, 12), gap = l.px(5);
        const int len = std::min(std::abs(v) * l.px(3), v > 0 ? right - nw - 2 * gap : left - gap);
        const int blocks = std::max(1, (len + pitch - 1) / pitch);
        for (int i = 0; i < blocks; ++i) {   // blocks, 5 wide in a pitch of 6
            const int bx = v > 0 ? x + 1 + i * pitch : x - (i + 1) * pitch + l.px(1);
            tile(c, bx, mid - l.px(4), l.px(5), l.px(8), l.track(std::max(0, track)));
        }
        const int end = blocks * pitch;
        const int nx = v > 0 ? x + 1 + end + gap : end + nw + 2 * gap <= left ? x - end - gap - nw : x + gap + 1;
        text(c, l, n, nx, mid - l.px(5), l.label_ink(), 12);
    }

    void value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float f, int track) const override {
        f = std::clamp(f, 0.f, 1.f);
        const int pitch = l.px(6), n = std::max(1, (w + l.px(1)) / pitch), on = int(f * float(n) + .5f);
        for (int i = 0; i < n; ++i)
            tile(c, x + i * pitch, y, std::min(l.px(5), x + w - (x + i * pitch)), 3, i < on ? (track >= 0 ? l.track(track) : l.pal.label) : l.pal.panel);
    }

    void control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w,
                 float bar, bool cursor, int track) const override {
        const int h = l.px(23), tr = std::max(0, track), pad = l.px(6);
        const Argb base = cursor ? l.pal.text : l.pal.panel, ink = cursor ? l.ink_on(base) : l.pal.text, quiet = cursor ? ink : l.pal.label;
        tile(c, x, y, w, h, base);
        if (bar >= 0.f) tile(c, x, y, int(float(w) * std::clamp(bar, 0.f, 1.f)), h, cursor ? l.track(tr) : mix(l.track(tr), l.pal.panel, .8f));
        int kept = std::min(l.px(90), text_width(l, value, 12) + l.px(10));
        if (text_width(l, label, 12) > w - 2 * pad - kept) kept = std::min(kept, text_width(l, value.substr(0, value.find(' ')), 12) + l.px(10));
        const int lw = text(c, l, fit(l, label, w - 2 * pad - kept, 12), x + pad, y + (h - th(l, 12)) / 2, quiet, 12);
        if (value.empty()) return;
        const int room = w - 2 * pad - (lw ? lw + l.px(10) : 0);
        const int size = !l.small && value.size() <= 4 && text_width(l, value, 18) <= room ? 18 : 12;
        const std::string v = fit(l, upper_of(value), room, size);
        text(c, l, v, x + w - pad - text_width(l, v, size), y + (h - th(l, size)) / 2, ink, size);
    }

    void channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const override {
        const bool mixer = s.track < 0;
        const Argb tr = mixer ? l.pal.label : l.track(s.track), quiet = l.pal.empty;
        tile(c, x, y, w, h, l.pal.panel);
        tile(c, x, y, w, l.px(19), mixer ? l.pal.panel : tr);
        centred(c, l, s.name, x, y, w, l.px(19), mixer ? l.pal.text : l.ink_on(tr), mixer ? 12 : 18);
        const int top = y + l.px(26), bottom = y + h - l.px(40), run = bottom - top, cx = x + w / 2 - l.px(9), pitch = l.px(6);
        const int at = top + run - int(float(run) * s.fader);
        for (int by = bottom - l.px(5); by >= top; by -= pitch)   // the fader's channel: blocks up to the cap
            tile(c, cx, by, l.px(3), l.px(5), by >= at ? (s.audible ? tr : quiet) : l.pal.ground);
        tile(c, cx - l.px(7), at - l.px(2), l.px(17), l.px(5), s.audible ? l.pal.text : l.pal.label);
        for (int k = 0; k < 2; ++k) {
            const int n = int(float(run) * std::clamp(s.level[k], 0.f, 1.f));
            for (int by = bottom - l.px(5); by >= bottom - n; by -= pitch) tile(c, cx + l.px(13 + 7 * k), by, l.px(5), l.px(5), mix(tr, l.pal.panel, .25f));
        }
        const int vh = l.px(19), vy = bottom + l.px(6);
        const Argb fill = s.cursor ? l.pal.text : l.pal.ground;
        tile(c, x + l.px(3), vy, w - l.px(6), vh, fill);
        centred(c, l, s.value, x + l.px(3), vy, w - l.px(6), vh, s.cursor ? l.ink_on(fill) : s.audible ? l.pal.text : l.pal.label, 18);
        if (!s.note.empty()) centred(c, l, s.note, x, vy + l.px(21), w, l.px(14), l.pal.label, 12);
    }

    void button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int track) const override {
        const Argb fill = cursor ? l.track(std::max(0, track)) : l.pal.panel;
        tile(c, x, y, w, h, fill);
        centred(c, l, s, x, y, w, h, cursor ? l.ink_on(fill) : l.pal.text, 12);
    }

    void section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track) const override {
        const int tw = text(c, l, s, x, y, l.track_text(std::max(0, track)), 12) + l.px(10);
        tile(c, x + tw, y + l.px(4), std::max(0, w - tw), l.px(3), l.track(std::max(0, track)));
    }

    void meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const override {
        v = std::clamp(v, 0.f, 1.f);
        const Argb on = track >= 0 ? l.track(track) : l.pal.label;
        const int pitch = l.px(6), blk = l.px(5);
        if (h > w) {
            const int n = h / pitch, lit = int(v * float(n) + .5f);
            for (int i = 0; i < n; ++i) tile(c, x, y + h - (i + 1) * pitch + (pitch - blk), w, blk, i < lit ? on : l.pal.panel);
        } else {
            const int n = w / pitch, lit = int(v * float(n) + .5f);
            for (int i = 0; i < n; ++i) tile(c, x + i * pitch, y, blk, h, i < lit ? on : l.pal.panel);
        }
    }

    void tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int current, int x, int y, int w, bool cursor, int track) const override {
        const Argb tr = l.track(std::max(0, track));
        const int more = l.px(16), n = int(names.size()), pad = l.px(8), gap = l.px(4), h = l.px(20);
        const auto width = [&](int i) { return text_width(l, names[size_t(i)], 12) + 2 * pad; };
        int total = 0, first = 0;
        for (int i = 0; i < n; ++i) total += width(i) + (i ? gap : 0);
        if (total > w) {
            const auto upto = [&](int from) {
                int sum = 0;
                for (int i = from; i <= std::min(current + 1, n - 1); ++i) sum += width(i) + gap;
                return sum;
            };
            while (first < current && upto(first) > w - 2 * more) ++first;
        }
        if (first > 0) { chevron(c, '<', x, y + l.px(5), l.label_ink()); x += more; w -= more; }
        const int right = x + w;
        for (int i = first; i < n; ++i) {
            const int tw = width(i);
            if (x + tw > right - (i + 1 < n ? more : 0)) { chevron(c, '>', right - l.px(9), y + l.px(5), l.label_ink()); break; }
            const bool on = i == current;
            const Argb fill = on ? (cursor ? l.pal.text : tr) : l.pal.panel;
            tile(c, x, y, tw, h, fill);
            centred(c, l, names[size_t(i)], x, y, tw, h, on ? l.ink_on(fill) : l.pal.label, 12);
            x += tw + gap;
        }
    }

    void field(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, int h, bool cursor, int track) const override {
        (void)track;
        const Argb fill = cursor ? l.pal.text : l.pal.panel, ink = l.ink_on(fill);
        const int pad = l.px(6);
        tile(c, x, y, w, h, fill);
        const int ty = y + (h - th(l, 12)) / 2;
        const bool named = text_width(l, label, 12) + l.px(12) + text_width(l, upper_of(value), 12) <= w - 2 * pad;
        const int vx = x + pad + (named ? text(c, l, label, x + pad, ty, cursor ? ink : l.pal.label, 12) + l.px(12) : 0);
        text(c, l, fit(l, upper_of(value), x + w - pad - vx, 12), vx, ty, cursor ? ink : l.pal.text, 12);
    }

    void macro(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, bool cursor, int track) const override {
        tile(c, r.x - l.px(6), r.y - l.px(4), r.w + l.px(12), r.h + l.px(8), l.pal.panel);
        DxLook on = l;
        on.pal.ground = l.pal.panel;   // LINE's drawing reads its inks off the ground: here that is the tile
        LineTheme::macro(c, on, label, value, r, level, cursor, track);
    }

    void knob(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, int on, bool cursor, int track) const override {
        tile(c, r.x - l.px(6), r.y - l.px(4), r.w + l.px(20), r.h, l.pal.panel);
        DxLook look = l;
        look.pal.ground = l.pal.panel;   // as in macro()
        LineTheme::knob(c, look, label, value, r, level, on, cursor, track);
    }

    void plot(Canvas& c, const DxLook& l, const DxPlot& p, const Rect& r, int track) const override {
        tile(c, r.x, r.y, r.w, r.h, l.pal.panel);
        if (!p.name.empty()) text(c, l, p.name, r.x + l.px(6), r.y + l.px(4), l.pal.label, 12);
        const int top = r.y + (p.name.empty() ? l.px(6) : l.px(22)), h = r.y + r.h - l.px(6) - top, pitch = l.px(6), n = std::max(1, (r.w - l.px(10)) / pitch);
        const int base = p.middle ? top + h / 2 : top + h;
        const auto value_at = [&](float fx) {   // the polyline's height at fx (0..1)
            if (p.line.empty()) return p.middle ? .5f : 0.f;
            if (fx <= p.line.front().first) return p.line.front().second;
            for (size_t i = 1; i < p.line.size(); ++i)
                if (fx <= p.line[i].first) {
                    const float dx = p.line[i].first - p.line[i - 1].first;
                    return dx <= 0.f ? p.line[i].second : p.line[i - 1].second + (p.line[i].second - p.line[i - 1].second) * (fx - p.line[i - 1].first) / dx;
                }
            return p.line.back().second;
        };
        for (int i = 0; i < n; ++i) {   // columns, 5 wide in a pitch of 6
            const float v = std::clamp(value_at(n > 1 ? float(i) / float(n - 1) : 0.f), 0.f, 1.f);
            const int ty = top + h - int(v * float(h) + .5f), cx = r.x + l.px(5) + i * pitch;
            tile(c, cx, std::min(ty, base), l.px(5), std::max(l.px(2), std::abs(base - ty)), l.track(track));
        }
        for (const auto& at : p.stops) {
            const int sx = r.x + l.px(5) + int(std::clamp(at.first, 0.f, 1.f) * float(n * pitch)), sy = top + h - int(std::clamp(at.second, 0.f, 1.f) * float(h) + .5f);
            tile(c, sx - l.px(2), sy - l.px(3), l.px(5), l.px(5), l.pal.text);
        }
    }

    void part_row(Canvas& c, const DxLook& l, const std::vector<DxPart>& parts, int current, const Rect& r, bool cursor) const override {
        const int n = std::max(1, int(parts.size())), gap = l.px(10), each = std::min(l.px(150), (r.w + gap) / n - gap), h = l.px(24), y = r.y + r.h - h;
        const auto middle = [&](int i) { return r.x + i * (each + gap) + each / 2; };
        for (int i = 0; i < int(parts.size()); ++i) {
            const DxPart& part = parts[size_t(i)];
            for (int to = 0; to < int(parts.size()); ++to) {   // up from the part, along its own lane, down onto the other
                if (to == i || !(part.feeds >> to & 1u)) continue;
                const int lane = y - l.px(20) + (i % 4) * l.px(4), x0 = middle(i) - l.px(4), x1 = middle(to) + l.px(4);
                tile(c, x0, lane, 2, y - lane, part.ink);
                tile(c, std::min(x0, x1), lane, std::abs(x1 - x0) + 2, 2, part.ink);
                tile(c, x1, lane, 2, y - lane, part.ink);
            }
            const int x = r.x + i * (each + gap);
            std::string name = part.on ? part.name : part.name + " off";
            if (name.rfind("Op ", 0) == 0) name.erase(2, 1);   // OP1
            const bool chosen = i == current;
            const Argb fill = chosen ? part.ink : l.pal.panel;
            tile(c, x, y, each, h, fill);
            if (!chosen) tile(c, x, y + h - l.px(3), each, l.px(3), part.on ? part.ink : l.pal.empty);
            if (chosen && cursor) for (int o = 0; o < l.px(2); ++o) c.stroke_rect(x - l.px(3) - o, y - l.px(3) - o, each + 2 * (l.px(3) + o), h + 2 * (l.px(3) + o), l.pal.text);
            centred(c, l, name, x, y, each, h, chosen ? l.ink_on(fill) : part.on ? l.pal.text : l.pal.label, 12);
        }
    }

    void dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const override {
        tile(c, r.x, r.y, r.w, r.h, l.pal.panel);
        text(c, l, title, r.x + l.px(16), r.y + l.px(12), l.pal.text, 18);
        tile(c, r.x + l.px(16), r.y + l.px(34), r.w - l.px(32), l.px(3), l.pal.empty);
    }

    void blocks(Canvas& c, const DxLook& l, const std::vector<DxBlock>& b, const Rect& r, int track) const override {
        for (const DxBlock& k : b) {
            const int x0 = r.x + int(std::clamp(k.x, 0.f, 1.f) * float(r.w)), x1 = r.x + int(std::clamp(k.x + k.w, 0.f, 1.f) * float(r.w));
            const int y0 = r.y + int(std::clamp(k.y, 0.f, 1.f) * float(r.h)), y1 = r.y + int(std::clamp(k.y + k.h, 0.f, 1.f) * float(r.h));
            tile(c, x0, y0, std::max(1, x1 - x0 - 1), std::max(1, y1 - y0 - 1),
                 k.tone == BlockTone::QUIET ? l.pal.panel : k.tone == BlockTone::LIT ? l.pal.text : l.track(std::max(0, track)));
        }
    }

private:
    static std::string upper_of(std::string s) {
        for (char& ch : s) if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 32);
        return s;
    }
};

}  // namespace
const ThemeParts& theme_tiles() { static const TilesTheme t; return t; }
}  // namespace pt::ui
