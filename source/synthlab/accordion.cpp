#include "accordion.h"

#include <algorithm>
#include <climits>
#include <cctype>
#include <cstdlib>
#include <sstream>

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

std::vector<int> follow_scale(const std::vector<int>& steps, int key, const Chord& c) {
    const bool major = has(c.iv, 4) && !has(c.iv, 3), minor = has(c.iv, 3) && !has(c.iv, 4);
    std::vector<int> tones;   // the chord's tones above its root
    for (int iv : c.iv) if (!has(tones, pc_of(iv))) tones.push_back(pc_of(iv));
    std::vector<int> m;
    // The shapes: {minor, major} versions of pentatonic, blues and Hirajoshi.
    static const std::vector<int> kShapes[][2] = {
        {{0, 3, 5, 7, 10}, {0, 2, 4, 7, 9}},           // minor, major pentatonic
        {{0, 3, 5, 6, 7, 10}, {0, 2, 3, 4, 7, 9}},     // blues, major blues
        {{0, 2, 3, 7, 8}, {0, 4, 6, 7, 11}},           // Hirajoshi, and its mode with a major third
    };
    for (const auto& s : kShapes)
        if (steps == s[0] || steps == s[1]) m = major ? s[1] : minor ? s[0] : steps;
    if (m.empty()) {
        bool inKey = true;   // every chord tone in the key's scale
        for (int t : tones) inKey = inKey && has(steps, pc_of(c.root + t - key));
        const int d = pc_of(c.root - key);
        if (inKey && has(steps, d)) {   // the key scale's own mode from the chord's root
            for (int s : steps) m.push_back(pc_of(s - d));
        } else if (has(tones, 3) && has(tones, 6)) {   // diminished: m7b5 Locrian, else whole-half
            m = has(tones, 10) ? std::vector<int>{0, 1, 3, 5, 6, 8, 10} : std::vector<int>{0, 2, 3, 5, 6, 8, 9, 11};
        } else if (has(tones, 4) && has(tones, 8) && !has(tones, 7)) {   // augmented: whole tone
            m = {0, 2, 4, 6, 8, 10};
        } else if (minor) {   // Dorian, Aeolian in a minor key (Dorian still when the chord has a major sixth)
            m = has(steps, 3) && !has(steps, 4) && !has(tones, 9) ? std::vector<int>{0, 2, 3, 5, 7, 8, 10}
                                                                  : std::vector<int>{0, 2, 3, 5, 7, 9, 10};
        } else if (has(tones, 10)) {   // dominant (sus too): Mixolydian, Phrygian dominant with a b9
            m = has(tones, 1) ? std::vector<int>{0, 1, 4, 5, 7, 8, 10} : std::vector<int>{0, 2, 4, 5, 7, 9, 10};
        } else if (major) {   // Ionian, Lydian with a #11
            m = has(tones, 6) ? std::vector<int>{0, 2, 4, 6, 7, 9, 11} : std::vector<int>{0, 2, 4, 5, 7, 9, 11};
        } else {   // sus, or no third: Mixolydian
            m = {0, 2, 4, 5, 7, 9, 10};
        }
    }
    // Every chord tone in: a missing one takes the place of the note a half step above it (the clash), or
    // else the one below, or joins.
    for (int t : tones) {
        if (has(m, t)) continue;
        auto drop = [&](int n) {
            const auto it = std::find(m.begin(), m.end(), pc_of(n));
            if (it == m.end() || has(tones, pc_of(n))) return false;
            m.erase(it);
            return true;
        };
        if (!drop(t + 1)) drop(t - 1);
        m.push_back(t);
    }
    std::sort(m.begin(), m.end());
    m.erase(std::unique(m.begin(), m.end()), m.end());
    return m;
}

