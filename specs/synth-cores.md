# Synth voices on spare cores

ROADMAP "Synth voices on spare cores" (agreed 2026-11-18). Built for the Synth Lab on 2026-12-06. The code is the
app's own engine (`engine-mix.cpp`), switched on only by the Lab; moving it into the app is a setting and a call.

## Goal

The engine renders up to 9 sampler voices one after another on the audio thread. With this change, synth voices
can render on helper threads on other cores in the same block. One core then carries less, and more voices fit
before crackles. The sound stays **bit for bit the same** with any number of helpers.

## Decisions (with the user, 2026-12-06)

1. **No vendor change.** The Mutable code shares one noise generator (`stmlib::Random`, a single static state).
   Changing it to one per voice would have altered the noise from today's. Instead, every voice that may draw on
   it renders on **one lane, in voice order, on the audio thread**, so the generator gives the same numbers in the
   same order as before. Everything else can go to a helper.
2. **Bit-identical, not "close".** Each voice renders into private buffers that start at -0.0 (x + -0.0 == x for every
   x, signed zeros included). The audio thread then adds them to the block in voice order. Every voice adds once per
   frame to each buffer, so the sums are exactly those of the plain loop. Peaks are a running maximum, so their
   order doesn't matter.
3. **Kept on the audio thread:** sampler voices (cheap), voices whose table has anything in it (tables share
   `chainRngState` and the TIC00 cursors, consumed in voice order), and the noise lane. The voices that run apart
   are synth voices with no table or a blank one with no TIC00 column. Every note runs its instrument's table,
   which is mostly blank.
4. **Who draws on the generator** (`studio::draws_shared_random`, `synth.cpp`, from reading the vendor code):
   - **Shared, on the noise lane:** Elements and Rings; the Plaits engines DX, CHIPTUNE, SPEECH, SWARM, NOISE,
     PARTICLES, STRING, MODAL and the drums; the Braids digital shapes; any Braids shape with DRIFT on (its jitter
     source); and FM SYSEX (Plaits' FM LFO).
   - **Free:** our own models, the other Plaits engines, and the Braids analog shapes with DRIFT off.
   - **Future models** count as shared until checked.
   - **Proof:** `synthlab --cores` renders every model counted free, still and with macros moving, and fails if
     `stmlib::Random`'s state moves.
5. **The audio thread stays in charge.** `pt::HelperPool` (`native/helper_pool.*`) publishes a block's units in one
   atomic word: generation, count and next unit. The audio thread first renders its own list (the noise lane and
   the voices kept on it), then takes free units like any helper. It waits only for units a helper has already
   started. On the audio thread: no allocation, no lock, no print. One semaphore post wakes the helpers, which sleep
   between blocks.
6. **The noise lane stays on the audio thread** rather than going to the first free helper. Handing the big
   Elements and Rings voices to a different core each block lost their cache and made a Mutable-only song 13%
   slower with 8 helpers. On one core it is 7% faster.

## Lab

- **Settings → Performance → "Synth cores":** Auto (default), Off, or 1, 2 or 3 helpers. It is never more than the
  emulated device's spare cores: the Device table gained a core count (Miyoo Mini 2, RG505 PERFORMANCE 2 big cores,
  Brick 4…), so the CPU estimate stays honest. Auto gives up to 3 helpers; more cost more hand-offs than they save
  with 8 tracks.
- **The CPU readout's tooltip** says how many helpers run.
- **`synthlab --cores <log>`:**
  - The generator proof (decision 4).
  - Four 8-track songs (mixed, own synths only, Mutable only, free Plaits/Braids), each rendered offline with 0, 1,
    2 and 8 helpers. Every render must equal the first byte for byte; the log gives each render's best wall time of
    three runs.
  - `--cores-render <helpers> <wav>` renders the mixed song once.

## Results (PC, 12 cores, offline wall time, 2026-12-06)

| Song (8 tracks) | 1 helper | 2 helpers | 8 helpers |
|---|---|---|---|
| Mixed: 5 own synths, Elements, Rings, Plaits VCF | ×1.59 | ×1.82 | ×1.64 |
| Own synths only | ×1.53 | ×1.78 | ×1.83 |
| Free Plaits/Braids models | ×1.55 | ×1.73 | ×2.05 |
| Mutable only (mostly noise lane) | ×1.09 | ×1.07 | ×1.07 |

All renders are bit-identical to no helpers, and the engine with helpers off renders bit-identically to the build
before this change. Wall time includes the master effects and the WAV writing, which stay on one thread. The live
gain on a device's audio thread is measured on the devices later.

## Moving it into the app (next step, not built)

- A setting, the same as the Lab's (Auto / Off / 1-3), calling `AudioEngine::setSynthHelpers` from the UI thread.
- Helper thread priority:
  - **Windows:** HIGHEST today.
  - **Linux:** SCHED_FIFO 1 where allowed.
  - **Android:** decided with the Oboe performance hint (ROADMAP Optimisation 6).
- **Offline export** already uses the helpers when they are on.
- Measured on the RG505 and a phone before it defaults to on.

## Out of scope

- Splitting one Mutable engine's work across cores (needs vendor changes).
- Tables with commands on helpers: a later step could allow tables with only voice-local commands.
- SoundFont voices (TinySoundFont, one shared instance).

## Help

Lab only for now: the "Synth cores" tooltip describes it. The app's help and manual entry come with the app setting.
