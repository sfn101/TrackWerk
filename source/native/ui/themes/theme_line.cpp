#include "ui/themes/theme_line.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/parts_dx.h"
#include "ui/pattern_dx.h"
#include "ui/screens_dx_parts.h"

namespace pt::ui {

namespace {
constexpr int MARGIN = 24;
Argb mix(Argb a, Argb b, float t) {
    const auto ch = [&](int sh) { return unsigned(float(a >> sh & 0xFF) * (1.f - t) + float(b >> sh & 0xFF) * t + .5f) & 0xFF; };
    return 0xFF000000u | ch(16) << 16 | ch(8) << 8 | ch(0);
}

// LINE writes in wide pixel letters of one width (CLEAR MONO); a palette with a smooth font of its own keeps that one.
constexpr int LINE_FONT = 7;
bool smooth(const DxLook& l) { return l.pal.font > 16; }
int  scale_of(const DxLook& l, int size) { return l.size * (size >= 40 ? 6 : size >= 15 ? 3 : 2); }
int  text_h(const DxLook& l, int size) { return 5 * scale_of(l, size); }
std::string upper(std::string s) {
    for (char& ch : s) if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 32);
    return s;
}
// `s` in `w`: a number first loses its unit, then the end goes and ".." says so.
std::string fit(const LineTheme& p, const DxLook& l, std::string s, int w, int size) {
    if (p.text_width(l, s, size) <= w) return s;
    if (const size_t unit = s.rfind(' '); unit != std::string::npos && (s[0] == '+' || s[0] == '-' || (s[0] >= '0' && s[0] <= '9')) && s.find_first_of("0123456789", unit) == std::string::npos) {
        s.erase(unit);
        if (p.text_width(l, s, size) <= w) return s;
    }
    while (!s.empty() && p.text_width(l, s + "..", size) > w) s.pop_back();
    return s + "..";
}
void chevron(Canvas& c, char dir, int x, int y, Argb ink) {   // five steps of 2 x 2, open: never a filled triangle, that is PLAY
    for (int j = 0; j < 5; ++j)
        for (int e = -1; e < 2; e += 2) {
            if (dir == '>' || dir == '<') c.fill_rect(dir == '>' ? x + 2 + j : x + 6 - j, y + 4 + e * (4 - j), 2, 2, ink);
            else c.fill_rect(x + 4 + e * (4 - j), dir == 'v' ? y + 2 + j : y + 6 - j, 2, 2, ink);
        }
}
// The cursor's block, for its motion. The themes that derive from LINE have their own.
void mark(Canvas& c, const DxLook& l, bool cursor, int x, int y, int w, int h) {
    if (cursor && l.kind == ThemeKind::LINE) c.mark_cursor(x, y, w, h);
}
}  // namespace

// The cursor moves: the four corners of a frame travel to the new block, and nothing covers a word.
bool LineTheme::cursor_trail(Canvas& c, const DxLook& l, int x, int y, int w, int h, float fade) const {
    if (l.kind != ThemeKind::LINE) return false;
    const int t = l.px(2), arm = std::min({l.px(8), w / 3, h / 2}), x0 = x - t, y0 = y - t, x1 = x + w, y1 = y + h;
    const Argb ink = with_alpha(ground_ink(l.pal), fade);
    for (const int cy : {y0, y1}) for (const int cx : {x0, x1}) {
        c.fill_rect(cx == x0 ? x0 : x1 + t - arm, cy, arm, t, ink);
        c.fill_rect(cx, cy == y0 ? y0 + t : y1 + t - arm, t, arm - t, ink);
    }
    return true;
}

// An edit: a thin line under the value closes to its middle.
bool LineTheme::edit_flash(Canvas& c, const DxLook& l, int x, int y, int w, int h, float a) const {
    if (l.kind != ThemeKind::LINE) return false;
    const int n = int(float(w) * std::sqrt(std::clamp(a / .38f, 0.f, 1.f)));
    c.fill_rect(x + (w - n) / 2, y + h, n, l.px(2), ground_ink(l.pal));
    return true;
}

int LineTheme::text_width(const DxLook& l, const std::string& s, int size) const {
    if (smooth(l)) return Canvas::label_width(size < 15 ? upper(s) : s, size >= 40 ? 26 : size >= 15 ? 18 : 12);
    return Canvas::text_width(s, 2 * l.size, scale_of(l, size));
}

int LineTheme::text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size) const {
    const std::string t = size < 15 ? upper(s) : s;
    c.set_themed(true);
    if (smooth(l)) c.draw_label(t, x, y - (size < 15 ? 2 : 3), ink, size >= 40 ? 26 : size >= 15 ? 18 : 12);
    else c.draw_text(t, x, y, ink, 2 * l.size, scale_of(l, size));
    c.set_themed(false);
    return text_width(l, s, size);
}

int  LineTheme::title_line(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const std::string& subtitle,
                           int x, int right) const {
    if (l.pal.font == FONT_DEFAULT) c.set_font_style(LINE_FONT);
    draw_ground(c, l);
    const int y = l.px(20);
    x += text(c, l, title, x, y, ground_ink(l.pal), 26) + l.px(18);
    if (titleTrack >= 0) x += text(c, l, "T" + std::to_string(titleTrack + 1), x, y, l.track_text(titleTrack), 26) + l.px(18);
    if (!subtitle.empty()) x += text(c, l, fit(*this, l, upper(subtitle), right - x, 12), x, y + l.px(3), l.label_ink(), 12) + l.px(18);
    return x;
}

