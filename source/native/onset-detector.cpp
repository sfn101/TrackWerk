/* The sample editor's hit finder. DRUMS: spectral flux on linear magnitudes, for sharp attacks.
   TONAL: flux on log magnitudes plus the complex-domain change (pitch and phase), for soft and
   sustained notes. Both then pick peaks against a local median, keep the strongest of each
   cluster, and drop anything near silence. See specs/slicer-enhancements.md, phase 1. */
#include "onset-detector.h"
#include "common/load_progress.h"
#include "kissfft/kiss_fftr.h"

#include <algorithm>
#include <cmath>
#include <complex>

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
    const int top = int(std::max_element(level.begin() + std::max(0, n - 60), level.end()) - level.begin());
    const float base = *std::min_element(level.begin(), level.begin() + top + 1);
    const float quiet = base + .25f * (level[top] - base);
    // Quiet for 5 ms in a row: a dip inside the attack (hammer, then strings) is not its start.
    int at = top, run = 0, lastQuiet = 0;
    while (at > 0 && run < 5) {
        if (level[--at] > quiet) run = 0;
        else if (run++ == 0) lastQuiet = at;
    }
    return lo + (run ? lastQuiet : 0) * ms;
}

struct Candidate {
    int hop;
    float strength;
};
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
    const int fftSize = tonal ? 1024 : 512;
    const int bins = fftSize / 2 + 1;
    const int stride = std::max(1, rate / 22050);
    const int radius = fftSize * stride / 2;
    // Fixed upper bound on FFTs and their memory, even for a whole long source.
    const int hop = std::max(rate / 200, static_cast<int>((int64_t(end - first) + kMaxHops - 2) / (kMaxHops - 1)));
    const int hops = 1 + (end - first) / hop;
    if (hops < 3) return hits;
    // TONAL compares each frame with the one 20 ms back: a soft attack rises over several hops.
    const int lag = tonal ? std::max(1, (rate / 50 + hop / 2) / hop) : 1;
    const int planes = signal.mode == 2 ? 2 : 1;

    std::vector<float> window(fftSize), input(fftSize);
    std::vector<kiss_fft_cpx> spectrum(bins);
    // Per plane, the last `2 * lag` frames of compressed spectra (TONAL) or magnitudes (DRUMS).
    const int history = 2 * lag + 1;
    std::vector<std::complex<float>> past(size_t(planes) * history * bins);
    std::vector<float> odf(hops), energy(hops), content(hops);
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
            auto* ring = past.data() + size_t(p) * history * bins;
            auto* now = ring + size_t(h % history) * bins;
            const auto* back1 = ring + size_t((h + history - lag) % history) * bins;
            const auto* back2 = ring + size_t((h + history - 2 * lag) % history) * bins;
            for (int b = 1; b < bins; ++b) {
                const std::complex<float> x(spectrum[b].r * norm, spectrum[b].i * norm);
                const float mag = std::abs(x);
                energy[h] += mag * mag;
                if (!tonal) {
                    now[b] = mag;
                    content[h] += mag;
                    if (h >= 1) odf[h] += std::max(0.f, mag - back1[b].real());
                    continue;
                }
                // Compressed like a dB scale, so a quiet note counts nearly as much as a loud one.
                const float c = std::log1p(1000.f * mag);
                content[h] += c;
                now[b] = mag > 1e-12f ? x * (c / mag) : std::complex<float>(0.f, 0.f);
                if (h < lag) continue;
                const float c1 = std::abs(back1[b]);
                const float rise = c - c1;
                if (rise <= 0.f) continue;   // rectified: only what gets louder or starts
                odf[h] += rise;
                if (h < 2 * lag || c1 <= 0.f) continue;
                // The steady tone predicted from the two frames before: same level, phase advancing
                // at the same rate. What differs from it is a new note, even one that did not get louder.
                const float c2 = std::abs(back2[b]);
                if (c2 <= 0.f) continue;
                const std::complex<float> u1 = back1[b] / c1, u2 = back2[b] / c2;
                odf[h] += .5f * std::abs(now[b] - c1 * u1 * u1 * std::conj(u2));
            }
        }
    }
    kiss_fftr_free(fft);

    const float loudest = *std::max_element(energy.begin(), energy.end());
    if (loudest < 1e-9f) return hits;
    const float sens = std::clamp(rq.sensitivity, 0, 255) / 255.f;
    // The silence floor, below the loudest frame: room tails and hiss are never hits.
    const float silence = loudest * (tonal ? 1e-5f : 1e-6f);   // -50 / -60 dB
    // A hit must stand out from the half second around it, not from the whole selection.
    const int around = std::max(2, rate / 2 / hop);
    const int peakSpan = tonal ? std::max(1, rate * 30 / 1000 / hop) : 1;
    std::vector<float> scratch;
    std::vector<Candidate> candidates;
    float strongest = 0.f;
    for (int h = std::max(1, lag); h < hops; ++h) {
        // The change must be a real part of what sounds, not rounding in a held tone.
        bool peak = odf[h] > content[h] * (.11f - .075f * sens);
        for (int k = std::max(0, h - peakSpan); peak && k <= std::min(hops - 1, h + peakSpan); ++k)
            if (k != h && (odf[k] > odf[h] || (k < h && odf[k] == odf[h]))) peak = false;
        if (!peak) continue;
        float after = 0.f;
        for (int k = h; k < std::min(hops, h + 4); ++k) after = std::max(after, energy[k]);
        if (after < silence) continue;
        scratch.assign(odf.begin() + std::max(0, h - around), odf.begin() + std::min(hops, h + around + 1));
        const auto mid = scratch.begin() + scratch.size() / 2;
        std::nth_element(scratch.begin(), mid, scratch.end());
        const float strength = odf[h] - *mid * (1.5f - sens);
        if (strength <= 0.f) continue;
        candidates.push_back({h, strength});
        strongest = std::max(strongest, strength);
    }
    // The floor rises as SENS falls: at 00 only hits half as strong as the strongest, at FF nearly all.
    // TONAL falls faster: soft notes stand out far less than a drum hit does.
    const float floor = strongest * .5f * std::pow(tonal ? .005f : .03f, sens);
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate& a, const Candidate& b) { return a.strength > b.strength; });
    // Strongest first: the real attack wins its cluster and weaker neighbours merge into its slice.
    const int gapMs = tonal ? 250 - int(150 * sens) : 60 - int(30 * sens);
    const int gapHops = std::max(1, (rate / 1000 * gapMs) / hop);
    const int keep = std::min(maxHits, rq.count > 0 ? rq.count : maxHits);
    std::vector<int> taken;
    for (const auto& c : candidates) {
        if (int(taken.size()) >= keep) break;
        if (rq.count <= 0 && c.strength < floor) break;
        bool clear = true;
        for (const int t : taken)
            if (std::abs(t - c.hop) < gapHops) clear = false;
        if (clear) taken.push_back(c.hop);
    }
    std::sort(taken.begin(), taken.end());

    const int search = std::max(radius, hop * (lag + 1));
    for (const int h : taken) {
        const int center = first + h * hop;
        int frame = soft_start(signal, center, rate, first, end);
        if (frame < 0) frame = refine_onset(signal, center, search, rate, first, end);
        if (frame < 0) frame = center;
        if (frame <= first || frame >= end) continue;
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
