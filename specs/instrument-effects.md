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
- `RK1`-`RK4` move the main knobs. See "Movement" below.
- Saved in the instrument, in songs (`.twx`) and `.pti`. In the Lab, saved with the Lab's settings or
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
- Each effect's controls: its mode, then 2–4 main knobs and MIX. The **main knob** is the one `RK1`–`RK4`
  move by default: cutoff for Filter, feedback for Delay, drive for Distortion, mix for Reverb (and a
  sensible one for the rest, chosen at build time).
- Light enough for handhelds: 4 slots in use must fit the CPU budget of `specs/heavy-synth-cpu.md`.
- The song's big shared reverb and delay stay as sends. The instrument reverb is a small space that belongs
  to the sound.

## Not in the rack

Vibrato, tremolo/auto-pan, trance gate and auto-wah are modulation (an LFO or envelope moving pitch,
volume, pan or the filter). They belong to the MODs (`specs/synth-envelopes-and-mods.md`), not to the rack.

## Movement

- **MODs: left out.** A MOD belongs to one note and is computed per voice. The rack belongs to the track: it
  works on the sum of that track's notes and on tails that outlive them, so a rack knob has no single MOD value when
  two notes sound, and none after the last one ends. It needs a track-level MOD first.
- **Commands:** four phrase and table commands, `RK1`–`RK4` (`0x85`-`0x88`), one per slot. Each sets that slot's
  main knob, `00`-`FF`; for REVERB that is MIX. The value belongs to the track: Stop, or another instrument
  there, clears it. SLE glides it.
- The Lab plays notes and MIDI files, not phrases, so neither is built in the Lab.

## In the Synth Lab (batch 13)

- A rack panel for the current instrument, in the Lab's existing style: 4 slots, each with an effect picker
  (or empty), on/off, MIX and the effect's knobs. Reorder by moving a slot up or down.
- Lab only for now: no phrase commands, no MODs.
- `--check`: each effect processes sound, bypass is bit-exact, the slot order is respected, a silent slot
  stops processing, and with the rack empty every synth's dump is unchanged.
- `--bench`: cost per effect.

## In the app

- **File:** `"rack"` in the instrument, `[[effect, on, mode, mix, k0, k1, k2, k3], ...]`. Missing = empty; a value out of
  range is refused. No new song format number.
- **Engine:** one rack per track, for synths, samples and SoundFonts, the same live and in a render. Every effect a
  song uses is made on all tracks when the song loads, so notes never allocate *(default)*. When another instrument's
  rack takes a track over, the old tails fade in 256 frames *(default)*.
- **Studio, simple:** RACK is a lower tab between AMP and XY PAD. A line per slot: effect, on, MIX, main knob. REVERB, whose
  main knob is MIX, shows DECAY there *(default)*.
- **Studio, advanced:** a RACK tab before XY PAD, its four parts named by their effects *(default)*. The slot's
  last setting, PLACE, swaps it with its neighbour *(default)*.
- **Samples and SoundFonts:** Studio opens on their rack; choosing a model starts a synth draft as before *(default)*. A
  granular sample has it as the page after its own.
- **Changing the effect** starts it at its own default knobs *(default)*.
- CLASSIC (the earlier themes) has no rack page; its racks still sound *(default)*.

## Help

- `studio_help.cpp`: SELECT on the rack, simple and one slot.
- `fx_helper.h`: `RK1`-`RK4`. `help_text.h`: PHRASE and the table's FX column.
- `docs/manual-en.md`: "RK1, RK2, RK3, RK4" and "The effects rack" under Studio.

## Out of scope

- MOD targets (see "Movement").
- Track inserts and the song's send effects.
