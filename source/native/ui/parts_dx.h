#pragma once

// Small pieces the full-width screens and lists of the new look share (settings, project, files, dialogs,
// sampler, sounds), built from the theme's parts so a theme restyles them with the rest.
// Text heights: a small text (size 12) is 10 px of ink from its y down, the others 15.

#include <string>
#include <vector>

#include "ui/app_state.h"
#include "ui/canvas.h"
#include "ui/theme_dx.h"

namespace pt::ui {

// What every one of these screens draws with. Building one sets the palette's font on the canvas.
struct Dx {
    Canvas& c;
    DxLook l;
    const ThemeParts& p;
    int  text(const std::string& s, int x, int y, Argb ink, int size = 12) const { return p.text(c, l, s, x, y, ink, size); }
    int  width(const std::string& s, int size = 12) const { return p.text_width(l, s, size); }
    Argb ink() const { return ground_ink(l.pal); }
};
Dx dx_begin(Canvas& c, const AppState& s);

// The top line of a full-width screen: tempo, play mark, small text after the title. Safe without a project.
SidebarInfo top_line(const AppState& s, const std::string& subtitle);

// Adds the track names and the current track's steps to `si` (its currentTrack is set).
void dx_live(const AppState& s, SidebarInfo& si);

// `s` as it is, or its start and ".." when it is wider than `w`; `head` keeps the end instead.
std::string dx_fit(const Dx& d, const std::string& s, int w, int size = 12, bool head = false);
// `s` broken between words into lines no wider than `w`.
std::vector<std::string> dx_wrap(const ThemeParts& p, const DxLook& l, const std::string& s, int w);
// A red that reads as text on `under`.
Argb red_on(Argb under);
// Text in the middle of the height `h`, at the left (0), centre (1) or right (2) of the width, shortened to fit.
void dx_label(const Dx& d, const std::string& s, int x, int y, int w, int h, Argb ink, int align = 0, int size = 12);
// Something A does: an outlined box, filled in the colour `fill` under the cursor.
void dx_button(const Dx& d, const std::string& s, int x, int y, int w, int h, bool cursor, Argb fill);
// A value the cursor can stand on: a block in the colour of `track` round it.
void dx_value(const Dx& d, const std::string& s, int x, int y, int w, bool cursor, Argb ink, int track = 0);
// A row of tabs on a line, the open one underlined. Returns the height used.
int  dx_tabs(const Dx& d, const std::vector<std::string>& names, int open, int x, int y, int w, Argb mark);
// The scroll tabs of a list (`shown` of `total` from `first`): the numbers just above and below it.
void dx_more(const Dx& d, int first, int shown, int total, int right, int topY, int bottomY);

// A card in the middle of a dimmed screen; the returned rectangle is what its title leaves.
Rect dx_card(const Dx& d, int w, int h, const std::string& title);
// The small text beside a full-width title: ".." where it would run into the tempo.
std::string dx_subtitle(const Dx& d, const AppState& s, const std::string& title, int track, const std::string& text);
// A key of a card: on the ground's colour, filled under the cursor.
void dx_key(const Dx& d, const std::string& s, int x, int y, int w, int h, bool cursor, int size = 12, int track = 0);
// A card that asks: the answers in a row, `on` the one under the cursor (-1: each names its button).
void dx_question(const Dx& d, const std::string& question, const std::vector<std::string>& answers, int on);
// Key names in words ("R+RIGHT"): an arrow would look like a play mark.
std::string dx_keys(std::string s);

}  // namespace pt::ui
