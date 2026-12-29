# Third-party notices

PocketTracker is distributed under **GPL-3.0-or-later** (see `LICENSE` at the repo root).
It statically links the components below, so **their notices travel with the binary**, not merely
with the source tree that built it. A user who receives only the artifact must still receive these.

This file is the single source of truth for the notices and is shipped verbatim in:

- the **PortMaster zip** → `pockettracker/licenses/THIRD-PARTY-NOTICES.md` (`shell/build-portmaster.sh`)
- the **Windows zip** → `licenses/THIRD-PARTY-NOTICES.md` (`shell/build-windows.ps1`)
- the **Linux tarball** → `licenses/THIRD-PARTY-NOTICES.md` (`shell/build-linux.sh`)
- the **Miyoo Mini zip** → `Roms/PORTS/Games/PocketTracker/licenses/THIRD-PARTY-NOTICES.md` (`shell/build-miyoo.sh`)
- the **APK** → `assets/licenses/THIRD-PARTY-NOTICES.md` (`app/build.gradle.kts`, `stageLicenseAssets`)
- the **repo** → `licenses/THIRD-PARTY-NOTICES.md`

⚠️ **Scope: what a recipient of a BINARY must receive** — which is a wider set than "what is
statically linked into the engine", and the difference is where the gaps kept being found. Most of
this file is the engine, i.e. what ships in *both* the APK and the Linux port. Three entries are not:

| Not engine-compiled | Why it is here anyway | Where it ships |
|---|---|---|
| Liberation Sans (font asset) | The OFL requires its licence to accompany the font | wherever `assets/fonts/` travel |
| Oboe, the AndroidX libraries | Apache-2.0 §4(a) requires supplying a *copy of the License* | the APK only |
| Steinberg ASIO SDK | Compiled into the Windows shell only (SETTINGS > AUDIO OUT) | the Windows zip only |

**Naming a licence is not supplying one.** `CREDITS.md` attributes everything the project builds on
and is the right place for "what is this and who wrote it", but a licence whose terms demand that the
text accompany the binary cannot be discharged by a citation — so the text lives here, in the file
that ships in every artifact. `CREDITS.md` ships beside it for the attribution half.

⚠️ **When you vendor a new library, add it here in the same commit.** The build asserts this file is
present in the artifact, but no automated check can know a component was *added* — that part is a
habit, not a guard.

---

## Steinberg ASIO SDK — GPL-3.0 (its GPLv3 option) and BSD-3-Clause

Used for: the ASIO audio output on Windows (`native/vendor/asio/`). `common/asio.cpp` and the
`common/` headers are used under the SDK's **GPLv3** licence option (`native/vendor/asio/LICENSE.txt`);
PocketTracker's own licence is GPL-3.0-or-later, so the combined Windows binary is distributed under
GPL-3.0. `host/asiodrivers.*` and `host/pc/asiolist.*` carry the BSD-3-Clause notice below.

ASIO is a trademark and software of Steinberg Media Technologies GmbH.

```
(c) 2025, Steinberg Media Technologies GmbH, All Rights Reserved

Redistribution and use in source and binary forms, with or without modification,
are permitted provided that the following conditions are met:

  * Redistributions of source code must retain the above copyright notice,
    this list of conditions and the following disclaimer.
  * Redistributions in binary form must reproduce the above copyright notice,
    this list of conditions and the following disclaimer in the documentation
    and/or other materials provided with the distribution.
  * Neither the name of the Steinberg Media Technologies nor the names of its
    contributors may be used to endorse or promote products derived from this
    software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT,
INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF
LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED
OF THE POSSIBILITY OF SUCH DAMAGE.
```

## KissFFT — BSD-3-Clause

Used for: FFT behind the spectrum analyzer, the transient detector and the Studio synths (`native/kissfft/`,
built once as the `pt-kissfft` library).

> ⚠️ **The vendored copy of KissFFT arrived with its notice stripped** — no copyright line existed in
> any of the five files. BSD-3-Clause requires the notice be retained in **source** redistributions
> and reproduced in **binary** ones, so both the header banner (restored in `native/kissfft/*`) and
> this section are obligations, not courtesies. Copyright line and SPDX identifier taken from
> upstream `COPYING` (github.com/mborgerding/kissfft).

```
Copyright (c) 2003-2010 Mark Borgerding. All rights reserved.

SPDX-License-Identifier: BSD-3-Clause

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its contributors
   may be used to endorse or promote products derived from this software
   without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

---

## DaisySP — MIT **and** LGPL-2.1 (mixed; see the split below)

Used for: SVF filter, the Moog ladder filter (FILTER LD), overdrive, decimator/bitcrush, limiter,
compressor, crossfade, balance, ReverbSc (`native/effects/primitives/daisysp/`).

⚠️ **DaisySP is not uniformly MIT, and the files PocketTracker compiles land on both sides.**
Four of the nine are LGPL-2.1 because they descend from Csound and Faust/GRAME rather than from
Electrosmith's own code. Verified by reading the banner of each compiled file:

| File | Licence | Copyright |
|---|---|---|
| `svf` | MIT | (c) 2020 Electrosmith, Corp |
| `overdrive` | MIT | (c) 2020 Electrosmith, Corp, Emilie Gillet |
| `decimator` | MIT | (c) 2020 Electrosmith, Corp |
| `limiter` | MIT | (c) 2020 Electrosmith, Corp, Emilie Gillet |
| `crossfade` | MIT | (c) 2020 Electrosmith, Corp, Paul Batchelor |
| **`compressor`** | **LGPL-2.1** | (c) 2023 Electrosmith, Corp, GRAME, Centre National de Creation Musicale |
| **`balance`** | **LGPL-2.1** | (c) 2023 Electrosmith, Corp, Barry Vercoe, john ffitch, Gabriel Maldonado |
| **`reverbsc`** | **LGPL-2.1** | (c) 2023 Electrosmith, Corp, Sean Costello, Istvan Varga, Paul Batchelor |
| **`moogladder`** | **LGPL-2.1** | (c) 2023 Electrosmith, Corp, Victor Lazzarini, John ffitch (fast tanh), Bob Moog. From DaisySP-LGPL, changed by PocketTracker (the file says how) |

**On the LGPL-2.1 four:** PocketTracker as a whole is GPL-3.0-or-later. LGPL-2.1 **§3** expressly
permits applying "the ordinary GNU General Public License" version 2 "or any later version" to a
given copy of the library, so these four are distributed here under **GPL-3.0-or-later**, and the
`LICENSE` text shipped beside this file is their governing text. There is no compatibility problem,
but the attribution above is required.

The conversion is recorded in `DaisySP-GPL-CONVERSION.txt`. The governing source-header notices of the converted copies now name GPL-3.0-or-later consistently. The retained, unused `bitcrush` header is converted in the same way; this does not add it to the compiled engine.

The five MIT files are covered by the MIT text below.

```
MIT License

Copyright (c) Electrosmith, Corp and the contributors named per-file above

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

## sst-filters — GPL-3.0-or-later, and Odin 2 — GPL-3.0

