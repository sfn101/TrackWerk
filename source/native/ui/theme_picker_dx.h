#pragma once

// SETTINGS > THEME (specs/themes.md, "The theme picker"): the six themes as cards, then the choices each
// theme remembers. Every change shows at once; A keeps it, B puts back what was there.

#include "ui/canvas.h"
#include "ui/modules/settings_editor.h"

namespace pt::ui {

struct AppState;

enum ThemePickerRow { PICK_THEME, PICK_PALETTE, PICK_FONT, PICK_SIZE, PICK_SIDE, PICK_PATTERN, PICK_REVERSE, PICK_COLORS, PICK_EARLIER, PICK_ROWS };
inline constexpr int PICK_COLOR_ROWS = 14;   // thirteen colours, then RANDOM, SAVE, LOAD

struct ThemePickerState {
    bool isOpen = false;
    int  row = PICK_THEME;
    bool colors = false;                     // the COLOURS page, over the cards
    int  colorRow = 0, colorColumn = 0;      // column: R G B, or RANDOM SAVE LOAD
    uint32_t seed = 1;                       // RANDOM's, and the pictures' stamp: set at each opening
    LookValues before;                       // what B puts back
};

void open_theme_picker(AppState& s, uint32_t seed);
void theme_picker_undo(AppState& s);
// Shows a look: 0..5, or LOOK_OLD for the earlier theme as it was.
void apply_look(AppState& s, int look);
void theme_picker_step(AppState& s, int by);            // LEFT / RIGHT on the cursor's row
void theme_picker_color(AppState& s, int by);           // A + D-pad on a colour
void theme_picker_random(AppState& s);
void theme_picker_use_theme(AppState& s, const Theme& loaded);   // a loaded .ptt becomes the theme's colours

void draw_theme_picker(Canvas& c, const AppState& s);

}  // namespace pt::ui
