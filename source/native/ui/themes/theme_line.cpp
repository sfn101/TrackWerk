#include "ui/themes/theme_line.h"

#include <algorithm>

#include "ui/helpers.h"

namespace pt::ui {

namespace {
constexpr int MARGIN = 24;
Argb mix(Argb a, Argb b, float t) {
    const auto ch = [&](int sh) { return unsigned(float(a >> sh & 0xFF) * (1.f - t) + float(b >> sh & 0xFF) * t + .5f) & 0xFF; };
    return 0xFF000000u | ch(16) << 16 | ch(8) << 8 | ch(0);
}
int label_h(int size) { return size >= 26 ? 28 : size >= 15 ? 21 : 14; }
const char* kNav = "SCPIM";
}  // namespace

int LineTheme::text(Canvas& c, const DxLook&, const std::string& s, int x, int y, Argb ink, int size) const {
    c.draw_label(s, x, y, ink, size);
    return Canvas::label_width(s, size);
}

Rect LineTheme::frame_full(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo&) const {
    c.fill_rect(0, 0, DESIGN_W, DESIGN_H, l.pal.ground);
    const int x = l.px(MARGIN);
    const int w = text(c, l, title, x, l.px(12), ground_ink(l.pal), 26);
    if (titleTrack >= 0) {
        const std::string n = std::to_string(titleTrack + 1);
        const int nx = x + w + l.px(14);
        text(c, l, n, nx, l.px(18), l.track_text(titleTrack), 18);
        c.fill_rect(nx, l.px(18) + 22, Canvas::label_width(n, 18), 3, l.track(titleTrack));
    }
    return {x, l.px(54), DESIGN_W - 2 * x, DESIGN_H - l.px(54) - l.px(MARGIN)};
}

Rect LineTheme::frame(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const {
    Rect r = frame_full(c, l, title, titleTrack, side);
    const int sw = sidebar_width(l), gap = l.px(24);
    const int sx = l.sideLeft ? l.px(MARGIN) : DESIGN_W - l.px(MARGIN) - sw;
    r.x = l.sideLeft ? sx + sw + gap : l.px(MARGIN);
    r.w = DESIGN_W - 2 * l.px(MARGIN) - sw - gap;
    r.h = l.px(448 - 54 - 8);   // down to the nav letters' line

    // Tempo and play state.
    text(c, l, std::to_string(side.tempo), sx, l.px(54), ground_ink(l.pal), 18);
    text(c, l, side.playing ? "PLAY" : "BPM", sx, l.px(77), side.playing ? l.track_text(std::max(0, side.currentTrack)) : l.label_ink(), 12);
    // The tracks: number, and the note it plays. Silent ones are dim, never gone.
    const int rowH = l.px(22);
    for (int t = 0; t < side.tracks; ++t) {
        const int y = l.px(104) + t * rowH;
        const bool on = !side.note[t].empty();
        const bool cur = t == side.currentTrack;
        text(c, l, std::to_string(t + 1), sx, y, cur ? l.track_text(t) : l.label_ink(), 18);
        if (on) text(c, l, side.note[t], sx + l.px(26), y, l.track_text(t), 18);
        else c.fill_rect(sx + l.px(26), y + 11, l.px(14), 2, l.empty_ink());
        if (cur) c.fill_rect(sx - l.px(8), y + 2, 3, 17, l.track(t));
    }
    // Page letters: S C P I M, the lit one underlined in the current track's colour.
    const int ny = l.px(440), pitch = l.px(17);
    for (int i = 0; i < 5; ++i) {
        const bool lit = i == side.screen;
        const std::string n(1, kNav[i]);
        text(c, l, n, sx + i * pitch, ny, lit ? ground_ink(l.pal) : l.label_ink(), 12);
        if (lit) c.fill_rect(sx + i * pitch, ny + 16, 9, 3, l.track(std::max(0, side.currentTrack)));
    }
    return r;
}

void LineTheme::column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int track, bool current) const {
    const Argb ink = track >= 0 ? l.track_text(track) : (current ? ground_ink(l.pal) : l.label_ink());
    const int w = text(c, l, s, x, y, ink, 12);
    if (current) c.fill_rect(x, y + 16, std::max(w, 9), 3, track >= 0 ? l.track(track) : ground_ink(l.pal));
}

void LineTheme::cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track) const {
    const int ty = y + (h - label_h(18)) / 2;
    Argb ink = ground_ink(l.pal);
    const Argb tr = track >= 0 ? l.track(track) : l.label_ink();
    switch (st) {
        case CellState::CURSOR: c.fill_rect(x, y, w, h, tr); ink = l.ink_on(tr); break;
        case CellState::SELECTED: c.fill_rect(x, y, w, h, mix(l.pal.ground, tr, .35f)); break;
        case CellState::PLAYING: ink = track >= 0 ? l.track_text(track) : ground_ink(l.pal); break;
        case CellState::EMPTY: case CellState::DIM: ink = l.empty_ink(); break;
        default: break;
    }
    c.draw_label(Canvas::clip_label(s, w - l.px(8), 18), x + l.px(4), ty, ink, 18);
}

void LineTheme::row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, bool beat, bool cursorRow) const {
    text(c, l, s, x, y + 4, cursorRow ? ground_ink(l.pal) : beat ? l.label_ink() : l.empty_ink(), 12);
}

void LineTheme::value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float f, int track) const {
    f = std::clamp(f, 0.f, 1.f);
    c.fill_rect(x, y, w, 3, l.empty_ink());
    const int n = int(float(w) * f);
    if (n > 0) c.fill_rect(x, y, n, 3, track >= 0 ? l.track(track) : l.label_ink());
}

void LineTheme::control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w,
                        float bar, bool cursor, int track) const {
    text(c, l, label, x, y, cursor ? ground_ink(l.pal) : l.label_ink(), 18);
    const int vw = Canvas::label_width(value, 18) + l.px(8);
    const int vx = x + w - vw;
    if (cursor) c.fill_rect(vx, y - 1, vw, 23, track >= 0 ? l.track(track) : l.label_ink());
    text(c, l, value, vx + l.px(4), y, cursor ? l.ink_on(track >= 0 ? l.track(track) : l.label_ink()) : ground_ink(l.pal), 18);
    if (bar >= 0.f) value_bar(c, l, x, y + 26, w, bar, track);
}

void LineTheme::section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w) const {
    const int tw = text(c, l, s, x, y, l.label_ink(), 12);
    c.fill_rect(x + tw + l.px(8), y + 7, std::max(0, w - tw - l.px(8)), 1, l.empty_ink());
}

void LineTheme::scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const {
    const std::string t = s + " " + std::string(1, dir);
    const int w = Canvas::label_width(t, 12) + l.px(16);
    c.fill_rect(x, y, w, 20, l.pal.panel);
    c.stroke_rect(x, y, w, 20, l.pal.label);
    text(c, l, t, x + l.px(8), y + 3, l.pal.text, 12);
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
