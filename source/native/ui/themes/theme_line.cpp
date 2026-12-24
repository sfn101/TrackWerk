#include "ui/themes/theme_line.h"

#include <algorithm>
#include <cstdlib>

#include "ui/helpers.h"

namespace pt::ui {

namespace {
constexpr int MARGIN = 24;
Argb mix(Argb a, Argb b, float t) {
    const auto ch = [&](int sh) { return unsigned(float(a >> sh & 0xFF) * (1.f - t) + float(b >> sh & 0xFF) * t + .5f) & 0xFF; };
    return 0xFF000000u | ch(16) << 16 | ch(8) << 8 | ch(0);
}
const char* kNav = "SCPIM";

// LINE writes in wide pixel letters of one width (CLEAR MONO); a palette with a smooth font of its own keeps that one.
constexpr int LINE_FONT = 7;
bool smooth(const DxLook& l) { return l.pal.font > 16; }
int  scale_of(const DxLook& l, int size) { return l.size * (size >= 40 ? 6 : size >= 15 ? 3 : 2); }
int  text_h(const DxLook& l, int size) { return 5 * scale_of(l, size); }
std::string upper(std::string s) {
    for (char& ch : s) if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 32);
    return s;
}
// The longest start of `s` that fits `w`.
std::string fit(const LineTheme& p, const DxLook& l, std::string s, int w, int size) {
    while (!s.empty() && p.text_width(l, s, size) > w) s.pop_back();
    return s;
}
void chevron(Canvas& c, char dir, int x, int y, Argb ink) {   // 9 x 9, open
    for (int o = 0; o < 2; ++o) {
        if (dir == '>') { c.line(x + 2 + o, y, x + 6 + o, y + 4, ink); c.line(x + 6 + o, y + 4, x + 2 + o, y + 8, ink); }
        if (dir == '<') { c.line(x + 6 + o, y, x + 2 + o, y + 4, ink); c.line(x + 2 + o, y + 4, x + 6 + o, y + 8, ink); }
        if (dir == 'v') { c.line(x, y + 2 + o, x + 4, y + 6 + o, ink); c.line(x + 4, y + 6 + o, x + 8, y + 2 + o, ink); }
        if (dir == '^') { c.line(x, y + 6 + o, x + 4, y + 2 + o, ink); c.line(x + 4, y + 2 + o, x + 8, y + 6 + o, ink); }
    }
}
}  // namespace

int LineTheme::text_width(const DxLook& l, const std::string& s, int size) const {
    if (smooth(l)) return Canvas::label_width(size < 15 ? upper(s) : s, size >= 40 ? 26 : size >= 15 ? 18 : 12);
    return Canvas::text_width(s, 2 * l.size, scale_of(l, size));
}

int LineTheme::text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size) const {
    const std::string t = size < 15 ? upper(s) : s;
    if (smooth(l)) c.draw_label(t, x, y - (size < 15 ? 2 : 3), ink, size >= 40 ? 26 : size >= 15 ? 18 : 12);
    else c.draw_text(t, x, y, ink, 2 * l.size, scale_of(l, size));
    return text_width(l, s, size);
}

void LineTheme::title_line(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const std::string& subtitle,
                           int x, int right) const {
    if (l.pal.font == FONT_DEFAULT) c.set_font_style(LINE_FONT);
    c.fill_rect(0, 0, DESIGN_W, DESIGN_H, l.pal.ground);
    const int y = l.px(20);
    x += text(c, l, title, x, y, ground_ink(l.pal), 26) + l.px(18);
    if (titleTrack >= 0) x += text(c, l, "T" + std::to_string(titleTrack + 1), x, y, l.track_text(titleTrack), 26) + l.px(18);
    if (!subtitle.empty()) text(c, l, fit(*this, l, upper(subtitle), right - x, 12), x, y + l.px(3), l.label_ink(), 12);
}