Rect LineTheme::frame_full(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const {
    const int x = l.px(MARGIN), right = DESIGN_W - x;
    const std::string bpm = std::to_string(side.tempo);
    const int bx = right - text_width(l, "BPM", 12), tx = bx - l.px(8) - text_width(l, bpm, 18);
    title_line(c, l, title, titleTrack, side.subtitle, x, tx - l.px(48) - (side.page.empty() ? 0 : text_width(l, side.page, 12) + l.px(10)));
    text(c, l, "BPM", bx, l.px(25), l.label_ink(), 12);
    text(c, l, bpm, tx, l.px(20), ground_ink(l.pal), 18);
    if (!side.page.empty()) text(c, l, side.page, tx - l.px(38) - text_width(l, side.page, 12), l.px(25), l.label_ink(), 12);
    if (side.playing)
        for (int j = 0; j < l.px(9); ++j) c.fill_rect(tx - l.px(20) + j, l.px(23) + j / 2, 1, l.px(9) - j / 2 * 2, ground_ink(l.pal));
    const Rect r{x, l.px(54), right - x, l.px(462 - 54)};
    page_says(c, title, titleTrack, side, false, r);
    return r;
}

Rect LineTheme::frame(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const {
    const int sw = sidebar_width(l);
    const int nx = l.sideLeft ? l.px(6) : DESIGN_W - l.px(11) - sw;     // the page letters
    const int tx = l.sideLeft ? nx : nx + l.px(28);                      // tempo and tracks
    Rect r{l.sideLeft ? nx + sw + l.px(13) : l.px(MARGIN), l.px(54), DESIGN_W - sw - l.px(43), l.px(462 - 54)};
    page_says(c, title, titleTrack, side, true, r);
    // What the title and a short subtitle leave of their line is the top strip's (ui/layout.cpp).
    const int free = title_line(c, l, title, titleTrack, side.subtitle, r.x, r.x + r.w * 13 / 20);
    c.mark_strip({free, l.px(8), r.x + r.w - free, l.px(33)});

    text(c, l, std::to_string(side.tempo), tx, l.px(20), ground_ink(l.pal), 18);
    text(c, l, "BPM", tx, l.px(42), l.label_ink(), 12);
    // The tracks: number, and the note it plays. A muted one has a dim number, a silent one dashes.
    for (int t = 0; t < side.tracks; ++t) {
        const int y = l.px(78) + t * l.px(21), noteX = tx + l.px(32);
        text(c, l, std::to_string(t + 1), tx, y, side.audible[t] ? l.track_text(t) : l.empty_ink(), 12);
        if (side.note[t].empty()) text(c, l, "---", noteX, y, l.empty_ink(), 12);
        else text(c, l, side.note[t], noteX, y, ground_ink(l.pal), 12);
    }
    page_map(c, l, side, {nx - l.px(2), l.px(362), sw + l.px(8), l.px(100)});
    return r;
}

void LineTheme::column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track, bool current) const {
    if (track < 0) { text(c, l, s, x, y, current ? ground_ink(l.pal) : l.label_ink(), 12); return; }
    text(c, l, s, x + (w - text_width(l, s, 18)) / 2, y - l.px(3), l.track_text(track), 18);
    c.fill_rect(x, y + l.px(15), w, l.px(3), l.track(track));
}

void LineTheme::cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track) const {
    Argb ink = ground_ink(l.pal);
    const Argb tr = track >= 0 ? l.track(track) : l.label_ink();
    switch (st) {
        case CellState::CURSOR: c.fill_rect(x, y - 1, w, h + 2, tr); mark(c, l, true, x, y - 1, w, h + 2); ink = l.ink_on(tr); break;
        case CellState::SELECTED: c.fill_rect(x, y - 1, w, h + 2, mix(l.pal.ground, tr, .35f)); break;
        case CellState::PLAYING: c.fill_rect(x, y + l.px(1), l.px(3), h - l.px(2), ink); break;   // inside its own row
        case CellState::EMPTY: case CellState::DIM: ink = l.empty_ink(); break;
        case CellState::HOLLOW: c.stroke_rect(x, y, w, h, l.empty_ink()); [[fallthrough]];
        case CellState::SOFT: ink = l.label_ink(); break;
        default: break;
    }
    const int size = Canvas::glyph_count(s) <= 4 || text_width(l, s, 18) <= w ? 18 : 12;   // SCALE's -2400
    text(c, l, s, x + (w - text_width(l, s, size)) / 2, y + (h - text_h(l, size)) / 2, ink, size);
}

// A step's volume is quieter than its note.
void LineTheme::level_cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track, float) const {
    cell(c, l, s, x, y, w, h, st == CellState::NORMAL ? CellState::SOFT : st, track);
}

// The line under the playing cell. A thin thread from the cell before runs down into it; only one cell of a column plays.
void LineTheme::play_mark(Canvas& c, const DxLook& l, int x, int y, int w, int h) const {
    const int foot = y + h - l.px(2);
    c.fill_rect(x, foot, w, l.px(3), ground_ink(l.pal));
    if (l.kind != ThemeKind::LINE) return;
    const int from = c.tween(0xC1000000u | uint32_t(x), foot, true);
    c.fill_rect(x, from, l.px(2), foot - from, ground_ink(l.pal));
}

