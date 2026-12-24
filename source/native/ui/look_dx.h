#pragma once

// The new look as settings and as the old Theme (specs/themes.md): which theme, palette, side; and the
// earlier `Theme` derived from a palette, so the screens not yet redrawn (TABLE, GROOVE, ...) wear the colours.

#include "ui/modules/settings_editor.h"
#include "ui/theme.h"
#include "ui/theme_dx.h"

namespace pt::ui {

// The look the settings describe. `wide` follows the canvas.
DxLook make_look(const SettingsValues& v);
DxLook default_look();
// The earlier modules' colours for a palette.
Theme  theme_from_look(const DxLook& l, VisualizerType viz);
// WCAG contrast of two colours, for the picker and the checks.
float  contrast_ratio(Argb a, Argb b);

}  // namespace pt::ui
