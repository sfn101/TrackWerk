#pragma once

// The faint background patterns (specs/themes.md, "Background pattern"): drawn once per colour, then copied.

#include "ui/canvas.h"
#include "ui/theme_dx.h"

namespace pt::ui {

inline constexpr int PATTERN_COUNT = 9;   // 0 = NONE
const char* pattern_name(int pattern);

// The bare ground of a whole screen, with the look's pattern. Panels and cells are drawn over it.
void draw_ground(Canvas& c, const DxLook& l);

}  // namespace pt::ui
