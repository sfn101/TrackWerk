# Stream samples from disk

Written 2026-12-20 from the roadmap item "Stream samples from disk" (agreed 2026-12-03) and the OZMA idea "Long
samples from storage" (proposed 2026-11-25), merged here as one design. Decisions made here by the spec writer, open
to the user's review.

## Goal

Play sample libraries and long recordings far larger than RAM, so big orchestral and game-music libraries work on
phones and laptops. Today every sample is decoded in full into RAM as 32-bit float, L and R apart
(`engine-samples.cpp` `loadSampleFromWavFile`), capped only by free memory (`common/platform_memory.cpp`
`load_budget_bytes`).

## How it works

- **Which samples stream:** WAVs longer than **20 s** stream, automatically. Shorter ones load as today. No switch per
  instrument in the first version (decided here: fewer things to explain; the size rule covers drums, loops and
  one-shots, which stay in RAM).
- **Head in RAM:** the first 0.5 s of a streamed sample stays in memory, so a note starts at once. A worker thread
  reads ahead of each playing voice into a ring. `pt::LocalWavSource` (`common/local_wav_source.h`) already streams a
  WAV through a worker and a lock-free ring with no I/O in the audio callback; it is the starting point.
- **Loops, slices, Offset:** the loop region and every slice start (0.5 s each) are kept in RAM too, so jumps to them
  need no read. An `OFF`set jump to anywhere else starts from the nearest resident point and the ring catches up; if
  it can't in time, the voice plays silence until it does and the PERFORM meter shows a `DISK` mark.
- **Reverse:** the ring reads backwards. Ping-pong loops are inside the resident loop region.
- **Compressed files** (MP3, FLAC, OGG, Opus) over 20 s are decoded once to a cache WAV in `.cache/stream/` and
  streamed from there. The cache keeps at most 2 GB (oldest out first).
- **Whole sample when needed:** the sample editor, the hit finder, granular, SP FREEZE, resample and export load the
  sample in full while they use it, as today (same budget check). Leaving the editor drops back to streaming.
- **Cap on streaming voices:** at most 8 streamed voices at once on the handhelds and 32 elsewhere (a new streamed
  note past the cap steals the oldest streamed voice). Set in `platform_caps.h`.

## Screens and controls

- **INST POOL**'s sample RAM readout counts only what is in RAM, and marks streamed samples with a small `S` after
  the name.
- No new control in the first version.

## File format and version

None. Songs, presets and samples are unchanged; streaming is how the app plays them.

## Platforms

- **Windows, Linux desktop:** SSDs and HDDs read far faster than needed.
- **Android:** samples inside the TrackWerk folder are read with plain file reads; files reached only through
  `SafStorage` are copied to the stream cache first.
- **Handhelds:** slow SD cards are the risk. The build measures the RG505 and the Brick on their slowest card, with 8
  streamed stereo voices; if any block runs late, the cap goes down for that device.

## Real time

- The audio thread only reads the ring and the resident regions. No file I/O, no allocation, no locks the worker can
  hold (`LocalWavSource`'s ring).
- Rings are sized at start (2 s per voice), never grown while playing.
- Missing data plays silence, never stalls the callback.

## Separate small step (weighed on its own)

Storing in-RAM samples as 16-bit instead of float halves sample RAM, at the cost of 24-bit precision. Not part of
this item; it needs its own decision and a listening test, and would change renders bit for bit.

## Owns / doesn't own

- Owns streaming, the stream cache, the cap and the INST POOL readout.
- `song-bundles.md`'s cache and this one are separate folders. `render-and-files.md` may clear `.cache/stream/`.

## Help

- SELECT help for INST POOL explains the `S` mark and the RAM readout.
- Manual: "Long samples" section (the 20 s rule, editing loads the whole sample, the stream cache).

## Tests

- Host check: render a song using a 60 s WAV streamed and loaded in full; identical output.
- Loops, reverse, slices and `OFF`set jumps render identically streamed and loaded.
- A starved ring plays silence and never blocks (a test reader that sleeps).
- Measured on the RG505 and a phone, recorded in `specs/bench/`.

## Out of scope

- Streaming SoundFonts; a per-instrument switch; 16-bit RAM storage (above).
