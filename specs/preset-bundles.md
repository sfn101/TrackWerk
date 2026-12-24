# Instrument presets that carry their sample

Written 2026-12-20 from the roadmap item (planned 2026-12-03). Decisions made here by the spec writer, open to the
user's review.

## Goal

Today a `.pti` keeps only the sample's path, so a preset shared through `Presets/Inbox/` plays silence on another
machine. SAVE PRESET can now include the sample (or SoundFont), so a preset works anywhere.

## Controls

- **SAVE PRESET** (INSTRUMENT, as today) gains one row in its name box: `SAMPLE: INCLUDE / PATH ONLY`
  (A+LEFT/RIGHT). INCLUDE is the default when the instrument plays a sample or SoundFont; synths have no row.
- **LOAD PRESET** lists `.ptiz` files beside `.pti`. A loads one as today.

## How it is stored

- **INCLUDE** writes one file, `<name>.ptiz`: a zip (the song-bundles wrapper, `native/common/zip_file`) with
  `preset.pti` and `samples/<file>`. One file is easier to share than a `.pti` with a file beside it.
- **PATH ONLY** writes a plain `.pti`, exactly as today.
- A trimmed SoundFont (only the chosen instrument, `soundfont-trim.h`) is stored, not the whole bank.

## Loading

- The sample is unpacked to `Samples/Presets/<preset name>/` (a taken name gets `_2`, `_3`), and the loaded
  instrument points there. The `.ptiz` itself is never changed.
- Same refusals as song bundles (`../` paths, absurd sizes, more than 16 entries for a preset).
- If the same file (same size and content hash) is already in `Samples/Presets/`, it is reused, not copied again.

## File format and version

- `.pti` inside is unchanged (instrument format stays as it is).
- `.ptiz` is new; a user can unzip it by hand and load the `.pti` inside.

## Platforms

- Same as song bundles. Android: `Samples/Presets/` is inside the TrackWerk folder the app already has access to.
- A sample is usually a few MB, so there is no cost worth measuring on handhelds.

## Real time

Nothing on the audio thread. Packing and unpacking run where SAVE PRESET and LOAD PRESET run today.

## Owns / doesn't own

- Owns `.ptiz` and the INCLUDE row.
- The zip code belongs to `song-bundles.md`; build that first.

## Help

- SELECT help for SAVE PRESET's SAMPLE row and for LOAD PRESET (`.ptiz`).
- Manual: the presets section gains "Sharing a preset with its sample".

## Tests

- Save a sample instrument as `.ptiz`, delete the sample, load the preset: it plays the same (render compare).
- A second load of the same preset reuses the unpacked file.
- A `.ptiz` with a `../` entry is refused.

## Out of scope

- Packing whole instrument folders or kits; presets for synths (they have no files).

## As built

- The row is a `SAMPLE:` line under the keyboard's ABORT/APPLY, not a cursor row: A+LEFT/RIGHT works from any key.
  A types on its release while the line is shown. *(default)*
- Built-in sounds count as present everywhere: no row, plain `.pti`. *(default)*
- "Already there" compares the bytes, against files one folder deep in `Samples/Presets/`.
- `Presets/Inbox/` takes `.ptiz` too. Sample credit sidecars (`.source.json`) are not packed.
