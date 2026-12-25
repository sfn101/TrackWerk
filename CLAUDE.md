# TrackWerk DX

A music tracker (8 tracks, phrases → chains → song) for Android, Linux handhelds (TrimUI Brick, Miyoo, RGB20S, PortMaster), Linux desktop and Windows. GPL-3.0-or-later. This repo, `sfn101/TrackWerk`, is **TrackWerk DX**: our own version, split from upstream `kidbee85-beep/TrackWerk` (itself a fork of PocketTracker) on 2026-12-06. The app shows the name "TrackWerk DX"; the data folder (`Documents\TrackWerk`), file formats, package ID and file names keep "TrackWerk" unless the user decides otherwise.

The work here is bug fixes, new features and improvements, **for every platform**. Changes are tested on Windows first and on the other platforms afterwards. Keep diffs small and reviewable.

## Layout (all under `source/`)

| Path | What |
|---|---|
| `native/` | The shared C++17 engine: audio engine, decoders, effects, voices |
| `native/songcore/` | Song model, `.ptp` load/save (`project_io.h`), sequencer (`scheduler.cpp`), WAV writer |
| `native/ui/` | The portable UI (`pt-ui`): screens in `ui/modules/`, input in `ui/dispatch/`, software canvas, fonts |
| `native/studio/` | Studio synths (`pt-mutable`: Mutable Instruments engines), M8 import |
| `native/vendor/` | Third-party code. Edit only when unavoidable; see the rules below |
| `shell/` | Per-platform shells around the same `app.cpp`: `sdl/` (desktop/handheld), `windows/` (WinMM MIDI, ASIO), `linux/` (ALSA, sources, recorders), `android/` |
| `app/` | Android Gradle app (Kotlin) |
| `tests/studio/` | Host check programs (`pt*`), built with `-DPT_STUDIO_CHECK=ON` (Linux in CI; one failing check can be built on Windows too: configure `source/native` with `-DPT_STUDIO_CHECK=ON` into a scratch folder and build just that target) |

## Build and run on Windows

From `source/`, using Visual Studio 2022 Build Tools and CMake. If `cmake` isn't on PATH in this shell, use `"C:\Program Files\CMake\bin\cmake.exe"`.

```
cmake -S shell -B shell/build -G "Visual Studio 17 2022" -A x64 -DCMAKE_DISABLE_FIND_PACKAGE_SDL2=ON   # once
cmake --build shell/build --config Release
```

- **Output:** `shell/build/Release/pockettracker-sdl.exe`.
- **SOURCE helpers:** Studio SOURCE's YouTube needs `yt-dlp.exe`, `qjs.exe` and `ffmpeg.exe` in `shell/windows/helpers/` (git-ignored). In every new checkout or worktree, run `powershell -File shell/windows/fetch-helpers.ps1` once, or copy that folder from another checkout, then configure again. Otherwise YouTube shows greyed out.
- **Build times:** the first build takes about 5 minutes; after that, only changed files recompile.
- **SDL2 flag:** `-DCMAKE_DISABLE_FIND_PACKAGE_SDL2=ON` is required on this machine, because MSYS2's MinGW SDL2 is installed and MSVC can't link it.
- **Running:** close any running `pockettracker-sdl`/`TrackWerk` process before rebuilding, or the link fails.
- **Log:** user data and the log are in `%USERPROFILE%\Documents\TrackWerk\`, with each session's output in `trackwerk-log.txt`.
- **Packaging:** `powershell -ExecutionPolicy Bypass -File shell/build-windows.ps1` writes `build/windows/TrackWerk-<version>-windows-x64.zip` and checks it: static runtime, no DLLs, icon, version and licence notices.

Use the `win-build-loop` skill for the build → fix → run loop.

**Synth Lab** (`source/synthlab/`, `specs/synth-lab.md`, fork-only): configure a separate tree with `-DPT_SYNTH_LAB=ON` (`shell/build-lab`, git-ignored), build target `synthlab`, run `shell/build-lab/synthlab/Release/synthlab.exe` (a `.mid` path as argument opens it). `synthlab.exe --check` runs its self-checks (.pti round trip, MIDI reader) and writes `%USERPROFILE%\Documents\TrackWerk\SynthLab\check.txt`; exit code 0 = pass.

## Other platforms

- **CI:** `.github/workflows/build.yml` builds the Android APK and the Linux SDL shell, and runs the host checks, on every push to `main` and on every PR. This is how changes made on Windows get verified on Linux and Android, so check the run after pushing (`gh run list`).
- **Device builds:** the Linux handhelds are cross-built with Zig toolchains; see `BUILD-TRACKWERK.txt`. Android is built with Gradle from `source/` (`./gradlew :app:assembleDebug`).
- **Version:** read from `versionName` in `source/app/build.gradle.kts` for every platform.

## Rules that keep every platform working

- **One codebase.** Logic goes in the shared `native/` code, never in a per-platform copy. Platform differences belong in `shell/<platform>/` or behind a guard.
- **Guards:**
  - `#ifdef _WIN32` / `__linux__` / `__ANDROID__` for OS differences, and `_MSC_VER` only for compiler differences.
  - In CMake, `if(MSVC)` / `else()`: every compiler flag needs an MSVC branch and a GCC/Clang branch. MSVC rejects GCC flags (`-W…`, `-include`) and ignores `-f…` flags.
