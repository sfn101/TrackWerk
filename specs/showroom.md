# Synth showroom tools

The showroom is a page with a 1-minute demo song per Synth Lab model, each made from that one synth. These tools
turn a written score into a finished, mastered song without anyone listening. All three are modes of
`synthlab.exe` (`source/synthlab/showroom.cpp`). They are offline and single-threaded, open no window and no SDL,
and never read or write the Lab's settings (`synthlab.ini`) or anything in `Documents\TrackWerk\SynthLab\`. The
only shared data they read are the user's ROMs in `Documents\TrackWerk\ROMS\`. Audio goes to
`drafts/showroom/` (git-excluded); never commit it.

```
synthlab --catalog <out.json>                  every model, for composers
synthlab --render-song <score.json> <out.wav>  also writes <out>.mp3 and <out>.wav.txt
synthlab --measure <in.wav> [<report.txt>]     the report to the file, else to stdout
```

Build: a separate Lab tree (`-DPT_SYNTH_LAB=ON`, target `synthlab`), as `CLAUDE.md` says. The exe is a GUI
program, so run it from bash (stdout and stderr work when redirected) or read the files it writes.

## Catalog

`--catalog` lists every model the Lab offers: the built-in models 0–127 and the built folder synths (registry and
candidates). FM SYSEX (123) is left out, because it is retired and the DX7 plays its sounds. `skipped` names what was
left out and `count` gives the total (165 today: 127 built-in and 38 folder synths). The file is about 1.6 MB and
takes about 25 s to make; read one model at a time. Each model has:

- `number`, `name`, `synth` (the Lab's merged entry, such as PLAITS), `family`, `group`, `candidate`, `rom` (the
  ROMS subfolder it needs, if any).
- `struck`: it decays on its own. `ownsRelease`: it plays its own release at the note-off. Any other model holds
  while the note is held and then fades over the part's `release`.
- `macros` (A–C: name, help, and named choices where the engine steps them).
- `presets` (index, name, macro values).
- `knobs` (name, group, slot, default, shown or hidden, kind, choices, the value text at 0, at the default and at
  255, help).
