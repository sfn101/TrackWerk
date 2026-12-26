#pragma once

// A 640×480 software framebuffer (854×480 in wide mode, specs/wide-mode.md) and the primitives the
// whole UI is drawn with: filled and stroked rects, bitmap text, a clip. The shell scales the
// finished frame onto the display.

#include <algorithm>
#include <cstdint>
#include <functional>
#include <unordered_map>
#include <string>
#include <vector>

#include "font5x5.h"
#include "theme.h"

namespace pt::ui {

inline constexpr int DESIGN_W_4_3  = 640;
inline constexpr int DESIGN_W_WIDE = 854;
// The canvas width: DESIGN_W_4_3, or DESIGN_W_WIDE when SETTINGS > SCREEN is 16:9. ⚠️ Set once at
// startup (set_design_width) before any Canvas exists, never while the app runs: every canvas,
// texture and window is sized from it.
inline int DESIGN_W = DESIGN_W_4_3;
inline constexpr int DESIGN_H = 480;
inline void set_design_width(bool wide) { DESIGN_W = wide ? DESIGN_W_WIDE : DESIGN_W_4_3; }
// How far a 640-wide block (a dialog, a centred screen) moves right to sit in the middle; 0 in 4:3.
inline int wide_dx() { return (DESIGN_W - DESIGN_W_4_3) / 2; }

// The modal dim; the shell blends the same value over the letterbox bars.
inline constexpr Argb MODAL_BACKDROP = 0xCC000000;

// A side of the smaller page that the bigger sizes (lookSize 2, 3) lay out on.
inline int page_size(int design, int lookSize) { return design * 2 / (lookSize + 1); }

class Canvas {
public:
    // `zoom` in halves: 2 draws the page at its own size, 3 at one and a half, 4 at double. Every coordinate
    // stays the page's (DESIGN_W x DESIGN_H); only the pixels behind them are more, and the letters come
    // from the atlas of their real size. The old look's textures and `transition`/`slide` are for 2 only.
    explicit Canvas(int zoom = 2)
        : zoom_(zoom), pw_(DESIGN_W * zoom / 2), ph_(DESIGN_H * zoom / 2), px_(static_cast<size_t>(pw_) * ph_, 0xFF000000) { reset_clip(); }
    int zoom() const { return zoom_; }
    // The same pixels seen as a smaller page drawn bigger (3: 426 x 320, 4: 320 x 240): what the bigger sizes'
    // title, sidebar and tabs are drawn on (ui/big_view.h).
    void set_zoom(int zoom) { zoom_ = zoom; ox_ = 0; reset_clip(); }
    int page_w() const { return hints ? hints->w : zoom_ > 2 ? pw_ * 2 / zoom_ : DESIGN_W; }
    int page_h() const { return hints ? hints->h : zoom_ > 2 ? ph_ * 2 / zoom_ : DESIGN_H; }
    int device_w() const { return pw_; }
    int device_h() const { return ph_; }
    // Where page coordinate `v` starts in device pixels.
    int dev(int v) const { return (v * zoom_ + 1) >> 1; }

    // ── The frame ────────────────────────────────────────────────────────────────────────────────

    // The whole canvas, clip ignored.
    void clear(Argb color = 0xFF000000);

    // ARGB, row-major — what the shell uploads.
    const uint32_t* pixels() const { return px_.data(); }

