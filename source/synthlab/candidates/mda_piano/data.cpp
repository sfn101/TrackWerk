// PIANO's sample table: mda Piano's waveforms (upstream/, MIT), shared by every voice and only read.
#include "synth.h"
#include "upstream/mdaPianoData.h"

namespace tw_synth_mda_piano {
const short* waves() { return pianoData; }
}  // namespace tw_synth_mda_piano
