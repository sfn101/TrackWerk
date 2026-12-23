// E.PIANO's sample table: mda ePiano's waveforms (upstream/, MIT), shared by every voice, read only once filled.
#include "synth.h"
#include "upstream/mdaEPianoData.h"

namespace tw_synth_mda_epiano {
// As the original's constructor: each loop's end is crossfaded into its start, once, at program start.
static const bool kLoopsFaded = [] {
    for (int k = 0; k < 28; ++k) {
        int p0 = kKeygroups[k].end, p1 = kKeygroups[k].end - kKeygroups[k].loop;
        for (float xf = 1.0f; xf > 0.0f; xf += -0.02f, --p0, --p1)
            epianoData[p0] = short((1.0f - xf) * float(epianoData[p0]) + xf * float(epianoData[p1]));
    }
    return true;
}();
const short* waves() { (void)kLoopsFaded; return epianoData; }
}  // namespace tw_synth_mda_epiano
