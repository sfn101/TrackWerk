// UNDERTOW's engine: Plaits Palette's UndertowEngine (upstream/, MIT) on TrackWerk's Palette host, over stock
// Plaits (palette_host.h). GPL-3.0-or-later.
#include "vendor/plaits_palette/palette_host.h"
#include "vendor/plaits_palette/palette_engine_begin.h"
#include "plaits/dsp/engine2/undertow_engine.cc"
#include "vendor/plaits_palette/palette_engine_end.h"
#include "synth.h"

namespace tw_synth_undertow {

// The engine's narrowing pulses (width down to 0.14) carry their mean: up to 85 % of a preset's output was DC
// (--audit), eating headroom and thumping as the instrument's envelope opens and closes. A module's output is
// AC-coupled by whatever records it; here a one-pole DC blocker at about 4 Hz, as the chip synths' output coupling.
struct Voice {
    tw_palette::Host<plaits::UndertowEngine> host{.7f, .7f, false};   // Palette's registry: OUT and AUX at 0.7
    float x1 = 0.f, y1 = 0.f;
};
static_assert(sizeof(Voice) <= Engine::kHostBytes && alignof(Voice) <= 16, "the engine must fit the voice");
constexpr float kLeak = .99948f;   // 1 - 2 pi 4 / 48000

void Engine::construct(void* memory) { new (memory) Voice; }
void Engine::start(void* host) {
    Voice& v = *static_cast<Voice*>(host);
    v.host.Start();
    v.x1 = v.y1 = 0.f;
}
void Engine::render(void* host, float* out, int frames, float hz, const tw_palette::Settings& s) {
    Voice& v = *static_cast<Voice*>(host);
    v.host.Render(out, frames, hz, s);
    for (int i = 0; i < frames; ++i) {
        const float x = out[i];
        v.y1 = x - v.x1 + kLeak * v.y1;
        v.x1 = x;
        out[i] = v.y1;
    }
    if (v.y1 > -1e-20f && v.y1 < 1e-20f) v.y1 = 0.f;   // no denormals in a silent tail
}

}  // namespace tw_synth_undertow