ThemeParts::PhraseCols LineTheme::phrase_cols(const DxLook& l, int x0) const {
    return {x0 - l.px(3), l.px(21), x0 + l.px(28), l.px(57), x0 + l.px(94), l.px(40), x0 + l.px(140), l.px(40),
            x0 + l.px(194), l.px(l.wide ? 104 : 86), l.px(76), 0};
}

void LineTheme::effect(Canvas& c, const DxLook& l, const std::string& name, const std::string& value, int x, int y, int w, int h,
                       CellState ns, CellState vs, int track) const {
    const Argb tr = l.track(std::max(0, track)), sel = mix(l.pal.ground, tr, .35f);
    const int vw = text_width(l, "00", 18), vx = x + l.px(40), pad = l.px(4);
    const auto block = [&](CellState st, int bx, int bw) {
        if (st == CellState::CURSOR || st == CellState::SELECTED) c.fill_rect(bx, y - 1, bw, h + 2, st == CellState::CURSOR ? tr : sel);
        mark(c, l, st == CellState::CURSOR, bx, y - 1, bw, h + 2);
    };
    block(ns, x - pad, l.px(42));
    block(vs, vx - l.px(2), std::min(vw + pad, x + w - vx + l.px(2)));
    const bool none = ns == CellState::EMPTY || vs == CellState::EMPTY;
    // The small name stands on the big value's foot; a phrase shown for reading only has it without colour.
    text(c, l, name, x, y + (h - text_h(l, 12)) / 2 + (smooth(l) ? 0 : l.px(2)), ns == CellState::CURSOR ? l.ink_on(tr)
         : ns == CellState::SELECTED || (ns == CellState::NORMAL && vs == CellState::SOFT) ? ground_ink(l.pal)
         : none ? l.empty_ink() : l.track_text(std::max(0, track)), 12);
    if (!none || vs == CellState::CURSOR) text(c, l, none ? "--" : value, vx, y + (h - text_h(l, 18)) / 2, vs == CellState::CURSOR ? l.ink_on(tr)
                    : vs == CellState::SOFT ? l.label_ink() : ground_ink(l.pal), 18);
}

void LineTheme::signed_bar(Canvas& c, const DxLook& l, int v, int x, int y, int h, int left, int right, int track) const {
    const int mid = y + h / 2;
    if (!v) { c.fill_rect(x - l.px(3), mid, l.px(7), l.px(3), l.label_ink()); return; }
    const std::string n = (v > 0 ? "+" : "") + std::to_string(v);
    const int nw = text_width(l, n, 12), gap = l.px(5);
    const int len = std::min(std::abs(v) * l.px(3), v > 0 ? right - nw - 2 * gap : left - gap);
    c.fill_rect(v > 0 ? x + 1 : x - len, mid - l.px(4), len, l.px(8), l.track(std::max(0, track)));
    // The number stands past the bar's end, or across the axis when there is no room there.
    const int nx = v > 0 ? x + 1 + len + gap : len + nw + 2 * gap <= left ? x - len - gap - nw : x + gap + 1;
    text(c, l, n, nx, mid - l.px(5), l.label_ink(), 12);
}

void LineTheme::side_view(Canvas& c, const DxLook& l, const std::string& title, int x, int y, int w, int h) const {
    c.fill_rect(x - l.px(10), y, 1, h, l.empty_ink());
    if (title.empty()) return;
    text(c, l, title, x, l.px(22), ground_ink(l.pal), 12);
    text(c, l, "VIEW", x + w - text_width(l, "VIEW", 12), l.px(22), l.label_ink(), 12);
}

void LineTheme::row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool cursorRow,
                          bool playing, bool quiet) const {
    const int h = l.px(19), tx = x + (w - text_width(l, s, 18)) / 2, ty = y + (h - text_h(l, 18)) / 2;
    if (playing) c.fill_rect(x, y - 1, w, h + 2, ground_ink(l.pal));
    if (l.kind == ThemeKind::LINE) {   // the row just left: a thin thread runs down out of it, into the next
        const int tall = h + l.px(3), gone = c.tween(0xC0000000u | uint32_t(x & 0xFFF) << 12 | uint32_t(y & 0xFFF), playing ? 0 : tall, true);
        if (!playing) c.fill_rect(x, y + gone, l.px(2), tall - gone, ground_ink(l.pal));
    }
    text(c, l, s, tx, ty, playing ? l.pal.ground : cursorRow ? ground_ink(l.pal)
         : beat ? (quiet ? l.label_ink() : ground_ink(l.pal)) : quiet ? l.empty_ink() : l.label_ink(), 18);
}

void LineTheme::value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float f, int track) const {
    f = std::clamp(f, 0.f, 1.f);
    c.fill_rect(x, y, w, l.px(2), l.pal.panel);
    const int n = int(float(w) * f);
    if (n > 0) c.fill_rect(x, y, n, l.px(2), track >= 0 ? l.track(track) : l.label_ink());
}

// `s` in one line, or two when it is too long for `w`; what a second line cannot hold is cut.
static std::vector<std::string> two_lines(const LineTheme& p, const DxLook& l, const std::string& s, int w) {
    if (p.text_width(l, s, 12) <= w) return {s};
    auto lines = dx_wrap(p, l, s, w);
    for (size_t i = 2; i < lines.size(); ++i) lines[1] += " " + lines[i];
    lines.resize(std::min<size_t>(lines.size(), 2));
    for (auto& line : lines) line = fit(p, l, line, w, 12);
    return lines;
}

