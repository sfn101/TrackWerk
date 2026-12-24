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

}  // namespace pt::ui
