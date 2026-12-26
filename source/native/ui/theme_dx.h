#pragma once

// The six themes' shared parts (specs/themes.md, "How it is built"). A screen (ui/screens_dx.cpp) says
// WHAT it shows through these calls; a theme (ui/themes/theme_<name>.cpp) says HOW it looks. One source
// file per theme: LINE is complete, the others derive from it and override what they draw differently.
//
// To write a theme: edit only ui/themes/theme_<name>.cpp. Derive from LineTheme, override the parts
// that differ (every part has the LINE look as default), register nothing: ui/themes/theme_registry.cpp
// already lists the six.

#include <string>

#include "songcore/model.h"
#include "ui/canvas.h"
#include "ui/palettes_dx.h"

namespace pt::ui {

struct AppState;

enum class ThemeKind { LINE = 0, TILES, FIELD, POCKET, DESKTOP, TRANSIT };
inline constexpr int THEME_COUNT = 6;
inline constexpr int LOOK_OLD = 6;   // settings.look: the earlier themes (ui/theme.h), kept for now

using Rect = Canvas::Rect;
struct AppState;
struct StudioLayout;   // ui/studio_sheet.h

// Everything a part needs to know about how the screen looks right now.
struct DxLook {
    ThemeKind  kind = ThemeKind::LINE;
    PaletteDx  pal = kPalettesDx[0];
    PaletteDx  chosen = kPalettesDx[0];   // the palette as picked; `pal` is what the screen wears
    bool       lit = false;      // POCKET: `pal` is the backlit screen's, its ground the track's colour
    bool       sideLeft = false;
    bool       wide = false;     // the 16:9 canvas
    int        reverse = 0;      // POCKET's REVERSE COLOURS
    int        pattern = 0;      // the bare ground's faint pattern (ui/pattern_dx.h), 0 = none
    Argb       desk = 0;         // DESKTOP: the ground behind its windows; pal.ground is the window there
    int        size = 1;         // SIZE X1; X1.5/X2 are a later stage: every length goes through px()
    int        tint = 0;         // the track whose colour the screen wears
    bool       small = false;    // a page of many settings: every value the size of its label
    int        px(int n) const { return n * size; }
    // The palette as it is written down: the colour editor and theme files work on this one.
    PaletteDx  written() const {
        PaletteDx p = lit ? chosen : pal;
        if (desk) p.panel = pal.ground, p.ground = desk;
        return p;
    }
    // A track's colour (tracks 9-16 repeat the 8) and the same colour readable as text on the ground.
    Argb       track(int t) const { return pal.track[((t % 8) + 8) % 8]; }
    Argb       track_text(int t) const;
    // Names and empty marks on the bare ground (a panel palette like LAGOON has a ground its panel inks do not read on).
    Argb       label_ink() const;
    Argb       empty_ink() const;
    // Text on a filled colour (a cursor block, a tile): dark or light ink, whichever reads better (one place for all themes).
    Argb       ink_on(Argb fill) const;
    // The colour of the whole window, under every screen.
    Argb       backdrop() const { return lit ? body : pal.ground; }
    Argb       body = 0;         // lit: the case round the screen
};

// The screens around this one as the sidebar shows them: the main row (S C P I T) in one line, and the
// current column's screens, two above and two below. left/right: more of the main row is hidden that way.
struct ScreenMap {
    static constexpr int ROWS = 5, COLS = 5, MAIN = 2;
    std::string label[ROWS][COLS];      // "" = nothing there
    int  litRow = -1, litCol = -1;      // where you are; -1 on a pop-up page
    bool left = false, right = false;
};

// What the sidebar lists.
struct SidebarInfo {
    ScreenMap   map;

