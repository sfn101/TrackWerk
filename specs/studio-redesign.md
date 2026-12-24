# The Synth Studio redesign: SIMPLE, shared sections, ADVANCED

Written 2026-12-20. New roadmap item that **absorbs the "Advanced Synth Studio" item** (agreed 2026-11-19: full
per-synth controls, VST3-level, any number of pages; custom wavetables in P WAVETABLE bank 4; live drawings;
the per-instrument CPU meter of Optimisation 9). Built with the look of `ui-redesign.md`. Decisions made here by
the spec writer, open to the user's review.

## Goal

The Studio's SYNTH tab today shows a synth's controls as up to 9 pages of 3 bars ("Oscillator 1/9"), with the
instrument's own filter, drive and envelope mixed in, and a DRAFT / APPLY step before anything is heard in the song.
After this change one synth page reads like a hardware synth's front panel:

1. **SIMPLE:** the synth's own sound in at most 3 pages of 3 knobs, the ones that matter.
2. **Shared sections** under it, always in the same place, the same for every synth and for samples: FILTER,
   AMP, MODS, RACK. They are the instrument's own settings, the modular order (sound → movement → effect).
3. **ADVANCED:** every control of the loaded synth, on as many pages as it needs.

Synths stay dry: nothing here adds an effect to a synth.

**Decided 2026-12-21:** the Studio sits inside the normal frame (scope strip, rail, key bar; 499 px wide on 4:3),
approved by the user after the picture comparison (`drafts/studio-*.png`).

## The SYNTH tab (4:3, editor area beside the rail, `ui-redesign.md` grid)

| Rows | What |
|---|---|
| 0 | Title bar: `STUDIO 03 CHORDS` (instrument number and name), CPU of this instrument in SMALL on the right (`CPU 3%`) |
| 1 | Tabs: SYNTH FX MASTER PUNCH RECORD DRUMLAB SOURCES HARMONY |
| 2 | `MODEL DCO POLY >` and `PRESET POLY STRINGS >`; `ADVANCED >` at the right |
| 3 | Synth page name and dots (`OSCILLATOR ●○○`) |
| 4-5 | Three knobs (`ui-redesign.md` knob component) |
| 6 | Small picture of this page's role group (envelope, filter, wave…), from `synth-visuals.md`; empty if none |
| 7 | Section rule: `FILTER  AMP  MODS  RACK`, the current one underlined |
| 8-15 | The chosen shared section |
| 16 | `A/B` compare and the output meter |
| 17 | Key bar |

- **The big animation** (`synth-visuals.md`) plays in the top strip while the SYNTH tab is open (the strip's own
  view for the Studio, as `top-strip-views.md` gives each screen its views; SELECT + LEFT/RIGHT switches to AUDIO).
- **Wide mode:** the 12 spare columns show the chosen shared section's picture (the filter curve, the envelope,
  the MOD shapes) beside its rows.

### Controls

- D-pad moves between rows and knobs. A + LEFT/RIGHT small step, A + UP/DOWN big step, A + B back to the sound's
  own value (as every value in the app).
- **R + LEFT/RIGHT:** next / previous synth page (as today). On the section rule row, plain LEFT/RIGHT picks the
  shared section; no new combo.
- **Hold L:** audition the instrument (as today). **B + LEFT/RIGHT:** Studio tabs (as today; in ADVANCED, the next part). **B:** back to the tracker.
- A on `MODEL` / `PRESET` opens the sound browser (as today). A on `ADVANCED` opens ADVANCED.
- **No DRAFT / APPLY any more:** the Studio edits the instrument directly, as INSTRUMENT does, so what you hear is
  what the song plays. SELECT + UP/DOWN undo and redo the Studio's edits (`undo-everywhere.md`). `A/B` stays: A
  stores the current sound as A, A again swaps, so comparing is still one press. (Decided 2026-12-21.)
