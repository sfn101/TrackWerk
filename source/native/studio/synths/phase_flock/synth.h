// PHASE FLOCK: seven oscillators that pull each other into sync (a Kuramoto coupling), Plaits Palette's Phase
// Flock engine (Lyle Mills, upstream/, MIT), as a TrackWerk folder synth on the Palette core
// (native/vendor/plaits_palette). Adapter: GPL-3.0-or-later.
//
// Detuned like a supersaw; the coupling pulls them from a wide chorus into one focused wave, or splits them into
// 2-4 clusters (the octaves, fifths and their harmonics). Pads that drift into unison, thick leads and basses.
// Held: it sounds while the note does (Trigger = Strike pings the low-pass gate instead).
//   macro A  Spread  the detune, and the random life that keeps the flock moving
//   macro B  Pull    the coupling: free, captured, then locked tight into one wave
//   macro C  Groups  1 to 4 clusters
//   Wave (knob)      triangle, saw (centre), square
//   Out / Aux        OUT; AUX is the same seven phases as sines
#pragma once
#include "vendor/plaits_palette/palette_folder.h"

namespace tw_synth_phase_flock {

struct Engine {
    static constexpr const char* name = "PHASE FLOCK";
    static constexpr const char* macros[3] = {"Spread", "Pull", "Groups"};
    static constexpr const char* twist = "Wave";
    static constexpr bool struck = false, strike = false, enveloped = false;
    static constexpr std::size_t kHostBytes = 1024;
    //                                         macros A B C       twist acc  trig decay colour aux
    static constexpr tw_palette::Preset presets[] = {
        {"Flock Pad",      {160, 60, 0},    {128, 204, 192, 128, 128, 0}},
        {"Unison Lead",    {100, 200, 0},   {128, 204, 192, 128, 128, 0}},
        {"Wide Detune",    {255, 0, 0},     {128, 204, 192, 128, 128, 0}},
        {"Octave Flock",   {160, 150, 128}, {128, 204, 192, 128, 128, 0}},
        {"Fifth Swarm",    {170, 150, 200}, {128, 204, 192, 128, 128, 0}},
        {"Four Clusters",  {180, 160, 255}, {128, 204, 192, 128, 128, 0}},
        {"Triangle Choir", {140, 90, 0},    {0, 204, 192, 128, 128, 0}},
        {"Square Bass",    {40, 220, 0},    {255, 204, 192, 128, 128, 0}},
        {"Sine Flock",     {160, 60, 0},    {128, 204, 192, 128, 128, 255}},
        {"Pluck Flock",    {120, 140, 0},   {128, 204, 64, 90, 140, 0}},
        {"Drifting Pulse", {210, 110, 60},  {200, 204, 192, 128, 128, 0}},
    };
    static void construct(void* memory);
    static void start(void* host);
    static void render(void* host, float* out, int frames, float hz, const tw_palette::Settings& s);
};

inline const studio::FolderSynthInfo& info() { return tw_palette::folder_info<Engine>(); }

}  // namespace tw_synth_phase_flock
