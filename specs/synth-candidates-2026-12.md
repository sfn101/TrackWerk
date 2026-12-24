# Synth build list (2026-12-07)

Every synth planned, in one list: the roadmap's synth items and the user's list of 2026-12-07, checked
against `specs/synth-guidelines.md`. Each one is built first as a Synth Lab candidate (`synthlab/candidates/`),
not in the app. A **shoot-out** builds the contenders in the Lab, compares them by ear and by CPU, and keeps one.

## Decisions (user, 2026-12-07)

- **2026-12-24:** D500 and JX10 come back to the main list, and every synth offers its maker's whole bank ([synth-guidelines.md](synth-guidelines.md) §7).
- **2026-12-23:** JV, RD and CM are dropped; D500, JX10, YM2151 and OPLL go to the Lab's EXTRA SYNTHS; YM2612 and OPL3 stay. Imports from other trackers are dropped (MIDI files stay).
- **The Pico rule:** where a PicoVintage engine covers a sound and is the lighter option, it is the one taken. Otherwise the picks below stand.
- **Poly analogue:** PicoVintage OB (OB-Xf's own engine, made light) replaces OB-Xf, tested against mda JX10; one is kept. Mika Micro and amsynth dropped.
- **Juno:** PicoVintage J6 (Juno-60) is added. DCO POLY stays, because songs use it.
- **Organ:** PicoVintage YC replaces setBfree (lighter, five organ types).
- **4-operator FM:** only ymfm's chips, for accurate chip music. PicoVintage DX (reface DX) is dropped: the DX7 and Plaits DX already cover FM keyboards.
- **ROM and free versions both come:** D5 (needs the D-50 ROM) beside D500 (no ROM), and RD (needs the MKS-20 ROM) beside mda Piano.
- **Legal grey area of the M1 and D5 engines** (rebuilt from firmware disassembly): ignored for now. They're built as they are, for testing.
- **String machine:** PicoVintage SM only. jpcima's is dropped. P STRING MACHINE stays as it is. If SM disappoints, another is looked for later.
- **Acid:** both stay. ACID BOX is untouched, and Open303 comes as its own synth for authenticity.
- **Brass and Shakers:** from STK only. No second copy of Mutable code: Plaits Alt keeps its five new engines (Analog Clap, Analog Percussion, Undertow, Scanned, Phase Flock).
- **PicoVintageSynthCollection:** as much of it as possible, for variety, including the **M1**. ROM engines work with the user's own ROM in a ROMS folder; TrackWerk never ships or downloads one (the ROM rule).

## Already built (not in the list)

MD (Minimoog, PicoVintage), DX7 (MSFA), ACID BOX, G CHORD SWARM. FM SYSEX is retired into the DX7.

## The list, in build order

### A. Core gaps: light, ready sources, the tracker's own sounds

| # | Synth | Source, licence | Why |
|---|---|---|---|
| 1 | **E.PIANO** and **PIANO** | mda ePiano and mda Piano, MIT | A Rhodes and an acoustic piano from small built-in samples, very light. No model covers them. One source, built together. |
| 2 | **Yamaha FM chips:** YM2612 (Genesis), YM2151 (arcade, with microDX21's 128 DX21 patches), OPL2/OPL3 (AdLib), OPLL/VRC7 | ymfm, BSD-3 (patches MIT) | Chip FM, a different sound from the DX7. ymfm stands in for libADLMIDI and Nuked OPM (the same chips). |
| 3 | **Game Boy** and **NES** | Blargg's Gb/Nes_Snd_Emu, LGPL-2.1 | The LSDJ / FamiTracker sound. Very light. |
| 4 | **AY-3-8910** and **SN76489** | ayumi (MIT), emu76489 | ZX Spectrum / Atari ST / Master System. Tiny. |
| 5 | **Plaits Alt, five engines:** Analog Clap, Analog Percussion, Undertow, Scanned, Phase Flock | Plaits Palette, MIT | Each fills a gap: 808 percussion, subharmonics, breathing pads. Brass and Shakers come from STK (item 6). |
| 6 | **STK models:** Saxofony, Clarinet, Flute, ModalBar, Sitar, Mandolin, Wurley, and **E.GUITAR / E.BASS** (STK Guitar and StifKarp with a pickup, amp and cabinet stage of our own) | STK, MIT-style | Acoustic instruments, very light. Plus STK's Brass and Shakers. |
| 7 | **808 BASS** | ChooChooTracker, MIT | Tuned trap / hip-hop 808 with glide (`GLD`). |
| 8 | **SOPHIE metallic percussion** | DigiSophie, MIT | Metallic hits. Feeds the drum kit instrument. |

### A2. Gap fills (specs/synth-gap-report-2026-12.md)

| # | Synth | Source, licence | Why |
|---|---|---|---|
| 8a | **WARP WAVETABLE** | Ours, on P WAVETABLE's tables | Warp modes (bend, sync, FM, mirror), two oscillators, the user's own tables: dubstep, drum & bass, neuro. Takes over the "your own wavetables" roadmap item. |
| 8b | **PIPE ORGAN** | Aeolus (Fons Adriaensen), GPL-3+ | A computed church organ, ranks and stops. Only its pipe and rank code. |
| 8c | **ACCORDION / HARMONICA** | Ours | Beating reed pairs through a formant body: tango, musette, folk, blues. Very light. |

Samples are not part of this list: the app's sample pack is its own roadmap item, for when development is done.

### B. Character, pads and keys

| # | Synth | Source, licence | Why |
|---|---|---|---|
| 9 | **SOLINA (PicoVintage SM)** | GPL-3 | The Solina ensemble, chosen by the user. P STRING MACHINE stays beside it. |
| 10 | **PADsynth** | ZynAddSubFX, GPL-2+ | Huge, lush pads from one wavetable built off the audio thread. Very light while playing. |
| 11 | **Poly analogue, shoot-out:** PicoVintage OB vs mda JX10 | GPL-3 / MIT | One 2-oscillator poly synth (brass, stabs, fat pads), which DCO POLY (one oscillator) and MD (mono) can't play. OB-Xf sounds best but costs the most; the keeper gets a light mode for handhelds. |
| 12 | **VECTOR (Prophet VS)** | PicoVintage VS, GPL-3 | Four waves mixed by a moving point: evolving pads. |
| 12a | **JUNO-60** | PicoVintage J6, GPL-3 | The authentic Juno beside DCO POLY: 48 factory sounds, arpeggiator, chorus. |
| 13 | **ORGAN (reface YC)** | PicoVintage YC, GPL-3 | Tonewheel, Vox, Farfisa and two transistor organs, after setBfree's ideas, lighter. |
| 14 | **CLAVINET** | ToneWerk, GPL-3 (bank CC BY 3.0) | Hohner D6, which the user liked. To settle: C++20 against our C++17, and the bank's size. |
| 15 | **MONK vocal** | MonkSynth, MIT | Chanting 10-voice unison, different from FORMANT CHOIR. Its stereo delay wants synth stereo output. |
| 16 | **MME cross-modulation** | ChooChooTracker, MIT | Warps' ring mod, folding and vocoder as a voice. Checked against the Warps code we already have, so the code isn't doubled. |
| 17 | **OPEN303** | MIT | The authentic 303, beside ACID BOX (the user keeps both). |

### C. Last: heavy, large or still undecided

| # | Synth | Source, licence | Why |
|---|---|---|---|
| 18 | **MELLOTRON** | PicoVintage MT, GPL-3 (tapes CC BY 4.0) | Tape strings, flutes and choir. 7.8 MB of tapes, an optional download. |
| 19 | **D500 (D-50 style)** | Donald_D500, AGPL-3 | Candidate: kept only if the Lab shows a sound we lack. |
| 21 | **PicoVintage ROM engines:** M1 (Korg M1), JV (JV-880), D5 (D-50), RD (MKS-20 piano), CM (CM-32L / MT-32) | GPL-3; CM is mt32emu, LGPL-2.1+ | Each plays only with the user's own ROM set from a ROMS folder. The M1 first (the user's favourite). |
| 20 | **DX7 upgrades** (not a new synth) | Dexed, GPL-3 | ENGINE MARK I and OPL cores, operator editing, key sync, mono and portamento (Synth_Dexed's extras). |

**Parts library, not a synth:** DaisySP (MIT), for filters, envelopes and the like inside our own designs.
Its Plaits and Rings ports are never used.

## Rejected

| Synth | Why |
|---|---|
| Cinderwave | 303: ACID BOX and Open303 cover it. |
| jpcima String Machine, Mika Micro, amsynth | Dropped by the user's picks. |
| PicoVintage CP | It is mda ePiano itself (item 1): the same code. |
| Synth_Dexed, MiniDexed | The same MSFA engine as the DX7. Their extras go into item 20. |
| mda DX10 | 2-op FM: Braids FM, the DX7 and the OPL chips cover it. |
| libADLMIDI | The same OPL chips as ymfm. Its AdLib banks may become OPL presets if their licences allow. |
| microDX21 (as an engine) | The YM2151 is in ymfm. Its patches are kept (item 2). |
| Cycfi/Q | C++20. |
| SonicForge DSP, Maximilian, Teensy Audio, Tonic | Below what we have, and Tonic isn't real-time safe. |
| PicoVintage DX (reface DX) | FM keyboards are covered by the DX7 and Plaits DX; ymfm keeps the chip FM. |
| OB-Xf (full), setBfree | Replaced by the lighter PicoVintage OB and YC. |
| connie (Vox Continental) | Licence unconfirmed. It comes back if the licence is confirmed. |

The user's first list was cut off after item 12 (amsynth). Anything after it isn't evaluated.
