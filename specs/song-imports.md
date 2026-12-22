# Song imports: one framework, many formats

Written 2026-12-20 from the roadmap's import items (LSDJ, MOD, LittleGPTracker / picoTracker, FamiTracker, S3M, XM,
MIDI file, IT, Furnace; agreed 2026-11-19). Decisions made here by the spec writer, open to the user's review.

## Goal

Open songs from other trackers as a TrackWerk copy, the way M8 songs open today (`studio/m8_import.h`). The original
file is never written, changed or moved (CLAUDE.md: imported formats are read-only). The result is close, not always
identical, and a report says what changed.

## The framework (built once, with the first format)

- **One entry point:** `native/songcore/import/` with one reader per format, each a pure function
  `ImportResult read_<format>(bytes, samplePath)` returning a `Project`, a report and a one-screen summary, as
  `M8Import` does. No I/O inside the reader; the caller hands it the bytes.
- **Untrusted input:** every count, index, length and offset is range-checked against the file size before use. A
  broken file gives `CAN'T READ THIS FILE` and the open song is untouched.
- **Samples** inside the file are written as WAVs to `Samples/Imported/<song name>/`, never beside the original.
- **Patterns to phrases:** pattern trackers (MOD, S3M, XM, IT, Furnace) write one phrase per 16 rows per channel and
  one chain per pattern per channel, then merge identical phrases and chains with `clean-dups.md`'s merge. Longer
  patterns become several phrases in the chain; 64-row patterns are 4 phrases.
- **Speed and tempo:** rows-per-beat and BPM become TEMPO and a groove; tempo changes mid-song become `TPO`
  (`tempo-command.md`); speed changes become grooves.
- **The report:** written beside the imported song as `<name>-import.txt` and shown in a box after loading: what was
  translated, what was dropped and why, counts per command. Same box as the M8 import.
- **Does it fit:** a song needing more than the target song's tracks (8, or 16 with `sixteen-tracks.md`) is trimmed
  to the first channels that play notes, with the report naming what was left out. More phrases or chains than fit go
  into banks (`phrase-chain-banks.md`); without banks, `TOO LONG: FIRST N ROWS IMPORTED`.
- **Saving** writes `.ptp` (or `.ptx`) under `Songs/`, never the original's extension.

## Controls and screens

- LOAD lists the formats below beside `.ptp` and `.m8s`. A opens one: a progress strip, then the report box (A closes
  it). No new combo, no new screen.

## The formats, in build order

| # | Format | Needs first | Notes |
|---|---|---|---|
| 1 | **MOD** (ProTracker, `.mod`) | `tempo-command.md` | 4 channels (some 6-8). Read directly: the format is short and documented; no libopenmpt. Arpeggio → `ARC`/arp, slides → `PSL`/`PBN`, vibrato → `PVB`, volume slide → `VSL` (`new-phrase-commands.md`), sample offset → our sample-start command (`FX_OFFSET`), pattern break / jump → chain layout or `HOP` |
| 2 | **LittleGPTracker / picoTracker** (`.lgpt` folder, `.pts`) | none | Same song → chain → phrase model, 8 tracks: near one-to-one. Samples and instruments come along; their table and command names map to ours |
| 3 | **MIDI file** (`.mid`) | `sixteen-tracks.md` | 16 channels → 16 tracks, General MIDI programs → the built-in SoundFont sounds (`built-in-sounds.md`). Notes quantised to steps at a chosen grid (1/16 default); overlapping notes on one channel become `CHD`/`CH2`-`CH4` chords when they start together, else spread to free tracks. Velocities → volume. Tempo map → `TPO` |
| 4 | **S3M** | 16 tracks | 8-16 channels, samples. More than 16: trimmed with a report |
| 5 | **XM** | 16 tracks | Instruments with envelopes → TrackWerk's volume and pan envelopes (MODS) |
| 6 | **LSDJ** (`.lsdsng`, `.sav`) | Game Boy chip synth in the app | Pulse, wave, noise → the GAME BOY synth. Kits live in the LSDJ program, not the song: they need the user's own kit samples, and the report says so. A `.sav` holds many songs: a list to pick one |
| 7 | **FamiTracker** (`.ftm`) | NES chip synth in the app | 5 channels. Expansion chips (VRC6, N163…) needing more than 16 channels, or chips we don't have, are reported |
| 8 | **IT** | 16 tracks, `new-note-action.md` | The richest: NNA, envelopes, instruments. More than 16 channels reported |
| 9 | **Furnace** (`.fur`, old DefleMask) | 16 tracks, the chip synths (AY, SN76489, YM2612 / ymfm, Game Boy, NES) | Channels map to the chip synths; chips we don't have are reported |

Each format is its own branch, built and hand-tested on Windows before the next.

## File format and version

No new song format: an import saves as any song does (the format of what it uses). The originals are only read.

## Platforms

- All formats on every platform; readers are plain C++.
- Large MIDI or IT files are read on the background worker with the progress strip; measured on a handheld.
- Android: files picked through `SafStorage` are read as bytes; nothing is written next to them.

## Real time

None: reading happens before the song is handed to the engine, as with M8.

## Owns / doesn't own

- Owns the import framework, every reader, the report box and `Samples/Imported/`.
- Uses `clean-dups.md` (merge), `tempo-command.md` (TPO), `new-phrase-commands.md` (VSL and others),
  `sixteen-tracks.md`, `phrase-chain-banks.md`, `new-note-action.md`. The M8 import stays as it is and moves into the
  framework only when it is next touched.

## Help

- SELECT help for LOAD lists the formats and says originals are never changed.
- Manual: an "Importing songs" section with a row per format: what comes across and what doesn't.

## Tests

- Per format, a few small free test files (public-domain or self-made) in `tests/import/`, each with a golden render
  hash and a golden report.
- Fuzz-style checks: truncated files, absurd counts, offsets past the end. None crashes; each says `CAN'T READ`.
- The original file's bytes and modified time are unchanged after import and save.

## Out of scope

- Exporting to any of these formats. Live sync with other trackers. Formats not listed (AHX, SID files, VGM).
