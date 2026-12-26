#pragma once

// TILES' drawing tools, ported from the approved drawings (specs/themes/sketch/): everything is a flat block.
// The shapes and the text are DESKTOP's (Desk); the controls and the frames are TILES' own. Pages: theme_tiles_pages.cpp.

#include "ui/look_dx.h"
#include "ui/themes/desktop_kit.h"

namespace pt::ui {

struct Tiles : Desk {
    Argb pan;   // an empty block
    int  X, R;  // the page's left and right edge beside the sidebar

    Tiles(Canvas& canvas, const DxLook& look);

    // `wanted`, or the dark or light ink where that cannot be read. The drawings go down to 3.4 : 1 on purpose.
    Argb on(Argb fill, Argb wanted) const { return contrast_ratio(wanted, fill) >= 3.05f ? wanted : l.ink_on(fill); }
    // `k` mixed into `base` as the drawing has it, further where `text` would not read on it.
    Argb under(Argb k, Argb base, float f, Argb text) const;
    Argb quiet() const { return contrast_ratio(soft, pan) >= 3.05f ? soft : ink; }   // small text on an empty block

    static bool number(const std::string& s);          // written large, one width for every character
    void digits(const std::string& s, int x, int y, int scale, Argb k) const;   // the blocky figures of the big knobs, 5 * scale high

    // The motion. A cursor block is pushed from its last place to the new one (TrackerLayout::apply_glide), and what
    // marks the playing row is laid down from the left while the mark it leaves is taken up. Still with Motion off.
    void mark(bool cursor, int x, int y, int w, int h) const { if (cursor) c.mark_cursor(x, y, w, h); }
    int  laid(bool playing, int x, int y, int w) const { return c.tween(0x7000000u + uint32_t(y) * 1024u + uint32_t(x), playing ? w : 0); }
    // A row's number on its mark; `strong`: a beat's row or the cursor's.
    void row_number(const std::string& s, int x, int y, int w, int h, int textY, bool playing, bool strong) const;

    void cell(int x, int y, int w, int h, const std::string& label, const std::string& value, float bar, bool cursor, Kind kind, int track) const;
    void tabs(int y, const std::vector<std::string>& names, int current, int x0, int x1, int track, bool cursor = false) const;
    void head(int x, int y, const std::string& s, int x1, int track) const;
    void tab_right(int right, int y, const std::string& s, int track) const;
    void tab_down(int x, int y, int w, const std::string& s, int track) const;
    void knob(int x, int y, int w, int h, const std::string& name, const std::string& value, float f, bool cursor, bool big, int track) const;
    void toggle(int x, int y, int w, int h, const std::string& name, bool on, bool cursor, int track) const;
    void plot(int x, int y, int w, int h, const DxPlot& p, int track) const;
    void level(int x, int y, int w, float f, int track) const;

    // The frames: the tracks beside the page, or everything along the top of a full-width screen.
    int  rail() const { return l.sideLeft ? 2 : W - 107; }
    void title(const std::string& s, const std::string& sub, int right) const;
    void side_bar(const SidebarInfo& side, int bpmY = 438) const;
    void full(const std::string& s, int track, const SidebarInfo& side) const;
    void hints(const std::string& s) const;
};

const ThemeParts& theme_tiles();
bool tiles_page(Canvas& c, const DxLook& l, const AppState& s, DxPage which);
void tiles_studio_arrange(StudioLayout& at, bool advanced, int X = 8, int TOP = 46, int BOT = 450);   // FIELD's too, with its own edges
void tiles_studio_frame(const Tiles& k, const std::string& title, int track, const SidebarInfo& side, const StudioLayout& at, bool advanced);

}  // namespace pt::ui
