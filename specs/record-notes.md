# Record notes live, and step recording

Written 2026-12-20 from the roadmap item "Record notes live" (agreed 2026-11-19). Decisions made here by the spec
writer, open to the user's review.

**Open question for the user:** the standing rule "Lab keyboard and MIDI controllers stay in the Synth Lab and never
move to the app" (2026-12). This spec takes **nothing** from the Lab: it uses only the app's own MIDI input, which
already plays notes today (`songcore/midi_in.h`, `set_midi_in_play`), and the gamepad buttons. If the rule also means
"no note recording from a MIDI keyboard in the app", this item is dropped or cut to step recording with the buttons.

## Goal

Write notes into a phrase by playing them:
1. **Live:** play a MIDI keyboard while the song runs; the notes land in the playing phrase, in time.
2. **Step:** with the song stopped, each played note is written at the cursor and the cursor moves on.

## Arming

- PHRASE: **R+START** plays the song from this row today; unchanged. Recording is armed from PROJECT row
  `REC NOTES` OFF / LIVE / STEP, next to `REC AUTO` (`automation-recording.md`). No new combo.
- The right bar shows `● REC` (LIVE) or `● STEP` while armed. The PROJECT row turns it OFF.

## Live recording

- **Where:** the phrase playing on the cursor's track (the track of the screen you're on). Other tracks are never
  written.
- **Quantise:** a note goes to the nearest step; if it lands more than 1 tick from the step, the step gets `LAT` with
  the ticks (as ChooChooTracker's delay command), unless PROJECT `REC QUANT` is FULL (snap, no LAT). Default: LAT.
- **Velocity:** the MIDI velocity, written to the VOL column (1-127 as today).
- **Instrument:** the instrument MIDI in plays (`set_midi_in_play`, the MIDI screen's choice).
- **Note off:** a key released before the next note writes `OFF` on the step it was released, if that step is empty.
  Overlapping notes on one track: the newest wins (a track plays one note); chords are not written as `CHD`.
- **Existing notes:** overwritten on the steps played over (recording is replace, not merge). Undo makes each pass
  one PHRASE history step.
- **Phrases used elsewhere:** the same question as automation recording (`A COPY / ALL`).
- **Count-in:** none. Recording starts with playback.

## Step recording

- Song stopped, cursor on PHRASE's note column: each note played is written at the cursor with its velocity, and
  the cursor moves down by a new PROJECT row `REC STEP` (1-16, default 1; there is no edit-step setting today).
- The buttons record too: A on a note cell already writes a note; nothing changes for them.
- A MIDI sustain pedal (CC64) down while a key is held writes a rest: the cursor moves on without a note.

## Screens

PROJECT rows `REC NOTES`, `REC QUANT` and `REC STEP`; the right bar's mark. No new screen.

## File format and version

Writes existing notes, VOL, `LAT` and `OFF`; no format change. The REC rows are not saved: they reset to OFF at each start.

## Platforms

Every platform where MIDI in works today (Windows WinMM, Linux ALSA, Android). Handhelds without MIDI use step
recording with the buttons, which is today's editing. No audio cost.

## Real time

Incoming notes already cross from the MIDI thread to the engine through `MidiInQueue`. Recording needs each note's
time in song position: the MIDI drain stamps it with the audio frame it was played at (it already orders events by
frame), and hands notes to the UI through a lock-free single-producer queue of fixed size (64), as ChooChooTracker
does. The UI thread writes the phrase. No allocation, locks or I/O on the audio thread.

## Owns / doesn't own

- Owns: REC NOTES, REC QUANT, live and step recording of notes.
- `automation-recording.md`: knobs. `chords-on-synths.md` / the chord editor: chords.
- Nothing from the Synth Lab's accordion, keyboard or MIDI pages.

## Help

- SELECT help for PROJECT's REC NOTES and REC QUANT rows.
- PHRASE help: one line, "notes played on a MIDI keyboard record when PROJECT > REC NOTES is on".
- Manual: a "Recording notes" section.

## Tests

- Host check: a scripted MIDI stream at known frames writes the expected notes, LAT values and OFFs.
- Step mode: four notes move the cursor four steps.

## Out of scope

- Recording chords as CHD, several tracks at once, a count-in, overdub-merge.
- Anything from the Synth Lab.
