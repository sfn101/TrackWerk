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

- **`CHD` replaces a synth's built-in chord, never stacks on it** (decided 2026-12-24). A note without a chord
  command plays the synth's own chord, as today. With one, only the written notes sound, once. Per synth: "Synths
  with a built-in chord" below.
- **Two ways, by synth kind:**
  1. **Chord engines** (the synths marked "one engine" below): one engine plays the chord. Their built-in chord
     tables are replaced by the chord's notes (up to 4, from the song's chord list, as designed, with the
     voicing, each note tuned by the scale: `maqam-microtones.md`). Same CPU as today.
  2. **Every other synth:** the chord's extra notes play in extra synth voices from the tail pool
     (`new-note-action.md`), one per extra note, each a copy of the instrument's synth with the same settings,
     started in the same block. Strum (`ARC`) delays apply as for samples.
- **On `VOICE MODE: MONO`** (the default on every device, no tails; typing a chord on such a synth asks to switch to POLY, see `new-note-action.md`) case 2 plays the root only, as today, and PERFORM shows
  `CHORDS: ROOT`. Chord engines (case 1) play the full chord on every device. This keeps handhelds' CPU unchanged.
- **Mono synths stay mono:** a synth whose info says it is monophonic by nature (ACID BOX, the 303 type,
  MD MINI in mono mode) plays the root only and its page says `CHORDS: ROOT ONLY`.
- **Level:** n notes come out at √n the gain each, as the sampler's chords do, so a chord is as loud as one note in
  power.
- **LEG onto a chord** (`pockettracker-imports.md`): each chord note slides from the previous chord's matching note,
  as on samples.

### Choices made while building (2026-12-25), all *(default)*

- The root is the lowest written note, and the first voice.
- Strum (`ARC`) works on case 2 only: a chord engine has one strike for all its notes.
- Only the part of VOICE MODE that chords need is built here: the setting, the pop-up for chord commands and the pool
  (24 voices, 8 on Android, made the first time POLY is turned on). Tails, NNA and layers stay with `new-note-action.md`.
  When the pool is short, the upper chord notes are dropped.
- The pop-up's title is `NEEDS POLY VOICES. SWITCH?`: the longer wording doesn't fit the box.
- On the INSTRUMENT page `CHORDS: ROOT ONLY` (or `ONE NOTE = CHORD. CHD REPLACES IT`) ends the SAMPLE section's line; in
  the new look's Studio it stands under the macros, or over the key line on an ADVANCED tab.
- PERFORM shows `CHORDS: ROOT` with the track numbers in the CPU PER TRACK header, not in each track's tile.
- The JUNO-60's arpeggiator takes keys, so its chord notes are whole semitones; its mode and octave range still work.
- Rings with polyphony above 1 retunes the notes still ringing. On both R synths the first string of every chord note is
  plucked, and they ring equally long.

## Synths with a built-in chord

