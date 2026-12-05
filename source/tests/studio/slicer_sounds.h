#pragma once
// Four made-up recordings for ptslicer-check, each with every hit placed by hand, so the right answer is
// known exactly: drums, piano, pads, a singing voice. 44.1 kHz mono. Deterministic (no std::rand).
#include <algorithm>
#include <cmath>
#include <iterator>
#include <cstdint>
#include <string>
#include <vector>

namespace slicer_sounds {

constexpr int kRate = 44100;
constexpr double kTwoPi = 6.283185307179586;

struct Sound {
    std::string name;
    std::vector<float> pcm;
    std::vector<double> hits;   // where each hit starts, in seconds
    double tolerance;           // how close a cut must be to count as right, in seconds
    std::string notes;          // what makes it hard
};

struct Noise {
    uint32_t seed = 1;
    float next() {
        seed = seed * 1664525u + 1013904223u;
        return int32_t(seed >> 8) / 8388608.f - 1.f;
    }
};

inline void add(std::vector<float>& out, double t, size_t i, float v) {
    const size_t at = size_t(t * kRate) + i;
    if (at < out.size()) out[at] += v;
}

inline double midi_hz(double m) { return 440.0 * std::pow(2.0, (m - 69.0) / 12.0); }

// ── Drums: 2 bars at 100 BPM. Kick on 1 and 3, snare on 2 and 4, a closed hat on every eighth (an open
//    one on the last of each bar), a quiet ghost snare a sixteenth before beat 4, a crash over bar 2. ──
inline Sound drums() {
    Sound s{"DRUMS LOOP", std::vector<float>(size_t(kRate * 5.6), 0.f), {}, .010,
            "ghost notes at -14 dB, hats under a ringing crash, open hats, a 32nd-note roll"};
    Noise n;
    const double eighth = .3;
    const auto kick = [&](double t) {
        double ph = 0;
        for (size_t i = 0; i < size_t(kRate * .35); ++i) {
            const double x = double(i) / kRate;
            ph += kTwoPi * (48 + 110 * std::exp(-x * 28)) / kRate;
            add(s.pcm, t, i, float(.9 * std::exp(-x * 9) * std::sin(ph) + (i < 80 ? .3 * n.next() : 0)));
        }
    };
    const auto snare = [&](double t, float g) {
        for (size_t i = 0; i < size_t(kRate * .2); ++i) {
            const double x = double(i) / kRate;
            add(s.pcm, t, i, g * float(std::exp(-x * 22) * (.6 * n.next() + .4 * std::sin(kTwoPi * 185 * x))));
        }
    };
    float prev = 0;   // differenced noise: a crude high-pass, hats and cymbals are bright
    const auto bright = [&](double t, double len, double decay, float g) {
        for (size_t i = 0; i < size_t(kRate * len); ++i) {
            const float v = n.next(), hp = v - prev;
            prev = v;
            add(s.pcm, t, i, g * float(std::exp(-double(i) / kRate * decay)) * hp * .5f);
        }
    };
    for (int i = 0; i < 16; ++i) {
        const double t = .1 + i * eighth;
        s.hits.push_back(t);
        const int beat = i % 8;
        if (beat == 7) bright(t, .35, 9, .30f);   // open hat
        else bright(t, .06, 70, beat % 2 ? .22f : .32f);
        if (beat == 0 || beat == 4) kick(t);
        if (beat == 2 || beat == 6) snare(t, .7f);
        if (beat == 6) {
            snare(t - eighth / 2, .14f);           // the ghost, a sixteenth before beat 4
            s.hits.push_back(t - eighth / 2);
        }
        if (i == 8) bright(t, 1.8, 2.2, .35f);    // the crash, on the kick of bar 2
    }
    for (int k = 0; k < 4; ++k) {                 // a 32nd-note hat roll as a fill: 75 ms apart
        s.hits.push_back(4.95 + k * .075);
        bright(4.95 + k * .075, .05, 80, .2f + .04f * k);
    }
    std::sort(s.hits.begin(), s.hits.end());
    return s;
}

// ── Piano: hammered strings, a little inharmonic, high partials dying first, the pedal down (notes ring
//    under the next ones). Chords, a melody over them, a very soft note, the same note struck again while
//    it still rings, a fast run, and a quiet chord at the end. ──
inline Sound piano() {
    Sound s{"PIANO", std::vector<float>(size_t(kRate * 10.5), 0.f), {}, .030,
            "notes ring under the next; a note at -20 dB; a re-struck note; notes 200 ms apart"};
    Noise n;
    const auto note = [&](double t, int m, float vel) {
        const double f = midi_hz(m);
        for (int k = 1; k <= 14; ++k) {
            const double fk = f * k * std::sqrt(1 + .0004 * k * k);
            if (fk > 9000) break;
            const double amp = vel * std::pow(double(k), -1.1) * (.4 + .6 * vel), tau = 2.6 / (1 + .35 * k);
            for (size_t i = 0; i < size_t(kRate * 3.5); ++i) {
                const double x = double(i) / kRate;
                const double damper = std::min(1.0, (3.5 - x) / .15);   // the key comes up: a 150 ms release
                add(s.pcm, t, i, float(amp * std::min(1.0, x / .003) * damper * std::exp(-x / tau) * std::sin(kTwoPi * fk * x)) * .12f);
            }
        }
        for (size_t i = 0; i < size_t(kRate * .02); ++i)   // the hammer's knock
            add(s.pcm, t, i, vel * .05f * float(std::exp(-double(i) / kRate * 300)) * n.next());
    };
    const struct { double t; std::vector<int> keys; float vel; } score[] = {
        {.50, {48, 60, 64, 67}, .80f},   // C major chord
        {1.00, {72}, .55f}, {1.50, {74}, .50f}, {2.00, {76}, .55f},
        {2.50, {81}, .10f},              // very soft, -20 dB below the chord (A5: not an overtone of the chord)
        {3.50, {53, 65, 69, 72}, .75f},  // F major chord
        {4.50, {76}, .55f}, {4.80, {76}, .50f},   // the same E struck again while it rings
        {5.50, {45}, .65f},              // a low A alone
        {6.00, {72}, .50f}, {6.20, {74}, .50f}, {6.40, {76}, .50f}, {6.60, {77}, .50f},   // a fast run
        {7.50, {55, 59, 62, 65}, .25f},  // a quiet G7 chord
    };
    for (const auto& e : score) {
        for (const int k : e.keys) note(e.t, k, e.vel);
        s.hits.push_back(e.t);
    }
    return s;
}

// ── Pads: four chords, each fading in over 300 ms while the last one fades out (no silence between),
//    three detuned saws per note, and a slow swell inside the third chord that is not a new chord. ──
inline Sound pads() {
    Sound s{"PADS", std::vector<float>(size_t(kRate * 9.5), 0.f), {}, .080,
            "300 ms fade-ins, chords overlap, a volume swell that must not count"};
    const std::vector<std::vector<int>> chords{{57, 60, 64}, {53, 57, 60}, {48, 52, 55, 60}, {55, 59, 62}};
    const double starts[] = {.5, 2.5, 4.5, 6.5};
    for (size_t c = 0; c < chords.size(); ++c) {
        const double t = starts[c], len = (c + 1 < chords.size() ? starts[c + 1] - t : 2.2) + .5;
        s.hits.push_back(t);
        for (const int m : chords[c])
            for (const double detune : {-.004, 0.0, .005})
                for (int k = 1; k <= 18; ++k) {
                    const double fk = midi_hz(m) * (1 + detune) * k;
                    if (fk > 6000) break;
                    const double amp = .045 / (k * (1 + .08 * k));
                    const double phase = 1.7 * k + 13 * detune * k;
                    for (size_t i = 0; i < size_t(kRate * len); ++i) {
                        const double x = double(i) / kRate;
                        double env = std::min(1.0, x / .3) * std::min(1.0, (len - x) / .5);
                        if (c == 2) env *= 1 + .9 * std::max(0.0, std::min(1.0, (x - .9) / 1.0));   // the swell
                        add(s.pcm, t, i, float(amp * env * std::sin(kTwoPi * fk * x + phase)));
                    }
                }
    }
    return s;
}

// ── A singing voice: a buzzing source shaped by vowel formants. Some notes start from a breath or a "t",
//    some glide from the note before with no break (legato), and a long note has vibrato that must not
//    count as new notes. ──
inline Sound voice() {
    Sound s{"VOICE", std::vector<float>(size_t(kRate * 8.0), 0.f), {}, .040,
            "legato notes (pitch changes, no break), vibrato, a 't' consonant"};
    struct Vowel { double f1, f2, f3; };
    const Vowel A{700, 1220, 2600}, O{450, 800, 2830}, I{300, 2300, 3000}, E{500, 1900, 2500};
    struct Note { double t; int m; Vowel v; bool legato; };
    const Note song[] = {{.5, 60, A, false}, {1.2, 62, A, true}, {1.9, 64, O, false}, {2.8, 67, O, true},
                         {4.5, 64, I, false}, {5.3, 62, E, true}, {6.0, 60, A, false}};
    const double end = 7.4;
    Noise n;
    double phase[40] = {};
    double f0 = midi_hz(60);
    Vowel v = A;
    for (size_t i = size_t(.45 * kRate); i < size_t(end * kRate); ++i) {
        const double x = double(i) / kRate;
        int at = 0;
        while (at + 1 < int(std::size(song)) && x >= song[at + 1].t) ++at;
        const Note& nt = song[at];
        const double since = x - nt.t;
        // Pitch: a 30 ms glide on legato notes, vibrato from 400 ms into a held note.
        const double target = midi_hz(nt.m + (since > .4 ? .3 * std::sin(kTwoPi * 5.5 * since) * std::min(1.0, (since - .4) / .3) : 0));
        f0 += (target - f0) * (nt.legato ? 1 - std::exp(-1.0 / (kRate * .010)) : 1.0);
        v.f1 += (nt.v.f1 - v.f1) * .002; v.f2 += (nt.v.f2 - v.f2) * .002; v.f3 += (nt.v.f3 - v.f3) * .002;
        // Loudness: a note sung after a break starts from nothing over 40 ms; the last one ends at `end`.
        double env = 1;
        if (!nt.legato) env = std::min(1.0, std::max(0.0, since) / .04);
        if (at + 1 < int(std::size(song)) && !song[at + 1].legato) env *= std::min(1.0, (song[at + 1].t - x) / .06);
        env *= std::min(1.0, (end - x) / .1);
        double out = 0;
        for (int k = 1; k < 40; ++k) {
            const double fk = f0 * k;
            phase[k] += kTwoPi * fk / kRate;
            if (fk > 5000) continue;
            double g = 0;
            for (const double fm : {v.f1, v.f2, v.f3}) g += 1 / (1 + std::pow((fk - fm) / (.12 * fm), 2));
            out += g * std::sin(phase[k]) / std::sqrt(double(k));
        }
        float sample = float(.05 * env * out) + .004f * n.next();   // a little breath throughout
        if (x >= 1.87 && x < 1.9) sample += .25f * n.next();   // the "t" of "to"
        add(s.pcm, 0, i, sample);
    }
    // The third note's cut belongs on its "t", just before the vowel.
    for (const auto& nt : song) s.hits.push_back(nt.t == 1.9 ? nt.t - .03 : nt.t);
    return s;
}

struct Score {
    int found = 0, extra = 0;
    double meanMs = 0, worstMs = 0;   // signed mean: negative = cut before the hit
    double lateMs = 0;                // the latest cut after its hit: the note's start lost to the slice before
    double earlyMs = 0;               // the earliest cut before its hit: the last note's tail in this slice
};

// Each true hit is matched to the nearest unused cut within the tolerance.
inline Score score(const Sound& s, const std::vector<int>& cuts) {
    Score r;
    std::vector<bool> used(cuts.size(), false);
    double sum = 0;
    for (const double h : s.hits) {
        int best = -1;
        for (size_t c = 0; c < cuts.size(); ++c)
            if (!used[c] && std::fabs(cuts[c] / double(kRate) - h) <= s.tolerance &&
                (best < 0 || std::fabs(cuts[c] / double(kRate) - h) < std::fabs(cuts[best] / double(kRate) - h)))
                best = int(c);
        if (best < 0) continue;
        used[best] = true;
        const double err = (cuts[best] / double(kRate) - h) * 1000;
        ++r.found;
        sum += err;
        r.worstMs = std::max(r.worstMs, std::fabs(err));
        r.lateMs = std::max(r.lateMs, err);
        r.earlyMs = std::max(r.earlyMs, -err);
    }
    for (const bool u : used) r.extra += !u;
    r.meanMs = r.found ? sum / r.found : 0;
    return r;
}

} // namespace slicer_sounds
