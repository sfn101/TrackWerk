// D500 (synth.h): the data file, read once (data.cpp): the PCM samples as the engine's SampleBank and the
// factory patches.
#pragma once
#include "big.h"
#include "params.h"

namespace tw_synth_d500 {

inline constexpr const char* kDataFile = "d500-data.bin";   // in Sounds/Built-in; make-data.py writes it
inline constexpr int kMaxPatches = 250;

struct Data {
    la::SampleBank bank;
    Patch patches[kMaxPatches];
    char names[kMaxPatches][33] = {};
    const char* namePtrs[kMaxPatches] = {};
    const char* sampleNames[256] = {};   // "Stored" first, then the bank's sample ids
    int patchCount = 0;
    // What the file says for each extension byte (big.h), as the panel value; NaN: not said, the default.
    float panel[kMaxPatches][kExtCount];
};

// Reads the file the first time (off the audio thread: info() calls it). Without it there are no patches and
// no samples, and every note is silent.
const Data& data();

}  // namespace tw_synth_d500
