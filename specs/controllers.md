# Controllers: button remapping and Live stick

Written 2026-12-20 from the roadmap items "Button remapping in SETTINGS" (agreed 2026-12-03, seen in ElkTracker) and
"Live stick" (agreed 2026-11-19, widened 2026-11-22). Decisions made here by the spec writer, open to the user's
review. Both live on one page, **SETTINGS > CONTROLLER**, as the remapping item asked the spec to decide.

## Goal

1. **Remap:** pads and handhelds whose buttons arrive in the wrong place or under generic names get fixed from inside
   the app: press each button when asked, saved per controller.
2. **Live stick:** a device's analogue sticks become performance controls (filter, macros, PERFORM targets, the
   Studio XY pad), assigned on every screen at once.

**Standing rule:** no stick is ever needed. The D-pad and buttons reach everything; a device with no stick shows no
stick rows. Stick assignments act on every screen (they are global), never per screen.

## The page

SETTINGS gets one row `CONTROLLER >` (beside `ABXY`, which moves onto the new page). A opens the page:

| Row | Values | What |
|---|---|---|
| DEVICE | the controller's name | Read only; the page edits this controller's settings |
| ABXY | AUTO / XBOX / NINTENDO | Today's row, moved here |
| REMAP | `START >` | Runs the press-each-button walk (below) |
| DEFAULT | `RESET >` | Back to the built-in layout for this controller, after `RESET BUTTONS?` (A yes, B no) |
| STICK 1 X / STICK 1 Y | target or `---` | Shown only if the device reports a stick |
| STICK 2 X / STICK 2 Y | target or `---` | Only if it has a second stick (more if reported) |
| STICK RETURN | SPRING / HOLD | SPRING: letting go returns the target to its own value; HOLD: it stays |
| DEAD ZONE | 0-30 % | Default 12 % |

## Remap walk

- The page asks for each button in turn, large text in the middle: `PRESS A`, `PRESS B`, `PRESS L`, `PRESS R`,
  `PRESS START`, `PRESS SELECT`, `PRESS UP` … `PRESS RIGHT`. Each press is shown back (`A = BUTTON 3`).
- **Skip and cancel without a working button:** waiting 5 s on a prompt skips it (keeps the old binding);
  the keyboard's Esc cancels on desktop; and holding any one button for 3 s cancels. So a controller with no usable
  A can still finish.
- The same input pressed for two buttons asks again: `ALREADY USED FOR A`.
- At the end: `SAVE? A YES / B NO`, read from the **new** layout, so a wrong layout is caught at once. No answer in
  10 s keeps the old layout.
- **Saved** in `config.json`'s existing `gamepad` section (`input_config.h`), keyed by the controller's SDL GUID so
  each pad keeps its own layout. Today's single section stays the fallback for unknown pads.
- **Offered by itself** when a controller connects that sends no input the app maps to A within its first 10 presses:
  a box `BUTTONS LOOK WRONG. SET THEM UP? A / START`, accepting any button.

## Live stick

- **Targets:** any PERFORM control, the instrument filter cutoff and resonance of the cursor's track, the cursor
  track's synth macros A/B/C, the Studio XY pad (X → macro A, Y → macro B, the dot moves), track volume, master
  volume, the reverb and delay sends. A target list in the order of PERFORM's controls.
- **Global:** an assigned stick acts on every screen, including PHRASE and SONG, without the D-pad changing meaning.
  On the Studio synth page with the XY pad visible, the pad's dot moves with it.
- **Smoothing:** values glide over a few ms (the same smoothing as PERFORM's and the XY pad's, roadmap Optimisation 8),
  so no zipper.
- **Recording:** with `REC AUTO` on, stick moves record like learned MIDI knobs (`automation-recording.md`).
- **Unplugged:** the assignment stays saved; targets return to their own values (SPRING) or stay (HOLD); a status
  line `STICK LOST` once. Plugged back, it works again.
- **Shells:** SDL already reads axes (`sdl-input.cpp`); Android reads `MotionEvent` axes in `MainActivity`'s input;
  each shell hands axis values (-1…+1) to the shared UI, which owns the mapping. Linux handhelds whose sticks are
  reported as D-pad keys by their firmware show no stick rows.

## Controls

On the page: UP/DOWN rows, A+LEFT/RIGHT values, A on a `>` row opens it, B back. No new combos anywhere.

## Screens

SETTINGS > CONTROLLER, a sub-page like SETTINGS > HELP DETAIL. Off the screen map.

## File format and version

Device settings only (`config.json`, `settings.json`). Nothing in songs; songs unchanged everywhere.

## Platforms

- Windows / Linux desktop: SDL game controllers, keyboard remapping stays in `config.json` by hand.
- Android: physical pads; touch buttons unaffected.
- Linux handhelds: their built-in pad through SDL; the remap walk is the main fix for oddly reported buttons.
- Cost: none on audio; a stick read per frame.

## Real time

Stick values reach the engine through the same UI → engine parameter path PERFORM and MIDI knobs use, never
directly. Nothing new on the audio thread.

## Owns / doesn't own

- Owns: the CONTROLLER page, the remap walk, stick targets.
- `automation-recording.md` owns recording; PERFORM owns its controls.

## Help

- SELECT help for every row of the page and the SETTINGS `CONTROLLER` row.
- The remap walk's prompts are its own help.
- Manual: a "Controllers" section in SETTINGS.

## Tests

- `input_config` round trip with a per-GUID section; an unknown pad falls back to the single section.
- Remap state machine: skip on timeout, cancel on hold, duplicate rejected, save read from the new layout.
- Stick mapping maps -1…+1 through the dead zone to 00-FF.

## Out of scope

- Remapping per screen, macros (one button for a combo), touch button layouts.
- Gyro and trackpads.
