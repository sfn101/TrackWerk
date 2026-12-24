# PICO M1: sound cards

PICO M1 loads the owner's own dump of a Korg M1 **PCM card** (MSC series and third-party cards for the same slot): its multisounds, drum sounds and samples, read the way the M1 reads them. We ship no card data.

## What the hardware does

**Two kinds of card.** *Program cards* (MPC, MCR; front slot) hold programs, combis and kits, the same data as an ALL DATA dump. *PCM cards* (MSC; rear slot) hold samples. A program card's sounds point at the PCM card with the same number. Sources: [card list](https://cdn.korg.com/us/support/download/files/d2bc9ad55e2fec9e5084f522d230cd41.pdf), [overview](https://soundprogramming.net/synthesizers/korg/korg-m1-expansion-cards/), [MAME driver](https://github.com/mamedev/mame/blob/master/src/mame/korg/korgm1.cpp).

**How a program points at the card** ([Korg M1 MIDI manual](https://www.voicecrystal.com/korgm1manual/Korg_M1_Manual.pdf)): oscillator multisound `00-63` hex is internal, `64` and up is card sound 0 and up; in a drum kit, instrument `01-2C` hex is internal, `2D` and up is card drum 0 and up. The [owner's manual](https://dn790009.ca.archive.org/0/items/synthmanual_M1_owners_manual/M1_owners_manual_text.pdf) says to put the right card in the slot; the machine has one PCM slot.

## Card layout

**How it was found.** The user's own M1 OS (Rev 19) was run, read-only, in a small emulator written for this job, with an invented card in the slot. Only the addresses the OS read from the invented card were logged. No ROM or card content was copied. "Proven" below means proven by that OS, not by a real card.

Addresses count 16-bit words from the start of the card. The card sits at word `380000` hex of the sample memory.

| Words | Meaning | Status |
|---|---|---|
| 0-2 | `4F4B 4752 000F`: "KORG" low byte first, then 0F. Anything else: no card | Proven |
| 3-7 | Not used by any check; probably the card's name | Inferred |
| 8-9, A | Multisound table: address (low word first), count, at most 50; 7 words each | Proven |
| C-D, E | Drum sound table: address, count, at most 29; 6 words each | Proven |
| 10-11, 12 | Third table: address, count, at most 70; 5 words each | Proven |
| 14-15, 16 | Fourth table: address, count, at most 100; 7 words each | Proven |

A count over its limit makes the OS stop reading the card there. Each was found by changing one header word at a time and watching which addresses were read next.

**Not yet known:** the fields inside the four kinds of record.
