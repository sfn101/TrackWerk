// The THEME PICKER (ui/theme_picker_dx.h), raised from SETTINGS > THEME. START and SELECT pass through.

#include "ui/dispatch/dispatch_common.h"

#include "ui/look_dx.h"

namespace pt::ui {

GestureResult InputDispatcher::theme_picker_layer(Gesture g) {
    ThemePickerState& e = s_.themePicker;
    if (g == Gesture::START || g == Gesture::SELECT) return GestureResult::PASS;
    const int up = g == Gesture::DPAD_UP ? -1 : g == Gesture::DPAD_DOWN ? 1 : 0;
    const int side = g == Gesture::DPAD_LEFT ? -1 : g == Gesture::DPAD_RIGHT ? 1 : 0;
    if (e.colors) {
        if (up) e.colorRow = (e.colorRow + up + PICK_COLOR_ROWS) % PICK_COLOR_ROWS;
        else if (side) e.colorColumn = (e.colorColumn + side + 3) % 3;
        else if (g == Gesture::A_UP) theme_picker_color(s_, 0x10);
        else if (g == Gesture::A_DOWN) theme_picker_color(s_, -0x10);
        else if (g == Gesture::A_RIGHT) theme_picker_color(s_, 1);
        else if (g == Gesture::A_LEFT) theme_picker_color(s_, -1);
        else if (g == Gesture::B) e.colors = false;
        else if (g == Gesture::A && e.colorRow == LOOK_COLORS) {
            if (e.colorColumn == 0) theme_picker_random(s_);
            else if (e.colorColumn == 1)
                open_qwerty(QwertyContext::THEME_SAVE, "MY COLOURS", "SAVE THEME:", fs_.themes_directory(), 20, true);
            else open_file_browser(AppState::BrowserPurpose::LOAD_THEME, browser_dir(BrowserDir::THEMES), {"ptt"});
        }
        return GestureResult::TAKEN;
    }
    if (up) {
        e.row = (e.row + up + PICK_ROWS) % PICK_ROWS;
        if (e.row == PICK_REVERSE && !make_look(s_.settings).lit) e.row += up;   // POCKET's own row
    }
    else if (side) theme_picker_step(s_, side);
    else if (g == Gesture::B) { theme_picker_undo(s_); close_theme_editor(); }
    else if (g == Gesture::A) {
        if (e.row == PICK_COLORS) {
            // A colour changes the theme on screen: from the earlier themes that is the picker's own.
            apply_look(s_, static_cast<int>(make_look(s_.settings).kind));
            e.colors = true;
        } else if (e.row == PICK_EARLIER) {
            apply_look(s_, LOOK_OLD);
            open_theme_editor();
        } else close_theme_editor();
    }
    return GestureResult::TAKEN;
}

}  // namespace pt::ui
