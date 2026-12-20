# Playback quality: FULL / LIGHT

Written 2026-12-20 from the roadmap item Optimisation 12 (proposed 2026-11-22, written 2026-11-25). Decisions
made here by the spec writer, open to the user's review.

## Goal

A device setting that lowers the live quality of a few costly parts a little, for a good share of CPU on weak
devices. The user turns it on or off; nothing switches by itself. Renders always use FULL.

## Decisions

- **The sample rate is left out of LIGHT.** The engines keep their native rates (agreed 2026-11-22: Plaits
  `kSampleRate`, `AudioEngine::SAMPLE_RATE`, Braids at 96 kHz). A lower rate for the mix and effects only would
  need resampling every synth twice, which costs what it saves. So LIGHT changes effects, not rates.
- **LIGHT is never tied to interpolation** (`sample-interpolation.md`): interpolation is a sound choice and stays
  exactly as set.
- **What LIGHT lowers** is chosen from what `engine-profiler.md` measures. The starting list, each kept only if the
  profile shows it saves at least 5 % of a heavy song's CPU on the RG505:
  1. **Reverb:** a cheaper live version with the same settings (fewer delay lines; same decay, size and colour
     names). The reverb's state is kept separate, so switching mid-song only resets the tail.
  2. **Delay:** no per-sample tone filter and modulation interpolation in the feedback path; time, feedback and
     send unchanged.
  3. **Oversampled drive** (`oversampled-drive.md`): plays without oversampling.
- Anything not in this list is identical in FULL and LIGHT.

## Controls and screens

- **SETTINGS > PLAYBACK: FULL / LIGHT**, FULL by default, saved in `settings.json`. The row's info text says
  `LIGHT: LESS CPU, SLIGHTLY SIMPLER REVERB AND DELAY. EXPORTS STAY FULL.`
- PERFORM's CPU tile shows `LT` beside the load while LIGHT is on, so a reading is never compared across modes
  unknowingly.
- No new combos.

## File format and version

`settings.json` key `playbackQuality` (0 FULL, 1 LIGHT). Not saved in songs: a song sounds the same in every
export, whatever the device's setting.

## Platforms

Every platform shows the row; it is meant for the Linux handhelds and weak Android devices. Default FULL
everywhere.

## Real time

- The switch is a flag read once per block; the light versions are built at start (no allocation on the switch).
- Renders, stems, resample, track bounce and exports force FULL in their own engine state.

## Owns / doesn't own

- Owns: the setting and the light versions of the effects in the list.
- Doesn't own: sample rates (never), interpolation (its own setting), the frame cap (`draw-rate-cap.md`), CPU
  clocks (never touched).

## Help

- SELECT help for SETTINGS > PLAYBACK.
- Manual: a row in the SETTINGS table, and in the CPU section a line on what LIGHT changes and that exports are
  always FULL.

## Tests

- With LIGHT on, a render and an export hash the same as with FULL (they force FULL).
- With FULL, every golden song check is unchanged.
- Each light effect measured with `engine-profiler.md` on the stress song; the saving is written into this spec.

## Out of scope

- Lower sample rates, globally or per engine.
- Automatic switching on load.
- Lighter synths (their own savings live in `heavy-synth-cpu.md` and `free-savings.md`).
