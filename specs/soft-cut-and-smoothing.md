# Soft cut on late blocks, smooth XY pad and macro moves

Written 2026-12-20 from the roadmap items Optimisation 7 "Soft cut instead of a click" and 8 "Smooth XY pad and
macro moves" (agreed 2026-11-22). Decisions made here by the spec writer, open to the user's review.

## Goal

Two sounds of overload and editing become gentle: a late audio block sounds like a short dip instead of a click,
and moving the XY pad or a macro glides instead of stepping (the zipper crackle measured on the RG505, which was
values jumping, not CPU).

## 1. Soft cut on a late block

- **When:** a block ran late (`BlockTiming::lateBlocks` rose). *(default, corrected 2026-12-25)* No backend has a
  dropout count of its own: `lateBlocks` is measured inside `processLiveBlock` (block time over block length), and
  every backend (Oboe, SDL, ALSA, WinMM, ASIO) calls that one function. So the engine detects it and no backend
  work is needed. `AudioEngine::noteLateBlock()` exists for a backend that learns of a dropout some other way.
- **What:** the next block fades in over 64 samples (about 1.3 ms at 48 kHz) from silence instead of jumping
  straight to full level. The block before cannot be faded (it was never played), so the fade-in is the whole cure.
- Applied to the output only, after the limiter, so no effect state changes. Renders never have late blocks, so
  renders and exports are unchanged bit for bit.
- Live only, in `processLiveBlock` (renders go through `renderOffline`, never there), so every platform has it.

## 2. Smooth XY pad and macro moves

- Today `studio_synth_xy_move` (`ui/studio_synth.cpp`) steps macro A/B by 4 per press and publishes at once; the
  synth jumps to the new value on the next block. The macros ride in the instrument's custom code, the knobs in the
  48 parameter slots; both arrive in `Synth::update(code, params)` once per mixed piece, from one seqlock row.
- **Change:** each synth macro and knob set live from the UI (Studio pages, XY pad, MIDI knobs, the live stick
  later) glides to its new value over 10 ms, per block, inside the voice. Values from the song (phrase commands,
  MODs) already have their own smoothing or are meant to step; they are not touched.
- **Where:** in `studio::Synth` (`studio/synth.cpp`), for all models at once. *(default, corrected)* The UI marks the
  published row `glide` (`update_studio_synth(..., glide)`, set by the XY pad, XY touch and the knob/macro steps in
  `studio_synth.cpp`); `Synth::update(code, params, glide)` then ramps the changed slots and macros linearly over
  10 ms (stepped once per native block, so no larger step than the ramp allows), only while a glide is running.
  A voice's first update after `start()` never glides; a song, preset or MOD publish clears the flag.
- **Only plain knobs glide:** a slot glides when its control is CONTINUOUS (`synth_control_kind`) and a macro when
  the engine does not quantise it (`synth_macro_choices` is 0). Lists, switches, notched dials, FM bank/voice and
  other discrete controls jump, even on a live move.
- **Sound:** a song played back without touching anything is bit-identical (no glide runs). Live moves sound
  smoother.
- Controls that rebuild something when they move (a Rings or Elements model, a DX voice) are not glided: they jump,
  as `heavy-synth-cpu.md` decision 2 keeps them out of modulation.

## Controls and screens

None new.

## File format and version

None.

## Platforms

Shared engine code. The soft cut needs each backend to report its dropouts; a backend that can't gets no soft cut
and behaves as today.

## Real time

- Soft cut: one counter compare per block and a 64-sample ramp when it fires.
- Glide: a per-block step per moving macro. No allocation; the target arrives through the existing synth-settings
  publish path (seqlock).

## Owns / doesn't own

- Owns: the late-block fade and the live glide of synth macros and knobs.
- Doesn't own: SLE, the phrase command that sets smoothing for song commands (`synth-control-commands.md`); the
  stick input (`controllers.md`).

## Help

- Studio help for the XY pad: no change in what it does; no entry needed.
- Manual: one line in the CPU section that an overloaded device now dips instead of clicking.

## Tests

- Golden song checks and output hashes unchanged (no live moves in a render).
- A host check feeds a fake dropout and checks the 64-sample fade-in.
- *(default)* No Lab check: `tests/studio/soft_cut.cpp` (`ptsoft-cut-check`) moves a macro and a knob of P VIRTUAL
  ANALOG live and checks the played value reaches the target exactly, in steps within the ramp, in about 10 ms,
  idle when still, jumping without the live flag, and that a list control jumps beside a gliding knob.

## Out of scope

- Hiding dropouts entirely (only faster devices or SAFE mode do that).
- Gliding song commands or MODs.