- **Save the sound as a preset (decided 2026-12-21):** the Studio can SAVE the current sound as a **user preset**, the
  same way presets are loaded. `PRESET >` opens the one sound browser, which lists FACTORY and YOURS (and stars); a
  `SAVE >` action next to it names and saves the current synth, its settings and the instrument's shared sections, into
  YOURS, as a file in the user's `Presets/` folder like every other user preset. User presets load, star and
  delete exactly like factory ones (factory ones can't be deleted or overwritten). Works on every synth and on
  samples.

## SIMPLE: the knobs per synth

**Rule:** page 1 is always the synth's three macros (A, B, C): each synth's macros were chosen in the Lab as its
most expressive controls and are what MODs, the XY pad and the synth commands move. Pages 2 and 3 hold the
synth's own shaping knobs that change the sound most. Never on these pages: anything the shared sections hold
(the instrument's filter, drive, level, pan, tune, envelope), technical settings (polyphony, oversampling,
quality), or a control that only picks a preset. Those are on ADVANCED. A synth with fewer knobs shows fewer
pages; no page has empty places filled with filler.

Names are the control names in `studio/synth_controls.h` (and `synth_help.cpp`), in capitals. "—" = no page.

| Synth (number) | Page 2 | Page 3 |
|---|---|---|
| PLAITS (engines 0-23, `plaits-braids.md`) | DECAY, COLOUR, TRIGGER (the LPG) | ENV > TIMBRE, ENV > MORPH, ENV > FM (struck engines only; greyed with their reason otherwise) |
| BRAIDS (48 shapes) | AD ATTACK, AD DECAY, AD > TIMBRE | DRIFT, SIGNATURE, BITS |
| RINGS (6) | POSITION, CHORD, — | — |
| ELEMENTS (4 + 12 profiles) | BOW, BLOW, STRIKE (exciter levels) | POSITION, — |
| G clouds (8) | PITCH SPREAD, DENSITY, REVERSE (where the model has them) | — |
| S models (14) | macros only | — |
| SP ADDITIVE / FREEZE / MORPH | PARTIALS, EVEN HARMONICS, SPECTRAL COMB | POSITION, SOURCE SLOT (FREEZE) |
| FORMANT CHOIR | ENSEMBLE, VIBRATO RATE, MOTION RATE | — |
| SID CHIP | PULSE WIDTH, ARP SPEED, FILTER | SID ATTACK, SID DECAY, SID RELEASE (the chip's own ADSR) |
| DCO POLY | ENV AMOUNT, ENV DECAY, KEY FOLLOW | PULSE WIDTH, LFO RATE, FILTER ATTACK |
| DUB SIREN | SWEEP TIME, PING, FINE TUNE | — |
| CROAKER | CROAK DEPTH, — | — |
| FROGGY | SYLLABLE, PITCH SOURCE, CROAK DEPTH | — |
| ACID BOX | ACCENT, ATTACK, SWEEP | — |
| REESE BASS | MOVEMENT, DRIFT SPEED, — | — |
| MD (128) | OSC 2 DETUNE, OSC 3 DETUNE, NOISE | GLIDE, — |
| DX7 (129) | ALGORITHM, FEEDBACK, ENGINE | — |
| E.PIANO (130) | DECAY, VELOCITY SENSE, — | — |
| PIANO (131) | DECAY, VEL > HARDNESS, VEL > MUFFLE | — |
| YM2612 (132) | ALGORITHM, FEEDBACK, — | — |
| OPL3 (134) | CHIP, ALGORITHM, FEEDBACK | — |
| GAME BOY (136) | CHANNEL, DUTY, ENV DIRECTION | — |
| NES (137) | CHANNEL, DUTY, SWEEP | — |
| AY-3-8910 (138) | ENV SHAPE, TONE / NOISE, ENV FOLLOW | — |
| SN76489 (139) | CHANNEL, NOISE MODE, — | — |
| ANALOG CLAP (140) | SPREAD, — | — |
| ANALOG PERC (141) | RATIO, — | — |
| UNDERTOW, SCANNED (142, 143) | macros only | — |
| PHASE FLOCK (144) | WAVE, — | — |
| SHAKERS (152) | INSTRUMENT, RESONANCE, TUNE | — |
| 808 BASS (155) | WAVE, SUB WAVE, — | — |
| SOPHIE (156) | MODEL, FEEDBACK, — | — |
| OPEN303 (157) | ENV MOD, DECAY, WAVE | — |
| WARP WAVETABLE (158) | WARP MODE, UNISON, SPREAD | — |
| ACCORDION (159) | REGISTER, MUSETTE, BELLOWS | — |
| PIPE ORGAN (160) | STOPS, CHIFF, WIND | — |
| PADSYNTH (161) | BANDWIDTH, HARMONIC SHAPE, — | — |
| PICO SM, VS, J6, YC, OB (162-166) | the batch picks 3 from its knobs under this rule | — |
| CLAVINET (168) | PICKUP, DAMPER, — | — |
| MONK, MME, MELLOTRON (169-171) | the batch picks 3 under this rule | — |
| ROM engines M1, D5 (173, 175) | PART / TONE, — | — |

YM2151 and OPLL go to the Lab's EXTRA SYNTHS (D500 and JX10 came back 2026-12-24); JV, RD and CM are dropped; the STK instruments but
SHAKERS were removed on 2026-12-08 (GM SoundFont sounds replace them).

Rows marked "the batch picks" belong to synths still being built (batches 7-12, `synth-build-notes.md`): their
session writes its choice into the synth's `synth.h` as a `simple` flag on up to 6 controls, under this rule, and
this table follows. Every folder synth can mark its SIMPLE knobs the same way; a synth that marks none shows its
first 3 shown controls on page 2.

## Shared sections (the instrument's, the same for every synth and sample)

Always rows 7-15 of the SYNTH tab, in this order (the modular order). They edit the same values as INSTRUMENT and
MODS, so a change on one shows on the other.

| Section | Rows |
|---|---|
| **FILTER** | TYPE (LP HP BP NT LD K35…), CUTOFF, RES, DRIVE, CRUSH, DOWNSAMPLE; the filter picture |
| **AMP** | the volume envelope (the VOL MOD of `synth-envelopes-and-mods.md`: ATTACK, DECAY, SUSTAIN, RELEASE), VOL, PAN, TUNE (ROOT, DETUNE), REV and DEL sends; the envelope picture |
| **MODS** | MOD 1-4, then 5-8 (moving the cursor past MOD 4 turns the section's page, with a paging arrow); each MOD's TYPE, its three destinations and amounts (`synth-envelopes-and-mods.md`); its shape picture |
| **RACK** | the 4 slots of `instrument-effects.md`, each EFFECT, ON, MIX and its main knob; `A` on a slot opens its full knobs |

- A synth's **own** envelopes and filters (DX7 operators, the SID ADSR, Plaits' LPG, DCO POLY's filter) stay on the
  synth pages and ADVANCED, labelled as the synth's, and act before the shared ones (as the roadmap agreed).
- On a **sample** instrument the SYNTH tab shows `MODEL SAMPLE` and the sample's start, end, loop on its simple
  page; the shared sections are identical. So every instrument has one Studio face.

## ADVANCED

- A on `ADVANCED >` replaces rows 3-16 with **every control of the loaded synth**: macros, shown and hidden knobs,
  the synth's own envelopes, and the shared values (the same values, so no switching back), grouped by the
  control list's `group` (`synth_controls.h`), one group per page, a group longer than a page continuing on the
  next. **R + LEFT/RIGHT** pages, **B + LEFT/RIGHT** goes to the next part (operator, partial, oscillator, filter; decided
  2026-12-24, see [themes.md](themes.md), "Moving around the Studio"); the page list is the section rule's place (`OSC  FILTER  ENV  OPERATORS…`). B
  closes it, back where you were.
- **Pages, never scrolling** (decided with the user 2026-12-21): at most 12 knobs a page (4 rows of 3), so every
  control sits in the same place each time. The page bar names every page and shows `3 / 6`.
  - A group with more than 12 different controls splits into numbered pages: `OSC 1`, `OSC 2`.
  - (Replaced for the DX7 and D500, see "Changed by the user" below.) Repeated parts (operators, voices, layers, partials) are a **table** only when splitting them into pages would
    make too many pages (the DX7's 6 operators x ~21 settings); a synth with few repeated parts keeps plain pages.
    In a table each part has its own colour from the theme (header chip, column tint, value bars, its box in the
    algorithm diagram). Six pastel part colours, derived from existing theme
    keys (no new keys): the hue of `rowCursor` turned in 60° steps, softened toward `textValue`. Every part also shows its number,
    so colour is never the only clue. A part switched off keeps its colour: outline chip with OFF, diagonal hatch,
    dimmer but readable values, hollow box in the diagram: one row per setting, one column per
    part, so one setting is seen and balanced across all parts at once. The D-pad moves by cell. Example, DX7:
    pages `VOICE` (algorithm, feedback, pitch envelope, LFO), `OSC` (LEVEL, RATIO, FINE, DETUNE, MODE, ON for
    OP1-OP6), `ENV` (rates and levels 1-4), `SCALE` (key scaling, velocity, rate scaling). Six columns of about
    80 px fit 499 px. A table also splits into numbered pages when it has more than 12 rows.
  - **Each page gets the layout its settings need** (the user's rule, 2026-12-21): the table is one tool, for many
    repeated parts only, not a template for every page. Plain knob pages are the default. A page whose settings
    describe a shape shows the shape and edits it: e.g. the DX7's ENV page draws each operator's envelope as a
    curve in its colour (rates as slopes, levels as heights, the cursor on one point); SCALE draws the keyboard
    with each operator's level curve across it; VOICE puts the algorithm diagram large, with feedback and the
    pitch envelope beside it. Each such layout is designed per page when that synth's ADVANCED is built, and
    shown to the user as a picture first.
  - Pictures: `drafts/studio-advanced-in-frame.png` (OB POLY, knob pages), `drafts/studio-advanced-dx7-table.png`
    (DX7 OSC table), `drafts/studio-advanced-dx7-colour.png` (DX7 with operator colours).
  - **Changed by the user, 2026-12-24:** the synths with many-setting parts (DX7, D500) show one part at a time, not
    a table. The DX7's pages are `VOICE`, `OPS`, `LFO`, `COST`; FM synths say operators, never `OSC`. This replaces the
    table example and the ENV and SCALE pages above: `themes.md`, "Big synths in ADVANCED".
- **Every control kind** of `synth_controls.h`: knobs (CONTINUOUS, NOTCHED), lists (A + LEFT/RIGHT steps, A opens the
  list), switches (A toggles), text (FROGGY's words, the QWERTY keyboard). An inactive control is drawn DIM with its
  reason in the status line (`synth_control_inactive_reason`).
- **Pictures:** each group with roles draws its small picture (`synth-visuals.md`: envelope with a running dot,
  filter curve moving with its modulation, LFO with its phase, wave, drive curve) at the top of its page; the big
  animation at 150 px on the first page.
- **Wide mode:** two groups side by side.
- **Known gaps filled here:** DX7 operator editing (each operator's ratio, detune, level, envelope, keyboard
  scaling, sensitivities; LFO; pitch envelope; transpose) and its ENGINE MODERN / MARK I / OPL; Plaits' envelope to
  timbre, morph and FM; every chip's register-level knobs.
- **COST page (Optimisation 9):** the last page gathers every control that changes CPU (Rings polyphony 1/2/4, voice
  and grain counts, a chip's oversampling), each marked `CPU`, with the instrument's measured cost on top (from
  `engine-profiler.md`'s per-part timing, the same number as the title bar).

### Your own wavetables (P WAVETABLE bank 4)

- On PLAITS' WAVETABLE engine, ADVANCED shows `USER WAVE >`. A opens the file browser on WAVs; the chosen WAV is cut
  into single-cycle frames, each resized to 128 samples and prepared with Plaits' own recipe (integrated waves, as
  `plaits/resources/wavetables.py`), and handed to the engine with `WavetableEngine::LoadUserData`. Bank 4 then
  plays it; no change to Mutable's code.
- Limits shown in the help: up to 15 frames (more are skipped, with a status line), 64 harmonics, so very low notes
  are darker than in desktop wavetable synths. With no file, bank 4 sounds as today.
- Stored with the song like a sample (the path in the instrument, copied by COLLECT and song bundles); prepared on
  the UI thread when loaded, never on the audio thread.

## Settings

- **SETTINGS > SYNTH VISUALS ON / OFF**, ON by default on PC and Android and OFF on the small Linux handhelds until its cost is
  measured there, in the LOOK section (`ui-redesign.md`). OFF: no big
  animation and no small pictures, in the Studio and in ADVANCED; the knobs move up into the space. Saved in
  `settings.json`.

## File format and version

- **Synth settings past 16:** the hidden knobs (slots 16-20) already save in songs and `.pti`. ADVANCED needs every
  control of every synth (OPL3 alone has 48). The instrument's synth values become a sparse list of `{slot, value}`
  pairs up to slot 127, written only for values that differ from the sound's own (-1). Slots and values are
  range-checked on load.
- The user wavetable: one path per instrument, like a sample path.
- No DRAFT state is saved any more (it was never in songs).

### Big synths: settings past the 48 slots *(default)*

D500, PICO D5 and DX7 (269, 212 and 151 extension settings) get a second, optional array; every other synth is untouched.
- **Slots 0-47 stay as they are** (`kSynthParams = 48`, one `int` each, -1 = the sound's own). Instrument, undo, modulation targets, presets and the audio thread's per-voice copy do not grow.
- **Extension array:** `kSynthExtMax = 288` bytes per instrument (`Instrument::studioSynthExt`, empty unless a big synth set one). A byte is `value - min` (0..254); 255 = the sound's own. Each setting's `min`, `max`, `step` and default are in its descriptor, so the bytes carry no scale.
- **File:** `.twx` writes `"studioSynthExt": [[index, byte], ...]` only for set entries (none for other synths). Load drops any entry with `index >= kSynthExtMax` or `byte > 254`, and the Studio drops a byte past its setting's `max`. A song without the field loads exactly as before; no format number changes (format 1, unreleased).
- **Engine:** the ext array sits in the same `StudioSynthRow` as the params and fm voice, so one publish carries model, slots and ext together (seqlock, no lock, no allocation). `FolderVoice::set_extra(const uint8_t*)` (default: nothing) is called next to `set_patch`; the voice reads it at note start. Cost: 3 copies x 256 rows x 288 bytes = about 216 KB of fixed engine memory; no per-voice copy.
- **Descriptors** (`studio/big_synth.h`, UI thread only): `big_synth(model)` returns the control list `{name, group (tab), unit, slot or ext index, min, max, step, def, part, setting, partOn, names}`, the parts `{name, onControl, tone}` and the routing `{modulates[], outputs, paired[]}` (which part feeds which, from the algorithm or structure). `big_get/big_set/big_clear` read, write and unset one control; `big_same_setting(synth, control, part)` returns the same setting in another part. Lookup is by synth name (no field in `FolderSynthInfo`).
- **Operator synths** (YM2612, YM2151, OPL3, OPLL) already fit in 48 slots; their part lists are built from their existing `Op n` names and need no new storage. Parts are named `Op 1..`, `Partial 1..`, `Modulator`/`Carrier`.
- **The patch's own value** *(default)*: `big_get_own` gives the number an unset control shows, and the page writes with `big_put`, which leaves the control unset when that number is put back. So the sound's data never changes by showing or re-entering a value. Some D500 presets hold fractions finer than the control's step (times such as 56.1, patch level -0.9): the nearest step is shown and `exact` is false.
- **Modulation** stays on slots 0-47; a setting past 47 is not a modulation target. Synth Lab keeps the 48-slot API. No ROM or manufacturer data is added.

## Platforms

- Shared UI code. The Studio now sits in the frame (`ui-redesign.md`), so on 4:3 it has 499 px instead of 640: three
  knobs a row fit at 9 columns each.
- Handhelds: pictures follow SYNTH VISUALS and draw at most 30 times a second (`draw-rate-cap.md`); ADVANCED draws
  only the page shown. The audio thread's only work is the visual tap `synth-visuals.md` already has, and only
  while a picture is shown.
- Android touch: the knobs take a horizontal drag like the A + LEFT/RIGHT step; nothing needs touch.

## Real time

- Every edit writes the instrument's value as INSTRUMENT does today (the existing UI → engine path); no lock the
  audio thread waits on. Controls that rebuild something when they move (an FM voice change, a Rings / Elements
  model, a user wavetable) are applied between blocks, as today.

## Owns / doesn't own

- Owns: the SYNTH tab's layout, SIMPLE knob choice, the shared section strip, ADVANCED, user wavetables, the COST page,
  SYNTH VISUALS.
- `synth-envelopes-and-mods.md` owns the MODs and the volume envelope; this spec only shows them.
- `instrument-effects.md` owns the rack; this spec only shows it.
- `synth-control-commands.md` owns the phrase commands that move macros and knobs.
- `synth-visuals.md` owns what each picture draws; `ui-redesign.md` the look.
- `plaits-braids.md` owns the engine pickers.
- `studio-tabs-audit.md` owns the other Studio tabs.

## Help

- `studio_help.cpp`: the SYNTH tab's help rewritten for SIMPLE, the section strip, ADVANCED, A/B and undo; each
  synth's controls keep their `synth_help.cpp` lines, now reachable on ADVANCED.
- `help_text.h`: SETTINGS > SYNTH VISUALS; the INSTRUMENT help says the same values show in the Studio.
- Manual: the Studio chapter rewritten (SIMPLE, shared sections, ADVANCED, user wavetables, the COST page).

## Tests

- Every synth: its SIMPLE pages hold only controls that exist and are not shared-section values; at most 3 pages of 3.
- Changing a value on ADVANCED shows the same value on SIMPLE, INSTRUMENT and MODS, and the other way round.
- A song with every synth renders bit for bit the same (goldens).
- Sparse save: a song with no changed hidden knob writes no extra values.
- User wavetable: a 15-frame WAV and a 40-frame WAV load (the second capped, with the message); no file = today's
  bank 4 output bit for bit.
- SYNTH VISUALS OFF draws no picture (headless).

## Out of scope

- New synths and new knobs (the batches); new rack effects; dragging in pictures; a modular patch view.
- Moving the Synth Lab's keyboard or MIDI controllers into the app (they stay in the Lab).
