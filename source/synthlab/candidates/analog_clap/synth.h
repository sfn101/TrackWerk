// ANALOG CLAP: the TR-808's handclap, Plaits Palette's Clap engine (Dylan Bolink, upstream/, MIT), as a TrackWerk
// folder synth on the Palette core (native/vendor/plaits_palette). Adapter: GPL-3.0-or-later.
//
// A burst of gated noise through a wide band: four slaps about 10 ms apart and a room tail behind them. The note
// places the band (C4 = the 808's), so the clap is tuned by the note. Struck: it decays on its own.
//   macro A  Hands   how many hands, 1..7 (centre: the 808's four)
//   macro B  Tone    the band's width around its centre
//   macro C  Room    each slap's length and the room tail, short to long
//   Spread (knob)    below centre the slaps tighten (10 ms down to 4 ms); above, hands clap not quite together
//   Trigger          Strike: one clap per note; Free run: claps keep coming at random (Hands is then the density)
//   Out / Aux        OUT; AUX is the hands alone (no room), the band's top an octave up
#pragma once
#include "vendor/plaits_palette/palette_folder.h"

namespace tw_synth_analog_clap {

struct Engine {
    static constexpr const char* name = "ANALOG CLAP";
    static constexpr const char* macros[3] = {"Hands", "Tone", "Room"};
    static constexpr const char* twist = "Spread";
    static constexpr bool struck = true, strike = true, enveloped = true;
    static constexpr std::size_t kHostBytes = 1024;
    //                                         macros A B C       twist acc  trig decay colour aux
    static constexpr tw_palette::Preset presets[] = {
        {"808 Clap",     {128, 128, 128}, {128, 204, 64, 128, 128, 0}},
        {"Tight Clap",   {128, 150, 70},  {40, 204, 64, 128, 128, 0}},
        {"Snap",         {0, 170, 40},    {128, 220, 64, 128, 128, 0}},
        {"Two Hands",    {40, 128, 100},  {150, 204, 64, 128, 128, 0}},
        {"Loose Crowd",  {220, 128, 160}, {235, 204, 64, 128, 128, 0}},
        {"Big Room",     {150, 110, 235}, {150, 204, 64, 128, 128, 0}},
        {"Dark Clap",    {128, 60, 150},  {128, 204, 64, 128, 128, 0}},
        {"Bright Clap",  {128, 215, 110}, {110, 204, 64, 128, 128, 0}},
        {"Dry Hands",    {128, 128, 128}, {128, 204, 64, 128, 128, 255}},
        {"Soft Clap",    {128, 90, 128},  {160, 110, 64, 128, 128, 0}},
        {"Applause",     {200, 128, 140}, {230, 180, 192, 128, 128, 0}},
    };
    static void construct(void* memory);
    static void start(void* host);
    static void render(void* host, float* out, int frames, float hz, const tw_palette::Settings& s);
};

inline const studio::FolderSynthInfo& info() { return tw_palette::folder_info<Engine>(); }

}  // namespace tw_synth_analog_clap
