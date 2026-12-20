# Sample editor gaps

Written 2026-12-20 from the roadmap item "Sample editor gaps" (found 2026-11-20, compared with Polyend Tracker,
M8, picoTracker/LGPT, Digitakt, OpenMPT and Schism). Decisions made here by the spec writer, open to the user's
review.

## Goal

Fill what the sample editor still lacks against those trackers, placed on the pages agreed in
`sample-editor-pages.md` (SLICE · EDIT · FX · FILE), with no new page and no new combos.

## Already done (not in this spec)

- Multi-step undo and redo (`slicer-enhancements.md` phase 3).
- Loop crossfade, XFADE (phase 6).
- Slices written into a phrase, TO PHRASE (phase 2).
- Mono / left / right source choice (FILE > SOURCE).

## What is added, page by page

### EDIT

Row 1 (CROP · CUT · COPY · PASTE · DEL · UNDO) gains **PASTE MODE** behind PASTE: A+LEFT/RIGHT on PASTE picks
`INSERT` (today) / `OVER` (replaces from the start of the selection) / `MIX` (adds to what is there, at 0 dB, then
clipped safely by the existing soft limiter of GAIN). A pastes as before.

Row 2 (NORM · GAIN dB · FADE IN · FADE OUT · REVERSE · SILENCE):

- **FADE IN / FADE OUT** gain a curve: A+LEFT/RIGHT picks `LIN` / `EXP` / `LOG` / `S`; A applies. The cell shows the
  curve's first letter.
- **SILENCE** gains a mode with A+LEFT/RIGHT: `MUTE` (today: the selection becomes silent) / `INSERT` (adds silence
  as long as the selection at its start; the length is then trimmed with START/END).
- **Joins without clicks:** every CUT, DEL, PASTE INSERT and PASTE OVER blends the join over 2 ms (equal power).
  Always on, as the M8 does; a setting would only invite clicks.

Row 3 (DUPL · DC FIX · INVERT · DECLICK · TO INST) gains:

- **TRIM:** removes silence (below −60 dB) at the sample's start and end, keeping 5 ms before the first sound.
- **SWAP L/R** (stereo samples only, greyed on mono).
- **TO STEREO** (mono samples only): copies the channel to both sides, so a later stereo edit can work on it.

### FX

`EFFECT` (row 0) gains five baked-in effects, each from the engine's own code, so nothing is written twice:

| EFFECT | AMOUNT means | From |
|---|---|---|
| LP / HP / BP FILTER | cutoff (resonance fixed at the instrument filter's default; a second AMOUNT row later) | the instrument filter |
| REVERB | wet amount (the song's reverb settings) | the reverb bus |
| DELAY | wet amount (the song's delay settings, tail included) | the delay bus |
| CHORUS | depth | the instrument rack's chorus once it exists (`instrument-effects.md`) |
| COMPRESS | amount (threshold falls, ratio rises) | the rack's compressor, else OTT at low depth |

A tail longer than the sample (reverb, delay) extends it. CHORUS and COMPRESS stay greyed until the rack moves into
the app.

- **RATE** (row 0) gains explicit rates besides HIGH / NORM / LOFI: `44.1k` / `22k` / `11k` / `8k`, which resample
  the audio to that rate and keep its pitch (the M8's and Polyend's lo-fi trick).
- **PITCH** (row 1) gains cents: A+LEFT/RIGHT ±1 cent, A+UP/DOWN ±1 semitone, outside SYNC; applied as varispeed
  (length changes with pitch).

### FILE

- **RECORD** (row 2) opens the recorder as today with two new rows in its box: **INPUT GAIN** (−12 to +24 dB) and
  **START AT** `PRESS` (today) / `−40 dB` / `−30 dB` / `−20 dB`: recording waits for the input to pass the level,
  keeping 50 ms before it. The input monitor already exists on Windows and Linux (`recording-windows.md`); it is
  reused, not rebuilt.
- **SAVE** gains **AS WAVETABLE**: writes the selection as frames of 2048 samples (the common wavetable size), for
  P WAVETABLE's bank 4 (`studio-redesign.md` owns loading it).

### SLICE

- **Loop points on the waveform:** when the instrument plays a loop, its loop start and end are drawn on the wave as
  two marks of their own colour, and LOOP START / LOOP END cells (row with START) move them with A+DPAD in
  milliseconds. They write the same instrument values as INSTRUMENT's 0-255 loop rows, converted, so the two always
  agree; the 0-255 rows stay for old songs.

## Left out on purpose

- **Draw mode for single-cycle waves:** needs touch or a stick to be pleasant; the D-pad rule makes it a poor fit.
  Wavetable export plus the Synth Lab cover the need.

## File format and version

- Edits are baked into the WAV: no song change.
- Loop points in milliseconds are stored as today's instrument loop values: no format change.

## Platforms

- Every effect runs on the UI thread offline, as today's FX do, with the existing progress bar. On handhelds a
  REVERB on a 30 s sample takes a few seconds.
- Threshold recording: where the recorder exists (Windows, Linux, Android).

## Real time

Nothing on the audio thread. Offline effects use their own instances, never the live buses' state.

## Owns / doesn't own

- Owns: everything above.
- Doesn't own: the page layout (`sample-editor-pages.md`), undo (phase 3), wavetable loading (`studio-redesign.md`),
  the rack effects themselves (`instrument-effects.md`).

## Help

- SELECT help for every new cell and mode (`help_text.h`, sample editor entries).
- Manual: the sample editor section, one line per new tool.

## Tests

- A host check per edit on a known WAV: TRIM, SWAP, TO STEREO, PASTE OVER / MIX, fade curves, INSERT silence, and
  that each join's blend leaves no step larger than the signal's own.
- UNDO after every new edit gives the original bytes back.
- Wavetable export: frame count and size.

## Out of scope

- Draw mode.
- Multi-sample editing, spectral editing.
- Effects that exist only in the editor (each comes from the engine or the rack).
