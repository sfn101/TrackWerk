// PHASE FLOCK's engine: Plaits Palette's PhaseFlockEngine (upstream/, MIT) on TrackWerk's Palette host, over stock
// Plaits (palette_host.h). GPL-3.0-or-later.
#include "vendor/plaits_palette/palette_host.h"
#include "vendor/plaits_palette/palette_engine_begin.h"
#include "plaits/dsp/engine2/phase_flock_engine.cc"
#include "vendor/plaits_palette/palette_engine_end.h"
#include "synth.h"

namespace tw_synth_phase_flock {

using Host = tw_palette::Host<plaits::PhaseFlockEngine>;
static_assert(sizeof(Host) <= Engine::kHostBytes && alignof(Host) <= 16, "the engine must fit the voice");

// Palette's registry: through the low-pass gate when struck, OUT and AUX at 0.7.
void Engine::construct(void* memory) { new (memory) Host(.7f, .7f, false); }
void Engine::start(void* host) { static_cast<Host*>(host)->Start(); }
void Engine::render(void* host, float* out, int frames, float hz, const tw_palette::Settings& s) {
    static_cast<Host*>(host)->Render(out, frames, hz, s);
}

}  // namespace tw_synth_phase_flock
