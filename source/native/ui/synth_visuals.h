#pragma once
// Synth visuals (specs/synth-visuals.md): the big live animation of a synth, the small pictures of its
// envelopes, filters and shapes, and the XY pad. Drawn on the app's Canvas at any position, so the Synth
// Lab and Studio draw the same pictures. UI thread only; nothing here touches the audio thread.

#include <cstdint>
#include <string>

#include "studio/synth.h"
#include "ui/canvas.h"

namespace pt::ui {
struct AppState;
}

namespace pt::ui::visuals {

inline constexpr int kSmallW = 150, kSmallH = 60;   // a small picture, in app pixels
inline constexpr int kSceneW = 620, kSceneH = 150;  // the big animation

// ── the small pictures ──────────────────────────────────────────────────────────────────────────
// Segment values are 0..1 (a knob's position); `dot` is how far along the drawn shape the playing note
// is, 0..1, or < 0 for none.
struct Envelope {
    float attack = 0, hold = 0, decay = 0, sustain = 1, release = 0;
    bool  sustains = true;   // ADSR: holds `sustain` while the key is down; false: one shot (AHD)
};
// Where a note `held` seconds in (or `released` seconds after its key came up, >= 0) is on the drawn shape:
// a dot position for draw_envelope, or -1 once it has ended. The knob-to-time scale is approximate.
float envelope_dot(const Envelope& e, float held, float released);
void draw_envelope(Canvas& c, int x, int y, int w, int h, const Envelope& e, float dot, const std::string& title, const Theme& t);

// type: 0 off, 1 low pass, 2 high pass, 3 band pass. cutoff and resonance 0..1.
void draw_filter(Canvas& c, int x, int y, int w, int h, int type, float cutoff, float resonance, const std::string& title, const Theme& t);

// shape: the MODS screen's LFO shapes (0 TRI, 1 SIN, 2 RMP+, 3 RMP-, 4 EXP+, 5 EXP-, 6 SQU+, 7 SQU-, 8 RND, 9 DRK).
// phase 0..1 of the first cycle, or < 0 for no dot.
void draw_lfo(Canvas& c, int x, int y, int w, int h, int shape, float phase, const std::string& title, const Theme& t);

enum class Wave { SINE, TRIANGLE, SAW, RAMP, SQUARE, PULSE, NARROW, NOISE, SHARK };
float wave_point(Wave w, float phase);   // -1..1, phase 0..1
Wave wave_from_name(const std::string& name);   // "Triangle", "Saw", "Wide pulse"...
void draw_wave(Canvas& c, int x, int y, int w, int h, Wave wave, const std::string& title, const Theme& t);

// fold: a wavefolder instead of soft clipping. drive 0..1.
void draw_shaper(Canvas& c, int x, int y, int w, int h, float drive, bool fold, const std::string& title, const Theme& t);

// FM: the algorithm of `voice` (128 packed DX7 bytes, nullptr: algorithm 1) as FM SYSEX's scene draws it.
void draw_fm_algorithm(Canvas& c, int x, int y, int w, int h, const uint8_t* voice, const std::string& title, const Theme& t);
// A DX7 envelope (rates and levels 0..99, the voice's order): L4 -> L1 -> L2 -> L3 held -> L4. pitch: a pitch
// envelope, with its middle (level 50, the note) marked.
void draw_dx7_envelope(Canvas& c, int x, int y, int w, int h, const uint8_t rate[4], const uint8_t level[4], bool pitch,
                       const std::string& title, const Theme& t);
// A DX7 operator's keyboard level scaling: depth and curve (0 -LIN, 1 -EXP, 2 +EXP, 3 +LIN) either side of the
// break point (0..99, A-1..C8).
void draw_dx7_scaling(Canvas& c, int x, int y, int w, int h, int breakPoint, int leftDepth, int rightDepth, int leftCurve,
                      int rightCurve, const std::string& title, const Theme& t);

// ── the XY pad ──────────────────────────────────────────────────────────────────────────────────
// X is macro A, Y macro B (0..255, up is more). The dot glides (Canvas::tween); with motion a ring breathes.
void draw_xy_pad(Canvas& c, int x, int y, int w, int h, int a, int b, const std::string& hint, const Theme& t);

// ── the big animation ───────────────────────────────────────────────────────────────────────────
struct SceneInput {
    int          model = 0;
    std::string  name;                 // the model's name: picks the design
    const float* wave = nullptr;       // the latest master samples, oldest first
    int          waveCount = 0;
    float        macro[3] = {.5f, .5f, .5f};
    const int*   controls = nullptr;   // the synth's control values (defaults filled), or nullptr
    int          controlCount = 0;
    uint64_t     ms = 0;
    bool         motion = true;
    const AppState* app = nullptr;     // FROGGY and CROAKER draw the app's frog stage from it
    // The sounding voices' engine values (AudioEngine::readStudioVisual), for the designs that draw the
    // engine itself: one ball, body, stream or cloud per voice. Empty: those designs show no note playing.
    const studio::SynthVisual* voices = nullptr;
    int          voiceCount = 0;
    const uint8_t* fmVoice = nullptr;  // FM SYSEX: the voice as it plays (studio::fm_playing_voice), for its algorithm
};
// What the animation remembers between frames. One per picture shown; zeroed = fresh.
struct SceneState {
    uint64_t lastMs = 0;
    int      model = -1;
    float    level = 0, slowLevel = 0, flash = 0;
    float    ballY = 1, ballV = 0, orbit = 0;
    uint32_t seed = 0x2545F491u;
    float    dots[32][4] = {};   // grains, drops, ripples: x, y, age, size
    float    bars[24] = {};
    // Per voice slot (SynthVisual::voice & 31): the engine events seen, a hit's glow, each drop's last time.
    uint32_t events[32] = {};
    float    hit[32] = {};
    float    drop[32][3] = {};
    float    trail[160] = {};    // DUB SIREN: the pitch over the last frames, newest last
    // Gravity's strike field: each voice's bells as last seen, and the strikes heard (time s, MIDI pitch,
    // strength, decay per sample, voice slot, alive).
    float    bell[32][4] = {}, bellRatio[32][4] = {};
    float    strikes[96][6] = {};
    int      strikeAt = 0;
};
void draw_scene(Canvas& c, int x, int y, int w, int h, const SceneInput& in, SceneState& st, const Theme& t);

}  // namespace pt::ui::visuals
