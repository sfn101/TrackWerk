# Drum kit instrument

Written 2026-12-20 from the roadmap item "Drum kit instrument" (agreed 2026-12-05). Decisions made here by the
spec writer, open to the user's review.

## Goal

One instrument where each note plays a different synthesized drum, so a whole kit sits on one track, as a slice
kit does for samples and as the M8's and Polyend's drum machines group their sounds. Built only from drum engines
we already have or build: Plaits KICK, SNARE and HI HAT, and the Lab's ANALOG CLAP, ANALOG PERC, SHAKERS and the
Sophie metallic percussion when they move into the app.

## Decisions

- **A new instrument type KIT**, 16 pads. Note C-4 plays pad 1, C#4 pad 2 … D#5 pad 16 (the same "note picks the
  slice" rule as slice mode, so drum phrases written for a slice kit work). Notes outside play nothing.
- **Each pad is a small synth setting, not an instrument:** model (one of the drum engines), tune, decay, level,
  pan, and the model's two most useful knobs (its macros A and B). No envelopes, MODs or rack per pad: the kit has
  one of each, as every instrument does. This keeps a kit cheap and keeps "sound → movement → effect" in order.
- **One voice:** a kit is monophonic per track like every instrument today, except that the closed and open hi-hat
  share a **choke**: pads marked `CHOKE` cut each other (the classic 808/909 hi-hat rule). With tails on
  (`new-note-action.md`), a kit's previous hit rings as a tail unless both pads are in the choke group.
- **ROLL:** on a pad, A on `ROLL` picks new random values for that pad within musical ranges (tune ±7 semitones,
  decay, the two knobs), seeded from the song's random generator so undo is a plain value undo. Idea from
  MimmlMomml (closed source: idea only).
- Kits save and load as `.pti` presets like any instrument; factory kits: 808, 909, CR-78-like, LO-FI, from the
  Plaits drums only so they work from the first release.

## Controls

INSTRUMENT, TYPE = KIT. Top: `PAD` (01-16, also follows the last note played when `FOLLOW` is on), then the pad's
rows: `MODEL`, `TUNE`, `DECAY`, `KNOB A`, `KNOB B`, `LEVEL`, `PAN`, `CHOKE` (-- / 1 / 2), `ROLL`. Below: the
kit's VOL, PAN, filter and envelope as for any instrument.

- A+Left/Right changes; B+Left/Right on `PAD` steps pads (B+Left/Right already means "next item" on INSTRUMENT,
  here the next pad, and the help says so); A+START plays the pad.
- Phrase commands that act on the voice (VOL, PAN, PIT, CUT, sends, the rack commands, CHA, RPT) act on the hit.

## Screens

INSTRUMENT only. INST POOL shows `KIT`. Drumlab can use a KIT instrument per lane like any instrument.

## File format and version

- Instrument `type: "KIT"`, `pads: [16 × {model, tune, decay, a, b, level, pan, choke}]`, only non-default pads
  saved. A song or `.pti` with a KIT saves with the next format number, `minReader` raised. Upstream cost: silent
  there.
- Pad models are synth numbers from the synth registry; a model missing in this build plays silence and the pad
  shows `MISSING SYNTH`, the same rule as for synths.

## Platforms

A kit costs one drum engine at a time per track (plus tails), the same as one drum synth today. Plaits drums are
light on every handheld.

## Real time

- Each pad's engine state is pre-made when the kit is loaded (one engine object per pad that has a model), on the
  UI thread; a hit switches which object renders, no allocation.
- Changing a pad's MODEL builds the new engine off the audio thread and swaps it in, as Studio does today when the
  synth model changes in the app (not the Lab's audio-thread placement-new, `synth-build-notes.md` "Open core items").

## Owns / doesn't own

- Owns: the KIT type, pads, choke, ROLL, factory kits.
- Doesn't own: the drum engines (synth registry and `synth-candidates-2026-12.md`), Drumlab's per-step chance,
  ratchets and pitch (`drumlab-step-fx.md`), the Layer instrument (`layer-instrument.md`).

## Tests

- A KIT pad with a Plaits KICK at default renders bit-identical to a P KICK synth instrument with the same values.
- Choke: an open hat cut by a closed hat ends within the anti-click fade.
- ROLL with the same seed gives the same values.

## Help

SELECT help for every row and the type, ROLL and CHOKE; `studio_help.cpp` lines where the pad models are named;
manual "Drum kit" section; factory kits in the presets list.

## Out of scope

- Samples on pads (slice kits do that), per-pad MODs and racks, more than 16 pads, velocity layers.
