// VECTOR: the Sequential Prophet VS from Michi71's PicoVintageSynthCollection (PicoFaceVS, upstream/,
// GPL-3.0-or-later, commit in upstream/COMMIT), as a TrackWerk folder synth (studio/folder_synth.h): four waves mixed
// by a point that moves (the mix envelope, the LFO and macros B / C). Adapter (pico_vs.cpp): GPL-3.0-or-later.
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_pico_vs {
const studio::FolderSynthInfo& info();
}  // namespace tw_synth_pico_vs
