#pragma once
// PICO D5's ROM set, read from the user's own files (rom.cpp). Never on the audio thread.
#include <vector>
#include "studio/rom_set.h"
#include "upstream/include/d5_engine/d5_patch.h"

namespace tw_synth_pico_d5 {

inline constexpr int kMaxPatches = 128;   // two 64-patch banks (the Patch knob's choices)

struct Set {
    std::vector<int16_t> pcm;            // the decoded PCM space, chip A then chip B
    std::vector<d5::PatchSpec> patches;  // from the SysEx banks, else upstream's 8 hand-built patches
};

// The loaded set, or nullptr until the ROMs have loaded (acquire: everything it points at is ready).
const Set* tables();
extern const studio::RomSpec kRom;

}  // namespace tw_synth_pico_d5