    int         tempo = 120;
    bool        playing = false;
    int         tracks = 8;
    std::string note[16];          // the note each track is playing ("" = silent)
    std::string name[16];          // the instrument it plays (POCKET's track names)
    unsigned    steps = 0;         // the notes of the current track's phrase, bit n = step n
    int         step = -1;         // the one playing
    bool        audible[16] = {};
    int         currentTrack = -1;
    int         screen = 0;        // which nav letter is lit: 0 S, 1 C, 2 P, 3 I, 4 M, -1 none
    std::string page;              // "2 / 8", for a screen with several pages
    std::string subtitle;          // small, after the title: SONG's song name, the Studio's synth
    std::string hints;             // the keys of this page, for a theme with own_parts()
};

// What a page's frame says to the bigger sizes (ui/big_view.h): its title and the part of it that scrolls.
inline void page_says(Canvas& c, const std::string& title, int track, const SidebarInfo& side, bool rail, const Canvas::Rect& body) {
    if (!c.hints) return;
    Canvas::PageHints& h = *c.hints;
    h.title = title, h.track = track, h.subtitle = side.subtitle, h.page = side.page, h.hints = side.hints;
    h.tempo = side.tempo, h.playing = side.playing, h.side = rail, h.body = body;
}
// SONG's window of 16 rows: more of the song above and below it.
inline void song_says(Canvas& c, int first, int total) {
    if (!c.hints) return;
    if (first > 0) c.hints->tab('^', songcore::hex2(first - 1));
    if (first + 16 < total) c.hints->tab('v', songcore::hex2(first + 16));
}

// How a cell is drawn.
// SOFT: a value that repeats the row above, or one shown for reading only. HOLLOW: a chain or phrase with nothing in it yet.
enum class CellState { NORMAL, EMPTY, CURSOR, SELECTED, PLAYING, DIM, SOFT, HOLLOW };

struct ChannelStrip {
    std::string name, value, note;   // note: a few small words under the value, empty when there is nothing to say
    std::string who;                 // the sound the track plays, over the value
    float fader = 0.f;               // both 0 to 1 on one scale
    float level[2] = {0.f, 0.f};     // left and right, the sound as it is
    bool audible = true, cursor = false;
    int track = -1;                  // -1: the whole mix
};

// A part of a synth (an operator, a layer) in the row of part names. `ink` is the part's own colour.
struct DxPart { std::string name; bool on = true; unsigned feeds = 0; Argb ink = 0; std::string pair; };   // pair: on the first of two joined parts, what joins them ("Upper: ring")   // feeds: bit n = it modulates part n
// A curve: points 0..1 from the left foot; `stops` are the settings it is made of.
struct DxPlot { std::string name; std::vector<std::pair<float, float>> line, stops; bool middle = false; };
// A filled block, in fractions of its rect from the top left. QUIET: a mark or a rest; LIT: the one under the cursor or sounding.
enum class BlockTone { QUIET, NORMAL, LIT };
struct DxBlock { float x = 0.f, y = 0.f, w = 0.f, h = 0.f; BlockTone tone = BlockTone::NORMAL; };
// One key of a piano keyboard that starts on a C. on: part of the scale or chord; dot: a note one could add; lit: sounding now.
struct DxPianoKey { bool on = false, root = false, dot = false, lit = false, cursor = false; };

// The screens a theme may lay out itself.
enum class DxPage { SONG, CHAIN, PHRASE, INSTRUMENT, MIXER, STUDIO, SAMPLER, SOUNDS, SYNTHS };

// Where the sampler's pieces stand on its full-width page.
struct SamplerBox {
    int x, w, strip, numbers, wave, waveH, info, cells, cellH;
};

class ThemeParts {
public:
    virtual ~ThemeParts() = default;
    virtual const char* name() const = 0;
    virtual bool default_side_left() const { return false; }
    // Hooks for a theme that lights the screen in the track's colour (POCKET). light: change the look for
    // `track`. body_look: the look of what stands outside the screen (the bar at the foot).
    virtual void light(DxLook&, int /*track*/) const {}
    virtual DxLook body_look(const DxLook& l) const { return l; }
    // Where the bar at the foot starts, and its width.
    virtual Rect status_rect(const DxLook& l) const {
        const int w = DESIGN_W - 48 - sidebar_width(l) + 5;
        return {l.sideLeft ? DESIGN_W - 24 - w : 24, 466, w, 10};
    }

    // The ground, the title (top line: name, track number + colour, play mark, tempo) and the sidebar
    // with the page letters. Returns the rectangle left for the screen.
    virtual Rect frame(Canvas& c, const DxLook& l, const std::string& title, int titleTrack,
                       const SidebarInfo& side) const = 0;
    // A full-width screen without sidebar (Studio, sampler, sound browser): the ground and the top line.
    virtual Rect frame_full(Canvas& c, const DxLook& l, const std::string& title, int titleTrack,
                            const SidebarInfo& side) const = 0;

