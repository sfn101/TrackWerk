// ANALOG PERC: the TR-808's tuned percussion (toms, congas, rimshot, claves, cowbell), Plaits Palette's Analog
// Percussion engine (Dylan Bolink, upstream/, MIT), as a TrackWerk folder synth on the Palette core
// (native/vendor/plaits_palette). Adapter: GPL-3.0-or-later.
//
// Two decaying sine modes and a noise click; the 808's drums are points in one pitch / decay plane. The note is
// the fundamental. Struck: it decays on its own.
//   macro A  Click     the noise click's level (rimshot, claves)
//   macro B  Material  the second mode's level, then (past 55 %) a swing-VCA shaping toward the cowbell
//   macro C  Decay     4 to 200 cycles of the note (centre: 30)
//   Ratio (knob)       the second mode's pitch, 1 to 12 times the note (centre: 3.57, the 808 tom)
//   Trigger            Strike; Free run holds the modes as a drone (Decay is then its level)
//   Out / Aux          OUT; AUX is an octave-down strike on the same trigger
#pragma once
#include "vendor/plaits_palette/palette_folder.h"

namespace tw_synth_analog_perc {

struct Engine {
    static constexpr const char* name = "ANALOG PERC";
    static constexpr const char* macros[3] = {"Click", "Material", "Decay"};
    static constexpr const char* twist = "Ratio";
    static constexpr bool struck = true, strike = true, enveloped = true;
    static constexpr std::size_t kHostBytes = 1024;
    //                                         macros A B C       twist acc  trig decay colour aux
    static constexpr tw_palette::Preset presets[] = {
        {"808 Tom",      {40, 60, 150},   {128, 204, 64, 128, 128, 0}},
        {"Low Tom",      {30, 50, 190},   {128, 204, 64, 128, 128, 0}},
        {"Conga",        {70, 100, 90},   {128, 204, 64, 128, 128, 0}},
        {"Bongo",        {90, 110, 60},   {150, 204, 64, 128, 128, 0}},
        {"Rimshot",      {235, 120, 20},  {128, 220, 64, 128, 128, 0}},
        {"Claves",       {40, 20, 45},    {128, 204, 64, 128, 128, 0}},
        {"Cowbell",      {60, 255, 70},   {128, 204, 64, 128, 128, 0}},
        {"Wood Block",   {130, 150, 25},  {175, 204, 64, 128, 128, 0}},
        {"Bell Tom",     {20, 140, 200},  {205, 204, 64, 128, 128, 0}},
        {"Long Boom",    {0, 0, 235},     {128, 220, 64, 128, 128, 0}},
        {"Sub Tom",      {40, 60, 160},   {128, 204, 64, 128, 128, 128}},
        {"Metal Hit",    {150, 230, 50},  {235, 204, 64, 128, 128, 0}},
        {"Ring Drone",   {30, 120, 140},  {170, 204, 192, 128, 128, 0}},
    };
    static void construct(void* memory);
    static void start(void* host);
    static void render(void* host, float* out, int frames, float hz, const tw_palette::Settings& s);
};

inline const studio::FolderSynthInfo& info() { return tw_palette::folder_info<Engine>(); }

}  // namespace tw_synth_analog_perc
