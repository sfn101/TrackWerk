# CLEAN DUPS: merge duplicate phrases and chains

Written 2026-12-20 from the roadmap item (planned 2026-12-03). Decisions made here by the spec writer, open to the
user's review.

## Goal

Long songs end up with many identical phrases and chains (copies made with L+B+A and never changed). Merge them so the
pools have room again, and the song sounds exactly the same.

## Controls

- **PROJECT > COMPACT** gains a third button: `SEQ`, `INST`, **`DUPS`**. A on DUPS. No new combo.
- First it counts, then a confirm box says what it will do, for example `MERGE: 12 PHRASES, 3 CHAINS`, with A to merge
  and B to cancel. Nothing to merge: `NO DUPLICATES`.

## What merges

1. **Phrases** whose 16 steps match exactly (note, volume, instrument, all FX columns' commands and values, and a
   command's on/off switch) merge into the lowest-numbered copy. Every chain row that used a duplicate is pointed to
   it; the chain row's transpose stays. Then the duplicates are emptied as COMPACT SEQ does.
2. Then **chains** naming the same phrases with the same transposes, row for row, merge the same way, and the song
   cells are pointed to the lowest-numbered copy.

## What never merges (the song must sound the same)

- A phrase with `PRB` or `NTH` anywhere: their draws and pass counts use the phrase's own number (`effects.h`
  `prb_salt`, `scheduler.cpp` `phrasePasses`).
- `CHA`, `RND` and `RNL` phrases DO merge: their draws come from the track's random stream (`scheduler.cpp`
  `rng_int`), not from the phrase number. Checked when built.
- A chain whose phrases didn't merge stays as it is.
- A phrase or chain that a `HOP`/`THO` target, the LIVE queue or the cursor's open screen refers to by number keeps
  its number (it is the lowest copy, or it is left out).

## Undo

*(default)* "Open screen" means the phrase and chain last opened (`currentPhrase`, `currentChain`): a duplicate among
them is left alone. Factory-empty phrases and chains without a phrase are not counted.

COMPACT DUPS is one step of the song undo (`ui/sequence_history.h`: the grid, chains and phrases), so SELECT+UP on
SONG brings everything back. If the history can't hold it, the confirm box adds `SAVE FIRST?` as the other COMPACT
buttons do.

## Screens

PROJECT only. The status line after: `MERGED 12 PHRASES, 3 CHAINS`.

## File format and version

None. Fewer used phrases and chains, same format.

## Platforms

Pure song data, same on every platform. Comparing 256 phrases (or 2048 with `phrase-chain-banks.md`) is a hash per
phrase, well under a second on a handheld.

## Real time

Edits the song like COMPACT SEQ: on the UI thread, with the same song hand-off to the engine.

## Owns / doesn't own

- Owns the DUPS button. `phrase-chain-banks.md` makes the counts and messages three-digit ids; this spec doesn't
  change.

## Help

- SELECT help for PROJECT > COMPACT names DUPS and what never merges.
- Manual: the COMPACT section gains DUPS.

## Tests

- Host check: render a song before and after DUPS and compare the audio bit for bit, on songs with PRB, NTH, CHA, CHD,
  HOP and transposed chain rows.
- Counts: a song with 3 copies of a phrase reports 2 merged.
- Undo restores the exact grid, chains and phrases.

## Out of scope

- Merging phrases that differ only in volume or instrument (that changes the sound); merging tables or instruments.
