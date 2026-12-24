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

## Next: Replace or Add, and one list (asked by the user 2026-12-24, not built)

- **The question:** when LOAD ROMS finds new program dumps and the synth already has banks, it asks **ADD** or
  **REPLACE** (ADD is highlighted *(default)*). A first load doesn't ask.
  - ADD: as today, the new dumps join the ones there.
  - REPLACE: the new dumps take the place of the old ones. The old dump files move to `ROMS/<synth>/Old/`
    *(default)*; they are not deleted.
- **Essential files** (sound chips, OS, coefficient or program EPROM) are kept in both cases. A pack that doesn't
  hold them changes nothing about them. A pack that holds a valid other version of one uses the new one, and the
  old one moves to `Old/`. A file that fails its check never replaces a working one. In practice only the D-50's
  program EPROM has several accepted versions today; the M1 needs OS Rev 19 and the sound chips have one version.
- **One list:** the sound picker shows every program of every loaded bank in one list, with the bank's name as a
  heading. The Bank and Program knobs stay.
- **No 16-bank limit:** the limit is ours, from storing the bank in one knob byte. Store the sound as a number of
  its own instead.
- **Songs name the bank by its content** (the dump's checksum) and not by its letter, so adding, replacing or
  copying files in another order never changes a song. If that bank isn't loaded, the synth plays bank A, as now,
  and the song says which bank is missing.
- **More dump types:** M1 "all programs" and single-program dumps, besides ALL DATA. Needs real files to check
  against.

## Platforms

The same code for the Lab on every platform. The main app does not load ROM synths yet; when it does, it uses
the same loaders.

## Out of scope

- Sound cards with their own samples (M1 PCM cards, D-50 PCM cards): a larger, separate job. A program made for such
  a card can load, but its card samples are missing.
- M1 Combis; D-50 cards' own reverb ROM types beyond what a dump carries.
- Named presets list (the 16 presets keep "Patch 11" / "Program 00"; the knob shows the names).

## Help

- `native/studio/synth_help.cpp`: Bank and Patch/Program help for ROM synths; the Velocity macro's help.
- `source/docs/manual-en.md`: PICO D5 and PICO M1 section, velocity on the Lab's hardware copies, preview.
