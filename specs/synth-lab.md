# Synth Lab

Designed with the user in a grill-me on 2026-12-05.

## Goal

A standalone Windows program, `synthlab.exe`, to **test, compare and move synths** before they go into TrackWerk, and to make presets TrackWerk can load. It plays every synth we have, and every candidate synth whose code is written to our rules, and they sound **exactly** as they will in TrackWerk: the same code, voice limits, chords, instrument settings and effects.

The point: build a batch of synths, try them in the Lab, and move only the ones we like into TrackWerk. Synths become plug-in-like folders.

It's a fork-only tool. It's never in releases and never sent upstream. It's PC only for now; Linux may come later. On handhelds, the same job is done by the Advanced Synth Studio inside the app.

## One copy of the code

- The Lab builds straight from TrackWerk's own `source/native/` code: the synths, the instrument (envelope, filter and the rest of the instrument page), the voice handling, chords, effects, and `.pti` load and save (`songcore/host.h`, `ui/project_actions.h`). It never keeps a copy, so the sound can't drift.
- Candidates that aren't in the app yet live in `synthlab/candidates/<name>/`.
- **One folder per synth.** Each folder holds the synth's code, its **control list** (below) and one registration line. The build picks up every folder it finds.
- **Moving in:** drag the folder into the app's synth folder and rebuild. No other file is edited by hand.
- **Moving out:** drag the folder out and rebuild. Songs and presets store a synth by its number, so:
  - A registry file gives each synth its number once, and a number is never reused.
  - A removed synth keeps its number. TrackWerk then shows **MISSING SYNTH** on any instrument that uses it and plays silence, with no crash and no wrong sound.
  - Moving the folder back restores it.
- A move doesn't write help text or the manual. The Lab lists which of a synth's help entries are still missing (CLAUDE.md "Help and info text") before it counts as Done in the app.

## The rules a candidate must follow

The same rules as any TrackWerk synth, so that moving it in is copy and register:

- It produces audio one sample at a time, in mono or stereo, through the app's synth interface (`studio/synth.h`).
- It does no memory allocation, locking, file reading or printing while it plays.
- It builds with MSVC and GCC (see CLAUDE.md "MSVC isn't GCC") and uses no fast-math.
- It has a **control list**.

The Lab warns when a synth breaks a rule it can detect, such as a CPU spike or audio dropouts.

## Control list: every knob, found on its own

- Each synth declares every control it has, including ones TrackWerk's screens don't show yet. Each control has a name, a range, a unit, a group (oscillator, filter, envelope, effect…) and a default.
- The Lab builds its knob pages from this list, so a new synth shows all its controls with no Lab code changes.
- A synth without a list still shows its basic controls (macros, model and variation) and gets its list later. Nothing breaks meanwhile.
- The same list later feeds the Advanced Synth Studio (roadmap), so it's written once.

## Screens

The Lab uses **Dear ImGui** (MIT, added to THIRD-PARTY-NOTICES), styled to look friendly on a PC: drawn knobs and sliders, every control labelled, tabs, and a hover tooltip on each control. The tooltip reuses TrackWerk's help text where it exists.

- **Top bar:**
  - CPU and memory use, shown clearly.
  - The **device** menu (below).
  - The voices in use against the device's voice limit.
- **Synth list:** every built-in synth and every candidate, with candidates marked.
- **Synth page:** every control from the synth's control list, in groups.
- **Instrument page:** the same instrument settings as TrackWerk's INSTRUMENT screen (envelope, filter and the rest), so a whole instrument is built in the Lab, not just the synth.
- **Effects tab:**
  - The instrument's own effects. These are saved in the preset, exactly as TrackWerk stores them.
  - The song's shared effects (reverb and delay sends, master effects). These are for listening only, start at TrackWerk's defaults and are never saved.
