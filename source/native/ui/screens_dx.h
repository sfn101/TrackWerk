#pragma once

// The new look's screens (specs/themes.md): what each shows, drawn through the theme's parts
// (ui/theme_dx.h). Themes change how, never what.

#include "ui/app_state.h"
#include "ui/canvas.h"
#include "ui/help_text.h"
#include "ui/modules/midi_map_editor.h"
#include "ui/modules/midi_settings.h"
#include "ui/modules/project_editor.h"
#include "ui/modules/settings_editor.h"
#include "ui/theme_dx.h"

namespace pt::ui {

// Draws SONG, CHAIN or PHRASE in the look chosen in settings (anything but LOOK_OLD) and returns true.
// Other screens return false: the caller draws them as before (in colours taken from the palette).
bool draw_screen_dx(Canvas& c, const AppState& s);

// ui/screens_dx_rest.cpp. The full help scrolls in rows: `help_full_max_dx` is how far.
int  help_full_max_dx(const AppState& s);
void draw_help_full_dx(Canvas& c, const AppState& s);
void draw_sample_range_dx(Canvas& c, const AppState& s);
void draw_first_beat_dx(Canvas& c, const AppState& s);
void draw_splash_dx(Canvas& c, const AppState& s);
void draw_attract_dx(Canvas& c, const AppState& s, uint64_t ms);
void draw_resample_mark_dx(Canvas& c, const AppState& s);

// The SONG screen in a given look, whatever screen is open: the theme picker's small pictures.
void draw_song_dx(Canvas& c, const AppState& s, const DxLook& l);

// SETTINGS, PROJECT, MIDI, the file lists and the dialogs (ui/screens_dx_settings.cpp).
void draw_settings_dx(Canvas& c, const AppState& s, const SettingsState& state);
void draw_project_dx(Canvas& c, const AppState& s, const ProjectState& state);
void draw_midi_dx(Canvas& c, const AppState& s, const MidiState& state);
void draw_midi_map_dx(Canvas& c, const AppState& s, const MidiMapState& state);
void draw_files_dx(Canvas& c, const AppState& s);
// The render dialog, the keyboard and the questions, over any screen. False in the earlier look: not drawn.
bool draw_dialogs_dx(Canvas& c, const AppState& s);
// EXTRA SYNTHS and AUDIO DRIVERS, over anything, the Studio too. False in the earlier look: not drawn.
bool draw_lists_dx(Canvas& c, const AppState& s);

// The sampler with its boxes (ui/screens_dx_sampler.cpp).
void draw_sampler_dx(Canvas& c, const AppState& s);

// The sound browser (ui/screens_dx_sounds.cpp). False when it is not open or the look is the earlier one.
bool draw_sounds_dx(Canvas& c, const AppState& s);
// Its rows in `tab`, valid until the next call (ui/studio_view.cpp).
const std::vector<SoundEntry>& browser_rows(const AppState& s, SoundTab tab);

// Every page of the Studio, with its help and pickers (ui/studio_pages_dx.h); false in the earlier look.
bool draw_studio_dx(Canvas& c, const AppState& s);

// The bottom line of a tracker screen (`chord`: a held CHD's notes, or ""), and a slow load's strip.
// A message slides in from the side as it fades up; an error shakes. `line`: how much of the line under it is left.
struct StatusMotion { int dx = 0; float in = 1.f, line = 0.f; };
void draw_status_dx(Canvas& c, const AppState& s, const std::string& chord, const StatusMotion& motion);
void draw_loading_dx(Canvas& c, const AppState& s);

// Pickers held open, the quick help and the line under a help view (ui/screens_dx_overlays.cpp).
void draw_pickers_dx(Canvas& c, const AppState& s);
void draw_help_panel_dx(Canvas& c, const AppState& s, HelpTopic topic);
void draw_help_strip_dx(Canvas& c, const AppState& s);

}  // namespace pt::ui
