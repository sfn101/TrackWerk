#pragma once

// TRANSIT (specs/themes.md): a city transit map. Tracks are coloured lines with stops, the cursor an
// ink pill, controls an arc with a stop on it. SONG, CHAIN, PHRASE, INSTRUMENT, MIXER, the sampler and the
// sound browser are drawn whole (transit_screens.cpp, transit_pages.cpp); every other screen uses the parts.

#include "ui/themes/theme_line.h"
#include "ui/themes/transit_draw.h"

namespace pt::ui {

class TransitTheme final : public LineTheme {
public:
    const char* name() const override { return "TRANSIT"; }
    bool default_side_left() const override { return false; }
    bool page(Canvas& c, const DxLook& l, const AppState& s, DxPage which) const override;
    bool own_parts() const override { return true; }
    Rect status_rect(const DxLook& l) const override;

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
    void play_mark(Canvas& c, const DxLook& l, int x, int y, int w, int h) const override;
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
    void studio_arrange(StudioLayout& at, bool advanced) const override;
    void pad(Canvas& c, const DxLook& l, const Rect& r, int x, int y, int track) const override;
    bool scope(Canvas& c, const DxLook& l, const Rect& at, const float* wave, int count, Argb ink) const override;
    void page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const override;
    void box(Canvas& c, const DxLook& l, int x, int y, int w, int h, Argb fill) const override;
    void outline(Canvas& c, const DxLook& l, const Rect& r, Argb line) const override;
    Argb bar_fill(const DxLook& l, Argb) const override { return ground_ink(l.pal); }
    Argb cursor_fill(const DxLook& l, int) const override { return ground_ink(l.pal); }
    bool cursor_trail(Canvas& c, const DxLook& l, int x, int y, int w, int h, float fade) const override;
    bool edit_flash(Canvas& c, const DxLook& l, int x, int y, int w, int h, float a) const override;
    int  page_tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int open, int x, int y, int w, Argb mark) const override;
};

namespace transit {

const TransitTheme& theme();

// Height of a pill and what stands in it. `bar` 0..1, or -1 for none; a word of more than three letters is small.
struct Pill { std::string label, value; float bar = -1.f; bool cursor = false; int track = 0; bool lift = false; };
void pill(const Pen& p, const Pill& k, int x, int y, int w, int h);
void pill_button(const Pen& p, const std::string& s, int x, int y, int w, int h, bool cursor, bool more = false);
void head(const Pen& p, const std::string& s, int x, int y, int right, Argb k);
void knob_big(const Pen& p, const std::string& label, const std::string& value, const Rect& r, float f, bool cursor, Argb k);
void knob_small(const Pen& p, const std::string& label, const std::string& value, const Rect& r, float f, bool cursor, Argb k);
void toggle(const Pen& p, const std::string& label, bool on, const Rect& r, bool cursor, Argb k);
void level(const Pen& p, int x, int y, int w, float f, Argb k);
void foot(const Pen& p, const std::string& hints);   // the keys, on the last line
void side_list(const Pen& p, const SidebarInfo& side);   // the lines and their notes, the tempo, the screen map
// Where a drawn-whole screen stands: every x of the drawings counts from the content's left edge.
int  origin(const DxLook& l);
// Whole screens (transit_screens.cpp, transit_pages.cpp).
bool draw_page(Canvas& c, const AppState& s, const DxLook& l, int which);
bool draw_sampler(Canvas& c, const AppState& s, const DxLook& l);
bool draw_sounds(Canvas& c, const AppState& s, const DxLook& l);
bool draw_synths(Canvas& c, const AppState& s, const DxLook& l);

}  // namespace transit
}  // namespace pt::ui
