#pragma once

// The new look's screens (specs/themes.md): what each shows, drawn through the theme's parts
// (ui/theme_dx.h). Themes change how, never what.

#include "ui/app_state.h"
#include "ui/canvas.h"
#include "ui/theme_dx.h"

namespace pt::ui {

// Draws SONG, CHAIN or PHRASE in the look chosen in settings (anything but LOOK_OLD) and returns true.
// Other screens return false: the caller draws them as before (in colours taken from the palette).
bool draw_screen_dx(Canvas& c, const AppState& s);

// The SONG screen in a given look, whatever screen is open: the theme picker's small pictures.
void draw_song_dx(Canvas& c, const AppState& s, const DxLook& l);

}  // namespace pt::ui
