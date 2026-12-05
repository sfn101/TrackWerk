# Slicer and sample editor enhancements

**Status:** planned 2026-12-02, high priority (before the rest of item 17). Phases 1 and 2 unblock the paused
lessons course; phases 3-6 follow.

## Why

While building the sampling lesson (item 17, lesson 8) the SAMPLE EDITOR's hit finder found **93 hits** in a
20-second piano recording at the default SENS 64, and still **51 at SENS 0**: it fires three or four times on every
soft piano note, about 40 ms apart, and misses some soft bass notes. The demo song Gymno Flip needs 18 chops. So the
lesson cannot work, and any soft or sustained sound (piano, pads, vocals, guitar) slices badly. Drums slice well.

Measured with the app's own detector (`AudioEngine::detectTransients`, `native/transient-detector.cpp`) on
`Samples/TrackWerk Lessons/piano-gymnopedie-chops.wav`:

| SENS | 0 | 16 | 32 | 48 | 64 (default) | 96 | 128 |
|---|---|---|---|---|---|---|---|
| Hits | 51 | 57 | 66 | 76 | 93 | 121 | 128 (the cap) |

The first hits at SENS 64 fall at 0.82, 0.86, 0.90, 0.93 s, then 2.41, 2.54, 2.60, 2.64 s: one note, four hits.

### What the detector does today

Spectral flux (the sum of rises in each frequency bin between short FFT frames), one threshold for the whole
selection (the mean flux times a factor from SENS, and a floor of 0.5-2.5 % of the loudest frame), a local-maximum
test against the two neighbouring frames, hits at least **35 ms** apart taken in time order, each moved to the
steepest rise nearby (`refine_onset`, 1 ms steps). Good for drums: one sharp attack, then quiet. On a piano the
attack is soft and the strings keep ringing, so the flux has several small peaks per note, each above a
whole-file average.

### What professional slicers do (checked 2026-12-02)

- **Ableton Simpler:** slice by Transient (with sensitivity), Beat (beat divisions), Region (N equal parts) or
  Manual. Lowering the sensitivity turns off the weaker markers and **merges** their slices.
- **FL Studio (Slicex, Fruity Slicer):** presets **Dull / Medium / Sharp** (rough, normal, fine); snaps cuts to
  zero crossings; uses slice data already in the WAV. Users report Dull suits one-shots, Medium "far too many".
- **Akai MPC:** chop by Threshold, Regions (equal parts) or Manual, and re-chop.
- **Polyend Tracker:** auto slice by loudness changes, plus manual. Its users ask for a slice count and a
  sensitivity: it has neither.
- **ChooChooTracker** (MIT, read 2026-12-02, `chipnomad_lib/synth/sample_transient.cpp`): spectral flux, a
  threshold from the median flux with a floor up to **half the strongest flux** at low sensitivity, local maximum
  over ±3 frames, **50 ms** minimum gap applied **strongest first**, and an optional **count** that keeps the N
  strongest hits. Its editor is simpler than ours (crop, normalize, delete, silence, fades, one undo).
- **aubio** (GPL-3, the onset detector behind Sonic Visualiser): several detection methods, **HFC** for percussive
  hits and **complex domain** (magnitude and phase) for polyphonic and soft material; a **minimum time between
  hits**; a **silence threshold** in dB; a peak-picking threshold.
- **librosa** (ISC): a hit must be the local maximum **and** exceed the **local** average by a margin; a **wait**
  between hits; **backtracking** each hit to the energy minimum just before it.

Conclusion: keep our editor, which already does more than most (TRANSIENT / DIVIDE / MANUAL, a hit review, TO INST,
CHOP, repair tools, rendered FX, SYNC), and bring its hit finder up to these standards.

## The plan

Each phase is built, tested on Windows by hand, green in CI and merged on its own branch before the next starts.

### Phase 1: a hit finder for drums and for sustained sounds (fixes lesson 8) - Done 2026-12-03

On the slicing row (MODE / SENS today) the editor gains **TYPE**, and the finder changes underneath:

1. **TYPE: DRUMS / TONAL.** DRUMS is today's percussive detection. TONAL adds what soft and sustained sounds need:
   the spectrum on a log (dB) scale, so quiet notes count as much as loud ones, and the complex-domain measure
   (changes in pitch and phase, not only in level), which finds notes that hardly get louder. Default: DRUMS, as
   today, so nothing changes for existing users; the lesson sets TONAL.
