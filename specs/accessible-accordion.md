# The accessible accordion keyboard

Agreed with the user on 2026-12-08 (all ten design answers). Synth Lab first (`source/synthlab`, the split
keyboard layout, `lab_settings.*` and the accordion code in `main.cpp`); the move into the app comes later.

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
- The right pinky column (I, M, P) is plain keys.

## Note columns: 8 (Q1)

The pinky columns no longer play notes. The notes are **4 columns per hand**: left c2..c5, right c5..c2.
Columns run left to right across both hands. Rows: bottom 0, home 1, top 2.

## Two layouts (Q2)

A tap on 5 switches between them. **Split** is the default.

- **Split:**
  - The left hand's 12 buttons are chords.
  - The right hand's 12 buttons play the melody, at the same time.
- **Both hands:** today's layout on 8 columns. All 24 buttons play the melody, or chords when X switches
  them. Along a row the scale climbs across both hands, and each row is an octave above the one below.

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
- **Voice leading (always on):** each chord takes the inversion and octave closest to the one before it,
  so chords move smoothly. The root also sounds an octave lower as a bass note.
- In Both hands with chords on, all 24 buttons are chord buttons: the same 12-chord grid on the left,
  repeated an octave up on the right.

## The right hand in Split (Q4)

A tap on X switches between:

- **Scale:** in-key notes, 12 buttons climbing the scale from the key's root.
- **Strum:** only the notes of the chord the left hand last played, climbing the buttons over the octaves,
  like the Omnichord's strum plate. Every button fits.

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
| Left pinky bottom (5 / Alt) | Split / Both hands | Melody up an octave |
| Right pinky top (I) | Next scale | – |
| Right pinky home (M) | Next key (C, C#, D …) | – |
| Right pinky bottom (P) | **Stop**: every note off, latch released | – |
| Thumb X | Split: right hand Scale / Strum. Both hands: notes / chords | – |
| Thumb Tab (tap) | Colour on / off | (layer 2, the board's own) |
| Thumb C / Space | Octave down / up | – |

## On screen (Q9)

The Lab's button picture shows:

- what every key plays right now: chord names on the left, note names on the right
- the root highlighted and the sounding chord lit
- the function keys with their state: Latch, Strum/Arp, Colour, Split or Both, scale, key and octave

## Accessibility rules (Q10)

- Nothing needs a long hold or two fingers at once. Every hold effect has a tap switch.
- Wrong notes are impossible in every mode except the Chromatic scale.
- The layout, Latch, Strum/Arp, Colour, Split or Both, the scale, the key and the octave are remembered
  between sessions, in the Lab settings.
- Stop is always one tap.
- A held Alt must not open a window menu, and a held Ctrl or Shift must not trigger Lab shortcuts while
  the accordion layout is on.

## Platforms and file format

- Lab only.
- No song or `.pti` format change: this is how keys become notes.
- The default keyboard layout is unchanged.

## Out of scope (now)

- The app's own keyboard and buttons, which come at the move.
- Recording what is played into a phrase.
- Chord progressions played automatically.
- More than 12 chords.
- Velocity: every note plays at the Lab's velocity.

## Help (for the move into the app)

- A SELECT help entry for the accordion layout.
- A manual section with the button map, the chord grid and the function keys.
- Info text on the Lab's button picture.

## Built (2026-12-08): choices the design left open

- **The 12th chord in minor:** where the scale already has bVII (natural minor, Dorian, Mixolydian), the
  top-row c5 chord is V major instead (A minor: E), so the grid never repeats a chord. In C major it stays Bb.
- **Colour where add9 would leave the key:** iii in major gets sus4 (Esus4), and diminished chords stay as
  they are, so Colour never plays a wrong note.
- **Registers:** chords are voiced with their lowest note from G2 to F#3 (octave 3), the bass an octave
  below; the right hand's melody starts an octave above the chords (C4 in C).
- **Both hands with chords:** the right hand repeats the grid by finger (the ring finger plays the c2
  column on both hands), an octave up.
- **Arp tempo:** sixteenths at the SEQ tab's BPM.
- **Taps act on key down,** which the board sends when the key is let go; held Shift, Ctrl and Alt never
  reach ImGui while the accordion layout is on.
