#include "ui/themes/theme_line.h"

#include <algorithm>

#include "ui/helpers.h"
#include "ui/parts_dx.h"
#include "ui/pattern_dx.h"

// FIELD (specs/themes.md): a whole side panel and strips in the track's colour with dark ink, controls as flat
// tinted blocks with a coloured top edge. LINE's text and the small parts it does not need to change are inherited.

namespace pt::ui {
namespace {
Argb mix(Argb a, Argb b, float t) {
    const auto ch = [&](int sh) { return unsigned(float(a >> sh & 0xFF) * (1.f - t) + float(b >> sh & 0xFF) * t + .5f) & 0xFF; };
    return 0xFF000000u | ch(16) << 16 | ch(8) << 8 | ch(0);
}
std::string upper(std::string s) {
    for (char& ch : s) if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 32);
    return s;
}
int text_h(const DxLook& l, int size) { return 5 * l.size * (size >= 40 ? 6 : size >= 15 ? 3 : 2); }
// `s` in `w`: a number first loses its unit, then the end goes and ".." says so.
std::string fit(const ThemeParts& p, const DxLook& l, std::string s, int w, int size) {
    if (p.text_width(l, s, size) <= w) return s;
    if (const size_t unit = s.rfind(' '); unit != std::string::npos && (s[0] == '+' || s[0] == '-' || (s[0] >= '0' && s[0] <= '9')) && s.find_first_of("0123456789", unit) == std::string::npos) {
        s.erase(unit);
        if (p.text_width(l, s, size) <= w) return s;
    }
    while (!s.empty() && p.text_width(l, s + "..", size) > w) s.pop_back();
    return s + "..";
}
void chevron(Canvas& c, char dir, int x, int y, Argb ink) {   // 9 x 9, open
    for (int o = 0; o < 2; ++o) {
        if (dir == '>') { c.line(x + 2 + o, y, x + 6 + o, y + 4, ink); c.line(x + 6 + o, y + 4, x + 2 + o, y + 8, ink); }
        if (dir == '<') { c.line(x + 6 + o, y, x + 2 + o, y + 4, ink); c.line(x + 2 + o, y + 4, x + 6 + o, y + 8, ink); }
    }
}
Argb low(const DxLook& l, Argb tr, float t = .74f) { return mix(tr, l.pal.ground, t); }
// The block every control is (sketch): the accent faded .74, a 3 px level line on top; under the cursor the full accent with an ink line.
void tile(Canvas& c, const DxLook& l, int x, int y, int w, int h, Argb tr, bool cursor, float bar) {
    c.fill_rect(x, y, w, h, cursor ? tr : low(l, tr));
    const int e = l.px(3);
    const Argb ink = l.ink_on(tr);
    if (bar >= 0.f) {
        c.fill_rect(x, y, w, e, cursor ? mix(ink, tr, .6f) : low(l, tr, .5f));
        c.fill_rect(x, y, int(float(w) * std::clamp(bar, 0.f, 1.f)), e, cursor ? ink : tr);
    } else c.fill_rect(x, y, w, e, cursor ? mix(ink, tr, .6f) : tr);
}

class FieldTheme : public LineTheme {
public:
    const char* name() const override { return "FIELD"; }
    bool default_side_left() const override { return true; }
    int sidebar_width(const DxLook& l) const override { return l.px(128); }

    // FIELD writes in the smooth proportional letters (labels 12/18/26); notes and hex sit in 12 px cells so a column
    // never shifts. The 48 is the big pixel number of the side panel.
    static bool cells(const std::string& s) {
        if (s.empty() || s.size() > 4) return false;
        for (char ch : s) if (!((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'Z') || ch == '#' || ch == '-' || ch == '+')) return false;
        return true;
    }
    static int label_size(int size) { return size >= 40 ? 26 : size >= 15 ? 18 : 12; }
    int text_width(const DxLook& l, const std::string& s, int size) const override {
        (void)l;
        if (size >= 40) return Canvas::text_width(s, 9, 9);
        if (size >= 15 && size < 40 && cells(s)) return 12 * int(s.size());
        return Canvas::label_width(s, label_size(size));
    }
    int text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size) const override {
        if (size >= 40) { c.set_themed(true); c.set_font_style(7); c.draw_text(s, x, y, ink, 9, 9); c.set_font_style(0); c.set_themed(false); return text_width(l, s, size); }
        if (l.pal.font == FONT_DEFAULT) c.set_font_style(0);
        c.set_themed(true);
        const int ls = label_size(size), oy = size < 15 ? 2 : 3;
        if (size >= 15 && size < 40 && cells(s)) {
            c.draw_label_cells(s, x, y - oy, ink, ls, 12);
        } else c.draw_label(s, x, y - oy, ink, ls);
        c.set_themed(false);
        return text_width(l, s, size);
    }

