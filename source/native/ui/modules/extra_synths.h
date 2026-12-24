#pragma once

// SETTINGS > EXTRA SYNTHS: the synths kept out of the app's lists, each added or removed with A.

#include <vector>

#include "ui/canvas.h"
#include "ui/theme.h"

namespace pt::ui {

struct ExtraSynthsState {
    bool isOpen = false;
    int  cursor = 0;
};

// Every extra synth's model number, in order.
const std::vector<int>& extra_synth_models();

void draw_extra_synths(Canvas& c, const ExtraSynthsState& s, const std::vector<int>& added, const Theme& t);

}  // namespace pt::ui
