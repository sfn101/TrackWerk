#pragma once
// PICO M1's ROM set, read from the user's own files (rom.cpp). Never on the audio thread.
#include "studio/rom_set.h"
#include "upstream/include/m1_engine/m1_engine.h"

namespace tw_synth_pico_m1 {

// The loaded set, or nullptr until the ROMs have loaded (acquire: everything it points at is ready).
const m1::RomTables* tables();
extern const studio::RomSpec kRom;

}  // namespace tw_synth_pico_m1
