// MME: cross-modulation as a voice, on TrackWerk's own Mutable Instruments Warps (native/vendor/mutable/warps, Emilie
// Gillet, MIT). The idea is ChooChooTracker's MME voice (paiheulevrai/Choochootracker, MIT); its code isn't used: its
// ring, fold, logic and vocoder are its own compact re-makes of Warps, and we already carry Warps itself, so this voice
// plays the real thing (6x oversampled cross-modulation, the 20-band vocoder) and copies nothing. Adapter:
// GPL-3.0-or-later. The voice is in mme.cpp, so Warps' headers stay out of the other synths' way.
//
// Warps' internal oscillator is the carrier (input 1, at the note plus Interval); a second Warps oscillator, at the
// note, is the modulator (input 2). The module runs at its own 96 kHz and is brought down to 48 kHz by a half-band.
//   macro A  Algorithm  crossfade, fold, analog ring, digital ring, XOR, comparator .. vocoder (Warps' ALGORITHM)
//   macro B  Timbre     the algorithm's parameter (Warps' TIMBRE); centre = as stored
//   macro C  Mod level  the modulator's level into the module (Warps' LEVEL 2); centre = as stored
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_mme {
const studio::FolderSynthInfo& info();
}
