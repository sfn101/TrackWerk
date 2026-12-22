# FM SYSEX operator controls

Asked for on 2026-12-06 ("we don't have algorithms option to change… the ability to turn certain oscillator off"),
built in the Synth Lab the same day. Part of the Advanced Synth Studio's "editing FM SYSEX's six operators" gap.

## Goal

FM SYSEX plays DX7 voices on Plaits' 6-operator FM engine, but only the voice chose its algorithm and operator
levels. Now the DX7 front panel's main controls work on any voice, and the synth's picture shows the real algorithm.

## Controls (hidden knobs, group "Operators")

| Control | Values | Slot |
|---|---|---|
| Algorithm | Patch, 1-32 | hidden 0 |
| Feedback | Patch, 0-7 | hidden 1 |
| Op 1 level … Op 6 level | Patch, 0-99 | hidden 2-7 |
| Op 1 … Op 6 | On, Off | hidden 8-13 |

- **Patch** (the default, a stored -1) plays the voice's own value, so every existing song and instrument sounds
  bit for bit as before (proved with `--dump-synths` and `--dump-moving`).
- **Off** works like the DX7's operator buttons: the operator's level goes to 0 while it is off; the voice keeps
  its own level. At level 0 Plaits leaves an operator about 84 dB down, not exactly silent (vendor code unchanged).
- **Picking another voice** (Bank, Voice or a preset) puts every operator knob back to Patch
  (`studio::fm_reset_operator_knobs`, called by the Lab and by Studio's bank/voice step), so the new voice plays
  as stored, its own algorithm included. The knobs never write into the voice: a voice file or the song's copy of
  it stays as it was. The knob values are saved with the instrument like any synth setting; saving them into a
  voice (a voice save) is for later, here or in the next FM synth.
- How it works: `studio::fm_playing_voice` builds the 128 packed bytes the engine plays (the instrument's voice or
  the built-in one) and writes the knobs over bytes 110 (algorithm), 111 bits 0-2 (feedback) and each operator's
  output level. The engine reloads the voice only when those bytes change.

## Picture

The FM SYSEX scene draws the playing voice's algorithm: carriers on the bottom row into the output line, each
modulator above the operator it modulates (a shared one centred over its targets), the feedback loop, each box as
bright as its level (dim outline at 0), "ALG n" and "FEEDBACK n". The 32 layouts are decoded from Plaits' own
operator table (`plaits/dsp/fm/algorithms.cc`), so they match what the engine plays.

## File format

None: the knobs are ordinary synth params in the instrument's existing slots.

## Out of scope

Operator envelopes, frequencies, detune, keyboard scaling, LFO and pitch envelope (the Advanced Synth Studio item);
the app's own Studio page for these knobs (they reach it with the Advanced page).

## Help

- `synth_help.cpp`: Algorithm, Feedback, Op level, Op switch.
- `studio_help.cpp`: the same four, short.
- `manual-en.md`: the FM SYSEX paragraph.
- Lab check: "FM SYSEX operator knobs".
