# The accessible accordion keyboard

Agreed with the user on 2026-12-08 (all ten design answers). Synth Lab first (`source/synthlab`, the split
keyboard layout, `lab_settings.*` and the accordion code in `main.cpp`). The accordion stays in the Synth Lab
(the user's decision, 2026-12-09).

## Goal

The best accessible MIDI keyboard for someone with hand and finger limitations, played on the user's 36-key
split board (gaming layer 7, `my_notes/split-keyboard-reference-bundle.zip`). Someone who can't play piano, and
plays slowly, can still make good music, with no wrong notes. Inspired by instruments made for people who
don't play: the Omnichord (one-button chords and its strum plate), the Orchid chord machine, the in-key modes of
the Launchpad and Push, and the OP-1's chord modes.

## The board (gaming layer)

```
         c1       c2   c3   c4   c5  |  c5   c4   c3   c2   c1
top    Z/Shift    Q    W    E    R   |  T    Y    U    O    I
home   V/Ctrl     A    S    D    F   |  G    H    J    K    M
bot    5/Alt      4    3    2    1   |  6    7    9    0    P
thumbs            X    C  Space       |  Shift/Enter  Tab  Esc
```

- The left pinky column is tap/hold: a tap sends Z, V or 5 **when the key is released** (up to 400 ms
  later); a hold sends Shift, Ctrl or Alt. So holds are for "while held" effects, taps for switches.
  Notes are never on a tap/hold key.
- The right pinky column (I, M, P) is plain keys, so it plays notes.

## Note columns: 9 (Q1, round 2)

The left pinky column doesn't play notes. The notes are **4 columns on the left hand** (c2..c5) and
**5 on the right** (c5..c1, the pinky included). Columns run left to right across both hands. Rows:
bottom 0, home 1, top 2.

## Two layouts (Q2)

A tap on 5 switches between them. **Split** is the default.

- **Split:**
  - The left hand's 12 buttons are chords.
  - The right hand's 15 buttons play the melody, at the same time.
- **Both hands:** all 27 buttons play the melody, or chords when X switches them. Round 4: as on an accordion
  row, each row's tonic sits on the right index finger (6, G, T); the right hand climbs from it and the
  left hand's 4 columns play the scale's 4 notes just below it, rising left to right. C major reads
  F G A B | C D E F G, the major pentatonic D E G A | C D E G A. Each row is an octave above the one below
  (notes may overlap between rows).

## Chords: in key, smooth (Q3, Q7)

The chords follow the chosen scale and key, so every chord fits.

| Row | c2 | c3 | c4 | c5 |
|---|---|---|---|---|
| Home | I | IV | V | vi |
| Top | ii | iii | vii° | ♭VII |
| Bottom | Imaj7 | IVmaj7 | V7 | vi7 |

- In C major the grid reads:
  - home: C, F, G, Am
  - top: Dm, Em, B°, B♭
  - bottom: Cmaj7, Fmaj7, G7, Am7
- The grid is built from the scale's own degrees, so in a minor scale I is minor and so on. Scales with
  fewer than 7 notes (pentatonic, blues) and Chromatic use their parent major or minor scale for the chord
  grid. The melody keeps the chosen scale.
- **Scales for the melody only (round 2):** Melodic minor (0 2 3 5 7 9 11), Phrygian dominant / Hijaz
  (0 1 4 5 7 8 10), Whole tone, Diminished whole-half (0 2 3 5 6 8 9 11) and Hirajoshi (0 2 3 7 8). Their
  chord grid is the parent major or minor, chosen by the scale's third. They come after the first nine in
  the list, so saved scale numbers load the same scale. Quarter-tone maqams (Rast, Bayati) wait for
  microtones.
- **Voice leading (always on):** each chord takes the inversion and octave closest to the one before it,
  so chords move smoothly. The root also sounds an octave lower as a bass note.
- In Both hands with chords on, 24 buttons are chord buttons: the same 12-chord grid on the left,
  repeated an octave up on the right by finger (c2..c5 on both hands). The right pinky plays nothing then,
  so both hands have the same 4 x 3 grid.

## Chord sets (round 8)

The left hand's 12 chord buttons can play a **chord set** instead of the in-key grid.

- **CHORD SET** is a big clickable box on the map, under the key, scale and octave boxes. It shows the set in
  use ("In key" by default) and opens the **Chord sets** picker in the Lab window.
- **In key** is the first entry: the 12-chord grid above, unchanged.
- **Presets, by genre:** 65 common progressions in Pop, Rock, Blues, Jazz, Classical, Folk & Country,
  Latin, Arabic & Flamenco, Film & Epic, EDM, Gospel & Soul and J-pop / Anime (the list is in
  `accordion.cpp`, `kPresets`). They are written in Roman numerals against KEY's major scale (bVII is a
  whole step under KEY), so a preset follows the KEY setting. A major or minor preset suits a matching
  scale; with another scale the numerals stay literal against KEY's root. A chord that comes back in a
  progression gets one button. Hovering a preset shows its info and its chords in the current key. The
  Arabic presets are 12-tone equal temperament only, with no quarter tones, as their info says. Sets have no
  slash chords: Gospel's I-IV/I plays a plain IV.
