// SPDX-License-Identifier: GPL-3.0-or-later
// The synth picker's lists (the synths by group, or a multi-engine synth's engines) for the themes that draw them
// themselves: what they show, and the layout TILES, FIELD, DESKTOP and TRANSIT share. A theme draws its own frame,
// header and hints, and says how its sound browser draws a row, the chosen group and "more this way".
#pragma once

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "ui/app_state.h"
#include "ui/canvas.h"
#include "ui/theme_dx.h"

namespace pt::ui {

struct SynthList {
    bool engines = false;
    std::string title, subtitle;            // "Synths" or the multi-engine synth; whom it is for
    std::vector<std::string> groups;        // empty beside the engines
    int group = 0;
    std::vector<int> ids;
    std::vector<std::string> names, notes;  // a row each; a note is "in use" or an engine's kind
    int cur = 0;
    std::string about, count;               // of the row under the cursor
    std::string keys;                       // what the buttons do
};
SynthList synth_list(const AppState& s);

struct SynthListLook {
    int left, right, top, pitch, rowH, textY;   // the page's edges; the first row
    Argb ink, soft, rule;
    std::function<std::pair<Argb, Argb>(int x, int y, int w, int h, bool cursor)> row;   // the ground; the name's and note's inks
    std::function<Argb(int x, int y, int w, int h)> group;                               // the chosen group's ground; its ink
    std::function<void(int n, char dir, int right, int y)> more;                         // the scroll tab, ending at `right`
};
void draw_synth_list(Canvas& c, const ThemeParts& p, const DxLook& l, const SynthList& v, const SynthListLook& k);

}  // namespace pt::ui
