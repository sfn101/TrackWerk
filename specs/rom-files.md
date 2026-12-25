# ROM files the PicoVintage ROM engines need (batch 12)

**Built: M1 (PICO M1, 173) and D5 (PICO D5, 175).** JV, RD and CM were dropped by the user on 2026-12-20, for being
heavy or not unique (JV another ROMpler beside the M1 and heavier, RD another piano, CM needing both RP2350 cores);
their numbers 174, 176 and 177 stay unused. Their sections below are kept for reference only.

Taken from the engines' own READMEs in `github.com/Michi71/PicoVintageSynthCollection`
(`instruments/PicoFace<name>/README.md`, read 2026-12-08).

TrackWerk never ships or downloads a ROM. The user supplies their own dumps. The Lab's ROM settings
show each file as found or missing, and the default folder is `Documents\TrackWerk\ROMS\<synth>\`.
Where the engine identifies files by content (a checksum), their names don't matter.

## M1 (Korg M1), about 4.3 MB

| File | Size | What |
|---|---|---|
| `IC36.bin`, `IC37.bin`, `IC38.bin`, `IC39.bin` | 512 KB each | PCM waves, low bytes |
| `IC40.bin`, `IC41.bin`, `IC42.bin`, `IC43.bin` | 512 KB each | PCM waves, high bytes |
| `IC30.bin` (an `IC20` or `IC26` dump is the same) | 64 KB | VDF coefficient ROM |
| OS, two halves: `IC32` (even bytes) and `IC23` (odd bytes) | not given | OS Rev 19 tested; found by content; the Plus+1 OS is refused |
| `*.syx`, an ALL DATA dump (normally `M1preld.syx`) | — | Factory programs, combis and drum kits |
| More `*.syx`: ALL DATA (function `50`) or ALL PROGRAM (function `4C`, 100 programs) | — | Extra banks; an ALL PROGRAM dump uses bank A's drum kits |

No checksums are documented.

## D5 (Roland D-50), names don't matter

| ROM | Size | CRC32 |
|---|---|---|
| PCM ROM A (IC30) | 256 KB | `1461C0FB` |
| PCM ROM B (IC29) | 256 KB | `E50599BF` |
| or the combined PCM (late boards) | 512 KB | `E2AED2D9` |
| Program EPROM (IC22): v1.04, 1.06, 1.10, 2.10, 2.20, 2.21, 2.22 | 64 KB | — |
| Optional: D-50 SysEx bulk dumps `*.syx` | — | — |
| Optional: raw memory card images, any name ([d50-cards.md](d50-cards.md)) | 32 KB | — |

Without the SysEx dumps, the engine offers 8 hand-built presets.

## JV (Roland JV-880): dropped 2026-12-20

| File | Size | What |
|---|---|---|
| `jv880_rom2.bin` | 256 KB | Tables and patches |
| `jv880_waverom1.bin` | 2 MB | Waves |
| `jv880_waverom2.bin` | 2 MB | Waves |

## RD (Roland MKS-20 / MK-80), 128 KB each: dropped 2026-12-20

| Machine | Files |
|---|---|
| MKS-20 | Samples `mks20_15179736.BIN` … `mks20_15179741.BIN` (6 files); parameter ROM `mks20_15179757.BIN` |
| MK-80 | Samples `MK80_IC5.bin`, `MK80_IC6.bin`, `MK80_IC7.bin`; parameter ROM `MK80_IC18.bin` |
| Both | Sound-CPU firmware `RD200_B.bin` (8 KB) |

The engine plays packs (`pack_p0.rdp` … `pack_p15.rdp`, about 3.3 MB), which its tools generate from
these ROMs. One machine's files are enough.

## CM (Roland CM-32L), names don't matter: dropped 2026-12-20

| ROM | Size | SHA-1 |
|---|---|---|
| Control ROM v1.02 | 65,536 bytes | `a439fbb390da38cada95a7cbb1d6ca199cd66ef8` |
| PCM ROM | 1,048,576 bytes | `289cc298ad532b702461bfc738009d9ebe8025ea` |

## Where the files go (the Lab, and the app later)

`Documents\TrackWerk\ROMS\` unless Settings > ROMs names another folder. Press **Look again** after adding files.

- `ROMS\M1\`: `IC36.bin` `IC37.bin` `IC38.bin` `IC39.bin` `IC40.bin` `IC41.bin` `IC42.bin` `IC43.bin`, `IC30.bin`
  (or `IC20.bin` / `IC26.bin`), the two Rev 19 OS halves (any `.bin` names, 64 KB each), and the ALL DATA dump
  (any `.syx`, normally `M1preld.syx`). Names in any case.
- `ROMS\D5\`: the two PCM ROMs (or the combined one) and the program EPROM, any names (found by CRC32 / content);
  optional SysEx bank dumps `*.syx` (`PND50-00.syx`, the factory bank, comes first) and raw memory card images, any name.
