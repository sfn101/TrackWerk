/* The sample editor's hit finder: SuperFlux (log-compressed bands, each compared with the loudest
   of its neighbours a moment ago), peaks judged against the half second around them, the strongest
   of each cluster kept, near-silence dropped, each cut on the quiet moment before the rise. DRUMS
   and TONAL differ in how close hits may be and how quiet a hit may be. Scored on made-up drums,
   piano, pads and voice in ptslicer-check. See specs/slicer-enhancements.md, phase 1. */
#include "onset-detector.h"
#include "common/load_progress.h"
#include "kissfft/kiss_fftr.h"

#include <algorithm>
#include <cmath>

namespace pt {

float OnsetSource::activity(int frame) const {
    const auto activityOf = [&](int plane) {
        const float value = sample(frame, plane);
        return std::abs(value) + .35f * std::abs(value - sample(frame - 1, plane));
    };
    return mode == 2 ? std::max(activityOf(0), activityOf(1)) : activityOf(0);
}

namespace {
constexpr int kMaxHops = 8192;

// A Hann-window peak can precede the actual attack. Find the sharpest rise in
// 1 ms bins nearby, then locate the leading edge in that bin at source resolution.
int refine_onset(const OnsetSource& signal, int center, int radius, int rate, int first, int end) {
    const int step = std::max(1, rate / 1000);
    const int lo = std::max(first, center - radius);
    const int hi = static_cast<int>(std::min<int64_t>(end, int64_t(center) + radius));
    int bestStart = lo, bestEnd = lo;
    float strongest = 0.f, bestBefore = 0.f;
    const auto average = [&](int a, int b) {
        float sum = 0.f;
        for (int at = a; at < b; ++at) sum += signal.activity(at);
        return sum / (b - a);
    };
    float previous = average(lo - step, lo);
    for (int a = lo; a < hi;) {
        const int b = a + std::min(step, hi - a);
        const float level = average(a, b);
        const float rise = level - previous;
        if (rise > strongest) {
            strongest = rise;
            bestBefore = previous;
            bestStart = a;
            bestEnd = b;
        }
        previous = level;
        a = b;
    }
    if (strongest < .00005f || bestEnd <= bestStart) return -1;
    const float threshold = bestBefore + .20f * strongest;
    for (int at = bestStart; at < bestEnd; ++at)
        if (signal.activity(at) > threshold) return at;
    return bestStart;
}

// A soft attack rises over tens of milliseconds, so its spectral peak comes late. Find the level the
// note reaches near `center`, then walk back to the last moment it was still quiet: the cut lands
// just before the note and never clips its start (librosa's backtracking, on the level itself).
int soft_start(const OnsetSource& signal, int center, int rate, int first, int end) {
    const int ms = std::max(1, rate / 1000);
    const int lo = std::max(first, center - 100 * ms), hi = std::min(end, center + 30 * ms);
    if (hi - lo < 10 * ms) return -1;
    std::vector<float> level;   // the level over 5 ms around each 1 ms step from `lo`
    for (int a = lo; a < hi; a += ms) {
        float sum = 0.f;
        for (int at = a - 2 * ms; at < a + 3 * ms; ++at) sum += signal.activity(at);
        level.push_back(sum);
    }
    const int n = int(level.size());
    // The note's level: after the change was seen (the last 30 ms here), not a louder ringing one before it.
    const int top = int(std::max_element(level.begin() + std::max(0, n - 30), level.end()) - level.begin());
    const float base = *std::min_element(level.begin(), level.begin() + top + 1);
    if (level[top] < 2.f * base) return -1;   // no jump of 6 dB (a legato note, a chord over a chord)
    const float quiet = base + .5f * (level[top] - base);
    // Quiet for 5 ms in a row: a dip inside the attack (hammer, then strings) is not its start.
    int at = top, run = 0, lastQuiet = 0;
    while (at > 0 && run < 5) {
        if (level[--at] > quiet) run = 0;
        else if (run++ == 0) lastQuiet = at;
    }
    // Never quiet for 5 ms (a note over a ringing one): no clear start here, let the caller find the edge.
    return run >= 5 ? lo + lastQuiet * ms : -1;
}

struct Candidate {
    int hop;
    float strength;
};

// TONAL's second ear: a new pitch. A soft note under a ringing chord, or a chord fading in under the
// last one, hardly changes the loudness in any band, but it puts energy on a semitone that was quiet.
// A long FFT (about 190 ms at 22 kHz) every 20 ms, one band per semitone from E1 to C8, each compared
// with how loud it was over the 300 ms before. A peak there, with no fast hit near it, becomes a hit
// on the fast ear's strongest change nearby. Adds to `taken` (hops of the fast ear), up to `keep`.
void add_new_pitches(const OnsetSource& signal, int first, int end, int rate, int planes, float knee,
                     float ratio, float least, int gapHops, int hop, const std::vector<float>& odf,
                     std::vector<int>& taken, int keep) {
    // Quarter-tone bands, each compared with its neighbours (±50 cents): vibrato stays inside, a semitone step does not.
    constexpr int kSize = 4096, kBins = kSize / 2 + 1, kLow = 28, kHigh = 108;   // MIDI E1..C8
    constexpr int kSemis = 2 * (kHigh - kLow) + 1;
    const int stride = std::max(1, rate / 22050);
    const double binHz = double(rate) / stride / kSize;
    std::vector<int> semiOf(kBins, -1);
    for (int b = 1; b < kBins; ++b) {
        const int q = int(std::lround(2 * (69 + 12 * std::log2(b * binHz / 440.0))));
        if (q >= 2 * kLow && q <= 2 * kHigh) semiOf[b] = q - 2 * kLow;
    }
    const int pHop = std::max(hop, rate / 50);
    const int pHops = 1 + (end - first) / pHop;
    constexpr int kLag = 2, kReach = 15;   // compare with frames 40-340 ms back
    if (pHops < kLag + 3) return;
    std::vector<float> window(kSize), input(kSize), level(kSemis), novelty(pHops);
    std::vector<float> past(size_t(kReach + 1) * kSemis);
    std::vector<kiss_fft_cpx> spectrum(kBins);
    for (int i = 0; i < kSize; ++i) window[i] = .5f - .5f * std::cos(6.28318530718f * i / kSize);
    kiss_fftr_cfg fft = kiss_fftr_alloc(kSize, 0, nullptr, nullptr);
    if (!fft) return;
    const float norm = 2.f / kSize;
    for (int h = 0; h < pHops; ++h) {
        std::fill(level.begin(), level.end(), 0.f);
        const int64_t offset = int64_t(first) + int64_t(h) * pHop - int64_t(kSize / 2) * stride;
        for (int p = 0; p < planes; ++p) {
            for (int i = 0; i < kSize; ++i) {
                const int64_t at = offset + int64_t(i) * stride;
                input[i] = at >= 0 && at < signal.length ? signal.sample(int(at), p) * window[i] : 0.f;
            }
            kiss_fftr(fft, input.data(), spectrum.data());
            for (int b = 1; b < kBins; ++b)
                if (semiOf[b] >= 0)
                    level[semiOf[b]] = std::max(level[semiOf[b]], std::hypot(spectrum[b].r, spectrum[b].i) * norm);
        }
        float* now = past.data() + size_t(h % (kReach + 1)) * kSemis;
        for (int s = 0; s < kSemis; ++s) now[s] = std::log1p(knee * level[s]);
        if (h < kLag + 1) continue;
        for (int s = 0; s < kSemis; ++s) {
            float before = 0.f;
            for (int j = kLag; j <= std::min(kReach, h); ++j) {
                const float* then = past.data() + size_t((h - j) % (kReach + 1)) * kSemis;
                before = std::max({before, then[s], then[std::max(0, s - 1)], then[std::min(kSemis - 1, s + 1)]});
            }
            novelty[h] += std::max(0.f, now[s] - before);
        }
    }
    kiss_fftr_free(fft);

    // Peaks judged like the fast ear's: against the median of the second around them, plus a least size.
    const int span = std::max(1, rate / 10 / pHop), around = std::max(2, rate / 2 / pHop);
    std::vector<float> scratch;
    std::vector<Candidate> found;
    // The last half window runs into the end of the selection: a sound cut off there is not a new pitch.
    const int lastHop = std::min(pHops, (end - first - kSize / 2 * stride) / pHop);
    for (int h = kLag + 1; h < lastHop; ++h) {
        bool peak = novelty[h] > 0.f;
        for (int k = std::max(0, h - span); peak && k <= std::min(pHops - 1, h + span); ++k)
            if (k != h && (novelty[k] > novelty[h] || (k < h && novelty[k] == novelty[h]))) peak = false;
        if (!peak) continue;
        scratch.assign(novelty.begin() + std::max(0, h - around), novelty.begin() + std::min(pHops, h + around + 1));
        const auto mid = scratch.begin() + scratch.size() / 2;
        std::nth_element(scratch.begin(), mid, scratch.end());
        const float strength = novelty[h] - *mid * ratio - least * (kHigh - kLow + 1) / 130.f;
        if (strength > 0.f) found.push_back({h, strength});
    }
    std::stable_sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) { return a.strength > b.strength; });
    const int hops = int(odf.size());
    for (const auto& c : found) {
        if (int(taken.size()) >= keep) break;
        // The new pitch peaks as the long window fills with it: the note began up to 150 ms before.
        // Its hit goes on the fast ear's strongest change in that stretch.
        const int centre = (c.hop * pHop) / hop;
        const int lo = std::max(1, centre - rate * 150 / 1000 / hop), hi = std::min(hops - 1, centre + rate * 40 / 1000 / hop);
        if (lo > hi) continue;
        const int at = int(std::max_element(odf.begin() + lo, odf.begin() + hi + 1) - odf.begin());
        bool clear = true;
        for (const int t : taken)
            if (std::abs(t - at) < gapHops) clear = false;
        if (clear) taken.push_back(at);
    }
}
} // namespace

