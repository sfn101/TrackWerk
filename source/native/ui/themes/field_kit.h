#pragma once

// FIELD's drawing tools, ported from the approved drawings (specs/themes/sketch/, th == FI): one big panel in the
// track's colour, the rest calm; the cursor is a block of that colour. The shapes and the text are DESKTOP's (Desk),
// the controls and the frames FIELD's own. Pages: theme_field_pages.cpp.

#include "ui/look_dx.h"
#include "ui/themes/desktop_kit.h"

namespace pt::ui {

struct Field : Desk {
    static constexpr int PANEL = 128, TOP = 60, BOT = 452;   // the panel's width; a full-width page's first and last line
    Argb pan;   // a quiet panel
    int  X, R;  // the page's left and right edge beside the panel

    Field(Canvas& canvas, const DxLook& look);

    // `wanted`, or the dark or light ink where that cannot be read.
    Argb on(Argb fill, Argb wanted) const { return contrast_ratio(wanted, fill) >= 3.05f ? wanted : l.ink_on(fill); }
    Argb hue(int track) const { return track < 0 ? l.body : tk(track); }   // no track named: the one you are on
    // The track's colour sunk into the ground as the drawing has it, further where the text would not read on it.
    Argb low(int track, float f = .74f) const { return sunk(hue(track), f); }
    Argb sunk(Argb k, float f) const;
    Argb quiet(Argb fill) const { return contrast_ratio(soft, fill) >= 3.05f ? soft : ink; }
    static Argb edge(Argb k) { return mix(INK, k, .6f); }   // the bar on a colour block's top edge

    static bool number(const std::string& s);          // written large, one width for every character
    void digits(const std::string& s, int x, int y, int scale, Argb k) const;   // blocky figures, 5 * scale high

    // The motion: a cursor block lands from its last place (TrackerLayout::apply_glide), and the number of the row that
    // plays is lifted out of the ground from its foot while the last one sinks. Still with Motion off.
    void mark(bool cursor, int x, int y, int w, int h) const { if (cursor) c.mark_cursor(x, y, w, h); }
    int  raised(bool playing, int x, int y, int h) const { return c.tween(0x7000000u + uint32_t(y) * 1024u + uint32_t(x), playing ? h : 0); }
    void row_number(const std::string& s, int x, int y, int w, int h, int textY, bool playing, bool strong) const;

    void cell(int x, int y, int w, int h, const std::string& label, const std::string& value, float bar, bool cursor, Kind kind, int track) const;
    void tabs(int y, const std::vector<std::string>& names, int current, int x0, int x1, int track, bool cursor = false) const;
    void head(int x, int y, const std::string& s, int x1, int track) const;
    void tab_right(int right, int y, const std::string& s, int track) const;
    void tab_down(int x, int y, int w, const std::string& s, int track) const;
    void knob(int x, int y, int w, int h, const std::string& name, const std::string& value, float f, bool cursor, bool big, int track) const;
    void toggle(int x, int y, int w, int h, const std::string& name, bool on, bool cursor, int track) const;
    void plot(int x, int y, int w, int h, const DxPlot& p, int track) const;
    void strip(int x, int y, int w, int fh, const std::string& head, const std::string& who, const std::string& value, const std::string& note,
               float fader, const float* level, bool audible, bool cursor, int track) const;

    // The frames: the panel beside the page, or a strip of it across the top of a full-width one.
    int  rail() const { return l.sideLeft ? 0 : W - PANEL; }
    void panel(const std::string& title, int track, const SidebarInfo& side) const;
    void full(const std::string& s, int track, const SidebarInfo& side) const;
    void hints(const std::string& s) const;
};

const ThemeParts& theme_field();
bool field_page(Canvas& c, const DxLook& l, const AppState& s, DxPage which);

}  // namespace pt::ui
