# Help and lessons

Agreed 2026-11-27. Combines roadmap item 17 (help pass), the "Help pass, extended" idea and the "Lessons course" idea
into one item in three phases, built and merged in order. The user waived the grill-me session for the lessons: their
content is written from experience with how this family of trackers is taught (M8, Polyend Tracker, LSDJ,
LittleGPTracker, picoTracker tutorials and manuals) and checked against what TrackWerk really does.

## Goal

Someone who has never used a tracker opens TrackWerk, follows the course, and ends with a finished, mixed and exported
track they're proud of, having learned every main screen on the way. Every help line they read on the way is true.

## Phase A: the help pass

Everything in [help-pass.md](help-pass.md) (its gaps, the complete manual, the selectable LATENCY row, its tests and
roadmap ideas), plus the help of everything built since it was written:

- Check the entries already added for LIMITER, INTERP, INTERP DEF / INTERP MAX, the oversampled DRIVE line and the
  recorder on Windows against the code.
- The LATENCY help names CLEAN's 1.5 ms look-ahead (it exists now).
- `quick-start-guide.md` points new users to the course.

Merged and CI-checked on its own before phase B.

## Phase B: easier-to-read help

- **Less crowded:** a blank line between the summary and the body, and between the body and the keys, where the full
  overlay has room; the compact panel unchanged. Pinned by the existing help-box checks.
- **Real units in help lines,** while every grid stays hex: a help entry may add the value in units after the hex, for
  example `VOL 80 = -6 dB`, `DEL 40 = 25%`, `LAT 03 = 3 ticks`. Only where the conversion is exact; a check compares
  each printed unit with the code's own conversion.
- **Out of this phase:** the key bar (phase B2).

Merged and CI-checked on its own before phase C.

## Phase B2: help you can scroll, button icons, the key bar (decided 2026-11-27)

Added after phase B, from the user's own design. Built and merged before phase C, because the lessons point to it.

### The shortcut audit

- Every gesture each screen, overlay and Studio page really handles is listed from the code and compared with its help
  and the manual. Wrong lines are fixed; missing shortcuts are added to the help. Shortcuts a player would expect but
  that don't exist (for example moving to the next chain from PHRASE) are listed for the user to approve one by one.

### The full help scrolls

- **More room:** the full help (SETTINGS > HELP DETAIL) is no longer limited to what fits on one screen. UP / DOWN scroll
  it; every other button closes it as before.
- **It shows that it scrolls:** a thin scroll bar on the box's right edge, and a small arrow at the bottom (and the top)
  while there is more text that way.
- **Better layout:** "what it is" first, then the keys as a list in groups (Move, Edit, Copy and paste, Play, Views),
  one shortcut a row: the buttons drawn as small icons (A, B, L, R, START, SELECT and the D-pad's four arrows, combined
  with a +), then what it does.
- **Every shortcut of a screen** is in its help, not only the 9 that used to fit.
- The help-box checks change from "fits on screen" to "every line fits the width"; the compact help panel is unchanged.

### The key bar

- **One thin row at the bottom of every tracker screen** (SONG, CHAIN, PHRASE, INSTRUMENT, TABLE, MIXER and the rest),
  in the small label font and the theme's quiet colours, with the same button icons: the few shortcuts that are **unique
  to that screen**. The common ones everyone knows (D-pad to move, A to add, B to delete, START to play) are left out.
- **The last item is always the way to the rest:** `SELECT HELP`.
- **About 14 px tall,** taken from the bottom of the editor area. A check draws every screen and requires that nothing
  of the screen sits under the bar.
- **SETTINGS > KEY BAR ON / OFF,** ON by default, saved in `settings.json`. OFF gives the space back.
- Replaces the "always-on key bar" idea in the roadmap.

### The top strip (ideas, chosen by the user before they are built)

The strip that shows the oscilloscope, or on PHRASE the NOTES and VELOCITY overview, can show more. Each idea is listed
in the reply of 2026-11-27; only the ones the user picks are built, each as its own small item.