    // ── The cursor of this frame ─────────────────────────────────────────────────────────────────
    // Grids (RowCells) and lists mark the cell their cursor is drawn on; TrackerLayout glides a
    // highlight from where it was to there (ui/layout.cpp, apply_glide). Cleared at each frame's start.
    struct Rect { int x = 0, y = 0, w = 0, h = 0; };
    // What a screen says about itself for the bigger sizes, where only a part of it shows at a time; null at X1.
    enum class Place { CENTRE, TOP, BOTTOM, CLEAR };   // where a box over the page stands; CLEAR: away from the cursor
    struct PageHints {
        struct Column { int x = 0, w = 0; std::string name; };
        int w = 0, h = 0;                      // how much shows: the page a box should fit
        std::string title, subtitle, page, status, hints;
        int track = -1, tempo = 0;
        bool side = false, playing = false, box = false;   // box: over the page, not the page
        Rect body;                             // the screen's own part, without title, sidebar and foot
        std::vector<Column> held, cols;        // a grid's columns: those that stay, and those that scroll one by one
        int headY = 0, rowY = 0, rowH = 0, rows = 0, firstRow = 0, digits = 1;   // the rows' numbers, in hex
        bool more[4] = {};                     // the screen itself has more that way: '<', '>', '^', 'v'
        std::string moreName[4];
        Place place = Place::CENTRE;
        void tab(char dir, const std::string& name) { const int i = dir == '<' ? 0 : dir == '>' ? 1 : dir == '^' ? 2 : 3; more[i] = true, moreName[i] = name; }
    };
    PageHints* hints = nullptr;
    // Said by a page of columns and rows: nothing at X1. `held`: the column stays while the others scroll.
    void say_column(int x, int w, const std::string& name, bool held = false) { if (hints) (held ? hints->held : hints->cols).push_back({x + ox_, w, name}); }
    void say_rows(int headY, int rowY, int rowH, int rows, int first = 0, int digits = 1) {
        if (hints) hints->headY = headY, hints->rowY = rowY, hints->rowH = rowH, hints->rows = rows, hints->firstRow = first, hints->digits = digits;
    }
    // The width a row may take so that its name and value show together: all of `w` at X1.
    int row_w(int w) const { return hints ? std::min(w, hints->w - 100) : w; }
    // A box over the page starts here: at the bigger sizes it is placed by itself. `dim`: the page goes dark under it.
    std::function<void(bool dim, Place place)> layer;
    void begin_layer(bool dim, Place place = Place::CENTRE) { if (layer) layer(dim, place); }
    void mark_cursor(int x, int y, int w, int h) { cursorMark_ = {x + ox_, y, w, h}; }
    void clear_cursor_mark() { cursorMark_ = {}; scrollMark_ = {}; stripMark_ = {}; stageMark_ = {}; selectorMark_ = {}; focusMark_ = {}; }
    // A cursor drawn without the glide (the file browser's row): only kept clear of overlays, such as the
    // First Beat card (ui/first_beat.cpp).
    void mark_focus(int x, int y, int w, int h) { focusMark_ = {x + ox_, y, w, h}; }
    Rect focus_mark() const { return focusMark_.w > 0 ? focusMark_ : cursorMark_; }
    // The highlighted entry of a selector that stays on screen while pages change: the Studio tabs,
    // the screen map in the track rail. TrackerLayout glides a highlight from the last entry to it.
    struct SelectorMark { int id = -1; Rect at; };
    void mark_selector(int id, int x, int y, int w, int h) { selectorMark_ = {id, {x + ox_, y, w, h}}; }
    SelectorMark selector_mark() const { return selectorMark_; }

    // ── Values that ease to a new setting (knobs, faders, level blocks) ─────────────────────────
    // TrackerLayout sets the clock each frame; a new page or Motion off forgets every value.
    void set_clock(uint64_t nowMs, bool motion, int page);
    // What a value's graphic shows now: on a change it eases 120 ms (ease-out) from where it was to
    // `target`; without a clock or with Motion off, `target`. The number beside it shows `target`.
    // `forwardOnly`: a step back (a playhead wrapping to the top) jumps instead of sweeping back.
    int tween(uint32_t key, int target, bool forwardOnly = false);
    bool tweening(uint64_t nowMs) const { return tweenUntil_ > nowMs; }
    // The `cells` letters of a long text that show now: it walks to its end and starts again. Without
    // motion it is cut like any other (clip_text).
    std::string marquee(const std::string& text, int cells);
    Rect cursor_mark() const { return cursorMark_; }
    // The room a new-look theme leaves in its title line for the top strip's view; no width = none.
    void mark_strip(const Rect& r) { stripMark_ = {r.x + ox_, r.y, r.w, r.h}; }
    Rect strip_mark() const { return stripMark_; }
    // A list that scrolls marks its viewport and how far its content is scrolled, in pixels; `id`
    // tells lists apart. The shell slides the content from the last offset to this one (slide).
    struct ScrollMark { int id = -1; Rect view; int offset = 0; };
    void mark_scroll(int id, int x, int y, int w, int h, int offset) { scrollMark_ = {id, {x + ox_, y, w, h}, offset}; }
    ScrollMark scroll_mark() const { return scrollMark_; }

