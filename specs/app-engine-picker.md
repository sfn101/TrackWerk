# The app's Studio: multi-engine synths and the engine picker

Written 2026-12-23 (no grill-me, by the owner's request). It brings the Synth Lab's grouping, built and pushed on `synth-lab` (`f0f1db00`), into the app's Studio. The choices marked *(default)* were made here and can be changed. It owns the app side of `plaits-braids.md` (the "Waiting for the app" part of `synth-lab-to-app.md` items 8, 8b and 8c).

## Goal

The app's model picker lists every engine as its own synth (`native/ui/studio_synth.cpp:306-326`), so PLAITS' 24 engines, BRAIDS' 48 shapes and the other families crowd the purpose tabs. As in the Lab: each multi-engine synth is **one** entry in a **MULTI-ENGINE** group, and its engine is picked inside the synth, sorted by type and lightest CPU first.

## The multi-engine synths

The Lab's `kMerged` (`synthlab/main.cpp:392`): PLAITS (ENGINE, 0-23), BRAIDS (SHAPE, 24-71), RINGS (RESONATOR, 72-77), ELEMENTS (MODEL, 78-93), GRANULAR (CLOUD, 94-101), STUDIO (ENGINE, 102-…), GRAVITY (SCENE), SPECTRAL (ENGINE). The list, the names of their pickers and their engine order move to shared code (below); the Lab uses that same table, so the two never disagree.

## Controls and screens

- **The model picker** (A on the Synth Model row, `studio_synth.cpp:469-533`): the group rail is full today (`kStudioSynthTabs = 12`, `studio_synth_picker.h:71`: Sample Granular + 11 groups), so it grows to 13. A new first synth group, **MULTI-ENGINE**, with one entry per multi-engine synth and the info line `kMultiEngineInfo` (`synth_groups.h`). The purpose groups after it no longer list those synths' engines. Left/Right change group, Up/Down move, releasing A picks, as today.
- **Picking a multi-engine synth** loads its home engine (the Lab's choice; an extra engine is never the home engine), then the preset picker opens on that engine, as today.
- **ENGINE row** (named SHAPE, RESONATOR, MODEL, CLOUD or SCENE per synth): a new row right under Synth Model, shown only for a multi-engine synth. A + Left/Right steps one engine; A opens the full list grouped by type with headers (virtual analog, FM, wavetable…) and lightest first inside each type, with each engine's CPU tier (LIGHT / MID / HEAVY, *(default)*). Changing the engine loads that engine's first preset (`plaits-braids.md`: each engine's macros mean different things).
- The rows below shift down by one on a multi-engine synth; the Studio page keeps its paging (R + Left/Right).
- Added extra engines (`extra-synths.md`) appear in their synth's ENGINE list with their `+`; extra engines not added are left out.

## Code

- **Shared table** in `native/studio/synth_groups.h`: for each multi-engine synth its name, picker name, home model and its engines in display order, with each engine's CPU tier. Plain data, `inline constexpr`, no allocation. The Lab's `kMerged`, `merged_of`, `merged_name`, `engines_of` read this table instead of their own copies.
- **CPU tiers:** the Lab measures CPU at run time (`measure_cpu`, `gCpu`). A new `synthlab --cpu-table` prints the tiers as C lines (silent, offline, no window), pasted once into `synth_groups.h`; run it again when an engine changes. The display order inside each type follows the same measure.
- App: `studio_synth_model_groups` builds the MULTI-ENGINE group from the table and skips member engines in the purpose groups; the Studio page adds the ENGINE row and its list (`studio_view.cpp:598+` page, `:761+` picker drawing).

## Decisions made while building *(default)*

- **Tiers** are the cost of one voice relative to P VIRTUAL ANALOG on the same computer, so a slow or busy one prints the same: LIGHT under 2.2 times, MID under 3.5 times, HEAVY above (the measured costs have gaps there, so runs agree).
- **Choosing the synth already in use** in the model picker keeps its engine; any other multi-engine synth loads its home engine.
- **A + Left/Right on Synth Model** counts a multi-engine synth as one step.
- **The list** shows the engine's description, its place (3 / 16) and CURRENT; A + Up/Down moves a page. A returns to the engine row, not to the presets.
- **The engine row** stops at the first and last engine. Its row number (`kStudioEngineRow`) is out of the 0-6 range, so every other row keeps its number.
- **On screen** the row takes the lower half of the Synth Model card, so the cards below keep their places and the page its height.
- **An extra engine in a song** still belongs to its synth: the row shows it, and stepping goes to the offered engines.
- **One filter** decides what is offered: `studio_synth_offered` (`studio_synth.cpp`). `extra-synths.md` adds the user's list there.

## File format and platforms

- No format change: an instrument still saves its engine's own model number in `sampleFilePath` (`/@mutable/…`, `native/studio/synth.cpp:555-557`). Every song made before this sounds the same and opens on its engine.
- Shared UI code: the same on every platform. The new row and list fit 4:3 and wide mode; the list scrolls like the model picker.

## Out of scope

- The XY pad assignment as instrument fields (Advanced Synth Studio, `studio-redesign.md`).
- Live CPU numbers in the app (the engine profiler, `engine-profiler.md`, owns those).
- Searching engines by name in the app's picker.

## Help

- `native/ui/studio_help.cpp`: the MULTI-ENGINE group, and the ENGINE row (and its other names) with its controls.
- `native/ui/help_text.h`: nothing new beyond the Studio topic.
- `docs/manual-en.md`, "Appendix: Studio" (:3731): a "Multi-engine synths" part (the list of 8, how to pick an engine, that changing it loads its first preset, the CPU tiers).

## Tests

- A host check: every model number belongs to exactly one place: one multi-engine synth or one purpose group. It fails if an engine is in two places or none. Being an extra is a flag on top (`extra-synths.md`): an extra engine of PLAITS is still PLAITS'.
- Goldens unchanged: no sound changes.
- By hand on Windows: pick PLAITS, step ENGINE through FM engines, open the list, pick one; save, reload, it opens on that engine.
