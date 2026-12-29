#pragma once

// The visualizer: the 620×70 strip, or any area (the VI screen) via `draw_sized`. Its modes are chosen
// by the theme. Stateful (peak dots, bar decay), so each place keeps its own instance across frames.
// Reads no engine: samples are handed in; null is silence.

#include "ui/demo_fx.h"
#include <cstdint>

#include "ui/canvas.h"
#include "ui/theme.h"
#include "ui/theme_dx.h"

namespace pt::ui {

// AudioEngine::WAVEFORM_SIZE.
inline constexpr int WAVEFORM_SIZE = 620;
// 8 song tracks + the preview lane.
inline constexpr int TRACK_WAVEFORM_COUNT = 9;
// Previews play here, never on a song track's scope.
inline constexpr int PREVIEW_LANE = 8;

struct OscilloscopeState {
    const float* waveform = nullptr;

    // TRACK_WAVEFORM_COUNT × WAVEFORM_SIZE, flat (`AudioEngine::getTrackWaveforms`).
    const float* trackWaveforms = nullptr;

    // Which OCTA lanes to draw: bits 0-7 the tracks with a note this phrase; bit 8 the preview lane,
    // set only while stopped.
    int activeTrackMask = 0;

    // NUM_BARS log-spaced magnitudes (0..1), or null.
    const float* spectrum = nullptr;

    Theme theme = theme_classic();
    const DxLook* look = nullptr;   // the new look's: its letters number the lanes

    // Scene animations (ui/scene_animation.h): only while the sequencer plays.
    bool     playing     = false;
    bool     scenes      = true;   // MOTION SHOW: the Scene's bars, bar sweep and scroller over the strip
    uint64_t animationMs = 0;
    int      bpm         = 120;
};

class OscilloscopeModule {
public:
    static constexpr int WIDTH  = 620;
    static constexpr int HEIGHT = 70;

    static constexpr float WAVEFORM_GAIN = 3.0f;

    static constexpr int NUM_BARS = 40;
    static constexpr int BAR_W    = 14;
    static constexpr int BAR_GAP  = 1;
    // 10px margin each side within 620.
    static constexpr int BAR_START_OFFSET = 10;

    static constexpr int PEAK_HOLD_FRAMES = 30;

    // SPECTRUM: LED-style segments.
    static constexpr int SEGMENT_H = 2;
    static constexpr int SEG_GAP   = 1;
    static constexpr int SEG_STEP  = SEGMENT_H + SEG_GAP;  // 3px per LED cell

    // 2px margin top and bottom.
    static constexpr float BAR_AMP_MAX = static_cast<float>(HEIGHT - 4);

    // Instant attack, exponential decay.
    static constexpr float BAR_DECAY = 0.90f;

    static constexpr int OCTA_TRACK_GAP = 10;

    // The chunky SCOPE/OCTA look: N×N blocks on an N-px grid, and a time zoom of Z (the centred
    // WAVEFORM_SIZE/Z samples). The SPECTRUM modes ignore both.
    static constexpr int SCOPE_PIXEL_BLOCK = 2;  // N
    static constexpr int SCOPE_TIME_ZOOM   = 2;  // Z

    // Non-const: peak-hold and decay advance one frame per call.
    void draw(Canvas& c, int x, int y, const OscilloscopeState& s) { draw_sized(c, x, y, WIDTH, HEIGHT, s); }
    // The same modes redrawn for a `w`×`h` area, not stretched. `w` is at most WIDTH.
    void draw_sized(Canvas& c, int x, int y, int w, int h, const OscilloscopeState& s);

    // ⚠️ The idle gate must ask: the bars fall inside `draw`, so once it stops drawing they would
    // freeze. SPECTRUM modes only — the caller gates on the type.
    bool bars_at_rest() const;

private:
    void draw_scope(Canvas& c, int x, int y, const float* wave, const Theme& t);
    void draw_demo(Canvas& c, int x, int y, const OscilloscopeState& s);
    void draw_flat(Canvas& c, int x, int y, const Theme& t) const;
    void draw_graticule(Canvas& c, int x, int y, const Theme& t) const;
    void draw_octa(Canvas& c, int x, int y, const float* tracks, int mask, const Theme& t, const DxLook* look) const;
    void draw_bar_amps(Canvas& c, int x, int y, const float* amps, const Theme& t, bool peak_mode);

    // One waveform as pixel dots, one fill per column; SCOPE and each OCTA lane share it.
    // `record`, if given, receives each block's dot row (the phosphor history below). `repeats` > 1
    // shows the wave that many times across, every other copy mirrored so they join without a seam:
    // a wide VI lane keeps the strip lane's density instead of one stretched copy.
    void draw_wave_dots(Canvas& c, int scope_x, int scope_w, const float* wave, int center_y,
                        int max_amplitude, Argb color, int16_t* record = nullptr, int repeats = 1) const;
    // OCTA.F on VI: the eight tracks as rings, each wave running round its ring at the strip's density.
    void draw_octa_rings(Canvas& c, int x, int y, const float* tracks, const Theme& t) const;

    // SCOPE on a Scene look: the two previous traces glow on behind the current one, like phosphor
    // on a tube. Only frames that are drawn anyway carry it (the strip redraws while audio sounds);
    // silence, a classic theme or another mode clears it, so nothing is left to fade on an idle loop.
    // The widest strip: wide mode's, the canvas less 10 px each side.
    static constexpr int MAX_WIDTH    = DESIGN_W_WIDE - 20;
    static constexpr int SCOPE_BLOCKS = MAX_WIDTH / SCOPE_PIXEL_BLOCK;
    int16_t phosphor_[2][SCOPE_BLOCKS] = {};   // dot rows relative to the strip's top
    int     phosphorFrames_ = 0;
    // The demo visualizers' clock: it runs only while a song plays (with Motion on) and holds still
    // otherwise. A stopped app draws only when something changes, so a running clock made the picture
    // jump between those redraws.
    uint64_t demoMs_ = 0;
    demo_fx::EffectMemory effects_;   // FIRE's and RIDGES's frames-to-frame state
    int     phosphorX_ = -1, phosphorY_ = -1;  // where the history was drawn; a move discards it

    int w_ = WIDTH, h_ = HEIGHT;   // this call's area (draw_sized)
    bool strip() const { return h_ == HEIGHT; }   // the strip: the status line sits on its top

    float peakValues_[NUM_BARS]        = {};
    float peakHeld_[NUM_BARS]          = {};   // in 60ths of a second, as PEAK_HOLD_FRAMES
    uint64_t barMs_ = 0;                       // the bars' last draw, and the 60ths gone since
    float    barStep_ = 1.f;
    float barSmoothed_[NUM_BARS]       = {};
};

}  // namespace pt::ui
