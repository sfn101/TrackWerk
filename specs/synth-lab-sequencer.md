# Synth Lab: the SEQ tab

Asked by the owner on 2026-12-06. Synth Lab only: a quick way to hear a synth play a phrase, not a music tool.

## Goal

Sequence a short loop on the fly and hear the instrument under test play it, while the keys still play on top.

## Controls and screen

- The keyboard panel has two tabs: **PIANO** (as before) and **SEQ**.
- SEQ is a piano roll: sixteenths across, two octaves up from **Grid octave**'s C. Click an empty cell to add a note,
  drag right to make it longer, stack notes on one step for a chord; click a note (or right-click it) to remove it.
- **Play / Stop**, **BPM** (40-240, 110 to start), **Length** 1, 2 or 4 bars (2 to start).
- **Start from...**: Arpeggio, Bass line, Chords, Melody (from the grid's lowest C, replacing the loop) or Clear.
- Notes play at the PIANO tab's Velocity. Edits are heard at once, at the same place in the bar.
- Switching back to PIANO keeps the loop playing; the keys play on top of it.

## How it plays

- The loop becomes a MIDI file on channel 1 and plays through the Lab's MIDI player, in the audio callback, with an
  exact loop point (`MidiFile::loopAt`) instead of the player's two seconds of tails. A MIDI file loaded later
  replaces it.
- The loop and the keys share TrackWerk's voices (8, or fewer for the chosen device): a note past the limit is not
  played, as on the app's 8 tracks. Release tails reuse those voices, so the engine never sounds more (checked).

## Files and platforms

Lab only (`synthlab/main.cpp`, `midi_file.h`). Nothing is saved: the loop lives until the Lab closes.

## Out of scope

Saving loops, per-step velocity or effects, gamepad editing, swing, more than one instrument.

## Help

Tooltips on each control; the tab's tooltip says the loop keeps playing on PIANO and shares the voices.

Checks: `--check` "SEQ loop" (a starter plays, loops at its length, Stop silences) and "release-tail voice cap".
