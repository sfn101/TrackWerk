# More MOD targets, a random MOD and velocity as a source

Written 2026-12-20 from the roadmap items "More mod targets" (agreed 2026-11-19) and the random / velocity part of
"Full power from the synths" (agreed 2026-12-06). Decisions made here by the spec writer, open to the user's review.

## Goal

The instrument's MODs can move volume, pan, pitch, fine pitch, cutoff, resonance, sample start and another MOD
(`songcore/model.h` `ModDest`). This adds the destinations a sound designer reaches for next (sends, drive, crush,
synth macros and knobs, the instrument rack), one new MOD type (RANDOM, sample and hold), and the note's velocity
as a source.

**Builds on `specs/synth-envelopes-and-mods.md`**, which owns the eight MODs, the three destination rows per MOD,
their signed amounts and the synth destinations MAC A/B/C and P1-P16. This spec only adds to its destination list
and its type list.

## New destinations

Added to the end of `ModDest` (append-only, the file stores names; `MOD_DEST_NAMES` / `MOD_DEST_DISPLAY_NAMES`):

| Destination | Shown | What it moves | Range |
|---|---|---|---|
| REV_SEND | `REV` | this note's reverb send | as `REV` |
| DEL_SEND | `DEL` | this note's delay send | as `DEL` |
| DRIVE | `DRV` | the instrument's drive | as `DRV` |
| CRUSH | `CRU` | bit depth and downsample together | as `CRU` |
| EQ_GAIN | `EQ` | the gain of the note's EQ slot's middle band | ±12 dB |
| RACK_1..RACK_4 | `RK1`-`RK4` | the instrument rack slot's chosen knob (`instrument-effects.md`) | 00-FF |

The synth destinations (MAC A/B/C, P1-P16) come from `synth-envelopes-and-mods.md`; slow controls are not offered
(`synth-control-commands.md`).

**Not targets (decided):** track faders and mixer settings. They are per track, a MOD is per note, and two notes
fighting over one fader would jump. `VTR` and automation recording move faders.

## RANDOM, a new MOD type

- `ModType::RANDOM` appended (shown `RND`). Rows: TYPE, DEST, AMT, RATE, SMTH, TRIG.
- **RATE:** how often it picks a new value (the LFO's FREQ scale, tempo-synced steps included).
- **SMTH:** 00 steps (sample and hold), FF glides fully to each new value.
- **TRIG:** FREE (runs on), NOTE (picks a new value at each note, then holds).
- Values come from a per-voice seeded generator (seed from the note's step and pass, like PRB), so a render repeats
  exactly.

## Velocity as a source

- **AMT follows velocity:** a new row on every MOD, `VEL` 00-FF: how much the note's velocity scales this MOD's
  amount (00 = ignore, as today; FF = a quiet note gets nearly nothing). Velocity is the VOL column (or the MIDI
  note's velocity when played live).
- This covers "velocity to cutoff", "velocity to drive" and the rest with one row instead of a separate source type.
  A SCALAR MOD with `VEL` FF is a pure velocity source.

## Controls

None new. MODS screen rows, edited like the others. The RANDOM type is picked on TYPE with A+arrows. The 1-4 / 5-8
pages and A+B on TYPE come from `synth-envelopes-and-mods.md`.

## Screens

MODS only. Top strip view 6 (`top-strip-views.md`) draws RANDOM as its held steps with the current one lit.
In wide mode the MODS' space on the right of INSTRUMENT is kept for these destinations' live values
(`wide-mode.md`).

## File format and version

- New `ModDest` and `ModType` names and the `VEL` row: an instrument using any saves with the next instrument format
  and a song with one with the next song format, `minReader` raised (an older app would drop the route and the
  sound changes).
- Upstream cost: upstream can't read the new routes; it may drop them.

## Platforms

Each used route is one multiply-add per block (64 samples), smoothed per block so nothing clicks. Measured with the
engine timing tool (`engine-profiler.md`) on the RG505 before merge. Synth-param destinations cost what
`heavy-synth-cpu.md` measured: nothing for Plaits, Braids and FM; slow controls are not offered.

## Real time

The routes are read from the instrument copy the audio thread already owns. Smoothing state is a fixed array per
voice. The random generator is a few integer operations. No allocation, locks or I/O.

## Owns / doesn't own

- Owns: the new destinations, RANDOM, the `VEL` row.
- `synth-envelopes-and-mods.md`: the eight MODs, three destinations each, synth destinations.
- `synth-control-commands.md`: phrase commands to the same controls; a command sets the base, the MOD moves around
  it.
- `new-phrase-commands.md`: M1A-M8A, MRT, MKL.

## Help

- SELECT help on MODS: DEST lists the new names, TYPE describes RANDOM, a new entry for the VEL row.
- Manual: the MODS section's destination table and type table.

## Tests

- Host check per destination: a MOD moving it changes the rendered sound; AMT 0 renders bit-identical to no route.
- RANDOM: two renders identical; SMTH 00 holds flat between picks.
- VEL: a note at VOL 40 gets a quarter of the amount at VEL FF.
- Old songs: goldens identical.

## Out of scope

- Track faders and mixer settings as destinations.
- A modulation matrix with free sources (MOD to MOD beyond today's MOD AMT / RATE).
- Aftertouch and mod wheel as sources.
