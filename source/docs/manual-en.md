# TrackWerk 1.3 Reference Manual

**Manual revision:** TrackWerk 1.3, this fork's complete reference  
**Covers:** every screen, the Studio, and what this fork adds (see [What this fork adds](#appendix-what-this-fork-adds)).

---

## Table of Contents

1. [Introduction](#1-introduction)
2. [Installation](#2-installation)
3. [Interface Overview](#3-interface-overview)
4. [Navigation](#4-navigation)
5. [Controls Reference](#5-controls-reference)
6. [Song Structure](#6-song-structure)
7. [SONG Screen](#7-song-screen)
8. [CHAIN Screen](#8-chain-screen)
9. [PHRASE Screen](#9-phrase-screen)
10. [INSTRUMENT Screen](#10-instrument-screen)
11. [SAMPLE EDITOR Screen](#11-sample-editor-screen)
12. [TABLE Screen](#12-table-screen)
13. [GROOVE Screen](#13-groove-screen)
14. [SCALE Screen](#14-scale-screen)
14a. [CHORD Screen](#14a-chord-screen)
15. [MODULATION Screen](#15-modulation-screen)
16. [MIXER Screen](#16-mixer-screen)
17. [EFFECTS Screen](#17-effects-screen)
18. [EQ EDITOR](#18-eq-editor)
19. [PROJECT Screen](#19-project-screen)
20. [SETTINGS Screen](#20-settings-screen)
21. [THEME EDITOR](#21-theme-editor)
22. [MIDI Screen](#22-midi-screen)
23. [Effects Reference](#23-effects-reference)
24. [Modulation Reference](#24-modulation-reference)
25. [File Management](#25-file-management)
26. [Workflow Tips](#26-workflow-tips)
27. [Configuration File (config.json)](#27-configuration-file-configjson)
28. [Appendix: Controls Cheat Sheet](#appendix-controls-cheat-sheet)
29. [Appendix: Studio](#appendix-studio)
30. [Appendix: What this fork adds](#appendix-what-this-fork-adds)

---

## 1. Introduction

PocketTracker is a sample-based music tracker for Android handhelds and budget Android devices. It is inspired by M8, LSDJ, and Little GP Tracker (LGPT/Picotracker), and designed to run natively at **640×480** — the resolution of devices like the Miyoo Flip.

**New to trackers?** A tracker is a music sequencer where notes are arranged in a grid, with time flowing downward. Each row is a step, each column carries a parameter (note, instrument, volume, effect). Songs are built by chaining together short patterns called **phrases**, grouped into **chains**, arranged in a **song**. Think of it as building music from small, reusable blocks.

TrackWerk DX stores everything in a single project file (`.twx`). Sounds come from standard `.wav` files or **SoundFont (SF2 / SF3)** files that you load yourself — there are no bundled samples.

### Minimum requirements

- **Android** 8.0 (API 26) or later
- **RAM:** 512 MB
- **Screen:** 640×480 or larger
- **Controls:** Physical buttons or touchscreen

---

## 2. Installation

Downloads are on the [releases page](https://github.com/sfn101/TrackWerk/releases). **latest-build** is made automatically from the newest code and is not hand-tested; releases tagged `v…` were. Take the file for your device:

| Device | File ending in | Install |
|---|---|---|
| Windows | `windows-x64.zip` | Unzip, run `TrackWerk.exe`. |
| Android | `android.apk` | See below. |
| Linux PC | `linux-x64.tar.gz` / `linux-amd64.deb` | Run `./TrackWerk`, or install the `.deb` (Debian 13). |
| Linux ARM64 | `linux-arm64.deb` | Install the `.deb` (Debian 13). |
| PortMaster handhelds, RGB20S | `portmaster.zip` | Into PortMaster's `autoinstall` folder. |
| TrimUI Brick, Anbernic H700, R36S | `brick.zip`, `h700.zip`, `r36s.zip` | Unzip into the ports folder. |
| R36 Ultra | `r36ultra.zip` | Install the `.deb` inside, copy `TrackWerk.sh` to the ports folder. |
| Miyoo Mini, Mini Plus (Onion) | `miyoo-mini.zip`, `miyoo-plus.zip` | Unzip onto the root of the SD card. |

### Android

1. Download the latest `.apk` from the project releases page.
2. On your Android device, enable **Install from unknown sources** in Settings → Security.
3. Open the downloaded `.apk` and tap **Install**.
4. Launch the app and choose a folder for it to work in — see below. TrackWerk asks for no storage permission; it asks to show notifications (Android 13 and later) and for the microphone only when you record.

**Updating.** Install the new `.apk` over the existing TrackWerk app, without uninstalling: uninstalling can remove the app's own data. An automatic build whose release page says it is signed with a one-off key is the exception: Android refuses it as an update, so copy your songs somewhere safe, uninstall, then install.

### Choosing your folder

PocketTracker holds no storage permission, so it can only see folders you hand it. The first time you open a file browser — **PROJECT → LOAD**, or **LOAD** on the INSTRUMENT screen — it opens on a list with a single row:

```
> ADD FOLDER...
```

Press **A** on it. Android's own folder picker opens; pick a folder and confirm. That folder becomes PocketTracker's home, and the app creates its folders inside it the moment it needs them:

```
Projects/  Samples/  Renders/  Soundfonts/  Themes/  Presets/
```

`Presets/` holds what you save from inside a project: `Instruments/`, `Scales/`, `Grooves/`, `Reverbs/` and `Delays/`. Presets from a friend or a download can simply be dropped into `Presets/Inbox/` (over USB, with the app closed): at the next start each readable `.pti`, `.ptiz`, `.ptr`, `.ptd`, `.pts` or `.ptg` is moved to the matching folder; an existing preset of the same name is never overwritten (the new one becomes `Name_2`), and a file the app cannot read stays in the Inbox.

Anything already in the folder is left exactly as it is — so if you have used PocketTracker before, pick your existing `Documents/PocketTracker` and every project, sample and theme is where it was.

> [!TIP]
> You can add more folders at any time. Climb to the top of the browser — **R+LEFT**, or **A** on the `..` row, repeated until it stops — and you will see every folder you have granted, with `ADD FOLDER...` at the end — that is how you reach a sample library, an SD card or a video in DCIM that lives outside your home folder. Adding a folder never moves your projects: the home folder only changes when you change it yourself.

Android will not let any app be granted a whole volume (`Internal storage`) or the `Download` folder itself. Pick a real folder — `Documents/PocketTracker` is a tidy choice.

### Changing your home folder, and dropping one

That top-level list of granted folders is a screen with two gestures of its own, shown on its top bar whenever the cursor is on a folder:

| | |
|---|---|
| **SELECT + A** | **Make this the home folder.** The app's ten sub-folders move to it — meaning it starts *looking* in the new place; nothing on disk is moved or copied. Confirm with **A**. |
| **SELECT + B** | **Forget this folder.** Hands the access back to Android and removes the row. Confirm with **A**. |

The folder currently in use is marked `(HOME)`. One whose directory has been deleted or unplugged since you granted it is marked `(MISSING)` — the app will not use a missing folder as its home, and `SELECT + B` is how you clear the row.

> [!IMPORTANT]
> **FORGET is not DELETE.** It gives up a permission; every file in the folder stays exactly where it is, and you can grant the same folder again at any time. Nothing in this list can delete your files — `SELECT + B` means DELETE on ordinary files and folders, but on a granted folder it can only ever mean forget.

### Playing in the background

A song that is **playing** when you switch to another app or turn the screen off keeps playing, with a PocketTracker notification that has a **Stop** button. A stopped song stays stopped. On Android 13 and later the app asks once, on first launch, whether it may show notifications — without that permission the song still plays on, but the notification and its Stop are hidden.

### Sample files

PocketTracker has no bundled default samples — all instrument slots start empty. Copy your own `.wav` files into a folder you have granted, and load them from the **INSTRUMENT** screen using the file browser. SF2 and SF3 files are loaded the same way.

> Only the sound you have chosen is loaded, rather than the whole bank around it, so even a very large SoundFont costs about as much memory as the one instrument you are playing. Changing the PATCH row loads the new sound once you stop scrolling. The list of sounds inside a file opens straight away, however large the file is. SF3 stores its samples compressed, so its files are much smaller on disk and take a little longer to open.

### Project files

Below, `<home>` is the folder you chose above.

Projects are saved as `.twx` files in:

```
<home>/Projects/
```

WAV exports are saved to:

```
<home>/Renders/
```

Resampled instruments and CHOP exports are saved to:

```
<home>/Samples/Resampled/
<home>/Samples/Chops/<name>_<time>_<n>/
```

On Linux, Windows, PortMaster handhelds and the Miyoo Mini there is no folder to choose: the app owns a `PocketTracker` folder of its own and the same ten sub-folders live in it.

---

## 3. Interface Overview

The entire UI renders at a fixed **640×480** pixel canvas, letterboxed on larger screens.

```
┌────────────────────────────────────────────────┐
│  VISUALIZER  (620×70 px)                       │
├──────────────────────────────┬─────────────────┤
│                              │  NAV MAP        │
│  MAIN EDITOR                 │  (80×105 px)    │
│  (varies by screen)          │                 │
│                              │  STATUS LINE    │
│                              │                 │
└──────────────────────────────┴─────────────────┘
```

**Visualizer** — the top bar displays real-time audio. Pick a style in SETTINGS → VISUALIZER, or with
A + LEFT/RIGHT on the VI screen, which shows the same style across the whole main area:

| Mode | What it shows |
|---|---|
| SCOPE | Classic oscilloscope waveform (ProTracker-style pixel dots) |
| FLAT | Blank bar (saves battery / CPU) |
| OCTA | Mini-scopes side by side, one per active track; on VI, stacked lanes with the wave repeated across each |
| OCTA.F | All 8 track scopes at once (active or not); on VI, eight rings, one per track |
| SPECT | 40-bin FFT spectrum |
| SPCT.P | FFT spectrum with peak-hold dots |
| COPPR | Copper bars swinging to each track |
| STARS | A starfield, faster when louder |
| PLASM | A colour plasma |
| TUNNL | A tunnel rushing toward you |
| FIRE | Demoscene fire; louder music, taller flames |
| RAIN | Columns of falling glyphs |
| TWIST | A twisting four-sided bar |
| RINGS | A shockwave on every hit, the core shaped by the waveform |
| KALEI | A kaleidoscope: a flowing pattern in six mirrored slices, zooming in on each hit |
| BLOBS | Soft drops of liquid drifting and merging where they touch |
| MAZE | A maze seen through a slowly turning, breathing lens |
| CUBE | Two nested wireframe cubes |
| GLOBE | A wireframe globe with spikes that shoot out with the music |
| LAND | A wireframe landscape flying by under a striped sun; the music raises the hills |
| TORUS | A wireframe torus |
| BALLS | Vector balls on a turning sphere |
| RIDGE | The waveform as stacked lines receding into the distance |

COPPR to RIDGE are demo effects in your theme's colours. They move while a song plays and hold still
when it stops (or with SETTINGS → MOTION on OFF). They follow the song smoothly: they move faster as it
gets louder and surge on each hit, measured against the song's own loudness, so a quiet track moves
them as much as a loud one. All of them are light, but on a slow handheld SCOPE
or FLAT leaves the most room for the audio.

**Main editor** — the active screen (PHRASE, CHAIN, SONG, etc.).

**Side panel** — the column beside the editor (on the right, or on the left with some scenes). It only
shows; nothing in it is edited. From top to bottom:

```
┌─────────────┐
│ ● READY     │  play status: PLAYING while the song plays, READY when stopped
│ T> 120      │  the tempo playing now, tempo effect commands included
│ 1  C-4      │  the 8 tracks: the note each is playing now, --- when silent.
│ 2  ---      │  While playing, a row's left edge takes the colour of its
│ …           │  instrument, and the row flashes on every new note.
│ 8  ---      │
│ ▪▪▫         │  some scenes only: a decoration, moving in time with SETTINGS > MOTION on SHOW
│  S C P I T  │  the navigation map: where you are, and where R + D-pad goes
└─────────────┘
```

With the side panel on the left, the navigation map is at the top and the rest follows below it.

**Navigation map** — a miniature 5×5 grid showing your position in the screen layout. Only the main row
and your current column are drawn; on arrival the screen's full name shows for a moment.

In the new look the map sits at the foot of the side panel: **S C P I T** in one line, with the two screens above
and the two below the one you are in. The line under a name says where you are. A small arrow at an end of the
line means a screen is hidden that way (VISUALIZER, left of SONG): go there and the line slides along.

**Status line** — brief messages (e.g., `SAVED`, `RESAMPLED TO INST 0C`) that auto-dismiss after a few seconds.

### How screens are laid out

Every screen is built from the same few parts:

- **Title** — the band at the top: the screen's name, then what it is about (`INSTRUMENT 00`). Its second
  part is always in the same place, so you can read where you are at a glance.
- **Tabs** — on screens with several pages, one row of names under the title. The current one is underlined.
- **Sections** — a small name with a line after it (`SHAPE`, `SEND`) starts a group of rows. The cursor skips it.
- **Rows** — a name on the left, its value beside it. A word followed by a dim **>** does something, or opens
  something, when you press **A**.
- **Status line** — the last line of the editor: messages, and on the right what is selected or copied.
- **Key bar** — the foot of the screen: the button combinations this screen adds (SETTINGS > KEY BAR).

The colours mean the same everywhere: the accent is the cursor, white is a value you can change, grey is a
name or an empty cell, and red is clipping or something that destroys work.

#### The LINE theme

LINE draws text on a bare ground, with no boxes. What is where:

- **Title** — the screen, then the track you came from (`T3`) in its colour. On SONG the song's name stands there.
- **Sidebar** — the tempo, then the tracks: each number in its track's colour, with the note it is playing
  (`---` is silent, a dim number is muted). Under them **S C P I M** for SONG, CHAIN, PHRASE, INSTRUMENT and MIXER; the
  one you are on is underlined.
- **SONG** — every playing cell has a bar under it. The small tab (`10` with an arrow) says which row comes next when you
  move on. In 16:9 the chain under the cursor is shown beside the grid.
- **CHAIN** — a bar beside each row shows its transpose: to the right is up, to the left is down. The phrase under the
  cursor is shown at the right (in 16:9 with its effects).
- **PHRASE** — an effect is its name, small and in the track's colour, then its value. A volume or instrument that
  repeats the one above is grey. The playing row's number is a light block.
- **INSTRUMENT** — the settings in columns, with a thin line under a value that shows how far it is turned. Each modulation
  slot is one row.
- **TABLE** — like PHRASE; a mark at the left shows which row each playing track is on.
- **MIXER** — each channel's level is a bar in its track's colour, its number under it.
- **Studio, Synth page** — see "Synth page in the new look" in the Studio appendix.

#### The POCKET theme

POCKET is a groovebox: a screen lit in the current track's colour, in a dark case.

- **The dark block at the top** — the value under the cursor, large, and what it is. The screen's name and the tempo
  stand at its right.
- **Step lamps** — sixteen lamps under the main screens: lit where the phrase playing on this track has a note, white on
  the step that plays. They only show; they are not buttons.
- **Sidebar** — at the right: the tracks with the note each one plays, and the screen map.
- **Knobs** — a ring of segments round the value: the more are dark, the further it is turned.
- **REVERSE COLOURS** (SETTINGS, THEME, only in POCKET) — ON swaps the two: a dark screen written in the track's colour,
  in a coloured case. OFF by default.
- A panel marked **VIEW** is for reading; the cursor does not go there.

Some screens (SAMPLE EDITOR, EQ EDITOR, THEME EDITOR) open as full-screen overlays that temporarily replace the main layout.

> [!TIP]
> If you're on a low-power device and notice audio hiccups, switch the visualizer to **FLAT** — it disables the real-time waveform rendering and frees up CPU for the audio engine.

When a device is overloaded and one audio block comes late, the next one fades in over about a millisecond: you hear a short dip instead of a click. Synth knobs, macros and the XY pad glide to a new value over 10 ms when you move them by hand; values from a song or a preset still jump.

---

## 4. Navigation

All screens are arranged in a **5×5 grid**. Navigate by holding **R** and pressing the D-pad.

```
     Col 0      Col 1      Col 2      Col 3      Col 4
     ─────      ─────      ─────      ─────      ─────
Row 0  PERFORM   PERFORM    SCALE    INST POOL   PERFORM
Row 1  PROJ       PROJ      GROOVE     MODS       PROJ
Row 2  SONG      CHAIN     PHRASE     INST       TABLE
Row 3  MIXER     MIXER     MIXER      MIXER      MIXER
Row 4  EFFECTS   EFFECTS   CHORD      EFFECTS    EFFECTS
```

> **SCALE** and **INST POOL** (Row 0) only appear in column 2 and 3 respectively; the rest of Row 0 is **PERFORM**.  
> **GROOVE** and **MODS** (Row 1) only appear in column 2 and 3 respectively; the rest of Row 1 is **PROJECT**.  
> **MIXER** (Row 3) fills every column, so **R + DOWN** reaches it from any screen on Row 2.  
> **CHORD** is at the bottom of column 2, under PHRASE and MIXER; **EFFECTS** fills the rest of Row 4. Column 2
> wraps round: **R + UP** on SCALE goes to **CHORD**, and **R + DOWN** on CHORD goes back to SCALE.  
> **R + LEFT** on SONG opens the **VI** (visualizer); **R + RIGHT** leaves it.

| Combo | Action |
|---|---|
| R + RIGHT / LEFT | Move left / right along Row 2 |
| R + UP | Move to the screen above in the current column |
| R + DOWN | Move to the screen below in the current column |

The navigation map always shows where you are.

**Popup screens** — not in the grid, opened contextually:

| Screen | How to open |
|---|---|
| SAMPLE EDITOR | INSTRUMENT screen → **TYPE** row → cursor on **EDIT >** → **A** |
| EQ EDITOR | INSTRUMENT / INST.POOL / MIXER / EFFECTS → cursor on EQ cell → **A**. Close with **B**. |
| REVERB / DELAY | INSTRUMENT / INST.POOL / MIXER → cursor on a REV or DEL cell → **A**. The same cells as that section of EFFECTS. Close with **B**. |
| TIMESTRETCH | SAMPLE EDITOR → FX page → EFFECT set to SYNC → cursor on **TSTRETCH** → **A**. Close with **B**. |
| SETTINGS | PROJECT screen → cursor on SETTINGS row → A |
| Theme picker | SETTINGS screen → cursor on THEME row → A |
| THEME EDITOR | Theme picker → EARLIER THEMES → A |

> [!NOTE]
> **A opens, B goes back.** On cells that lead to another screen, a quick **tap of A** opens it (the
> **NAME** cell on PROJECT/INSTRUMENT opens the keyboard). On the **EQ** cell, **holding A + a direction**
> still edits the value on that same cell (the EQ slot number). The open fires when you *release* A,
> so a held A never opens by accident. Inside the EQ EDITOR, **B closes** it and **B + LEFT/RIGHT** still
> cycles the EQ preset slot.

---

## 5. Controls Reference

### 5.1 Button Layout

#### Physical gamepad (Android handhelds)

| Physical button | Function |
|---|---|
| D-pad | Move cursor |
| A | Confirm / Insert |
| B | Back / cancel (A + B deletes) |
| L | L modifier |
| R | R modifier |
| SELECT | Show help for the cell under the cursor; file-management modifier in the file browser. On the keyboard overlay, **SELECT + B** cancels |
| START | Play / Stop |

#### Keyboard (Bluetooth keyboard or testing on PC)

| Key | Function |
|---|---|
| W / S / A / D or Arrow keys | D-pad |
| K or Enter | A button |
| J or Escape | B button |
| U | L button |
| I | R button |
| Left Shift | SELECT |
| Spacebar | START |

Both keyboard and gamepad work simultaneously.

---

### 5.2 Basic Actions

| Input | Action |
|---|---|
| D-pad | Move cursor |
| A | Insert value (on an empty cell, inserts the last-used value) |
| A + B | Delete value (B alone does nothing outside a selection) |
| SELECT | Show help for the cell under the cursor; file-management modifier in the file browser. On the keyboard overlay, **SELECT + B** cancels |
| START | Play / Stop |

More chords that open things:

| Input | Action |
|---|---|
| R + SELECT | Open Studio on the Synth page for the current instrument (from SONG, CHAIN, PHRASE, INSTRUMENT, TABLE, the instrument pool, MODS, GROOVE, SCALE, MIXER, EFFECTS, PROJECT). Either press order works. Inside Studio, R + SELECT leaves it. |
| L + SELECT | Open Studio on the Punch page (same screens). |
| SELECT + START | Open the show view. |
| Hold L + R for one second | Open the AUDIO DRIVERS list (Windows, and Linux devices that play through ALSA). UP/DOWN chooses an output, **A** switches to it, **B** closes. A quick L + R stays CANCEL. |

> [!TIP]
> Pressing **A** on an empty note cell re-inserts the last note you placed — same pitch, same instrument. This is the fastest way to place a drum pattern: move to the row, press A, move on.

#### Help on SELECT

Tap **SELECT** for help on the cell the cursor is on. **SETTINGS → HELP** chooses what you get:

- **QUICK** (the default) — the visualizer strip at the top of the screen becomes three lines describing the cell. On the sample editor it appears in place of the waveform. The file browser has no room for it, so there it shows nothing.
- **DETAIL** — a help screen over everything: the same text, and a longer description where one has been written.
- **NO HINT** — hides the **SELECT HELP** cue on the status line. A tap of **SELECT** still opens QUICK help.

While help is open, **A** switches between QUICK and DETAIL, and **B** or **SELECT** closes it. No press reaches the screen underneath.

The strip uses the theme's **VIZ BG** and **VIZ WAVE** colours.

**First Beat.** A short guided start for someone new to trackers. Open help with **SELECT**, then press **START** (the lit key at the bottom of help). It starts a new project named `FIRSTBEAT` (or `FIRSTBEAT2`, `FIRSTBEAT3`, …) and walks through ten steps: put a chain in on SONG, a phrase in on CHAIN, reach PHRASE, give instrument 00 a built-in synth sound, enter four notes, play them, change a note, delete a note, save, and load the song again. Each step is ticked off by what you actually do, and a small card shows the current step. While it runs, **L** in help steps back one step and closes help; **START** in help ends it. If the current song has unsaved changes, starting it asks first.

**Demo songs and samples.** At first start the app copies six demo songs into `Projects/Demos` (Sunset Drive; Gymno Flip, a chopped piano record, in a folder of its own with its own samples; Night Bus, Rainy Window, Neon Harbor and Late Train) and a small pack of public-domain and CC0 samples (drums and the piano record) into `Samples/TrackWerk Lessons`. A file already there is never replaced, and one you delete does not come back until a newer release brings new content.

---

### 5.3 Value Editing — A + D-pad

Hold **A** and press a direction to edit the value under the cursor:

| Combo | Step |
|---|---|
| A + RIGHT | +1 (small step) |
| A + LEFT | −1 (small step) |
| A + UP | +16 / +1 octave (large step) |
| A + DOWN | −16 / −1 octave (large step) |
| A + B | Delete / clear value |

- **Key repeat is active:** hold the combo for ~400 ms and it starts repeating, speeding up to ~30/s. Both can be changed in `config.json` — see [section 27](#27-configuration-file-configjson).
- For **note values**, large step = ±12 semitones (one octave).
- For **hex byte values**, large step = ±0x10.
- Under a scale, a note's small step is the next note **of that scale** rather than the next semitone — see [section 14](#14-scale-screen). The large step stays a full octave.
- Where a cell is a short list rather than a number — theme presets, scales, SLICE, SOURCE, an on/off flag, the instrument TYPE — there is no large step, and **A + UP/DOWN walk the list exactly as A + RIGHT/LEFT do**.

---

### 5.4 Context Navigation — B + D-pad

Hold **B** and press LEFT/RIGHT to switch between items of the same type without leaving the screen:

| Screen | B + LEFT / RIGHT |
|---|---|
| CHAIN | Previous / next chain (00–FF) |
| PHRASE | Previous / next phrase (00–FF) |
| INSTRUMENT | Previous / next instrument (00–7F) |
| TABLE | Previous / next table (00–7F) |
| GROOVE | Previous / next groove (00–7F) |

On INSTRUMENT, MODULATION and TABLE, **B + UP/DOWN** jumps 16 at a time and stops at `00` and `7F`;
with `NAV = POOL` it does the same on CHAIN and PHRASE, stopping at `00` and `FF`.

**`SETTINGS → NAV` is `SONG` by default**, and B + D-pad on CHAIN and PHRASE walks the arrangement instead
of the pools. The cursor becomes a song cell, and the chain or phrase you are looking at is whichever
one that cell holds — the CHAIN and PHRASE headers show it (`CHAIN 20  S01 T3`).

| Screen | B + LEFT / RIGHT | B + UP / DOWN |
|---|---|---|
| CHAIN | Nearest filled cell left / right in the same song row | Nearest filled cell up / down the same track, skipping empty rows |
| PHRASE | Nearest track left / right whose chain also has a phrase at this chain row | Previous / next filled row of the chain you are in |

Nothing to that side means the press does nothing. On PHRASE, plain UP/DOWN off step `00` or `0F` now
moves to the previous or next filled row of the chain instead of wrapping inside the same phrase, and
**R+RIGHT does nothing when the cell under the cursor is empty** — you reach a chain by putting it in
the song first.

> [!IMPORTANT]
> Under `NAV = SONG` a chain or phrase that is not placed in the arrangement cannot be opened at all.
> Nothing is lost — set NAV back to `POOL` and every slot is reachable again.

The other screens are unchanged: SONG still pages by 16, and INSTRUMENT, MODS, TABLE, GROOVE and
INST.POOL still walk their pools.

---

### 5.5 Screen Navigation — R + D-pad

Hold **R** and press a direction to move in the screen grid (see §4).

---

### 5.6 Copy / Paste

Works on PHRASE, CHAIN, SONG, and TABLE screens.

| Input | Action |
|---|---|
| L + B | Enter selection mode (tap again within half a second to widen: CELL → ROW → SCREEN → CELL; a later L + B leaves it) |
| B (in selection) | Copy selection, exit selection mode |
| L + A (in selection) | Cut (copy + clear), exit selection mode |
| L + A (outside selection) | Paste clipboard at cursor |
| A + B (in selection) | Delete selection (no clipboard), exit selection mode |
| L + B + A | Deep-clone the chain or phrase under the cursor into the next free slot. On PHRASE, the chain row that played the original now plays the copy, which stays on screen for editing |
| L + R | Leave selection mode (nothing copied) |

**Selection increment:** In selection mode, **A + LEFT/RIGHT** changes the cursor's column by one step on every selected row; **A + UP/DOWN** does the same with the large step.

**Clearing the clipboard:** the copy buffer deliberately survives leaving a selection — you can select
again by accident without losing what you copied. Press **L + R** when you are *not* selecting to clear
it, which is also how you dismiss the clipboard readout in the top strip.

**L + R** also restores muted and soloed tracks (§5.7). It undoes one thing per press, most recent
first: if you muted a channel after making a selection, the first press brings the channel back and
the second clears the selection — and the other way round if the selection came last.

**Selection modes:**
- **CELL** — single cell under cursor
- **ROW** — full row (all columns)
- **SCREEN** — all rows visible

> [!TIP]
> Use **SCREEN** selection mode to duplicate an entire phrase or chain quickly: enter SCREEN mode → B to copy → navigate to an empty phrase/chain → L+A to paste.

---

### 5.7 Mute & Solo

Works on the SONG and MIXER screens, while playing or stopped.

| Input | Action |
|---|---|
| R + B | Mute / unmute the channel under the cursor |
| R + A | Solo / unsolo it |
| R + B or R + A over a selection | Applies to every track the selection covers |
| L + R | Restore full playback — every track and both send returns |

The sound stops the instant you press, notes already ringing included. A muted track also stops
sending notes to MIDI OUT, and the keys it holds on your external gear are let go.

A synth note on a muted track stops for good, to save CPU: unmute, and that track sounds again from its
next note. Samples carry on silently and come back where they are.

A held synth that has gone silent for 1.5 s stops using CPU. Its next note sounds as always.

**Hold or latch.** Which button you let go of first decides what happens:

- release **R** first — the change stays;
- release **A** or **B** first — everything that chord did is undone.

So the same chord gives you a momentary drop you can hold through a bar, and a mute you set and walk
away from.

Soloing is additive: solo a second track and both play. A track that is muted stays silent even when
soloed.

A track that is making no sound draws its numbers dimmed — its chain IDs on SONG, its fader value on
MIXER — so soloing one track dims the other seven.

**The send returns.** On MIXER the chord also works on the REV and DEL strips. Muting one drops that
effect out of the mix; soloing one leaves you with just the reverb or just the delay, while the
tracks go on playing and feeding it.

---

### 5.8 Playback Controls

| Input | Action |
|---|---|
| START | Play / Stop (context-aware) |
| START on SONG | Play the song from the cursor row |
| START on CHAIN | Play current chain |
| START on PHRASE, INSTRUMENT, MODULATION, TABLE | Play current phrase (loops) |
| R + START on CHAIN, PHRASE, INSTRUMENT, INST.POOL, MODULATION, TABLE, GROOVE, SCALE | Play the whole song from the song row you came through — on CHAIN and PHRASE from that chain row, every track as far in (stops it when playing) |
| A + START on INSTRUMENT, MODULATION, TABLE | Preview current instrument |
| START on SAMPLE EDITOR | Preview edited sample |
| START on SONG in LIVE mode | Queue the chain under the cursor ([LIVE Mode](#live-mode)) |

---

## 6. Song Structure

PocketTracker organizes music in a four-level hierarchy:

```
PROJECT
  └── SONG  (8 tracks, each is a column of chain IDs)
        └── CHAIN  (up to 16 phrase references + per-row transpose)
              └── PHRASE  (16 steps)
                    └── STEP  (Note + Instrument + Volume + 3 FX slots)
```

- A **STEP** is a single note event with optional effects.
- A **PHRASE** is a short pattern of 16 steps — like a bar of music.
- A **CHAIN** is a sequence of up to 16 phrases. Each phrase slot can have a **transpose** value to shift pitch without duplicating the phrase.
- The **SONG** arranges chains across 8 tracks. All 8 start together on the row you press START from, and each then moves down its own column as its own chains end.
- A track moves down its column until it reaches an empty cell, then loops back to the top of the run of cells it is in and plays it again. A song row left empty on **all 8 tracks** therefore splits the arrangement into separate **parts**, and a part loops until you press STOP — so one project can hold several unrelated sketches that never play into each other.

> [!NOTE]
> Nothing waits for anybody. Two parts of different lengths drift apart as they loop, and a track
> whose cell is empty on the row you pressed START from stays silent for that run. To drop a track
> out for a few bars and bring it back in step, put a chain of empty phrases in those rows rather
> than leaving a gap.

All values (chain IDs, phrase IDs, instrument IDs, etc.) are hexadecimal, ranging from `00` to `FF`.

> [!NOTE]
> All values in PocketTracker are **hexadecimal** (base-16). Decimal 16 = hex `10`, decimal 255 = hex `FF`. The appendix at the end has a [conversion table](#hex--note-quick-reference).

---

## 7. SONG Screen

The SONG screen arranges chains across 8 tracks. Each column is a track (1–8), each row is a song position.

```
     1    2    3    4    5    6    7    8
00   04   --   08   --   --   01   --   --
01   04   --   08   --   --   01   --   --
02   05   --   09   --   --   02   --   --
```

`--` means the track is silent at that position. Numbers are chain IDs (hex).

During playback a `>` appears to the left of the cell each track is on. The eight move independently, so they are rarely all on the same row.

A `>` also marks the playing row on the CHAIN and PHRASE screens. It is only drawn where the screen is showing something that is actually playing — audition a phrase on its own and the chain and song screens stay unmarked, because that phrase need not belong to any chain.

### Song map

**SELECT + LEFT/RIGHT** changes the strip at the top from the oscilloscope to a map of the whole song. Each
line is a track and each filled cell a bar, so you see where every track plays. An empty row splits the map
into parts. The cursor's row is marked, and the playheads move over their tracks.

The choice is kept for each screen until you close the app, and every screen starts on the oscilloscope.

### Controls

| Input | Action |
|---|---|
| D-pad | Move cursor |
| A | Insert last-used chain ID |
| A + LEFT/RIGHT | Increment / decrement chain ID |
| A + UP/DOWN | Increment / decrement by 16 |
| A + B | Delete (set to --) |
| B + UP/DOWN | Page up / down (jump 16 rows) |
| B + LEFT/RIGHT | Switch between SONG and LIVE mode |
| SELECT + UP / DOWN | Undo / redo the last edits on this screen (up to 24; history kept until you open another song) |
| START | Play song from current row |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope or the song map |

> [!TIP]
> You can start playback from any row — not just the beginning. Move the cursor to the row where you want playback to start, then press **START**. Useful for jumping to a specific section while mixing.

### LIVE Mode

Press **B + LEFT** or **B + RIGHT** on the SONG screen to switch between the two transport modes. The title changes from `SONG:` to `LIVE:`.

In LIVE mode the song grid is a scene launcher. Each channel plays one chain and repeats it until you queue something else, and START no longer starts or stops the transport — it queues.

| Input | Action |
|---|---|
| START | Queue the chain under the cursor on that channel |
| START again on the same cell | Start it at the next bar instead of waiting for the chain |
| L + START | Queue the whole cursor row — every channel at once |
| R + START | Queue the channel under the cursor to fall silent |
| B + LEFT/RIGHT | Back to SONG mode |

A queued launch blinks a `>` on the row it will jump to, while the solid `>` stays where the channel is now. A queued stop blinks a `_` in place of the channel's marker. Slow blink means it is waiting for the chain to end; fast blink means the next bar.

A blank cell in a queued row silences that channel, so a row sounds the way it looks. With the transport stopped, START and L+START begin playing immediately.

Switching modes never jumps or silences anything: each channel keeps its place, and starts repeating — or resumes walking down its column — from its next chain boundary. LIVE mode lasts for the session and is not saved with the project.

---

## 8. CHAIN Screen

A chain is a sequence of up to 16 phrase references. Each slot has:
- **PH** — phrase ID (`00`–`FF`) or `--` (empty)
- **TSP** — transpose in semitones (`00` = no transpose; values above `7F` are negative)

```
     PH   TSP
00   04   00
01   04   00
02   05   0C   ← +12 semitones (one octave up)
03   05   00
```

When played, the chain loops from slot 00 after the last filled slot.

### Melody view

**SELECT + LEFT/RIGHT** changes the strip at the top from the oscilloscope to the chain's melody: the notes of
all its phrases side by side, each shifted by its row's **TSP**. The cursor's row is marked, and the playhead
moves over it.

In the LINE theme the melody comes first, and only that of the phrase under the cursor, shifted by its row's
**TSP**; an empty row leaves the strip empty. **SELECT + LEFT/RIGHT** changes it to the oscilloscope.

### Controls

| Input | Action |
|---|---|
| D-pad | Move cursor |
| A | Insert last-used value |
| A + LEFT/RIGHT | Increment / decrement |
| A + UP/DOWN | ±16 (PH) or ±12 semitones (TSP) |
| A + B | Delete slot |
| B + LEFT/RIGHT | NAV = SONG (default): the nearest filled song cell left / right on the same song row. NAV = POOL: previous / next chain |
| B + UP/DOWN | NAV = SONG: the nearest filled song row up / down in this track. NAV = POOL: jump 16 chains |
| SELECT + UP / DOWN | Undo / redo the last edits on this screen (up to 24; history kept until you open another song) |
| START | Play the chain from the cursor's row (from the next filled row if that one is empty), then loop it from the top |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope or the chain's melody |

> [!TIP]
> Use **TSP** to play the same phrase at multiple pitches without copying it. One phrase can become a verse, chorus, and bridge by giving it different TSP values across chain slots — `07` = +7 semitones (a perfect fifth up), `0C` = +12 (one octave up).

---

## 9. PHRASE Screen

The phrase editor has 16 rows (steps 00–0F) and 5 columns:

```
     N    V    I    FX1      FX2      FX3
00   C-4  7F   03   ---  00  ---  00  ---  00
01   ---  --   --   ---  00  ---  00  ---  00
02   E-4  7F   03   ARP  47  ---  00  ---  00
```

| Column | Meaning |
|---|---|
| N | Note (`C-4`, `F#3`, etc.). `---` = no note. |
| V | Velocity — how hard the note is played (`00`–`7F`). Always set — `7F` = full, applied on top of instrument VOL. |
| I | Instrument ID (`00`–`7F`). Always set — no empty state. Tap **A** to pick one from a list of every instrument by name: **UP/DOWN** move, **LEFT/RIGHT** page, **A** chooses, **B** cancels. |
| FX1/FX2/FX3 | Effect type + value (e.g., `RPT 03`, `ARP 47`) |

Notes are written as pitch + octave: `C-4`, `C#4`, `D-4`, … `G-9`. Range is **C-0 to G-9**. Middle C = `C-4` (MIDI note 60).

### NOTES and VELOCITY views

**SELECT + LEFT/RIGHT** cycles the strip at the top: the oscilloscope, NOTES, VELOCITY.

- **NOTES** draws each note as a bar that lasts until the note stops: at the next note, an `OFF`, a `KIL`, or
  the end of the phrase. A `CHD` command shows as its stacked notes.
- **VELOCITY** draws each step's **V**.
- In both, small marks under a step show its commands, one place for each FX slot. A faint mark is a command
  that is switched off.

### Controls

| Input | Action |
|---|---|
| D-pad | Move cursor |
| A | On an empty note: insert the last-used note, volume and instrument. On an empty FX type: the last command and its value. On I: open the instrument list. Nothing on V or an FX value |
| A + LEFT/RIGHT | +1 / −1 semitone (note — or the next note of the scale, see [section 14](#14-scale-screen)), +1 / −1 (other values) |
| A + UP/DOWN | ±1 octave (note), ±16 (other values) |
| A + B | Note: clear it. V: back to `7F`. I: nothing. FX type: clear the command. FX value: `00` |
| A + B on an empty note | Insert **OFF** — the note sounding on the track is let go |
| B + LEFT/RIGHT | NAV = SONG (default): the nearest track whose chain has a phrase at this chain row. NAV = POOL: previous / next phrase |
| B + UP/DOWN | NAV = SONG: the previous / next filled row of the chain; past its last (first) phrase, on into the next (previous) chain of this track, so a whole track can be walked from PHRASE. NAV = POOL: jump 16 phrases |
| L + D-pad | Fill rows from the cell under the cursor — see *Fill* below |
| R + B on a command | Switch it off / on: it stays in its cell, drawn dim, and plays as an empty one. Let go of B before R to switch it back; a selection switches every command in it. Saved with the song; copy and paste carry it |
| L + R | Switch every command in this phrase back on: one thing per press, most recent first, as with muted tracks |
| SELECT + UP / DOWN | Undo / redo the last edits of this phrase (up to 24) |
| START | Play the phrase from the cursor's step, then loop it from the top |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope, NOTES or VELOCITY |

### Fill

Hold **L** and press a direction to fill rows from one cell, without
typing each row.

| Input | Action |
|---|---|
| L + RIGHT | Repeat the top row on every 8th, 6th, 4th, 3rd, 2nd row, then on every row |
| L + RIGHT, again | With the mark on one effect column (4 rows or more) the cycle goes on with the shapes BUILD, SWELL, WOBBLE, PUMP (below) |
| L + LEFT | Spread 3, 5, 6, 7, 9, 11 or 13 copies of the top row evenly over the range |
| L + UP | Give every value in the range a new random one |
| L + DOWN | Put the top row on random rows of the range |

**What is filled.** With no selection: the cell under the cursor, from its row down to the end of the
phrase. A note takes its volume and instrument with it, and a command its value. In a selection: the
selected columns, from the selection's top row down to its last.

**L + RIGHT** steps along this line and wraps round:

`as it was` → `8` → `6` → `4` → `3` → `2` → `every row` → `ramp`

**Shapes.** When the mark is on one effect column, 4 rows or more, and the column holds a command, **L + RIGHT** goes on past `ramp`:

| Shape | Writes |
|---|---|
| `BUILD` | An eased rise from the top value to the bottom one (`00` to `FF` without them) |
| `SWELL` | Up, then down |
| `WOBBLE` | The value and half of it, swapping every 2 rows (every row in a table) |
| `PUMP` | A dip on each beat, recovering over four rows; try it on `VOL` or `CUT` |

`BUILD` and `SWELL` are written as an `AUS` / `AUF` pair when the command can ramp and the effect column to the right is free, else as a value on every row. **TABLE** has the same four shapes on **L + RIGHT** with a mark (no other fill). A marked column with no command says `PICK A COMMAND FOR THE COLUMN FIRST`.

**L + LEFT** steps along its own, counted in notes rather than rows:

`as it was` → `3` → `5` → `6` → `7` → `9` → `11` → `13`

That many copies are placed as evenly as they fit, the first on the top row — 5 over a whole phrase
land on rows `00`, `03`, `06`, `09` and `0C`. Each button starts from the phrase as it was, so a press
of one replaces what the other placed.

Rows the fill does not land on are left as they were. A spacing too wide for the range is skipped, and
so is a count that does not fit it or that lands on the same rows as one of the spacings.

**Ramp** is offered in a selection whose first and last rows hold different values in the same column.
The rows between are stepped evenly from one to the other — volume `10` on the first row and `50` on
the fifth gives `20`, `30`, `40` between. Notes ramp in the row's scale. An FX value ramps when both
ends hold the same command; a row that holds a different command there is left alone.

**L + UP** rolls again on every press. Each column draws between the lowest and highest value it
holds in the range. When they are all the same, notes are drawn from the octave above, and volumes and
FX values from their whole range. Notes stay in the row's scale; FX commands are never changed.

**Undo.** `as it was` puts back the phrase from before the first press. It is kept until you move the
cursor or edit something else.

> [!TIP]
> Put a kick on the first row and press **L + RIGHT** three times for a kick on every 4th row. For a
> melody, type one note, fill every 2nd row, then press **L + UP** until you like it.

### FX columns

Each FX slot has two parts: **type** (3-letter code) and **value** (2-digit hex). Use A+LEFT/RIGHT on the type to step through the available effects one at a time, or A+UP/DOWN to open the effect picker. A on an empty type inserts the effect you entered last, with its value. Effects are listed in §23.

The picker groups the commands by what they act on — **SEQUENCE**, **INSTRUMENT**, **NOTE + MODS**, **GLOBAL** and **MIDI** — and keeps one group open at a time. A closed group shows `→` after its name, the open one `↓`. Move past the last row of a group and the next one opens; every group starts with `---`, which clears the slot. Keep holding A while you look — the description above the grid follows the cursor — and release A on the command you want.

> [!WARNING]
> Some effects (**ARP**, **RPT**, **PBN**, **PVB**, **PVX**) **persist across steps that have no note** — they keep running on empty rows. They are cancelled by: a new note on the same track, any effect in the same FX column, setting the effect to `00`, or **KIL**.

The mixer faders written from a phrase (**VTR**, **VMV**) persist differently: they are not attached to a
note at all, so nothing cancels them but the next `VTR`/`VMV` — and stopping playback, which puts the
faders back to the values on the MIXER screen.

**AUS** and **AUF** are the only effects the grid can draw **dimmed**, in the colour of an empty cell.
That means the pair did not come out: the fade will not play, and §23 lists the reasons. A pair that
works stays lit even when its two halves are in different phrases of the same chain.

---

## 10. INSTRUMENT Screen

The INSTRUMENT screen configures how a sample or SF2 preset is played, or what an outside MIDI device is sent.

Navigate here with **R+RIGHT** from PHRASE. Use **B+LEFT/RIGHT** to switch between instruments without leaving the screen, and **B+UP/DOWN** to jump 16 at a time.

### Sample view

**SELECT + LEFT/RIGHT** changes the strip at the top from the oscilloscope to the instrument's waveform, with
its START, END and loop points, and its slices. The markers move as you edit those rows. While the instrument
sounds, a line shows where it is in the sample.

### WAV instrument parameters

| Parameter | Range | Description |
|---|---|---|
| TYPE | — | The instrument kind, with two buttons to the right of its value. **LOAD** opens the file browser; **EDIT >** opens the SAMPLE EDITOR. Press **A** on either. ⚠️ **EDIT >** is not drawn on a SoundFont — there is no single waveform to edit — and an EXTERNAL instrument has neither button. |
| NAME | — | Instrument name. Press A to edit it on the keyboard overlay. |
| ROOT | C-0 – G-9 | The pitch of the sample as recorded. |
| DETUNE | 00–FF | Fine tuning. `80` = center (no detune). |
| VOL | 00–FF | Base volume. `FF` = full. |
| TSP | ON / OFF | Between VOL and PAN. `OFF` takes this instrument out of **every** note transposition — the scale on its track, the chain transpose column and the project TRANSPOSE setting. Turn it off for a drum kit whose slots you have pitched by hand. |
| PAN | 00–FF | Stereo pan. `00` = full left, `80` = center, `FF` = full right. |
| START | 00–FF | Sample start point (fraction of sample length). |
| END | 00–FF | Sample end point. |
| LOOP | OFF / FWD / PNG | Loop mode: off, forward, ping-pong. |
| LOOP ST | 00–FF | Loop start point (fraction of sample length). |
| LOOP END | 00–FF | Loop end point. `FF` = sample end. Loop region is [LOOP ST, LOOP END] — see below. |
| REVERSE | OFF / ON | Reverse playback. |
| NNA | CUT / OFF / FADE / CONT | New note action: what this instrument's note does when the next note starts on its track. SoundFonts and synths have it too. See [Notes that ring on](#notes-that-ring-on). |
| DUP | -- / CUT / OFF / FADE | What a note still ringing does when the same note of the same instrument plays again. See [Notes that ring on](#notes-that-ring-on). |
| SLICE | OFF / CUT / TRU | Slice playback mode (see below). |
| FILTER | OFF / LP / HP / BP / LD / K35 / NT | Resonant filter type. LP, HP and BP are a state-variable filter. **LD** is a soft, warm ladder low-pass (Moog style); **K35** a raw low-pass (Korg 35 style) that growls as RES rises; **NT** a notch that cuts a gap at CUT, narrower as RES rises. LD and K35 cost a little more processing. The Studio synth and granular pages step through the same list. |
| CUT | 00–FF | Filter cutoff frequency. `FF` = open. |
| RES | 00–FF | Filter resonance. `00` = none. |
| DRIVE | 00–FF | Soft-clipping overdrive. `00` = off. |
| CRUSH | 00–FF | Bit-depth crusher. `00` = off. |
| EQ | — | Press A to open the EQ EDITOR for this instrument. A + LEFT/RIGHT picks the EQ slot. |

> [!TIP]
> **ROOT** is the most important tuning parameter. Set it to the actual pitch of your sample (e.g., `A-4` for a 440 Hz sine). If notes sound in the wrong octave, ROOT is usually the reason.

> [!TIP]
> **DRIVE** and **CRUSH** are subtle at low values (`10`–`30`) and very aggressive near `FF`. Both are per-instrument — start low and increase by ear.

### SF2 instrument parameters

When the loaded file is a SoundFont, additional override fields appear for the preset's internal envelope and filter. Setting these to `--` uses the SoundFont's built-in values.

| Parameter | Description |
|---|---|
| ATK | Envelope attack time override |
| DEC | Envelope decay time override |
| SUS | Envelope sustain level override |
| REL | Envelope release time override |
| CUT | Filter cutoff override |
| RES | Filter resonance override |

### EXTERNAL instrument parameters

An EXTERNAL instrument makes no sound of its own: its notes are sent to the device on the MIDI screen's
OUTPUT row ([section 22](#22-midi-screen)). Choose it with A + D-pad on TYPE.

| Parameter | Range | Description |
|---|---|---|
| CHAN | 1–16 | The MIDI channel this instrument sends on. |
| BANK | `----` / 0000–3FFF | Bank select, sent just before PROG. `----` sends none. |
| PROG | `--` / 00–7F | Program change — the patch on the device. `--` sends none. BANK and PROG go out only while PROG CHG is ON on the MIDI screen. |
| LEN | 00–FF | How long each note is held, in ticks. `00` holds it until the next note on the track. |
| VOL | 00–FF | Scales the velocity of every note. |
| PAN | 00–FF | Sent as controller 10. |
| TSP | ON / OFF | As on a WAV instrument. |
| TIC | 00–FF | How fast this instrument's table runs, in ticks per table row. |
| CC A – CC D | `--` / 00–7F | Four controller slots, each a controller number and the **VAL** to send to it. A filled slot is sent with every note; `CCA`–`CCD` move it from a phrase (section 23). |
| BEND | 01–48 | How many semitones the device bends at full wheel. The pitch commands are scaled to it, and the device is told it before the first bend. A device that does not take that message needs the same number set on it. The tuning of a scale is sent the same way. |
| CHORD CH | 1–4 | **CHORD CHANNELS**: how many MIDI channels a chord spreads over, one per note from CHANNEL up, so that each note can have its own tuning. `1` sends the whole chord on one channel. See [Scale tuning and maqam](#scale-tuning-and-maqam). |

### Notes that ring on

Normally a new note cuts the one before it on its track. With **NNA** (new note action) the old note can ring on
under the new one. A note left ringing like this is a *tail*.

| NNA | The old note, when the next one starts |
|---|---|
| CUT | Stops. The factory setting. |
| OFF | Plays its release: the envelope's, or the synth's own. |
| FADE | Fades out in 120 ms. |
| CONT | Keeps playing as it was. A looped sample or a held synth then never ends by itself. |

**DUP** looks after repeats: when a note plays again while a tail of the same note and instrument rings on the track,
`CUT`, `OFF` or `FADE` ends that tail; `--` leaves it. Use it to stop hi-hats and pad notes piling up.

- Tails need SETTINGS > AUDIO > **VOICE MODE** `POLY`. Choosing an NNA other than CUT in `MONO` asks to switch: **A**
  switches, **B** puts the old value back. Loading a song never asks: in MONO it plays with every NNA as CUT, and
  PERFORM shows `MONO: TAILS OFF`. Exports always use POLY, so a file can ring longer than live playback in MONO.
- A tail keeps its pitch, tuning, chord, table, envelopes and LFOs, and still goes through its track's fader and sends. `OFF`,
  `KIL` and the other commands act on the newest note only; [`NNA`](#nna-xy--new-note-action) acts on the tails.
- At most 24 tails and extra chord notes ring at once (8 on Android). When there is no room, tails too quiet to hear
  end first, then the quietest one.
- Each tail costs as much CPU as another note of that instrument. PERFORM counts it in its track's CPU and shows
  how many ring: `3 +2` is track 3 with two tails.
- EXTERNAL instruments have neither row: the device decides.

### Volume chain

Volume is applied in this order:

```
Instrument VOL × Phrase V column × Track volume (Mixer) × Master volume (Mixer)
```

> [!NOTE]
> If a note is unexpectedly silent, check all four stages of the volume chain: instrument VOL, phrase V column, track volume in MIXER, and master volume. Any one of them being `00` will silence the output.

**Where the reverb and delay sends sit in that chain.** A send is tapped after the instrument's own
volume — instrument VOL, the phrase `V` column and any VOL modulation — but *before* the track fader.
So turning a track down in the MIXER thins the dry signal while leaving its reverb and delay tails
where they were, which is the usual way to push a part back into the space rather than out of it.

The **master** fader is the exception, and works the way a master should: the send returns are summed
into the mix before it, so master volume takes the reverb and delay down with everything else. Pulling
the master to `00` really does end in silence, tails included.

The last two stages can also be written from a phrase: `VTR` replaces the track fader and `VMV` the
master one for as long as the song is playing (§23).

### Slice playback

When slice markers exist on the sample (set via the SAMPLE EDITOR), the SLICE parameter controls how notes select slices:

| Mode | Behaviour |
|---|---|
| OFF | Normal pitch playback — markers are ignored. |
| CUT | Note pitch selects a slice (C-4 relative to ROOT = slice 0). Plays from slice start to the next marker, then stops. |
| TRU | Same slice selection; plays from slice start to end of sample. |

### Loop region & release tail

When **LOOP** is FWD or PNG, playback flows **START → LOOP END** once, then repeats the region **[LOOP ST, LOOP END]**. The sample's **END** no longer bounds the loop — it bounds the *release tail*.

If the instrument also has an **ADSR** volume envelope (MODULATION screen), releasing the note — an **OFF** in the note column — leaves the loop and plays **LOOP END → END** once as the release tail, under the ADSR release stage. The sample therefore splits into three regions:

| Region | Role |
|---|---|
| START → LOOP ST | Intro — played once. |
| LOOP ST → LOOP END | Sustain loop — repeats while the note is held. |
| LOOP END → END | Release tail — played once on note-off (ADSR only). |

Without an ADSR envelope the loop repeats indefinitely until the voice is killed or stolen, and the release tail is never used.

> [!NOTE]
> Set **LOOP END** below **END** to reserve a release tail. Leaving **LOOP END = FF** makes the loop run to the sample end (the classic behaviour) with no separate tail.

### Navigating instruments

A project has **128 instrument slots**, `00`–`7F`, and in a new project every one of them is empty —
PocketTracker bundles no samples. An empty slot plays silence and is named `INST00` … `INST7F` until
you load something into it, at which point it takes the file's name unless you have typed one of your
own.

- **B + LEFT/RIGHT** — switch between instruments 00–7F
- **R+UP** from INSTRUMENT → MODULATION screen
- **A** on the TYPE row's **LOAD** button → opens the file browser
- **A** on the TYPE row's **EDIT >** button → opens the SAMPLE EDITOR

### File browser controls

| Input | Action |
|---|---|
| D-pad UP/DOWN | Move through files / folders |
| A | Load file or enter folder |
| A on `..` | Go up one directory level (on Windows, `..` at a drive's root lists the drives) |
| R + LEFT | Go up one directory level |
| R + RIGHT | Go home: the TrackWerk folder, where `Projects`, `Samples` and the rest live (on Android, your home folder) |
| B | Close the browser |
| START | Preview highlighted audio (WAV / MP3 / FLAC / OGG / OPUS / M4A) or video file |

The browser can also manage files — see [section 25](#25-file-management).

### The trash

Deleting with **SELECT+B** moves the file or folder into `.trash` in the TrackWerk folder. While it
holds something, a **TRASH (count, size)** row sits at the top of the browser. **A** on it lists what
was deleted; **A** on a line offers **RESTORE**, **DELETE FOREVER** or **CANCEL**. A file whose old
place is taken comes back as `name_2`. **SELECT+B** on the TRASH row (or in the list) asks
**EMPTY TRASH?**, which cannot be undone. Items older than 30 days are removed when the app starts.
Files outside the TrackWerk folder are deleted at once, as before.

A load that takes more than a moment puts a **LOADING** line across the top of the screen with the
file's name and how far along it is. **B** stops it: nothing is loaded, and the slot keeps what it
had. Cancelling a *project* load leaves you on an empty project. Quick loads show nothing at all.

Compressed audio (MP3 / FLAC / OGG / Opus / M4A) loads as a sample too — it decodes in place, with no
WAV written. Video files are instead **converted** to a WAV in the Samples folder. See §25 →
*Audio from video files*.

---

## 11. SAMPLE EDITOR Screen

The SAMPLE EDITOR is a full-screen waveform editor for the currently loaded WAV. Open it from the INSTRUMENT screen: on the **TYPE** row, move the cursor right past **LOAD** onto **EDIT >**, and press **A**.

Press **B** to close. If you have edited the waveform, B raises **ARE YOU SURE?** first — A discards the edit and leaves, B stays in the editor. Use **SAVE / OVERWRITE** inside the editor to write changes to disk. B is the only way out: R+DPAD cannot leave the editor, so an unsaved edit cannot be lost by walking off the screen.

### Pages

The editor has four pages, named in the tabs at the top: **SLICE**, **EDIT**, **FX** and **FILE**.
**R + LEFT/RIGHT** changes page (it wraps around), and each page remembers where its cursor was. The editor
opens on the page you used last.

| Page | What is on it |
|---|---|
| SLICE | HITS, under the wave · SLICE, START, LENGTH, PITCH of the slice you are on · MODE, TYPE, SENS, PAN (or MODE, PARTS, PAN / MODE, TEMPO, GRID, PAN) · FIND HITS, ADD MARK, REMOVE MARK, CLEAR MARKS · AUDITION, TO PHRASE, TO INST, CHOP TO FILES. With MODE OFF only MODE, ADD MARK and FIND HITS show. |
| EDIT | START, END, LENGTH of the selection (or the picked slices) · PICK SLICES, CLEAR PICKS, SEL SLICE, SEL ALL · CROP, CUT, COPY, PASTE, DEL · (and XFADE on the last row) · NORM, GAIN dB, FADE IN, FADE OUT, REVERSE, SILENCE · DUPL, DC FIX, INVERT, DECLICK, TO INST · SEL SLICE, SEL ALL |
| FX | EFFECT, AMOUNT, RATE · PITCH, FIT TO · APPLY |
| FILE | NAME · SOURCE, BIT · LOAD, SAVE, OVERWRITE, RECORD |

The row above the wave is the same on every page: **ZOOM**, **FIT** (zoom to the selection, which on the
SLICE page is the slice), **ALL** (the whole sample), **SNAP**, **WAVE** (how tall the wave is drawn, 1X to
8X; the sound does not change), **UNDO** and **REDO**. **SELECT + UP** is UNDO too, from any cell. UNDO takes back
the last edit: an audio edit, or a change to the marks (adding, removing, moving or clearing them, or
applying FIND HITS), one step at a time; **REDO** (SELECT + DOWN) brings back what UNDO took. UP from a page's top row reaches it, and UP from it goes to the page's last
row. The line at the foot of the screen says what the page's buttons act on.

Zoomed in, the strip of the whole sample above the wave dims what is out of view and frames the part
you see with a white box.

**SLICE PITCH** and **SLICE PAN** (PITCH and PAN on the SLICE page) belong to the slice you are on and to every note that plays it,
in any phrase: PITCH from −24 to +24 semitones, PAN from 00 (left) to FF (right), `--` meaning the instrument's
PAN. A PIT on a step adds to SLICE PITCH; a PAN on a step wins over SLICE PAN. The audio is not changed: they
are saved with the song. On the SLICE page **START** plays the slice you are on as a phrase will: at its
SLICE PITCH and SLICE PAN (the other pages play the selection). With AUDITION on, every change to SLICE
PITCH or SLICE PAN plays the slice again, so you hear it as you turn it. A new mark gives both halves of a
slice its settings; removing a mark drops the settings of the slice that joins its neighbour; CLEAR MARKS
drops them all; leaving the editor without saving puts them back as they were. (They are new in this
version of TrackWerk: other versions open the song and play the slices without them.)

**AUDITION** (SLICE page, ON to begin with): stepping SLICE, or moving the outline while picking slices,
plays the slice you land on. OFF, only START plays. It stays as set until you change it.

Times are shown in seconds to the millisecond (`0.500 s`, or `1:02.345` from a minute up). Frames appear
only in the STEP under the wave, once you zoom in so far that a step is shorter than a millisecond.

### Picking slices

On the EDIT page, **PICK SLICES** lets you choose any slices, side by side or far apart, and then edit
them all at once. The page and the top row go dim; only the wave stays lit, with a white outline on one
slice.

| Input | Action |
|---|---|
| LEFT / RIGHT | Move the outline one slice |
| UP / DOWN | Move it 4 slices |
| A | Pick the slice (it is tinted, with a bar under it). On a slice already picked: done, picking ends |
| B | On a picked slice: unpick it. On another: unpick the last one you picked. With nothing picked: leave |
| B held (half a second) | Unpick everything and keep picking |
| START | Play the slice under the outline |
| R + LEFT/RIGHT | Change page: picking ends, the picks stay |

While slices are picked, the top row of EDIT lists them (`PICKED 03 OF 09: 01 03 06`) and the wave lights
only them. Then:

- FADE IN, FADE OUT, SILENCE, REVERSE, DC FIX, INVERT and DECLICK, and **FX APPLY** on the FX page, act on
  each picked slice. One UNDO takes back all of them.
- **DEL** removes the picked slices; the others close up and keep their marks.
- CROP, CUT, COPY, PASTE, DUPL, TO INST, SYNC, NORM and GAIN dB need one range: with picks they say so.
  (NORM and GAIN dB on picks will come with the multi-step undo.)
- On the SLICE page the picks are tinted too. Moving the **START** of a picked slice moves the start of
  every picked slice by the same amount; they stop together where one would reach its neighbour.

**CLEAR PICKS** unpicks everything. The picks also go when you choose a range another way (moving START or
END, SEL SLICE, SEL ALL), when marks are added, removed or cleared, when MODE, SENS, TYPE, HITS or PARTS
change, and after an edit that changes the length.

### Waveform view

The waveform fills the top portion of the screen. A playback cursor shows the current read position during preview.

| Input | Action |
|---|---|
| R + UP/DOWN | Zoom in / out, from any row |
| A + LEFT/RIGHT | Zoom in / out (cursor on the ZOOM cell) |
| A on FIT / ALL | Zoom to the selection / show the whole sample |
| START | Preview current sample (respects SOURCE mode) |

Zoomed in, the view centres on the marker the cursor is on, and follows the playback cursor when the audio would leave the view.

### Selection

Move the selection start and end markers to define a region for operations.

| Input | Action |
|---|---|
| A + LEFT/RIGHT (on START or END) | Move that marker by a fine step |
| A + UP/DOWN | Move it by a coarse step |
| A + B | Put it back at the start / end of the sample |

While **SNAP** is on, a moved marker lands on the nearest **zero crossing** — the quietest place to cut, so a loop or a crop does not click. LEFT and RIGHT search their own channel, MONO the downmix, and STEREO looks for a frame where **both** channels are quiet.

### Non-destructive parameters

These change playback behaviour without modifying the waveform data:

| Parameter | Options | Description |
|---|---|---|
| SOURCE | LEFT / RIGHT / STEREO / MONO | Which channel(s) of a stereo WAV to use. Non-destructive — never alters the file. SAVE/OVERWRITE applies SOURCE at write time. Opens on **STEREO** whenever the file has a right channel; a mono file reads MONO and the cell cannot be moved. A stereo file with identical sides reads MONO (L=R): it was kept as one channel to save memory. |
| RATE | HIGH / NORM / LOFI | Sample rate. HIGH = the file's own rate, NORM = half of it, LOFI = a quarter — each step down sounds duller and grittier. |
| BIT | 32 / 24 / 16 / 8 | Bits per sample. Opens at the depth the file came in at, and offers only that depth and lower — a 16-bit file shows 16 / 8, a 24-bit one 24 / 16 / 8. Lower depths round the sound to coarser steps for grit. **SAVE, OVERWRITE and CHOP write the file at the depth shown.** It combines with RATE, and either can be set back while the editor is open. Not the instrument's CRUSH. |

### Destructive operations

These modify the waveform in memory (UNDO is available after each operation).

| Operation | Description |
|---|---|
| CROP | Trim sample to current selection. |
| COPY | Copy selection to clipboard. |
| CUT | Copy selection to clipboard and remove it — the sample gets shorter. |
| DUPL | Copy the selection and add it on to the end of the sample. |
| PASTE | Insert clipboard at selection start. |
| DEL | Remove the selection without copying it. |
| NORMALIZE | Scale amplitude so peak = -1 dBFS. |
| FADE IN | Apply a linear fade-in over the selection. |
| FADE OUT | Apply a linear fade-out over the selection. |
| SILENCE | Zero out the selection. |
| REVERSE | Reverse the selection. |
| XFADE | For a sound that loops: select the loop, choose a length (10 to 500 ms) with A+LEFT/RIGHT, press A. The loop's last part is blended into its first part (equal power) and then cut off, so its end flows into its start without a click. The selection must be at least twice the length. One UNDO takes it back. |
| UNDO / REDO | In the top row of every page. UNDO steps back one edit at a time (SELECT + UP), REDO steps forward again (SELECT + DOWN). |

> [!WARNING]
> **UNDO** steps back through the edits and mark changes, newest first, as far as the undo memory reaches:
> 32 MB on handhelds, 128 MB on Android, 256 MB on computers. Each audio step keeps a copy of the sample, so a long
> sample keeps fewer steps; mark changes cost almost nothing. A new edit after UNDO ends REDO. Leaving the editor
> (or SAVE, which closes it) ends the history.

> [!WARNING]
> **OVERWRITE** asks first: the first **A** shows "REPLACES THE FILE FOR GOOD / A AGAIN TO OVERWRITE" and the
> button reads `A: OVERWRITE`; a second **A** writes (any other button or move takes it back). It **cannot be undone**. Once you overwrite, the previous file content is permanently gone. Use **SAVE** (which creates a new numbered file) while experimenting, and only OVERWRITE when you are certain of the result. A sample loaded from an MP3, FLAC or any other non-WAV file keeps that file: OVERWRITE writes a WAV beside it (the next free name if one is taken), and the instrument plays the WAV from then on.

### SYNC mode

SYNC applies time or pitch transformations to match the sample to the current project BPM.

The line above the wave shows the sample's own tempo beside its rate and length — the BPM it plays at if it
holds exactly the bar count in FIT TO (FX page). When that number matches the project's TEMPO the sample is
already on the grid. `---BPM` means there is no sample, or that FIT TO is set to a length this
sample cannot be.

| Sub-mode | Description |
|---|---|
| RPITCH | Pitch-shifts the selection to align its length to a target beat count, without changing duration. |
| TSTRETCH | Time-stretches the selection to a target beat duration without changing pitch. Uses SOLA (Synchronized Overlap-Add), Akai-cyclic mode — the same algorithm as the Akai S950/S1000. |

With SYNC as the EFFECT, **START** plays the sample as APPLY would leave it.

**A** on TSTRETCH opens its settings. They stay as set after **B**, so APPLY on the FX page uses
them too. **A+B** on TSTRETCH puts them all back.

| Cell | What it does |
|---|---|
| ORIG BPM | The sample's own tempo — the number in the header. |
| DURATION | The FX page's FIT TO cell. |
| NEW BPM | The tempo to fit to. Starts as the project's TEMPO; **A+B** puts it back. |
| PITCH | The editor's PITCH cell. The stretch moves the pitch by it and still lands on DURATION. |
| GRAIN | The length of each piece the sample is cut into, in milliseconds. `40` to begin with — shorter is grittier, longer is smoother. |
| PREVIEW | Plays the stretched sample without changing it. **START** does the same. |
| APPLY | Stretches the sample and closes the settings. |

### Offline FX

Applied to the whole sample (or selection) offline — rendered immediately, with UNDO available.

| FX | Description |
|---|---|
| EQ | Tap A on the slot cell to open the EQ EDITOR and dial it in; then APPLY bakes the EQ into the sample. `--` is no EQ. |
| DUST | Lo-fi effect chain: shelf EQ → low-pass → tube saturation → FET compression → wow/drift → bitcrush → soft-clip. |
| DRIVE | Soft-clipping overdrive. |
| OTT | 3-band bidirectional compressor. |

> [!TIP]
> The DUST offline FX is a great one-click "make it lo-fi" button for drum samples. Apply it to a clean break, then SAVE to a new file — you preserve the original and get the processed version as a separate instrument.

### Transient detection and slices

MODE, on the SLICE page, sets how the slice marks are made:

| Mode | Behaviour |
|---|---|
| OFF | Show existing WAV cue markers (read-only). No detection. |
| TRANSIENT | Find the hits in the sound and put a mark on each. SENS, TYPE and HITS set how (below). |
| DIVIDE | Divide the sample into equal slices. The second cell is PARTS: how many. |
| BEAT | A mark every beat (1/4), half beat (1/8) or quarter beat (1/16) at **TEMPO**, from the start: for loops. TEMPO starts as a guess, drawn `~120`: a BPM in the file name ("Amen 136bpm"), else the length in whole bars of 4/4 nearest 120 BPM, else the song's TEMPO. Set it and the marks follow; A+B goes back to the guess. |
| MANUAL | Place the marks yourself. Opens on the sample's existing markers, or empty if it has none. No SENS/BY parameter. |

SENS and TYPE beside MODE, and HITS under the wave, set how hits are found, for TRANSIENT and for **FIND HITS**:

| Cell | What it does |
|---|---|
| SENS | `00`–`FF`, default `40`. Higher finds quieter hits and hits closer together; at `00` only the clearest hits count. `40` is the tested default for drums, piano and voice; above `80` expect extra cuts. |
| TYPE | **DRUMS** (default) keeps hits that are close together apart: flams, ghost notes, 32nd-note rolls. **TONAL** keeps one cut per note for sounds that ring on: piano, guitar, pads, vocals. TONAL also listens for new pitches, so it finds a soft note under a ringing chord and most chord changes in a pad, even when nothing gets louder. Both cut on the quiet moment just before each hit, so no start is clipped. |
| HITS | `--` (default) keeps every hit that stands out. A number (`01`–`80`) keeps exactly that many, the strongest, whatever SENS says. From `--`, A+RIGHT starts at the hits found plus one: one press adds the next strongest hit. A+B goes back to `--`. |

Each hit must stand out from the half second around it, so a quiet intro and a loud drop are judged
fairly, and one loud crash or consonant does not hide the hits around it. When hits crowd together the
strongest wins and the weaker ones join its slice: no two hits are closer than 30–60 ms with DRUMS or
60–150 ms with TONAL (the lower SENS, the wider). Very quiet sound (about 50–60 dB below the loudest
moment) never counts as a hit, so room tails and hiss stay in their slice.

> [!TIP]
> Chopping a piano, a guitar or a vocal? Set TYPE to TONAL first. If it still finds too many, lower SENS,
> or set HITS to the number of notes you want.

> [!NOTE]
> Pads and strings that fade from one chord into the next are the hardest case for any sampler: TONAL finds
> most of those chord changes, not always all. For a pad played in time, DIVIDE (one part per bar) is often
> quicker; fix the rest by hand (below).

Slice markers are stored in the WAV `cue ` chunk — compatible with M8, Blackbox, Reaper, Logic, and Adobe Audition.

The SLICE page's top row shows which slice you are on (**SLICE**), where it starts (**START**, the mark at its left edge) and how
long it is. Stepping SLICE selects that slice, so you can dial through them and hear each one with START.

### Moving and making slice marks

A slice's **START** can be moved under every mode but OFF, so a found hit or an equal division can be nudged, and
marks can be added and deleted in every mode, as in other samplers: detect first, then fix by ear. The
first slice's START is the sample's own start (`0.000 s`) and does not move.

| Input | Action |
|---|---|
| A + LEFT/RIGHT *(on START)* | Move the mark by a fine step |
| A + UP/DOWN | Move it by a coarse step |
| A + B | A moved mark goes back where it was found; any other is deleted |
| A *(on SLICE or START, while the sample plays)* | Put a mark at the playhead |
| ADD MARK | **Press A** and a `+` line appears in the middle of the slice you are on (or at S, if you moved S inside a slice). It stays: LEFT/RIGHT move it a little, UP/DOWN a lot (snapped like START), R + UP/DOWN zooms, **START plays from the line** to the next mark so you hear exactly where it sits, **A** places the mark and **B** drops it. For a quick one, **hold A** instead: A + LEFT/RIGHT/UP/DOWN move the line and **releasing A** places it; B while holding drops it. The cursor goes to the new mark |
| REMOVE MARK | Delete the mark at the start of the slice you are on |
| CLEAR MARKS | Remove every mark: MODE turns to MANUAL and the sample is one slice again. The audio is not touched. UNDO brings the marks back, until the next audio edit |
| TO PHRASE | Write the chops into phrases, see below |

**TO PHRASE** turns the chops into notes, so a chopped break plays at once and can then be rearranged.
Each chop becomes one note (C-4 is the first chop, C#4 the second, and so on, up to 72 chops) on the row
nearest its start at the song's TEMPO, one row being a sixteenth note: the rhythm of the recording is
kept. Two chops that land on one row go on consecutive rows. More than 16 rows' worth continues in further
phrases. The phrases are always put in a new chain, and the status line names it; **A on an empty SONG
cell places that chain**. Only blank phrases and chains that are placed nowhere are used, and nothing is
written unless there are enough of them. The instrument takes the current marks (and SLICE CUT, if its
SLICE was OFF), so the notes play these chops even before the sample is saved. At a slow TEMPO a long
sample may need more than 16 phrases; raise TEMPO or CROP it first.

Adding or deleting a mark makes the marks **yours**: MODE turns to MANUAL (the status line says so), and
SENS, TYPE and HITS no longer redo them. To detect again from scratch, set MODE back to TRANSIENT; your
edits are then replaced by a fresh detection.

Both steps scale with the zoom, as the selection edges do, and a mark lands on a zero crossing the same way.

Under MANUAL the slice counter reaches one past the last slice: that slot is the next mark, sitting
on the one to its left, and moving it off is what creates it. A mark may be dragged past its
neighbours — its number follows its position — and deleting one renumbers the rest.

**Chopping by ear:** with the cursor on SLICE or START, press START and tap A on every hit.

> [!NOTE]
> Anything that changes the sample's **length** — CROP, CUT, DUPL, PASTE, DEL, UNDO, a resizing SYNC —
> clears every slice mark, including the ones the file arrived with.

**CHOP TO FILES** — opens a slice preview first. In it, **UP** exports every slice and **DOWN** only one, **LEFT/RIGHT** picks a slice, **START** plays it, **A** exports and **B** goes back. Each export writes a new folder, `Samples/Chops/<name>_<time>_<n>/`, with one WAV per slice (`<name>_001.wav`, …), named after the sample's NAME.

> [!TIP]
> After using CHOP TO FILES, you need to manually load the individual slice files onto new instrument slots. There is no automatic batch-load — but using numbered filenames (which CHOP generates) makes the process fast.

### Save

| Action | Description |
|---|---|
| SAVE | Write to a new file (auto-incremented name). |
| OVERWRITE | Replace the existing WAV on disk (a non-WAV source is kept and a WAV is written beside it). Applies SOURCE at write time (LEFT/RIGHT = mono export from that channel; STEREO = 2-channel WAV; MONO = averaged mono). |

---

## 12. TABLE Screen

A table is a 16-row micro-sequencer attached to an instrument. When a note plays, the table runs in parallel at a configurable tick rate, applying per-row transpose, volume, and effects.

Tables are great for: drum rolls, note slides, automatic arpeggios, per-note automation.

```
     N    VOL  FX1      FX2      FX3
00   00   --   ---  00  ---  00  ---  00
01   03   --   ---  00  ---  00  ---  00
02   07   --   ---  00  ---  00  ---  00
```

| Column | Range | Description |
|---|---|---|
| N | 00–FF | Transpose in semitones. `00` = no shift. Values above `7F` are negative (e.g., `FC` = −4 st). |
| VOL | 00–FF / -- | Volume multiplier for this row. `--` = no change. |
| FX1–FX3 | same as phrase | Effects applied on this table tick. |

### TIC rate

The header shows **XX TIC** — how many phrase ticks pass per table row. Use the **TIC** phrase effect to change this value.

- Default: `06` (6 ticks per row — two rows per phrase step)
- Lower values = table advances faster
- Special values: `00` = trigger mode, `FC` = octave map, `FE` = note map, `FF` = 200Hz mode

**TIC `00` — trigger mode.** The table advances one row **per note** instead of with time: each note
the track plays reads the next row down, so a sixteen-row table is a sixteen-note sequence. `HOP`
loops a section of it as usual, and PLAY, STOP and a render each start again from row `00`.

> [!TIP]
> Use **HOP** in the last row of a table section to loop just part of the table. For example: rows 00–03 with `HOP 00` in row 03 will loop those 4 rows indefinitely, ignoring rows 04–0F.

> [!NOTE]
> By default, instrument N uses table N. To override this per-note, place a **TBL XX** effect in the phrase FX column. The table switches immediately and stays active for subsequent notes on that track.

### Three playheads

Each FX column runs at its own speed and loops independently. There are three playheads, marked by a
`>` before each FX column. The FX1 playhead carries the N and VOL columns too, so it is also shown
beside the row number.

- **`HOP` steers only the column it is written in.** `HOP 00` in FX2 loops FX2 while N, VOL and FX1
  keep walking all sixteen rows.
- **`TIC` sets only that column's speed.** Write it in a column's last row to set that column's rate
  for the whole table, or anywhere else to change it as the playhead passes.
- **`HOP FF` stops only its own column.** The table ends when all three have stopped.

```
     N    VOL  FX1      FX2      FX3
00   00   --   CUT 40   ---  00   ---  00
01   00   --   CUT 60   HOP 00   ---  00   ← FX2 loops rows 00-01 for ever
…
0F   00   --   ---  00  TIC 03   ---  00   ← …twice as fast as everything else
```

Two columns at different rates give you cross-rhythms out of a single table — a filter moving in
threes under a volume moving in fours.

> [!NOTE]
> `THO` written in a **phrase** moves all three playheads, since it belongs to no column. `THO` inside
> the table moves the column it is typed in.

### Fades in a table

`AUS` and `AUF` work on a table row as they do on a phrase step (§23), with **rows** as the span:

```
     N    VOL  FX1      FX2      FX3
02   00   --   CUT 20   AUS 80   ---  00   ← start at 20, linear
0A   00   --   ---  00  AUF F0   ---  00   ← arrive at F0 eight rows later
```

A table `AUS` can move **VOL**, **PAN**, **CUT**, **RES**, **LPF**, **HPF**, **BPF**, **DRV**, **FIN**,
**TIM**, **EQN** and **EQM**; anything else to its left is
passed over. The fade follows the playhead of the column holding the value it is moving — `CUT` in
FX1 above, so that fade runs at FX1's speed whichever column the `AUS` sits in. **HOP steers it** —
back to the `AUS` row restarts it, into the middle picks it up there, past the `AUF` ends it. A `TIC`
change stretches it along with the rest of that column.

⚠️ A span never wraps past row `0F`: write the `AUF` on a later row than the `AUS`.

### Table–instrument link

By default, instrument N uses table N. Override per-note with the **TBL** phrase effect.

### Graph view

**SELECT + LEFT/RIGHT** changes the strip at the top from the oscilloscope to graphs of the table over its 16
rows: **N**, **VOL** and one FX column's values. The FX graph is the column the cursor is in, or FX1 when the
cursor is on N or VOL. The cursor's row is marked, and the playhead moves over it.

### Controls

| Input | Action |
|---|---|
| D-pad | Move cursor |
| A + LEFT/RIGHT | Edit value |
| A + B | Delete value |
| B + LEFT/RIGHT | Previous / next table |
| B + UP/DOWN | Jump 16 tables |
| R + B on a command | Switch it off / on (same as phrase) |
| L + R | Switch every command in this table back on (same as phrase) |
| SELECT + UP / DOWN | Undo / redo the last edits on this screen (up to 24; history kept until you open another song) |
| L + B / copy / paste | Selection, copy, paste (same as phrase) |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope or the table's graphs |

---

## 13. GROOVE Screen

Groove controls the timing of each phrase step individually — this is how you create swing, shuffle, triplets, and other rhythmic feels.

Navigate here: **R+UP** from PHRASE or CHAIN (column 2).

A groove is a list of up to 16 tick values. The track cycles through the list: step 1 takes groove row 0 ticks, step 2 takes groove row 1 ticks, and so on. The list loops when exhausted.

```
GROOVE 00                     LEN: 2

     TIC        STRAIGHT
00   0C         SAVE  LOAD
01   0C         QNT   1/16
02   --         SWG   50.0%
03   --         PPQ   48
```

A new groove holds **two steps of 12 ticks**, which is the pair swing works on. It plays exactly the same as no groove at all, so a fresh groove changes nothing until you edit it. Clearing both rows with A+B gives an empty groove, which also plays even.

`00` is a real value and means **skip this row**: the phrase row is not played and takes no time. That is what makes triplets fit — see below.

### The panel

| Row | What it does |
|---|---|
| Name | The groove this slot was taken from. A+LEFT/RIGHT steps through the built-in grooves and loads the one you land on. **SAVE** and **LOAD** write and read groove files — see below. A `*` means the ticks no longer match the name. |
| QNT | The quantize pointer — see below. |
| SWG | Read-only. How long the first half of the group is, as a share of the whole. `50.0%` is even, `66.7%` is a triplet feel. It follows the **TIC** cursor, not the panel, so changing QNT never moves the number. |
| PPQ | How finely this groove's ticks count: **24**, **48** or **96** to the quarter note, which makes an even step `06`, `0C` or `18`. Changing it rewrites the ticks so the groove sounds the same — going down rounds them to the nearest tick, and a change that would push a step past `FF` is refused. It is this groove's own: the ticks that `LAT`, `KIL`, `RPT` and the other effects count in stay twelve to the step. |

### Swing example

```
     TIC
00   0E    ← 14 ticks (long)
01   0A    ← 10 ticks (short)
02   --
```

### Triplet example

Three triplets fill one beat, but a phrase always counts **four** rows to a beat. The fourth row is `00` — skipped, costing no time — so the three notes sit in the four-row space the grid already draws and the phrase stays the same length as every other track's:

```
     TIC
00   10
01   10
02   10
03   00    ← skipped: 16+16+16 = 48 ticks over 4 rows, same as 4 × 12
04   --
```

> [!NOTE]
> Sixteenth-note triplets cannot be written this way, and there is no preset for them. Three of them fill an *eighth*, which is only two rows — so they would need three played rows inside a two-row space, and a `00` can only ever add a row, never remove one. They are still possible by typing ticks by hand on a phrase whose length you have chosen to suit them.

### QNT — keeping the bar in place

Set it on the panel with A+LEFT/RIGHT, or with **B+UP/DOWN** from anywhere on the screen. It is an editing aid only: nothing is saved with the song, and it goes back to OFF when the app starts or a project loads.

| QNT | A+D-pad on a tick row |
|---|---|
| OFF | Moves that one step on its own. A+LEFT/RIGHT by 1, A+UP/DOWN by 16 |
| 1/16 · 1/8 · 1/4 · 1/2 | Moves the step by 1 **and its partner the other way by 1**, so the pair still adds up and the bar line does not shift |

Armed, both A axes do the same move of 1, because one tick is exactly one step on the classic swing ladder. Any edit that would push either side outside `00`–`FF` is refused outright rather than half-applied. OFF is what you want for lengthening a single step, or for typing a `00`.

### Built-in grooves, and groove files

The name row cycles a built-in list: **STRAIGHT**, the six `16TH` and six `8TH` swing settings (54 / 58 / 62 / 66 / 71 / 75, the same numbers drum machines have used since the MPC60 — each one tick apart), then **TRIPLET 8**, **TRIPLET 4**, **HALFTIME** and **DOUBLETIME**. Landing on one replaces every tick in the slot, so save a groove you have built before stepping off it.

**SAVE** names the slot and writes it to `PocketTracker/Grooves` as a `.ptg` file; **LOAD** reads one back into the slot you are looking at, with the PPQ it was written in. The built-ins are written into that folder the first time the app finds it empty, so they are there to edit, rename and copy between devices. Deleting the ones you do not use is permanent — the app does not put them back, and the name row still offers them all.

### Assigning grooves

Each track uses groove `00` by default. Use the **GRV XX** phrase effect to switch a track to groove `XX`.

> [!TIP]
> To reset a track back to even timing after a groove section, place `GRV 00` in an FX column. Groove `00` is empty by default, which plays perfectly even — but it is a real, editable groove: if you put tick values into groove `00`, every track that hasn't been assigned another groove will swing with it.

> [!WARNING]
> For the grooved track to stay in sync, each complete cycle of your groove list should **average 12 ticks per entry** (at PPQ 48 — 6 at 24, 24 at 96). A 2-entry swing sums to 24 (14+10 ✓). A 4-entry groove should sum to 48. If the average is not 12, the track drifts against un-grooved tracks within each phrase; in SONG mode all tracks re-align at every chain row, so an off-average groove produces a gap (or a cut) at the end of each phrase rather than unbounded drift.

### Controls

| Input | Action |
|---|---|
| D-pad UP/DOWN | Move between rows |
| D-pad RIGHT / LEFT | Move into the panel and back |
| A | On a `--` row, add an even step. On SAVE or LOAD, press the button |
| A + LEFT/RIGHT | Edit tick value. On the name row, step through the built-in grooves. On QNT or PPQ, change it |
| A + UP/DOWN | Edit tick value (large step) |
| A + B | Clear row. On the name row, back to STRAIGHT. On PPQ, back to 48 |
| B + UP/DOWN | Set QNT from anywhere on the screen |
| B + LEFT/RIGHT | Previous / next groove |

---

## 14. SCALE Screen

A scale is a set of notes and their tuning. While a track is using one, every note it plays lands on the nearest note in that set — including notes you wrote before you chose the scale — and sounds as many cents off as its **TUNE** says.

Navigate here: **R+UP** from GROOVE (column 2).

A project holds **16 scales**, numbered `00`–`0F`. Every track starts on scale `00`, which has all twelve notes switched on and so constrains nothing.

```
SCALE 00                 LEN: 7
MAJOR              SAVE  LOAD
KEY        C

       EN     TUNE
0  C   >ON      0
1  C#   --      0
2  D   >ON      0
3  D#   --      0
4  E    ON      0
5  F    ON      0
6  F# >--      0
7  G    ON      0
8  G#   --      0
9  A    ON      0
A  A#   --      0
B  B    ON      0
```

| Field | Meaning |
|---|---|
| Name | The scale this slot was taken from. A+LEFT/RIGHT steps through the 50 built-in scales and loads the one you land on. **SAVE** and **LOAD** write and read scale files — see below. |
| KEY | The root the scale is built from. It belongs to the project rather than to the individual scale, so changing it re-labels every row and moves all 16 scales to the new key. |
| LEN | How many notes this scale contains. 7 is a mode, 5 a pentatonic, 12 no constraint at all. |
| Rows 0–B | The twelve intervals above the key, each `ON` or `--`. The note name beside each row is what that interval sounds like in the current key. |
| TUNE | How far that note plays from its normal pitch, in cents: `100` is a semitone, `-50` a quarter tone flat. From `-2400` to `+2400`. |

Row 0 is the root and cannot be switched off, and neither can the last note still on.

The `>` marker shows a note that is sounding right now. Play a chromatic run under a five-note scale and you can watch it skip the rows that are off.

> [!NOTE]
> A marker on a row that is switched off is not a mistake — it means the note you are hearing is not in the scale on screen: that track is on a different scale, or the instrument is sliced, or its TSP is off.

### The built-in scales, and scale files

The name row cycles 50 built-in scales — the modes, the pentatonics, the bebop and diminished scales, a set of Japanese and Indian ones, and twelve maqamat. Landing on a name loads that scale's twelve notes and their tuning into the slot.

Switching a note on or off, or tuning one, afterwards leaves the name alone and puts a `*` in front of it, so `*MAJOR` is a major scale you have changed.

**SAVE** names the slot and writes it to `PocketTracker/Scales` as a `.pts` file; **LOAD** reads one back into the slot you are looking at. The 50 built-ins are written into that folder the first time the app finds it empty, so they are there to edit, rename and copy between devices. Deleting the ones you do not use is permanent — the app does not put them back, and the name row still offers all 50.

> [!NOTE]
> Cycling the name replaces all twelve notes and their TUNE. Save a scale you have built before stepping off it.

### What a scale changes

- **Typing.** A+LEFT/RIGHT on a note cell steps to the next note of the scale instead of the next semitone, and A on an empty cell inserts a note the scale contains.
- **Playing.** Every note the track plays lands on a note of the scale — including notes written before the scale existed, and notes moved by a chain transpose.
- **PIT and ARP.** The pitch offset and the arpeggio land in the scale too. Because each result goes to the *nearest* note in the scale, a small `PIT` under a narrow scale can leave a note exactly where it was rather than moving it.

Two things are left alone. **Sliced instruments are never moved** — there the note picks which slice of the sample to play rather than a pitch, so moving it would play a different slice. And any instrument whose **TSP** is `OFF` (INSTRUMENT screen, between VOL and PAN) is left exactly as written, which is how you keep a hand-pitched drum kit out of the scale.

A **chord** is the third exception: only the note you type is held to the scale. The chord built on it keeps the exact shape designed on the CHORD screen, and the scale only tunes its notes.

### Scale tuning and maqam

**TUNE** moves each of the twelve notes off its normal pitch. Press **RIGHT** on a note's ON/OFF cell to reach it. The rule is the same everywhere: the note that *sounds* takes the cents of its row, whether that row is on or off. That covers samples, SoundFonts and every synth, each note of a chord, and the notes `PIT`, `ARP` and a table's transpose or `CHD` lead to. Slides run from one tuned pitch to the next. A scale with all twelve notes on can be tuned too.

- A note already sounding keeps its tuning when you change TUNE; the next note takes the new one.
- An instrument with **TSP** `OFF` and a sliced instrument are not tuned.
- The synths modelled on sound chips play the nearest pitch their chip has.
- In PHRASE, a small arrow after a note shows that it plays flat (down) or sharp (up).

**Maqam.** The name row has Rast, Bayati, Saba, Sikah, Huzam, Hijaz, Nahawand, Kurd, Ajam, Jiharkah, Nikriz and Hijazkar, with their quarter tones at 50 cents. Pick one, set **KEY** to the note it starts on, and adjust TUNE to the intonation you want. Sikah and Huzam start *on* a quarter tone, so their first row is at `-50`: KEY `E` starts them on E half-flat. For a maqam that goes up one way and down another, put each in its own slot and switch with `SCA`.

**Over MIDI** the tuning is sent as pitch bend, scaled to the EXTERNAL instrument's **BEND**. One MIDI channel has one bend, so with **CHORD CH** at `1` a whole chord takes the tuning of its root. Set it to `4` to give each chord note its own channel, counted up from CHANNEL (and never past 16): the device must listen on all of them, with the same bend range.

### Choosing a scale for a track

Every track uses scale `00` until a phrase says otherwise. **SCA** moves one track, **SCG** moves all eight, and both carry a key as well as a scale number so a section can change key and scale on the same step. Both last until the next scale command or until playback stops.

While you are typing, the note cell follows the last `SCA` or `SCG` written **at or above** the cursor in the same phrase.

> [!NOTE]
> That look-up reads the phrase on screen and nothing else. A scale command in an earlier phrase of the same chain, or an `SCG` typed on another track, still applies when the song plays — but the note cell you are typing into will not know about it and will offer scale `00`.

### Keyboard view

**SELECT + LEFT/RIGHT** changes the strip at the top from the oscilloscope to a piano octave: the notes of the
scale are lit and the root of its KEY is marked.

### Controls

| Input | Action |
|---|---|
| D-pad UP/DOWN | Move between rows |
| D-pad LEFT/RIGHT | On the name row, move between the name, SAVE and LOAD. On a note, between ON/OFF and TUNE |
| A + LEFT/RIGHT | Step through the built-in scales / change KEY / switch a note ON or off / TUNE by 1 cent |
| A | On SAVE or LOAD, run it. Nothing on any other cell |
| A + B | On the name, put the slot back to Chromatic — all twelve notes on. On TUNE, back to `0` |
| A + UP/DOWN | TUNE by 10 cents; elsewhere the same as A + LEFT/RIGHT |
| B + LEFT/RIGHT | Previous / next scale |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope or the keyboard |

---

## 14a. CHORD Screen

The song's 64 chords, in four banks of 16. **CHD** plays bank 1, **CH2** bank 2, **CH3** bank 3 and **CH4** bank 4:
`CHD 3y` plays chord `03` of bank 1, `CH4 3y` chord `03` of bank 4. Change a chord here and every command that uses it
plays the new notes.

Navigate here: CHORD is at the bottom of column 2, under MIXER. **R+DOWN** from MIXER reaches it, and **R+UP** on
SCALE wraps round to it; **R+DOWN** on CHORD wraps back to SCALE.

```
CHD CHORD 03        USED ON 4 STEPS
BANK       1   PLAYED BY CHD
SLOT       03  CHD 3Y PLAYS IT
NAME       *SUS4         SAVE  LOAD

NOTE 1     +0   R
NOTE 2     +5   4
NOTE 3     +7   5
NOTE 4     +10  b7

VOICING    ROOT
SOUND      PIANO
[ three octaves of keys, C F G A# lit ]
START PLAYS: C-4 F-4 G-4 A#4
```

| Row | Meaning |
|---|---|
| Top line | Which chord, and how many CHD commands in the song's phrases and tables use it, so you can see what an edit reaches. `NOT USED` when none does. |
| BANK | Which bank of 16 the rows below show, `1`–`4`, and the command that plays it: CHD, CH2, CH3 or CH4. **A+LEFT/RIGHT** changes it; SLOT keeps its place. |
| SLOT | Which chord of the bank, `00`–`0F`: the `X` of that bank's command. **B+LEFT/RIGHT** steps through all 64 from any row, on into the next bank. |
| NAME | A+LEFT/RIGHT steps through the 31 built-in chords and loads the one you land on. **A** opens the keyboard to type your own name, up to 12 letters; the CHD hint shows it. Changing a note afterwards puts a `*` before the name. **SAVE** and **LOAD** write and read chord files. |
| NOTE 1–4 | Each note as a distance above the played note in semitones, with its name beside it (`+3 b3`, `+7 5`, `+14 9`). **A+UP/DOWN** moves a semitone, **A+LEFT/RIGHT** an octave, from `+1` to `+36` (three octaves). A note the chord already has is skipped. NOTE 1 is the root and is always `+0`. **A+B** clears a note to `--`; the notes below it move up. **A** on a `--` row brings a note back. |
| VOICING | How **START** lays the chord out when you listen to it here: the same 16 layouts as CHD's `Y`. Nothing is saved; in a song, CHD's `Y` picks the layout. |
| SOUND | What **START** plays the chord on. `PIANO`, `E.PIANO`, `PAD`, `STRINGS` (a string section), `VIOLIN`, `BOWED` (a bowed psaltery), `ORGAN`, `HARP` and `VIBES` are built-in sounds with four voices, so you hear all four notes whatever instruments the song has. `INST` plays it on the current instrument, as CHD does in the song: with VOICE MODE `MONO`, a synth without a chord engine plays only the root. **B+UP/DOWN** changes the sound from any row, even while the chord rings. Nothing is saved. |
| KEYS | Three octaves of keys from the root. The chord's notes are lit, the notes of the song's scale `00` have a dot, the root has a line. **LEFT/RIGHT** moves along the keys and **A** adds the key to the chord or takes it away (four notes at most; the root stays). The line under the keys says what A will do. |

**START** plays the chord at C-4 on the SOUND row's sound, and **START** again stops it. While it rings, every edit is
heard at once: a changed note is struck again, a new chord, voicing or sound takes over. Leaving the screen stops it.
On `INST` the chord plays on the current instrument, or on the first instrument with a sound if the current one has
none (the screen says which). While the song plays, START stops the song as on every screen.

The built-in sounds are only for listening on this screen. In the song, CHD plays the chord on the step's instrument.

A chord of three notes plays its root an octave up as the fourth note, as the built-in triads always have, so all 16
layouts still work. A chord of one or two notes repeats them an octave up the same way.

### The built-in chords, and chord files

A new song starts with the 16 chords CHD has always played in bank 1, in the same order (see the table under
**CHD**), so older songs sound exactly as they did. Bank 2 holds the other 15 built-in chords, so CH2 plays them
without any editing; banks 3 and 4 start empty (the root alone), ready for your own. The NAME row also offers
seven more shapes: `OCTAVE`, `FIFTH`, `6/9`, `SPREAD 10`
(a spread major 7 over a tenth), `7 FLAT 9`, `HALF DIM` and `DIM 7`, and eight more common four-note chords:
`7 SUS4`, `MIN MAJ 7`, `AUG 7`, `DOM 9`, `DOM 13`, `MAJ 7 #11`, `QUARTAL` (stacked fourths) and `CLUSTER`.

Any four notes within three octaves make a chord here: no shape is forbidden, because close clusters and wide
spreads are both used in real music. Only the same note twice is skipped, since it would sound once.

**SAVE** names the chord and writes it to `Presets/Chords` as a `.ptc` file; **LOAD** reads one into the chord you are
looking at. The first time the app finds that folder empty it writes all 31 built-in chords there as files, to
load, edit and share. A chord file from a newer TrackWerk is refused, as songs are.

### Controls

| Input | Action |
|---|---|
| D-pad UP/DOWN | Move between rows |
| D-pad LEFT/RIGHT | On the name row, move between the name, SAVE and LOAD |
| A + LEFT/RIGHT | Change SLOT / step through the built-in chords / a note up or down an octave / change VOICING |
| A + UP/DOWN | A note up or down a semitone |
| A | On NAME, type a name. On SAVE or LOAD, run it. On a `--` note, bring a note back |
| A + B | On a note, clear it |
| B + LEFT/RIGHT | Previous / next chord |
| B + UP/DOWN | Next / previous SOUND, even while the chord rings |
| D-pad LEFT/RIGHT on KEYS | Move along the keys; **A** adds or removes that key |
| START | Hear the chord; START again stops it |

---

## 15. MODULATION Screen

The MODULATION screen (MODS) adds up to **4 modulation slots** per instrument. Each slot runs an envelope or LFO targeting a destination parameter — great for volume shapes, pitch vibrato, filter sweeps, and more.

Navigate here: **R+UP** from INSTRUMENT (column 3).

### Modulation types

| Type | Description |
|---|---|
| `---` | Off |
| AHD | One-shot envelope: Attack → Hold → Decay |
| ADSR | Envelope: Attack → Decay → Sustain → Release |
| DRUM | Percussive envelope: sharp peak → body hold → tail decay |
| LFO | Cyclic oscillator |
| TRIG | Envelope triggered by note, behaves like ADSR |

**Letting a note go (OFF).** Every ADSR and TRIG starts its release at the OFF, whatever its destination, from the level it has reached. For a slow build and a long fade, set ADSR on **VOL** with a high ATK and REL (`FF` is about 2.7 seconds at 120 BPM). On a synth, that VOL release takes the place of the synth's own; with REL at `00`, or no ADSR or TRIG on VOL, the synth plays its own release.

### Modulation destinations

| Dest | Affects |
|---|---|
| VOL | Amplitude |
| PAN | Stereo position |
| PITCH | Pitch in semitones |
| FINE | Fine pitch (same range as PITCH) |
| CUT | Filter cutoff |
| RES | Filter resonance |
| STA | Sample start point |
| MOD A | Depth of the next mod slot |
| MOD R | Speed of the next mod slot |
| MOD B | Both depth and speed of the next mod slot |

### Layout

The screen shows two mod slots side by side (MOD1+MOD2, then MOD3+MOD4).

**AHD parameters:** TYPE, DEST, AMT, ATK, HOLD, DEC

**ADSR / TRIG parameters:** TYPE, DEST, AMT, ATK, DEC, SUS, REL

**DRUM parameters:** TYPE, DEST, AMT, ATK (peak), HOLD (body), DEC

**LFO parameters:** TYPE, DEST, AMT, OSC, TRIG (trigger mode), FREQ

**LFO trigger modes:**
- FREE — runs on its own clock and never restarts
- RETG — starts the wave over on each new note
- HOLD — takes one value from the clock when the note starts and keeps it for the whole note
- ONCE — starts over on each new note, plays one cycle and stops there

**LFO shapes:** TRI, SIN, RMP+, RMP−, EXP+, EXP−, SQU+, SQU−, RND (jumps between random values), DRK (wanders)

### Mod-to-mod routing

When DEST is **MOD A**, **MOD R**, or **MOD B**, the slot modulates the next slot (circular: slot 4 → slot 1).

Example: MOD1 (LFO) with DEST=MOD A targeting MOD2 (AHD) — the LFO rhythmically swells the envelope depth.

> [!TIP]
> Mod-to-mod routing is **circular** — slot 4 targets slot 1. Plan your slot order before setting up complex chains: the modulator should always be a lower-numbered slot than its target, except for the wraparound case.

> [!TIP]
> **LFO RETG** mode resets the phase on every new note, giving a predictable and consistent modulation shape on each hit. Use **FREE** only when you want the LFO to drift independently of your notes — useful for slow pad movement but unpredictable on drums.

### Curve view

**SELECT + LEFT/RIGHT** changes the strip at the top from the oscilloscope to the shape of the slot the cursor
is in: its envelope or its LFO wave. While a note of this instrument plays, a dot rides the curve.

### Controls

| Input | Action |
|---|---|
| D-pad UP/DOWN | Move between parameters |
| D-pad LEFT/RIGHT | Switch between paired slots (MOD1↔MOD2 or MOD3↔MOD4) |
| A + LEFT/RIGHT | Edit value |
| A + UP/DOWN | Edit value (large step) |
| A + B | Reset to default |
| B + LEFT/RIGHT | Previous / next instrument |
| B + UP/DOWN | Jump 16 instruments |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope or the slot's curve |

---

## 16. MIXER Screen

The MIXER screen shows all 8 tracks, the two effect returns and the master strip, each with a real-time dBFS peak meter. This is where you balance levels, set how loud the reverb and delay come back, and shape the whole mix.

Navigate here: **R+DOWN** from any Row 2 screen.

```
  T1   T2   T3   T4   T5   T6   T7   T8   MASTER
  ██   ██   ██   ██   ██   ██   ██   ██    ██
  FF   FF   FF   FF   FF   FF   FF   FF

  REV  DEL                          MIX  FF
  ██   ██                           EQ   --
  80   80                           OTT  00
                                    LIM  00
```

Each track strip shows a peak meter and a volume value (`00`–`FF`, `FF` = full level).

Under the tracks:
- **REV** and **DEL** — how loud the reverb and delay returns come back into the mix (`00`–`FF`)
- **MIX** — the master volume
- **EQ** — the master EQ slot; press A to open the EQ EDITOR
- **OTT** / **DUST** — depth of the master bus effect chosen on the EFFECTS screen
- **LIM** — how hard the mix is pushed into the final limiter (`00` = no push)
- **OUTPUT MAX** — the loudest moment since it was cleared: left, right, what reached the limiter, and the
  headroom left under it. Press **A** on MIX to clear it.

The master volume is applied to everything — the eight tracks **and** the reverb and delay
returns — so pulling MIX down takes the tails with it.

Both kinds of fader can also be moved from a phrase while the song plays: `VTR` writes the fader of the
track it is on, `VMV` writes the master (§23), and `AUS`/`AUF` fade either of them smoothly. The numbers
on this screen keep showing what you typed — they are where playback *starts*, and stopping puts the
faders back there.

### Volume scale

| Value | Level |
|---|---|
| `00` | Silent |
| `80` | About half (−6 dB) |
| `FF` | Full level (0 dB) — where every fader starts |

### Meter zones

| Color | Range |
|---|---|
| Red | ≥ 0 dBFS (clipping) |
| Yellow | −6 dBFS to 0 dBFS |
| Green | below −6 dBFS |

### How loud is my song

At the right of the MASTER heading:

| Reading | Means |
|---|---|
| `ST` | Short-term loudness in LUFS, the last 3 seconds. |
| `INT` | Loudness of everything since playback started, silent gaps left out (EBU R128). Play the whole song to read it. |
| `TP` | True peak in dBTP: the highest level between the samples too. It turns red above -1. |

The readings start again each time playback starts, and stay dimmed when you stop. An export says the same two numbers for the file: `EXPORTED: -14.6 LUFS, TP -1.2`.

The small line across the master meter marks -14 LUFS, what most streaming services play at. It is a guide, not a rule. To come closer, raise the quiet tracks and the MIX fader, then LIMITER a little at a time, and keep TP under -1.

The master column also has stereo send peak meters showing REV and DEL bus levels.

> [!WARNING]
> Red meters mean the master limiter is working hard. The output won't clip, but heavy limiting can colour the sound. Lower individual track volumes to give the limiter more headroom.

> [!TIP]
> Every fader starts at `FF`, which is full level — a fader can only turn a track down, never boost it. Balance by pulling the louder tracks down rather than looking for more on the quiet ones.

### Track rack

Under each fader are two effect slots, for everything the track plays: they come after its instruments (and their own
racks) and before its fader and its reverb and delay sends. `--` is an empty slot, a dim name one that is switched off.
Slot 1 plays into slot 2. The slots are in the new looks; in the earlier look they still sound but can't be edited.

| Input on a slot | Action |
|---|---|
| A + LEFT/RIGHT | Pick the effect: the ten of the instrument rack, and COMP |
| A + B | Empty the slot |
| R + B | Switch the slot on or off (on a fader R + B mutes) |
| A | Open **TRACK RACK**: every setting of the slot |

In TRACK RACK, UP/DOWN picks a row, LEFT/RIGHT the slot, A + arrows change the value, A + B gives the effect's own value
and B closes it. A on EFFECT switches the slot on or off.

**COMP** is a compressor for the whole track. THRESH is the level it starts at, RATIO how hard it works (1:1 to 20:1,
then LIMIT), ATTACK and RELEASE how fast it turns down and comes back, MAKEUP the level given back. The bar at the side
shows how far the track is turned down while the song plays (the full bar is 24 dB).

SOURCE is what COMP listens to: SELF, or another track (`T1`-`T8`). With another track, this one dips whenever that one
plays. The other track is heard before its own track rack, fader and mute, so a muted kick still ducks.

**DUCK** sets this up in one go. A on the row asks for the track and a style, A again fills in the COMP rows: PUMP comes
back over one beat at the song's tempo, SOFT is gentler, GATE is hard and short. Every row can still be changed.

Phrase commands `TK1`-`TK4` move the slots while the song plays. The racks are saved in the song and are in every
export, stems included. A stem of a ducked track is ducked too.

### Controls

| Input | Action |
|---|---|
| D-pad LEFT/RIGHT | Select track / column |
| D-pad UP/DOWN | Move between rows (track faders, the two effect slots, REV/DEL, MIX/EQ/OTT/LIM) |
| A + LEFT/RIGHT | Increase / decrease value by 1 |
| A + UP/DOWN | Increase / decrease value by 16 |
| A (on the master EQ cell) | Open EQ EDITOR. A + LEFT/RIGHT picks the EQ slot. |
| A (on REV or DEL) | Open the reverb's or the delay's settings. B closes them. |

---

## 17. EFFECTS Screen

The EFFECTS screen configures the global stereo send buses (reverb and delay) and selects the master bus effect.

Navigate here: **R+DOWN** from MIXER, or **R+DOWN** twice from any Row 2 screen.

### Reverb section

| Parameter | Description |
|---|---|
| *preset name* | The first line of the section. **A + D-pad** on the name walks the built-in presets, from **DEFAULT** through small rooms to long halls and plates. Landing on one sets every cell of the section except EQ. Turn a cell afterwards and a `*` appears in front of the name; `----` is a reverb set by hand that no built-in matches. **A + B** goes back to DEFAULT, the reverb a new project starts with. |
| SAVE / LOAD | To the right of the name. **SAVE** names the reverb and writes every cell of the section except EQ to `PocketTracker/Presets/Reverbs` as a `.ptr` file; **LOAD** reads one back, into this or any other project. |
| ALGO | Which reverb the cells below drive: **DEFAULT** (the original), **HALL** (a large space), **ROOM** (a small one), **PLATE** and **FOIL** (metal plates — they have no room, so they ignore SIZE and MOD). Turning it changes no other cell. |
| PRE | Pre-delay (`00`–`FF`) — a gap of up to 150 ms before the tail starts, so the sound stays in front of it. `00` starts it immediately. |
| SIZE | Size of the room (`00`–`FF`) — how far apart its walls are. A bigger room also makes the movement from MOD slower. It does not change how long the tail rings or how loud it is. |
| DCAY | Length of the reverb tail (`00`–`FF`), from about half a second to about twenty-five, whatever the room. `FF` is a tail that never ends. The level stays where it is as you turn it. |
| WIDE | Stereo width of the return (`00`–`FF`). `00` is mono, `80` leaves the image as the reverb makes it, `FF` pushes it to the sides. The level does not change with it. |
| DAMP | Brightness of the tail (`00`–`FF`). `00` is dark, `FF` keeps the highs. |
| MOD | Movement in the tail (`00`–`FF`). Higher makes the tail drift in pitch; `00` holds it still, which is bright and metallic. |
| EQ | Press A to open the EQ EDITOR for the reverb return. |

The reverb return volume is set on the MIXER screen (REV row in master column).

### Delay section

| Parameter | Description |
|---|---|
| *preset name* | The first line of the section. **A + D-pad** on the name walks the built-in presets, from **DIGITAL** (a clean echo) to dub and endless repeats. Landing on one sets every cell of the section except EQ. Turn a cell afterwards and a `*` appears in front of the name; `----` is a delay set by hand that no built-in matches. **A + B** goes back to DIGITAL, the delay a new project starts with. |
| SAVE / LOAD | To the right of the name. **SAVE** names the delay and writes every cell of the section except EQ — TIME and its sync, FDBK and REV included — to `PocketTracker/Presets/Delays` as a `.ptd` file; **LOAD** reads one back, into this or any other project. |
| PONG | Repeats alternate left and right instead of echoing on their own side (`ON` / `OFF`). |
| TIME | Delay time. **SYNC off:** free time `00`–`FF` spans 0 to 2 seconds. **SYNC on:** `00`–`0B` selects a BPM-locked subdivision (1/1 … 1/16.). Press **A** on this row to switch between the two. Changing it while the delay is sounding slides the repeats into the new time and bends their pitch on the way, the way a tape delay does; `TIM` (§23) writes the same time from a phrase or a table. |
| TONE | How bright the repeats stay (`00`–`FF`). Lower darkens each repeat more than the one before it; `FF` leaves them untouched. |
| FDBK | Feedback amount (`00`–`FF`). Higher = more repeats. From about `E0` the repeats stop fading and the delay begins to sing: around `F0` they hang almost forever, and above it they bloom into a steady tone that keeps going after the input stops. Turn WOBL up to make that tone drift. |
| WOBL | How far the tape speed drifts (`00`–`FF`), bending the pitch of the repeats. `00` holds them steady. |
| REV | Amount of delay output sent into the reverb bus (`00`–`FF`). Delay is processed before reverb, so this cross-routing is zero-latency. |
| EQ | Press A to open the EQ EDITOR for the delay return. |

> [!NOTE]
> **PONG places the repeats itself**, so it ignores where the instrument is panned — the bounce is
> always left, right, left. With PONG off, an echo stays on the side its instrument sits on.

The delay return volume is set on the MIXER screen (DEL row in master column).

> [!TIP]
> Setting **Delay REV** above `00` feeds the delay output into the reverb — this creates a "delay into reverb" effect popular in ambient, dub, and post-rock music. Start around `40` and adjust to taste.

> [!WARNING]
> **FDBK** values near `FF` make the delay self-oscillate: the tone holds at a steady level of its own and does not stop when you stop playing. Pull FDBK back below `E0` to end it. Start around `60`–`80` and increase carefully while listening to the master meter.

### Master bus

| Parameter | Description |
|---|---|
| FX | Select master bus effect: OTT (3-band compressor) or DUST (lo-fi chain). |
| DEPTH | Wet/dry depth of the selected effect (`00` = bypass, `FF` = full). |

Per-instrument effects (filter, drive, crush) are set on the INSTRUMENT screen.

---

## 18. EQ EDITOR

The EQ EDITOR is a full-screen overlay that opens when you press **A** on an EQ cell in the INSTRUMENT, INST.POOL, MIXER, EFFECTS, or SAMPLE EDITOR (EQ-effect slot) screens.

It applies a 3-band parametric equalizer (biquad filter, per the Audio EQ Cookbook). A real-time spectrum analyzer (KissFFT, ~20 fps) shows the signal relevant to the current EQ context — instrument output when opened from INSTRUMENT, delay bus from EFFECTS delay, reverb bus from EFFECTS reverb, or master bus from MIXER/master — with the computed frequency response curve overlaid.

### Layout

- **Top row** — EQ slot, calling context, hint
- **Center** — real-time spectrum + frequency response curve
- **Bottom third** — 3-column band editor (one column per band)

Each band has 4 parameters: TYPE, FREQ, GAIN, Q.

### Parameters

| Param | Range | Unit | Notes |
|---|---|---|---|
| TYPE | — | — | Band shape (see table below). |
| FREQ | `00`–`FF` | 20 Hz – 20 kHz (log) | A single A+LEFT/RIGHT step always changes the displayed Hz. |
| GAIN | `00`–`F0` | **−12.0 … +12.0 dB** | Small step **0.1 dB**, large step **1.0 dB**. `0.0 dB` is the default. |
| Q | `00`–`FF` | 0.1 – 10.0 (log) | Bandwidth; higher = narrower. |

### Band types

| Type | Description |
|---|---|
| OFF | Bypass this band |
| LOSHELF | Lift or cut everything below FREQ |
| LOWCUT | Remove everything below FREQ (high-pass) |
| BELL | Lift or cut around FREQ, as wide as Q |
| HISHELF | Lift or cut everything above FREQ |
| HICUT | Remove everything above FREQ (low-pass) |

### Controls

| Input | Action |
|---|---|
| D-pad LEFT/RIGHT | Switch between bands (1–3) |
| D-pad UP/DOWN | Move between parameters (TYPE, FREQ, GAIN, Q) |
| A + LEFT/RIGHT | Edit value (small step — GAIN: ±0.1 dB) |
| A + UP/DOWN | Edit value (large step — GAIN: ±1.0 dB) |
| A + B | Reset parameter to default (FREQ mid · GAIN 0 dB · Q mid) |
| B + LEFT/RIGHT | Switch EQ preset slot (the slot shown in the top row) |
| B | Close EQ EDITOR and apply changes |


---

## 19. PROJECT Screen

The PROJECT screen contains global settings and file operations.

Navigate here: **R+UP** from SONG or CHAIN.

### Settings

| Parameter | Description |
|---|---|
| NAME | Project name. A opens the keyboard overlay to type it. |
| TEMPO | BPM. TPO in a phrase changes the tempo while playing; this row keeps the song's own. |
| TEMPO — TAP | Press RIGHT from the tempo value to reach **TAP**, then press A in time with the tempo you want and the number follows your taps. The first tap starts the count and each one after it refines the reading, so tap at least twice. Leave it alone for three seconds and the next press starts a fresh count. |
| TRANSPOSE | Global semitone offset applied to all tracks. |
| LIMITER | The master limiter that keeps the mix from clipping, chosen per song with A+LEFT/RIGHT. **CLEAN** looks 1.5 ms ahead, so loud bass and kicks stay clean; it moves both sides together, so the stereo image never shifts, and below its ceiling (−0.3 dB) it changes nothing. **CLASSIC** is the original limiter: it turns the mix down a little and adds a slight warm colour. New songs start on CLEAN; songs made before this setting existed open on CLASSIC and sound exactly as before. CLEAN's 1.5 ms is included in SETTINGS > LATENCY and in MIDI OFFSET AUTO, and exported files are lined up so they carry no extra delay. A CLEAN song can't be opened by older TrackWerk versions (they show `UPDATE TO OPEN`); switch it to CLASSIC to share it with them. |
| INTERP | How a sample is read when it plays at another pitch, chosen per song with A+LEFT/RIGHT. **NONE** takes the nearest frame: gritty, like old samplers. **LINEAR** is the original sound; it dulls a sample pitched down and lets harsh tones in when pitched up. **CUBIC** is clearer for little extra CPU. **SINC 8** is clearer still. **SINC 8 LP** also filters out the harsh tones that appear when a sample is pitched well up. New songs start on SETTINGS > INTERP DEF (CUBIC from the factory); songs made before this setting existed open on LINEAR and sound exactly as before. The sampler's downsample effect keeps its own read, and SoundFont notes are read by their own player. On CUBIC and above the instrument DRIVE (and the `DRV` command) also runs at double rate, so high notes through heavy drive stay clean instead of growing harsh, out-of-tune tones; on LINEAR and NONE it is the original drive. The sample editor's DRIVE always uses the cleaner version. A song on any mode but LINEAR can't be opened by older TrackWerk versions. |

### File operations

| Row | Action |
|---|---|
| SAVE | Save the song as `<NAME>.twx`. A song opened from a file saves back into that file's folder; a new, recovered or imported song goes to `Projects/`. If that folder can't be written (read-only, or no permission on Android) it saves in `Projects/` and says `FOLDER READ-ONLY: SAVED IN PROJECTS`. If that file belongs to another song (two songs with the same name), choose REPLACE, NEW COPY (`<NAME>_2`) or CANCEL; the cursor starts on CANCEL. Whatever SAVE replaces is first kept in `<home>/Backups/<NAME>_bak1.twx` (the last five versions: `_bak1` is the newest); to go back, copy one into `Projects/` and rename it. If the song's file is held by another program (OneDrive or a virus scanner on Windows), the file is left untouched and the song is saved beside it as `<NAME>-backup.twx`, with `FILE LOCKED: SAVED AS <NAME>-backup.twx`; load it from LOAD like any song. A later locked save never replaces that backup: it writes `<NAME>-backup-2.twx`, then `-backup-3`, and so on. |
| COPY | Save as: save the song under a new name and keep the old file. The keyboard opens on `<NAME>-COPY` (`-COPY-2`, `-COPY-3`… if that is taken too). START saves it beside the old file, and the copy becomes the open song: its NAME changes and the next SAVE writes to the copy. A name you type that is already in use asks `SONG EXISTS - OVERWRITE?` again; it is never numbered for you. SELECT + B cancels and nothing changes. |
| LOAD | Open file browser to load a project. With unsaved changes, **LOAD PROJECT?** asks first: A opens the browser, B keeps your work. A damaged song asks `FILE DAMAGED - REPAIR?` (see below). `.twx` songs, `.zip` song bundles and M8 `.m8s` files are listed (see *Opening a zip*). |
| COLLECT | Copy the song and every sample and SoundFont it plays. A asks **FOLDER** or **ZIP** (LEFT/RIGHT, A); the cursor starts on your last answer. FOLDER writes `<home>/Songs/ProjectName/`; ZIP writes `<home>/Songs/ProjectName.zip` (see *Share a song as one zip*). If it is already there, choose REPLACE, NEW COPY (`ProjectName_2`) or CANCEL. Two different samples with the same file name are both kept, the second as `kick_2.wav`. |
| EXPORT — MIX | Open the RENDER panel, set to a stereo WAV (offline, faster than real-time). |
| EXPORT — STEMS | Open the RENDER panel, set to one stereo WAV stem per active track, plus reverb and delay send returns. |
| EXPORT — MIDI | Write the song as a Standard MIDI File to `Renders/ProjectName_0001.mid` at once (no panel): tempo, one MIDI track per audible track on its own channel, notes with the chain and project transpose, the step volume as velocity and the project swing. The tracker's effect commands, grooves and sounds are not in the file; the message says so when steps had effects. |
| CLEAN SEQ | Remove unused chains and phrases (with confirmation dialog). |
| CLEAN INST | Remove unused instruments (with confirmation dialog). |
| COMPACT — DUPS | Merge identical phrases, then identical chains, into the lowest-numbered copy, so the pools have room again and the song sounds the same. A box shows the count first, for example `MERGE: 12 PHRASES, 3 CHAINS` (A merges, B cancels); with nothing to merge it says `NO DUPLICATES`. Phrases must match in every step: note, volume, instrument and all commands (on or off); chains must name the same phrases with the same transposes. A phrase holding `PRB` or `NTH` is never merged (their results depend on the phrase number), and the phrase and chain you last had open keep their numbers. SELECT+UP on SONG, CHAIN or TABLE undoes the whole merge. |
| COMPACT — FILE | Cleaning files: moves audio that no song or preset uses to the trash. It looks in `Samples/Recordings`, `Recordings`, `Samples/Resampled`, `Samples/Loops` and the open song's own folder. The box shows the count and size first, for example `UNUSED: 23 FILES, 412 MB` (A moves them, B cancels). A file named by any song or preset, the autosave or the open song counts as used; if one song or preset cannot be read, nothing is moved and its name is shown. |
| SETTINGS | Open the SETTINGS screen (press A). |
| MIDI | Open the MIDI screen (press A) — see [section 22](#22-midi-screen). |

**Share a song as one zip.** COLLECT > ZIP writes one file holding the song, `samples/` and `CREDITS.txt`, laid out like a collected folder, so unzipping it by hand gives a working song folder. It holds the song as it is on screen. The files are stored without compression.

**Opening a zip.** LOAD a `.zip` and its song plays at once; the zip is never changed. Zips from other tools work if they hold exactly one `.twx` (otherwise `NO SONG IN ZIP` or `SEVERAL SONGS IN ZIP: UNPACK IT FIRST`). The first **SAVE** makes a normal folder, `Songs/ProjectName/`, with the samples in it, including anything recorded or edited since the zip was opened. A zip with unsafe file names, more than 4096 files or more than 2 GB unpacked is refused (`ZIP REFUSED: …`).

**Credits for found sounds.** When the song plays a sample taken from Studio > Sources, EXPORT and COLLECT also write a credits file: `<name>-CREDITS.txt` beside a mix or in the stems folder, and `CREDITS.txt` in the collected song folder. It lists each found sound with its creator, licence and links, then the sounds that are not cleared for a release. It is a reading aid; the licence page it links to is what counts.

A song whose files have gone missing from their own folders plays the copies in its `Songs/` folder, and a collected song whose copies are gone plays the originals.

**Damaged songs.** A song file with values the app cannot use (a tempo outside 20..999, an instrument number outside 00..7F, a phrase shorter than 16 steps, a groove step outside -1..255) is not loaded straight away: the box `FILE DAMAGED - REPAIR?` opens.

- **A** repairs it and loads it: each bad value is set to the nearest allowed value (short phrases get empty steps, instrument numbers follow their position). The status shows how many values were fixed (`REPAIRED: 1 FIX`, `REPAIRED: 4 FIXES`), and `trackwerk-log.txt` lists each one. The song comes in **unsaved**: the file on the card is still the damaged one, and the first SAVE asks `SONG EXISTS - OVERWRITE?` before writing over it.
- **B** leaves it alone: `LOAD FAILED: FILE DAMAGED`, and the song that was open stays exactly as it was, unsaved changes included.

A file that is not a readable song at all (not valid JSON) can't be repaired and only shows `LOAD FAILED: FILE DAMAGED`. The same box appears when RESUME finds a damaged recovery file (see SETTINGS → RESUME): A brings the work back repaired and unsaved; B starts a new empty song and deletes the recovery file, so the question doesn't come back at every launch. Samples, SoundFonts and M8 songs are never repaired.

**Songs from a newer TrackWerk.** A song saved by a newer TrackWerk that holds things this version doesn't know is not loaded, because saving it here would lose them. The status says `MADE WITH TRACKWERK 1.3.0 - UPDATE TO OPEN` (the version that saved it), or `MADE WITH A NEWER TRACKWERK` when the file doesn't say. The open song stays as it was, and the file is never changed. Update TrackWerk to open it. The same happens to a recovery file from a newer TrackWerk at RESUME: it isn't loaded and isn't deleted.

WAV exports are saved to `<home>/Renders/` — `<home>` being PocketTracker's home folder (section 2) — with auto-incremented filenames (`ProjectName_0001.wav`). Stems are written to a per-project subfolder — `Renders/ProjectName/ProjectName_1.wav`, `_2.wav`, … — plus `_reverb.wav` / `_delay.wav` when those sends are in use.

### The RENDER panel

Either EXPORT button opens the same panel; which one you pressed is what decides whether you get a
stereo mix or a set of stems.

| Row | What it does |
|---|---|
| SONG START | The first song row of the export. |
| SONG END | The last song row, or **AUTO** — run to the end of the part SONG START is in. A+LEFT below SONG START's number returns to AUTO. |
| REPEAT | How many times the chosen rows are played into the file, `x2`–`x16`, or **OFF** for once. A+LEFT below `x2` returns to OFF. |
| RENDER | Press **A** to write the file. The percentage appears on this row while it runs. |

| Control | Action |
|---|---|
| D-pad UP/DOWN | Move between rows |
| A + LEFT/RIGHT | Change the value by one |
| A + UP/DOWN | Change SONG START / SONG END by 16 rows |
| R + UP/DOWN | Move the whole range to the previous or next part of the song |
| B | Close the panel |

A **part** is a run of song rows with a fully empty row above and below it — the same blocks playback
loops (section 6). Since each part loops on its own, a project can hold several unrelated sketches;
this panel is how you export one of them without the others.

> [!TIP]
> REPEAT plays the rows through again in a single pass rather than joining several files, so the
> reverb tail, the delay repeats and any tables carry across each repeat with no seam.

> [!WARNING]
> **CLEAN SEQ** and **CLEAN INST** are **permanent** — there is no undo. Save your project before running them, in case you remove something you still needed. **DUPS** can be undone.

> [!TIP]
> **EXPORT → MIX** renders faster than real-time. A 3-minute song typically exports in a few seconds. The status line shows the output filename when done.

---

## 20. SETTINGS Screen

The SETTINGS screen is opened from the PROJECT screen (cursor on SETTINGS row, press A). Press **B** to return to PROJECT.

The rows stand in six sections: SCREEN, SOUND, EDITING, LOOK, FILES and HELP. A name too long for its row
(a sound driver, a theme) scrolls while the cursor is on it, unless MOTION is OFF.

All value rows are edited with **A + D-pad**. A single **A** press is reserved for the four action rows: APPEARANCE (opens the Appearance page), THEME (opens the editor), EXTRA SYNTHS (opens the list) and TEMPLATE (SAVE / CLEAR).

| Setting | Options | Description |
|---|---|---|
| LAYOUT | PORTRAIT (+ SKIN) | On a touchscreen device the app lays itself out as the portrait device skin, and the row's real control is the **SKIN** column beside it: **NORM** (beige casing, dark labels), **DARK** (slate casing, white labels) or **TRNS** (no casing at all — see-through keys and labels drawn in your theme's colours, with the tracker across the full width of the screen). SKIN works in the CLASSIC look; a theme such as LINE colours the buttons itself. PocketTracker picks portrait, landscape or fullscreen for you from the screen shape and from whether it finds physical buttons; a mode column appears only on a device that has both a touchscreen and a controller (see below). |
| TOUCH BTNS | AUTO / ALWAYS / OFF | The on-screen buttons, on a touchscreen. **AUTO** shows them when no controller is connected (the default). **ALWAYS** shows them even with a controller, so you can use both together. **OFF** never shows them; a **two-finger tap** anywhere then shows them, and another hides them again. On a device with a controller, the LAYOUT row's PORTRAIT is the same as ALWAYS and FULL the same as AUTO. Touchscreens only. |
| SCREEN | 4:3 / 16:9 | The picture's shape. **4:3** (the default) is the classic 640×480 picture. **16:9** fills a wide screen; see *Wide mode* below. The change applies the next time the app starts: until then the row shows `RESTART TO APPLY`. |
| SCALING | INT / SHARP / BILINEAR | How the picture is enlarged to your screen, crispest to softest. **INT** enlarges by whole steps only: perfectly crisp, but on a screen that isn't a whole multiple of 640×480 (a 960×544 RG505, a 1280×720 handheld) it stays small with wide borders. **SHARP** (the default for new installs) fills the screen like BILINEAR and stays nearly as crisp as INT: it enlarges by a whole step first, then shrinks smoothly to fit. **BILINEAR** fills the screen but looks soft. If a device's graphics can't do SHARP, the row shows `SHARP (BILINEAR)` and the app uses BILINEAR. An older install keeps its choice: INT stays INT, BILINEAR stays BILINEAR. |
| FRAME RATE | AUTO / 60 / 30 | How often the screen is redrawn. **AUTO** (the default) draws 30 pictures a second while a song plays on Linux handhelds and on slower Android devices (fewer than 4 fast cores), and at the screen's own rate everywhere else. **60** always uses the screen's own rate (a 120 Hz screen keeps 120). **30** never draws more than 30, which leaves more CPU for the sound on small devices. A button press is drawn at once. |
| AUDIO OUT | SYSTEM / an ASIO driver | **Windows only.** Where the sound goes. **SYSTEM** plays through Windows' own output. Picking an installed ASIO driver (your audio interface's, or ASIO4ALL) plays straight to it, with much less delay between a press and the sound. The switch happens at once; the buffer size is set in the driver's own control panel. A driver usually takes the interface for itself, so other programs may go quiet on it while PocketTracker plays. If the driver cannot be opened — another program holds it, or the interface is unplugged — the app keeps playing through the previous output and says why. Unplugged while playing, it moves to **SYSTEM** (AUDIO OUT LOST) and goes back to the interface when it is plugged in again. |
| LATENCY | read only | The delay from a key press to the sound, at best, in milliseconds: the audio buffer the output plays through, plus 1.5 ms on a song with LIMITER CLEAN. It reads `>= 10.7 MS` when the system tells only the app's own buffer (the real delay is then a little longer), and `-` before the output has opened. The buffer size is the main lever: smaller is faster but may crackle; on Windows an ASIO driver is fastest. The cursor can stop on it for its **SELECT** help; nothing changes it here. |
| INTERP DEF | NONE / LINEAR / CUBIC / SINC 8 / SINC 8 LP | The sample quality a **new** song starts with: its PROJECT > INTERP (see §19). CUBIC from the factory. It never changes a song you open or have saved; each song keeps its own. |
| INTERP MAX | NONE … SINC 8 LP | The best sample quality this device plays live. A song asking for more plays at this mode, keeps its own setting, and the status line says `INTERP LIMITED TO <mode>`. Higher modes cost more CPU: lower this if the audio crackles. Exports, stems and resample always use the song's own mode, so a file sounds the same from any device. SINC 8 LP (every mode) from the factory, CUBIC on the handhelds. |
| VOICE MODE | MONO / POLY | `MONO` (the factory setting) plays one note at a time per track, as on the M8. `POLY` lets notes overlap: [notes that ring on](#notes-that-ring-on) (NNA), and a [chord command](#chd-xy--chord) on a synth plays every note of the chord, each on a voice of its own. Every extra note costs as much CPU as one more track with that synth. Typing a chord command on such a synth in MONO asks to switch: **A** switches, **B** puts the old command back; choosing an NNA asks the same way. Samples and synths with a chord engine play whole chords in both. Exports always use POLY, so a file has the full chords on any device. |
| BTN SOUND | ON / OFF (+ VOL) | Play a click sound on button press. The **VOL** sub-column to its right sets click volume (`00`–`FF`). |
| BTN VIBRO | ON / OFF (+ POW) | Haptic feedback on button press (where supported). The **POW** sub-column to its right sets vibration intensity (`00`–`FF`). |
| METRONOME | ON / OFF (+ VOL) | A click on every beat — one per four phrase steps — for as long as the song is playing, with an accent on the first beat of each bar. The **VOL** sub-column sets how loud it is (`00`–`FF`). You hear it while you work; it is never written into an exported WAV. |
| KB INSERT | BEFORE / AFTER | Where the QWERTY keyboard inserts characters in name fields. |
| CURSOR | REMEMBER / REFRESH | Whether cursor position is preserved when switching between screens. |
| NAV | POOL / SONG | What B + D-pad walks. **SONG** (the default) walks the arrangement: the cursor is a song cell, and the chain and phrase on screen are the ones that cell holds. **POOL** steps through the 00–FF chain and phrase pools instead, which is what earlier versions did — see §5.4. |
| FOLDER | REMEMBER / REFRESH | With REMEMBER, a sample load reopens at the folder you last loaded a sample from, for as long as the app is running. With REFRESH it always starts at the default (or at whatever `config.json` names — see section 27). |
| NOTE PREV | ON / OFF | On the PHRASE screen, play the note under the cursor for as long as you hold **A** — when you insert it, change it with A + D-pad, or just hold A on it. Not in selection mode, and not while playing. |
| VISUALIZER | SCOPE … RIDGE (23 styles) | Visualizer style for the top bar and the VI screen (see §3 for descriptions). |
| HELP | NO HINT / QUICK / DETAIL | What a tap of **SELECT** shows: three lines in the visualizer strip (QUICK, and NO HINT, which also hides the SELECT HELP cue), or a full help screen (DETAIL) (see §5.2, *Help on SELECT*). |
| APPEARANCE | PALETTE / FONT > | Press **A** to open the Appearance page. **B** returns to SETTINGS. |
| MOTION | OFF / CALM / SHOW | **OFF**: nothing moves but data (meters, scope, the playing row). **CALM** (default): short moves that show what changed: the cursor glides, a list slides, a new page is pushed in from the side you moved to. **SHOW**: also the Scene animations, the intro at start and the demo when the app is left alone. |
| THEME | theme name > | Shows the theme and palette in use. Press A to open the theme picker (see [The theme picker](#the-theme-picker)). |
| EXTRA SYNTHS | n ADDED > | Press **A** for the synths kept out of the Studio's picker, to add or remove them (see *Extra synths* in the Studio appendix). |
| TEMPLATE | SAVE / CLEAR | SAVE stores the current project as a template for new projects. CLEAR removes the saved template. |
| ABXY | AUTO / XBOX / NINTENDO | Which face button your controller has **printed** A. Appears only while a controller is attached. **AUTO** trusts the controller and is right for a handheld's built-in pad and for a real Switch pad. Use **NINTENDO** if A is the right-hand button but the app reads it as B - common with 8BitDo pads in XInput mode, which report themselves as Xbox controllers. **XBOX** = A is the bottom button. Keyboard keys are never affected. |
| RESUME | ASK / AUTO | What happens to unsaved work after the app is killed in the background. **ASK** shows a "RECOVER WORK?" prompt on the next launch; **AUTO** silently restores the autosave (a damaged recovery file asks `FILE DAMAGED - REPAIR?` in both cases) (use on ROMs that kill the app when backgrounded, e.g. Miyoo Flip / Ayaneo). |

Layout and scaling mode are persisted across app restarts. The auto-detected layout on startup depends on whether physical gamepad buttons are detected.

**Phone held upright with a clip-on controller:** when a phone is in portrait and a physical
controller is attached, PocketTracker moves the tracker into the upper half of the screen instead
of centring it, so a grip like the GameSir Pocket Taco or the 8BitDo FlipPad does not cover it.
Unclip the controller or turn the phone and it centres again.

**Keeping the on-screen buttons with a controller attached:** attaching a controller normally turns
the on-screen buttons off. On a device that has both, the LAYOUT row offers **FULL** (no on-screen
buttons) and **PORTRAIT** (keep them), so you can use the touchscreen and the controller together.
BTN SOUND and BTN VIBRO appear only while the on-screen buttons are actually shown.

### The theme picker

**SETTINGS → THEME → A.** Six themes, each drawing every screen its own way: LINE, TILES, FIELD, POCKET, DESKTOP and
TRANSIT. The six small pictures are your own song. The change shows at once: the screen is the preview.

| Input | Action |
|---|---|
| D-pad on the pictures | Try a theme. DOWN goes on to the rows, UP goes to the last row |
| UP/DOWN on the rows | Move between the rows |
| LEFT/RIGHT on a row | Change its value |
| A | Keep what you see. On COLOURS and EARLIER THEMES: open them |
| B | Undo everything since you opened the picker |

| Row | What it does |
|---|---|
| PALETTE | 35 sets of colours, one colour for each track. A palette brings its own font, and choosing one drops the font and colours you changed in this theme. |
| FONT | The letters, with any palette. COMES WITH THE PALETTE uses the palette's own. |
| SIZE | X1, X1.5 or X2: letters, boxes and gaps together, in every theme. See *A larger page* below. |
| SIDEBAR | The tempo and the tracks at the LEFT or the RIGHT. |
| BACKGROUND | NONE or one of eight faint patterns on the bare background. It never runs behind a panel or a cell. |
| COLOURS | The 13 colours one by one, as red, green and blue (00 to FF): **A + LEFT/RIGHT** by 1, **A + UP/DOWN** by 10 hex. RANDOM makes a new set that is always readable; SAVE and LOAD use `.ptt` files, those of earlier versions too. |
| EARLIER THEMES | The looks from before these six, with their own THEME EDITOR (chapter 21). To come back, open THEME again and pick a picture. |

Each theme remembers its own palette, font, side, background and colours; SIZE is one for all. The song never changes with
the look.

#### A larger page

At X1.5 and X2 a screen shows fewer rows, tracks and effects at a time and follows the cursor, one whole row or column at
a time. Everything stays reachable with the D-pad.

- **A small tab with an arrow** says that more lies that way: `7 >` is track 7 at the right, `A v` is row A under the last
  one. No tab, nothing more that way.
- Row numbers, note, volume and instrument stay while the effects move.
- **The sidebar** is narrow: the eight tracks around the cursor with the note each one plays, the screen letters, the tempo.
- The bottom line shows the message, the clipboard or the selection; at X1.5 also the keys.
- While the song plays the page stays where the cursor is.
- The quick help shows what fits; A opens the whole text, which scrolls.
- Start-up, the idle pictures, VISUALIZER and the help pages inside Studio stay at X1.

#### What moves with the new themes

- **Scroll tabs** - a small filled tab with a number and an arrow says that a list goes on that way, and which row comes
  next. No tab, nothing more.
- **SETTINGS, PROJECT and the file browser** keep the sidebar. The row under the cursor has a filled value; a message
  stands on the bottom line.
- **SAMPLE EDITOR** uses the full width. The slices' numbers stand over the wave, the one in hand filled. A bar under a
  value shows where it is in its range. Zoomed in, the thin bar under the wave shows which part of the sample you see.
- **The sound browser** (Studio, PRESET) uses the full width: the kinds at the left (LEFT/RIGHT), then each sound with its
  star, its family and its type. Hold **L** to hear the sound under the cursor; its wave is drawn at the bottom.

The help, the Studio's own pages and a few boxes (EQ, effect list, pool lists) keep the earlier look for now.

### Appearance and Scenes

This page is for the earlier themes (SETTINGS → THEME → EARLIER THEMES). Of its choices only the typeface and Motion still
show with one of the six new themes, and the typeface only on the screens that keep the earlier look.


The Appearance page has four rows:

| Row | What it does |
|---|---|
| Design collection | **A** opens SCENE PRESETS: 40 complete looks (colours, material, lettering) in ten families of four: UNSCII, ASCII, DOS, TERM, ANSI, RASTER, INTRO, VECTOR, DAYLIGHT and HARDWARE. LEFT/RIGHT changes the family, UP/DOWN the look, **A** applies, **B** goes back. **A + LEFT/RIGHT** on this row steps through the built-in palettes instead. |
| Material | The surface texture behind panels (18 choices). |
| Typeface | The lettering of the grid, Studio, browser and sample editor: CLASSIC and 16 others. It does not change the palette. |
| Motion | OFF / CALM / SHOW, the same setting as SETTINGS → MOTION. |

The DAYLIGHT family (NEWSPRINT, SUNNY LCD, WHITE PRINT, HIGH CONTRAST) has light backgrounds for a screen used outdoors. CORAL CONSOLE, CREAM KEYS and CORAL OLED are calm, warm dark themes with cream text and a coral accent; CORAL DAY is their light version. A design choice never changes the song. THEME still opens the THEME EDITOR for single colours.

### Wide mode (16:9)

SETTINGS → SCREEN → **16:9** makes the picture 854×480 instead of 640×480, so it fills a wide screen
(RG505, Odin, TrimUI Smart Pro, laptops, tablets) at the same text size. Restart the app after
changing it.

- **What moves:** the side panel (BPM, track meters, screen map) goes to the right edge, the
  visualizer band stretches across the whole width, and dialogs open in the middle. The editors stay
  where they are, right beside the side panel, and the extra space is always on the editor's right.
  A scene that puts the side panel on the left keeps that order: side panel, editor, extra space.
- **PHRASE** shows, beside the phrase, the note each of the other seven tracks plays on the same step,
  greyed, with `---` where nothing plays. It only shows, the cursor never goes there, and it needs
  NAV = SONG (with NAV = POOL there is no song row to line up with, so every step shows `---`).
- **The file browser** lists two columns of 19 files: down the left, then down the right. LEFT and
  RIGHT jump to the file beside you, and the list moves a whole column at a time.
- **The sample editor's** rows all span the full width: the wave, the row above it and the page.
- **SONG** shows, beside the song, the chain under the cursor: its phrases (PH) and transposes (TSP).
  **CHAIN** shows the phrase under the cursor: its notes, volumes and instruments. Both only show; the
  cursor never goes there, and they make way when the 16-track version needs the space.
- **INSTRUMENT** starts beside the side panel like the other editors. The Studio and the scene
  picker sit in the middle. The scene picker's preview
  shows the wide layout.
- **On Android** wide mode is always landscape, whichever way you hold the phone. The on-screen
  buttons are drawn over the edges of the picture, partly see-through, and solid while you press
  them. TOUCH BTNS = OFF hides them; a two-finger tap brings them back.
- **On Windows and Linux** the window opens at 16:9 (1708×960 on a 1080p screen) and can be resized
  freely; the picture keeps its shape, with bars where the window has another one.

Everything can still be reached in 4:3; wide mode only adds room.

**Not every row is on every device.** LAYOUT, TOUCH BTNS, BTN SOUND and BTN VIBRO configure a touchscreen and its
virtual buttons, so they appear on Android and not on the Windows, Linux or handheld builds — where
there are no on-screen buttons to sound, shake or lay out. The rest are the same everywhere. A row
that would configure nothing is not shown rather than shown and inert.

> [!TIP]
> **NOTE PREV** is especially useful when building melodies — you can hear each note as you place it without needing to start playback.

---

## 21. THEME EDITOR

The THEME EDITOR lets you customize the entire color scheme of the app, or switch between built-in themes. It belongs to the earlier themes: open it from SETTINGS → THEME → EARLIER THEMES → A.

Press **B** to close and return to SETTINGS. All color changes apply immediately so you can see them live.

### Row 0 — THEME (built-in selection + SAVE/LOAD)

The top row lets you cycle through built-in themes and save or load custom themes.

| Cursor position (channel) | Action |
|---|---|
| 0 — theme name | A+LEFT/RIGHT to cycle built-in themes: CLASSIC, AMBER, BLUE, MONO, BUBBLEGUM, BLUE OLED, AMBER OLED, CORAL CONSOLE, CREAM KEYS, CORAL OLED, CORAL DAY and the rest |
| 1 — SAVE | Press A to save the current theme to a `.ptt` file |
| 2 — LOAD | Press A to load a theme from a `.ptt` file |

Move between positions with D-pad LEFT/RIGHT.

### Rows 1–19 — Color parameters

Each row edits one color in the theme. The color preview swatch is shown on the right. Cursor moves between **R**, **G**, **B** channels with D-pad LEFT/RIGHT.

| Label | What it colors |
|---|---|
| BACKGROUND | Module fill and default row background; also the text inside the cursor's block |
| ROW 4TH | Beat-accent rows (every 4th step); also the text inside a selected cell |
| ROW CURSOR | The palette's accent. The block behind the cell the cursor is on (or the whole row on list screens such as SETTINGS), every row number and column heading that marks where the cursor is, the EQ EDITOR's response curve, and the frame around a selected mixer meter |
| ROW SELECT | The selected cells during copy/paste |
| TXT TITLE | Screen header text (e.g., "PHRASE", "INSTRUMENT") |
| TXT PARAM | Inactive parameter labels |
| TXT VALUE | Inactive parameter values |
| TXT EMPTY | Empty / placeholder cells |
| TXT PLAY | The `>` playback marker |
| VIZ BG | Visualizer background |
| VIZ LINE | Visualizer center line |
| VIZ WAVE | Waveform / bar fill color |
| MTR BG | Meter background |
| MTR LOW | Meter green zone (below −6 dBFS) |
| MTR MID | Meter yellow zone (−6 to 0 dBFS) |
| MTR HIGH | Meter red zone (≥ 0 dBFS) |
| EQ FILL | Shading under the EQ EDITOR's spectrum curve |
| EQ BORDER | The EQ EDITOR's spectrum outline and its 0 dB line |
| EQ TXT | Frequency labels on the EQ EDITOR's spectrum |
| EQ BG | Background of the EQ EDITOR's spectrum panel |

ROW CURSOR and ROW SELECT are the two blocks text is read *against*, so pick them bright enough for BACKGROUND and ROW 4TH to show up on them. A theme file saved by an older version still loads, and keeps every color it named; the two rows that are no longer listed are simply not drawn any more.

### Controls

| Input | Action |
|---|---|
| D-pad UP/DOWN | Move between color rows |
| D-pad LEFT/RIGHT | Move between R / G / B channels (on color rows), or between theme name / SAVE / LOAD (on row 0) |
| A + LEFT/RIGHT | +1 / −1 to the selected channel |
| A + UP/DOWN | +16 / −16 to the selected channel |
| B | Close theme editor |

### Built-in themes

| Name | Character |
|---|---|
| CLASSIC | Dark background, green wave, cyan headers, yellow cursor — the default look |
| AMBER | Warm amber/orange tones, reminiscent of an old CRT monitor |
| BLUE | Cool blue tones throughout, from deep navy rows to a pale sky-blue header |
| MONO | Grayscale — pure black/white/grey, no color |
| CORAL CONSOLE | Warm graphite, cream text, coral cursor, apricot selection |
| CREAM KEYS | The same graphite with a cream cursor and coral titles |
| CORAL OLED | CORAL CONSOLE on true black, for OLED screens |
| CORAL DAY | Cream paper, dark ink and a deep coral cursor, for daylight |

---

## 22. MIDI Screen

PocketTracker can drive outside MIDI gear — notes, controllers, patch changes and a clock — and can
itself be played from a MIDI keyboard and steered from a controller's knobs. The MIDI screen is where
the two connections are chosen.

Open it from the PROJECT screen (cursor on the **MIDI >** row, press A). Press **B** to return.
**START** plays the song from here as well, so the timing rows can be set by ear.

| Row | Options | Description |
|---|---|---|
| OUTPUT | OFF / AUTO / a device | The device EXTERNAL instruments and the clock are sent to. **AUTO** takes the first device it finds, and takes it again when it is plugged back in. While nothing is open the row also says how many ports the system has. |
| INPUT | OFF / AUTO / a device | The keyboard or controller you play from. AUTO works the same way. |
| OFFSET | AUTO / −99 to +99 ms | Sends everything earlier (minus) or later (plus), so an outside synth — or a device this one follows — lines up with the app's own sound. **AUTO** works the number out from this device's sound delay and shows it. A + LEFT/RIGHT steps 1 ms, A + UP/DOWN steps 10; A + B goes back to AUTO. |
| SYNC OUT | ON / OFF | Sends a MIDI clock — 24 pulses per quarter note, with start and stop — so other gear follows the tempo. |
| SYNC IN | OFF / TEMPO / FULL | Follows another device's MIDI clock — see *Following another device* below. The row shows the tempo arriving, or NO CLOCK. |
| CTL CH | ALL / 01–16 | The channel mapped knobs are listened for on — see *Mapping knobs* below. |
| PROG CHG | ON / OFF | ON sends each EXTERNAL instrument's BANK and PROG ahead of its notes, so the device is on the right patch. |
| KEYS | MONO / POLY 2–8 | How many keys of a keyboard can sound at once — see *Playing from a keyboard* below. |
| VELOCITY | ON / OFF | ON: a harder key plays louder. OFF: every key plays at full strength. |
| MAPPING | — | Press A to open the list of mapped knobs. |
| PANIC | — | Press A to send all-notes-off, for a note left hanging on an outside synth. |
| TEST | CH 01–16 | Press A to send one short C-4 on the channel shown on the row (pick it with A + D-pad). The line under the rows says whether it went out. |

PROG CHG and the mapped knobs are saved with the project. The other rows describe your setup and stay
as they are from one project to the next.

### Sending to a MIDI device

Set an instrument's TYPE to **EXTERNAL** ([section 10](#10-instrument-screen)) and its notes go out of
the OUTPUT port instead of being played by the app. Each track holds one note at a time: a note ends at
the next note on its track, after the instrument's LEN, at a `KIL` or an `OFF`, or when playback stops.

| In the phrase | What is sent |
|---|---|
| A note | Note on, on the instrument's channel. Chain and project transpose, `PIT` and `ARP` move the note number |
| The V column, the instrument's VOL | The note's velocity |
| `VOL`, beside the note or on a later step | Controller 7 (volume) — ahead of the note it is written with |
| `PAN`, the instrument's PAN | Controller 10 (pan) |
| `REV` · `DEL` · `CUT` · `RES` · `LPF` · `HPF` · `BPF` · `DRV` · `CRU` · `LPO` | To another TrackWerk only, in a message other gear ignores: it plays them on that note as on its own, and its next note starts from its instrument again |
| `PSL` · `PBN` · `PVB` · `PVX` · `FIN` | Pitch bend, moving as the command moves the note, scaled to the instrument's BEND |
| `LEG` | The new note on before the old note off, so a mono synth glides; a slide as pitch bend |
| `MPG` · `MPB` · `CCA`–`CCD` | A program change, a pitch bend, and the instrument's four controller slots — see [section 23](#23-effects-reference) |

`VOL` lasts for its own note, as in the app's own sound: the next note sends the volume back to full.
To move an outside synth's filter or effects, give the instrument a CC A–D slot. Slices send nothing.

> [!NOTE]
> A pitch bend moves every note on its channel. Give each track that bends its own channel.

### Playing from a keyboard

With a keyboard on INPUT, its keys play the instrument you are working on: on the PHRASE screen, the
instrument of the note under the cursor; anywhere else, the one you last typed or picked. They sound on
the track the SONG cursor is on. A program change picks the instrument for its own channel instead —
program `05` plays instrument `05` — until you choose an instrument yourself.

**KEYS** sets how many can sound together. **MONO** is one note at a time, on that track. **POLY 2–8**
lets a chord spread over that many tracks, counted rightwards from the cursor's track; each key takes
the lowest one that is free, and when all are busy the oldest key gives way.

Letting go of a key ends its note the way the instrument does: through its ADSR release if it has one,
otherwise a short fade for a looped sample or a Studio synth that holds its note. A sample without a loop,
and a struck synth (drums, plucks, bells), ring out on their own.

The pitch wheel bends the notes by up to 2 semitones, or as far as the sender says — another
PocketTracker sends its BEND. Controllers 7, 10, 74, 71, 91 and 93 (volume, pan, cutoff, resonance,
reverb and delay) move the notes of their own channel, and that channel's next notes start where they
were left. Cutoff and resonance move a filter the instrument has switched on, as `CUT` and `RES` do.
Another PocketTracker's `REV`, `CUT` and the other commands above play on the note they came with,
from its first sound; the next note starts from the instrument again.

Keys are played, not recorded: nothing is written into the phrase.

### Following another device

With **SYNC IN** on, another device's MIDI clock leads — a drum machine, a DAW, or a second
PocketTracker with SYNC OUT on.

| SYNC IN | What follows |
|---|---|
| TEMPO | The tempo: the song plays at the other device's tempo, its steps on that device's beat. START and STOP stay this device's; START begins on the other device's next step. |
| FULL | The tempo, and the other device's start and stop: when it starts, the song plays from its top — or from the place the other device starts at — wherever the cursor is; when it stops, the song stops. |

`T>` shows the tempo the song plays at. The song's own TEMPO is not changed: a song started with no
clock coming in plays at its own tempo again. Under FULL, START and STOP on this device still work as
under TEMPO; STOP stops this device only.

> [!NOTE]
> The first note after the other device starts comes late by this device's sound delay, and the next
> few steps catch up: within a beat the two play together. A start partway into a song row begins each track at that
> point without replaying what came before it — a groove or `HOP` there, or a note still ringing.

### Mapping knobs

A knob or fader on a controller can move a value in the project. The quick way is to learn it: put the
cursor on the value — on MIXER, EFFECTS or INSTRUMENT — hold **R** on its own for half a second and turn
the knob. The status line names what the knob moves from now on. R held with another button, as when
R+D-pad switches screens, learns nothing.

| Group | What can be mapped |
|---|---|
| TRK | A track's fader |
| MIX | The master volume, the limiter, the OTT and DUST depth |
| REV | DCAY, DAMP, WET, SIZE, PRE, WIDE, MOD |
| DLY | TIME, FDBK, WET, TONE, WOBL, the send into the reverb |
| INS | An instrument's VOL, PAN, DETUNE, FREQ, RES, DRIVE, CRUSH, DWNSMPL, REV and DEL |

**MAPPING** on the MIDI screen opens the list of them, one line per knob:

| Column | Description |
|---|---|
| CC | The controller number the knob sends, `00`–`7F`. |
| VAL | The control's value right now. It is only shown; the cursor passes over it. |
| MIN · MAX | The values the control takes with the knob fully down and fully up. Put MIN above MAX and the knob works backwards. |
| DEST | What the knob moves, in up to three cells: the group, the track (`01`–`08`) or instrument (`00`–`7F`) where there is one to choose, and the control. A + LEFT/RIGHT steps through them; A + UP/DOWN on the group or the control shows every control at once — keep holding A, move, and release on the one you want. |

| Input | Action |
|---|---|
| A on the last line | Add a knob |
| A + D-pad | Change the cell |
| A + B | Remove the line — on MIN or MAX, put that end back instead |
| B | Back to the MIDI screen |

One knob can move several controls at once: give each its own line with the same CC. A project holds
up to 128 lines.

A knob that is mapped is used up by its mapping; one that is not is left alone. **CTL CH** is **ALL**
to begin with, which listens for mapped knobs on every channel — narrow it to one channel when two
devices send the same controller numbers.

> [!NOTE]
> A knob on an instrument's VOL, PAN or DETUNE is heard from the next note. The other controls follow
> the knob while a note is sounding.

---

## 23. Effects Reference

Effects are placed in the **FX1**, **FX2**, and **FX3** columns of a phrase step, or in the FX columns of a table row. Each has a 3-letter code and a 2-digit hex value.

Effects persist until cancelled (new note on same track, new effect in same column, or KIL), unless stated otherwise.

---

### ARP `XX` — Arpeggio

Rapid cycling through multiple pitches to simulate chords.

`XX` encodes two interval offsets: high nibble = first interval (semitones), low nibble = second interval.

| Value | Pattern | Sound |
|---|---|---|
| `37` | root, +3, +7 | Minor chord |
| `47` | root, +4, +7 | Major chord |
| `4B` | root, +4, +11 | Major 7th |
| `3A` | root, +3, +10 | Minor 7th |
| `CC` | root, +12, +12 | Octave doubling |
| `00` | (cancel) | Stop arpeggio |

Persists across steps. Configure with **ARC**.

> [!WARNING]
> ARP **persists** across steps that have no note. It is cancelled by: placing a new note on the same track, placing any effect in the same FX column, `ARP 00`, or **KIL**.

> [!TIP]
> Place **ARC** once at step 00 to configure the arpeggio mode and speed for the whole phrase. It only needs to be set once — subsequent steps just use the same ARC config.

---

### ARC `XX` — Arpeggio Config

- High nibble = mode: `0`=UP, `1`=DOWN, `2`=PINGPONG, `3`=RANDOM
- Low nibble = speed in ticks (`4` = default)
- To the right of a **CHD** it strums that chord instead — see CHD.

---

### CHD `XY` — Chord

The row's note plays as a chord of four notes, on its own track and through the instrument's one
filter and effects. `X` picks one of the 16 chords of bank 1, `Y` how its notes are laid out. The chords
are edited on the [CHORD screen](#14a-chord-screen); a new song starts with the ones below.

**CH2**, **CH3** and **CH4** work exactly like CHD, with the same `XY`, on chord banks 2, 3 and 4: 64 chords in all.
A new song has the other built-in chords in bank 2 (`CH2 0Y` is OCTAVE, `CH2 EY` CLUSTER) and banks 3 and 4 empty. Hold
**A** on the value to see the chord's name and notes over the visualizer.

| X | Chord | X | Chord |
|---|---|---|---|
| `0` | major | `8` | dominant 7 |
| `1` | minor | `9` | major 6 |
| `2` | sus2 | `A` | minor 6 |
| `3` | sus4 | `B` | add9 |
| `4` | diminished | `C` | minor add9 |
| `5` | augmented | `D` | major 9 (no fifth) |
| `6` | major 7 | `E` | minor 9 (no fifth) |
| `7` | minor 7 | `F` | minor 11 |

`0`–`5` are three-note chords; their fourth note is the lowest one an octave up.
Edit a chord on the CHORD screen and every CHD with that `X` plays the new notes.

| Y | Layout |
|---|---|
| `0`–`3` | Root position, then inversions: each step moves the lowest note up an octave |
| `4`–`7` | The same, with the second-highest note dropped an octave (drop-2) |
| `8`–`B` | The same, with the third-highest note dropped an octave (drop-3) |
| `C`–`F` | The same, spread: the lowest note down an octave, the highest up an octave |

```
    00    C-4 00  CHD 00              ← C major: C E G C
    04    A-3 00  CHD 11              ← A minor, first inversion: C E A C
    08    F-3 00  CHD 6C              ← F major 7, spread
    0C    C-4 00  CHD 00  ARC 02      ← C major strummed low to high, 2 ticks apart
```

- **On a synth** the chord plays too, exactly as designed on the CHORD screen, and it **replaces the synth's own chord**:
  P CHORD, P STRING MACHINE, P CHIPTUNE, B WAVE PARAPHONIC, G CHORD SWARM, SID CHIP's arpeggio, the five E chord synths,
  R SYMPATHETIC, R QUANT STRINGS and the JUNO-60 with its arpeggiator on play your notes instead of theirs, on their
  one engine. The B TRIPLE synths drop their intervals. A plain note gets the synth's own chord back. The Studio shows
  `ONE NOTE = CHORD. CHD REPLACES IT` on such a synth.
- **Every other synth** plays one voice per chord note and needs SETTINGS > AUDIO > **VOICE MODE** `POLY`. In `MONO` it plays
  the root only, and PERFORM shows `CHORDS: ROOT` with the track numbers. At most 24 extra notes ring at once (8 on
  Android); past that the chord loses its upper notes, never the root. ARC does not strum synths with a chord engine.
- **Mono synths** (ACID BOX, MD MINI and OPEN303) always play the root only; their pages say `CHORDS: ROOT ONLY`.
- A chord is about as loud as a single note.
- On a track with a scale, the note you typed is held to the scale and the chord on it keeps its exact
  shape: a major chord stays major. The scale's TUNE tunes each of its notes ([section 14](#scale-tuning-and-maqam)).
- **SMOOTH** picks the layout for you. On the command of a chord in PHRASE, hold **A** and press **UP** or
  **DOWN** to open the effect helper, then press **B**, still holding A, with `CHD`, `CH2`, `CH3` or `CH4` highlighted. It writes the
  `Y` whose notes move least from the nearest chord above in the phrase. It is a normal edit: undo it or change it by hand. With no
  chord above it says `NO CHORD ABOVE` and changes nothing.
- It belongs to its own row: the next note is a single note again. ARP and RPT on the same note
  repeat the whole chord.
- **Strum:** put **ARC** to the right of the CHD and the notes come in one after another instead of
  together, each ringing on. ARC's mode is the order — `0` low to high, `1` high to low, `2`
  alternating each time the chord sounds, `3` random — and its speed the ticks between notes; speed
  `0` plays the chord all at once. RPT strums every repeat; ARP's notes play the chord all at once.
- An ARC belongs to the nearest CHD or ARP on its left. With an ARP there, or nothing, it sets the
  arpeggio and the chord is not strummed.
- On a phrase row with a note. An EXTERNAL instrument sends one note-on per chord note, on one
  channel or on up to four (its CHORD CH).
- **In a table**, CHD works in a column whose TIC is `00`, `FC` or `FE`: each note plays the chord of
  the row it reads, and the row's transpose moves the whole chord — one note in the phrase, the chords
  in the table. An ARC in a column to its right strums it — the ARC that column's playhead is on, so
  the strums can cycle on their own. A table's chord replaces the phrase's, and is tuned by the scale like it.

---

### CHA `XY` — Chance

Rolls the dice each time the step plays — once for each side of the `CHA` cell:

- `X` = the chance of its nearest neighbour on the **left**: the nearest filled FX column, or the
  note when every column to its left is empty
- `Y` = the chance of its nearest neighbour on the **right**: the nearest filled FX column after it

Empty columns are skipped, and only that one neighbour is gated on each side. `0` = never, `F` =
always, `8` ≈ half. Write `F` for a side you do not want gated.

```
    00    C-4 00  CHA 4F  PIT 05             ← the note about 1 time in 4; PIT whenever it plays
    04    C-4 00  LPF 40  CHA 8F             ← the note always; its LPF about half the time
    08    C-4 00  LPF 40  CHA F8  AUS 80     ← note and LPF always; the filter sweep about half the time
    0C    C-4 00  ---     CHA 8F             ← FX1 empty: the note itself about half the time
```

`AUS` looks past a `CHA` for the effect it fades, so a `CHA` between them decides whether the fade
happens at all — on that step and for the whole of the fade.

It works on a **table row** too, rolled each time the row plays; there, with nothing filled to its
left, `X` gates the row's N and V columns.

---

### NTH `XY` — Nth Pass

The row plays on pass `X` of every `Y` passes of its phrase. On the other passes it is an empty row:
the note and every effect on it are skipped, and the row still takes its time.

- `Y` = `0`: the row plays on pass `X` and never again
- `NTH 00` holds nothing back

```
    00    C-4 00  ---                ← every pass
    04    E-4 00  NTH 12             ← passes 1, 3, 5 …
    08    G-4 00  NTH 22             ← passes 2, 4, 6 …
    0A    A-4 00  NTH 30             ← the third pass only
    0C    --- --  HOP 00  NTH 44     ← every fourth pass the phrase ends here
```

A pass is one time the track starts the phrase, counted on each track from the moment playback
starts — so starting from the middle of a song counts from 1 again. `NTH` does nothing in a table.

---

### PRB `XX` — Probability

The row plays with a chance of `XX` out of 256 on each pass of its phrase. On the other passes it is an empty row: the note and every effect on it are skipped, and the row still takes its time. `00` and `FF` always play; `80` plays about half the time.

```
    00    C-4 00  ---                ← every pass
    04    E-4 00  PRB 80             ← about every other pass
    08    G-4 00  PRB 40             ← about one pass in four
```

The draw depends only on the track, phrase, row and pass, not on a clock. So a render, a second play-through and the MIDI export all skip the same rows, and two `PRB 80` rows do not copy each other. `NTH` and `PRB` on one row must both agree for it to play.

---

### Variation: FIL, PRE, NXT, 1ST

`NTH`, `PRB` and `CHA` write a part once and let it play differently each time round: `NTH 22` plays a row on every second pass, `PRB 80` about half the time, `CHA` rolls for one side of its cell. Four more conditions decide whether a row plays at all. A row whose condition fails is an empty row, as with `PRB`, and several conditions on one row must all pass.

| Command | The row plays | Example |
|---|---|---|
| `FIL 00` | only while FILL is held; `FIL 01` never in a fill | `0E  D-4 00  FIL 00` is a snare you bring in by hand |
| `PRE 00` | if the last conditional row on the track played; `PRE 01` if it did not | `PRB 80` on row 4, `PRE 00` on row 6: both or neither |
| `NXT xy` | if this phrase has a note up to `x` rows before or `y` after; `00` always | `07  C-4 00  NXT 01`: a ghost note only just before a real one |
| `1ST 00` | on the first pass only; `1ST 01` never on the first | `00  C-5 01  1ST 00`: a crash as the phrase starts |

A *conditional row* is one holding `NTH`, `PRB`, `FIL`, `PRE`, `NXT` or `1ST`; at PLAY none has played yet. Passes count from PLAY. `NXT` reads the notes as written, in this phrase only, and not the one on its own row.

**FILL:** while the song, a chain or a phrase plays, hold **L + START**. The status line shows `FILL`, and it ends when you let go or stop. It reaches rows that are not yet queued, up to a quarter of a second ahead. In LIVE mode L + START queues the row as before, and there is no FILL. Renders and exports always have FILL off.

---

### LAT `XX` — Latency

Delays the step trigger by `XX` ticks. All events on that row fire later than normal.

---

### GRV `XX` — Groove Assign

Switches the current track to use groove `XX` from this step onward.

---

### HOP `XY` — Hop / Jump

- In a **phrase**: the row is **not played** — no note, no effects, no time. The phrase ends here and the **next** phrase starts at row `Y` (`X` is ignored). A note typed on the same row will not sound; put it on the row above, which costs a row and no time.
- In a **table**: jumps **its own FX column's** playhead to table row `Y`, `X` times before falling through (`X` = 0: forever).
- `HOP FF` in a **phrase**: **stops the track** — in SONG mode until the next song row; in PHRASE/CHAIN playback the track stays silent until you stop.
- `HOP FF` in a **table**: stops **that FX column** only. The table ends when all three have stopped.

`HOP 00` at the end of a section = infinite loop of that section.

A `HOP` row costs no time in either place, so a four-row loop lasts exactly four rows.

> [!NOTE]
> In **PHRASE** playback there is no next phrase — the same one repeats — so a `HOP` there loops back into the phrase you are previewing rather than moving on. Play the chain or the song to hear what it will really do. A phrase whose first row is a `HOP` has nothing to play at all, and falls silent.

---

### KIL `XX` — Kill

Stops the sample on this track and cancels all persistent effects (ARP, RPT, pitch effects).

`XX` delays the stop by that many ticks:

- `KIL 00` = stop on this row.
- `KIL 06` = stop half a step later (6 of 12 ticks).
- `KIL 0C` = stop one full step later (the start of the next row).

KIL cuts the note whatever envelope the instrument has. An **OFF** in the note column lets it go through its release instead.

---

### OFF `XX` — Offset

Jumps the sample playback start point to offset `XX` (fraction of total length).

---

### PIT `XX` — Pitch Offset

Instantly shifts the pitch of the note by a signed number of semitones.

- `00`–`7F` = +0 to +127 semitones up
- `80`–`FF` = −128 to −1 semitones down (e.g., `FF` = −1 st, `F4` = −12 st)

Unlike PSL/PBN, PIT snaps the pitch immediately at note trigger. It does **not** affect which slice is selected when SLICE mode is active — use SLI for that.

Useful for: playing the same phrase at multiple pitch offsets without chain transpose, or layering detuned copies.

---

### PSL `XX` — Pitch Slide (Portamento)

Slides pitch from the previous note to the current note over `XX` ticks. `PSL 00` = instant.

---

### LEG `XX` — Legato

The row's note does not start the sound over: the note still sounding on the track moves to its
pitch and carries on. The sample keeps playing from where it is, and the envelopes, LFOs, table
and filter keep running. `LEG 00` jumps to the new pitch; any other value glides there over `XX`
ticks, on PSL's scale.

```
    00    C-3 00  LEG 00
    01    --- --  ---
    02    D#3 00  LEG 00      ← jumps to D#, nothing restarts
    03    G-2 00  LEG 06      ← glides down to G over 6 ticks
    04    C-3 00              ← a plain note: starts over
```

- Only the pitch moves: the row's V column, VOL and PAN do not reach the sounding note. Commands that
  move a playing note (CUT, RES, FIN, DRV, REV and the like) work beside it as on any row.
- With nothing sounding (the note ran out, an OFF or KIL ended it, it is in its release) or with
  another instrument sounding, the row plays as a plain note.
- A chord moves as a whole. With a CHD (or CH2, CH3, CH4) on the row, each of its notes slides to the new chord's, lowest
  to lowest. A slice note always plays plain.
- Studio synths glide too: the synth keeps running and only its pitch moves.
- On a SoundFont instrument the glide is the pitch wheel, so it reaches four octaves at most.
- On an EXTERNAL instrument the new note-on goes out before the old note-off, which tells a mono synth
  to glide or carry on; a slide is sent as pitch bend, scaled to the instrument's BEND. CHD and LEG on one
  row cannot both act there: the leftmost does, and the other is drawn dimmed.
- In a phrase only. The MIDI file export writes it as a plain note.

---

### PBN `XX` — Pitch Bend

Continuous pitch bend. Persists until cancelled.

- `00`–`7F` = bend UP (higher = faster)
- `80`–`FF` = bend DOWN (`80` from the top = fastest downward)
- `PBN 00` = cancel

> [!WARNING]
> PBN **persists indefinitely** — the pitch will keep bending until `PBN 00` or a new note on the same track. An uncancelled bend will pitch the track up or down until it sounds completely wrong.

---

### PVB `XY` — Vibrato

- `X` = speed (`0`–`F`)
- `Y` = depth (`0`–`F`, up to ~1.9 semitones)

Persists until `PVB 00`, new note, or KIL.

---

### PVX `XY` — Extreme Vibrato

Same as PVB but 4× deeper and 2× faster.

---

### RPT `XY` — Repeat (Retrigger)

- **Y = 0 (simple mode):** retrigger every `X` ticks.
- **Y ≠ 0 (volume ramp mode):** retrigger every `Y` ticks.
  - `X` 1–7: decrease volume each retrig (fade-out)
  - `X` 8–F: increase volume each retrig (fade-in)

Persists across steps. Cancel with new note, new FX in same column, or KIL.

> [!WARNING]
> RPT **persists** across steps that have no note. A new note, any effect in the same FX column, or **KIL** will cancel it. Steps with a note trigger a fresh sample play and end the retrigger sequence.

---

### RND `XY` — Randomize

Plays the last effect written higher up in the same FX column again, with a random amount from `00`
to `XY` added to its value. `00` adds nothing; the value never goes past `FF`.

```
    00    C-4 00  VOL 80
    04    C-4 00  RND 10               ← VOL 80 to VOL 90
```

It works on a **table row** too, re-playing the nearest effect above it in its column — with `TIC 00`,
a new roll on every note.

---

### RNL `XY` — Randomize Left

Adds a random amount from `00` to `XY` to the effect in the column to its left.

In the first FX column there is no effect to its left, so it randomizes the note and the instrument
instead: the note goes up by `0` to `X` semitones, and the instrument number goes up by `0` to `Y`.
`C-4 04 RNL 53` plays anything from C-4 to F-4, on instrument 04 to 07.

It works on a **table row** too, rolled each time the row plays — in FX2 or FX3; in a table's FX1 it does
nothing.

---

### SLI `XX` — Slice Index

Directly sets the slice to play, bypassing note-based selection.

- `XX` = slice index `00`–`FF`
- Works regardless of the instrument's SLICE mode — even with SLICE=OFF
- Overrides the slice that the note pitch would normally select

This is useful when you want precise control over which slice plays without having to map it through note pitch. For example: `SLI 03` always plays slice 3, whatever note is in the N column.

Combine with PIT to pitch-shift a specific slice without changing the slice selection.

---

### TBL `XX` — Table Set

Overrides the instrument's default table, using table `XX` for this note.

---

### THO `XX` — Table Hop

Jumps the table playhead to row `0X`. `THO 00` = loop current section.

In a **table** it moves its own FX column's playhead; in a **phrase** it moves all three.

---

### TIC `XX` — Tick Rate

Sets the tick rate of the FX column it is written in — each of the three has its own. In a table's
**last row** it sets that column's rate from the start; anywhere else it takes effect as that
column's playhead passes.

- `TIC 06` = default (6 ticks per row, two rows per phrase step)
- `TIC 03` = twice as fast
- `TIC 0C` = half speed (one row per phrase step)
- `TIC 00` = trigger mode — row is set by the note that triggered the instrument, no auto-advance
- `TIC FC` = octave map — table row = octave of the triggered note (0–9)
- `TIC FE` = note map — table row = pitch of the triggered note (C=0, C#=1 … B=11)
- `TIC FF` = 200 Hz mode — table advances approximately one row every 5 ms, independent of tempo

---

### VOL `XX` — Volume Automation

Sets the step volume to `XX` at the exact tick this command fires. Useful in table rows for volume animation.

---

### PAN `XX` — Pan

Overrides the stereo pan for **this note only**. `00` = hard left, `80` = center, `FF` = hard right. The
next note on the track (without a PAN) reverts to the pan set on the INSTRUMENT screen. On an empty step it
moves the currently-playing voice. On a **table row** it moves the note each time the row plays, so a
column of PAN values is an auto-pan.

---

### BCK `0X` — Playback Direction

Sets the sampler playback direction live (sampler instruments only):

- `BCK 00` = play **backward**. On a step with a note it starts from the sample's end.
- `BCK 01` = play **forward**.

Placed on an **empty step** it flips direction from the voice's **current position** (it does not restart),
so toggling `BCK 00` / `BCK 01` on successive rows lets you "scratch" a sample back and forth.

---

### REV `XX` — Reverb Send (per note)

Sends **this note only** to the reverb bus at level `XX` (`00`–`FF`), independent of the instrument's own
reverb send and without affecting later notes. Configure the reverb itself on the EFFECTS screen.

---

### DEL `XX` — Delay Send (per note)

Sends **this note only** to the delay bus at level `XX` (`00`–`FF`), independent of the instrument's own
delay send.

---

### EQN `XX` — EQ (per note)

Applies EQ preset slot `XX` (`00`–`7F`) to **this note only**. Edit the presets in the EQ EDITOR (§17).
A preset with all bands off = no EQ. Works in a **table row** too, like `CUT` and `RES`.

---

### EQM `XX` — EQ (mixer / master)

Switches the **master bus** EQ to preset slot `XX` (`00`–`7F`) during playback. It **persists** until the
next `EQM`, then resets to the master EQ configured on the MIXER screen when playback stops. Use it to
automate the master EQ across a song (e.g. a filter-sweep build-up). Works in a **table row** too.

---

### VTR `XX` — Track Fader

Sets the MIXER fader of **the track this effect sits on** to `XX` (`00`–`FF`). It moves the whole track,
every voice on it — not just the note on this step. The reverb and delay sends are tapped *above* the
fader, so a track faded out with `VTR` leaves its tails ringing.

It **replaces** the fader rather than scaling it, exactly as `VOL` replaces the instrument's volume, and
it **persists** until the next `VTR` on that track. The MIXER screen keeps showing the value you typed
there: the fader on screen is where the song *starts*, `VTR` is where the song has moved it to. Stopping
playback puts the fader back.

There is one `VTR`, and it always means the track it is written on — to move another track's fader, write
it in a phrase playing on that track.

---

### VMV `XX` — Master Fader

Sets the **master** fader to `XX` (`00`–`FF`) — the whole mix, including the reverb and delay returns.
Like `VTR` it replaces rather than scales, persists until the next `VMV`, and is restored when playback
stops.

It belongs to no track, so it works from any of them: a `VMV` on track 8 fades the same master fader as a
`VMV` on track 1.

---

### TIM `XX` — Delay Time

Sets the shared delay's **echo time** to `XX` (`00`–`FF` = 0 to 2 seconds) — the same range the DELAY
screen's `TIME` dial covers in free mode.

`XX` always means that free range, **even when the DELAY screen is set to SYNC**: the twelve tempo
divisions are a list rather than a scale, and a fade needs a scale to slide through. A `TIM` therefore
takes the delay off the tempo grid until the next one.

Like `VTR` and `VMV` it belongs to no track, works from any of them, persists until the next `TIM`, and
is restored when playback stops.

The delay's read head **glides** to a new time rather than jumping to it, and a moving head plays the
repeats back at a different speed — so the echoes bend in pitch on the way, the way a tape delay does.
A `TIM` under `AUS`/`AUF` is a long tape swoop; a single `TIM` is a shorter one.

It also works on a **table** row, where it fires once per tick — that is where the fastest and finest
bends are written.

---

### NNA `XY` — New Note Action

Acts on the notes still ringing under this one, and sets what this row's note does when the next one starts
([Notes that ring on](#notes-that-ring-on)). Needs VOICE MODE `POLY`; in `MONO` it does nothing.

| Digit | 0 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| `X`, the tails on this track | leave | cut | release | fade | – |
| `Y`, this row's note | as the instrument | CUT | OFF | FADE | CONT |

- `NNA 10` stops every tail on the track; `NNA 04` lets this one note ring on. Any higher digit counts as 0.
- `Y` needs a note on the row. In a table only `X` works, on the tick its row plays.
- OFF and KIL stop only the newest note. For silence, put `NNA 10` beside them.

---

### MCA, MCB, MCC `XX` — Synth Macros · P01–P16 `XX` — Synth Knobs

Move a synth's own controls from a phrase or a table. `MCA`, `MCB` and `MCC` set its macros A, B and C; `P01` to
`P16` set its first 16 settings, in the order of its Studio pages. `XX` goes from `00` (lowest) to `FF` (highest).

- For a setting that is a list, `XX` is the place in the list: `00` the first choice, `01` the second.
- The value stays on the track until the next command for that setting, another instrument, or stop. The instrument
  itself never changes.
- **A + UP/DOWN** on the FX type shows them as the **SYNTH** group, with the names of the synth the row plays
  (`P02 HARMONICS`). The list has only the settings that synth has, and its top line gives the value as the synth
  shows it.
- In the Studio, a setting held by a command shows the command's value and a small dot while the song plays.
- Every note of a chord follows. Notes still ringing from before (NNA) keep the sound they had.
- A few settings load a bank or rebuild a wave (the voice and bank of the DX7, the patch of the D500, most of
  PADSYNTH). The list marks them `STEP ONLY`: they change once a step at most and never glide.
- The DX7, the D500 and PADSYNTH read their settings when a note starts, so a command there is heard from the next note.
- On an instrument that is not a synth they do nothing.

### RK1, RK2, RK3, RK4 `XX` — Effects Rack

Move the main knob of the effect in slot 1 to 4 of the instrument's rack (see **The effects rack** under Studio), from
`00` to `FF`: a distortion's drive, a filter's cutoff, a delay's feedback, a reverb's mix. They work on synths, samples
and SoundFonts. The value belongs to the track: it stays until the next `RK`, another instrument on the track, or Stop.
On an empty slot they do nothing.

### TK1, TK2, TK3, TK4 `XX` — Track Rack

`TK1` and `TK2` move the chosen knob of slot 1 and slot 2 of the track's own rack (see **Track rack** under MIXER), from
`00` to `FF`. It is the effect's main knob unless you pick another on the `TK1 moves` row. `TK3` and `TK4` move the MIX
of slot 1 and slot 2. They act on the track they play on, from a phrase or a table, and the value stays until the next
`TK` or Stop. On an empty slot they do nothing.

### SLE `XX` — Synth Glide

Makes the synth and rack commands (`RK` and `TK`) on this row, and on the rows after it, glide to their value over `XX` ticks (`0C` is one
step) instead of jumping. `SLE 00` goes back to jumping. Stop clears it.

### Moving a synth from a phrase

A slow opening over a bar, on an instrument that plays Plaits: put a long note on row `00`, then

```
    00    C-4   MCA 00
    01          MCA FF   SLE B4      ← B4 is 180 ticks, fifteen steps
```

A **table** makes a small step sequencer that follows every note the instrument plays. Give the instrument this
table, with a table speed (**TIC**) of `02`, and macro A steps to a new value every two ticks:

```
          FX1
    00    MCA 20
    01    MCA E0
    02    MCA 70
    03    HOP 00      ← back to the top at once: three steps, round and round
```

Put `SLE 02` in FX2 on row `00` and the steps melt into a wave.

---

### TPO `XX` — Song Tempo

Sets the tempo of the whole song from this row on: `XX` is the BPM in hex, so `TPO 5A` is 90 and `TPO 78`
is 120. `TPO 00` goes back to the song's own TEMPO. The slowest is 20 BPM (`14`), the fastest 255 (`FF`).

- Every track follows, until the next `TPO`, or until playback stops. Two on the same row: the
  highest-numbered track's plays.
- While one is in force the right bar shows its tempo with a `~` in front. The PROJECT screen's TEMPO row
  is never changed.
- Two `TPO` with `AUS`/`AUF` slow down or speed up in between, one tempo per row.
- Everything on the tempo follows: grooves, repeats, tables, tempo-synced delay and MIDI clock out. Exports, stems and
  the MIDI file play the same tempos.
- Playing from the middle of the song starts at the song's TEMPO, not at an earlier `TPO` (the status
  line says `TEMPO FROM SONG ROW`).
- When SYNC IN follows another device's clock, that clock leads and `TPO` waits.
- It works in a phrase, and does nothing in a table. `CHA` and `RND` do not act on it; `NTH` and `PRB` do.

---

### RNN `XY` — Random Note

Plays a random note up to `Y` away from the row's own note, drawn again on every pass of the phrase.

- `X` = `0`: any semitone. `RNN 05` is up to 5 semitones either way
- `X` = `1`: only notes of the track's scale. `RNN 1C` is anywhere within an octave, in the scale
- `X` = `2`: octaves only, `Y` counting octaves. `RNN 21` is the note, an octave under or an octave over

As with `PRB`, an export plays the same notes every time. It acts before `CHA` and `RND`, and does
nothing on a row without a note.

---

### RNS `XY` — Random Slice

Plays a random slice from `X` to `Y` of a sliced sample: `RNS 03` is slice 0, 1, 2 or 3. Drawn on every
pass, and used in place of an `SLI` on the same row. It reaches slices `0` to `F`.

---

### EUC `XY` — Euclidean Roll

Spreads `X` hits as evenly as they go over `Y`+1 rows and plays the last note on each, round and round.

```
    00    C-2 00  EUC 37   ← 3 hits in 8 rows: 0, 3, 6, then 8, 11, 14 …
```

`EUC 37` is the tresillo, `EUC 57` the cinquillo, `EUC 3F` three over a whole phrase. It goes on into the
next phrase, until a new note, an OFF, a `KIL` or `EUC 00`. While a `RPT` or an `ARP` is running, that one
plays and the hits stay silent.

---

### REP `XX` — Repeat Down the Column · RTO `XX` — Where It Stops

`REP` takes the command to its left and repeats it on every empty row below in `REP`'s own column, moving its
value each time by `XX`: `81` adds 1, `90` adds 10, `7F` takes 1 away, `80` repeats it unchanged. It ends at
the next command in that column, or at the end of the phrase.

`RTO` on the same row is the value it stops at and holds. Without one it holds at `00` or at the command's
highest value.

```
    00    C-4 00  PAN 40  REP 90  RTO 80   ← pan 40
    01    C-4 00  ---                      ← pan 50
    02    C-4 00  ---                      ← pan 60 … held at 80 from row 04
```

`REP` in FX1 has nothing to its left and does nothing. `NTH`, `PRB`, `AUS`, `AUF` and `REP` itself are not
repeated.

---

### SPD `XX` — Track Speed

This track runs at another speed: `01` half, `02` normal, `04` double. It stays until the next `SPD` or
until playback stops. The other tracks and the tempo do not change. Any other value is read as the nearest.

---

### GGR `XX` — Groove, Every Track

`GRV` for all tracks at once: every track uses groove `XX` from this row on. A `GRV` on the same row
wins for its own track.

---

### SNG `XX` — Song Jump

When this phrase ends, the song goes somewhere other than the next row: `81` skips one row, `82` two, `7F`
plays this row again, `7E` goes back one row. `80` is the next row, as without it. Past either end of the
song it stops at the first or last row.

- All tracks jump together, at the end of the phrase that holds the `SNG`; longer phrases are cut there.
- A blank song row goes on to the next one with something in it.
- With `NTH` or `PRB` on its row it jumps on some passes only: `SNG 7E` with `NTH 12` plays two rows twice.
- It works in SONG playback and in exports, not in PHRASE, CHAIN or LIVE. An export ends at a jump that
  would go round for ever.

`REP`, `SPD`, `SNG` and the other commands from `RNN` down to here work in a phrase and do nothing in a table.
The exported MIDI file has none of them.

---

### VSL `XX` — Volume Slide

Moves the note's volume a little on every tick: `81` to `FF` up, `7F` down to `00` down. `VSL 7C` takes 4
away each tick, so a full note is silent after 64 ticks, a little over five rows. It goes on through the
rows below until a new note, a `VOL`, or `VSL 80`, and stops by itself at silence and at full.

In a table it moves the table's own volume, until `VSL 80` or the table's next `VOL`.

---

### EAT · EDC · ESU · ERL `XX` — Envelope of This Note

The attack, decay, sustain and release of the instrument's volume envelope (the MOD whose DEST is VOL), for
this note only. Attack, decay and release are in ticks, sustain is a level, as on the MODS screen.

- `EAT 18` fades this note in over two rows; `ERL 30` with an `OFF` lets it ring for four
- An instrument with no volume MOD gets an ADSR for this note, in a free MOD. With all four MODs in use
  nothing happens
- AHD and DRUM MODs have no sustain or release, so `ESU` and `ERL` do nothing on them

---

### MRT `XX` — Restart MODs · MKL `XX` — Hold MODs

`MRT` starts the chosen MODs again without a new note. `MKL` holds them at zero until the next note or an
`MRT`. Add up the MODs you want: MOD 1 is `01`, MOD 2 `02`, MOD 3 `04`, MOD 4 `08`, all four `0F`.

`MKL` on a volume envelope with AMT `FF` silences the note. `MRT` leaves an envelope alone once the note is
releasing.

---

### SEN `XX` — Sample End · SLP `XX` — Loop Mode

For this note only, on sample instruments:

- `SEN` moves the end of the sample, as the instrument's END does: `SEN 80` plays the first half
- `SLP 00` is the instrument's own loop mode, `01` one-shot, `02` loop, `03` ping-pong

---

### M1A – M4A `XX` — MOD Amount

Adds to the AMT of MOD 1 to 4 for this note: `90` is 16 more, `70` is 16 less, `80` is the MOD's own AMT.
`M5A` to `M8A` are kept for MODs 5 to 8, which don't exist yet; they do nothing.

`VSL` and the commands from `EAT` to here work in a phrase and in a table, and stay with the note through
`RPT`, `ARP` and `EUC`.

---

### Not Added, Use This Instead

Two commands other trackers have:

| Theirs | Here |
|---|---|
| Note off after some ticks (NOF) | An `OFF` note, with `LAT XX` on the same row to delay it by ticks |
| Sample speed (SSP) | `PIT` and `FIN`: on a sample, speed is pitch. Half speed is `PIT F4`, double is `PIT 0C` |

---

### AUS `XX` — Automation Start · AUF `XX` — Automation Finish

`AUS` and `AUF` are a **pair**, and together they fade a parameter smoothly from one value to another
instead of stepping it once per row.

Write the parameter at its **starting value**, put `AUS` in the slot **to its right**, and put `AUF` on a
**later step** carrying the value to arrive at:

```
STEP  FX1      FX2      FX3
00    VOL 00   AUS 80            ← start at 00, linear
08             AUF FF            ← arrive at FF eight steps later
```

`AUS`'s value is the **curve**, not a level:

| Value | Shape |
|---|---|
| `00` | ease-in — slow to leave, fast to arrive |
| `80` | linear |
| `FF` | ease-out — fast to leave, slow to arrive |

Anything between blends towards the neighbouring shape, so `40` is a gentle ease-in and `C0` a gentle
ease-out.

**What can be ramped.** `AUS` automates the nearest automatable effect **to its left on the same step**,
skipping any that are not:

| Effect | What fades |
|---|---|
| `VOL` | the step volume |
| `PAN` | the stereo position |
| `REV` | the reverb send |
| `DEL` | the delay send |
| `VTR` | this track's fader |
| `VMV` | the master fader |
| `TIM` | the delay time — the repeats bend in pitch as it moves |
| `CUT` | the filter cutoff |
| `RES` | the filter resonance |
| `LPF` `HPF` `BPF` | the cutoff of the filter they switch on |
| `DRV` | the overdrive amount |
| `FIN` | the fine tune — end to end is a two-semitone glide |
| `PVB` `PVX` | the vibrato — its speed and its depth each slide on their own |
| `EQN` | this track's EQ — **between two presets** (see below) |
| `EQM` | the master EQ — **between two presets** (see below) |

In `VOL 20  PSL 40  AUS 00`, the `AUS` ramps the `VOL` — `PSL` is not automatable, so it is passed over.

**Fading between two EQ presets.** `EQN` and `EQM` are different from every other row above: their
value is a **preset number**, not a level. So the pair does not slide the number — it slides the
**contents**. Write the starting preset, `AUS` beside it, and the destination preset on the `AUF`:

```
00    EQM 05   AUS 80            ← start on preset 05, linear
08             AUF 12            ← arrive at preset 12 eight steps later
```

Over those eight steps the **FREQ, GAIN and Q of all three bands** slide from what preset 05 holds to
what preset 12 holds. The frequency sweep is even across the keyboard, not bunched at the top.

⚠️ **Give both presets the same three band TYPES.** A type cannot be faded — there is no halfway
between a BELL and a HI SHELF — so the **starting** preset's types are kept for the whole fade. Match
them and you arrive exactly on the destination preset. Leave them mismatched and that band still sweeps
its frequency and gain, but under the start's type, and the fade ends on a setting that is not quite
either preset. Nothing clicks either way.

To land on the real destination preset, write it: `EQM 12` on the step after the `AUF`.

A band switched **OFF** in the starting preset stays off for the whole fade. To fade a band out, ramp
its **GAIN to 0.0 dB** instead.

⚠️ A preset number is `00`–`7F`. An `AUF` above `7F` on an EQ fade names no preset, so it is ignored and
drawn dimmed — and the `AUS` stays open for the next `AUF` you write.

⚠️ `EQM` fades the master bus and keeps going on its own. `EQN` follows the **note** — over a silent
track there is nothing to filter, and each new note picks the fade back up a moment after it starts. For
a long, obvious EQ sweep, use `EQM`.

**A fade may cross phrases.** The `AUF` can sit in a **later phrase of the same chain**, which is how a
fade longer than one phrase is written — up to the sixteen rows of the chain. It does **not** cross into
the next chain: pairing stops at the end of the chain the `AUS` was written in.

**A fade may also be written in a TABLE**, over rows rather than steps and with a smaller set of
parameters — see §12 → *Fades in a table*.

**When nothing happens.** A cell that is not part of a working pair is drawn **dimmed**, the same way an
empty cell is. That is the editor telling you the fade will not play. The reasons are:

- `AUS` with nothing automatable to its left, or with no `AUF` after it in the chain;
- `AUF` on the **same step** as its `AUS` — the pair needs a later step to have any duration;
- a second `AUF` after the pair has already closed;
- a second `AUS` before an `AUF`, which replaces the first one — the last `AUS` wins, pairs do not nest;
- on an `EQN`/`EQM` fade, an endpoint above `7F` — it is not a preset number, so it names nothing.

One ramp runs at a time on a track, so to fade two parameters at once, write them on two tracks.

---

### CUT `XX` — Filter Cutoff · RES `XX` — Filter Resonance

Move the **instrument's own filter** on **this note only**: `CUT` sets the cutoff frequency and `RES` the
resonance, both `00`–`FF`, the same two values as the FREQ and RES cells on the INSTRUMENT screen (§10).
The next note starts from the instrument's values again.

> ⚠️ **The note must have a filter for these two to move.** `CUT` and `RES` move the filter that is
> already there — they do not switch one on. Give the instrument a FILTER TYPE on the INSTRUMENT screen,
> or write `LPF`, `HPF` or `BPF` in an earlier FX slot (next section), and the FX column takes it from there.

Cutoff is exponential across the byte: `00` is 20 Hz, `FF` is 20 kHz, and each `+0x33` is roughly one
decade. On a low-pass, small numbers are dark and large ones are open.

Both can be **ramped** with `AUS`/`AUF`, which is what a filter sweep is:

```
    00    CUT 20   AUS 80            ← start closed, linear
    08             AUF E0            ← open over eight steps
```

Both also work in a **table**, once per tic, so a sweep written once follows every note that instrument
plays — the shortest way to give a sample a filter envelope without spending a modulation slot.

On an **EXTERNAL** instrument the same two cells send controller 74 (cutoff) and controller 71
(resonance) to the MIDI device.

---

### LPF `XX` · HPF `XX` · BPF `XX` — Switch a Filter On

Give **this note** a low-pass, high-pass or band-pass at cutoff `XX`, whatever the instrument's own
FILTER setting is. The value is the same `00`–`FF` cutoff `CUT` uses: `00` is 20 Hz, `FF` is 20 kHz.

```
    00    LPF 40                     ← this note plays through a low-pass at 40
    04    HPF 90                     ← and this one through a high-pass at 90
```

The filter lasts for the note, like `CUT` and `RES` — the next note starts from the instrument's own
setting again. `RES` written beside one of them sets its resonance, and `CUT` after it moves the cutoff
without changing the type, which is what a sweep over an already-chosen filter needs.

All three can be **ramped** with `AUS`/`AUF`, and all three work in a **table row**, once per tic — one
row there gives every note that instrument plays a filter.

---

### DRV `XX` — Overdrive

Overdrives **this note**, `00` clean through `FF` heavy — the same control the INSTRUMENT screen's
DRIVE cell holds, written per note. The next note starts from the instrument's own value again.

Ramps with `AUS`/`AUF`, and works on a table row, so a note can dirty up as it holds.

---

### CRU `XY` — Bit Crush + Downsample

Two effects in one cell, each a single digit `0`–`F`:

- **`X`** — bits crushed away. `0` is clean, `F` leaves about one bit.
- **`Y`** — how far the sample rate is dropped. `0` is clean, `F` is the coarsest.

```
    00    CRU 80                     ← crushed bits, full rate
    04    CRU 08                     ← full bit depth, badly downsampled
    08    CRU 88                     ← both
```

The same two controls the INSTRUMENT screen holds, written per note, and gone at the next note. It can
be used on a table row; it cannot be ramped, because the cell is two separate numbers rather than one
value to slide.

---

### FIN `XX` — Fine Tune

The cents between the semitones. `80` is in tune, `00` is a semitone flat, `FF` a semitone sharp, and
each step is about 0.8 cents — so anything `PIT` steps over is reachable, and two voices a few steps
apart beat against each other.

```
    00    C-4   FIN 84               ← a few cents sharp
    04    C-4   FIN 7C               ← and a few flat, for a chorus against it
```

It **retunes the note that is already playing**, so it can be written on a step of its own to bend a
held note, and an `AUS`/`AUF` ramp across the whole byte is a two-semitone glide. On the same step as
a note it tunes that note. Gone at the next note, like `CUT` and `DRV`, and it works on a table row.

---

### TSX `XX` — Transpose Multiplier

How far the chain's `TSP` column and the project's `TRANSPOSE` move this step. `01` is normal, `00`
leaves the note exactly where it is written, higher values move it further, and `FF` downwards move
it the opposite way.

| Value | Where a `TSP` of `+3` puts a C-4 |
|---|---|
| no cell | D#4 — three up, as always |
| `00` | C-4 — unmoved |
| `01` | D#4 |
| `02` | F#4 — six up |
| `0C` | C-7 — an octave for every step of `TSP` |
| `FF` | A-3 — three **down** |
| `FE` | F#3 — six down |

```
    00    C-4 01  TSX 00               ← this note never moves
    04    E-4 01                       ← this one follows the chain as usual
    08    G-4 01  TSX 02               ← and this one moves twice as far
```

So one phrase can be reused across chains transposed differently, with the notes you want held still
and the notes you want moved doing the moving.

It applies to the step it is written on and to a phrase only — a `TSX` on a **table row does
nothing**, because by the time a table runs its note has already been placed. To keep a whole
instrument still, set `TSP` to `OFF` on the INSTRUMENT screen instead (§10); that switch wins over any
`TSX`.

---

### INS `XX` — Instrument

The note on this step plays instrument `XX` instead of the one in its `I` column. `00`–`7F`.

Put `RNL` to its right, or an `RND` further down the same FX column, and each note picks an instrument
at random, counting up from the one `INS` names.

```
    00    C-4 00  INS 04  RNL 03       ← instrument 04, 05, 06 or 07, a new pick every pass
    04    C-4 00  INS 08               ← always instrument 08
```

It needs a note on the same step.

`INS` works on a **table row** too, where it hands the note on instead: the note passes through the
table as far as the row carrying `INS`, leaves there, and plays on that instrument — which brings its
own table, so one `INS` can lead to another. Everything to the left of the `INS` on that row still
shapes the note; anything to its right is not read. A row with no `INS` plays your own instrument,
with that row's transpose, volume and effects as usual.

With `TIC 00` the table reads one row per note, so a column of `INS` cells rotates through
instruments — a new one each time the note retriggers. `HOP` on the same FX column loops that
rotation. At any other tic rate the row read is always row 0.

An `INS` naming an empty instrument is silent, rather than falling back to the instrument you played.

---

### SCA `XY` — Track Scale · SCG `XY` — Global Scale

Put a track on one of the project's 16 scales. `SCA` moves the track the command is written on; `SCG`
moves all eight.

| Nibble | Meaning |
|---|---|
| `X` | The key, `0`–`B` — `0` is C, `1` is C#, up to `B` for B |
| `Y` | Which scale, `0`–`F` |

```
    00   C-4   SCA 71           ← this track plays scale 01 in the key of G
    04   D#4   SCG 03           ← every track plays scale 03 in the key of C
```

From that step onward every note the track plays lands on a note of that scale and takes its tuning (TUNE) — see
[section 14](#14-scale-screen) for what a scale is and what it leaves alone. The command takes effect
on its own step, so a note written beside it is already in the new scale.

Both last until the next scale command and are forgotten when playback stops; nothing about them is
saved in the song. To put a track back on scale `00`, name it again — `SCA 00`, or `SCG 00` for every
track at once, including tracks an earlier `SCA` moved. Note that this also sets the key to C, because
every scale command carries one: only stopping playback returns a track to the project's own KEY.

> [!NOTE]
> On a step carrying both, `SCA` wins for its own track and `SCG` still moves the other seven.

---

### MPG `XX` — MIDI Program Change

Sends a program change `XX` (`00`–`7F`) on the channel of the EXTERNAL instrument playing this track —
a patch switch in the middle of a song.

Put it on an **empty step**, between notes: on a step that also has a note, that note has already
started on the old patch. With PROG CHG on, an instrument that has a PROG of its own states it again
with its next note, so leave the instrument's PROG at `--` when the phrase is choosing the patches.

---

### MPB `XX` — MIDI Pitch Bend

Sends a pitch bend to the EXTERNAL instrument's channel: `00` is fully down, `80` is centre, `FF` is
fully up — down or up by the instrument's BEND. Slides, bends and vibrato on the track move from there.

It is a position, not a movement — the bend stays where you put it until the next `MPB`. Stopping
playback returns it to centre.

---

### CCA · CCB · CCC · CCD `XX` — MIDI Controller Slots

Sends value `XX` (`00`–`FF`, scaled to MIDI's 0–127) to the controller named in the instrument's
**CC A**–**CC D** rows. The phrase names the slot and the instrument names the controller, so pointing
CC A at another controller re-points every `CCA` in the song with it. A slot with no controller set
sends nothing.

Beside a note, the command wins over the slot's own VAL for that note.

---

## 24. Modulation Reference

See §15 for how to edit mod slots. Envelope times are in **tics**, so they track project BPM.

### AHD Envelope

One-shot envelope triggered on each note. `AMT` controls how much the destination is affected.

```
     ┌──────┐
     │      │
  ATK│ HOLD │DEC
     │      └────
─────┘            ─ (returns to base)
```

- **ATK** — attack time in ticks (0 = instant)
- **HOLD** — hold duration at peak
- **DEC** — decay time to zero

### ADSR Envelope

Release is triggered by an **OFF** in the phrase's note column, or by letting go of a MIDI key.

- **ATK** — attack time
- **DEC** — decay to sustain level
- **SUS** (`00`–`FF`) — sustain level
- **REL** — release time after note off

### DRUM Envelope

Percussive shape: transient → body → tail. Identical stage machine to AHD; the name signals intent.

- **ATK** — transient attack time (typically `00`)
- **HOLD** — body duration ("thud")
- **DEC** — tail decay

### LFO

Cyclic modulation. Phase resets to 0 on each new note (RETRIG mode).

- **OSC** — shape: TRI, SIN, RMP+, RMP−, EXP+, EXP−, SQU+, SQU−, RANDOM, DRUNK
- **FREQ** (`00`–`FF`) — rate (~0.08 Hz at `00`, ~20 Hz at `FF`)

### TRIG Envelope

Behaves identically to ADSR — same ATK/DEC/SUS/REL parameters.

---

## 25. File Management

Throughout this section `<home>` is PocketTracker's home folder: on Android the folder you granted it
(section 2), and elsewhere the `PocketTracker` folder the app keeps beside itself.

### Managing files in the browser

You do not need a separate file manager. Any file browser — the one PROJECT → LOAD opens, or the one
the INSTRUMENT screen's **LOAD** button opens — can rename, delete, move and copy, using **SELECT** and **L** as
modifiers.

| Input | Action |
|---|---|
| SELECT + A | Rename the file or folder under the cursor. A keyboard opens with the current name. A name already in use is never overwritten: the status says `NAME TAKEN` and the keyboard comes back with what you typed. |
| SELECT + B | Delete it — or, inside a selection, every selected file. An `A=YES  B=NO` confirm appears first — nothing is deleted on the press itself. |
| SELECT + R | Create a folder here. A keyboard opens for the name. |

**Moving and copying several files** works like the tracker's own copy/paste:

1. **L + B** starts a selection at the cursor. Tap **L + B** again inside half a second to select
   everything in the folder.
2. **D-pad UP/DOWN** stretches the selection.
3. **B** copies the selected files, or **L + A** cuts them. Either way the selection ends and the
   status line reports how many files are on the clipboard.
4. Navigate to the destination folder and press **L + A** to paste. A cut **moves** the files; a copy
   **duplicates** them.

**L + R** cancels a selection without copying anything.

Two details worth knowing:

- **A paste never overwrites.** If the destination already holds a file of that name, the new one
  arrives as `kick_2.wav`, `kick_3.wav`, and so on.
- **A cut clipboard is spent once pasted** — the originals have moved. A copied one survives, so you
  can paste the same files into several folders in a row.

> [!TIP]
> On Android the destination can be any folder you have granted, including one on an SD card — so
> this is also how you move a project or a sample between two granted folders.

**Saving under a name that is taken.** Every save where you type a name (songs, instrument presets,
themes, scales, grooves, reverb and delay presets) asks before it replaces a file:
`INSTRUMENT EXISTS - OVERWRITE?`, `THEME EXISTS - OVERWRITE?` and so on. **A** overwrites. **B** opens
the keyboard on `<NAME>-COPY` (or `-COPY-2`, `-COPY-3`… if that is taken too), so you can keep both;
SELECT + B there cancels and nothing is saved. A preset asks even when you save it again under its own
name, because presets do not remember which file they came from. Whatever name you save under becomes
the name the instrument, scale, groove, reverb or delay row shows, and a saved theme becomes the
active one.

### Sharing a preset with its sample

A `.pti` preset only remembers where its sample is, so on another machine it plays silence. When the
instrument plays a sample or SoundFont, the SAVE PRESET keyboard shows a `SAMPLE:` line under
ABORT/APPLY; **A + LEFT/RIGHT** switches it:

- **INCLUDE** (the default) writes `<name>.ptiz`, one zip holding the preset (`preset.pti`) and the
  sample (`samples/`). A SoundFont is cut down to the chosen patch when that is possible.
- **PATH ONLY** writes the plain `.pti`.

LOAD lists both. Loading a `.ptiz` copies its sample to `<home>/Samples/Presets/<preset name>/` (a
folder of that name already there gets `_2`); a sample already unpacked there is reused. The `.ptiz`
itself is never changed. You can also drop it in `Presets/Inbox/`.

### Project files

- Format: `.twx` (JSON with a version field; `.ptp` songs from earlier builds do not open)
- Every song, instrument, scale, groove and Studio or Grain preset records the TrackWerk version that
  saved it. A file from a newer TrackWerk that this version can't open safely is refused with
  `MADE WITH TRACKWERK <version> - UPDATE TO OPEN` (or `MADE WITH A NEWER TRACKWERK`), and is left as it was.
- Location: `<home>/Projects/`
- Save: PROJECT screen → SAVE
- Load: PROJECT screen → LOAD

### Sample files

- Format: `.wav` (8/16/24/32-bit PCM or float; mono or stereo)
- Stereo WAV files are supported natively — SOURCE mode on the instrument or sample editor selects LEFT / RIGHT / STEREO / MONO non-destructively
- A "stereo" file whose two sides are exactly the same (WAV or compressed) loads as mono, using half the memory with no change to the sound. The sample editor's SOURCE reads **MONO (L=R)** for it; the file on disk is never changed, but SAVE/OVERWRITE from the sample editor writes a mono WAV
- Sample rates: any — TrackWerk compensates the pitch of a file recorded at a different rate automatically
- Loaded via: INSTRUMENT screen → **TYPE** row → **LOAD** → **A** → file browser
- SF2 and SF3 files are loaded the same way
- **Compressed audio** (`.mp3`, `.flac`, `.ogg`, `.opus`, `.m4a`) loads directly as a sample — decoded into memory with **no WAV file written** and no slice markers. The instrument remembers the original file path, so it is re-decoded automatically each time the project is reopened. FLAC is lossless, so it is the best choice when you want a small file with no quality loss. (`.opus` and `.m4a` are common voice-recording formats — phone memos, messaging-app exports.)
- **Video files** (`.mp4`, `.mkv`, `.webm`, `.3gp`, `.mov`) can instead be **converted** to samples — the audio track is extracted and saved as a WAV. See *Audio from video files* below.

### Audio from video files

PocketTracker can pull the audio track out of a video (or audio-container) file and turn it into a
sample — handy for grabbing a sound straight from a clip without a separate converter app.

- **Supported containers:** `.mp4`, `.mkv`, `.webm`, `.3gp`, `.mov`. The audio track is decoded
  with the device's built-in codecs. (`.m4a` is **not** here — it loads in place as a sample instead;
  see *Sample files* above.)
- **How:** INSTRUMENT screen → TYPE row → **LOAD** → **A** (or INST.POOL → the NAME of an empty slot → **A**) → file browser → highlight a video
  file → **A**. A keyboard appears, pre-filled with `<filename>_audio`; edit the name if you like, then
  confirm.
- **What happens:** the first audio track is extracted, **saved as a WAV** in
  `<home>/Samples/` (stereo preserved, at the file's own sample rate) and loaded into
  the current instrument. The status line shows `CONVERTED: <NAME>.WAV`.
- Because a real WAV is written, the instrument gets a normal, reusable sample file and reopens without
  re-decoding — the key difference from compressed audio (MP3 / FLAC / OGG / M4A), which is decoded in
  memory on every load.
- **Preview first:** highlight a video file and press **START** to hear it before converting.
- **Length limits:** conversion extracts up to **60 seconds**; preview is capped at **30 seconds**.
  Longer files report *"Audio too long"*. A file with no audio track — or a codec the device can't
  decode — reports an error and nothing is saved.

### WAV exports

- Format: 16-bit stereo WAV, 48000 Hz
- Location: `<home>/Renders/`
- Filenames: `ProjectName_0001.wav`, `_0002.wav`, … (auto-incremented)
- Triggered from: PROJECT screen → EXPORT → MIX

### Theme files

- Format: `.ptt` (JSON color theme)
- Saved/loaded from: SETTINGS → THEME → COLOURS → SAVE / LOAD, or the THEME EDITOR

### Studio folders

- `SysEx/`: DX7 voice banks (`.syx`) for the FM SYSEX and DX7 synths. Files are read in name order; up to 29 files are used (DX7 lists the first 24, after its 8 factory banks), unreadable or oversized ones are skipped.
- `Presets/Lyrics/`: Froggy's lyric templates (`.txt`). The first look at an empty folder writes a few starter lines.
- `Samples/Resampled/`: live resample takes, named `LiveTake_<time>_<n>.wav`.

### Loop render

In **Studio > RECORD** with the internal master as source, **LOOP RENDER** writes the song as a
seamless loop. **Left/Right** picks 1, 2, 4, 8, 16 or 32 bars, **A** renders. It starts at the SONG
cursor row (or the rows marked on SONG) and repeats them until the bars are full. What still rings at
the end is added onto the start. A bar is four beats of the song's TEMPO. The WAV goes to
`<home>/Samples/Loops/` with the tempo in its name and loop points, and loads into the first free
instrument with LOOP on.

### Resampled instruments

Created via Selection Resampling:

1. On the SONG screen, enter selection mode (**L+B**).
2. Select the rows and tracks you want to render.
3. **Double-tap A** — the SAMPLE NAME keyboard opens.
4. Confirm the name — selected tracks render offline to a WAV file.
5. A new instrument is created in the first empty slot with the rendered audio.

Output: `<home>/Samples/Resampled/Resample_0001.wav`, …

### CHOP exports

When slice markers are set in the SAMPLE EDITOR, use CHOP to export each slice as a separate WAV:

Output: `<home>/Samples/Chops/<sample name>_<time>_<n>/`, a new folder each time, written only after **A** in the CHOP preview

> [!NOTE]
> CHOP exports do not automatically load into instrument slots. After chopping, open the INSTRUMENT screen and use the file browser to load the individual slice files onto new instruments.

### The log file

- Location: `<home>/trackwerk-log.txt`
- One session, rewritten each launch, capped at 512 KB

Plain text, and readable on the device itself. It records the whole start-up — which folders were
found, how many samples loaded, which controller was detected — which is exactly what a bug report
needs and what is hardest to describe from memory. If something is wrong, attach this file.

### Recording a mic, line-in or USB interface

Studio's recorder (**RECORD**) takes a microphone, a line-in or a USB audio interface into a new WAV in
`Recordings/`, which you then open in the sample editor with **Use Take**. It works on Android, Linux
and Windows. The input list shows the system default and every input the system reports; recording,
the peak meters and the take work the same everywhere. Takes are mono or stereo, 44.1 or 48 kHz,
16-bit, up to 10 minutes.

On **Windows** it records through Windows' own audio, whatever SETTINGS > AUDIO OUT plays through.
Hearing the input while you record (monitoring) works with AUDIO OUT on SYSTEM; on an ASIO driver the
take records but you don't hear the input through TrackWerk. If Windows blocks desktop apps from the
microphone, the recorder says `WINDOWS BLOCKS THE MIC: SETTINGS > PRIVACY > MICROPHONE`: open that
page in Windows Settings and turn on **Let desktop apps access your microphone**. The iPhone USB input
is Linux only.

### YouTube in Studio > Sources

On Android, Windows and Linux desktops (not on handhelds), Studio > Sources can take audio from
YouTube. It is off until you turn it on: on **Provider**, choose YouTube and press **A** twice
(A once turns it off again).

The **Search** row has three columns (Left / Right):

- **Search** looks for exactly what you type, such as a song or an artist. The genre is not added.
- **Random** searches the chosen genre plus a sampling word (drum break, loop, rare groove...).
- **Paste link** opens the link field. Copy a YouTube link in a browser or the YouTube app, then
  press **A** to paste it and **A** again to open that video. **B** closes the field. While it is
  open, no other button does anything, so a paste never triggers another shortcut. On Android you
  can also use **Share > TrackWerk** in the YouTube app: the link waits in the field the next time
  you open Studio > Sources.

Results show each video's length. Only videos up to 15 minutes are listed; channels, playlists and
live streams are left out, and a pasted link to a longer video or a live stream is refused with the
reason. Searching also accepts a link typed or pasted as the query.

---

## 26. Workflow Tips

### Making your first phrase

1. Open **PHRASE** (R+RIGHT from SONG).
2. Cursor on row 00, column N. Press **A** — inserts default note (C-4, instrument 00).
3. Use **A+LEFT/RIGHT** to change pitch; **A+UP/DOWN** to change octave.
4. Move to the I column, use **A+LEFT/RIGHT** to select an instrument.
5. Press **START** to hear the phrase loop.

### Building a basic beat

1. Load a kick on instrument `00`, snare on `01`, hihat on `02`.
2. In PHRASE `00`: place kick at steps 00, 04, 08, 0C; snare at 04, 0C; hihat at every even step.
3. Create CHAIN `00` pointing to PHRASE `00`.
4. In SONG, put CHAIN `00` on track 0, row 00. Hit **START**.

### Transpose in chains

Rather than duplicating a phrase at a different pitch, set the TSP column in the CHAIN. `07` = +7 semitones (a perfect fifth). The same phrase plays higher with no copy.

### Swing with groove

1. Navigate to GROOVE (R+UP from PHRASE).
2. Create groove `01`: rows `0E`, `0A`, `--`.
3. In your phrase, add `GRV 01` in an FX column of step 00.
4. The track now swings.

### Modulation: Volume fade-in on a pad

1. Open INSTRUMENT for your pad, then MODS (R+UP).
2. MOD1: TYPE=AHD, DEST=VOLUME, ATK=`40`, HOLD=`20`, DEC=`60`.
3. Every note now has a volume envelope shaping its amplitude.

### Fading a track in over four bars

1. On the CHAIN screen, put four phrases on rows `00`–`03`.
2. Open the phrase on row `00`. On step `00` write `VTR 00` in FX1 and `AUS 80` in FX2 — the track
   fader starts silent, on a linear curve.
3. Open the phrase on row `03`. On step `0F` write `AUF FF` — the fader arrives at full over the whole
   four bars.
4. Both cells stay lit: the pair works across the chain. Delete the `AUF` and the `AUS` dims, because
   there is nothing to fade towards.

Swap `VTR` for `VMV` to fade the whole mix instead, or for `REV` to open a reverb send.

### Using the sample editor for sliced breaks

1. Load a drum loop WAV on an instrument.
2. On the TYPE row, move the cursor to **EDIT >** and press **A** to open the SAMPLE EDITOR.
3. On the SLICE page set MODE to TRANSIENT and TYPE to DRUMS, adjust SENS until marks land on drum hits.
4. Press SAVE / OVERWRITE to embed the cue chunk in the WAV file.
5. Back on INSTRUMENT screen, set SLICE = CUT.
6. Now each note in a phrase selects a different slice — C-4 = hit 0, C#4 = hit 1, etc.

### WAV export

1. Build your complete song.
2. Navigate to PROJECT screen.
3. Move cursor to EXPORT, select MIX and press **A**. The song renders offline — a status message shows the output filename when done.

### Customizing your theme

1. Navigate to SETTINGS (PROJECT → SETTINGS row → A).
2. Move to the THEME row, press **A**, then **A** on EARLIER THEMES to open the THEME EDITOR.
3. On row 0, use A+LEFT/RIGHT on the theme name to cycle through built-in themes (CLASSIC, AMBER, BLUE, MONO, BUBBLEGUM, BLUE OLED, AMBER OLED, CORAL CONSOLE, CREAM KEYS, CORAL OLED, CORAL DAY and the rest).
4. Move down to any color row, then LEFT/RIGHT to select R/G/B, and A+LEFT/RIGHT to adjust.
5. When you are happy with the look, move back to row 0, move RIGHT to SAVE, and press A.

---

## 27. Configuration File (config.json)

Some things are easier to set in a text file than on a 640×480 screen. `config.json` lives in
PocketTracker's home folder, beside the `Projects` and `Samples` directories, and covers these:
**your controller's button layout**, **your keyboard and controller bindings**, **how fast a held
direction repeats**, and **which folder a load browse opens at**.

It is the opposite of `settings.json`, which the app writes whenever you change something on the
SETTINGS screen. **`config.json` is yours** — the app reads it once at startup and never writes to it
again.

**Finding it.** The app creates a starter copy filled in with everything at its current value — on
first launch, or on Android on the first launch after you have granted it a folder to live in. So the file already shows you the exact shape and spelling of every option, and as
seeded it changes nothing. Open it in any text editor, change what you want, and **restart the app**.

Beside it sits `config.example.json`: every setting at its default, kept up to date by the app. If
your `config.json` is from an older version, the newer settings are there — copy the lines you want
across. Edits to the example itself are lost.

Every key is optional. Delete a line to go back to the built-in default. A missing, empty or
malformed file costs you nothing — the defaults simply stand.

### Controller button layout

```json
"controller": { "abxy": "auto" }
```

| Value | Meaning |
|---|---|
| `auto` | **Default.** Trust the controller's own report. |
| `nintendo` | The button printed **A** is the **right** one in the ABXY cluster. |
| `xbox` | The button printed **A** is the **bottom** one. |

Most controllers report their buttons correctly and `auto` is right — a handheld's built-in pad and a
real Switch Pro controller both work with nothing configured.

The exception is a pad that misreports itself. Many third-party controllers, and **8BitDo pads in
XInput mode in particular**, tell the computer they are Xbox 360 controllers. Their buttons are
printed the Nintendo way round, but the app is told the Xbox layout, and the result is unmistakable:
**A and B do each other's jobs** (as do X and Y).

Set `"abxy": "nintendo"` and both pairs swap back together.

This can't be detected automatically — the controller is answering the question wrongly, and nothing
downstream can tell. That is why it's a setting.

> **On a handheld:** PortMaster already offers an x360/nintendo choice that does the same thing. Use
> one or the other. Setting **both** swaps twice and leaves you exactly where you started.

### Keyboard bindings

Relevant on the Windows and Linux desktop builds. The defaults are:

```json
"keyboard": {
  "DPAD_UP":    ["W", "Up"],
  "DPAD_DOWN":  ["S", "Down"],
  "DPAD_LEFT":  ["A", "Left"],
  "DPAD_RIGHT": ["D", "Right"],
  "A":      ["K", "Return"],
  "B":      ["J", "Escape"],
  "L":      ["U"],
  "R":      ["I"],
  "SELECT": ["Left Shift"],
  "START":  ["Space"]
}
```

Those ten names are the complete set. Each takes a list of keys of any length.

**A button you list replaces its defaults, and takes the keys it lists away from any other button.**
A button you leave out keeps its defaults. So `"SELECT": ["K"]` alone moves `K` from **A** to
**SELECT**, and **A** keeps `Return`. To free a button entirely, list it as `[]`.

**Key names** are SDL's, and their spelling is not guessable — some are spaced and some are not.
Copy them from here:

| | |
|---|---|
| Letters, digits | `"K"` `"Z"` `"1"` — always capitalised |
| Modifiers | `"Left Shift"` `"Right Shift"` `"Left Ctrl"` `"Right Ctrl"` `"Left Alt"` `"Left GUI"` |
| Editing | `"Return"` `"Escape"` `"Space"` `"Tab"` `"Backspace"` `"Insert"` `"Delete"` |
| Arrows | `"Up"` `"Down"` `"Left"` `"Right"` |
| Navigation | `"Home"` `"End"` `"PageUp"` `"PageDown"` — note: **no space** |
| Locks etc. | `"CapsLock"` `"PrintScreen"` — also no space |
| Function | `"F1"` … `"F12"` |
| Keypad | `"Keypad 0"` … `"Keypad 9"`, `"Keypad Enter"`, `"Keypad +"` — these **do** have a space |

If you're unsure, the starter file the app wrote is the reliable reference: anything appearing there
is known to work.

**If a rebind doesn't seem to happen, read the app's log.** An unrecognised key name is reported by
name and skipped; that one binding is lost and nothing else is. `"Ctrl"` is the usual culprit — it
has to be `"Left Ctrl"` or `"Right Ctrl"`.

If you list the same key under two buttons, only one of them gets it, and the log says which.

On Android the hardware **Back** key is always **B**, whatever this section says — so a file you
edited on a desktop can't leave you unable to back out of a screen on a phone.

### Controller bindings

The same idea for a gamepad or a handheld's built-in buttons. Nothing needs listing unless you want a
change; the defaults are:

```json
"gamepad": {
  "DPAD_UP":    ["dpup"],
  "DPAD_DOWN":  ["dpdown"],
  "DPAD_LEFT":  ["dpleft"],
  "DPAD_RIGHT": ["dpright"],
  "A":      ["a", "x"],
  "B":      ["b", "y"],
  "L":      ["leftshoulder"],
  "R":      ["rightshoulder"],
  "SELECT": ["back"],
  "START":  ["start"]
}
```

X and Y do the same as A and B out of the box, so they are free to take something else. To put START
and SELECT on Y and X:

```json
"gamepad": {
  "START":  ["start", "y"],
  "SELECT": ["back", "x"]
}
```

The rules are the keyboard's: a listed button replaces its defaults and takes what it lists from
any other button, so these two lines are all it takes — A and B keep their own buttons.

Names are what is **printed** on the pad: `a` `b` `x` `y`, `back` (SELECT), `start`, `leftshoulder`,
`rightshoulder`, `dpup` `dpdown` `dpleft` `dpright`. `leftstick` and `rightstick` (pressing a stick
in), `guide` and `paddle1`–`paddle4` work too where the pad has them, and so do the triggers,
`lefttrigger` and `righttrigger` (L2/R2), which do nothing until you bind them. If **ABXY** on the
SETTINGS screen is set to NINTENDO, `y` still means the button printed Y. The sticks cannot be bound.

> **On a Miyoo Mini** this section takes the Miyoo's own button names: `UP` `DOWN` `LEFT` `RIGHT`
> `A` `B` `X` `Y` `L1` `L2` `R1` `R2` `SELECT` `START` `MENU`, and `L` / `R` for both shoulders on a
> side. For the shoulders on X and Y: `"L": ["X"], "R": ["Y"]`. A file from an older version that
> lists them under `keyboard`, with names like `"Left Shift"`, still works.

### Key repeat

```json
"repeat": { "delay": 400, "interval": 32 }
```

How a held direction (or A/B + direction) repeats, in milliseconds. **delay** is the wait before it
starts repeating (100–2000). **interval** is the gap between repeats at full speed (16–500): the
repeat starts at twice that and speeds up to it over about a second. Smaller is faster. A value out
of range is pulled back into it, and the log says so.

### Default folders

```json
"folders": {
  "samples":     "Samples",
  "soundfonts":  "Soundfonts",
  "instruments": "Instruments",
  "projects":    "Projects",
  "themes":      "Themes"
}
```

Sets the folder each **load** browse starts in. If your samples live somewhere outside the
PocketTracker folder, this saves climbing out of it every time.

**A plain name is inside your PocketTracker folder**, and can be several levels deep:
`"samples": "Samples/Packs/Breaks"` starts a sample load two folders down. This is how the starter
file is written, and it is what makes the file portable — copy it to another device and it still
means the same thing.

**A path beginning with `/` (or a Windows drive, `C:\Music`) is used exactly as written**, so a
sample library that lives nowhere near PocketTracker is still one line away.

A folder that doesn't exist — or that this device cannot read — is ignored, and that category quietly
falls back to its default. A typo, a folder you've since moved, or a config file carried over from
another machine costs one convenience, never a broken file browser.

**A path written under someone else's PocketTracker folder still works.** If the file came off another
device, or was written before this one moved its home folder, a value like
`/storage/emulated/0/Documents/PocketTracker/Samples` is matched up to its `PocketTracker/` part and
re-read against *your* home folder — the same thing that happens to the sample paths inside a project
you copy between devices. Only the part below `PocketTracker/` is kept, so a folder that was never
inside one falls back to the default instead of being guessed at.

> **On Android**, a folder outside your home folder has to be granted before the app can see it —
> `ADD FOLDER...` at the top of the browser (section 2). Reaching one that way is easier than naming
> it here: the granted path is not something you can type, and a plain `/storage/emulated/0/...` path
> is not readable at all unless it is inside the folder you granted.

This changes only where browsing **starts**. It does not move where anything is **saved** — renders,
exports and sample-editor saves keep their own folders.

> **Related:** the SETTINGS screen's **FOLDER** row (`REMEMBER` / `REFRESH`) is a separate, smaller
> convenience — with `REMEMBER`, a sample load reopens at the folder you last loaded a sample from,
> for that session. It takes priority over `folders.samples` once you've loaded something.

---

## Appendix: Controls Cheat Sheet

*Print this page and keep it handy.*

---

### UNIVERSAL — work on every screen

| Input | Action |
|---|---|
| D-pad | Move cursor |
| A | Insert / confirm |
| A + LEFT / RIGHT | Edit value (+1 / −1) |
| A + UP / DOWN | Edit value (+16 / −16, or ±1 octave for notes) |
| A + B | Delete / clear value |
| B | Back / cancel (nothing on a grid outside a selection) |
| START | Play / Stop |

---

### SCREEN NAVIGATION

| Input | Action |
|---|---|
| R + RIGHT / LEFT | Move between columns (SONG → CHAIN → PHRASE → INST → TABLE) |
| R + UP | Move to screen above in current column |
| R + DOWN | Move to screen below in current column |

**Quick nav:**

| From | To | How |
|---|---|---|
| Any Row 2 screen | GROOVE | R + UP (column 2) |
| GROOVE | SCALE | R + UP (column 2) |
| SCALE | CHORD | R + UP |
| INSTRUMENT | MODULATION | R + UP (column 3) |
| Any Row 2 screen | MIXER | R + DOWN |
| MIXER | EFFECTS | R + DOWN |
| SONG or CHAIN | PROJECT | R + UP (column 0 or 1) |

**Popup screens:**

| Screen | How to open |
|---|---|
| SAMPLE EDITOR | INSTRUMENT → TYPE row → cursor on **EDIT >** → **A** |
| EQ EDITOR | INSTRUMENT / INST.POOL / MIXER / EFFECTS → cursor on EQ → A; close with B |
| SETTINGS | PROJECT → cursor on SETTINGS → A |
| THEME EDITOR | SETTINGS → THEME → EARLIER THEMES → A |

---

### CONTEXT NAVIGATION — B + D-pad

| Input | Screen | Action |
|---|---|---|
| B + LEFT / RIGHT | PHRASE | NAV = SONG: another track's phrase at this chain row. NAV = POOL: previous / next phrase |
| B + LEFT / RIGHT | CHAIN | NAV = SONG: the next filled song cell left / right. NAV = POOL: previous / next chain |
| B + LEFT / RIGHT | INSTRUMENT | Previous / next instrument |
| B + LEFT / RIGHT | TABLE | Previous / next table |
| B + LEFT / RIGHT | GROOVE | Previous / next groove |
| B + LEFT / RIGHT | MODULATION | Previous / next instrument (mods follow) |
| B + UP / DOWN | SONG | Page up / down (16 rows) |
| B + UP / DOWN | INSTRUMENT, MODULATION | Jump 16 instruments |
| B + UP / DOWN | TABLE | Jump 16 tables |
| B + UP / DOWN | CHAIN, PHRASE | NAV = SONG: walk the song or the chain. NAV = POOL: jump 16 chains or phrases |

---

### COPY / PASTE — PHRASE, CHAIN, SONG, TABLE

| Input | Action |
|---|---|
| L + B | Enter selection mode (tap again quickly: CELL → ROW → SCREEN; later: leave) |
| B *(in selection)* | Copy, exit selection |
| L + A *(in selection)* | Cut (copy + clear), exit selection |
| L + A *(outside selection)* | Paste at cursor |
| A + B *(in selection)* | Delete selection (no clipboard), exit |
| A + D-pad *(in selection)* | Change the cursor's column on every selected row |
| L + B + A | Deep-clone the chain / phrase under the cursor (PHRASE: the chain then plays the copy) |
| L + D-pad | Fill rows from one cell (PHRASE) |
| L + R *(in selection)* | Leave selection mode; the copy buffer survives |
| L + R *(outside selection)* | Clear the copy buffer |

---

### PLAYBACK

| Input | Action |
|---|---|
| START | Play / Stop |
| START on SONG | Play from current row |
| START on CHAIN | Play current chain |
| START on PHRASE, INSTRUMENT, MODULATION, TABLE | Play current phrase (loops) |
| R + START on CHAIN, PHRASE, INSTRUMENT, INST.POOL, MODULATION, TABLE, GROOVE, SCALE | Play the whole song from where you came through / stop |
| A + START on INSTRUMENT, MODULATION, TABLE | Preview instrument |
| START on SAMPLE EDITOR | Preview sample |
| START in file browser | Preview highlighted WAV |

---

### FILE BROWSER

| Input | Action |
|---|---|
| D-pad UP / DOWN | Move through files / folders |
| A | Load file / enter folder |
| A on `..`, or R + LEFT | Go up one directory level (on Windows, above a drive's root: the list of drives) |
| B | Close the browser |
| START | Preview highlighted WAV |
| SELECT + A | Rename |
| SELECT + B | Delete, or delete the selection (asks first) |
| SELECT + R | New folder |
| L + B | Start a file selection (tap again: select all) |
| B *(in selection)* | Copy the selected files |
| L + A *(in selection)* | Cut them |
| L + A *(outside selection)* | Paste them here |
| L + R | Cancel the file selection |

---

### SONG SCREEN

| Input | Action |
|---|---|
| A | Insert last-used chain ID |
| A + LEFT / RIGHT | ±1 chain ID |
| A + UP / DOWN | ±16 chain IDs |
| A + B | Delete (set to --) |
| B + UP / DOWN | Page up / down (16 rows) |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope or the song map |

---

### CHAIN SCREEN

| Input | Action |
|---|---|
| A | Insert last-used phrase / TSP |
| A + LEFT / RIGHT | ±1 |
| A + UP / DOWN | ±16 (PHR), ±12 semitones (TSP) |
| A + B | Delete slot |
| B + LEFT / RIGHT | NAV = SONG: next filled song cell left / right. NAV = POOL: previous / next chain |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope or the chain's melody |

---

### PHRASE SCREEN

| Input | Action |
|---|---|
| A | Insert the last note (empty note) or last command (empty FX type) |
| A + LEFT / RIGHT | ±1 semitone (note), ±1 (other) |
| A + UP / DOWN | ±1 octave (note), ±16 (other) |
| A + B | Clear note / FX; V back to 7F; OFF on an empty note |
| B + LEFT / RIGHT | NAV = SONG: another track's phrase. NAV = POOL: previous / next phrase |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope, NOTES or VELOCITY |

---

### INSTRUMENT SCREEN

| Input | Action |
|---|---|
| A (on TYPE row, LOAD) | Open file browser |
| A (on TYPE row, EDIT >) | Open SAMPLE EDITOR |
| A (on NAME) | Edit instrument name |
| A (on EQ) | Open EQ EDITOR |
| A + LEFT / RIGHT | Edit current parameter |
| A + B | Reset to default |
| B + LEFT / RIGHT | Previous / next instrument |
| B + UP / DOWN | Jump 16 instruments |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope or the sample |

---

### SAMPLE EDITOR

| Input | Action |
|---|---|
| R + UP / DOWN | Zoom in / out, from any row |
| R + LEFT / RIGHT | Change page: SLICE, EDIT, FX, FILE |
| A + LEFT / RIGHT | Zoom in / out (cursor on the ZOOM cell) |
| A + D-pad (on START / END) | Move the selection edge — LEFT/RIGHT fine, UP/DOWN coarse |
| A + D-pad (on the slice START) | Move the mark — LEFT/RIGHT fine, UP/DOWN coarse |
| A + B (on SLICE or the slice START) | Delete the mark, or put a moved one back |
| A (on SLICE or the slice START, while playing) | Put a mark at the playhead |
| A (on EQ-effect slot) | Open EQ EDITOR |
| START | Preview sample |
| B | Close (asks first if there are unsaved changes) |

---

### TABLE SCREEN

| Input | Action |
|---|---|
| A + LEFT / RIGHT | Edit value |
| A + B | Delete value |
| B + LEFT / RIGHT | Previous / next table |
| B + UP / DOWN | Jump 16 tables |
| L + B | Enter selection mode |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope or the table's graphs |

---

### GROOVE SCREEN

| Input | Action |
|---|---|
| D-pad UP / DOWN | Move between rows |
| D-pad RIGHT / LEFT | Move into the panel and back |
| A | SAVE / LOAD, or add a step on a `--` row |
| A + LEFT / RIGHT | Edit tick value, pick a built-in groove, or set QNT |
| A + UP / DOWN | Large step |
| A + B | Clear row, or back to STRAIGHT |
| B + UP / DOWN | Set QNT |
| B + LEFT / RIGHT | Previous / next groove |

---

### CHORD SCREEN

| Input | Action |
|---|---|
| A + UP / DOWN | A note up or down a semitone |
| A + LEFT / RIGHT | A note up or down an octave; on SLOT, NAME or VOICING, step through |
| A | NAME: type a name. SAVE / LOAD: run it. `--` note: bring a note back |
| A + B | Clear a note |
| B + LEFT / RIGHT | Previous / next chord |
| START | Hear the chord |
| R + DOWN | Back to SCALE |

---

### MODULATION SCREEN

| Input | Action |
|---|---|
| D-pad UP / DOWN | Move between parameters |
| D-pad LEFT / RIGHT | Switch between paired slots |
| A + LEFT / RIGHT | Edit value |
| A + UP / DOWN | Large step |
| A + B | Reset to default |
| B + LEFT / RIGHT | Previous / next instrument |
| B + UP / DOWN | Jump 16 instruments |
| SELECT + LEFT / RIGHT | Top strip: the oscilloscope or the slot's curve |

---

### MIXER SCREEN

| Input | Action |
|---|---|
| D-pad LEFT / RIGHT | Select track column |
| D-pad UP / DOWN | Move between rows |
| A + LEFT / RIGHT | ±1 |
| A + UP / DOWN | ±16 |
| A (on master EQ) | Open EQ EDITOR |

---

### EQ EDITOR

Open with **A** on an EQ cell.

| Input | Action |
|---|---|
| D-pad LEFT / RIGHT | Switch between bands 1–3 |
| D-pad UP / DOWN | Move between parameters |
| A + LEFT / RIGHT | Edit value |
| A + UP / DOWN | Large step |
| B + LEFT / RIGHT | Switch EQ preset slot |
| B | Close and apply |

---

### THEME EDITOR

| Input | Action |
|---|---|
| D-pad UP / DOWN | Move between color rows |
| D-pad LEFT / RIGHT | Move between R / G / B (color rows) or name / SAVE / LOAD (row 0) |
| A + LEFT / RIGHT | ±1 to selected channel |
| A + UP / DOWN | ±16 to selected channel |
| B | Close |

---

### EFFECTS QUICK REFERENCE

| Code | Name | Value | Notes |
|---|---|---|---|
| ARP | Arpeggio | `XY` = intervals | Persists — cancel with `ARP 00` |
| ARC | Arpeggio Config | `XY` | High nibble=mode (0=UP 1=DN 2=PP 3=RND), low=speed |
| CHD | Chord | `XY` | X = one of the 16 chords of bank 1 (CHORD screen), Y = inversion and layout. This row's note only. ARC right of it strums it. In a table: columns at TIC 00, FC, FE. On a synth it replaces the synth's own chord; most synths need VOICE MODE POLY |
| CH2, CH3, CH4 | Chord from bank 2, 3, 4 | `XY` | As CHD, from chord bank 2, 3 or 4 |
| CHA | Chance | `XY` | X = chance of the nearest filled FX to its left (or the note), Y = to its right (0=never F=always) |
| NTH | Nth Pass | `XY` | The row plays on pass X of every Y passes of its phrase (Y=0: on pass X only). Phrase only |
| PRB | Probability | `XX` | The row plays with a chance of XX/256 on each pass (00 and FF always). Same rows every play and export. Phrase only |
| LAT | Latency | `XX` ticks | Delays row trigger |
| GRV | Groove | `XX` | Assigns groove to this track |
| HOP | Hop/Jump | `XY` | Phrase: next phrase starts at row Y (FF=stop track). Table: jump to row Y, X times (0=forever) |
| KIL | Kill | `XX` ticks | Stop after XX ticks (00=now, 0C=next step) |
| OFF | Offset | `XX` | Sample start position jump |
| PIT | Pitch Offset | `XX` signed | 00–7F up, 80–FF down |
| PSL | Pitch Slide | `XX` ticks | Portamento |
| LEG | Legato | `XX` ticks | The sounding note moves to this pitch without restarting; `00` = at once. Phrase only |
| PBN | Pitch Bend | `XX` | 00–7F up, 80–FF down — **persists** |
| PVB | Vibrato | `XY` | X=speed, Y=depth — **persists** |
| PVX | Extreme Vibrato | `XY` | 4× deeper, 2× faster than PVB |
| RPT | Repeat/Retrigger | `XY` | Y=0: every X ticks; Y≠0: fade — **persists** |
| RND | Randomize | `XY` | Adds `00`–`XY` at random to the last FX above it in the column |
| RNL | Randomize Left | `XY` | Adds `00`–`XY` at random to the FX on its left; in FX1, `X` = note, `Y` = instrument |
| SLI | Slice Index | `XX` | Direct slice selection |
| TBL | Table Set | `XX` | Override instrument's table |
| THO | Table Hop | `XX` | Jump table to row 0X |
| TIC | Tick Rate | `XX` | Table speed (00=trigger 06=default FC=octave FE=note FF=200Hz) |
| VOL | Volume | `XX` | Immediate volume at this tick |
| PAN | Pan | `XX` | Per-note pan (00=L 80=center FF=R); next note reverts |
| BCK | Direction | `0X` | Sampler: 00=reverse 01=forward; flip live to scratch |
| REV | Reverb Send | `XX` | Per-note reverb send level |
| DEL | Delay Send | `XX` | Per-note delay send level |
| EQN | EQ (note) | `XX` | Per-note EQ preset slot (00–7F) |
| EQM | EQ (mixer) | `XX` | Master EQ preset slot; holds till next EQM, resets on stop |
| VTR | Track Fader | `XX` | This track's MIXER fader; replaces it, **persists**, restored on stop |
| VMV | Master Fader | `XX` | The master fader, from any track; replaces it, **persists**, restored on stop |
| TIM | Delay Time | `XX` | The delay's echo time (00–FF = 0–2 s), from any track; the repeats bend in pitch as it moves. Replaces the DELAY screen's time, **persists**, restored on stop |
| AUS | Automation Start | `XX` = curve | Fades the automatable effect to its LEFT (00=ease-in 80=linear FF=ease-out) |
| AUF | Automation Finish | `XX` | Destination value; a later step, may be a later phrase of the same chain |
| TPO | Tempo | `XX` | The song's tempo from this row, for every track. Phrase only |
| RNN | Random Note | `XY` | A random note within `Y` of this one (X: 0=semitones 1=in scale 2=octaves). Phrase only |
| RNS | Random Slice | `XY` | A random slice from `X` to `Y`. Phrase only |
| EUC | Euclidean Roll | `XY` | `X` hits spread over `Y`+1 rows, until a new note, OFF, KIL or `EUC 00`. Phrase only |
| REP | Repeat Previous | `XX` signed | Repeats the FX on its left on the rows below, changed by `XX` each row (80=same). Phrase only |
| RTO | Repeat Limit | `XX` | The value REP stops at. Phrase only |
| SPD | Track Speed | `0X` | 01=half 02=normal 04=double, **persists**, resets on stop. Phrase only |
| GGR | Groove, Every Track | `XX` | GRV for all tracks. Phrase only |
| SNG | Song Jump | `XX` signed | At the phrase's end the song skips or goes back rows (80=next row). SONG and exports only |
| VSL | Volume Slide | `XX` signed | Volume change per tick (80=stop), until a new note or VOL |
| EAT, EDC, ERL | Attack, Decay, Release | `XX` ticks | The volume envelope's, for this note |
| ESU | Sustain | `XX` | The volume envelope's level, for this note |
| MRT | Restart MODs | mask | MOD 1=01 2=02 3=04 4=08, added up |
| MKL | Hold MODs | mask | The same MODs at zero until the next note or MRT |
| SEN | Sample End | `XX` | This note's sample end (80=half) |
| SLP | Loop Mode | `0X` | This note's: 00=instrument 01=one-shot 02=loop 03=ping-pong |
| M1A–M4A | MOD Amount | `XX` signed | Added to that MOD's AMT for this note (80=no change); M5A–M8A do nothing yet |
| CUT | Filter Cutoff | `XX` | This note's filter cutoff (20 Hz–20 kHz, log). Needs a FILTER TYPE on the instrument |
| RES | Filter Resonance | `XX` | This note's filter resonance. Needs a FILTER TYPE on the instrument |
| LPF | Low-Pass On | `XX` | Switches a low-pass on for this note at cutoff `XX` |
| HPF | High-Pass On | `XX` | Switches a high-pass on for this note at cutoff `XX` |
| BPF | Band-Pass On | `XX` | Switches a band-pass on for this note at centre `XX` |
| DRV | Overdrive | `XX` | This note's overdrive, `00` clean to `FF` heavy |
| CRU | Crush + Downsample | `XY` | `X` = bits crushed, `Y` = rate drop; both `0` = clean |
| FIN | Fine Tune | `XX` | `80` in tune, a semitone either way; retunes a note already playing |
| TSX | Transpose Multiplier | `XX` | How far TSP moves this note: `01` normal, `00` not at all, `FF` the other way. Phrase only |
| INS | Instrument | `XX` | This note plays instrument `XX` (00–7F); randomize it with RND or RNL. On a table row it hands the note on to that instrument and its table |
| SCA | Track Scale | `XY` | Puts this track on scale `Y`, its tuning too, in key `X` (`0`=C … `B`=B); resets on stop |
| SCG | Global Scale | `XY` | The same for all eight tracks |
| MPG | MIDI Program | `XX` | Program change (00–7F) on an EXTERNAL instrument's channel |
| MPB | MIDI Bend | `XX` | Pitch bend position (00=down 80=centre FF=up); EXTERNAL only, centred on stop |
| CCA–CCD | MIDI CC slot | `XX` | Value for the controller in the EXTERNAL instrument's CC A–D row |

---

### HEX / NOTE QUICK REFERENCE

```
 Dec  Hex  |  Dec  Hex
   0   00  |  128   80
  16   10  |  160   A0
  32   20  |  192   C0
  64   40  |  224   E0
  96   60  |  255   FF
```

```
Note offsets:  C   C#  D   D#  E   F   F#  G   G#  A   A#  B
               00  01  02  03  04  05  06  07  08  09  0A  0B
```

- **Middle C** = `C-4` = MIDI 60
- **Full volume** = `FF` · **PAN center** = `80`
- **+1 octave** = +12 semitones = `0C`
- **+1 perfect fifth** = +7 semitones = `07`

---

*PocketTracker is open-source (GPL-3.0). Contributions and bug reports welcome.*

---

## Appendix: Studio

Studio is where sounds are made and shaped: synths, effects, the master stage, Punch, recording, Drumlab, Sources and Harmony. This appendix is its full reference.

**Opening and leaving Studio.** **R + SELECT** opens Studio on the Synth page for the current instrument; **L + SELECT** opens it on Punch. **B** (a tap) returns to the tracker. **START** plays and stops the song as usual.

**Sections.** Studio has eight sections, in this order: Synth, FX, Master, Punch, Record, Drumlab, Sources, Harmony. **B + LEFT/RIGHT** steps to the previous or next one. **B + SELECT** opens a list of all eight: UP/DOWN chooses, **A** opens, **B** goes back. Changing section stops any preview there.

**Help in Studio.** **SELECT** opens a short QUICK HELP for the page you are on. **A** switches to the detailed help, which has three pages (Workflow, Controls, Current context; LEFT/RIGHT) for each of nine topics (UP/DOWN). **B** or **SELECT** closes it. Opening help stops a held Punch or a preview.

**Synth page.** The rows are TARGET SLOT, SYNTH MODEL, PRESET, three macros (HARMONICS, TIMBRE, MORPH on most models; each model names its own), and APPLY. A multi-engine synth has one more row under SYNTH MODEL, its engine (see "Multi-engine synths" below). The built-in engines have 16 sounds each. A synth that comes with its maker's own bank offers all of it: 351 on OB POLY, 256 on DX7, 101 on D500, 57 on JUNO-60, 52 on JX10.

- **A** on SYNTH MODEL or PRESET opens the picker. **Hold L** to audition while you browse.
- **A + arrows** edits a value (UP/DOWN in larger steps). **R + LEFT/RIGHT** changes page. **Hold L** auditions the sound.
- The page header reads **DRAFT** until the sound is in the slot. **A** on APPLY puts it in; if the slot already holds a sample, SoundFont or another sound, it asks first (`A AGAIN: REPLACE`). From then on it reads **LIVE**: edits reach the instrument at once.
- On the bottom row, RIGHT selects **A/B**. **A** stores the current sound as A; edit freely, then **A** on A/B swaps between your two versions while you listen. **A + UP** stores the current sound as a new A.
- Pages: the macros, one or more Engine pages, Filter / Drive, Amplifier / Tune, ADSR envelope and XY pad. On the XY pad, hold **L** and use the D-pad to move the dot: X and Y are the first two macros.

**Synth page in the new look.** In every look but the earlier one, the page has two views with the same settings.

- **Simple** (it opens here): the three macros large, and under them FILTER, AMP (with its envelope), RACK and XY PAD. At the
  foot are the slot, the engine of a multi-engine synth, APPLY / LIVE, A/B and the output level. A small tab at the right
  names the next page of large settings.
- **Advanced** (**A** on `ADVANCED >`): one tab for each group of the synth's settings, with their waves and curves above. Every
  setting of the synth is here, also the ones Simple leaves out.
  The other Studio sections are out of reach until you go back.
- **The effects rack** (**RACK**): four effects in a row after the instrument's own sound, saved with it in the song and in
  its `.pti`. Each line is a slot: the effect, on or off, the mix with the dry sound, and the effect's main knob.
  **A + D-pad** changes a value, **A + B** on the effect empties the slot, **A** on a slot opens all its knobs, and there
  **PLACE** moves the effect to another slot. The effects are DISTORTION, FILTER, EQ, COMPRESSOR, CHORUS, FLANGER, PHASER,
  RING / SHIFT, DELAY and REVERB. Each track that plays the instrument has its own echoes and tails.
- **Samples and SoundFonts** have the rack too: open Studio on their slot and it is the page you see. For a granular sample
  it is the page after its own (**R + Left / Right**). Choosing a synth on **MODEL** starts a synth for that slot.
- An FM synth's operators are one tab, **OPS**: choose one, and its settings fill the page in its colour. **A** on an
  operator's name turns it off and on. The lines between the names show which operator changes the sound of which.
- **DX7, YM2612, YM2151, OPL3 and OPLL** show the whole voice: **VOICE** (algorithm, feedback, pitch envelope), **OPS** and
  **LFO**, where the chip has them. **D500 and PICO D5** show the whole patch: **PATCH**, **TONE** and **LFO** (Upper or
  Lower tone), and **WAVE**, **FILTER**, **FILTER ENV** and **AMP** for each of the four partials. A change starts from the
  chosen voice, belongs to this instrument and is saved with the song; another voice or preset clears it.

| Key | Simple | Advanced |
|---|---|---|
| D-pad | Move to any setting, name or button | The same |
| A on an operator's or partial's name | - | Turn it off or on |
| A + LEFT/RIGHT, A + UP/DOWN | Small steps, large steps | The same |
| A + B | The sound's own value back | The same |
| R + LEFT/RIGHT | Next page | Next tab |
| B + LEFT/RIGHT | Next Studio section | Next operator, partial or tone, on the same setting |
| B | Back to the tracker | Back to Simple, where you were |
| Hold L | Hear the sound | The same |

Without the shoulder keys: go **UP** from the settings to the operators' names, **UP** again to the tabs, **LEFT/RIGHT** to
choose, **DOWN** to go back in.

**Sound browser.** In the PRESET picker, LEFT/RIGHT moves along the tabs MODEL, FAV, RECENT, ALL, BASS, LEAD, KEYS, CHORD, PAD, TEXTURE, FX and DRUM. MODEL lists all the current model's sounds; the others list the factory instrument presets by type. UP/DOWN chooses a sound, **A + UP/DOWN** moves a page.

| Key | Does |
|---|---|
| Hold L | Listen; the slot is not changed |
| A + LEFT/RIGHT | Preview level (10–200 %, preview only) |
| A | Use the sound in this slot; A again keeps it |
| B | Undo and close |
| R | Star a factory sound; starred sounds are on FAV (up to 64) |

RECENT holds the last 24 sounds used.

**FM SYSEX (retired).** The DX7 below has taken its place. A song or instrument preset that uses FM SYSEX opens with the DX7, playing the same voice (built-in, from a `.syx` file, or changed by the operator knobs), with Brightness, Envelope and Velocity kept. Output tone and Drive aren't carried over, and the DX7 sounds a little different and quieter, so check the instrument's VOLUME. FM SYSEX is listed only in a build without the DX7, where it works as follows. It plays DX7-format voices. The **Bank** row offers three built-in banks, then each `.syx` file in the `SysEx/` folder. **Voice** picks one of the bank's 32 voices. The song keeps a copy of the chosen voice, so it plays the same even without the bank file. Brightness and Envelope sound as stored at their centre; Velocity is the key strength the voice responds to. Only DX7 voice banks are read: other SysEx dumps are skipped. Its operator controls change the voice as the DX7's front panel does: **Algorithm** (1 to 32, which operators modulate which), **Feedback** (0 to 7), each operator's **Op level** (0 to 99) and the **Op 1** to **Op 6** switches, which silence an operator. At **Patch** (the start) each plays the voice's own value, so a voice sounds as stored until you turn one. Picking another voice or preset puts them all back to **Patch**, so it plays as stored; the voice itself is never changed. The synth's picture draws the algorithm playing now: the carriers on the bottom row, each modulator above the operator it modulates, the feedback loop, and each operator as bright as its level.

**DX7 (Vintage Chips).** The DX7's own FM engine: msfa, the engine Dexed grew from, with the DX7's envelopes, keyboard scaling, pitch envelope and LFO. It takes FM SYSEX's place. The **Bank** row offers the DX7's eight factory banks, ROM1A to ROM4B, then the `.syx` files of the `SysEx/` folder; **Voice** picks one of the bank's 32 voices. A factory voice is built into the app; a voice from a file is copied into the song, as with FM SYSEX. The named sounds are all 256 factory voices, sixteen favourites first. **Brightness** turns the modulators up or down (up to about 12 dB), **Envelope** makes every envelope of the voice up to 16 times faster or slower, both as stored at their centre; **Velocity** is the key strength the voice answers (about 80 % is the DX7's neutral). The voice, the macros and the bank are read when a note starts, so a change is heard from the next note. The voice's envelopes hold their sustain for the whole note; an **OFF** then plays the voice's own release. The operators themselves (algorithm, frequencies, levels, envelopes) are on the Studio's **ADVANCED** view.

**PICO D5 and PICO M1 (your own ROMs).** Copies of the Roland D-50 and the Korg M1 that play only from your own ROM dumps, put in the `ROMS/D5/` and `ROMS/M1/` folders of TrackWerk's data folder. The Synth Lab's **LOAD ROMS** fills them on a PC; on a phone or handheld, copy the two folders over. TrackWerk reads them when it starts. Without them the synth is silent and SELECT's help says **NEEDS YOUR ROM FILES**. The first import installs what the synth needs to run; later imports only add to it, so the synth keeps working. Each SysEx dump is a **Bank**: A is the factory one (`PND50-00.syx` for the D-50, `M1preld.syx` for the M1), then B, C… up to P, in the order you added them. The M1 takes ALL DATA dumps and dumps of its 100 programs alone, which use bank A's drum kits; the D-50 takes full banks and single patches. A new dump plays at once, without a restart; banks are never replaced or removed. **Patch** (D5, 64 per bank) and **Program** (M1, 100 per bank) show the number and the name as the hardware's display does: `11 Fantasia`, `00 Universe`. A song keeps its bank and sound; if that bank isn't loaded, it plays bank A. A **D-50 memory card** (M-256D, PN-D50) works too: give LOAD ROMS its raw 32 KB image, under any name, and its 64 patches become a bank. Patches that use reverb types 17 to 32 play the card's own reverbs. D-50 cards never held samples: every wave is in the D-50's own ROMs. A damaged or cut-short image is refused, and the ROMs list names it.

**M1 sound cards.** PICO M1 also reads your own dumps of the M1's cards, from the same `ROMS/M1/` folder or through **LOAD ROMS**. TrackWerk knows them by their content, so any file name works. A **sound card** (MSC series, up to 1 MB) brings its own multisounds and drum sounds. A **program card** (MPC series, 32 KB) becomes a bank, like a SysEx dump. The M1 had one slot for sound cards; here each bank has its own. A bank plays with the card whose file has the same name, or else the same Korg number (`MPC-03` with `MSC-03`), or else with the first card you added. The bank's name shows the card when its programs use one: `B MPC-03 + MSC-03`. Without the card it behaves as the M1 does with an empty slot: a card multisound plays the internal one with the same number, and a card drum is silent. Those programs are marked **(no card)**. When you add the card, the next note plays it; a held note keeps its sound. Up to 16 sound cards load. Card reading follows the M1's own software but has not been tried with a real card yet.

**Velocity on the Lab's hardware copies.** On PICO D5, PICO M1 and PIANO the **Velocity** macro is how hard every note strikes, times the note's own velocity (the V column); the patch's own velocity response then shapes tone and level, as on the hardware (macro at full = played 1:1). On ACCORDION velocity is bellows pressure: a harder note swells faster, louder and with brighter reeds. On NYLON a harder pluck catches more nail and sounds brighter. Auditioning a note (A on a cell, Studio's preview) plays at full velocity, with the instrument's VOL as plain volume, so the preview has the patch's full tone at any VOL.

**Low End and Sirens.** Four models, sixteen sounds each:

| Model | Macros | Rows |
|---|---|---|
| ACID BOX | Cutoff, Resonance, Env mod | Wave (saw / square), Decay, Accent, Squash, Sub |
| REESE BASS | Detune, Cutoff, Movement | Voices (two or three saws), Sub, Resonance, Squash, Drift speed |
| DUB SIREN | LFO rate, LFO depth, Sweep | Wave, LFO shape, Cutoff, Resonance, Sweep time, Fine tune, Ping |
| CROAKER | Croak, Throat, Dip | Species (tree frog, bullfrog, toad, peeper), Pulses, Croak depth, Throat, Chirp, Bubble |

Every model also has Output tone and Drive. CROAKER's pages are named Stage, Frog, Croak, Air. For echo and space, use the instrument's reverb and delay sends.

**The frog stage.** Froggy and Croaker draw a frog on their first page (Stage) and on the XY pad page. Its mouth and throat follow the level of what is playing; the firefly is the XY pad's dot. The readouts F1, F2 and F3 are the formants the current settings give an "ah". Froggy shows the word being sung, with one dot per syllable. The picture moves only while SETTINGS > MOTION isn't OFF.

**Sample Granular.** **A + DOWN** on SYNTH MODEL switches the page to Sample Granular, which plays a loaded recording as grains.

- **A** on LOAD SOURCE chooses the audio. Crop long sources first: the whole file is decoded into memory.
- On the waveform, **A** switches between View and Position. In View, **A + UP/DOWN** zooms and **A + LEFT/RIGHT** pans. In Position, **A + LEFT/RIGHT** nudges the grain start and **A + UP/DOWN** jumps further.
- Hold **R + SELECT** to audition, and move Position while you listen. **R + LEFT/RIGHT** changes page.
- **A** on GRAIN PRESET browses the factory banks (**L/R** change bank). **A + DOWN** adds the highlighted preset to Favorites (up to 16), **A + UP** opens Favorites.
- A/B works as on the Synth page; **A + LEFT/RIGHT** on A/B blends the two.
- REC records the root or the playing mix; STOP saves the WAV; USE TAKE opens it in a free instrument slot.
- A preset saved with settings only keeps your current source; a full patch names its source file, which must travel with the project (use COLLECT).

**FX page.** A mix effect after the tracks. Rows: PRESET (**A** uses it), MODULE, MIX, COLOR, TEXTURE, FEEDBACK, ACTIVE (on/off), then YOUR PRESETS: SLOT (1–16), SAVE, LOAD and LIBRARY (browse the preset files by category). The module decides what COLOR and TEXTURE do.

**Master page.** Works on the whole mix, before the MIXER's EQ, OTT and LIMIT; the line under the preset shows that order, with this page's part in colour. Rows: PRESET, ACTIVE, SATURATION, COMP THRESHOLD (−48 to 0 dB), COMP RATIO (1:1 to 20:1), ATTACK (1–100 ms), RELEASE (20–1000 ms), STEREO WIDTH, OUTPUT GAIN (±20 dB), PEAK CEILING (−12 to 0 dBFS), HIGH PASS (off, 10–200 Hz), then YOUR PRESETS: SLOT, SAVE, LOAD and LIBRARY. FX and Master keep separate custom slots; loading one never changes the other. On both pages, **A + UP/DOWN** changes a value in steps of 16.

**Punch.** 64 momentary effects in eight banks of eight: RHYTHM, TAPE, FILTER, DUB / SPACE, CUT / GLITCH, GRANULAR, MODULATION, DAMAGE. The screen shows the bank as 4 × 2 pads.

| Key | Does |
|---|---|
| D-pad | Choose a pad |
| L / R | Previous / next bank |
| Hold A | Play the effect on the mix; release A to return to the dry mix |

Punch changes only what you hear; it never rewrites notes. Help, STOP, a bank change and leaving the page all release it.

**Live resample.** Records what TrackWerk plays (after FX and Master, Punch included) into a new sample.

| Key | Where | Does |
|---|---|---|
| L + R + START | Anywhere | Start recording; again, stop and save |
| B + DOWN | Synth, Punch, Record (internal mix) | Take length: FREE (up to 60 s), 1, 2, 4 or 8 bars |
| B + UP | Same pages, song stopped | Load the saved take into an empty instrument and open it in the sample editor |

A bar length is counted at the song's tempo, and every take stops at 60 seconds. On the Synth page with the song stopped, L + R + START records the synth sound on its own. The take is saved in the background; the status line says when it is ready. B + UP needs a stopped song and an empty target slot, and refuses while the sample editor holds unsaved edits; the take is kept either way. The last take is still offered after a restart.


**Studio > Synth, model picker.** Synths are grouped by what they are for, the same groups as in the Synth Lab: **KEYS** (pianos, electric pianos, organs, clavinet, accordion), **STRINGS & PADS**, **SYNTHS & LEADS** (analog polys, supersaws, sync leads), **BASS**, **PLUCKED & MALLETS** (guitars, harps, bells, mallets), **VOICES**, **FM & DIGITAL**, **CHIPS & RETRO** (game consoles and home computers), **DRUMS & PERC**, **TEXTURES & GRAINS** and **EXPERIMENTAL**. The first tab is Sample Granular and the second **MULTI-ENGINE**, the synths made of many engines (next paragraph); a group with no synth in this build has no tab. LEFT/RIGHT changes the group, UP/DOWN the synth, A chooses. Under each synth a line says what it is and what it is for. The preset row shows the position (for example `4 / 16`).

**Multi-engine synths.** Eight synths are one synth with many engines inside. Each is one entry in the MULTI-ENGINE group, and its engine is picked on a row of its own, right under SYNTH MODEL:

| Synth | Its engine row | What is inside |
|---|---|---|
| PLAITS | ENGINE | Virtual analog, FM, wavetable, speech, strings, drums and more |
| BRAIDS | SHAPE | Raw digital shapes: saws, sync, vowels, noise, plucked and struck models |
| RINGS | RESONATOR | Resonators: struck and plucked bodies |
| ELEMENTS | MODEL | Bowed, blown and struck physical models |
| GRANULAR | CLOUD | Grain clouds |
| STUDIO | ENGINE | TrackWerk's own digital engines |
| GRAVITY | SCENE | Sounds driven by simulated physics |
| SPECTRAL | ENGINE | Engines that build the sound from its spectrum |

Choosing one of them in the model picker loads its home engine and opens its presets, as for any synth. Choosing the synth the slot already uses keeps its engine. On the engine row, **A + LEFT/RIGHT** steps one engine and **A** opens the full list: a header for each type of sound, the lightest engine first under each, UP/DOWN to move, **A + UP/DOWN** for a page, **hold L** to listen, **A** to use it, **B** to go back. **A new engine loads its first preset**, because the three macros mean something else on each engine. The word on the right is what one voice asks of the processor, compared with PLAITS' virtual analog: **LIGHT** (up to about twice as much), **MID** (up to three and a half times) or **HEAVY** (more). On a small handheld, prefer LIGHT engines for chords. The song stores the engine itself, so songs made before this list sound the same and open on their engine.

**The picture panel.** Beside the model list and the engine list, a panel shows a picture of the synth under the cursor, then its name, what it is, and how many presets (or engines) it has; in the engine list, each engine has its own picture, and its CPU weight. A multi-engine synth shows its home engine's picture in the model list. The picture takes the theme's colours, so it changes at once with the theme and palette. A synth with no picture shows just its name and text.

### Extra synths

31 synths that overlap others, are niche or need your own files (the DX banks inside Plaits, FM SYSEX, YM2151, OPLL, CROAKER, PICO M1, PICO D5 and others) are kept out of the picker until you add them. A song that uses one always opens and plays it. PICO M1 and PICO D5 list themselves once TrackWerk has loaded your ROMs for them at start; you don't need to add them.

- **Add or remove one in the app:** SETTINGS → EXTRA SYNTHS → **A** lists every extra with its group. UP/DOWN chooses, LEFT/RIGHT jumps a page, **A** adds or removes, **B** closes.
- **Add or remove one in the Synth Lab (computer builds):** open the synth under **EXTRA SYNTHS** and press **ADD TO APP** or **REMOVE FROM APP**. Close TrackWerk first: a running app writes its own list over the change.
- An added extra shows in its own purpose group (an engine in its synth's engine list), with a small **+** after its name. A slot that already uses an extra you haven't added shows it with the **+** too, and it leaves the list when you choose another synth.
- The list is saved in `settings.json` in TrackWerk's data folder, so on Android it is changed on the SETTINGS screen.
- Extras that need a data or ROM file are silent without it, and the Studio says which file is missing.

**MELLOTRON and D500 (your own data files).** Neither ships any recording. MELLOTRON plays `Sounds/Built-in/mellotron-tapes.bin` and D500 plays `Sounds/Built-in/d500-data.bin` in TrackWerk's data folder; `make-tapes.py` and `make-data.py`, in the source tree's `native/studio/synths/mellotron/` and `d500/`, make them on a PC. TrackWerk reads them when it starts. Without its file the synth is silent and SELECT's help says which file is needed.

**MISSING SYNTH.** A song or preset made with an added synth that this build does not have shows the engine as **MISSING SYNTH** and plays silence on that instrument. Everything else in the song plays. The song keeps the synth and its settings, so opening it in a build that has the synth plays it again; saving does not lose them.

**Settings only ADVANCED shows.** Studio's Simple view has a synth's main settings; the rest, such as the envelope amounts of Plaits' struck models or a synth's own release, are on **ADVANCED**'s tabs. A preset made in the Synth Lab may carry values for them, and TrackWerk plays and keeps them.

**Froggy (Voices and Frogs).** Each note sings the next syllable of the instrument's lyrics; PLAY starts again at the first syllable.

| Key | Where | Does |
| --- | --- | --- |
| A + RIGHT | Words page, Lyrics row | Opens the on-screen keyboard with the current words (up to 120 characters) |
| D-pad, A, B, START | Keyboard | Choose a key, type it, delete, keep the text |
| R + LEFT/RIGHT | Keyboard | Move the text cursor |
| A + UP/DOWN | Words page, Lyrics row | Next/previous template from `Presets/Lyrics` (`.txt` files, six starter lines on first use) |
| A + LEFT/RIGHT | Any row | Edit the value (UP/DOWN steps by larger amounts) |
| L (hold) + D-pad | Stage page and XY pad page (Froggy, Croaker) | Move the firefly: X is the first macro, Y the second |
| Finger drag | Same pages, touch screens | Moves the firefly |

Rows: Lyrics, Voice (frog, man, woman, child), Croak, Vibrato, Glide, Coda (0 = off), Syllable (Auto or a fixed number), Pitch source (Note or Mic; Mic on Linux and Windows builds, while the recorder listens). Macros: Mouth, Breath, Throat. Spell words the way they should sound. The lyrics belong to the instrument and are saved with the project and with the instrument preset.

**Control sheets.** Each family draws its values its own way: dials (Rings, Elements, Low End and Sirens), an LCD (Braids, Vintage Chips), a bar graph (Gravity, Spectral) and plain blocks elsewhere. The values and keys are the same everywhere.

**Sample Pack.** The TrackWerk Sample Pack and the Drum Machines Samples are ordinary WAV folders. Copy them into the Samples folder and load them from the sample browser or the Sample Editor.

**Studio > Drumlab.** A drum sequencer for up to 8 lanes (Kick, Snare, Closed Hat, Open Hat, Perc 1, Perc 2, Tom, FX). Generate a pattern from a style, or CLEAR the grid and add every hit by hand. Nothing reaches the song until APPLY.

- **Two pages:** GROOVE (Style, Sources, Length, Density, Variation, Swing, Humanize, Fill, Seed; Map X / Y and Chaos in the Map style) and SOURCES (each lane's SLOT and LOCK; in LINE an **L** marks a locked lane). GENERATE, CLEAR, PREVIEW and APPLY TO SONG sit under both.
- **Empty lanes:** a SLOT left of `00` reads `--`, an empty lane. A lane with no loaded sound is silent: Generate, Preview and Apply skip it. One active lane is enough.
- **CLEAR** empties every unlocked lane, so Step Edit can start from nothing. If the grid holds hits that were never applied, it first asks `CLEAR PATTERN?`: A clears, B keeps them.
- **APPLY TO SONG** (A twice) appends the pattern after the last used SONG row, in empty, unused chains and phrases. Only lanes with a sound and at least one hit are written; the others stay empty at the new row.

| Key | Where | Does |
| --- | --- | --- |
| L + LEFT/RIGHT | Outside Step Edit | Switch between the GROOVE and SOURCES pages |
| L or R alone | Anywhere | Show the previous / next 16-step bar |
| A + arrows | A setting or a lane | Edit the value (UP/DOWN in larger steps) |
| A | A lane's SLOT | Open Step Edit (empty grid if nothing was generated yet) |
| L + A | A lane, SOURCES page | The lane's sound: an empty instrument opens INSTRUMENT with the sample browser to load one; a loaded one opens INSTRUMENT to tweak or change it. A `--` lane first takes the first free instrument |
| B | INSTRUMENT, reached with L + A | Back to Drumlab, on the same lane. Also after the browser, the sample editor, MODS or the Synth page opened from there; going anywhere else forgets it, and B+arrows still step the instrument |
| A | Step Edit | Toggle the hit on the selected step |
| A + UP/DOWN | Step Edit, on a hit | Velocity, in steps of 8 (1-127) |
| A + LEFT/RIGHT | Step Edit, on a hit | Delay (timing nudge), 0-11 ticks |
| L + DOWN | Step Edit | Start or stop the preview loop |
| B + UP / B + DOWN | Step Edit | Undo / redo the last step edit |
| B | Step Edit | Back to the pages |

**Drumlab: Euclidean and Map styles.** (add to the existing Drumlab block) The Style row offers Hip Hop, Boom Bap, Lo-Fi, Drum & Bass, House, Techno, Dub, Breakbeat, Euclidean and Map. With **Euclidean**, each lane gets three more columns (LEFT/RIGHT to reach them): PERIOD (the cycle length in steps), HITS (how many hits are spread evenly over it) and ROTATE (moves the hits later). **A + UP/DOWN** changes them by 4. Density, Variation and Fill are hidden in this style. With **Map**, each lane has its own Density, and the Map X, Map Y and Chaos rows replace Density, Variation and Fill. A locked lane keeps its rhythm, and its Euclidean or Map values cannot be changed until it is unlocked.

**Sources: Archive and radio.** (before the existing YouTube text in §25, or here) Studio > Sources finds a recording, plays it, marks a range and turns it into a sample. Providers: Internet Archive, Wikimedia Commons, YouTube (opt-in), Radio Browser (live) and SomaFM (live).

- **Provider** and **Genre**: **A** opens a list, **A** takes the highlighted entry, **B** keeps the old one. LEFT/RIGHT on the row changes it at once.
- **Browse sources**: **A** opens shelves (archive) or genres (radio). **L/R** changes provider, LEFT/RIGHT the group, UP/DOWN the shelf.
- **Search**: type a query, or use RANDOM for the chosen genre.
- **License filter**: All licenses, Release-safe, or No credit needed. Release-safe hides non-commercial, no-derivatives and unknown terms.
- **Results** and **Tracks**: **A** opens a result's tracks; **A** on a track plays it.
- **IN marker** / **OUT marker**: **A** sets the mark at the playhead; **A + arrows** trims it by 10 ms or 1 s. **R + LEFT/RIGHT** seeks 5 s.
- **Quick clip**: LEFT/RIGHT picks 10, 20, 30, 40 or 60 s; **A** marks that much from the playhead.
- **Render selection** saves the range and opens it in the sample editor. **Target slot** is where it goes; a slot in use is replaced only after **A** again.
- An MP3 plays while it downloads. LOADED shows what has arrived; IN, OUT and Render reach only that part.
- Live radio: **Record live** takes 10 to 60 s (LEFT/RIGHT) and **A** starts or finishes it. Where the station keeps a history, **Rewind** goes back, **A** returns to live, and **Save last** opens the audio up to the playhead in the sample editor. **Favorite station** saves or removes the current station.

Each saved take keeps a `.source.json` file with its title, creator, links and licence. Check the licence before you release music made with it; a radio recording's licence does not cover sampling.

**Harmony.** Plays chords, varies a progression and writes it into a phrase. There are 48 starting progressions: six styles (Jazz, Soul, Hip-Hop, House, Electro, Ambient) with eight presets each.

| Row | Does |
|---|---|
| TONIC | Moves every chord to another key |
| STYLE / PRESET | Loads a progression |
| INSTRUMENT | The sound used: a loaded sample, a SoundFont or an external MIDI instrument (not a Studio synth) |
| LENGTH | 4 or 8 chord slots |
| CHORD SLOT | LEFT/RIGHT chooses a slot. Hold **A** to hear it, **L** locks or unlocks it |
| ROOT / SHAPE / VOICING | Edit the selected slot. ROOT is any note, so any progression can be built, not only the presets'. SHAPE steps through all the song's chords, banks 1–4 (empty slots are skipped); a chord from bank 2–4 shows its command, as `CH3 MINE` |
| SHAPE, **A** | Loads a chord file (`.ptc`) from `Presets/Chords` into the song's first empty slot of bank 3, else bank 4, and gives it to the selected slot. Loading the same file again reuses its slot. Edit it later on the [CHORD screen](#14a-chord-screen) |
| STRUM | Spreads the chord's notes (0–4) |
| GENERATE | **A** varies the unlocked slots; locked slots stay |
| LOOP | **A** plays all slots in turn; **A** again stops |
| WRITE PHRASE | **A** twice writes the chords into the current phrase |

Harmony plays only while the song is stopped. WRITE PHRASE works when Studio was opened from an empty phrase on the PHRASE screen: each slot becomes a note with a `CHD` command, or `CH2`, `CH3`, `CH4` for a chord from banks 2–4 (and `ARC` when STRUM is set), spread evenly over the 16 rows. A phrase with anything in it is left alone. Back on PHRASE, **SELECT + UP** undoes the write.

---

## Appendix: What this fork adds

This build is a fork of TrackWerk. Everything below works on every platform unless it says otherwise, and each item
points to where the manual explains it in full.

### Sound

- **Master limiter (PROJECT > LIMITER).** CLEAN, the default for new songs, is louder and transparent; CLASSIC is the
  original. Old songs keep CLASSIC. See [PROJECT Screen](#19-project-screen).
- **Sample interpolation (PROJECT > INTERP).** Five ways to read a sample at another pitch, per song; new songs start on
  SETTINGS > INTERP DEF, and SETTINGS > INTERP MAX caps live playback on slow devices. See
  [PROJECT Screen](#19-project-screen) and [SETTINGS Screen](#20-settings-screen).
- **Cleaner drive.** On INTERP CUBIC and above the instrument DRIVE and the `DRV` command run at double rate, so high
  notes stay clean.
- **Fake stereo loads as mono.** A stereo sample whose two sides are exact copies keeps one side only: half the memory,
  the same sound.

### Files and safety

- **Songs from a newer TrackWerk are refused** with `UPDATE TO OPEN` instead of being opened with parts missing. Songs
  that use LIMITER CLEAN or an INTERP other than LINEAR need this version; switch them back to
  share with older ones.
- **Damaged songs can be repaired** on request (`FILE DAMAGED - REPAIR?`).
- **Safe saving:** the last five versions in `Backups/`, a locked file left alone and saved beside it as
  `NAME-backup.twx`, a read-only folder falling back to `Projects/`.
- **COPY** saves the song under a new name and keeps the old file. See [PROJECT Screen](#19-project-screen).

### Song

- **The song's own chords.** The CHORD screen (bottom of column 2, or R+UP on SCALE) edits the song's 64 chords in four banks (CHD, CH2, CH3, CH4), with 31 built-in
  shapes, a keyboard to build any four-note chord, and `.ptc` chord files. See [CHORD Screen](#14a-chord-screen).

### Screen

- **Wide mode** (SETTINGS > SCREEN 16:9) uses the whole width of a wide screen.
- **Sharp scaling** (SETTINGS > SCALING SHARP) fills the screen and stays crisp.
- **The VI screen** shows the visualizer across the main area, with more visualizer styles.
- **SETTINGS > LATENCY** shows the delay from a key press to the sound. SELECT on it explains the number.

### Studio

- **Drumlab** can be filled by hand, and **L + A** on a lane opens that lane's sound.
- **Recording on Windows:** Studio RECORD records mics, line-ins and USB interfaces on Windows too. See
  [Recording a mic, line-in or USB interface](#recording-a-mic-line-in-or-usb-interface).

### Studio SOURCE

Studio > Sources finds audio to sample on the internet and turns a piece of it into an instrument (the full controls are in [Appendix: Studio](#appendix-studio)). It needs a network
connection; Android, Windows and Linux desktops have it, the handhelds don't.

- **Providers:** Internet Archive, Wikimedia Commons, YouTube (off until you turn it on), Radio Browser and SomaFM. The
  last two are live radio: you sample from what is playing.
- **YouTube** is opt-in: **A** twice on **Provider** turns it on, **A** once turns it off. Search, a random genre search,
  or a pasted link; see [YouTube in Studio > Sources](#youtube-in-studio--sources). Videos up to 15 minutes; live
  streams are refused.
- **Previews** are decoded into a cache (`Cache/Digging/`, at most 512 MB), so moving through a track and auditioning
  is instant. A track too long for the cache is refused with a message.
- **Taking a clip** saves the chosen part as a WAV in `Samples/Clips/`, with a `.source.json` file beside it that keeps
  where it came from (title, author, licence, page), and loads it into the instrument slot you chose.
- Respect each source's licence: Wikimedia and the Internet Archive name it on the clip's source page.

