# Top strip views

Agreed 2026-11-27 (from the help phase B2 discussion). Built 2026-12-23, all 8 steps; choices made while building are
marked *(default)*.

## Goal

The strip at the top of the screen shows the oscilloscope, or on PHRASE the NOTES and VELOCITY overview. Each screen
gets views of its own there, so what a screen edits can also be seen: one item, built and merged step by step.

## How it works on every screen

- **SELECT + LEFT/RIGHT** cycles the strip's views, as on PHRASE today: AUDIO (the oscilloscope, always first) and that
  screen's own views. Where a screen already uses SELECT + LEFT/RIGHT, the spec of that step picks another key and says
  so in the help and the key bar.
- **The choice is remembered per screen** while the app runs, and AUDIO is the default.
- **A view follows the cursor and what plays:** the cursor's step or row is marked, and the playhead moves over it.
- **Drawing only:** a view never changes the song. Editing stays on the screen's own cells, and the view redraws at once.
- **Same look:** the theme's strip colours, in 4:3 and wide mode; FLAT visualizer style hides nothing here.

## Steps (in this order)

1. **PHRASE: FX and chords.** Which steps carry commands (a mark per FX slot), and `CHD` chords drawn as their stacked
   notes in the NOTES view.
2. **PHRASE: note lengths.** Each note drawn as a bar that runs until it stops: the next note, `OFF`, `KIL`, or the end.
3. **CHAIN: the highlighted phrase's melody** (the user, 2026-12-24; replaces the built view that puts every phrase side
   by side, "too much"). Only the phrase under the cursor, shifted by its row's transpose, drawn as PHRASE draws it.
   An empty row shows an empty strip. In the new themes it is CHAIN's first view; SELECT + LEFT/RIGHT changes to the
   oscilloscope *(default)*. Its SELECT help and the manual's CHAIN keys change with it.
4. **SONG: the song map.** Where each track (8 or 16) plays down the whole song (filled cells as bars), the parts split
   by empty rows, and the playheads.
5. **INSTRUMENT: the sample.** The waveform with start, end and loop markers (and slices), which move as their rows are
   edited.
6. **MODS: the shapes.** The envelope or LFO of the cursor's slot as a curve, with a dot riding it while a note plays.
7. **TABLE: the columns as graphs.** The table's volume and pitch (and an FX value column) drawn over its 16 rows.
8. **SCALE: the keyboard.** A small piano octave lighting the scale's notes, the key's root marked.

### Choices made while building

- No screen used SELECT + LEFT/RIGHT for anything else, so it is the key everywhere. Each screen besides PHRASE has one
  view of its own. *(default)*
- Note lengths leave out what playback decides at random or by count (`NTH`, `CHA`, `DEL`). *(default)*
- A `CHD` chord is held to the scale the phrase itself sets (`SCA`/`SCG` at or above the step), as the note cell is.
  *(default)*
- SONG's map is at least 16 rows wide, so a short song does not fill the strip with a few big blocks. *(default)*
- MODS draws a random LFO (`RND`, `DRK`) as a fixed stepped picture, and gives an envelope's sustain a quarter of the
  width. *(default)*
- TABLE's FX graph is the FX column the cursor is in, else FX1. *(default)*
- The key bar holds 5 items instead of 4; those that do not fit are left out, as before. *(default)*
- With the key bar on, a view hides the strip's SELECT HELP label: the bar says it, and the label covered the view.
  *(default)*

## Platform and file effects

- Shared UI code only. No song-format change; the chosen view per screen is not saved.
- Drawing cost stays small on handhelds: each view draws at most a few hundred rectangles, and only while shown.

## Out of scope

- Editing from the strip (it is a view).
- Studio's synth visuals (their own roadmap idea).

## Help

Each step adds its view to that screen's SELECT help and the key bar, and to the manual's screen section.
