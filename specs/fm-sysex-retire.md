# FM SYSEX retires: the DX7 takes its place

## Goal

TrackWerk keeps one six-operator FM synth for DX7 voices: the DX7 folder synth (model 129). FM SYSEX (model
122) leaves the Studio's lists. A song or instrument preset (`.pti`) that uses FM SYSEX opens with a DX7
instead, playing the same voice.

## What happens at load

When a `.ptp` or `.pti` is read, every instrument whose synth is FM SYSEX becomes a DX7:

- **The voice:** the DX7 gets the exact 128 bytes FM SYSEX was playing, as its own copy (`fmVoice`): a
  built-in voice, a voice from a `.syx` file, or one changed by FM SYSEX's operator knobs (Algorithm,
  Feedback, Op levels, Op on/off).
- **The macros:** Brightness, Envelope and Velocity carry over unchanged. Both synths give them the same meaning.
- **Not carried over:** FM SYSEX's Output tone and Drive knobs. The DX7 has neither.
- **Saving** writes the DX7. The file never goes back to FM SYSEX.

This happens in `songcore::detail::parse_instrument` through `studio::fm_sysex_to_dx7`, so every path that
reads a song or preset gets it. A build without the DX7 folder synth leaves FM SYSEX as it is.

## Sound

The sound is not identical. The DX7 is MSFA, FM SYSEX is Plaits' FM. Measured on the 21 built-in voices,
the DX7 is 2–4 dB quieter (CIRRUS 9 dB), with its own tone. It uses less CPU (14.8 ms against 20 ms per 10 s).

## Screens

- **Studio, Vintage Chips:** lists SID CHIP, DCO POLY and DX7. FM SYSEX shows only in a build without the DX7.
- **Synth Lab:** no longer lists FM SYSEX.

## File format

No new field, and no version change. FM SYSEX songs from older TrackWerk builds open as DX7. Upstream builds
without the DX7 show MISSING SYNTH for such an instrument after it is saved here.

## Help

- `studio_view.cpp` FM SYSEX line, `studio_help.cpp` / `synth_help.cpp`: unchanged. FM SYSEX is still there
  for builds without the DX7.
- `manual-en.md`: the FM SYSEX section says old songs open with the DX7.

## Out of scope

- Deleting FM SYSEX's engine code. It stays for the conversion (its banks and `fm_playing_voice`) and for
  builds without the DX7.
- Matching the old loudness. The instrument's VOLUME is there for that.