2. **A minimum gap between hits** that depends on TYPE and SENS: DRUMS 30-60 ms, TONAL 100-250 ms; the lower the
   SENS, the longer the gap. No extra cell: TYPE and SENS set it.
3. **Strongest first.** Candidate hits are sorted by strength and the gap is enforced from the strongest down, so
   the real attack wins its cluster and weaker neighbours merge into its slice (Ableton's behaviour).
4. **A local threshold.** A hit must stand out from the sound around it (a moving median over about one second),
   not from the whole selection's average, so a quiet intro and a loud drop are judged fairly.
5. **A floor that rises as SENS falls:** at SENS 0 only hits at least about half as strong as the strongest survive
   (as ChooChooTracker); at SENS FF almost everything above the noise.
6. **A silence floor:** nothing quieter than about -60 dB (DRUMS) or -50 dB (TONAL) below the selection's peak can
   be a hit, so room tails and hiss never count.
7. **COUNT (optional):** a cell beside SENS, `--` = automatic, or 2-64: keep exactly the N strongest hits.
8. **Clean starts:** keep `refine_onset`, and for TONAL also move each cut back to the quiet point just before the
   attack (backtracking), so no chop clips its note's start.

Controls: row 10 becomes MODE, SENS, TYPE, COUNT (each A + arrows, A+B resets). The help entry for each, and the
manual's sample editor section, say what they do and when to use them. TYPE and COUNT are remembered like SENS.

Performance: the same one small FFT per hop as today, plus a phase difference per bin for TONAL and a running
median; a 20 s scan stays a fraction of a second on the handhelds. It runs only on FIND HITS / a MODE change,
never in the audio callback. Measured before and after on Windows; on the RG505 when it is next tested.

Checks (a new `ptslicer-check`, Windows and Linux CI):
- The lesson piano with TYPE TONAL at the default SENS: all 18 of Gymno Flip's chop points found within 30 ms,
  no other hit inside the opening, 16-22 hits on the whole 20 s (the piece goes on after the 18 chops).
- A drum loop with known hit times, TYPE DRUMS: every hit found within 10 ms, no doubles.
- COUNT 8 on the piano: exactly 8, the strongest.
- Silence and a sustained sine: no hits. A 20 s scan under a set time on Windows.

Format: no song-format change (hits become the same slice markers as today).

Built 2026-12-02 (`native/onset-detector.cpp`, `ptslicer-check`, sounds in `tests/studio/slicer_sounds.h`).
What changed from the plan above, after scoring it on made-up recordings with hand-placed hits:

- **One analysis for both TYPEs: SuperFlux** (Böck & Widmer 2013) instead of plain flux and the complex-domain
  measure. Bins grouped into 24 bands per octave, compressed like dB (knee 50 dB under the peak), each band
  compared with the loudest of its neighbours 20-30 ms back. The complex-domain term fired on noise, chorus and
  piano pedal resonance; the per-bin version flickered in noise and hid hi-hats under a crash. TYPE now sets the
  gap (DRUMS 30-60 ms keeps flams and 32nd rolls; TONAL 60-150 ms) and the silence floor (-60 / -50 dB).
- **No floor against the strongest hit** (item 5 dropped): one loud consonant or crash hid every note around
  it. Instead a hit must be `ratio` times above the median of the half second around it and at least a set size
  on the dB scale; both fall geometrically with SENS (00: 8x, 40: 2.75x, FF: 1.15x).
- **Cut placement for both TYPEs**: the last 5 ms-quiet moment before the rise, only when the level jumps at least
  6 dB; otherwise the steepest rise nearby. Cuts within 10 ms of the end are dropped.
- **TONAL's second ear, a new pitch** (added 2026-12-02 after the user asked for better piano and pads): a
  4096-point FFT every 20 ms, quarter-tone bands from E1 to C8, each compared with its neighbours (±50 cents,
  so vibrato stays inside) over the 300 ms before. A peak with no fast hit near it becomes a hit on the fast
  ear's strongest change in the 150 ms before. It finds a soft note under a ringing chord and most chord
  changes in a crossfading pad. A slow-change detector tried first was removed (chorus beating hid the chords).
- **Editing found cuts, as in other samplers** (Ableton, Slicex, Polyend: detect, then fix by ear), with no new
  button: tap A while it plays cuts at the playhead in every mode; A+B on a cut puts a moved one back and
  deletes any other; ADD @S and REMOVE as before. Adding or deleting hands the cuts over: MODE turns MANUAL,
  the message line says "YOUR CUTS NOW / MODE MANUAL", and SENS / TYPE / COUNT no longer redo them. Setting
  MODE back to TRANSIENT detects afresh. COUNT goes to 128 (hex 80); one step up from `--` is the hits found
  plus one, so a missed note is one press.
- **ADD @S splits, and can be held** (asked by the user 2026-12-02, name kept): a press splits the slice on row
  11 in the middle (or cuts at S when S was moved inside a slice) and moves the cursor to the new cut, so
  pressing again splits again. Held, a `+` line shows the cut-to-be; A+D-pad moves it (START f's steps and
  snap); releasing A cuts. Another button during the hold cancels. Before, ADD @S cut only at S, which
  stepping slices puts on an existing cut, so it seemed to do nothing.

Scores at the default SENS 40 (found / real, wrong cuts):

| Sound (what makes it hard) | DRUMS | TONAL |
|---|---|---|
| Drums: ghosts at -14 dB, hats under a crash, open hats, a 32nd roll (22 hits, right within 10 ms) | 22/22, 0 | 20/22, 0 (roll merged) |
| Piano: pedal, a note at -20 dB, a re-struck note, notes 200 ms apart (14, within 30 ms) | 14/14, 0 | 14/14, 0 |
| Pads: 300 ms crossfades, chorus, a swell (4, within 80 ms) | 1/4, 0 | 3/4, 0 |
| Voice: legato notes, vibrato, a "t" (7, within 40 ms) | 7/7, 1 (a breath) | 7/7, 0 |
| Lesson piano, Gymno Flip's 18 chops (within 30 ms) | 18/18, +4 real later notes | 18/18, +3 |

The soft piano note is an A5, outside the chord's overtones. The same note an octave above a chord tone
(G5 over G4, all of it on that tone's overtones, -24 dB) is not found: it is close to inaudible. The pad's
last chord change loses to its own volume swell. A trained model (basic-pitch) was considered and set aside
for now (2026-12-02). A 20 s scan takes about 0.1 s on Windows.

### Phase 2: quick wins

1. **CLEAR:** on the slice tools row, one press removes every slice point (UNDO brings them back). The audio is
   never touched: chops are markers beside it.
2. **TO PHRASE (chops to a phrase):** one press writes the chops into the next blank phrase, one note per chop,
   each on the row nearest its time at the song's tempo (rhythm kept, like Ableton's slice to MIDI); more than 16
   rows' worth continues in further phrases, chained in a new chain. The status line names the phrase and chain to
   place on SONG. A chopped break plays at once and is then rearranged.

**Layout replaced (2026-12-04):** the user turned down the crowded one-screen layout below, and the editor is
being rebuilt in pages: [sample-editor-pages.md](sample-editor-pages.md). Phase 2 is done when that spec's three
steps are. CLEAR and TO PHRASE keep the logic built in `76a895d` and move to its SLICE page as CLEAR MARKS and TO
PHRASE.

Decided while building (2026-12-04, layout since replaced): CLEAR and TO PHRASE sit on the INDEX row (row 11), after INDEX and
START f, because the slice tools row is full; eight buttons there clipped their names (rendered with the
app's own drawing code). Row 11 shows only when slicing is on, which is the only time either does anything.
TO PHRASE always makes a new chain, even for one phrase, so it can be placed on SONG with one A (it becomes
the last edited chain). Free phrases and chains are those blank and placed nowhere; all are found before
anything is written, else "NO FREE PHRASES / n NEEDED" or "NO FREE CHAINS". Two chops on one row go on
consecutive rows. At most 72 chops (C-4 to B-9) and 16 phrases. The instrument takes the editor's cuts and
SLICE CUT if it was OFF. CLEAR's UNDO restores the cuts and MODE, while no cut was added and no audio edit
was made since; the multi-step undo of phase 3 replaces this.

### Phase 3: undo with steps, and redo, in the sample editor - Done 2026-12-04

Built as one history for audio and mark edits. The engine's one backup became the top of a list: a committed edit
moves the backup it replaced into the history instead of freeing it, a level edit (NORM, GAIN dB) does the same;
UNDO copies the slot for REDO before restoring; a new edit drops REDO. Budget: 32 MB on devices with 1 GB or less,
128 MB on Android, 256 MB elsewhere, oldest steps dropped first. The editor keeps the marks of every step beside
it, so UNDO and REDO bring back marks with their audio. REDO is a cell after UNDO in the top row, and SELECT+DOWN.
Kept apart from "Undo everywhere": the screens of song data share only the buttons. NORM and GAIN dB on picks are
still refused (each would be its own step); left for later.

UNDO keeps several steps instead of one, with REDO beside it. Steps are limited by memory, not by count: a budget
per platform (desktop and Android larger, handhelds small), oldest dropped first, the budget shown in the help.
Decide with "Undo everywhere" (OZMA section of the roadmap) whether both share one design.

### Phase 4: dropped (2026-12-04)

The user's decision: OVERWRITE stays final, as in hardware samplers (the MPC and the Octatrack ask, then it is done).
Instead OVERWRITE now asks first: the first A says "REPLACES THE FILE FOR GOOD / A AGAIN TO OVERWRITE", the second
writes, anything else takes it back. The plan below is kept for the record only.

### (Dropped) a way back after OVERWRITE

OVERWRITE keeps the replaced file: the last 5 versions of a sample in `Backups/Samples/<name>/`, as SAVE keeps the
last 5 versions of a song. A **REVERT** button in the editor puts the newest one back. Disk use stays small:
a file is backed up once per editor session, and only when its audio changed (markers alone do not count, they
are restored by CLEAR or UNDO).

### Phase 5: beat slicing and tempo - Done 2026-12-04

Built: MODE BEAT (appended after MANUAL: MODE survives sessions) with TEMPO and GRID (1/4, 1/8, 1/16) in the row
where TRANSIENT has SENS/TYPE/HITS. Its marks are worked out when read, from TEMPO, GRID and the audio, so they
are never stale; moving or adding marks then works as under TRANSIENT. The tempo guess: a BPM in the file name,
else the whole-bar length (1-16 bars of 4/4) nearest 120 between 70 and 180, else the song's TEMPO; drawn `~`
until set, A+B goes back to it. Left for later (marked `shortcut:` in the code): a guess from the onset pattern.

1. **MODE BEAT:** slice on the beat grid (1/4, 1/8, 1/16) at a tempo, for loops.
2. **Tempo detection:** the loop's tempo from its onset pattern (autocorrelation of the onset strength), from its
   file name ("90bpm", "90 BPM") or from its length in whole bars, shown before slicing and editable; a guess is
   marked as a guess.
Built together with "Smarter loop tempo" from the OZMA section of the roadmap.

### Phase 6: loop crossfade - Done 2026-12-04

Built as XFADE on the EDIT page's last row: the selection is the loop; A+LEFT/RIGHT picks 10, 25, 50, 100, 250 or
500 ms; A blends the loop's last part into its first (equal power) and deletes the last part, one UNDO step.
Refused with picks and when the selection is shorter than twice the length.

An **XFADE** operation in the editor: blend the end of the loop into its start over a chosen length, so a
sustained sound loops without a click. Rendered into the sample (no playback cost).

## After phases 1 and 2: resume the lessons

Item 17 is paused for this work (see the roadmap). Lesson 8's "Find the notes" card then says to set TYPE to TONAL
before FIND HITS, and mentions CLEAR for starting over; `ptlessons-check` asserts the finder gives the demo's
chops. Then the remaining lessons steps in `help-and-lessons.md` ("Paused 2026-12-02").

## Platforms

Shared code only (`native/transient-detector.cpp`, the editor module and its dispatch). No new dependency: aubio,
librosa and ChooChooTracker are references for the method, not code we copy. If aubio code were ever copied it is
GPL-3 and would need its notice.

## Out of scope

Pitch detection of each chop (naming its note), automatic chord detection, non-destructive time-stretch while
playing, and touch or mouse editing of the waveform beyond what exists.

## Help

Each phase adds or corrects: the SELECT help of every new cell (`help_text.h`), the sample editor section of
`docs/manual-en.md`, and the help of MODE and SENS where their behaviour changes. A phase is not done until its help
is written.