Used for: the K35 filter type (`native/effects/primitives/k35-filter.h`), sst-filters' `K35Filter`, which
it adapted from Odin 2's `Korg35Filter`; taken from PocketTracker (conanizer/pockettracker). sst-filters:
copyright 2019-2025 the Surge Synth Team (https://github.com/surge-synthesizer/sst-filters). Odin 2:
copyright TheWaveWarden (https://github.com/TheWaveWarden/odin2). Both GPL-3.0, the licence of this app;
its text is `LICENSE`.

---

## TinySoundFont (tsf) — MIT

Used for: SF2 / SoundFont2 synthesis, with a per-channel rendering fork (`native/vendor/tsf/`).
Notice as carried in `tsf.h`.

```
Copyright (C) 2017-2025 Bernhard Schelling
Based on SFZero, Copyright (C) 2012 Steve Folta (https://github.com/stevefolta/SFZero)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

## Dear ImGui — MIT (**Synth Lab only**: the fork's `synthlab.exe` dev tool, never in a release)

Used for: the Synth Lab's window (`source/synthlab/`, `specs/synth-lab.md`). Fetched at configure time when `PT_SYNTH_LAB` is on; not in the app, the zip or the APK.

```
The MIT License (MIT)

Copyright (c) 2014-2024 Omar Cornut

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

---

## PicoVintageSynthCollection, MD voice — GPL-3.0-or-later

Used for: the MD MINI folder synth (`source/native/studio/synths/md/`), the Minimoog Model D voice from
[Michi71/PicoVintageSynthCollection](https://github.com/Michi71/PicoVintageSynthCollection), commit in
`upstream/COMMIT`. Copyright 2026 Michi71. Same licence as TrackWerk (GPL-3.0-or-later); `upstream/LICENSE`
is the governing text. Its ladder filter is Aaron Krajeski's variant of the Huovilainen model from
BelaMiniMoogEmulation, stated by its author to be under no copyright. Only the voice is built: the
collection's chorus, delay and reverb are left out.

---

## vhla-synth, D-550 reverb model — GPL-3.0-or-later

Used for: PICO D5's reverb for memory cards' own types 17-32 (`source/native/studio/synths/pico_d5/chip_reverb.h`), a port of the
behavioural model of the D-50's reverb chip in `model/emu/reverb.h` of
[sittner/vhla-synth](https://github.com/sittner/vhla-synth), commit `f0ef817e1094`, and reading reverb type programs from the
user's own files (`rom.cpp` beside it), following `docs/mb87126.md` and `model/tools/reverbprog.py`; the memory card's layout
follows `docs/firmware.md` and `model/tools/mkcard.py`, commit `efdb5515e3f5`. Copyright (C) 2026 Sascha Ittner. Same licence as
TrackWerk (GPL-3.0-or-later). No data is taken. Everything else in PICO D5 plays its creator's own effects.

---

## Soundpipe (pareq) — MIT

Used for: the parametric-EQ biquad (`native/effects/soundpipe/pareq.c`), a stub extracted from
Soundpipe by Paul Batchelor (https://github.com/PaulBatchelor/Soundpipe). MIT text as above,
copyright Paul Batchelor.

---

## Mutable Instruments (Plaits, Braids, Rings, Elements, Warps, Clouds) and stmlib — MIT

Used for: the Studio synth models and rack effects (`native/studio/`, compiled from
`native/vendor/mutable/`), DSP by Emilie Gillet (https://github.com/pichenettes/eurorack and
https://github.com/pichenettes/stmlib). Vendor revisions are recorded in
`native/vendor/mutable/PROVENANCE.json` (eurorack f4cfa76, stmlib e3bd7c9); local changes in
`native/vendor/mutable/PT-LOCAL-PATCHES.md`.

The 71 compiled upstream files carry this notice (Copyright 2012–2021 Emilie Gillet, per file):

    Permission is hereby granted, free of charge, to any person obtaining a copy
    of this software and associated documentation files (the "Software"), to deal
    in the Software without restriction, including without limitation the rights
    to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
    copies of the Software, and to permit persons to whom the Software is
    furnished to do so, subject to the following conditions:

    The above copyright notice and this permission notice shall be included in
    all copies or substantial portions of the Software.

    THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
    IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
    FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
    AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
    LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
    OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
    THE SOFTWARE.

The collected per-file notices ship as `Mutable-Instruments-MIT.txt`, the stmlib overview as
`Mutable-stmlib-LICENSE` and the scope note as `Mutable-Instruments-PROVENANCE.txt`, beside this
file in every artifact. The DaisySP licence conversion above ships as `DaisySP-GPL-CONVERSION.txt`.
Per the upstream request, the name "Mutable Instruments" identifies the origin of the DSP only;
TrackWerk is not a Mutable Instruments product.

---

## Music Synthesizer for Android (msfa) — Apache-2.0

Used for: the DX7 Studio model's core: operators, envelopes, algorithms, keyboard scaling, pitch
envelope and LFO (`native/vendor/msfa/`, compiled into `pt-mutable` with the synth folder
`native/studio/synths/dx7/`, so in **every** artifact). msfa is Google's DX7 engine
(https://github.com/google/music-synthesizer-for-android, `f67d41d`), the engine Dexed grew from. Taken
from PocketTracker (conanizer/pockettracker, commit `7c34f266`), which changed it.

```
Copyright 2012 Google Inc.

Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

     http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.
```

The files are changed; each change is marked in the file and listed in `native/vendor/msfa/CHANGES.md`
(§4(b)). msfa ships no `NOTICE` file. The full Apache License 2.0 text is reproduced below, under
Oboe and AndroidX: it travels in every artifact with this file, and covers msfa too.

The DX7 voice around msfa (`native/studio/synths/dx7/fm.cpp`, `fm.h`, `fm_patch.h`, `dx7_patch.h`) is
PocketTracker's (commit `7c34f266`), GPL-3.0, the same licence as TrackWerk.

---

## ymfm — BSD-3-Clause

Used for: in the DX7 model's voice (`native/studio/synths/dx7/fm.cpp`) and its msfa copy
(`compute_noise` in `native/vendor/msfa/fm_op_kernel.cc`), the chips' envelope generator and the OPM
noise follow ymfm (https://github.com/aaronsgiles/ymfm), as PocketTracker wrote them. TrackWerk's DX7
model plays DX7 voices only, but the code is compiled in. The ymfm chip cores themselves
(`native/vendor/ymfm/`) play the YM2612, YM2151, OPL3 and OPLL folder synths (`native/studio/synths/`); OPLL's
built-in instruments are copied from ymfm's tables.

```
BSD 3-Clause License

Copyright (c) 2021, Aaron Giles
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

---

## DX7 factory banks

Used for: the DX7 model's built-in banks, `native/studio/dx7_factory.cpp`: the DX7's original factory
banks ROM1A–ROM4B (Yamaha, 1983), 256 voices, as PocketTracker carries them (commit `7c34f266`, from
Dave Benson's DX7 page, `sysex.tar`), the voice data unchanged. These voices have been freely shared for
decades; no licence is stated for them, and none is claimed here.

---

## University of Iowa Musical Instrument Samples (classical guitar) — free use, no restrictions

Used for: S KARPLUS NYLON's excitation tables and string calibration, `native/studio/nylon_tables.h`:
derived data (loop-filter fits and 64 ms inverse-filtered pluck/body responses) from eight notes of the
University of Iowa Electronic Music Studios' MIS guitar recordings (E2, A3, E4, B4 at mf and ff,
https://theremin.music.uiowa.edu/MISguitar.html). The site states the samples "may be downloaded and used
for any projects, without restrictions" (https://theremin.music.uiowa.edu/MIS.html). No recording is
shipped as audio.

---

## skoomaDust — GPL-3.0-or-later (includes APComp, BSD-3-Clause)

Used for: the lo-fi DUST effect chain (`native/effects/modules/dust-chain.{h,cpp}`), contributed by
[@skoomabwoy](https://github.com/skoomabwoy/skoomaDust). Same licence as PocketTracker itself
(GPL-3.0-or-later) — `LICENSE` is the governing text.

It embeds the **APComp** FET compressor by **Alain Paul / AP Mastering**, under **BSD-3-Clause**;
the copyright is preserved in `dust-chain.cpp`. BSD-3-Clause text as in the KissFFT section above,
substituting that copyright holder.

---

## reSID — GPL-2.0-or-later

Used for: three 6581 traits of SID CHIP (`native/studio/sid_chip.h`), ported from reSID by
**Dag Lem** (Copyright (C) 1998-2010 Dag Lem, <https://github.com/libsidplayfp/resid>): the waveform DAC
model (`build_dac_table`, an R-2R ladder at 2R/R = 2.20 without termination), the waveform zero level
(0x380), and the measured 6581 filter cutoff points (`f0_points_6581`). No reSID source file is
included. reSID is GPL-2.0-or-later, which allows its use under GPL-3.0-or-later, TrackWerk's licence;
`LICENSE` is the governing text.

The combined waveforms (Saw+Tri, Pulse+Saw, Pulse+Tri) follow reSIDfp's pull-down model of the chip's
output bits (`calculatePulldown` and the `configAverage` parameters for the 6581 R3 and 8580 R5, fitted to
samplings of real chips), from libsidplayfp 2.16's `WaveformCalculator.cpp`, Copyright 2011-2023 Leandro
Nini, Copyright 2007-2010 Antti Lankila (<https://github.com/libsidplayfp/libsidplayfp>), GPL-2.0-or-later,
used under GPL-3.0-or-later as above. No libsidplayfp source file is included.

---

## Dragonfly Reverb — GPL-3.0-or-later, and Freeverb3 — GPL-2.0-or-later

Used for: the HALL, ROOM, PLATE and FOIL reverb algorithms (`native/effects/primitives/dragonfly/`).
The algorithms are adapted from the **Dragonfly Reverb** plugins, copyright © 2018-2019 Michael Willis
and Rob van den Berg (https://github.com/michaelwillis/dragonfly-reverb), under **GPL-3.0-or-later**;
the governing text is `native/effects/primitives/dragonfly/LICENSE-dragonfly`, the same text as
PocketTracker's own `LICENSE`.

They run on a subset of **Freeverb3**, copyright © 2006-2018 Teru Kamogashira, based on Freeverb,
copyright © 2000 Jezar at Dreampoint, under **GPL-2.0-or-later**, used here under GPL-3.0. The files
are in `native/effects/primitives/dragonfly/freeverb/`, each with its copyright notice, and
`freeverb/AUTHORS` lists the authors of the algorithms it draws on. PocketTracker modifies some of
them; each modified file says so in its header.

---

## dr_libs — dr_mp3 / dr_flac — public domain **or** MIT-0 (dual, at your option)

Used for: native MP3 and FLAC decoding (`native/vendor/dr_mp3/`, `native/vendor/dr_flac/`).
By David Reid (mackron). Both files carry the full dual-licence statement at the end of the header;
PocketTracker exercises no option and redistributes them unchanged.

---

## stb_vorbis — public domain **or** MIT (dual, at your option)

Used for: native OGG Vorbis decoding (`native/vendor/stb_vorbis/stb_vorbis.c`).
Copyright (c) 2017 Sean Barrett. The full dual-licence statement is at the end of that file.

---

## FAAD2 (libfaad) — GPL-2.0-or-later

Used for: native AAC decoding of ISO-BMFF container samples — `.m4a` / `.mp4` / `.m4b` / `.mov` /
`.3gp` (`native/vendor/faad2/`, upstream https://github.com/knik0/faad2, version 2.11.2; see
`native/vendor/faad2/PT-VENDORING.md`). Copyright © the FAAD2 authors (see
`native/vendor/faad2/AUTHORS` upstream); the governing text is `native/vendor/faad2/COPYING`.

**GPL-2.0-or-later**, and that is a deliberate choice, not an accident: it is **why FAAD2 was picked
over fdk-aac**, whose licence the FSF considers GPL-incompatible. GPL-2.0-**or-later** may be used
under GPL-3.0, so it is compatible with PocketTracker's own GPL-3.0 licence (`LICENSE`). FAAD2 is
**statically linked into the `pockettracker` engine library**, so it ships in **every** artifact — the
APK, the PortMaster zip and the Windows zip alike. As with all of
PocketTracker, complete corresponding source is available under the project's GPL-3.0 terms.
`COPYING` additionally states that non-GPL use requires a separate commercial licence from the
authors; PocketTracker's use is GPL, so that clause does not apply here.

---

## minimp4 — CC0-1.0 / public domain

Used for: demuxing the ISO-BMFF container (the box parsing that feeds FAAD2 above) —
`native/vendor/minimp4/minimp4.h`, a single-header library by lieff (upstream
https://github.com/lieff/minimp4; see `native/vendor/minimp4/PT-VENDORING.md`). Dedicated to the
public domain under CC0-1.0; the full dedication is in the header comment. Only the demuxer is used
(the muxer half is dropped by the linker). Statically linked into the `pockettracker` engine library,
so it ships in every artifact; CC0 carries no reproduce-in-binary obligation, but the notice is
recorded here regardless — the same rule every vendored component follows.

---

## stb_image — public domain **or** MIT (dual, at your option)

Used for: decoding the touch-skin, CRT-overlay and theme PNGs (`native/vendor/stb_image/stb_image.h`,
v2.30). Copyright (c) 2017 Sean Barrett. The full dual-licence statement is at the end of that file.
Its zlib decoder also unpacks song zips (`native/common/zip_file.cpp`, part of the UI library).

⚠️ **Shell-side, not in the engine** — the same footnote the SDL2 section carries. `stb_image` is
compiled into the SDL *shell* (`shell/skin/image.cpp`), so it ships in **every** artifact — the
**PortMaster** and **Windows** packages, and the APK's SDL-app `.so`. It is **not** linked into the
`pockettracker` engine library, but every artifact runs the shell, so that distinction does not
change what is distributed. It is under
`native/vendor/` only because that is where the licence guard looks; see
`native/vendor/stb_image/PT-VENDORING.md`. The dual grant carries no reproduce-in-binary obligation
(the public-domain arm has no conditions at all), but the notice is recorded here regardless — the
same rule every vendored component follows.

---

## stb_truetype — public domain **or** MIT (dual, at your option)

Used for: rasterizing the PORTRAIT2 device skin's button-label glyphs from Liberation Sans
(`native/vendor/stb_truetype/stb_truetype.h`, v1.26). Copyright (c) 2017 Sean Barrett. The full
dual-licence statement is at the end of that file.

⚠️ **Shell-side, not in the engine** — the same footnote stb_image carries. `stb_truetype` is
compiled into the SDL *shell* (`shell/skin/font_raster.cpp`), so it ships in **every** artifact — the
**PortMaster** and **Windows** packages, and the APK's SDL-app `.so`. It is **not** linked into the
`pockettracker` engine library, but every artifact runs the shell, so that distinction does not
change what is distributed. It is under
`native/vendor/` only because that is where the licence guard looks; see
`native/vendor/stb_truetype/PT-VENDORING.md`. The dual grant carries no reproduce-in-binary
obligation (the public-domain arm has no conditions at all), but the notice is recorded here
regardless — the same rule every vendored component follows.

---

## nlohmann/json — MIT

Used for: parsing `.twx` / `.pti` project and instrument JSON (`native/vendor/nlohmann/json.hpp`,
v3.11.3). Copyright (c) 2013-2022 Niels Lohmann. `SPDX-License-Identifier: MIT` is carried
throughout the header; MIT text as above.

---

## libogg — BSD-3-Clause

Used for: Ogg container parsing under Opus/Vorbis (`native/vendor/ogg/`).
Copyright (c) 2002, Xiph.org Foundation. **Full text ships separately** as
`licenses/libogg-COPYING` (copied verbatim from `native/vendor/ogg/COPYING`).

---

## libopus — BSD-3-Clause

Used for: native Opus decoding (`native/vendor/opus/`). Copyright (c) 2001-2011 Xiph.Org,
Skype Limited, Octasic, Jean-Marc Valin, Timothy B. Terriberry, CSIRO, Gregory Maxwell,
Mark Borgerding, Erik de Castro Lopo. **Full text ships separately** as `licenses/libopus-COPYING`
(copied verbatim from `native/vendor/opus/COPYING`), alongside `libopus-LICENSE_PLEASE_READ.txt`,
which is upstream's patent/licensing note and is **not optional reading** despite the name.

---

## opusfile — BSD-3-Clause

Used for: Opus stream/file decoding on top of libopus (`native/vendor/opusfile/`).

> ⚠️ **The vendored copy of opusfile does not include its `COPYING`** — every source file says the
> work is "GOVERNED BY A BSD-STYLE SOURCE LICENSE INCLUDED WITH THIS SOURCE", and that file was not
> carried across when the library was vendored. The notice below reproduces upstream's
> (github.com/xiph/opusfile) so the pointer in those headers resolves to something.

```
Copyright (c) 1994-2013 Xiph.Org Foundation and contributors

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

- Redistributions of source code must retain the above copyright notice, this
  list of conditions and the following disclaimer.

- Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.

- Neither the name of the Xiph.Org Foundation nor the names of its contributors
  may be used to endorse or promote products derived from this software without
  specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS ``AS IS''
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE FOUNDATION OR CONTRIBUTORS BE LIABLE FOR ANY
DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

---

## SDL2 — zlib licence (**shipped on Windows and in the APK**, linked-not-shipped on the handhelds)

⚠️ **The answer differs per artifact**, so "does PocketTracker ship an SDL2 binary?" has no single
answer — and the question that binds is always about the thing a user actually receives, not about
the source tree.

| artifact | how SDL2 is linked | ships an SDL2 binary? |
|---|---|---|
| **PortMaster zip** (`shell/build-portmaster.sh`) | dynamically, against the **device's own** `libSDL2-2.0.so.0` — the copy its CFW patched for that hardware's display and audio | **no** (the build asserts `libs.aarch64` is absent) |
| **Windows zip** (`shell/build-windows.ps1`) | **statically, into `PocketTracker.exe`** — a Windows box has no system SDL2, so `shell/CMakeLists.txt` falls through to FetchContent | **yes — inside the exe** |
| **APK** | **dynamically, against a `libSDL2.so` built from the vendored source** (`native/vendor/SDL2/`) and packaged in the APK — F-Droid builds offline from source and rejects prebuilts, so Android is the one target that carries SDL in-tree | **yes — `lib/<abi>/libSDL2.so`, one per ABI** |
| **Miyoo/OnionOS zip** (`shell/build-miyoo.sh`) | dynamically, against a **prebuilt `mmiyoo` fork we bundle** — this device has no system SDL2 at all, so the PortMaster row's rule inverts and the build asserts `libs/` is **present** | **yes — `libs/libSDL2-2.0.so.0`**, and see the fork's own section below |

So the Windows package carries the notice below, and `build-windows.ps1` copies it out of the SDL
source tree that was actually compiled (`_deps/sdl2-src/LICENSE.txt`) rather than from a stale copy
in this repo — the licence that ships is then the licence of the code that shipped, by construction.

⚠️ **On the APK's obligation specifically:** zlib's three conditions bind *source* distributions
(clause 3 is "may not be removed or altered from any **source** distribution"); unlike the
BSD-3-Clause components in this file, it imposes no reproduce-in-binary-form requirement. So
shipping `libSDL2.so` in the APK adds no obligation beyond the notice recorded here. The APK carries
this file, `LICENSE`, `CREDITS.md` and the OFL texts as `assets/licenses/`; no in-app screen displays
them. Stated rather than assumed, because "we now ship one more library" is the kind of change that
looks like it must have made a compliance problem worse.

⚠️ **The vendor-directory guard covers SDL2 on one side only.** `build-portmaster.sh` derives its
component list from `native/vendor/*/` precisely so that vendoring a library and forgetting its
notice fails the build, and `native/vendor/SDL2/` is in the tree, so the derived guard covers it —
including, over-inclusively, in the PortMaster zip, which links SDL rather than shipping it (see the
note at that loop). **The Windows build is the exception**: it takes its SDL from FetchContent, not
from `native/vendor/`, so the derived guard is structurally blind there and `build-windows.ps1`
checks for the SDL notice **by name**.

Used for: window, renderer, audio output, gamepad and keyboard input — the whole of `shell/`, on
every platform including Android. **Two versions, deliberately** — different linkage models get
different version policies:

| | version | why |
|---|---|---|
| Android (vendored, `native/vendor/SDL2/`) | **2.30.9** (`release-2.30.9`, commit `c98c4fbf`) | the APK bundles its own, so it should carry a current 2.x |
| Windows (FetchContent pin, `shell/CMakeLists.txt`) | **2.30.9** | built from source into the exe |
| PortMaster (`SDL2_TAG`, the *link floor*) | **2.0.18** | ports are expected to link the CFW's own libSDL2; this is the compatibility floor they are built against, not a copy we ship |
| Miyoo/OnionOS (`SDL2_TAG`, the *shipped binary*) | **2.0.20**, the `mmiyoo` fork — see below | not a floor but the exact build that ships, so it is pinned to one tag |

```
Copyright (C) 1997-2024 Sam Lantinga <slouken@libsdl.org>

This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
```

---

## SDL2 `mmiyoo` fork — GPL-3.0 (**Miyoo/OnionOS package only**)

`XK9274/sdl2_miyoo`, the SDL 2.0.20 fork carrying video (`MI GFX`), audio (`MI AO`), joystick and
haptic drivers for the SigmaStar SSD202D. Shipped as `libs/libSDL2-2.0.so.0` in the OnionOS package
and **nowhere else** — that device has no system SDL2, so unlike every other handheld artifact this
one carries the binary.

The fork's tree holds two licence files and both ship, because they cover different halves of it:

| file in the fork | ships as | covers |
|---|---|---|
| `LICENSE.txt` | `licenses/libSDL2-zlib-LICENSE.txt` | upstream SDL2, zlib, © 1997-2022 Sam Lantinga |
| `LICENSE` | `licenses/libSDL2-miyoo-fork-GPL-3.0.txt` | the fork as distributed, GPL-3.0 |

PocketTracker is GPL-3.0 itself, so linking against a GPL-3.0 library raises no compatibility
question. `build-miyoo.sh` copies both texts **out of the fork's own tree at the pinned tag**, so
what ships is the licence of the code that shipped.

⚠️ **THE `libneonarmmiyoo.so` BESIDE IT IS NOT A THIRD-PARTY COMPONENT — IT IS OURS.** The fork
resolves 25 symbols from a library of that name (`neon_memcpy` and 24 integer scalers) and lists it
as a `DT_NEEDED`, so the package cannot start without a file of that name defining every one of
them. The one the fork's own release carries cannot be redistributed: its repository
(`XK9274/neon-arm-library-miyoo`) has no licence file at all and its README states that the
maintainer did not write the source and does not know its origin, which leaves it under default
copyright. What ships instead is `shell/miyoo/neon_compat.c`, PocketTracker's own plain-C
implementation of the same 25 entry points, covered by the GPL-3.0 in `licenses/LICENSE` with
everything else of ours. Nothing from that repository is in the package.

---

## Liberation Sans and Liberation Mono — SIL Open Font License 1.1

Used for: the labels on the PORTRAIT2 touch skin's virtual buttons — "A", "B", "Sel", "Start",
"L Shift", "R Shift" and the D-pad arrows (`app/src/main/assets/fonts/LiberationSans-Regular.ttf`,
the unmodified 2.1.5 release file). Studio also uses Liberation Mono Bold for
the embedded 10/15-pixel UI raster in `native/ui/font_hd.h`. The unmodified source
font is `app/src/main/assets/fonts/LiberationMono-Bold.ttf`, SHA-256
`bd62a0672d0b9b6710b01df434c80ad54fa5f0835207eb7b17b7a761463067bb`.
The reproducible CoreText raster generator is `tests/studio/fontgen.cpp`.

The Sans font is also rasterized into `native/ui/font_ui.h` for proportional
12/18-pixel interface labels; `tests/studio/fontgen_ui.cpp` reproduces those glyphs.
The Sans source is a bundled asset. Both Sans and Mono rasters are compiled into every Studio
artifact, and the same OFL notice applies to that raster. The source fonts travel
with the app's `assets/`: the **APK** for certain, and
any desktop/handheld build that bundles `assets/fonts/`. Documented here (the single source of truth
for shipped notices) rather than in `CREDITS.md`, because the OFL requires its licence to accompany
the font in binary distributions — the full licence text is `licenses/OFL-1.1-LiberationSans.txt`.

```
Digitized data copyright (c) 2010 Google Corporation
	with Reserved Font Arimo, Tinos and Cousine.
Copyright (c) 2012 Red Hat, Inc.
	with Reserved Font Name Liberation.

This Font Software is licensed under the SIL Open Font License, Version 1.1.
Full text: licenses/OFL-1.1-LiberationSans.txt (and http://scripts.sil.org/OFL).
```

---

## QuinqueFive — SIL Open Font License 1.1

Used for: fallback symbols and text sizes outside Studio's 10/15-pixel raster. The 5×5 bitmap font table
(`native/ui/font5x5.h`) is adapted from QuinqueFive by GGBotNet, with some glyphs redrawn — a
Modified Version under the OFL, so it does not carry the Reserved Font Name. ⚠️ **Unlike the font
asset above, it is compiled into the program**, so its notice and licence ship in **every**
artifact.

```
Copyright © 2019-2025 GGBotNet (https://ggbot.net), with Reserved Font Name "QuinqueFive".

This Font Software is licensed under the SIL Open Font License, Version 1.1.
Full text: licenses/OFL-1.1-QuinqueFive.txt (and http://scripts.sil.org/OFL).
```

---

## Atkinson Hyperlegible, Inter, IBM Plex Mono, JetBrains Mono, B612 Mono — SIL Open Font License 1.1

Used for: the typefaces a theme or palette can pick. They are compiled into the program as ready-made
letters (`native/ui/font_dx.h`, baked by `tools/fonts/bake_ui_fonts.py` from the files in
github.com/google/fonts), so this notice and the licence text ship in **every** artifact.
`font_dx.h` also holds Liberation Sans at three larger sizes, under its notice above.
The baked IBM Plex Mono is a Modified Version, so the app calls it COLUMN MONO, not by its Reserved Font Name.

```
Copyright 2020 Braille Institute of America, Inc.  (Atkinson Hyperlegible)
Copyright 2020 The Inter Project Authors (https://github.com/rsms/inter)
Copyright © 2017 IBM Corp. with Reserved Font Name "Plex"
Copyright 2020 The JetBrains Mono Project Authors (https://github.com/JetBrains/JetBrainsMono)
Copyright 2012 The B612 Project Authors (https://github.com/polarsys/b612)

This Font Software is licensed under the SIL Open Font License, Version 1.1.

-----------------------------------------------------------
SIL OPEN FONT LICENSE Version 1.1 - 26 February 2007
-----------------------------------------------------------

PREAMBLE
The goals of the Open Font License (OFL) are to stimulate worldwide
development of collaborative font projects, to support the font creation
efforts of academic and linguistic communities, and to provide a free and
open framework in which fonts may be shared and improved in partnership
with others.

The OFL allows the licensed fonts to be used, studied, modified and
redistributed freely as long as they are not sold by themselves. The
fonts, including any derivative works, can be bundled, embedded, 
redistributed and/or sold with any software provided that any reserved
names are not used by derivative works. The fonts and derivatives,
however, cannot be released under any other type of license. The
requirement for fonts to remain under this license does not apply
to any document created using the fonts or their derivatives.

DEFINITIONS
"Font Software" refers to the set of files released by the Copyright
Holder(s) under this license and clearly marked as such. This may
include source files, build scripts and documentation.

"Reserved Font Name" refers to any names specified as such after the
copyright statement(s).

"Original Version" refers to the collection of Font Software components as
distributed by the Copyright Holder(s).

"Modified Version" refers to any derivative made by adding to, deleting,
or substituting -- in part or in whole -- any of the components of the
Original Version, by changing formats or by porting the Font Software to a
new environment.

"Author" refers to any designer, engineer, programmer, technical
writer or other person who contributed to the Font Software.

PERMISSION & CONDITIONS
Permission is hereby granted, free of charge, to any person obtaining
a copy of the Font Software, to use, study, copy, merge, embed, modify,
redistribute, and sell modified and unmodified copies of the Font
Software, subject to the following conditions:

1) Neither the Font Software nor any of its individual components,
in Original or Modified Versions, may be sold by itself.

2) Original or Modified Versions of the Font Software may be bundled,
redistributed and/or sold with any software, provided that each copy
contains the above copyright notice and this license. These can be
included either as stand-alone text files, human-readable headers or
in the appropriate machine-readable metadata fields within text or
binary files as long as those fields can be easily viewed by the user.

3) No Modified Version of the Font Software may use the Reserved Font
Name(s) unless explicit written permission is granted by the corresponding
Copyright Holder. This restriction only applies to the primary font name as
presented to the users.

4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font
Software shall not be used to promote, endorse or advertise any
Modified Version, except to acknowledge the contribution(s) of the
Copyright Holder(s) and the Author(s) or with their explicit written
permission.

5) The Font Software, modified or unmodified, in part or in whole,
must be distributed entirely under this license, and must not be
distributed under any other license. The requirement for fonts to
remain under this license does not apply to any document created
using the Font Software.

TERMINATION
This license becomes null and void if any of the above conditions are
not met.

DISCLAIMER
THE FONT SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT
OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL THE
COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL
DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM
OTHER DEALINGS IN THE FONT SOFTWARE.
```

---

## Oboe and AndroidX — Apache-2.0 (**APK only**)

Used for: Oboe is the low-latency Android audio stream (`native/` links it behind `if(ANDROID)`);
`androidx.core:core-ktx` handles window insets and `androidx.core:core-splashscreen` the Android 12+
splash screen, both in the launcher activity.

⚠️ **Four AndroidX artifacts reach the APK, not the two `app/build.gradle.kts` names** — `core-ktx`
drags in `androidx.core:core` and `androidx.core:core-viewtree` transitively. All four are Apache-2.0
under the same copyright, so one copy of the text covers them; the count is recorded because "what we
declared" and "what we shipped" are different questions, and only the second one binds.

⚠️ **These are resolved by Gradle, not compiled from `native/`** — they exist only in the APK, and no
Linux, Windows or PortMaster artifact contains a byte of them. They are listed in `CREDITS.md` with
everything else the project builds on.

⚠️ **They are recorded HERE as well because naming a licence is not supplying one.** Apache-2.0 §4(a)
requires that a redistributor "give any other recipients of the Work or Derivative Works a copy of
this License" — an obligation `CREDITS.md` cannot discharge by citing it. This is the same reason the
Liberation Sans font is documented here rather than there: the scope of this file is *what a recipient
of a binary must receive*, which is a wider set than *what is statically linked*.

⚠️ **The AndroidX AARs do carry `META-INF/androidx/…/LICENSE.txt`, and it never reached a user** —
AGP strips `META-INF` when packaging, verified by `unzip -l` on the built APK: zero entries matching
`META-INF/.*LICENSE`. So the dependency shipped while its licence did not, which is precisely the gap
this section closes. Oboe's AAR carries no licence file at all. **None of them ships a `NOTICE`
file**, so §4(d) adds no attribution addendum to reproduce alongside the text.

The text below is the canonical Apache License 2.0, reproduced verbatim from
`https://www.apache.org/licenses/LICENSE-2.0.txt` (sha256
`cfc7749b96f63bd31c3c42b5c471bf756814053e847c10f3eb003417bc523d30`), and verified byte-for-byte
against the independent copy bundled with Android Studio.

```

                                 Apache License
                           Version 2.0, January 2004
                        http://www.apache.org/licenses/

   TERMS AND CONDITIONS FOR USE, REPRODUCTION, AND DISTRIBUTION

   1. Definitions.

      "License" shall mean the terms and conditions for use, reproduction,
      and distribution as defined by Sections 1 through 9 of this document.

      "Licensor" shall mean the copyright owner or entity authorized by
      the copyright owner that is granting the License.

      "Legal Entity" shall mean the union of the acting entity and all
      other entities that control, are controlled by, or are under common
      control with that entity. For the purposes of this definition,
      "control" means (i) the power, direct or indirect, to cause the
      direction or management of such entity, whether by contract or
      otherwise, or (ii) ownership of fifty percent (50%) or more of the
      outstanding shares, or (iii) beneficial ownership of such entity.

      "You" (or "Your") shall mean an individual or Legal Entity
      exercising permissions granted by this License.

      "Source" form shall mean the preferred form for making modifications,
      including but not limited to software source code, documentation
      source, and configuration files.

      "Object" form shall mean any form resulting from mechanical
      transformation or translation of a Source form, including but
      not limited to compiled object code, generated documentation,
      and conversions to other media types.

      "Work" shall mean the work of authorship, whether in Source or
      Object form, made available under the License, as indicated by a
      copyright notice that is included in or attached to the work
      (an example is provided in the Appendix below).

      "Derivative Works" shall mean any work, whether in Source or Object
      form, that is based on (or derived from) the Work and for which the
      editorial revisions, annotations, elaborations, or other modifications
      represent, as a whole, an original work of authorship. For the purposes
      of this License, Derivative Works shall not include works that remain
      separable from, or merely link (or bind by name) to the interfaces of,
      the Work and Derivative Works thereof.

      "Contribution" shall mean any work of authorship, including
      the original version of the Work and any modifications or additions
      to that Work or Derivative Works thereof, that is intentionally
      submitted to Licensor for inclusion in the Work by the copyright owner
      or by an individual or Legal Entity authorized to submit on behalf of
      the copyright owner. For the purposes of this definition, "submitted"
      means any form of electronic, verbal, or written communication sent
      to the Licensor or its representatives, including but not limited to
      communication on electronic mailing lists, source code control systems,
      and issue tracking systems that are managed by, or on behalf of, the
      Licensor for the purpose of discussing and improving the Work, but
      excluding communication that is conspicuously marked or otherwise
      designated in writing by the copyright owner as "Not a Contribution."

      "Contributor" shall mean Licensor and any individual or Legal Entity
      on behalf of whom a Contribution has been received by Licensor and
      subsequently incorporated within the Work.

   2. Grant of Copyright License. Subject to the terms and conditions of
      this License, each Contributor hereby grants to You a perpetual,
      worldwide, non-exclusive, no-charge, royalty-free, irrevocable
      copyright license to reproduce, prepare Derivative Works of,
      publicly display, publicly perform, sublicense, and distribute the
      Work and such Derivative Works in Source or Object form.

   3. Grant of Patent License. Subject to the terms and conditions of
      this License, each Contributor hereby grants to You a perpetual,
      worldwide, non-exclusive, no-charge, royalty-free, irrevocable
      (except as stated in this section) patent license to make, have made,
      use, offer to sell, sell, import, and otherwise transfer the Work,
      where such license applies only to those patent claims licensable
      by such Contributor that are necessarily infringed by their
      Contribution(s) alone or by combination of their Contribution(s)
      with the Work to which such Contribution(s) was submitted. If You
      institute patent litigation against any entity (including a
      cross-claim or counterclaim in a lawsuit) alleging that the Work
      or a Contribution incorporated within the Work constitutes direct
      or contributory patent infringement, then any patent licenses
      granted to You under this License for that Work shall terminate
      as of the date such litigation is filed.

   4. Redistribution. You may reproduce and distribute copies of the
      Work or Derivative Works thereof in any medium, with or without
      modifications, and in Source or Object form, provided that You
      meet the following conditions:

      (a) You must give any other recipients of the Work or
          Derivative Works a copy of this License; and

      (b) You must cause any modified files to carry prominent notices
          stating that You changed the files; and

      (c) You must retain, in the Source form of any Derivative Works
          that You distribute, all copyright, patent, trademark, and
          attribution notices from the Source form of the Work,
          excluding those notices that do not pertain to any part of
          the Derivative Works; and

      (d) If the Work includes a "NOTICE" text file as part of its
          distribution, then any Derivative Works that You distribute must
          include a readable copy of the attribution notices contained
          within such NOTICE file, excluding those notices that do not
          pertain to any part of the Derivative Works, in at least one
          of the following places: within a NOTICE text file distributed
          as part of the Derivative Works; within the Source form or
          documentation, if provided along with the Derivative Works; or,
          within a display generated by the Derivative Works, if and
          wherever such third-party notices normally appear. The contents
          of the NOTICE file are for informational purposes only and
          do not modify the License. You may add Your own attribution
          notices within Derivative Works that You distribute, alongside
          or as an addendum to the NOTICE text from the Work, provided
          that such additional attribution notices cannot be construed
          as modifying the License.

      You may add Your own copyright statement to Your modifications and
      may provide additional or different license terms and conditions
      for use, reproduction, or distribution of Your modifications, or
      for any such Derivative Works as a whole, provided Your use,
      reproduction, and distribution of the Work otherwise complies with
      the conditions stated in this License.

   5. Submission of Contributions. Unless You explicitly state otherwise,
      any Contribution intentionally submitted for inclusion in the Work
      by You to the Licensor shall be under the terms and conditions of
      this License, without any additional terms or conditions.
      Notwithstanding the above, nothing herein shall supersede or modify
      the terms of any separate license agreement you may have executed
      with Licensor regarding such Contributions.

   6. Trademarks. This License does not grant permission to use the trade
      names, trademarks, service marks, or product names of the Licensor,
      except as required for reasonable and customary use in describing the
      origin of the Work and reproducing the content of the NOTICE file.

   7. Disclaimer of Warranty. Unless required by applicable law or
      agreed to in writing, Licensor provides the Work (and each
      Contributor provides its Contributions) on an "AS IS" BASIS,
      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or
      implied, including, without limitation, any warranties or conditions
      of TITLE, NON-INFRINGEMENT, MERCHANTABILITY, or FITNESS FOR A
      PARTICULAR PURPOSE. You are solely responsible for determining the
      appropriateness of using or redistributing the Work and assume any
      risks associated with Your exercise of permissions under this License.

   8. Limitation of Liability. In no event and under no legal theory,
      whether in tort (including negligence), contract, or otherwise,
      unless required by applicable law (such as deliberate and grossly
      negligent acts) or agreed to in writing, shall any Contributor be
      liable to You for damages, including any direct, indirect, special,
      incidental, or consequential damages of any character arising as a
      result of this License or out of the use or inability to use the
      Work (including but not limited to damages for loss of goodwill,
      work stoppage, computer failure or malfunction, or any and all
      other commercial damages or losses), even if such Contributor
      has been advised of the possibility of such damages.

   9. Accepting Warranty or Additional Liability. While redistributing
      the Work or Derivative Works thereof, You may choose to offer,
      and charge a fee for, acceptance of support, warranty, indemnity,
      or other liability obligations and/or rights consistent with this
      License. However, in accepting such obligations, You may act only
      on Your own behalf and on Your sole responsibility, not on behalf
      of any other Contributor, and only if You agree to indemnify,
      defend, and hold each Contributor harmless for any liability
      incurred by, or claims asserted against, such Contributor by reason
      of your accepting any such warranty or additional liability.

   END OF TERMS AND CONDITIONS

   APPENDIX: How to apply the Apache License to your work.

      To apply the Apache License to your work, attach the following
      boilerplate notice, with the fields enclosed by brackets "[]"
      replaced with your own identifying information. (Don't include
      the brackets!)  The text should be enclosed in the appropriate
      comment syntax for the file format. We also recommend that a
      file or class name and description of purpose be included on the
      same "printed page" as the copyright notice for easier
      identification within third-party archives.

   Copyright [yyyy] [name of copyright owner]

   Licensed under the Apache License, Version 2.0 (the "License");
   you may not use this file except in compliance with the License.
   You may obtain a copy of the License at

       http://www.apache.org/licenses/LICENSE-2.0

   Unless required by applicable law or agreed to in writing, software
   distributed under the License is distributed on an "AS IS" BASIS,
   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
   See the License for the specific language governing permissions and
   limitations under the License.
```

## Public source metadata extraction

NewPipe Extractor v0.27.0 (TeamNewPipe, GPL-3.0-or-later) is vendored at
`vendor/newpipe-extractor`, together with Nanojson's pinned Apache-2.0 Java sources.
The exact commit, archive hashes, dependency versions and Protobuf regeneration
command are recorded in its `PROVENANCE.json`. Two record declarations are converted
to equivalent immutable classes for Android D8 compatibility; extraction logic is unchanged.

Runtime dependencies: Jsoup 1.23.2 (MIT), JSR305 3.0.2 (Apache-2.0),
Protobuf Java Lite 4.36.2 (BSD-3-Clause), Rhino and Rhino Engine 1.8.1
(MPL-2.0 and the additional notices in Rhino's LICENSE), and Android's
`desugar_jdk_libs_nio` 2.1.5 (GPL-2.0 with the Classpath Exception).

The `NewPipe-*.txt` files beside this notice contain the corresponding full
license notices and source links. They are also staged into the Android APK.

## Studio SOURCE on Windows: libcurl, yt-dlp, QuickJS, FFmpeg (**Windows zip only**)

| component | licence | how it ships | source |
|---|---|---|---|
| **libcurl** 8.11.1 (HTTP/HTTPS only, Schannel TLS) | curl licence (MIT/X-style) | **statically, inside `TrackWerk.exe`**; `licenses/curl-COPYING.txt` | fetched at configure time by `shell/CMakeLists.txt` (tag `curl-8_11_1`) |
| **yt-dlp** 2026.10.26, official `yt-dlp.exe` | the combined PyInstaller executable is GPL-3.0-or-later; yt-dlp's own code is the Unlicense | unmodified, as `tools/yt-dlp.exe`; `licenses/yt-dlp-LICENSE.txt`, `licenses/yt-dlp-THIRD_PARTY_LICENSES.txt` | `external/yt-dlp-2026.10.26.tar.gz` and `external/yt-dlp-bundle-sources/` |
| **QuickJS** 2026-06-04 (Fabrice Bellard, Charlie Gordon) | MIT | built unmodified as `tools/qjs.exe`; `licenses/QuickJS-LICENSE.txt` | `external/quickjs-2026-06-04.tar.xz` |
| **FFmpeg** 7.1 | LGPL-2.1-or-later (no GPL or non-free parts enabled) | a minimal unmodified build (MOV demuxer, MP4 muxer, file/pipe only) as `tools/ffmpeg.exe`; `licenses/FFmpeg-COPYING.LGPLv2.1.txt`, `licenses/FFmpeg-LICENSE.md` | `external/ffmpeg-7.1.tar.xz` (signed upstream release, `.asc` beside it) |

The three helpers are separate programs that TrackWerk starts; none is linked into the exe.
`shell/windows/fetch-helpers.ps1` and `build-helpers.sh` record the exact hashes and build flags.

## Bundled demo songs and lesson samples — public domain (CC0-1.0 and public domain dedication)

`content/` ships beside the program (Windows, Linux) and as `assets/content/` in the APK; the app copies it into
`Projects/Demos/` and `Samples/TrackWerk Lessons/` at first start. The demo songs are TrackWerk's own. The samples:

- **Versilian Community Sample Library (VCSL)**, https://github.com/sgossner/VCSL — CC0-1.0 (public domain).
  Drum and percussion hits, trimmed and normalised: `kick-bassdrum.wav`, `cajon-low.wav`, `snare.wav`,
  `snare-ghost.wav`, `rim.wav`, `clap.wav`, `hat-closed.wav`, `shaker.wav`.
  Also the CHORD screen's preview notes in `content/Preview/Chords/` (read by the app, not copied): piano,
  bowed psaltery, pipe organ, concert harp and vibraphone, two notes each, trimmed, mono, normalised.
- **Versilian Studios Chamber Orchestra 2, Community Edition (VSCO 2 CE)**, https://github.com/sgossner/VSCO-2-CE —
  CC0-1.0 (public domain). The CHORD screen's VIOLIN (solo violin) and STRINGS (viola section) preview notes in
  `content/Preview/Chords/`, two notes each, trimmed, mono, normalised and looped.
- **Musopen**, Erik Satie's Gymnopédie No. 1 performed by Robin Alciatore, via Wikimedia Commons — released into the
  public domain by the performer. The first 20 seconds, as `piano-gymnopedie-chops.wav`. Musopen asks for a credit,
  given here and in `SOURCES.txt` beside the samples.

No licence text is required for either; the credits are given as thanks.

---

## Studio folder synths (`native/studio/synths/`), in every artifact

Each folder's `upstream/COMMIT` names the source, commit and files taken; `upstream/LICENSE` (where the source
has one) is its own licence file. TrackWerk's adapters are GPL-3.0-or-later.

### MIT

| Folder | Source | Copyright |
|---|---|---|
| `ay8910` | ayumi, https://github.com/true-grue/ayumi | Peter Sovietov |
| `bass_808` | ChooChooTracker's 808 voice, https://github.com/paiheulevrai/Choochootracker | 2025 ChipNomad, 2026 paiheulevrai |
| `sn76489` | emu76489, https://github.com/digital-sound-antiques/emu76489 | 2014 Mitsutaka Okazaki |
| `sophie` | DigiSophie, https://github.com/soejrd/digisophie | 2026 Matt Estela, 2026 digisophie contributors |
| `monk` | MonkSynth, https://github.com/JonET/monksynth, as ChooChooTracker packages it | 2026 Jonathan Taylor |
| `ym2151` | microDX21's factory voices, https://github.com/Michi71/microDX21 | 2026 Michi71 |
| `open303` | Open303, https://github.com/RobinSchmidt/Open303 | 2009 Robin Schmidt |
| `mda_epiano`, `mda_piano`, `mda_jx10` | mda plug-ins (JUCE version), https://github.com/hollance/mda-plugins-juce | 2008 Paul Kellett, 2021-2025 M.I. Hollemans |
| `analog_clap`, `analog_perc` | Plaits Palette, https://github.com/lylepmills/eurorack | 2026 Dylan Bolink |
| `phase_flock`, `scanned`, `undertow` | Plaits Palette, https://github.com/lylepmills/eurorack | 2026 Lyle Mills |

The two Palette files those engines share are in `native/vendor/plaits_palette/` (MIT, Emilie Gillet, Lyle Mills
and contributors). MIT text, for each of the above:

```
Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
documentation files (the "Software"), to deal in the Software without restriction, including without limitation
the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and
to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of
the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO
THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
DEALINGS IN THE SOFTWARE.
```

### STK (Synthesis ToolKit) — MIT-style

`stk_shakers`, on `native/vendor/stk/`. Copyright (c) 1995-2023 Perry R. Cook and Gary P. Scavone. MIT text as
above; its licence also asks, without binding, that modifications be sent to the original developers.

### Blargg's Gb_Snd_Emu, Nes_Snd_Emu and Blip_Buffer — LGPL-2.1-or-later

`gameboy`, `nes`, and `native/vendor/blip_buffer/`, from libgme (https://github.com/libgme/game-music-emu).
Copyright (C) Shay Green. The complete sources are in the folders named. The licence:

```
		  GNU LESSER GENERAL PUBLIC LICENSE
		       Version 2.1, February 1999

 Copyright (C) 1991, 1999 Free Software Foundation, Inc.
 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 Everyone is permitted to copy and distribute verbatim copies
 of this license document, but changing it is not allowed.

[This is the first released version of the Lesser GPL.  It also counts
 as the successor of the GNU Library Public License, version 2, hence
 the version number 2.1.]

			    Preamble

  The licenses for most software are designed to take away your
freedom to share and change it.  By contrast, the GNU General Public
Licenses are intended to guarantee your freedom to share and change
free software--to make sure the software is free for all its users.

  This license, the Lesser General Public License, applies to some
specially designated software packages--typically libraries--of the
Free Software Foundation and other authors who decide to use it.  You
can use it too, but we suggest you first think carefully about whether
this license or the ordinary General Public License is the better
strategy to use in any particular case, based on the explanations below.

  When we speak of free software, we are referring to freedom of use,
not price.  Our General Public Licenses are designed to make sure that
you have the freedom to distribute copies of free software (and charge
for this service if you wish); that you receive source code or can get
it if you want it; that you can change the software and use pieces of
it in new free programs; and that you are informed that you can do
these things.

  To protect your rights, we need to make restrictions that forbid
distributors to deny you these rights or to ask you to surrender these
rights.  These restrictions translate to certain responsibilities for
you if you distribute copies of the library or if you modify it.

  For example, if you distribute copies of the library, whether gratis
or for a fee, you must give the recipients all the rights that we gave
you.  You must make sure that they, too, receive or can get the source
code.  If you link other code with the library, you must provide
complete object files to the recipients, so that they can relink them
with the library after making changes to the library and recompiling
it.  And you must show them these terms so they know their rights.

  We protect your rights with a two-step method: (1) we copyright the
library, and (2) we offer you this license, which gives you legal
permission to copy, distribute and/or modify the library.

  To protect each distributor, we want to make it very clear that
there is no warranty for the free library.  Also, if the library is
modified by someone else and passed on, the recipients should know
that what they have is not the original version, so that the original
author's reputation will not be affected by problems that might be
introduced by others.

  Finally, software patents pose a constant threat to the existence of
any free program.  We wish to make sure that a company cannot
effectively restrict the users of a free program by obtaining a
restrictive license from a patent holder.  Therefore, we insist that
any patent license obtained for a version of the library must be
consistent with the full freedom of use specified in this license.

  Most GNU software, including some libraries, is covered by the
ordinary GNU General Public License.  This license, the GNU Lesser
General Public License, applies to certain designated libraries, and
is quite different from the ordinary General Public License.  We use
this license for certain libraries in order to permit linking those
libraries into non-free programs.

  When a program is linked with a library, whether statically or using
a shared library, the combination of the two is legally speaking a
combined work, a derivative of the original library.  The ordinary
General Public License therefore permits such linking only if the
entire combination fits its criteria of freedom.  The Lesser General
Public License permits more lax criteria for linking other code with
the library.

  We call this license the "Lesser" General Public License because it
does Less to protect the user's freedom than the ordinary General
Public License.  It also provides other free software developers Less
of an advantage over competing non-free programs.  These disadvantages
are the reason we use the ordinary General Public License for many
libraries.  However, the Lesser license provides advantages in certain
special circumstances.

  For example, on rare occasions, there may be a special need to
encourage the widest possible use of a certain library, so that it becomes
a de-facto standard.  To achieve this, non-free programs must be
allowed to use the library.  A more frequent case is that a free
library does the same job as widely used non-free libraries.  In this
case, there is little to gain by limiting the free library to free
software only, so we use the Lesser General Public License.

  In other cases, permission to use a particular library in non-free
programs enables a greater number of people to use a large body of
free software.  For example, permission to use the GNU C Library in
non-free programs enables many more people to use the whole GNU
operating system, as well as its variant, the GNU/Linux operating
system.

  Although the Lesser General Public License is Less protective of the
users' freedom, it does ensure that the user of a program that is
linked with the Library has the freedom and the wherewithal to run
that program using a modified version of the Library.

  The precise terms and conditions for copying, distribution and
modification follow.  Pay close attention to the difference between a
"work based on the library" and a "work that uses the library".  The
former contains code derived from the library, whereas the latter must
be combined with the library in order to run.

		  GNU LESSER GENERAL PUBLIC LICENSE
   TERMS AND CONDITIONS FOR COPYING, DISTRIBUTION AND MODIFICATION

  0. This License Agreement applies to any software library or other
program which contains a notice placed by the copyright holder or
other authorized party saying it may be distributed under the terms of
this Lesser General Public License (also called "this License").
Each licensee is addressed as "you".

  A "library" means a collection of software functions and/or data
prepared so as to be conveniently linked with application programs
(which use some of those functions and data) to form executables.

  The "Library", below, refers to any such software library or work
which has been distributed under these terms.  A "work based on the
Library" means either the Library or any derivative work under
copyright law: that is to say, a work containing the Library or a
portion of it, either verbatim or with modifications and/or translated
straightforwardly into another language.  (Hereinafter, translation is
included without limitation in the term "modification".)

  "Source code" for a work means the preferred form of the work for
making modifications to it.  For a library, complete source code means
all the source code for all modules it contains, plus any associated
interface definition files, plus the scripts used to control compilation
and installation of the library.

  Activities other than copying, distribution and modification are not
covered by this License; they are outside its scope.  The act of
running a program using the Library is not restricted, and output from
such a program is covered only if its contents constitute a work based
on the Library (independent of the use of the Library in a tool for
writing it).  Whether that is true depends on what the Library does
and what the program that uses the Library does.

  1. You may copy and distribute verbatim copies of the Library's
complete source code as you receive it, in any medium, provided that
you conspicuously and appropriately publish on each copy an
appropriate copyright notice and disclaimer of warranty; keep intact
all the notices that refer to this License and to the absence of any
warranty; and distribute a copy of this License along with the
Library.

  You may charge a fee for the physical act of transferring a copy,
and you may at your option offer warranty protection in exchange for a
fee.

  2. You may modify your copy or copies of the Library or any portion
of it, thus forming a work based on the Library, and copy and
distribute such modifications or work under the terms of Section 1
above, provided that you also meet all of these conditions:

    a) The modified work must itself be a software library.

    b) You must cause the files modified to carry prominent notices
    stating that you changed the files and the date of any change.

    c) You must cause the whole of the work to be licensed at no
    charge to all third parties under the terms of this License.

    d) If a facility in the modified Library refers to a function or a
    table of data to be supplied by an application program that uses
    the facility, other than as an argument passed when the facility
    is invoked, then you must make a good faith effort to ensure that,
    in the event an application does not supply such function or
    table, the facility still operates, and performs whatever part of
    its purpose remains meaningful.

    (For example, a function in a library to compute square roots has
    a purpose that is entirely well-defined independent of the
    application.  Therefore, Subsection 2d requires that any
    application-supplied function or table used by this function must
    be optional: if the application does not supply it, the square
    root function must still compute square roots.)

These requirements apply to the modified work as a whole.  If
identifiable sections of that work are not derived from the Library,
and can be reasonably considered independent and separate works in
themselves, then this License, and its terms, do not apply to those
sections when you distribute them as separate works.  But when you
distribute the same sections as part of a whole which is a work based
on the Library, the distribution of the whole must be on the terms of
this License, whose permissions for other licensees extend to the
entire whole, and thus to each and every part regardless of who wrote
it.

Thus, it is not the intent of this section to claim rights or contest
your rights to work written entirely by you; rather, the intent is to
exercise the right to control the distribution of derivative or
collective works based on the Library.

In addition, mere aggregation of another work not based on the Library
with the Library (or with a work based on the Library) on a volume of
a storage or distribution medium does not bring the other work under
the scope of this License.

  3. You may opt to apply the terms of the ordinary GNU General Public
License instead of this License to a given copy of the Library.  To do
this, you must alter all the notices that refer to this License, so
that they refer to the ordinary GNU General Public License, version 2,
instead of to this License.  (If a newer version than version 2 of the
ordinary GNU General Public License has appeared, then you can specify
that version instead if you wish.)  Do not make any other change in
these notices.

  Once this change is made in a given copy, it is irreversible for
that copy, so the ordinary GNU General Public License applies to all
subsequent copies and derivative works made from that copy.

  This option is useful when you wish to copy part of the code of
the Library into a program that is not a library.

  4. You may copy and distribute the Library (or a portion or
derivative of it, under Section 2) in object code or executable form
under the terms of Sections 1 and 2 above provided that you accompany
it with the complete corresponding machine-readable source code, which
must be distributed under the terms of Sections 1 and 2 above on a
medium customarily used for software interchange.

  If distribution of object code is made by offering access to copy
from a designated place, then offering equivalent access to copy the
source code from the same place satisfies the requirement to
distribute the source code, even though third parties are not
compelled to copy the source along with the object code.

  5. A program that contains no derivative of any portion of the
Library, but is designed to work with the Library by being compiled or
linked with it, is called a "work that uses the Library".  Such a
work, in isolation, is not a derivative work of the Library, and
therefore falls outside the scope of this License.

  However, linking a "work that uses the Library" with the Library
creates an executable that is a derivative of the Library (because it
contains portions of the Library), rather than a "work that uses the
library".  The executable is therefore covered by this License.
Section 6 states terms for distribution of such executables.

  When a "work that uses the Library" uses material from a header file
that is part of the Library, the object code for the work may be a
derivative work of the Library even though the source code is not.
Whether this is true is especially significant if the work can be
linked without the Library, or if the work is itself a library.  The
threshold for this to be true is not precisely defined by law.

  If such an object file uses only numerical parameters, data
structure layouts and accessors, and small macros and small inline
functions (ten lines or less in length), then the use of the object
file is unrestricted, regardless of whether it is legally a derivative
work.  (Executables containing this object code plus portions of the
Library will still fall under Section 6.)

  Otherwise, if the work is a derivative of the Library, you may
distribute the object code for the work under the terms of Section 6.
Any executables containing that work also fall under Section 6,
whether or not they are linked directly with the Library itself.

  6. As an exception to the Sections above, you may also combine or
link a "work that uses the Library" with the Library to produce a
work containing portions of the Library, and distribute that work
under terms of your choice, provided that the terms permit
modification of the work for the customer's own use and reverse
engineering for debugging such modifications.

  You must give prominent notice with each copy of the work that the
Library is used in it and that the Library and its use are covered by
this License.  You must supply a copy of this License.  If the work
during execution displays copyright notices, you must include the
copyright notice for the Library among them, as well as a reference
directing the user to the copy of this License.  Also, you must do one
of these things:

    a) Accompany the work with the complete corresponding
    machine-readable source code for the Library including whatever
    changes were used in the work (which must be distributed under
    Sections 1 and 2 above); and, if the work is an executable linked
    with the Library, with the complete machine-readable "work that
    uses the Library", as object code and/or source code, so that the
    user can modify the Library and then relink to produce a modified
    executable containing the modified Library.  (It is understood
    that the user who changes the contents of definitions files in the
    Library will not necessarily be able to recompile the application
    to use the modified definitions.)

    b) Use a suitable shared library mechanism for linking with the
    Library.  A suitable mechanism is one that (1) uses at run time a
    copy of the library already present on the user's computer system,
    rather than copying library functions into the executable, and (2)
    will operate properly with a modified version of the library, if
    the user installs one, as long as the modified version is
    interface-compatible with the version that the work was made with.

    c) Accompany the work with a written offer, valid for at
    least three years, to give the same user the materials
    specified in Subsection 6a, above, for a charge no more
    than the cost of performing this distribution.

    d) If distribution of the work is made by offering access to copy
    from a designated place, offer equivalent access to copy the above
    specified materials from the same place.

    e) Verify that the user has already received a copy of these
    materials or that you have already sent this user a copy.

  For an executable, the required form of the "work that uses the
Library" must include any data and utility programs needed for
reproducing the executable from it.  However, as a special exception,
the materials to be distributed need not include anything that is
normally distributed (in either source or binary form) with the major
components (compiler, kernel, and so on) of the operating system on
which the executable runs, unless that component itself accompanies
the executable.

  It may happen that this requirement contradicts the license
restrictions of other proprietary libraries that do not normally
accompany the operating system.  Such a contradiction means you cannot
use both them and the Library together in an executable that you
distribute.

  7. You may place library facilities that are a work based on the
Library side-by-side in a single library together with other library
facilities not covered by this License, and distribute such a combined
library, provided that the separate distribution of the work based on
the Library and of the other library facilities is otherwise
permitted, and provided that you do these two things:

    a) Accompany the combined library with a copy of the same work
    based on the Library, uncombined with any other library
    facilities.  This must be distributed under the terms of the
    Sections above.

    b) Give prominent notice with the combined library of the fact
    that part of it is a work based on the Library, and explaining
    where to find the accompanying uncombined form of the same work.

  8. You may not copy, modify, sublicense, link with, or distribute
the Library except as expressly provided under this License.  Any
attempt otherwise to copy, modify, sublicense, link with, or
distribute the Library is void, and will automatically terminate your
rights under this License.  However, parties who have received copies,
or rights, from you under this License will not have their licenses
terminated so long as such parties remain in full compliance.

  9. You are not required to accept this License, since you have not
signed it.  However, nothing else grants you permission to modify or
distribute the Library or its derivative works.  These actions are
prohibited by law if you do not accept this License.  Therefore, by
modifying or distributing the Library (or any work based on the
Library), you indicate your acceptance of this License to do so, and
all its terms and conditions for copying, distributing or modifying
the Library or works based on it.

  10. Each time you redistribute the Library (or any work based on the
Library), the recipient automatically receives a license from the
original licensor to copy, distribute, link with or modify the Library
subject to these terms and conditions.  You may not impose any further
restrictions on the recipients' exercise of the rights granted herein.
You are not responsible for enforcing compliance by third parties with
this License.

  11. If, as a consequence of a court judgment or allegation of patent
infringement or for any other reason (not limited to patent issues),
conditions are imposed on you (whether by court order, agreement or
otherwise) that contradict the conditions of this License, they do not
excuse you from the conditions of this License.  If you cannot
distribute so as to satisfy simultaneously your obligations under this
License and any other pertinent obligations, then as a consequence you
may not distribute the Library at all.  For example, if a patent
license would not permit royalty-free redistribution of the Library by
all those who receive copies directly or indirectly through you, then
the only way you could satisfy both it and this License would be to
refrain entirely from distribution of the Library.

If any portion of this section is held invalid or unenforceable under any
particular circumstance, the balance of the section is intended to apply,
and the section as a whole is intended to apply in other circumstances.

It is not the purpose of this section to induce you to infringe any
patents or other property right claims or to contest validity of any
such claims; this section has the sole purpose of protecting the
integrity of the free software distribution system which is
implemented by public license practices.  Many people have made
generous contributions to the wide range of software distributed
through that system in reliance on consistent application of that
system; it is up to the author/donor to decide if he or she is willing
to distribute software through any other system and a licensee cannot
impose that choice.

This section is intended to make thoroughly clear what is believed to
be a consequence of the rest of this License.

  12. If the distribution and/or use of the Library is restricted in
certain countries either by patents or by copyrighted interfaces, the
original copyright holder who places the Library under this License may add
an explicit geographical distribution limitation excluding those countries,
so that distribution is permitted only in or among countries not thus
excluded.  In such case, this License incorporates the limitation as if
written in the body of this License.

  13. The Free Software Foundation may publish revised and/or new
versions of the Lesser General Public License from time to time.
Such new versions will be similar in spirit to the present version,
but may differ in detail to address new problems or concerns.

Each version is given a distinguishing version number.  If the Library
specifies a version number of this License which applies to it and
"any later version", you have the option of following the terms and
conditions either of that version or of any later version published by
the Free Software Foundation.  If the Library does not specify a
license version number, you may choose any version ever published by
the Free Software Foundation.

  14. If you wish to incorporate parts of the Library into other free
programs whose distribution conditions are incompatible with these,
write to the author to ask for permission.  For software which is
copyrighted by the Free Software Foundation, write to the Free
Software Foundation; we sometimes make exceptions for this.  Our
decision will be guided by the two goals of preserving the free status
of all derivatives of our free software and of promoting the sharing
and reuse of software generally.

			    NO WARRANTY

  15. BECAUSE THE LIBRARY IS LICENSED FREE OF CHARGE, THERE IS NO
WARRANTY FOR THE LIBRARY, TO THE EXTENT PERMITTED BY APPLICABLE LAW.
EXCEPT WHEN OTHERWISE STATED IN WRITING THE COPYRIGHT HOLDERS AND/OR
OTHER PARTIES PROVIDE THE LIBRARY "AS IS" WITHOUT WARRANTY OF ANY
KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
PURPOSE.  THE ENTIRE RISK AS TO THE QUALITY AND PERFORMANCE OF THE
LIBRARY IS WITH YOU.  SHOULD THE LIBRARY PROVE DEFECTIVE, YOU ASSUME
THE COST OF ALL NECESSARY SERVICING, REPAIR OR CORRECTION.

  16. IN NO EVENT UNLESS REQUIRED BY APPLICABLE LAW OR AGREED TO IN
WRITING WILL ANY COPYRIGHT HOLDER, OR ANY OTHER PARTY WHO MAY MODIFY
AND/OR REDISTRIBUTE THE LIBRARY AS PERMITTED ABOVE, BE LIABLE TO YOU
FOR DAMAGES, INCLUDING ANY GENERAL, SPECIAL, INCIDENTAL OR
CONSEQUENTIAL DAMAGES ARISING OUT OF THE USE OR INABILITY TO USE THE
LIBRARY (INCLUDING BUT NOT LIMITED TO LOSS OF DATA OR DATA BEING
RENDERED INACCURATE OR LOSSES SUSTAINED BY YOU OR THIRD PARTIES OR A
FAILURE OF THE LIBRARY TO OPERATE WITH ANY OTHER SOFTWARE), EVEN IF
SUCH HOLDER OR OTHER PARTY HAS BEEN ADVISED OF THE POSSIBILITY OF SUCH
DAMAGES.

		     END OF TERMS AND CONDITIONS

           How to Apply These Terms to Your New Libraries

  If you develop a new library, and you want it to be of the greatest
possible use to the public, we recommend making it free software that
everyone can redistribute and change.  You can do so by permitting
redistribution under these terms (or, alternatively, under the terms of the
ordinary General Public License).

  To apply these terms, attach the following notices to the library.  It is
safest to attach them to the start of each source file to most effectively
convey the exclusion of warranty; and each file should have at least the
"copyright" line and a pointer to where the full notice is found.

    <one line to give the library's name and a brief idea of what it does.>
    Copyright (C) <year>  <name of author>

    This library is free software; you can redistribute it and/or
    modify it under the terms of the GNU Lesser General Public
    License as published by the Free Software Foundation; either
    version 2.1 of the License, or (at your option) any later version.

    This library is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
    Lesser General Public License for more details.

    You should have received a copy of the GNU Lesser General Public
    License along with this library; if not, write to the Free Software
    Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA

Also add information on how to contact you by electronic and paper mail.

You should also get your employer (if you work as a programmer) or your
school, if any, to sign a "copyright disclaimer" for the library, if
necessary.  Here is a sample; alter the names:

  Yoyodyne, Inc., hereby disclaims all copyright interest in the
  library `Frob' (a library for tweaking knobs) written by James Random Hacker.

  <signature of Ty Coon>, 1 April 1990
  Ty Coon, President of Vice

That's all there is to it!
```

### GPL-2.0-or-later and GPL-3.0-or-later (GPL text: the LICENSE file)

| Folder | Source | Copyright / licence |
|---|---|---|
| `padsynth` | ZynAddSubFX's PADsynth, https://github.com/zynaddsubfx/zynaddsubfx | Paul Nasca and contributors, GPL-2.0-or-later |
| `pipe_organ` | Aeolus, in https://github.com/Archie3d/aeolus_plugin | 2003-2013 Fons Adriaensen, 2021 Arthur Benilov, GPL-3.0-or-later |
| `pico_d5`, `pico_j6`, `pico_m1`, `pico_sm`, `pico_vs`, `pico_yc` | https://github.com/Michi71/PicoVintageSynthCollection | 2026 Michi71, GPL-3.0-or-later |
| `pico_ob` | the same collection; its engine is OB-Xf, https://github.com/surge-synthesizer/OB-Xf, after Filatov Vadim's OB-Xd | GPL-3.0-or-later |
| `mellotron` | the same collection (PicoFaceMT). The tape recordings have their own licence, below | 2026 Michi71, GPL-3.0-or-later |
| `clavinet` | ToneWerk's hybrid engine, https://github.com/Michi71/ToneWerk | 2026 Michi71, GPL-3.0-or-later |

### CLAVINET's recording — CC BY 3.0

CLAVINET's sound bank (`content/clav.bank`) is "Lith's Realistic Clavinet" by Lithalean / Mike77154
(musical-artifacts), as ToneWerk packs it, under Creative Commons Attribution 3.0,
https://creativecommons.org/licenses/by/3.0/.

### MELLOTRON's tape recordings — CC BY 4.0

The release packages hold `content/mellotron-tapes.bin`, made by `native/studio/synths/mellotron/make-tapes.py` from
the sample bank of PicoFaceMT in PicoVintageSynthCollection (commit in `upstream/COMMIT`). The recordings are by
Taijiguy, sampled from a 1973 Mellotron M400S (serial #500), under Creative Commons Attribution 4.0,
https://creativecommons.org/licenses/by/4.0/. Changes, by Michi71 (`tools/mt_sampleprep`): each recording is cut to
its attack plus a crossfaded loop, and one recording is kept per three keys. TrackWerk only repacks them.

### D500's samples — MIT (MuseScore_General)

The release packages hold `content/d500-data.bin`, made by `native/studio/synths/d500/make-data.py` from Donald D500
(commit in `upstream/COMMIT`): its factory patches (Copyright (C) Michi71, AGPL-3.0-or-later) and its samples, cut
from MuseScore_General.sf2 v0.2 and mixed to mono. These acknowledgements come with the samples:

FluidR3 (original version) by Frank Wen, Copyright (c) 2000-02, 2008. Mono conversion (FluidR3Mono) by Michael
Cowgill, Copyright (c) 2014-17. Adaptation for MuseScore_General.sf2 by S. Christian Collins, Copyright (c) 2018-19.
Temple Blocks instrument provided by Ethan Winer, Copyright (c) 2002. Drumline Cymbals provided by Michael Schorsch,
Copyright (c) 2016.

```
Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

### D500 — AGPL-3.0-or-later

`d500`: Donald D500, https://github.com/Michi71/Donald_D500, Copyright (C) Michi71. Its samples' notice is
above. Combining it with this GPL-3.0 program is allowed by section 13 of both licences; its
own files stay under the AGPL, whose text follows.

```
                    GNU AFFERO GENERAL PUBLIC LICENSE
                       Version 3, 19 November 2007

 Copyright (C) 2007 Free Software Foundation, Inc. <https://fsf.org/>
 Everyone is permitted to copy and distribute verbatim copies
 of this license document, but changing it is not allowed.

                            Preamble

  The GNU Affero General Public License is a free, copyleft license for
software and other kinds of works, specifically designed to ensure
cooperation with the community in the case of network server software.

  The licenses for most software and other practical works are designed
to take away your freedom to share and change the works.  By contrast,
our General Public Licenses are intended to guarantee your freedom to
share and change all versions of a program--to make sure it remains free
software for all its users.

  When we speak of free software, we are referring to freedom, not
price.  Our General Public Licenses are designed to make sure that you
have the freedom to distribute copies of free software (and charge for
them if you wish), that you receive source code or can get it if you
want it, that you can change the software or use pieces of it in new
free programs, and that you know you can do these things.

  Developers that use our General Public Licenses protect your rights
with two steps: (1) assert copyright on the software, and (2) offer
you this License which gives you legal permission to copy, distribute
and/or modify the software.

  A secondary benefit of defending all users' freedom is that
improvements made in alternate versions of the program, if they
receive widespread use, become available for other developers to
incorporate.  Many developers of free software are heartened and
encouraged by the resulting cooperation.  However, in the case of
software used on network servers, this result may fail to come about.
The GNU General Public License permits making a modified version and
letting the public access it on a server without ever releasing its
source code to the public.

  The GNU Affero General Public License is designed specifically to
ensure that, in such cases, the modified source code becomes available
to the community.  It requires the operator of a network server to
provide the source code of the modified version running there to the
users of that server.  Therefore, public use of a modified version, on
a publicly accessible server, gives the public access to the source
code of the modified version.

  An older license, called the Affero General Public License and
published by Affero, was designed to accomplish similar goals.  This is
a different license, not a version of the Affero GPL, but Affero has
released a new version of the Affero GPL which permits relicensing under
this license.

  The precise terms and conditions for copying, distribution and
modification follow.

                       TERMS AND CONDITIONS

  0. Definitions.

  "This License" refers to version 3 of the GNU Affero General Public License.

  "Copyright" also means copyright-like laws that apply to other kinds of
works, such as semiconductor masks.

  "The Program" refers to any copyrightable work licensed under this
License.  Each licensee is addressed as "you".  "Licensees" and
"recipients" may be individuals or organizations.

  To "modify" a work means to copy from or adapt all or part of the work
in a fashion requiring copyright permission, other than the making of an
exact copy.  The resulting work is called a "modified version" of the
earlier work or a work "based on" the earlier work.

  A "covered work" means either the unmodified Program or a work based
on the Program.

  To "propagate" a work means to do anything with it that, without
permission, would make you directly or secondarily liable for
infringement under applicable copyright law, except executing it on a
computer or modifying a private copy.  Propagation includes copying,
distribution (with or without modification), making available to the
public, and in some countries other activities as well.

  To "convey" a work means any kind of propagation that enables other
parties to make or receive copies.  Mere interaction with a user through
a computer network, with no transfer of a copy, is not conveying.

  An interactive user interface displays "Appropriate Legal Notices"
to the extent that it includes a convenient and prominently visible
feature that (1) displays an appropriate copyright notice, and (2)
tells the user that there is no warranty for the work (except to the
extent that warranties are provided), that licensees may convey the
work under this License, and how to view a copy of this License.  If
the interface presents a list of user commands or options, such as a
menu, a prominent item in the list meets this criterion.

  1. Source Code.

  The "source code" for a work means the preferred form of the work
for making modifications to it.  "Object code" means any non-source
form of a work.

  A "Standard Interface" means an interface that either is an official
standard defined by a recognized standards body, or, in the case of
interfaces specified for a particular programming language, one that
is widely used among developers working in that language.

  The "System Libraries" of an executable work include anything, other
than the work as a whole, that (a) is included in the normal form of
packaging a Major Component, but which is not part of that Major
Component, and (b) serves only to enable use of the work with that
Major Component, or to implement a Standard Interface for which an
implementation is available to the public in source code form.  A
"Major Component", in this context, means a major essential component
(kernel, window system, and so on) of the specific operating system
(if any) on which the executable work runs, or a compiler used to
produce the work, or an object code interpreter used to run it.

  The "Corresponding Source" for a work in object code form means all
the source code needed to generate, install, and (for an executable
work) run the object code and to modify the work, including scripts to
control those activities.  However, it does not include the work's
System Libraries, or general-purpose tools or generally available free
programs which are used unmodified in performing those activities but
which are not part of the work.  For example, Corresponding Source
includes interface definition files associated with source files for
the work, and the source code for shared libraries and dynamically
linked subprograms that the work is specifically designed to require,
such as by intimate data communication or control flow between those
subprograms and other parts of the work.

  The Corresponding Source need not include anything that users
can regenerate automatically from other parts of the Corresponding
Source.

  The Corresponding Source for a work in source code form is that
same work.

  2. Basic Permissions.

  All rights granted under this License are granted for the term of
copyright on the Program, and are irrevocable provided the stated
conditions are met.  This License explicitly affirms your unlimited
permission to run the unmodified Program.  The output from running a
covered work is covered by this License only if the output, given its
content, constitutes a covered work.  This License acknowledges your
rights of fair use or other equivalent, as provided by copyright law.

  You may make, run and propagate covered works that you do not
convey, without conditions so long as your license otherwise remains
in force.  You may convey covered works to others for the sole purpose
of having them make modifications exclusively for you, or provide you
with facilities for running those works, provided that you comply with
the terms of this License in conveying all material for which you do
not control copyright.  Those thus making or running the covered works
for you must do so exclusively on your behalf, under your direction
and control, on terms that prohibit them from making any copies of
your copyrighted material outside their relationship with you.

  Conveying under any other circumstances is permitted solely under
the conditions stated below.  Sublicensing is not allowed; section 10
makes it unnecessary.

  3. Protecting Users' Legal Rights From Anti-Circumvention Law.

  No covered work shall be deemed part of an effective technological
measure under any applicable law fulfilling obligations under article
11 of the WIPO copyright treaty adopted on 20 December 1996, or
similar laws prohibiting or restricting circumvention of such
measures.

  When you convey a covered work, you waive any legal power to forbid
circumvention of technological measures to the extent such circumvention
is effected by exercising rights under this License with respect to
the covered work, and you disclaim any intention to limit operation or
modification of the work as a means of enforcing, against the work's
users, your or third parties' legal rights to forbid circumvention of
technological measures.

  4. Conveying Verbatim Copies.

  You may convey verbatim copies of the Program's source code as you
receive it, in any medium, provided that you conspicuously and
appropriately publish on each copy an appropriate copyright notice;
keep intact all notices stating that this License and any
non-permissive terms added in accord with section 7 apply to the code;
keep intact all notices of the absence of any warranty; and give all
recipients a copy of this License along with the Program.

  You may charge any price or no price for each copy that you convey,
and you may offer support or warranty protection for a fee.

  5. Conveying Modified Source Versions.

  You may convey a work based on the Program, or the modifications to
produce it from the Program, in the form of source code under the
terms of section 4, provided that you also meet all of these conditions:

    a) The work must carry prominent notices stating that you modified
    it, and giving a relevant date.

    b) The work must carry prominent notices stating that it is
    released under this License and any conditions added under section
    7.  This requirement modifies the requirement in section 4 to
    "keep intact all notices".

    c) You must license the entire work, as a whole, under this
    License to anyone who comes into possession of a copy.  This
    License will therefore apply, along with any applicable section 7
    additional terms, to the whole of the work, and all its parts,
    regardless of how they are packaged.  This License gives no
    permission to license the work in any other way, but it does not
    invalidate such permission if you have separately received it.

    d) If the work has interactive user interfaces, each must display
    Appropriate Legal Notices; however, if the Program has interactive
    interfaces that do not display Appropriate Legal Notices, your
    work need not make them do so.

  A compilation of a covered work with other separate and independent
works, which are not by their nature extensions of the covered work,
and which are not combined with it such as to form a larger program,
in or on a volume of a storage or distribution medium, is called an
"aggregate" if the compilation and its resulting copyright are not
used to limit the access or legal rights of the compilation's users
beyond what the individual works permit.  Inclusion of a covered work
in an aggregate does not cause this License to apply to the other
parts of the aggregate.

  6. Conveying Non-Source Forms.

  You may convey a covered work in object code form under the terms
of sections 4 and 5, provided that you also convey the
machine-readable Corresponding Source under the terms of this License,
in one of these ways:

    a) Convey the object code in, or embodied in, a physical product
    (including a physical distribution medium), accompanied by the
    Corresponding Source fixed on a durable physical medium
    customarily used for software interchange.

    b) Convey the object code in, or embodied in, a physical product
    (including a physical distribution medium), accompanied by a
    written offer, valid for at least three years and valid for as
    long as you offer spare parts or customer support for that product
    model, to give anyone who possesses the object code either (1) a
    copy of the Corresponding Source for all the software in the
    product that is covered by this License, on a durable physical
    medium customarily used for software interchange, for a price no
    more than your reasonable cost of physically performing this
    conveying of source, or (2) access to copy the
    Corresponding Source from a network server at no charge.

    c) Convey individual copies of the object code with a copy of the
    written offer to provide the Corresponding Source.  This
    alternative is allowed only occasionally and noncommercially, and
    only if you received the object code with such an offer, in accord
    with subsection 6b.

    d) Convey the object code by offering access from a designated
    place (gratis or for a charge), and offer equivalent access to the
    Corresponding Source in the same way through the same place at no
    further charge.  You need not require recipients to copy the
    Corresponding Source along with the object code.  If the place to
    copy the object code is a network server, the Corresponding Source
    may be on a different server (operated by you or a third party)
    that supports equivalent copying facilities, provided you maintain
    clear directions next to the object code saying where to find the
    Corresponding Source.  Regardless of what server hosts the
    Corresponding Source, you remain obligated to ensure that it is
    available for as long as needed to satisfy these requirements.

    e) Convey the object code using peer-to-peer transmission, provided
    you inform other peers where the object code and Corresponding
    Source of the work are being offered to the general public at no
    charge under subsection 6d.

  A separable portion of the object code, whose source code is excluded
from the Corresponding Source as a System Library, need not be
included in conveying the object code work.

  A "User Product" is either (1) a "consumer product", which means any
tangible personal property which is normally used for personal, family,
or household purposes, or (2) anything designed or sold for incorporation
into a dwelling.  In determining whether a product is a consumer product,
doubtful cases shall be resolved in favor of coverage.  For a particular
product received by a particular user, "normally used" refers to a
typical or common use of that class of product, regardless of the status
of the particular user or of the way in which the particular user
actually uses, or expects or is expected to use, the product.  A product
is a consumer product regardless of whether the product has substantial
commercial, industrial or non-consumer uses, unless such uses represent
the only significant mode of use of the product.

  "Installation Information" for a User Product means any methods,
procedures, authorization keys, or other information required to install
and execute modified versions of a covered work in that User Product from
a modified version of its Corresponding Source.  The information must
suffice to ensure that the continued functioning of the modified object
code is in no case prevented or interfered with solely because
modification has been made.

  If you convey an object code work under this section in, or with, or
specifically for use in, a User Product, and the conveying occurs as
part of a transaction in which the right of possession and use of the
User Product is transferred to the recipient in perpetuity or for a
fixed term (regardless of how the transaction is characterized), the
Corresponding Source conveyed under this section must be accompanied
by the Installation Information.  But this requirement does not apply
if neither you nor any third party retains the ability to install
modified object code on the User Product (for example, the work has
been installed in ROM).

  The requirement to provide Installation Information does not include a
requirement to continue to provide support service, warranty, or updates
for a work that has been modified or installed by the recipient, or for
the User Product in which it has been modified or installed.  Access to a
network may be denied when the modification itself materially and
adversely affects the operation of the network or violates the rules and
protocols for communication across the network.

  Corresponding Source conveyed, and Installation Information provided,
in accord with this section must be in a format that is publicly
documented (and with an implementation available to the public in
source code form), and must require no special password or key for
unpacking, reading or copying.

  7. Additional Terms.

  "Additional permissions" are terms that supplement the terms of this
License by making exceptions from one or more of its conditions.
Additional permissions that are applicable to the entire Program shall
be treated as though they were included in this License, to the extent
that they are valid under applicable law.  If additional permissions
apply only to part of the Program, that part may be used separately
under those permissions, but the entire Program remains governed by
this License without regard to the additional permissions.

  When you convey a copy of a covered work, you may at your option
remove any additional permissions from that copy, or from any part of
it.  (Additional permissions may be written to require their own
removal in certain cases when you modify the work.)  You may place
additional permissions on material, added by you to a covered work,
for which you have or can give appropriate copyright permission.

  Notwithstanding any other provision of this License, for material you
add to a covered work, you may (if authorized by the copyright holders of
that material) supplement the terms of this License with terms:

    a) Disclaiming warranty or limiting liability differently from the
    terms of sections 15 and 16 of this License; or

    b) Requiring preservation of specified reasonable legal notices or
    author attributions in that material or in the Appropriate Legal
    Notices displayed by works containing it; or

    c) Prohibiting misrepresentation of the origin of that material, or
    requiring that modified versions of such material be marked in
    reasonable ways as different from the original version; or

    d) Limiting the use for publicity purposes of names of licensors or
    authors of the material; or

    e) Declining to grant rights under trademark law for use of some
    trade names, trademarks, or service marks; or

    f) Requiring indemnification of licensors and authors of that
    material by anyone who conveys the material (or modified versions of
    it) with contractual assumptions of liability to the recipient, for
    any liability that these contractual assumptions directly impose on
    those licensors and authors.

  All other non-permissive additional terms are considered "further
restrictions" within the meaning of section 10.  If the Program as you
received it, or any part of it, contains a notice stating that it is
governed by this License along with a term that is a further
restriction, you may remove that term.  If a license document contains
a further restriction but permits relicensing or conveying under this
License, you may add to a covered work material governed by the terms
of that license document, provided that the further restriction does
not survive such relicensing or conveying.

  If you add terms to a covered work in accord with this section, you
must place, in the relevant source files, a statement of the
additional terms that apply to those files, or a notice indicating
where to find the applicable terms.

  Additional terms, permissive or non-permissive, may be stated in the
form of a separately written license, or stated as exceptions;
the above requirements apply either way.

  8. Termination.

  You may not propagate or modify a covered work except as expressly
provided under this License.  Any attempt otherwise to propagate or
modify it is void, and will automatically terminate your rights under
this License (including any patent licenses granted under the third
paragraph of section 11).

  However, if you cease all violation of this License, then your
license from a particular copyright holder is reinstated (a)
provisionally, unless and until the copyright holder explicitly and
finally terminates your license, and (b) permanently, if the copyright
holder fails to notify you of the violation by some reasonable means
prior to 60 days after the cessation.

  Moreover, your license from a particular copyright holder is
reinstated permanently if the copyright holder notifies you of the
violation by some reasonable means, this is the first time you have
received notice of violation of this License (for any work) from that
copyright holder, and you cure the violation prior to 30 days after
your receipt of the notice.

  Termination of your rights under this section does not terminate the
licenses of parties who have received copies or rights from you under
this License.  If your rights have been terminated and not permanently
reinstated, you do not qualify to receive new licenses for the same
material under section 10.

  9. Acceptance Not Required for Having Copies.

  You are not required to accept this License in order to receive or
run a copy of the Program.  Ancillary propagation of a covered work
occurring solely as a consequence of using peer-to-peer transmission
to receive a copy likewise does not require acceptance.  However,
nothing other than this License grants you permission to propagate or
modify any covered work.  These actions infringe copyright if you do
not accept this License.  Therefore, by modifying or propagating a
covered work, you indicate your acceptance of this License to do so.

  10. Automatic Licensing of Downstream Recipients.

  Each time you convey a covered work, the recipient automatically
receives a license from the original licensors, to run, modify and
propagate that work, subject to this License.  You are not responsible
for enforcing compliance by third parties with this License.

  An "entity transaction" is a transaction transferring control of an
organization, or substantially all assets of one, or subdividing an
organization, or merging organizations.  If propagation of a covered
work results from an entity transaction, each party to that
transaction who receives a copy of the work also receives whatever
licenses to the work the party's predecessor in interest had or could
give under the previous paragraph, plus a right to possession of the
Corresponding Source of the work from the predecessor in interest, if
the predecessor has it or can get it with reasonable efforts.

  You may not impose any further restrictions on the exercise of the
rights granted or affirmed under this License.  For example, you may
not impose a license fee, royalty, or other charge for exercise of
rights granted under this License, and you may not initiate litigation
(including a cross-claim or counterclaim in a lawsuit) alleging that
any patent claim is infringed by making, using, selling, offering for
sale, or importing the Program or any portion of it.

  11. Patents.

  A "contributor" is a copyright holder who authorizes use under this
License of the Program or a work on which the Program is based.  The
work thus licensed is called the contributor's "contributor version".

  A contributor's "essential patent claims" are all patent claims
owned or controlled by the contributor, whether already acquired or
hereafter acquired, that would be infringed by some manner, permitted
by this License, of making, using, or selling its contributor version,
but do not include claims that would be infringed only as a
consequence of further modification of the contributor version.  For
purposes of this definition, "control" includes the right to grant
patent sublicenses in a manner consistent with the requirements of
this License.

  Each contributor grants you a non-exclusive, worldwide, royalty-free
patent license under the contributor's essential patent claims, to
make, use, sell, offer for sale, import and otherwise run, modify and
propagate the contents of its contributor version.

  In the following three paragraphs, a "patent license" is any express
agreement or commitment, however denominated, not to enforce a patent
(such as an express permission to practice a patent or covenant not to
sue for patent infringement).  To "grant" such a patent license to a
party means to make such an agreement or commitment not to enforce a
patent against the party.

  If you convey a covered work, knowingly relying on a patent license,
and the Corresponding Source of the work is not available for anyone
to copy, free of charge and under the terms of this License, through a
publicly available network server or other readily accessible means,
then you must either (1) cause the Corresponding Source to be so
available, or (2) arrange to deprive yourself of the benefit of the
patent license for this particular work, or (3) arrange, in a manner
consistent with the requirements of this License, to extend the patent
license to downstream recipients.  "Knowingly relying" means you have
actual knowledge that, but for the patent license, your conveying the
covered work in a country, or your recipient's use of the covered work
in a country, would infringe one or more identifiable patents in that
country that you have reason to believe are valid.

  If, pursuant to or in connection with a single transaction or
arrangement, you convey, or propagate by procuring conveyance of, a
covered work, and grant a patent license to some of the parties
receiving the covered work authorizing them to use, propagate, modify
or convey a specific copy of the covered work, then the patent license
you grant is automatically extended to all recipients of the covered
work and works based on it.

  A patent license is "discriminatory" if it does not include within
the scope of its coverage, prohibits the exercise of, or is
conditioned on the non-exercise of one or more of the rights that are
specifically granted under this License.  You may not convey a covered
work if you are a party to an arrangement with a third party that is
in the business of distributing software, under which you make payment
to the third party based on the extent of your activity of conveying
the work, and under which the third party grants, to any of the
parties who would receive the covered work from you, a discriminatory
patent license (a) in connection with copies of the covered work
conveyed by you (or copies made from those copies), or (b) primarily
for and in connection with specific products or compilations that
contain the covered work, unless you entered into that arrangement,
or that patent license was granted, prior to 28 March 2007.

  Nothing in this License shall be construed as excluding or limiting
any implied license or other defenses to infringement that may
otherwise be available to you under applicable patent law.

  12. No Surrender of Others' Freedom.

  If conditions are imposed on you (whether by court order, agreement or
otherwise) that contradict the conditions of this License, they do not
excuse you from the conditions of this License.  If you cannot convey a
covered work so as to satisfy simultaneously your obligations under this
License and any other pertinent obligations, then as a consequence you may
not convey it at all.  For example, if you agree to terms that obligate you
to collect a royalty for further conveying from those to whom you convey
the Program, the only way you could satisfy both those terms and this
License would be to refrain entirely from conveying the Program.

  13. Remote Network Interaction; Use with the GNU General Public License.

  Notwithstanding any other provision of this License, if you modify the
Program, your modified version must prominently offer all users
interacting with it remotely through a computer network (if your version
supports such interaction) an opportunity to receive the Corresponding
Source of your version by providing access to the Corresponding Source
from a network server at no charge, through some standard or customary
means of facilitating copying of software.  This Corresponding Source
shall include the Corresponding Source for any work covered by version 3
of the GNU General Public License that is incorporated pursuant to the
following paragraph.

  Notwithstanding any other provision of this License, you have
permission to link or combine any covered work with a work licensed
under version 3 of the GNU General Public License into a single
combined work, and to convey the resulting work.  The terms of this
License will continue to apply to the part which is the covered work,
but the work with which it is combined will remain governed by version
3 of the GNU General Public License.

  14. Revised Versions of this License.

  The Free Software Foundation may publish revised and/or new versions of
the GNU Affero General Public License from time to time.  Such new versions
will be similar in spirit to the present version, but may differ in detail to
address new problems or concerns.

  Each version is given a distinguishing version number.  If the
Program specifies that a certain numbered version of the GNU Affero General
Public License "or any later version" applies to it, you have the
option of following the terms and conditions either of that numbered
version or of any later version published by the Free Software
Foundation.  If the Program does not specify a version number of the
GNU Affero General Public License, you may choose any version ever published
by the Free Software Foundation.

  If the Program specifies that a proxy can decide which future
versions of the GNU Affero General Public License can be used, that proxy's
public statement of acceptance of a version permanently authorizes you
to choose that version for the Program.

  Later license versions may give you additional or different
permissions.  However, no additional obligations are imposed on any
author or copyright holder as a result of your choosing to follow a
later version.

  15. Disclaimer of Warranty.

  THERE IS NO WARRANTY FOR THE PROGRAM, TO THE EXTENT PERMITTED BY
APPLICABLE LAW.  EXCEPT WHEN OTHERWISE STATED IN WRITING THE COPYRIGHT
HOLDERS AND/OR OTHER PARTIES PROVIDE THE PROGRAM "AS IS" WITHOUT WARRANTY
OF ANY KIND, EITHER EXPRESSED OR IMPLIED, INCLUDING, BUT NOT LIMITED TO,
THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
PURPOSE.  THE ENTIRE RISK AS TO THE QUALITY AND PERFORMANCE OF THE PROGRAM
IS WITH YOU.  SHOULD THE PROGRAM PROVE DEFECTIVE, YOU ASSUME THE COST OF
ALL NECESSARY SERVICING, REPAIR OR CORRECTION.

  16. Limitation of Liability.

  IN NO EVENT UNLESS REQUIRED BY APPLICABLE LAW OR AGREED TO IN WRITING
WILL ANY COPYRIGHT HOLDER, OR ANY OTHER PARTY WHO MODIFIES AND/OR CONVEYS
THE PROGRAM AS PERMITTED ABOVE, BE LIABLE TO YOU FOR DAMAGES, INCLUDING ANY
GENERAL, SPECIAL, INCIDENTAL OR CONSEQUENTIAL DAMAGES ARISING OUT OF THE
USE OR INABILITY TO USE THE PROGRAM (INCLUDING BUT NOT LIMITED TO LOSS OF
DATA OR DATA BEING RENDERED INACCURATE OR LOSSES SUSTAINED BY YOU OR THIRD
PARTIES OR A FAILURE OF THE PROGRAM TO OPERATE WITH ANY OTHER PROGRAMS),
EVEN IF SUCH HOLDER OR OTHER PARTY HAS BEEN ADVISED OF THE POSSIBILITY OF
SUCH DAMAGES.

  17. Interpretation of Sections 15 and 16.

  If the disclaimer of warranty and limitation of liability provided
above cannot be given local legal effect according to their terms,
reviewing courts shall apply local law that most closely approximates
an absolute waiver of all civil liability in connection with the
Program, unless a warranty or assumption of liability accompanies a
copy of the Program in return for a fee.

                     END OF TERMS AND CONDITIONS

            How to Apply These Terms to Your New Programs

  If you develop a new program, and you want it to be of the greatest
possible use to the public, the best way to achieve this is to make it
free software which everyone can redistribute and change under these terms.

  To do so, attach the following notices to the program.  It is safest
to attach them to the start of each source file to most effectively
state the exclusion of warranty; and each file should have at least
the "copyright" line and a pointer to where the full notice is found.

    <one line to give the program's name and a brief idea of what it does.>
    Copyright (C) <year>  <name of author>

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU Affero General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU Affero General Public License for more details.

    You should have received a copy of the GNU Affero General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.

Also add information on how to contact you by electronic and paper mail.

  If your software can interact with users remotely through a computer
network, you should also make sure that it provides a way for users to
get its source.  For example, if your program is a web application, its
interface could display a "Source" link that leads users to an archive
of the code.  There are many ways you could offer source, and different
solutions will be better for different programs; see section 13 for the
specific requirements.

  You should also get your employer (if you work as a programmer) or school,
if any, to sign a "copyright disclaimer" for the program, if necessary.
For more information on this, and how to apply and follow the GNU AGPL, see
<https://www.gnu.org/licenses/>.
```
