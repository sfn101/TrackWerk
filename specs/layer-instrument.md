# Layer instrument

Written 2026-12-20 from the roadmap item "Layer instrument" (agreed 2026-11-19). Decisions made here by the spec
writer, open to the user's review.

## Goal

One note plays up to three other instruments at once, each with its own transpose and level: a piano with a pad,
a bass doubled an octave down, a supersaw stack, without spending tracks. As ChooChooTracker's Layer type and the
"layer" of hardware workstations.

## Controls

### INSTRUMENT, TYPE = LAYER

A new instrument type next to SAMPLER, SOUNDFONT and EXTERNAL. Its page shows only:

| Row | Values | What |
|---|---|---|
| `LAYER 1`-`LAYER 3` | `--` or an instrument number | The instrument that plays. A layer can't name a LAYER instrument (refused with `NO LAYERS IN LAYERS`). |
| `TSP 1`-`3` | −48..+48 semitones | Its transpose. |
| `LVL 1`-`3` | 00-FF | Its level (FF = as is). |
| `VOL`, `PAN` | as every instrument | Applied on top of each layer's own. |

A+Left/Right changes, A+B clears a layer, R+Right on a LAYER row opens that instrument (as R+Right opens an
instrument elsewhere). A+START auditions the whole layer.

### Phrase commands (`0xC8`-`0xCD`, `command-codes.md`)

- `L1V`, `L2V`, `L3V`: layer 1-3 level for this note, 00-FF.
- `L1T`, `L2T`, `L3T`: layer 1-3 transpose for this note, signed (80 = 0).
- Every other command on the step (pitch, volume, filter, CHD…) goes to all three layers.

## How it plays

- A LAYER note is played as up to three notes, one per used layer, each through its own instrument's voice type,
  envelope, MODs and instrument rack, then summed into the track.
- **Voices:** the first layer uses the track's own voice; layers 2 and 3 use voices from the tail pool of
  `new-note-action.md`. On `VOICE MODE: MONO` (no tails; turning a LAYER on in MONO asks to switch to POLY, see `new-note-action.md`) only layer 1 plays, and PERFORM shows `LAYERS OFF`. This keeps
  handhelds exactly as today unless the user raises the setting.
- NNA of each layer follows its own instrument.

## Screens

INSTRUMENT only. INST POOL shows the type as `LAY`.

## File format and version

- Instrument `type: "LAYER"` with `layers: [{inst, tsp, lvl}]`. A song or `.pti` with a LAYER instrument or an
  `L` command saves with the next format number, `minReader` raised.
- A `.pti` of a LAYER instrument names other instruments by number, which mean nothing in another song: SAVE
  PRESET on a LAYER instrument is refused with `LAYERS NEED THE SONG`. (Presets that carry their parts: out of
  scope.)
- Upstream cost: upstream can't read LAYER; such instruments are silent there.

## Platforms

Cost = the sum of the layers' instruments. Handhelds default to no tails, so only layer 1 sounds there unless the
user switches to POLY.

## Real time

No allocation: layers are voices from the pre-made pool. Starting a layer note writes up to three voice starts in
the same block, in layer order, so renders are deterministic.

## Owns / doesn't own

- Owns: the LAYER type and its six commands.
- Doesn't own: the voice pool (`new-note-action.md`), the Drum kit instrument (`drum-kit-instrument.md`: one note
  picks one sound; here one note plays several).

## Tests

- A LAYER with one layer at TSP 0, LVL FF renders bit-identical to that instrument alone.
- Three layers in POLY: output = the three rendered apart and summed (within float rounding of one add order).
- In MONO only layer 1 is heard.

## Help

SELECT help for each row and the type (`help_text.h`), FX helper lines for the six commands, manual section in
INSTRUMENT.

## Out of scope

- More than three layers, velocity or key splits (a later "zones" idea), layers of layers, presets that carry
  their layers.
