# Built-in sounds: build notes (Synth Lab)

What was built from `specs/built-in-sounds.md` in the Synth Lab, the numbers for the shoot-out, and what the move into the
app needs. Built 2026-12-08.

## Trying it

1. `powershell -ExecutionPolicy Bypass -File source/synthlab/sounds/install-sounds.ps1` copies the three indexes from
   `source/synthlab/sounds/` and the banks from `H:\Semple Packs\sfzs` (copied, never moved) into
   `Documents\TrackWerk\Sounds\Built-in`. The banks are never in git (`sounds/.gitignore`).
2. Run the Lab. The list on the left starts with SAMPLED: REAL INSTRUMENTS (the built-in sounds, with their count) and
   SOUNDFONT FILE, then the synths. REAL INSTRUMENTS opens its 8 categories on the Sound tab; a category, its sounds.
3. `synthlab --sound-report <file>` writes the numbers below; `--shot-sounds <folder>` draws the Sound tab in a hidden
   window (loading, loaded, missing bank, SOUNDFONT FILE). The Lab's log of skipped index lines is
   `Documents\TrackWerk\SynthLab\sounds-log.txt`.

## The banks

Measured with `--sound-report` on the owner's desktop. Load = one preset cut out of the bank and parsed, as the app's
worker does it (`sf_build_trimmed_font` + `tsf_load_memory`); SF3 decodes its Ogg samples there. Memory = the process's
private bytes while one sound is loaded; heap reuse makes the small values read low, so take the averages as rough.

| Bank | Tag | Size | Presets | Curated | Load avg / slowest | Memory avg / most |
|---|---|---|---|---|---|---|
| FF14 (`FF14-c3c6-fixed.sf2`) | FF14 | 13.2 MB | 28 | 27 | 1 ms / 3 ms | 0.24 MB / 2.9 MB (Grand Piano) |
| GeneralUser GS 2.0.3 (`GeneralUser-GS.sf2`) | GU | 30.8 MB | 287 | 164 | 2 ms / 9 ms | 0.49 MB / 4.5 MB (Full Orchestra) |
| MS Basic 2.0.0 (`MS_Basic-v2.0.0.sf3`) | MSB | 38.1 MB | 309 | 161 | 48 ms / 928 ms (Honky-Tonk Piano) | 4.0 MB / 96 MB (Mellow Grand Piano) |

Every curated sound of every bank loads (0 failed). Each bank also has its All patches entry.

- **The MS Basic pianos are the cost to watch.** Decoded, one grand piano holds about 96 MB and takes 0.9 s here: on a
  handheld that is several seconds and a large share of its memory. SF2 banks hold their samples as they are (GU's
  largest sound 4.5 MB). The Lab shows LOADING and the old sound plays meanwhile; the audio thread never waits.
- **MuseScore General was dropped** after the first listen: it has the same preset list as MS Basic (the newer
  MuseScore 4 bank) and sounded the same, so only MS Basic stays.

## Curation

Nobody could listen during the build, so the indexes are curated by name, General MIDI role and the banks' own
documentation (GeneralUser's README and LICENSE; MS Basic's preset names). Each index says so at its top.

- **Left out as weak or niche by GM role:** 15 Dulcimer, 31 Guitar Harmonics, 37 Slap Bass 2 (a second slap), 76 Bottle
  Blow, 82 Calliope, 83 Chiff, 84 Charang, 101 Goblin, 102 Echo Drops, 103 Star Theme, 112 Tinker Bell, 118 Synth Drum,
  120 Fret Noise, 121 Breath Noise, 124 Telephone, 127 Gun Shot.
- **Left out as duplicates:** GU's `noVel` and `Mono` copies and its bank 120 (the bank 128 kits again); MS Basic's
  `Expr.` copies (they follow CC11 expression, which TrackWerk does not send).
