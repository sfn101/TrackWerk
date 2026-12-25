#include "ui/studio_sheet.h"
#include "ui/themes/theme_transit.h"

namespace pt::ui {

// Simple20 and Advanced20 of the drawings: 16 px from the edges, the page from y 52 to 450.
void TransitTheme::studio_layout(const DxLook&, StudioLayout& at) const {
    const int X = 16, W = DESIGN_W - 32;
    const bool simple = at.sheet.tabs.empty();
    const int top = simple ? 88 : 52, a = W * 33 / 100, e = W * 23 / 100;
    int n = 0;
    bool dense = false;
    for (StudioSpot& it : at.spots) {
        if (it.page < 0 && it.row == 1) it.r = {X, top, a - 8, 22};
        else if (it.page < 0 && it.row == 2) it.r = {X + a, top, W - a - e - 8, 22};
        else if (it.row == kStudioAdvancedRow) it.r = {DESIGN_W - 16 - e, top, e, 22};
        else if (it.kind == StudioSpotKind::TABS && it.row == kStudioTabsRow) it.r = {X, simple ? 52 : 82, W, 22};
        else if (it.setting >= 0) ++n, dense = it.kind == StudioSpotKind::CONTROL;
    }
    at.plotGap = 10;

    if (!simple) {
        int y = 120;
        if (at.parts.h) {
            at.parts = {X, 112, W, 46};
            for (StudioSpot& it : at.spots) if (it.kind == StudioSpotKind::TABS && it.row == kStudioPartsRow) it.r = {X, 134, W, 24};
            y = 168;
        }
        const int cols = dense ? 3 : 4, rows = (n + cols - 1) / cols, gap = 10, cw = (W + gap) / cols;
        const int room = 440 - y;   // the curves over the knobs
        const int pitch = dense ? std::min(24, 450 / std::max(1, rows)) : 56, curves = room - rows * pitch;
        at.plot = curves >= 60 ? Rect{X, y, W, std::min(curves, 200)} : Rect{};
        if (at.plot.h) y += at.plot.h + 12;
        int i = 0;
        for (StudioSpot& it : at.spots) {
            if (it.setting < 0) continue;
            // Lists read down the columns, knobs along the rows.
            const int col = dense ? i / rows : i % cols, row = dense ? i % rows : i / cols;
            it.r = {X + col * cw, y + row * pitch, cw - gap, pitch - (dense ? 0 : 5)};
            ++i;
        }
        return;
    }

    at.head = {X, 117, W, 20};
    const int cw = W * 29 / 100, lowTop = 306;
    int first = 0, second = 0, firstPage = -1, foot = DESIGN_W - 16;
    for (StudioSpot& it : at.spots) {
        if (it.kind == StudioSpotKind::MACRO) { const int w = (W - 24) / 3; it.r = {X + (it.row - 3) * (w + 12), 142, w, 120}; }
        else if (it.kind == StudioSpotKind::TABS && it.row == kStudioPartsRow) it.r = {X, 270, W, 22};
        else if (it.kind == StudioSpotKind::CONTROL) {
            if (firstPage < 0) firstPage = it.page;
            const bool left = it.page == firstPage;
            int& row = left ? first : second;
            it.r = {X + (left ? 0 : cw), lowTop + row++ * 24, (at.low == 1 ? cw : 2 * cw) - 8, 24};
        }
    }
    at.plot = {X + 2 * cw + 4, lowTop, W - 2 * cw - 4, 115};
    // The last line: A / B and the output as drawn, then what the drawing leaves out, from the right.
    for (auto it = at.spots.rbegin(); it != at.spots.rend(); ++it) {
        if (it->page >= 0 || it->kind == StudioSpotKind::TABS || it->row == 1 || it->row == 2 || it->row == kStudioAdvancedRow) continue;
        if (it->compare) { it->r = {X, 426, 56, 22}; continue; }
        const int w = it->row == kStudioEngineRow ? 230 : 80;
        it->r = {foot -= w, 426, w, 22};
        foot -= 8;
    }
    at.out = {X + 64, 426, foot - 8 - X - 64, 22};
}

void TransitTheme::pad(Canvas& c, const DxLook& l, const Rect& r, int x, int y, int track) const {
    const transit::Pen p(c, l);
    const Argb k = p.tk(track);
    p.rr(r.x, r.y, r.w, r.h, 8, p.pan);
    for (int i = 1; i < 4; ++i) {
        p.r(r.x + 8 + i * (r.w - 16) / 4, r.y + 8, 1, r.h - 16, p.dim);
        p.r(r.x + 8, r.y + 8 + i * (r.h - 16) / 4, r.w - 16, 1, p.dim);
    }
    p.track({{double(r.x + 8), double(y)}, {double(r.x + r.w - 9), double(y)}}, 3, k);
    p.track({{double(x), double(r.y + 8)}, {double(x), double(r.y + r.h - 9)}}, 3, k);
    p.stop(x, y, 7, p.ink, 4, p.bg);
}

}  // namespace pt::ui