- **Buttons:** a set fills the buttons in order: the home row left to right (A S D F), then the top row,
  then the bottom row; 12 chords a page, up to 24 (slots 13-24 are page 2, see Chord pages). Presets with
  more than 12 chords would spill onto page 2. Unused buttons are blank on the map and silent.
- Voice leading, Latch, Strum/Arp, Colour (add9 on major and minor triads, sus4 on dominant sevenths), the
  chord octave, Both hands with chords and Follow all work with set chords. Follow picks each set chord's
  own scale (see Follow).
- **RESET** (round 10), at the top of the picker, goes back to In key.
- **ADD** (round 10, at the top, where EDIT was) opens the editor on a new, blank set named "New set".
  **Edit** beside every set (In key, each preset, each of My sets) opens that set in the editor: a name, and
  for each of the 24 slots a root and a type. Roots are **relative to KEY** (I, bII, II ... VII, each shown
  with its note in the current key), so a user set follows KEY too. Types: maj, min, 7, maj7, m7, dim, dim7,
  m7b5, aug, sus2, sus4, add9, 6, m6, 9, **custom**, or the slot empty. Custom builds a chord note by note:
  12 buttons R b2 2 b3 3 4 b5 5 #5 6 b7 7 above the root (the root always sounds; 2 to 7 notes). Picking
  custom starts from the chord the slot had. In key's grid opens with its shapes as types (custom where the
  list lacks one).
- **Save to My sets** writes a plain-text file to `Documents\TrackWerk\SynthLab\chord-sets\<name>.txt` and
  plays it. User sets are listed under **My sets**. Editing a preset saves a copy ("<name> (mine)"):
  built-in presets are never overwritten; In key saves as "My chords". Editing one of My sets and saving it
  under the same name replaces it. **Delete** sends a user
  set's file to the recycle bin, never a permanent delete.
- **The file:** `name <text>` and `chord <slot 1-24> <root 0-11, semitones above KEY> <type> [flat]` lines,
  with `#` comments. A custom chord's type is `custom:<notes>`, e.g. `custom:0,3,7,11` (0 first, then 1 to
  6 more of 1-11, rising). Files are untrusted: every field is range-checked, and a bad line is skipped and listed
  with its reason in the picker. A file is read up to 64 KB, and its name must be plain (letters, digits,
  space, `- _ ( )`, ending in `.txt`).
- **Saved:** the set in use is saved in the Lab settings (`chord_set preset:<name>` or `chord_set
  user:<file>`). A missing or unreadable user set falls back to In key.

## Chord pages (round 9)

- **Enter** (tap) turns the chord page, 1 <-> 2. The map shows **PAGE 1** or **PAGE 2** (green) in a box
  beside KEY, which a click also turns, and every chord button's name redraws. The page is saved in the
  Lab settings (`chord_page 1` or `2`). A chord held while the page turns keeps sounding until let go.
- **In key's page 2** has the same places with the opposite quality, so muscle memory carries over: every
  major chord becomes minor and every minor chord major (C major: C -> Cm, Dm -> D, Em -> E, F -> Fm,
  G -> Gm, Am -> A, Bb -> Bbm); diminished becomes the major chord on its root (B° -> B); sevenths: maj7
  -> 7 (Cmaj7 -> C7), 7 -> m7 (G7 -> Gm7), m7 -> 7 (Am7 -> A7). Colour still applies on page 2 (add9 on
  major and minor triads, sus4 on dominant sevenths). C major's page 2 reads Cm Fm Gm A / D E B Bbm /
  C7 F7 Gm7 A7 (home, top, bottom); A minor's A D E Fm / B Cm Gm Em / A7 D7 E7 F7.
