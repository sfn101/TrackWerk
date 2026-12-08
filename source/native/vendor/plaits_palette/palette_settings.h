// TrackWerk: what a folder synth hands a Plaits Palette engine for one render (palette_host.h). Plain data, so a
// synth.h can include it without the Palette headers (those are compiled only in the engine's own .cpp).
// GPL-3.0-or-later.
#pragma once

namespace tw_palette {

struct Settings {
    float harmonics = .5f, timbre = .5f, morph = .5f;   // the module's three knobs, 0..1
    float macro = .5f;      // Palette's fourth knob (TWIST), 0..1; .5 = the engine's stock sound
    float accent = .8f;     // the strike's level (the module's LEVEL), 0..1; .8 = LEVEL unpatched
    bool strike = true;     // true: TRIG patched (a rising edge at the note); false: TRIG unpatched (free run)
    float decay = .5f;      // the low-pass gate's DECAY, struck engines without their own envelope only
    float colour = .5f;     // the low-pass gate's COLOUR (VCA .. VCFA)
    float aux = 0.f;        // 0: OUT, 1: AUX, between: a mix (as TrackWerk's stock Plaits does)
};

}  // namespace tw_palette
