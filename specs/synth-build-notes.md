# Synth build notes

Progress of the synth build (`specs/synth-candidates-2026-12.md`), one batch per session, with the
`synth-candidate` skill. Every synth is a Synth Lab candidate (`source/synthlab/candidates/<name>`); nothing moves
into the app until the user has listened to the whole list. Rules: `specs/synth-guidelines.md` and the
modular rule (sound in the synth, movement from mods, effects from the instrument rack).

## Batches

| Batch | Items (build list numbers) | Status |
|---|---|---|
| 1 | mda ePiano + mda Piano (1); a generic Lab check for every folder synth | Done |
| 2 | ymfm: YM2612, YM2151 (+ DX21 patches), OPL2/OPL3, OPLL/VRC7 (2) | Done |
| 3 | Game Boy, NES (3); AY-3-8910, SN76489 (4); a Blip_Buffer core library | Done |
| 4 | Plaits Alt: Analog Clap, Analog Percussion, Undertow, Scanned, Phase Flock (5) | To do |
| 5 | STK: Saxofony, Clarinet, Flute, ModalBar, Sitar, Mandolin, Wurley, Brass, Shakers, E.GUITAR / E.BASS (6) | To do |
| 6 | 808 BASS (7), SOPHIE (8), OPEN303 (17) | To do |
| 7 | WARP WAVETABLE (8a), ACCORDION / HARMONICA (8c): our own | To do |
| 8 | PIPE ORGAN, Aeolus (8b); PADsynth (10) | To do |
| 9 | PicoVintage: SM (9), VS (12), J6 (12a), YC (13); poly shoot-out Pico OB vs mda JX10 (11) | To do |
| 10 | CLAVINET (14), MONK (15), MME (16) | To do |
| 11 | MELLOTRON (18), D500 (19), DX7 upgrades (20) | To do |
| 12 | ROM engines: M1, JV-880, D5, RD, CM (21), plus the Lab's ROMs settings (folder per synth, found / missing) | To do |
| 13 | Instrument effects rack in the Lab (spec `specs/instrument-effects.md`: 10 effects, 4 slots, per track and instrument, stereo, FX1–FX4 commands at the app move) | To do |
| 14 | Pass over every synth: drop internal effects the rack now covers, check none are doubled | To do |

## Effects kept aside (candidates for the instrument rack)

- **E.PIANO** (mda ePiano): tremolo / autopan LFO (Modulation, LFO rate): the rack's Tremolo/auto-pan or a mod; Overdrive (soft clip per note): the rack's Distortion; stereo width (per-note pan): comes with stereo output.
- **PIANO** (mda Piano): the stereo comb of Stereo width (a short delay added to L, taken from R): a stereo-widener effect for the rack; it cancels in mono.

## Built ahead (not shown yet)

_None yet._

## Open core items (found while building)

- **No note-off in `FolderVoice`:** a folder synth can't play its own release stage (mda Release, pad and organ releases); the instrument's envelope plays the release instead. A `release()` hook in `studio/folder_synth.h` (core, its own commit) would bring them back. Decide before the organ, accordion and pad batches (7–9).

## For the move into the app

- **E.PIANO:** MIT notice for mda (Paul Kellett; JUCE version M.I. Hollemans) in `docs/licenses/THIRD-PARTY-NOTICES.md`; help for Decay, Velocity sense, Fine tune, Random tune and the macros in `synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section; a picture (none yet). Adds 0.8 MB of sample data to the app.
- **PIANO:** the same mda MIT notice; help for Decay, Velocity > hardness, Velocity > muffle, Velocity sense, the hidden tuning / output knobs and the macros (`synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section); a picture (none yet). Adds 1.2 MB of sample data.
- **YM2612:** the ymfm BSD-3 notice (Aaron Giles) in `docs/licenses/THIRD-PARTY-NOTICES.md` (once, for every ymfm synth); help for Algorithm, Feedback, each operator's knobs and the macros (`synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section); a picture (the algorithm, none yet).
- **YM2151:** the ymfm notice, and microDX21's MIT notice (Michi71) for the DX21 voices; help for Voice, Algorithm, Feedback, each operator's knobs, Noise and the macros (`synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section); a picture (none yet).
- **OPL3:** the ymfm notice; help for Chip, Algorithm, Feedback, each operator's knobs (the eight waveforms by name) and the macros (`synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section); a picture (none yet).
- **OPLL:** the ymfm notice (it covers the built-in instrument dumps copied from ymfm); help for Chip, Instrument, the modulator and carrier knobs and the macros (`synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section); a picture (none yet).
- **GAME BOY:** the LGPL-2.1 notice for Blargg's Gb_Snd_Emu and Blip_Buffer (Shay Green, via libgme) in `docs/licenses/THIRD-PARTY-NOTICES.md` (once for GAME BOY and NES; LGPL-2.1-or-later code may be used under GPL-3), and the source offer the LGPL asks for (the app's source is public, so the GPL's own offer covers it); help for Channel, Duty, Volume, the envelope, wave and Wave RAM, the noise and sweep knobs and the macros (`synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section); a picture (the wave RAM or the duty, none yet).
- **NES:** the same LGPL-2.1 notice as GAME BOY (Nes_Snd_Emu, Blip_Buffer); help for Channel, Duty, Volume, Envelope, Env speed, the sweep and noise knobs, Length, Clock and the macros (`synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section); a picture (none yet).
- **AY-3-8910:** ayumi's MIT notice (Peter Sovietov) in `docs/licenses/THIRD-PARTY-NOTICES.md`; help for Chip, Mixer, Volume, Envelope, Env shape, Env pitch, Noise period, Env time, Clock and the macros (`synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section); a picture (the envelope shape, none yet). Keep `/Gy-` on `ayumi_build.cpp` when it moves (its `synth.cmake` goes with the folder).
- **SN76489:** emu76489's MIT notice (Mitsutaka Okazaki) in `docs/licenses/THIRD-PARTY-NOTICES.md`; help for Channel, Volume, Noise type, Noise pitch, Detune, Clock and the macros (`synth_help.cpp`, `studio_help.cpp`, the `studio_view.cpp` line, a manual section); a picture (none yet).

