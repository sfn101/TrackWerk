# Track rack: per-track insert effects and sidechain

Written 2026-12-20 from the roadmap items "Per-track insert effects" with its sidechain (agreed 2026-11-19) and
the OZMA ideas "Sidechain duck" and "Effect groups" (proposed 2026-11-25). Decisions made here by the spec writer,
open to the user's review.

## Goal

Effects on everything a track plays, after its instruments and before its sends: glue compression, tape, a bus EQ,
and a compressor that ducks under the kick for real. The instrument rack (`instrument-effects.md`) is per
instrument; this is per track, for the sum.

## Decisions

- **No second effects library.** The track rack uses the same 10 effects as the instrument rack
  (`instrument-effects.md`), the same slot code and the same knob list. It adds only one effect a track bus needs
  and an instrument doesn't: **COMP**, a compressor with a sidechain input.
- **2 slots per track** (not 4): the instrument rack already gives 4 per instrument. 2 × 8 tracks keeps the worst
  case on a handheld bounded.
- **Effect groups (OZMA) are dropped.** Their job (shared effect on several tracks) is done by the reverb and delay
  sends today and by the track rack for single tracks. Two bus types would be two ways to do one job.
- **Sidechain duck is one press on COMP**, not a separate feature (see below).
- ChooChooTracker's insert list (Airwindows, TapeScam, Beads…) is not taken wholesale: each effect there either
  matches one of the 10 or was dropped from the rack on purpose (`instrument-effects.md` "Not in the rack").

## Controls

### MIXER

- Each track column (0-7) gets two new cell rows below today's rows (`mixer_cell_layout.h` rows 4 and 5, new
  `MixerCell::TRACK_SLOT`): `--` empty or the effect's short name. Today rows 1-3 under tracks are empty or the
  returns, so nothing moves.
- On a slot: A opens the **TRACK RACK** layer for that track and slot, the instrument rack's editor drawn for a
  track (title `TRACK 3 RACK`). A+Left/Right on the cell picks the effect, A+B empties it, R+B switches the slot
  off and on (R+B is bypass on PHRASE and TABLE; on MIXER it mutes the track or return under the cursor, so on a slot
  cell it bypasses the slot instead, and the help says so).
- The returns (reverb, delay) get no track rack.

### COMP

Rows: `THRESH`, `RATIO` (1:1-20:1, then LIMIT), `ATTACK`, `RELEASE`, `MAKEUP`, `MIX`, `SOURCE`.

- `SOURCE`: `SELF` (default) or `T1`-`T8` (another track's signal before its fader). One source, not a mask: simple
  and enough for kick → bass.
- **DUCK** (the OZMA press): A on the SOURCE row's `DUCK…` entry asks for a track and a style and fills the rows:
  `PUMP` (fast attack, release one beat at the song tempo, ratio 8:1), `SOFT` (gentler, 4:1), `GATE` (hard, short).
  Then every row is still editable. Nothing hidden.
- A gain-reduction bar beside the COMP rows while it plays.

### Phrase commands `TK1`-`TK4` (`0xC4`-`0xC7`, `command-codes.md`)

- `TK1`/`TK2`: slot 1/2's chosen knob (the slot's "main" knob unless changed in the layer), absolute 00-FF.
- `TK3`/`TK4`: slot 1/2's MIX, absolute.
- They act on the track they play on, kept until changed. Tables get them too.

## Screens

MIXER (cells), the TRACK RACK layer over MIXER. No new grid cell.

## File format and version

- Song: per track `rack: [{type, on, knobs…}, …]`, saved only when a slot is filled. Uses the instrument rack's
  stable knob ids.

## Platforms

- Each slot costs what the same effect costs in an instrument rack. COMP is cheap (one envelope follower and a
  gain per sample).
- Handhelds: allowed, with the PERFORM PEAK meter as the guide. No device limit is forced; a song made on a PC with
  16 heavy slots may crackle on a Miyoo, as heavy synths already can.
- A slot whose input and tail are silent sleeps, as in the instrument rack.

## Real time

- Racks are made when the song loads or a slot type changes on the UI thread and handed over through the existing
  seqlock-style swap the instrument chain uses; the audio thread never allocates.
- The sidechain reads the source track's pre-fader buffer from the same block. Tracks are mixed in order; to keep
  this order-free, the mix first renders every track's pre-fader buffer, then runs track racks, then faders and
  sends. One extra stereo buffer per track (made at start).
- Bypass is bit-exact.

## Owns / doesn't own

- Owns: the track rack, COMP and its sidechain, DUCK styles, `TK1`-`TK4`.
- Doesn't own: the 10 effects themselves (`instrument-effects.md`), MODs (a track rack knob is not a MOD target:
  MODs are per note), automation recording (`automation-recording.md` records `TK` commands later).

## Tests

- Every existing golden unchanged (no slot filled).
- Bypass on: output bit-identical to the slot empty.
- Sidechain: a kick on T1, a held bass on T2 with COMP SOURCE T1: the bass dips at each kick by the set ratio.
- Render order: same output whichever track is the source.

## Help

- SELECT help for the slot cells, each COMP row, DUCK and the TRACK RACK layer (`help_text.h`); the 10 effects'
  help is shared with the instrument rack (`studio_help.cpp` entries reused).
- `TK1`-`TK4` FX helper lines; manual: a "Track rack" section in MIXER.

## Choices made while building *(default)*

- The slots and the TRACK RACK layer are in the six new looks only. In the earlier look the racks sound but have no
  cells.
- A sidechain source is heard after its instruments' racks, and before its own track rack, fader and mute: a muted or
  turned-down kick still ducks, and two tracks can duck each other.
- `TK` values stay until the next `TK` or Stop, and `SLE` glides them. The row `TK1 moves` picks the knob; SOURCE can't
  be picked.
- DUCK is a row of its own, not an entry inside SOURCE. It keeps the slot's `TK` knob.
- COMP's rows follow the instrument rack's order: effect, on/off, MIX, THRESH, then the rest.
- In the layer Left/Right goes to the other slot, and A on the effect or its on/off row switches the slot.
- R+B on a slot is a plain on/off, not held like the mute. R+A on a slot does nothing.
- On MIXER, Down goes fader, slot 1, slot 2, master cells.
- The mixer slots show three letters (CMP, DST, CPR), so they fit the narrow strips of every look.
- While DUCK is open its small box replaces the rack box; B goes back to the rack.
- `TK1`-`TK4` are their own group, TRACK RACK, in the FX list.
- The gain-reduction bar's full length is 24 dB.
- A track used only as a SOURCE goes through the per-track buffer too, so its reverb and delay sends follow the
  newest note's send level. Tracks with no rack and no listener keep the old path, bit for bit.

## Out of scope

- Group buses, more than 2 slots, multi-source sidechain masks, MODs on the track rack, a rack on the returns or
  the master (the Studio master rack exists).
