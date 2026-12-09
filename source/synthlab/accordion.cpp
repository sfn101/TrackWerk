#include "accordion.h"

#include <algorithm>
#include <climits>
#include <cstdlib>

namespace lab {

namespace {
bool has(const std::vector<int>& v, int x) { return std::find(v.begin(), v.end(), x) != v.end(); }
int pc_of(int n) { return ((n % 12) + 12) % 12; }
}  // namespace

std::vector<int> chord_scale(const std::vector<int>& steps) {
    if (steps.size() == 7) return steps;
    if (has(steps, 3) && !has(steps, 4)) return {0, 2, 3, 5, 7, 8, 10};   // minor pentatonic, blues
    return {0, 2, 4, 5, 7, 9, 11};                                         // major pentatonic, chromatic
}

Chord grid_chord(const std::vector<int>& steps, int key, int row, int col, bool colour) {
    // Rows: bottom Imaj7 IVmaj7 V7 vi7, home I IV V vi, top ii iii vii bVII (scale degrees from 0).
    static const int kDegree[3][4] = {{0, 3, 4, 5}, {0, 3, 4, 5}, {1, 2, 6, -1}};
    const std::vector<int> s = chord_scale(steps);
    row = std::clamp(row, 0, 2);
    const int d = kDegree[row][std::clamp(col, 0, 3)];
    key = pc_of(key);
    // Interval from the chord's root up to the scale degree k steps above it.
    auto at = [&](int k) { return s[static_cast<size_t>((d + k) % 7)] + 12 * ((d + k) / 7) - s[static_cast<size_t>(d)]; };
    Chord c;
    bool isV = d == 4;
    if (d < 0) {
        c.borrowed = true;
        if (s[6] == 10) { c.root = (key + 7) % 12; isV = true; }   // bVII is already in the scale: V major instead
        else { c.root = (key + 10) % 12; c.flat = true; }
        c.iv = {0, 4, 7};
    } else {
        c.root = (key + s[static_cast<size_t>(d)]) % 12;
        c.iv = {0, at(2), at(4)};
        if (row == 0) c.iv.push_back(at(6));
    }
    if (colour) {
        if (isV) c.iv[1] = 5;   // sus4
        else if (c.iv[2] == 7 && (c.iv[1] == 3 || c.iv[1] == 4)) {
            // add9 when the scale's next note is a whole step up (bVII's is the key's root); else sus4 if in key.
            if ((d < 0 ? 2 : at(1)) == 2) c.iv.push_back(2);
            else if (d >= 0 && at(3) == 5) c.iv[1] = 5;
        }
        std::sort(c.iv.begin(), c.iv.end());
    }
    static const int kFlatMajor[] = {1, 3, 5, 6, 8, 10}, kFlatMinor[] = {0, 2, 3, 5, 7, 10};
    const bool minor = s[2] == 3;
    for (int k : minor ? kFlatMinor : kFlatMajor) if (k == key) c.flat = true;
    return c;
}

std::vector<int> follow_mode(const std::vector<int>& steps, int key, const Chord& c) {
    const std::vector<int> s = chord_scale(steps);
    key = pc_of(key);
    // The root's scale degree; a root outside the scale is a degree flattened (Bb: B) or else sharpened.
    int d = 0;
    for (int k = 0; k < 7; ++k) if (pc_of(key + s[static_cast<size_t>(k)]) == c.root) d = k + 8;
    if (d == 0) for (int k = 0; k < 7; ++k) if (pc_of(key + s[static_cast<size_t>(k)]) == pc_of(c.root + 1)) d = k + 8;
    if (d == 0) for (int k = 0; k < 7; ++k) if (pc_of(key + s[static_cast<size_t>(k)]) == pc_of(c.root - 1)) d = k + 8;
    d = d ? d - 8 : 0;
    std::vector<int> m(7);
    for (int k = 0; k < 7; ++k) m[static_cast<size_t>(k)] = pc_of(key + s[static_cast<size_t>((d + k) % 7)] - c.root);
    // Each chord tone takes its degree's place: 2nd (add9), 3rd, 4th (sus4), 5th (b5, #5), 7th.
    static const int kSlot[12] = {0, 1, 1, 2, 2, 3, 4, 4, 4, 5, 6, 6};
    for (int iv : c.iv) m[static_cast<size_t>(kSlot[pc_of(iv)])] = pc_of(iv);
    std::sort(m.begin(), m.end());
    return m;
}

std::string chord_name(const Chord& c) {
    static const char* kSharp[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char* kFlat[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
    const std::vector<int>& v = c.iv;
    const int third = has(v, 4) ? 4 : has(v, 3) ? 3 : 0;
    std::string s;
    if (third == 3 && has(v, 6)) s = has(v, 10) ? "m7b5" : "\xC2\xB0";   // half-diminished, or the degree sign
    else if (third == 4 && has(v, 8)) s = has(v, 11) ? "+maj7" : "+";
    else if (!third && has(v, 5)) s = has(v, 10) ? "7sus4" : "sus4";
    else {
        const std::string m = third == 3 ? "m" : "";
        const bool ninth = has(v, 2);
        if (has(v, 11)) s = third == 3 ? (ninth ? "m(maj9)" : "m(maj7)") : (ninth ? "maj9" : "maj7");
        else if (has(v, 10)) s = m + (ninth ? "9" : "7");
        else s = m + (ninth ? "add9" : "");
    }
    return std::string((c.flat ? kFlat : kSharp)[pc_of(c.root)]) + s;
}

std::vector<int> voice_chord(const Chord& c, const std::vector<int>& prev, int low, std::vector<int>* voiced) {
    const int n = static_cast<int>(c.iv.size());
    std::vector<int> best;
    long bestCost = LONG_MAX;
    for (int i = 0; i < n && (i == 0 || !prev.empty()); ++i) {
        std::vector<int> v;
        v.push_back(low + pc_of(c.root + c.iv[static_cast<size_t>(i)] - low));
        for (int k = 1; k < n; ++k) {
            const int m = v.back() + 1;
            v.push_back(m + pc_of(c.root + c.iv[static_cast<size_t>((i + k) % n)] - m));
        }
        long cost = 0;   // every note's distance to the nearest note of the other chord, both ways
        for (int a : v) { int d = INT_MAX; for (int b : prev) d = std::min(d, std::abs(a - b)); if (!prev.empty()) cost += d; }
        for (int b : prev) { int d = INT_MAX; for (int a : v) d = std::min(d, std::abs(a - b)); cost += d; }
        if (cost < bestCost) { bestCost = cost; best = v; }
    }
    if (voiced) *voiced = best;
    int root = best.empty() ? low : best.front();
    for (int m : best) if (pc_of(m) == pc_of(c.root)) root = m;
    std::vector<int> out{root - 12};
    out.insert(out.end(), best.begin(), best.end());
    return out;
}

}  // namespace lab
