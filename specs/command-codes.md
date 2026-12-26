# Phrase command codes: one registry

Written 2026-12-20 with the specs for the roadmap's open items. Every spec that adds a phrase (or table) command
takes its code from this table, so specs built in parallel never pick the same number. A build that takes a code
marks it **Used** here in the same branch.

## Why a registry

- A command is saved in a song as its number (`fx1Type` … in `.twx`), not its name. Two features with one number
  break each other's songs for good.
- **New codes start at `0x80`.** Codes already assigned below that stay. `0x41`, `0x42`, `0x44`-`0x5F` and `0x6F`-`0x7F` are free:
  nothing is held for another app.

## A conflict, fixed

The chord editor first gave `CH2`, `CH3`, `CH4` the codes `0x41`-`0x43`, and `0x43` is **LEG** on `main`. They moved to
`0x80`-`0x82` before the merge (2026-12-23). `ptchord-editor-check` keeps LEG and CH4 apart in one song.

## The table

| Code | Name | What | Spec | State |
|---|---|---|---|---|
| `0x00`-`0x40` | | The commands that predate this registry | `songcore/effects.h` | Used |
| `0x41`, `0x42` | | Free | | |
| `0x43` | LEG | Legato | `pockettracker-imports.md` | Used |
| `0x44`-`0x5F` | | Free | | |
| `0x60`-`0x6E` | GPO … GCL | The granular commands | `native/studio/granular_step.h` | Used |
| `0x6F`-`0x7F` | | Free | | |
| `0x80`-`0x82` | CH2, CH3, CH4 | Chord banks 2-4 | `chord-editor.md` | Used |
| `0x83` | TPO | Song tempo from this step | `tempo-command.md` | Used |
| `0x84` | NNA | New Note Action for this note and the tails | `new-note-action.md` | **Used** |
| `0x85`-`0x88` | RK1-RK4 | Instrument rack slot 1-4, its main knob, absolute | `instrument-effects.md` "Movement" | **Used** |
| `0x89`-`0x8B` | MCA, MCB, MCC | A synth's macro A, B, C, absolute | `synth-control-commands.md` | **Used** |
| `0x8C` | SLE | Smoothing for the next synth or rack command | `synth-control-commands.md` | **Used** |
| `0x8D`-`0x8F` | | Spare for the synth commands | `synth-control-commands.md` | Reserved |
| `0x90`-`0x9F` | P01-P16 | A synth's knob 1-16, absolute | `synth-control-commands.md` | **Used** |
| `0xA0` | VSL | Volume slide, the first of the general commands from ChooChooTracker | `new-phrase-commands.md` | Used |
| `0xA1`-`0xA8` | RNN RNS EUC REP RTO SPD GGR SNG | Those general commands, in that order | `new-phrase-commands.md` | Used |
| `0xA9`-`0xAB` | | Free (TBX, TXH, TPN dropped) | | |
| `0xAC`-`0xB3` | EAT EDC ESU ERL MRT MKL SEN SLP | The rest of those general commands | `new-phrase-commands.md` | Used |
| `0xB4`-`0xB7` | | Spare for `new-phrase-commands.md` | | Reserved |
| `0xB8`-`0xBF` | M1A-M8A | MOD 1-8 amount, signed offset (5-8 do nothing until there are eight MODs) | `new-phrase-commands.md` | Used |
| `0xC0`-`0xC3` | FIL, PRE, NXT, 1ST | Conditions: fill, previous, neighbour, first pass | `conditions-and-shapes.md` | Used |
| `0xC4`-`0xC7` | TK1-TK4 | Track rack slot 1-2: chosen knob (TK1, TK2) and MIX (TK3, TK4) | `track-inserts.md` | Reserved |
| `0xC8`-`0xCD` | L1V, L2V, L3V, L1T, L2T, L3T | Layer 1-3 level and transpose | `layer-instrument.md` | Reserved |
| `0xCE`-`0xFF` | | Free | | |

**Note 1 (resolved 2026-12-23):** the instrument rack's commands are `RK1`-`RK4`; `FX1`-`FX5` are the PHRASE command
columns' names (FX4-FX5 in 16-track songs).

## Rules for a new command

- **Name:** three characters, capitals and digits, never one that already exists (`effects.h` name table) or is
  reserved here.
- **Value:** one byte, `00`-`FF`. Signed values use `80` as zero, as FIN and PIT do; split values use `xy` nibbles,
  as CHA and CRU do.
- **Help:** every command ships with its SELECT entry (`help_text.h`), its FX helper line (`fx_helper.h`) and its
  manual row, in the same branch.
- **Tables:** a command works in a TABLE row too unless its spec says why not.
