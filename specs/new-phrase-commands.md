# New phrase commands (from ChooChooTracker)

Written 2026-12-20 from the roadmap item "Phrase commands from ChooChooTracker" (agreed 2026-11-19). Decisions made
here by the spec writer, open to the user's review.

## Goal

Add the general-purpose commands other trackers have and we lack, so slides, random notes, Euclidean rolls,
per-track speed and per-note envelopes can be written in a phrase or a table. ChooChooTracker (MIT, read
2026-11-19) is the idea source; its help text (`tracker/src/screens/help.cpp`) is a wording reference. Commands
tied to a synth, a chip, inserts or layers are not here (see "Owns / doesn't own").

## Checked against what we have

Every name was checked against our 54 commands (`effects.h` names), LEG (`0x43`) and
the names reserved in `specs/command-codes.md`. No clash.

| Their idea | Decision | Why |
|---|---|---|
| NOF (release after N ticks) | **Not added** | The OFF note already releases (`Note::OFF()`, it plays the release), and `LAT xx` on the same row delays it by ticks. The build checks LAT delays an OFF row; if it doesn't, that is fixed instead |
| SSP sample speed 0-500 % | **Not added** | On a sampler speed is pitch. `PIT` (exact semitones) and `FIN` cover it; exact half and double speed are `PIT F4` / `PIT 0C` |
| ESH envelope shape | **Not added** | Our envelopes have no shape setting to move |
| SLP playback mode | **Added, loop modes only** | Direction stays `BCK` (songs use it); SLP picks one-shot, loop, ping-pong |
| PRO, RET, DEL, SST/STA, SCL, CRD, BEG/END, RSN/DSN, MC1-4, MOD | Not added | Already ours: PRB, RPT, LAT, OFF note, SCA/SCG, CHD, AUS/AUF, REV/DEL, CCA-CCD, NTH |

## The commands

Codes are final (`specs/command-codes.md` range `0xA0`-`0xBF`). Signed values use `80` as zero.

