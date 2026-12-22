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

MIXER only (master strip), plus the export done line. In wide mode the three numbers sit beside the master meter
instead of under it. Top strip view 9 (`top-strip-views.md`, the limiter at work) is unchanged.

## How it is measured

- **On the UI side.** The audio thread already copies the master output for the scopes and meters (60 ms peak poll,
  `mixer.h`). The loudness meter reads the same copy: K-weighting filter, 400 ms blocks with 75 % overlap, the R128
  gates, 4× oversampled true peak, all on the UI thread.
- **If the copy drops blocks** (the UI was busy), the meter skips them: the readings are honest for what was heard,
  and an exported file's numbers come from the export itself, measured offline on every sample.
- Measured after the master fader and limiter: what you hear is what you export.

## File format and version

None. Not saved in the song.

## Platforms

UI thread cost: a few hundred multiply-adds per 400 ms block, negligible on handhelds. Shared UI code, all platforms.

## Real time

No new work on the audio thread. The meter reads the existing master copy through its existing lock-free path.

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
