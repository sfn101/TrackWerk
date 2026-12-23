# Synth gap report (2026-12-07)

Every instrument TrackWerk has (**built**) or plans (**planned**, from `specs/synth-candidates-2026-12.md`),
grouped by type, then the sounds and genres that none of them can make well, with the lightest good fill.
Besides the synths, TrackWerk plays samples, SoundFonts (SF2) and Sample Granular. A tracker's own answer to
a realistic acoustic sound is a good sample, so a few gaps are best filled with free sample sets, not synths.

2026-12-23: JV, RD and CM are dropped; D500, JX10, YM2151 and OPLL go to the Lab's EXTRA SYNTHS; YM2612 and OPL3 stay.

## What we have, by type

| Type | Built | Planned |
|---|---|---|
| **Analogue / subtractive** | P VCF, P VIRTUAL ANALOG, Braids CSAW, SAW/SQUARE, SUB, SYNC and TRIPLE models, S SUPER SAW, S HARD SYNC, DCO POLY (Juno), MD (Minimoog) | Pico OB or mda JX10 (shoot-out), Pico J6 (Juno-60) |
| **Bass** | ACID BOX, REESE BASS, MD, Braids SUB models | Open303, 808 BASS, Plaits Alt UNDERTOW |
| **FM / phase** | P DX BANK A–C, P FM, P PHASE DIST, Braids FM / FEEDBACK FM / CHAOTIC FM, R FM, S PHASE FM, DX7 | DX7 upgrades (Mark I, OPL, operator editing) |
| **Wavetable / vector / additive** | P WAVETABLE, P WAVE TERRAIN, P ADDITIVE, P WAVESHAPER, Braids WAVETABLES / MAP / LINE / PARAPHONIC / HARMONICS, S VECTOR, S ADDITIVE TILT, S WAVEFOLD, SP ADDITIVE, SP MORPH | Pico VS (Prophet VS), your own wavetables, PADsynth, Plaits Alt SCANNED and PHASE FLOCK |
| **Chips** | P CHIPTUNE, SID CHIP, Braids TOY | Game Boy, NES, AY-3-8910, SN76489, ymfm (YM2612, YM2151, OPL2/3, OPLL) |
| **Plucked, bowed, blown, struck (physical models)** | P STRING, P MODAL, Braids PLUCKED / BOWED / BLOWN / FLUTED / STRUCK BELL, Rings (6), Elements (16), S KARPLUS NYLON, S BOWED COMB, S RING BANK, S ORBIT BELLS | STK: sax, clarinet, flute, marimba/vibes, sitar, mandolin, brass, shakers |
| **Keys** | DX7 electric pianos | mda ePiano, mda Piano, STK Wurley, Pico YC organ, ToneWerk clavinet, Pico MT (Mellotron), Pico RD (ROM) |
| **Strings, ensembles, pads** | P STRING MACHINE, P CHORD, Elements chords, G CHORD SWARM | Pico SM (Solina), PADsynth, Mellotron strings |
| **Voice** | P SPEECH, Braids VOSIM / VOWEL / VOWEL FOF, S FORMANT VOWEL, G FORMANT GRAINS, FORMANT CHOIR, FROGGY (sings words), CROAKER | MONK vocal |
| **Drums and percussion** | P KICK / SNARE / HI HAT, Braids KICK / SNARE / CYMBAL / STRUCK DRUM, Drumlab (samples) | Plaits Alt ANALOG CLAP and ANALOG PERCUSSION, STK shakers, SOPHIE metallic, the drum kit instrument |
| **Noise, texture, granular** | P NOISE / PARTICLES / GRAINS, Braids noise models, G clouds (8), SP FREEZE, Sample Granular | — |
| **Sound design / FX** | DUB SIREN, S GRAVITY (3), S OCTAVE ORBIT, Braids QUESTION MARK | MME cross-modulation (ring mod, folding, vocoder) |
| **Workstations (ROM)** | — | Pico M1, JV-880, D5 (D-50), CM-32L; D500 (D-50 without ROM) |

The electronic side is very well covered: analogue, FM, wavetable, chips, pads, textures, bass. The gaps are
on the acoustic and band side, plus one modern electronic sound.

## What we can't make well

