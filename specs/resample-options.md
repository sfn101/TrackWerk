# Resample options: DRY, NORMALIZE, LOAD INST, BITS

Written 2026-12-20 from four roadmap items: "Resample options box + DRY", "Resample: normalise on render",
"Resample: load as instrument" and "Resample: bit depth" (agreed 2026-11-18 and later). Decisions made here by the
spec writer, open to the user's review.

## Goal

RESAMPLE (a SONG selection, then A,A) renders the selected rows and tracks to a WAV in `Samples/Resampled/` and
loads it as a new instrument (`dispatch/project.cpp` `resample_selection`, `render_resample`). Today it always
renders the full mix, at 16 bits truncated, normalises nothing and always makes an instrument. One small box before
the name keyboard gives four choices.

## Controls

RESAMPLE first opens the **RESAMPLE** box (the same confirm-box style as the export box, `render_dialog`):

| Row | Values | Default | What |
|---|---|---|---|
| `DRY` | OFF / ON | OFF | ON: no reverb or delay returns, no master EQ, OTT, DUST, Studio master rack, PERFORM filter or master fader. Keeps the instruments' own sound (their rack too), the track faders and the safety limiter. |
| `NORMALIZE` | OFF / ON | OFF | ON: the finished sample is raised (or lowered) to a peak of −1 dBFS, with the sample editor's Peak Normalize code. |
| `LOAD INST` | ON / OFF | ON | OFF: only writes the WAV, the instruments stay as they are. |
| `BITS` | 16 / 24 / 32F | 16 | The WAV's depth. 16 gets TPDF dither instead of today's truncation. |
| `GO` | | | Opens the name keyboard as today. |

UP/DOWN moves, A+Left/Right changes a value, A on GO goes on, B closes the box and nothing is rendered. The box
remembers its rows while the app runs and in `settings.json` (a device choice, not the song's).

Status after the render:
- `RESAMPLED -> INST 1A` (today), `RESAMPLED DRY -> INST 1A` when DRY was on,
- `RESAMPLED: <file name>` when LOAD INST was off.

## Decisions

- **Dither only at 16 bits**, TPDF (two uniform randoms, one LSB peak to peak), from a fixed seed per render so two
  renders of the same selection give the same file. 24 and 32F have no dither (`wav_put_sample` already writes
  these depths).
- **Song export (EXPORT > WAV and stems) gets the same 16-bit dither** and keeps its depth as today. A BITS row for
  export is not added here: one box to learn is enough, and export is its own screen. The export goldens get re-recorded (the only bit-exact test is
  the 32F comparison under Tests).
- **Instruments made from a 24-bit or 32F file** load as today (samples are float in memory), so the depth only
  matters for the file kept on disk.
- **NORMALIZE runs after the limiter**, on the finished float data, before writing.

## Screens

SONG only (the box is a layer over SONG, like the export box). No new screen in the map.

## File format and version

No song format change. `settings.json` gains the four rows. The WAV is a standard PCM or float WAV.

## Platforms

All platforms. 24 and 32F files are 1.5× and 2× the size of 16-bit; handhelds with small cards may prefer 16 (the
default). Rendering is offline, as today; dither adds two random numbers per sample.

## Real time

Resample renders offline through the song renderer, not the audio callback; nothing changes there. The DRY switches
are render flags read by the offline mix, never by the live audio thread.

## Owns / doesn't own

- Owns: the box and its four rows; dither in `wav_writer.h` for 16-bit (shared with export).
- Doesn't own: Track bounce (real time, `track-bounce.md`), the loop render (`loop-render-and-cleanup.md`).

## Tests

- With all rows at their defaults except dither, the output equals today's file except the 16-bit rounding (a
  check compares a 32F render with today's float data bit for bit before quantising).
- DRY: a song with only a reverb return renders silent tails; the instrument rack is still heard.
- NORMALIZE: peak is −1 dBFS ± 0.01 dB.
- Two renders of the same selection are byte-identical (fixed dither seed).

## Help

- SELECT help for each row in the RESAMPLE box (`help_text.h`), and the SONG help line for A,A mentions the box.
- Manual: the resample section gets the four rows and the status lines.

## Out of scope

- Other sample rates (the sample editor's resample does that), a BITS row on export, loudness normalising (LUFS:
  `loudness-meter.md`).
