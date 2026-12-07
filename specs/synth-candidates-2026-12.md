# Synth candidates (evaluated 2026-12-07)

The user's list, measured against what TrackWerk has, the roadmap and `specs/synth-guidelines.md`. The next
step builds the kept ones as Synth Lab candidates, in this order, without moving them into the app first.

The first list was cut off after item 12 (amsynth). The rest of it isn't evaluated yet.

## Kept, in build order

| # | Synth | Licence | Gap it fills | Overlap and how it's settled |
|---|---|---|---|---|
| 1 | **mda ePiano** | MIT (or GPL-2+) | A real Rhodes from small built-in samples. Very light. Already agreed on the roadmap. | DX7's E.PIANO voices are FM, a different sound. None. |
| 2 | **ymfm** (YM2612, YM2151 first; then OPL2/OPL3, OPLL) | BSD-3 | Genesis, arcade and AdLib chip FM, the core tracker sound. Light. Already agreed. | DX7 is 6-op keyboard FM, a different sound. libADLMIDI and microDX21's Nuked OPM are the same chips, so ymfm stands in for them (below). |
| 3 | **String Machine** (jpcima) | BSL-1.0 | The 70s Solina ensemble with its BBD chorus. Already agreed. | P STRING MACHINE and PicoVintage SM. Lab shoot-out: keep jpcima's only if its ensemble is clearly richer than P STRING MACHINE, and only one of jpcima / SM. |
| 4 | **2-oscillator poly VA, one slot:** mda **JX10**, **Mika Micro** or **amsynth** | MIT / MIT / GPL-2+ | Two detunable oscillators per voice, poly: brass, sync-like leads, fat pads. DCO POLY has one oscillator plus sub; MD is mono. | All three are the same kind of synth. Lab shoot-out: keep the one with the best sound per CPU. JX10 is the lightest. Mika Micro's source language must be confirmed before it's built. amsynth brings hundreds of presets. |
| 5 | **DaisySP**, as a parts library, not a synth | MIT | Clean RT-safe filters, envelopes, Karplus string voice, VOSIM and formant parts for synths we design ourselves. | Its Plaits and Rings ports are the same code as our models, so those parts are never used. |

## Rejected

| Synth | Why |
|---|---|
| **Cinderwave** | A 303 mono voice: ACID BOX plays that sound, and Open303 is already planned. The same sound twice. |
| **Synth_Dexed** | The same MSFA engine as our DX7. Its extras (mono, portamento, ENGINE MARK I / OPL) go into the DX7 instead. |
| **MiniDexed** | A Raspberry Pi app built on Synth_Dexed, not an engine. |
| **mda DX10** | 2-op FM: Braids FM/FBFM, the DX7 and ymfm OPL cover it. |
| **libADLMIDI** | The OPL3 is the same chip as ymfm's. Its AdLib General MIDI banks may later become presets for ymfm OPL3, if the bank licences allow. |
| **Cycfi/Q** | C++20; TrackWerk is C++17 on MSVC. Ideas only, no code. |
| **SonicForge DSP** | Generic parts, no polyphony; DaisySP covers it. |
| **Maximilian** | A teaching library. Its oscillators and filters are below what we have. |
| **Teensy Audio Library** | Fixed-point, tuned for ARM. Its wavetable and Karplus voices are below Rings and the planned STK models. |
| **Tonic** | Allocates in its sound graph (not real-time safe) and unmaintained. |

## Notes

- **Already on the roadmap and not in this list,** these keep their places: mda Piano, setBfree organ, STK acoustic models, PADsynth, Game Boy/NES and AY/SN76489 chips, Plaits Alt engines, the PicoVintage MD/VS/MT, and the ToneWerk clavinet.
- **microDX21** (4-op DX21 on Nuked OPM): ymfm's YM2151 covers its chip. Its 128 DX21 patches (MIT, plain data) can become ymfm OPM presets.
