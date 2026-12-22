# MIDI file export extras

Written 2026-12-20 from the roadmap item (agreed 2026-11-19, reduced 2026-11-20). Decisions made here by the spec
writer, open to the user's review.

## Goal

PROJECT > EXPORT > MIDI (`songcore/midi_export.h`, from upstream 1.3.0) writes a note sketch: one track per tracker
track, tempo and notes, but only the first block of song rows, no program changes and no effects. This item makes it
the whole song, with the musical parts MIDI can hold, so a song opens in a DAW and plays its arrangement.

## What is added

1. **The whole song:** every song row as it plays, following chains, `HOP` and song loops once (a loop back is written
   once, not forever), from the top to the song's end (`find_song_bounds`). The same traversal the WAV render uses,
   so the MIDI and the render line up step for step.
2. **Program changes:** at each track's start and whenever its instrument changes, a program change. The number is
   the instrument's `MPG` value if it is a MIDI instrument, its General MIDI program if it plays a built-in SoundFont
   sound, else the instrument number (`00`-`7F`). Track names are the instrument names.
3. **Chords:** `CHD`, `CH2`-`CH4` write their chord's notes (with voicing and strum timing), so chords are no longer
   lost.
4. **Tempo changes:** `TPO` (`tempo-command.md`) and grooves write tempo and note timing (grooves move notes in time,
   as they play).
5. **What MIDI can say directly:** `MPB` pitch bend, `CCA`-`CCD` controller slots, `PAN` (CC10), `VOL` (velocity, as
   today), `RPT` retriggers (written as notes), `NTH`/`PRB` (already honoured), `KIL`/`OFF` note ends, `LEG` (notes
   overlap by one tick).
6. **16 tracks:** with `sixteen-tracks.md`, 16 tracks on channels 1-16; channel 10 is used only when a track plays a
   drum kit (General MIDI drums), otherwise skipped (decided here: so a melody track never lands on DAW drums).

The report (`MidiExportReport`) keeps counting steps whose commands have no MIDI form (filters, sends, tables,
mods), and the status shows `MIDI: 1240 NOTES, 38 STEPS NOT IN FILE`.

## Controls and screens

None new. EXPORT > MIDI as today, same progress and status line.

## File format and version

No song change. Output stays Standard MIDI File format 1, 480 ticks per quarter.

## Platforms

Same on every platform: pure code, file written where EXPORT writes today. A whole song is a few hundred KB at most.

## Real time

None: runs on the export worker, never the audio thread.

## Owns / doesn't own

- Owns the MIDI exporter's extensions.
- `song-imports.md` owns MIDI import; a round trip (export, import) is a test, not a promise of identical songs.
- Automating filters or synth knobs as MIDI CCs is out of scope.

## Help

- SELECT help for EXPORT > MIDI: what is written now (whole song, programs, chords, tempo) and what isn't.
- Manual: the EXPORT section's MIDI paragraph rewritten.

## Tests

- Host check: a song with chains, HOP, CHD, TPO, a groove and two instruments exports; a small MIDI reader in the
  test checks note count, program changes and tempo events against expected values.
- Notes land on the same step times as the render's note-on events.
- The old first-block case gives the same notes as before for that block.

## Out of scope

- MIDI CCs for filters, sends or synth knobs; MPE; exporting tables or mods as automation.
