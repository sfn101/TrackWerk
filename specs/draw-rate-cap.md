# Draw less often while playing

Written 2026-12-20 from the roadmap item Optimisation 4 (agreed 2026-11-22). Decisions made here by the spec
writer, open to the user's review.

## Goal

On slow devices the screen's drawing competes with the sound for the CPU. Capping the moving pictures at about
30 frames a second while a song plays roughly halves the drawing's CPU, with no sound change.

## What exists today

`FrameLoop::tick()` (`shell/app.cpp`) draws at the display's refresh rate (`1000 / refresh_hz`, 30-240 Hz, else
16 ms) and already skips a frame when nothing changed (the skip signature). While a song plays, the scope, the
visualizer, the playheads and the meters change every frame, so nothing is skipped.

## The setting

- **SETTINGS > FRAME RATE: AUTO / 60 / 30**, AUTO by default, saved in `settings.json` (device setting).
- **60:** today's behaviour (the display's own rate, so 120 Hz screens keep 120).
- **30:** at most 30 frames a second, always.
- **AUTO:** 30 while the song plays on the Linux handhelds and Android devices with fewer than 4 big cores, or only 4
  cores in all (`platform_caps.h`; fast 1+3+4 phones keep their display rate), and the display rate everywhere else and whenever the song is stopped. Input never waits:
  a button press draws its frame at once (the next due frame is moved to now).
- Visualizer styles and the VI screen follow the same cap; their animation already runs on time, not frame count
  (check each style in `demo_fx_styles.cpp`; any that counts frames is changed to count time).

## Controls and screens

One SETTINGS row, placed with the other display rows (SCREEN, SCALING). No new combos.

## File format and version

`settings.json` key `frameRate` (0 AUTO, 1 = 60, 2 = 30). Missing key: AUTO. No song change.

## Platforms

- Linux handhelds: the main gain.
- Android: AUTO uses the core count; phones with 120 Hz screens drop to 30 only on weak chips.
- Windows / Linux desktop: AUTO is the display rate.

## Real time

UI thread only. The audio callback is unchanged.

## Owns / doesn't own

- Owns: the frame cap and its setting.
- Doesn't own: the Studio synth visuals' own 30 fps limit (`synth-visuals.md`; it already caps itself) or their
  on/off setting (`studio-redesign.md`).

## Help

- SELECT help for SETTINGS > FRAME RATE: AUTO, 60, 30 and that 30 frees CPU for the sound on small devices.
- Manual: one row in the SETTINGS table.

## Tests

- The pixel-hash checks are untouched (they draw single frames).
- A host check runs the frame loop's timing with a fake clock: at 30 the gap between drawn frames is at least
  33 ms while playing, and a button press draws within one tick.
- Measured on the RG505 with PERFORM's load, song playing, 60 vs 30.

## Out of scope

- Drawing cheaper pictures (a change of look).
- A cap while the song is stopped (nothing moves then, so frames are already skipped).

## As built

- "Linux handheld" is a `PT_HANDHELD` or Miyoo build (`PlatformCaps::slowDevice`).
- *(default)* Android big cores: those whose `cpu_capacity` (sysfs) is above the smallest core's; all alike or unreadable counts every core.
- The spectrum bars and their peak dots now fall by time, not by frames drawn (as fast as before at 60 Hz).
- The timing is `native/ui/frame_cap.h`; its check is `ptframe-cap-check`.
- Not measured on the RG505 yet.
