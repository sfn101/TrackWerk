# Themes: six standalone looks, palettes and fonts inside them

Decided by the user on 2026-12-24 after seeing the pictures of looks A, B and C ("I liked all of them").
Part of roadmap item 24. **This spec wins over [ui-redesign.md](ui-redesign.md)** wherever they differ (its colours,
boxes, frame, "no new themes" and "keep every theme and material"). Its grid, controls, wording and motion stay.
Choices marked *(default)* are Claude's, open to the user's review.

**Status: drawing. Nothing is built until the user has approved the pictures of the last three themes.**

## What the user decided

1. **The old styles and themes go.** Six new themes replace them. A theme is a complete, standalone look: its own
   layout details, boxes, cursor, meters and pictures, not only colours.
2. **Six themes, shown as two rows of three.** The first three are flat and matte. The other three are drastically
   different from those and from each other; they may have depth, and may be influenced by old trackers or Windows XP,
   but must be unique and not a cliché. Neat, simple and clear applies to all six.
3. **Palettes live inside a theme.** Pick one from a list, or change the colours one by one as today. The list is
   today's themes, repurposed as palettes.
4. **A palette brings its font.** The font can then be changed alone, keeping the colours.
5. **More fonts that are not pixelated,** readable on small and big screens. The pixel fonts stay.
6. **The sidebar goes left or right,** a setting of the theme. Each theme has a default side; the user can switch it.
7. **Every screen is designed for every theme:** tracker screens, Studio, sampler, settings, file browser, dialogs,
   everything that has a window. One unified feeling inside a theme.
8. **The Studio, ADVANCED included, is in the main window** (studio-redesign.md). **The sampler may stay its own
   window above the main one,** as today, as long as it is drawn in the theme.
9. **The theme picker is redesigned** ("it looks horrible"). Choosing by up/down as today is fine, or something better.
10. **An optional background pattern** (2026-12-24), subtle, never taking from the information or distracting.
11. Colours code things: a track has the same colour on every screen. Never colour as the only clue: a number, name or
    position always says the same.

## The six themes

| Row | Theme | Idea | Sidebar | Palette it starts with |
|---|---|---|---|---|
| 1 | **LINE** (was A) | Text on a bare ground, no boxes; thin lines for values | right | CHARCOAL |
| 1 | **TILES** (was B) | Every filled cell is a solid flat block in its track's colour | right | CLAY |
| 1 | **FIELD** (was C) | One big colour panel says which track you are on; the rest is calm | left | PLUM |
| 2 | **POCKET** | A groovebox: one big backlit screen, its light is the colour of the track you are on; dark LCD blocks on it; the value under the cursor shown large at the top; a row of 16 step lamps below | right | POP |
| 2 | **DESKTOP** | Small windows on a desk, the sidebar is the taskbar | left | LAGOON |
| 2 | **TRANSIT** | A city transit map: each track is a coloured line, a stop where the chain changes; in PHRASE the line bends with the melody | right | CITY |

KEYS and HORIZON, the first drawings for places 4 and 6, were turned down on 2026-12-24: KEYS looked too much like
TILES, and the user did not like HORIZON. TILES stays. Controls are the same in every theme: rows go down, columns
across, and POCKET's step lamps only show, they are not something to press.

**POCKET, after the user's second look (2026-12-24, "I really love what you did"):** the frame, sidebar and bottom bar are
exactly the colour of the dark inside the screen. It has a reversed version: dark screen, and the body in the track's
colour. The user's decision (2026-12-24): one on/off row in the picker, REVERSE COLOURS, shown for POCKET only. OFF is
the light screen and the default *(default)*.

**Five effects (16-track songs, sixteen-tracks.md):** drawn 2026-12-24 (`five-effects.png`) in TRANSIT and POCKET. Note,
volume, instrument and FX1-FX5 all fit on one 4:3 page with the text at the same size, so PHRASE needs no second page.
To be checked in the other four themes, and with the pixel fonts, when each is built: a theme or font where five do not
fit uses the second page of sixteen-tracks.md.

**TRANSIT's melody (decided by the user, 2026-12-24, "I like it"):** no melody area of its own on PHRASE or CHAIN. The small strip at
the right of the title shows the oscilloscope, and SELECT + LEFT/RIGHT changes it to the notes or the melody
(top-strip-views.md). PHRASE keeps a straight line in the track's colour with a stop per note. Drawn 2026-12-24:
`transit-3-effects.png`, `transit-5-effects.png` (no strip drawn there yet), `compare-phrase.png` (right side).
On CHAIN the strip shows only the melody of the phrase under the cursor, never all phrases side by side:
`transit-chain-melody.png`.