void LineTheme::control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w,
                        float bar, bool cursor, int track) const {
    // Numbers and short words are large, long words small: they would run into the label.
    const int h = l.px(25), tr = std::max(0, track), pad = l.px(4);
    const int apart = l.px(l.kind == ThemeKind::LINE ? 6 : 10);   // POCKET and TRANSIT draw this row too
    // A name that does not fit takes the room of the value's unit.
    int kept = std::min(l.px(90), text_width(l, value, 12) + apart);
    if (text_width(l, label, 12) > w - kept) kept = std::min(kept, text_width(l, value.substr(0, value.find(' ')), 12) + apart);
    // Still too long: two lines in LINE, in the room of the bar.
    const auto name = l.kind == ThemeKind::LINE ? two_lines(*this, l, label, w - kept) : std::vector<std::string>{fit(*this, l, label, w - kept, 12)};
    int lw = 0;
    for (size_t i = 0; i < name.size(); ++i)
        lw = std::max(lw, text(c, l, name[i], x, y + (name.size() > 1 ? l.px(3 + 12 * int(i)) : (h - text_h(l, 12)) / 2), cursor ? ground_ink(l.pal) : l.label_ink(), 12));
    if (bar >= 0.f && name.size() < 2) value_bar(c, l, x, y + h - 1, w - l.px(46), bar, track);
    if (value.empty()) return;
    const int room = w - (lw ? lw + apart : 0);
    const int size = !l.small && value.size() <= 4 && text_width(l, value, 18) <= room ? 18 : 12;
    const std::string v = fit(*this, l, upper(value), room, size);
    const int vw = text_width(l, v, size), vx = x + w - vw;
    if (cursor) c.fill_rect(vx - pad, y + l.px(1), vw + 2 * pad, h - l.px(3), l.track(tr));
    mark(c, l, cursor, vx - pad, y + l.px(1), vw + 2 * pad, h - l.px(3));
    text(c, l, v, vx, y + (h - text_h(l, size)) / 2, cursor ? l.ink_on(l.track(tr)) : ground_ink(l.pal), size);
}

void LineTheme::channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const {
    const bool mix_strip = s.track < 0;
    const Argb tr = mix_strip ? l.label_ink() : l.track(s.track), ink = ground_ink(l.pal), quiet = l.empty_ink();
    const int size = mix_strip ? 12 : 18, vh = l.px(20);
    text(c, l, s.name, x + (w - text_width(l, s.name, size)) / 2, y + (mix_strip ? l.px(3) : 0), mix_strip ? ink : l.track_text(s.track), size);
    c.fill_rect(x, y + l.px(18), w, mix_strip ? 1 : l.px(3), tr);
    const int top = y + l.px(22), bottom = y + h - l.px(60), run = bottom - top, cx = x + w / 2 - l.px(9);
    const int at = top + run - int(float(run) * s.fader);
    c.fill_rect(cx, top, 1, run, quiet);
    c.fill_rect(cx - l.px(1), at, l.px(3), bottom - at, s.audible ? tr : quiet);
    c.fill_rect(cx - l.px(8), at, l.px(17), l.px(3), s.audible ? ink : l.label_ink());
    for (int k = 0; k < 2; ++k) {
        const int n = int(float(run) * std::clamp(s.level[k], 0.f, 1.f));
        c.fill_rect(cx + l.px(13 + 6 * k), bottom - n, l.px(4), n, mix(tr, l.pal.ground, .25f));
    }
    if (mix_strip) c.fill_rect(cx + l.px(11), bottom - int(float(run) * kMeterGuide), l.px(14), l.px(1), ink);   // -14 LUFS
    const int vw = text_width(l, s.value, 18), vx = x + (w - vw) / 2, vy = bottom + l.px(21);
    if (!s.who.empty()) {
        // Only the cursor's strip has a name, so it may stand over its neighbours, from the first strip to the last (6 apart).
        const int pitch = w + l.px(6), left = mix_strip ? x : x - s.track * pitch, all = mix_strip ? w : 8 * pitch - l.px(6);
        const std::string who = fit(*this, l, upper(s.who), all, 12);
        const int ww = text_width(l, who, 12);
        text(c, l, who, std::clamp(x + (w - ww) / 2, left, left + all - ww), bottom + l.px(6), l.label_ink(), 12);
    }
    if (s.cursor) c.fill_rect(vx - l.px(6), vy, vw + l.px(12), vh, tr);
    mark(c, l, s.cursor, vx - l.px(6), vy, vw + l.px(12), vh);
    text(c, l, s.value, vx, vy + (vh - text_h(l, 18)) / 2, s.cursor ? l.ink_on(tr) : s.audible ? ink : l.label_ink(), 18);
    if (!s.note.empty()) text(c, l, s.note, x + (w - text_width(l, s.note, 12)) / 2, vy + l.px(23), l.label_ink(), 12);
}

void LineTheme::button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int track) const {
    const Argb tr = l.track(std::max(0, track));
    if (cursor) c.fill_rect(x, y, w, h, tr);
    else c.stroke_rect(x, y, w, h, l.label_ink());
    mark(c, l, cursor, x, y, w, h);
    const Argb on = cursor ? l.ink_on(tr) : ground_ink(l.pal);
    const bool more = s.size() > 2 && s.compare(s.size() - 2, 2, " >") == 0;   // it opens something: the arrow is drawn
    const std::string name = more ? s.substr(0, s.size() - 2) : s;
    const int tw = text_width(l, name, 12), room = w - (more ? l.px(14) : 0), tx = x + (room - tw) / 2;
    text(c, l, name, tx, y + (h - text_h(l, 12)) / 2, on, 12);
    if (more) chevron(c, '>', tx + tw + l.px(6), y + h / 2 - l.px(5), on);
}

