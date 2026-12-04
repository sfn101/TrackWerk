# The sample editor in pages

**Status:** agreed 2026-12-04, from a brainstorm with renders made by the app's own drawing code (branch
`proto/bank-display`, `proto-renders/sample-editor-*.png`, tool `sampleshot`). It is part of item 23 phase 2 in
[slicer-enhancements.md](slicer-enhancements.md) and replaces phase 2's first layout. That layout put CLEAR and TO
PHRASE on the INDEX row, and the user turned it down as crowded. CLEAR and TO PHRASE keep the logic built in `76a895d`.

## Goal

Today the editor shows about 50 controls on one screen, under a waveform 149 px tall. Pro samplers split the work
into modes and give the waveform most of the screen: the MPC has trim and chop modes, the Octatrack's audio editor
has pages, and Ableton's Simpler switches modes. TrackWerk's editor does the same, with four pages (**SLICE · EDIT ·
FX · FILE**) and a waveform about twice as tall. Every feature it has today stays, and some features are added.

## The screen, top to bottom (640 × 480; 16:9 widens every row)

1. **Header** (y 4): the page tabs on the left, the current one boxed. On the right: the sample's name (`*` when
   edited), then its BPM, rate and length (today's header numbers).
2. **View strip** (y 31), the same on every page, one row of five small cells:
   **ZOOM** (a value: A+LEFT/RIGHT zooms) · **FIT** · **ALL** · **SNAP** (ON/OFF) · **WAVE** (1X-8X).
   - FIT zooms to the selection. It replaces FIT SEL and FIT SLICE: on SLICE the selection is the slice.
   - ALL shows the whole sample.
   - R+UP/DOWN still zooms from anywhere.
   - FIT and ALL also get shortcuts, chosen once `ptbutton-conflicts-check` shows which combinations are free in the
     editor.
3. **Waveform** (y 55 to about 310), the same size on every page, so changing page does not move it.
   - **Minimap**: when zoomed in, the part outside the view is dimmed and a white box frames the view. At 1X there
     is no box.
   - **SLICE page only**: slices alternate in shade, and the slice under the cursor is tinted.
   - Info line: `LEN 0.250 s   STEP 3.2 ms`, or the tool message.
4. **Page panel**: one framed panel of five rows, always in the same place. Fields go on top, buttons below, and
   every row is one grid split evenly.
5. **Footer** (y 459): "R+LEFT/RIGHT PAGE" on the left, and on the right a hint for the page, such as what the
   buttons do there.

## Pages

### SLICE: the mark first, then how to make marks, then what to do with them

| Row | Cells |
|---|---|
| 0 | **SLICE** `02 / 09` · **MARK** `0.500 s` · **LENGTH** `0.250 s` |
| 1 | **ADD MARK** · **REMOVE MARK** · **CLEAR MARKS** · **AUDITION** ON/OFF |
| 2 | **SLICE PITCH** `+00` · **SLICE PAN** `C` (new, below) |
| 3 | **MODE** · **SENS** · **TYPE** · **HITS** (DIVIDE: **MODE** · **PARTS**) |
| 4 | **FIND HITS** · **TO PHRASE** · **TO INST** · **CHOP TO FILES** |

Footer hint: "REVERSE, GAIN dB: EDIT PAGE, ON THE SELECTED SLICE".

Every gesture on today's rows 10-12 and CHOP carries over:

- **SLICE**: A+LEFT/RIGHT steps through the slices and selects each one.
- **MARK**: A+DPAD drags the mark. A+B puts a moved mark back, or deletes any other one.
- **SLICE and MARK**: A while the sample plays adds a mark at the playhead.
- **ADD MARK**: a press splits the slice in the middle. Held, it shows the `+` line, which A+DPAD moves, and the
  release makes the mark.
- **REMOVE MARK** deletes the mark at the start of the current slice.
- **CLEAR MARKS** removes every mark. Its UNDO is phase 2's.
- **Making marks by hand** turns MODE to MANUAL, with the message "YOUR MARKS NOW / MODE MANUAL".
- **FIND HITS review**: rows 0-1 show PREVIEW n/N and the review's hint, A applies, B cancels, LEFT/RIGHT play the
  suggested slices.
- **CHOP TO FILES** opens today's CHOP review (EXPORT ONE / ALL) in the same rows.
- **MODE OFF**: only MODE shows, with the line "SLICING OFF: SET A MODE".

### EDIT: the selection, then the edits by how often they are used

| Row | Cells |
|---|---|
| 0 | **SLICES** `02-03` · **START** · **END** · **LENGTH** |
| 1 | CROP · CUT · COPY · PASTE · DEL · **UNDO** |
| 2 | NORM · GAIN dB · FADE IN · FADE OUT · REVERSE · SILENCE |
| 3 | DUPL · DC FIX · INVERT · DECLICK · TO INST |

- **SLICES** (new) selects by slices:
  - A+LEFT/RIGHT moves the selection one slice;
  - A+UP adds the next slice, A+DOWN drops the last one;
  - A+B selects the whole sample.
  - It shows `ALL` for the whole sample, and `--` when the selection doesn't line up with slices.
  - It replaces SEL SL and SEL ALL.
- **START / END**: A+DPAD drags the edge as today, and A+B puts it back at the sample's start or end.
- The edits do exactly what they do today: GAIN dB opens the level box, and UNDO is one step (phase 3 adds more).
  FADE IN, FADE OUT, SILENCE and REVERSE are today's FADE+, FADE-, SLNC and REV with their names spelled out.

### FX: sound changes you bake in

| Row | Cells |
|---|---|
| 0 | **EFFECT** · **AMOUNT** · **RATE** (HIGH / NORM / LOFI) |
| 1 | **PITCH** · **FIT TO** (today's DURATION) |
| 2 | **APPLY** · **UNDO** |

- **AMOUNT** keeps its effect-dependent role and label:
  - for OTT, DUST and DRIVE it is an amount;
  - for EQ it is a slot, and A opens the EQ editor;
  - for SYNC it chooses RPITCH or TSTRETCH, and A on TSTRETCH opens its box (BPM, PITCH, GRAIN, PREVIEW, APPLY).
- **RATE** moves here from the header because it rebuilds the audio, like an effect.
- Rows 3-4 stay empty: room for more effects later.

### FILE

| Row | Cells |
|---|---|
| 0 | **NAME** (A opens the keyboard) |
| 1 | **SOURCE** · **BIT** |
| 2 | LOAD · SAVE · OVERWRITE · RECORD |

## Changed after the first hand test (2026-12-04)

The user tried step 1 and changed these; they replace what the sections above say.

- **The slice's mark field is START** (the start of this slice), not MARK. "Mark" stays the word for the dividing
  lines (ADD MARK, REMOVE MARK, CLEAR MARKS). Slice 00's START is `0.000 s` and does not move.
- **CLEAR MARKS** selects the whole sample again, as before any mark.
- **FIT on the SLICE page** fits the slice you are on, even when the selection is still the whole sample.
- **ADD MARK**: a tap keeps the `+` line up; the D-pad moves it (LEFT/RIGHT fine, UP/DOWN coarse), R+UP/DOWN
  zooms, START plays from it to the next mark, A places it, B drops it. Holding still works (A+arrows, release
  places), and B while holding drops the line.
- **UNDO on every page**: a cell at the end of the top row, and SELECT+UP (the app's undo shortcut). It also
  takes back mark edits: add, remove, a whole drag, CLEAR MARKS, applied hits. Still one step; SELECT+DOWN
  says redo comes later.
- **Picks replace the SLICES selector** (EDIT row 0 and feature 2 above). EDIT's second row is PICK SLICES ·
  CLEAR PICKS · SEL SLICE · SEL ALL; the top row lists the picks while any exist.
  - The picking mode: the page and the strip dim, the wave stays lit with a white outline on one slice.
    LEFT/RIGHT move it, UP/DOWN 4 slices, A picks (on a picked slice: done, the mode ends), B unpicks the slice
    (on another: the last pick; with none: leaves), B held half a second clears all and stays, START plays the
    slice, R+LEFT/RIGHT leaves with the picks kept. No double taps.
  - Picks are one set for every page: EDIT's in-place edits and FX APPLY act on each picked slice, one UNDO for
    the batch; DEL removes the picked slices and the rest keep their marks. CROP, CUT, COPY, PASTE, DUPL,
    TO INST, SYNC refuse picks (one range). NORM and GAIN dB refuse them for now: their undo holds one range;
    they come with phase 3's undo.
  - On SLICE the picks are tinted; moving the START of a picked slice moves every picked start by the same
    amount (no SNAP, so their spacing stays exact), stopping together at the first neighbour. Stepping SLICE
    keeps the picks.
  - Picks go when a range is chosen another way (START/END, SEL SLICE, SEL ALL), when marks are added,
    removed or cleared, when MODE/SENS/TYPE/HITS/PARTS change, and after an edit that changes the length.
  - FX APPLY on a range needed the engine's `applySampleFx` to take an optional range (whole sample by default).
- **Step 3 built (2026-12-04):** SLICE PITCH and SLICE PAN are a row of their own on SLICE, under ADD MARK. They
  are stored on the instrument as `sliceSettings` (pairs pitch, pan; written only when one differs), read
  range-checked. The sequencer adds the pitch to the note's PIT and uses the pan unless the step has a PAN,
  so the engine's voice code is untouched. A new mark copies the split slice's settings to both halves;
  REMOVE MARK and A+B delete drop the joined slice's; CLEAR MARKS drops all; DEL of picks drops theirs;
  loading another sample drops them; presets carry them. Leaving unsaved restores the settings the editor
  opened with. AUDITION and START play a slice at its SLICE PITCH (pan is heard only in the song).
- **Step 2 built (2026-12-04):** AUDITION is a cell on SLICE's second row (ADD MARK, REMOVE MARK, CLEAR MARKS,
  AUDITION), ON to begin with and kept across opens; it also plays the slice under the picking outline. The
  minimap dims what is out of view and frames the view in white when zoomed in.

## Controls

- **R+LEFT/RIGHT changes page**, and wraps around. These combinations do nothing in the editor today: they are
  swallowed so that leaving can't skip ARE YOU SURE?. They still never leave the editor.
- **Cursor memory:** each page remembers its cursor. The editor opens on the last page used in the session; the first
  time, that is SLICE.
- **UP** from the panel's top row goes to the view strip, and **UP** from the strip wraps to the panel's bottom row.
  LEFT/RIGHT stay inside a row.
- START, B (with ARE YOU SURE? when edited), SELECT help and L+R work as today.

## Words and numbers

- **MARK** replaces "cut" and "boundary" everywhere a mark is meant: buttons, messages, help and the manual.
  "Cut" stays only for the CUT edit.
- **HITS** replaces COUNT, and **PARTS** replaces BY.
- **Times, not frames.** Every field and the wave's time labels show seconds to the millisecond: `0.500 s` under a
  minute, `1:02.345` from a minute up. Frames show only in the info line's STEP, once a step is shorter than 1 ms
  (`STEP 35 FRAMES`).

## New features in this change

1. **AUDITION**: when ON, stepping SLICE plays the slice. It is a session setting, like MODE.
2. **SLICES selector** on EDIT (above).
3. **Minimap** dimming and white box (above).
4. **SLICE PITCH and SLICE PAN**: per-slice playback settings, saved with the instrument. They don't change the
   audio.
   - PITCH is in semitones, −24 to +24. It adds to the note's PIT and works under the instrument's pitch, and it
     matters because on a sliced instrument the note chooses the slice and can't set the pitch.
   - PAN replaces the instrument's pan for that slice; a PAN command on the step still wins.
   - The engine applies both when a note starts, from the slice it picks (`songcore/program.h` slice path), with
     nothing allocated on the audio thread.
   - Per-slice REVERSE and VOLUME were considered and left out: EDIT's REVERSE and GAIN dB on the selected slice
     already do them, without moving any mark.

## File format

SLICE PITCH and SLICE PAN are saved in `.ptp` as an optional instrument field, `sliceSettings`: one entry per slice,
written only when one differs from the default. Reading range-checks every value and ignores entries beyond the
slice count.
- **Upstream cost** (under the "our fork comes first" rule): upstream's TrackWerk ignores the field, so those slices
  play without their pitch and pan there. Before choosing the field name and any format number, check
  `origin/main`, as CLAUDE.md asks.
- The WAV is not changed: its cue points still hold only the marks.

## Removed

- Buttons whose job moved elsewhere: FIT SEL and FIT SLICE (now FIT), SEL SL and SEL ALL (now SLICES), SELECT HELP
  in the header (the footer hint and SELECT help remain).
- The `splitSampler` layout in `sample_editor.cpp` and `scene_layout.h`. Corrected while building (2026-12-04): four
  scene themes (Unscii, Terminal, Raster, Crack intro) did turn it on, giving their editor a wave with a side rail. The
  pages replace it in every theme, so those themes now show the same editor as the rest.

## Platforms

- One drawing, 4:3 and 16:9: the wide canvas widens the strip, the waveform and the panel.
- Handhelds: the same layout, and drawing it costs no more than today (fewer cells).

## Build order (each step built, tested on Windows, CI green, merged before the next)

1. **Layout and navigation**: pages, strip, panel, footer, R+LEFT/RIGHT, cursor memory, the new names and times.
   Every existing feature moves; nothing new except FIT/ALL merging. Update every check that uses the old row
   numbers (`tests/studio/sample_editor*.cpp`, `slicer.cpp`, `first_beat.cpp`, `live_resample.cpp`,
   `recorder_workflow.cpp`), and `sub_screens.cpp`'s deferred cells. Hand test by the user.
2. **AUDITION, SLICES and the minimap.**
3. **SLICE PITCH and SLICE PAN**, with the file field and a load/save round-trip check.

## Out of scope

- Overlapping slices (each with its own end). A later phase: it needs per-slice ends in the file, which WAV cue
  points can't hold.
- Per-slice REVERSE and VOLUME (see above).
- Multi-step undo and redo: phase 3 of item 23.
- A real non-destructive TRIM (where the instrument starts and ends) shown on the wave: a later idea. The name TRIM
  is kept free for it.

## Help

- Every new or moved cell gets its SELECT help entry in `help_text.h`, with the row mapping rewritten for the pages:
  the strip cells, MARK, AUDITION, SLICE PITCH, SLICE PAN, HITS, PARTS, SLICES, FIT, ALL.
- The screen's help page lists the pages and R+LEFT/RIGHT.
- Messages and help say MARK.
- `docs/manual-en.md`'s sample editor section is rewritten around the four pages.
- The sampling lesson (item 17, lesson 8) is written against this layout.
