# 16 tracks and five FX columns

Written 2026-12-20 from the roadmap item (agreed 2026-11-18, redesigned 2026-11-19). Decisions made here by the spec
writer, open to the user's review.

## Goal

A song is either 8-track or 16-track. 16-track songs get five FX columns on PHRASE and 256 instruments and tables.
There is no device setting: the song decides. 8-track songs stay exactly as today.

## What changed since the roadmap note

- **Chord banks are no longer a 16-track feature.** `chord-editor.md` gives every song four banks (`CHD`, `CH2`,
  `CH3`, `CH4`, codes in `command-codes.md`). The raised `CHD²` / `CHD³` plan is dropped, and so is the
  `CHD²/³ CHORDS` line of the 16 → 8 warning.
- **Phrases and chains** grow by banks (2048 each), owned by `phrase-chain-banks.md`, not by this spec. The 512
  pools and `G0`-`VF` letters are dropped.

## The new file format (owned here)

- **Extension: `.ptx`** ("TrackWerk extended"; decided 2026-12-21). Neutral, short, works on every filesystem and FAT32/exFAT. Used by
  every 16-track song and by 8-track songs that use phrase or chain banks past bank 0. Everything else stays `.ptp`.
- Same JSON as `.ptp`, with `tracks: 16` when 16, and the next song format number with `minReader` raised to it.
- Older TrackWerk builds list only the extensions they know, so they never see a `.ptx` and can't damage it.
- **Same name, two extensions:** `Song.ptp` and `Song.ptx` may exist side by side. Every name check (save-over
  question, COLLECT, rename, `song-bundles.md`) and the autosave treat `.ptx` as `.ptp` is treated today, each within
  its own extension; autosave writes the extension of the open song.
- Upstream cost: upstream TrackWerk can't open `.ptx` at all.

## Controls

- **NEW** asks `TRACKS: 8 / 16` in a small box (A+LEFT/RIGHT, A to create, B to cancel).
- **PROJECT** gains `TRACKS 8 / 16` beside NAME.
  - 8 → 16 turns tracks 9-16 on; the song saves as `.ptx` from then on (the old `.ptp` stays as it was).
  - 16 → 8 asks once, only if something would go: `SONG MAY NOT SOUND THE SAME. YOU WILL LOSE:` and only the lines
    that apply: `TRACKS 9-16`, `FX4-5`, `INSTRUMENTS ABOVE 7F`, `TABLES ABOVE 7F`. A converts, B changes nothing.
    Banks are kept (an 8-track `.ptx` holds them).
- Paging: moving the cursor past the last track of a page turns to the next page; no new combo.

## Screens

- **SONG, MIXER** and any screen whose tracks don't fit show 8 tracks a page. A small arrow at the left or right edge
  says there is a page that way. The side panel's map shows `1-8` or `9-16` under its SONG cell.
- **Wide mode:** SONG shows all 16 at 854 px if the column pitch fits (checked in the build; else pages, as 4:3).
  MIXER uses the space wide mode left for it: tracks 9-16 under 1-8 (`wide-mode.md`).
- **8-track songs in wide mode** keep tracks 9-16 hidden, not greyed, so the 8-track look doesn't change pixel by
  pixel (the wide-mode goldens stay).
- **PHRASE in `.ptx` 16-track songs:** FX4 and FX5. Wide mode shows all five. On 4:3 FX1-3 stay where they are, and
  moving the cursor right past FX3 turns to a second column page with FX4-5, with the paging arrow.
- Instruments and tables above `7F` are reached as today (two hex digits, `00`-`FF`).
- **PERFORM** CPU tiles: 16 per song; the tile kinds stay.

## Pools

- Instruments and tables: 256 in 16-track songs, 128 in 8-track songs. Tables have no banks.
- Phrases and chains: `phrase-chain-banks.md`.

## Code

- `POOL_TRACKS` becomes the song's track count (8 or 16); the song format already allows any count.
- About 120 places assume 8 tracks. The build goes screen by screen behind a `track_count(project)` helper.
- `fx1..fx3` become a list of up to five (`model.h`: sequencer, `AUS`/`AUF` pairing per column, copy and paste
  column numbers, Drumlab, HARMONY, help, importers, automation recording). Five slots in memory for every song; an
  8-track song saves three.
- **Preview lane:** today track 8 + 1; it becomes `track_count + 1`, so 17 voices in a 16-track song.
- **MIDI and stems:** EXPORT > STEMS writes 16 files; EXPORT > MIDI writes 16 tracks on channels 1-16 (`midi-export-extras.md`).

## Platforms

- Windows, Linux desktop and Android open `.ptx` directly.
- **Weak devices** (Brick, RGB20S, Miyoo Mini/Plus, the other PortMaster targets) first show
  `THIS DEVICE MAY NOT PLAY 16 TRACKS FULLY (SOUND MAY BREAK UP).` with A to open and B to keep the open song. The
  list of weak devices is `platform_caps.h`.
- Memory: 16 tracks double the per-track buffers (meters, scopes, sends): under 1 MB.

## Real time

The engine's track arrays are sized for 16 at start, so switching 8 ↔ 16 never allocates on the audio thread. Muted
or empty tracks 9-16 cost nothing (no voice). The song hand-off is today's.

## Owns / doesn't own

- Owns: the `.ptx` format and extension, the 8/16 switch, track paging, FX4-5, 256 instruments and tables, the weak
  device box, the preview lane number.
- `phrase-chain-banks.md` owns ids past `FF`, the maps and A+L/A+R. `song-imports.md` uses 16 tracks for S3M, XM, IT,
  MIDI and Furnace. `new-note-action.md` and the voice capacity setting decide background voices.

## Help

- SELECT help for NEW's TRACKS box, PROJECT > TRACKS, the paging arrows on SONG and MIXER, PHRASE's FX4-5 page.
- Manual: a "16 tracks" section (the `.ptx` file, converting, paging, weak devices).

## Tests

- Every 8-track golden stays bit-identical, 4:3 and wide.
- Round trip: an 8-track song → 16 → save `.ptx` → load → 8 → it renders as the original.
- The 16 → 8 warning lists only the lines that apply.
- A stress song with 16 heavy tracks measured on the RG505 (roadmap Optimisation 10).

## Out of scope

- More than 16 tracks; a device setting for the track count; chord banks (now `chord-editor.md`).
