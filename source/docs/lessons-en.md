# TrackWerk lessons: the guide

The lessons build one deep-house song in A minor at 122 BPM. In the app, each lesson card shows only what to do. This guide explains why: the musical idea behind each lesson, what to listen for, the finished phrases to compare with, and ideas to try next.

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

## Lesson 2: Drums that groove

**The idea.** House is built on **four on the floor**: a kick on every beat. A clap on beats 2 and 4 answers it (the **backbeat**). Hats on the **off-beats**, between the kicks, give the "tss" that makes it move. Each drum gets its own track, so each can be changed and mixed on its own.

A beat feels human when it is not perfectly even:

- **Accents.** Not every hit is equally loud. A few quieter hats make the loud ones stand out.
- **A roll.** `RPT` (retrigger) repeats the last hat very fast. Used once at the end of a bar, it leads the ear into the next one.
- **Swing.** `SWING` delays every second sixteenth a little. At 50 the beat is straight; around 56 to 58 it starts to shuffle. That is the feel of most deep house.

**Why these notes.** Each factory drum sound plays its natural pitch at its own root note: about `C-1` for a kick, `C-4` for a clap, `C-5` for a hat. Any other note plays it higher or lower, which is useful later for tuning drums.

**Why A, A.** Tapping A twice fast on an empty row puts a note in and gives it the next free instrument. That is the quickest way to give a new track its own sound.

**Listen for**

- The kick and clap locking together: boom, clap, boom, clap.
- The hats sitting between the kicks, not on top of them.
- The swing: play the song, change `SWING` between 50 and 57, and hear the hats start to bounce.

**The finished phrases**

Track 1, kick:

| Row | Note | Inst |
|---|---|---|
| 00 | C-1 | 00 |
| 04 | C-1 | 00 |
| 08 | C-1 | 00 |
| 0C | C-1 | 00 |

Track 2, clap:

| Row | Note | Inst |
|---|---|---|
| 04 | C-4 | 01 |
| 0C | C-4 | 01 |

Track 3, hats:

| Row | Note | Vol | Inst | FX |
|---|---|---|---|---|
| 02 | C-5 | 7F | 02 | |
| 06 | C-5 | 60 | 02 | |
| 0A | C-5 | 7F | 02 | |
| 0E | C-5 | 60 | 02 | |
| 0F | C-5 | 50 | 02 | RPT 30 |

PROJECT: TEMPO 122, SWING 57.

**Try next**

- **Drumlab** in Studio makes whole patterns for you. Make one, compare it with yours, and keep the one you like.
- Add a closed hat on every row on a fourth track, quiet, for a busier feel.
- Move the clap a row late on one beat and hear how it drags.

---

## Lesson 3: Bassline

**The idea.** The bass and the kick share the low end. If both hit at the same moment, they fight and the mix gets muddy. A house bassline usually plays **between** the kicks, on the off-beats, so each has its own moment. This is the "rolling" bass that pushes the beat forward.

**The key.** The song is in **A minor**. Setting the SCALE to Minor with the key A means every note you type lands on a note of that scale, so nothing sounds wrong. The bassline uses the notes of the A minor chord and its seventh: **A, C, E, G** (Am7). Those four notes will fit every chord in lesson 4.

**Movement**

- **A second phrase** with other notes keeps a repeating line from getting boring. A chain plays its phrases one after the other.
- **An octave jump.** The same note an octave up adds bounce without leaving the chord.
- **A slide.** `PSL` (pitch slide) glides from the previous note into this one, the classic synth-bass move.
- **Short notes.** `KIL` stops a note after a few ticks. Short bass notes leave space for the kick and make the groove tighter.

**Listen for**

- The bass filling the gaps between the kicks.
- The slide: a smooth bend rather than a jump.
- The short note: more space and punch. Remove `KIL` and hear the difference.

**The finished phrases**

Track 5, bass, phrase 1:

| Row | Note | Inst |
|---|---|---|
| 02 | A-2 | 03 |
| 06 | C-3 | 03 |
| 0A | E-3 | 03 |
| 0E | G-3 | 03 |

Track 5, bass, phrase 2 (chain row 01):

| Row | Note | Inst | FX |
|---|---|---|---|
| 02 | A-2 | 03 | |
| 06 | A-2 | 03 | KIL 03 |
| 0A | A-3 | 03 | PSL 08 |

SCALE: NAME Minor, KEY A.

**Try next**

- Change the bass sound: the BASS tab has many. A round sound sits under the mix; a bright one cuts through.
- Play the bass on the beat instead of between, and hear it fight the kick.
- Try `PSL` with a larger value for a slower slide.
