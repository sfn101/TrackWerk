# Ship a sample pack

Written 2026-12-20 from the roadmap item "Ship sample pack" (agreed 2026-12-07, "when development is done").
Decisions made here by the spec writer, open to the user's review.

## Goal

One pack of sounds shipped with the app, chosen for the best size to value: good quality, light enough for
handhelds, enough to make any kind of music (keys, orchestra, world, drums, guitars). Nobody has to hunt for
samples before the first song.

## What goes in

The pack is three parts, so nothing is designed twice:

1. **The built-in SoundFont bank(s)** chosen in `built-in-sounds.md`'s shoot-out (GeneralUser GS, MS Basic, FF14):
   the melodic instruments, played through REAL INSTRUMENTS. That spec owns the choice, the browsing and the
   licences; this one only packages the result.
2. **Drums and one-shots as WAV,** for slicing, Drumlab and the sample editor, where a SoundFont can't go: about
   10 drum kits (acoustic, 808, 909, lo-fi, world percussion), from CC0 sources (VCSL's percussion, user-checked
   CC0 kits). 16-bit 44.1 kHz mono where the source is mono.
3. **The demo songs and their samples** (Sunset Drive, Gymno Flip, PD/CC0), already copied in at first start
   (`ptcontent-check`).

**Decision on the 2026-12-07 candidates:** VSCO 2 CE and VCSL (CC0) are used for the WAV part where a SoundFont
bank lacks a sound (orchestral solo strings, world instruments). The trimmed Salamander Grand Piano is **not**
shipped: `built-in-sounds.md` (agreed 2026-12-08, later) rules out large single-instrument banks; the piano comes
from the chosen bank.

## Size budget

- **Windows, Linux desktop, Android:** the whole pack, at most 80 MB on top of the app.
- **Linux handhelds:** the same pack; SoundFonts load only the chosen instrument (`soundfont-trim.h`), so RAM is
  not the limit; card space is. The PortMaster zip may leave the WAV kits to a second download if it passes the
  port's size limit.
- The Android APK keeps the pack in its assets and copies on first start, as the demo content does today.

## Where it lands

- `Documents/TrackWerk/Samples/TrackWerk Pack/<category>/` for WAVs, copied at first start and never overwritten
  (a user's changed file stays theirs). The SoundFonts stay where `built-in-sounds.md` puts them.
- A `CREDITS.txt` in the pack folder lists every source and licence.

## Controls and screens

None new: the file browser and REAL INSTRUMENTS already reach everything.

## File format and version

None. Songs refer to pack samples by path like any sample; COLLECT copies them as usual.

## Platforms

Every platform; the size rules above.

## Owns / doesn't own

- Owns: the WAV part, packaging, first-start copy, credits.
- Doesn't own: the SoundFont choice and browser (`built-in-sounds.md`), the demo songs (done).

## Help

- Manual: a "Sounds that ship with TrackWerk" section with the categories and the credits file.
- `docs/licenses/THIRD-PARTY-NOTICES.md`: every source (`build-windows.ps1` fails if a notice is missing).

## Tests

- CI checks every pack file is in the credits list and every licence is CC0, PD, MIT or the bank's own allowed
  licence.
- The Windows zip check counts the pack's size against the budget.

## Out of scope

- Downloading packs from the internet inside the app.
- Large single-instrument libraries (the "Stream samples from disk" item is what would make those practical).
