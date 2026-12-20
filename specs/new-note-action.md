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

### SETTINGS: `VOICES`

A device row in SETTINGS > AUDIO, saved in `settings.json`, never in the song.

| Value | Song voices | Tails | Where it's the default |
|---|---|---|---|
| NORMAL | 8 | 0 (NNA acts as CUT, OFF and FADE still play the release/fade on the main voice until the next note starts) | Linux handhelds |
| MORE | 8 | 8 | Android |
| MOST | 8 | 24 | Windows, Linux desktop |

The preview voice is always extra. A row change applies at once (voices are pre-made, see Real time). A song
whose NNA settings want tails on NORMAL plays as CUT; PERFORM shows `TAILS OFF` in its CPU tile so nobody wonders.
No warning box: the song still plays correctly, only shorter.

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

- Instrument: `nna` and `dup` fields, saved only when not default. A song or `.pti` that holds one saves with the
  next format number (song and instrument), `minReader` raised: an older app would play CUT and the song would sound
  different.
- `NNA` command: the next song format number (`command-codes.md`).
- Upstream cost: upstream reads neither; those songs play with today's CUT there.

## Platforms

- Handhelds: NORMAL by default, so no change in CPU and no change in sound for existing songs. A user can choose
  MORE on a strong handheld (RG505 at full speed).
- Android and Windows: cost grows with tails actually ringing; PERFORM's PEAK meter shows it.
- Memory: a tail is a full `Voice` (sampler, synth, SoundFont state). 24 tails ≈ 24 × today's voice size, made once
  at start.

## Real time

- All tail voices are allocated at start for the MOST size, so changing `VOICES` never allocates. The row only
  changes how many the allocator may use (an atomic int read once per block).
- Handing a note to a tail is a move of state between pre-made voices on the audio thread, no allocation.
- SoundFont tails: TinySoundFont already keeps releasing notes alive per channel; NNA OFF on a SoundFont is a plain
  note-off, CONT sends no note-off. The tail count for SoundFonts is TinySoundFont's own voice list (capped at
  start), counted against the same setting.
- The mix sums tails after the track's main voice in a fixed order (track, then tail age), so renders are
  deterministic. Tails go through the same track fader, sends and instrument rack copy as their track.
- Synth voices on spare cores (`synth-cores.md`) treat a tail as one more synth voice on the work list.

## Renders and exports

Renders, stems and resample use the device's `VOICES` value? **No:** renders always use MOST, so a song renders
the same on every device. Live playback on NORMAL may differ from the export; the manual says so.

## Owns / doesn't own

- Owns: NNA, DUP, the tail pool, the `VOICES` setting, the tail cap.
- Doesn't own: chords (a CHD chord stays inside one voice, `sampler-voice.h` chord playheads); Layer instrument
  (`layer-instrument.md` counts its layers against this pool); Synth voices on spare cores (`synth-cores.md`).
- Needed by: IT import (`song-imports.md`), Chords on synths beyond the chord engines.

## Tests

- Every existing golden renders bit for bit the same (default CUT, no tails).
- Host checks: CONT keeps a sine ringing under the next note; OFF plays the release; FADE reaches silence in
  120 ms; DUP CUT stops a same-note tail; `NNA 10` cuts tails; the cap ends a −80 dB tail before a loud one.
- A render on NORMAL and on MOST gives the same file (renders use MOST).

## Help

- SELECT help for `NNA`, `DUP` (INSTRUMENT) and `VOICES` (SETTINGS) in `help_text.h`.
- `NNA` FX helper line in `fx_helper.h`; manual rows for the command, the instrument rows and the setting, and a
  short "notes that ring on" section.

## Out of scope

- Per-note voice stealing priority, more than 24 tails, NNA for external MIDI instruments.
- Impulse Tracker's "past note" volume envelopes (IT import maps them to FADE).