Found by reading the engines' code on 2026-12-24, not by listening. Without the rule above, a 4-note `CHD` would give
up to 16 notes, some of them never written (C major on a major-chord synth adds G#, B and D).

| Synth | With `CHD` | Way |
|---|---|---|
| P CHORD, P STRING MACHINE, B WAVE PARAPHONIC, G CHORD SWARM | The written notes replace its four; unused ones are silent | one engine |
| P CHIPTUNE | The written notes replace the ones it arpeggiates or plays together | one engine |
| SID CHIP | Its arpeggio steps through the written notes at Arp speed, also when the Arp knob is Off *(default)*: it has one voice | one engine |
| E CHORD, E BOWED CHORD, E AIR CHORD, E STRUCK CHORD, E HYBRID CHORD | The five strings are tuned to the written notes; spare strings double them, the root first | one engine |
| R QUANT STRINGS, R SYMPATHETIC | The strings (up to eight) are tuned to the written notes; spare strings double them, the root first | one engine |
| JUNO-60, arpeggiator on | The arpeggiator runs through the written notes, as if those keys were held. Off: a voice per note | one engine / voice per note |
| B TRIPLE SAW, SQUARE, TRIANGLE, SINE | 2nd and 3rd oscillator intervals of a semitone or more go to unison; smaller detune stays *(default)* | voice per note |

- **Doubled strings** stay at the written pitch, no added octaves *(default)*, with the engine's own tiny detune
  where it has one.
- **Chord knobs:** while a chord command plays, the synth's own chord, inversion and arpeggio-type knobs do nothing
  (the chord editor's voicing decides), and modulation on them is ignored. Arp speed still works.
- **Fallback:** if a synth sounds bad this way in the hand test, it ignores `CHD`, keeps its own chord, and its page
  says `ONE NOTE = CHORD, NO CHD`.
- **Left alone:** detune and unison (S SUPER SAW, B SAW SWARM, REESE BASS), organs and ensembles, PHASE FLOCK and MME
  (their intervals are part of the tone), and presets that tune oscillators apart on any other synth.
- **Vendored engines** (Plaits, Braids, Elements, Rings): each gets one small optional input, "use these notes",
  marked `// TrackWerk:`. Not set, the engine runs its original code.

## Chord swarm engine

The roadmap's "Chord swarm engine (Hypersynth-style)", one Braids SAW SWARM per chord note (4 × 7 saws), is **not**
designed here. `synth-candidates-2026-12.md` lists G CHORD SWARM as already built; a second chord swarm would be the
same sound twice (`synth-guidelines.md` "Never the same code twice"). This spec makes G CHORD SWARM read the
song's chord (case 1). If the user still wants the Braids-saw flavour, it is a candidate in the synth build list,
owned there, and it plugs into case 1 unchanged.

## Controls

No new controls. The page of a synth that always plays a chord shows `ONE NOTE = CHORD. CHD REPLACES IT` in its info
line; the synths that do it only with a setting show it while that setting is on. The chord commands, the CHORD screen and Harmony work as today. The INSTRUMENT page of a mono synth
shows `CHORDS: ROOT ONLY` in its info line.

## Screens

No new screen. PERFORM's track tile shows `CHORDS: ROOT` when tails are off and a synth chord was cut down.

## File format and version

No format change: `CHD`/`CH2`-`CH4` and the chord list already save.

## Platforms

- Chord engines: no change.
- Other synths: CPU × number of chord notes, only in POLY. Windows and Android are the target;
  handhelds keep the root unless the user switches to POLY.

## Real time

- Extra notes take voices from the pre-made pool; no allocation. A synth copy is the voice's synth set to the
  instrument's values when the voice starts (a value copy, the way a voice already starts a synth).
- The chord engines get the chord's notes through the voice's note start data (a small fixed array of 4 exact ratios, cents included),
  read once per note.

## Owns / doesn't own

- Owns: chords on synths, both cases, and every synth with a built-in chord reading the song chord.
- Doesn't own: the chord list, banks and CHORD screen (`chord-editor.md`), the voice pool (`new-note-action.md`),
  a new chord swarm synth (`synth-candidates-2026-12.md`).

## Tests

- Every golden without CHD on a synth renders bit for bit the same.
- CHD on a synth with tails: equals the root voice plus three voices at the chord's ratios, at √4 gain.
- Every synth in "Synths with a built-in chord", with 2-, 3- and 4-note chords: a host render holds the written notes
  and no others (FFT; harmonics and the engine's sub-octave bass allowed, arpeggios checked step by step). The test
  sets the synth's own chord to one that clashes, so a leftover built-in note fails it.
- The same synths without `CHD` render bit for bit as today, and a plain note after a `CHD` note gets the synth's own
  chord back.
- Level of 2-, 3- and 4-note chords on those synths: within 3 dB of each other *(default)*.
- MONO: case 2 plays the root only, bit-identical to today (the B TRIPLE synths: the root with their intervals off).

## Help

Update `CHD`/`CH2`-`CH4`'s SELECT help and FX helper line ("plays on synths too; root only on mono synths and with
VOICE MODE MONO; replaces a synth's own chord"), the CHORD screen help, Studio's chord engine entries in `studio_help.cpp`, and the manual's chord
section.

## Out of scope

- More than 4 notes, per-note synth settings inside a chord, chords on external MIDI (already sends notes).

## For the grill-me

- **Decided 2026-12-21:** chords play on synths in POLY; in MONO they stay root-only. CHD was always meant as a chord.
  Say so in the release notes.
- **Decided 2026-12-24:** `CHD` replaces built-in chords. Hand test: each synth in the table, own chord against `CHD`,
  by ear; the E and R strings are the least certain.
