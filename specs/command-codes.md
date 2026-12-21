# Phrase command codes: one registry

Written 2026-12-20 with the specs for the roadmap's open items. Every spec that adds a phrase (or table) command
takes its code from this table, so specs built in parallel never pick the same number. A build that takes a code
marks it **Used** here in the same branch.

## Why a registry

- A command is saved in a song as its number (`fx1Type` … in `.ptp`), not its name. Two features with one number
  break each other's songs for good.
- Upstream TrackWerk's last code is `0x40` (PRB) (`origin/main`, checked 2026-12-20; its last commit is
  2026-11-23). Upstream adds codes one after another from there. PocketTracker uses `0x40` LEG, `0x41` TMB,
  `0x42` CLR.
- **So TrackWerk DX's new codes start at `0x80`.** The gap `0x44`-`0x7F` is left for upstream's next commands, so
  their songs keep loading here (CLAUDE.md: "song-file compatibility when it's free"). Before a build uses a code,
  `git fetch origin` and check `songcore/effects.h` on `origin/main` again, as CLAUDE.md asks.

## A conflict to fix first

Branch `chord-editor` gives `CH2`, `CH3`, `CH4` the codes `0x41`-`0x43`. On `main`, `0x43` is already **LEG**
(format 4, `specs/pockettracker-imports.md`), and `0x41`/`0x42` are PocketTracker's TMB and CLR, which our
PocketTracker import may take later. A song with LEG would play CH4 chords after the merge, and the other way round.
**Required before `chord-editor` merges (decided 2026-12-21; the code fix is its own task, done on that branch):** CH2, CH3, CH4 move to `0x80`, `0x81`, `0x82`. Songs saved by test
builds of that branch are converted once on load (a `0x41`-`0x43` command in a song that has no LEG and was saved
by a `chord-editor` test build); nothing released is affected. The same branch also saves its chords and CH2-CH4
as song **format 4**, which `main` already gives to LEG: at the merge it takes the next format number instead.

## The table

| Code | Name | What | Spec | State |
|---|---|---|---|---|
| `0x00`-`0x40` | | Upstream's and ours, shared | `songcore/effects.h` | Used |
| `0x41`, `0x42` | (TMB, CLR) | Kept free for PocketTracker's commands | `pockettracker-imports.md` | Reserved |
| `0x43` | LEG | Legato | `pockettracker-imports.md` | Used |
| `0x44`-`0x7F` | | Left for upstream | | Do not use |
| `0x80`-`0x82` | CH2, CH3, CH4 | Chord banks 2-4 | `chord-editor.md` | Moving here |
| `0x83` | TPO | Song tempo from this step | `tempo-command.md` | Reserved |
| `0x84` | NNA | New Note Action for this note and the tails | `new-note-action.md` | Reserved |
| `0x85`-`0x88` | RK1-RK4 | Instrument rack slot 1-4, its chosen knob | `instrument-effects.md` "Movement" | Reserved (see note 1) |
| `0x89`-`0x8B` | MCA, MCB, MCC | A synth's macro A, B, C, absolute | `synth-control-commands.md` | Reserved |
| `0x8C` | SLE | Smoothing for the next synth or rack command | `synth-control-commands.md` | Reserved |
| `0x8D`-`0x8F` | | Spare for the synth commands | `synth-control-commands.md` | Reserved |
| `0x90`-`0x9F` | P01-P16 | A synth's knob 1-16, absolute | `synth-control-commands.md` | Reserved |
| `0xA0`-`0xB3` | VSL RNN RNS EUC REP RTO SPD GGR SNG TBX TXH TPN EAT EDC ESU ERL MRT MKL SEN SLP | The general commands from ChooChooTracker, in that order | `new-phrase-commands.md` | Reserved |
| `0xB4`-`0xB7` | | Spare for `new-phrase-commands.md` | | Reserved |
| `0xB8`-`0xBF` | M1A-M8A | MOD 1-8 amount, signed offset | `new-phrase-commands.md` | Reserved |
| `0xC0`-`0xC3` | FIL, PRE, NXT, 1ST | Conditions: fill, previous, neighbour, first pass | `conditions-and-shapes.md` | Reserved |
| `0xC4`-`0xC7` | TK1-TK4 | Track rack slot 1-4, its chosen knob | `track-inserts.md` | Reserved |
| `0xC8`-`0xCD` | L1V, L2V, L3V, L1T, L2T, L3T | Layer 1-3 level and transpose | `layer-instrument.md` | Reserved |
| `0xCE`-`0xFF` | | Free | | |

**Note 1:** `instrument-effects.md` calls its four commands `FX1`-`FX4`. Those names are already the PHRASE
columns' names (FX1, FX2, FX3), so a help line like "FX2 on FX1" would confuse. This registry suggests `RK1`-`RK4`;
the owner of that spec decides when it moves into the app.

## Rules for a new command

- **Name:** three characters, capitals and digits, never one that already exists (`effects.h` name table) or is
  reserved here.
- **Value:** one byte, `00`-`FF`. Signed values use `80` as zero, as FIN and PIT do; split values use `xy` nibbles,
  as CHA and CRU do.
- **Song format:** a song that uses a new command saves with the next song format number (today's is 4), with
  `minReader` raised to it, because an older app would drop the command and the song would sound different
  (`project_io.h` rule). A song that doesn't use it keeps saving with the lowest format that holds it
  (`song_format()`). Specs built in parallel don't fix the number: whichever lands first takes 5, the next 6.
- **Help:** every command ships with its SELECT entry (`help_text.h`), its FX helper line (`fx_helper.h`) and its
  manual row, in the same branch.
- **Tables:** a command works in a TABLE row too unless its spec says why not.
- **Upstream songs:** a song from upstream TrackWerk never holds a code at or above `0x80`, so it always loads.
  A `.ptp` written by TrackWerk DX with such a code is not readable in full by upstream: upstream never took our
  newer-file check (kidbee85-beep/TrackWerk#10), so it may open the song and drop the command. Each spec says this
  cost in one line in its format section.
