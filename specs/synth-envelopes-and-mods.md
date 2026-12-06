# Synth envelopes, new synth knobs and wider MODS

Agreed with the owner on 2026-12-06. Built first in the Synth Lab; the Advanced Synth Studio and the MODS screen take the same code.

## Goal

Give sound design the pieces a professional synth has, without doubling them up:

- one volume envelope per instrument;
- the envelopes that are part of a synth's character, with their fixed parts made into knobs;
- modulation that reaches the synth itself: a MOD can move a synth's macros and knobs, up to three things at once.

## Decisions

### One volume envelope, on the instrument

- No synth gets a volume envelope of its own. The volume envelope is the instrument's MOD sent to VOL, as today. Studio's ADSR page, the Lab's Volume envelope section and later the Advanced Synth Studio edit it.
- Nothing is made by default. Moving one of the envelope knobs makes it: the first free MOD becomes an ADSR sent to VOL (what Studio's ADSR page already does). No free MOD: the knobs wait and say so.
- A+B on a MOD's TYPE row turns that MOD off in one press, freeing the slot (the app's "A+B clears the cell" rule).
- Synths keep only the envelopes the instrument can't replace: DX operator shapes, ACID BOX's filter envelope, DCO POLY's filter envelope, Plaits' low-pass gate, the SID's own ADSR.

### Today's sound is every default

Every new knob starts at the value fixed in the code today, so existing songs and presets sound exactly the same until someone turns it.

### New synth knobs, in this order

Hidden knobs (slots past the 16 the app's screens show), as the Plaits envelope amounts are: in the Synth Lab and later the Advanced Synth Studio, saved in the song and the `.pti`; Studio's simple pages stay as they are.

| # | Synth | Knob | Kind | Default (today) |
|---|---|---|---|---|
| 1 | Plaits DX BANK A/B/C | DX gate: pluck / held | switch | pluck (3 ms gate) |
| 2 | ACID BOX | Filter attack | knob | instant |
| 2 | ACID BOX | Sweep depth | knob | 4 octaves |
| 3 | SID CHIP | Attack, Decay, Sustain, Release, chip-accurate | lists of the SID's own 16 rates (attack 2 ms to 8 s, decay/release 6 ms to 24 s) and 16 sustain levels | instant attack, full sustain, the 5 ms fade (no envelope, as today) |
| 3 | SID CHIP | ADSR bug (a note too soon after the last stays silent) | switch | off |
| 4 | DCO POLY | Filter attack | knob | 2 ms |
| 5 | Braids | Drift, Signature | knobs | off |
| 6 | DUB SIREN | Ping length | knob | 120 ms |
| 7 | Gravity / Orbit / Rain | Strike decay | knob | today's decays |

Built in the Synth Lab (2026-12-06): every knob above, in slots 16-20, each a list or switch where the engine steps. With all of them unset, the 128 built-in models' first presets render bit for bit as before (`synthlab --dump-synths`, compared with the previous build); `--check` proves each one changes the sound once set.

### The note-off

A synth that ends its own notes (`Synth::owns_release`: the SID once any of its ADSR knobs is set, a DX patch with DX gate on Held) is told when its key is let go (`Synth::release`): the SID runs its Release, the DX gate drops so the operators release. The engine then neither fades it nor cuts it; only the instrument's VOL MOD release runs alongside, and the voice is freed once the synth has been silent for 1.5 s (`decayed()`), as a struck model is. This covers a live key let go (KILL_KEY_OFF) and an OFF note (KILL_SOFT). Every other synth ends its notes as before. Checked by the Lab's "synth note-off" check.

Later, as their own Advanced Synth Studio pages: the FM SYSEX operator editor, Rings' string-synth effects. Never exposed: inner workings (chorus rates, HPF corners, smoothing, update intervals, hop sizes, gains).

### MODS: eight per instrument, three destinations each

Deferred (2026-12-06): built with the app's MODS screen and the Advanced Synth Studio, not in the Synth Lab first, since it gains nothing there until the software changes.

- **Eight MODs** on every instrument type (synth, sampler, SoundFont). The MODS screen shows 1-4 or 5-8; R + Left/Right flips the page, with a page marker. The Lab lists all eight.
- **Three destinations per MOD:** rows D1, D2, D3, each a destination and its own signed amount, so one LFO can open the filter while it closes a macro. Each row is one line: the destination and the amount side by side. The MOD's header moves onto its TYPE row, so four ADSR MODs still fit one page (17 of 18 rows). An empty row shows `---` and costs nothing; a used one costs one multiply-add a block.
- **Synth destinations:** MAC A, MAC B, MAC C (the macros) and P1..P16 (the synth's knobs). The full name ("P3 FM index") shows on the line under the cursor and in the Lab.
- **MOD A / MOD R / MOD B** (a MOD moving the next one): "amount" scales all three of the next MOD's destinations together.
- Why eight, not more: one MOD here is a modulator and its routing together, so the comparison is the M8 (4) and the Polyend Tracker, not Vital's 64-routing matrix; each MOD is a block of rows on a 640×480 screen and runs for every voice on handhelds; tables and phrase commands already move sound step by step.

## File format and upstream

- An instrument whose MODs 5-8 are empty, and whose MODs use D1 only, saves exactly as today: upstream reads it unchanged.
- MODs 5-8, D2/D3 and synth destinations: upstream doesn't read them, so its build plays the song without those modulations. The file stores how many MODs there are, so the count can grow later without a format break. Before building, check how upstream's reader treats an array of more than four MODs and unknown fields, and pick the layout from that.
- New hidden knobs: upstream ignores slots past its 16, so the sound there is today's.

## Platforms

Shared `native/` code only. Modulation runs per audio block on the audio thread: no allocation, fixed arrays of eight MODs and three destinations.

## Out of scope

- A per-synth volume envelope.
- A modulation matrix separate from the MODs.
- More than three destinations per MOD, or more than eight MODs (the file allows a later change).

## Help

- `help_text.h`: MOD_TYPE (A+B turns the MOD off), MOD_DEST (three rows, the synth destinations, signed amounts), the page flip on MODS.
- `studio_help.cpp`: the ADSR page note that moving a knob makes the volume MOD.
- `docs/manual-en.md`: the MODS section (eight MODs, D1-D3, synth destinations), the Studio section (the volume envelope), each new hidden knob in the Synth Lab and Advanced Synth Studio part.
