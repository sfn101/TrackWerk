# PICO M1: sound cards

PICO M1 loads the owner's own dump of a Korg M1 **PCM card** (MSC series and third-party cards for the same slot): its multisounds, drum sounds and samples, read the way the M1 reads them. We ship no card data.

## What the hardware does

**Two kinds of card.** *Program cards* (MPC, MCR; front slot) hold programs, combis and kits, the same data as an ALL DATA dump. *PCM cards* (MSC; rear slot) hold samples. A program card's sounds point at the PCM card with the same number. Sources: [card list](https://cdn.korg.com/us/support/download/files/d2bc9ad55e2fec9e5084f522d230cd41.pdf), [overview](https://soundprogramming.net/synthesizers/korg/korg-m1-expansion-cards/), [MAME driver](https://github.com/mamedev/mame/blob/master/src/mame/korg/korgm1.cpp).

**How a program points at the card** ([Korg M1 MIDI manual](https://www.voicecrystal.com/korgm1manual/Korg_M1_Manual.pdf)): oscillator multisound `00-63` hex is internal, `64` and up is card sound 0 and up; in a drum kit, instrument `01-2C` hex is internal, `2D` and up is card drum 0 and up. The [owner's manual](https://dn790009.ca.archive.org/0/items/synthmanual_M1_owners_manual/M1_owners_manual_text.pdf) says to put the right card in the slot; the machine has one PCM slot.

## Card layout

**How it was found.** The user's own M1 OS (Rev 19) was run, read-only, in a small emulator written for this job, with an invented card in the slot. Only the addresses, screen texts and sample-chip settings that came from the invented card were logged. No ROM or card content was copied, and the emulator is not in the repo. "Proven" below means proven by that OS, not by a real card.

Addresses count 16-bit words from the start of the card. The card sits at word `380000` hex of the sample memory.

| Words | Meaning | Status |
|---|---|---|
| 0-2 | `4F4B 4752 000F`: "KORG" low byte first, then 0F. Anything else: no card | Proven |
| 3-7 | Read but not needed; probably the card's name | Inferred |
| 8-9, A | Multisounds: address (low word first), count, at most 50; 7 words each | Proven |
| C-D, E | Drum sounds: address, count, at most 29; 6 words each | Proven |
| 10-11, 12 | Splits: address, count, at most 70; 5 words each | Proven |
| 14-15, 16 | Samples: address, count, at most 100; 7 words each | Proven |

A count over its limit makes the OS stop reading the card there. Each was found by changing one header word at a time and watching which addresses were read next.

The records, as bytes (low byte of each word first), proven by the screen names and by the addresses the OS sent to the sample chip when a key was played:

| Record | Bytes |
|---|---|
| Multisound (14) | 0-1 first split's number; 2 kind (2 = DWGS: its addresses are moved by the sound's number, as inside the M1); 3 split count; 4-13 name |
| Drum sound (12) | 0-1 sample's number; 2-11 name |
| Split (10) | 0-1 sample's number; 2 highest key (included); 3 pan; 4 tune; 5 root key, bit 7 no tracking; 6 level; 7 cutoff; 8 decay; 9 not used |
| Sample (14) | 0-1 tune, 1/128 semitone; 2-4 start; 6-8 loop start; 9 flags, bit 2 = loop; 10-12 end; 13 not used |

Numbers count from 0 within the card's own tables. Splits and samples are the same records as inside the M1, whose meaning PICO M1 already uses. The OS forces every sample address into the card's own half-bank, so only 19 bits count: a card holds at most 512K words (1 MB).

**What the M1 does when the card does not fit the program** (proven):

- No card: a card multisound number N plays **internal** multisound N instead (C01 plays 01). A card drum sound becomes "No Assign": silent.
- A card with fewer sounds: the multisound is silent and its name blank; the drum sound becomes "No Assign".
- A key above a multisound's highest split: silent.

**Not proven without a real card:** what words 3-7 hold, whether owners' dumps are low byte first (both orders are accepted), and whether any real card uses something this OS ignores. Samples are read as signed 16-bit at 31,250 Hz like the internal ones; the OS never looks at them, so that is inferred from the shared sample chip.

## Program card layout

Found by having the M1's OS format an invented blank RAM card and save to it. The dump is the card's 32 KB, one byte after another.

| Bytes | Meaning | Status |
|---|---|---|
| 0-3 | "KORG" | Proven |
| 4 | Format: 10 hex = 100 programs and 100 combis, 11 = 50 and 50 plus a sequence, 12 = sequence only | Proven |
| 5 | 01 | Proven |
| 29 on | 4 drum kits of 30 instruments, 10 bytes each: a split record. Bytes 0-1 are the sample's number; bit 15 set = the sound card's; FFFF = No Assign | Proven |
| 4D9 on | Combis, 124 bytes each | Proven |
| 3549 on (format 11: 1D11) | Programs, 143 bytes each, as in a dump | Proven |

Bytes 6-28 are not mapped, so a card's bank uses a neutral global setup (master tune, scale). A card kit names a *sample*; ours looks up the drum sound that uses it.

A program played directly from the card (C00) uses the M1's **internal** drum kits (proven). Our bank uses the card's own kits, as after loading the whole card into the M1 *(default)*. That the M1's LOAD brings the kits along is inferred.

## Design

- **Recognised by content**, never by name: the first six bytes, then every table. Either byte order for sound cards. Up to 2 MB is read; only the first 1 MB can be addressed.
- **Beside the internal sounds.** Each sound card gets its own copy of the multisound, split and drum tables: internal entries first, unchanged, then the card's. Its samples stay in their own memory. The essential ROMs are never replaced or changed.
- **A card per bank** *(default)*, where the M1 had one slot. A bank takes the card with its file's name, else the card with the same number after MSC, MPC or MCR, else the oldest file. The last is not used when both names have numbers and they differ.
- **A card that arrives later** is linked on the next load. The bank is published again as a new copy; a held note keeps the old one and nothing is freed.
- **Card missing:** as the hardware (above). Programs that lack a sound end in "(no card)", and so does the bank's label.
- **Damaged files:** tables outside the file, or counts over the limits, refuse the card with a reason. A single sound that points outside the file is silent, and the report counts it.
- **Audio thread:** reading and linking happen in the loader. The voice only follows pointers.

## Limits

16 sound cards *(default)*; 16 banks, as before; per card, the limits in the tables above.

## Help

- `synth_help.cpp`: the Bank row's text.
- `manual-en.md`: "M1 sound cards", after PICO D5 and PICO M1.

## Tests

`ptm1-cards-check` (host check, Linux and Windows CI) invents a whole ROM set, two sound cards and a program card in which every sound is a sine of its own pitch, so it can tell by frequency what plays. It covers reading, both byte orders, cards cut anywhere, 1,500 damaged cards, linking, late arrival, a held note, missing cards and sounds, kits and the importer. By hand: with a real ROM set and no card, 300 notes (100 programs, three keys) came out bit-identical to the version before cards.

## Out of scope

Replace or Add, one joined program list, more than 16 banks, cards split over several chip files, a card's combis and sequences, writing cards.
