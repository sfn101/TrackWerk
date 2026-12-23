# MIDI file import

Written 2026-12-20 from the roadmap's import items; decisions made here by the spec writer, open to the user's
review. 2026-12-23: imports from other trackers were dropped; MIDI file import stays.

## Goal

Open a MIDI file (`.mid`) as a TrackWerk copy, the way M8 songs open today (`studio/m8_import.h`). The original
file is never written, changed or moved (CLAUDE.md: imported formats are read-only). The result is close, not always
identical, and a report says what changed.

## The reader

- **One pure function** in `native/songcore/import/`: `ImportResult read_midi(bytes)` returning a `Project`, a report
  and a one-screen summary, as `M8Import` does. No I/O inside the reader; the caller hands it the bytes.
- **Untrusted input:** every count, index, length and offset is range-checked against the file size before use. A
  broken file gives `CAN'T READ THIS FILE` and the open song is untouched.
- **Mapping** (needs `sixteen-tracks.md`): 16 channels → 16 tracks, General MIDI programs → the built-in SoundFont
  sounds (`built-in-sounds.md`). Notes quantised to steps at a chosen grid (1/16 default); overlapping notes on one
  channel become `CHD`/`CH2`-`CH4` chords when they start together, else spread to free tracks. Velocities → volume.
  Tempo map → `TEMPO` and `TPO` (`tempo-command.md`). Identical phrases and chains are merged with `clean-dups.md`'s
  merge.
- **The report:** written beside the imported song as `<name>-import.txt` and shown in a box after loading: what was
  translated, what was dropped and why. Same box as the M8 import.
- **Does it fit:** a song needing more tracks than it can have is trimmed to the first ones that play notes, with the
  report naming what was left out. More phrases or chains than fit go into banks (`phrase-chain-banks.md`); without
  banks, `TOO LONG: FIRST N ROWS IMPORTED`.
- **Saving** writes `.twx` under `Songs/`.

## Controls and screens

- LOAD lists `.mid` beside `.twx` and `.m8s`. A opens one: a progress strip, then the report box (A closes it). No new
  combo, no new screen.

## File format and version

No new song format: an import saves as any song does. The original is only read.

## Platforms

- All platforms; the reader is plain C++.
- Large files are read on the background worker with the progress strip; measured on a handheld.
- Android: files picked through `SafStorage` are read as bytes; nothing is written next to them.

## Real time

None: reading happens before the song is handed to the engine, as with M8.

## Owns / doesn't own

- Owns the reader and the report box.
- Uses `clean-dups.md` (merge), `tempo-command.md` (TPO), `sixteen-tracks.md`, `phrase-chain-banks.md`,
  `built-in-sounds.md`.

## Help

- SELECT help for LOAD lists `.mid` and says originals are never changed.
- Manual: an "Importing MIDI files" section: what comes across and what doesn't.

## Tests

- A few small free test files (public-domain or self-made) in `tests/import/`, each with a golden render hash and a
  golden report.
- Fuzz-style checks: truncated files, absurd counts, offsets past the end. None crashes; each says `CAN'T READ`.
- The original file's bytes and modified time are unchanged after import and save.

## Out of scope

- Other trackers' formats. Exporting MIDI (`midi-export-extras.md`).
