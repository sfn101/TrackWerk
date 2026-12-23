# FM SYSEX retires: the DX7 takes its place

## Goal

TrackWerk keeps one six-operator FM synth for DX7 voices: the DX7 folder synth (model 129). FM SYSEX (model
122) leaves the Studio's lists.

## Sound

The two don't sound identical. The DX7 is MSFA, FM SYSEX is Plaits' FM. Measured on the 21 built-in voices,
the DX7 is 2–4 dB quieter (CIRRUS 9 dB), with its own tone. It uses less CPU (14.8 ms against 20 ms per 10 s).

## Screens

- **Studio, Vintage Chips:** lists SID CHIP, DCO POLY and DX7. FM SYSEX shows only in a build without the DX7.
- **Synth Lab:** no longer lists FM SYSEX.

## File format

No new field. Old songs are not converted (no backward compatibility).

## Help

- `studio_view.cpp` FM SYSEX line, `studio_help.cpp` / `synth_help.cpp`: unchanged. FM SYSEX is still there
  for builds without the DX7.
- `manual-en.md`: the FM SYSEX section says the DX7 replaces it.

## Out of scope

- Deleting FM SYSEX's engine code. It stays for builds without the DX7.
