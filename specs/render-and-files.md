# Render and files: loop render, file cleaning, a trash

Written 2026-12-20 from the OZMA comparison item "Render and files batch" (proposed 2026-11-25, notes 2026-11-27).
Decisions made here by the spec writer, open to the user's review.

## Goal

Three small things around files: render a loop that repeats without a gap, clean out files a song no longer uses, and
recover a deleted song.

## 1. Seamless loop render

- **Where:** Studio > RECORD, as an option beside "Internal master / resample" (as the 2026-11-27 notes say). Row
  `LOOP RENDER`: `BARS` (1, 2, 4, 8, 16, 32), then `RENDER`.
- **What:** renders the song (or the SONG selection, if one is marked) offline, exactly N bars long from the cursor's
  song row. Then it renders on until the tail is silent (−80 dB, at most 10 s) and adds that tail back onto the
  start, so the loop's first beat carries the reverb and delay of its last. The file is exactly N bars.
- **Output:** a WAV in `Samples/Loops/` named `<song>-<bars>bar.wav`, with its tempo in the name and in the WAV's
  `smpl` loop points, and loaded as an instrument with LOOP on (like RESAMPLE's LOAD INST).
- Same engine and exactness as EXPORT (full quality, `playback-quality.md` FULL).

## 2. Cleaning unused files

- **Where:** PROJECT > COMPACT gains `FILES` (after SEQ, INST, DUPS). No new combo.
- **What it looks at:** `Samples/Recordings/`, `Recordings/` (raw takes), `Samples/Resampled/`,
  `Samples/Loops/`, and the song's own folder.
- **What counts as unused:** not played by any song in `Songs/` (every `.twx` is read for sample paths),
  nor by any preset in `Presets/`. Reading every song is a cost; a progress bar shows.
- First a list box: `UNUSED: 23 FILES, 412 MB`, then A moves them to the trash (below), B cancels. Nothing is ever
  deleted outright.
- Never touched: anything outside the TrackWerk home folder, factory content, the bundle and stream caches.

## 3. A trash

- Deleting a song, sample or folder in the file browser (SELECT+B, as today) moves it to `.trash/` inside the
  TrackWerk home folder, keeping its relative path and the date.
- **File browser > TRASH** (a top entry, shown only when the trash isn't empty): lists what is there with dates. A on
  an item: `RESTORE` / `DELETE FOREVER` / `CANCEL`. On the TRASH entry itself, SELECT+B asks `EMPTY TRASH? N FILES,
  SIZE` (the only permanent delete).
- Items older than 30 days are deleted forever when the app starts, with one status line `TRASH: 4 OLD FILES
  REMOVED`.
- A restored file whose place is taken gets `_2`.

## Controls and screens

Studio > RECORD (LOOP RENDER), PROJECT > COMPACT (FILES), the file browser (TRASH). No new combos.

## File format and version

None for songs. The loop WAV has standard `smpl` loop points.

## Platforms

- **Android:** the trash is inside the TrackWerk folder; files reached only through `SafStorage` outside it are
  deleted as today, after the usual question, because they can't be moved into it.
- **Handhelds:** the trash counts against the SD card; the TRASH entry shows its size.

## Real time

The loop render runs on the export worker; file work on the UI side. Nothing on the audio thread.

## Owns / doesn't own

- Owns LOOP RENDER, COMPACT FILES and the trash.
- `resample-options.md` owns RESAMPLE's box; LOOP RENDER is separate because it folds the tail.
- `song-bundles.md` and `sample-streaming.md` own their caches; FILES never touches them.

## Help

- SELECT help for Studio > RECORD's LOOP RENDER, PROJECT > COMPACT FILES, the file browser's TRASH and its delete.
- Manual: "Loop render", "Cleaning files", "The trash".

## Tests

- Loop render: the WAV is exactly N bars at the song's tempo, and its last sample flows into its first (a host check
  compares the tail folded into the start with a render of 2N bars).
- FILES never lists a file used by any song or preset in the folders.
- Delete → trash → restore gives the same bytes and path.

## Out of scope

- Cleaning outside the TrackWerk folder; a cloud backup; undoing EMPTY TRASH.

## As built

- *(default)* LOOP RENDER takes the MONITOR cell of Studio > RECORD while the source is internal.
- *(default)* It starts at the SONG cursor row and runs to the end of its section, repeating until the bars are full; marked SONG rows replace that range.
- *(default)* The tail is what rings for up to 10 s after the cut. A bar is four beats of the song TEMPO; T commands inside the range do not move the cut.
- *(default)* A file counts as used when any song or preset names a file with the same name, in any folder. Every `.twx`, `.twx.bak`, `.ptp` and `.pti` under the home is read; a damaged one, or a `.twx`/`.pti` from a newer version, cleans nothing. A `.ptp` only has to be readable: its version numbers belong to the original TrackWerk. `.ptiz` presets carry their own sample.
- Only audio files (wav, aif, aiff, flac, mp3, ogg, sf2, sf3) are moved.
- Each deletion is one trash item in `.trash/<seconds>_<n>/`. Items stamped before 2025 (a device with no clock) are never purged.
- *(default)* The COMPACT button reads `FILE`, not `FILES`: four words and a readable gap do not fit beside the side panel.