    // ── Motion over whole frames (shell/app.cpp, after an input or a page change) ────────────────
    // `previous` is DESIGN_W × DESIGN_H pixels of the last frame shown.
    // A page change: PUSH_RIGHT slides the old page out to the left while the new one comes in from the
    // right, ease-out over `progress` 0…1. `edge` (alpha 0 = none) marks the moving seam.
    enum class Transition { PUSH_RIGHT, PUSH_LEFT, PUSH_DOWN, PUSH_UP };
    // `area` limits the change to the page's own part (TrackerLayout and Studio mark it, mark_stage);
    // the default is the whole screen.
    void transition(const uint32_t* previous, Transition kind, float progress, Argb edge = 0,
                    Rect area = {0, 0, DESIGN_W, DESIGN_H});
    // The part of the screen a page's content occupies; the chrome around it (title, scope, track
    // rail, Studio tabs) stays in place while the content changes. Cleared each frame.
    void mark_stage(int x, int y, int w, int h) { stageMark_ = {x + ox_, y, w, h}; }
    Rect stage_mark() const { return stageMark_; }
    // Smooth scrolling inside `view`: the content moved up by `distance` pixels (down if negative)
    // since `previous`, and `remaining` of that is still to go. Rows the shifted frame does not cover
    // come from `previous`. Needs |remaining| <= |distance| < view height.
    void slide(const uint32_t* previous, Rect view, int distance, int remaining);
    int             pitch_bytes() const { return pw_ * 4; }

    // ── Primitives ───────────────────────────────────────────────────────────────────────────────

    // Blends src-over when `color` has alpha < 255.
    void fill_rect(int x, int y, int w, int h, Argb color);
    // Opaque pixels, w per row.
    void copy_pixels(const uint32_t* src, int x, int y, int w, int h);

    // A part of another canvas of the same zoom, its pixels as they are; those nothing was painted on (alpha 0) stay out.
    void place(const Canvas& from, Rect part, int x, int y);
    // What was painted since clear(0), and one pixel.
    Rect painted() const;
    Argb pixel(int x, int y) const { return px_[static_cast<size_t>(std::clamp(dev(y), 0, ph_ - 1)) * pw_ + std::clamp(dev(x), 0, pw_ - 1)]; }

    // Quiet, static grain and a shallow light falloff. No animation or random state.
    void set_surface_style(int style);
    void set_appearance(const Theme& theme, int userFont);
    void scene_edge(int x, int y, int w, int h, Argb color);
    void set_font_style(int style);
    // A palette's font id (palettes_dx.h): 0..16 a demo font style, 17..21 a smooth theme font (font_dx.h).
    void set_palette_font(int font);
    int font_style() const { return fontStyle_; }
    void surface_rect(int x, int y, int w, int h, Argb base);

    // Rounded instrument-style panel, with an inside edge and a fine top highlight.
    void panel_rect(int x, int y, int w, int h, Argb base, Argb border, int radius = 5);

    // An outline inside the bounds.
    void stroke_rect(int x, int y, int w, int h, Argb color, int thickness = 1);

