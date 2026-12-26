# Redundant envelopes inside the synths (report, 2026-12-26)

**Status: a report only, nothing is changed.** To decide with the Synth Studio redesign (item 25).

**The rule the user wants:** the instrument's volume envelope (a MOD on VOL) is in charge. A synth's own envelope that does the same job is replaced by it, and the app translates each preset's envelope into the instrument's. An inner envelope that does something else (filter, pitch, FM operator) stays, as an option in ADVANCED.

**Today it isn't so.** The two envelopes multiply. [studio-redesign.md](studio-redesign.md) says a synth's own envelopes stay on its pages; this rule would change that line. Read from the code and the knob names, not by ear.

## Redundant: a plain loudness envelope

| Synth | Its knobs | Note |
|---|---|---|
| MD MINI (the Minimoog) | Loud attack, decay, sustain | The Decay switch also sets the release. Its filter contour stays |
| OB POLY | Attack, Decay, Sustain, Release | Filter envelope stays |
| VECTOR | Attack, Decay, Sustain, Release | Filter and mix envelopes stay |
| JX10 | Attack, Decay, Sustain, Release | Filter envelope stays |
| MONK | Attack, Decay, Sustain, Release | Off in its default sound |
| PADSYNTH | Attack, Release | |
| MELLOTRON | Attack, Release | |

## Partly redundant: needs a decision

| Synth | Why |
|---|---|
| JUNO-60 | One envelope drives filter and loudness. The filter needs it, so only the loudness half could go |
| SID CHIP | A plain ADSR, but its steps and its "ADSR bug" are the chip's sound |
| 303 | Amp decay and sustain are plain; the accent is tied to them |
| PICO M1, PICO D5, D500 | Loudness envelopes with more stages than ADSR, one per tone: translating loses detail |
| SOLINA | Crescendo and Sustain are the machine's own circuits |

## Not redundant: keep

- FM operator envelopes (DX7, OPL3, OPLL, YM2151, YM2612): they shape the tone.
- Hardware envelopes of the NES and AY chips.
- Decay of struck and plucked sounds (pianos, CLAVINET, SHAKERS, ANALOG PERC, resonators).
- Every filter, pitch and mix envelope.

## What translating would need

1. **Longer times.** A MOD's longest attack, decay or release is 255 ticks: 2.7 s at 120 BPM. Synth presets go beyond (PADSYNTH's release reaches 8 s).
2. **Times in seconds.** MOD times follow the tempo; a synth's don't. The same preset would change with the song's BPM.
3. **Curves.** MOD ramps are straight lines; most of these synths fade on a curve, so a translated preset won't sound identical.
4. **A free MOD slot.** The translated envelope takes one of the instrument's 4.

Suggested order: add seconds and longer times to the MODs, then translate the first table, then decide the second.