**TRANSIT's line, neat (the user, 2026-12-24: the first one looked crowded and sloppy):** 3 px wide, smooth edges, 45-degree
bends halfway between notes so every stop sits on a flat piece, and no grid lines or cursor block behind the strip.
Stops (the user's choice): PHRASE has open circles 8 px across, CHAIN solid dots 7 px across. The stop under the cursor
keeps its ring in the track's colour and is filled dark, 11 px across; CHAIN's melody strip has no such stop, its row
line does *(default)*. `transit-line-final.png`; the two versions before it: `neat-phrase.png`, `neat-chain.png`.
Round shapes and pills get the same smooth edges, which the app's canvas must learn.

**CHAIN, everything planned (`transit-chain-final.png`):** bank digit, phrase, transpose with its bar, hollow empty
phrases, playing row, song row, strip, key bar, 16 tracks, the two maps. New there: wide mode's view of the
phrase under the cursor also on 4:3, and all 16 tracks in the sidebar.

**Every theme's PHRASE must show three effect columns.** The first pictures of LINE, TILES, FIELD and DESKTOP show one
or two: that is a mistake in the pictures. The top strip's views (top-strip-views.md) need a place in every theme too;
no picture shows one yet.

The names are *(default)*. Pictures: [themes/](themes/); the code that drew them, with the app's own canvas, is in `themes/sketch/` (never shipped).

## Palettes

- Any palette works in any theme. A theme remembers its own last palette, font, changed colours and side *(default)*.
- A palette has: ground, panel, text, label, empty, and **8 track colours**; plus cursor, playhead, warning and
  signal, which follow from those unless changed *(default)*.
- New: CHARCOAL, CLAY, PLUM, OAT, POP, CITY, MILK, LAGOON, DUSK and others drawn with the pictures. Today's named themes are
  converted: their ground, panel, text and accent are kept and 8 track colours are chosen to fit.
- Palettes that end up looking the same are merged *(default)*; the list of merged names goes to the user first.
- The six Studio ADVANCED pastels are the base of CHARCOAL. The user's rule from 2026-12-21 holds: no bright green and no
  grey as a coding colour; easy to tell apart, also with weak eyesight.
- An effect command never uses another track's colour (TILES' first picture did: wrong).
- `.ptt` files still load, as custom colours *(default)*.

## Fonts

- All 17 of today's stay. New smooth ones, all under the SIL Open Font License, licence to be checked for each file
  before it is added *(default)*: Atkinson Hyperlegible (made for weak eyesight), Inter, IBM Plex Mono, JetBrains Mono,
  B612 Mono (made for cockpit screens). Liberation Sans is already in the app.
- They are stored as ready-made smooth letters at the three type sizes, as `font_ui.h` is, so no platform draws from
  a font file while running.
- Notes and hex always sit in fixed cells, so a proportional font never shifts a column.
- Every font passes: `0`/`O`/`D`, `8`/`B`, `1`/`I`, `5`/`S`, `6`/`G` can be told apart at the smallest size. COMPACT GRID
  fails `8`/`B` today: fix its `B`.

## Background pattern

- A row in the picker, for any theme: NONE, DOTS, GRID, DIAGONAL, WAVES, CONTOUR, WEAVE, STARS, RINGS. Every theme
  starts on NONE *(default)*. The choice is saved with the theme's other settings.
- Drawn only on the bare ground: never on a panel, cell, button, window or POCKET's screen. The pattern is the ground
  colour moved 7.5% towards the text colour (9.5% on light palettes) *(default)*.
- It never moves, and is drawn once and kept, so it costs handhelds nothing per frame.
- These replace the 18 surface materials (`kSurfaceStyleCount`, `theme.h`) *(default)*. When building, reuse the drawing
  of a material that matches (Etched Contours, Carbon Weave, Precision Grid, Pixel Constellation).

## The theme picker