## Synths

### 130 E.PIANO (`mda_epiano`)

- **Source:** mda ePiano, Paul Kellett, from `hollance/mda-plugins-juce` commit `552702479a9eac534f3abbf6e878a5eab473e0cb` (`EPiano/Source`), MIT. Only the sample table is compiled; `PluginProcessor.cpp.ref` is the DSP reference (renamed so the build skips its JUCE code).
- **Port:** one voice = one note: the original's noteOn (keygroup, velocity layer, envelope, decay) and its per-sample loop (table step, linear interpolation, loop, treble boost). The sample table is shared static data, its loops crossfaded once at program start as the original's constructor does. Pitch follows `hz` on every render. Struck: decays on its own.
- **Controls:** macros A Hardness, B Treble, C Velocity (a folder voice gets no velocity, so C is the strike's velocity: it picks the soft / middle / hard sample and the level). Knobs: Decay, Velocity sense (shown); Fine tune, Random tune (hidden).
- **Left out:** Release (a folder voice has no note-off: the instrument's envelope plays the release; needs a note-off in `FolderVoice` to come back), Polyphony (TrackWerk's voices), and the effects above.
- **Presets:** 8: the original's Default, Bright, Mellow (its Autopan and Tremolo need the LFO), plus Soft Touch, Bell Tine, Short Pluck, Long Ballad, Detuned.
- **CPU:** 0.15 % of a PC core per voice (`--bench`), as light as the DX7 (0.15 %), under DCO POLY (0.33 %) and MD (0.65 %). Miyoo Mini estimate 10.6 %.
- **Level:** peak 0.30 on its first sound at 220 Hz (velocity 100), about 7.5 dB under the DX7's first sound (0.70) and 6 dB under PIANO (0.59). Kept at the original's level (its 0.2 volume); a trim is a one-line change if the listen says so.
- **Built ahead:** nothing (the stereo is only a per-note pan).
- **Not proved:** no side-by-side render against the JUCE original (it needs JUCE). The code follows the original line by line; the listen decides.

### 131 PIANO (`mda_piano`)

- **Source:** mda Piano, Paul Kellett, from `hollance/mda-plugins-juce` commit `552702479a9eac534f3abbf6e878a5eab473e0cb` (`Piano/Source`), MIT. Only the sample table is compiled; `PluginProcessor.cpp.ref` is the DSP reference.
- **Port:** one voice = one note: the original's noteOn (keygroup with hardness and velocity offset, tuning with random and stretch, muffling filter, envelope, decay) and its per-sample loop (table step, interpolation, loop, the per-note muffling low-pass). Shared static sample table. Pitch follows `hz` on every render. Struck.
- **Controls:** macros A Hardness, B Muffle (open: higher is brighter, the original's Muffle shown inverted), C Velocity (the strike's velocity: hardness, muffling and level follow it). Knobs: Decay, Velocity > hardness, Velocity > muffle, Velocity sense (shown); Fine tune, Random tune, Stretch tune, Width (level trim), Soft pedal (the original's mod wheel / soft pedal controller) (hidden).
- **Left out:** Release (no note-off in a folder voice: the instrument's envelope plays it), Polyphony, the stereo comb and per-note pan (the Width knob keeps the original's level trim, which is all of it a mono output hears).
- **Presets:** the original's 8 factory programs (mda, Plain, Compressed, Dance, Concert, Dark, School, Broken Piano), each at velocity 100.
- **CPU:** 0.19 % (still) / 0.15 % (moving) of a PC core per voice, like the DX7 (0.15 %), under DCO POLY (0.33 %). Miyoo Mini estimate 13 %.
- **Level:** peak 0.59 on its first sound at 220 Hz, 1.5 dB under the DX7's first sound (0.70).
- **Built ahead:** nothing.
- **Not proved:** no side-by-side render against the JUCE original (it needs JUCE); the code follows it line by line.

### 132 YM2612 (`ym2612`)

- **Source:** ymfm's `ym2612` (OPN2, the Mega Drive / Genesis chip), Aaron Giles, commit `3057ed73426ab3de76e76e145834002c1a265ca1`, BSD-3, in the core library `native/vendor/ymfm` (target `pt-ymfm`). The adapter is ours.
- **Port:** one chip per voice (2.9 KB), one channel clocked and heard: a small subclass calls ymfm's engine with a channel mask, so the five unused channels cost nothing. Chip rate 7.67 MHz / 144 = 53267 Hz, resampled to 48 kHz linearly. Kept: the 9-bit DAC and the YM2612's crossover step (the "ladder effect", centred so it adds no DC), then a DC blocker at about 4 Hz, the console's output coupling (FM at a 1:1 ratio carries DC). Pitch: F-number and block from `hz` on every render.
- **Controls:** macros A Brightness (modulators ±18 dB), B Envelope (every rate up to 16× faster or slower), C Velocity (carriers ±12 dB, modulators ±6 dB); centre = as stored. Knobs, in the chip's own numbers: Algorithm (0–7 with its routing), Feedback, Op 1–4 level, Op 1–4 multiple (shown); each operator's attack, decay, sustain level, sustain rate, release, detune, rate scaling and SSG-EG (hidden).
- **Left out:** the global LFO (with the operators' AM switches and the channel's AMS / PMS: the mods play vibrato and tremolo), channel 3's per-operator frequencies, the DAC sample channel, CSM and the timers. No note-off: the operators hold their sustain; the instrument's envelope plays the release.
- **Presets:** 16 made for it: Slap Bass, Brass, E.Piano, Saw Lead, Organ, Bell, Strings, Square Lead, Clav, Marimba, Flute, Grit Lead, SSG Wobble, Metal Pad, Pluck, Sub Bass. Not tuned by ear yet. The carriers of the two-carrier sounds sit 6 dB down, so they don't reach the chip's 9-bit channel clip (which every factory sound hit at first); a hotter carrier knob drives into that clip, as on the console.
- **CPU:** 0.36 % (still) / 0.50 % (moving: a macro that moves rewrites the channel's registers) of a PC core per voice (`--bench`), like DCO POLY (0.34 %), about 2.4× the DX7 (0.15 %). Miyoo Mini estimate 35 %.
- **Level:** peak 0.72 on its first sound at 220 Hz, the DX7's level (0.70); the 16 sounds peak 0.48–0.86 (a scratch render of each at 55, 220 and 880 Hz).
- **Built ahead:** the chip's stereo pan is set to both sides; nothing stereo yet.
- **Not proved:** no render against another YM2612 emulator; ymfm is MAME's core, the adapter only writes registers.

### 133 YM2151 (`ym2151`)

- **Source:** ymfm's `ym2151` (OPM: arcade boards, the X68000; as the YM2164 it is the DX21's chip), commit `3057ed73426ab3de76e76e145834002c1a265ca1`, BSD-3, from the core library. The DX21's 128 factory voices from microDX21 (Michi71), `upstream/patches.h` unchanged, commit `a25e9d67934351f034fb82a2b4cda37215360494`, **MIT** (its LICENSE read in that commit, copied beside it). They are Yamaha's factory voices as data; microDX21 publishes them under MIT.
- **Port:** one chip per voice (4.7 KB), channel 8 only (the one with the noise generator), clocked through ymfm's engine with a channel mask. Chip rate 3.58 MHz / 64 = 55930 Hz, resampled to 48 kHz linearly. Kept: the YM3012 DAC's 10.3 floating point. Then the same 4 Hz DC blocker as YM2612. Pitch: key code and key fraction (64 steps a semitone) from `hz` on every render. A DX21 voice is converted as microDX21's `applyPatchToVoice` / `applyTL` do: output level to TL, coarse ratio to MUL, detune to DT1, rates, decay level, rate scaling, level scaling at the note's key (above C4), key velocity sensitivity, operator on/off, transpose.
- **Controls:** macros A Brightness (modulators ±18 dB), B Envelope (rates up to 16×), C Velocity (knobs: carriers ±12 dB, modulators ±6 dB; a DX21 voice: each operator by its own key velocity sensitivity, up to ±21 dB); centre = as stored. Knobs: Voice (Knobs, or one of the 128 DX21 voices by name), Algorithm, Feedback, Op 1–4 level, Op 1–4 multiple (shown); each operator's attack, decay 1, decay 1 level, decay 2, release, detune 1, detune 2 (the OPM's ×1.41 / ×1.57 / ×1.73 ratios), rate scaling; Noise (op 4 becomes the noise generator) and Noise frequency (hidden). While a DX21 voice plays, the operator and noise knobs rest (Voice = Knobs makes them play).
- **Left out:** the global LFO (with AMS / PMS and each operator's AM switch: the mods do vibrato and tremolo) and so the DX21 voices' LFO settings; the DX21's pitch EG (flat in all 128 factory voices), EG bias, chorus, portamento, mono mode, foot and breath controls; the YM2164's attack-rate plateau (microDX21 models it with an attack skip; ymfm's YM2151 doesn't have it); the DX21's fine ratios (microDX21 maps each coarse ratio to the nearest MUL and so do we; detune 2 could give the in-between ratios); the timers. No note-off: the instrument's envelope plays the release.
- **Presets:** 14 DX21 voices (Deep Grand, New Electro, Jazz Organ, Strings, Brite Brass, Pluck Guitar, Easy Clav, Tube Bells, Mamarimba, Mono Lead, Claranette, Solid Bass, Fretless, Synvox) and 2 made for the knobs (Arcade Brass, Noise Snare). The other 114 voices are on the Voice knob.
- **CPU:** 0.48 % (still) / 0.47 % (moving) of a PC core per voice (`--bench`), about 3× the DX7 (0.15 %), a little above DCO POLY (0.34 %). Miyoo Mini estimate 33 %.
- **Level:** peak 0.50 on its first sound (Deep Grand) at 220 Hz, 3 dB under the DX7 (0.70). The DX21 voices differ in level as on the keyboard: the 16 presets peak 0.12–1.57 (a scratch render of each at 55, 220 and 880 Hz); Mono Lead and Jazz Organ, with three and four loud carriers, are the hottest. Fretless fades out high up: its level scaling, as the DX21 does it.
- **Built ahead:** the chip's stereo outputs are both on; nothing stereo yet.
- **Not proved:** no render against microDX21 (it runs Nuked OPM, cycle-exact, on a Raspberry Pi); the conversion follows its code line by line.

### 134 OPL3 (`opl3`)

- **Source:** ymfm's `ymf262` (OPL3: Sound Blaster 16, AdLib Gold), commit `3057ed73426ab3de76e76e145834002c1a265ca1`, BSD-3, from the core library. Plays as an OPL2 too (the AdLib card's YM3812), one folder for both.
- **Port:** one chip per voice (17 KB, the largest of the four, well inside the 64 KB), channel 1 alone or channels 1 and 4 paired as a 4-operator channel, clocked through ymfm's engine with a channel mask. Chip rate 14.32 MHz / 288 = 49716 Hz, resampled to 48 kHz linearly, then the 4 Hz DC blocker. **Chip OPL2:** the OPL3 in its OPL2 mode (NEW = 0: four waveforms, 2 operators) through the YM3014 DAC's floating-point truncation, as ymfm's YM3812 does it; **chip OPL3:** eight waveforms, the four 4-operator algorithms, 16-bit output. Pitch: F-number and block from `hz` on every render. ymfm pairs the channels at its next clock, so the adapter clocks once after a pairing change before keying on (found by the scratch render: the 4-operator sounds were silent before).
- **Controls:** macros A Brightness (modulators ±18 dB), B Envelope (rates up to 16×), C Velocity (carriers ±12 dB, modulators ±6 dB); centre = as stored. Knobs: Chip (OPL2 / OPL3), Algorithm (2-op FM, 2-op AM, 4-op FM-FM, AM-FM, FM-AM, AM-AM, with their routing), Feedback, Op 1–4 level, Op 1–4 multiple, Op 1–4 wave (shown); each operator's attack, decay, sustain level, release, key scale level, key scale rate and envelope type (Holds / Decays: the OPL's sustain switch) (hidden). A 4-operator algorithm on chip OPL2 plays operators 1–2 as 2-op FM; waves 4–7 play as 0–3 there, as on the OPL2.
- **Left out:** the chip's tremolo and vibrato (each operator's AM / VIB switch and the global depths: the mods do them; the 48 knobs couldn't hold them anyway), the rhythm mode's five drums, CSM, the timers. No note-off: an operator set to Holds keeps its sustain level; the instrument's envelope plays the release.
- **Presets:** 16 made for it: 8 on chip OPL2 (AdLib Piano, Bass, Organ, Brass, Harpsichord, Marimba, Flute, Metal Hit), 8 on OPL3 (Square Lead, Buzz Lead, Bell, Reed, and four 4-operator sounds: E.Piano 4op, Strings 4op, Synth Bass 4op, Pulse Pad 4op). Not tuned by ear yet. libADLMIDI's AdLib banks could add more once their licences are checked (not done here).
- **CPU:** 0.53 % (still) / 0.54 % (moving) of a PC core per voice (`--bench`, a 2-operator sound), about 3.5× the DX7 (0.15 %), under MD (0.65 %). Miyoo Mini estimate 38 %.
- **Level:** peak 0.70 on its first sound (AdLib Piano) at 220 Hz, the DX7's level (0.70); the 16 presets peak 0.53–0.88.
- **Built ahead:** outputs A and B (left and right) both on; nothing stereo yet.
- **Not proved:** no render against another OPL emulator (Nuked OPL3, DOSBox's); ymfm is MAME's core.

### 135 OPLL (`opll`)

- **Source:** ymfm's `ym2413` (OPLL: MSX-MUSIC, the Master System's FM unit), commit `3057ed73426ab3de76e76e145834002c1a265ca1`, BSD-3, from the core library. The VRC7 (Konami's NES cartridge chip) is the same core with another instrument ROM (ymfm's `ds1001`), so one folder plays both. The 2 × 15 built-in instruments are copied into the adapter from ymfm's source (David Viens' and Hubert Lamontagne's dumps), because ymfm keeps them private.
- **Port:** one chip per voice (4.8 KB), one channel clocked and heard through ymfm's engine with a channel mask. Chip rate 3.58 MHz / 72 = 49716 Hz, resampled to 48 kHz linearly; the 9-bit DAC kept; the 4 Hz DC blocker. Every instrument plays through the chip's custom slot, loaded with the built-in instrument's eight bytes (the chip reads both alike), so the macros reach the built-in sounds too. Pitch: F-number and block from `hz` on every render.
- **Controls:** macros A Brightness (the modulator ±18 dB), B Envelope (rates up to 16×), C Velocity (channel volume down to -12 dB, the modulator ±6 dB); centre = as stored. Knobs: Chip (OPLL / VRC7), Instrument (Custom or 1–15, named for both chips), Mod level, Feedback, Mod and Car multiple, Mod and Car wave (sine / half sine) (shown); each operator's attack, decay, sustain level, release, envelope type, key scale rate, key scale level, tremolo and vibrato (hidden). A preset on a built-in instrument carries that instrument's values on the knobs, so Instrument = Custom starts from it.
- **Kept:** the AM / VIB switches: the OPLL's tremolo and vibrato run at fixed rates inside the chip and are part of its built-in instruments (Violin, Organ...). **Left out:** the rhythm mode's five drums (BD, SD, TOM, CYM, HH: a drum-kit candidate later), the sustain bit (no note-off).
- **Presets:** 8 YM2413 instruments (Violin, Guitar, Piano, Flute, Clarinet, Trumpet, Organ, Synth Bass), 6 VRC7 ones (Buzzy Bell, Wurly, Synth, Bells, Fretless, Sweep), 2 made for the knobs (Half Lead, Pluck Bass). Every built-in instrument is on the Instrument knob.
- **CPU:** 0.30 % of a PC core per voice (`--bench`), the lightest of the four, 2× the DX7 (0.15 %). Miyoo Mini estimate 21 %.
- **Level:** peak 0.65 on its first sound (Violin) at 220 Hz, 0.6 dB under the DX7 (0.70); the 16 presets peak 0.63–1.09 (Trumpet high up is the hottest).
- **Built ahead:** nothing (the OPLL is mono).
- **Not proved:** no render against another OPLL emulator (emu2413, Nuked OPLL); ymfm is MAME's core.

