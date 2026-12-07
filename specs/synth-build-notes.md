# Synth build notes

Progress of the synth build (`specs/synth-candidates-2026-12.md`), one batch per session, with the
`synth-candidate` skill. Every synth is a Synth Lab candidate (`source/synthlab/candidates/<name>`); nothing moves
into the app until the user has listened to the whole list. Rules: `specs/synth-guidelines.md` and the
modular rule (sound in the synth, movement from mods, effects from the instrument rack).

## Batches

| Batch | Items (build list numbers) | Status |
|---|---|---|
| 1 | mda ePiano + mda Piano (1); a generic Lab check for every folder synth | To do |
| 2 | ymfm: YM2612, YM2151 (+ DX21 patches), OPL2/OPL3, OPLL/VRC7 (2) | To do |
| 3 | Game Boy, NES (3); AY-3-8910, SN76489 (4) | To do |
| 4 | Plaits Alt: Analog Clap, Analog Percussion, Undertow, Scanned, Phase Flock (5) | To do |
| 5 | STK: Saxofony, Clarinet, Flute, ModalBar, Sitar, Mandolin, Wurley, Brass, Shakers, E.GUITAR / E.BASS (6) | To do |
| 6 | 808 BASS (7), SOPHIE (8), OPEN303 (17) | To do |
| 7 | WARP WAVETABLE (8a), ACCORDION / HARMONICA (8c): our own | To do |
| 8 | PIPE ORGAN, Aeolus (8b); PADsynth (10) | To do |
| 9 | PicoVintage: SM (9), VS (12), J6 (12a), YC (13); poly shoot-out Pico OB vs mda JX10 (11) | To do |
| 10 | CLAVINET (14), MONK (15), MME (16) | To do |
| 11 | MELLOTRON (18), D500 (19), DX7 upgrades (20) | To do |
| 12 | ROM engines: M1, JV-880, D5, RD, CM (21), plus the Lab's ROMs settings (folder per synth, found / missing) | To do |
| 13 | Instrument effects rack in the Lab (spec `specs/instrument-effects.md`: 10 effects, 4 slots, per track and instrument, stereo, FX1–FX4 commands at the app move) | To do |
| 14 | Pass over every synth: drop internal effects the rack now covers, check none are doubled | To do |

## Effects kept aside (candidates for the instrument rack)

- **E.PIANO** (mda ePiano): tremolo / autopan LFO (Modulation, LFO rate): the rack's Tremolo/auto-pan or a mod; Overdrive (soft clip per note): the rack's Distortion; stereo width (per-note pan): comes with stereo output.

## Built ahead (not shown yet)

_None yet._

## For the move into the app

- **E.PIANO:** MIT notice for mda (Paul Kellett; JUCE version M.I. Hollemans) in `docs/licenses/THIRD-PARTY-NOTICES.md`; help for Decay, Velocity sense, Fine tune, Random tune and the macros in `synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section; a picture (none yet). Adds 0.8 MB of sample data to the app.

## Synths

### 130 E.PIANO (`mda_epiano`)

- **Source:** mda ePiano, Paul Kellett, from `hollance/mda-plugins-juce` commit `552702479a9eac534f3abbf6e878a5eab473e0cb` (`EPiano/Source`), MIT. Only the sample table is compiled; `PluginProcessor.cpp.ref` is the DSP reference (renamed so the build skips its JUCE code).
- **Port:** one voice = one note: the original's noteOn (keygroup, velocity layer, envelope, decay) and its per-sample loop (table step, linear interpolation, loop, treble boost). The sample table is shared static data, its loops crossfaded once at program start as the original's constructor does. Pitch follows `hz` on every render. Struck: decays on its own.
- **Controls:** macros A Hardness, B Treble, C Velocity (a folder voice gets no velocity, so C is the strike's velocity: it picks the soft / middle / hard sample and the level). Knobs: Decay, Velocity sense (shown); Fine tune, Random tune (hidden).
- **Left out:** Release (a folder voice has no note-off: the instrument's envelope plays the release; needs a note-off in `FolderVoice` to come back), Polyphony (TrackWerk's voices), and the effects above.
- **Presets:** 8: the original's Default, Bright, Mellow (its Autopan and Tremolo need the LFO), plus Soft Touch, Bell Tine, Short Pluck, Long Ballad, Detuned.
- **CPU:** 0.15 % of a PC core per voice (`--bench`), as light as the DX7 (0.15 %), under DCO POLY (0.33 %) and MD (0.65 %). Miyoo Mini estimate 10.6 %.
- **Level:** peak 0.30 on its first sound at 220 Hz (velocity 100), about 7.5 dB under the DX7's first sound (0.70) and 6 dB under PIANO (0.59). Kept at the original's level (its 0.2 volume); a trim is a one-line change if the listen says so.
- **Built ahead:** nothing (the stereo is only a per-note pan).
- **Not proved:** no side-by-side render against the JUCE original (it needs JUCE). The code follows the original line by line; the listen decides.
