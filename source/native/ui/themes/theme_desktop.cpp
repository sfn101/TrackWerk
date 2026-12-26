// DESKTOP (specs/themes.md): small windows on a desk, the taskbar at the left, real knobs and faders.
// The tools are in desktop_kit.cpp, the screens with a layout of their own in theme_desktop_pages.cpp.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>

#include "ui/parts_dx.h"
#include "ui/helpers.h"
#include "ui/themes/desktop_kit.h"
#include "ui/themes/theme_line.h"

namespace pt::ui {

namespace {

// A value of one word or with a unit, as the drawings write it: "Transient", "0.500 s", "440 Hz". Names stay as they are.
std::string plain(const std::string& s) {
    const std::string first = s.substr(0, s.find(' '));
    const bool number = !first.empty() && std::isdigit(static_cast<unsigned char>(first.back()));
    return number || first == s ? Desk::nice(s) : s;
}

bool dashes(const std::string& s) { return !s.empty() && s.find_first_not_of("-. ") == std::string::npos; }

class DesktopTheme : public LineTheme {
public:
    const char* name() const override { return "DESKTOP"; }
    bool default_side_left() const override { return true; }
    int  sidebar_width(const DxLook&) const override { return 112; }
    bool page(Canvas& c, const DxLook& l, const AppState& s, DxPage which) const override { return desktop_page(c, l, s, which); }

    bool own_parts() const override { return true; }
    Rect backdrop(Canvas& c, const DxLook& l) const override {
        const Desk k(c, l);
        k.desktop();
        k.window(8, 8, k.W - 16, 464, "TrackWerk DX", k.tk(0));
        return {10, 32, k.W - 20, 438};
    }
    void box(Canvas& c, const DxLook& l, int x, int y, int w, int h, Argb fill) const override {
        if (w > 3 && h > 3) Desk(c, l).bev(x, y, w, h, fill, true);
        else c.fill_rect(x, y, w, h, fill);
    }
    void studio_arrange(StudioLayout& at, bool advanced) const override { desktop_studio_arrange(at, advanced); }
    void studio_frame(Canvas& c, const DxLook& l, const std::string& title, int track, const SidebarInfo& side, const StudioLayout& at, bool advanced) const override {
        desktop_studio_frame(Desk(c, l), Desk::nice(title), track, side, at, advanced);
    }
    // Five rows of cells and the strip of tools above the wave: one row more of each than the drawing.
    SamplerBox sampler_box(const Rect&, int) const override { return {14, DESIGN_W - 28, 94, 120, 140, 170, 316, 334, 26}; }
    DxLook wave_look(Canvas& c, const DxLook& l, const Rect& r) const override {
        const Desk k(c, l);
        k.bev(r.x, r.y, r.w, r.h, k.well(), true);
        DxLook in = l;   // the wave stands on dark glass
        in.pal.ground = k.well();
        in.pal.text = k.pale();
        in.pal.label = Desk::mix(k.pale(), k.well(), .3f);
        in.pal.empty = Desk::mix(k.pale(), k.well(), .7f);
        return in;
    }

    void page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const override { Desk(c, l).map(side, r); }

    Rect frame(Canvas& c, const DxLook& l, const std::string& title, int track, const SidebarInfo& side) const override {
        const Desk k(c, l);
        k.desktop();
        c.mark_strip({});
        side_part(k, side);
        k.window(k.win_x(), 10, k.win_r() - k.win_x(), 454, heading(title, track, side), k.tk(track >= 0 ? track : std::max(0, side.currentTrack)));
        return {k.win_x() + 8, 42, k.win_r() - k.win_x() - 12, 418};
    }
    Rect frame_full(Canvas& c, const DxLook& l, const std::string& title, int track, const SidebarInfo& side) const override {
        const Desk k(c, l);
        k.desktop();
        k.top_bar(side, "A edit     B back     Select help");
        k.window(8, 36, k.W - 16, 436, heading(title, track, side), k.tk(track >= 0 ? track : std::max(0, side.currentTrack)));
        return {24, 64, k.W - 48, 400};
    }
    static void side_part(const Desk& k, const SidebarInfo& side) {
        k.side_bar(side);
        theme_desktop().page_map(k.c, k.l, side, {k.bar_x() + 5, 324, 101, 100});
    }

    // The callers count y from the top of the capitals; the font's box starts 2 or 3 above them.
    int text_width(const DxLook&, const std::string& s, int size) const override { return Desk::lw(size < 15 ? Desk::nice(s) : s, size >= 40 ? 26 : size >= 15 ? 18 : 12); }
    int text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size) const override {
        const Desk k(c, l);
        k.t(size < 15 ? Desk::nice(s) : s, x, y - (size < 15 ? 2 : 3), ink, size >= 40 ? 26 : size >= 15 ? 18 : 12);
        return text_width(l, s, size);
    }

