# Heavy synths: less CPU, same sound (ROADMAP Optimisation 13-16)

Agreed with the owner on 2026-12-06 (grill, three questions, all answered "yes").

## Goal

Cut the CPU of the heavy synths without losing anything: quality, sound, or the ability to modulate what the
hardware lets you modulate. Measured on three emulated devices (full PC, RG505 PERFORMANCE, Miyoo Mini) with
`synthlab --bench`; real devices later.

## Decisions

1. **Granular clouds may differ slightly if needed.** In the end they did not: the rebuild mixes shared shapes
   whose values are the very floats the old code computed, noise roll included, so clouds are bit for bit as
   before, still and moving (`--dump-synths`, `--dump-moving`).
2. **Modulation follows the hardware.** For a synth with a real hardware version, only what the module lets you
   modulate from outside (its CV inputs) is offered as a MOD target: Plaits harmonics, timbre, morph, FM; Braids
   timbre, color, FM; Rings and Elements their CV'd knobs. Menu settings (Braids ATT/DEC, a Rings model, a DX patch)
   are never MOD targets. For our own synths with no hardware: only what moves smoothly without clicks or heavy
   CPU. This governs the future synth MOD destinations (ROADMAP "Full power from the synths we already run").
3. **Muted tracks stop their synth voices.** Unmuting mid-note brings sound back at the track's next note, as on a
   hardware tracker. A muted track's sends are fed after the mute, so nothing else hears the voice either.

## What was built

- **13, clouds without table rebuilds:** `GrainShapes` (sine, its 3rd and 7th harmonics, the texture), built once at
  program start and shared read-only; a rebuild is now a few multiply-adds a point instead of three sines and a
  triangle. Clouds with moving macros: 20-40 % less CPU (`specs/bench/`).
- **14, grain window table: dropped.** The window is already a cheap parabola (`sine()` in `synth_extra.h`); a table
  needs the same floor plus two reads and a blend, so it saves nothing and would not be bit-identical.
- **15, stop what nobody hears** (`engine-mix.cpp`, synth voices only): a VOL envelope at full AMT has ended with no
  LFO before it in slot order (the level is 0 for good), or the voice's track is muted through the whole block.
  Struck synths already stopped after 1.5 s of silence. A Lab check holds a note with an AHD at full AMT (voice
  freed) and at half AMT (keeps playing).
- **16, measuring moving macros:** `synthlab --bench <file>` logs every synth's CPU still and moving, and the load
  and voices that fit on each emulated device. Baseline `specs/bench/cpu-baseline-2026-12-06.txt`, after
  `specs/bench/cpu-after-13-15-2026-12-06.txt`. The Lab's synth list keeps its "still" figure; the bench is the
  tool for moving costs.
- **Every synth, not only the heavy ones:** the shared per-sample wrapper does less (inline finite test, rate and
  note worked out only when they change, Braids' decimation unrolled), and our own synths cache per block what
  only changes per block (SID, DCO POLY, ACID BOX, REESE, the spectral synths, FORMANT CHOIR, the S synths, the
  gravity scenes). Sound is bit-identical (`synthlab --dump-synths` / `--dump-moving` against the old build).
  Plaits now starts from zeroed memory, which also made P FM the same on every run.
- **Result:** the bench run lasts about 1.5 s, so one run is noisy. Fair figures run both builds alternately ten
  times and keep each model's fastest run: `cpu-before-best-of-10-2026-12-06.txt` (commit 7b3332c3) and
  `cpu-after-best-of-10-2026-12-06.txt`. Total -7 %, our own synths -13 to -36 %, Braids -9 %, Plaits -4 %,
  Rings/Elements -3 %; Miyoo Mini voices 599 -> 650 (counting at most 8 per synth).
- **What is left is vendor code:** Rings, Elements and Plaits spend 70-95 % of their time inside the Mutable
  Instruments DSP, which we keep untouched.

## Device emulation

The Lab's device limiter times the work on the PC and multiplies by each device's estimated slowness (RG505
PERFORMANCE x6, Miyoo Mini x70, from published specs). So a saving is the same percentage on every device; what
changes is how many voices fit. Real-device runs come later.

## Out of scope

The synth MOD destinations themselves (roadmap only), Elements/Rings model-change rates (not MOD targets, decision 2).

## Help

No user-facing control changed. The manual's mute description gains one line when the app's help is next touched:
a muted track's synth notes stop and return with its next note.
