# Studio tabs audit: FX, MASTER, PUNCH, RECORD, DRUMLAB, SOURCES, HARMONY, SAMPLE GRANULAR

Written 2026-12-20 from the code (`ui/studio_view.cpp`, `ui/studio_help.cpp`, `studio/rack.*`, `studio/punch.*`),
the help text and the screen captures in `docs/site/assets/screens/`. The SYNTH tab is `studio-redesign.md`; the
look (grid, type, colours, boxes, key bar) is `ui-redesign.md`. This audit says, tab by tab, what is wrong and what
to change. Decisions made here by the spec writer, open to the user's review.

## Every tab (fixed once, by `ui-redesign.md`)

- **Wrong:** the logo block ("TrackWerk / Kid Bunka", upstream's author) takes a quarter of the screen; the tab row
  is in a different place on SYNTH (one row), MASTER / PUNCH / FX (2 × 4 block, top left) and DRUMLAB / SOURCES (top
  right); `B + SELECT SECTIONS` and `PLAYING` repeat what the rail shows; two hint rows with each tab's own words.
- **Change:** the Studio sits in the frame like any screen (scope strip, rail, key bar); title bar + one tab row in
  the same place on every tab; no logo; the key bar's shared words.
- **Wording, every tab:** `A to apply` → `A: USE`. `Hold A: Punch` / `Hold L: Audition` / `Hold R + Select:
  audition` → one word, `LISTEN`, always on **hold L** (Sample Granular moves off R + SELECT, which also leaves the
  Studio elsewhere). `B + Left / Right: Page` on MASTER and FX → **R + LEFT/RIGHT: PAGE** like SYNTH, so B + LEFT/RIGHT
  only ever changes tab.
- **Case:** all capitals (`Wet / Dry` → `WET`, `Signal path` goes, see FX).

## FX (the Studio's master effect, Clouds-style)

- **Wrong:**
  - Two ways to switch it off: `MODULE BYPASS` and `ACTIVE OFF`, which can disagree (MODULE TAPE with ACTIVE OFF).
  - `COLOR` and `TEXTURE` mean something different for each MODULE, and the screen doesn't say what.
  - The big WET / DRY knob repeats the MIX row; the `IN — DRY — OUT` "signal path" is decoration.
  - `USER SLOT 1/16`, `SAVE CUSTOM`, `LOAD CUSTOM`, a `Library` row: three ways to keep settings.
  - `Original factory variation. Apply with A; FX and mastering remain independent.`: jargon, and it explains the code,
    not the sound.
  - Its place: with the instrument rack (`instrument-effects.md`) and the track rack (`track-inserts.md`), "FX" now
    means three things.
- **Change:**
  - Rename the tab **SPACE** (what it is: the shared texture/space effect on the whole mix), to keep it apart from
    the racks. Its `.ptp` data is unchanged.
  - One switch: `MODULE OFF` replaces BYPASS and ACTIVE; ACTIVE goes (old songs: ACTIVE OFF loads as MODULE OFF).
  - COLOR and TEXTURE get the MODULE's own names on screen (for example TAPE: `WEAR`, `FLUTTER`), from a table per
    module in `studio/rack.*`; the stored values are the same.
  - Remove the WET / DRY knob picture and the signal path; MIX is a knob component.
  - Presets like everywhere else: `PRESET >` opens the browser with FACTORY and YOURS; SAVE from there. USER SLOT,
    SAVE CUSTOM, LOAD CUSTOM go (existing user slots become files in YOURS on first start).
- **Wording:** status line under the preset: the preset's one-line sound description only (`Warm tape blur`).

## MASTER

- **Wrong:**
  - It overlaps MIXER's master strip (EQ, OTT, LIM, the master fader) with a second chain (saturation, compressor,
    width, high pass, output, ceiling); nothing tells you the order between them.
  - `ACTIVE`, again, beside a preset called CLEAN.
  - Labels in engineering words: `COMP THRESHOLD`, `COMP RATIO`, `ATTACK 13.4 ms`, `Peak ceiling -0.2 dBFS`.
  - The orange curve ignores the theme.
- **Change:**
  - The screen shows the whole master chain in signal order, one section rule each, so MIXER and MASTER are two
    views of one chain: `MASTER: EQ › OTT › SATURATE › SQUEEZE › WIDTH › LIMIT › OUT` (MIXER keeps its short rows
    and gets `MASTER >` to jump here). No setting moves; only the order is drawn.
  - One switch: preset `OFF` replaces ACTIVE.
  - The dynamics curve is a picture box in SIGNAL colour.
