# Built-in sounds

Agreed with the user on 2026-12-08. Built in the Synth Lab first; the move into the app's Studio comes later.

## Goal

TrackWerk ships realistic instruments so nobody has to hunt for samples, the way Nexus ships its sounds.
That means sax, brass, flute, guitars, basses, strings, choir, mallets and drum kits. Physical models
(STK) couldn't do it, so these are recorded sounds from General MIDI SoundFont banks. They play through
the SoundFont player TrackWerk already has: SF2 and SF3, with only the chosen instrument loaded
(`soundfont-trim.h`).

## Banks

- **Multi-instrument banks only.** Large single-instrument banks are never shipped: Salamander Grand
  Piano, YDP Grand Piano, MuldjordKit and the like.
- **Candidates** (the user's copies are in `H:\Semple Packs\sfzs`):

  | Bank | Size | Licence |
  |---|---|---|
  | GeneralUser GS 2.0.3 | 31 MB SF2 | The author's own: free use, bundling allowed |
  | MS Basic 2.0.0 | 38 MB SF3 | MIT |
  | FF14 (`FF14-c3c6-fixed.sf2`) | 13 MB SF2 | CC0. Made by the user from CC0 sources; not from the game. |

- **Shoot-out:** all of them load in the Lab and are compared by ear and by size. The user decides what
  ships.
- **Every bank can live beside every other.** Nothing in the design assumes a single bank: the list,
  the names, the saving and the index all work with any number of built-in banks at once.
  Keeping them all is a valid outcome of the shoot-out.

## Browsing

- **One entry: REAL INSTRUMENTS.** The built-in sounds are one entry among the synths, so the main
  list stays short. SOUNDFONT FILE (your own .sf2 / .sf3) is its own entry next to it, picked the
  classic way.
- **Categories first.** Picking REAL INSTRUMENTS, in the Lab now and in the Studio later, opens its
  categories. A line above the list always says where you are ("REAL INSTRUMENTS > Winds") and what
  plays, and one click (< CATEGORIES, or REAL INSTRUMENTS again) goes back to the categories.
  There are 8, kept few on purpose:

  | Category | Inside |
  |---|---|
  | Keys | Pianos, electric pianos, organs, harpsichord, clavinet |
  | Guitar & Plucked | Guitars (acoustic, nylon, clean, jazz, overdrive, distortion), harp, banjo, sitar, koto, ukulele, mandolin |
  | Bass | Upright, finger, pick, fretless, slap, synth basses |
  | Strings & Voice | Violin, viola, cello, sections, orchestra, choir, voices |
  | Brass | Trumpet, trombone, horn, tuba, sections |
  | Winds | Sax, clarinet, oboe, bassoon, flutes, recorder, pan pipes, ocarina, harmonica, accordion, bagpipe |
  | Percussion | Vibes, marimba, xylophone, bells, timpani, steel drums, world percussion, drum kits |
  | Synth & FX | The banks' synth leads, pads and sound effects |

- **Then one scrolling list** of every sound in the category, ordered by instrument, so all the flutes
  sit together, then the recorders, then the pan pipes.
- **Names say what the sound is** ("Alto Sax", "Nylon Guitar"). When two banks have the same
  instrument, a short bank tag tells them apart: "Flute", "Flute · FF14", "Flute · GU".
- **Curated:** the list holds the good sounds, not all 128 General MIDI patches of every bank.
  Weak and duplicate patches are left out. Every bank also has an **All patches** entry at the end of
  Synth & FX, so every instrument it holds stays reachable.

## The index

Each built-in bank has a small text index beside it, `<bank file>.sounds.txt`, written by hand. One line per sound:

```
group | name | bank:preset | A B C
Winds | Alto Sax | 0:65 | 128 128 128
```

- A B C are the macros' starting positions, 0..255; 128 = as the bank plays it.
- The index is checked at load time. A bad line is skipped and logged, never trusted: a missing
  preset, an unknown group, a value out of range.
- Banks and indexes live in `Documents\TrackWerk\Sounds\Built-in\`. Both are read once, off the audio thread.

## Shaping (no new engine)

A built-in sound is a SoundFont instrument with a chosen bank and preset, shaped by three macros:

- **A Tone:** brightness, through the SoundFont filter cutoff override (CUT).
- **B Attack:** a soft or sharp start (ATK).
- **C Release:** a short or long tail (REL).

Hidden knobs: decay (DEC), sustain (SUS), resonance (RES), fine tune, velocity response. These are the
overrides the instrument already has; the macros only move them. Effects come from the coming
instrument effects rack. The picker, A/B and the XY pad work as they do for synths.

**No extra preset system.** Each built-in sound already is a preset. A shaped sound is kept as a normal
instrument preset (`.pti`).

## The user's own SoundFonts: separate, the classic way

- The user's own SF2 / SF3 files are not mixed into the built-in groups. They're picked the classic
  way: LOAD a file, then choose the instrument inside it on the PATCH row, as today.
- In the Lab, the picker shows them as their own entry, **SOUNDFONT FILE**, apart from the built-in groups.
- Nothing about loading your own files changes.

## Saving

- A song or `.pti` stores a built-in sound as a reference to the built-in folder, not a full path:
  `/@sounds/<bank file>` plus the preset and the knob values. It therefore opens on any device that
  has the same bank.
- The shipped bank file is never written.
- A missing bank shows **MISSING SOUND** and plays silence, as a missing synth folder does.
- The reference is read as untrusted input: the bank name is a plain file name, never a path that
  leaves the folder, and the bank and preset numbers are range-checked.

## Platforms and performance

- No CPU beyond sample playback. Memory: one instrument per slot, not the bank.
- SF3 files decode their compressed samples when an instrument is chosen, which takes seconds on a
  handheld. The Lab shows that it's loading, and the audio thread never waits for it.

## Licences

The shipped banks' notices go in `docs/licenses/THIRD-PARTY-NOTICES.md`:
- MIT for MS Basic
- GeneralUser GS's own licence text
- CC0 for FF14

## Out of scope (now)

- The Studio's built-in sounds screen in the app: the move after the Lab, like every Lab item.
- Packaging the banks with the release, as part of the "Ship sample pack" roadmap item.
- SFZ files.
- Layering two sounds.
- An arpeggiator or trance gate: the phrase commands do that.
- Editing samples inside a bank.

## Help (for the move into the app)

- A SELECT help entry for the built-in sounds picker: `studio_help.cpp`.
- The SOUNDFONT instrument section in `docs/manual-en.md`: built-in sounds versus your own files,
  and MISSING SOUND.
- Info text in the picker for the groups and the macros.
