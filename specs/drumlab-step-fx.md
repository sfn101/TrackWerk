# Drumlab: per-step chance, ratchets and pitch

Written 2026-12-20 from the roadmap item "Drumlab: per-step chance, ratchets and pitch" (named as later work in
`specs/drumlab-manual.md`). Decisions made here by the spec writer, open to the user's review.

## Goal

A Drumlab hit can carry three more things beside velocity and nudge: how likely it plays (`CHA`-style chance, here
`PRB`), a ratchet (`RPT`) and a pitch (`PIT`). Hi-hat rolls, ghost notes that come and go and tuned toms then come
out of Drumlab ready to play, with no trip to PHRASE afterwards.

## What a hit holds

`DrumLabStep` (`ui/drumlab.h`) gains three bytes, 0 = off:

| Field | Range | Written on APPLY as |
|---|---|---|
| `chance` | 0 = always, 1-15 = 1/16 … 15/16 | `PRB` with the value scaled to xx/256 (upstream 1.3.0's chance command) |
| `ratchet` | 0 = none, 2-8 hits in the step | `RPT` (retrigger) with the matching speed |
| `pitch` | -12…+12 semitones | `PIT` (signed) |

Why `PRB` and not `CHA`: `CHA` looks at the neighbour notes, a Drumlab lane has one sound, so a plain chance per hit
is what the player means. PRB is seeded per phrase and pass, so a song plays the same each time it is rendered.

## Controls

Step Edit already uses: A tap toggles a hit, A+UP/DOWN velocity, A+LEFT/RIGHT nudge, L+DOWN loops the preview,
L+LEFT/RIGHT page (ignored in Step Edit). Free in Step Edit: **B+arrows** (B is the Studio's "back" only when tapped
alone; `gridBUsed` already tracks B used in a combo).

- **B+UP/DOWN:** chance (always → 15/16 … 1/16).
- **B+LEFT/RIGHT:** ratchet (none, 2, 3, 4, 6, 8).
- **L+UP:** pitch, then **A+UP/DOWN** changes it while the step's info line shows `PITCH`; L+UP again returns A+UP/DOWN
  to velocity. Why a mode: pitch is rarer, and all simple combos are taken.

The info line under the grid (where `Delay N ticks` shows today) shows the four values: `V 64  +3 TICKS  75%  x3
+2`. On the grid a hit shows: chance as a dimmer cell, a ratchet as small ticks along its bottom, pitch as a dot
high or low in the cell.

## Generate

GENERATE keeps writing velocity and nudge only. A GROOVE-page row `EXTRAS` OFF / ON (OFF by default) lets it add
chance to weak hits and short ratchets on hats, scaled by VARIATION. Locked lanes are untouched as today.

## Apply

APPLY writes each hit's commands into the step's free FX columns in the order LAT, PRB, RPT, PIT. A hit using all
four needs four columns; there are three (five with 16 tracks). Then PIT is dropped and APPLY's status says
`PITCH LEFT OUT ON 3 HITS: TOO MANY COMMANDS`. Apply never touches existing music, as today.

## Screens

Drumlab (Studio) only. Nothing new in the screen map.

## File format and version

- The Drumlab grid is saved with the Studio state as today; the three new bytes are appended to each step and read
  as 0 when absent.
- Phrases APPLY writes use existing commands (`PRB`, `RPT`, `PIT`), so songs need no new format and upstream reads
  them.

## Platforms

UI only. The preview plays the same commands through the engine's existing preview path. No cost.

## Real time

Preview hits go through the existing preview queue (`note-queue.h`) with their commands. Nothing new on the audio
thread.

## Owns / doesn't own

Owns the three fields, their controls and APPLY's writing. Phrase commands themselves are songcore's.

## Help

- `studio_help.cpp` Drumlab Step Edit: B+UP/DOWN chance, B+LEFT/RIGHT ratchet, L+UP pitch mode.
- Key bar in Step Edit: `B+↑/↓ chance`, `B+←/→ roll`, `L+↑ pitch`.
- Manual: the Drumlab section's Step Edit table and APPLY's "too many commands" line.

## Tests

- APPLY writes the expected commands and columns for a hit with all four values; the fourth is dropped with the
  status line.
- A grid saved without the new bytes loads with them at 0.
- Preview of a ratchet plays the right number of hits.

## Out of scope

- Per-step sample choice, per-step filter, probability chains (if this then that).
- Writing chance as `CHA`.
