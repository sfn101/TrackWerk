# Song bundles: a song and its samples in one zip

Written 2026-12-20 from the roadmap item (agreed 2026-12-03). Decisions made here by the spec writer, open to the
user's review.

## Goal

Share a song with every sample it plays as one file, so nobody hunts for samples by hand. Make a zip from PROJECT,
open a zip from LOAD as if it were a song. The zip itself is never changed.

## Controls

- **PROJECT > COLLECT** opens a small box with one row, `AS: FOLDER / ZIP` (A+LEFT/RIGHT), and `GO`. FOLDER is
  today's COLLECT. The box remembers the last choice while the app runs. No new button combo.
- **LOAD** lists `.zip` files beside `.twx` in `Songs/` and any folder the browser shows. A opens one, as a song.
- The first **SAVE** of a song opened from a zip shows one line before it saves:
  `SAVED AS A FOLDER: Songs/NAME (SAMPLES INCLUDED)`. A taken name gets COLLECT's REPLACE / NEW COPY / CANCEL box.

## Screens

- PROJECT (COLLECT row), the file browser (LOAD), the existing progress bar on the COLLECT row and in the loading
  strip (`modules/loading_strip.cpp`). No new screen.

## Making a zip

- It writes what COLLECT gathers today (`ui/project_actions.cpp`: the song, every sample and SoundFont it plays,
  CREDITS.txt) as `Songs/<name>.zip`, with the song at the zip's top and samples in `samples/`, the same layout as a
  collected folder, so unpacking it by hand gives a working song folder.
- Deflate at the fastest level. Files that are already compressed (FLAC, OGG, MP3, Opus, M4A, SF3) are stored as
  they are.
- The song inside the zip is the saved song: unsaved work asks to save first, as COLLECT does.
- Library: **miniz** (MIT, one `.c` and one `.h`) in `native/vendor/miniz/`, its notice in
  `docs/licenses/THIRD-PARTY-NOTICES.md`. One small wrapper, `native/common/zip_file.{h,cpp}`, is all the app calls;
  `preset-bundles.md` uses the same wrapper.

## Opening a zip

- It unpacks once into `.cache/bundle/` inside the TrackWerk home folder, then loads the song from there. A move to
  `Songs/<name>/` later is a rename on the same drive.
- Reopening the same zip (same size and modified time, kept in `.cache/bundle/source.txt`) reuses the cache.
- Zips made by other tools open too, if exactly one `.twx` is inside (at any depth). None or several: `NO SONG IN
  ZIP` / `SEVERAL SONGS IN ZIP: UNPACK IT FIRST`.
- **Untrusted input:** an entry with `..`, an absolute path or a drive letter is refused; at most 4096 entries;
  unpacked size at most 2 GB and at most the free space minus 100 MB; any entry whose unpacked size is over 200 times
  its packed size is refused. Any refusal stops the whole open with `ZIP REFUSED: <reason>` and deletes the partial
  cache. Then the normal `.twx` checks run as for any song.
- **One cache at most.** The old cache is deleted only when another zip opens and the current song has no unsaved
  work (the usual save prompt first), and never while `autosave.twx` (the recovery file) points into it.

## Edits before the first SAVE

Sample editor writes (OVERWRITE, CHOP, resample) and new recordings made while a zipped song is open land in the
cache folder's `samples/`, beside the others. They move with the song at its first SAVE. Until then nothing is
written next to the zip.

## File format and version

- No song-format change. A zip is a container; the `.twx` inside is ordinary.

## Platforms

- **Windows, Linux desktop:** plain files.
- **Android:** the cache lives in the app's own storage, which needs no folder permission. A zip picked through the
  system's file access (`SafStorage`) is copied into the cache once, then unpacked from there.
- **Handhelds:** unpacking a 50 MB bundle is measured on the RG505 and the Brick; a progress bar shows from the first
  byte. Deflate at the fastest level keeps making a zip quick on these CPUs.

## Real time

Nothing on the audio thread. Packing and unpacking run on the existing background worker that COLLECT uses; playback
is untouched, since samples are in memory before the song plays.

## Owns / doesn't own

- Owns: miniz, `zip_file.{h,cpp}`, the cache, COLLECT's FOLDER / ZIP choice, `.zip` in LOAD.
- `preset-bundles.md` uses the wrapper for `.pti` bundles. `render-and-files.md` owns deleting unused files; it never
  touches the bundle cache.
- Later option, not built here: WAVs stored as FLAC inside the bundle (needs a FLAC encoder).

## As built *(default)*

- COLLECT asks with the answer-box used elsewhere: FOLDER / ZIP / CANCEL, instead of an AS row and GO.
- ZIP writes the song as it is on screen, as COLLECT does; no save-first prompt.
- No miniz: unpacking uses the zlib decoder already in `native/vendor/stb_image`; zips are written with every file stored (no compression), and a deflated entry from another tool is limited to 512 MB.
- The cache is `.cache/bundle/<id>/` (id from the zip's size and directory) with a `<id>.ok` marker, replacing `source.txt`. Zips are read in place, also on Android.
- Other caches are deleted after a zip loads, except one the recovery file names.
- Recordings go to their usual folder and are gathered by the first SAVE.

## Help

- SELECT help for PROJECT > COLLECT (the FOLDER / ZIP box) and for LOAD (zips open as songs; the first SAVE makes a
  folder).
- Manual: COLLECT section gains "Share a song as one zip"; LOAD section gains "Opening a zip".

## Tests

- Host check: collect a song with WAV, FLAC and SF2 into a zip, open it, render, compare bit for bit with the
  original.
- Refusals: a zip with `../x.wav`, one with 5000 entries, a zip bomb (tiny file, huge claimed size), a zip with two
  `.twx`. Each refused with nothing left in the cache.
- Reopen uses the cache (no second unpack). Cache never deleted while the recovery file points into it.
- Measure making and opening a real bundle on Windows and a handheld.

## Out of scope

- FLAC inside bundles; encrypted zips; zip64 beyond what miniz reads; editing the zip in place.
