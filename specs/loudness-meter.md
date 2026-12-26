# Loudness meter in MIXER

Written 2026-12-20 from the roadmap item "Loudness meter in MIX" (asked 2026-12-06). Decisions made here by the spec
writer, open to the user's review.

## Goal

Show how loud the song is in LUFS, the unit streaming services and modern tools use, beside the peak meters, so a
song can be brought to a fair level before export without guessing. A new song keeps -9 dB of headroom (track
faders -6 dB, master -3 dB) and export doesn't normalise, so sparse songs can come out far below commercial levels.

## What others show (checked 2026-12-20, from their manuals; (?) = not verified)

- **M8:** peak meters per track and master, a limiter with clip indication; no LUFS.
- **Polyend Tracker:** peak meters and a master limiter; no LUFS (?).
- **OpenMPT:** peak VU meters; loudness only through plugins.
None of our comparison trackers shows LUFS, so this is a step past them, in the simple form DAWs use.

## What is shown

Three numbers under the master meter on MIXER, in the label font:

| Reading | Means | Window |
|---|---|---|
| `ST -14.2` | short-term loudness, LUFS | the last 3 s (EBU R128) |
| `INT -15.8` | whole-song (integrated) loudness, LUFS, gated as R128 | since playback started |
| `TP -0.6` | true peak, dBTP (4× oversampled peak) | since playback started, held |

- A small tick on the master meter's scale at **-14 LUFS** (the common streaming level), as a guide, not a rule.
- TP turns the theme's warning colour above -1.0 dBTP.
- INT and TP reset each time playback starts. No reset button: A+B on the master strip already resets the fader.
- While stopped, the last values stay, dimmed.
- **After an export:** the render dialog's done line adds the file's numbers: `EXPORTED: -14.6 LUFS, TP -1.2`.

## Screens

MIXER only (master strip), plus the export done line.
*(default)* In all six themes, square and wide, the three numbers sit at the right of the MASTER heading, under the
master meter (DESKTOP: in the Master window's title bar): there is no room under or beside the meter itself.
*(default)* TP's warning is a red badge; ST covers what there is until 3 s have played; a silent export says only
`EXPORTED!`. Top strip view 9 (`top-strip-views.md`, the limiter at work) is unchanged.

## How it is measured

- **On the audio thread, on every sample**, never on the scope or meter copies, which the UI may skip: K-weighting
  filter, 400 ms blocks with 75 % overlap and 4× oversampled true peak. The blocks go into a fixed-size loudness
  histogram for the R128 gates, so a whole song needs no growing memory. The UI only reads and draws the three
  results.
- Measured after the master fader and limiter: what you hear is what you export.

## File format and version

None. Not saved in the song.

## Platforms

Audio thread cost: the K-weighting and true-peak filters on the stereo master, measured on the handhelds with the
engine timing tool (`engine-profiler.md`) before merge. Shared code, all platforms.

## Real time

The meter runs in the audio callback with fixed state: no allocation, locks or I/O. It hands ST, INT and TP to the
UI through a seqlock (`songcore/seqlock.h`).

## Owns / doesn't own

- Owns: the three readings, the -14 tick, the export numbers.
- Master limiter (`master-limiter.md`) and the faders stay as they are; no auto-gain.

## Help

- SELECT help on MIXER's master strip: what ST, INT and TP mean, in one line each, and that they restart with playback.
- Manual: MIXER section, "How loud is my song", with the -14 LUFS guide and how to raise level safely with LIM and
  the faders.

## Tests

- Host check: a stereo 1 kHz sine at -23 dBFS on both channels reads -23.0 ±0.1 LUFS (EBU Tech 3341 test 1), and a
  known inter-sample peak reads above its sample peak.
- The EBU R128 compliance test files (if their licence allows a test copy; otherwise generated signals) within 0.1.
- An exported file's numbers equal a measurement of the WAV.

## Out of scope

- Normalising the export to a target.
- Momentary loudness (400 ms), loudness range (LRA), per-track loudness.

*(default)* Cost measured on the Windows PC only (`ptloudness-check`): about 0.3% of real time at 48 kHz. Handhelds not measured.
