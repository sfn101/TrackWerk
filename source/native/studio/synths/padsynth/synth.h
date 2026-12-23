// PADsynth: ZynAddSubFX's PADsynth algorithm (Nasca Octavian Paul and the ZynAddSubFX contributors, GPL-2.0-or-later,
// commit in upstream/COMMIT), as a TrackWerk folder synth (studio/folder_synth.h). padsynth.cpp has it all; this
// header only declares info().
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_padsynth {
const studio::FolderSynthInfo& info();
}
