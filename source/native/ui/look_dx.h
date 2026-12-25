#pragma once

// The new look as settings and as the old Theme (specs/themes.md): which theme, palette, side; and the
// earlier `Theme` derived from a palette, so the screens not yet redrawn (TABLE, GROOVE, ...) wear the colours.

#include "ui/modules/settings_editor.h"
#include "ui/theme.h"
#include "ui/theme_dx.h"

namespace pt::ui {

// The look the settings describe. `wide` follows the canvas.
DxLook make_look(const SettingsValues& v);
// The track whose colour lights the screen (POCKET); the layout sets it before each frame (UI thread only).
void   set_look_track(int track);
DxLook default_look();
// The earlier modules' colours for a palette.
Theme  theme_from_look(const DxLook& l, VisualizerType viz);
// WCAG contrast of two colours, for the picker and the checks.
float  contrast_ratio(Argb a, Argb b);

// The fonts a palette or the picker names: 0..16 the earlier faces, then the smooth ones.
int dx_font_count();
const char* dx_font_name(int font);

// Changed colours: ground, panel, text, label, empty, tracks 1-8, as settings.json and `.ptt` keep them.
inline constexpr int LOOK_COLORS = 13;
void      colors_of_palette(const PaletteDx& p, Argb (&out)[LOOK_COLORS]);
PaletteDx palette_from_colors(const Argb (&from)[LOOK_COLORS], int font);
// A theme file's colours; an earlier `.ptt` gives those it has, `base` the rest.
void      colors_of_theme(const Theme& t, const PaletteDx& base, Argb (&out)[LOOK_COLORS]);
// RANDOM: a new readable palette; `seed` moves on.
PaletteDx roll_palette(uint32_t& seed);

}  // namespace pt::ui