- **MSVC isn't GCC.** No `__attribute__`, `__builtin_*`, zero-size arrays, VLAs or designated initializers in code compiled for Windows. `long` is 32-bit on Windows: use `int64_t`, `_fseeki64` / `_ftelli64` for file offsets.
- **Floating point must be exact in songcore and the UI.** `songcore`, `pt-ui` and `pockettracker-sdl` are compiled with `-fno-fast-math -ffp-contract=off` (`/fp:precise` on MSVC), because their results are compared bit-for-bit against recorded goldens. Never add fast-math or a directory-wide float flag. Set flags per target.
- **The audio callback is real-time.** In code run by the audio thread, no allocation, no locks the UI can hold for long, no file I/O and no `printf`. Data crosses threads through the existing queues and seqlocks (`note-queue.h`, `songcore/seqlock.h`).
- **Imported formats are read-only.** M8 (`.m8s`) and any later import (LSDJ…) are read into a copy; the app never writes, overwrites or changes those files. Saving always writes TrackWerk's own `.ptp`, so the originals stay usable on their own hardware.
- **Song files are untrusted input.** Range-check every index, size and count read from `.ptp`, WAV, SF2 or presets before using it.
- **Vendored code:** prefer a CMake flag or a shim (as `native/studio/msvc_compat.h` does). If a vendor file must change, guard the change and mark it with a `// TrackWerk:` comment so it survives a re-vendor.
- **Licence notices:** a new third-party component needs its notice in `docs/licenses/THIRD-PARTY-NOTICES.md`. `build-windows.ps1` fails if it's missing.

## Roadmap and specs

`specs/ROADMAP.md` is the order of work. When asked to "start" or "continue" without a named task, take the first item not marked Done, read its spec, and build from it. When an item is finished (built, tested on Windows, CI green), mark it Done in the roadmap in the same branch.