- **Wording (label → new):** SATURATION → `WARMTH`; COMP THRESHOLD → `SQUEEZE FROM` (dB); COMP RATIO → `SQUEEZE
  AMOUNT`; ATTACK / RELEASE → `GRAB` / `LET GO` (ms); STEREO WIDTH → `WIDTH`; HIGH PASS → `LOW CUT`; Output →
  `GAIN`; Peak ceiling → `CEILING`. The help keeps the engineering name in brackets for those who know it
  (`SQUEEZE AMOUNT (ratio)`).

## PUNCH

- **Wrong:**
  - The 8 category tabs (RHYTHM … DAMAGE) are a second tab row under the Studio's, so two tab rows on one screen.
  - Each pad draws a moving vector picture (`brand::punch_motion`), decoration.
  - The resample box (`REC 4.0s / 4 BARS`, `L+R+Start: REC/STOP B+Up: Use take B+Down: Length`) repeats RECORD and
    adds three combos that exist nowhere else (B+UP, B+DOWN).
  - `HELD A` / `READY` / `HELD` shown three times.
- **Change:**
  - Categories become a list row (`BANK DUB / SPACE`) stepped with L / R (as today) and shown as the page name, not a
    tab row.
  - Pads: name and a still picture of the effect (its curve or a small icon), the held pad in ACCENT; one `HELD`
    mark.
  - The resample box goes: resampling is on RECORD (one place); L + R + START keeps working everywhere as the
    shortcut. B + UP / B + DOWN are freed.
- **Wording:** `Hold A: Punch  Release A: Restore` → key bar `HOLD A: PLAY PAD`. Pad descriptions stay (they are
  plain: "Dark, saturating feedback echo").

## RECORD

- **Wrong:** two recorders in one tab with two help pages (`Record / Internal mix`, `Record / Input`); `REFRESH
  MIC / USB`; `Internal master resamples the mix after FX/Master, including Punch`; the take is "used" with B + UP in
  PUNCH but `USE TAKE` here.
- **Change:**
  - One page, top to bottom: `SOURCE` (SONG MIX / INPUT name), `LENGTH` (FREE, 1, 2, 4, 8 BARS), `FORMAT`, `SLOT`,
    then the actions `RECORD >` and `USE TAKE >`, then the input level meter. The loop render of
    `render-and-files.md` is a LENGTH choice here (`LOOP 4 BARS`), not a new page.
  - REFRESH runs by itself when the SOURCE list is opened.
- **Wording:** `Internal master` → `SONG MIX`; `Use Take` → `USE TAKE` opens the sample editor (one name in both
  places); `REFRESH MIC / USB` goes; help line: "Records what you hear, including PUNCH. Starts with the song."

## DRUMLAB

- **Wrong:** `GROOVE SETTINGS` and `STEP GRID` cards side by side, plus `GENERATE`, `PREVIEW`, `APPLY TO SONG`
  buttons; `SOURCES` is a second page reached with L + LEFT/RIGHT (every other tab pages with R + LEFT/RIGHT);
  `Density`, `Variation`, `Fill`, `Seed 0000005C` mean little to a new user; APPLY needs two presses but doesn't say
  so.
- **Change:**
  - Paging with **R + LEFT/RIGHT** like every tab (GROOVE, SOUNDS); L + LEFT/RIGHT stays as an alias for one release,
    then goes.
  - The grid a picture box on the right (or full width in wide mode); settings as a list on the left.
  - Actions as words: `NEW PATTERN >` (was GENERATE), `LISTEN >` (PREVIEW), `ADD TO SONG >` (APPLY); the second press
    is asked in the status line: `PRESS A AGAIN TO ADD 2 BARS AT SONG ROW 10`.
  - Step FX from `drumlab-step-fx.md` live in Step Edit, as that spec says.
- **Wording:** `Sources` → `SOUNDS` (they are the lane sounds; "Sources" is another tab); `Density` → `BUSY`;
  `Variation` → `CHANGE`; `Fill` → `FILLS`; `Humanize` → `LOOSE`; `Seed` → `TAKE` (a number you can step to get the
  same pattern back). Help keeps the old words in brackets once.

## SOURCES

- **Wrong:** a 3-step wizard header (`1/3 FIND`, `FIND > LISTEN > MARK > USE`) on a screen where nothing is locked;
  13 rows on the left in two text sizes; `Provider`, `License filter`, `Quick clip`, `Render + Edit`; tags and the
  credit run off the screen; a `> RUN` ticker.
