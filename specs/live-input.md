# Live audio input on a track

Written 2026-12-20 from the roadmap item "Live audio input on a track" (agreed 2026-11-19). Decisions made here by
the spec writer, open to the user's review.

## Goal

Play a mic, a guitar or a synth plugged into the device through a track in real time, with that track's
instrument rack, fader, sends and track rack: sing over the song, run a hardware synth through the delay, play
guitar through the track's drive. Today input only goes into a sample (the recorders: SDL capture on Windows and
Linux, `shell/linux/sample-recorder.cpp`; Android's recorder), and the Linux recorder has no path to the output on
purpose.

## Decisions

- **An instrument, not a track mode.** A new instrument type **INPUT**. A note of an INPUT instrument opens the
  input's sound on that track until `OFF`, `KIL` or the next note: so a phrase decides when the mic is heard,
  and a held `C-4` with no `OFF` keeps it open for the whole song. Every phrase command that works on a voice
  (VOL, PAN, sends, CUT, DRV, the rack commands) works on it. Pitch commands do nothing (it's live sound).
- **One input, stereo or mono**, chosen on the INPUT instrument: `IN L`, `IN R`, `IN L+R` (mono sum), `STEREO`.
- **Latency is shown, not hidden:** the INPUT instrument page shows the round trip in ms (input buffer + output
  buffer), using the latency display code (`latency-display.md`).
- **Feedback guard:** the first time an INPUT instrument opens on a device with no headphones known (Android
  reports it; desktop can't tell), a box says `USE HEADPHONES: THE MIC CAN HEAR THE SPEAKERS` with A OK / B cancel.
  A gain row starts at −12 dB.

## Controls

INSTRUMENT, TYPE = INPUT. Rows:

| Row | Values | What |
|---|---|---|
| `SOURCE` | the device's inputs | The same device list the recorder uses. |
| `CHANNEL` | IN L / IN R / IN L+R / STEREO | Which input channels. |
| `GAIN` | −24..+24 dB | Input gain, before everything. |
| `GATE` | OFF, −70..−30 dB | Simple noise gate, so an idle mic adds no hiss. |
| `LATENCY` | read only, ms | The round trip. |

Plus the usual VOL, PAN, filter, envelope (attack/release give fade-ins on the open), MODs and instrument rack.
A+START opens the input on the preview voice to test it.

## Screens

INSTRUMENT only. INST POOL shows `IN`. A small input meter in the INSTRUMENT header while the page is shown.

## Platforms

| Platform | Input path | Status |
|---|---|---|
| Windows | SDL capture (WASAPI shared), as `recording-windows.md`; ASIO when ASIO output is on (both directions in one driver, lowest latency) | Yes |
| Linux desktop | SDL / ALSA capture | Yes |
| Android | Oboe input stream, opened in the same low-latency mode as output | Yes (asks for the mic permission at first use) |
| Linux handhelds | Most have no input; USB audio interfaces on some | Shown only when the shell reports an input device. Otherwise INPUT is not in the TYPE list. |

CPU is small (a copy and the track's normal chain). Latency is the real cost: Android and SDL shared mode can be
20-40 ms round trip; ASIO and Oboe low latency much less. The manual says so.

## Real time

- The shell's capture callback writes into a lock-free single-producer ring (the `monitor-ring.h` kind used by the
  Linux recorder), made at start; the audio callback reads it. No locks, no allocation, no I/O in either callback.
- Clock drift between input and output devices: the reader keeps the ring around half full, dropping or repeating
  one frame at a time when it drifts (inaudible on voice and guitar). ASIO and Oboe with one device share a clock.
- If the ring runs empty (input stopped, device unplugged) the voice plays silence and the page shows
  `INPUT LOST`; nothing crashes or blocks.

## File format and version

- Instrument `type: "INPUT"` with `source`, `channel`, `gain`, `gate`. The device name is saved; on another
  machine the first input is used and the page shows the saved name greyed.
- A song with an INPUT instrument saves with the next song format number, `minReader` raised (an older app would
  make it a silent sampler). Upstream cost: silent there.

## Renders

An offline render can't hear a live input: INPUT voices render silence in EXPORT, stems and RESAMPLE, and the
export box says `LIVE INPUT IS SILENT IN RENDERS: USE TRACK BOUNCE`. Track bounce (`track-bounce.md`) records it in
real time.

## Owns / doesn't own

- Owns: the INPUT type, the input ring per platform, the feedback box.
- Doesn't own: recording to a sample (the recorders), track bounce (`track-bounce.md`).

## Tests

- Host check with a fake input ring: a sine in comes out on the track at the set gain; the gate closes below its
  level; an empty ring gives silence, not noise.
- Existing goldens unchanged.
- By hand on Windows (mic, ASIO interface) and Android (headset).

## Help

SELECT help for each row and the type, the feedback box and `INPUT LOST`; manual: "Live input" section with
latency and headphones.

## Out of scope

- More than one input at a time, input monitoring outside a track, pitch tracking of the input, iPhone input
  (`iphone-recorder` stays a recorder).
