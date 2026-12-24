// UNDERTOW: six subharmonic dividers (Subharmonicon / Trautonium style), Plaits Palette's Undertow engine (Lyle
// Mills, upstream/, MIT), as a TrackWerk folder synth on the Palette core (native/vendor/plaits_palette).
// Adapter: GPL-3.0-or-later.
//
// The note's pitch and five integer undertones under it (1/2 .. 1/6), mixed by a registration: deep basses and
// organ-like stops. Held: it sounds while the note does (Trigger = Strike pings the low-pass gate instead).
//   macro A  Register  five registrations, crossfaded
//   macro B  Colour    each divider's wave: triangle, saw, then narrowing pulse
//   macro C  Depth     the anchor against the undertones
//   Stretch (knob)     the deep end of the lattice contracts or expands (slow beating); centre: exact integers
//   Out / Aux          OUT; AUX is the lattice without its anchor, dividers in alternating polarity (hollow)
#pragma once
#include "vendor/plaits_palette/palette_folder.h"

namespace tw_synth_undertow {

struct Engine {
    static constexpr const char* name = "UNDERTOW";
    static constexpr const char* macros[3] = {"Register", "Colour", "Depth"};
    static constexpr const char* twist = "Stretch";
    static constexpr bool struck = false, strike = false, enveloped = false;
    static constexpr std::size_t kHostBytes = 1024;
    //                                         macros A B C       twist acc  trig decay colour aux
    static constexpr tw_palette::Preset presets[] = {
        {"Undertone Organ", {128, 128, 128}, {128, 204, 192, 128, 128, 0}},
        {"Deep Bass",       {0, 60, 80},     {128, 204, 192, 128, 128, 0}},
        {"Trautonium",      {190, 200, 150}, {128, 204, 192, 128, 128, 0}},
        {"Subharmonicon",   {255, 160, 200}, {128, 204, 192, 128, 128, 0}},
        {"Soft Flutes",     {100, 20, 110},  {128, 204, 192, 128, 128, 0}},
        {"Pulse Lattice",   {160, 255, 180}, {128, 204, 192, 128, 128, 0}},
        {"Beating Drone",   {220, 120, 180}, {225, 204, 192, 128, 128, 0}},
        {"Hollow Lattice",  {128, 128, 128}, {128, 204, 192, 128, 128, 255}},
        {"Shrunk Lattice",  {200, 90, 170},  {30, 204, 192, 128, 128, 0}},
        {"Struck Bass",     {30, 140, 90},   {128, 204, 64, 110, 100, 0}},
        {"Pluck Organ",     {128, 128, 128}, {128, 204, 64, 80, 160, 0}},
        {"Saw Stack",       {190, 128, 220}, {128, 204, 192, 128, 128, 0}},
    };
    static void construct(void* memory);
    static void start(void* host);
    static void render(void* host, float* out, int frames, float hz, const tw_palette::Settings& s);
};

inline const studio::FolderSynthInfo& info() { return tw_palette::folder_info<Engine>(); }

}  // namespace tw_synth_undertow
