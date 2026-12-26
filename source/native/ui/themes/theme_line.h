#pragma once

// LINE (specs/themes.md): text on the bare ground, thin lines for values, a block in the track's colour
// for the cursor, the sidebar on the right. The other five themes derive from it (their own files).

#include "ui/theme_dx.h"

namespace pt::ui {

class LineTheme : public ThemeParts {
public:
    const char* name() const override { return "LINE"; }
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
    void level_cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track,
                    float level) const override;
    void play_mark(Canvas& c, const DxLook& l, int x, int y, int w, int h) const override;
    bool cursor_trail(Canvas& c, const DxLook& l, int x, int y, int w, int h, float fade) const override;
    bool edit_flash(Canvas& c, const DxLook& l, int x, int y, int w, int h, float a) const override;
    PhraseCols phrase_cols(const DxLook& l, int x0) const override;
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
    Argb icon_frame(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const override;
    Argb icon_ink(const DxLook& l, Argb drawn, Argb ground) const override;

protected:
    // The ground and the title line from `x` on, up to `right`.
    int  title_line(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const std::string& subtitle, int x, int right) const;
};

}  // namespace pt::ui