- **Change:**
  - Three pages by R + LEFT/RIGHT, named for what you do: **FIND** (where, genre, search, licence), **LISTEN** (results,
    tracks, transport), **CUT** (IN / OUT, clip, record live, save). No step counter.
  - The credit line scrolls on the cursor row only.
  - The ticker goes.
- **Wording:** `Provider` → `FROM`; `License filter` → `ONLY FREE TO USE` ON / OFF (ON hides NC, ND and unknown terms);
  `Quick clip` → `CLIP FROM HERE`; `Render + Edit` → `SAVE CLIP >`; `Save last` → `SAVE LAST MINUTE >`; `LOADED` →
  `DOWNLOADED`; `Target slot` → `SLOT`.

## HARMONY

- **Wrong:** two names (`HARMONY / CHORD MACHINE`); a set name with an underlined font (`Jazz / Late Set / Key C`);
  roman numerals with no key shown beside them; a lock icon only, no word; `SHAPE` and `VOICING`; it overlaps the
  CHORD editor of branch `chord-editor`, which edits the same 64 chords.
- **Change:**
  - Once `chord-editor` merges, HARMONY is the place to **make a progression** (style, set, slots, write to a phrase)
    and CHORD the place to **edit one chord**: A on a slot opens it in CHORD; the two share the chord list. No chord
    editing on HARMONY beyond picking.
  - Slots show the degree and the chord: `ii  Dm7`; a locked slot shows `LOCK` in ACCENT 2.
  - The voicing graph is a picture box with the note names (as today) in SIGNAL.
- **Wording:** `HARMONY / CHORD MACHINE` → `HARMONY`; `Generate` → `NEW CHORDS >`; `Loop` → `LISTEN >`; `Write` →
  `WRITE TO PHRASE >`; `SHAPE` stays (the chord's kind: major 7…); `VOICING` → `SPREAD` (how the notes are stacked).

## SAMPLE GRANULAR (opened from SYNTH)

- **Wrong:** its own hint vocabulary (`Hold R + Select to audition`, `A on waveform: switch View / Position`, `A/B
  stores settings, then swaps`); a second A/B with a blend (`A + Left / Right blends A and B`); grain presets in
  their own browser with banks and a 16-favourite list separate from the sound browser's stars.
- **Change:**
  - LISTEN on hold L, as everywhere.
  - Its A/B is the SYNTH tab's A/B (`studio-redesign.md`); the blend stays as a row `BLEND A–B`.
  - Grain presets open in the sound browser (FACTORY, YOURS, stars), one browser in the app.
  - The waveform's VIEW / POSITION modes: R + UP/DOWN zooms (as the sample editor), A + LEFT/RIGHT moves POSITION;
    no mode switch.
- **Wording:** `Freeze` stays; `Scan` → `PLAYING AT`; `.ptgrain settings-only` → `SAVE SETTINGS` / `SAVE WITH SOUND`.

## Controls that change

| Where | Today | After |
|---|---|---|
| MASTER, FX pages | B + LEFT/RIGHT | R + LEFT/RIGHT (B + LEFT/RIGHT is only tabs) |
| DRUMLAB pages | L + LEFT/RIGHT | R + LEFT/RIGHT |
| SAMPLE GRANULAR listen | hold R + SELECT | hold L |
| PUNCH take length / use | B + DOWN / B + UP | gone (RECORD's rows) |
| SOURCES pages | none (one long list) | R + LEFT/RIGHT: FIND, LISTEN, CUT |

## File format and platforms

- No song change. FX's ACTIVE folds into MODULE OFF and MASTER's ACTIVE into preset OFF **on load only**; saving
  writes the same keys as today (ACTIVE kept as 0/1, set from the module), so upstream still reads the songs.
- Existing FX user slots become preset files in `Presets/` once, on first start.
- Shared UI code; no platform difference. Fewer pictures (no punch motion, no knob picture) costs handhelds less.

## Help

- `studio_help.cpp`: every tab's help rewritten in the new words, with the old word in brackets once where a name
  changes. `help_text.h`: any line that names these Studio controls. Manual: the Studio chapter (with
  `studio-redesign.md`).

## Tests

- Old songs with FX ACTIVE OFF, MASTER ACTIVE OFF load as MODULE OFF / preset OFF and render bit for bit the same.
- Every Studio tab passes the `ui-redesign.md` layout checks (grid, three type sizes, nothing under the key bar).
- Each changed key: the old one does nothing (or its one-release alias works), the new one works.

## Out of scope

- New effects, new Punch pads, new Sources providers; the CHORD editor itself (`chord-editor.md`).
