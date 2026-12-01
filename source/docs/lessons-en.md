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

---

## Lesson 4: Chords and a hook

**The idea.** Chords give a song its mood. Deep house loves **minor 7** chords: soft, warm, a little unresolved. Instead of writing every chord by hand, you write **one** chord and move it. `CHD 70` turns a single note into a minor 7 chord (A becomes A C E G). The chain's **TSP** column then plays that same phrase higher: `05` moves it up five semitones to **Dm7**, `07` up seven to **Em7**. Moving one chord shape around like this is a classic house sound, and every chord stays inside A minor.

The progression over four bars: **Am7 – Dm7 – Em7 – Am7**.

**The hook.** A hook is a short tune the ear remembers. Short and repeated beats long and clever: four notes from the chord (A, C, E, G) are enough. `ARP` (arpeggio) on one note plays it as a fast ripple of notes, a bit of sparkle without writing more notes.

**Listen for**

- The chords changing every bar while the bass keeps rolling.
- The hook answering the chords: notes that are already in the chord sound "right" over it.
- The ripple on the ARP note.

**The finished phrases**

Track 6, chords (one phrase, played four times by the chain):

| Row | Note | Inst | FX |
|---|---|---|---|
| 00 | A-3 | 04 | CHD 70 |

Track 6's chain:

| Row | Phrase | TSP | Chord |
|---|---|---|---|
| 00 | the chord phrase | 00 | Am7 |
| 01 | the same | 05 | Dm7 |
| 02 | the same | 07 | Em7 |
| 03 | the same | 00 | Am7 |

Track 7, hook:

| Row | Note | Inst | FX |
|---|---|---|---|
| 00 | E-4 | 05 | |
| 03 | G-4 | 05 | |
| 06 | A-4 | 05 | ARP 37 |
| 0A | C-5 | 05 | |

**Try next**

- Try other chords with `CHD`: `E0` is minor 9, `F0` minor 11. The help for CHD lists them all.
- The second digit of `CHD` changes the voicing (inversion, drop-2): the same chord, a different colour.
- Move the hook one row later and hear how the rhythm changes the tune.

---

## Lesson 5: Arrangement

**The idea.** A loop becomes a song when it **changes over time**. Most dance music changes something every 8 or 16 bars: a part drops out, then comes back. Taking the drums away (the **break**) builds tension; bringing them back (the **drop**) releases it.

**How TrackWerk plays a song.** Each track walks down its own column on SONG. So that tracks stay together, every chain on a song row should last the same time. Here, every chain is four bars long. A track with an **empty** cell stops until you press STOP, so the break gives kick, clap and bass a **silent chain** instead: four bars of a phrase that only holds an `OFF`.

The song: row 00 is the **groove**, row 01 the **break** (chords, hook and hats only), row 02 the **drop** (the groove again). Then it loops.

**Variation without copies.**

- `NTH 44` on the hat roll: the row plays only on the 4th pass of every 4, so the roll comes once every four bars, leading into the next part.
- `CHA 80` on one hat: it plays about half the time. The pattern never quite repeats, and that keeps it alive.

**Listen for**

- The break: the room the chords get when the kick goes.
- The drop: how much harder the beat hits after four bars without it.
- The roll only every 4th bar.

**The finished song**

| Song row | Tracks 1, 2, 5 | Tracks 3, 6, 7 |
|---|---|---|
| 00 | the groove chains | the groove chains |
| 01 | the silent chain | the groove chains |
| 02 | the groove chains | the groove chains |

**Try next**

- Add an intro: kick and hats only, before the groove.
- Make the break eight bars instead of four, and hear the tension grow.
- `HOP` ends a phrase early. Use it in a separate fill phrase for the last bar before the drop.

---

## Lesson 6: Movement

**The idea.** A loop stays interesting when something in it keeps moving, even slowly. Phrase commands move a sound while it plays, without new notes.

- **A filter sweep.** `LPF` (low-pass filter) makes the chords darker. `AUS` beside it starts a ramp, and `AUF FF` a few rows later says where it ends. The filter opens over the bar, every bar.
- **Echoes and room.** `DEL` sends a note to the delay, `REV` sends it to the reverb. Use them on a few notes, not all: the dry notes keep the mix clear.
- **Vibrato.** `PVB` makes a note wobble in pitch, like a singer.
- **Late notes.** `LAT` makes a note land a few ticks late. A slightly late hat feels lazy and human.

**Listen for**

- The chords opening up from dull to bright in each bar.
- The echo trailing after the last hook note.
- The clap sounding bigger with a bit of room.
- The late hat: not wrong, just relaxed.

**The finished phrases**

Track 6, chords:

| Row | Note | Inst | FX1 | FX2 | FX3 |
|---|---|---|---|---|---|
| 00 | A-3 | 04 | CHD 70 | LPF 20 | AUS 80 |
| 0C | | | AUF FF | | |

Elsewhere:

- Track 7, row 0A: `DEL 60`. Row 03: `PVB 46`.
- Track 2, row 04: `REV 40`.
- Track 3, row 02: `LAT 02` (in FX2).

**Try next**

- `PBN` bends a note's pitch up or down while it plays: try it on the last hook note.
- The AUS value sets the curve: `00` eases in, `FF` eases out.
- A TABLE repeats a movement on every note of an instrument (lesson 7 shapes sounds).
