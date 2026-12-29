# TrackWerk DX

**TrackWerk DX** is an eight-track music tracker (phrases, chains, song) with a sampler and a synth studio, for Windows, Android, Linux desktop and Linux handhelds.

## Why TrackWerk DX

TrackWerk DX started as a fork of [TrackWerk](https://github.com/kidbee85-beep/TrackWerk) by **Kid Bunka**, which grew out of [PocketTracker](https://github.com/conanizer/pockettracker) by conanizer and contributors. We are grateful to both: almost everything here stands on their work.

Our own ideas have grown in directions that would take TrackWerk too far from what its author intended, so we continue them here, as a separate project where we can try things freely. We still follow TrackWerk's releases, take improvements from it where they fit, and keep its song files loading where we can.

TrackWerk DX isn't an official TrackWerk release, and it isn't supported by Kid Bunka: please report TrackWerk DX problems [here](https://github.com/sfn101/TrackWerk/issues).

![TrackWerk DX](docs/site/assets/screens/scene-39.png)

## What's inside

From TrackWerk:

- **A tracker built for buttons:** sixteen-step phrases, chains and an eight-track song, tables, grooves and 50+ phrase commands.
- **A sampler:** slicing, chopping, time-stretch, recording and resampling.
- **A synth studio:** 128 synth models with sixteen presets each, among them Mutable Instruments engines (Plaits, Braids, Rings, Elements), SID CHIP, FM SYSEX for DX7 banks, DCO POLY, ACID BOX, DUB SIREN and FROGGY, which sings the words you type.
- **Drumlab and Harmony:** rhythm suggestions from your own sounds, and chord progressions.
- **Effects and mastering:** reverbs, delay, EQ, compression, a performance mode, mix and stem export, MIDI in and out.
- **40 scenes** (looks) and 54 palettes.

Added in TrackWerk DX:

- **Wide mode (16:9)**, sharp scaling, and a full-screen visualizer with 14 styles.
- **A better slicer and sample editor**, and loading a sound straight into a Drumlab lane, plus manual Drumlab sequencing.
- **Safer files:** crash and save fixes, saving under a new name, repairing a damaged song on request, and refusing files from a newer version instead of breaking them.
- **Better sound:** a master limiter, sample interpolation, oversampled drive, fake-stereo samples loaded as mono, and the audio latency shown in Settings.
- **Windows:** recording, ASIO and Studio SOURCE (YouTube).
- **Help:** a help pass over every screen, easier-to-read help, First Beat (a guided first song) and bundled demo songs.

Songs, samples and settings live in the same `TrackWerk` folder TrackWerk uses, so your existing work carries over. Songs saved by TrackWerk DX may use features TrackWerk can't read.

**Guides and documentation are a work in progress.** Some texts in this repository still describe TrackWerk and haven't been updated for TrackWerk DX yet. Our own website and illustrated guide are planned.

## Download

The [latest build](https://github.com/sfn101/TrackWerk/releases/tag/latest-build) is made automatically from the newest code. **It is not hand-tested.** Versions that were tried by hand are the [releases](https://github.com/sfn101/TrackWerk/releases) tagged `v…`.

| Your device | Take the file ending in | How to install |
|---|---|---|
| Windows PC | `windows-x64.zip` | Unzip anywhere, run `TrackWerk.exe`. |
| Android | `android.apk` | Open the file on the device and allow the install. |
| Linux PC | `linux-x64.tar.gz` or `linux-amd64.deb` (Debian 13) | Unpack and run `./TrackWerk`, or install the `.deb`. |
| Linux ARM64 computer | `linux-arm64.deb` (Debian 13) | Install the `.deb`. |
| Handheld with PortMaster, RGB20S | `portmaster.zip` | Put the zip in PortMaster's `autoinstall` folder and open PortMaster. |
| TrimUI Brick | `brick.zip` | Unzip into the ports folder: `TrackWerk.sh` beside the `trackwerk` folder. |
| Anbernic H700 | `h700.zip` | The same as the Brick. |
| R36S | `r36s.zip` | The same as the Brick. |
| R36 Ultra | `r36ultra.zip` | Install the `.deb` inside it, then copy `TrackWerk.sh` into the ports folder. |
| Miyoo Mini (Onion) | `miyoo-mini.zip` | Unzip onto the root of the SD card. |
| Miyoo Mini Plus (Onion) | `miyoo-plus.zip` | Unzip onto the root of the SD card. |

`SHA256SUMS.txt` lets you check a download. Songs are `.twx` files; older `.ptp` songs don't open. The handheld files don't include the YouTube import helpers. Nothing here has been tried on every handheld: please [report](https://github.com/sfn101/TrackWerk/issues) what doesn't work.

PICO M1 and PICO D5 come without their ROMs. They are in EXTRA SYNTHS and appear by themselves once your own ROM files are loaded.

## Build on Windows

Use Visual Studio 2022 Build Tools (Desktop development with C++) and CMake. From `source/`:

```
cmake -S shell -B shell/build -G "Visual Studio 17 2022" -A x64 -DCMAKE_DISABLE_FIND_PACKAGE_SDL2=ON
cmake --build shell/build --config Release
```

Then run `shell/build/Release/pockettracker-sdl.exe`. Your songs and settings are in `Documents\TrackWerk`, and the session log is `Documents\TrackWerk\trackwerk-log.txt`. For Studio SOURCE's YouTube, run `powershell -File shell/windows/fetch-helpers.ps1` once before configuring. `powershell -ExecutionPolicy Bypass -File shell/build-windows.ps1` makes the portable ZIP.

- **Controls:** the arrows or WASD are the D-pad, K/Enter is A, J/Escape is B, U/I are L/R, Space is START and F10 quits. A gamepad works too.
- **Audio:** SETTINGS > AUDIO OUT offers SYSTEM (WASAPI shared mode) or any installed ASIO driver.

Other platforms: Android builds with Gradle from `source/` (`./gradlew :app:assembleDebug`), and the Linux handhelds are cross-built as described in [BUILD-TRACKWERK.txt](BUILD-TRACKWERK.txt). [CI](.github/workflows/build.yml) builds Android, Linux and Windows on every push.

## Licence

TrackWerk DX is free software under the **GPL-3.0-or-later** licence, like TrackWerk and PocketTracker before it. The full notices for every component are in [source/docs/licenses/THIRD-PARTY-NOTICES.md](source/docs/licenses/THIRD-PARTY-NOTICES.md), with more detail in [source/CREDITS.md](source/CREDITS.md).

## Thanks and open-source credits

- **[TrackWerk](https://github.com/kidbee85-beep/TrackWerk)** by Kid Bunka: the studio, the synths, the scenes, the sampler workflow and the handheld ports.
- **[PocketTracker](https://github.com/conanizer/pockettracker)** by conanizer and contributors: the tracker, the sample engine and the button workflow.
- **[Mutable Instruments](https://github.com/pichenettes/eurorack)** by Émilie Gillet (MIT): Plaits, Braids, Rings, Elements, Warps, Clouds and stmlib.
- **[skoomaDust](https://github.com/skoomabwoy/skoomaDust)** by @skoomabwoy (GPL-3.0), with APComp by Alain Paul (BSD-3-Clause): the lo-fi effect chain.
- **[Dragonfly Reverb](https://github.com/michaelwillis/dragonfly-reverb)** (GPL-3.0) and **[Freeverb3](https://www.nongnu.org/freeverb3/)** (GPL-2.0-or-later): the HALL, ROOM, PLATE and FOIL reverbs.
- **[DaisySP](https://github.com/electro-smith/DaisySP)** (MIT and LGPL-2.1): filters, reverb, delay, compressor, limiter, bitcrusher.
- **[Chimera Vocal Synth](https://github.com/jamesondh/chimera-vocal-synth)** by Jameson Hodge (MIT): FROGGY's spelling-to-sound rules and vowel data.
- **[TinySoundFont](https://github.com/schellingb/TinySoundFont)** (MIT): SoundFont playback.
- **[KissFFT](https://github.com/mborgerding/kissfft)** (BSD-3-Clause) and **[Soundpipe](https://github.com/PaulBatchelor/Soundpipe)** (MIT): FFT and the parametric EQ.
- **[dr_libs](https://github.com/mackron/dr_libs)**, **[stb](https://github.com/nothings/stb)** (stb_vorbis, stb_image, stb_truetype), **[libogg, libopus, opusfile](https://opus-codec.org/)**, **[FAAD2](https://github.com/knik0/faad2)** and **[minimp4](https://github.com/lieff/minimp4)**: MP3, FLAC, OGG, Opus and AAC decoding, images and font rendering.
- **[nlohmann/json](https://github.com/nlohmann/json)** (MIT): reading and writing songs and instruments.
- **[SDL2](https://www.libsdl.org/)** (zlib): window, audio and controls on every platform; the GPL-3.0 **SDL2 mmiyoo** fork on the Miyoo.
- **[Oboe](https://github.com/google/oboe)** and **AndroidX** (Apache-2.0): Android audio and app support.
- **[Steinberg ASIO SDK](https://www.steinberg.net/developers/)** (GPL-3.0 option): ASIO audio on Windows.
- **[NewPipe Extractor](https://github.com/TeamNewPipe/NewPipeExtractor)** (GPL-3.0-or-later): public audio search on supported platforms.
- **[libcurl](https://curl.se/)**, **[yt-dlp](https://github.com/yt-dlp/yt-dlp)**, **[QuickJS](https://bellard.org/quickjs/)** and **[FFmpeg](https://ffmpeg.org/)**: Studio SOURCE on Windows.
- **[Liberation fonts](https://github.com/liberationfonts/liberation-fonts)** and **[QuinqueFive](https://ggbot.itch.io/quinquefive-font)** by GGBotNet (SIL OFL 1.1): the touch layout's letters and the interface's pixel font.
- **[Versilian Community Sample Library](https://github.com/sgossner/VCSL)** (CC0) and **[Musopen](https://musopen.org/)** (public domain): the samples in the bundled demo songs.
- **Inspiration:** [Dirtywave M8](https://dirtywave.com/), [LittleGPTracker](https://github.com/Mdashdotdashn/LittleGPTracker) and [LSDJ](https://www.littlesounddj.com/).
