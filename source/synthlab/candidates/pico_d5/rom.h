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
    // Reverb type programs (chip_reverb.h), 94 words each: types 1-16 from the program EPROM (empty if its table
    // isn't where v2.22 and the D-550 keep it), types 17-32 per SysEx bank (empty if a dump lacks them).
    std::vector<uint16_t> romReverbs;
    std::vector<std::vector<uint16_t>> bankReverbs;
    std::vector<int> patchBank;          // per patch: its bank in bankReverbs, -1 for the built-in patches
    // The program of `type` (0..31) for patch `patch`, or nullptr. shortcut: a type 17-32 its bank lacks plays the
    // ROM type 16 below it; a bank with its own RAM types never needs that.
    const uint16_t* reverb(int patch, int type) const {
        if (type < 0 || type > 31) return nullptr;
        if (type >= 16 && patch >= 0 && patch < static_cast<int>(patchBank.size())) {
            const int b = patchBank[static_cast<size_t>(patch)];
            if (b >= 0 && !bankReverbs[static_cast<size_t>(b)].empty())
                return bankReverbs[static_cast<size_t>(b)].data() + (type - 16) * 94;
        }
        const int t = type & 15;
        return romReverbs.empty() ? nullptr : romReverbs.data() + t * 94;
    }
};

// The loaded set, or nullptr until the ROMs have loaded (acquire: everything it points at is ready).
const Set* tables();
extern const studio::RomSpec kRom;

}  // namespace tw_synth_pico_d5
