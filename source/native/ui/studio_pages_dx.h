#pragma once

// What the Studio's pages of the new look share (screens_dx_studio*.cpp): the top line, the row of Studio
// tabs, wrapped and shortened text, and the one line at the foot. Not for other code.

#include <string>
#include <vector>

#include "ui/app_state.h"
#include "ui/canvas.h"
#include "ui/theme_dx.h"

namespace pt::ui {

Argb part_ink(const DxLook& l, int part, int count);   // the colour of a synth's part, a voice, a kind of grain

std::string caps(std::string s);         // the old pages name things in mixed case, the new look has one case

struct StudioPage {
    static constexpr int TOP = 96, BOTTOM = 450;   // a page's settings and pictures stand between these

    Canvas& c;
    const AppState& s;
    DxLook l;
    const ThemeParts& p;
    int track, tint;   // the pointer's track (-1 none) and the colour index the page uses
    int x, w;          // left edge and width of what a page may fill

    // Draws the ground, the top line and, for a page of the Studio itself, the row of Studio tabs.
    StudioPage(Canvas& c, const AppState& s, const std::string& title, const std::string& subtitle, const std::string& page, bool tabs = true);

    Argb ink() const;
    std::string cut(std::string text, int room, int size = 12) const;   // ends in "..." when it does not fit
    // Words wrapped into `room`, at most `most` lines of 15 px; returns the y after the last one.
    std::vector<std::string> wrap(const std::string& text, int room, int size = 12) const;
    int  lines(const std::string& text, int x, int y, int room, int most, Argb ink) const;
    // The last line: what the page has to say, or its keys.
    void foot(const std::string& message, const std::string& keys) const;
    // "3 / 40" and the like at the right edge `right`.
    void right_text(const std::string& text, int right, int y, Argb ink) const;
    // A row of a list, 22 high: a filled bar under the cursor, `note` at its right end.
    void row(const std::string& text, const std::string& note, int x, int y, int w, bool cursor, bool current = false) const;
    // "more above / below" at the right edge of a list; side by side when `top` to `bottom` is one line.
    void more(int first, int shown, int count, int right, int top, int bottom) const;
    DxPlot output(const std::string& name) const;   // what sounds right now
};

// Each draws one page of the Studio and is called by draw_studio_page_dx (screens_dx_studio_tabs.cpp).
bool draw_studio_page_dx(Canvas& c, const AppState& s);
void draw_studio_lists_dx(Canvas& c, const AppState& s);      // models, engines; the section chooser
void draw_studio_help_dx(Canvas& c, const AppState& s);
void draw_drumlab_dx(Canvas& c, const AppState& s);
void draw_sources_dx(Canvas& c, const AppState& s);
void draw_harmony_dx(Canvas& c, const AppState& s);
void draw_track_rack_dx(Canvas& c, const AppState& s);   // TRACK RACK over MIXER, new looks only
bool draw_send_editor_dx(Canvas& c, const AppState& s);   // false in the earlier look
void draw_granular_dx(Canvas& c, const AppState& s);

}  // namespace pt::ui