## Phase C: the lessons course

### How it works

- **Built from First Beat** (`ui/first_beat.h`). Its card, its "a step ticks off only when you really do it" rule
  (judged by the song, the screen and the transport, never a timer) and its SELECT / START / L controls become a
  general lesson runner. First Beat becomes lesson 1, unchanged for the player.
- **Opened from help on SONG:** SELECT, then START opens the **LESSONS** list: the ten lessons, each ticked once done.
  A opens one. Progress (which lessons are done) is saved in `settings.json`, never in a song.
- **One song across the course.** Every lesson adds to the same song, `LESSONS`, saved in `Projects/`. A lesson opened
  out of order, or after the song was changed beyond recognition, offers **START FROM HERE**: it builds that lesson's
  starting point (the song as the earlier lessons leave it) in code, so nothing extra ships and it can never go stale.
  The player's own song is never overwritten: the built one is saved as `LESSONS2`, `LESSONS3`… like First Beat's names.
- **Sounds:** only what ships with the app: the Studio synths, the factory instrument presets
  (`factory/Presets/Instruments`, PocketStudio MegaPack), Drumlab, and the player's own voice in lesson 8. No network.
- **No wall of text in the app (decided 2026-11-27).** The app shows only the doing: per step a title, one line of
  what to do, one line of buttons (each at most 44 characters, as First Beat's), and the check that ticks it off.
- **The teaching lives in a guide outside the app:** `source/docs/lessons-en.md`, one chapter per lesson, same numbers
  and step names as the cards. Each chapter has the music idea behind the lesson (the "why"), what to listen for, the
  finished phrases written out as tables to compare with, and "try next" ideas. Today no release ships the manual, so
  phase C adds a `docs\` folder (manual and guide) to the Windows zip; on Android and the handhelds the guide is read
  on the fork's GitHub page, which the README links. The lesson card's last line names its chapter (for example
  `GUIDE: LESSON 3`).
- Each lesson ends on a short **done** card: what you made, in one line, and the guide chapter for the why.
- **The song:** deep house in A minor at 122 BPM: a swung four-on-the-floor beat, a rolling bassline, warm 7th
  chords, a short lead hook, and an intro / groove / break / drop / outro arrangement. A style that sounds finished with
  few parts, shows off every screen, and is well taught on trackers.

### The lessons

Each lesson's steps are listed with what they ask; the exact card texts are written in the build. The WHY lines
below become each guide chapter's opening, not text in the app. Commands are named
as the app names them (`ui/fx_helper.h`).

1. **First beat** (today's First Beat, 10 steps, unchanged): a chain, a phrase, a Studio sound, four notes, play,
   change, delete, save, load.
2. **Drums that groove**
   - Tempo 122. Kick on track 1, clap on track 2, hat on track 3, each with its own factory sound from the
     Studio PRESET picker's DRUM tab (fast A, A on an empty row gives a note the next free instrument).
   - Kick on every 4th step (four on the floor) at C-1, clap on steps 5 and 13 at C-4, hats on the off-beats at C-5:
     each factory drum plays its natural pitch at its root note.
   - Accents: lower some hats with the VOL column.
   - A hat roll with `RPT` (retrigger) on the last step.
   - Swing: PROJECT `SWING` to 56–58 and hear the shuffle.
   - Save. (Drumlab is in the guide's "try next", not a step.)
   - WHY: what makes a beat feel human (accents, swing, space).
3. **Bassline**
   - SCALE: NAME Minor, KEY A (scale 00, every track's), so every note fits.
   - A bass on track 5 from the Studio's BASS tab.
   - An off-beat bassline over two phrases (A, C, E, G), octave jumps for movement.
   - `PSL` (pitch slide) into one note; note length with `KIL`. Save.
   - WHY: bass and kick share the low end; the off-beat leaves the kick room.
4. **Chords and a hook**
   - A pad or keys sound on track 6; chords Am7 – Fmaj7 – Cmaj7 – G with `CHD` (chord on this note).
   - Voicing: move a chord's root with the chain's transpose, not new phrases.
   - A four-note lead hook on track 7, `ARP` on one note for sparkle.
   - WHY: a progression, voice leading, why repetition makes a hook.
5. **Arrangement**
   - Chains for intro, groove, break, drop, outro; song rows that build them up.
   - Transpose a chain instead of copying phrases.
   - A break: drums out, chords alone; `HOP` to end a phrase early for a fill.
   - Variation without copies: `CHA` (chance) and `NTH` (only on some passes) on hats and a fill.
   - WHY: tension and release; changing something every 8 bars.
6. **Movement with commands**
   - Filter sweep on the chords: `LPF`, then `AUS` / `AUF` to open it over 4 bars.
   - Echoes: `DEL` (delay send) on the hook's last note, `REV` (reverb send) on the snare.
   - Late notes with `LAT`, pitch drops with `PBN`, vibrato with `PVB`.
   - A TABLE for a repeating movement: a volume pump on the pad, started with `TBL`.
   - WHY: a loop stays alive when something keeps moving.
7. **Shaping sounds**
   - INSTRUMENT: filter type, cutoff and resonance; DRIVE on the bass (clean on INTERP CUBIC).
   - MODS: a volume envelope that gives the pad a slow attack, and an LFO on its filter.
   - A Studio synth for the lead: pick a model, change its macros, APPLY.
   - WHY: shaping a sound so it sits in the mix instead of fighting it.
8. **Sampling**
   - Record a short vocal phrase (Studio RECORD, any mic) or resample the chords (Internal master).
   - SAMPLE EDITOR: trim, normalize, slice; play slices with `SLI`.
   - Resample a bar of drums into a new instrument (A, A on a SONG selection).
   - WHY: sampling turns any sound into an instrument; resampling frees tracks and CPU.
9. **Mixing**
   - MIXER: levels with the faders, kick and bass loudest, then the rest under them.
   - Pan the hats and the hook a little apart.
   - EFFECTS: one reverb and one delay for everything, set to the tempo; sends per instrument.
   - EQ: cut the lows from pad and hats, so the kick and bass are clear.
   - WHY: space in a mix comes from cutting, not boosting.
10. **Finishing**
    - PROJECT: LIMITER CLEAN, INTERP CUBIC or better; why both.
    - Check the master meter: loud but not hitting the ceiling all the time.
    - EXPORT MIX, then STEMS; find the files in `Renders/`.
    - COLLECT, so the song and its samples travel together.
    - WHY: what "finished" means: a song that plays the same anywhere.

### As built (phase C1)

- Phase C is built in three parts, each merged on its own: **C1** the runner, the LESSONS list and lessons 1–3
  with guide chapters 1–3; **C2** lessons 4–6; **C3** lessons 7–10.
- Each part is judged **by its track** (kick 1, clap 2, hats 3, bass 5) and its own sound there, never by the
  sound's name or slot: any factory kick, snap or hat counts.
- The list: help, START. UP/DOWN, A opens, START a fresh starting point, B back. The cursor starts on the first
  lesson not done. The help strip under help names these keys; the list has no separate help page.
- Progress: `firstBeatDone` (lesson 1) and `lessonsDone` (bit n for lesson n) in `settings.json`, written only
  when set.
- Check: `ptlessons-check` (Windows CI) plays lessons 2 and 3 with real buttons, builds lesson 3's
  starting point, hears it, saves and reloads it.

### The course song changed: Sunset Drive (decided 2026-12-01)

The deep-house song of phase C1 sounded wrong together: the bass ignored the chord changes, the parts crowded
one register and nothing was mixed. The user listened to five sketches made with `demo-song`
(`tests/studio/demo_song.cpp`) and chose **Sunset Drive**: nu-disco, A minor, 120 BPM, SWING 53,
Am7 – D7 – Fmaj7 – E7. The other four (Night Bus, Rainy Window, Neon Harbor, Late Train) are kept as demos for
later lessons. Lessons 2-6 were rebuilt on Sunset Drive; this replaces the plan's lesson list above for them.

- Tracks: 1 kick, 2 clap, 3 closed hat, 4 conga, 5 bass, 6 organ, 7 strings, 8 lead. Instruments 00-07 in the
  order the lessons add them (the lead, 06, comes before the strings, 07).
- **Lesson 2, drums:** TEMPO 120; kick C-1 every 4 rows by the fill (L+Right); clap C-4 on 04 0C; hats on every
  row, VOL 50, the off-beats VOL 7F; conga C-3 on 03 06 0A 0B 0E; SWING 53.
- **Lesson 3, bassline:** SCALE A minor; one phrase, A-1 on the beats and A-2 on the off-beats, played by the
  chain with TSP 00 05 08 07 (A D F E).
- **Lesson 4, chords and a hook:** organ stabs on 02 06 0A 0E, `CHD` 70/80/60/80 with `KIL 05`, one phrase per
  chord (TSP can't change a chord's kind), copied with L+B+A; the lead's hook, answer, hook, ending.
- **Lesson 5, arrangement:** a strings guide-tone line (E-4, TSP 00 02 00 04: E F# E G#); four-bar drum chains;
  SONG rows 00 intro, 01 verse, 02-03 chorus, 04 break, 05-06 chorus, rests as a silent chain (an `OFF`).
- **Lesson 6, movement:** `LPF 30` + `AUS` and `AUF FF` on the strings, the lead's DEL 50, the clap's REV 40,
  `PVB 44` on the ending's last note. The delay keeps its default time (a quarter note at 120 BPM).
- Not in the course yet: a hat roll before the chorus and an outro ("try next" in the guide).
- The fill copies only the column under the cursor, so the organ's stabs fill NOTE, FX and FX2 separately.
- **A** on an empty row repeats the last note typed: the cards name the note wherever that would be wrong.
- Steps are judged by each track's first playing chain, since the intro puts a silent chain on row 00.
- `demo-song upbeat` builds Sunset Drive with the lessons' own starting point after lesson 6, then sets the
  mix by measurement (each track rendered alone to a level for its role, the limiter's gain to a −2 dB peak).
  The mixing lesson (9) will teach those levels.
- Help: the bottom of help shows a lit **START** key and a large **LESSONS** title; the newcomer hint on an
  empty song reads `NEW HERE?  SELECT, THEN START: LESSONS`.
- Check: `ptlessons-check` plays lessons 2-6 with real buttons, hears the arranged song, and checks that each
  lesson's starting point (and the finished song) passes every step of the lesson before it.

### Lesson 8 (sampling) uses its own song: Gymno Flip (decided 2026-12-01)

Sampling is taught on a second song, **Gymno Flip**, not on Sunset Drive: a boom-bap flip of Satie's Gymnopédie
No. 1, 88 BPM, SWING 58, built by `demo-song sampling` (`tests/studio/demo_song.cpp`).

- **Dig:** the first 20 s of the Musopen recording, mono, 22.05 kHz, normalised.
- **Chop:** 18 slice markers on the recording's own attacks (bass notes, chords, melody notes); SLICE CUT, so a
  note picks a chop (C-4 = chop 0) and each chop ends at the next marker.
- **Flip:** ROOT A#3 plays every chop two semitones down (G maj7 / D maj7 become F maj7 / C maj7). A chords track
  replays bass and chord chops in a new rhythm; a hook track re-sequences the melody's chops (E G F E, B A B C).
- **Beat:** a CC0 kit (VCSL): a bass-drum kick layered with a factory synth kick, snare on 2 and 4 with `LAT 01`
  and ghost notes, hats and a `CHA` shaker, a clap layer in the hook, rims and cajon in the break; a sub bass on
  the roots.
- **Arrangement:** intro (the record alone), verse, hook, break, hook, outro; about 100 s.
- **Samples:** every file is public domain, so it may ship with the app. Sources and licences:
  `drafts/samples/SOURCES.md` until the files are bundled; nine files from VCSL (CC0 1.0,
  https://github.com/sgossner/VCSL) and the Musopen recording (public domain; Musopen asks for a credit). The kit is
  1.2 MB. Upstream's TrackWerk Sample Pack 1.3 is not used: its licence forbids redistribution.

### The demo songs

Six songs made with `demo-song`, kept for the next release and for later lessons: Sunset Drive (the course
song), Gymno Flip (sampling), Night Bus (future garage), Rainy Window (lo-fi hip hop), Neon Harbor (city pop),
Late Train (jazz). The next release bundles them with Gymno Flip's samples.

### As built (phase C3): lessons 7-10 and the bundled content

- **Bundled content** (`native/ui/bundled_content.h`): `source/content/` holds the six demo songs (`Projects/Demos/`)
  and Gymno Flip's samples (`Samples/TrackWerk Lessons/`, with `SOURCES.txt`), named in `content/MANIFEST.txt`. It ships
  beside the exe (Windows ZIP, every dev build) and as `assets/content/` in the APK; the app copies it into the data
  folders at start, once per manifest version (`settings.json` `bundledContent`), never over an existing file, and
  only into `Projects/<folder>/` or `Samples/<folder>/`. Demo songs name their samples as
  `/TrackWerk/Samples/TrackWerk Lessons/...`, which re-roots on every device. About 1.7 MB.
- **Lesson 7, shaping sounds** (Sunset Drive): the bass's FILTER LP and RES 60, MODS slot 2 set to AHD on CUT with
  AMT 80, DRIVE 50; the strings' ADSR ATK 50. The bass is whatever the user picked in lesson 3, so the lesson sets
  the filter and the envelope up rather than assuming a preset's.
- **Lesson 8, sampling**: its own song, `FLIP` (`lesson_song_base`), from an empty project: TEMPO 88; LOAD the piano
  from `TrackWerk Lessons`; SAMPLE EDITOR MODE TRANSIENT, FIND HITS, A, OVERWRITE (six chops or more); SLICE CUT; ROOT
  A#3; three chop notes; kick, snare (LAT) and hats loaded from the same folder; SWING 58; resample the beat (SONG
  mark, A,A). The user's chops come from the transient search, so their flip differs a little from Gymno Flip.
- **Lesson 9, mixing**: a new song's faders start at 80: hats and conga down to 60, strings to 70; the hat's PAN
  60, the conga's A0; the reverb return's WET A0.
- **Lesson 10, finishing**: MIXER LIM 50, SAVE, EXPORT MIX, EXPORT STEMS, COLLECT (`AppState::exportsDone`, a
  session's exports). The CLEAN limiter and INTERP are a new song's defaults, so they are in the guide, not steps.
- After the user's first try, lesson 8 was split into small steps that each name the screen, the row and the
  button (21 in all): a track and a phrase for the record, a note, its INSTRUMENT and LOAD, the file, EDIT >,
  FIND HITS, keeping the hits and OVERWRITE, then each drum as "its sound" and "its pattern".
- **The card keeps clear of the cursor:** when this frame's cursor (`Canvas::mark_cursor`, or the file browser's row
  through `Canvas::mark_focus`) would be under the card, the card moves to the other end of the screen. It moves
  whole, never shrinks, so nothing keeps changing size.
- **After the second hand test (2026-12-02):**
  - Every card has a **why** line under its title (`FirstBeatText::why`): title = what we are doing, why, what to
    do (screen, row), keys. The card is one line taller when it has one.
  - The step is judged afresh whenever the song, screen, transport, saved state, the editor's hit review or the
    exports change: the card is the first step not done, so out-of-order work counts and undoing a step brings
    its card back. A finished lesson stays finished. Checks that a later step would break were made to hold
    (lesson 5's COPY; lesson 8's FIND counts hits kept in the editor).
  - The card keeps clear of the cursor on every screen, the Studio and the sample editor included.
  - **R+Right in the file browser goes home** (the TrackWerk folder; the granted home folder on Android). Lesson 8
    teaches the path: home, `Samples`, `TrackWerk Lessons`.
- **After the third hand test (2026-12-02):** the cards speak to a person in plain words and name only what the
  screen shows ("SLICE is right of EQ", "ROOT is under NAME", "go down to SAVE"), never a hidden row number.
  Gymno Flip ships in `Projects/Demos/Gymno Flip/` with its own copy of every sample (bare file names, found
  beside the song), and its piano WAV carries the 18 chop points: a WAV's cue points replace a song's slice
  markers when it loads, so chopping the lesson's copy had been changing the demo. Content manifest version 2;
  folders may be two deep.
- The LESSONS list has ten rows. Lesson 9 follows lesson 7 on the LESSONS song; opened on FLIP it builds its own.
- Check: `ptlessons-check` plays lessons 2-10 with real buttons (the file browser, the sample editor's transient
  search, resampling and the exports included) and tests the bundled content's copy.

### Paused 2026-12-02: where to pick up

Paused for item 23 (`slicer-enhancements.md`), because lesson 8 cannot work with today's hit finder.

- **State:** branch `lessons-c3`, 9 commits ahead of `main`, pushed, CI green, not merged. Built and checked: lessons
  7-10, bundled content (`source/content/`, `native/ui/bundled_content.*`, manifest version 2), the four-line cards in
  plain words, the step judged afresh, the card moving off the cursor, R+Right home in the file browser, Gymno Flip in
  its own folder with its chop points in its piano WAV.
- **Blocked:** lesson 8, step 7 "Find the notes" (`L8_TEXT`, `FIND` in `lessons.cpp`): FIND HITS at the default SENS
  finds 93 hits on `piano-gymnopedie-chops.wav`, 51 at SENS 0, instead of about 18. After item 23 phase 1: the card
  says to set TYPE to TONAL; after phase 2 it mentions CLEAR; `ptlessons-check`'s lesson 8 walk sets TYPE TONAL and
  asserts the hits fall near Gymno Flip's 18 chop points, so the flip plays notes, not 40 ms scraps.
- **Still to do for item 17:** the user's hand test of lessons 7-10 (lesson 8 was tried up to step 9; 7, 9 and 10 not
  yet); a listen to Gymno Flip loaded from `Projects/Demos/Gymno Flip/`; merge `lessons-c3` into `main` (merge `main`
  into it first if the slicer work is there), CI, then mark item 17 Done in the roadmap.
- **User feedback already applied, keep it:** no hidden row numbers in cards, name what the screen shows; talk to a
  person ("go back to INSTRUMENT"); each card says what we are doing and why.

### Accuracy

- Every step is written against the app as built, not against the manual: each names the real screen, row and button.
- **A host check walks every lesson by machine:** it plays each step's actions through the input dispatcher and
  requires the step to tick off, then saves and reloads the song. A later change that breaks a lesson fails CI.
- Each lesson's starting point is checked to build, load and play.
- The finished song from lesson 10's starting point is rendered once in the check and must not be silent or clip.

## Platform effects

- Shared UI code only; every platform gets the course. The card and the WHY page fit 4:3 and wide mode, and the
  handhelds' screens.
- Lesson 8's recording step offers resampling instead where there's no input (some handhelds).
- No song-format change. `settings.json` gains the lesson progress.

## Out of scope

- Videos, pictures or sound files in the course (the guide is text and tables).
- Translations.
- Lessons for MIDI, PERFORM and the theme editor (later lessons can add them).

## Help

This item is the help. Phase C adds the LESSONS list's own SELECT help, the guide `lessons-en.md`, and a short manual
section pointing to it and saying how progress is kept.