| # | Missing | Genres that need it | Why we can't today |
|---|---|---|---|
| 1 | **Electric guitar** (clean, crunch, distorted power chords) and **electric bass** | Rock, metal, punk, funk, pop, blues, game OSTs | The plucked models are acoustic: no pickup, no amp, no power-chord grit. |
| 2 | **A real grand piano** for everyone | Pop, ballad, jazz, classical, lo-fi | mda Piano is thin, and the good RD needs a ROM. |
| 3 | **Orchestral sections** (string section, brass section, woodwinds, timpani, choir "aah") | Film, game, orchestral, epic | Physical models play one instrument; a section of 16 violins needs samples. |
| 4 | **Church pipe organ** | Classical, gothic, horror, darkwave, game | Pico YC is a combo/home organ (Hammond, Vox, Farfisa), not pipes. |
| 5 | **Free reeds:** accordion, harmonica, harmonium, bandoneon | Tango, French musette, folk, blues, Balkan, Indian | No reed model fits. STK's sax and clarinet are tube reeds. |
| 6 | **Modern wavetable bass** (warped tables, growl, neuro, wobble) | Dubstep, drum & bass, neuro, future bass | P WAVETABLE morphs fixed tables but has no warp modes (bend, sync, FM, mirror) and no user tables yet. |
| 7 | **Real acoustic and world instruments as recorded** (upright bass, harp, koto, tabla, steel pan, banjo) | Jazz, world, folk, cinematic | The models get close, but players often want the real recording. |

## Fill options: lightest that sounds best

| # | Fill | Source, licence | Cost | Tracker fit |
|---|---|---|---|---|
| 1 | **E.GUITAR and E.BASS:** STK's **Guitar** model (strings with body coupling and feedback, which the STK electric guitar example uses with soft clipping), with a pickup tone, amp drive and cabinet stage of our own. Power chords from `CHD`. | STK, MIT-style. Already on the list: add Guitar and StifKarp to the STK item. | Very light (a few delay lines per string). | Plays riffs from a phrase. Feedback and palm mute map to macros. |
| 2 | **GRAND PIANO:** Salamander Grand Piano (Yamaha C5, 16 velocity layers), cut down to a light version (fewer layers, 16-bit) as an optional download. | CC-BY 3.0, credit to Alexander Holm. | No CPU beyond sample playback. Tens of MB once trimmed. | A sample instrument the app already plays. |
| 3 | **ORCHESTRA:** a sample set from **VSCO 2 CE** (we already use its strings and violin, CC0) and **VCSL**, the Versilian Community Sample Library (CC0, keys, strings, winds, percussion, world). Trimmed as an optional download. | CC0 | Sample playback only. | SF2 / sample instruments, which trackers are built around. |
| 4 | **PIPE ORGAN:** **Aeolus** by Fons Adriaensen, a synthesised (not sampled) pipe organ: each rank built additively with its chiff and tuning. Only its pipe and rank code, as aeolus_plugin did. | GPL-3+ | Moderate: ranks are wavetables made once, then played. Mixtures cost more voices. | Stops as controls; a rank per instrument. |
| 5 | **ACCORDION / HARMONICA:** a small model of our own, beating reed pairs (musette) through a formant body, plus VCSL's recordings for realism. | Ours + CC0 | Very light. | Bellows as a macro, chords from `CHD`. |
| 6 | **WARP WAVETABLE:** extend the planned own-wavetables item with warp modes (bend, sync, FM from a second oscillator, mirror) and two oscillators. Our own code, on P WAVETABLE's tables. | Ours | Light. Code we write, no new engine. | Growls driven by MOD and the XY pad. |
| 7 | **WORLD AND ACOUSTIC SAMPLES:** VCSL's world and acoustic instruments in the same optional sample pack as 3. | CC0 | Sample playback only. | Sample instruments. |

## Suggested order

1. **E.GUITAR / E.BASS** (STK Guitar): the biggest missing genre group, almost free in CPU, and the STK item is already planned.
2. **WARP WAVETABLE:** extends an item already planned; brings dubstep and drum & bass.
3. **The CC0 sample pack** (VSCO 2 CE + VCSL + a light Salamander): orchestra, piano and world in one download, no CPU.
4. **PIPE ORGAN** (Aeolus).
5. **ACCORDION / HARMONICA** (our small model).

## Not gaps (checked)

Synthwave, trance, techno, house, ambient, lo-fi, chiptune (after the planned chips), hip-hop/trap (808,
Plaits drums), acid, dub, West Coast (wavefold, LPG), bells and gamelan (modal), theremin (sine + glide),
vocoder (MME), choir pads (FORMANT CHOIR, MONK, Mellotron).
