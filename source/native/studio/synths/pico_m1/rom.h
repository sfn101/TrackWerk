#pragma once
// PICO M1's ROM set, read from the user's own files (rom.cpp). Never on the audio thread.
#include "studio/rom_set.h"
#include "upstream/include/m1_engine/m1_engine.h"

namespace tw_synth_pico_m1 {

inline constexpr int kMaxBanks = 16;   // A..P, the Bank knob's choices

// One bank: the 100 programs (and their drum kits and global scale) of one ALL DATA dump or program card; M1preld.syx
// is A. Immutable once published: voices and the UI read it while later files load. A bank whose sound card arrives
// later is published again as a new Bank, and the old one stays readable.
struct Bank {
    m1::RomTables rom;          // the ROM and sound card tables, with this dump's programs, combis, kits and global
    char names[100][28] = {};   // "00 Universe", as the M1's display; "07 Koto (no card)" when it lacks a card sound
    char label[64] = {};        // "A M1preld", "B MPC-03 + MSC-03"
};

// The loaded set (bank A's tables), or nullptr until the ROMs have loaded (acquire: everything it points at is ready).
const m1::RomTables* tables();
// The banks loaded so far (acquire); banks are only ever added, never removed or freed.
int bank_count();
const Bank* bank(int i);   // nullptr past bank_count()
extern const studio::RomSpec kRom;

}  // namespace tw_synth_pico_m1