### 136 GAME BOY (`gameboy`)

- **Source:** Blargg's Gb_Snd_Emu 0.1.5 (`Gb_Apu`, `Gb_Oscs`), Shay Green, from libgme (Game_Music_Emu 0.6.6) commit `579fc3b64ae20fe3c1adbd4561c44c9f222136b9`, **LGPL-2.1-or-later** (its licence and each file's header read in that commit), unchanged in `upstream/`. Blip_Buffer comes from the new core library `native/vendor/blip_buffer` (target `pt-blip`), shared with NES.
- **Port:** one APU per voice (13 KB with its buffer), one of its four channels routed out (NR51): Pulse 1 (with the sweep), Pulse 2, Wave or Noise. The chip runs at 4.19 MHz and Blip_Buffer turns its steps into band-limited samples straight at 48 kHz (no second resampler), on a 50 ms buffer inside the voice (`fixed_blip.h`: Blip_Buffer would realloc on the audio thread). Kept: the 4-bit levels, the hardware envelope (64 Hz), sweep (128 Hz), length counter (256 Hz), the 15- and 7-bit noise. The output coupling is ours: a 4 Hz DC blocker **pre-charged at the trigger with the channel's mean** (the DMG's outputs are one-sided, so a fresh chip per note thumped by 2–3× its level; a long-running console pops only once). Pitch: NRx3/NRx4 from `hz` on every render, without a retrigger; below the lowest note (64 Hz pulse, 32 Hz wave) it plays the lowest. Noise in Note mode takes the shift and divisor nearest the note (7-bit: its 127-step loop in tune; 15-bit: 32× the note).
- **Traps found (worth knowing for the NES and any later Blargg core):** a chip volume above about 1 overflows Blip_Synth's 16-bit kernel and flips the sign, so the APU stays at 1.0 and the gain is applied in float; and NR50 (master volume) written while the output is connected leaves a DC step (Gb_Apu models the wave channel's DC on a master volume change, and its power-up table sets NR50 to 0), so it is written before the output is connected.
- **Controls:** macros A Timbre (pulse duty ±2 steps, the built-in wave ±4, the noise shift ±4), B Envelope (its speed ±7 steps), C Volume (the start volume ×0..2; wave: 100 / 50 / 25 %); centre = as stored. Knobs: Channel, Duty, Volume, Env direction, Env speed (Hold, 1–7), Wave (Triangle, Saw, Square, Pulse 25 %, Pulse 12.5 %, Sine, Organ, Half sine, Custom), Noise width, Sweep speed, Sweep shift, Sweep direction (shown); Wave level, Noise pitch (Note / Fixed), Noise shift, Noise divisor, Length (Off or 1–64 steps of 1/256 s), and Sample 1–32, the wave RAM that Wave = Custom plays (hidden). As on the chip, the envelope, start volume and length are read at the trigger, so a moving Volume or Envelope macro changes the next note; duty, wave, sweep and noise settings play at once.
- **Left out:** the left / right routing (mono output), Vin, the DMG's wave-RAM and zombie-mode quirks (Gb_Snd_Emu 0.1.5 doesn't model them).
- **Presets:** 16, LSDJ style: Square Lead, Thin Lead, Pluck, Bell, Swell, Laser, Sweep Kick, Rise, Wave Bass, Saw Wave, Sine Flute, Organ Wave, Noise Hat, Noise Snare, Metal, Noise Tom. Not tuned by ear yet.
- **CPU:** 0.13 % (still) / 0.14 % (moving) of a PC core per voice (`--bench`), lighter than the DX7 (0.15 %); 0.04 % in a scratch render without the Lab's per-sample host. Miyoo Mini estimate 9.6 %.
- **Level:** peak 0.54 on its first sound (Square Lead) at 220 Hz, 2.2 dB under the DX7 (0.70); the 16 presets peak 0.35–1.06 at 220 Hz (a scratch render of each at 55, 220 and 880 Hz; the decaying 12.5 % Bell is the highest, a thin pulse is one-sided). The square's RMS (0.52) is close to NES's pulse (0.49).
- **Built ahead:** nothing (the chip's left / right routing is there for a stereo output later).
- **Not proved:** no render against another Game Boy emulator (SameBoy, Gb_Snd_Emu 0.2); libgme's core is in wide use. Not compiled with GCC or Clang here (CI doesn't build the Lab): the vendored files are libgme's own, built on Linux by its users; the adapter uses nothing MSVC-only.

