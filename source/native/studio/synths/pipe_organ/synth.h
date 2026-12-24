// PIPE ORGAN: Aeolus's computed pipe ranks (Fons Adriaensen; the aeolus_plugin port by Arthur Benilov, GPL-3.0-or-
// later, commit in upstream/COMMIT), as a TrackWerk folder synth (studio/folder_synth.h). pipe_organ.cpp has it all;
// this header only declares info(), so nothing of the organ leaks into the other synths.
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_pipe_organ {
const studio::FolderSynthInfo& info();
}
