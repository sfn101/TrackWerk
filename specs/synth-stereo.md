# Synth stereo output

Written 2026-12-20 from the roadmap item "Synth stereo output" (agreed 2026-11-19, moved out of Optimisation
2026-11-25 as a sound feature). Decisions made here by the spec writer, open to the user's review.

## Goal

`Synth::next` returns one value (`studio/synth.h`: `float next(float hz, float sampleRate)`), so every synth is
mono: Rings and Elements throw away the stereo they make, the electric piano can't pan its tremolo, Monk's delay
can't spread, PicoVintage and string machines lose their ensemble width. Let a synth hand the voice two channels;
mono synths stay exactly as today, at the same CPU.

## Decisions

- **A second entry point:** `void nextStereo(float hz, float sampleRate, float& l, float& r)`. The default calls
  `next` and writes it to both sides, so nothing changes for a synth that doesn't override it.
- **A synth says it is stereo** with a flag in its info (built-in table in `synth.cpp`, `FolderSynthInfo` for
  folder synths). Only flagged synths go through `nextStereo`; the voice keeps today's mono path for the rest, so
  CPU and output are bit-identical for mono synths.
- **Where the stereo goes:** the instrument chain's existing stereo path, the one stereo WAVs and SoundFonts use
  (`chain.processStereo` in `engine-mix.cpp`). The instrument's PAN on a stereo synth works as a balance, as it does
  on stereo samples today.
- **A `WIDTH` row** on stereo synths only (INSTRUMENT, and the Studio's shared sections in `studio-redesign.md`):
  0 = mono sum, 100 % = as the synth makes it. Default 100 %.
- **The modular rule:** a stereo effect inside a synth that the instrument rack also has (chorus, delay) is not
  kept for width (`instrument-effects.md`, batch 14 drops those). Stereo here means stereo the synth makes itself:
  Rings/Elements' two outputs, a rotary or tremolo that is part of the instrument, the string machine's ensemble,
  per-voice spread in unison synths.

## First users, in order

1. Rings and Elements (already stereo inside, today summed).
2. Electric piano tremolo pan (mda ePiano, Lab 130) and the organ's rotary (PicoVintage YC, the organ pick in
   `synth-candidates-2026-12.md`).
3. Unison and ensemble synths: G CHORD SWARM, S SUPER SAW, the string machine, Monk.
Each synth's move to stereo is done in its own batch or in the app move, with a Lab listening check; this spec only
builds the path and the first group.

## Controls

None but `WIDTH`. No new combos.

## Screens

INSTRUMENT (the `WIDTH` row under PAN, shown only for stereo synths); the Studio synth page's shared section.

## File format and version

- `width` saved per instrument only when not 100 % and the synth is stereo. A song that saves it uses the next
  format number with `minReader` raised only if width is below 100 % (an older app would play it wide). Upstream
  cost: upstream plays these synths mono.
- **Old songs with Rings or Elements become stereo.** Their mono sum is the same as today's, so a song heard in
  mono is unchanged; in stereo it is wider. Rendering a song saved before this change with `WIDTH` 0 is the way back.

## Platforms

- A stereo synth costs the second channel's work in its chain (about one extra filter pass and drive per sample),
  only for flagged synths. Handhelds play them in stereo too; no LIGHT/FULL tie (`playback-quality.md` decides only
  what it lists).

## Real time

No allocation; the voice gets a second float. Synth voices on spare cores (`synth-cores.md`) render into per-voice
buffers: those buffers become stereo for flagged synths (made at start at the stereo size, so no allocation when a
synth changes).

## Owns / doesn't own

- Owns: `nextStereo`, the stereo flag, `WIDTH`, the first group's stereo.
- Doesn't own: each later synth's stereo (its batch), the instrument rack's stereo effects (`instrument-effects.md`).

## Tests

- Every golden with mono synths bit-identical.
- Rings with `WIDTH` 0 renders bit-identical to today's Rings.
- A stereo synth's L+R sum equals today's mono output (where the engine's mono was the sum).

## Help

SELECT help for `WIDTH`; the Studio synth entries for each stereo synth say "stereo" (`studio_help.cpp`); manual:
a line in the synth section.

## Out of scope

- Stereo for every synth in this item, stereo MODs (pan LFOs exist), surround.
