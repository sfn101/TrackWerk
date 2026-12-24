// OB POLY: the Oberheim OB-X voice from Michi71's PicoVintageSynthCollection (PicoFaceOB, upstream/, GPL-3.0-or-later,
// commit in upstream/COMMIT): OB-Xf's engine made light, as a TrackWerk folder synth (studio/folder_synth.h). In the
// Lab beside mda JX10 (poly shoot-out, batch 9); one is kept. Adapter (pico_ob.cpp): GPL-3.0-or-later.
//
// Only info() is declared here: OB-Xf's classes have global names (Voice, Filter, LFO, a juce:: shim), so they are
// compiled inside pico_ob.cpp, in namespace tw_obxf, out of every other synth's way.
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_pico_ob {
const studio::FolderSynthInfo& info();
}  // namespace tw_synth_pico_ob