void LineTheme::section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track) const {
    const int tw = text(c, l, s, x, y, l.track_text(std::max(0, track)), 12) + l.px(10);
    c.fill_rect(x + tw, y + l.px(4), std::max(0, w - tw), 1, l.empty_ink());
}

void LineTheme::scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const {
    const int w = text_width(l, s, 12);
    const Argb tr = l.track(l.tint), on = l.ink_on(tr);
    c.fill_rect(x, y + l.px(1), w + l.px(28), l.px(18), tr);
    text(c, l, s, x + l.px(7), y + l.px(4), on, 12);
    chevron(c, dir, x + l.px(7) + w + l.px(5), y + l.px(5), on);
}

void LineTheme::picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const {
    c.fill_rect(x, y, w, h, l.pal.panel);
    if (!title.empty()) text(c, l, title, x + l.px(8), y + l.px(6), l.pal.label, 12);
}

Argb LineTheme::icon_frame(Canvas& c, const DxLook& l, const Rect& r, const std::string&) const {
    c.fill_rect(r.x, r.y, r.w, r.h, l.pal.panel);
    return l.pal.panel;
}

namespace {
float hue_of(Argb c) {
    const float r = float(c >> 16 & 255), g = float(c >> 8 & 255), b = float(c & 255), hi = std::max({r, g, b}), lo = std::min({r, g, b});
    if (hi - lo < 1.f) return 0.f;
    const float h = hi == r ? (g - b) / (hi - lo) : hi == g ? 2.f + (b - r) / (hi - lo) : 4.f + (r - g) / (hi - lo);
    return (h < 0.f ? h * 60.f + 360.f : h * 60.f);
}
Argb mix_rgb(Argb a, Argb b, float t) {
    const auto ch = [&](int sh) { return unsigned(float(a >> sh & 255) * (1.f - t) + float(b >> sh & 255) * t + .5f) & 255; };
    return 0xFF000000u | ch(16) << 16 | ch(8) << 8 | ch(0);
}
}  // namespace

// The drawing's colours become the palette's: near-black lines the ground, each other colour the track colour nearest in
// hue (the text colour for a grey), lifted toward the text colour until it stands out from the ground (contrast 3).
Argb LineTheme::icon_ink(const DxLook& l, Argb drawn, Argb ground) const {
    const int hi = int(std::max({drawn >> 16 & 255, drawn >> 8 & 255, drawn & 255})), lo = int(std::min({drawn >> 16 & 255, drawn >> 8 & 255, drawn & 255}));
    const float f = std::min(1.f, float(hi) / 235.f);
    if (f < .24f) return ground;
    Argb ink = l.pal.text;
    if (float(hi - lo) > .18f * float(hi)) {
        float best = 999.f;
        for (int t = 0; t < 8; ++t) {
            float e = std::fabs(hue_of(l.track(t)) - hue_of(drawn));
            e = std::min(e, 360.f - e);
            if (e < best) best = e, ink = l.track(t);
        }
        for (int i = 0; i < 12 && contrast_ratio(ink, ground) < 3.f; ++i) ink = mix_rgb(ink, l.pal.text, .12f);
    }
    return mix_rgb(ground, ink, f < .9f ? f * f : 1.f);
}

void LineTheme::meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const {
    v = std::clamp(v, 0.f, 1.f);
    c.fill_rect(x, y, w, h, l.pal.panel);
    const Argb ink = track >= 0 ? l.track(track) : l.label_ink();
    if (h > w) { const int n = int(float(h) * v); c.fill_rect(x, y + h - n, w, n, ink); }
    else { const int n = int(float(w) * v); c.fill_rect(x, y, n, h, ink); }
}

void LineTheme::tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int current, int x, int y, int w, bool cursor, int track) const {
    const Argb tr = l.track(std::max(0, track)), ink = ground_ink(l.pal);
    const int more = l.px(16), n = int(names.size()), tight = l.px(12);
    c.fill_rect(x, y + l.px(21), w, 1, l.empty_ink());
    const auto width = [&](int i) { return text_width(l, names[size_t(i)], 12); };
    const auto after = [&](int last) { return last + 1 < n ? width(last + 1) + l.px(32) : 0; };   // the filled tab that names the next one
    const auto names_w = [&](int from, int to) { int sum = 0; for (int i = from; i <= to; ++i) sum += width(i); return sum; };
    const auto need = [&](int from, int to) { return names_w(from, to) + (to - from + 1) * tight + after(to) + (from > 0 ? more : 0); };
    int first = 0, last = n - 1;
    if (need(first, last) > w) {   // the current name, as many before it as fit, then as many after it
        last = std::clamp(current, 0, n - 1);
        while (first < last && need(first, last) > w) ++first;
        while (last + 1 < n && need(first, last + 1) <= w) ++last;
    }
    if (last + 1 < n) next_tab(c, l, names[size_t(last + 1)], x + w, y + l.px(1), track);
    if (first > 0) { chevron(c, '<', x, y + l.px(5), l.label_ink()); x += more; w -= more; }
    const int gap = std::clamp((w - after(last) - names_w(first, last)) / std::max(1, last - first + 1), 0, l.px(26));   // half of it before the first name and after the last
    x += gap / 2;
    for (int i = first; i <= last; ++i) {
        const int tw = width(i);
        if (i == current && cursor) c.fill_rect(x - l.px(6), y, tw + l.px(12), l.px(20), tr);
        mark(c, l, i == current && cursor, x - l.px(6), y, tw + l.px(12), l.px(20));
        text(c, l, names[size_t(i)], x, y + l.px(4), i != current ? l.label_ink() : cursor ? l.ink_on(tr) : ink, 12);
        if (i == current && !cursor) c.fill_rect(x, y + l.px(19), tw, l.px(3), tr);
        x += tw + gap;
    }
}

