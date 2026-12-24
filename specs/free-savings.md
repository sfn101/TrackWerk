# Free savings, same sound

Written 2026-12-20 from the roadmap items Optimisation 2 "Free savings, same sound" (agreed 2026-11-25) and
3 "Stop silent synth voices" (agreed 2026-11-22). Decisions made here by the spec writer, open to the user's
review.

## Goal

Small engine changes whose output is bit-identical, so every song sounds exactly the same and costs less CPU.
None touches volume, envelopes, modulation, tables or the song format.

## Already built (not in this spec)

- **Synth fixed values once per block:** done 2026-12-06 in `heavy-synth-cpu.md` ("the shared per-sample wrapper
  does less: rate and note worked out only when they change"; our own synths cache per-block values).
- **Struck synths stop after 1.5 s of silence** (`synth.decayed()`), and **held synths whose VOL envelope ended,
  and muted tracks** (`heavy-synth-cpu.md` item 15).

## What is left

1. **Punch idle skip** (`studio/punch.cpp`): while no pad is held, copy the audio into Punch's history a block at
   a time (two `memcpy`s at the wrap) instead of sample by sample. Keep today's guard that turns NaN into silence:
   the block is checked once and a block holding a NaN is written as zeros, exactly as today per sample.
   *(default)* A block holding a NaN or an infinity takes the old loop: today only the bad sample is silenced, not the block.
2. **SoundFont chain skip** (`engine-mix.cpp`, `faderThenChain`): when the instrument's filter, drive and (later)
   rack are all off, skip the `processStereo` loop, as the sampler voices already do. The fader ramp still runs.
3. **No multiply by 1.0** (`mixTrackBuffer`): when `gateStart == gateEnd == 1` and no stop fade moves, skip the
   gate loop. `x * 1.0f == x` for every float, NaN included, so this is exact.
4. **Sleeping returns:** while the reverb and the delay both report asleep (tail below their existing silence
   test), skip the return loop that adds their outputs to the master. Adding zeros changes nothing.
5. **Stop silent held synths** (item 3): a held synth voice whose own sound, before volume, stays below −80 dB for
   1.5 s is released, as struck models already are. Two guards: the silence counts only after the note has been
   heard once (above −80 dB), so a slow swell is never cut before it rises; and P SPEECH is left out (it pauses
   and talks again). Gaps it closes (measured 2026-11-25): FROGGY (16 of 16 presets) and the DX7 voices that
   replaced FM SYSEX (`fm-sysex-retire.md`; re-measure them, the 9-of-16 figure was FM SYSEX).
   *(default)* A change of pitch or of a control on a held note starts the wait for sound over, so a slide, a sweep
   or a live knob on a silent note is never cut before it is heard. Once a silent voice has stopped, a later
   control change does not bring it back; the next note does.

Item 5 is the only one that is not bit-identical by construction: a note that stays below −80 dB for 1.5 s and
then rises again would be lost. The first guard covers swells; the check below proves the rest on all presets.

## Controls and screens

None. Nothing to set.

## File format and version

None.

## Platforms

Shared engine code, every platform. Savings matter most on the RG505 at low power and the Miyoo Mini.

## Real time

All changes are inside the audio callback and only remove work. No allocation, no locks. The −80 dB test reads
the level the voice already computes for its meters, or one `max(abs)` per block.

## Owns / doesn't own

- Owns: the five changes above.
- Doesn't own: measuring them (`engine-profiler.md`), the voice cap on tails (`new-note-action.md`), muted-track
  stops (done).

## Help

No help change: nothing visible. The manual's CPU section (from `engine-profiler.md`) gains one line: a held
synth that has gone silent for 1.5 s stops using CPU.

## Tests

- **Bit for bit:** the existing golden song checks and an output-hash test over the factory songs, the demo songs
  and the stress song (`engine-profiler.md`) give the same hashes before and after items 1-4.
- **Item 5:** `synthlab --dump-synths` over every preset with a 10 s held note: identical audio up to the stop,
  silence after; a list of presets that stopped is written to `specs/bench/` for review. A slow-attack check (FM
  swell, attack 3 s) must not stop.
- Each change measured with `engine-profiler.md`, best of 5 runs, before and after.
- Items 2-4, measured 2026-12-24 (MSVC, `ptrender-hash` songs, each audio block's minimum over repeated runs,
  interleaved A B): demo songs 1-5 % faster, SoundFont cases 6-23 % faster, hashes equal. Whole-run timings vary
  5-7 % between identical exes here, so an earlier "3-6 % slower" reading was noise.

## Out of scope

- Anything that changes the sound, however slightly.
- Sleeping the master rack on silence (dropped 2026-11-25: Clouds would not render bit-identically).
- Ending a voice when its volume envelope reaches zero beyond item 15 (dropped 2026-11-25).