- **Added beyond GM:** each bank's useful variations: GU's Ukulele, Mandolin, 12-String, Funk and Wah guitars, Acid, FM,
  Techno and Pulse basses, Full Orchestra, Solo French Horn, Tin Whistle, Rain, Thunder…; MS Basic's string
  sections (Violins, Violas, Celli, Basses: fast, slow, pizzicato), Temple Blocks and the marching kit.
- **FF14** is in GM numbering, so its sounds sort with the others; its Fiddle (preset 45) sorts with the fiddles (order
  110). 0:31 "Special" is left out: its role can't be told from the name. All patches keeps it.
- All macros start at 128 (as the bank plays it): without listening there was no reason to move one.

## How it works, and where it differs from the spec

- **Index:** `group | name | bank:preset | A B C [| order]`, plus `tag | GU`. The optional order is the GM program a sound
  sorts as; the parser range-checks every field against the bank's real preset list (`sf_read_preset_list`), and a bad
  line is skipped and logged. Indexes over 1 MB or 2000 sounds are cut off.
- **Order in a group:** GM program, then the bank's variation number (main sounds before GS variations), then the name,
  then the bank (by file name). Drum kits sort after every program. The check proves the same sound from every bank sits
  together.
- **Bank tags:** as in the spec, the first bank (by file name) shows the bare name, the others "Name · TAG". The tooltip
  names the bank file and the preset's own name. The instrument's name is "Name TAG" (ASCII), so A and B tell apart.
- **A Tone differs from the spec:** the spec named the SoundFont filter cutoff override, but `SFOverrides::filterCut` and
  `filterRes` are stored and never read by the engine. A SoundFont voice does run through the instrument's own filter
  (`engine-mix.cpp`), so Tone moves that: 128 = off, lower closes a low-pass (darker), higher opens a high-pass up to 0x96
  (thinner). RES is the instrument's RES.
- **B Attack, C Release:** the ADSR overrides, which are absolute times (`tsf_ovr_to_secs`), not scales. 128 = the bank's
  own (-1); lower = 1–18 ms attack, 2–160 ms release; higher = 53 ms–5 s attack, 0.2–7 s release.
  A loaded sound keeps the last override it was given, so a knob moved back to "bank" reloads the sound (`apply_sound`
  with `fresh`). The app has the same flaw on INSTRUMENT (ATK/DEC/SUS/REL back to `--` keeps the old value until the
  sound is loaded again).
- **Velocity response** is listed as a hidden knob in the spec, but the instrument has no such field; left out.
- **Saving:** `/@sounds/<bank file>` (`media_path.h`: `BUILTIN_SOUNDS_PREFIX`, `builtin_sound_name_ok`,
  `builtin_sound_bank`). Every SoundFont path already goes through `resolve_media_path`, which now maps the reference to
  `<app folder>/Sounds/Built-in/<bank>`; a name with a path in it, a drive, a leading dot, control characters or another
  extension opens nothing. A `.pti` keeps the reference (`apply_instrument_preset`), not the path it opened on. The macro
  positions are not stored: they are read back from the filter and override values (`macros_of`), exactly.
- **Loading** goes through the host's worker (`request_sf_preset` / `poll_sf_load`), for built-in sounds and SOUNDFONT
  FILE alike; the Lab's SOUNDFONT FILE uses that path rather than the synchronous `load_soundfont`, the only change from
  the app's classic way.

## REAL INSTRUMENTS: one entry, and its pictures

- **One entry.** After the first listen the 8 groups left the synth list: REAL INSTRUMENTS is one entry at its top
  (with SOUNDFONT FILE, picked the classic way), and opens its categories on the Sound tab. A line over the list says
  REAL INSTRUMENTS > category; < CATEGORIES, or the entry picked again, goes back. The sound playing is on the line
  above (name, bank, preset).
