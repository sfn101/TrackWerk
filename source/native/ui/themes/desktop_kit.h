#pragma once

// DESKTOP's drawing tools, ported from the approved drawings (specs/themes/sketch/): bevelled panels, windows,
// round knobs, faders, tabs. `Desk` draws on one canvas in one look; the pages are in theme_desktop_pages.cpp.

#include <string>
#include <vector>

#include "ui/look_dx.h"
#include "ui/theme_dx.h"

namespace pt::ui {

struct Desk {
    Canvas& c;
    const DxLook& l;
    int W;
    Argb bg, ink, soft, dim, desk;   // window, text, labels, empty, the desk behind the windows

    Desk(Canvas& canvas, const DxLook& look);

    static constexpr Argb INK = 0xFF1B1A1C;
    static Argb mix(Argb a, Argb b, float f);
    static Argb sh(Argb k, float f) { return f > 0 ? mix(k, 0xFFFFFFFF, f) : mix(k, 0xFF000000, -f); }
    Argb on(Argb fill, Argb wanted) const;   // `wanted`, or the dark or light ink where that does not read
    Argb marked(int track) const;            // a selected cell's fill: nearer the window where no ink reads on the usual mix
    Argb tk(int track) const { return track < 0 ? soft : l.track(track); }
    Argb well() const { return sh(desk, -.5f); }       // the dark glass of plots, waves and meters
    Argb pale() const { return mix(0xFFF3EBDC, desk, .06f); }   // what is written on that glass
    Argb field_fill() const { return contrast_ratio(0xFFFFFFFFu, bg) > 4.5f ? sh(bg, -.3f) : sh(bg, .25f); }   // white would swallow the light letters of a dark window

    // Shapes
    void r(int x, int y, int w, int h, Argb k) const { if (w > 0 && h > 0) c.fill_rect(x, y, w, h, k); }
    void vg(int x, int y, int w, int h, Argb a, Argb b) const;
    void bev(int x, int y, int w, int h, Argb f, bool in = false) const;   // ink and pressed in: the cursor, which glides
    void play_chip(int x, int y, int w, int h, bool glides) const;            // behind the number of the row that plays
    void outline(int x, int y, int w, int h, Argb line, Argb in) const { r(x, y, w, h, line); r(x + 1, y + 1, w - 2, h - 2, in); }
    void px(int x, int y, float a, Argb k) const;
    void disc(float x, float y, float radius, Argb k) const;
    void stroke(const std::vector<std::pair<float, float>>& pts, float w, Argb k) const;
    void tri(int x, int y, Argb k) const { for (int j = 0; j < 9; ++j) r(x + j, y + j / 2, 1, 9 - j / 2 * 2, k); }
    void chev(int x, int y, bool right, Argb k) const;
    void chev_down(int x, int y, Argb k) const { for (int j = 0; j < 5; ++j) for (int e = -1; e < 2; e += 2) r(x + e * (4 - j), y + j, 2, 2, k); }
    void hatch(int x, int y, int w, int h, Argb k) const;
    void star(int cx, int cy, float size, Argb k) const;
    void desktop() const;                              // the desk and its dots
    void window(int x, int y, int w, int h, const std::string& title, Argb k, bool active = true) const;

    // Text. y = the top of the letters' box, as the drawings count it.
    static int lw(const std::string& s, int size = 12) { return Canvas::label_width(s, size); }
    static int vw(const std::string& s) { return !s.empty() && s.back() == '%' ? lw(s, 18) : 12 * Canvas::glyph_count(s); }   // a % is wider than one place
    void t(const std::string& s, int x, int y, Argb k, int size = 12) const;
    void tc(const std::string& s, int x, int w, int y, Argb k, int size = 12) const { t(s, x + (w - lw(s, size)) / 2, y, k, size); }
    void tr(const std::string& s, int right, int y, Argb k, int size = 12) const { t(s, right - lw(s, size), y, k, size); }
    void m(const std::string& s, int x, int y, Argb k) const;   // 18 px, one width for every character
    void v(const std::string& s, int x, int y, int h, Argb k) const;
    std::string fit(const std::string& s, int w, int size = 12) const;   // cut with ".."
    static std::string nice(const std::string& s);              // "PULSE WIDTH" to "Pulse width"; FX1, EQ, BPM stay

    // Controls
    enum Kind { FIELD = 1, BUTTON = 2, OPENS = 3 };
    void cell(int x, int y, int w, int h, const std::string& label, const std::string& value, float bar, bool cursor,
              Kind kind, int track) const;
    void tabs(int y, const std::vector<std::string>& names, int current, int x0, int x1, int track, bool cursor = false) const;
    void head(int x, int y, const std::string& s, int x1) const;
    void tab_right(int right, int y, const std::string& s, int track) const;   // opens the next page
    int  tab_right_w(const std::string& s) const { return lw(s) + 24; }
    void tab_down(int x, int y, int w, const std::string& s, int track) const;
    void knob(int x, int y, int w, int h, const std::string& name, const std::string& value, float f, bool cursor, bool big, int track) const;
    void toggle(int x, int y, int w, int h, const std::string& name, bool on, bool cursor, int track) const;
    void plot(int x, int y, int w, int h, const DxPlot& p, int track) const;
    void level(int x, int y, int w, float f, int track) const;

    // The frames: the taskbar at the left (or right), or along the top of a full-width screen.
    int  bar_x() const { return l.sideLeft ? 0 : W - 112; }
    int  win_x() const { return l.sideLeft ? 118 : 6; }       // the windows' left edge beside the taskbar
    int  win_r() const { return l.sideLeft ? W - 8 : W - 120; }
    void map(const SidebarInfo& side, const Rect& r) const;   // the screen map: a raised key where you are
    void side_bar(const SidebarInfo& side) const;
    void top_bar(const SidebarInfo& side, const std::string& hints) const;
};

const ThemeParts& theme_desktop();
// The pages the drawings lay out themselves; false = this screen uses the shared layout.
bool desktop_page(Canvas& c, const DxLook& l, const AppState& s, DxPage which);
void desktop_studio_arrange(StudioLayout& at, bool advanced);
void desktop_studio_frame(const Desk& k, const std::string& title, int track, const SidebarInfo& side, const StudioLayout& at, bool advanced);

}  // namespace pt::ui
