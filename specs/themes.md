# Themes: six standalone looks

Roadmap item 24. Rewritten 2026-12-24 as one clean document; older wording is in git. **Status: approved by the user,
building.** This spec wins over [ui-redesign.md](ui-redesign.md) (its grid, wording and motion stay),
[wide-mode.md](wide-mode.md) and [sixteen-tracks.md](sixteen-tracks.md) wherever they differ. The Studio's contents are in
[studio-redesign.md](studio-redesign.md); how it looks and how you move in it are here.
*(default)* marks Claude's choices, open to the user's review.

## Goal

Neat, simple and clear, like the M8 or Polyend Tracker, with pastel colours that code things. The old themes, scenes
and materials go. Six new themes replace them, each a complete look on every screen, in one feeling.

## Rules for every theme

**Nothing keeps the old style (the user's decision, 2026-12-24).** The chosen theme and its palette draw the whole app: every
screen, Studio tab, pop-up, picker, message and picture. It must feel like one program. A theme is finished only when
every row of "Everything the theme draws" is ticked for it, and the redesign is released only when all six are.

1. **Same controls, same order, same words in all six.** Only the drawing changes.
2. **A track has the same colour on every screen.** Colour is never the only clue: a number, name or position says the
   same. No bright green and no grey as a coding colour. An effect command never uses another track's colour.
3. **No two texts touch.** At least 4 px between texts side by side. Nothing is cut or off screen. What does not fit
   scrolls; nothing is squeezed.
4. **More this way** is always shown by a scroll tab ("Scrolling"), never by a triangle, which reads as play.
5. **Clean and spacious.** Fewer things on a screen beats smaller things. No bevels or gloss.
6. **Everything works with D-pad and buttons.** No stick, no touch needed.
7. Text contrast 4.5:1, labels 3:1. Any two track colours of a palette are clearly different, also with weak eyesight.

## The six themes

| Theme | Idea | Sidebar | Palette | How it draws a control |
|---|---|---|---|---|
| **LINE** | Text on a bare ground, no boxes, thin lines for values. The app's default theme *(default)* | right | CHARCOAL | a big number over a thin line |
| **TILES** | Every filled cell is a flat block in its track's colour | right | CLAY | a tile that fills up |
| **FIELD** | One big colour panel says which track you are on; the rest is calm | left | PLUM | a colour block with a bar on its top edge |
| **POCKET** | A groovebox: one big backlit screen in the colour of your track, dark LCD blocks on it, 16 step lamps below | right | POP | a ring of segments |
| **DESKTOP** | Small windows on a desk; the sidebar is the taskbar | left | LAGOON | a real knob or fader |
| **TRANSIT** | A city transit map: each track is a coloured line with stops | right | CITY | an arc with a stop on it |

- **POCKET:** frame, sidebar and bottom bar have exactly the colour of the dark inside the screen. The value under the
  cursor stands large at the top. The step lamps only show; they are not pressed. REVERSE COLOURS (on/off, POCKET only,
  OFF by default) gives a dark screen with the body in the track's colour.
- **TRANSIT:** the line is 3 px with smooth edges and 45-degree bends halfway between notes, so a stop sits on a flat
  piece. PHRASE has open circles (8 px), CHAIN solid dots (7 px). The cursor's stop keeps its ring and is filled dark
  (11 px). No grid lines or cursor block behind the strip. The canvas must learn smooth round shapes.
- **LINE** has wider letters than the others, so its words are shorter and it scrolls sooner.

## Screens

Pictures are in [themes/](themes/). Where a picture and this text differ, the text is right.

**Sidebar.** SONG, CHAIN, PHRASE, INSTRUMENT, MIXER and the other tracker screens keep it. The Studio, the sampler and the
sound browser use the full width. Their top line keeps the track's number and colour, a play mark, the tempo and the
page count; FIELD's block becomes a strip across the top and DESKTOP's taskbar moves to the top. The sidebar lists all
16 tracks with number and playing note (names where they fit), the page map and the tempo.

**Top strip.** Every theme has a place for the views of [top-strip-views.md](top-strip-views.md); SELECT + LEFT/RIGHT
changes the view.

| Screen | Square (640x480) | Wide (854x480) | Pictures |
|---|---|---|---|
| **SONG** | 8 tracks in view, scrolling one at a time | all 16, a wider gap after 8. LINE shows 8 and the chain under the cursor | `pages16-*`, `pages16-7` |
| **CHAIN** | phrases and transpose with a small bar; the phrase under the cursor at the right with Note, Vol, Inst | adds FX1-FX3 | `pages16-*`, `transit-chain-final` |
| **PHRASE** | note, volume, instrument and FX1-FX5. LINE shows 3 effects and scrolls | all 5 effects, and 7 other tracks' notes, view only. LINE leaves those out | `final16-*` |
| **INSTRUMENT** | today's rows under Shape, Send, Sample; a bar for each amount, never under the number | adds the mods' live values, view only | `pages16-*` |
| **MIXER** | 8 tracks, scroll tab, master strip that never scrolls; effects and master values below | 16 tracks *(default)* | `screens19-3` |
| **Studio, simple** | Studio tabs, model, preset, Advanced, three macros, then Filter / Amp / Mods / Rack | same, roomier | `screens20-1` |
| **Studio, advanced** | page tabs, waves, 12 controls a page (4 x 3); switches for on/off, never knobs | two groups side by side | `screens20-2`, `screens22-dx7-ops` |
| **Sampler** | the wave with numbered slices, nine values, six buttons, four across | longer wave | `screens20-3` |
| **Sound browser** | tabs All / Factory / Yours / Stars, kinds left, sounds and their kind, a listen panel | same, roomier | `screens20-4` |

- **SONG's playing row** has a bar under each playing cell, no triangle. LIVE's queued stop keeps its mark.
  In TRANSIT a stop is where a new chain starts.
- **CHAIN and PHRASE in TRANSIT** have no melody area of their own; the top strip shows it. On CHAIN the strip shows only the
  phrase under the cursor. In wide the line stretches over the effects and other tracks *(default)*.
- **DESKTOP's PHRASE** drops the Step and Scope windows in 16-track songs; wide has an "Other tracks" window.
- **8-track songs** use the same layouts with 8 tracks and 3 effects, until [sixteen-tracks.md](sixteen-tracks.md) is built.
- **Bank digit, empty and hollow cells:** [phrase-chain-banks.md](phrase-chain-banks.md), when that item is built.
- **Not drawn** (settings, project, files, dialogs, tables, grooves, EQ, effects, the other Studio tabs, wide Studio):
  built from the shared parts in the same style, pictures checked before the theme counts as finished.
- The sampler may stay its own window over the main one. The Studio is in the main window.

## Moving around the Studio (the user's decision, 2026-12-24)

One sentence: **the D-pad moves, A changes, B switches the thing you are in, R turns the page.**

| Buttons | Simple | Advanced |
|---|---|---|
| D-pad | between settings | same |
| A + D-pad | change: LEFT/RIGHT small, UP/DOWN big | same |
| A + B | back to the sound's own value | same |
| **R + LEFT/RIGHT** | next synth page | next tab on top (Voice, Ops, LFO, Cost) |
| **B + LEFT/RIGHT** | next Studio tab (synth, effects, chords) | next part: Op 1, Op 2... or partial, oscillator, filter |
| **B** alone | back to the tracker | back to simple, where you were |
| hold L | hear the sound | same |

- **The cursor stays on the same setting** when the part changes, so Op 1's Level becomes Op 2's Level. If the new part
  has no such setting, it goes to the nearest one *(default)*.
- **Changing tab keeps the part** when the new tab has the same parts (D500: partial 2 on Wave, then on Filter).
- **Without the shortcut:** UP from the settings reaches the part names, UP again the tabs. LEFT/RIGHT picks, DOWN goes back
  in. A on a part's name turns it on or off, where the synth allows that.
- B + LEFT/RIGHT after the last part goes to the first *(default)*. On a page without parts it does nothing.
- B counts as "alone" only if no direction was pressed while it was held.
- The key hints name these: `R Tab`, `B Op`, `B Back`. The Studio tabs are out of reach in ADVANCED until B closes it.

## Big synths: one part at a time

| Synth | Parts | Settings |
|---|---|---|
| D500 | 4 partials in 2 tones | about 280; the app shows 12 today |
| PICO D5 | same shape as D500 | not counted |
| DX7 | 6 operators | about 145 |
| YM2612, YM2151, OPL3 | 4 operators | 42 for the YM2612 |
| OPLL | Modulator, Carrier | not counted |

- The part names stand on top; the chosen part's settings and curves fill the page in its colour. This page may hold
  more than 12 settings, so a whole part is seen at once.
- **Names:** an FM synth has **operators**: tab `Ops`, parts `Op 1`, `Op 2` (LINE: `OPS`, `OP1`). The D500 is not FM: its
  parts are partials. Other synths keep `Osc`.
- **Lines** above the names show which part feeds which (DX7 algorithm) or which are paired (D500 tones).
- **A part that is off** has an outlined name and dim values, and keeps its colour.
- **Part colours:** mint, blue, yellow, pink, lilac, orange, the same in every theme. POCKET colours only the names.
- **Each synth gets its own layout** in this style. The DX7 is the example; the others are not drawn first.
- **Built** (`big_settings` in `native/ui/studio_sheet.cpp`): FM synths have `Voice`, `Ops`, `LFO`; D500 and PICO D5 have
  `Patch`, `Tone`, `LFO` (parts: the tones), `Wave`, `Filter`, `Filter env`, `Amp` (parts: the partials).
- The DX7 shows key sync twice, the voice's own and the older override; the override is named `Sync override` *(default)*.
- The earlier look keeps its short pages; the further settings are in the six themes only *(default)*.
- A folder synth has at most 48 controls today (`kSynthParams`, `studio/synth_params.h`). It must grow for D500 and DX7.

## Scrolling

- **The tab names what comes next** with an open chevron: `9 >`, `FX3 >`, `0A v`, `EQ v`. A track's tab has its colour.
- **The edge of what comes next shows,** faded, to the right and below. On the left the tab stands above the row numbers.
- **No tab means nothing more that way.** A tab never covers a value or heading.
- **One whole track, effect or row at a time,** following the cursor. Row numbers, note, volume and instrument stay.
  Playing never scrolls the view. Holding the D-pad repeats as it does now.
- **Where you are:** a bar beside the track list, at X1; the page map shows `2-9`.
- A short slide shows the direction; MOTION off removes it.

## Size: X1, X1.5, X2

- One SIZE row in the picker, for every theme. X1 is the default, X2 the limit.
- **One factor for everything:** letters, boxes, circles, gaps, lines and sidebar. A screen is laid out on a smaller page
  (square 427x320 or 320x240, wide 569x320 or 427x240) and drawn bigger. Never the text alone.

| | X1.5 | X2 |
|---|---|---|
| SONG square / wide | 10 rows, 6 / 8 tracks | 7 rows, 4 / 6 tracks |
| PHRASE square | 9 steps, 2 effects | 7 steps, 1 effect |
| INSTRUMENT | two values a line, scrolls | same |
| Sidebar | the 8 tracks around the cursor, no names | same, no key hints |

- POCKET drops its step lamps above X1. X2 tabs carry only the number where the name does not fit.
- Pictures: `size17-*`, `scroll18-3-sizes`.
- **How it is built:** every screen draws itself as at X1 on a canvas with 1.5 or 2 times the pixels (letters from the 18,
  27 and 36 atlases, never stretched). `ui/big_view.cpp` shows the part round the cursor, with one title line, the narrow
  sidebar and the scroll tabs. A page names its columns and rows (`Canvas::say_column`, `say_rows`), so whole ones scroll;
  any other page scrolls by its content *(default)*.
- SIZE is one setting for all themes, `lookSize` 1 to 3 in `settings.json`; anything else is X1.
- The next row and column show faintly where there is room for a part of one *(default)*.
- The strip under the page (scope), the wide layout's look-only side panels and the key hints at X2 are left out *(default)*.
- A box larger than the page keeps its title and scrolls with the cursor. The quick help shows what fits, A the rest *(default)*.
- Start-up, idle, VISUALIZER and the CLASSIC look stay at X1 *(default)*, and so do the reading pages inside the
  Studio (STUDIO HELP, the DRUMLAB and SOURCES help): they have no cursor to scroll by.

## Palettes

- Any palette works in any theme. A theme remembers its own palette, font, changed colours and side *(default)*.
- A palette has ground, panel, text, label, empty and **8 track colours**; cursor, playhead, warning and signal follow from
  those unless changed *(default)*. Tracks 9-16 repeat the 8 colours, and their number tells them apart *(default)*.
- New: CHARCOAL (from the Studio's six pastels), CLAY, PLUM, OAT, POP, CITY, MILK, LAGOON, DUSK. Today's named themes become
  palettes: ground, panel, text and accent kept, 8 track colours chosen to fit.
- Palettes that would look the same are merged; the list of merged names goes to the user first *(default)*.
- Colours can be changed one by one, as today. `.ptt` files still load, as custom colours *(default)*.

## Fonts

- A palette brings its font; the font can then be changed alone.
- Today's 17 stay. New smooth ones, SIL Open Font License, the licence checked for each file: Atkinson Hyperlegible, Inter,
  IBM Plex Mono (shown as COLUMN MONO: its licence reserves the name), JetBrains Mono, B612 Mono *(default)*. Liberation Sans is already in the app.
- Stored as ready-made letters, as `font_ui.h` is, so nothing draws from a font file while running. Sizes 12 and 18, and
  24, 27 and 36 for X1.5 and X2, because stretching looks rough.
- Notes and hex always sit in fixed cells, so a proportional font never shifts a column.
- `0`/`O`/`D`, `8`/`B`, `1`/`I`, `5`/`S`, `6`/`G` can be told apart at the smallest size. COMPACT GRID's `B` is fixed for this.

## Background pattern

- NONE (every theme's start), DOTS, GRID, DIAGONAL, WAVES, CONTOUR, WEAVE, STARS, RINGS. Saved with the theme's settings.
- Only on the bare ground, never under a panel, cell, button, window or POCKET's screen. The ground colour moved 7.5%
  towards the text (9.5% on light palettes) *(default)*. It never moves, and is drawn once and kept.

## Everything the theme draws

Taken from the code (`screen.h`, `layout.cpp`, `studio_view.cpp`, `modules/`), 2026-12-24. **New** = has its new
drawing in LINE on a branch; **old** = still to do. A new screen or pop-up is added here in the branch that adds it.

| Group | New in LINE | Still old |
|---|---|---|
| Tracker screens | SONG, CHAIN, PHRASE, INSTRUMENT (every type), TABLE, MIXER, GROOVE, SCALE, CHORD, MODS, INST POOL, EFFECTS (master, reverb, delay), EQ editor, PERFORM, VISUALIZER | - |
| Strip and frame | sidebar, page map, status messages, key bar, selection and clipboard marks, the top strip's views | - |
| Settings and files | THEME, COLOURS, SETTINGS, PROJECT, file lists, MIDI, MIDI MAP, audio drivers, EXTRA SYNTHS, TRASH | - |
| Studio | synth page simple and advanced, sound browser (with the FM library), FX, MASTER, PUNCH, RECORD, DRUMLAB (and its step detail), SOURCES (files, timeline, history, collections), HARMONY, granular, SHOW, Studio settings, send editor, preset lists, sections, model and engine lists, Studio help | - |
| Sampler | slice, edit, fx, file, stretch editor, long sample (range), live resample mark | - |
| Dialogs | confirm, keyboard, render, loading strip, help panel, effect helper, instrument picker, map picker, the full help | - |
| Playing and watching | the idle demo, first-beat guide, start-up picture | - |
| Pictures | filter, envelope, wave, drive and LFO shapes on the synth page, XY pad, FM routing, the frog, granular grains, the Studio's meters | - |
| Around the screen | the on-screen buttons and frame on phones | - |

- **The bottom line** of a tracker screen holds the message of the moment, else a held chord's notes, else the screen's keys
  as words (`R+RIGHT CHAIN`), as many as fit; the marks and the clipboard stand at its right end *(default)*.
- **Synth pictures keep their subject** (the frog stays a frog) and take the theme's line, font and palette *(default)*.
- **On-screen phone buttons** take the theme's colours; their shapes and places stay *(default)*.
  They are flat, on the theme's ground; SKIN (NORM, DARK, TRNS) works only in the CLASSIC look *(default)*.
- **Start-up and idle** share one picture: eight lanes of blocks in the track colours. The idle words move to
  another place every 12 seconds *(default)*.
- **Not the theme's own:** the CLASSIC look keeps its scene picker and its Studio colour settings; they are not
  reachable in a new theme.
- **The Synth Lab** is a separate program for making synths and is not covered *(default)*.

## The theme picker

- SETTINGS > THEME opens one full screen: six pictures, 3 x 2, each the theme's real SONG screen in small.
- The D-pad moves over them and the app takes the look at once, so the screen is the preview.
- Rows below, LEFT/RIGHT: PALETTE, FONT, SIZE, SIDEBAR (LEFT / RIGHT), BACKGROUND, REVERSE COLOURS (POCKET only), COLOURS (the
  one-by-one list with RANDOM, SAVE and LOAD).
- A keeps it, B goes back to everything as it was when the picker opened *(default)*.
- UP from the pictures goes to the last row, DOWN to the first *(default)*.
- A last row, EARLIER THEMES, opens the look and the editor from before, until step 4 *(default)*. The picker opens on it
  when an earlier look is in use.
- Choosing a palette drops the font and the colours changed in this theme *(default)*. There are 35 palettes, not the
  picture's 58.
- `.ptt` files keep the 13 colours beside the earlier ones; an earlier file's colours go to the nearest of the 13 *(default)*.
- REVERSE COLOURS comes with POCKET's own drawing: a row that changes nothing is not shown *(default)*.
- The sampler keeps its rows of up to six cells, where the picture has four across, so no function moves *(default)*.
- The sound browser keeps its one row of kinds (MODEL, FAV, RECENT, ALL, then the types), drawn as the picture's left column;
  the picture's second row (Factory, Yours, Stars) is not there: only factory sounds are listed *(default)*.

## Synth icons (asked 2026-12-25)

The synth picker shows the icon of the synth under the cursor. The drawings are the showroom's own (165, one per model
and engine), as vectors.

- **Where:** a panel on the right of the synth list and of the engine list: icon in a frame, then name, what it is
  (wrapped), presets or number of engines, CPU note. The list keeps the rest of the width. DESKTOP shows the panel as a
  second window named Icon. The panel never covers the list, and no name is cut in either.
- **Families** *(default)*: a multi-engine synth (PLAITS, BRAIDS, RINGS...) shows one family icon in the synth list, its
  home engine's. Inside its engine list every engine shows its own icon and its own one-line description.
- **Colours:** never the drawing's own. Each of its colours takes the nearest track colour of the palette by hue, pushed
  toward the text colour until it stands out from the panel (contrast 3 or more); the near-black lines take the panel's
  ground. POCKET draws in one ink and a lighter ink. Changing the theme or palette recolours it at once.
- **Size:** drawn from the curves at the size needed (X1, X1.5, X2), smooth edges, never a scaled bitmap. The filled shape
  is kept until the synth, size or palette changes, so moving the cursor stays instant on the handhelds.
- **Data:** a tool turns the SVGs into one compact table in the repo (points on a 256 grid, about 0.75 MB); the app reads
  no SVG. The table is keyed by model number, so a synth moved to the Lab's extras and back keeps its icon.
- **A synth with no drawing** gets a new one in the same style. Until then the panel shows the name and text, no empty frame.
- **Help:** one line in the synth list's SELECT help and in the manual's synth section.
- **Test:** every model in the lists has an icon that fills without gaps at the three sizes; nothing overlaps or is cut in
  any theme written so far.

## How it is built *(default)*

- **Shared parts:** screen frame, sidebar, title, row, cell, cursor, value bar, control, picture box, meter, section, tabs,
  scroll tab, dialog, key hints. A screen says what it shows; the theme says how it looks. A new screen then fits all six.
- **One source file per theme,** so themes can be built side by side.
- Where a part is not enough (MIXER, INSTRUMENT, Studio), the theme has its own layout for that screen.
- **What goes:** surface materials, scene families, grid styles, today's scene picker and SHOW motion's scene animations.
- **Files:** no song-format change. `settings.json` gains theme, size, and per theme palette, font, colours, pattern and
  side. A missing or unknown value gives the default.
- **Platforms:** all. No theme may cost more per frame than today's heaviest scene; patterns and TRANSIT's lines are
  redrawn only when they change.

- **Studio in LINE, as built:** every section is drawn by `studio_pages_dx.*` and the `screens_dx_*` files beside it.
  The Studio settings' COLORS, SURFACE and TYPEFACE act on the CLASSIC look only, and the scene picker opens only
  there *(default)*. MASTER shows the true order: HP, SAT, COMP, WIDTH, OUT, PEAK, then the MIXER's EQ, OTT, LIMIT. A
  synth without its own subject (the frog has one) shows its curves, no animated scene *(default)*. No MODS / RACK, COST or CPU: the app has no such figures yet. XY PAD is a tab beside FILTER and AMP.
  Operators, routing lines and engines come from each synth's own part list; a synth without one shows its groups.

## Order

1. Shared parts and LINE on every screen, sidebar side, palettes, picker, scrolling. Fonts at the same time, apart.
2. TILES, FIELD, POCKET, DESKTOP, TRANSIT, every screen each, pictures checked.
3. SIZE. 4. The old themes, materials and picker go. 5. Help, manual, hand test.

## Tests

**Nothing old left:** every row of "Everything the theme draws", in every theme, is drawn twice with two palettes that share no
colour. A pixel that is the same in both was not coloured by the theme: the check fails and names the screen. The same
run fails when a screen reaches the old drawing code (old fonts, boxes, scenes). After step 4 that code is gone, so
nothing can fall back to it.

`ptui-style-check`: every screen x 6 themes x both sidebar sides x square and wide x three sizes. Each text inside its box and
4 px (times the size) from the next; shapes inside their place; scroll tabs clear of values; contrast; a track's colour the
same everywhere; track colours clearly different. A check of the Studio's buttons: R + LEFT/RIGHT, B + LEFT/RIGHT, B alone and
the D-pad way reach every tab and part, and the cursor keeps its setting.

## Help

SELECT help for the picker's rows, SIZE, the scroll tabs and ADVANCED's buttons. The manual's Appearance chapter is
rewritten; its button tables (context navigation, Studio) gain ADVANCED's buttons.

## Out of scope

User-made themes (palettes can be user-made); touch-only layouts; more than six themes; sizes above X2.

## Turned down

KEYS (too much like TILES), HORIZON, the table of all operators at once (`screens21-1`, `-3`, `-4`), turning whole pages on
SONG and PHRASE, a melody area on PHRASE, scaling only the text. The code that drew the pictures is in `themes/sketch/`
(never shipped).
