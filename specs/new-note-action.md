# New Note Action, voice capacity and the tail cap

Written 2026-12-20 from three roadmap items: "New Note Action (Impulse Tracker style)", "Voice capacity setting"
and Optimisation 11 "Voice cap on tails" (agreed 2026-11-19 and 2026-11-22). Decisions made here by the spec
writer, open to the user's review.

## Goal

Today each track has one voice (`SONG_SAMPLE_VOICES = 8`, `audio-defs.h`): a new note cuts the one before it.
Pads, cymbals and piano chords can't ring over the next note. New Note Action lets the old note go on in a
**background voice** (a "tail") while the new one starts, as in Impulse Tracker and the M8's instrument "NNA"-like
behaviour on the Polyend Tracker's sampler. The voice capacity setting decides how many tails a device can afford;
the tail cap ends inaudible tails first.

## Controls

### INSTRUMENT: two rows

| Row | Values | Default | What |
|---|---|---|---|
| `NNA` | CUT / OFF / FADE / CONT | CUT | What this instrument's note does when the next note starts on its track. CUT is today. OFF plays its release (envelope release, or the synth's own release if it `ownsRelease`). FADE fades it out over the FADE time. CONT keeps it playing as it was. |
| `DUP` | -- / CUT / OFF / FADE | -- | What a ringing tail of the **same note** on the same instrument does when that note plays again. `--` = nothing special. Stops hi-hats and repeated pad notes piling up. |

A FADE time row is not added: FADE uses a fixed 120 ms fade (the same anti-click fade length class the engine uses
for stop fades, rounded up so it is heard as a fade). Edited with A + Left/Right like every row; A+B resets.

The rows sit under the existing envelope rows on INSTRUMENT (sampler, SoundFont and synth instruments alike).
External MIDI instruments don't show them (the synth on the other end decides).

### Phrase command `NNA xy` (code `0x84`, `command-codes.md`)

