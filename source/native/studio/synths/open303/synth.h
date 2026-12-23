// OPEN303: Robin Schmidt's Open303 (upstream/, MIT, commit in upstream/COMMIT), the TB-303 voice, as a TrackWerk folder
// synth (studio/folder_synth.h). Adapter (open303.cpp): GPL-3.0-or-later.
//
// Only info() is declared here: Open303's headers define global macros (PI, INF, EPS, INLINE...) and an exp2 of their
// own, so they stay inside open303.cpp, compiled in namespace tw_open303, out of every other synth's way.
#pragma once
#include "studio/folder_synth.h"

namespace tw_synth_open303 {
const studio::FolderSynthInfo& info();
}  // namespace tw_synth_open303