int LineTheme::next_tab(Canvas& c, const DxLook& l, const std::string& s, int right, int y, int track) const {
    const Argb tr = l.track(std::max(0, track));
    const int w = text_width(l, s, 12) + l.px(24), x = right - w;
    c.fill_rect(x, y, w, l.px(18), tr);
    text(c, l, s, x + l.px(7), y + l.px(4), l.ink_on(tr), 12);
    chevron(c, '>', right - l.px(15), y + l.px(4), l.ink_on(tr));
    return x;
}

void LineTheme::field(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, int h, bool cursor, int track) const {
    const int ty = y + (h - text_h(l, 12)) / 2, pad = l.px(4);
    // A value too long to stand beside its name stands alone.
    const bool named = text_width(l, label, 12) + l.px(12) + text_width(l, upper(value), 12) <= w - pad;
    const int vx = x + (named ? text(c, l, label, x, ty, l.label_ink(), 12) + l.px(12) : 0);
    const std::string v = fit(*this, l, upper(value), x + w - pad - vx, 12);
    const Argb tr = l.track(std::max(0, track));
    if (cursor) c.fill_rect(vx - pad, y + l.px(1), text_width(l, v, 12) + 2 * pad, h - l.px(2), tr);
    mark(c, l, cursor, vx - pad, y + l.px(1), text_width(l, v, 12) + 2 * pad, h - l.px(2));
    text(c, l, v, vx, ty, cursor ? l.ink_on(tr) : ground_ink(l.pal), 12);
}

void LineTheme::macro(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, bool cursor, int track) const {
    const Argb tr = l.track(std::max(0, track));
    const int pad = l.px(4), vy = r.y + l.px(26);
    const auto name = two_lines(*this, l, label, r.w + l.px(16));
    for (size_t i = 0; i < name.size(); ++i) text(c, l, name[i], r.x, r.y + int(i) * l.px(12), l.label_ink(), 12);
    int size = 48;
    if (text_width(l, value, size) > r.w - 2 * pad) size = 18;
    if (text_width(l, value, size) > r.w - 2 * pad) size = 12;
    const auto v = size > 12 ? std::vector<std::string>{upper(value)} : two_lines(*this, l, upper(value), r.w - pad);
    const int step = l.px(15), tall = text_h(l, size) + (int(v.size()) - 1) * step, ty = vy + (l.px(30) - tall) / 2 + (name.size() > 1 ? l.px(3) : 0);
    int wide = 0;
    for (const auto& line : v) wide = std::max(wide, text_width(l, line, size));
    if (cursor) c.fill_rect(r.x - l.px(4), ty - pad, wide + 2 * pad, tall + 2 * pad, tr);
    mark(c, l, cursor, r.x - l.px(4), ty - pad, wide + 2 * pad, tall + 2 * pad);
    for (size_t i = 0; i < v.size(); ++i) text(c, l, v[i], r.x, ty + int(i) * step, cursor ? l.ink_on(tr) : ground_ink(l.pal), size);
    const int ly = std::min(r.y + l.px(72), r.y + r.h - l.px(8)), lw = r.w - l.px(12), at = int(float(lw - l.px(3)) * std::clamp(level, 0.f, 1.f));
    c.fill_rect(r.x, ly, lw, 1, l.empty_ink());
    c.fill_rect(r.x, ly - l.px(1), at, l.px(3), tr);
    c.fill_rect(r.x + at, ly - l.px(6), l.px(3), l.px(13), ground_ink(l.pal));
}

