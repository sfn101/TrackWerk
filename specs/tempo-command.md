# Tempo command `TPO`

Written 2026-12-20 from the roadmap item "Tempo-change command TPO" (agreed 2026-11-19). Decisions made here by the
spec writer, open to the user's review.

## Goal

A phrase command that sets the song's tempo from that step, for ritardandos, section changes and half-time drops.
MIDI file import (`midi-import.md`) needs it for a file's tempo map. None of our commands changes tempo today
(grooves only change swing).

## The command

- **Code `0x83`, name `TPO`** (`specs/command-codes.md`).
- **Value:** the tempo in BPM, `TPO xx`. `00` means "back to the song's TEMPO". `01`-`FF` set 1-255 BPM, clamped to
  the app's minimum of 20 (`bounded_tempo`).
- **Above 255 BPM:** not reachable by TPO. Songs that fast keep using the song's TEMPO row.
- **From that step on:** the change applies at the step's first tick, on every track, until the next TPO, the song
  stops, or playback starts again (which restarts at the song's TEMPO).
- **Ramps:** `AUS`/`AUF` around two TPO steps ramp the tempo step by step, the way they ramp other values. No
  separate ramp command.
- **Two tracks on one step:** the highest-numbered track wins (as for other global commands like `SCG` and `VMV`).
- **In tables:** does nothing *(default, 2026-12-24)*. A table runs in the audio engine, behind the rows the
  sequencer has already timed (a quarter second live, the whole song in an export), so it cannot move them.
- **With other commands** *(default)*: read with GRV, before the row is timed, so `CHA` and `RND` don't act on it. A row
  `NTH` or `PRB` holds back doesn't run it.
- **Repeats already sent** *(default)*: hits of another track's row already under way keep their old spacing; the
  next row is exact.

## Controls

None new. Picked from the command list on PHRASE and TABLE.

## Screens

- The tempo on the right bar shows the tempo in force while playing, with a small `~` mark when a TPO set it.
  The PROJECT TEMPO row keeps the song's own tempo; the command never writes it.
- The FX helper: `TPO 5A: 90 BPM`, `TPO 00: SONG TEMPO`.

## How it plays

- The tempo in force today comes from `tempo_in_force()` (a MIDI clock's tempo, else the song's). TPO adds one
  runtime value, the sequencer's command tempo, used between the clock and the song: **a MIDI clock in SYNC IN
  still wins** (the outside world leads).
- Starting playback from the middle (R+START on a row) runs the song's TEMPO, not the tempo an earlier TPO would
  have set. The status line says `TEMPO FROM SONG ROW` once if a TPO earlier in the song is skipped. Chasing the
  last TPO before the start row is out of scope.
- MIDI clock out follows TPO.
- Exports, stems and resample play TPO exactly as playback does.
- Delay sync, LFO sync and anything else derived from tempo read the tempo in force, as today.

## File format and version

- MIDI file export writes a tempo event at each TPO (`midi-export-extras.md`).

## Platforms

Shared `songcore`. No platform cost.

## Real time

The sequencer reads TPO on the audio thread and stores one integer in its own state. The UI reads the tempo in
force through the existing song pointer / seqlock publication (`song_pointer.h`, `seqlock.h`), never from the
sequencer directly. No allocation, locks or I/O.

## Owns / doesn't own

- Owns: TPO and the runtime command tempo.
- `midi-import.md` maps a MIDI tempo map onto TPO.
- `midi-export-extras.md` owns writing tempo events.

## Help

- SELECT entry for TPO in `help_text.h`, FX helper line in `fx_helper.h`.
- Manual: the commands table, and a line under PROJECT > TEMPO: "TPO in a phrase changes the tempo while playing".

## Tests

- Host check: a song with `TPO 3C` (60) halfway renders the second half at half speed, tick-exact.
- TPO 00 returns to the song's tempo.
- SYNC IN: a clock tempo overrides TPO.
- Export equals playback (bit-identical render of the same song twice).

## Out of scope

- Chasing the last TPO when playback starts mid-song.
- Smooth (per-tick) tempo glides; ramps move per step.
- Tempos over 255 BPM in one command.
