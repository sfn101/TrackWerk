# Chords on synths

Written 2026-12-20 from the roadmap item "Chords on synths" (agreed 2026-11-19; item 19a on branch
`chord-editor`, agreed 2026-12-05 after the CHORD preview showed a synth plays the root only). Decisions made here
by the spec writer, open to the user's review. The roadmap asked for a grill-me first; the questions that need the
user are listed at the end.

## Goal

`CHD` (and `CH2`-`CH4`, the chord banks of `chord-editor.md`) plays its chord on samples and SoundFonts today: the
sampler voice runs extra playheads (`sampler-voice.h` `chordExtra`, `chordRatio`), SoundFonts get extra keys. On a
Studio synth only the root sounds. Make every chord command play its chord on synths too.

## Decisions

- **Two ways, by synth kind:**
  1. **Chord engines** (P CHORD, P STRING MACHINE, G CHORD SWARM): one engine plays the chord. Their built-in chord
     tables are replaced by the chord's notes (up to 4, from the song's chord list, snapped to the scale with the
     voicing). Same CPU as today.
  2. **Every other synth:** the chord's extra notes play in extra synth voices from the tail pool
     (`new-note-action.md`), one per extra note, each a copy of the instrument's synth with the same settings,
     started in the same block. Strum (`ARC`) delays apply as for samples.
- **On `VOICE MODE: MONO`** (the default on every device, no tails; typing a chord on such a synth asks to switch to POLY, see `new-note-action.md`) case 2 plays the root only, as today, and PERFORM shows
  `CHORDS: ROOT`. Chord engines (case 1) play the full chord on every device. This keeps handhelds' CPU unchanged.
- **Mono synths stay mono:** a synth whose info says it is monophonic by nature (ACID BOX, the 303 type, SID's
  single voice, MD MINI in mono mode) plays the root only and its page says `CHORDS: ROOT ONLY`.
- **Level:** n notes come out at √n the gain each, as the sampler's chords do, so a chord is as loud as one note in
  power.
- **LEG onto a chord** (`pockettracker-imports.md`): each chord note slides from the previous chord's matching note,
  as on samples.

## Chord swarm engine

The roadmap's "Chord swarm engine (Hypersynth-style)", one Braids SAW SWARM per chord note (4 × 7 saws), is **not**
designed here. `synth-candidates-2026-12.md` lists G CHORD SWARM as already built; a second chord swarm would be the
same sound twice (`synth-guidelines.md` "Never the same code twice"). This spec makes G CHORD SWARM read the
song's chord (case 1). If the user still wants the Braids-saw flavour, it is a candidate in the synth build list,
owned there, and it plugs into case 1 unchanged.

## Controls

None new. The chord commands, the CHORD screen and Harmony work as today. The INSTRUMENT page of a mono synth
shows `CHORDS: ROOT ONLY` in its info line.

## Screens

No new screen. PERFORM's track tile shows `CHORDS: ROOT` when tails are off and a synth chord was cut down.

## File format and version

No format change: `CHD`/`CH2`-`CH4` and the chord list already save. Songs that already have CHD on a synth sound
fuller after this change (in POLY). That is the agreed intent and the user accepted it (2026-12-21); it goes in the
release notes.

Upstream cost: none new (upstream plays the root on synths, as before).

## Platforms

- Chord engines: no change.
- Other synths: CPU × number of chord notes, only in POLY. Windows and Android are the target;
  handhelds keep the root unless the user switches to POLY.

## Real time

- Extra notes take voices from the pre-made pool; no allocation. A synth copy is the voice's synth set to the
  instrument's values when the voice starts (a value copy, the way a voice already starts a synth).
- The chord engines get the chord's notes through the voice's note start data (a small fixed array of 4 ratios),
  read once per note.

## Owns / doesn't own

- Owns: chords on synths, both cases, and G CHORD SWARM / P CHORD / P STRING MACHINE reading the song chord.
- Doesn't own: the chord list, banks and CHORD screen (`chord-editor.md`), the voice pool (`new-note-action.md`),
  a new chord swarm synth (`synth-candidates-2026-12.md`).

## Tests

- Every golden without CHD on a synth renders bit for bit the same.
- CHD on a synth with tails: equals the root voice plus three voices at the chord's ratios, at √4 gain.
- P CHORD with a song chord: plays exactly the chord's notes (pitch check by FFT on a host render).
- MONO: root only, bit-identical to today.

## Help

Update `CHD`/`CH2`-`CH4`'s SELECT help and FX helper line ("plays on synths too; root only on mono synths and with
VOICE MODE MONO"), the CHORD screen help, Studio's chord engine entries in `studio_help.cpp`, and the manual's chord
section.

## Out of scope

- More than 4 notes, per-note synth settings inside a chord, chords on external MIDI (already sends notes).

## For the grill-me

- **Decided 2026-12-21: accepted.** Old songs with CHD on a synth sound fuller once chords play on synths (in POLY;
  in MONO they stay root-only). CHD was always meant as a chord. Say so in the release notes.
