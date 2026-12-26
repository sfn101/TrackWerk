#pragma once

// POCKET, the groovebox (specs/themes.md): a screen lit in the current track's colour, everything on it in
// one dark ink, the value under the cursor large at the top, sixteen step lamps under it. The look's `pal`
// holds the screen's inks (light); body_look gives those of the dark case round it.
// theme_pocket.cpp: the pieces; theme_pocket_pages.cpp: SONG, CHAIN, PHRASE, INSTRUMENT, MIXER, SOUNDS, SYNTHS and the Studio.

#include <cmath>

#include "ui/themes/theme_line.h"

namespace pt::ui {

// Drawing on POCKET: texts, rounded blocks, round lamps. Coordinates are the screen's own.
struct PocketPen {
    Canvas& c;
    const DxLook& look;
    Argb bg, ink, soft, dim, pan;
    int font;

    PocketPen(Canvas& canvas, const DxLook& l)
        : c(canvas), look(l), bg(l.pal.ground), ink(l.pal.text), soft(l.pal.label), dim(l.pal.empty), pan(l.pal.panel), font(l.pal.font) {}

    static Argb mix(Argb a, Argb b, float f);
    // The screen with some ink in it, less where the two are close (CORAL), so text on it still reads.
    Argb tint(float f) const { return mix(bg, ink, contrast_ratio(bg, ink) < 5.5f ? f * .4f : f); }
    void r(int x, int y, int w, int h, Argb k) const { if (w > 0 && h > 0) c.fill_rect(x, y, w, h, k); }
    // Texts: smooth (12 or 18), one character each 12 px (v, a value), or big blocks (g).
    void l(const std::string& s, int x, int y, Argb k, int size = 12) const;
    void lc(const std::string& s, int x, int w, int y, Argb k, int size = 12) const { l(s, x + (w - lw(s, size)) / 2, y, k, size); }
    void lr(const std::string& s, int right, int y, Argb k, int size = 12) const { l(s, right - lw(s, size), y, k, size); }
    static int lw(const std::string& s, int size = 12) { return Canvas::label_width(s, size); }
    std::string fit(const std::string& s, int w, int size = 12) const;
    void m(const std::string& s, int x, int y, Argb k) const;
    void v(const std::string& s, int x, int y, int h, Argb k) const { m(s, x, y + (h - 18) / 2, k); }
    static int vw(const std::string& s) { return 12 * Canvas::glyph_count(s); }
    void g(const std::string& s, int x, int y, Argb k, int scale) const;

    void rr(int x, int y, int w, int h, int q, Argb k) const;                    // a rounded block
    void ol(int x, int y, int w, int h, int q, Argb edge, Argb in) const;        // the same, with an edge
    void disc(int x, int y, int radius, Argb k) const;
    void px(int x, int y, double a, Argb k) const;                               // one pixel, covered by `a`
    void track(const std::vector<std::pair<double, double>>& points, double w, Argb k) const;
    void chev(int x, int y, bool right, Argb k) const;                           // an open chevron, 6 x 10
    void down(int x, int y, char dir, Argb k) const;                             // up or down, 10 x 6
    void playing(int x, int y, int w, int h, bool lead) const;                   // the playing row's number block
    void none(int x, int w, int y, int h) const { r(x + w / 2 - 4, y + h / 2 - 1, 8, 2, dim); }
    void cursor(int x, int y, int w, int h, int q) const { rr(x, y, w, h, q, ink); c.mark_focus(x, y, w, h); }
    // A setting: label, value, and a row of segments for `level` (< 0: none).
    void cell(int x, int y, int w, int h, const std::string& label, const std::string& value, float level, bool cur, bool word) const;
    void button(int x, int y, int w, int h, const std::string& s, bool cur) const;
    void head(const std::string& s, int x, int y, int right) const;
};

class PocketTheme : public LineTheme {
public:
    const char* name() const override { return "POCKET"; }
    bool default_side_left() const override { return false; }
    void   light(DxLook& l, int track) const override;
    DxLook body_look(const DxLook& l) const override;
    Rect   status_rect(const DxLook& l) const override;
    bool   page(Canvas& c, const DxLook& l, const AppState& s, DxPage which) const override;
    bool   own_parts() const override { return true; }
    bool   cursor_trail(Canvas& c, const DxLook& l, int x, int y, int w, int h, float fade) const override;
    Rect   backdrop(Canvas& c, const DxLook& l) const override;
    void   box(Canvas& c, const DxLook& l, int x, int y, int w, int h, Argb fill) const override;
    SamplerBox sampler_box(const Rect&, int) const override { return {18, DESIGN_W - 36, 100, 125, 145, 122, 276, 293, 21}; }
    Argb   cursor_fill(const DxLook& l, int) const override { return l.pal.text; }
    int    wave_bars() const override { return 7; }
    void   studio_arrange(StudioLayout& at, bool advanced) const override;
    int    sidebar_width(const DxLook&) const override { return 104; }
    void   page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const override;

