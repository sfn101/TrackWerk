# PLAITS and BRAIDS: one synth each, with an engine picker

Agreed with the owner on 2026-12-06. Built in the Synth Lab first; the app's Studio and Advanced Synth Studio take it later (`specs/synth-lab-to-app.md`).

## Goal

The 24 P synths are the engines of one instrument, Mutable Instruments' Plaits, and the 48 B synths are the shapes of another, Braids. Show them as two synths, **PLAITS** and **BRAIDS**, each with a picker for its engine, so the list is shorter and nothing that can be played is lost.

## Controls

- **The list:** one entry for PLAITS (Mutable, Macro oscillator types) and one for BRAIDS. Searching an engine's name ("FM") finds the synth that has it.
- **ENGINE (PLAITS) / SHAPE (BRAIDS):** the first control of the Source section, a list: one step a press (A + Left/Right), the whole list on A, grouped by type (virtual analog, FM, wavetable…) and lightest CPU first inside each type, as the synth list is.
- **Changing it loads that engine's first preset:** each engine's macros mean different things, so kept knob positions would sound broken. The macro names, which macros are lists (DX patch, chord), the engine's own controls and the preset menu all follow the engine.
- **XY pad:** only continuous controls. Defaults: PLAITS Timbre across and Morph up (the macros B and C: Harmonics is the "pick the sound" macro, and a list on DX, chord and speech engines); BRAIDS Timbre and Color; any other synth its first two continuous macros, and no pad with fewer than two. **X and Y can be reassigned** to any continuous control of the synth (macros and engine controls), with two list controls under the pad, so the app can do the same with the gamepad. A new engine goes back to its defaults.
- **PLAITS pluck (hidden knob):** Sustain (today) or Pluck. Pluck triggers the module's low-pass gate on every note, so Decay and LPG colour shape the note, as on the module with its trigger patched. Decay is greyed while Sustain is on (it does nothing there).
- **BRAIDS envelope (hidden knobs):** the module's own AD envelope, chip-accurate: Attack and Decay (its 16 steps, 1 ms to 4.6 s), and how far it moves Timbre, Color and pitch (0-15 each, as on the module). All off by default. Its VCA setting is left out: the instrument's volume envelope does that.

## File format and platforms

- No format change: an instrument still saves the engine's own model number (0-23 PLAITS, 24-71 BRAIDS), so old songs, presets and upstream read them as before.
- The new hidden knobs save past slot 16, as the others do; upstream ignores them and plays today's sound.
- The XY pad's assignment is Lab state for now. In the app it becomes two instrument fields (a format addition, decided when the Advanced Synth Studio is specified).
- Shared `native/` code only; the BRAIDS envelope runs once a block in the audio thread, with no allocation.

## Built (2026-12-06, Synth Lab)

Everything above. Found while building: Plaits strikes its gate only with LEVEL unpatched, so Pluck unpatches it and Accent then rests (greyed, with the reason). The dead-knob scan (`synthlab --dead-knobs`) confirmed Decay did nothing on the 15 oscillator engines before Pluck. Default sounds of all 128 models are bit for bit unchanged; `--check` proves Pluck, Decay with Pluck, and the BRAIDS envelope change the sound.

## Rings and Elements (2026-12-06)

The same treatment, owner's request: **RINGS** (6 resonators, picker RESONATOR) and **ELEMENTS** (16 models, picker MODEL) are one synth each, listed with PLAITS and BRAIDS under Mutable (Elements had its own family before), in a Physical models group. Rings' Structure is described per resonator (its manual gives each its own meaning). The Granular osc family is TrackWerk's own, not Mutable's, so it stays as it is. The Preset menu sits beside the picker, its label on the picker's label line.

## The other families (2026-12-06)

Every family whose synths share one set of controls became one synth the same way: **GRANULAR** (8 clouds, picker CLOUD), **STUDIO** (11 engines, ENGINE), **GRAVITY** (3 scenes, SCENE), **SPECTRAL** (3 engines, ENGINE). The Vintage synths (SID CHIP, DCO POLY, FM SYSEX, DUB SIREN, CROAKER, FROGGY, ACID BOX, REESE BASS), FORMANT CHOIR and folder synths each have their own controls, so they stay separate. A family with one synth shows no type heading under its name.

Every picker's list (opened with A or the middle of the box) is grouped by type, lightest first in each type, with each one's CPU beside it, as the synth list is.

The Synth tab lists everything that belongs to the synth first; the instrument's sections (filter and drive, volume envelope, level, pan and tune) come last (owner's rule, 2026-12-06).

## Out of scope

- Braids' quantizer (the tracker has scales), trigger delay, META mode and VCA setting.

## Help

- Lab: tooltips on ENGINE/SHAPE, the XY choices, Pluck and the envelope knobs.
- App, when it moves: `studio_help.cpp` (ENGINE/SHAPE, the XY pad), the manual's Studio section (PLAITS and BRAIDS, their engines by type).

## BRAIDS settings as notched knobs (2026-12-06)

The owner: the limits are the original hardware's, exactly, so a patch from the manual or a tutorial dials in the same
numbers. Braids sets these with a clicky encoder in its menu, so the Lab shows each as a knob that turns in the
module's clicks, with a tick per click: ATT, DEC, TIM, COL and FM 0 to 15 (attack and decay show the time beside the
step: 0 is 0.8 ms, the fastest the module goes; 15 is 4.6 s), DRFT and SIGN OFF, 1, 2, 3, FULL. The engine math is
the module's own (`braids.cc`). Defaults unchanged (decay on 7). A first try that made them smooth knobs over the
engine's wider range (70d2c1b) was undone: it broke the match with the hardware. The module's VCA setting stays out:
the instrument's volume envelope does that job. In the app they stay lists (the same steps); a notched knob there
comes with the Advanced Synth Studio.
