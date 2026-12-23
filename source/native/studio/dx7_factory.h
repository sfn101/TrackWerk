#pragma once
// DX7 (Studio model, studio/synths/dx7/): the DX7's eight factory banks, built into the app. The Studio's bank
// list (ui/fm_library.h) puts them before the .syx files of the SysEx folder; a factory voice needs no copy in
// the song, a file voice does (songcore Instrument::fmVoice), as with FM SYSEX.
namespace studio {

inline constexpr int kDx7FactoryBanks = 8;   // ROM1A, ROM1B ... ROM4B, 32 voices each

// "ROM1A" ... "ROM4B"; an out-of-range bank is clamped.
const char* dx7_factory_bank_name(int bank);
// Voice `voice` (0..31) of factory bank `bank` (0..7), 128 packed bytes in the DX7 bank layout, into `out`;
// out-of-range indices are clamped. No allocation: the audio thread calls it.
void dx7_factory_voice(int bank, int voice, unsigned char* out);

}  // namespace studio
