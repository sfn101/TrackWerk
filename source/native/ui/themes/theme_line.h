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
    void column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int track, bool current) const override;
    void cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track) const override;
    void row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, bool beat, bool cursorRow) const override;
    void value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float fraction, int track) const override;
    void control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w,
                 float bar, bool cursor, int track) const override;
    void section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w) const override;
    void scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const override;
    void picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const override;
    void meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const override;
    void dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const override;
    void key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const override;
};

}  // namespace pt::ui