std::vector<int> find_onsets(const OnsetSource& signal, const OnsetRequest& rq, int maxHits, bool* cancelled) {
    if (cancelled) *cancelled = false;
    std::vector<int> hits;
    const int length = signal.length;
    if (!signal.left || length <= 0 || maxHits <= 0) return hits;
    const int first = std::clamp(rq.first, 0, length);
    const int end = std::clamp(rq.end, first, length);
    const int rate = std::clamp(rq.rate, 4000, 384000);
    const bool tonal = rq.type == ONSET_TONAL;
    const int fftSize = 1024;
    const int bins = fftSize / 2 + 1;
    const int stride = std::max(1, rate / 22050);
    const int radius = fftSize * stride / 2;
    // Fixed upper bound on FFTs and their memory, even for a whole long source.
    const int hop = std::max(rate / 200, static_cast<int>((int64_t(end - first) + kMaxHops - 2) / (kMaxHops - 1)));
    const int hops = 1 + (end - first) / hop;
    if (hops < 3) return hits;
    // Each frame is compared with the ones 20 ms back: a soft attack rises over several hops.
    const int lag = std::max(1, (rate / 50 + hop / 2) / hop);
    const int planes = signal.mode == 2 ? 2 : 1;

    std::vector<float> window(fftSize), input(fftSize);
    std::vector<kiss_fft_cpx> spectrum(bins);
    // Bins grouped into bands, 24 per octave (one bin each where bins are wider than that), as
    // SuperFlux does: noise flicker averages out inside a band, a real hit still lifts every band.
    std::vector<int> bandOf(bins, 0), bandSize;
    for (int b = 1; b < bins; ++b) {
        bandOf[b] = b < 34 ? b : 34 + int(24 * std::log2(b / 34.0));
        if (bandOf[b] >= int(bandSize.size())) bandSize.resize(bandOf[b] + 1, 0);
        ++bandSize[bandOf[b]];
    }
    const int bands = int(bandSize.size());
    // Per plane, the last frames' bands, each spread over its neighbours (±1 band).
    constexpr int kReach = 2;   // compare with the loudest of frames lag .. lag + kReach back
    const int history = lag + kReach + 1;
    std::vector<float> past(size_t(planes) * history * bands), level(bands);
    std::vector<float> odf(hops), energy(hops), content(hops);
    // The compression knee sits 50 dB under the loudest possible band: background noise below it
    // hardly counts, everything above it counts by its loudness in dB.
    float peak = 0.f;
    for (int at = first; at < end; ++at)
        for (int p = 0; p < planes; ++p) peak = std::max(peak, std::abs(signal.sample(at, p)));
    if (peak <= 0.f) return hits;
    const float knee = 632.f / peak;
    for (int i = 0; i < fftSize; ++i)
        window[i] = .5f - .5f * std::cos(6.28318530718f * i / fftSize);
    kiss_fftr_cfg fft = kiss_fftr_alloc(fftSize, 0, nullptr, nullptr);
    if (!fft) return hits;

    const float norm = 2.f / fftSize;
    for (int h = 0; h < hops; ++h) {
        if (rq.cancellable && h % 32 == 0 && !load_tick(.90f * h / hops)) {
            kiss_fftr_free(fft);
            if (cancelled) *cancelled = true;
            return hits;
        }
        const int64_t offset = int64_t(first) + int64_t(h) * hop - radius;
        for (int p = 0; p < planes; ++p) {
            for (int i = 0; i < fftSize; ++i) {
                const int64_t frame = offset + int64_t(i) * stride;
                input[i] = frame >= 0 && frame < length ? signal.sample(static_cast<int>(frame), p) * window[i] : 0.f;
            }
            kiss_fftr(fft, input.data(), spectrum.data());
            std::fill(level.begin(), level.end(), 0.f);
            for (int b = 1; b < bins; ++b) {
                const float mag = std::hypot(spectrum[b].r, spectrum[b].i) * norm;
                energy[h] += mag * mag;
                level[bandOf[b]] += mag;
            }
            // Compressed like a dB scale, so a quiet note counts nearly as much as a loud one.
            for (int k = 1; k < bands; ++k) {
                level[k] = std::log1p(knee * level[k] / bandSize[k]);
                content[h] += level[k];
            }
            // SuperFlux (Böck & Widmer 2013): a band counts only where it rises above the loudest of
            // its neighbours a moment ago. Vibrato and noise flicker stay under that; a new note,
            // even one that does not get louder, lands on bands that were quiet.
            auto* ring = past.data() + size_t(p) * history * bands;
            auto* now = ring + size_t(h % history) * bands;
            for (int k = 1; k < bands; ++k)
                now[k] = std::max({level[k], level[std::max(1, k - 1)], level[std::min(bands - 1, k + 1)]});
            if (h < lag + kReach) continue;
            for (int k = 1; k < bands; ++k) {
                float before = 0.f;
                for (int j = lag; j <= lag + kReach; ++j)
                    before = std::max(before, ring[size_t((h + history - j) % history) * bands + k]);
                odf[h] += std::max(0.f, level[k] - before);
            }
        }
    }
    kiss_fftr_free(fft);

    const float loudest = *std::max_element(energy.begin(), energy.end());
    if (loudest < 1e-9f) return hits;
    const float sens = std::clamp(rq.sensitivity, 0, 255) / 255.f;
    // A hit must be `ratio` times above the sound around it (one loud consonant or crash must not
    // hide the notes, so nothing is measured against the strongest hit), and at least `least` on the
    // dB-like scale (the flicker of a ringing tail over near silence never counts). Both fall
    // geometrically with SENS: 00 strict, 40 the tested default, FF almost anything.
    const auto along = [&](float at0, float at40, float atFF) {
        return sens <= .25f ? at0 * std::pow(at40 / at0, sens / .25f) : at40 * std::pow(atFF / at40, (sens - .25f) / .75f);
    };
    const float ratio = along(8.f, 2.75f, 1.15f), least = along(24.f, 7.4f, 1.5f) * bands / 400.f;
    // The silence floor, below the loudest frame: room tails and hiss are never hits.
    const float silence = loudest * (tonal ? 1e-5f : 1e-6f);   // -50 / -60 dB
    // A hit must stand out from the half second around it, not from the whole selection.
    const int around = std::max(2, rate / 2 / hop);
    const int peakSpan = std::max(1, rate * 30 / 1000 / hop);
    std::vector<float> scratch;
    std::vector<Candidate> candidates;
    for (int h = std::max(1, lag); h < hops; ++h) {
        // The change must be a real part of what sounds, not rounding in a held tone.
        bool peak = odf[h] > content[h] * (.02f - .015f * sens);
        for (int k = std::max(0, h - peakSpan); peak && k <= std::min(hops - 1, h + peakSpan); ++k)
            if (k != h && (odf[k] > odf[h] || (k < h && odf[k] == odf[h]))) peak = false;
        if (!peak) continue;
        float after = 0.f;
        for (int k = h; k < std::min(hops, h + 4); ++k) after = std::max(after, energy[k]);
        if (after < silence) continue;
        scratch.assign(odf.begin() + std::max(0, h - around), odf.begin() + std::min(hops, h + around + 1));
        const auto mid = scratch.begin() + scratch.size() / 2;
        std::nth_element(scratch.begin(), mid, scratch.end());
        const float strength = odf[h] - *mid * ratio - least;
        if (strength <= 0.f) continue;
        candidates.push_back({h, strength});
    }
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate& a, const Candidate& b) { return a.strength > b.strength; });
    // Strongest first: the real attack wins its cluster and weaker neighbours merge into its slice.
    // DRUMS keeps flams and 32nd-note rolls apart; TONAL merges a note's hammer and string, a consonant and vowel.
    const int gapMs = tonal ? 150 - int(90 * sens) : 60 - int(30 * sens);
    const int gapHops = std::max(1, (rate / 1000 * gapMs) / hop);
    const int keep = std::min(maxHits, rq.count > 0 ? rq.count : maxHits);
    std::vector<int> taken;
    for (const auto& c : candidates) {
        if (int(taken.size()) >= keep) break;
        bool clear = true;
        for (const int t : taken)
            if (std::abs(t - c.hop) < gapHops) clear = false;
        if (clear) taken.push_back(c.hop);
    }
    if (tonal && int(taken.size()) < keep)
        add_new_pitches(signal, first, end, rate, planes, knee, ratio, least, gapHops, hop, odf, taken, keep);
    std::sort(taken.begin(), taken.end());

    const int search = std::max(radius, hop * (lag + 1));
    for (const int h : taken) {
        const int center = first + h * hop;
        int frame = soft_start(signal, center, rate, first, end);
        if (frame < 0) frame = refine_onset(signal, center, search, rate, first, end);
        if (frame < 0) frame = center;
        if (frame <= first || frame >= end - rate / 100) continue;   // a sliver at the very end is no slice
        // Zero padding can spread a sustained tone across the FFT bins as the
        // file ends. In that last window require a real rise in the PCM too.
        if (center >= length - radius) {
            const int span = std::min({std::max(1, rate / 125), frame, length - frame});
            float before = 0.f, after = 0.f;
            for (int i = 0; i < span; ++i) {
                before += signal.activity(frame - span + i);
                after += signal.activity(frame + i);
            }
            if (after <= before * 1.25f + .00005f * span) continue;
        }
        if (!hits.empty() && frame - hits.back() < rate / 100) continue;   // refined onto the same edge
        hits.push_back(frame);
    }
    return hits;
}

} // namespace pt
