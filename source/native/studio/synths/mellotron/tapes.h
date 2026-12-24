// MELLOTRON (synth.h): the tape file, read once into mello::kBank (tapes.cpp).
#pragma once
#include "upstream/include/mello/bank.h"

namespace tw_synth_mellotron {

inline constexpr const char* kTapesFile = "mellotron-tapes.bin";   // in Sounds/Built-in; make-tapes.py writes it
inline constexpr int kMaxSets = 16;
inline constexpr int kMaxZones = 64;

// Reads the file the first time (off the audio thread: info() calls it); the number of tape sets, 0 = none.
int load_tapes();

}  // namespace tw_synth_mellotron
