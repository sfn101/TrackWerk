# Engine profiler and stress-test song

Written 2026-12-20 from the roadmap items Optimisation 1 "Measure the sound engine" and 10 "Stress-test song
before 16 tracks" (agreed 2026-11-22). Decisions made here by the spec writer, open to the user's review.

## Goal

Know what each part of the sound engine costs on a real song, on Windows and on the RG505, before any other
optimisation is built, and prove each saving afterwards with the same tool. Then one heavy song gives the real
worst case before the 16-track item doubles the load.

## What exists today (build on it, don't redo it)

- `AudioEngine::getBlockTiming()`: the callback's mean and worst load over the last second, and late blocks.
- `AudioEngine::getLaneLoads()`: the load per lane (tracks 0-7, preview, buses and master), shown on PERFORM.
- `synthlab --bench <file>` (`specs/heavy-synth-cpu.md`): every synth's CPU still and moving, with device
  emulation (RG505 PERFORMANCE x6, Miyoo Mini x70). Synths only, no song.

What is missing: the cost **inside** a lane (synth, sampler, instrument filter, drive, rack, reverb, delay, EQ,
limiter, OTT) on a whole song, and a way to run it the same way twice.

## How it works

- **One offline run, no screen:** `pockettracker-sdl --profile <song.ptp>` renders the song offline (the existing
  render path, FULL quality), times each part with the steady clock, and writes
  `Documents/TrackWerk/Profiles/<song>-<date>.txt`. Exit code 0 when the render finished.
- **Parts timed:** per track: the voice (by kind: sampler, SoundFont, each synth model by name), the instrument
  filter, drive, instrument rack (when it exists), the per-track send tap; per bus: reverb, delay, Studio rack,
  master EQ, OTT/DUST, limiter. The rest of the block (events, scopes) as "other".
- **Units:** microseconds per second of audio and percent of real time, both at the device's rate. The report
  sorts parts heaviest first and adds a total, so the top line is what to work on.
- **Timers only in the profile build path:** the timing calls compile to nothing unless the run asked for them
  (a flag read once per block, not per sample). Live playback is unchanged.
- **Same tool before and after:** a saving is accepted when the best of 5 runs drops, as `heavy-synth-cpu.md`
  does with best-of-10 for synths (one run is noisy).
- **Handhelds:** the same flag works on the Linux builds (`--profile` from a terminal or a PortMaster script).
  The RG505 runs Android: there the profile starts from SETTINGS (below) and writes the same file.

## Controls

- **SETTINGS > PROFILE SONG** (a button row under the existing LATENCY row): A renders the open song offline
  with timing and shows `PROFILE SAVED: Profiles/NAME.txt`. B during the render cancels, as EXPORT does.
- No new button combos.

## The stress-test song

- **`factory/Songs/STRESS TEST.ptp`**, shipped only in the repo (`tests/`), not in releases: 8 tracks, each
  playing the heaviest instrument of its kind at full polyphony the app allows (Elements, Rings at 4 voices,
  a granular cloud, DCO POLY chords, a long SoundFont pad with CHD, a stretched sample, Clouds on the master,
  reverb and delay sends on every track, every rack slot filled once the rack exists).
- 64 rows, so a run lasts about 30 s.
- Measured at each RG505 power level (the device's own setting; TrackWerk never changes it) with `--profile`
  and live with PERFORM's load, and the numbers go in `specs/bench/stress-<device>-<date>.txt`.
- The 16-track spec reads this file to choose its voice limits per device.

## File format and version

No song-format change. The profile report is plain text. The stress song is an ordinary format-4 song.

## Platforms

- Windows, Linux desktop, the Linux handhelds: command-line flag and the SETTINGS row.
- Android: the SETTINGS row only; the report lands in the app's TrackWerk folder.
- Offline render, so a weak device takes longer but never crackles.

## Real time

The live callback gains nothing. The profile runs on the render path, which already runs off the audio callback
(`renderOffline`). Timer reads are a steady-clock call per part per block, only when profiling.

## Owns / doesn't own

- Owns: the per-part timing, the report, the stress song.
- Doesn't own: the synth bench (`synthlab --bench`, done), PERFORM's live lane meter (done), the per-instrument
  CPU meter in the Studio (`studio-redesign.md`, Optimisation 9).

## Help

- SELECT help for SETTINGS > PROFILE SONG: what it measures, where the file goes.
- Manual: a short "Measuring CPU" section beside PERFORM's CPU description.

## Tests

- A host check renders a short song with and without profiling and compares the audio bit for bit (timing must
  not change the sound).
- The report lists every part that played, and the parts sum to within 5 % of the total.

## Out of scope

- Live (in-callback) per-part timing: PERFORM's lane meter covers live.
- Automatic fixes or suggestions from the report.
- Timing inside vendored DSP (Mutable code is timed as one part per model).
