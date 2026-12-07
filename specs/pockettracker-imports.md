# PocketTracker imports: new commands, filters, PocketTracker songs, DX7

Agreed with the user on 2026-12-07. Source: conanizer/pockettracker (git remote `pockettracker`), ported by hand. Never remove or change one of our features to take theirs.

## Goal

Take four PocketTracker features that need a song-format change, open PocketTracker songs correctly, and take their DX7 engine work as the start of our planned "DX7 from Dexed" model.

## Features

- **LEG (legato, from 4e238ecf):** a note that carries on the one still sounding, and chords that slide. In ours it gets command code **0x43**. PocketTracker uses 0x40, which upstream's PRB already holds, and keeps 0x41/0x42 for TMB/CLR, so those stay free in case we take them later.
- **Command bypass (from 0c2bece4):** switch a phrase or table command off without deleting it. Uses R+B on PHRASE and TABLE, which does nothing in ours today. Saved the way PocketTracker saves it, so their files read natively.
- **FILTER LD, K35, NT (from fcf75ba3):** three more filter types on the same row. Our BP stays as it is: their narrower BP would change old songs.
- **DETUNE:** ours stays ±8 semitones in 1/16 steps (their ±1 semitone range would lose our range). Their finer steps are already covered by our FIN. A PocketTracker format-2 DETUNE is converted into ours on load, as closely as our steps allow.

## Who made a song file

- Has `minReader`: TrackWerk DX (or our fork before the split). Opened as today.
- Has no `minReader` but has `kidBunkaStudio`: upstream TrackWerk, which has written that section since its first source (2026-11-09). Opened as today, with no conversion.
- Has neither: PocketTracker. Opened through a conversion:
  - LEG 0x40 becomes our 0x43;
  - DETUNE is converted when their `version` is 2 or more;
  - filter types are mapped to our numbers wherever they differ.
  - Anything we can't play (their MACRO or FM instrument types, their envelope times in ms) is left at our defaults and listed in the load report.
- The conversion lives only in memory. The original file isn't changed until the user saves. On the first save of a converted song, a warning says it will be saved as a TrackWerk DX song, which PocketTracker can't fully read; the user confirms, or picks SAVE AS.

## File format

- Song format 3 becomes **4**, with `minReader` 4. Instrument format 1 becomes **2** (`.pti` with the new filter types or bypassed table commands).
- **What it costs:**
  - Older TrackWerk DX builds refuse files saved with the new format.
  - Upstream and PocketTracker don't check `minReader`. Upstream ignores LEG, bypass and the new filters; PocketTracker reads our LEG 0x43 as unknown.

## DX7

PocketTracker's FM type uses msfa, the engine our roadmap item "Synth: DX7 from Dexed" names, plus patch readers and 467 factory patches. We take their engine integration, patch readers and factory patches, but as **a Studio model** named DX7, beside FM SYSEX, as the roadmap item says, not as a separate instrument type. Nothing of FM SYSEX changes. The item's other parts (operator editing on the Advanced page, the MARK I and OPL engines) stay on the roadmap if their code doesn't already have them. The licences (msfa Apache 2.0, plus the patch sources) go in THIRD-PARTY-NOTICES.

## Help

- **SELECT help:**
  - LEG in `fx_helper.h`;
  - bypass (R+B) on PHRASE and TABLE;
  - LD, K35 and NT on the FILTER row;
  - the DX7 model in `studio_help.cpp`;
  - the PocketTracker save warning.
- **Manual:** sections in `source/docs/manual-en.md` for LEG, bypass, the filters, DX7, and opening PocketTracker songs.

## Out of scope

- Their MACRO type, OTT, EQ and DRIVE redesigns, their ms envelopes, and the HINTS panel.
- Writing PocketTracker's format.
- TMB and CLR.
