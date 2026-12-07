# Synth folders

A synth that lives in its own folder and is picked up by the build. TrackWerk's own are here,
in `native/studio/synths/<name>/`. Synths being tried out are candidates, in the Synth Lab's
`synthlab/candidates/<name>/`; only the Lab builds those (`-DPT_SYNTH_LAB=ON`).

## Moving a synth in or out

- **From the Synth Lab:** the blue **SYNTH FOLDERS** button on the top row lists every synth folder,
  IN APP or LAB ONLY, with **Move into app** / **Move out of app**. It moves the folder as below; rebuild
  the Lab and the app, then commit the move with git.
- **Share a synth:** **Export...** in the same window saves a copy of the folder, with its number in
  `synth-number.txt`. **Import a synth folder...** copies a shared folder into `synthlab/candidates/`
  and adds its number to `registry.txt` when that number is free here (else the next build gives it a
  new one, and songs made with it elsewhere won't find it).
- **In:** move the folder from `synthlab/candidates/` to here and build. CMake finds it on its own.
- **Out:** move it back, or away. Songs and presets that use it still load: the engine shows
  **MISSING SYNTH** and plays silence until the folder comes back.
- **Licence:** a synth that moves in ships in the app, so its notice must be in
  `docs/licenses/THIRD-PARTY-NOTICES.md`.

## Numbers

A song stores a synth by its number. `registry.txt` holds them as `<number> <folder>` lines,
from 128 up to 255. The first build that sees a new folder appends its line there. Commit that
change with the folder. A line is never removed or changed, so a number is never reused and an
old song never plays the wrong synth. A folder keeps its number when it moves in or out.

Upstream's PocketTracker doesn't know these numbers: it can't play a folder synth.

## Writing one

A folder holds:

- `synth.h`: defines `const studio::FolderSynthInfo& info();` in `namespace tw_synth_<name>`.
  See `studio/folder_synth.h` for the fields.
- Any `.cpp` files: compiled in with it.
- `synth.cmake`, if needed: include paths or defines for the folder's code. `SYNTH_DIR` is the
  folder. Set them on target `pt-mutable`.

Name the folder in lowercase letters, digits and `_`.

The rules:

- **The voice** is a `studio::FolderVoice`. It's made in 64 KB of zeroed memory with placement
  new, when a note starts. `static_assert` that it fits (`kFolderVoiceBytes`, alignment 16 at
  most).
- **Render** gives mono samples at 48 kHz, about -1 to 1. It runs on the audio thread: no
  allocation, no locks, no file I/O, no printing.
- **Macros:** up to three, 0 to 1. They are the synth's A, B and C.
- **Controls:** up to `studio::kSynthParams` (48). Values are 0 to 255. The first
  `shownControls` are on TrackWerk's screens; the rest are hidden knobs. The Synth Lab shows
  every control, grouped by `group`. Files always keep the first 16; a slot past 16 is saved only
  when it is set.
- **Presets:** 1 to 16. Each has three macro values, and optionally every control's value. Build
  tables in place: a preset that points into a copy points at nothing.
- **Pitch:** `hz` can move during a note (slides, vibrato, fine tune). Follow it on every render.

`synthlab/candidates/md/` is a worked example: a voice from another project behind a small
adapter.
