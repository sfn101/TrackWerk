// ANALOG PERC's engine: Plaits Palette's AnalogPercussionEngine (upstream/, MIT) on TrackWerk's Palette host, over stock
// Plaits (palette_host.h). GPL-3.0-or-later.
#include "vendor/plaits_palette/palette_host.h"
#include "vendor/plaits_palette/palette_engine_begin.h"
#include "plaits/dsp/engine2/analog_percussion_engine.cc"
#include "vendor/plaits_palette/palette_engine_end.h"
#include "synth.h"

namespace tw_synth_analog_perc {

using Host = tw_palette::Host<plaits::AnalogPercussionEngine>;
static_assert(sizeof(Host) <= Engine::kHostBytes && alignof(Host) <= 16, "the engine must fit the voice");

// Palette's registry: self-enveloped (the low-pass gate stays open), OUT and AUX at 0.8.
void Engine::construct(void* memory) { new (memory) Host(.8f, .8f, true); }
void Engine::start(void* host) { static_cast<Host*>(host)->Start(); }
void Engine::render(void* host, float* out, int frames, float hz, const tw_palette::Settings& s) {
    static_cast<Host*>(host)->Render(out, frames, hz, s);
}

}  // namespace tw_synth_analog_perc
