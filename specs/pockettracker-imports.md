# PocketTracker imports: new commands, filters, DX7

Agreed with the user on 2026-12-07. Source: conanizer/pockettracker (git remote `pockettracker`), ported by hand. Never remove or change one of our features to take theirs.
Opening PocketTracker songs (the converter) was dropped on 2026-12-23; `songcore/pocket_tracker_import.h` still has it.

## Goal

Take PocketTracker features that need a song-format change, and take their DX7 engine work as the start of our planned "DX7 from Dexed" model.

## Features

- **LEG (legato, from 4e238ecf):** a note that carries on the one still sounding, and chords that slide. In ours it gets command code **0x43**.
- **Command bypass (from 0c2bece4):** switch a phrase or table command off without deleting it. Uses R+B on PHRASE and TABLE, which does nothing in ours today.
- **FILTER LD, K35, NT (from fcf75ba3):** three more filter types on the same row. Our BP stays as it is.
- **DETUNE:** ours stays ±8 semitones in 1/16 steps (their ±1 semitone range would lose our range). Their finer steps are already covered by our FIN.

## DX7

PocketTracker's FM type uses msfa, the engine our roadmap item "Synth: DX7 from Dexed" names, plus patch readers and 467 factory patches. We take their engine integration, patch readers and factory patches, but as **a Studio model** named DX7, beside FM SYSEX, as the roadmap item says, not as a separate instrument type. Nothing of FM SYSEX changes. The item's other parts (operator editing on the Advanced page, the MARK I and OPL engines) stay on the roadmap if their code doesn't already have them. The licences (msfa Apache 2.0, plus the patch sources) go in THIRD-PARTY-NOTICES.

## Help

- **SELECT help:**
  - LEG in `fx_helper.h`;
  - bypass (R+B) on PHRASE and TABLE;
  - LD, K35 and NT on the FILTER row;
  - the DX7 model in `studio_help.cpp`.
- **Manual:** sections in `source/docs/manual-en.md` for LEG, bypass, the filters and DX7.

## Out of scope

- Their MACRO type, OTT, EQ and DRIVE redesigns, their ms envelopes, and the HINTS panel.
- Opening or writing PocketTracker songs.
- TMB and CLR.
