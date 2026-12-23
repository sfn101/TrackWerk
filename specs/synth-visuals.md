# Synth visuals

Agreed with the owner on 2026-12-06. Built first in the Synth Lab; the Advanced Synth Studio takes the same code later.

## Goal

Pictures that help shape a sound, like the screens of Vital, Surge or a Minimoog plugin: a big live animation of the synth, and small pictures of each envelope, filter and shape next to the knobs that change them. Only pictures that help sound design: nothing for decoration only.

## What is drawn

### The big animation

At the top of the Lab's Synth tab, full width, 620 × 150 app pixels. It scrolls away with the page and comes back when you scroll up.

Unique designs:

| Synth | Picture |
|---|---|
| S GRAVITY BOUNCE, S ORBIT BELLS, S GRAVITY RAIN | a **strike field**: every bell you hear is a dot where it sounded (time runs to the left, 4 s across), as high as its pitch, as big as it was struck, with a tail that fades exactly as that bell rings out (its own decay); one colour per note held. On the left, small, the scene making the strikes: one ball per voice at the engine's height, one body per voice at its orbit phase, or each voice's 1-3 rain streams with ripples where drops land. The engine has 4 bells per note, so at most 4 tails ring at once per note, as in the sound |
| FROGGY, CROAKER | the app's frog stage, as it is |
| DUB SIREN | the pitch the engine plays now (LFO and sweep, in octaves from the note), traced over time |
| FM SYSEX | the six operators as boxes, brightness from the sound's level |
| ACID BOX | the filter's curve at the engine's cutoff now, as its envelope sweeps it, over the live wave |
| MD MINI | three oscillator waves feeding a filter curve |
| SID CHIP | the wave as pixel steps |
| SP FREEZE | a frozen bar field |

Family designs for the rest: Granular each voice's 16 grain heads from the engine (across: how far through its window; up: its pitch against the note; size: the window's level), Spectral moving bars, Rings and Elements a vibrating string or plate, Plaits, Braids, Studio and the others the live wave with the macro positions.

### The small pictures

150 × 60 app pixels each, drawn the same way on every synth, next to the knobs they belong to:

1. **Envelope:** attack, hold or decay, sustain and release as a filled shape. A dot runs along it while a note plays.
2. **Filter:** the response curve (LP, HP, BP), cutoff and the resonance peak.
3. **LFO:** two cycles of the shape, with a phase dot.
4. **Oscillator wave:** one cycle of the chosen shape.
5. **Drive / shaper:** the input-to-output curve.

A group of knobs that fits none of these gets no picture.

On the **Instrument** tab: the filter picture by the filter sliders, and an envelope or LFO picture by each of the four MODS.

### The XY pad

On the Synth tab, by the macro knobs, for every synth with at least two macros: X is macro A, Y macro B. Drawn with the app's own XY pad code (Studio's synth page uses the same function). In the Lab it moves with the mouse, or with A held and the D-pad; the knobs and the dot follow each other.

## Live

Every picture follows the real values: the knobs, the macros, the MODS' timing from each note's start, and the sound itself (the master waveform the app already copies for its scopes). The gravity, orbit and rain scenes, the granular clouds, DUB SIREN and ACID BOX draw the engine itself: after each piece a voice renders, the audio thread publishes that voice's values (`studio::SynthVisual`, through a lock-free `SeqPublisher` per voice in `AudioEngine`, only while a screen asks with `studioVisualTap`), and the picture draws one figure per voice sounding. Reading the values never changes the sound. FM SYSEX, the strings and plates and the others still follow the master wave: their engines (Plaits' DX, Rings, Elements) keep their state inside the vendored code, which isn't changed for a picture.

## How a synth names its pictures

Each control has a **role** (envelope attack, decay, sustain, release, hold; filter cutoff, resonance, type; LFO rate, shape; wave shape; drive). A group of controls makes the picture its roles call for. Macros have roles too (MD's Cutoff, Emphasis, Contour). Folder synths declare roles in their `synth.h`; built-in synths get them from a table of their control names in `synth.cpp`.

## Performance

- Drawn on the UI thread with the app's canvas code, at most 30 times a second. The audio thread's only new work is copying about 200 bytes per voice per piece, and only while the picture is shown.
- About 1 ms of drawing per frame on a PC; the Lab's top bar shows the visuals' time.
- A **Visuals** setting in the Lab's Settings: on by default on PC and Android, off on the small Linux handhelds until its cost is measured there. Off: nothing is drawn.

## Controls

Gamepad first: nothing is dragged. The pictures only show what the knobs do.

## Code

- `native/ui/synth_visuals.{h,cpp}`: the small pictures, the big animation and the XY pad, drawn on a `Canvas` at any position.
- `native/studio/synth_controls.h`: control roles.
- The Lab draws them on its own `Canvas` (640 × 480), packs them there and shows each part as an image.

## Platforms and files

No file format change. The Lab is Windows-only; the shared code compiles on every platform with the app.

## Out of scope

- Dragging in the pictures.
- The Advanced Synth Studio itself, and its Visuals setting (same defaults there).
- Per-model animations beyond the table above.

## Help

The Lab adds no SELECT help. Its tooltips name each picture. When the pictures reach the Advanced Studio, its help and the manual describe them and the Visuals setting.
