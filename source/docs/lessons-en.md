# TrackWerk lessons: the guide

The lessons build one song, **Sunset Drive**: upbeat nu-disco in A minor at 120 BPM, with the chords Am7, D7, Fmaj7 and E7. In the app, each lesson card shows only what to do. This guide explains why: the musical idea behind each lesson, what to listen for, the finished phrases to compare with, and ideas to try next.

**Opening a lesson.** Press **SELECT** for help, then **START**: the **LESSONS** list opens. **UP/DOWN** chooses a lesson and **A** opens it. Finished lessons show **DONE**.

- Lesson 1 starts its own new song, `FIRSTBEAT`.
- Lessons 2 and later all work on one song, `LESSONS`. If that song is open, a lesson carries on in it: the steps you have already done tick off at once.
- With any other song open, or with **START** in the list, the lesson builds its own starting point: the song as the earlier lessons leave it, as a new project (`LESSONS`, `LESSONS2`, …). Your own songs are never changed.

While a lesson runs, **L** in help goes back one step and **START** in help ends the lesson. Which lessons you have finished is kept in the settings, not in a song.

**How to read the tables.** A phrase has 16 rows, `00` to `0F`. Four rows make one beat, so rows `00`, `04`, `08` and `0C` are the four beats of a bar. Rows not listed in a table are empty.

---

## Lesson 1: First beat

**The idea.** A tracker builds a song from the top down. The **SONG** plays **chains**, a chain plays **phrases**, and a phrase holds the **notes**. Everything else in TrackWerk is a way to fill or shape those three things.

**Listen for** the four notes repeating. A phrase loops until something tells it to move on.

**Try next**

- Put more notes in, then delete some. Empty rows are as important as notes.
- Try another Studio synth on instrument 00. The notes stay the same, the sound changes.

---

## Lesson 2: Drums

**The idea.** Disco and house stand on **four on the floor**: a kick on every beat. A clap on beats 2 and 4 answers it (the **backbeat**). Hats on every sixteenth keep the motion going, and a conga plays across the beat, so the groove never sits still. Each drum gets its own track, so each can be changed and mixed on its own.

**The fill.** On a note, **L+Right** repeats it further down the phrase: every 8 rows, then 6, 4, 3, 2 and 1 row as you press again. Three presses from row 00 give a note every 4 rows, the four kicks of a bar. The fill copies only the column the cursor is on, which is why a note's FX need a fill of their own later.

**Accents.** A beat feels alive when not every hit is equally loud. Here every hat is quiet (`VOL 50`) except the off-beats between the kicks (`VOL 7F`): that "tss" between the kicks is the disco sound.

**Swing.** `SWING` delays every second sixteenth a little. At 50 the beat is straight; 53 gives a light bounce without losing the drive.

**Why these notes.** Each factory drum plays its natural pitch at its own root note: `C-1` for a kick, `C-4` for a clap, `C-3` for this conga. **A** on an empty row repeats the last note you typed, which is why the clap and conga cards name their note.

**Listen for**

- Kick and clap locking together: boom, clap, boom, clap.
- The loud off-beat hats between the kicks.
- The conga answering the kick: it never lands on the same row.

**The finished phrases**

| Track | Sound | Rows | Note |
|---|---|---|---|
| 1 | kick | 00 04 08 0C | C-1 |
| 2 | clap | 04 0C | C-4 |
| 3 | closed hat | every row; 02 06 0A 0E at VOL 7F, the rest VOL 50 | C-5 |
| 4 | conga | 03 06 0A 0B 0E | C-3 |

PROJECT: TEMPO 120, SWING 53.

**Try next**

- Move one conga note a row later and hear the groove change.
- **Drumlab** in Studio makes whole patterns for you. Make one and compare it with yours.

---

## Lesson 3: Bassline

**The key.** The song is in **A minor**. With SCALE set to Minor and KEY A, every note you type lands on a note of that scale.

**The chords.** The song moves through four chords, one bar each: **Am7 – D7 – Fmaj7 – E7**.

- **Am7** is home (the "i" chord).
- **D7** is the bright surprise: in plain A minor the chord on D is minor, but a D *major* with a 7th gives the "dorian" colour that disco and funk love.
- **Fmaj7** is soft and wide.
- **E7** is the tension: its G# pulls hard back to A, so the loop always wants to start again.

**The octave bounce.** The classic disco bass plays the root on every eighth note and jumps an octave up on the off-beats. One phrase is enough for all four chords: the chain plays it four times with **TSP** (transpose) `00`, `05`, `08`, `07`, which moves it from A to D, F and E. Write a pattern once, move it with the harmony.

**Listen for**

- The bass bouncing between the low and high A.
- The bass changing chord each bar while the drums stay the same.

