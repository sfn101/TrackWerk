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
//   Engine               Dexed's operator engines: Modern (MSFA, as before), Mark I (the DX7's own tables), OPL
//   Glide, Legato        portamento from the last note; the DX7's mono single trigger
//   Osc key sync         On (every note from phase 0, as before), Off (phases run on), Patch (the voice's own)
//   OPn on/level/...     Dexed's operator switch and edits over the stored voice; "Stored" keeps it (hidden knobs)
// The voice, the macros and the bank are read when a note starts. The DX7's envelopes hold their sustain
// for the whole note; the instrument's envelope shapes the release, as with FM SYSEX.
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_dx7 {

inline constexpr int kBankControl = 0;
inline constexpr int kVoiceControl = 1;
// Dexed's extras (added 2026-12, batch 11): each one's default leaves the voice exactly as before.
inline constexpr int kEngineControl = 2;     // Modern (MSFA), Mark I, OPL: dexed_engines.h
inline constexpr int kGlideControl = 3;      // portamento from the voice's last note; 0 = off
inline constexpr int kLegatoControl = 4;     // a note while the last sounds keeps its envelopes
inline constexpr int kSyncControl = 5;       // OSC KEY SYNC: On (always, as before), Off, Patch
inline constexpr int kFirstOpControl = 6;    // per operator OP1..OP6: On, Level, Coarse, Fine, Detune
inline constexpr int kOpControls = 5;
inline constexpr int kControls = kFirstOpControl + 6 * kOpControls;
inline constexpr int kShownControls = 4;

const studio::FolderSynthInfo& info();

}  // namespace tw_synth_dx7
