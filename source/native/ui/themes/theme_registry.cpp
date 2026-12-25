// The six themes and the palettes a picker offers. Nobody writing one theme edits this file.

#include "ui/theme_dx.h"
#include "ui/themes/theme_line.h"

namespace pt::ui {

const ThemeParts& theme_tiles();
const ThemeParts& theme_field();
const ThemeParts& theme_pocket();
const ThemeParts& theme_desktop();
const ThemeParts& theme_transit();

const ThemeParts& theme_parts(ThemeKind kind) {
    static const LineTheme line;
    switch (kind) {
        case ThemeKind::TILES:   return theme_tiles();
        case ThemeKind::FIELD:   return theme_field();
        case ThemeKind::POCKET:  return theme_pocket();
        case ThemeKind::DESKTOP: return theme_desktop();
        case ThemeKind::TRANSIT: return theme_transit();
        default:                 return line;
    }
}

const char* theme_name(ThemeKind kind) { return theme_parts(kind).name(); }

// The palettes a picker offers: ui/palettes_dx.h (the first six are the theme defaults).
int              palette_count() { return kPaletteDxCount; }
const PaletteDx& palette_at(int index) { return kPalettesDx[index < 0 ? 0 : index >= kPaletteDxCount ? kPaletteDxCount - 1 : index]; }

void ThemeParts::page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const {
    const ScreenMap& m = side.map;
    const int edge = l.px(6), cw = (r.w - 2 * edge) / ScreenMap::COLS, ch = r.h / ScreenMap::ROWS;   // edge: an arrow's room
    for (int row = 0; row < ScreenMap::ROWS; ++row)
        for (int col = 0; col < ScreenMap::COLS; ++col) {
            const std::string& s = m.label[row][col];
            if (s.empty()) continue;
            const bool lit = row == m.litRow && col == m.litCol, main = row == ScreenMap::MAIN;
            const int w = text_width(l, s, 12);
            const int x = r.x + edge + col * cw + (cw - w) / 2 + (!main && s.size() == 1 ? l.px(4) : 0);   // the pool's I clears PL
            text(c, l, s, x, r.y + row * ch + l.px(2), lit || main ? ground_ink(l.pal) : l.label_ink(), 12);
            if (lit) c.fill_rect(x, r.y + row * ch + l.px(15), w, l.px(3), l.track(side.currentTrack < 0 ? 0 : side.currentTrack));
        }
    // Open arrows, level with the main row's letters: more of it is hidden that way.
    const int mid = r.y + ScreenMap::MAIN * ch + l.px(7), a = l.px(4);
    for (int o = 0; o < 2; ++o) {
        const int lx = r.x + o, rx = r.x + r.w - 1 - o;
        if (m.left)  { c.line(lx + a, mid - a, lx, mid, l.label_ink()); c.line(lx, mid, lx + a, mid + a, l.label_ink()); }
        if (m.right) { c.line(rx - a, mid - a, rx, mid, l.label_ink()); c.line(rx, mid, rx - a, mid + a, l.label_ink()); }
    }
}

}  // namespace pt::ui
