---
name: synth-candidate
description: Adds one synth to TrackWerk's Synth Lab as a candidate folder (synthlab/candidates/<name>), ported from open source or written new, following specs/synth-guidelines.md and the modular rule (sound in the synth, movement from mods, effects from the instrument rack). Use for every synth on specs/synth-candidates-2026-12.md, or when asked to add, port or wrap a synth for the Lab.
---

# Add a synth to the Synth Lab

Work in the `synth-lab` worktree (`.claude/worktrees/synth-lab`, branch `synth-lab`). Read first, once per
session: `specs/synth-guidelines.md`, `specs/synth-build-notes.md` (progress and the open items),
`source/native/studio/synths/README.md`, `source/native/studio/folder_synth.h`.
The worked example to copy: `source/native/studio/synths/md/` (a PicoVintage voice behind a small adapter).

## 1. Get the source

- Clone or download into a scratch folder outside the repo. Read its LICENSE in that exact commit. It must fit GPL-3.
- Copy **only the voice code** (oscillators, filters, envelopes, tables) into `candidates/<name>/upstream/`, unchanged. Add `upstream/COMMIT` (repo URL, commit hash, licence).
- No plugin framework (JUCE, iPlug, DPF, VST), no UI code, no file I/O on the audio path.
- If a vendor file must change, guard the change and mark it `// TrackWerk:`. Prefer a shim header (see `native/studio/msvc_compat.h`).

## 2. The modular rule: strip doubled effects

The synth makes the **sound** only. Movement comes from the mods, effects from the instrument rack (planned:
Distortion, Filter, EQ, Compressor/OTT, Chorus/Ensemble/Dimension, Flanger, Phaser, Ring/Shift, Delay, Reverb).

- **Remove** any built-in effect the rack will do: chorus, ensemble, delay, reverb, phaser, flanger, EQ, compressor, output distortion. Leave its source in `upstream/`, unused. Note it in `synth-build-notes.md` under "Effects kept aside": a Juno chorus or Solina ensemble is a candidate for the rack's Chorus modes.
- **Keep** what shapes the sound in a way the rack can't: a filter inside the voice (before the amp), a ring mod between oscillators, a body resonance, a tape wobble that bends pitch per voice, a chip's own DAC grit.
- **Global LFOs and arpeggiators** inside the original: drop them (the mods and phrase commands do that), unless they're part of the voice's tone. Note what was dropped.

## 3. The adapter (`synth.h`, plus `.cpp` files if needed)

- `namespace tw_synth_<name>`, `const studio::FolderSynthInfo& info();`. The folder name is lowercase, digits, `_`.
- **The voice:** a `studio::FolderVoice`, one per note, placement new in 64 KB. `static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16)`. Big read-only data (sample tables, ROM images, wavetables) is **shared and static**, never per voice.
- **Every note restarts:** the voice is made once per model and reused, so `start()` must restart the sound (a chip needs a key-off before its key-on: it keys on at the edge) and clear any state left from the last note (filters, phases). The Lab check plays a second note and fails a synth that fades note after note, or whose struck note depends on what came before. A synth whose noise should differ note by note seeds it from the voice's own note count (never the clock or a global) and sets `variesPerNote = true`: the check then compares its second note with a fresh voice's second note (the same seed) instead of with the first note's loudness, which varies from shake to shake.
- **Release:** a synth with its own release stage (organ, pads, reeds, mda Release) sets `ownsRelease = true` in its info and plays it from `release()`: then it must fall silent on its own. Without the flag the instrument's envelope ends the note.
- **Render:** mono, 48 kHz, about ±1. Follow `hz` on every render (slides, vibrato). The audio thread never allocates, locks, does file I/O or prints.
- **Built ahead (cheap only):** if the engine is stereo inside, keep it stereo internally and output mono, `(L+R)/2` at matched level. Note "stereo ready" in the notes.
- **Controls:** every control of the original as a knob (0..255, -1 = Patch: the preset's value). The `kShown` first are the main ones; the rest are hidden. Group them as the original's panel does, with readable names and enum labels. Only push a knob to the engine when its value changes (see md's `last_`).
- **Macros A/B/C:** the three most musical moves, centre = as stored where the engine has a stored value.
- **Presets:** 1..16 named factory sounds covering the range, tables built **in place** (see md's `Tables`).
- **ROM synths:** the ROM is read once, off the audio thread, from `Documents/TrackWerk/ROMS/<name>/` (path chosen in the Lab's ROMs settings). Without it the synth is silent and its info says which files it wants. Never ship or download a ROM.
- `synth.cmake`: include paths and defines on target `pt-mutable`, with an MSVC branch and a GCC/Clang branch for any flag. No fast-math.

## 4. Build and check

- From `source/`: `"C:/Program Files/CMake/bin/cmake.exe" --build shell/build-lab --config Release --target synthlab`. The first build gives the folder its number in `registry.txt`: commit that line with the folder. If `synthlab.exe` is locked (the user's Lab is open), rename it (`synthlab-running-oldN.exe`) and build again. Never kill it.
- Silent tests only: run through the scratchpad's `lab.sh` (`SDL_AUDIODRIVER=disk`). No sound, no mouse.
- `--check` must still pass (the log is in `Documents/TrackWerk/SynthLab/check.txt`). The generic folder-synth check covers peak level, preset bytes and a hidden-knob `.pti` round trip for every candidate.
- `--dump-synths` / `--dump-moving` stay STILL-SAME / MOVING-SAME for every existing synth (`verify.sh` in the scratchpad).
- Measure CPU (`--bench`, or the Lab's CPU column) and level against the closest existing synth. Write both in the notes.

## 5. Record

In `specs/synth-build-notes.md`, one block per synth:
- number and folder, source, commit, licence
- CPU (% of a core per voice) and level against its neighbour
- effects removed or kept, and why
- built ahead (stereo inside, hidden knobs)
- what the move into the app needs: licence notice, help entries (`synth_help.cpp`, `studio_help.cpp`, `studio_view.cpp` line, manual section), anything left open

**Standalone, easy to roll back (the user's rule):**
- **One commit per synth:** its folder, its `registry.txt` line and its notes block together, so reverting that commit removes exactly that synth.
- **Core vs add-ons:** the core (`native/`, the vendored engines under `native/vendor`, shared helpers) stays as it is, and a synth folder is an add-on. An add-on may reuse and import core code freely: don't rewrite or override what exists. An add-on never depends on another add-on, so removing any synth folder breaks nothing else.
- **A library several synths share** (STK, ymfm, the PicoVintage common files): add it **once** as a core library in its own commit (`native/vendor/<lib>` with its licence, plus a CMake target), then have each synth import it. Don't make per-folder copies, and don't point one synth folder into another.
- **Shared changes in their own commit:** Lab checks or Lab UI.
- **No mixed commits:** none mixes two synths, or a synth with unrelated changes.
- Plain messages, no co-author line. A batch session works in its own worktree off `synth-lab`, commits on its branch and doesn't push; the coordinator merges each batch with `--no-ff`, so a whole batch also reverts as one. Don't stop for listening: the user listens when the whole list is done.
