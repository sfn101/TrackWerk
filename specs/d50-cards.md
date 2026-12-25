# D-50 memory cards (PICO D5)

**Goal (the user, 2026-12-24):** PICO D5 reads a Roland D-50 / D-550 card the way the hardware did, with its samples
if it had any.

## What a card really held

**No samples.** A D-50 card is 32 KB of battery RAM (M-256D) or ROM (PN-D50-xx) with 64 patches and 16 reverb types.
All 100 sampled waves sit in two mask ROMs inside the machine; a card's patches point at those.

| Offset | Bytes | Content |
|---|---|---|
| 0x0000 | 32 | header: the 12 characters `Roland D-50 `, 4 bytes, sixteen 00 |
| 0x0020 | 32 | unused |
| 0x0040 | 36 x 448 | patches 1-36 (11..54), the same 448 bytes as in a SysEx dump |
| 0x3F40 | 192 | unused |
| 0x4000 | 28 x 448 | patches 37-64 (55..88) |
| 0x7100 | 16 x 188 | reverb types 17-32: 94 little-endian 16-bit words each |
| 0x7CC0 | 832 | unused (0x7FFF reads as the slot's status, not memory) |

31,680 of the 32,768 bytes are patches and reverb types: there is no room for a sample.

| Claim | Source | How sure |
|---|---|---|
| Layout, the 12-byte ID, no checksum, out-of-range bytes clamped on load | [vhla-synth, docs/firmware.md][fw] (commented disassembly) and its [mkcard.py][mk] | documented by one project; no other source |
| The ID and the header's sixteen 00 | also found, once, in the user's own v2.22 program EPROM | confirmed twice |
| The card is on the CPU's bus, not the sound chip's | [vhla-synth, docs/system.md][sys], citing the service notes | documented by one project |
| 100 internal waves; card = 64 patches + reverb types | [Roland's D-50 specifications][spec], [owner's manual p. 65][man] (read as search excerpts, the pages refuse automated reading) | confirmed |
| A patch played from a card uses the card's reverb types | [vhla-synth, docs/firmware.md][fw] | documented by one project |
| A real card read out by a programmer has its header at byte 0 | none | **inferred**: nobody published a test with a real card |

Not D-50 cards: SN-U110 (U-110, U-20, D-70) and SO-PCM1 (JV-80...) do hold samples, for other machines. The
Musitronics M.EX added waves to a D-50 with a [board inside it][mex], not a card.

## Design

- A raw card image in `ROMS\D5\` (any name) is a bank, like a SysEx dump: 64 patches with their names, its label the
  file's name, added after the banks already there, in order of arrival. LOAD ROMS copies it too, also from a zip.
- **Recognised by content:** 32 KB or more *(default: a 64 KB read of a 32 KB card, doubled or padded, works)*,
  starting with `Roland D-50 `, as the hardware checks it.
- **Its reverb types play.** A card patch on reverb type 17-32 plays the card's own reverb program through a model of
  the D-50's reverb chip (`chip_reverb.h`, from vhla-synth, back from git history), as those programs cannot run in
  upstream's reverb. Types 1-16, and every SysEx bank, keep upstream's reverb: the user chose that sound by ear on
  2026-12-23 *(default: only cards differ)*. The programs are untrusted, so the model's memory is limited to a fixed
  range and cannot run away.
- **Damaged cards are refused and named** *(default)*: a patch byte above 127, or one of the eight ranges the SysEx
  reader also checks. The hardware would clamp them and play on; here a bad read would take a bank letter for good.
- A bank present as a card and as SysEx is two files, so two banks *(default)*. The same card twice is one bank.

**Out of scope:** the D-50 VSTi's own bank files, writing cards, more than 16 banks, a Replace-or-Add question.

**Platforms and formats:** shared code, all platforms; no song-format change. The image is only read.

## Help

Bank's help in `synth_help.cpp`, LOAD ROMS' tooltip, PICO D5 in `manual-en.md`, `rom-files.md`, `rom-banks.md`, the
vhla-synth notice.

## Tests

`ptd50-cards-check` builds a made-up card in the layout above (no Roland data): patch order and names over the 36/37
break, reverb words, any file name, 64 KB reads, truncated, wrong ID, damaged and noise files, and runaway reverb
programs. With a folder argument it also loads the made-up card beside a copy of real ROMs.
**Unproven:** a real card's dump; how the card reverbs sound (measured, not heard).

[fw]: https://github.com/sittner/vhla-synth/blob/efdb5515e3f534f249a5a07b80fd7fca1d78e791/docs/firmware.md
[sys]: https://github.com/sittner/vhla-synth/blob/efdb5515e3f534f249a5a07b80fd7fca1d78e791/docs/system.md
[mk]: https://github.com/sittner/vhla-synth/blob/efdb5515e3f534f249a5a07b80fd7fca1d78e791/model/tools/mkcard.py
[spec]: https://support.roland.com/hc/en-us/articles/201966399-D-50-Technical-Specifications
[man]: https://www.manualslib.com/manual/3350561/Roland-D-50.html?page=65
[mex]: https://www.scribd.com/doc/257833912/d50-Mex-User