std::string chord_name(const Chord& c) {
    static const char* kSharp[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    static const char* kFlat[12] = {"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
    const std::vector<int>& v = c.iv;
    const int third = has(v, 4) ? 4 : has(v, 3) ? 3 : 0;
    std::string s;
    if (third == 3 && has(v, 6)) s = has(v, 10) ? "m7b5" : has(v, 9) ? "\xC2\xB0" "7" : "\xC2\xB0";   // half-diminished, dim7, dim
    else if (third == 4 && has(v, 8)) s = has(v, 11) ? "+maj7" : "+";
    else if (!third && has(v, 5)) s = has(v, 10) ? "7sus4" : "sus4";
    else if (!third && has(v, 2)) s = "sus2";
    else if (has(v, 9) && !has(v, 10) && !has(v, 11)) s = third == 3 ? "m6" : "6";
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

namespace {
const char* const kTypeNames[kChordTypes] = {"maj", "min", "7", "maj7", "m7", "dim", "dim7", "m7b5", "aug",
                                             "sus2", "sus4", "add9", "6", "m6", "9"};
const std::vector<int> kTypeIv[kChordTypes] = {{0, 4, 7}, {0, 3, 7}, {0, 4, 7, 10}, {0, 4, 7, 11}, {0, 3, 7, 10},
                                               {0, 3, 6}, {0, 3, 6, 9}, {0, 3, 6, 10}, {0, 4, 8}, {0, 2, 7},
                                               {0, 5, 7}, {0, 2, 4, 7}, {0, 4, 7, 9}, {0, 3, 7, 9}, {0, 2, 4, 7, 10}};
enum { kMaj, kMin, kDom7, kMaj7, kMin7, kDim, kDim7, kHalfDim, kAug, kSus2, kSus4, kAdd9, kSix, kMinSix, kNine };

struct Preset { const char* genre; const char* name; const char* numerals; const char* info; };
// Common progressions, written in Roman numerals against KEY's major scale (bVII is a whole step under
// KEY whatever the scale). A chord that comes back is on its button once.
const Preset kPresets[] = {
    {"Pop", "Axis (I-V-vi-IV)", "I V vi IV", "The four chords of countless pop songs."},
    {"Pop", "Sensitive (vi-IV-I-V)", "vi IV I V", "The axis started on its minor chord: a sadder colour."},
    {"Pop", "50s doo-wop (I-vi-IV-V)", "I vi IV V", "The 1950s ballad progression."},
    {"Pop", "I-IV-vi-V", "I IV vi V", "A brighter turn of the axis."},
    {"Pop", "Ballad (I-iii-IV-V)", "I iii IV V", "A climbing ballad progression."},
    {"Pop", "Minor axis (i-bVI-bIII-bVII)", "i bVI bIII bVII", "The axis in minor, for a minor key."},
    {"Pop", "Major III, minor iv (I-III-IV-iv)", "I III IV iv", "A bittersweet borrowed minor iv after a major III."},
    {"Pop", "Suspended (I-Vsus4-V-vi-IV)", "I Vsus4 V vi IV", "The axis with a suspended V."},
    {"Rock", "Three-chord rock (I-IV-V)", "I IV V", "Rock and roll's three chords."},
    {"Rock", "Mixolydian rock (I-bVII-IV)", "I bVII IV", "The classic-rock major with a flat seventh."},
    {"Rock", "Aeolian descent (i-bVII-bVI)", "i bVII bVI", "A falling minor riff progression."},
    {"Rock", "Minor rise (i-bVI-bVII)", "i bVI bVII", "A minor lift to the flat seventh."},
    {"Rock", "Grunge (I-bIII-IV)", "I bIII IV", "A borrowed flat third between I and IV."},
    {"Rock", "Garage (I-IV-v)", "I IV v", "A riff with a minor v."},
    {"Blues", "12-bar blues (I7-IV7-V7)", "I7 IV7 V7", "The 12-bar blues: I7 x4, IV7 x2, I7 x2, V7, IV7, I7 x2."},
    {"Blues", "Minor blues (i7-iv7-bVI7-V7)", "i7 iv7 bVI7 V7", "The minor 12-bar, for a minor key."},
    {"Blues", "Jazz blues (I7-IV7-#iv\xC2\xB0" "7-vi7-ii7-V7)", "I7 IV7 #ivo7 vi7 ii7 V7", "The 12-bar with jazz passing chords."},
    {"Blues", "8-bar blues (I7-V7-IV7)", "I7 V7 IV7", "The 8-bar blues."},
    {"Blues", "Turnaround (I7-VI7-ii7-V7)", "I7 VI7 ii7 V7", "The end-of-chorus turnaround."},
    {"Jazz", "ii-V-I (ii7-V7-Imaj7)", "ii7 V7 Imaj7", "The building block of jazz harmony."},
    {"Jazz", "Rhythm changes (I6-vi7-ii7-V7)", "I6 vi7 ii7 V7", "The I-vi-ii-V of rhythm changes."},
    {"Jazz", "iii-vi-ii-V (iii7-vi7-ii7-V7-Imaj7)", "iii7 vi7 ii7 V7 Imaj7", "A longer chain of fifths home."},
    {"Jazz", "Minor ii-V-i (ii\xC3\xB8" "7-V7-i6)", "iih7 V7 i6", "The minor key's ii-V-i, for a minor key."},
    {"Jazz", "Tritone sub (ii7-bII7-Imaj7)", "ii7 bII7 Imaj7", "The V7 swapped for the dominant a tritone away."},
    {"Jazz", "Backdoor (iv7-bVII7-Imaj7)", "iv7 bVII7 Imaj7", "Home through the back door."},
    {"Jazz", "Cycle (ii7-V7-Imaj7-IVmaj7-vii\xC3\xB8" "7-III7-vi7)", "ii7 V7 Imaj7 IVmaj7 viih7 III7 vi7",
     "The whole circle of fifths through the key, landing on the relative minor."},
    {"Classical", "Pachelbel's Canon (I-V-vi-iii-IV-I-IV-V)", "I V vi iii IV", "The Canon in D's eight chords (five different)."},
    {"Classical", "Circle of fifths (vi-ii-V-I-IV-vii\xC2\xB0-iii)", "vi ii V I IV viio iii", "Every chord of the key, a fifth apart."},
    {"Classical", "Authentic cadence (I-IV-V7)", "I IV V7", "The classical close: IV, V7, home."},
    {"Classical", "Harmonic minor (i-iv-V7)", "i iv V7", "Minor with the leading note's major V7, for a minor key."},
    {"Classical", "Neapolitan (i-bII-V7)", "i bII V7", "The Neapolitan flat II before the dominant."},
    {"Classical", "La Folia (i-V-bVII-bIII)", "i V bVII bIII", "The baroque Folia ground, for a minor key."},
    {"Folk & Country", "Ragtime (I-VI7-II7-V7)", "I VI7 II7 V7", "Secondary dominants round to V7: ragtime and country."},
    {"Folk & Country", "Country (I-IV-I-V7)", "I IV V7", "The country two-chord-and-a-dominant."},
    {"Folk & Country", "Dorian folk (i-IV)", "i IV", "The Dorian vamp of Celtic and folk tunes."},
    {"Folk & Country", "Celtic minor (i-bVII-bVI-bVII)", "i bVII bVI", "A modal minor folk loop."},
    {"Folk & Country", "Sad country (I-V-vi-iii-IV)", "I V vi iii IV", "The heartbreak ballad's descent."},
    {"Latin", "Bossa (Imaj7-II7-ii7-bII7)", "Imaj7 II7 ii7 bII7", "A bossa nova opening with a chromatic slide home."},
    {"Latin", "Bossa ii-V (ii7-V7-Imaj7-VI7)", "ii7 V7 Imaj7 VI7", "The bossa ii-V with its turnaround."},
    {"Latin", "Salsa montuno (I-IV-V7-IV)", "I IV V7", "The montuno vamp of son and salsa."},
    {"Latin", "Tango minor (i-iv-V7-bVI)", "i iv V7 bVI", "A tango's minor turns, for a minor key."},
    {"Latin", "Reggaeton (i-bVI-bIII-bVII)", "i bVI bIII bVII", "The dembow loop's minor chords."},
    {"Arabic & Flamenco", "Andalusian cadence (i-bVII-bVI-V)", "i bVII bVI V",
     "The flamenco descent, for a minor key. 12-tone equal temperament: no quarter tones."},
    {"Arabic & Flamenco", "Hijaz (I-bII-iv-bvii)", "I bII iv bvii",
     "Hijaz's chords, best with the Phrygian dominant scale. 12-tone equal temperament only: no quarter tones."},
    {"Arabic & Flamenco", "Flamenco Phrygian (I-bII-bIII)", "I bII bIII",
     "The Phrygian rumba vamp. 12-tone equal temperament: no quarter tones."},
    {"Arabic & Flamenco", "Nahawand (i-iv-bVI-V7)", "i iv bVI V7",
     "Maqam Nahawand's chords, as harmonic minor, for a minor key. 12-tone equal temperament only: no quarter tones."},
    {"Arabic & Flamenco", "Kurd (i-bII-bVII-iv)", "i bII bVII iv",
     "Maqam Kurd's chords (Phrygian). 12-tone equal temperament only: no quarter tones."},
    {"Film & Epic", "Heroic (I-bVI-bVII)", "I bVI bVII", "The triumphant borrowed lift."},
    {"Film & Epic", "Minor epic (i-bVI-bVII)", "i bVI bVII", "The trailer-music minor climb."},
    {"Film & Epic", "Mediants (I-bVI-III)", "I bVI III", "Chromatic mediants: wonder and scale."},
    {"Film & Epic", "Dark (i-iv-bII-V)", "i iv bII V", "A menacing minor with a Neapolitan."},
    {"Film & Epic", "Lydian wonder (I-II)", "I II", "The Lydian major II: floating, magical."},
    {"EDM", "Trance (i-bVI-bIII-bVII)", "i bVI bIII bVII", "The trance anthem loop."},
    {"EDM", "House (vi7-IVmaj7-Iadd9-Vsus4)", "vi7 IVmaj7 Iadd9 Vsus4", "Soft house chords with sevenths and suspensions."},
    {"EDM", "Deep minor (i7-iv7)", "i7 iv7", "A two-chord minor seventh groove."},
    {"EDM", "Future bass (IVmaj7-V-iii7-vi)", "IVmaj7 V iii7 vi", "Lush sevenths in the future-bass loop."},
    {"Gospel & Soul", "Gospel plagal (I-IV/I)", "I IV",
     "I and IV over I's bass. Sets have no slash chords, so IV plays as a plain IV."},
    {"Gospel & Soul", "Gospel minor iv (I-I7-IV-iv)", "I I7 IV iv", "The church cadence through the borrowed minor iv."},
    {"Gospel & Soul", "Neo-soul (IVmaj7-iii7-ii7-Imaj7)", "IVmaj7 iii7 ii7 Imaj7", "A descending neo-soul line."},
    {"Gospel & Soul", "Soul vamp (i7-IV7)", "i7 IV7", "The Dorian soul vamp."},
    {"Gospel & Soul", "Walk-up (I-ii7-iii7-IV)", "I ii7 iii7 IV", "The gospel walk up to IV."},
    {"J-pop / Anime", "Royal Road (IVmaj7-V7-iii7-vi)", "IVmaj7 V7 iii7 vi", "J-pop's favourite progression."},
    {"J-pop / Anime", "Just the Two of Us (IVmaj7-III7-vi7-v7-I7)", "IVmaj7 III7 vi7 v7 I7", "The city-pop loop."},
    {"J-pop / Anime", "Komuro (vi-IV-V-I)", "vi IV V I", "The 90s J-pop minor start."},
    {"J-pop / Anime", "Royal Road home (IV-V-iii-vi-ii-V-I)", "IV V iii vi ii I", "The Royal Road resolved through ii-V-I."},
};

bool key_is_flat(int key, const std::vector<int>& steps) {
    static const int kFlatMajor[] = {1, 3, 5, 6, 8, 10}, kFlatMinor[] = {0, 2, 3, 5, 7, 10};
    const std::vector<int> s = chord_scale(steps);
    for (int k : s[2] == 3 ? kFlatMinor : kFlatMajor) if (k == pc_of(key)) return true;
    return false;
}
std::string trimmed(std::string s) {
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
    return s.substr(i);
}
}  // namespace

const char* chord_type_name(int type) {
    return type >= 0 && type < kChordTypes ? kTypeNames[type] : type == kCustomType ? "custom" : "?";
}
int chord_type_of(const std::string& name) {
    for (int t = 0; t < kChordTypes; ++t) if (name == kTypeNames[t]) return t;
    return name == "custom" ? kCustomType : -1;
}
std::vector<int> chord_type_iv(int type) { return type >= 0 && type < kChordTypes ? kTypeIv[type] : std::vector<int>{}; }
bool custom_iv_ok(const std::vector<int>& iv) {
    if (iv.size() < 2 || iv.size() > 7 || iv[0] != 0) return false;
    for (size_t i = 1; i < iv.size(); ++i)
        if (iv[i] <= iv[i - 1] || iv[i] > 11) return false;
    return true;
}

Chord flip_quality(const Chord& c) {
    const bool major = has(c.iv, 4), minor = has(c.iv, 3), dim = minor && has(c.iv, 6) && !major;
    if (major == minor) return c;   // sus (no third), or both: nothing to flip
    Chord f = c;
    const bool maj7 = major && has(c.iv, 11);   // maj7 -> 7: its third stays major, the seventh drops
    f.iv = {0, major && !maj7 ? 3 : 4, !dim && has(c.iv, 8) ? 8 : 7};
    if (has(c.iv, 11)) f.iv.push_back(maj7 ? 10 : 11);          // minor-major 7 stays
    else if (has(c.iv, 10) || has(c.iv, 9)) f.iv.push_back(10);  // 7 -> m7, m7 -> 7, m7b5 and dim7 -> 7
    if (has(c.iv, 2)) f.iv.push_back(2);                         // an added ninth stays
    std::sort(f.iv.begin(), f.iv.end());
    return f;
}

void add_colour(Chord& c) {
    if (c.iv == std::vector<int>{0, 4, 7} || c.iv == std::vector<int>{0, 3, 7}) c.iv.push_back(2);
    else if (c.iv == std::vector<int>{0, 4, 7, 10}) c.iv[1] = 5;
    std::sort(c.iv.begin(), c.iv.end());
}

int set_slot(int row, int col) {
    static const int kRowStart[3] = {8, 0, 4};   // bottom, home, top
    return kRowStart[std::clamp(row, 0, 2)] + std::clamp(col, 0, 3);
}

Chord set_chord(const SetChord& s, int key, const std::vector<int>& steps, bool colour) {
    Chord c;
    const bool custom = s.type == kCustomType && custom_iv_ok(s.iv);
    if (s.root < 0 || s.root > 11 || ((s.type < 0 || s.type >= kChordTypes) && !custom)) return c;
    c.root = pc_of(key + s.root);
    c.iv = custom ? s.iv : kTypeIv[s.type];
    c.flat = s.flat || key_is_flat(key, steps);
    if (colour) add_colour(c);
    return c;
}

bool parse_numeral(const std::string& numeral, SetChord& out) {
    static const int kDegree[7] = {0, 2, 4, 5, 7, 9, 11};
    static const char* const kRoman[7] = {"VII", "III", "IV", "VI", "II", "V", "I"};   // longest first
    static const int kRomanDegree[7] = {6, 2, 3, 5, 1, 4, 0};
    size_t i = 0;
    int shift = 0;
    bool flat = false;
    if (i < numeral.size() && (numeral[i] == 'b' || numeral[i] == '#')) { shift = numeral[i] == 'b' ? -1 : 1; flat = shift < 0; ++i; }
    int degree = -1;
    bool lower = false;
    for (int r = 0; r < 7 && degree < 0; ++r) {
        const std::string rn = kRoman[r];
        if (numeral.size() - i < rn.size()) continue;
        std::string got = numeral.substr(i, rn.size()), up = got;
        for (char& ch : up) ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        if (up != rn) continue;
        const bool allLower = std::all_of(got.begin(), got.end(), [](char ch) { return std::islower(static_cast<unsigned char>(ch)); });
        const bool allUpper = got == up;
        if (!allLower && !allUpper) return false;
        lower = allLower;
        degree = kRomanDegree[r];
        i += rn.size();
    }
    if (degree < 0) return false;
    const std::string q = numeral.substr(i);
    int type;
    if (q.empty()) type = lower ? kMin : kMaj;
    else if (q == "7") type = lower ? kMin7 : kDom7;
    else if (q == "maj7" && !lower) type = kMaj7;
    else if (q == "6") type = lower ? kMinSix : kSix;
    else if (q == "9" && !lower) type = kNine;
    else if (q == "add9" && !lower) type = kAdd9;
    else if (q == "sus2" && !lower) type = kSus2;
    else if (q == "sus4" && !lower) type = kSus4;
    else if (q == "o" && lower) type = kDim;
    else if (q == "o7" && lower) type = kDim7;
    else if (q == "h7" && lower) type = kHalfDim;
    else if (q == "+" && !lower) type = kAug;
    else return false;
    out.root = pc_of(kDegree[degree] + shift);
    out.type = type;
    out.flat = flat;
    return true;
}

const std::vector<ChordSet>& chord_presets() {
    static const std::vector<ChordSet> sets = [] {
        std::vector<ChordSet> v;
        for (const Preset& p : kPresets) {
            ChordSet s;
            s.name = p.name;
            s.genre = p.genre;
            s.info = p.info;
            s.numerals = p.numerals;
            std::istringstream in(p.numerals);
            std::string tok;
            int n = 0;
            while (in >> tok && n < kSetSlots) {
                SetChord c;
                if (!parse_numeral(tok, c)) continue;   // --check reads every preset, so none is skipped
                bool dup = false;
                for (int k = 0; k < n; ++k) dup = dup || (s.slots[k].root == c.root && s.slots[k].type == c.type);
                if (!dup) s.slots[n++] = c;
            }
            v.push_back(s);
        }
        return v;
    }();
    return sets;
}

ChordSet parse_chord_set(const std::string& text, std::vector<std::string>* problems) {
    ChordSet s;
    std::istringstream in(text);
    std::string line;
    int lineNo = 0;
    auto bad = [&](const std::string& why) { if (problems) problems->push_back("line " + std::to_string(lineNo) + ": " + why); };
    while (std::getline(in, line) && lineNo < 1000) {
        ++lineNo;
        line = trimmed(line);
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line);
        std::string key;
        ls >> key;
        if (key == "name") {
            std::string name;
            for (char ch : trimmed(line.substr(4))) if (static_cast<unsigned char>(ch) >= 32 && ch != 127) name += ch;
            if (name.empty()) bad("an empty name");
            else s.name = name.substr(0, 60);
        } else if (key == "chord") {
            int slot = 0, root = -2;
            std::string type, extra;
            if (!(ls >> slot >> root >> type)) { bad("needs: chord <slot 1-24> <root 0-11> <type>"); continue; }
            if (ls >> extra && extra != "flat") { bad("more than a slot, a root, a type and \"flat\""); continue; }
            if (slot < 1 || slot > kSetSlots) { bad("slot " + std::to_string(slot) + " is not 1-24"); continue; }
            if (root < 0 || root > 11) { bad("root " + std::to_string(root) + " is not 0-11"); continue; }
            std::vector<int> iv;
            int t = -1;
            if (type.rfind("custom:", 0) == 0) {   // custom:0,3,7,11
                std::istringstream ns(type.substr(7));
                std::string n;
                bool read = true;
                while (read && std::getline(ns, n, ',') && iv.size() < 8) {
                    char* end = nullptr;
                    const long v = std::strtol(n.c_str(), &end, 10);
                    read = !n.empty() && end && *end == '\0' && v >= 0 && v <= 11;
                    iv.push_back(static_cast<int>(v));
                }
                if (!read || !custom_iv_ok(iv)) { bad("custom notes \"" + type.substr(7, 30) + "\" are not 0 and 1-6 more of 1-11, rising"); continue; }
                t = kCustomType;
            } else {
                t = chord_type_of(type);
                if (t < 0 || t == kCustomType) { bad("unknown chord type \"" + type.substr(0, 20) + "\""); continue; }
            }
            s.slots[slot - 1].root = root;
            s.slots[slot - 1].type = t;
            s.slots[slot - 1].iv = iv;
            s.slots[slot - 1].flat = extra == "flat";
        } else {
            bad("unknown line \"" + key.substr(0, 20) + "\"");
        }
    }
    return s;
}

std::string write_chord_set(const ChordSet& s) {
    std::string out = "# TrackWerk Synth Lab chord set. chord <slot 1-24, 13-24 page 2> <root: semitones above KEY, 0-11> <type, or custom:0,4,7...> [flat]\n";
    out += "name " + s.name + "\n";
    for (int k = 0; k < kSetSlots; ++k) {
        const SetChord& c = s.slots[k];
        if (c.root < 0 || (c.type == kCustomType && !custom_iv_ok(c.iv))) continue;
        std::string type = chord_type_name(c.type);
        if (c.type == kCustomType) {
            type += ":";
            for (size_t i = 0; i < c.iv.size(); ++i) type += (i ? "," : "") + std::to_string(c.iv[i]);
        }
        out += "chord " + std::to_string(k + 1) + " " + std::to_string(c.root) + " " + type + (c.flat ? " flat\n" : "\n");
    }
    return out;
}

}  // namespace lab