    void column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track, bool current) const override {
        const Desk k(c, l);
        if (track < 0) { k.t(Desk::nice(s), x, y - 2, current ? k.ink : k.soft); return; }
        k.bev(x, y - 3, w, 17, k.tk(track), current);
        k.tc(s, x, w, y, k.on(k.tk(track), Desk::INK));
    }

    void cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track) const override {
        const Desk k(c, l);
        Argb q = st == CellState::DIM || st == CellState::SOFT ? k.soft : k.ink;
        if (st == CellState::CURSOR) { k.bev(x, y, w, h, k.ink, true); q = k.bg; }
        if (st == CellState::HOLLOW) c.stroke_rect(x, y, w, h, k.dim);
        if (st == CellState::SELECTED) { const Argb sel = k.marked(track); k.r(x, y, w, h, sel); q = k.on(sel, q); }
        if (st == CellState::PLAYING) k.r(x, y + h - 2, w, 3, k.ink);
        if (dashes(s)) { k.r(x + w / 2 - 4, y + h / 2 - 1, 8, 2, st == CellState::CURSOR ? k.bg : k.dim); return; }
        const int n = Desk::vw(s);
        if (n <= w && Canvas::glyph_count(s) <= 4) k.v(s, x + (w - n) / 2, y, h, q);
        else k.tc(k.fit(s, w - 4), x, w, y + (h - 12) / 2, q);
    }

    void effect(Canvas& c, const DxLook& l, const std::string& name, const std::string& value, int x, int y, int w, int h,
                CellState ns, CellState vs, int track) const override {
        const Desk k(c, l);
        const bool none = ns == CellState::EMPTY || vs == CellState::EMPTY || dashes(name);
        const Argb sel = k.marked(std::max(0, track));
        const bool nc = ns == CellState::CURSOR, vc = vs == CellState::CURSOR;
        const int px = x - 3, pw = 38, vx = x + pw + 1;
        if (nc) k.bev(px, y, pw, h, k.ink, true);
        else if (!none) k.bev(px, y, pw, h, ns == CellState::SELECTED ? sel : Desk::sh(k.bg, -.05f));
        if (none) { k.r(px + pw / 2 - 4, y + h / 2 - 1, 8, 2, nc ? k.bg : k.dim); if (vc) { k.bev(vx - 3, y, 30, h, k.ink, true); k.r(vx + 8, y + h / 2 - 1, 8, 2, k.bg); } return; }
        k.tc(name, px, pw, y + (h - 12) / 2, nc ? k.bg : ns == CellState::SELECTED ? k.on(sel, k.ink) : k.ink);
        if (vc) k.bev(vx - 3, y, std::min(30, x + w - vx + 3), h, k.ink, true);
        else if (vs == CellState::SELECTED) k.r(vx - 3, y, std::min(30, x + w - vx + 3), h, sel);
        k.v(value, vx, y, h, vc ? k.bg : vs == CellState::SELECTED ? k.on(sel, k.ink) : vs == CellState::SOFT ? k.soft : k.ink);
    }

    void side_view(Canvas& c, const DxLook& l, const std::string& title, int x, int y, int w, int h) const override {
        const Desk k(c, l);
        k.r(x - 12, y, 1, h, k.dim);
        if (title.empty()) return;
        k.t(k.fit(Desk::nice(title), w - 40), x, y - 16, k.ink);
        k.tr("View", x + w, y - 16, k.soft);
    }

    // A small window dragged by its outline; the cursor itself is already there.
    bool cursor_trail(Canvas& c, const DxLook& l, int x, int y, int w, int h, float fade) const override {
        const Argb k = with_alpha(Desk(c, l).ink, fade);
        c.stroke_rect(x - 1, y - 1, w + 2, h + 2, k, 1);
        c.fill_rect(x, y, w, 3, k);
        return true;
    }

    void row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool cursorRow, bool playing, bool) const override {
        const Desk k(c, l);
        if (playing) k.play_chip(x, y, w, 19, w < 30);   // SCALE's wide names: several sound at once
        k.tc(s, x, w, y + 4, playing ? k.bg : beat || cursorRow ? k.ink : k.soft);
    }

    void value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float f, int track) const override {
        const Desk k(c, l);
        k.r(x, y, w, 3, Desk::sh(k.bg, -.18f));
        k.r(x, y, int(float(w) * std::clamp(f, 0.f, 1.f)), 3, k.tk(track));
    }

    void control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, float bar, bool cursor, int track) const override {
        Desk(c, l).cell(x - 4, y, w + 8, 21, label, plain(value), bar, cursor, value.empty() ? Desk::BUTTON : Desk::FIELD, std::max(0, track));
    }

    void channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const override {
        const Desk k(c, l);
        const bool all = s.track < 0;
        const Argb q = all ? k.soft : s.audible ? k.tk(s.track) : Desk::mix(k.tk(s.track), k.bg, .6f), head = all ? Desk::sh(k.bg, -.08f) : q;
        k.bev(x, y, w, 18, head, s.cursor);
        k.tc(all ? Desk::nice(s.name) : s.name, x, w, y + 3, all ? k.ink : k.on(head, Desk::INK));
        const int fy = y + 22, fh = h - 22 - 54, bottom = fy + fh, mid = x + w / 2;
        k.bev(mid - 13, fy, 6, fh, Desk::sh(k.bg, -.45f), true);
        const int kx = mid - 21, ky = std::min(bottom - 20, std::max(fy, bottom - int(float(fh) * std::clamp(s.fader, 0.f, 1.f)) - 10));
        k.r(kx + 2, ky + 3, 22, 20, Desk::sh(k.bg, -.3f));
        k.bev(kx, ky, 22, 20, s.cursor ? k.ink : Desk::sh(k.bg, -.05f));
        k.r(kx + 3, ky + 9, 16, 3, q);
        k.bev(mid + 5, fy, 15, fh, k.well(), true);
        const int n = (fh - 4) / 5;
        for (int j = 0; j < n; ++j) for (int ch = 0; ch < 2; ++ch)
            if (float(j) / float(n) < s.level[ch]) k.r(mid + 7 + 6 * ch, bottom - 3 - (j + 1) * 5 + 1, 5, 4, all ? k.pale() : q);
        const int vw = Desk::vw(s.value), vy = bottom + 6;
        if (s.cursor) k.bev(mid - vw / 2 - 6, vy - 1, vw + 12, 20, k.ink, true);
        k.v(s.value, mid - vw / 2, vy, 18, s.cursor ? k.bg : s.audible ? k.ink : k.soft);
        if (!s.note.empty()) k.tc(k.fit(s.note, w + 4), x, w, vy + 23, k.soft);
    }

    void button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int track) const override {
        const bool opens = s.size() > 2 && s.compare(s.size() - 2, 2, " >") == 0;
        Desk(c, l).cell(x, y, w, h, "", opens ? s.substr(0, s.size() - 2) : s, -1.f, cursor, opens ? Desk::OPENS : Desk::BUTTON, std::max(0, track));
    }
    void section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int) const override { Desk(c, l).head(x, y - 4, Desk::nice(s), x + w); }

    void scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const override {
        const Desk k(c, l);
        const int n = Desk::lw(s), ax = x + 7 + n + 7;
        k.bev(x, y, n + 28, 20, Desk::sh(k.bg, -.06f));
        k.t(s, x + 7, y + 4, k.ink);
        if (dir == 'v') k.chev_down(ax + 4, y + 7, k.ink);
        else if (dir == '^') for (int j = 0; j < 5; ++j) for (int e = -1; e < 2; e += 2) k.r(ax + 4 + e * (4 - j), y + 11 - j, 2, 2, k.ink);
        else k.chev(ax, y + 9, dir == '>', k.ink);
    }

    void picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const override {
        const Desk k(c, l);
        k.bev(x, y, w, h, k.field_fill(), true);
        if (!title.empty()) k.t(k.fit(Desk::nice(title), w - 16), x + 8, y + 4, k.soft);
    }

    Argb icon_frame(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const override {
        const Desk k(c, l);
        k.window(r.x, r.y, r.w, r.h, Desk::nice(title), k.tk(l.tint), false);
        return k.bg;
    }

    int icon_head() const override { return 14; }

    void meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const override {
        const Desk k(c, l);
        v = std::clamp(v, 0.f, 1.f);
        if (h <= w) return k.level(x, y + 1, w, v, track);
        k.bev(x, y, w, h, k.well(), true);
        const Argb q = track < 0 ? k.pale() : k.tk(track);
        const int n = (h - 4) / 5; for (int j = 0; j < n; ++j) if (float(j) / float(n) < v) k.r(x + 2, y + h - 2 - (j + 1) * 5 + 1, w - 4, 4, q);
    }

    void tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int current, int x, int y, int w, bool cursor, int track) const override {
        Desk(c, l).tabs(y, names, current, x, x + w, track, cursor);
    }
    int next_tab(Canvas& c, const DxLook& l, const std::string& s, int right, int y, int track) const override {
        const Desk k(c, l);
        k.tab_right(right, y, Desk::nice(s), track);
        return right + 2 - k.tab_right_w(Desk::nice(s));
    }
    void field(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, int h, bool cursor, int track) const override {
        const Desk k(c, l);
        const bool named = Desk::lw(Desk::nice(label)) + 30 + Desk::lw(value) <= w;   // a long value stands alone
        k.cell(x - 4, y, w, std::min(h, 24), named ? label : "", value, -1.f, cursor, Desk::FIELD, std::max(0, track));
    }
    void macro(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, bool cursor, int track) const override {
        Desk(c, l).knob(r.x, r.y, r.w, r.h, label, value, level, cursor, r.h >= 74, track);
    }
    void knob(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, int on, bool cursor, int track) const override {
        const Desk k(c, l);
        if (on >= 0 && Desk::nice(value).size() <= 3) k.toggle(r.x - 4, r.y - 2, r.w + 8, std::min(r.h, 46), label, on != 0, cursor, track);
        else if (on >= 0) k.cell(r.x - 4, r.y + 8, r.w + 8, 22, label, value, -1.f, cursor, Desk::FIELD, track);   // two named choices: a switch would not say which
        else k.knob(r.x - 4, r.y - 2, r.w + 8, std::min(r.h, 51), label, value, level, cursor, false, track);
    }
    void plot(Canvas& c, const DxLook& l, const DxPlot& p, const Rect& r, int track) const override { Desk(c, l).plot(r.x, r.y, r.w, r.h, p, track); }

    void part_row(Canvas& c, const DxLook& l, const std::vector<DxPart>& parts, int current, const Rect& r, bool cursor) const override {
        const Desk k(c, l);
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
            if (chosen) k.bev(x, y, each, h, part.ink);
            else { k.outline(x, y, each, h, part.ink, part.ink); k.r(x + 2, y + 2, each - 4, h - 4, k.bg); }
            if (chosen && cursor) k.c.stroke_rect(x - 3, y - 3, each + 6, h + 6, k.ink, 2);
            k.tc(k.fit(name, each - 8), x, each, y + 6, chosen ? k.on(part.ink, Desk::INK) : part.on ? k.ink : k.soft);
        }
    }

    void dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const override {
        const Desk k(c, l);
        k.window(r.x, r.y, r.w, r.h, Desk::nice(title), k.tk(0));
    }
    void key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const override {
        const Desk k(c, l);
        k.t(Desk::nice(hints), x, y - 2, k.soft);
    }

    void blocks(Canvas& c, const DxLook& l, const std::vector<DxBlock>& b, const Rect& r, int track) const override {
        const Desk k(c, l);
        for (const DxBlock& q : b) {
            const auto at = [](float v, int from, int size) { return from + int(std::clamp(v, 0.f, 1.f) * float(size)); };
            const int x0 = at(q.x, r.x, r.w), x1 = at(q.x + q.w, r.x, r.w), y0 = at(q.y, r.y, r.h), y1 = at(q.y + q.h, r.y, r.h);
            const Argb f = q.tone == BlockTone::QUIET ? k.dim : q.tone == BlockTone::LIT ? k.ink : k.tk(std::max(0, track));
            const int w = std::max(1, x1 - x0), h = std::max(1, y1 - y0);
            if (w >= 6 && h >= 6) k.bev(x0, y0, w, h, f); else k.r(x0, y0, w, h, f);
        }
    }

    void keyboard(Canvas& c, const DxLook& l, const std::vector<DxPianoKey>& keys, const Rect& r, int track) const override {
        static constexpr int WHITE[12] = {1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1}, BEFORE[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
        const Desk k(c, l);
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
            const Argb fill = q.lit ? Desk::sh(tr, -.35f) : q.on ? tr : black ? Desk::mix(Desk::INK, k.desk, .1f) : Desk::mix(0xFFF6F1EA, k.bg, .15f), mark = k.on(fill, black ? k.pale() : Desk::mix(Desk::INK, k.desk, .1f));
            k.bev(x, r.y, w, h, fill, q.lit);
            const int dot = std::min(4, w - 2);
            if (q.root) k.r(x + 2, r.y + h - 6, w - 4, 3, mark);                                 // a bar: the root
            else if (q.dot) k.r(x + (w - dot) / 2, r.y + h - 4 - dot, dot, dot, mark);            // a dot: in the scale
            if (q.cursor) c.stroke_rect(x - 2, r.y - 2, w + 4, h + 4, k.ink, 2);
        }
    }

private:
    static std::string heading(const std::string& title, int track, const SidebarInfo& side) {
        std::string s = Desk::nice(title);
        if (track >= 0) s += " - Track " + std::to_string(track + 1);
        if (!side.subtitle.empty()) s += " - " + side.subtitle;
        return s;
    }
};
}  // namespace

const ThemeParts& theme_desktop() { static const DesktopTheme t; return t; }

}  // namespace pt::ui
