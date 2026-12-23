# Smarter loop tempo: what is left

Written 2026-12-20 from the OZMA roadmap item "Smarter loop tempo" (proposed 2026-11-25). Decisions made here by
the spec writer, open to the user's review.

## Goal

A loop's tempo known without guessing by ear, and drum loops that stay tight when stretched.

## Already done

`slicer-enhancements.md` phase 5 (done 2026-12-04): MODE BEAT, the tempo from the file name, else from its length in
whole bars, else the song's tempo; a guess drawn with `~` until it is set. So "the file's name" and "a warning when
it is only a guess" are done. This spec covers only the rest.

## What is left

1. **Tempo from the onset pattern** (marked `shortcut:` in the code): autocorrelation of the onset strength that
   `onset-detector.cpp` already computes, searched between 70 and 180 BPM, used when the name gives nothing and
   before the bar-length guess. Still drawn with `~`.
2. **Tempo from the folder:** a BPM in the sample's folder name ("Loops/90bpm/") is read when the file name has
   none. Order: file name, folder name, onset pattern, bar length, song tempo.
3. **Drum loops cut at their hits when stretched:** FX > SYNC > TSTRETCH gains `MODE: SMOOTH / HITS`. HITS
   stretches each hit's slice separately (FIND HITS's marks, TYPE DRUMS) and joins them with a 2 ms blend, so the
   attacks stay sharp instead of smearing; SMOOTH is today's stretch.

## Controls and screens

One new row (MODE) in the TSTRETCH box. No new combos.

## File format and version

None.

## Platforms

Offline, UI thread, every platform.

## Real time

Nothing on the audio thread.

## Owns / doesn't own

- Owns: the three additions.
- Doesn't own: MODE BEAT, slicing, the stretch engine (done).

## Help

SELECT help for TSTRETCH's MODE, and the sample editor's tempo help gains the folder rule; manual likewise.

## Tests

- A host check on known loops (90, 120, 140 BPM, files without BPM in the name): the onset guess is within 1 BPM.
- HITS stretch on a drum loop: each hit's start lands within 1 ms of its stretched grid time.

## Out of scope

- Tempo maps (loops that change tempo).
- Real-time stretching while playing.
