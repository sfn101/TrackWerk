# EXTRA SYNTHS: synths kept out of the app until you add them

Written 2026-12-23 from the owner's decisions of 2026-12-22 and 2026-12-23 (no grill-me, by the owner's request). The choices marked *(default)* were made here and can be changed.

## Goal

Synths taken out of the app's list stay built and playable; the user adds the ones they want back. The app's list stays short and light on CPU, and no synth's work is lost. It works on every platform: Android, the Linux handhelds, Linux desktop and Windows.

## Members (today, `native/studio/synth_groups.h`, tag `XT`, `synth_is_extra()`)

31 synths (PICO M1 and PICO D5 joined on 2026-12-29, the owner's decision: off by default in public builds, but listed by themselves once the user's ROMs for them have loaded; D500 and JX10 went back to the main list on 2026-12-24, the owner's decision):
- **Built-in engines (25):** Plaits 2-4 (DX BANK A-C), 6 STRING MACHINE, 10 FM, 12 ADDITIVE, 16 SWARM, 18 PARTICLES; Braids 46 VOWEL, 51 CHAOTIC FB FM, 63 WAVE LINE, 66 TWIN PEAKS; Rings 75 FM, 76 QUANT STRINGS, 77 STRING REVERB; Elements 83, 85, 87, 89, 91, 93; 108 BOWED COMB, 109 FORMANT VOWEL, 122 FM SYSEX, 124 CROAKER.
- **Folder synths (4):** 133 YM2151, 135 OPLL, 144 PHASE FLOCK, 170 MME.

More join only after the owner's OK on the proposed list (`drafts/audit/1-obpoly-jx10-and-removals.md`).

**Extra becomes a flag, not a group** *(default)*: today `XT` replaces the synth's purpose group (`synth_groups.h:36` on), so an added extra would have nowhere to go. `SynthGroupEntry` gains `bool extra`; each of the 31 gets back a purpose group (its family's, for example the DX banks FM, STRING MACHINE strings and pads, YM2151 and OPLL chips, JX10 and D500 synths and leads, MME keys, PHASE FLOCK textures), and `synth_is_extra()` reads the flag. Joining the extras later means setting the flag, nothing else.

## How it works

- **Every extra is compiled into every build** *(default)*, on every platform. There are no plug-in files to load: that is hard on Android and the handhelds, and a compiled synth costs no CPU until it plays.
  - The 25 built-in engines already are (`pt-mutable`).
  - The folder synths, the 6 extras among them, build into every app from `native/studio/synths/` (done 2026-12-23: every finished Lab synth moved there; `synthlab/candidates/` is for new ones). Data files and ROMs are read once at start from the app's data folder (`studio::set_data_root`, `load_user_files`); a synth without them is silent and SELECT's help names what is missing *(default; no ROM import button in the app)*. CLAVINET's 10 MB bank is compiled into the binary *(default)*.
- **A song that uses an extra always plays it,** whether the extra is added or not. One exception: **D500** needs a data file the user makes from their own files (`d500-data.bin` in `Sounds/Built-in`, written by `native/studio/synths/d500/make-data.py`; `data.h:8`). Without it D500 stays silent, and the Studio says so in its info line (`NEEDS D500 DATA: SEE THE MANUAL`), as the ROM synths do. The file is never shipped. Adding only decides what the Studio's list offers. A song shared with someone who hasn't added it still sounds the same.
- **The added list** is one setting, `extraSynths`: a list of model numbers in the app's `settings.json` (`native/ui/settings_store.cpp` `load_settings` / `save_settings`). An unknown or out-of-range number in it is ignored.

## Controls and screens

- **Licence notices first:** `docs/licenses/THIRD-PARTY-NOTICES.md` has no entry yet for mda JX10, D500 and PHASE FLOCK. They are written before those synths build into the app (`build-windows.ps1` fails without them).
- **App, SETTINGS → EXTRA SYNTHS** (new row, opens a list): every extra with its name, group and one-line description, and ADDED / not added beside it. A toggles it. This is how Android and the handhelds add extras, since the Lab runs only on Windows.
- **App, the Studio's model picker:** an added extra shows in its own purpose group, as if it had never left (an added engine of a multi-engine synth shows in that synth's ENGINE list, see `app-engine-picker.md`). It is marked with a small `+` after its name *(default)*, so the user knows it is one they added.
- **App, an instrument that uses an extra that isn't added:** the Studio shows its name with the `+` and plays it; the picker still opens on it. Leaving it for another synth makes it disappear from the list, as expected.
- **Synth Lab (Windows), the EXTRA SYNTHS group:** each extra's page gets **ADD TO APP / REMOVE FROM APP**, writing the same `extraSynths` list in the app's `settings.json` in the user's TrackWerk folder. No rebuild. The old "Move into app / Move out of app" folder move (`synthlab/main.cpp` ~2565) is removed for extras, because they are compiled in everywhere now.

**Built choices** *(default)*:
- The app's list shows 12 rows: name, group and ADDED, with the selected row's description, state and CPU tier below. D-pad left/right jumps a page, B closes. The row on SETTINGS reads `n ADDED >`.
- The CPU tier is shown for extra engines only, as in the picker; extras that are synths of their own have no tier there.
- An extra that isn't added but is in the slot is listed while the picker is opened on that slot, and gone at the next opening on another synth.
- The Lab's button reads and writes the list at once; TrackWerk should be closed, or it writes its own list back.

## File format and platforms

- No song-format change: an instrument saves the synth's model number as today.
- `settings.json` gains `extraSynths`. Android keeps its settings app-private, so there the list is set only from the app's own SETTINGS screen.
- The 6 folder synths must build with GCC, Clang (Zig cross-builds) and the Android NDK: check the CI run, and fix with guards per CLAUDE.md, never a per-platform copy.
- Handhelds: an extra may cost more CPU. The EXTRA SYNTHS list shows the same CPU tier the Studio picker uses (`app-engine-picker.md` adds the tiers, so this item is built after it), so a heavy one is visible before it is added.

## Real time

Nothing new runs in the audio thread. The added list is read only by the UI.

## Out of scope

- Plug-in files (DLL/.so) loaded while running.
- Hiding an extra from songs that already use it.
- Per-device lists synced between devices.

## Help

- `native/ui/help_text.h`: SETTINGS → EXTRA SYNTHS entry ("Synths kept out of the list. A adds or removes one; songs that use one always play it.").
- `native/ui/studio_help.cpp`: the `+` mark on an added extra.
- Lab: the ADD TO APP button's info text; `kExtraSynthsInfo` (`synth_groups.h:223`) corrected (both it and `docs/manual-en.md:3819` still say adding is planned).
- `docs/manual-en.md`: an "Extra synths" section under the Studio appendix (what they are, how to add them on each platform, songs always play them).

## Tests

- A host check: a song using each folder extra except D500 renders not silent on Linux (CI); D500 without its data file reports its message and doesn't crash.
- Settings round trip: `extraSynths` with an unknown number loads, ignores it, saves without it.
- By hand on Windows: add JX10 in the Lab, the app's picker shows it with `+`; remove it, it goes; a song with JX10 still plays.
