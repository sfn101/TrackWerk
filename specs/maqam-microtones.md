# Scale tuning (maqam and microtones)

Written 2026-12-20 from the roadmap item "Maqam microtones" (agreed 2026-11-19). Decisions made here by the spec
writer, open to the user's review.

## Goal

Play maqam and any other microtonal music in tune, on everything that makes a sound. The user's decision
(2026-12-24): **tuning lives in the scale**, nowhere else, and affects the whole song, notes and chords alike.
**Every sound source follows it**; "the engine can't" is a thing to fix, not a limit to document.

`Scale::offset` (cents per degree, −2400..+2400, `songcore/model.h`) already saves; nothing plays or shows it yet.

## Decisions

Three jobs, one place each:

| Job | Where | What it decides |
|---|---|---|
| Which notes sound together | CHORD screen, `CHD` | The shape, exactly as designed |
| Which notes the keys give, and how each is tuned | SCALE screen | On/off and cents for each of the 12 notes |
| Making the pitch | Sample, SoundFont, synth, MIDI | Plays the exact pitch it is given |

- **A chord plays exactly the shape designed.** The scale no longer moves a chord's notes: `chord_notes` loses its
  `scale` and `key` arguments and the snapping inside it. For a minor chord, pick the minor shape. The note typed in
  the phrase is still held to the scale, as today, and the chord is built on it.
- **Tuning covers all 12 notes, also those switched off.** Off only means a typed note doesn't land there. A chord
  note that falls on one still finds its tuning.
- **One rule for every pitch:** cents = `offset[(sounding note − key) mod 12]`, by the note that sounds. It applies to
  phrase notes, each chord note, and every whole-semitone move (`PIT`, `ARP`, table transpose, a table's `CHD`), so
  an arpeggio is as in tune as the chord. Slides glide between tuned pitches. A chromatic scale with tuning works.
- **Exempt as today:** an instrument with TRANSPOSE off, and slices.
- **Pitch travels with cents.** A chord note is an int8 semitone today (`NoteOnPayload::chord`), which would lose the
  quarter tone. The note and each chord note carry semitones plus cents to the engine. The engine also gets the
  scale's 12 cents and key at note start, for tables. A shift of 0 is skipped, so untuned songs render the same.
- **Samples:** each note at its own rate.
- **SoundFonts:** each key gets its own shift through `tsf_channel_set_key_shift`, already in our TinySoundFont for
  slides, so a chord's notes tune separately. To handle: note-on resets the shift to 0, and the shift matches by
  key, so a release tail of the same key must keep the tuning it had.
- **Synths:** they are started with a frequency, and chords give each note its own voice (`chords-on-synths.md`).
  Several round to a key to choose a sample or patch zone; each must add the remainder back. The test below covers
  every synth, and one that fails is fixed. Real chips have pitch steps (YM2151: 1/64 semitone); nearest step.
- **External MIDI:** a single note is tuned by pitch bend, scaled to the instrument's BEND. A channel has one bend, so
  a chord whose notes need different tuning uses one MIDI channel per note: CHORD CHANNELS on the MIDI instrument,
  1 (default) to 4 *(default)*, on the row beside BEND, drawn `CHORD CH`; it stops at channel 16. The receiving gear must listen on those channels; at 1 the root's bend is shared.

## Controls

### SCALE screen

- A **TUNE** column (cents) beside each of the 12 degrees: A+Left/Right ±1 cent, A+Up/Down ±10, A+B back to 0. Values
  shown as `+50`, `-14`, `0`. Range −2400..+2400 as stored. The root has a TUNE too *(default)*.
- The cursor moves into it with Right from the degree's on/off cell (today the last column).

### Maqam presets

SCALE's NAME list (built-in scales) gains maqam presets with their usual 24-tone-equal offsets (quarter tones as
±50 cents): Rast, Bayati, Saba, Sikah, Huzam, Hijaz, Nahawand, Kurd, Ajam, Jiharkah, Nikriz, Hijazkar. Each is a
plain scale (12 degrees on/off plus offsets) the user can adjust for regional intonation (Turkish makam players
use smaller shifts, e.g. −14 to −20 cents). Names in Latin letters. Sikah and Huzam start on
a quarter-flat note, so their own first degree is at −50 and KEY E gives E half-flat *(default)*.

### PHRASE

A note that will sound shifted (its degree has an offset) shows a small mark after the note name: `↓` flat,
`↑` sharp (two pixels, the theme's label colour). Wide mode and 4:3 alike. Drawn as
a small arrow, 6 by 8 pixels with a two-pixel stem *(default)*, in every theme; the side previews don't show it.

## Screens

SCALE (cents column, presets), PHRASE (marks). No new screen.

## File format and version

`offset` already saves, in songs and `.pts` files. CHORD CHANNELS is a new field on the MIDI instrument. No old files
to support.

## Platforms

All platforms. A few multiplies per note start and per table step; no cost while a note holds.

## Real time

The scheduler works out cents for phrase notes and chords. Table steps look them up on the audio thread in the 12
values the note brought with it: fixed arrays, no allocation, no lock. Live scale edits reach new notes only.

## Owns / doesn't own

- Owns: tuning end to end (SCALE screen, scheduler, every sound source), removing chord snapping, maqam presets,
  PHRASE marks.
- Doesn't own: chord shapes and the SMOOTH button (`chord-editor.md`), synth chord voices (`chords-on-synths.md`).

## Tests

- Untuned songs with no chord on a scaled track: goldens unchanged. Chords on scaled tracks change on purpose.
- MAJOR on D in C major plays D F# A: the shape, not a guess.
- Rast (E and B at −50): MAJOR on C plays C, E −50, G, on a sample, a SoundFont and a synth, each within 2 cents.
- **Every synth:** one note at 0 and at −50 cents; the measured difference is 50 ±2 cents, or the chip's nearest
  step. Unpitched synths (drums, noise) are listed and skipped.
- A table arpeggio and a table `CHD` come out tuned like the phrase. A SoundFont release tail keeps its pitch.
- MIDI: bend values for a single note, and for a chord at CHORD CHANNELS 1 and 4.
- `.pts` and `.twx` round trips keep the tuning.

Exceptions the check found, kept as they are *(default)*:

- The NES, AY-3-8910 and SN76489 chips play the nearest pitch their dividers have, up to about 7 cents off.
- B CLOCKED NOISE holds its clock to whole samples, by its author's design: the steps are 63 cents apart at A-4.
- SHAKERS ignores the note, tuned or not, unless its Tune is set to Note.
- A new SoundFont note cuts the one before it, so a release tail is only heard after a note OFF.
- The MIDI file export writes plain notes without effects, so it carries no tuning either.

## Help

SELECT help for the TUNE column, the maqam presets and CHORD CHANNELS; `SCA`/`SCG` help mentions tuning; `CHD`'s help
and the manual's chord section lose "each note of the chord moves into the scale"; manual: a "Scale tuning and maqam"
section, with the MIDI channel rule.

## Out of scope

- More than 12 degrees per octave (a 24-note scale), scales that change by direction (ascending/descending maqam
  forms: switch scales with `SCA`), per-note microtuning commands.
