# Maqam microtones

Written 2026-12-20 from the roadmap item "Maqam microtones" (agreed 2026-11-19). Decisions made here by the spec
writer, open to the user's review.

## Goal

Play Arabic, Turkish and Persian maqam music in tune. Each scale degree already stores a cents offset in songs and
`.pts` files (`Scale::offset`, `songcore/model.h`, −2400..+2400, marked ⏸️ unused) but nothing plays or shows it.
Make it real: a note snapped by a scale plays at its degree's offset.

## Decisions

- **Where the cents travel:** the scheduler already turns a note into a `frequency` (`ScheduledNote`,
  `note-queue.h`). When a scale snaps a note, the scheduler multiplies that frequency by `2^(cents/1200)` of the
  degree. For offset 0 the factor is exactly 1.0f and is skipped, so every existing song renders bit for bit the
  same and the event layout doesn't change.
- **Which notes:** only notes a scale acts on (the track's scale from `SCA`/`SCG` or the song's scale) take the
  offset. A note typed while the scale is chromatic and every offset 0: unchanged. A chromatic scale with offsets
  (all degrees enabled, some shifted) does shift notes: that is how a maqam with every note "in" is written.
- **Samples:** exact (the voice's rate). **Each chord note** (`CHD`, the chord banks) takes its own degree's offset
  through its own `chordRatio`.
- **Synths:** exact (they take a frequency).
- **SoundFonts:** TinySoundFont's per-channel tuning (`tsf_channel_set_tuning`, one channel per track). One tuning
  per channel means a chord's notes share the root's offset, and a release tail retunes when the next note starts.
  Accepted: no change to TinySoundFont (no vendor edit). The manual says SoundFont chords in maqam play the root's
  offset. (`fluidsynth-eval.md` would remove the limit: FluidSynth tunes per key.)
- **External MIDI:** approximately, through pitch bend on the track's channel (`MPB`'s path), range ±2 semitones;
  chords share one bend. Shown in the manual.
- **Offsets outside ±100 cents** are allowed (the stored range), so a degree can be moved a whole step for scales
  that need it.

## Controls

### SCALE screen

- A **CENTS** column beside each of the 12 degrees: A+Left/Right ±1 cent, A+Up/Down ±10, A+B back to 0. Values
  shown as `+50`, `-14`, `0`. Range −2400..+2400 as stored.
- The cursor moves into it with Right from the degree's on/off cell (today the last column).

### Maqam presets

SCALE's NAME list (built-in scales) gains maqam presets with their usual 24-tone-equal offsets (quarter tones as
±50 cents): Rast, Bayati, Saba, Sikah, Huzam, Hijaz, Nahawand, Kurd, Ajam, Jiharkah, Nikriz, Hijazkar. Each is a
plain scale (12 degrees on/off plus offsets) the user can adjust for regional intonation (Turkish makam players
use smaller shifts, e.g. −14 to −20 cents). Names in Latin letters.

### PHRASE

A note that will sound shifted (its degree has an offset) shows a small mark after the note name: `↓` flat,
`↑` sharp (two pixels, the theme's label colour). Wide mode and 4:3 alike.

## Screens

SCALE (cents column, presets), PHRASE (marks). No new screen.

## File format and version

- No new field: `offset` already saves. Today it is always 0 and old apps ignore it, so a song with offsets
  opened in an older app plays in 12-tone. It sounds different, so a song with any non-zero offset saves with the
  next format number, `minReader` raised. `.pts` scale files: the next scale format number, likewise.
- Upstream cost: upstream stores `offset` too (same model) but doesn't play it; songs play in 12-tone there.

## Platforms

One multiply per note start. No cost anywhere.

## Real time

The offset is applied in the scheduler (UI/sequencer side) into the note's frequency. Live scale edits reach new
notes only, through the existing scale update path; nothing new on the audio thread except the SoundFont tuning
call, which the SoundFont voice already makes per note start on the audio thread with no allocation.

## Owns / doesn't own

- Owns: playing and editing offsets, maqam presets, PHRASE marks.
- Doesn't own: the chord list (`chord-editor.md`, chords follow offsets through this spec's rule), SoundFont engine
  choice (`fluidsynth-eval.md`).

## Tests

- Every golden bit-identical (all offsets 0).
- A sample at C-4 in a scale with D −50 cents: D-4 plays at exactly 2^(1.5/12) of C (host render, pitch check).
- A chord with two shifted degrees: each note at its own ratio.
- `.pts` round trip keeps offsets.

## Help

SELECT help for the CENTS column and the maqam presets; `SCA`/`SCG` help mentions offsets; manual: a "Maqam and
microtones" section with the SoundFont and MIDI limits.

## Out of scope

- More than 12 degrees per octave (a 24-note scale), scales that change by direction (ascending/descending maqam
  forms: switch scales with `SCA`), per-note microtuning commands.