- SETTINGS > THEME opens one full screen: six pictures, 3 × 2, each the theme's real SONG screen in small.
- D-pad moves over the pictures; the app takes the look at once, so the whole screen is the preview.
- Under them, rows with left/right: PALETTE, FONT, SIDEBAR (LEFT / RIGHT), BACKGROUND, REVERSE COLOURS (POCKET only), COLOURS (opens the one-by-one list, with
  RANDOM, SAVE and LOAD, which today's editor has).
- A keeps it, B goes back to what it was *(default)*.

## What goes

Surface materials, scene families, the grid-style choices and today's scene picker: each theme decides these now
*(default)*. SHOW motion's scene animations go *(default)*.

## How it is built *(default)*

- A theme is a set of drawing functions for shared parts (screen frame, sidebar, title, row, cell, cursor, value bar,
  picture box, meter, section, tabs, dialog, key hints). Screens say what they show, the theme says how it looks, so a new
  screen fits all six without six copies.
- Where a shared part is not enough for a theme (MIXER, INSTRUMENT, Studio), the screen has its own layout for it.
- `dx/ui-redesign` steps 1 to 3 already moved many screens to shared parts; that is the starting point.
- No song-format change. `settings.json` gains theme, and per theme palette, font, colours and side. A missing or
  unknown value gives the default.
- Handhelds: the background pattern and TRANSIT's lines are redrawn only when they change. No theme may cost more per frame than today's heaviest scene.

## Order

1. Pictures of the last three themes and the picker; the user approves.
2. Shared parts + LINE on every screen, palettes, sidebar side, the picker.
3. TILES, FIELD, POCKET, DESKTOP, TRANSIT, one at a time, every screen each, pictures checked.
4. Smooth fonts. 5. Remove the old themes, materials and picker. 6. Help, manual, hand test.

## Tests

Every screen × 6 themes × both sidebar sides × 640 and 854 wide: no cut or overlapping text, text contrast 4.5:1,
labels 3:1, a track's colour the same on every screen, any two track colours of a palette clearly different.

## Help

SELECT help for the picker's rows; the manual's Appearance chapter rewritten.

## Out of scope

User-made themes (palettes can be user-made); touch-only layouts; more than six themes.

## Wide screens (854x480), drawn 2026-12-24

Pictures: `themes/wide-1.png` to `wide-3.png` (PHRASE, each theme's default palette). The earlier pictures are all the square 640x480 version.

- The square layout stays where it is. A right sidebar moves to the far edge; a left one stays.
- PHRASE uses the extra 214 pixels for the other tracks' notes on the same rows, view only, in each theme's own style (`wide-mode.md`).
- LINE, TILES, FIELD and DESKTOP were sketched with one or two effect columns. The built screens show all three; their wide layout with three is still to be drawn.

## 16 tracks and five effects, square and wide (drawn 2026-12-24)

Pictures: `themes/final16-1-line.png` to `final16-6-transit.png` (sketch `fourteenth.cpp`). This section wins where an
earlier one differs.

- **No two texts touch** (the user's rule): at least 4 pixels between texts side by side, and nothing outside the screen.
  The sketch measures every text. The app's `ptui-style-check` gets the same check, on every screen, theme and width.
- **What does not fit** scrolls ("Scrolling"). On PHRASE the note, volume and instrument
  always stay; only the effects move, one at a time.
- **Square PHRASE:** TILES, FIELD, POCKET, DESKTOP and TRANSIT fit all five effects on one page. LINE shows three
  and scrolls to FX4-5, because its letters are wider.
- **Wide PHRASE:** all five effects in every theme. Five themes also show seven other tracks' notes, view only.
  LINE does not *(default)*: they would only fit cramped, so it gives the room to the effects. This is an exception to
  `wide-mode.md`.
- **Sidebar:** all 16 tracks in every theme, with number and playing note; LINE has no names.
- **DESKTOP:** the Step and Scope windows are not on PHRASE in 16-track songs. In wide, an "Other tracks" window sits beside
  the phrase.
- **TRANSIT wide:** the melody line stretches over the effects and the other tracks *(default)*.

## SONG, CHAIN and INSTRUMENT, square and wide (drawn 2026-12-24)

Pictures: `themes/pages16-1-line.png` to `pages16-6-transit.png`, and `pages16-7-song-9-16.png` for SONG's second page. Drawn with a made-up song. Every choice below is *(default)* until the user says otherwise.

- **SONG, square (all themes):** eight tracks in view, scrolling one at a time ("Scrolling"); the row numbers, sidebar and title stay. The tracks in view (`1-8`, `2-9`) stand under the S of the page map.
- **SONG, wide:** all 16 tracks at once, with a wider gap between 8 and 9. LINE's bigger letters don't fit 16, so LINE shows eight and scrolls and shows the chain under the cursor (Phr, Tsp) at the right, view only.
- **SONG, playing row:** a bar under each playing cell. The small triangle is drawn only where there is room: not in wide, LINE or TRANSIT.
- **SONG, TRANSIT:** a track is a line; a stop is where a new chain starts. Square: plain numbers beside the line. The cursor is the only dark pill, with its stop filled.
- **CHAIN:** phrases and transpose at the left, with a small bar per row for the transpose amount; the phrase under the cursor at the right, view only. Square shows Note, Vol and Inst; wide adds FX1 to FX3.
- **INSTRUMENT:** the same rows as the app today, grouped under Shape, Send and Sample. A bar shows the amount of each value and never runs under the number (TILES fills the cell instead). Wide adds the mods' live values at the right, view only.

To rebuild the sketch: `fourteen_lib.cpp` is `fourteenth.cpp` with `int main(` renamed to `int main14(`.

## Studio, mixer, sampler and sound browser, square (drawn 2026-12-24) *(default)*

Pictures: `themes/screens19-1-studio-simple.png`, `screens19-2-studio-advanced.png`, `screens19-3-mixer.png`, `screens19-4-sampler.png`, `screens19-5-sounds.png`. Each holds the six themes; the same controls stand in the same order in all of them, only the drawing changes. Values and names in them are examples.

- **How each theme draws a control:** LINE a big number over a thin line; TILES a tile that fills up; FIELD a colour block with a bar on its top edge; POCKET a ring of segments; DESKTOP a real knob or fader; TRANSIT an arc with a stop on it. Waves and envelopes follow the same rule (line, bars, filled area, dots, scope, route line).
- **Studio, simple:** Studio tabs, model, preset, the Advanced button, three macros, then Filter / Amp / Mods / Rack, which every instrument shares.
- **Studio, advanced:** page tabs, the two oscillator waves, twelve controls to a page. On/off controls are switches, never knobs. The page count (`2 / 8`) stands in the top line.
- **Mixer:** eight tracks, the `9 >` scroll tab, and the master strip, which never scrolls. Effects and master values are below. In LINE only the cursor's track shows its name and dB, because its letters are wide; the track number is always shown.
- **Sampler:** the wave with numbered slices, the chosen one lit, nine values, six buttons.
- **Sound browser:** tabs All / Factory / Yours / Stars, kinds on the left, sounds on the right, the `12 v` scroll tab, and a listen panel. Keys as today: hold L listens, A loads, R stars.
- When LINE's Studio tabs don't fit, the row ends in a scroll tab (`DRUMLAB >`).
- Not drawn: the wide versions, X1.5 and X2, the other Studio tabs.

## Screens without the sidebar *(default)*

Asked for by the user on 2026-12-24. Pictures: `themes/screens20-1-studio-simple.png`, `screens20-2-studio-advanced.png`,
`screens20-3-sampler.png`, `screens20-4-sounds.png`. For these screens they replace the `screens19` pictures, which stay for the mixer.

- **Main screens keep the sidebar:** SONG, CHAIN, PHRASE, INSTRUMENT, MIXER. **Screens opened to work on one sound use the
  full width:** Studio (simple and advanced), sampler, sound browser. The same in all six themes, square and wide.
- **The top line keeps what is still needed:** the track's number and colour, a play mark while the song plays, the tempo,
  and the page count when there is one. FIELD's colour block becomes a strip across the top; DESKTOP's taskbar moves to the top.
- **Studio, advanced:** four controls across and three rows, still twelve to a page, so the waves are taller.
- **Sampler:** four values or buttons across, so the wave is longer and taller.
- **Sound browser:** a column with the kind of each sound.
- LINE still ends its Studio tabs in a scroll tab (`SOURCES >`): all eight fit, but too close together.
- The sidebar's left or right setting has no effect on these screens.

## Big synths in ADVANCED (one part at a time: the user's choice, 2026-12-24)

Rules for tables: `studio-redesign.md`, ADVANCED. Pictures: `themes/screens22-dx7-ops.png` (DX7),
`themes/screens21-2-d5b.png` (D500). Not chosen, the table: `screens21-1`, `-3`, `-4`.

| Synth | Parts | Settings (counted by hand from the code) |
|---|---|---|
| D500 | 4 partials in 2 tones | about 280; the app shows 12 today |
| PICO D5 | same shape as D500 | not counted |
| DX7 | 6 operators | about 145 |
| YM2612, YM2151, OPL3 | 4 operators | 42 for the YM2612; the other two not counted |

- **One part at a time:** the part names on top pick the part; its settings and curves fill the page in its colour.
  This page may hold more than 12 settings, so that a whole part is seen at once.
- **Picking** *(default)*: UP to the names, LEFT/RIGHT picks a part, A turns it on or off.
- **Names:** an FM synth has **operators**: tab `Ops`, parts `Op 1`, `Op 2`... (LINE: `OPS`, `OP1`). FM synths: DX7 (6),
  YM2612, YM2151, OPL3 (4 each), OPLL (2, called Modulator and Carrier). The D500 is not FM: its parts are partials.
  Other synths keep `Osc`.
- **Each synth gets its own layout** from its own settings, in this style; the DX7 is the example (the user,
  2026-12-24). They are not all drawn first.
- **Lines** above the names show which part feeds which (DX7 algorithm) or which are paired (D500 tones). A part
  that is off has an outlined name and dim values, hatched where the theme tints its columns.
- **Part colours:** mint, blue, yellow, pink, lilac, orange, fixed in every theme. POCKET colours only the names; its
  value bars go when rows are under 24 px.
- **To build it:** a folder synth has at most 48 controls today (`kSynthParams`). D500 and DX7 need more.
- Not drawn: wide, X1.5 and X2.

## Scrolling: showing that there is more

*(default)*, waiting for the user. It replaces the small triangle, and it replaces turning whole pages wherever this
spec or another one says so. Pictures: `themes/scroll18-1-themes.png`, `scroll18-2-moving.png`, `scroll18-3-sizes.png`.

- **The tab names what comes next:** the next track's number, effect, row or section, with an open chevron: `9 >`,
  `FX3 >`, `0A v`, `EQ v`. Never a bare or filled triangle, which reads as play. A track's tab has that track's colour.
- **The edge of what comes next shows,** faded, on the rows where it holds something. Only on the right and below;
  on the left the tab stands above the row numbers.
- **No tab means nothing more that way.** A tab never covers a value or a heading.
- **Where you are:** a bar beside the track list marks the tracks in view, at X1. The page map shows `2-9`.
- **Movement:** one whole track or one whole effect at a time, following the cursor, never half a column. Row numbers,
  note, volume and instrument stay in place. Playing never scrolls the view. Holding the D-pad repeats as it does now.
- A short slide shows the direction; MOTION off removes it.
- Rows scroll one row at a time by the same rule.
- X2 tabs carry only the number (`3 >`) where the name does not fit, and SONG and PHRASE show 7 rows so the tab has room.
- **The playing cell on SONG** keeps its bar and loses the triangle beside it, so no small triangle is left that could
  mean "scroll". LIVE's queued stop keeps its own.
- The style check covers the tabs, their chevrons and the faded edges at every size.

## Screen size: X1, X1.5, X2 (proposal 2026-12-24, waiting for the user)

Pictures: `themes/size17-1-song.png`, `size17-2-phrase.png`, `size17-3-instrument.png`, `size17-4-song-wide.png` (`sketch/seventeenth.cpp`, `lab17.py`).

- One SIZE row in the theme picker, for every theme: X1 (default), X1.5, X2 *(default)*.
- **One factor for everything** (the user, 2026-12-24): letters, boxes, circles, gaps, lines, arrows, sidebar, map and tempo all grow by the same 1.5 or 2. Never the text alone, never a box left behind. A screen is laid out as at X1 on a smaller page (427x320 or 320x240; wide 569x320 or 427x240) and drawn bigger.
- What no longer fits scrolls; nothing is squeezed. The tabs in "Scrolling" show what is there.
- SONG square: X1.5 10 rows, 6 tracks; X2 7 rows, 4 tracks. Wide: X1.5 10 rows, 8 tracks; X2 7 rows, 6 tracks *(default)*.
- PHRASE square: X1 16 steps, 5 effects; X1.5 9 steps, 2 effects; X2 7 steps, 1 effect. The note, volume and instrument stay; only the effects scroll *(default)*.
- INSTRUMENT square: two values a line, scrolls *(default)*.
- Sidebar: 8 tracks a page (the page with the cursor's track), number and playing note, no names *(default)*. X2 drops the key hints; POCKET drops its step lamps at X1.5 and X2.
- X2 is the limit.
- The smooth font needs its own letters at 24, 27 and 36 pixels: today it has only 12 and 18, and stretching them looks rough.
- The style check must measure this at every size: each text inside its own box, 4 px (times the size) from the next text, and shapes (the melody line) inside their place.
