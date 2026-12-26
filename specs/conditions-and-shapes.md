# Conditions and automation shapes (composition batch)

Written 2026-12-20 from the roadmap item "Composition batch" in "From the OZMA comparison" (proposed 2026-11-25, to
discuss). Decisions made here by the spec writer, open to the user's review. OZMA is closed source: ideas only.

## Goal

Two composition helpers:
1. **Conditions:** a step that plays only in a fill, only if the previous step played, only next to a note, or only
   on the first pass. The same family as `NTH` (pass A of B) and `PRB` (chance), so variation is written once and
   plays differently each time round.
2. **Shape recipes:** build, swell, wobble and pump written into an AUS/AUF pair or a table column in one press,
   instead of typing every row.

## Conditions

Codes from `specs/command-codes.md`:

| Code | Name | Value | Plays the row when |
|---|---|---|---|
| `0xC0` | FIL | `00` fill only, `01` never in a fill | **FILL** is held (below), or not |
| `0xC1` | PRE | `00` if the last conditional row on this track played, `01` if it didn't | Chains of conditions: a PRB, then PRE 00 = "both or neither" |
| `0xC2` | NXT | `xy`: x rows before, y after | A note sits on this track within x rows before or y after (a ghost note only beside a real one). Differs from `CHA`, which picks a neighbour's note, not whether to play |
| `0xC3` | 1ST | `00` first pass only, `01` never on the first | The phrase's first pass in this chain run (`phrasePasses`) |

- A row whose condition fails plays nothing: no note, and its other commands don't run, the same rule as `PRB` and
  `NTH` today (`step_plays` in `effects.h`).
- Several conditions on one row must all pass.
- **FILL:** held **L+START** while the song plays, as Elektron's fill. Checked (`dispatch/buttons.cpp`
  `on_l_start`): L+START is LIVE mode's "queue the row" and "reserved everywhere else", so outside LIVE it is free.
  In LIVE mode L+START keeps its meaning and FILL is not available (SELECT+L is taken: it opens Studio PUNCH).
  The right bar shows `FILL` while held. Renders and exports play with FILL off.

## Shape recipes

- On PHRASE or TABLE, with a mark (L+B) over rows of one FX column, **L+RIGHT** today fills a ramp (`L+→ fill:
  every 8, 6, 4 .. ramp`). This adds the recipes to the same fill cycle, after the ramp, so no new combo:
  `… RAMP, BUILD, SWELL, WOBBLE, PUMP`.
- **BUILD:** ease-in rise from the column's first value to its last (or 00 → FF), written as `AUS` (curve 00) on the
  first row and `AUF` on the last when the column's command is automatable, else as values on every row.
- **SWELL:** rise then fall (AUS/AUF pairs, up then down).
- **WOBBLE:** alternating values every 2 rows (or every row at TIC speed in a table), depth from the column's first
  value.
- **PUMP:** a dip at each beat (four rows), recovering by the next; for `VOL` or `CUT` columns, a sidechain-like
  feel without a compressor.
- The command written is the column's existing one (the mark's first command). An empty column asks for a
  command first: `PICK A COMMAND FOR THE COLUMN FIRST`.
- Undo: one PHRASE (or TABLE) history step, as fill is today.

## Screens

PHRASE and TABLE; no new screen. The FX helper describes each condition in words (`NXT 21: ONLY WITH A NOTE 2
BEFORE OR 1 AFTER`).

## File format and version

- No new fields: conditions are command codes `0xC0`-`0xC3` (`command-codes.md`). Shapes write existing commands.

## Platforms

Shared code. Conditions are a few checks per step. No cost.

## Real time

The sequencer evaluates conditions with the step, as PRB and NTH. FILL is a flag the UI sets through the existing
UI → engine command queue; the audio thread reads it once per step. No allocation, locks or I/O.

## Owns / doesn't own

- Owns: FIL, PRE, NXT, 1ST, FILL, the four shapes.
- `NTH` and `PRB` stay as they are. CLEAN DUPS never merges phrases holding conditions until checked
  (`clean-dups.md`).
- `new-phrase-commands.md` owns REP/RTO, the step-by-step alternative to shapes.

## Help

- SELECT entries for the four conditions and FILL, FX helper lines.
- PHRASE and TABLE help: L+RIGHT cycle lists the shapes.
- Key bar on SONG (while playing): `L+START fill`.
- Manual: a "Variation" section grouping NTH, PRB, CHA and the new conditions with one example each.

## Tests

- Host checks: each condition plays and skips the right rows across 4 passes; FILL on/off; renders identical
  twice.
- Each shape writes the expected rows on a 16-row mark.

## Out of scope

- Conditions on whole chains or song rows.
- Custom shape recipes saved by the user.

## Choices made while building *(default)*

- A conditional row for PRE holds NTH, PRB, FIL, PRE, NXT or 1ST (not CHA); at PLAY the state is "did not play".
- NXT looks at the current phrase's written notes only, not its own row; `NXT 00` always plays.
- 1ST counts the phrase's passes since PLAY. FIL, PRE and 1ST take `00` or `01`.
- FILL applies to rows not yet scheduled (up to about 250 ms ahead), works on any screen while playing and not in
  LIVE, and ends on releasing L or START, pressing R, stopping or turning LIVE on.
- The key bar shows `L+START FILL` in place of `B+arrows LIVE` while playing.
- There is no per-command SELECT help in the app: help is on the PHRASE, TABLE and SONG screens and in the FX helper.
- Shapes need a mark of 4 rows or more on one FX column. From and to are the top and bottom values when both hold
  the command and differ, else 00 to FF. WOBBLE and PUMP use the column's first value as the peak (FF if 0); PUMP
  climbs from a quarter of it over four rows. BUILD and SWELL write AUS/AUF when the command ramps and the pair to
  the right is free, else a value on every row. A TABLE's cycle is as it was, then the four shapes.
