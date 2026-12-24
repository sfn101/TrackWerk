#pragma once

// The new look's screens (specs/themes.md): what each shows, drawn through the theme's parts
// (ui/theme_dx.h). Themes change how, never what.

#include "ui/app_state.h"
#include "ui/canvas.h"

namespace pt::ui {

// Draws SONG, CHAIN or PHRASE in the look chosen in settings (anything but LOOK_OLD) and returns true.
// Other screens return false: the caller draws them as before (in colours taken from the palette).
bool draw_screen_dx(Canvas& c, const AppState& s);

// The Studio's SYNTH page (ui/studio_sheet.h); false for its other pages, its help and its pickers.
bool draw_studio_dx(Canvas& c, const AppState& s);

}  // namespace pt::ui
