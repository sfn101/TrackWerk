# Track bounce and track freeze

Written 2026-12-20 from the roadmap item "Track bounce" (agreed 2026-11-19) and the OZMA idea "Freeze a track"
(proposed 2026-11-25). Decisions made here by the spec writer, open to the user's review.

## Goal

- **Bounce:** record one track to a sample while the song plays, live tweaks included (knob moves, PERFORM, a
  live input). RESAMPLE stays the offline way.
- **Freeze:** one press turns a heavy track into audio that plays in its place, so a weak device stops computing
  its synths; one press brings it back to edit.

Both write the same thing (a track's sound to a WAV), so they share one writer.

## Controls

On MIXER, a new cell row under the track rack slots (`track-inserts.md` rows 4-5) holds one `TRK` cell per track
(row 6, `MixerCell::TRACK_MENU`). A on it opens the track's **menu**:

- `BOUNCE`: arms the track. The next START plays the song and records it; STOP ends the take. Status:
  `BOUNCED T3 -> INST 2C` (a new instrument, as RESAMPLE does) or `BOUNCE: <file>` if LOAD INST is off in the
  resample options (`resample-options.md`, shared setting).
- `FREEZE` / `UNFREEZE`.
- `CANCEL`.

A frozen track shows a snow mark `*` beside its number on SONG and MIXER.

## Freeze, decided

- **Point:** after the instrument racks, **before** the track fader and sends. The fader, mute, solo, sends and
  track rack still work on a frozen track.
- **How:** an offline render of that track alone, song start to end (plus the longest tail, up to 10 s), with a
  progress bar; B cancels. Then the track plays the audio through one plain sample voice, locked to the song
  position. Starting from any song row starts the audio at that row's time.
- **Where:** `<song folder>/Frozen/T3.wav`, 32-bit float (it must sound the same). Deleted on UNFREEZE.
- **Editing a frozen track** (a phrase, chain or instrument it uses): a box `TRACK 3 IS FROZEN: UNFREEZE?` A unfreezes
  and edits, B leaves it. Editing something shared with an unfrozen track is allowed; the frozen track keeps its old
  audio and its mark turns dim (`*` dim = out of date), so the user knows to re-freeze.
- **What makes a freeze out of date:** tempo, groove, transpose, a changed instrument, table, phrase or chain it
  uses, scale. Checked by a hash of what the track uses, stored with the freeze.
- **LIVE mode:** a frozen track can't be launched per row in LIVE; it follows the song. LIVE shows its cells dim.
- **Renders:** EXPORT and stems render the real instruments, never the frozen audio, so a render is the same
  frozen or not. (Freeze is only a live-playback saving.)

## Bounce, decided

- Recorded after the instrument racks and the track rack, before the fader (same point as freeze plus the track
  rack, so the bounce sounds like the track, not its level).
- 32-bit float WAV in `Samples/Bounced/`, named `<song>-T3-01.wav`.
- A bounce of an INPUT track (`live-input.md`) is how live input gets into a sample in time with the song.

## Screens

MIXER (menu on the name cell), marks on SONG and MIXER, progress bar as the export's.

## File format and version

- Song: per track `frozen: {file, hash}`. Saved with the next song format number but **without** raising
  `minReader`: an older app ignores the freeze and plays the real instruments, which sound the same. Upstream: the
  same, plays normally.
- COLLECT and song bundles skip `Frozen/` (it can be made again).

## Platforms

- Freeze saves the most on handhelds (a heavy synth track becomes one sample voice). The freeze render itself is
  offline and slower than real time on a handheld; the progress bar shows it.
- Disk: 32F stereo ≈ 23 MB per track per minute. Handhelds with small cards: the box shows the size before it
  starts.

## Real time

- Bounce: the audio thread copies the track's buffer into a lock-free ring (made when armed, sized for 2 s), a
  writer thread drains it to disk (`LocalWavSource`'s pattern in reverse). If the writer falls behind, the take
  ends with `BOUNCE TOO SLOW: DISK` and keeps what was written; the audio thread never waits.
- Freeze playback streams from disk through `pt::LocalWavSource` (worker thread and ring, no I/O in the callback),
  so a long freeze doesn't fill RAM.

## Owns / doesn't own

- Owns: the shared track writer, BOUNCE, FREEZE, the frozen voice.
- Doesn't own: RESAMPLE (`resample-options.md`), streaming of ordinary samples (`sample-streaming.md`).

## Tests

- Freeze then play: output equals the unfrozen track within float rounding at the fader (host check on a synth
  track).
- Export with a frozen track is bit-identical to export unfrozen.
- Out-of-date: changing a used phrase dims the mark.
- Bounce: a ring overrun never blocks (host check with a slow fake writer).

## Help

SELECT help for the MIXER track menu, BOUNCE, FREEZE, the marks; manual: "Bounce and freeze" in MIXER.

## Out of scope

- Freezing the returns or the master, partial (range) freeze, bouncing several tracks at once (stems export does
  that offline).