void LineTheme::knob(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, int on, bool cursor, int track) const {
    const Argb tr = l.track(std::max(0, track)), ink = ground_ink(l.pal);
    if (cursor) c.fill_rect(r.x - l.px(4), r.y - l.px(3), r.w + l.px(4), r.h - l.px(4), mix(tr, l.pal.ground, .78f));
    // A long name takes two lines and moves its value down; the columns stand 20 apart.
    const int step = l.px(12);
    const auto name = two_lines(*this, l, label, r.w + l.px(16));
    for (size_t i = 0; i < name.size(); ++i) text(c, l, name[i], r.x, r.y + int(i) * step, cursor ? ink : l.label_ink(), 12);
    // A short value is large with its line beside it; a long one has the line under it.
    const int vy = r.y + l.px(name.size() > 1 ? 27 : 17), pad = l.px(4), side = l.px(on >= 0 || text_width(l, value, 18) <= l.px(50) ? 58 : 72);
    const bool brief = (on >= 0 && text_width(l, value, 12) <= side - l.px(6)) || (value.size() <= 4 && text_width(l, value, 18) <= side - l.px(6));
    const int size = brief && on < 0 ? 18 : 12;
    const auto v = brief ? std::vector<std::string>{upper(value)} : two_lines(*this, l, upper(value), r.w + l.px(12));
    const int ty = vy + (brief ? (l.px(15) - text_h(l, size)) / 2 : 0), tall = text_h(l, size) + (int(v.size()) - 1) * step;
    int wide = 0;
    for (const auto& line : v) wide = std::max(wide, text_width(l, line, size));
    if (cursor) c.fill_rect(r.x - pad, ty - pad, wide + 2 * pad, tall + 2 * pad, tr);
    mark(c, l, cursor, r.x - pad, ty - pad, wide + 2 * pad, tall + 2 * pad);
    for (size_t i = 0; i < v.size(); ++i) text(c, l, v[i], r.x, ty + int(i) * step, cursor ? l.ink_on(tr) : on == 0 ? l.label_ink() : ink, size);
    if (v.size() > 1) return;   // the two lines stand where the level would
    const int lx = r.x + (brief ? side : 0), lw = r.w - (brief ? side + l.px(12) : l.px(12)), ly = vy + (brief ? l.px(7) : l.px(17));
    if (on >= 0) {
        c.fill_rect(lx, ly, l.px(30), 1, l.empty_ink());
        c.fill_rect(lx + (on ? l.px(21) : 0), ly - l.px(4), l.px(9), l.px(9), on ? tr : l.empty_ink());
        return;
    }
    const int at = int(float(lw - l.px(3)) * std::clamp(level, 0.f, 1.f));
    c.fill_rect(lx, ly, lw, 1, l.empty_ink());
    c.fill_rect(lx, ly - l.px(1), at, l.px(3), tr);
    c.fill_rect(lx + at, ly - l.px(6), l.px(3), l.px(13), ink);
}

void LineTheme::plot(Canvas& c, const DxLook& l, const DxPlot& p, const Rect& r, int track) const {
    if (!p.name.empty()) text(c, l, p.name, r.x, r.y, l.label_ink(), 12);
    const int top = r.y + (p.name.empty() ? 0 : l.px(20)), h = r.y + r.h - l.px(3) - top, w = r.w - 1;
    c.fill_rect(r.x, p.middle ? top + h / 2 : top + h, r.w, 1, l.empty_ink());
    const auto px = [&](const std::pair<float, float>& at) { return r.x + int(std::clamp(at.first, 0.f, 1.f) * float(w) + .5f); };
    const auto py = [&](const std::pair<float, float>& at) { return top + h - int(std::clamp(at.second, 0.f, 1.f) * float(h) + .5f); };
    for (size_t i = 1; i < p.line.size(); ++i)
        for (int o = 0; o < l.px(2); ++o) {   // as thick when steep as when flat
            const int x0 = px(p.line[i - 1]), y0 = py(p.line[i - 1]), x1 = px(p.line[i]), y1 = py(p.line[i]);
            const bool steep = std::abs(y1 - y0) > std::abs(x1 - x0);
            c.line(x0 + (steep ? o : 0), y0 - (steep ? 0 : o), x1 + (steep ? o : 0), y1 - (steep ? 0 : o), l.track(track));
        }
    for (const auto& at : p.stops) c.fill_rect(px(at) - l.px(2), py(at) - l.px(3), l.px(5), l.px(5), ground_ink(l.pal));
}

void LineTheme::part_row(Canvas& c, const DxLook& l, const std::vector<DxPart>& parts, int current, const Rect& r, bool cursor) const {
    const int n = std::max(1, int(parts.size())), gap = l.px(10), full = (r.w + gap) / n - gap, each = n < 4 ? std::min(l.px(150), full) : full;
    const int h = l.px(24), y = r.y + r.h - h, thick = l.px(2);
    const auto middle = [&](int i) { return r.x + i * (each + gap) + each / 2; };
    for (int i = 0; i < int(parts.size()); ++i) {
        const DxPart& part = parts[size_t(i)];
        for (int to = 0; to < int(parts.size()); ++to) {   // up from the part, along its own lane, down onto the other
            if (!(part.feeds >> to & 1u)) continue;
            // Neighbours share one height; a longer way passes above them. A part that feeds itself loops on its free side.
            const bool self = to == i, left = self ? (part.feeds & ((1u << i) - 1u)) == 0 && part.feeds >> i > 1u : to < i;
            const int side = left ? -1 : 1, lane = y - l.px(15) - l.px(3) * std::clamp(std::abs(to - i) - 1, 0, 2);
            const int x0 = middle(i) + side * l.px(self ? 4 : 10), x1 = self ? x0 + side * l.px(18) : middle(to) - side * l.px(10);
            c.fill_rect(x0, lane, thick, y - l.px(2) - lane, part.ink);
            c.fill_rect(std::min(x0, x1), lane, std::abs(x1 - x0) + thick, thick, part.ink);
            c.fill_rect(x1, lane, thick, y - l.px(3) - lane, part.ink);
            for (int k = 0; k <= l.px(4); ++k) {   // an open head
                c.fill_rect(x1 - k, y - l.px(4) - k, thick, thick, part.ink);
                c.fill_rect(x1 + k, y - l.px(4) - k, thick, thick, part.ink);
            }
        }
        if (!part.pair.empty() && i + 1 < int(parts.size())) {   // two parts joined: "Mix" or "Ring" between them
            std::string joint = part.pair.substr(part.pair.find(' ') + 1);
            joint[0] = char(std::toupper(static_cast<unsigned char>(joint[0])));
            const int a = middle(i), b = middle(i + 1), wide = text_width(l, joint, 12), from = (a + b - wide) / 2, lane = y - l.px(13), drop = l.px(11);
            text(c, l, joint, from, y - l.px(19), ground_ink(l.pal), 12);
            c.fill_rect(a, lane, thick, drop, part.ink);
            c.fill_rect(a, lane, std::max(0, from - l.px(8) - a), thick, part.ink);
            c.fill_rect(from + wide + l.px(8), lane, std::max(0, b - from - wide - l.px(8)), thick, parts[size_t(i) + 1].ink);
            c.fill_rect(b, lane, thick, drop, parts[size_t(i) + 1].ink);
        }
        const int x = r.x + i * (each + gap);
        std::string name = part.on || each <= l.px(85) ? part.name : part.name + " off";
        if (name.rfind("Op ", 0) == 0) name.erase(2, 1);   // OP1
        const bool chosen = i == current;
        if (chosen) c.fill_rect(x, y, each, h, part.ink);
        else for (int o = 0; o < thick; ++o) c.stroke_rect(x + o, y + o, each - 2 * o, h - 2 * o, part.ink);
        if (chosen && cursor) c.stroke_rect(x - l.px(3), y - l.px(3), each + l.px(6), h + l.px(6), ground_ink(l.pal));
        mark(c, l, chosen && cursor, x - l.px(3), y - l.px(3), each + l.px(6), h + l.px(6));
        text(c, l, name, x + (each - text_width(l, name, 12)) / 2, y + (h - text_h(l, 12)) / 2,
             chosen ? l.ink_on(part.ink) : part.on ? ground_ink(l.pal) : l.label_ink(), 12);
    }
}