- `x` acts on the tails already ringing on this track: 0 leave, 1 cut, 2 release, 3 fade.
- `y` overrides this note's instrument NNA: 0 use the instrument, 1 CUT, 2 OFF, 3 FADE, 4 CONT.
- `NNA 00` does nothing. Values outside these read as 0.
- Works in tables (row's x acts at that tick).
- `OFF` and `KIL` keep acting on the **current** note only, as today. To cut the tails too: `NNA 10`.

### SETTINGS: `VOICE MODE` (MONO / POLY)

Decided 2026-12-21; replaces the earlier VOICES steps (NORMAL / MORE / MOST). A device row in SETTINGS > AUDIO,
saved in `settings.json`, never in the song.

| Value | What it does | Tails | Default on |
|---|---|---|---|
| MONO | One note at a time per track, exactly like the M8: a new note cuts the one before it. NNA acts as CUT (OFF and FADE still play the release/fade on the main voice until the next note starts). Costs no extra CPU. | 0 | every device |
| POLY | Notes can ring on after a new one starts, as on other trackers that have polyphony: NNA, chords on synths and layers all work. Costs CPU for each ringing voice. | up to 24 (8 on Android) | never by default: only when the user turns it on, by hand or by saying yes to the pop-up |

MONO is the default everywhere (the user's decision, 2026-12-21). POLY comes on only when the user turns it on. The row's help says it plainly: "MONO: one note per track, like the M8.
POLY: notes can overlap (NNA, chords on synths, layers). Uses more CPU." The preview voice is always extra. A row
change applies at once (voices are pre-made, see Real time).

**The pop-up (only for features that truly need POLY).** When the user turns on something that does nothing in MONO
while the device is in MONO, a box asks `THIS NEEDS POLY VOICES. SWITCH TO POLY?`: A switches the setting and keeps the
change, B keeps MONO and cancels the change. It shows for: an instrument NNA other than CUT, a LAYER, and typing
`CHD`/`CH2`-`CH4` on a row whose instrument is a synth that is not a chord engine. Never for anything that works in
MONO, and never switched silently. Loading a song does not ask: a song that wants POLY plays correctly but shorter
in MONO, and PERFORM shows `MONO: TAILS OFF` in its CPU tile so nobody wonders.

## Screens

- INSTRUMENT: two rows. MIXER and SONG unchanged.
- PERFORM: its per-track CPU tile counts the track's tails in its number, and shows a small `+n` for live tails.
- Help: NNA in the PHRASE command list with its FX helper line.

## The tail cap (Optimisation 11)

When a new tail is needed and the pool is full:
1. first end any tail already below −80 dB (the same "below hearing" level as the silent-voice rule, measured
   before volume), quietest first;
2. else end the quietest tail with a 5 ms fade (no click).
Nothing audible is shortened by rule 1. Rule 2 shortens the quietest sound, as Impulse Tracker does.

## File format and version

- Instrument: `nna` and `dup` fields, saved only when not default.
- `NNA` command: code `0x84` (`command-codes.md`).

## Platforms

- Every device starts in MONO, so no change in CPU and no change in sound for existing songs. A user can choose
  POLY on any device (on a handheld, a strong one such as the RG505 at full speed).
- Android and Windows: cost grows with tails actually ringing; PERFORM's PEAK meter shows it.
- Memory: a tail is a full `Voice` (sampler, synth, SoundFont state). 24 tails ≈ 24 × today's voice size, made once
  at start.

## Real time

- All tail voices are allocated at start for the POLY size, so changing `VOICE MODE` never allocates. The row only
  changes how many the allocator may use (an atomic int read once per block).
- Handing a note to a tail is a move of state between pre-made voices on the audio thread, no allocation.
- SoundFont tails: TinySoundFont already keeps releasing notes alive per channel; NNA OFF on a SoundFont is a plain
  note-off, CONT sends no note-off. The tail count for SoundFonts is TinySoundFont's own voice list (capped at
  start), counted against the same setting.
- The mix sums tails after the track's main voice in a fixed order (track, then tail age), so renders are
  deterministic. Tails go through the same track fader, sends and instrument rack copy as their track.
- Synth voices on spare cores (`synth-cores.md`) treat a tail as one more synth voice on the work list.

## Renders and exports

Renders, stems and resample use the device's `VOICE MODE`? **No:** renders always use POLY, so a song renders
the same on every device. Live playback in MONO may differ from the export; the manual says so.

## Owns / doesn't own

- Owns: NNA, DUP, the tail pool, the `VOICE MODE` setting and its pop-up, the tail cap.
- Doesn't own: chords (a CHD chord stays inside one voice, `sampler-voice.h` chord playheads); Layer instrument
  (`layer-instrument.md` counts its layers against this pool); Synth voices on spare cores (`synth-cores.md`).
- Needed by: Chords on synths beyond the chord engines.

## Tests

- Every existing golden renders bit for bit the same (default CUT, no tails).
- Host checks: CONT keeps a sine ringing under the next note; OFF plays the release; FADE reaches silence in
  120 ms; DUP CUT stops a same-note tail; `NNA 10` cuts tails; the cap ends a −80 dB tail before a loud one.
- A render in MONO and in POLY gives the same file (renders use POLY). The pop-up shows only for the three features
above, and B leaves the song and the setting unchanged.

## Help

- SELECT help for `NNA`, `DUP` (INSTRUMENT) and `VOICE MODE` (SETTINGS, with the pop-up text) in `help_text.h`.
- `NNA` FX helper line in `fx_helper.h`; manual rows for the command, the instrument rows and the setting, and a
  short "notes that ring on" section.

## Choices made while building *(default)*

- **Rows:** NNA and DUP share one row, after VOL / TSP / PAN (last in the flat list, so no saved cursor moves).
- **A tail keeps** its own table running, its tuning and its whole chord. It follows its track's fader and sends.
- **Limit:** tails and the extra notes of POLY chords share the 24 (8 on Android). The quietest tail always goes
  first, which takes the ones below -80 dB before any other. Its level is measured after the note's own volume and
  envelope, before the track fader (a SoundFont's: after the fader).
- **SoundFont tails** have a voice and a MIDI channel of their own past the lanes, counted against the same limit.
- **`NNA xy`:** `x` in a table acts at the next audio block, at most about 5 ms late. `y` on a row without a note does
  nothing. Notes repeated by RPT or ARP keep the row's `y`. It sits in the effect picker's NOTE group.
- **Pop-up:** the box chords already use, `NEEDS POLY VOICES. SWITCH?`. The phrase command's `y` never opens it.
- **`MONO: TAILS OFF`** shows on PERFORM while a sounding note's NNA would let it ring on, not from a scan of the song.
- **`.pti`** presets carry NNA and DUP.

## Out of scope

- Per-note voice stealing priority, more than 24 tails, NNA for external MIDI instruments.
- Impulse Tracker's "past note" volume envelopes.
