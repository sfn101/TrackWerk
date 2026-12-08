// SCANNED: scanned synthesis, Plaits Palette's Scanned engine (Lyle Mills, upstream/, MIT), as a TrackWerk folder
// synth on the Palette core (native/vendor/plaits_palette). Adapter: GPL-3.0-or-later.
//
// A ring of 64 masses on springs, read out at the note's pitch as a wavetable that slowly breathes and morphs:
// evolving pads, drones, glassy keys. Held: with Trigger = Free run (the default) noise keeps pushing the string;
// Strike hits it once per note and the low-pass gate closes behind it.
//   macro A  Hammer  the shape the string is struck or pushed into: bump, sine, triangle, saw, square, pulse, noise
//   macro B  Timbre  the mass profile, a warp of the scan path, the readout toward its slope
//   macro C  Ring    left half: how long the string rings; right half: stiffening and sine wavefolding
//   Speed (knob)     how fast the string moves (6 octaves; centre: the stock rate)
//   Out / Aux        OUT; AUX is the string's raw slope
#pragma once
#include "vendor/plaits_palette/palette_folder.h"

namespace tw_synth_scanned {

struct Engine {
    static constexpr const char* name = "SCANNED";
    static constexpr const char* macros[3] = {"Hammer", "Timbre", "Ring"};
    static constexpr const char* twist = "Speed";
    static constexpr bool struck = false, strike = false, enveloped = false;
    static constexpr std::size_t kHostBytes = 2048;
    //                                         macros A B C       twist acc  trig decay colour aux
    static constexpr tw_palette::Preset presets[] = {
        {"Breathing Pad",  {60, 100, 40},   {128, 204, 192, 128, 128, 0}},
        {"Glass Keys",     {100, 80, 30},   {128, 204, 64, 140, 180, 0}},
        {"Drone Strings",  {150, 150, 70},  {128, 204, 192, 128, 128, 0}},
        {"Noise Wind",     {250, 120, 80},  {128, 204, 192, 128, 128, 0}},
        {"Folded Edge",    {120, 160, 200}, {128, 204, 192, 128, 128, 0}},
        {"Slow Morph",     {80, 60, 20},    {60, 204, 192, 128, 128, 0}},
        {"Fast Shimmer",   {110, 120, 50},  {210, 204, 192, 128, 128, 0}},
        {"Bell Strike",    {30, 200, 20},   {128, 230, 64, 180, 200, 0}},
        {"Thud",           {128, 128, 120}, {128, 204, 64, 60, 90, 0}},
        {"Slope Read",     {128, 128, 60},  {128, 204, 192, 128, 128, 255}},
        {"Square Hammer",  {170, 40, 35},   {128, 204, 192, 128, 128, 0}},
        {"Plucked Ring",   {60, 140, 10},   {150, 204, 64, 200, 150, 0}},
    };
    static void construct(void* memory);
    static void start(void* host);
    static void render(void* host, float* out, int frames, float hz, const tw_palette::Settings& s);
};

inline const studio::FolderSynthInfo& info() { return tw_palette::folder_info<Engine>(); }

}  // namespace tw_synth_scanned
