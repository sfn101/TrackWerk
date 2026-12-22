# Automation recording

Written 2026-12-20 from the roadmap item "Automation recording" (agreed 2026-11-19). Decisions made here by the spec
writer, open to the user's review.

## Goal

With record armed and the song playing, moving a mapped knob writes its movement into the playing phrase as that
parameter's command on each step it passes, so playback repeats it. Works with MIDI knobs learned with R + knob
(`songcore/midi_map.h`) now, with a handheld's stick once `controllers.md` (Live stick) is built, and with PERFORM's
controls.

## What can be recorded

Anything a knob can be learned to **and** a phrase command can set:

| Learned target (`MapDestId`) | Written as |
|---|---|
| TRACK_VOL | `VTR` |
| MASTER_VOL | `VMV` |
| reverb and delay sends per note | `REV`, `DEL` |
| filter cutoff, resonance | `CUT`, `RES` |
| drive, fine tune | `DRV`, `FIN` |
| delay time | `TIM` |
| EQ slots | `EQN` / `EQM` |
| synth macros and knobs (when built) | `MCA`-`MCC`, `P01`-`P16` (`synth-control-commands.md`) |
| rack knobs (when built) | `RK1`-`RK4`, `TK1`-`TK4` |

Targets with no command (reverb size, damping, the delay's tone…) can't be recorded; while armed, moving one shows
`NOT RECORDABLE: REV SIZE` once.

**PERFORM:** its controls that map onto one of these commands record too (filter, macros, sends). Its effects with
no command (stutter, tape stop) are not recorded.

## Arming and recording

- **Arm:** PROJECT gets a row `REC AUTO` OFF / ON (with the transport rows). No new combo. The right bar shows a red
  `● AUTO` while armed.
- **Record:** while armed and playing, each knob move is sampled once per step (the value at the step's first tick)
  and written into the step of the phrase that is playing on the target's track (master targets: the track whose
  phrase the cursor follows, else track 1).
- **One value per step.** Finer movement belongs in tables; the help says so.
- **Columns:** the command goes in the step's column that already holds the same command, else the first empty
  column. **Never overwrite the user's commands:** if all columns are taken by other commands, the step is skipped
  and the status line counts them (`AUTO: 6 STEPS FULL`).
- **Smooth runs:** when a run of four or more written steps moves steadily (each step within ±2 of a straight line),
  it is tidied into an `AUS` on the first and `AUF` on the last step when recording stops. A row `TIDY` YES / NO beside
  `REC AUTO` turns this off.
- **Phrases used elsewhere:** if the phrase also plays in other chains or rows, the first write asks once, as a
  small box: `PHRASE 3A IS USED 4 TIMES. RECORD INTO: A COPY / ALL`. COPY clones the phrase (as L+B+A does) and
  repoints only the playing chain slot. The answer holds until recording stops.
- **Undo:** each recording pass (start to stop) is one PHRASE history step per phrase written.

## Screens

PROJECT (the rows), the right bar (the armed mark). PHRASE shows written commands appear live.

## File format and version

Writes existing commands; no format change of its own. REC AUTO is not saved (OFF at each start); TIDY is kept in `settings.json`. Songs follow the format of the commands written (synth
commands raise it, see `command-codes.md`).

## Platforms

UI-side work. On Android and handhelds MIDI knobs work where MIDI in works today. No audio cost.

## Real time

The UI already applies knob moves to the song and the engine (`midi_map.h` drain). Recording is a second write of
that same value into the song model, on the UI thread, at the step the song pointer (`song_pointer.h`) says is
playing. The audio thread is untouched; it picks the edited phrase up the way it picks up any edit today.

## Owns / doesn't own

- Owns: REC AUTO, TIDY, the per-step sampling, the column rule, the copy question.
- `controllers.md` owns the stick as a source; `synth-control-commands.md` the synth commands; `record-notes.md`
  notes (not knobs).

## Help

- SELECT help for PROJECT's REC AUTO and TIDY rows.
- MIDI MAP screen help: "learned knobs can be recorded: PROJECT > REC AUTO".
- Manual: an "Automation recording" section.

## Tests

- Host check: a scripted knob ramp recorded over 16 steps writes 16 values, tidied into AUS/AUF.
- A step with three other commands is skipped and counted.
- COPY repoints only the playing slot.

## Out of scope

- Sub-step resolution.
- Recording into tables.
- Recording targets with no command.
