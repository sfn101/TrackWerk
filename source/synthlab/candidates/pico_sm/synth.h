// SOLINA: the ARP Solina String Ensemble from Michi71's PicoVintageSynthCollection (PicoFaceSM, upstream/,
// GPL-3.0-or-later, commit in upstream/COMMIT), as a TrackWerk folder synth (studio/folder_synth.h).
// Adapter (pico_sm.cpp): GPL-3.0-or-later.
//
// Only info() is declared here: the engine's headers define macros (SAMPLING_RATE, I2S_BUFFER_WORDS...) that
// other Pico engines define too, so they stay inside pico_sm.cpp.
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_pico_sm {
const studio::FolderSynthInfo& info();
}  // namespace tw_synth_pico_sm