    // A round shape at the bigger sizes, smooth at the canvas's own pixels: `inside` says how far a point (in
    // page pixels, whole numbers in the middle of an X1 pixel) is inside the edge, negative outside.
    template <class F> void shape(double x0, double y0, double x1, double y1, Argb color, const F& inside) {
        const double z = zoom_ / 2.0;
        const int left = std::max(dev(clipX_), static_cast<int>((x0 + ox_ - 1) * z)), right = std::min(dev(clipX_ + clipW_), static_cast<int>((x1 + ox_ + 2) * z) + 1);
        const int top = std::max(dev(clipY_), static_cast<int>((y0 - 1) * z)), bottom = std::min(dev(clipY_ + clipH_), static_cast<int>((y1 + 2) * z) + 1);
        for (int y = top; y < bottom; ++y)
            for (int x = left; x < right; ++x)
                if (const double a = inside((x + .5) / z - .5 - ox_, (y + .5) / z - .5) * z + .5; a > 0) cover_px(x, y, color, a);
    }

    // A one-pixel line, including its endpoints; clipped before rasterization.
    void line(int x0, int y0, int x1, int y1, Argb color);

    // The same for a line through points, `w` thick: its whole cover first, then one blend a pixel.
    void stroke(const std::vector<std::pair<double, double>>& points, double w, Argb color);

    // `font_scale` multiplies the 5×5 cell (3 → the standard 15×15 text).
    void draw_glyph(const Glyph& g, int x, int y, Argb color, int font_scale);

    // UTF-8; each code point advances `5 * font_scale + spacing`.
    // Checks only: every text drawn from here on, with the clip it was drawn under (canvas pixels).
    // `size` is draw_text's font_scale, or draw_label's size.
    struct TextMark { std::string text; Rect at, clip; int size = 0; Argb ink = 0; bool label = false; bool themed = false; };
    void log_text(std::vector<TextMark>* log) { textLog_ = log; }
    // Something was painted over `r`: the texts logged there no longer show.
    void forget_text(const Rect& r) {
        if (!textLog_) return;
        for (TextMark& m : *textLog_)
            if (m.at.x >= r.x + ox_ && m.at.y >= r.y && m.at.x + m.at.w <= r.x + ox_ + r.w && m.at.y + m.at.h <= r.y + r.h) m.text.clear();
    }
    // What the "nothing old left" check reads: a theme says when it is the one writing, and the old
    // boxes, surfaces and scene edges count themselves.
    void set_themed(bool on) { themed_ = on; }
    int old_boxes() const { return oldBoxes_; }

    void draw_text(const std::string& text, int x, int y, Argb color, int spacing, int font_scale);

    // Proportional interface text. Sizes 12/18 use 14/21-pixel ink atlases;
    // intermediate sizes select the nearest atlas. Grid text keeps draw_text.
    void draw_label(const std::string& text, int x, int y, Argb color, int size = 12);
    // The same, every character centred in a cell `pitch` wide: numbers that stand still while they count.
    void draw_label_cells(const std::string& text, int x, int y, Argb color, int size, int pitch);
    static int label_width(const std::string& text, int size = 12);
    static std::string clip_label(const std::string& text, int maxWidth, int size = 12);

    // No trailing gap.
    static int text_width(const std::string& text, int spacing, int font_scale);

    static int glyph_count(const std::string& text);   // code points

    // The byte offset where code point `glyph` starts; `text.size()` at or past the end.
    static size_t glyph_offset(const std::string& text, int glyph);

    // At most `max_glyphs` columns, a cut marked with `…` inside the budget. Never splits a code point.
    static std::string clip_text(const std::string& text, int max_glyphs);

    // The same, keeping the end — for paths.
    static std::string clip_text_head(const std::string& text, int max_glyphs);

