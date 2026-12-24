# ROM banks and preset names (PICO D5, PICO M1)

Agreed with the user on 2026-12-22/23. Builds on `rom-files.md`.

## Goal

The D-50 and M1 copies show their historical sound names and take new SysEx dumps the way the hardware does:
loaded at once, added beside what is there, never replacing it.

## Behaviour

- **Names:** the sound knob shows the number and the name, as the hardware's display: D5 `11 Fantasia` (64 per
  bank, 11..88; name = 18 characters at byte 384 of each 448-byte patch, the D-50's own character code), M1
  `00 Universe` (100 per bank; name = bytes 0-9 of each 143-byte program). Names come from whichever bank is
  picked; before the ROMs load, numbers only.
- **Banks:** one SysEx dump = one bank. A = the factory dump (`PND50-00.syx`, `M1preld.syx`; with no D-50 dump,
  upstream's 8 built-in patches), then B, C... up to P in the order the files arrived (file time, then name), so
  a song's letter stays put. The **Bank** knob (the synth's last control) picks one; the Bank knob shows
  `A PND50-00`. A file already loaded (same bytes) is never added twice. Nothing is replaced or removed.
- **First import vs later:** the first load installs the PCM, OS and tables for good; later LOAD ROMS runs only
  add banks. New banks play at once, no restart.
- **Safety:** banks live in append-only storage (fixed array of pointers + a published count, release/acquire),
  never freed or changed after publishing, so the audio thread and the UI read them while the loader adds more.
  No lock, allocation or file I/O on the audio thread. Notes already playing keep their bank; a bank or sound
  change starts with the next note (as a new patch always has).
- **Songs:** a song stores bank + sound as two control bytes. A bank that isn't loaded plays (and is shown as)
  bank A. Every byte read from a `.syx` is range-checked; an M1 dump must have plain-ASCII program names.
- **Preview:** auditioning a Studio synth plays at full velocity with VOL as plain volume.

## Platforms

The same code for the Lab on every platform. The main app does not load ROM synths yet; when it does, it uses
the same loaders.

## Out of scope

- Cards: their own specs, [m1-cards.md](m1-cards.md) and [d50-cards.md](d50-cards.md).
- Replace or Add on load, one joined list, more than 16 banks (dropped by the user, 2026-12-24).
- M1 Combis; playing a SysEx dump's own reverb types 17-32 (a card image's do play: [d50-cards.md](d50-cards.md)).
- Named presets list (the 16 presets keep "Patch 11" / "Program 00"; the knob shows the names).

## Help

- `native/studio/synth_help.cpp`: Bank and Patch/Program help for ROM synths; the Velocity macro's help.
- `source/docs/manual-en.md`: PICO D5 and PICO M1 section, velocity on the Lab's hardware copies, preview.
