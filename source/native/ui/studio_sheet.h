#pragma once

// The Studio's SYNTH page in the new look: what stands on it, where, and how the cursor moves through it
// (specs/themes.md, "Moving around the Studio"). The drawing (screens_dx_studio.cpp), the D-pad, the
// shoulder keys and the touch pad all read the same layout.

#include <string>
#include <vector>

#include "ui/app_state.h"
#include "ui/buttons.h"
#include "ui/theme_dx.h"

namespace pt::ui {

// Rows of `studioRow` that are no setting (kStudioEngineRow is 100).
inline constexpr int kStudioTabsRow = 101;       // simple: the Studio's tabs; advanced: the synth's tabs
inline constexpr int kStudioPartsRow = 102;      // simple: FILTER / AMP / RACK / XY PAD; advanced: the part names
inline constexpr int kStudioAdvancedRow = 103;   // ADVANCED / SIMPLE

// Every setting of the synth, by tab and by part. A setting's address (page, row) is the one the simple
// pages use, so editing, help and pickers are the same in both views. Each tab has its own list of parts:
// the operators or partials, the tones of a two-tone synth, or none.
struct StudioSheet {
    struct Part {
        std::string name;
        bool on = true;
        unsigned feeds = 0;             // bit n = it modulates part n
        std::string pair;               // on the first of two joined parts: what joins them ("Upper: ring")
        int onControl = -1, onBit = -1; // what A on the name flips: a control of studio/big_synth.h, or one bit of it
    };
    struct Setting { std::string label; int page, row, tab, part, key; };    // part -1: the whole synth; key: the same setting in every part
    std::vector<std::string> tabs;
    std::vector<std::vector<Part>> parts;    // by tab; empty: that tab is of the whole synth
    std::vector<Setting>     settings;
};
StudioSheet studio_sheet(const AppState& s);

enum class StudioSpotKind { TABS, FIELD, BUTTON, MACRO, KNOB, CONTROL };
struct StudioSpot { StudioSpotKind kind; int page, row; bool compare; Rect r; int setting; };   // setting: index in the sheet, or -1
struct StudioLayout {
    StudioSheet sheet;
    std::vector<StudioSpot> spots;
    Rect head{}, plot{}, parts{};   // the simple view's heading line; the curves; the part names with their links
    int  top = 0, low = 0;          // simple: the page of big knobs, and the lower tab
    int  tab = 0, part = 0;         // advanced; the part is one of this tab's
    Rect out{};                     // a theme's own place for the output bar; none: after the last spot
    int  plotGap = 0;               // between two curves; 0: the usual
    bool sample = false;            // no synth in the slot: only its rack
};
// The synth's and the sound's names as the page shows them.
std::string  studio_model_text(const AppState& s);
std::string  studio_preset_text(const AppState& s);
StudioLayout studio_layout(const AppState& s);
int  studio_spot_at(const AppState& s, const StudioLayout& at);   // the spot under the cursor, or -1

// The new look draws and steers this page (not Sample Granular, which keeps its own).
bool studio_sheet_active(const AppState& s);
void studio_sheet_open(AppState& s);                       // a synth was opened: back to the simple view
void studio_sheet_navigate(AppState& s, Button direction);  // the D-pad (the Studio's own tabs are the caller's)
void studio_sheet_page(AppState& s, int direction);         // R + LEFT / RIGHT
void studio_sheet_part(AppState& s, int direction);         // B + LEFT / RIGHT, advanced
void studio_sheet_advanced(AppState& s, bool on);           // the button, and B back
void studio_sheet_show(AppState& s, int page, int row);     // advanced: the cursor on that setting, its tab and part shown
bool studio_sheet_toggle(const AppState& s, int& control, int& bit);   // A on a part's name: what it flips
bool studio_pad_rect(const AppState& s, Rect& r);           // the XY pad (or frog stage), when it is shown

}  // namespace pt::ui
