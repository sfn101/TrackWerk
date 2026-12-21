// MONK: MonkSynth's chanting vocal voice (Jonathan Taylor, upstream/, MIT, version in upstream/COMMIT), as a TrackWerk
// folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// FOF grains through three formants, up to ten singers in unison, each its own character and detune: a chant, a
// homage to Delay Lama. Different from FORMANT CHOIR (a formant filter on a choir of oscillators). MonkSynth's stereo
// delay is an effect and is left out (the instrument rack's delay does it); the voice is the dry mono sum, as at delay
// mix 0. The voice is in monk.cpp, so MonkSynth's headers stay out of the other synths' way.
//   macro A  Vowel      a, e, i, o, u (a smooth sweep); centre = as stored
//   macro B  Voice      the singer's character (deep .. high); centre = as stored
//   macro C  Vibrato    the vibrato's depth; centre = as stored
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_monk {
const studio::FolderSynthInfo& info();
}
