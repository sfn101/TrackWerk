# SoundFont engine: FluidSynth, evaluated first

Written 2026-12-20 from the roadmap item "SoundFont engine: FluidSynth (future upgrade possibility, noted
2026-11-21)". Decisions made here by the spec writer, open to the user's review.

## Goal

Decide, with measurements, whether FluidSynth (LGPL-2.1, C) replaces TinySoundFont (`native/vendor/tsf`) for
SoundFont instruments. This spec is an **evaluation first**: build, listen, measure, then a yes/no with the user.
Only a "yes" leads to the switch described below.

## Why it matters more now

`built-in-sounds.md` (agreed 2026-12-08) makes SoundFonts the source of TrackWerk's realistic instruments (REAL
INSTRUMENTS: sax, brass, strings, guitars, drum kits from GeneralUser GS, MS Basic, FF14). Their quality is the
SoundFont player's quality. FluidSynth's gains are exactly where those banks need them:

- **Modulators:** the VOL column (sent as velocity) also changes tone (brighter when louder) where the bank says
  so; TinySoundFont ignores modulators.
- **Exclusive classes:** the open hi-hat is choked by the closed one in drum kits; TinySoundFont misses it.
- Closer SF2 playback (filter, envelopes to spec), smoother interpolation, SF3 and DLS.
- Per-key tuning, which removes the chord limit in `maqam-microtones.md`.

Not gained: mod wheel and aftertouch (no tracker command), its reverb/chorus (ours stay; FluidSynth's are switched
off).

## The evaluation (steps)

1. **Build on Windows** as a library target in `native/vendor/fluidsynth` (2.4+ without GLib; its `gcem`
   dependency vendored; no audio drivers, no shell, no MIDI drivers: only the synth, rendering with
   `fluid_synth_write_float` into our buffer). MSVC and GCC branches for every flag.
2. **A/B in the Synth Lab**, the same notes through both engines, matched level:
   - a GM drum kit with open/closed hats (GeneralUser GS),
   - a velocity-sensitive piano and a sax, VOL column swept,
   - each candidate bank of `built-in-sounds.md`.
3. **Measure CPU** with `synthlab --bench` on the three emulated devices (`heavy-synth-cpu.md`): 8 tracks, each a
   4-note chord, and a 16-step strummed chord.
4. **Measure memory and load time** for each bank's trimmed instrument (`soundfont-trim.h`), and SF3 decode time
   on the RG505 emulation.
5. **Write the result** in this file ("Results") and ask the user: switch everywhere, switch on Windows/Android/
   desktop only, or stay.

**Pass mark for a switch:** clearly better by ear on at least the drum kit and one velocity instrument, CPU no more
than 1.5× TinySoundFont's on the RG505 emulation, no allocation on the audio thread after the instrument is loaded.

## If it switches (design, built only after the user's yes)

- **One SoundFont player interface** in front of both engines, so handhelds can keep TinySoundFont if the CPU pass
  mark fails there (decided by the result: one engine is the goal, two is the fallback).
- **Per-track channels** as today (one channel per track, `soundfont-voice.cpp`); `CHD` chords and strums send
  their extra keys as today.
- **No locks on the audio thread:** FluidSynth is built with its thread safety off (`synth.threadsafe-api = 0`), and
  every call into it happens on the audio thread, fed by the existing note and param queues. Loading a SoundFont
  happens on a worker into a separate `fluid_synth_t` that is swapped in, never into the playing one.
- **Guarded memory:** FluidSynth allocates voices up front (`synth.polyphony`, set to the voice capacity of
  `new-note-action.md`); the load budget (`platform_memory.cpp`) is checked before loading.
- **Trimming** (`soundfont-trim.h`) keeps working: FluidSynth loads the trimmed file the same way.
- **Its controls** (reverb/chorus off; the SoundFont's own filter and envelope as Studio rows) appear in the
  Advanced Synth Studio (`studio-redesign.md`).
- **Sound:** SoundFont instruments sound closer to the bank's intent, so not identical to today. The switch is a sound
  change to every SoundFont instrument: the user agrees before it lands (the question below).

## Screens and controls

None in the evaluation. The switch adds no new combos; any new rows belong to `studio-redesign.md`.

## File format and version

None: songs store the SoundFont file and preset, not the engine.

## Platforms

- Windows, Linux desktop, Android: expected fine.
- Linux handhelds: the risk; the result decides whether they keep TinySoundFont.
- Licence: LGPL-2.1 fits GPL-3; its notice goes in `docs/licenses/THIRD-PARTY-NOTICES.md` (`build-windows.ps1`
  checks it).

## Owns / doesn't own

- Owns: the evaluation and, on a yes, the engine switch.
- Doesn't own: which banks ship and how they're browsed (`built-in-sounds.md`), the Studio rows (`studio-redesign.md`).

## Tests

- Evaluation: the Lab A/B and bench logs, saved in `specs/bench/`.
- On a switch: every SoundFont golden is re-recorded with the user's OK; a host check that a closed hat chokes the
  open one; a no-allocation check around `fluid_synth_write_float` after load.

## Help

Evaluation: none. On a switch: the manual's SoundFont section (what changed, choke, velocity tone).

## Out of scope

- FluidSynth's MIDI drivers, audio drivers, reverb and chorus; DLS-specific features beyond loading.

## Question for the user (after the evaluation)

Switching changes how every song with a SoundFont sounds (closer to the bank, not identical). Switch, switch only
off the handhelds, or stay? Recommendation: decide from the A/B; switch where it passes.