- **Piano:** 3 to 4 octaves, drawn as a keyboard and playable with mouse clicks or the PC keyboard. A MIDI keyboard can also be used (the Windows shell's WinMM MIDI input).
  - **HOLD** keeps a note or chord sounding until it's released, to hear what the knobs do.
  - Chords are TrackWerk's own chords.
- **MIDI file player:** plays a `.mid` file (for example from the local `H:/Semple Packs/MIDI Library`, not in git), to hear the synth as music, with mute and solo per part and the main part's sustain pedal played; Main part and Other parts sliders on the MIDI page, and an Output boost (0 to +24 dB, held inside full scale, CLIP warns) in the top bar, both for listening only.
  - The Lab lists the file's parts (channels and instruments). You click one part to make it the **main part**, and it plays through the instrument being tested.
  - Every other part plays from a General MIDI SoundFont through TrackWerk's own SoundFont engine (`engine-soundfont.cpp`, TinySoundFont).
  - **Default SoundFont:** GeneralUser GS v2 (`H:\Semple Packs\sfzs\GeneralUser-GS\GeneralUser-GS.sf2`).
  - Settings can choose another SF2. If that file goes missing, the Lab falls back to GeneralUser GS. If GeneralUser is missing too, the other parts are silent and the top bar says why.
  - The SoundFont is never copied into the repository.
- **A/B:** two instruments side by side. The same notes or MIDI file play through A or B, and one button switches between them.

## Presets

- **Save** and **Load** use TrackWerk's own `.pti` format and code, so the Lab can import instruments from TrackWerk and export them back.
- **Format change:** `.pti` gains a block that holds every control-list value. TrackWerk reads it and applies the values to the synth even where its screens don't show that knob yet; it must never reject the file.
- Cost: upstream's TrackWerk ignores that block, so a preset that uses hidden knobs plays differently there.
- The new block's exact layout, and how old and newer files are told apart, are decided before any code, in line with the format rules in CLAUDE.md.

## Device budget (CPU and memory)

The device menu picks a target. Its CPU and memory budget is an **estimate built from the device's published specs** (CPU type, cores, clock, RAM), not a measurement or real emulation.

Only devices we support are listed, and the list stays short:

| Device | Budget |
|---|---|
| UNLIMITED | no limit (default) |
| Strong phone | average CPU and RAM of that class |
| Mid phone | average CPU and RAM of that class |
| RG505 (GammaOS, Android) | one entry per GammaOS CPU level |
| TrimUI Brick | estimate |
| RGB20S | estimate |
| Miyoo Mini (the weakest) | estimate |

The table of numbers is filled in when the Lab is built.

With a device other than UNLIMITED chosen:
- The Lab scales the measured PC cost of each voice by that device's factor and shows the CPU as that device would see it.
- It applies the device's voice limit.
- Past 100% it shows red and drops voices the way the app would.
- Memory is checked against the device's RAM.

Real device measurements can replace the estimates later; none can be run now.

## Gamepad

Keyboard and mouse come first, but the whole Lab can also be driven with a gamepad. It has its own mapping, set in the Lab's settings and separate from TrackWerk's.

| Button | Default |
|---|---|
| D-pad | move between controls |
| A | press a button |
| Hold A + D-pad | turn the knob, fine steps |
| Hold A + B + D-pad | turn the knob, coarse steps |
| B | back, close |
| L / R | previous or next tab |
| Start | HOLD on or off |
| Select | help for the control under the cursor |
| Y | play the test note |
| X | switch A/B |

## Settings

- **Piano key map:** each piano key can be assigned to any PC key, with no fixed layout ("C" is whatever key you choose). The map is shown on a drawn keyboard while you assign keys.
- **Gamepad mapping** (table above).
- **MIDI SoundFont** for the parts that aren't the main part (default GeneralUser GS v2; see the MIDI file player).
- **Audio output device.**

## Build

- **Folder:** `synthlab/` in this repository, with its own CMake target. It's added only on Windows, and only when a `PT_SYNTH_LAB` option is on, so CI and the app's builds don't change.
- **Audio:** the Windows shell's existing audio output.
- **Not built in v1:** DLL plug-ins loaded while running (folders plus a rebuild are enough for now), sample editing, slicing, songs.

## Version 1 (first build)

1. The window, synth list and synth page from the control list, for the current Studio models.
2. The piano (mouse and PC keyboard), HOLD, and the instrument page.
3. Save and load `.pti`. The new control block comes after its format is decided.
4. CPU, memory and voices in the top bar, and the device menu.
5. A/B, the MIDI file player, the effects tab, the gamepad, and the key-map settings.
6. Candidate folders and moving them in and out, proven end to end with one candidate (Pico's MD).

## Built so far (2026-12-05, branch `synth-lab`)

- Done: the window, synth list (by family, with search), synth page with knobs from each model's macros and parameters, presets; the instrument page (level, colour, filter, the four MODS); the effects tab (instrument sends saved, the song's reverb, delay and master for listening); the piano (four octaves, mouse, PC keys, HOLD as a latch, TrackWerk's chords and voicings, octave, velocity), played through the app's own MIDI input; a MIDI keyboard (WinMM); A/B with copy; .pti save and load with the app's code; the top bar (CPU, RAM, voices) and the device menu with estimated factors; two key layouts: Default (piano) and the owner's split board in its gaming mode (layer 7) played as buttons on its plain keys only (no pinky column, no right thumbs), drawn in the board's shape, with Single notes (in key, as on a pad controller: a row climbs the chosen scale across both hands, the row above is an octave up; Key and Scale menus) and Chords (Stradella-style: circle of fifths, home row major, bottom minor, top 7th) switched on the main screen or with X; `--shot <folder>` saves pictures of both views chosen in Settings, each editable in a key-map window with a full-size piano; a voice cap: the piano, chords, Test note and the MIDI file's main part never sound more notes than TrackWerk plays (8, or the device's limit); the MIDI file player (main part on the instrument, the rest from GeneralUser GS through TinySoundFont, loop); basic gamepad (ImGui navigation, START, Y, X).
- Done (2026-12-06): synth folders (`native/studio/synths/README.md`): CMake picks up `native/studio/synths/<name>/` and, in the Lab, `synthlab/candidates/<name>/`; numbers from 128 in `registry.txt`, never reused; a song or preset whose synth folder is gone shows MISSING SYNTH and plays silence, and keeps the synth for a build that has it. Pico's MD (MD MINI, number 128) is the first candidate; moving it in and out was proven on Windows. Control lists with groups (`studio/synth_controls.h`), shown as grouped knob pages in the Lab. Hidden knobs: 48 synth slots instead of 16; files always write 16 and more only when a later slot is set, so upstream still reads them; the first hidden knobs are Plaits' struck models' envelope amounts (FM, timbre, morph). The gamepad mapping in Settings (through SDL's own mappings, so navigation follows it), A + D-pad fine, A + B + D-pad coarse, L/R tabs; SELECT stays STOP (help is the tooltips). The audio output device (a gone device falls back to the default). Past 100% CPU on a chosen device the voices are cut to what it could carry. Key and Scale are saved. The MIDI file's main part sends its pitch wheel and mod wheel to TrackWerk's MIDI input. `--check` covers all of it (12 checks), silent with `SDL_AUDIODRIVER=disk`.
- Done (2026-12-06): control kinds (`studio::synth_control_kind`, shared for the Advanced Synth Studio): a control is a knob, a list (one choice a press, the whole list on demand), a switch, or text (FROGGY's words); lists come from the app's own steps and from folder synths' `choices`; Plaits' DX patch (the 32 patch names of each bank) and chord macros are named lists. The Synth tab runs in the order a sound is built: source (macros, XY pad, engine controls), filter (the synth's, then the instrument's filter and drive), envelope (the synth's, then the volume envelope: the instrument MOD sent to VOL, as Studio's ADSR page, with an Add button), movement, output (then the instrument's level, pan and fine tune), space; each picture sits in its section. The Instrument tab adds ROOT, TSP, TIC, the table and EQ, and the MODS screen's own types and names.
- Format cost: upstream ignores synth slots past 16 and can't play synth numbers from 128 up.
- The chord list is CHD's 16 built-in chords on `main`; it follows the song's chord banks once `chord-editor` merges.
- The CPU shown is TrackWerk's own audio work; the MIDI player's SoundFont parts are not counted.

- Done (2026-12-06): the synth list groups each family by type (virtual analog, FM, wavetable, physical models, drums and so on), lightest first: each synth's CPU for one voice is measured when the Lab starts and shown beside its name. What moves to the app is listed in `specs/synth-lab-to-app.md`.

- Done (2026-12-06): PLAITS and BRAIDS as one synth each with an ENGINE / SHAPE picker, the XY pad on continuous controls with PAD X / PAD Y, PLAITS Pluck, the BRAIDS envelope, greyed controls that don't act, and a "what it does" tooltip on every control (`specs/plaits-braids.md`).

## Help

The Lab isn't part of TrackWerk, so it adds no SELECT help entries. In the app:
- **MISSING SYNTH:** its info text, and a line in `manual-en.md` on what it means and how to fix it.
- **Hidden values in `.pti`:** a line in the manual's preset section saying that presets made in the Synth Lab can carry settings the screens don't show yet.

Inside the Lab, tooltips reuse TrackWerk's help text, and the control lists supply text for controls that have none.

## Out of scope

- Shipping the Lab.
- Linux and handheld builds (for now).
- Real emulation of device CPUs.
- Saving the song's shared effects in presets.
- Editing samples.
- Writing help text automatically when a synth moves in.