    Rect frame(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const override {
        if (l.pal.font == FONT_DEFAULT) c.set_font_style(0);
        draw_ground(c, l);
        const int sw = sidebar_width(l), px0 = l.sideLeft ? 0 : DESIGN_W - sw, m = l.px(10);
        // The panel is always the colour of the track the cursor is on.
        const int cur = std::clamp(titleTrack >= 0 ? titleTrack : side.currentTrack, 0, 15);
        const Argb tr = l.track(cur), ink = l.ink_on(tr);
        c.fill_rect(px0, 0, sw, l.px(480), tr);
        const std::string num = std::to_string(cur + 1);
        text(c, l, num, px0 + l.px(12), l.px(14), ink, 48);
        // "Phrase 1A" is two lines: the word, then what it is on.
        std::string a = title, b;
        const size_t sp = a.find(' ');
        if (sp != std::string::npos) { b = a.substr(sp + 1); a.resize(sp); }
        for (size_t i = 1; i < a.size(); ++i) if (a[i] >= 'A' && a[i] <= 'Z') a[i] = char(a[i] + 32);
        const bool small = text_width(l, a, 18) > l.px(60);
        const int tx = px0 + l.px(small ? 62 : 64);
        text(c, l, a, tx, l.px(small ? 22 : 18), ink, small ? 12 : 18);
        if (!b.empty()) text(c, l, b, tx, l.px(40), ink, 18);
        for (int t = 0; t < side.tracks; ++t) {
            const int y = l.px(80) + t * l.px(20);
            const bool here = t == cur;
            if (here) c.fill_rect(px0, y - l.px(1), sw, l.px(20), ink);
            const Argb fg = here ? tr : side.audible[t] ? ink : mix(ink, tr, .5f);
            text(c, l, std::to_string(t + 1), px0 + m, y + l.px(3), fg, 12);
            const std::string n = side.note[t].empty() ? "-" : side.note[t];
            text(c, l, n, px0 + sw - l.px(8) - text_width(l, n, 12), y + l.px(3), fg, 12);
        }
        // the screen map replaces the S C P I M letters; with 16 tracks the list runs to y 400, so the page chip and BPM line give way
        page_map(c, l, side, {px0 + l.px(2), l.px(404), sw - l.px(4), l.px(70)});
        Rect r{l.sideLeft ? sw + l.px(12) : l.px(24), l.px(54), DESIGN_W - sw - l.px(36), l.px(408)};
        c.mark_strip({r.x, l.px(8), r.w, l.px(33)});
        return r;
    }

    // the map in the panel's own colours: ink on the track colour, the lit screen as an ink block
    void page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const override {
        const ScreenMap& m = side.map;
        const int cur = std::clamp(side.currentTrack < 0 ? 0 : side.currentTrack, 0, 15);
        const Argb tr = l.track(cur), ink = l.ink_on(tr);
        const int edge = l.px(6), cw = (r.w - 2 * edge) / ScreenMap::COLS, ch = r.h / ScreenMap::ROWS;
        for (int row = 0; row < ScreenMap::ROWS; ++row)
            for (int col = 0; col < ScreenMap::COLS; ++col) {
                const std::string& s = m.label[row][col];
                if (s.empty()) continue;
                const bool lit = row == m.litRow && col == m.litCol;
                const int w = text_width(l, s, 12), x = r.x + edge + col * cw + (cw - w) / 2 + (row != ScreenMap::MAIN && s.size() == 1 ? l.px(4) : 0);
                if (lit) c.fill_rect(x - l.px(2), r.y + row * ch, w + l.px(4), ch, ink);
                text(c, l, s, x, r.y + row * ch + (ch - text_h(l, 12)) / 2, lit ? tr : ink, 12);
            }
        const int mid = r.y + ScreenMap::MAIN * ch + ch / 2, a = l.px(4);
        for (int o = 0; o < 2; ++o) {
            const int lx = r.x + o, rx = r.x + r.w - 1 - o;
            if (m.left)  { c.line(lx + a, mid - a, lx, mid, ink); c.line(lx, mid, lx + a, mid + a, ink); }
            if (m.right) { c.line(rx - a, mid - a, rx, mid, ink); c.line(rx, mid, rx - a, mid + a, ink); }
        }
    }

    Rect frame_full(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const override {
        if (l.pal.font == FONT_DEFAULT) c.set_font_style(0);
        draw_ground(c, l);
        const int cur = std::max(0, titleTrack >= 0 ? titleTrack : side.currentTrack), x = l.px(24), right = DESIGN_W - x, h = l.px(46);
        const Argb tr = l.track(cur), ink = l.ink_on(tr), faint = mix(ink, tr, .2f);
        c.fill_rect(0, 0, DESIGN_W, h, tr);
        int tx = x;
        if (titleTrack >= 0) tx += text(c, l, std::to_string(titleTrack + 1), tx, l.px(8), ink, 48) + l.px(14);
        const std::string bpm = std::to_string(side.tempo) + " BPM";
        const int bx = right - text_width(l, bpm, 18);
        text(c, l, bpm, bx, l.px(7), ink, 18);
        if (side.playing)
            for (int i = 0; i < 2; ++i) c.fill_rect(bx - l.px(20) + i * l.px(6), l.px(8), l.px(4), l.px(13), ink);
        int room = bx - l.px(30) - tx;
        if (!side.page.empty()) {
            room -= text_width(l, side.page, 12) + l.px(10);
            text(c, l, side.page, right - text_width(l, side.page, 12), l.px(28), faint, 12);
        }
        text(c, l, fit(*this, l, title, room, 18), tx, l.px(7), ink, 18);
        if (!side.subtitle.empty()) text(c, l, fit(*this, l, upper(side.subtitle), room, 12), tx, l.px(28), faint, 12);
        return {x, l.px(54), right - x, l.px(408)};
    }

    void column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track, bool current) const override {
        if (track < 0) { LineTheme::column_head(c, l, s, x, y, w, track, current); return; }
        c.fill_rect(x, y - l.px(13), w, l.px(4), l.track(track));   // sketch: 4 px bar, the number in ink under it
        text(c, l, s, x + (w - text_width(l, s, 18)) / 2, y - l.px(3), ground_ink(l.pal), 18);
    }

    // sketch: the sounding chain gets a 3 px ink bar along the foot of its cell
    void play_mark(Canvas& c, const DxLook& l, int x, int y, int w, int h) const override {
        c.fill_rect(x, y + h - l.px(2), w, l.px(3), ground_ink(l.pal));
    }

    // sketch: row numbers are 12 px labels, soft except every fourth row; the playing row is an ink bar with the number cut out
    void row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool cursorRow,
                   bool playing, bool quiet) const override {
        const int h = l.px(19);
        if (playing) c.fill_rect(x, y - 1, w, h + 2, ground_ink(l.pal));
        text(c, l, s, x + (w - text_width(l, s, 12)) / 2, y + (h - text_h(l, 12)) / 2,
             playing ? l.pal.ground : (beat || cursorRow) && !quiet ? ground_ink(l.pal) : l.label_ink(), 12);
    }