- **Pictures, the synths' own** (`ui/synth_visuals`, no new drawing code): the live wave of what plays, beside the list
  (`draw_scene`'s plain wave design, macros A, B, C as bars), so Tone visibly smooths or thins it; AMP, the volume
  envelope from Attack, Release and the hidden DEC and SUS, with the playing note's dot; TONE, the filter curve Tone
  and RES set (off at 128, low-pass below, high-pass above). `sound_pictures` turns the instrument into all three,
  for the page and for `--check`.
- **The bank's own times are not drawn:** an envelope part left at "bank" is drawn as a typical shape (the tooltip says
  so). tsf keeps the loaded regions private to the audio thread; reading them would need an engine call.
- **Cost:** the three pictures take 0.16 ms a frame in `--check` (budget 1 ms); the Lab showed 0.26 ms for every
  picture on screen with a note held.

## SoundFont modulators (the quiet MS Basic pianos)

The MS Basic pianos played almost mute: C4 at velocity 100 peaked at -24 dB (RMS -42 dB) on the Grand Piano, against
-6.7 dB (RMS -20 dB) on GeneralUser's. Trimming was not the cause (the whole bank played the same). The bank sets a
low-pass at about 300 Hz on each piano zone (initialFilterFc 6237 cents, modEnvToFilterFc -2350) and opens it with a
preset modulator, velocity to modEnvToFilterFc (+10000 cents), plus key number to cutoff and to the release times.
tsf, the SoundFont player TrackWerk uses, ignored every modulator, so the filter stayed shut. A SoundFont player is
expected to apply them (FluidSynth does), so the fix is ours, in `native/vendor/tsf/tsf.h` (marked `TrackWerk:`), for
every SoundFont in the app and the Lab:

- Each region keeps up to 8 of its zone's modulators whose sources are fixed for a note (none, velocity, key number),
  on the destinations that matter (cutoff, Q, the envelope and LFO depths, attenuation, pan, tuning, envelope
  times). They are applied to the voice's own copy of the region at note-on.
- Skipped: MIDI-controller sources (TrackWerk sends its own CC, wheel and pressure), and the two velocity defaults
  (velocity to attenuation is tsf's own curve; velocity to cutoff tsf never applied), so banks without modulators,
  and every test fixture, play exactly as before.
- After: MS Basic Grand Piano -4.2 dB peak, RMS -21.8 dB; its other pianos -2.6 to -7.5 dB. GeneralUser and FF14 are
  unchanged. `--check` proves it on a made-up bank whose tone only a velocity modulator lets through.
- `synthlab --sf-compare <folder> <bank> <bank:preset>...` renders C4 at velocity 100 for 2 s from the trimmed and the
  whole bank and writes the levels and WAVs.

## For the move into the app

- **Licences** (`docs/licenses/THIRD-PARTY-NOTICES.md`, only for the banks that ship):
  - MS Basic: MIT (MuseScore). Copy the licence text that comes with the bank's release.
  - GeneralUser GS 2.0.3: its own licence (`GeneralUser-GS/documentation/LICENSE.txt` in the owner's copy): free use in
    music and in software, modifying and repackaging allowed; please don't hotlink the author's downloads. Credit
    S. Christian Collins.
  - FF14: CC0, the owner's own bank from CC0 sources (not taken from the game). A credit line is enough.
- **App code still to reach:** COLLECT (`project_actions.cpp`) and the source credits (`source_credits.cpp`) skip only
  `/@mutable/`; a `/@sounds/` instrument must be skipped too (the bank ships with the app, it is never copied into a
  song folder). The Studio's built-in sounds screen, the SELECT help (`studio_help.cpp`), the manual section and the
  picker's info text, as the spec's Help section lists.
- **Two instruments on one sound** share one loaded slot (the engine's de-dup), so their envelope overrides are applied
  to the same regions in turn. Pre-existing; worth fixing before the Studio offers A/B-style comparisons.
- **Files upstream can't read fully:** a song with `/@sounds/` opens in upstream TrackWerk with that instrument silent
  (an unresolvable path), nothing worse.
