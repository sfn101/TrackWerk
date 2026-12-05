# Chord editor

Agreed 2026-11-19, detailed 2026-11-20 after a grill-me session.

## Goal

The song's 16 chords become editable song data. Today they are 16 fixed shapes (`songcore/chords.h` `CHORDS`). `CHD xy`
picks a chord (x) and one of 16 voicings (y).

## The CHORD screen

The CHORD screen is built like SCALE. It sits **above SCALE, off the grid** (decided 2026-12-05: the 5×5 map has no
room for a sixth row): R+UP on SCALE reaches it, R+DOWN goes back, R+LEFT/RIGHT drop to PHRASE. On CHORD the map
shows `CH` over `SC`; on SCALE a small arrow over its cell says there is one more screen up.

| Row | What it does |
|---|---|
| SLOT 00-0F | Which of the song's 16 chords is edited |
| NAME | A+LEFT/RIGHT cycles the built-in presets; editing a note adds `*` (`MINOR 7*`). A opens the keyboard to type a name of up to 12 characters, which `CHD`'s hint and the chord pen's list show |
| NOTE 1-4 | Each an interval above the root, shown as a number and a name (`+3  b3`, `+7  5`, `+10  b7`, `+14  9`). A+UP/DOWN moves a semitone, A+LEFT/RIGHT an octave, range +1 to +36 (widened 2026-12-05 so any four-note chord fits; a note already in the chord is skipped). NOTE 1 is always the root (+0). A row can be `--` (unused): **A+B clears a note and the notes below move up** (no gaps), **A on a `--` row brings one back** at the value last cleared (decided 2026-12-05) |
| VOICING | Preview only: the voicing START plays. Nothing is stored |
| SOUND | (added 2026-12-05 after the second hand test) Preview only: PIANO, E.PIANO, PAD, BOWED, ORGAN, HARP, VIBES (four built-in voices) or INST (the current instrument). B+UP/DOWN changes it from any row. Nothing is stored |
| KEYS | (added 2026-12-05 after the first hand test) Three octaves of keys from the root, drawn like SCALE's: chord notes lit, song scale 00 dotted, root marked. LEFT/RIGHT moves, A adds or removes a key (four notes max, root stays) |
| SAVE / LOAD | `.ptc` chord files in `Chords/`, with save-under-new-name.md and refuse-newer-files.md |

- **Triads:** a chord with 3 used notes doubles its root an octave up as its fourth note, as today, so all 16 voicings
  still work. A chord of 1 or 2 notes repeats its notes an octave up the same way.
- **Hearing a chord:** START plays the chord at C-4 in the VOICING row's layout on the SOUND row's sound; START again
  stops it, and so does leaving the screen. While it rings, edits are heard live: the poll re-sends the chord's notes and
  only a changed note is struck again; a new slot, voicing or sound restarts it.
- **Preview sounds (2026-12-05):** a Studio synth plays CHD's root only (synth voices are mono), so the screen has its
  own four-voice player (`native/chord-preview.h`), mixed after the master chain like the metronome. PIANO, BOWED,
  ORGAN, HARP and VIBES are two VCSL notes each (CC0, `content/Preview/Chords/`, about 2 MB, read by the app and not
  copied into the user's folders); E.PIANO (2-op FM) and PAD (detuned saws) are made in code at start. VCSL has no
  violin, so BOWED is a bowed psaltery. Playing chords on synths in songs is the next roadmap item.
- **The header** shows `USED ON n STEPS` (or `NOT USED`), so you can see what an edit affects: every `CHD` using that
  slot.

## Presets

One built-in chord list for the whole app:
- today's 16 shapes;
- the shapes only Plaits' chord engine has: octave, fifth, 6/9, spread major 10th, dominant 7♭9, half-diminished, fully
  diminished, as 4-note shapes. Named `OCTAVE`, `FIFTH`, `6/9`, `SPREAD 10`, `7 FLAT 9`, `HALF DIM`, `DIM 7`: the grid
  font has no lowercase, so `b9` would read `B9`.

- **Nothing else is forbidden:** clusters and wide spreads are real chords. Maqam quarter tones will need a cents value per
  note later; the note list leaves room for that without a format break.
- **Factory files:** the first time `Presets/Chords` is empty, all built-in chords are written there as `.ptc`.
- **START** falls back to the first instrument with a sound when the current one has none.
- **More presets (2026-12-05):** `7 SUS4`, `MIN MAJ 7`, `AUG 7`, `DOM 9`, `DOM 13`, `MAJ 7 #11`, `QUARTAL`, `CLUSTER` (31 in all).

## Songs

- A new song, and an old song with no chord data, starts with today's 16 shapes in today's order. Old songs sound
  exactly the same.
- Each chord's notes are stored as a **list**, so a later item can allow more than 4 without a format change. Only the
  screen enforces 4 (`CHORD_MAX_NOTES`).
- **File format:** song chords raise the song's `version` and `minReader` to **4**. An older app would play the fixed
  shapes instead, so it refuses the song. A song whose chords are all the built-in 16 saves no `chords` and keeps its
  lower format. Upstream has no format numbers, so 4 collides with nothing there; upstream cannot read a song's own
  chords (it plays its fixed table).
- **Where chord files live:** `Presets/Chords`, made on first use, like the other preset folders.
- **The audio engine** gets a copy of the 16 chords for a table's CHD (`AudioEngine::setChord`), re-sent every UI poll.

## Who reads the song's chords

- `CHD`, through `chord_voicing` / `chord_notes`, which now take the song's chord table instead of the constant.
- HARMONY.
- Later, Chords on synths.

## Tests

- **Old songs:** they load today's shapes, and every `CHD` byte gives bit-identical notes to the old constant table.
- **Editing:**
  - an edited chord changes its `CHD` notes;
  - a 3-note chord doubles its root;
  - all voicings work on edited chords.
- **Files and rules:**
  - `.ptc` save and load;
  - the usage count;
  - the new-name and refuse-newer rules for chord files and for songs with chords.

## Out of scope

- More than 4 notes.
- Chords on synths (the next item).
- Per-step chord editing outside `CHD`.

## Help

- SELECT help for every CHORD row (`help_text.h`).
- `CHD`'s hint (`fx_helper.h`) shows the chord's name.
- Manual: a CHORD screen section, and the screen map updated.
