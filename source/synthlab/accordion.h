#pragma once
// The accessible accordion's chords (specs/accessible-accordion.md): the in-key 12-chord grid, its
// Colour, chord names and voice leading. Pure logic, no SDL, so --check can test it without keys.

#include <string>
#include <vector>

namespace lab {

// A chord: its root's pitch class and its intervals above the root, ascending (0 first).
struct Chord {
    int root = 0;
    std::vector<int> iv;
    bool flat = false;      // name the root with a flat (Bb, not A#)
    bool borrowed = false;  // the grid's 12th chord, from outside the scale (bVII, or V major in minor)
};

// The 7-note scale whose degrees build the chords: the scale itself, or for pentatonic, blues and
// chromatic, its parent major or minor.
std::vector<int> chord_scale(const std::vector<int>& steps);
// Grid chord `row` (0 bottom: sevenths, 1 home, 2 top) x `col` (0..3, the c2..c5 finger columns) of
// `steps` (any scale) in `key`. `colour`: add9 on major and minor chords, sus4 on V and V7.
Chord grid_chord(const std::vector<int>& steps, int key, int row, int col, bool colour);
std::string chord_name(const Chord& c);
// Follow (the right hand's chord-scale): the 7 notes from the chord's root up, as intervals above it
// (0 first, ascending), from `steps`' parent 7-note scale in `key`, each note that clashes with a chord
// tone swapped for it (C major over Bb: B becomes Bb). The 3rd and 5th are the chord's third and fifth.
std::vector<int> follow_mode(const std::vector<int>& steps, int key, const Chord& c);
// Voice leading: the chord's inversion with its lowest note in [low, low + 12) closest to `prev`
// (root position when `prev` is empty), ascending, with the root an octave below the voiced root
// first as the bass. `voiced` gets the notes without the bass (the next chord's `prev`).
std::vector<int> voice_chord(const Chord& c, const std::vector<int>& prev, int low, std::vector<int>* voiced);

}  // namespace lab
