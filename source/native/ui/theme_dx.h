#pragma once

// The six themes' shared parts (specs/themes.md, "How it is built"). A screen (ui/screens_dx.cpp) says
// WHAT it shows through these calls; a theme (ui/themes/theme_<name>.cpp) says HOW it looks. One source
// file per theme: LINE is complete, the others derive from it and override what they draw differently.
//
// To write a theme: edit only ui/themes/theme_<name>.cpp. Derive from LineTheme, override the parts
// that differ (every part has the LINE look as default), register nothing: ui/themes/theme_registry.cpp
// already lists the six.

#include <string>

#include "ui/canvas.h"
#include "ui/palettes_dx.h"

namespace pt::ui {

enum class ThemeKind { LINE = 0, TILES, FIELD, POCKET, DESKTOP, TRANSIT };
inline constexpr int THEME_COUNT = 6;
inline constexpr int LOOK_OLD = 6;   // settings.look: the earlier themes (ui/theme.h), kept for now

using Rect = Canvas::Rect;

// Everything a part needs to know about how the screen looks right now.
struct DxLook {
    ThemeKind  kind = ThemeKind::LINE;
    PaletteDx  pal = kPalettesDx[0];
    bool       sideLeft = false;
    bool       wide = false;     // the 16:9 canvas
    int        reverse = 0;      // POCKET's REVERSE COLOURS
    int        pattern = 0;      // the bare ground's faint pattern (ui/pattern_dx.h), 0 = none
    int        size = 1;         // SIZE X1; X1.5/X2 are a later stage: every length goes through px()
    int        px(int n) const { return n * size; }
    // A track's colour (tracks 9-16 repeat the 8) and the same colour readable as text on the ground.
    Argb       track(int t) const { return pal.track[((t % 8) + 8) % 8]; }
    Argb       track_text(int t) const;
    // Names and empty marks on the bare ground (a panel palette like LAGOON has a ground its panel inks do not read on).
    Argb       label_ink() const;
    Argb       empty_ink() const;
    // Text on a filled colour (a cursor block, a tile): dark or light ink, whichever reads better (one place for all themes).
    Argb       ink_on(Argb fill) const;
};

// What the sidebar lists.
struct SidebarInfo {
    int         tempo = 120;
    bool        playing = false;
    int         tracks = 8;
    std::string note[16];          // the note each track is playing ("" = silent)
    bool        audible[16] = {};
    int         currentTrack = -1;
    int         screen = 0;        // which nav letter is lit: 0 S, 1 C, 2 P, 3 I, 4 M, -1 none
    int         page = 0;          // pages of the current screen's list (for the page map), 0 = none
};

// How a cell is drawn.
enum class CellState { NORMAL, EMPTY, CURSOR, SELECTED, PLAYING, DIM };

class ThemeParts {
public:
    virtual ~ThemeParts() = default;
    virtual const char* name() const = 0;
    virtual bool default_side_left() const { return false; }

    // The ground, the title (top line: name, track number + colour, play mark, tempo) and the sidebar
    // with the page letters. Returns the rectangle left for the screen.
    virtual Rect frame(Canvas& c, const DxLook& l, const std::string& title, int titleTrack,
                       const SidebarInfo& side) const = 0;
    // A full-width screen without sidebar (Studio, sampler, sound browser): the ground and the top line.
    virtual Rect frame_full(Canvas& c, const DxLook& l, const std::string& title, int titleTrack,
                            const SidebarInfo& side) const = 0;

    // Text. `size` is 12, 18 or 26 (draw_label sizes); the returned width is the text's.
    virtual int  text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size = 18) const = 0;
    // A header over a column; `track` >= 0 draws a track number in its colour with the underline.
    virtual void column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int track,
                             bool current) const = 0;
    // One value of a grid: the cursor is a filled block in the track's colour (`track` < 0: label colour).
    virtual void cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st,
                      int track) const = 0;
    // The row's own number at the left (every 4th is lit).
    virtual void row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, bool beat, bool cursorRow) const = 0;
    // The thin value line under a number (volume, transpose, an amount); fraction 0..1.
    virtual void value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float fraction, int track) const = 0;
    // A named setting: label left, value right, an optional bar under it.
    virtual void control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y,
                         int w, float bar, bool cursor, int track) const = 0;
    // A heading rule: "SHAPE ----------".
    virtual void section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w) const = 0;
    // "more this way": `9 >`, `0A v`; dir is one of '<', '>', '^', 'v'. Drawn at its own x, y.
    virtual void scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const = 0;
    // A box for a picture (scope, chain under the cursor, meter).
    virtual void picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const = 0;
    // A meter 0..1 (vertical when h > w).
    virtual void meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const = 0;
    // A dialog's card and a key-hint line ("R Tab  B Back").
    virtual void dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const = 0;
    virtual void key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const = 0;
    // The sidebar: sizes it asks for and the drawing, used by `frame`.
    virtual int  sidebar_width(const DxLook& l) const { return l.px(84); }
};

// The registry (ui/themes/theme_registry.cpp).
const ThemeParts& theme_parts(ThemeKind kind);
const char*       theme_name(ThemeKind kind);

// Palettes. palette_count()/palette_at() list every palette a picker offers; dx/theme-fonts adds more.
int              palette_count();
const PaletteDx& palette_at(int index);
inline int       default_palette_index(ThemeKind k) { return static_cast<int>(k); }

}  // namespace pt::ui