### 137 NES (`nes`)

- **Source:** Blargg's Nes_Snd_Emu 0.1.8 (`Nes_Apu`, `Nes_Oscs`), Shay Green, from libgme (Game_Music_Emu 0.6.6) commit `579fc3b64ae20fe3c1adbd4561c44c9f222136b9`, **LGPL-2.1-or-later**, unchanged in `upstream/`. Blip_Buffer from the core library `native/vendor/blip_buffer` (as GAME BOY; neither folder depends on the other).
- **Port:** one APU per voice (14 KB with its buffer), one channel enabled ($4015): Pulse 1, Pulse 2, Triangle or Noise. The chip runs at the CPU clock (1.79 MHz NTSC, 1.66 MHz PAL) and Blip_Buffer band-limits its steps straight at 48 kHz on the voice's own 50 ms buffer. Kept: the 4-bit levels, the 32-step triangle, the hardware envelope, sweep and length counter, the noise's long and short (93-step, metallic) modes, the 4-step frame sequencer. The output coupling: the same pre-charged 4 Hz DC blocker as GAME BOY (the 2A03's outputs are 0..level: pulse at its duty, the triangle 16 steps below zero), Blip's high-pass off, the APU at volume 1.0 and the gain in float (the 16-bit kernel trap). Sweep Off writes $08 (negate, shift 0), as games do: with $00 the chip mutes every note under about 110 Hz. Pitch: the 11-bit period from `hz` on every render; as on the chip, a change that crosses a high-byte boundary rewrites $4003, which restarts the envelope, the length counter and the pulse's phase (FamiTracker's sweep trick to avoid it isn't done). Noise in Note mode takes the period nearest the note (short mode: its 93-step loop in tune; long: 32× the note).
- **Controls:** macros A Timbre (pulse duty ±2 steps, the noise period ±4), B Envelope (the decay speed ±8 steps), C Volume (the constant volume ×0..2; a decay always starts at 15, so C does nothing there); centre = as stored. Knobs: Channel, Duty, Volume, Envelope (Constant, Decay, Decay loop), Env speed, Noise mode, Sweep (Off, Up, Down), Sweep speed, Sweep shift (shown); Noise pitch (Note / Fixed), Noise period, Length (Off or the chip's 25 lengths, in ms), Clock (NTSC / PAL) (hidden). Length Off halts the counter, except under a plain Decay, which ends before the longest length (the halt bit is the envelope's loop bit on the chip).
- **Left out:** the DMC (the 1-bit sample channel reads cartridge memory: a sample instrument does that), the frame IRQ, the expansion chips (VRC6, FDS, N163, 5B: candidates later; VRC7 is in OPLL). The nonlinear mixer doesn't apply with one channel per voice.
- **Presets:** 16, FamiTracker style: Pulse Lead, Quarter Lead, Thin Pulse, Pluck, Bell Decay, Tremolo Loop, Laser, Pitch Rise, Triangle Bass, Triangle Kick, Noise Hat, Noise Snare, Noise Crash, Metal Noise, Pitched Noise, PAL Pulse. Not tuned by ear yet.
- **CPU:** 0.12 % (still) / 0.13 % (moving) of a PC core per voice (`--bench`), lighter than the DX7 (0.15 %). Miyoo Mini estimate 9.1 %.
- **Level:** peak 0.52 on its first sound (Pulse Lead) at 220 Hz, 2.6 dB under the DX7 (0.70); its RMS (0.49) matches GAME BOY's square (0.52). The 16 presets peak 0.41–1.10 at 220 Hz (scratch render at 55, 220 and 880 Hz; the decays at 12.5 % duty are the highest).
- **Built ahead:** nothing (the 2A03 is mono).
- **Not proved:** no render against another NES emulator (Mesen, NSFPlay). Not compiled with GCC or Clang here (libgme's own files; the adapter uses nothing MSVC-only).

### 138 AY-3-8910 (`ay8910`)

- **Source:** ayumi, Peter Sovietov, commit `07c08b4874c359169e4a028edf73f046d8b763e2`, **MIT** (its LICENSE read in that commit), `ayumi.c` / `ayumi.h` unchanged in `upstream/`. One folder plays both chips: the AY-3-8910 (ZX Spectrum 128, Amstrad CPC, MSX) and the YM2149 (Atari ST; 32 envelope steps and its own DAC curve).
- **Port:** one chip per voice (23 KB, mostly ayumi's FIR and DC buffers), channel A played; B and C set silent. ayumi runs the chip at clock / 8, interpolates and decimates to 48 kHz itself through the measured AY or YM DAC levels. `ayumi_build.cpp` compiles `ayumi.c` as C++ inside namespace `tw_ayumi` (its `update_envelope()` isn't static) and adds `ayumi_process_left()`, a copy of `ayumi_process()` for one side only (the voice is mono): 1.0 % → 0.82 % of a core. ayumi's own DC remover (a 1024-sample moving average, a comb) isn't used; the same pre-charged 4 Hz DC blocker as GAME BOY is (a gated level starts at half its height, a repeating envelope at its mean). Pitch: the 12-bit tone period from `hz` on every render; the envelope period either fixed or from the note (×1, ×½, ×¼, ×2; a triangle shape's cycle is two slopes).
- **Trap found:** ayumi tells its envelope's `hold_top()` and `hold_bottom()` apart by address, and both are empty: MSVC's identical-code folding (`/OPT:ICF`, on in Release) merged them, so every one-shot decay jumped back to full level at its end. `synth.cmake` compiles `ayumi_build.cpp` with `/Gy-` on MSVC (no COMDATs to fold); GCC and Clang keep distinct addresses for address-taken functions.
- **Controls:** macros A Noise (the noise period ±16), B Envelope (Fixed: the envelope time ±16 steps; following the note: the envelope detuned ±6 % against the tone, the "sync buzz" phasing), C Volume (×0..2; with the envelope on the envelope sets the level, as on the chip); centre = as stored. Knobs: Chip (AY-3-8910 / YM2149), Mixer (Tone, Noise, Tone + noise, Envelope only), Volume, Envelope (Off / On), Env shape (the eight distinct shapes, drawn), Env pitch (Fixed, Note, Note -1 oct, Note -2 oct, Note +1 oct), Noise period (shown); Env time (32 steps, 2 ms to 3.3 s a slope) and Clock (ZX Spectrum 1.77 MHz, Atari ST 2 MHz, Amstrad CPC 1 MHz, MSX 1.79 MHz) (hidden). Writing the shape restarts the envelope (only when it changes, as on the chip).
- **Left out:** channels B and C (one per voice: the shared noise and envelope are per voice here, so two voices don't fight over them as on the chip), the I/O ports, the stereo panning (ACB / ABC is a mix setting).
- **Presets:** 16, Spectrum / CPC / Atari ST style: Square Lead, Buzz Bass, Sync Buzz, Triangle Bass, Pluck, Tremolo, Swell, Noise Hat, Snare, Kick, Noise Wind, Atari Buzz, Atari Lead, Saw Up Bass, CPC Lead, MSX Bell. Not tuned by ear yet.
- **CPU:** 0.78 % (still) / 0.77 % (moving) of a PC core per voice (`--bench`), the heaviest of batch 3: about 5× the DX7 (0.15 %), above MD (0.66 %), under Rings and Elements (0.9–1.9 %). Miyoo Mini estimate 54 % (one voice fits). The cost is ayumi's quality path (8× oversampling, cubic interpolation, a 192-tap FIR). If a handheld needs it lighter: ayumi at 24 kHz and a 2× upsample would halve it, losing the top octave (not done).
- **Level:** peak 0.49 on its first sound (Square Lead) at 220 Hz, 3.1 dB under the DX7 (0.70); its RMS (0.40) a little under GAME BOY's and NES's squares. The 16 presets peak 0.28–1.03 at 220 Hz (scratch render at 55, 220 and 880 Hz): the envelope-as-waveform sounds (Buzz Bass, Sync Buzz, Kick) are spiky through the AY's exponential DAC.
- **Built ahead:** nothing (mono; ayumi's stereo panning is there for later, at twice the cost).
- **Not proved:** no render against another AY emulator (MAME's, Ay_Apu); ayumi is the reference most AY players use. Not compiled with GCC or Clang here (`ayumi.c` builds as C on both; the C++ build and the namespace are ours and use nothing MSVC-only).

### 139 SN76489 (`sn76489`)

- **Source:** emu76489 1.24, Mitsutaka Okazaki, commit `bf4ac14ac580d6276341b3b821636d2c1d1b3c52`, **MIT** (its LICENSE read in that commit), `emu76489.c` / `.h` unchanged in `upstream/`. `emu76489_build.cpp` compiles the C file as C++ inside namespace `tw_emu76489`.
- **Port:** one chip per voice (256 bytes: the chip is its state), set up as `SNG_new()` does but in the voice (no malloc). Tone 1 plays the note, or the noise does; tone 2 can double the note detuned (Master System tunes do this); tone 3 stays silent and, in the noise's Note mode, drives the noise at the note (the tuned-noise trick: periodic noise loops 16 shifts, so its pitch is clock / 256n; white noise shifts at 32× the note). emu76489's quality mode steps the chip at clock / 16 and averages down to 48 kHz (its own one-pole smoothing per channel). The same pre-charged 4 Hz DC blocker as the other chips (a tone or white noise is on half the time, periodic noise one shift in 16). Pitch: the 10-bit period from `hz` on every render. The chip has no envelope: the 16 levels of 2 dB are the whole of its dynamics.
- **Controls:** macros A Noise (following the note ±12 semitones, or the fixed rate ±1), B Detune (the second tone ±25 cents; from Off it turns the second tone on), C Volume (±8 steps of 2 dB); centre = as stored. Knobs: Channel (Tone / Noise), Volume, Noise type (Periodic / White), Noise pitch (Note (tone 3), High, Mid, Low), Detune (Off, 2–50 cents) (shown); Clock (NTSC 3.58 MHz, PAL 3.55 MHz, BBC Micro 4 MHz) (hidden). With the second tone on, each tone is 6 dB down, so the pair is as loud as one.
- **Left out:** the Game Gear's stereo register (mono output), the chip variants' noise taps (emu76489 has the Master System's; the BBC Micro's SN76489 differs a little), save / load state.
- **Presets:** 14: Square Lead, Detuned Lead, Chorus Pad, Soft Square, Periodic Bass, Buzz Lead, Tuned Noise, Noise Hat, Noise Snare, Noise Rumble, Periodic Hum, PAL Lead, BBC Beep, BBC Chorus. Not tuned by ear yet.
- **CPU:** 0.26 % (still) / 0.27 % (moving) of a PC core per voice (`--bench`), under DCO POLY (0.33 %), 1.7× the DX7 (0.16 %). Miyoo Mini estimate 19 %.
- **Level:** peak 0.48 on its first sound (Square Lead) at 220 Hz, 3.3 dB under the DX7 (0.70), its RMS (0.44) beside the other chips' squares. The 14 presets peak 0.15–1.04 at 220 Hz (scratch render at 55, 220 and 880 Hz; the periodic-noise bass, a 1-in-16 pulse, is one-sided and the highest).
- **Built ahead:** nothing (the Game Gear's stereo is there in the core for later).
- **Not proved:** no render against another SN76489 emulator (MAME's, Maxim's SMS Power core). Not compiled with GCC or Clang here (`emu76489.c` builds as C on both; the C++ build and the namespace are ours and use nothing MSVC-only).
