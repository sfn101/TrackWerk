# Songs become `.twx`: the old formats go

Written 2026-12-23 from the owner's decision of 2026-12-22 (no other-tracker imports, no backward compatibility, a new extension) and the `.twx` name of 2026-12-23. No grill-me, by the owner's request. `sixteen-tracks.md` owns what is *inside* a `.twx` (tracks 8/16 and more); this spec owns the switch itself.

## Goal

TrackWerk DX saves and loads its own `.twx` songs only. The code that keeps older files working goes: the minimum-reader rules, the version migration and the PocketTracker converter. Less code, nothing to keep compatible.

## What changes

- **Extension:** every place that writes or lists `.ptp` uses `.twx`. Main places: `native/ui/project_actions.cpp` (:51, 78, 86, 108-110, 228, 423 COLLECT), `native/ui/std_filesystem.h` (`template.twx`, `autosave.twx`, :43-46), the LOAD filter `{"twx","m8s"}` (`ui/dispatch/screens/project.cpp:70`), `ui/modules/file_browser.cpp:100`, `ui/dispatch/screens/file_browser.cpp:764`, `ui/dispatch/project.cpp:98,166`, `shell/android/saf-filesystem.*`, `shell/build-windows.ps1:317`, `shell/build-miyoo.sh:487-493`. About 170 lines in about 65 files match `.ptp` (67 of them in source code); most are comments, corrected in the same change.
- **LOAD lists only `.twx`** (and `.m8s`, see below). A `.ptp` file is not listed.
- **Format number:** `.twx` starts at format 1 *(default)*. The check that refuses a file from a newer TrackWerk stays: it protects work and costs nothing.
- **Removed:** in `native/songcore/project_io.h`: the minReader table and rules (~430-447), `migrate_project` and the v0→1 part of `normalize_and_migrate` (~701-715). The PocketTracker converter `native/songcore/pocket_tracker_import.h` and its callers (`songcore/host.cpp:103`, `model.h:522-524`, the report in `ui/dispatch/project.cpp:180-187`, the SAVE warning in `ui/dispatch/screens/project.cpp:55,83`, `ui/modules/confirm_dialog.h:39`), with its test `tests/studio/pt_imports.cpp` and the Android test `UpgradePreservationSmoke.java`.
- **The other file kinds** (`.pti`, `.ptg`, `.pts`, `.ptfx`) keep their extensions, but their minReader rules go too: no file of any kind needs an older reader. `song_format()` and `instrument_preset_format()` (`project_io.h:1127, 1236`) keep only the current number and the TOO_NEW check.
- **Tests that change:** the minReader asserts in `tests/studio/load_save_prompts.cpp:135-231` and `master_limiter.cpp:102-112` are rewritten to the TOO_NEW check only. `pt_imports.cpp` goes, but its format-number and LOAD-filter checks (:40, :159) move into `load_save_prompts.cpp`.
- **Kept:** all range checks on loaded values (song files are untrusted input), the durable save path, the TOO_NEW check, the section name `kidBunkaStudio` (renaming it gains nothing).
- **M8 import** (`native/studio/m8_import.cpp`) stays, with the original file read-only as today; it writes its copy as `.twx` (:108). MIDI import (`midi-import.md`) writes `.twx` too.

## Bundled files

- The 6 demo songs in `content/Projects/Demos/` (LATE-TRAIN, NEON-HARBOR, NIGHTBUS, RAINY-WINDOW, SUNSET-DRIVE, Gymno Flip/GYMNO-FLIP) are converted once with today's app (load, save as `.twx`, then deleted as `.ptp`) before the old loader is removed, and the render of each is checked unchanged.
- `tests/corrupt-files/` (9 files) are renamed `.twx`; each still tests what it tested (a format-version test that needs a value is edited to the new numbers). `tests/studio/corrupt_files.cpp` and `content.cpp:49-57` follow.
- `release-tools/1.2/linux/qa/Synthetic-Linux-QA.ptp`: old release QA, left as it is (not loaded by anything current).

## Platforms

- Android: no file association to change (`AndroidManifest.xml` has none for songs); the SAF code lists `.twx`.
- The user's own `.ptp` songs from earlier builds no longer open *(as decided)*. The release notes say so in one line.

## Out of scope

- Any converter, now or later. Imports from other trackers (LSDJ, MOD, XM…), dropped 2026-12-22.
- Renaming instrument, table or other extensions (`.pti`, `.ptg`, `.pts`, `.ptfx`).

## Help

- `docs/manual-en.md`: every `.ptp` becomes `.twx`; the PocketTracker import parts (:1722, 1749-1754, 2344) are removed.
- `native/ui/help_text.h`: LOAD and SAVE entries name `.twx`; the PocketTracker warning text goes.

## Tests

- Host checks pass with the renamed files; `pt_imports` is gone.
- Each converted demo renders bit-identical to its `.ptp` render (taken before the switch).
- By hand on Windows: NEW, SAVE (a `.twx` is written), LOAD lists it, autosave and RECOVER use `autosave.twx`.
