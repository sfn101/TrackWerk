#pragma once
// PICO D5's ROM set, read from the user's own files (rom.cpp). Never on the audio thread.
#include <vector>
#include "studio/rom_set.h"
#include "upstream/include/d5_engine/d5_patch.h"

namespace tw_synth_pico_d5 {

inline constexpr int kBankSize = 64;   // one SysEx dump: the D-50's 64 patches, 11..88
inline constexpr int kMaxBanks = 16;   // A..P, the Bank knob's choices

// One bank: a SysEx dump's patches (PND50-00.syx is A), or upstream's 8 hand-built ones when there is no dump.
// Immutable once published: voices and the UI read it while later banks load.
struct Bank {
    std::vector<d5::PatchSpec> patches;   // 1..64
    std::vector<uint16_t> reverbs;        // reverb types 17-32 from its dump (16 x 94 words), or empty
    char names[kBankSize][24] = {};       // "11 Fantasia", as the D-50's display
    char label[40] = {};                  // "A PND50-00"
    uint32_t crc = 0;                     // its file's CRC32: a file already loaded is never added again
};

struct Set {
    std::vector<int16_t> pcm;            // the decoded PCM space, chip A then chip B
    // Reverb type programs (chip_reverb.h, removed 2026-12-23 as unused; in git history), 94 words each: types 1-16 from the program EPROM (empty if its table
    // isn't where v2.22 and the D-550 keep it), types 17-32 from the patch's bank (Bank::reverbs).
    std::vector<uint16_t> romReverbs;
    // The program of `type` (0..31) for a patch of bank `b`, or nullptr. shortcut: a type 17-32 its bank lacks plays
    // the ROM type 16 below it; a bank with its own RAM types never needs that.
    const uint16_t* reverb(const Bank& b, int type) const {
        if (type < 0 || type > 31) return nullptr;
        if (type >= 16 && !b.reverbs.empty()) return b.reverbs.data() + (type - 16) * 94;
        const int t = type & 15;
        return romReverbs.empty() ? nullptr : romReverbs.data() + t * 94;
    }
};

// The banks loaded so far (acquire); banks are only ever added, never changed or freed.
int bank_count();
const Bank* bank(int i);   // nullptr past bank_count()

// The loaded set, or nullptr until the ROMs have loaded (acquire: everything it points at is ready, bank A too).
const Set* tables();
extern const studio::RomSpec kRom;

}  // namespace tw_synth_pico_d5
