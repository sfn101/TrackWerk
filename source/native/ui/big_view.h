#pragma once

// SIZE X1.5 and X2 (specs/themes.md): every screen draws itself as always, on a sheet with more pixels, and this
// view shows the part round the cursor on a smaller page, with its own title, narrow sidebar and scroll tabs.
// Whole columns and rows where the screen says it has them (Canvas::PageHints), else a window that follows the
// cursor. A box over the page (Canvas::begin_layer) is taken off the sheet and placed by itself.

#include <memory>
#include <string>
#include <vector>

#include "ui/app_state.h"
#include "ui/canvas.h"

namespace pt::ui {

class BigView {
public:
    // The sheet to draw this frame on; `zoom` 3 or 4 (Canvas). `page` changes with the screen.
    Canvas& begin(Canvas& out, const AppState& s, int zoom, int page);
    void end();
    void skip() { pane_ = {}; }   // this frame is drawn at X1
    // The part of the smaller page the last frame's content stands in, and where the cursor came out (checks).
    Canvas::Rect pane() const { return pane_; }
    Canvas::Rect cursor() const { return cursor_; }

private:
    using Rect = Canvas::Rect;
    struct Camera { int page = -1, x = 0, y = 0; };   // the first column and row, or page pixels
    void flush(bool dim, Canvas::Place next);
    void show_page();
    void show_box();
    void sidebar(int x, int top, int side);
    void grid(const Rect& at);
    void window(const Rect& part, const Rect& at, Camera& cam, uint32_t key, Argb ground);
    int  tab(const std::string& name, char dir, int right, int y);
    Argb body_ground() const;
    Rect texts(const Rect& in) const;   // round every text inside `in`

    std::unique_ptr<Canvas> sheet_;
    Canvas::PageHints hints_;
    std::vector<Canvas::TextMark> log_;
    std::vector<Camera> cameras_;   // the page's, then a box's each
    Canvas* out_ = nullptr;
    const AppState* s_ = nullptr;
    int page_ = 0;
    size_t layer_ = 0;
    Rect pane_, cursor_;
    std::string beyond_;   // the rest of a cursor row wider than the view
};

}  // namespace pt::ui
