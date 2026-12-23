// CLAVINET: the Hohner Clavinet D6 of ToneWerk's hybrid engine (Michi71, upstream/, GPL-3.0-or-later, version in
// upstream/COMMIT), as a TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// A short recorded attack crossfades into up to 48 computed modes per key that decay freely; the key-up drops the
// damper (the release is the clav's own). The bank (bank/clav.bank, 10.4 MB, "Lith's Realistic Clavinet", CC BY 3.0)
// is compiled in (synth.cmake); the voice is in clavinet.cpp, so ToneWerk's headers stay out of the other synths' way.
//   macro A  Hardness  the timbre of a softer or harder strike; centre = as stored
//   macro B  Decay     how long the strings ring; centre = as stored
//   macro C  Velocity  the strike's level and timbre; centre = as stored
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_clavinet {
const studio::FolderSynthInfo& info();
}