- **Chord sets** hold up to 24 chords: slots 13-24 are page 2, filled in the same order. The editor
  shows both pages (P1 and P2 rows), and the file's `chord` lines take slots 1-24 (range-checked).
  Blank slots stay silent.
- **The left pinky's bottom key (5)** tap now cycles the chords' octave, low / middle / high (Split; Both
  hands has one octave, so it does nothing there): the job Enter had. Its hold (Alt, melody up) is
  unchanged. Its circle on the map shows "Chords Low / Mid / High".
- **Split / Both hands** left the keyboard: the **HANDS** button under the left hand on the map switches
  it with a click.

## The right hand in Split (Q4)

A tap on X switches between:

- **Scale:** in-key notes, 15 buttons climbing the scale from the key's root, an octave above the chords.
  The lowest row is the bottom row; within a row the notes rise from the index finger to the pinky, and
  each row goes on where the one below ended, with no repeats. A 7-note scale gives two octaves and the
  top tonic; a pentatonic gives exactly three octaves, each row starting on the tonic.
- **Follow (round 10: chord-scale theory):** the right hand plays the scale of the chord the left hand
  last played, from the chord's root, in Scale's fill (`lab::follow_scale`):
  - **A chord in the key** (every note in KEY's scale) plays the key scale's own mode from its root: in C
    harmonic minor, G or G7 plays G Phrygian dominant (G Ab B C D Eb F), never F#; Dm in C major plays D
    Dorian.
  - **Any other chord** (a set chord, page 2, the borrowed chord, Colour's notes outside the key) takes a
    scale from its quality: major / maj7 Ionian (Lydian with #11), minor / m7 Dorian (Aeolian when the key is
    minor and the chord has no 6), 7 Mixolydian (Phrygian dominant with b9), m7b5 Locrian, dim / dim7 the
    diminished scale, whole-half from the root (0 2 3 5 6 8 9 11), aug whole tone, sus Mixolydian.
  - **Major pentatonic, minor pentatonic, Blues / major blues and Hirajoshi** keep their shape and take the
    major or minor version that matches the chord's third.
  - **Always:** every chord tone is in the melody's notes. A chord tone the scale lacks is added, and the
    scale note a half step above it (or, failing that, below it) goes, so no melody note grinds against a
    held chord tone. Avoid notes of a whole scale (the 4th over a major chord) are kept: the scale stays
    whole, the simpler reading. A shape scale can gain a note this way (a 7th chord's 7th).
  - `--check` runs every scale x key x page x grid chord, Colour off and on (8064 chords), and fails if a
    chord tone is missing; it also checks the C harmonic minor G7 case.
  The root sits nearest
  the MELODY octave's C (-6 to +5 semitones); only MIDI's top pushes it an octave down. Alt still lifts it
  an octave. Before any chord, Follow plays the scale. A new chord changes the buttons from the next press;
  held notes sound on until let go. The map names the current notes and shows the chord's own tones in
  green; the X thumb reads "R: Follow". The chord grid is unchanged, the borrowed 12th chord included
  (with Follow the melody now fits it too). A saved Strum setting loads as Follow.
- **The hands are independent (round 2):** the melody has its own voices (MIDI channel 2), so when both
  hands sound the same pitch, two copies sound and each stops when its own hand lets go.

## Holding without effort (Q5, Q6, Q10)

- **Sustain:** hold Shift (Z). Notes keep ringing while it's held.
- **Latch:** tap Z.
  - A chord keeps sounding after the key is let go, until the next chord or Stop.
  - Latch is the tap switch for Sustain.
- **Strum / Arp:** tap V cycles through:
  - **Off:** the chord's notes together.
  - **Strum:** about 30 ms between notes, low to high.
  - **Arp:** the chord's notes one by one, up, in time with the Lab's tempo, for as long as the chord
    sounds. With Latch on, it keeps going.
- **Colour:** hold Ctrl (V). Chords become sus4 or add9 while it's held: add9 on major and minor chords,
  sus4 on V and V7.
  - In Split the right hand uses X, so Colour's tap switch is the **Tab** thumb on a tap.
  - Tab's hold still opens layer 2 on the board.
- **Melody up:** hold Alt (5). The melody plays an octave up while it's held. Its tap switches are the
  octave thumbs (Space up, C down).

## Function keys (Q8)

| Key | Tap | Hold |
|---|---|---|
| Left pinky top (Z / Shift) | Latch on / off | Sustain |
| Left pinky home (V / Ctrl) | Strum / Arp mode | Colour |
| Left pinky bottom (5 / Alt) | Split: the chords' octave, low / middle / high (round 9) | Melody up an octave |
| Thumb X | Split: right hand Scale / Follow. Both hands: notes / chords | – |
| Thumb Tab (tap) | Colour on / off | (layer 2, the board's own) |
| Thumb C / Space | Octave down / up (Split: the melody's octave only) | – |
| Thumb Esc (tap) | **Stop**: every note off, latch released | (layer 6, the board's own) |
| Thumb Shift/Enter | Chord page 1 / 2 (round 9) | Nothing |

- **Octaves (round 3).** Split has one octave per hand, both kept in the Lab settings: the melody's
  first C, C2 to C5 (C4 by default, an octave above the chords), from C / Space; the chords low / middle
  / high, from 5 since round 9 (their lowest note from C2, G2 or G3, the bass an octave below, never under
  C1). The
  map shows a CHORDS box and a MELODY box (click up, right-click down), and the controls row's Octave
  field is hidden. Both hands is one keyboard with one octave: C / Space move every button, and the map
  shows one OCTAVE box. Each mode keeps its own values. Melody up never goes past MIDI's top note.

- **Key and scale (round 2)** leave the keyboard: the Key and Scale boxes between the hands on the screen
  change them with a click (a right-click goes back one).
- While the accordion layout is on and nothing is being typed, the keys belong to the instrument: Tab
  only toggles Colour (it never switches the Lab's tabs), Esc only stops, Enter only turns the chord page.

## On screen (Q9)

The Lab's button picture shows:

- what every key plays right now: chord names on the left, note names on the right
- the root highlighted and the sounding chord lit
- the function keys with their state: Latch, Strum/Arp, Colour, Split or Both, scale, key and octave
- the Key and Scale boxes between the hands, which a click changes
- every label inside its circle or box (round 10): a long one is drawn smaller (down to half size), and
  chord names are shortened on the map: maj7 M7, maj9 M9, m(maj7) mM7, m7b5 ø7 (dim stays °)

## Accessibility rules (Q10)

- Nothing needs a long hold or two fingers at once. Every hold effect has a tap switch.
- Wrong notes are impossible in every mode except the Chromatic scale.
- The layout, Latch, Strum/Arp, Colour, Split or Both, the scale, the key and the octaves are remembered
  between sessions, in the Lab settings.
- Stop is always one tap.
- A held Alt must not open a window menu, and a held Ctrl or Shift must not trigger Lab shortcuts while
  the accordion layout is on.

## Platforms and file format

- Lab only.
- No song or `.pti` format change: this is how keys become notes.
- The default keyboard layout is unchanged.

## Out of scope (now)

- Recording what is played into a phrase.
- Chord progressions played automatically (a chord set only puts a progression's chords on the buttons).
- More than 24 chords (two pages).
- Velocity: every note plays at the Lab's velocity.

## Help

- Info text on the Lab's button picture, the Split and keys tooltips (the chord grid, CHORD SET, the
  function keys) and the Chord sets picker's own text and tooltips.

## Built (2026-12-08): choices the design left open

- **The 12th chord in minor:** where the scale already has bVII (natural minor, Dorian, Mixolydian), the
  top-row c5 chord is V major instead (A minor: E), so the grid never repeats a chord. In C major it stays Bb.
- **Colour where add9 would leave the key:** iii in major gets sus4 (Esus4), and diminished chords stay as
  they are, so Colour never plays a wrong note.
- **Registers:** chords are voiced with their lowest note from G2 to F#3 (Split's middle chord octave),
  the bass an octave below; the right hand's melody starts an octave above the chords (C4 in C).
- **Both hands with chords:** the right hand repeats the grid by finger (the ring finger plays the c2
  column on both hands), an octave up.
- **Arp tempo:** sixteenths at the SEQ tab's BPM.
- **Taps act on key down,** which the board sends when the key is let go; held Shift, Ctrl and Alt never
  reach ImGui while the accordion layout is on.