- `loudness` (integrated LUFS and sample peak at the default settings, as `--loudness` measures them).
- `cpuPercent` (one voice, on this PC).
- `notes` (the model's section of `specs/synth-build-notes.md`, folder synths only).

`effects` lists the 10 rack effects with their modes, knobs, ranges and defaults.

Not in the catalog: a pitch range per model (no model declares one). Composers should keep to the register the
model's presets suggest and check the result with `--measure`.

## Score format

JSON. One model per song (`model`); any number of parts (at most 16) play it, each with its own preset and knobs.

```json
{
 "title": "DX7 - Late Glass", "model": "DX7", "tempo": 96, "meter": "4/4", "key": "F major",
 "bars": 24, "tail": 3,
 "reverb": {"mode": "PLATE", "knobs": {"DECAY": 150, "TONE": 150}, "return": 0},
 "delay":  {"mode": "PING-PONG", "knobs": {"SYNC": 11, "FEEDBACK": 70}, "return": -3},
 "master": {"fx": [{"effect": "EQ", "knobs": {"LOW": 132}}, {"effect": "COMPRESSOR", "mode": "OTT", "mix": 80}],
            "lufs": -14, "truePeak": -1},
 "parts": [
  {"name": "E.Piano", "preset": "E.Piano 1", "macros": [110, null, null], "knobs": {"Engine": "Mark I"},
   "level": 0, "pan": -0.15, "release": 0.6, "reverb": 0.25, "delay": 0, "tune": 0,
   "fx": [{"effect": "PHASER", "mix": 90, "knobs": {"RATE": 40}}],
   "auto": [{"knob": "A", "points": [[0, 110], [64, 160]]}],
   "notes": [[["A3", "C4", "E4", "G4"], 0, 1.85, 84], ["F2", 0, 1.4, 100], [65, 2.5, 0.5]]}
 ]
}
```

| Field | Meaning |
|---|---|
| `model` | A number or a name from the catalog (`"DX7"`, `"PICO M1"`, `"P VA"`) |
| `tempo` | BPM, 20–400. `meter` (`"4/4"`) sets beats per bar for `bars`; `key` is for information only |
| length | `bars`, or `beats`, or `seconds` (default 60). The song is at least as long as its last note, plus `tail` seconds (default 3, at most 15) for the reverb to ring out |
| `ticksPerBeat` | Optional. When given, note and automation times are in ticks instead of beats |
| `preset` | An index or a name from the catalog (the part after "DX7 / "). The preset's own knob values come with it |
| `macros` | `[A, B, C]`, 0–255, `null` keeps the preset's |
| `knobs` | `{name: value}`: a knob's catalog name, `"A"`/`"B"`/`"C"` or a macro's name, or `"slot:N"`. The value is 0–255, or a choice's name (`"Mark I"`, `"ROM1A"`) |
| `level` | dB. `pan` −1…1 (equal power, centre at unity). `tune` in cents |
| `release` | Seconds to fade (to −60 dB) after the note-off, for models that don't own their release (default 0.3) |
| `reverb`, `delay` | Send amounts 0–1 to the shared buses, taken after the part's fx |
| `fx` | Up to 4 rack effects in order: `effect` (catalog name), `mode`, `mix` 0–255, `on`, `knobs` as `{name: value}` or an array of 4 |
| `auto` | Lines over time for macros or knobs: `{"knob": ..., "points": [[beat, value], ...]}`. Values are held before the first point and after the last; they are applied every 32 samples |
| `notes` | `[pitch, start, length, velocity]`, or `{"p", "t", "d", "v"}`. Pitch is MIDI (60 = C4) or a name (`"C#4"`, `"Bb2"`); a list of pitches is a chord. Start and length are in beats; velocity is 1–127 (default 100) |
| `legato`, `glide` | Part: `"legato": true` makes it mono-legato: a note that starts while the part's last note is still held retunes that voice instead of starting one (no envelope restart). Its pitch moves to the new note linearly in semitones over `glide` seconds (default 0.06; 0 = at once), as the app's LEG command. Touching notes (end = next start) retrigger; overlap them to slide |
| `slide` (note) | `{"p", "t", "d", "slide": true}`: TB-303 slide into this note. The note before it is held until here (the 303's gate stays up) and slides over the part's `glide`; works in any part. OPEN303 also smooths every move with its own `Slide time` knob, so give its parts `"glide": 0` to hear the 303's slide alone |
| `accent` (note) | `{"accent": true}` on the synths with an `Accent` macro or knob (OPEN303, ACID BOX): accented notes get the macro at 255 (OPEN303: the ACCENT pot's full amount) or the knob as set, the others 0. A slid note takes its accent without a retrigger, as Open303's slideToNote: the accent's decay and level change, the envelope does not restart. A model without an Accent control fails the score |

Velocity scales the voice by (v/127)^1.5, because the synths themselves take no velocity. On the DX7, E.PIANO and
others, macro C is the strike's velocity, so set it per part.

## How a song is made

1. **Voices:** every note gets its own `studio::Synth`, the same engine the app plays. Chords and overlaps work on
   every model, mono-designed ones included, because voices are stacked. A 1 ms ramp at the start stops clicks.
   Voices end when they decay, fade out, or 12 s after their note-off.
2. **Part:** mono voices, then level and pan, then the part's rack (`fxrack::Rack`, tempo-synced), then the sends.
3. **Buses:** the reverb rack at MIX 255 returns the reverb alone. The delay's dry signal is subtracted, so only the
   echoes return. `return` sets each bus's level in dB.
4. **Master:** the master `fx` rack (EQ, compressor or OTT, anything from the rack), then gain to the loudness
   target, then a true-peak limiter. The limiter is a lookahead design: 4× oversampled peak detection, about 2.7 ms
   attack and 80 ms release. It runs up to 8 rounds until the integrated loudness is within 0.1 LU of `lufs`
   (default −14) and the true peak is under `truePeak` (default −1 dBTP). The last 20 ms fade out.
5. **Files:** a 48 kHz, 24-bit stereo WAV, an MP3 at 192 kbps (it plays in every browser) and a `.wav.txt` report.
   The report has each part's own loudness and spectrum, the master gain, the deepest limiting (it warns when that goes past
   6 dB), and the `--measure` report of the written file.

The same score always gives the same WAV, byte for byte: one thread, and the Mutable engines' shared noise
generator is seeded at the start. The MP3 encoder needs an ffmpeg with libmp3lame. `SHOWROOM_FFMPEG` names one;
otherwise the first `ffmpeg.exe` on PATH is used. The repo's helper ffmpeg is a remux-only build and can't encode.

## Measure

`--measure` reads a 48 kHz WAV (PCM 16/24/32 or float 32, mono or stereo) and reports:

- Loudness: integrated loudness and maximum short-term loudness (BS.1770-4) and loudness range (EBU 3342).
- Peaks: true peak (4× oversampled), sample peak, crest (peak over RMS) and clipped samples.
- Stereo: correlation, and width (side energy under mid, in dB).
- Silence at the start and end (under −60 dBFS).
- Spectral balance of the mid signal: each band's share of the energy, sub 20–60 Hz, low 60–250 Hz, mid 250 Hz–2 kHz,
  high 2–8 kHz and air 8–20 kHz.

Rough targets for a demo: integrated −14 ±0.5 LUFS, true peak ≤ −1 dBTP, 0 clipped samples, silence at the start
under 0.05 s, crest of 8 dB or more (less means the mix is crushed), and correlation above 0.3.

## Example

`specs/showroom-dx7.json` is a 60 s piece in F major at 96 BPM. An E.piano (preset E.Piano 1, phaser, brightness
automated up for the second half) plays rootless 9th-chord voicings, the bass comes from Bass 1, and the bell lead
from Tubular Bells (ping-pong delay, plate reverb). It renders in 5 s (about 13× real time) to:
−14.1 LUFS integrated, −1.10 dBTP, 0 clipped samples, crest 14.7 dB, loudness range 2.8 LU, correlation 0.79,
spectrum sub 8 % / low 42 % / mid 42 % / high 8 % / air 0.3 %, no silence at the start. The MP3 decodes to
−14.4 LUFS and −1.28 dBTP.

The measurements did their job while it was being written. In the first mix, 35 % of the energy was in the sub band.
The per-part spectrum showed it came from the DX7's Bass 1, which sounds an octave under its note (a 0.5-ratio
operator), so the bass part is written an octave up. Check each part's spectrum line before you trust a register.

## Help

The Lab's own help is unchanged: these modes have no screen, and this spec is their documentation.