void LineTheme::dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const {
    c.fill_rect(r.x, r.y, r.w, r.h, l.pal.panel);
    c.stroke_rect(r.x, r.y, r.w, r.h, l.pal.empty);
    text(c, l, title, r.x + l.px(16), r.y + l.px(12), l.pal.text, 18);
}

void LineTheme::key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const {
    text(c, l, hints, x, y, l.label_ink(), 12);
}

void LineTheme::blocks(Canvas& c, const DxLook& l, const std::vector<DxBlock>& b, const Rect& r, int track) const {
    for (const DxBlock& k : b) {
        const int x0 = r.x + int(std::clamp(k.x, 0.f, 1.f) * float(r.w)), x1 = r.x + int(std::clamp(k.x + k.w, 0.f, 1.f) * float(r.w));
        const int y0 = r.y + int(std::clamp(k.y, 0.f, 1.f) * float(r.h)), y1 = r.y + int(std::clamp(k.y + k.h, 0.f, 1.f) * float(r.h));
        c.fill_rect(x0, y0, std::max(1, x1 - x0), std::max(1, y1 - y0),
                    k.tone == BlockTone::QUIET ? l.empty_ink() : k.tone == BlockTone::LIT ? ground_ink(l.pal) : l.track(std::max(0, track)));
    }
}

void LineTheme::keyboard(Canvas& c, const DxLook& l, const std::vector<DxPianoKey>& keys, const Rect& r, int track) const {
    static constexpr int WHITE_OF[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6}, WHITES_BEFORE[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    const int n = int(keys.size()), last = n - 1;
    if (n <= 0) return;
    const int whites = last / 12 * 7 + WHITES_BEFORE[last % 12] + (WHITE_OF[last % 12] >= 0 ? 1 : 0);
    const Argb tr = l.track(std::max(0, track)), ink = ground_ink(l.pal), off = mix(l.pal.ground, ink, .22f);
    const auto edge = [&](int i) { return r.x + i * r.w / whites; };
    const int bw = std::max(l.px(5), r.w / whites * 6 / 10), bh = r.h * 6 / 10;
    for (const bool black : {false, true}) for (int i = 0; i < n; ++i) {
        if ((WHITE_OF[i % 12] < 0) != black) continue;
        const DxPianoKey& k = keys[size_t(i)];
        const int at = i / 12 * 7 + WHITES_BEFORE[i % 12];
        const int x = black ? edge(at) - bw / 2 : edge(at) + 1, w = black ? bw : edge(at + 1) - edge(at) - l.px(2), h = black ? bh : r.h;
        const Argb fill = k.lit ? ink : k.on ? tr : black ? l.pal.ground : off, mark = k.lit || k.on ? l.ink_on(fill) : l.label_ink();
        if (black) c.fill_rect(x - l.px(1), r.y, w + l.px(2), h + l.px(1), l.pal.ground);
        c.fill_rect(x, r.y, w, h, fill);
        if (black && !k.on && !k.lit) c.stroke_rect(x, r.y, w, h, l.empty_ink());
        const int dot = std::min(l.px(4), w - 2);
        if (k.root) c.fill_rect(x + l.px(2), r.y + h - l.px(6), w - l.px(4), l.px(3), mark);          // a bar: the root
        else if (k.dot) c.fill_rect(x + (w - dot) / 2, r.y + h - l.px(4) - dot, dot, dot, mark);       // a dot: in the scale
        if (k.cursor) for (int o = 0; o < l.px(2); ++o) c.stroke_rect(x - l.px(1) - o, r.y - l.px(1) - o, w + 2 * (l.px(1) + o), h + 2 * (l.px(1) + o), ink);
    }
}

}  // namespace pt::ui
