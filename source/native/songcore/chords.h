#ifndef POCKETTRACKER_SONGCORE_CHORDS_H
#define POCKETTRACKER_SONGCORE_CHORDS_H

// CHD xy: the row's note becomes a chord of four notes. x picks one of the song's sixteen chords
// (Project::chords, the CHORD screen), y lays them out.
//   y 0-3  root position, then inversions: the lowest note up an octave, one step at a time
//          (a triad's 3 is root position an octave up)
//   y 4-7  the same, then drop-2: the second-highest note down an octave
//   y 8-B  the same, then drop-3: the third-highest note down an octave
//   y C-F  the same, then spread: the lowest note down an octave and the highest up an octave
// A triad's fourth note is its lowest an octave up, added after the inversion — so an inversion
// doubles its new bass rather than landing on the octave already there.
// ⚠️ A saved CHD stores the byte, so editing a song chord changes every CHD in the song that uses it.

#include <string>

#include "scales.h"

namespace songcore {

constexpr int CHORD_MAX_NOTES = 4;

// One chord as CHD plays it: up to four intervals above the played note. Plain data, so the audio
// engine can hold a copy (AudioEngine::setChord).
struct ChordShape {
    int count = 1;                            // 1-4; fewer than four are doubled up octaves
    int semitones[CHORD_MAX_NOTES] = {};
};

// A song chord, made safe to play: at most four notes, each 0..CHORD_NOTE_MAX. An empty list is the
// root alone. ⚠️ Song files are untrusted.
inline ChordShape chord_shape(const Chord& c) {
    ChordShape s;
    s.count = 0;
    for (size_t i = 0; i < c.notes.size() && s.count < CHORD_MAX_NOTES; ++i) {
        const int v = c.notes[i];
        s.semitones[s.count++] = v < 0 ? 0 : v > CHORD_NOTE_MAX ? CHORD_NOTE_MAX : v;
    }
    if (s.count == 0) s.count = 1;
    return s;
}

inline ChordShape chord_shape(const ChordPreset& p) {
    ChordShape s;
    s.count = p.count;
    for (int i = 0; i < p.count; ++i) s.semitones[i] = p.semitones[i];
    return s;
}

// A chord reference: (slot << 4) | voicing, slot 0..POOL_CHORDS-1 = bank * 16 + x. A CHD byte is a
// reference into bank 1 as it is; chord_ref (effects.h) adds the bank of CH2, CH3 or CH4.
inline int chord_ref_slot(int value) { return ((value >> 4) % POOL_CHORDS + POOL_CHORDS) % POOL_CHORDS; }

// The chord `value` names in this song. A short pool plays the slot's new-song chord.
inline const Chord* song_chord(const Project& p, int value) {
    const size_t slot = static_cast<size_t>(chord_ref_slot(value));
    return slot < p.chords.size() ? &p.chords[slot] : nullptr;
}

inline ChordShape song_chord_shape(const Project& p, int value) {
    const Chord* c = song_chord(p, value);
    return chord_shape(c ? *c : Chord(chord_ref_slot(value)));
}

// A slot nobody has filled: no name, the root alone (how a new song leaves banks 3 and 4).
inline bool chord_slot_empty(const Chord& c) {
    return c.name.empty() && (c.notes.empty() || (c.notes.size() == 1 && c.notes[0] == 0));
}

inline std::string chord_name(const Project& p, int value) {
    const Chord* c = song_chord(p, value);
    const Chord fallback(chord_ref_slot(value));
    if (!c) c = &fallback;
    static const char HEX[] = "0123456789ABCDEF";
    const int slot = chord_ref_slot(value);
    return c->name.empty() ? std::string("CHORD ") + HEX[slot >> 4] + HEX[slot & 15] : c->name;
}

// ── The presets the NAME row cycles (CHORD_PRESETS, model.h) ─────────────────────────────────────

/** The preset with this exact name, or −1. */
inline int chord_preset_by_name(const std::string& name) {
    for (int i = 0; i < CHORD_PRESET_COUNT; ++i)
        if (name == CHORD_PRESETS[i].name) return i;
    return -1;
}

inline bool chord_matches_preset(const Chord& c, int index) {
    if (index < 0 || index >= CHORD_PRESET_COUNT) return false;
    const ChordPreset& p = CHORD_PRESETS[index];
    if (static_cast<int>(c.notes.size()) != p.count) return false;
    for (int i = 0; i < p.count; ++i)
        if (c.notes[static_cast<size_t>(i)] != p.semitones[i]) return false;
    return true;
}

/** Edited away from the preset it is named after (the `*`). False for a name no preset has. */
inline bool chord_differs_from_its_name(const Chord& c) {
    const int idx = chord_preset_by_name(c.name);
    return idx >= 0 && !chord_matches_preset(c, idx);
}

// The preset the cycle steps from: by name, else by notes, else 0.
inline int chord_preset_cycle_index(const Chord& c) {
    const int idx = chord_preset_by_name(c.name);
    if (idx >= 0) return idx;
    for (int i = 0; i < CHORD_PRESET_COUNT; ++i)
        if (chord_matches_preset(c, i)) return i;
    return 0;
}

/** Name and notes from preset `index`; the id stays. */
inline void chord_apply_preset(Chord& c, int index) {
    if (index < 0 || index >= CHORD_PRESET_COUNT) return;
    const ChordPreset& p = CHORD_PRESETS[index];
    c.name = p.name;
    c.notes.assign(p.semitones, p.semitones + p.count);
}

// An interval's name for the NOTE rows: +3 "b3", +7 "5", +14 "9", +24 "15". Each octave adds 7 to the step.
inline std::string chord_interval_name(int semis) {
    if (semis == 0) return "R";
    if (semis < 0) return "";
    static const char* const ACC[12] = {"", "b", "", "b", "", "", "b", "", "#", "", "b", ""};
    static const int STEP[12] = {1, 2, 2, 3, 3, 4, 5, 5, 5, 6, 7, 7};
    return std::string(ACC[semis % 12]) + std::to_string(STEP[semis % 12] + 7 * (semis / 12));
}

// y's layout, as the hint names it: "INV 2", "DROP-2 INV 1", "SPREAD".
inline const char* chord_layout_name(int value) {
    static const char* const NAMES[16] = {
        "ROOT",   "INV 1",        "INV 2",        "INV 3",
        "DROP-2", "DROP-2 INV 1", "DROP-2 INV 2", "DROP-2 INV 3",
        "DROP-3", "DROP-3 INV 1", "DROP-3 INV 2", "DROP-3 INV 3",
        "SPREAD", "SPREAD INV 1", "SPREAD INV 2", "SPREAD INV 3",
    };
    return NAMES[value & 0x0F];
}

inline void chord_sort(int* v, int n) {
    for (int i = 1; i < n; ++i)
        for (int j = i; j > 0 && v[j - 1] > v[j]; --j) {
            const int t = v[j]; v[j] = v[j - 1]; v[j - 1] = t;
        }
}

// The notes a CHD byte plays with chord `c` (the song's chord x), in semitones from the row's note,
// ascending. Always four: a chord of fewer notes repeats its lowest an octave up, one at a time (a
// triad's fourth is its root an octave up, as before chords were editable).
inline int chord_voicing(const ChordShape& c, int value, int out[CHORD_MAX_NOTES]) {
    const int base = c.count < 1 ? 1 : c.count > CHORD_MAX_NOTES ? CHORD_MAX_NOTES : c.count;
    const int inversion = value & 0x03, layout = (value >> 2) & 0x03;
    for (int i = 0; i < base; ++i) out[i] = c.semitones[i];
    for (int s = 0; s < inversion; ++s) {
        chord_sort(out, base);
        out[0] += 12;
    }
    chord_sort(out, base);
    for (int k = base; k < CHORD_MAX_NOTES; ++k) out[k] = out[k - base] + 12;
    const int n = CHORD_MAX_NOTES;
    if (layout == 1)      out[n - 2] -= 12;
    else if (layout == 2) out[n - 3] -= 12;
    else if (layout == 3) { out[0] -= 12; out[n - 1] += 12; }
    chord_sort(out, n);
    return n;
}

// What a CHD byte plays: the chord exactly as designed, a doubled note kept once. Semitones from the
// row's note, ascending; returns how many. ⚠️ The scale never moves them; it only tunes them.
inline int chord_notes(const ChordShape& c, int value, int out[CHORD_MAX_NOTES]) {
    int voicing[CHORD_MAX_NOTES] = {};
    const int n = chord_voicing(c, value, voicing);
    int count = 0;
    for (int i = 0; i < n; ++i) {
        const int semis = voicing[i];
        bool merged = false;
        for (int k = 0; k < count; ++k) merged |= out[k] == semis;
        if (!merged) out[count++] = semis;
    }
    chord_sort(out, count);
    return count;
}

// SMOOTH: the layout y (0-F) of chord `c` on `root` whose four notes move least, lowest to lowest up to
// highest to highest, from the chord `prevValue` plays on `prevRoot`. A tie keeps the lower y.
inline int smooth_layout(const ChordShape& prev, int prevValue, int prevRoot, const ChordShape& c, int root) {
    int from[CHORD_MAX_NOTES] = {}, to[CHORD_MAX_NOTES] = {};
    chord_voicing(prev, prevValue, from);
    int best = 0, least = -1;
    for (int y = 0; y < 16; ++y) {
        chord_voicing(c, y, to);
        int moved = 0;
        for (int i = 0; i < CHORD_MAX_NOTES; ++i) {
            const int d = (root + to[i]) - (prevRoot + from[i]);
            moved += d < 0 ? -d : d;
        }
        if (least < 0 || moved < least) { least = moved; best = y; }
    }
    return best;
}

// A strum's order: `out[i]` = when note i (ascending) sounds, 0 first. ARC's x: 0 up, 1 down, 2 up and
// down by turns (`pass` counts the track's strums so far), 3 shuffled — `roll(k)` returns 0..k-1.
template <typename Roll>
inline void strum_order(int mode, int n, int pass, Roll roll, int out[CHORD_MAX_NOTES]) {
    if (mode == 2) mode = pass & 1;
    for (int i = 0; i < n; ++i) out[i] = mode == 1 ? n - 1 - i : i;
    if (mode == 3)
        for (int i = n - 1; i > 0; --i) {
            const int j = roll(i + 1);
            const int t = out[i]; out[i] = out[j]; out[j] = t;
        }
}

}  // namespace songcore

#endif  // POCKETTRACKER_SONGCORE_CHORDS_H
