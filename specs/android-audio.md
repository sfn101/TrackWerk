# Android audio: FAST / SAFE / AUTO and the performance hint

Written 2026-12-20 from the roadmap items Optimisation 5 "AUDIO: FAST / SAFE / AUTO" and 6 "Android performance
hint" (agreed 2026-11-22). Decisions made here by the spec writer, open to the user's review.

## Goal

Phones and Android handhelds that crackle at low latency get a safe mode with a bigger buffer, and Android is told
how much work the audio thread needs so it can keep the thread on a fast enough core. TrackWerk never sets CPU
speed or power settings itself.

## What exists today

`oboe-audio-engine.cpp` opens AAudio LowLatency Exclusive, falls back to OpenSL ES shared, then to
`PerformanceMode::None`. The buffer is 2 bursts (`kBurstsPerBuffer`, about 20 ms of reserve). Oboe is 1.10.0
(`gradle/libs.versions.toml`). Late blocks are counted (`BlockTiming::lateBlocks`).

## The setting

- **SETTINGS > AUDIO MODE: AUTO / FAST / SAFE**, Android only, AUTO by default, saved in `settings.json`.
- **FAST:** today's path, 2 bursts.
- **SAFE:** 6 bursts, `PerformanceMode::None`, shared mode: Android's normal audio path, as Caustic uses. About
  60-80 ms more delay, far fewer dropouts.
- **AUTO:** SAFE when the output is Bluetooth (about 200 ms of delay anyway, so nothing is lost), else FAST; and if
  FAST has 3 or more late blocks within 10 s while a song plays, AUTO switches to SAFE for the rest of the session
  and shows `AUDIO: SAFE MODE (DROPOUTS)` once on the status line.
- A change reopens the stream at the next stop of the song (never mid-song); the row shows the mode in use.
- SETTINGS > LATENCY (existing) shows the real delay of the mode in use.

## The performance hint

- On Android 12+ (API 31), the audio thread reports its target (the block's duration) and its real work time each
  block through the performance hint API (`APerformanceHintManager`, NDK; Oboe 1.10 has no wrapper, so the NDK call
  is used directly, loaded with `dlsym` so older Android versions skip it).
- The work time is the existing `BlockTiming` measure, so no new timing code.
- Android decides the clock and the core. TrackWerk never writes CPU or power settings.

## Controls and screens

One SETTINGS row on Android, hidden on other platforms (as the Android-only touch rows are). No new combos.

## File format and version

`settings.json` key `audioMode` (0 AUTO, 1 FAST, 2 SAFE). No song change.

## Platforms

- Android only. The Linux handhelds and desktops keep their drivers (SDL, ALSA, WinMM/ASIO) and their own buffer
  settings; nothing changes there.

## Real time

- The hint call is two non-blocking NDK calls per block, made from the audio thread (the API is designed for it).
- The AUTO switch is decided on the UI thread from `lateBlocks`; the stream reopen happens on the UI thread while
  stopped, as route changes already do.

## Owns / doesn't own

- Owns: the Android audio mode and the hint.
- Doesn't own: the soft cut when a block is late (`soft-cut-and-smoothing.md`).

## Help

- SELECT help for SETTINGS > AUDIO MODE: what FAST, SAFE and AUTO trade (delay against dropouts).
- Manual: Android section, with the Bluetooth note.

## Tests

- A host check of the AUTO rule with a fake late-block counter (3 in 10 s switches, 2 does not, never mid-song).
- On the Android emulator and the RG505: each mode opens, LATENCY shows a larger figure in SAFE, Bluetooth picks
  SAFE in AUTO. Logged by the existing `Stream opened` line.

## Out of scope

- Changing CPU governors, clocks or power modes (never, on any platform).
- A free choice of buffer size in frames.
- SAFE-style modes for the Linux handhelds.