    void cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track) const override {
        const Argb tr = track >= 0 ? l.track(track) : l.label_ink();
        if (st == CellState::NORMAL || st == CellState::SOFT || st == CellState::PLAYING || st == CellState::SELECTED)
            c.fill_rect(x, y - 1, w, h + 2, low(l, tr, st == CellState::SELECTED ? .68f : .8f));
        if (st == CellState::PLAYING) c.fill_rect(x, y - 1, w, l.px(3), tr);
        if (st == CellState::HOLLOW) c.stroke_rect(x, y, w, h, l.empty_ink());
        if (st == CellState::CURSOR) {
            c.fill_rect(x, y - 1, w, h + 2, tr);
            text(c, l, s, x + (w - text_width(l, s, 18)) / 2, y + (h - text_h(l, 18)) / 2, l.ink_on(tr), 18);
            return;
        }
        const Argb ink = st == CellState::EMPTY || st == CellState::DIM ? l.empty_ink() : st == CellState::SOFT ? l.label_ink() : ground_ink(l.pal);
        text(c, l, s, x + (w - text_width(l, s, 18)) / 2, y + (h - text_h(l, 18)) / 2, ink, 18);
    }

    void control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w,
                 float bar, bool cursor, int track) const override {
        const int h = l.px(23), pad = l.px(7), tr = std::max(0, track);
        const Argb t = l.track(tr), ink = cursor ? l.ink_on(t) : ground_ink(l.pal);
        tile(c, l, x, y, w, h, t, cursor, bar);
        const int ty = y + l.px(3) + (h - l.px(3) - text_h(l, 12)) / 2;
        int room = w - 2 * pad;
        const int vw = std::min(text_width(l, upper(value), 12), room / 2 + l.px(8));
        const std::string v = fit(*this, l, upper(value), vw, 12);
        text(c, l, fit(*this, l, label, room - text_width(l, v, 12) - l.px(8), 12), x + pad, ty, ink, 12);
        text(c, l, v, x + w - pad - text_width(l, v, 12), ty, ink, 12);
    }

    void button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int track) const override {
        const Argb tr = l.track(std::max(0, track));
        tile(c, l, x, y, w, h, tr, cursor, -1.f);
        text(c, l, s, x + (w - text_width(l, s, 12)) / 2, y + l.px(2) + (h - l.px(2) - text_h(l, 12)) / 2, cursor ? l.ink_on(tr) : ground_ink(l.pal), 12);
    }

    void section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track) const override {
        const int tw = text(c, l, s, x, y, l.track_text(std::max(0, track)), 12) + l.px(10);
        c.fill_rect(x + tw, y + l.px(4), std::max(0, w - tw), l.px(3), l.track(std::max(0, track)));
    }

    void meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const override {
        v = std::clamp(v, 0.f, 1.f);
        const Argb tr = track >= 0 ? l.track(track) : l.label_ink();
        c.fill_rect(x, y, w, h, low(l, tr, .84f));
        if (h > w) { const int n = int(float(h) * v); c.fill_rect(x, y + h - n, w, n, tr); }
        else c.fill_rect(x, y, int(float(w) * v), h, tr);
    }

    void channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const override {
        c.fill_rect(x, y, w, h, low(l, s.track < 0 ? l.label_ink() : l.track(s.track), .95f));
        LineTheme::channel_strip(c, l, s, x, y, w, h);
    }

    void side_view(Canvas& c, const DxLook& l, const std::string& title, int x, int y, int w, int h) const override {
        c.fill_rect(x - l.px(10), y, w + l.px(10), h, low(l, l.label_ink(), .95f));
        if (title.empty()) return;
        const int tw = text(c, l, fit(*this, l, title, w, 12), x, l.px(22), ground_ink(l.pal), 12);
        if (tw + l.px(12) + text_width(l, "VIEW", 12) <= w) text(c, l, "VIEW", x + w - text_width(l, "VIEW", 12), l.px(22), l.label_ink(), 12);
    }

    void tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int current, int x, int y, int w, bool cursor, int track) const override {
        const Argb tr = l.track(std::max(0, track));
        const int more = l.px(16), n = int(names.size()), gap = l.px(24);
        const auto width = [&](int i) { return text_width(l, names[size_t(i)], 12); };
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
        if (first > 0) { chevron(c, '<', x, y + l.px(6), l.label_ink()); x += more; w -= more; }
        const int right = x + w;
        for (int i = first; i < n; ++i) {
            const int tw = width(i);
            if (x + tw > right - (i + 1 < n ? more : 0)) { chevron(c, '>', right - l.px(9), y + l.px(6), l.label_ink()); break; }
            if (i == current) {
                c.fill_rect(x - l.px(8), y, tw + l.px(16), l.px(22), cursor ? tr : low(l, tr, .8f));
                if (!cursor) c.fill_rect(x - l.px(8), y, tw + l.px(16), l.px(3), tr);
            }
            text(c, l, names[size_t(i)], x, y + l.px(6), i != current ? l.label_ink() : cursor ? l.ink_on(tr) : ground_ink(l.pal), 12);
            x += tw + gap;
        }
    }

    void dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const override {
        c.fill_rect(r.x, r.y, r.w, r.h, l.pal.panel);
        c.fill_rect(r.x, r.y, r.w, l.px(4), l.track(0));
        text(c, l, title, r.x + l.px(16), r.y + l.px(14), l.pal.text, 18);
    }
};
}  // namespace
const ThemeParts& theme_field() { static const FieldTheme t; return t; }
}  // namespace pt::ui
