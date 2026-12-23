// ORGAN: the Yamaha reface YC drawbar organ from Michi71's PicoVintageSynthCollection (PicoFaceYC, upstream/,
// GPL-3.0-or-later, commit in upstream/COMMIT), as a TrackWerk folder synth (studio/folder_synth.h). Five organs:
// tonewheel (H), Vox (V), Farfisa (F), Ace Tone (A), Yamaha (Y). Adapter (pico_yc.cpp): GPL-3.0-or-later.
//
// Only info() is declared here: the engine's header-only tables (yc_lut_data.h, 190 KB of source) stay in one file.
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_pico_yc {
const studio::FolderSynthInfo& info();
}  // namespace tw_synth_pico_yc
