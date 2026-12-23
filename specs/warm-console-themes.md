# Warm console themes

Status: built 2026-12-23; design agreed in conversation 2026-11-25.

Choices made while building: material Flat for the three dark themes and Paper Fiber for CORAL DAY *(default)*; the dark themes' meters climb from cream through apricot to coral *(default)*; no paired font, each keeps the user's own *(default)*. The theme editor marks CORAL DAY's cursor and selection colours as close to each other; they are the agreed colours, so they stay.

## Goal

Four extra built-in themes with a calm, warm "analog console" look: a neutral graphite ground, warm cream text instead of white, and a saturated coral accent with an apricot second accent. They join the existing 54 themes as ordinary choices in SETTINGS > THEME, with no change to any other theme, screen or song.

The look is inspired by the handheld groovebox OZMA (orumet.com). Colours and a general mood can be shared; its name, logo, icons, fonts and wording are not ours to copy. Our themes get our own names and nothing in them refers to OZMA.

## The inspiration, measured

Sampled 2026-11-25 from OZMA's real screenshots on orumet.com:

| Role | Colour | Where OZMA uses it |
|---|---|---|
| Ground | `#181818` | Neutral graphite, slightly warm |
| Panel | `#242420` | Tiles and row bands |
| Main text | `#E4E0CC` | Warm cream, not white |
| Labels | `#9C9C98` | Warm grey |
| Dim / empty | `#5C5C58` | Placeholders |
| Accent | `#F86848` | Coral: cursor, playhead, current value |
| Second accent | `#F0B078` | Apricot: waiting cues, locks, picked steps |

What else makes the look, beyond colour: a flat, calm ground; rounded outlined tiles; a clean condensed font; a fixed bottom bar of button hints. Rounded tiles and the key bar are layout, not colour, so they are out of scope here (the key bar is its own roadmap item and helps every theme).

None of today's 54 themes has this mix. The nearest (EMBER, COPPER, PAPER INK) are tinted or peach, and every dark `theme_palette` theme borrows STUDIO's cool, bluish text (`#EDF2FF`, `#A8B6CC`, `#75859E`), which would spoil the warm look.

## The four themes

| Theme | Ground | Panel | Cursor | Titles | Selection | Idea |
|---|---|---|---|---|---|---|
| **CORAL CONSOLE** | `#181818` | `#242420` | coral `#F86848` | cream `#E4E0CC` | apricot `#F0B078` | Closest to the inspiration |
| **CREAM KEYS** | `#181818` | `#242420` | cream `#E4E0CC` | coral `#F86848` | apricot `#F0B078` | Cream cursor bar with dark text |
| **CORAL OLED** | `#000000` | `#1A1A18` | coral `#F86848` | cream `#E4E0CC` | apricot `#F0B078` | True black for OLED handhelds and phones |
| **CORAL DAY** | `#EDE8D8` | `#DDD6C2` | deep coral `#C8432A` | ink `#1C1C18` | `#9A5A1E` | Light version for daylight |

Text on the three dark themes: values cream `#E4E0CC`, labels warm grey `#9C9C98`, empty `#5C5C58`, playhead coral. CORAL DAY takes its text from its ink, as the other light themes do (`theme_light`).

## Steps

1. **Warm text for dark palettes.** A variant of `theme_palette` in `native/ui/theme.h` that takes the three text colours (value, label, empty) instead of STUDIO's. A few lines; `theme_palette` itself stays as it is, so no existing theme changes.
2. **The four themes.** Appended to the end of `theme_builtins()` (the list is append-only: names are what `settings.json` stores). Add their materials to the `styles` array and raise its `static_assert` from 54 to 58.
3. **Material.** "Flat" (7) for the three dark themes, "Paper Fiber" (3) or "Flat" for CORAL DAY. Pick on screen.
4. **Font.** Leave each theme on the user's own font (`fontOverride = -1`) unless one of STUDIO SANS, LCD CLEAN, RAIL MONO or WIDE SCREEN clearly matches the look on screen; then pair it as the clean-typeface palettes do.
5. **Check every screen.** PHRASE, CHAIN, SONG, INSTRUMENT, MIXER, EQ, the sample editor, Studio pages, dialogs, wide mode, every visualizer style and the theme editor: readable contrast for cursor text (ground colour on the cursor), selection, meters and the EQ panel. Fix colours, not drawing code.
6. **Theme file round trip.** SAVE then LOAD each theme as `.ptt` in the theme editor and get the same colours back.
7. **Help.** Add the four names to the built-in themes table in `source/docs/manual-en.md` (§21) and to any help text that lists themes.
8. **Test on Windows, then CI.** A theme check in `tests/studio` if the existing theme checks list the built-ins by count.

## Platform and file effects

- Colours only, drawn by the shared UI: every platform gets them, nothing per platform.
- No song-format change.

## Out of scope

- Rounded tiles, new layout or drawing code.
- The always-on key bar (its own roadmap item).
- New fonts or icons, and anything copied from OZMA's artwork.
- A new scene family in `scene_presets.h`.