**The finished phrase**

Track 5, bass: A-1 on rows 00 04 08 0C, A-2 on rows 02 06 0A 0E.

| Chain row | Phrase | TSP | Root |
|---|---|---|---|
| 00 | the bass phrase | 00 | A |
| 01 | the same | 05 | D |
| 02 | the same | 08 | F |
| 03 | the same | 07 | E |

SCALE: NAME Minor, KEY A.

**Try next**

- Change the bass sound: the BASS tab has many. A round sound sits under the mix, a bright one cuts through.
- Put a short note (`KIL 03`) on the high octaves for a tighter bounce.

---

## Lesson 4: Chords and a hook

**Chords with one note.** `CHD` turns one note into a chord: `CHD 70` is a minor 7th, `80` a dominant 7th, `60` a major 7th. On an organ, short chord **stabs** on the off-beats (rows 02 06 0A 0E) answer the kick, and `KIL 05` cuts each stab short so it punches instead of droning.

**Why separate phrases here.** TSP moves a chord but keeps its kind: transposing Am7 can only give other minor 7ths. Our four chords are three different kinds, so each gets its own phrase. **L+B+A** in CHAIN copies a phrase to a new one, so you change only the root and the `CHD` value, then fill again.

| Chain row | Root | CHD | Chord | Notes |
|---|---|---|---|---|
| 00 | A-3 | 70 | Am7 | A C E G |
| 01 | D-3 | 80 | D7 | D F# A C |
| 02 | F-3 | 60 | Fmaj7 | F A C E |
| 03 | E-3 | 80 | E7 | E G# B D |

**The hook.** A hook is a short tune the ear remembers. This one, **E G A G E**, uses the A minor pentatonic scale, which fits Am7 and Fmaj7. The chain answers it in a call-and-response:

| Chain row | Phrase | Notes |
|---|---|---|
| 00 | hook | E-5 G-5 A-5 G-5 E-5 on rows 00 02 04 07 0A |
| 01 | answer | D-5 E-5 C-5 A-4 on rows 00 03 06 0A (over D7: its own C, D and A) |
| 02 | hook | the same as row 00 |
| 03 | ending | D-5 B-4 E-5 on rows 00 03 06 (over E7: its 7th, 5th and root) |

**Listen for**

- The stabs bouncing between the kicks.
- The hook coming back in bar 3, and the ending leading back to the start.

**Try next**

- `CHD 74` plays the Am7 in a wider voicing (drop-2). Try the other voicings.
- Leave the stabs long (no `KIL`) and hear how they blur.

---

## Lesson 5: Arrangement

**A guide-tone line.** The strings play a single long note per chord, a note of each chord, chosen so the line barely moves: **E** over Am7, **F#** over D7, **E** over Fmaj7, **G#** over E7. A line that moves this little between chords is called **voice leading**. One phrase with E-4, moved by TSP `00 02 00 04`, plays it.

**How TrackWerk plays a song.** Each track walks down its own column on SONG. So that the tracks stay together, every chain on a song row lasts the same time: here, four bars. That is why the drum chains get four rows too. A track with an **empty** cell stops until STOP, so a part that rests gets a **silent chain**: four bars of a phrase holding only an `OFF`.

**The song**

| Song row | Part | What plays |
|---|---|---|
| 00 | intro | kick and hats |
| 01 | verse | drums, bass and organ |
| 02 03 | chorus | everything |
| 04 | break | hats, conga, organ and strings |
| 05 06 | chorus | everything |

**Listen for**

- The intro: the beat alone, waiting for the harmony.
- The break: the room the chords get without kick and bass, and how hard the chorus hits after it.

**Try next**

- Add an outro: copy the intro to the end.
- Make a second hat phrase with a roll (`RPT`) in its last bar for the row before the chorus.

---

## Lesson 6: Movement

**The idea.** A loop stays alive when something keeps moving.

- **A filter that opens.** `LPF 30` makes the strings dark. `AUS` beside it starts a ramp, and `AUF FF` on row 0F says where it ends: the strings open up over every bar.
- **Echoes.** The lead's INSTRUMENT sends to the delay (`DEL 50`). The delay's default time is half a second, a quarter note at 120 BPM, so the echoes land on the beat.
- **Room.** The clap's INSTRUMENT sends to the reverb (`REV 40`), so it sounds like a room instead of a dry click.
- **Vibrato.** `PVB 44` on the last note of the ending makes it sing.

**Listen for**

- The strings swelling from dull to bright in each bar.
- The echoes trailing the hook.

**Try next**

- The AUS value sets the curve: `00` eases in, `FF` eases out.
- `PBN` bends a note's pitch while it plays: try it on the last hook note.
