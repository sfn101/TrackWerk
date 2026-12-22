# Soft cut on late blocks, smooth XY pad and macro moves

Written 2026-12-20 from the roadmap items Optimisation 7 "Soft cut instead of a click" and 8 "Smooth XY pad and
macro moves" (agreed 2026-11-22). Decisions made here by the spec writer, open to the user's review.

## Goal

Two sounds of overload and editing become gentle: a late audio block sounds like a short dip instead of a click,
and moving the XY pad or a macro glides instead of stepping (the zipper crackle measured on the RG505, which was
values jumping, not CPU).

## 1. Soft cut on a late block

- **When:** the backend reports a dropout (the device played silence because the block came late:
  `BlockTiming::lateBlocks` rose).
- **What:** the next block fades in over 64 samples (about 1.3 ms at 48 kHz) from silence instead of jumping
  straight to full level. The block before cannot be faded (it was never played), so the fade-in is the whole cure.
- Applied to the output only, after the limiter, so no effect state changes. Renders never have late blocks, so
  renders and exports are unchanged bit for bit.
- Live only, every platform where the backend can tell (Oboe: `getXRunCount`; SDL and ALSA: the existing
  overrun count; WinMM/ASIO: the callback's own late check).

## 2. Smooth XY pad and macro moves

- Today `studio_synth_xy_move` (`ui/studio_synth.cpp`) steps macro A/B by 4 per press and publishes at once; the
  synth jumps to the new value on the next block.
- **Change:** each synth macro and knob set live from the UI (Studio pages, XY pad, MIDI knobs, the live stick
  later) glides to its new value over 10 ms, per block, inside the voice. Values from the song (phrase commands,
  MODs) already have their own smoothing or are meant to step; they are not touched.
- **Where:** one small glide per macro in the shared synth wrapper (`studio/synth.cpp`), linear across the block,
  only while a glide is running (a flag), so a still knob costs nothing.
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
- Upstream: the zipper fix also applies to upstream's code (their XY pad). CLAUDE.md: nothing is sent upstream
  unless the user asks.

## Help

- Studio help for the XY pad: no change in what it does; no entry needed.
- Manual: one line in the CPU section that an overloaded device now dips instead of clicking.

## Tests

- Golden song checks and output hashes unchanged (no live moves in a render).
- A host check feeds a fake dropout and checks the 64-sample fade-in.
- A Lab check moves macro A by 4 every block on P VIRTUAL ANALOG: the largest step between consecutive samples
  falls below today's.

## Out of scope

- Hiding dropouts entirely (only faster devices or SAFE mode do that).
- Gliding song commands or MODs.
