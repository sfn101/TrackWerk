#pragma once

// A palette of the six themes (specs/themes.md, "Palettes"): the colours every theme draws with.
// Cursor, playhead, warning and signal follow from these (theme_dx.h) unless a theme changes them.
// More palettes and fonts: ui/palettes_dx.h and ui/font_*.h (branch dx/theme-fonts).

#include <cstdint>

namespace pt::ui {

struct PaletteDx {
    const char* name;
    uint32_t ground;      // the bare screen
    uint32_t panel;       // a flat panel, a bar, a button
    uint32_t text;
    uint32_t label;       // names, headings
    uint32_t empty;       // empty cells, off values, rules
    uint32_t track[8];    // tracks 1-8; tracks 9-16 repeat them
    bool     light;       // a light ground: a track colour used as text is darkened
    int      font;        // FONT_DEFAULT = the smooth font of font_ui.h; others as font_*.h define them
};

inline constexpr int FONT_DEFAULT = 0;

// The default palette of each theme: LINE CHARCOAL, TILES CLAY, FIELD PLUM, POCKET POP, DESKTOP LAGOON, TRANSIT CITY.
inline constexpr PaletteDx kDefaultPalettes[6] = {
    {"CHARCOAL", 0xFF161719, 0xFF212327, 0xFFF6F3EC, 0xFFC3BDB2, 0xFF5D5A61,
     {0xFF62D9BB, 0xFF6FA0FF, 0xFFF7D774, 0xFFF58BB0, 0xFFC8B4FF, 0xFFFFA46E, 0xFF8FD8F2, 0xFFC5DE84}, false, FONT_DEFAULT},
    {"CLAY", 0xFF241D1B, 0xFF322926, 0xFFFBF0E4, 0xFFD8C2B0, 0xFF77625A,
     {0xFFE8957A, 0xFFEBC27C, 0xFFB4C48A, 0xFF86BFA9, 0xFF8DB4D2, 0xFFADA2D6, 0xFFD79BBE, 0xFFE8D9BE}, false, FONT_DEFAULT},
    {"PLUM", 0xFF1D1830, 0xFF2A2342, 0xFFF7F1FF, 0xFFC9BDE6, 0xFF6A5F8C,
     {0xFFFF9EB5, 0xFFFFBF86, 0xFFFFE08A, 0xFFA5E3B4, 0xFF86DDE0, 0xFF93B8FF, 0xFFC3A6FF, 0xFFF3A8E6}, false, FONT_DEFAULT},
    {"POP", 0xFF22252B, 0xFF2D3139, 0xFFF6F3EC, 0xFFBFC3CB, 0xFF6B7280,
     {0xFF7FD9C0, 0xFF93B5FF, 0xFFF5D77E, 0xFFF79DB8, 0xFFCBB8FF, 0xFFFFB183, 0xFF9ADCF3, 0xFFCDE291}, false, FONT_DEFAULT},
    {"LAGOON", 0xFF2C6E72, 0xFFF3EBDC, 0xFF20292B, 0xFF59605C, 0xFFAFA796,
     {0xFF7CCBB4, 0xFF8DB3EE, 0xFFEDC962, 0xFFEF94AC, 0xFFBAA5EB, 0xFFF2A372, 0xFF7FC5DD, 0xFFB4CB70}, true, FONT_DEFAULT},
    {"CITY", 0xFFFAF8F4, 0xFFECE8E0, 0xFF1D2230, 0xFF5A6072, 0xFFB9B6AE,
     {0xFFE8788A, 0xFFF09A5B, 0xFFE3B938, 0xFF4FB592, 0xFF45AFC4, 0xFF6690E6, 0xFF9A7FDC, 0xFFD673B4}, true, FONT_DEFAULT},
};

}  // namespace pt::ui
