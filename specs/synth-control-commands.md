# Synth control commands

Written 2026-12-20 from the roadmap items "Full power from the synths we already run" (agreed 2026-12-06) and the
"synth control commands" part of "Advanced Synth Studio" (agreed 2026-11-19). Decisions made here by the spec
writer, open to the user's review.

## Goal

The Mutable synths' sound lives in moving TIMBRE, MORPH and COLOR, but no command, table or MOD reaches a synth's
macros or knobs today. These commands let a phrase step, and so a table row, set them. A table then becomes a
per-note step sequencer for timbre and morph, the way the M8 does it with its Braids-based Macrosynth. MODs reach the
same controls (`specs/synth-envelopes-and-mods.md`, `mod-targets.md`); this spec is the command side.

## One generic set, not per-engine sets

ChooChooTracker has one set per engine (`BMD/BTM/BCL`, `PMD/PHA/PTM`…). We take **one set for every synth**: three
macro commands and sixteen knob commands. The command list shows each knob under **the loaded synth's own short
name**, so the player still reads "TIMBRE", not "P02". Why: one code per control works for every synth now and
later (the Lab candidates included), never runs out of codes, and keeps songs readable on any synth.

## The commands

| Code | Name | Value | What |
|---|---|---|---|
| `0x89` | MCA | `00`-`FF` | Macro A, absolute |
| `0x8A` | MCB | `00`-`FF` | Macro B |
| `0x8B` | MCC | `00`-`FF` | Macro C |
| `0x8C` | SLE | `00`-`FF` | Smoothing for the synth and rack commands on this row: `00` instant, else a glide over that many ticks |
| `0x8D`-`0x8F` | | | Spare |
| `0x90`-`0x9F` | P01-P16 | `00`-`FF` | The synth's knob 1-16 (its params, then its hidden knobs, in the order of its control list in `studio/synth_controls.h`) |

- **Absolute values,** the same 00-FF the Studio knob shows, so a value typed in a phrase sounds like the knob set
  there. A list control (a model, a waveform) takes the value as an index into its list, clamped.
- **Kept until changed:** the value stays for the following notes on that track, as `CUT` does, until another
  command, a new instrument on the track, or stop. On stop every synth goes back to its instrument's own values.
- **Per track, not per instrument:** two tracks playing the same synth instrument can hold different timbres, as the
  M8 allows. The value is the track's override; the instrument (and its `.pti`) is never changed.
- **SLE** applies to the MCA-MCC, P01-P16 and rack (`RK1`-`RK4`) commands on its own row and later rows of the same
  track, until another SLE. Default `00`. Glides are per sample block (64 samples), never stepped per tick, so no
  zipper.
- **On a non-synth instrument** (sampler, SoundFont, MIDI) the commands do nothing; the FX helper says
  `NOT A SYNTH`.

## Controls that can't move fast

Some controls rebuild something when they change: a Rings or Elements model, a FM SYSEX voice, a DX7 patch, a
granular cloud's source (today free, `heavy-synth-cpu.md`), a ROM engine's patch. Their control list marks them
**slow** (a flag in `synth_controls.h`, set by the synth). A slow control:
- takes a command at most once per step (a table at a fast tick rate repeats the same value),
- ignores SLE (it jumps),
- is offered as a MOD destination only if `heavy-synth-cpu.md`'s rule allows it.
The FX helper marks it: `P05 MODEL (STEP ONLY)`.

## Controls

None new. On PHRASE and TABLE, A+UP/DOWN on an FX type opens the command list; when the track's instrument (the row's
or the last one played) is a synth, a **SYNTH** group lists MCA-MCC and every knob that synth has, under its own
names (`MCA TIMBRE`, `P02 HARMONICS`). Knobs the synth doesn't have are not listed. In a table, the list uses the
instrument of the cursor's last audition, else shows `P01`-`P16`.

## Screens

- PHRASE and TABLE show the 3-letter code (`P02`), since columns are 3 characters wide. The FX helper line shows the
  synth's name for it and the value in the knob's own units where the synth gives one (`P02 HARMONICS 60%`).
- The Studio's knobs show the track's override while it plays (a small dot beside a knob that a command moved),
  and return to the instrument's value on stop.

## File format and version

- Codes `0x89`-`0x9F` (`specs/command-codes.md`). A song using them saves with the next song format number,
  `minReader` raised. `.pti` tables raise the instrument format the same way.
- Knob numbers are the order of each synth's control list. That order becomes **fixed per synth** once this ships:
  a synth may only add controls at the end. `synth-guidelines.md` §6 gets this rule when built.
- Upstream cost: upstream has none of these synth knobs; it may open the song and drop the commands.

## Platforms

Shared code. Cost: one write per command per step, one multiply-add per glide per block. Measured with
`synthlab --bench` "macros moving" (heavy-synth-cpu.md): Plaits, Braids and the FM engines cost nothing extra.
Handhelds: no change unless a song glides slow controls, which they refuse.

## Real time

The sequencer reads the command on the audio thread and writes the track's override in the voice's parameter
block. Glide state is a fixed array per track (16 + 3 + 4 values). No allocation, no locks, no I/O. The Studio reads
overrides through the existing voice publication (`SeqPublisher`), only while it is open.

## Owns / doesn't own

- Owns: MCA, MCB, MCC, SLE, P01-P16, the slow-control flag, the fixed knob order.
- `mod-targets.md` / `synth-envelopes-and-mods.md` own MOD routes to the same controls. When both a command and a MOD
  act on a control, the command sets the base and the MOD moves around it.
- `automation-recording.md` records knob moves as these commands.
- `studio-redesign.md` (ADVANCED page) shows the knob numbers next to their names.

## Help

- SELECT entries for MCA, MCB, MCC, SLE and one for P01-P16 together in `help_text.h`; FX helper lines in
  `fx_helper.h` that read the synth's names.
- `studio_help.cpp`: the ADVANCED page help says each knob's command (`P02`).
- Manual: a "Moving a synth from a phrase" section with a table-as-step-sequencer example (TIMBRE stepping on a
  4-row table at tick rate 2).

## Tests

- Host check: MCA on a Plaits instrument equals setting macro A in the Studio (bit-identical render).
- SLE 08: the value reaches its target after 8 ticks, no step larger than one block's share.
- Slow controls: a table at tick 1 writing P05 changes it once per step.
- A non-synth instrument ignores the commands; old song goldens unchanged.

## Out of scope

- Per-engine command names (ChooChooTracker style).
- Relative (+/-) synth commands; REP from `new-phrase-commands.md` ramps them instead.
- Changing a synth's model from a phrase on handhelds faster than once a step.
