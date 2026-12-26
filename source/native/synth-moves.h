#pragma once
// What the synth commands (songcore/effects.h is_synth_cmd) moved on one track or one voice: the macros and the first
// 16 knobs of the synth's control list (on a track's rack, controls 0-3 are its slots' main knobs). Plain data, copied from the track to each note it starts, so a note that rings
// on keeps the values it had. A value is a pure function of the frame; nothing here is stepped block by block.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "studio/synth_params.h"

inline constexpr int kSynthMoveMacros = 3, kSynthMoveKnobs = 16, kSynthMoveControls = kSynthMoveMacros + kSynthMoveKnobs;
inline constexpr int kSynthSlidePiece = 64;   // frames between two values of a glide

struct SynthMoves {
    struct Move {
        int64_t start = 0, row = 0;   // the frame it moved, and of the last command that named it
        int     from = -1;            // authored byte; -1 = the instrument's own value
        int     to = 0;
        int     frames = 0;           // glide length, 0 = at once
    };
    Move     move[kSynthMoveControls];
    uint32_t on = 0;                  // a bit per control a command has set
    int      sle = 0;                 // SLE's tics, for the next moves
    int64_t  sleRow = -1;
    int64_t  slideEnd = INT64_MIN;    // no glide runs past here
    int64_t  onset = INT64_MIN;       // the track's last note
    int      instr = -1;              // its instrument

    bool has(int control) const { return (on >> control) & 1u; }
    bool sliding(int64_t frame) const { return on && frame < slideEnd; }
    // Whether a move without a glide came less than `window` frames ago.
    bool jumped(int64_t frame, float window) const {
        for (int c = 0; c < kSynthMoveControls; ++c)
            if (has(c) && move[c].frames <= 0 && static_cast<float>(frame - move[c].start) < window) return true;
        return false;
    }
    // `now`: the byte the control plays at `frame`, -1 for the instrument's own. `step`: frames of a step if a table
    // moves a slow control, else 0. False when it comes too soon.
    void set(int control, int byte, int64_t frame, float ticFrames, int now, float step);
    void setGlide(int tics, int64_t frame, float ticFrames);
    // A note starts at `frame`: another instrument keeps only what this row's own commands say.
    void strike(int instrument, int64_t frame, bool fresh);
    // The authored byte in force; `own` stands in for a glide's start at the instrument's value.
    float byteAt(int control, int64_t frame, float own) const {
        const Move& m = move[control];
        if (m.frames <= 0 || frame >= m.start + m.frames) return static_cast<float>(m.to);
        const float from = m.from < 0 ? own : static_cast<float>(m.from);
        return from + (m.to - from) * static_cast<float>(std::max<int64_t>(frame - m.start, 0)) / m.frames;
    }
};

// Each model's first 16 controls. Built once, off the audio thread (reading the control lists may allocate).
struct SynthMoveTable {
    struct Control { int16_t slot = -1; bool slow = false; int16_t choices = 0; uint32_t at = 0; };
    Control control[256][kSynthMoveKnobs];
    std::vector<uint8_t> values;      // the choices' stored values, `choices` from `at`
    static const SynthMoveTable& get();
    const Control* find(int model, int knob) const {
        return model < 0 || model > 255 || knob < 0 || knob >= kSynthMoveKnobs || control[model][knob].slot < 0 ? nullptr : &control[model][knob];
    }
private:
    SynthMoveTable();
};