Rect LineTheme::frame_full(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const {
    const int x = l.px(MARGIN), right = DESIGN_W - x;
    const std::string bpm = std::to_string(side.tempo);
    const int bx = right - text_width(l, "BPM", 12), tx = bx - l.px(8) - text_width(l, bpm, 18);
    title_line(c, l, title, titleTrack, side.subtitle, x, tx - l.px(110));
    text(c, l, "BPM", bx, l.px(25), l.label_ink(), 12);
    text(c, l, bpm, tx, l.px(20), ground_ink(l.pal), 18);
    if (side.playing)
        for (int i = 0; i < l.px(7); ++i)
            c.fill_rect(tx - l.px(16) + i, l.px(20) + i, 1, l.px(14) - 2 * i, side.currentTrack >= 0 ? l.track(side.currentTrack) : ground_ink(l.pal));
    return {x, l.px(54), right - x, l.px(462 - 54)};
}

Rect LineTheme::frame(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const {
    const int sw = sidebar_width(l);
    const int nx = l.sideLeft ? l.px(6) : DESIGN_W - l.px(11) - sw;     // the page letters
    const int tx = l.sideLeft ? nx : nx + l.px(28);                      // tempo and tracks
    Rect r{l.sideLeft ? nx + sw + l.px(13) : l.px(MARGIN), l.px(54), DESIGN_W - sw - l.px(43), l.px(462 - 54)};
    title_line(c, l, title, titleTrack, side.subtitle, r.x, r.x + r.w);

    text(c, l, std::to_string(side.tempo), tx, l.px(20), ground_ink(l.pal), 18);
    text(c, l, "BPM", tx, l.px(42), l.label_ink(), 12);
    // The tracks: number, and the note it plays. A muted one has a dim number, a silent one dashes.
    for (int t = 0; t < side.tracks; ++t) {
        const int y = l.px(78) + t * l.px(21), noteX = tx + l.px(32);
        text(c, l, std::to_string(t + 1), tx, y, side.audible[t] ? l.track_text(t) : l.empty_ink(), 12);
        if (side.note[t].empty()) text(c, l, "---", noteX, y, l.empty_ink(), 12);
        else text(c, l, side.note[t], noteX, y, ground_ink(l.pal), 12);
    }
    for (int i = 0; i < 5; ++i) {
        const bool lit = i == side.screen;
        const int x = nx + i * l.px(20);
        text(c, l, std::string(1, kNav[i]), x, l.px(432), lit ? ground_ink(l.pal) : l.empty_ink(), 18);
        if (lit) c.fill_rect(x, l.px(451), l.px(15), l.px(3), l.track(std::max(0, side.currentTrack)));
    }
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
        case CellState::CURSOR: c.fill_rect(x, y - 1, w, h + 2, tr); ink = l.ink_on(tr); break;
        case CellState::SELECTED: c.fill_rect(x, y - 1, w, h + 2, mix(l.pal.ground, tr, .35f)); break;
        case CellState::PLAYING: c.fill_rect(x, y + h - l.px(2), w, l.px(3), ink); break;
        case CellState::EMPTY: case CellState::DIM: ink = l.empty_ink(); break;
        case CellState::SOFT: ink = l.label_ink(); break;
        default: break;
    }
    text(c, l, s, x + (w - text_width(l, s, 18)) / 2, y + (h - text_h(l, 18)) / 2, ink, 18);
}

void LineTheme::effect(Canvas& c, const DxLook& l, const std::string& name, const std::string& value, int x, int y, int w, int h,
                       CellState ns, CellState vs, int track) const {
    const Argb tr = l.track(std::max(0, track)), sel = mix(l.pal.ground, tr, .35f);
    const int vw = text_width(l, "00", 18), vx = x + l.px(40), pad = l.px(4);
    const auto block = [&](CellState st, int bx, int bw) {
        if (st == CellState::CURSOR || st == CellState::SELECTED) c.fill_rect(bx, y - 1, bw, h + 2, st == CellState::CURSOR ? tr : sel);
    };
    block(ns, x - pad, l.px(42));
    block(vs, vx - l.px(2), std::min(vw + pad, x + w - vx + l.px(2)));
    const bool none = ns == CellState::EMPTY || vs == CellState::EMPTY;
    text(c, l, name, x, y + (h - text_h(l, 12)) / 2, ns == CellState::CURSOR ? l.ink_on(tr) : ns == CellState::SELECTED ? ground_ink(l.pal)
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
    c.fill_rect(x - l.px(12), y, 1, h, l.empty_ink());
    text(c, l, title, x, l.px(22), ground_ink(l.pal), 12);
    text(c, l, "VIEW", x + w - text_width(l, "VIEW", 12), l.px(22), l.label_ink(), 12);
}

void LineTheme::row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool cursorRow,
                          bool playing, bool quiet) const {
    const int h = l.px(19), tx = x + (w - text_width(l, s, 18)) / 2, ty = y + (h - text_h(l, 18)) / 2;
    if (playing) c.fill_rect(x, y - 1, w, h + 2, ground_ink(l.pal));
    text(c, l, s, tx, ty, playing ? l.pal.ground : cursorRow ? ground_ink(l.pal)
         : beat ? (quiet ? l.label_ink() : ground_ink(l.pal)) : quiet ? l.empty_ink() : l.label_ink(), 18);
}

void LineTheme::value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float f, int track) const {
    f = std::clamp(f, 0.f, 1.f);
    c.fill_rect(x, y, w, 3, l.empty_ink());
    const int n = int(float(w) * f);
    if (n > 0) c.fill_rect(x, y, n, 3, track >= 0 ? l.track(track) : l.label_ink());
}

