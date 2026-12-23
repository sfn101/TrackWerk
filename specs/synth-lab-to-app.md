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
| 8 | PLAITS and BRAIDS: one synth each, ENGINE / SHAPE picker grouped by type, its first preset loads (`specs/plaits-braids.md`) | Lab `merged_name`, `engines_of`, `synth_page` | Lab only; files unchanged (the engine's model number is saved) | Studio's synth picker lists PLAITS and BRAIDS with an ENGINE row |
| 8b | RINGS (RESONATOR) and ELEMENTS (MODEL) merged the same way, all four under Mutable | Lab `kMerged` | Lab only; files unchanged | Same as 8 |
| 8c | GRANULAR (CLOUD), STUDIO (ENGINE), GRAVITY (SCENE), SPECTRAL (ENGINE) merged the same way; every picker's list grouped by type, lightest first, with each one's CPU | Lab `kMerged`, `chooser` (groups, right column) | Lab only; files unchanged | Studio's picker lists the same way |
| 8d | Synth tab: the synth's own groups first, the instrument's sections (filter and drive, volume envelope, level, pan, tune) last | Lab `synth_page` | Lab only | The Advanced Synth Studio's page order |
| 9 | XY pad on continuous controls only (PLAITS timbre x morph by default), PAD X / PAD Y lists to reassign | Lab `xy_targets`, `xy_default`, `xy_pad` | Lab only | The pad in the Advanced Synth Studio, reassigned with the gamepad as a list; two instrument fields to save the choice (format addition) |
| 10 | PLAITS Pluck (Trigger: Sustain / Pluck) on its 15 oscillator engines; BRAIDS AD envelope (attack, decay, to timbre, color, pitch) | `studio/synth.cpp` hidden knobs, slots 16 and 18-22 | Shared (saved in songs and `.pti`) | Pages in the Advanced Synth Studio |
| 11 | Controls that don't act are greyed with the reason (PLAITS Decay without Pluck, Accent with Pluck, DX Aux mix, BRAIDS envelope times without an amount) | `studio::synth_control_active`, `synth_control_inactive_reason` | Shared | Studio and the Advanced Synth Studio grey them the same way |
| 12 | What each control does, in one or two sentences, for every built-in synth; Plaits, Braids, Rings and Elements checked against Mutable's manuals | `studio/synth_help.h/.cpp` | Shared | `studio_help.cpp` and the manual take the same text |
| 13 | `synthlab --dead-knobs <file>`: lists every control that changes nothing at either end | Lab `dead_knobs` | Lab only | Nothing |
| 14 | The big animation draws the engine's own state, one figure per voice: GRAVITY balls, ORBIT bodies, RAIN drops, granular grains, DUB SIREN's pitch, ACID BOX's cutoff | `studio::SynthVisual`, `Synth::visual`, `AudioEngine::studioVisual` / `studioVisualTap` / `readStudioVisual`, `visuals::SceneInput::voices` | Shared engine and pictures; files unchanged | Studio's synth page reads the voices the same way and sets the tap while it shows the scene; the Visuals setting clears it |
| 15 | **Move into the app / Move out of the app** on a folder synth's page: moves its folder between `synthlab/candidates/` and `native/studio/synths/` (number kept); takes effect at the next build | Lab `synth_move_button`, `synth_folder_name` | Lab only | Nothing: the app builds whatever folders are in `native/studio/synths/` |
| 16 | **DX7 voice editor:** every DX7 parameter (name, algorithm, feedback, key sync, transpose, pitch envelope, LFO, and per operator its level, mode, coarse, fine, detune, EG rates and levels, break point, depths, curves, rate scaling, amp mod and velocity sensitivity). Edits the instrument's copy of the voice (`Instrument::fmVoice`); banks and named sounds never change; another voice replaces the copy. Small pictures beside its knobs: the algorithm, the pitch envelope, the LFO wave, each operator's envelope and keyboard scaling. The Lab also loads `.syx` file banks for FM SYSEX and DX7 as Studio does, and lists only the banks there are, by name, with each voice's name. `synthlab --fm-compare <file.syx> <log>` plays one voice on both FM synths and logs render time, level and brightness | Lab `dx7_voice_editor`, `Lab::set_fm_voice` / `load_fm_voice`; shared `fm_sysex::unpack_voice` | Lab only (the voice copy is shared and saved) | The Advanced Synth Studio's DX7 pages |

## Stays in the Lab

- The SEQ tab (`specs/synth-lab-sequencer.md`): a test loop on the keyboard panel; the app has phrases.

- Mouse wheel on knobs (off by default, a setting), mouse dragging, the XY pad by mouse: the app is gamepad-only.
- `--check`, `--shot-synths`, `--dump-synths` (proof that default sounds stay the same).

## Waiting for the app's synth pages to change

- Multi-engine synths and the ENGINE row (items 8, 8b, 8c): `specs/app-engine-picker.md`, roadmap item 23. EXTRA SYNTHS import: `specs/extra-synths.md`, item 23a.
- Eight MODs with three destinations each, synth destinations (MAC A/B/C, P1..P16): `specs/synth-envelopes-and-mods.md`, roadmap item next to the Advanced Synth Studio.

## Synth fixes (owner's tests, from 2026-12-06)

One line per synth the owner reports on: the problem, the fix, and whether the fix changes how existing songs sound (a default changing needs the owner's OK).

| Synth | Problem | Fix | Changes old songs? |
|---|---|---|---|
| PLAITS (15 oscillator engines) | Decay did nothing: the gate was never struck | Trigger: Pluck strikes it; Decay is greyed while Sustain is on | No (Sustain is the default) |
| PLAITS DX BANK A/B/C | Aux mix did nothing (the second output is the same sound) | Greyed with the reason | No |
| BRAIDS STRUCK BELL, STRUCK DRUM | Macro names didn't match the module (Timbre is damping) | Renamed: Damping / Inharmonicity, Damping / Brightness | No (names only) |
| FM SYSEX | Macro C Velocity changes nothing (dead-knob scan) | Not fixed yet | |
