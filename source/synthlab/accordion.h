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
// Follow ("the key follows the chord"): the scale `steps` to play from the chord's root, switched to its
// major or minor partner when the chord's third asks for it (same note count, so the buttons keep their
// places); other scales, and chords with no third (sus), keep `steps`.
std::vector<int> follow_steps(const std::vector<int>& steps, const Chord& c);
// Page 2 of the in-key grid: the same chord with the opposite quality (major <-> minor, diminished ->
// major; maj7 -> 7, 7 -> m7, m7 -> 7, m7b5 and dim7 -> 7). Chords with no third (sus) stay as they are.
Chord flip_quality(const Chord& c);
// Colour on any chord: add9 on major and minor triads, sus4 on dominant sevenths.
void add_colour(Chord& c);
// Chord sets: up to 24 chords on the left hand's buttons instead of the in-key grid, 12 a page (slots
// 13-24 are page 2), each page filled home row first (left to right), then the top row, then the bottom
// row. A slot's root is in semitones above KEY (0..11, -1 empty), so a set follows the KEY setting.
constexpr int kPageSlots = 12;
constexpr int kSetSlots = 2 * kPageSlots;
constexpr int kChordTypes = 15;
const char* chord_type_name(int type);   // maj, min, 7, maj7, m7, dim, dim7, m7b5, aug, sus2, sus4, add9, 6, m6, 9
int chord_type_of(const std::string& name);   // -1 if unknown
struct SetChord {
    int root = -1;   // semitones above KEY, -1: an empty slot (blank and silent)
    int type = 0;
    bool flat = false;   // name the root with a flat (written bVII)
};
struct ChordSet {
    std::string name, genre, info, numerals;   // numerals: the preset as written (empty for a user set)
    SetChord slots[kSetSlots];
};
// The slot on page 1 of grid button `row` (0 bottom, 1 home, 2 top) x `col` (0..3, left to right); page 2 adds 12.
int set_slot(int row, int col);
// A slot's chord in `key`. `steps`: the scale (names a flat key as the grid does). `colour`: add9 on
// major and minor triads, sus4 on dominant sevenths. An empty slot gives a chord with no notes.
Chord set_chord(const SetChord& s, int key, const std::vector<int>& steps, bool colour);
// A Roman numeral (b/# prefix; upper case major, lower case minor; then 7, maj7, 6, 9, add9, sus2, sus4,
// o (dim), o7, h7 (half-diminished), + (aug)) as a slot; false if it does not read.
bool parse_numeral(const std::string& numeral, SetChord& out);
// The built-in presets, by genre, in order.
const std::vector<ChordSet>& chord_presets();
// A user set file (untrusted): "name <text>" and "chord <slot 1-24> <root 0-11 above KEY> <type>" lines,
// '#' comments; a chord line may end in "flat" (its root named with a flat). Bad lines are skipped, each with its reason in `problems`.
ChordSet parse_chord_set(const std::string& text, std::vector<std::string>* problems);
std::string write_chord_set(const ChordSet& s);
// Voice leading: the chord's inversion with its lowest note in [low, low + 12) closest to `prev`
// (root position when `prev` is empty), ascending, with the root an octave below the voiced root
// first as the bass. `voiced` gets the notes without the bass (the next chord's `prev`).
std::vector<int> voice_chord(const Chord& c, const std::vector<int>& prev, int low, std::vector<int>* voiced);

}  // namespace lab