void LineTheme::control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w,
                        float bar, bool cursor, int track) const {
    // Numbers and short words are large, long words small: they would run into the label.
    const int h = l.px(25), tr = std::max(0, track), pad = l.px(4);
    const int lw = text(c, l, label, x, y + (h - text_h(l, 12)) / 2, cursor ? ground_ink(l.pal) : l.label_ink(), 12);
    if (bar >= 0.f) value_bar(c, l, x, y + h - 1, w - l.px(46), bar, track);
    if (value.empty()) return;
    const int room = w - (lw ? lw + l.px(8) : 0);
    const int size = value.size() <= 4 && text_width(l, value, 18) <= room ? 18 : 12;
    const std::string v = fit(*this, l, value, room, size);
    const int vw = text_width(l, v, size), vx = x + w - vw;
    if (cursor) c.fill_rect(vx - pad, y + l.px(1), vw + 2 * pad, h - l.px(3), l.track(tr));
    text(c, l, v, vx, y + (h - text_h(l, size)) / 2, cursor ? l.ink_on(l.track(tr)) : ground_ink(l.pal), size);
}

void LineTheme::channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const {
    const bool mix_strip = s.track < 0;
    const Argb tr = mix_strip ? l.label_ink() : l.track(s.track), ink = ground_ink(l.pal), quiet = l.empty_ink();
    const int size = mix_strip ? 12 : 18, vh = l.px(19);
    text(c, l, s.name, x + (w - text_width(l, s.name, size)) / 2, y + (mix_strip ? l.px(3) : 0), mix_strip ? ink : l.track_text(s.track), size);
    c.fill_rect(x, y + l.px(18), w, mix_strip ? 1 : l.px(3), tr);
    const int top = y + l.px(26), bottom = y + h - l.px(40), run = bottom - top, cx = x + w / 2 - l.px(9);
    const int at = top + run - int(float(run) * s.fader);
    c.fill_rect(cx, top, 1, run, quiet);
    c.fill_rect(cx - l.px(1), at, l.px(3), bottom - at, s.audible ? tr : quiet);
    c.fill_rect(cx - l.px(8), at - l.px(1), l.px(17), l.px(3), s.audible ? ink : l.label_ink());
    for (int k = 0; k < 2; ++k) {
        const int n = int(float(run) * std::clamp(s.level[k], 0.f, 1.f));
        c.fill_rect(cx + l.px(13 + 6 * k), bottom - n, l.px(4), n, mix(tr, l.pal.ground, .25f));
    }
    const int vw = text_width(l, s.value, 18), vx = x + (w - vw) / 2, vy = bottom + l.px(6);
    if (s.cursor) c.fill_rect(vx - l.px(4), vy, vw + l.px(8), vh, tr);
    text(c, l, s.value, vx, vy + (vh - text_h(l, 18)) / 2, s.cursor ? l.ink_on(tr) : s.audible ? ink : l.label_ink(), 18);
    if (!s.note.empty()) text(c, l, s.note, x + (w - text_width(l, s.note, 12)) / 2, vy + l.px(23), l.label_ink(), 12);
}

void LineTheme::button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int track) const {
    const Argb tr = l.track(std::max(0, track));
    if (cursor) c.fill_rect(x, y, w, h, tr);
    else c.stroke_rect(x, y, w, h, l.label_ink());
    text(c, l, s, x + (w - text_width(l, s, 12)) / 2, y + (h - text_h(l, 12)) / 2, cursor ? l.ink_on(tr) : ground_ink(l.pal), 12);
}

void LineTheme::section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track) const {
    const int tw = text(c, l, s, x, y, l.track_text(std::max(0, track)), 12) + l.px(10);
    c.fill_rect(x + tw, y + l.px(5), std::max(0, w - tw), 1, l.empty_ink());
}

void LineTheme::scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const {
    const int w = text_width(l, s, 12), h = l.px(20);
    c.fill_rect(x, y, w + l.px(28), h, l.pal.panel);
    text(c, l, s, x + l.px(7), y + l.px(5), l.pal.text, 12);
    chevron(c, dir, x + l.px(7) + w + l.px(6), y + l.px(5), l.pal.text);
}

void LineTheme::picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const {
    c.fill_rect(x, y, w, h, l.pal.panel);
    if (!title.empty()) text(c, l, title, x + l.px(8), y + l.px(6), l.pal.label, 12);
}

void LineTheme::meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const {
    v = std::clamp(v, 0.f, 1.f);
    c.fill_rect(x, y, w, h, l.pal.panel);
    const Argb ink = track >= 0 ? l.track(track) : l.label_ink();
    if (h > w) { const int n = int(float(h) * v); c.fill_rect(x, y + h - n, w, n, ink); }
    else { const int n = int(float(w) * v); c.fill_rect(x, y, n, h, ink); }
}

void LineTheme::dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const {
    c.fill_rect(r.x, r.y, r.w, r.h, l.pal.panel);
    c.stroke_rect(r.x, r.y, r.w, r.h, l.pal.empty);
    text(c, l, title, r.x + l.px(16), r.y + l.px(12), l.pal.text, 18);
}

void LineTheme::key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const {
    text(c, l, hints, x, y, l.label_ink(), 12);
}

}  // namespace pt::ui
