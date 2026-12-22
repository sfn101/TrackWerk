# Instrument effects rack

Agreed with the user in December 2026 (questions Q1–Q8, then the cut from 19 effects to 10 and the commands
question). Written down on 2026-12-20 from that conversation. Built first in the Synth Lab (batch 13), moved
into the app later.

## Goal

A sound's finishing effects belong to the instrument, as in Serum, Vital, Kontakt and the M8: the same
instrument sounds the same in any phrase and saves whole in a `.pti`. The design is modular: **sound**
(synths, samples), **movement** (envelopes, LFOs, MODs), **effect** (this rack). Synths stay dry; an effect
inside a synth that does the same job as a rack effect is dropped in batch 14. One that shapes the sound
in a way the rack can't stays.

## Where it sits

- Signal order: source (synth or sample) → the instrument's own filter, amp and pan → **the instrument
  rack** → the track fader → sends and the Studio rack.
- After the pan, before the track fader.
- **One copy per track:** an instrument that plays on two tracks runs two racks, each with its own state and
  tails.
- Stereo in and out.
- **No CPU once the tail fades:** a slot whose input and tail are silent stops processing until sound
  arrives again.

## The rack

- **4 slots per instrument.** Each slot holds one of the 10 effects or is empty. Slots run in order 1 → 4.
- Each slot has an on/off switch (bypass is bit-exact) and a **MIX** (dry/wet) beside the effect's own
  knobs.
- Every knob is ready to be modulated (a stable parameter id and range), but nothing moves it yet. See
  "Movement" below.
- Saved in the instrument (`.pti`) when it moves into the app. In the Lab, saved with the Lab's settings or
  instrument state, as the Lab already saves synth settings.

## The 10 effects

| # | Effect | Modes | Reuse first |
|---|---|---|---|
| 1 | **Distortion** | soft, tube, hard clip, fold, asymmetric, rectify, bitcrush, downsample, tape | our drive, crush and Warps' fold |
| 2 | **Filter** | low pass, high pass, band pass, notch, ladder, comb, vowel | our filter, DCO POLY's ladder |
| 3 | **EQ** | 3 bands plus tilt | our EQ module |
| 4 | **Compressor** | normal, and multiband "OTT" | the Studio rack's compressor |
| 5 | **Chorus** | chorus, ensemble (Solina/Juno), dimension (wide unison) | PUNCH, Pico's ensemble |
| 6 | **Flanger** | | PUNCH |
| 7 | **Phaser** | | small, ours |
| 8 | **Ring / Shift** | ring modulation, frequency shifter | Warps |
| 9 | **Delay** | mono, ping-pong, dub (darkening feedback), synced to the tempo | PUNCH's echoes |
| 10 | **Reverb** | room, plate, small hall, all light | Mutable's reverb (already in our code) |

- Never a second copy of code we already have. If an existing effect can't be reused as it is, wrap it.
- Each effect's controls: its mode, then 2–4 main knobs and MIX. The **main knob** is the one `FX1`–`FX4`
  move by default: cutoff for Filter, feedback for Delay, drive for Distortion, mix for Reverb (and a
  sensible one for the rest, chosen at build time).
- Light enough for handhelds: 4 slots in use must fit the CPU budget of `specs/heavy-synth-cpu.md`.
- The song's big shared reverb and delay stay as sends. The instrument reverb is a small space that belongs
  to the sound.

## Not in the rack

Vibrato, tremolo/auto-pan, trance gate and auto-wah are modulation (an LFO or envelope moving pitch,
volume, pan or the filter). They belong to the MODs (`specs/synth-envelopes-and-mods.md`), not to the rack.

## Movement (later, at the move into the app)

- **MODs:** every rack knob (MIX and the main knobs of all 4 slots) becomes a modulation target.
- **Commands:** four phrase commands, `FX1`–`FX4`, one per slot. Each moves that slot's chosen knob, by
  default the main one. Tables get them for free, since tables are made of commands. Before taking the
  codes, check they don't collide with upstream's `songcore/effects.h`.
- The Lab plays notes and MIDI files, not phrases, so neither is built in the Lab.

## In the Synth Lab (batch 13)

- A rack panel for the current instrument, in the Lab's existing style: 4 slots, each with an effect picker
  (or empty), on/off, MIX and the effect's knobs. Reorder by moving a slot up or down.
- Lab only for now: no phrase commands, no MODs.
- `--check`: each effect processes sound, bypass is bit-exact, the slot order is respected, a silent slot
  stops processing, and with the rack empty every synth's dump is unchanged.
- `--bench`: cost per effect.

## Out of scope

- Phrase commands and MOD targets (the move into the app).
- Track inserts and the song's send effects.