    // Text. `size` is 12 (small), 18 (values), 26 (titles) or 48 (a big macro); the returned width is the text's.
    virtual int  text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size = 18) const = 0;
    virtual int  text_width(const DxLook& l, const std::string& s, int size = 18) const = 0;
    // A header over a column `w` wide; `track` >= 0 draws a track number in its colour with the underline.
    virtual void column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track,
                             bool current) const = 0;
    // One value of a grid: the cursor is a filled block in the track's colour (`track` < 0: label colour).
    virtual void cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st,
                      int track) const = 0;
    // A cell that also shows a level (a step's volume, 0..1): a theme may fill part of it; the default is a plain cell.
    virtual void level_cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st,
                            int track, float level) const { (void)level; cell(c, l, s, x, y, w, h, st, track); }
    // An effect of a phrase or table step: its name and its value, each with its own state (the cursor is on one of them).
    virtual void effect(Canvas& c, const DxLook& l, const std::string& name, const std::string& value, int x, int y, int w,
                        int h, CellState nameState, CellState valueState, int track) const = 0;
    // A signed amount (semitones) as a bar from the axis `x`, between `x - left` and `x + right`, with its number.
    virtual void signed_bar(Canvas& c, const DxLook& l, int value, int x, int y, int h, int left, int right, int track) const = 0;
    // The row's own number in a column `w` wide (every 4th is lit). `quiet`: beside notes, one step dimmer.
    virtual void row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool cursorRow,
                           bool playing = false, bool quiet = false) const = 0;
    // The panel that shows, for reading only, what the cursor points at; `x` is its first column.
    virtual void side_view(Canvas& c, const DxLook& l, const std::string& title, int x, int y, int w, int h) const = 0;
    // The thin value line under a number (volume, transpose, an amount); fraction 0..1.
    virtual void value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float fraction, int track) const = 0;
    // A named setting: label left, value right, an optional bar under it.
    virtual void control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y,
                         int w, float bar, bool cursor, int track) const = 0;
    // One MIXER track (or the whole mix): fader, level, value.
    virtual void channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const = 0;
    // A setting that opens something when pressed (LOAD, STUDIO), `h` high.
    virtual void button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int track) const = 0;
    // A heading rule: "SHAPE ----------", in the track's colour.
    virtual void section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track = 0) const = 0;
    // "more this way": `9 >`, `0A v`; dir is one of '<', '>', '^', 'v'. Drawn at its own x, y.
    virtual void scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const = 0;
    // A box for a picture (scope, chain under the cursor, meter).
    virtual void picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const = 0;
    // A meter 0..1 (vertical when h > w).
    virtual void meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const = 0;
    // The names of pages, side by side over a rule; with more than fit, those around the current one.
    virtual void tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int current, int x, int y, int w,
                      bool cursor, int track) const = 0;
    // The page that comes next, at the end of a heading: its right edge is `right`. Returns its left edge.
    virtual int  next_tab(Canvas& c, const DxLook& l, const std::string& s, int right, int y, int track) const = 0;
    // A name with its value beside it (MODEL OB POLY).
    virtual void field(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w,
                       int h, bool cursor, int track) const = 0;
    // A big knob, and a small one; `on` 0 or 1 makes the small one a switch.
    virtual void macro(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r,
                       float level, bool cursor, int track) const = 0;
    virtual void knob(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r,
                      float level, int on, bool cursor, int track) const = 0;
    // The mark on a knob, macro or setting a phrase or table command holds.
    virtual void held_dot(Canvas& c, const DxLook& l, const Rect& r, bool cursor, int track) const;
    virtual void plot(Canvas& c, const DxLook& l, const DxPlot& p, const Rect& r, int track) const = 0;
    // The names of a synth's parts, in their colours, with a line from each to those it modulates.
    virtual void part_row(Canvas& c, const DxLook& l, const std::vector<DxPart>& parts, int current, const Rect& r, bool cursor) const = 0;
    // A dialog's card and a key-hint line ("R Tab  B Back").
    virtual void dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const = 0;
    virtual void key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const = 0;
    // Filled blocks (a groove's steps, a reverb's tail, a spectrum), and a piano keyboard.
    virtual void blocks(Canvas& c, const DxLook& l, const std::vector<DxBlock>& b, const Rect& r, int track) const = 0;
    virtual void keyboard(Canvas& c, const DxLook& l, const std::vector<DxPianoKey>& keys, const Rect& r, int track) const = 0;
    // A synth's picture (ui/synth_icons.h): the frame is drawn over `r` and the ground the picture sits on is returned.
    // `title` names the panel for a theme that has windows. The drawing's own colours are never used: icon_ink says how
    // this theme wears one of them on that ground.
    virtual Argb icon_frame(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const = 0;
    virtual Argb icon_ink(const DxLook& l, Argb drawn, Argb ground) const = 0;
    virtual int  icon_head() const { return 0; }   // the height of a title the frame puts above the picture
    // The shared screens' outline, and the small tabs of a page (their height, 0 = the shared ones).
    virtual void outline(Canvas& c, const DxLook&, const Rect& r, Argb line) const { c.stroke_rect(r.x, r.y, r.w, r.h, line); }
    virtual Argb bar_fill(const DxLook&, Argb fill) const { return fill; }   // a shared list's cursor bar
    virtual int  page_tabs(Canvas&, const DxLook&, const std::vector<std::string>&, int, int, int, int, Argb) const { return 0; }

    // The XY pad: the finger's place at `x`, `y`, 8 px inside `r`.
    virtual void pad(Canvas& c, const DxLook& l, const Rect& r, int x, int y, int track) const;

    // The wave in the title line, the theme's own way; false: the shared scope draws it.
    virtual bool scope(Canvas&, const DxLook&, const Rect&, const float*, int, Argb) const { return false; }

    // Over SONG's cell that is sounding, drawn after the cell itself.
    virtual void play_mark(Canvas& c, const DxLook& l, int x, int y, int w, int h) const = 0;
    // The tracker pages' grid: row pitch, cell height, and the gap from the column heads to the first row.
    struct GridGeom { int rowH, cellH, headGap; };
    virtual GridGeom grid(const DxLook& l) const { return {l.px(22), l.px(19), l.px(24)}; }
    // PHRASE's columns (x of each cell and its width). `x0`: the screen's left edge. fxHeadDx moves the effect heads.
    struct PhraseCols { int labX, labW, nx, nw, vx, vw, ix, iw, f0, pitch, fw, fxHeadDx; };
    virtual PhraseCols phrase_cols(const DxLook& l, int x0) const {
        const auto at = [&](int sq, int wd) { return x0 + l.px(l.wide ? wd : sq); };
        return {x0 - l.px(3), l.px(21), at(32, 46) - l.px(4), l.px(57), at(98, 142) - l.px(4), l.px(40), at(144, 206) - l.px(4), l.px(40),
                at(194, 290), l.px(l.wide ? 144 : 86), l.px(76), 0};
    }
    // The width `frame` keeps for the sidebar.
    // A whole screen in the theme's own layout; false = the shared layout is used.
    virtual bool page(Canvas&, const DxLook&, const AppState&, DxPage) const { return false; }
    virtual int  sidebar_width(const DxLook& l) const { return l.px(95); }
    // true: the small shared pieces (parts_dx.h: keys, tabs, values) go through this theme's own button and tabs,
    // and its full-width frame shows the key hints (SidebarInfo::hints), so no page writes them at its foot.
    virtual bool own_parts() const { return false; }
    // The cursor on its way to its new cell (layout.cpp, apply_glide): where it is now, `fade` 1 to 0.3. false = the shared bar.
    virtual bool cursor_trail(Canvas&, const DxLook&, int, int, int, int, float) const { return false; }
    // The theme's own light over a value that was just edited, `a` strong; false = the shared one.
    virtual bool edit_flash(Canvas&, const DxLook&, int, int, int, int, float) const { return false; }
    // Under the start-up and idle pictures; what they draw is clipped to the rect it gives back.
    virtual Rect backdrop(Canvas& c, const DxLook& l) const { c.fill_rect(0, 0, DESIGN_W, DESIGN_H, l.pal.ground); return {0, 0, DESIGN_W, DESIGN_H}; }
    // A filled box on a shared page: a cell, a track's bar, a card in the list.
    virtual void box(Canvas& c, const DxLook&, int x, int y, int w, int h, Argb fill) const { c.fill_rect(x, y, w, h, fill); }
    // The sampler's layout; and the look its wave is drawn in (after drawing the box behind it).
    virtual SamplerBox sampler_box(const Rect& f, int rows) const {   // f: inside the frame; rows: cells under the wave
        const int cells = std::min(354, 458 - rows * 26), wave = f.y + 74;
        return {f.x, f.w, f.y + 28, f.y + 54, wave, cells - 26 - wave, cells - 20, cells, 26};
    }
    virtual Argb cursor_fill(const DxLook& l, int track) const { return l.track(track); }   // the block under the cursor
    virtual int        wave_bars() const { return 0; }   // the sampler's wave as separate bars, this far apart; 0 = one shape
    virtual DxLook     wave_look(Canvas&, const DxLook& l, const Rect&) const { return l; }
    // The Studio's synth page: moves the pieces of the shared layout; draws the frame around them.
    virtual void studio_arrange(StudioLayout&, bool /*advanced*/) const {}
    virtual void studio_frame(Canvas& c, const DxLook& l, const std::string& title, int track, const SidebarInfo& side,
                              const StudioLayout&, bool /*advanced*/) const { frame_full(c, l, title, track, side); }
    // The screen map (side.map) in `r`, at the foot of the sidebar (ui/themes/theme_registry.cpp).
    virtual void page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const;
};

// The registry (ui/themes/theme_registry.cpp).
const ThemeParts& theme_parts(ThemeKind kind);
const char*       theme_name(ThemeKind kind);

// Palettes. palette_count()/palette_at() list every palette a picker offers; dx/theme-fonts adds more.
int              palette_count();
const PaletteDx& palette_at(int index);
inline int       default_palette_index(ThemeKind k) { return static_cast<int>(k); }

}  // namespace pt::ui
