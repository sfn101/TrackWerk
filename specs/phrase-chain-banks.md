# Phrase and chain banks: 2048 of each

Written 2026-12-20 from the roadmap item (agreed 2026-12-04, prototyped on branch `proto/bank-display`). Decisions made
here by the spec writer, open to the user's review. The roadmap note holds the agreed design in full; this spec adds
the decisions it left open.

## Goal

256 phrases and 256 chains run out in long through-composed songs. Eight banks of 256 give 2048 of each. Ids become
three hex digits, `000`-`7FF`, the first digit being the bank. Counting runs on from `0FF` to `100`.

## File format and version

- Songs that use any phrase or chain past `0FF` save in the `.ptx` format owned by `sixteen-tracks.md` (8-track or
  16-track). Songs inside bank 0 stay `.ptp`, unchanged.
- In the file, refs stay plain integers (they already are). Range-check every ref against 2048 on load.
- Upstream cost: upstream can't open `.ptx`.

## On screen (as prototyped and agreed)

- The bank digit sits in the slot in front of each chain number on SONG and phrase number on CHAIN, one size smaller
  (the label font), in a quiet tint of the title colour. Bank 0 shows its `0`.
- Every filled cell's chip covers slot and number. CHAIN's PH column moves one character right for the slot. CHAIN,
  PHRASE titles and the wide preview write three-digit ids.
- **Playhead on SONG:** the `>` is replaced by a bar under the playing cell and a 6 × 11 px triangle at its left,
  pulsing together once every 1.2 s, **fixed, not following the tempo** (decided here: a tempo pulse is restless at
  180 BPM and nearly still at 60). LIVE's queued launch blinks the same marker; a queued stop shows the triangle
  hollow.
- **Empty looks hollow:** a chain with no phrase, or a phrase with no note, is an outline with a dim number.
- **The cursor box** covers slot and number, as the chip does.

## Controls

- A+LEFT/RIGHT ±1, A+UP/DOWN ±16 as today, wrapping `7FF` ↔ `000`.
- **A+R / A+L:** next / previous bank, keeping the last two digits (`1A3` → `2A3`), wrapping 7 ↔ 0. Nothing on an empty
  cell. Only an A held first counts; L+A pressed together stays paste (`button_mapper.h`).
- Double-tap A takes the next free number after the last one edited, over all 2048; it crosses into the next bank when
  one is full (`BANK 2 FULL: NEW CHAIN 301`) and wraps after `7FF`. "Free" means blank **and** not placed anywhere.
  Full pool: `NO FREE CHAINS` / `NO FREE PHRASES`.
- **Selection and copy across banks:** a marked block copies refs as they are; pasting never renumbers. L+B+A (clone)
  takes new numbers by the double-tap rule.

## CHAIN MAP and PHRASE MAP

- Laid out like SONG: one column per bank (`0`-`7`), one row per number (`00`-`FF`), all columns scrolling together,
  SONG's own controls. A cell shows two digits in a chip: tinted when it holds music, an outline when placed but
  empty, a faint dot when free.
- Title: `CHAIN MAP 203` (the full number under the cursor). No stripe; a band every 16 numbers; a fill meter under
  each bank number.
- A opens the chain or phrase (writing in it creates it); browsing never places anything.
- **Screen map:** row 3 of `SCREEN_GRID` becomes MIXER, CHAIN MAP, PHRASE MAP, (empty), MIXER; row 4 EFFECTS, empty,
  empty, empty, EFFECTS. R+DOWN from CHAIN opens the CHAIN MAP, from PHRASE the PHRASE MAP. MIXER and EFFECTS stay one
  R+DOWN from SONG and TABLE.
- **R+UP/DOWN wrap in a column** (`step_in_column`): past the last screen of a column R+DOWN goes to its first.
  R+LEFT/RIGHT on the main row does **not** wrap (decided here: SONG and TABLE are the row's two ends on purpose, and
  wrapping would make the side map's arrows lie).
- The side panel's map draws the new row as two small cells under CHAIN and PHRASE.
- The PHRASE MAP is the same screen with phrases; its cells' "holds music" means a note on any step.
- **COMPACT buttons stay on PROJECT** (decided here), not on the maps: the maps are for finding, not cleaning.

## Platforms

- 2048 phrases are about 1.3 MB, 2048 chains much less: fine on every target.
- The maps draw at most 8 × 30 cells a frame: cheap on handhelds.

## Real time

Refs are plain integers already; the scheduler only needs its range checks to use 2048. No new audio-thread work.

## Owns / doesn't own

- Owns: three-digit ids, the slot and the new playhead marker, A+L / A+R, free-number search, the two maps, the grid
  row and wrap.
- `sixteen-tracks.md` owns the `.ptx` format. `clean-dups.md` and `song-imports.md` use three-digit ids in their
  messages. M8 import: M8 songs fit in bank 0 and are unchanged. `midi-export-extras.md` is not affected.

## Help

- SELECT help for SONG and CHAIN (bank digit, A+L/A+R, the marker), the two maps (a new entry each), and the wrap.
- Key bar: SONG gains `A+L/R bank`; the maps get `A open`, `R+↑ back`.
- Manual: "Phrase and chain banks" with the maps.

## Tests

- Every bank-0 song renders bit-identical and saves as `.ptp`.
- A song with chain `1A3` saves `.ptx`, reloads, plays.
- A+R on `7A3` gives `0A3`; nothing on an empty cell; L+A together still pastes.
- Free-number search skips a placed-but-empty number.
- Pixel goldens for SONG, CHAIN, both maps at 4:3 and wide.

## Out of scope

- Banks for tables (they follow instruments); bank colours, raised digits, letters past F (rejected in the prototype).