    Rect frame(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const override;
    Rect frame_full(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const override;
    int  text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size) const override;
    int  text_width(const DxLook& l, const std::string& s, int size) const override;
    void column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track, bool current) const override;
    void effect(Canvas& c, const DxLook& l, const std::string& name, const std::string& value, int x, int y, int w, int h,
                CellState nameState, CellState valueState, int track) const override;
    void signed_bar(Canvas& c, const DxLook& l, int value, int x, int y, int h, int left, int right, int track) const override;
    void side_view(Canvas& c, const DxLook& l, const std::string& title, int x, int y, int w, int h) const override;
    void cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track) const override;
    void row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool cursorRow,
                   bool playing, bool quiet) const override;
    void value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float fraction, int track) const override;
    void control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w,
                 float bar, bool cursor, int track) const override;
    void channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const override;
    void button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int track) const override;
    void section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track) const override;
    void scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const override;
    void picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const override;
    Argb icon_frame(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const override;
    Argb icon_ink(const DxLook& l, Argb drawn, Argb ground) const override;
    void meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const override;
    void tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int current, int x, int y, int w, bool cursor, int track) const override;
    int  next_tab(Canvas& c, const DxLook& l, const std::string& s, int right, int y, int track) const override;
    void field(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, int h, bool cursor, int track) const override;
    void macro(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, bool cursor, int track) const override;
    void knob(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, int on, bool cursor, int track) const override;
    void plot(Canvas& c, const DxLook& l, const DxPlot& p, const Rect& r, int track) const override;
    void part_row(Canvas& c, const DxLook& l, const std::vector<DxPart>& parts, int current, const Rect& r, bool cursor) const override;
    void dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const override;
    void key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const override;
    void blocks(Canvas& c, const DxLook& l, const std::vector<DxBlock>& b, const Rect& r, int track) const override;
    void keyboard(Canvas& c, const DxLook& l, const std::vector<DxPianoKey>& keys, const Rect& r, int track) const override;

    // The case, the lit screen, the lamps, the sidebar and the dark block at the top. full: no sidebar.
    // tall: a page of many rows; the screen runs down over the lamps *(default)*. The page starts at x 18, y 68.
    void shell(Canvas& c, const DxLook& l, const std::string& title, const SidebarInfo& side, bool full, bool tall, const std::string& extra) const;
    // The value under the cursor, large at the top, and what it is.
    void show(Canvas& c, const DxLook& l, const std::string& what, const std::string& value) const;
    // "FILTER CUTOFF" as this theme writes it: "Filter cutoff". Names of four letters or fewer in capitals stay.
    static std::string say(const std::string& s);
    static int shift(const DxLook& l) { return l.sideLeft ? 106 : 0; }           // the sidebar on the left

private:
    void song(Canvas& c, const AppState& s, const DxLook& l) const;
    void chain(Canvas& c, const AppState& s, const DxLook& l) const;
    void phrase(Canvas& c, const AppState& s, const DxLook& l) const;
    void instrument(Canvas& c, const AppState& s, const DxLook& l) const;
    void mixer(Canvas& c, const AppState& s, const DxLook& l) const;
    bool sounds(Canvas& c, const AppState& s, const DxLook& l) const;
    bool synths(Canvas& c, const AppState& s, const DxLook& l) const;

    // The block at the top is drawn again as soon as a piece says it is under the cursor, so it needs what
    // the frame wrote there. Drawing happens on one thread.
    struct Head { std::string title, line, column; int width = 0, x = 0, tempo = 0, bottom = DESIGN_H; bool playing = false, live = false; };
    mutable Head head_;
};

}  // namespace pt::ui