    // ── The origin ───────────────────────────────────────────────────────────────────────────────
    // Every x a primitive, clip or mark takes is shifted right by the origin, so a 640-wide block is
    // drawn in the middle of a wide canvas without changing its own coordinates. 0 in 4:3, where
    // nothing moves. The frame-wide operations (clear, afterglow, transition, slide) ignore it.
    int origin_x() const { return ox_; }
    class OriginScope {
    public:
        OriginScope(Canvas& c, int x) : c_(c), saved_(c.ox_) { c.ox_ = x; }   // absolute, not added
        ~OriginScope() { c_.ox_ = saved_; }
        OriginScope(const OriginScope&)            = delete;
        OriginScope& operator=(const OriginScope&) = delete;

    private:
        Canvas& c_;
        int     saved_;
    };

    // ── Clipping ─────────────────────────────────────────────────────────────────────────────────

    void set_clip(int x, int y, int w, int h);
    void reset_clip();

    // So an early `return` inside a module cannot leak a clip into the next one.
    class ClipScope {
    public:
        ClipScope(Canvas& c, int x, int y, int w, int h)
            : c_(c), cx_(c.clipX_), cy_(c.clipY_), cw_(c.clipW_), ch_(c.clipH_) {
            c.set_clip(x, y, w, h);
        }
        // The saved clip is absolute: restored as is, not through set_clip and the origin.
        ~ClipScope() { c_.clipX_ = cx_; c_.clipY_ = cy_; c_.clipW_ = cw_; c_.clipH_ = ch_; }
        ClipScope(const ClipScope&)            = delete;
        ClipScope& operator=(const ClipScope&) = delete;

    private:
        Canvas& c_;
        int     cx_, cy_, cw_, ch_;
    };

private:
    // A public primitive takes `x` in origin coordinates: it adds the origin once and draws with the
    // origin at 0, so the primitives it calls in turn do not add it again.
    class Absolute {
    public:
        Absolute(Canvas& c, int& x) : c_(c), saved_(c.ox_) { x += c.ox_; c.ox_ = 0; }
        Absolute(Canvas& c, int& x0, int& x1) : c_(c), saved_(c.ox_) { x0 += c.ox_; x1 += c.ox_; c.ox_ = 0; }
        ~Absolute() { c_.ox_ = saved_; }
        Absolute(const Absolute&)            = delete;
        Absolute& operator=(const Absolute&) = delete;

    private:
        Canvas& c_;
        int     saved_;
    };

    int ox_ = 0;
    std::vector<TextMark>* textLog_ = nullptr;
    bool themed_ = false;
    int oldBoxes_ = 0;
    void big_glyph(const uint8_t* bytes, const uint8_t* bits, uint32_t first, int w, int h, int k, int dx, int dy, Argb color);
    void big_label(const std::string& text, int x, int y, Argb color, int size);
    std::vector<float> cover_;     // stroke's own
    void cover_px(int px, int py, Argb color, double alpha);   // one device pixel
    int zoom_ = 2, pw_, ph_;
    std::vector<uint32_t> px_;
    Rect cursorMark_, stripMark_;
    Rect focusMark_;
    ScrollMark scrollMark_;
    Rect stageMark_;
    SelectorMark selectorMark_;
    struct Tween { int from = 0, to = 0; uint64_t start = 0, until = 0; };
    std::unordered_map<uint32_t, Tween> tweens_;
    uint64_t clockMs_ = 0, tweenUntil_ = 0;
    bool motion_ = false;
    int tweenPage_ = -1;
    std::vector<uint32_t> slideRows_;
    std::vector<uint32_t> surfacePixels_;
    Argb                 surfaceColor_ = 0;
    int                  surfaceStyle_ = 0;
    int                  fontStyle_ = 0;
    int                  cachedSurfaceStyle_ = -1;
    int                  cachedSceneChrome_ = 0;
    int                  sceneChrome_ = 0;
    Argb                 sceneInk_ = 0;
    int                   clipX_ = 0, clipY_ = 0, clipW_ = DESIGN_W, clipH_ = DESIGN_H;
};

}  // namespace pt::ui
