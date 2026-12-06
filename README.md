# TrackWerk DX

**TrackWerk DX is our own flavour of TrackWerk**: an eight-track music tracker (phrases, chains, song) for Windows, Android, Linux desktop and Linux handhelds.

It is a fork of [TrackWerk](https://github.com/kidbee85-beep/TrackWerk) by **Kid Bunka**, which is itself a fork of [PocketTracker](https://github.com/conanizer/pockettracker) by conanizer and contributors. TrackWerk DX now goes its own way. It keeps taking good things from upstream TrackWerk and stays compatible with its song files where it can, but its own features come first. It isn't an official TrackWerk release, and it isn't supported by Kid Bunka: please report TrackWerk DX problems [here](https://github.com/sfn101/TrackWerk/issues), not upstream.

![TrackWerk / Hardware - Bunka Signal](docs/site/assets/screens/scene-39.png)

## What's different in TrackWerk DX

- **Wide mode (16:9)**, sharp scaling and a full-screen visualizer with more styles.
- **A slicer and sample editor** with more tools, and loading a sound straight into a Drumlab lane.
- **Safer files:** crash and save fixes from our audit, saving under a new name, repairing a damaged song on request, and refusing files from a newer version instead of breaking them.
- **Better sound:** a master limiter, sample interpolation and oversampled drive.
- **Windows:** recording, ASIO, and Studio SOURCE (YouTube, with the helper tools).
- **Help:** a help pass over every screen, easier-to-read help, the First Beat guide for a first song, and bundled demo songs.

Songs, samples and settings live in the same `TrackWerk` folder as TrackWerk's, so moving over keeps your work. Songs saved by TrackWerk DX may use features upstream TrackWerk can't read.

## Build on Windows

Use Visual Studio 2022 Build Tools (Desktop development with C++) and CMake. From `source/`:

```
cmake -S shell -B shell/build -G "Visual Studio 17 2022" -A x64 -DCMAKE_DISABLE_FIND_PACKAGE_SDL2=ON
cmake --build shell/build --config Release
```

Then run `shell/build/Release/pockettracker-sdl.exe`. Your songs and settings are in `Documents\TrackWerk`, and the session log is `Documents\TrackWerk\trackwerk-log.txt`. For Studio SOURCE's YouTube, run `powershell -File shell/windows/fetch-helpers.ps1` once before configuring. `powershell -ExecutionPolicy Bypass -File shell/build-windows.ps1` makes the portable ZIP.

- **Controls:** the arrows or WASD are the D-pad, K/Enter is A, J/Escape is B, U/I are L/R, Space is START and F10 quits. A gamepad works too.
- **Audio:** SETTINGS > AUDIO OUT offers SYSTEM (WASAPI shared mode) or any installed ASIO driver.

Other platforms: Android builds with Gradle from `source/` (`./gradlew :app:assembleDebug`), and the Linux handhelds are cross-built as described in [BUILD-TRACKWERK.txt](BUILD-TRACKWERK.txt). Every push is built for Android and Linux by [CI](.github/workflows/build.yml).

## Credits and licence

TrackWerk DX is free software under the **GPL-3.0-or-later** licence, like TrackWerk and PocketTracker before it.

- **TrackWerk** by Kid Bunka is the base of almost everything here: the studio, the synths, the scenes, the sampler workflow and the handheld ports. See its [website](https://kidbee85-beep.github.io/TrackWerk/), its [guide](https://kidbee85-beep.github.io/TrackWerk/guide.html) and its [credits](https://kidbee85-beep.github.io/TrackWerk/credits.html).
- **PocketTracker** by conanizer and contributors is TrackWerk's foundation: the tracker, the sample engine and the button workflow.
- Selected DSP uses open Mutable Instruments code by Emilie Gillet and contributors. Every other component and its licence is listed in [source/CREDITS.md](source/CREDITS.md) and [source/docs/licenses](source/docs/licenses/).
