// DX7: six-operator FM on MSFA, the engine Dexed grew from, with the DX7's own envelopes, keyboard scaling,
// pitch envelope and LFO, as a TrackWerk folder synth (studio/folder_synth.h). The engine integration and
// the DX7 voice reader are PocketTracker's (7c34f266, GPL-3.0); MSFA is vendor/msfa (Apache-2.0).
//
// It plays the DX7's eight factory banks (studio/dx7_factory.h) or a voice of a .syx bank of the SysEx
// folder, which the instrument keeps a copy of (songcore Instrument::fmVoice, FolderVoice::set_patch), the
// same banks and the same copy as FM SYSEX. It takes FM SYSEX's place: songs that use FM SYSEX open with it
// (studio::fm_sysex_to_dx7, specs/fm-sysex-retire.md).
//   macro A  Brightness  the modulators' levels, ±12 dB; centre = as stored
//   macro B  Envelope    every envelope up to 16× faster or slower; centre = as stored
//   macro C  Velocity    the key velocity the voice's sensitivities answer
//   Bank, Voice          as FM SYSEX's (studio::fm_bank_index / fm_voice_index)
// The voice, the macros and the bank are read when a note starts. The DX7's envelopes hold their sustain
// for the whole note; the instrument's envelope shapes the release, as with FM SYSEX.
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_dx7 {

inline constexpr int kBankControl = 0;
inline constexpr int kVoiceControl = 1;
inline constexpr int kControls = 2;

const studio::FolderSynthInfo& info();

}  // namespace tw_synth_dx7
