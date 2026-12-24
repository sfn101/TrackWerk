# 16 tracks and five FX columns

**2026-12-24:** [themes.md](themes.md) wins over this spec on how it looks: SONG and MIXER scroll one track at a time instead of
turning pages, and PHRASE shows FX1-FX5 at once on 4:3 (LINE shows three and scrolls).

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

- **Extension: `.twx`**, for every new song: 8 or 16 tracks, with or without phrase banks (2026-12-23).
- A 16-track song has `tracks: 16` in its JSON.
- Every name check (save-over question, COLLECT, rename, `song-bundles.md`) and the autosave use `.twx`.

## Controls

- **NEW** asks `TRACKS: 8 / 16` in a small box (A+LEFT/RIGHT, A to create, B to cancel).
- **PROJECT** gains `TRACKS 8 / 16` beside NAME.
  - 8 → 16 turns tracks 9-16 on; the song keeps its `.twx` name.
  - 16 → 8 asks once, only if something would go: `SONG MAY NOT SOUND THE SAME. YOU WILL LOSE:` and only the lines
    that apply: `TRACKS 9-16`, `FX4-5`, `INSTRUMENTS ABOVE 7F`, `TABLES ABOVE 7F`. A converts, B changes nothing.
    Banks are kept (an 8-track song holds them).
- Scrolling: moving the cursor past the last track in view brings in the next one (themes.md, "Scrolling"); no new combo.

## Screens

- **SONG, MIXER** and any screen whose tracks don't fit show 8 at a time and scroll one track at a time
  (themes.md, "Scrolling"). The side panel's map shows the tracks in view under its SONG cell: `1-8`, `2-9` ... `9-16`.
- **Wide mode:** SONG shows all 16 at 854 px if the column pitch fits (checked in the build; else it scrolls, as 4:3).
  MIXER uses the space wide mode left for it: tracks 9-16 under 1-8 (`wide-mode.md`).
- **8-track songs in wide mode** keep tracks 9-16 hidden, not greyed, so the 8-track look doesn't change pixel by
  pixel (the wide-mode goldens stay).
- **PHRASE in 16-track songs:** FX4 and FX5. Wide mode shows all five. On 4:3 FX1-3 stay where they are, and
  moving the cursor right past the last effect in view scrolls by one effect. With
  the new themes (themes.md) all five fit on one 4:3 page; scrolling is only for a theme, font or size where they do not.
- Instruments and tables above `7F` are reached as today (two hex digits, `00`-`FF`).
- **PERFORM** CPU tiles: 16 per song; the tile kinds stay.

## Pools

- Instruments and tables: 256 in 16-track songs, 128 in 8-track songs. Tables have no banks.
- Phrases and chains: `phrase-chain-banks.md`.

## Code

- `POOL_TRACKS` becomes the song's track count (8 or 16); the song format already allows any count.
- About 120 places assume 8 tracks. The build goes screen by screen behind a `track_count(project)` helper.
- `fx1..fx3` become a list of up to five (`model.h`: sequencer, `AUS`/`AUF` pairing per column, copy and paste
  column numbers, Drumlab, HARMONY, help, automation recording). Five slots in memory for every song; an
  8-track song saves three.
- **Preview lane:** today track 8 + 1; it becomes `track_count + 1`, so 17 voices in a 16-track song.
- **MIDI and stems:** EXPORT > STEMS writes 16 files; EXPORT > MIDI writes 16 tracks on channels 1-16 (`midi-export-extras.md`).

## Platforms

- Windows, Linux desktop and Android open `.twx` directly.
- **Weak devices** (Brick, RGB20S, Miyoo Mini/Plus, the other PortMaster targets) first show
  `THIS DEVICE MAY NOT PLAY 16 TRACKS FULLY (SOUND MAY BREAK UP).` with A to open and B to keep the open song. The
  list of weak devices is `platform_caps.h`.
- Memory: 16 tracks double the per-track buffers (meters, scopes, sends): under 1 MB.

## Real time

The engine's track arrays are sized for 16 at start, so switching 8 ↔ 16 never allocates on the audio thread. Muted
or empty tracks 9-16 cost nothing (no voice). The song hand-off is today's.

## Owns / doesn't own

- Owns: the `.twx` format and extension, the 8/16 switch, track paging, FX4-5, 256 instruments and tables, the weak
  device box, the preview lane number.
- `phrase-chain-banks.md` owns ids past `FF`, the maps and A+L/A+R. `midi-import.md` uses 16 tracks for
  MIDI files. `new-note-action.md` and the voice capacity setting decide background voices.

## Help

- SELECT help for NEW's TRACKS box, PROJECT > TRACKS, the scroll tabs on SONG, MIXER and PHRASE.
- Manual: a "16 tracks" section (the `.twx` file, converting, scrolling, weak devices).

## Tests

- Every 8-track golden stays bit-identical, 4:3 and wide.
- Round trip: an 8-track song → 16 → save `.twx` → load → 8 → it renders as the original.
- The 16 → 8 warning lists only the lines that apply.
- A stress song with 16 heavy tracks measured on the RG505 (roadmap Optimisation 10).

## Out of scope

- More than 16 tracks; a device setting for the track count; chord banks (now `chord-editor.md`).
