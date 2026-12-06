# Synth Lab → app: what moves over

Started 2026-12-06. Synth work happens in the Synth Lab first (owner's decision, 2026-12-06: fix the synths we have before adding new ones). This file is the list to work from when that work moves into the app: what was done in the Lab, where its code lives, and what the app still needs. Add a line here with every Lab change.

**Shared** means the code is already in `native/` and the app runs it today. **Lab only** means the app needs its own screen or wiring.

## Done in the Lab

| # | What | Code | Shared or Lab only | What the app needs |
|---|---|---|---|---|
| 1 | Control kinds: knob, list, switch, text; named lists (DX patches, chords) | `studio/synth_controls.h`, `synth.cpp` | Shared | The Advanced Synth Studio draws each kind for the gamepad: a list steps with A + Left/Right and opens with A |
| 2 | Hidden synth knobs (slots 16-20): DX gate, ACID BOX attack and sweep, SID ADSR + release + bug, DCO POLY filter attack, Braids drift and signature, DUB SIREN ping, Gravity strike decay | `studio/synth.cpp` and the engines | Shared (saved in songs and `.pti`) | Pages in the Advanced Synth Studio |
| 3 | Synth note-off: the SID's ADSR and a held DX gate release when the key is let go | `Synth::owns_release` / `release`, `engine-mix.cpp` `applyKill` | Shared: already in the app | Nothing |
| 4 | Volume envelope shortcut: the first envelope knob moved makes an ADSR→VOL MOD | Lab `synth_page`; app `ui/studio_synth.cpp` `edit_envelope` does the same | Lab only | The Advanced Synth Studio's envelope section, same rule |
| 5 | Synth tab in sound-design order (source, filter, envelope, movement, output, space) with the pictures in their sections | Lab `synth_page` | Lab only | The Advanced Synth Studio's page order |
| 6 | Synth visuals (live animation, envelope, filter, LFO, wave and drive pictures) | `specs/synth-visuals.md` | Lab only | Drawn with the app's canvas; Visuals setting, on by default |
| 7 | Synth list by family, then by type, lightest CPU first, with each synth's cost | Lab `subgroup_of`, `measure_cpu`, `synth_list` | Lab only | Studio's synth picker could take the same subgroups; per-instrument CPU is roadmap item 9 (Advanced Synth Studio) |

## Stays in the Lab

- Mouse wheel on knobs (off by default, a setting), mouse dragging, the XY pad by mouse: the app is gamepad-only.
- `--check`, `--shot-synths`, `--dump-synths` (proof that default sounds stay the same).

## Waiting for the app's synth pages to change

- Eight MODs with three destinations each, synth destinations (MAC A/B/C, P1..P16): `specs/synth-envelopes-and-mods.md`, roadmap item next to the Advanced Synth Studio.

## Synth fixes (owner's tests, from 2026-12-06)

One line per synth the owner reports on: the problem, the fix, and whether the fix changes how existing songs sound (a default changing needs the owner's OK).

| Synth | Problem | Fix | Changes old songs? |
|---|---|---|---|