| Code | Name | Value | What it does |
|---|---|---|---|
| `0xA0` | VSL | signed, `80` = stop | **Volume slide.** Changes the note's volume by the amount every tick until a new note, `VSL 80` or a `VOL`. `81`-`FF` up, `00`-`7F` down. Stops at 0 and at full |
| `0xA1` | RNN | `xy` | **Random note.** Plays a random note within `y` semitones of the row's note (0-F), `x` = mode: 0 any semitone, 1 only notes of the track's scale, 2 octaves only. Drawn once per pass with PRB's seeded hash, so a render repeats |
| `0xA2` | RNS | `xy` | **Random slice.** In a slice instrument, plays a random slice from `x` to `y` (hex slice numbers 0-F). Overrides `SLI` on that row |
| `0xA3` | EUC | `xy` | **Euclidean roll.** `x` hits spread evenly over `y`+1 rows (Bjorklund), starting on this row and looping, until a new note, OFF, `KIL` or `EUC 00` |
| `0xA4` | REP | signed step | **Repeat the previous command.** On every following row of this column with no command, the command to the left (same as RNL's "left") repeats with its value changed by the step. Stops at the phrase end or the next command in the column |
| `0xA5` | RTO | `00`-`FF` | **Repeat limit.** The value REP stops at (it holds there). Without RTO it stops at `00` / `FF` |
| `0xA6` | SPD | `01` ÷2, `02` ×1, `04` ×2 | **Track speed.** This track runs its phrase at half, normal or double speed, kept until the next SPD or the song stops. Other values are read as the nearest |
| `0xA7` | GGR | groove `00`-`1F` | **Every track's groove.** As `GRV` but for all tracks (8 or 16) at once |
| `0xA8` | SNG | signed rows | **Song hop.** At the end of this phrase, the song jumps the given number of rows (`81` = next row + 1). Out of range rows are clamped to the song |
| `0xA9` | | | TBX (second table): Dropped 2026-12-23 |
| `0xAA` | | | TXH (second table hop): Dropped 2026-12-23 |
| `0xAB` | | | TPN (track pan): Dropped 2026-12-23 |
| `0xAC` | EAT | `00`-`FF` | **Attack** of the instrument's volume envelope, for this note |
| `0xAD` | EDC | `00`-`FF` | **Decay**, for this note |
| `0xAE` | ESU | `00`-`FF` | **Sustain**, for this note |
| `0xAF` | ERL | `00`-`FF` | **Release**, for this note |
| `0xB0` | MRT | MOD mask `xy` | **Restart MODs.** Restarts the chosen MODs (bits 1-8) from their start, without a new note |
| `0xB1` | MKL | MOD mask `xy` | **Stop MODs.** Holds the chosen MODs at zero until the next note |
| `0xB2` | SEN | `00`-`FF` | **Sample end** for this note (as the instrument's END, in the same 0-255 fraction) |
| `0xB3` | SLP | `00`-`03` | **Loop mode** for this note: `00` the instrument's, `01` one-shot, `02` loop, `03` ping-pong |
| `0xB4`-`0xB7` | | | Spare for this spec |
| `0xB8`-`0xBF` | M1A-M8A | signed | **MOD 1-8 amount.** Adds the signed offset to that MOD's AMT for this note (clamped) |

**Envelope commands (EAT-ERL)** act on the one volume envelope per instrument (`specs/synth-envelopes-and-mods.md`:
the VOL MOD). An instrument without one gets a temporary ADSR for this note, starting from the instrument's
defaults, so the command always does something audible.

**M1A-M8A** need the eight MODs (`synth-envelopes-and-mods.md`). Until they are built, M5A-M8A do nothing and the
FX helper says `MOD 5-8: NOT YET`.

## Details settled in the build *(default, 2026-12-24)*

- **RNN:** modes 3-F read as 0. In mode 2 `y` counts octaves. Mode 1 with no scale note in reach keeps the note.
  RNN and RNS act before CHA and RND.
- **RNS:** `x` and `y` work either way round.
- **EUC:** `x` over the row count means every row. While RPT or ARP runs the hits are silent and still counted. It
  doesn't start on a row whose note CHA held back.
- **REP:** nothing to the left (FX1) = does nothing. AUS, AUF, NTH, PRB, REP and RTO are not repeated. RTO is read from
  any column of REP's row; at the limit the command keeps repeating, held. A row NTH or PRB holds back still moves the
  value. The ceiling is the command's own (GRV `7F`).
- **SPD:** `00`-`01` half, `02`-`03` normal, `04` and up double.
- **GGR:** a GRV on the same row wins on its track.
- **SNG:** SONG playback and exports only. The jump lands when its phrase ends; other tracks' longer phrases are cut
  there, and a track with nothing on the new row falls silent. A blank row goes on to the next written one. The earliest
  of several jumps wins. An export ends at a jump back or out of its rows, unless the row has NTH or PRB (then up to 64
  jumps back are followed).
- **In a table** the commands `0xA1`-`0xA8` do nothing: a table runs in the engine, behind the rows already timed.
- **MIDI export** leaves all 25 out: it writes the rows as they stand.
- **VSL:** the amount is out of 255 per tick, on the volume the `VOL` command sets. The first move is one tick after the
  row starts. OFF doesn't stop it. In a table it moves the table's own volume.
- **EAT-ERL:** in ticks, as the MODS screen. AHD and DRUM MODs have no sustain or release: ESU and ERL do nothing there.
  The temporary ADSR takes the first free MOD at AMT `FF`, ATK, DEC and REL `00`, SUS `80`; with all four MODs in use
  nothing happens. Mid-note it starts at full level, so the sound doesn't jump.
- **MRT, MKL:** MOD 1 is bit 1 (`01`), MOD 4 is `08`; bits 5-8 do nothing yet. MRT also frees a MOD that MKL holds, and
  leaves an envelope alone once it is releasing. MKL on a volume envelope at AMT `FF` silences the note.
- **SEN, SLP:** samples only; nothing on a synth, a SoundFont or a granular instrument. SLP above `03` does nothing.
- **M1A-M4A:** the offset is out of 255, always from the instrument's AMT, so two in a row don't add up.
- **All of these** last until the track's next note, and RPT, ARP and EUC hits take them along. They can't be faded with
  AUS / AUF.
- **The FX list** has one new heading for them, NOTE + MODS. The helper shows a value in words when the cursor is on the
  cell's own command.

- **SELECT help** keeps its one entry for every FX cell, as for the older commands; it points at the command list, whose
  description and value words are each command's own help.

## Controls

None new. Every command is picked from PHRASE's and TABLE's command list (A+UP/DOWN on an FX type), edited with
A+arrows like the others. The list groups them under its existing headings (volume, pitch, sequence, table, mods).

## Screens

PHRASE and TABLE only. The FX helper overlay (`fx_helper.h`) shows each value in words (for example `VSL 84:
+4 PER TICK`, `EUC 37: 3 HITS IN 8 ROWS`, `SPD 04: DOUBLE SPEED`).

## File format and version

- Codes `0xA0`-`0xBF`, in songs and in `.pti` table rows.

## Platforms

Shared `songcore` code, every platform the same. Cost: a few integer operations per step. No handheld concern.

## Real time

All read in the sequencer (`scheduler.cpp`) on the audio thread from the song copy it already owns: no allocation,
no locks, no I/O. Random draws use the existing seeded hash (`prb_salt`), never `rand()`, so renders and exports are
the same every time. SPD and SNG are track and song state held in the sequencer, reset on stop.

## Owns / doesn't own

- Owns: the commands above and the "not added" decisions.
- `tempo-command.md` owns TPO. `synth-control-commands.md` owns MCA-MCC, SLE, P01-P16.
  `conditions-and-shapes.md` owns the conditions. `track-inserts.md` and `layer-instrument.md` own their
  commands. `instrument-effects.md` owns the rack commands.
- CLEAN DUPS never merges phrases with RNN, RNS or EUC until their randomness is checked (as with PRB).

## Help

- One SELECT entry per command in `help_text.h` (what it is, the value in words, an example), and an FX helper
  line each in `fx_helper.h`.
- Manual: the commands table in `source/docs/manual-en.md` gains rows for the 25 new commands, and a short "Not added, use this
  instead" box (NOF → OFF + LAT, SSP → PIT/FIN).

## Tests

- Host check per command: a phrase rendered with the command against a hand-computed expectation (note, volume,
  tick).
- RNN, RNS, EUC: two renders of the same song are bit-identical.
- SPD ×2 and ÷2: notes land on the right ticks, other tracks unchanged.
- Every existing golden stays identical.

## Out of scope

- Synth, chip, insert and layer commands (their own specs).
- Envelope shape, sample speed in percent, a separate note-release command.
- Per-track speeds other than ÷2, ×1, ×2.
