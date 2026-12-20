# Undo everywhere

Written 2026-12-20 from the OZMA comparison item "Undo everywhere" (proposed 2026-11-25). Decisions made here by the
spec writer, open to the user's review.

## Goal

Undo and redo on every screen that edits the song, with the same keys everywhere. Today PHRASE (24 steps), SONG,
CHAIN and TABLE (`ui/sequence_history.h`, 24 steps) and the sample editor (`slicer-enhancements.md`) have it. The
rest don't: INSTRUMENT, MODS, INST POOL, MIXER, EFFECTS, EQ, GROOVE, SCALE, PROJECT's song rows, Drumlab, Studio.

## Controls

- **SELECT+UP undo, SELECT+DOWN redo**, as on PHRASE, SONG, CHAIN and TABLE. Where SELECT+UP/DOWN already does
  something else on a screen, that screen keeps its meaning and the help says so (checked in the build; none known).
- Status line after each: `UNDO: <what>` / `REDO: <what>`, for example `UNDO: CUTOFF 80`. `NOTHING TO UNDO`.

## How it works

- **One history for the song's settings** beside the existing sequence history: each entry holds the part it changed
  as it was before and after (one instrument, one table, the mixer block, one groove, one scale, the EQ preset, the
  Studio rack, the project's tempo/transpose/swing/limiter/interp).
- **Knob turns merge:** holding A and moving a value is one entry, not one per step. An entry closes when A is released
  or the cursor moves.
- **Depth 24**, as the other histories. Memory is small (an instrument is a few KB).
- **Diverged:** as `sequence_history.h` does, undo restores only if the part is still as the edit left it; anything
  else changed it meanwhile and the history for that part is dropped, never overwriting newer work.
- **Not undone:** loading a sample or preset is undoable (the instrument's settings and its sample path; the old sample
  stays loaded until the entry is dropped); file operations (save, delete, collect) are not.
- **Session only**, never saved, cleared on LOAD and NEW.

## Screens

Every editing screen listed above, Drumlab and Studio's pages (SYNTH, the rack, PUNCH settings). The key bar of each
gains `SELECT+↑/↓ undo/redo`.

## File format and version

None.

## Platforms

Same everywhere. Memory: at most 24 entries of a few KB per history.

## Real time

Undo writes the song as an edit does today (the same hand-off to the engine). Nothing new on the audio thread.

## Owns / doesn't own

- Owns the settings history and the keys on the screens listed.
- PHRASE, SONG, CHAIN, TABLE and the sample editor keep their own histories as they are. `clean-dups.md` uses the
  sequence history.

## Help

- Every listed screen's SELECT help gains the undo line; the manual's "Undo" paragraph lists all screens.

## Tests

- Per screen: change a value, undo, redo; the song serialises identically to before and after.
- A held knob turn is one entry.
- Diverged: edit an instrument on INSTRUMENT, change it via a MIDI knob, undo: history dropped, no overwrite.

## Out of scope

- One global undo across screens in time order; undo across LOAD; undo of file operations.
