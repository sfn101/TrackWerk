// SPDX-License-Identifier: GPL-3.0-or-later
// The synths' pictures (specs/themes.md, "Synth icons"). The drawings are vectors in synth_icons_data.cpp (made by
// tools/icons/make_synth_icons.py): filled polygons on a 256 grid, drawn at the size asked, smooth edges. Their own colours are
// never shown: the theme restyles each (ThemeParts::icon_ink).
#pragma once

#include <vector>

#include "ui/theme_dx.h"

namespace pt::ui {

extern const unsigned kSynthIconAt[256];            // byte offset of a model's drawing in kSynthIconBlob, or 0xFFFFFFFF
extern const unsigned char kSynthIconBlob[];
extern const unsigned kSynthIconBlobSize;

bool synth_icon_exists(int model);
// The drawing of `model` fitted and centred in `r`, on `ground` (what ThemeParts::icon_frame returned). The painted picture is
// kept until the model, the size or the colours change. false: the model has no drawing, nothing was drawn.
bool draw_synth_icon(Canvas& c, const ThemeParts& p, const DxLook& l, int model, const Canvas::Rect& r, Argb ground);

// Where a list and its icon panel stand inside a width `w`: the panel on the right, the list on the left of it.
struct IconPanelLayout { int listW = 0, panelX = 0, panelW = 0; };
// `listMin`: the room the list's names need; the panel takes what is left (100 px up to 170 px square, 224 px wide).
IconPanelLayout icon_panel_layout(const DxLook& l, int w, int listMin);

}  // namespace pt::ui
