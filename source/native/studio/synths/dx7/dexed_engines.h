#pragma once
// DX7 (synth.h): Dexed's two other operator engines beside MSFA's (ENGINE in Dexed): MARK I, the DX7's own
// log-sine and exponent tables at their bit depths, and OPL, a sine as the OPL chips make it. From Dexed
// (asb2m10/dexed, commit in dexed_engines.cpp), GPL-3.0-or-later. They replace only the operators' arithmetic:
// the envelopes, pitch, LFO and algorithms stay FmNote's (fm.cpp), so a voice changes only in its tone.
#include <cstdint>
#include "vendor/msfa/fm_core.h"

namespace dexed_engines {

enum Engine : int { kModern = 0, kMarkI = 1, kOpl = 2, kEngines = 3 };

// One block (64 samples) of a DX7 algorithm (0..31) into `output`, as Dexed's EngineMkI / EngineOpl::render.
// `levels`: each operator's envelope level this block (MSFA's Q24 log level, after tremolo; 0 = silent);
// `gainOut`: each operator's last block's gain in the engine's own units, kept by the note (zeroed at its start);
// `fbBuf`: the feedback operator's last two samples. ops[].phase advances as MSFA's does.
void render(int engine, int32_t* output, msfa::FmOpParams* ops, const int32_t* levels, int32_t* gainOut,
            int algorithm, int32_t* fbBuf, int fbShift, int32_t* bus1, int32_t* bus2);

}  // namespace dexed_engines
