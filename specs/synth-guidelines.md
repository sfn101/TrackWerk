# Synth guidelines

How a TrackWerk synth is chosen, built, tuned and shipped. These rules come from the synths built so far:
Plaits/Braids/Rings/Elements, DCO POLY, SID CHIP, ACID BOX, the folder synths MD and DX7, and FM SYSEX's
retirement. Best sound and lowest CPU come first. When the two conflict, measure, then decide.

## 1. Choosing a synth

- **It fills a gap.** It's a sound no model plays today, or plays clearly better than the one we have.
- **Never the same code twice.** Engines whose code is the same as one we already have (Synth_Dexed beside the DX7's MSFA, DaisySP's Plaits and Rings ports) never come in as a second synth. Their extra features go into the synth we already have.
- **Overlap needs a written reason.** When two synths cover the same sound (two string machines, two 2-oscillator VAs), build both in the Lab and compare them by ear and by CPU. Keep one. Keep both only with a reason written in the spec (FM SYSEX and Plaits DX were the same engine, so one went).
- **Retiring one keeps songs working.** Its songs open with the synth that replaces it, converted at load and playing the same voice (see `specs/fm-sysex-retire.md`). The number is never reused.
- **Licence.** It must fit GPL-3: MIT, BSD, Boost, Apache-2, LGPL, or GPL-2-or-later. Read the LICENSE file in the exact release used. A synth moving into the app needs its notice in `docs/licenses/THIRD-PARTY-NOTICES.md`.
- **Language.** C++17 that MSVC, GCC and Clang all build. No C++20-only code, no GCC extensions, no ARM-only intrinsics.
- **Tracker fit.** It answers notes, slides and velocity in a phrase. It sounds good from a few macros. It keeps playing in an 8-track song on a handheld.

## 2. Where it lives

- **First as a Lab candidate:** its own folder in `synthlab/candidates/<name>/` (`native/studio/synths/README.md`). It moves into the app later, from the Lab's **SYNTH FOLDERS** window.
- **Number:** the first build gives it one in `registry.txt`. The number is never changed, removed or reused.
- **Sharing:** **SYNTH FOLDERS > Export** saves the folder with its number. **Import** puts it in the candidates and keeps that number when it's free here.
- **Third-party code stays untouched,** behind a small adapter (`md` is the worked example). If a vendor file must change, the change is guarded and marked `// TrackWerk:`.

## 3. Real time

- **The audio thread:** no allocation, no locks, no file I/O, no printing.
- **The voice:** a `studio::FolderVoice`, made with placement new in 64 KB of zeroed memory when a note starts. `static_assert` that it fits.
- **Output:** mono, 48 kHz, about -1 to 1. An engine keeps its native rate. PLAYBACK QUALITY is a separate setting, never tied to the engine.
- **Pitch:** `hz` can move during a note (slides, vibrato, fine tune). Follow it on every render.
- **Tables:** build them at compile time or once at start, never per note. Build them in place: a preset that points into a copy points at nothing.
- **Change detection:** reload state only when its input changes (FM SYSEX reloaded its voice only when the bytes changed). A heavy setting is read at note start when the engine's design allows (the DX7 voice).

## 4. Performance

- **Measure, don't guess.** The Lab's CPU column times one voice, and `--fm-compare` gives ms per 10 s of sound. Write the numbers in the spec.
- **Budget:** lighter than Rings and Elements, which stay the heaviest synths. A synth heavier than they are needs a light mode (fewer voices or a simpler stage) that the spec measures on a handheld.
- **Cheap habits:** work in blocks; no per-sample `sin`/`exp` when a table does it; skip work while silent; no denormals (flush or add a tiny offset); no work on controls that didn't move.
- **Handhelds must work, not get full power** (main target: mid/high Android and laptops). A synth that's too heavy on the weakest device gets a lighter fallback.

## 5. Sound quality

- **Band-limited oscillators** (PolyBLEP, minBLEP or tables). Nothing that aliases audibly at high notes.
- **No zipper noise.** Smooth every control that can move while a note plays (the XY pad crackle was zipper noise).
- **Level:** close to its neighbours. Measure dB and brightness against the closest synth we have (as FM SYSEX, Plaits DX and the DX7 were compared), and say the result in the spec.
- **A faithful port is proved, not assumed.** Render the original and the port with the same input and compare. Every other synth stays bit-identical after a change (the Lab's still/moving dumps).

## 6. Controls

- **Macros A, B and C:** the three most musical moves, 0 to 1, with the centre as stored (Brightness / Envelope / Velocity on the FM synths).
- **Controls:** up to 48, values 0 to 255, -1 = **Patch** (the preset's own value). The first `shownControls` are on TrackWerk's screens; the rest are hidden knobs. Picking another voice or preset puts them back to Patch.
- **The order of the controls is fixed once a synth ships.** Commands `P01`-`P16` name the first 16 by their place in the list, so songs depend on it: add new controls at the end only, never move or remove one (`synth-control-commands.md`).
- **A control that rebuilds something** (loads a bank or voice, computes a wavetable) sets `slow` in its control entry: a command then moves it at most once a step and never glides.
- **Every control of the original engine is exposed:** in the Lab now, and on the Advanced Synth Studio later. Nothing is fixed in code that the original let you turn.
- **Readable values:** units people know (Hz, ms, dB, semitones, the original's names such as algorithm 1–32).
- **Reachable with the D-pad and buttons alone.** A stick is never required.

## 7. Presets

- **The creators' whole bank ships, every sound under its own name** (the owner's decision, 2026-12-24): favourites may come first (`studio::favourites_first`), nothing is left out. A synth can have up to 4096 named sounds.
- A synth that comes without a bank gets our own named sounds, chosen by ear, covering its range (bass, lead, pad, keys, effect), each with its macros and, when needed, every control.
- Factory banks the original ships (DX7 ROMs) stay built in. A user's voice is copied into the song, so the song plays without the file.

## 8. Picture

- One live picture of what plays now, cheap to draw: the real algorithm, envelope or filter, not a decoration. Default theme first.
- It reads the engine's state and never changes the sound.

## 9. Help, checks, files

- **Help ships with the synth:** `synth_help.cpp` (each control), `studio_help.cpp`, the Studio line in `studio_view.cpp`, and its section in `docs/manual-en.md`. The spec lists them in its **Help** section.
- **A Lab `--check` entry** for what's new. Tests are silent (`SDL_AUDIODRIVER=disk`): no sound, no mouse.
- **Song files:** the synth number, the controls and any voice data are saved; everything is range-checked on load. Imported formats stay read-only.

## 10. Order of work for each synth

1. A spec: gap, overlap reason, licence, controls, presets, CPU target, Help.
2. A Lab candidate folder, and a port proved against the original.
3. Every control exposed, the presets, the picture.
4. Measured CPU, level and brightness against its closest neighbour, and the shoot-out if there's an overlap.
5. A Lab check, help and manual.
6. Moved into the app from SYNTH FOLDERS, the licence notice added, CI green.
