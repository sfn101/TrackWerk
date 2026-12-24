# One look: the interface redesign

**2026-12-24: [themes.md](themes.md) wins over this spec** on colours, boxes, frame, themes, materials and the theme picker.

Written 2026-12-20 from the user's request ("the app looks like a Frankenstein stitched together"). New roadmap
item. Decisions made here by the spec writer, open to the user's review; the questions that need the user are in
the roadmap report. Inspired by the M8: one font family, flat colour, few sizes, everything on a grid, motion only
where it tells you something.

## Goal

Every screen looks like part of one instrument: same grid, same type sizes, same colour roles, same boxes, same
header, same hint line, same motion. Easy to read at a glance on a 3.5" handheld, easy to find your way. Nothing
about what a screen does changes here: no song-format change, no control moves except where this spec says so.

## What the audit found

Read from the code (`ui/layout.*`, `ui/modules/`, `ui/studio_view.cpp`, `ui/theme.h`, `ui/canvas.h`, `shell/app.cpp`)
and from the screen captures in `docs/site/assets/screens/` (taken from 1.3.0, still current in layout).

**Two apps in one.** The tracker screens (SONG … TABLE, MIXER, SETTINGS) use the grid font at ×3, all capitals,
21-px rows, a title bar, the scope strip on top and the navigation rail beside. The Studio (all 8 tabs), Drumlab,
Sources and the sound browser use a second system: the thin label font in mixed case ("Cutoff", "Hold L: Audition"),
cards with corner ticks and bevels, a big "TrackWerk / Kid Bunka" logo block (upstream's author name, on our app),
no scope strip and no rail.

| Part | Tracker screens | Studio and its tools | Problem |
|---|---|---|---|
| Header | screen name in ×3 grid font, context after it (`PHRASE 01 C01/0 S02 T1`) | logo block + tabs; the tabs sit in one row on SYNTH, in a 2×4 block top-left on MASTER and PUNCH, top-right on DRUMLAB and SOURCES | the header jumps on every tab |
| Type | grid font ×3, capitals | label font 12-14 px, mixed case, plus big 20 px numbers (`35 %`) | 6+ sizes on screen; case changes between screens |
| Hints | the key bar, one row, quiet (`ui/key_bar.cpp`) | two hint rows, each tab its own wording (`A + arrows: Edit`, `L+R+Start: REC/STOP`, `D-pad: Rows / columns`) | different words for the same keys |
| Boxes | none: rows on the ground, a section bar (`STUDIO >`, `RECORD >` slabs on INSTRUMENT) | rounded or ticked cards, two border weights, inset panels | three box styles, often nested |
| Values | text values (`FF`, `C-4`) | bars of 16 segments, big %, small graphs | the same kind of value drawn three ways |
| Colour | theme roles | theme roles plus its own accents (MASTER's orange curve, PUNCH's green graphs) | accents that ignore the theme |
| Layout | 21-px rows, columns at 17-px glyph pitch | free pixel positions | nothing lines up across screens |

**Mixed inside one screen too:** MIXER draws big ×3 `FF` faders with small label-font `+0.0 dB` under them and a
Studio-style card (`OUTPUT MAX`, `LIMITER IN MAX`); INSTRUMENT puts tiny grey notes (`Synth / FX / Master`,
`Mic / USB audio / iPhone`, `R+Select`) inside its section bars and lays its two columns out of step; SETTINGS
groups rows with blank lines and cuts values (`HARDWARE / BUNK...`).

**Motion, too many dialects** (every animation that exists today, with what happens to it):

| What | Where | Today | Decision |
|---|---|---|---|
| Cursor glide | `layout.cpp` `apply_glide` | 110 ms ease-out | **Keep**, unified to 120 ms |
| Edit flash | `apply_glide` | 150 ms | **Keep** (it confirms an edit) |
| Tab / screen-map highlight glide | `apply_selector_glide` | 140 ms | **Keep**, 120 ms |
| Value tween (knobs, faders, level blocks) | `Canvas::tween` | 120 ms | **Keep** |
| Smooth list scroll | `Canvas::mark_scroll`, `frame_motion` | slide | **Keep**, 120 ms |
| Page change | `Canvas::transition`: BLINDS, DISSOLVE, WIPE ×4, IRIS, PUSH ×4, picked by the scene family | 6 frames | **Unify:** one PUSH in the direction of the R+D-pad move, 120 ms, every theme; the others are removed |
| Afterglow trail | `Canvas::afterglow` | phosphor trail after jumps | **Remove** (smears text, costs a full-frame pass) |
| Status line entrance | `draw_status_line` | slide + fade 220 ms; errors shake | **Keep**, 120 ms; the shake stays for errors only |
| Track rail trigger LEDs | `draw_track_rail` | 220 ms pulse | **Keep**, 150 ms like the edit flash |
| Nav banner | rail | 650 ms + 250 ms fade | **Keep**, fade 250 ms |
| Visualizer name | VI | fades over 250 ms | **Keep** |
| Mixer peak fall, spectrum fall | MIXER, scope | data | **Keep** (it is information) |
| Playhead marker pulse (banks spec) | SONG | 1.2 s pulse | **Keep**, it is the one "alive" pulse |
| Scene animations: raster bars, sine scroller, vector cube | `scene_animation.h` | while playing, in their families | **Keep, only in Motion SHOW** |
| Splash intro | `extreme_splash.h` | demoscene intro | **Keep, only in Motion SHOW**; CALM shows the mark for 0.6 s |
| Attract demo | `demo_fx.h` | after 3 min idle | **Keep, only in Motion SHOW** |
| Show view (SELECT+START) | `demo_fx.h` | a feature | **Keep** (asked for, it's a mode, not decoration) |
| Chrome scanner and registration marks | `brand_graphics.h` `registration` | decorative | **Remove** |
| PUNCH pad vector movement | `brand::punch_motion` | decorative | **Remove**; the pad's picture shows its effect, still |
| XY pad breathing ring | `synth_visuals.h` | decorative | **Remove**; the dot's glide stays |
| Studio card bevels and corner ticks | `studio_view.cpp` | static flourish | **Remove** (flat) |
| Surface materials behind rows (18, `surface_style_name`) | themes | textures | **Keep as a theme choice**, but only on the ground: never inside a panel, a row band or a cursor |

## The design system

### Grid

- **Unit: 21 px tall rows** (`ROW_HEIGHT`), **17 px columns** (one ×3 glyph, 15 px + 2 px spacing). Every screen,
  Studio included, places text on this grid. The 4:3 editor area (499 × 392 beside the rail) holds 29 columns ×
  18 rows; wide mode adds 12 columns on the right.
- **Margins:** 10 px outside (`SIDE_SPACER`), 6 px between blocks (`SCREEN_SPACER`). No other gaps.
- **Two column layouts only:** *list* (label column 0, value column 9, as SETTINGS and PROJECT) and *table*
  (tracker columns, as PHRASE). A form with two columns of label/value pairs puts the second pair at column 15.
- **Pictures** (scope, waveform, envelope, filter, meters) are sized in whole rows and columns too.

### Type

Three sizes, all capitals, in the theme's typeface (`theme_font`, the 17 typeface choices stay):

| Role | Font | Use |
|---|---|---|
| **VALUE** | grid font ×3 | every value, every cell, screen titles, buttons |
| **LABEL** | grid font ×2 | row labels in dense forms, column heads (STEP NOTE VOL), tab names |
| **SMALL** | label font 10 px, capitals | units (`DB`, `MS`), the key bar, picture axes, the status line |

No mixed case anywhere (Studio's "Cutoff" becomes `CUTOFF`). No big display numbers: a knob's value is VALUE size.
Numbers keep their units in SMALL right after them (`-6.0` `DB`).

### Colour roles

Mapped onto today's theme fields, so every built-in and user `.ptt` theme works unchanged and the four
warm-console themes (`warm-console-themes.md`) fit as they are. No new `.ptt` key: Studio ADVANCED's six part colours are derived from these too
(`studio-redesign.md`).

| Role | Theme field | Used for |
|---|---|---|
| GROUND | `background` | the screen |
| BAND | `rowEvery4th` | every-4th row band, panel fill (dark: as is; light themes: `light_ground` mixing as today) |
| ACCENT | `rowCursor` | the cursor bar (GROUND ink on it), "you are here", a picture's live dot |
| ACCENT 2 | `rowSelection` | the mark / selection, waiting cues, locked things |
| TITLE | `textTitle` | screen title, section names |
| LABEL | `textParam` | labels, hints |
| VALUE | `textValue` | values |
| DIM | `textEmpty` | empty cells, off values, rules (1 px lines) |
| PLAY | `textPlayhead` | the playhead, things sounding now |
| SIGNAL | `vizWave` | every live picture: scope, waveforms, envelopes, filter curves, meters' low segment |
| METER | `meterLow/Mid/High` | level meters only |

**One accent per screen:** pictures use SIGNAL, never their own colours (MASTER's orange, PUNCH's green go).
Red means clipping or a destructive action, nothing else.

### Components

Each drawn by one function in a new `ui/style.h` (calls into `Canvas`), used by every screen:

1. **Title bar:** row 0 of the editor area. Screen name in TITLE (VALUE size), context in LABEL after it, BAND
   fill, 1 px DIM rule under it. The Studio, the sample editor, the browser and every dialog use the same bar.
2. **Row:** label + value on the grid; the cursor is a full-height ACCENT bar behind the value only (as PHRASE).
3. **Section rule:** a section name in TITLE (LABEL size) followed by a 1 px DIM line to the right edge. Replaces
   INSTRUMENT's `STUDIO >` slabs and Studio's cards. Sections never nest.
4. **Action:** a word that does something on A (`LOAD`, `APPLY`, `SAVE`) shows a `>` after it in DIM. No button boxes.
5. **Knob:** VALUE number + a one-row bar of 12 segments under it (SIGNAL lit, DIM unlit); 3 knobs per row,
   each 9 columns wide. The Studio's 16-segment bars and big `%` go.
6. **Tabs:** one row of LABEL-size names; the current one VALUE colour with a 2 px ACCENT underline (the selector
   glide). Always row 1 of a tabbed screen, under the title bar, in the same place on every tab.
7. **Picture box:** a whole-row rectangle with a 1 px DIM frame, SIGNAL drawing, axes in SMALL. Used by the scope,
   EQ, waveforms, synth visuals, top-strip views.
8. **Meter:** vertical or horizontal segments in METER colours, peak hold in VALUE.
9. **Dialog:** a centred box, BAND fill, 1 px ACCENT frame, title bar, the question in VALUE, the answers as
   actions (`A: YES  B: NO`) in the key bar style. Every confirm, render, picker and keyboard overlay uses it.
10. **Key bar:** the existing one (`help-and-lessons.md` B2), one row at the bottom. It replaces the Studio's two
    hint rows; the same words for the same keys everywhere (a word list in `key_bar.cpp`: `EDIT`, `PAGE`, `TAB`,
    `PLAY`, `LISTEN`, `BACK`, `HELP`).
11. **Status line:** above the key bar, SMALL, its entrance animation.

### Motion

- **FAST 120 ms ease-out** for anything that moves to a new place (cursor, selector, tween, scroll, page push).
- **FLASH 150 ms** for "it happened" (edit, trigger LED).
- **FADE 250 ms** for things leaving (banner, visualizer name).
- **PULSE 1.2 s** for the one thing that is alive (the playhead marker).
- Nothing else moves unless it shows data (meters, scope, visuals).
- **SETTINGS > MOTION: OFF / CALM / SHOW**, default CALM. OFF: nothing moves but data. CALM: the four timings
  above. SHOW: CALM plus the scene animations, the splash and the attract demo (today's Motion ON). The existing
  `sceneMotion` setting maps OFF → OFF, and **ON → CALM** like everyone else (decided 2026-12-21: CALM is the default for
  everyone, including people who had Motion ON; no migration to SHOW). A user who wants the scene animations, the
  splash and the idle demo again picks SHOW once.
- *(default)* The push plays for a move along the screen map only; dialogs, overlays and jumps appear at once.
- *(default)* OFF shows no splash at all, and Studio > Appearance keeps its own MOTION row for the same setting.

## Choices made while building steps 1 to 3 *(default)*

- Row 1 starts 24 px under the top of the title band; the status line is the 17 px under row 17.
- A name the user typed (song, instrument, file) keeps its small letters; the interface's own words are capitals.
- INSTRUMENT has no SOURCE rule: its title is right above those rows. EXTERNAL's own rows get a CONTROL rule.
- MODS shows each picture beside rows 4 to 6 in 4:3 too: it fits, and under the rows it did not.
- PROJECT's value column is 10, SETTINGS' is 11: TRANSPOSE has 9 letters, VISUALIZER 10.
- SAVE COPY LOAD NEW on PROJECT carry no `>`: four of them are 2 px too wide for the row. EXIT carries none either.
- SETTINGS scrolls by whole rows. A long value walks on the cursor row; with MOTION OFF it is cut with `…`.

### The frame

- **Decided 2026-12-21: the Studio sits inside the frame** (499 px on 4:3), approved by the user after the picture
  comparison; paged ADVANCED as in `studio-redesign.md`.
- **Every screen keeps the frame:** scope strip on top, navigation rail beside, key bar at the bottom. This now
  includes the **Studio** (its tabs live in the editor area like any screen), Drumlab and Sources: the user's rule
  is that the nav side panel is always shown. Exceptions stay the two full-screen tools of `wide-mode.md`: the
  file browser and the sample editor, which still get the title bar and the key bar.
- **Branding:** the TrackWerk DX mark lives in the rail only (`brand::mark`). The Studio's "TrackWerk / Kid Bunka"
  logo block is removed; upstream's author credit stays in CREDITS and the README.
- **Scene families** (`scene_layout.h`: rail left, scope at the bottom) keep working: components are drawn relative
  to the editor area, which those layouts move.
- **Wide mode:** the spare columns on the right are the place for the PHRASE side view, the Studio's ADVANCED page
  (`studio-redesign.md`), the 16-track pages and the peeks, as `wide-mode.md` planned.
- **Top strip** (`top-strip-views.md`): each view is a picture box in the strip, SIGNAL on GROUND, the same frame.

## Screen by screen

| Screen | Change |
|---|---|
| SONG, CHAIN, PHRASE | Title bar component (no visual change beyond the 1 px rule); column heads in LABEL size; the PHRASE STEP column's cursor follows the row component |
| INSTRUMENT | Sections become section rules (SOURCE, SHAPE, SEND, SAMPLE); the tiny grey notes go (they move to help); two columns on the grid at 0/9 and 15/24 |
| TABLE, GROOVE, SCALE, INST POOL | Title bar; column heads LABEL; no other change |
| MODS | Each MOD a section rule; its picture (envelope / LFO) in a picture box on the right in wide mode, under it in 4:3 |
| MIXER | Fader values VALUE, dB in SMALL; the `OUTPUT MAX` card becomes a section rule with rows (L, R, LIMITER, HEADROOM); MIX / EQ / OTT / LIM as rows on the grid |
| EFFECTS, EQ | Title bar; the EQ panel a picture box in SIGNAL (its own `eq*` colours stay as theme keys, set by `derive_borrowed_colors` as today) |
| PROJECT | List layout; the CLEAN buttons as actions |
| PERFORM | Tiles become knobs and picture boxes on the grid |
| SETTINGS | Section rules instead of blank lines: SCREEN, SOUND, EDITING, LOOK, FILES, HELP; values never cut (long values scroll on the cursor row) |
| MIDI, MIDI MAP | List layout |
| VISUALIZER | Unchanged (it is the picture) |
| File browser | Title bar + key bar; marked files ACCENT 2 |
| Sample editor | As `sample-editor-pages.md`, with these components (its page tabs become the tab component) |
| Dialogs, render box, audio drivers, pickers, QWERTY keyboard | The dialog component |
| Help overlay and panel, FX helper | Dialog component; button icons as today |
| Theme editor, scene picker | List layout; previews in picture boxes |
| First Beat card | Dialog component, docked as today |
| Studio, all tabs | `studio-redesign.md` (SYNTH) and `studio-tabs-audit.md` (the others) |
| CHORD (branch `chord-editor`) | Title bar, tabs and knob components when it merges; its keyboard in a picture box |

## Controls

No new button combos. One new SETTINGS row: `MOTION OFF / CALM / SHOW` in the LOOK section. The Studio keeps its
own keys (`studio-tabs-audit.md` lists the few that change).

## File format and platforms

- No song or `.ptt` change. `settings.json` gains `motion` (0/1/2), read from `sceneMotion` once.
- All shared UI code (`native/ui/`): every platform gets the same look. Handhelds draw less than today (no
  afterglow pass, no bevels), so it is cheaper, not dearer.
- 4:3 pixel hashes **will change** (this is a redesign): each step updates its goldens on purpose and says so in
  its commit. The rule from `wide-mode.md` that 4:3 must not change by one pixel is lifted only for the screens
  this item touches, step by step.

## Steps (each built, checked on Windows, CI green, then the next)

1. `ui/style.h` with the components and roles; the MOTION setting and the unified timings; remove afterglow,
   scanner, punch motion, the XY ring and the non-PUSH transitions.
2. Title bar, key bar and dialog component on every tracker screen and overlay.
3. INSTRUMENT, MIXER, SETTINGS, MODS, PROJECT, PERFORM to the grid and section rules.
4. The Studio into the frame, with `studio-redesign.md` and `studio-tabs-audit.md`.
5. File browser, sample editor, theme editor, scene picker.

## Tests

- A check draws every screen in every built-in theme at 640 × 480 and 854 × 480 and requires: text only on grid
  positions (a list of allowed x/y per layout), no text outside its box, nothing under the key bar, only the three
  type sizes, contrast of VALUE and LABEL on GROUND and on BAND above a minimum (WCAG 3:1 for LABEL, 4.5:1 for VALUE).
- Motion OFF draws the same frame at any clock (headless screenshots stay deterministic).
- The four warm-console themes and three random themes pass the same checks.

## Owns / doesn't own

- Owns: the components, roles, type, grid, motion and the frame for every screen.
- `studio-redesign.md` owns what the Studio SYNTH tab shows; `studio-tabs-audit.md` the other tabs' content.
- `top-strip-views.md` owns what each strip view shows; this spec only its frame.
- `warm-console-themes.md` owns those four palettes.
- `help-and-lessons.md` B2 owns the key bar; this spec only unifies its words and puts it on the Studio.

## Help

- SETTINGS > MOTION: SELECT help entry in `help_text.h`.
- Every help line that names "the logo", "cards", or the Studio's hint rows is corrected; the Studio help
  (`studio_help.cpp`) moves to the key bar's words.
- Manual: a short "How screens are laid out" section (title, tabs, sections, key bar, status line) and the
  MOTION row; the Studio and Appearance sections are updated with each step.

## Out of scope

- New themes, fonts or scene families; removing any existing theme, typeface or material.
- Touch-specific layouts beyond today's overlay buttons.
- Moving screens on the screen map (the banks and chord specs do that).
- A layout that adapts to any window shape.