**For now (the user's decision, 2026-12-23) there is no `grill-me`:** Claude writes a missing spec itself from the agreed notes, memory and the code, marks the choices it made *(default)*, and builds from it. Code follows the ponytail rules (the smallest complete change). A spec holds the goal, the controls and screens, file-format and platform effects, and what's out of scope. Then build from that spec. Bug fixes from `AUDIT.md` skip this step.

## Building an approved drawing

The user's rule (2026-12-25). Approved screens were drawn by code in `specs/themes/sketch/*.cpp`, on the app's own canvas. To build one, **open that code first and move it into the app**, replacing the sample data with live data, cursor and scrolling. Never recreate a screen by comparing screenshots or measuring pixels. Keep app code that already works and take from the sketch only what is missing or wrong. One render at the end, to catch overlaps, cut text and old-look leftovers; then the user reviews. New drawings are made the same way, and their code is saved there.

## Help and info text

Every new feature ships with its help in the same branch: its SELECT help entry in `native/ui/help_text.h` (or `fx_helper.h` for an effect command, `studio_help.cpp` for Studio), its info text in any box it adds, and its section in `source/docs/manual-en.md`. A change that alters existing behaviour corrects the help that describes it. Each spec has a **Help** section listing the entries it adds or changes; a feature isn't Done until they are written.

## Known bugs

`AUDIT.md` (repo root) lists 20 audited findings with file:line and suggested fixes, starting with the song-file crashes and the lost-work paths in LOAD and SAVE. Work through it before adding risky features near those paths. Its findings 3–6 were reported upstream as kidbee85-beep/TrackWerk#2 (before the split).

## Git workflow

- **Remotes:** `fork` is `sfn101/TrackWerk`, where all work is pushed; local `main` tracks `fork/main`. `origin` is upstream, `kidbee85-beep/TrackWerk`. `pockettracker` is `conanizer/pockettracker`, the original project upstream forked (fetch only; add it in a new clone with `git remote add pockettracker https://github.com/conanizer/pockettracker.git`).
- **Day-to-day work:** branch from `main`, commit and push to `fork`.
- **Pull requests:** never open one, on the fork or upstream, unless the user asks for that PR. To run CI on a branch without a PR: `gh workflow run build.yml -R sfn101/TrackWerk --ref <branch>`.
- **Commits:** no `Co-Authored-By: Claude` line in commit messages, on any branch. This is the user's own rule, so it overrides the default attribution. Earlier commits keep theirs.
- **PR descriptions:** no "Generated with Claude Code" line; the description ends with the user's name. The user's own rule, overriding the default attribution.
- **Hand tests:** when a change has something a person must try in the running app (screens, buttons, sound, files) and is about to be released, stop after the build, give the exact exe and numbered steps (what to press, what to see or hear), and wait for the user's report.
- **Releases:** publish Windows releases on the fork as unofficial builds, tagged at the exact commit the exe was built from.

## Working with upstream

**We are split** (the user's decision, 2026-12-06). TrackWerk DX is our own version. Upstream `kidbee85-beep/TrackWerk` is a source to take from, nothing more. **Remind the user of these rules whenever upstream, a merge or song-file compatibility comes up,** then do what they decide.

- **Never send anything upstream:** no PRs, issues or comments on `kidbee85-beep/TrackWerk`, unless the user asks for that exact one and approves its text.
- **Our fork comes first.** A feature that improves TrackWerk DX goes ahead even when upstream can't read the files or take the feature. Say in one line what it costs (files upstream can't read fully). Old-app habits don't limit UI design.

### Taking from upstream

- **Check upstream's releases** (`git fetch origin --tags`) and take what helps us: merge `origin/main` (or a release tag) into `main` on a branch, or cherry-pick a single fix. Merge, never rebase: rebasing `main` would rewrite our history.
- **Nothing of ours may be lost.** Where both sides built the same thing, keep the better one (upstream's if it's as good, so later merges stay easy) and add back what ours does extra. The result must keep performance, stability and quality. If it can't, stop and ask.
- After taking anything: build and test on Windows, run CI, and update the roadmap for what upstream now covers.
- **Song-file compatibility when it's free:** before using a new phrase-command code or format version number, `git fetch origin` and check `songcore/effects.h` and the format numbers on `origin/main`, and take one upstream doesn't use, so their songs keep loading in TrackWerk DX. Never raise a format number without telling the user what it means for files shared with upstream TrackWerk.

### Taking from PocketTracker (the original project)

`conanizer/pockettracker` (remote `pockettracker`, the user's decision 2026-12-06) is where upstream's code came from, and it is still active with a bigger community: bug fixes we haven't noticed, new instruments and features. Watch it like upstream and take what helps us.

- **Priority:** our fork first, then upstream, then PocketTracker. When PocketTracker has a newer version of something upstream hasn't taken, the order is our fork, then PocketTracker, then upstream, as long as they don't conflict.
- **Conflicts:** tell the user only when there is one, and say where: with our code, with upstream's, or between upstream and PocketTracker, and what each side does. No conflict: nothing to report.
- **No shared git history:** TrackWerk was published as source snapshots, so PocketTracker can't be merged. Take changes one commit at a time: `git format-patch -1 --stdout <commit> | git apply --3way --directory=source` (their root is our `source/`), or port by hand when it doesn't apply. Checked 2026-12-06: 212 of 492 shared files were still identical, but only 2 of their last 40 commits applied cleanly, so most fixes need some hand work.
- Never send anything to PocketTracker either, unless the user asks for that exact one and approves its text. Its licence is GPL-3.0-or-later like ours; keep its authors' credit in the README and `CREDITS.md`.
- After taking anything: build and test on Windows, run CI, and update the roadmap.

### Drafts are private

Every draft of a message, issue, comment or PR text to someone else stays on this machine only, in `drafts/` at the repo root. It's ignored through `.git/info/exclude`, so never commit, push or publish it. Only the final text goes out, and only after the user has approved it.

### History

- Before the split: PR #3 (Windows build fix, upstream commit `b34487b`, in 1.3.0) and kidbee85-beep/TrackWerk#8 (Archive search crash fix) were merged upstream; issue #2's file-validation findings were all fixed upstream.
- kidbee85-beep/TrackWerk#10 (refuse files from a newer TrackWerk, branch `upstream/refuse-newer-files`), sent 2026-11-23, had no answer for two weeks; that led to the split. No further upstream PRs.
