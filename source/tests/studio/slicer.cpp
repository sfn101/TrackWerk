// The sample editor's hit finder (onset-detector.h, specs/slicer-enhancements.md phase 1): the lesson
// piano with TYPE TONAL, a drum loop with TYPE DRUMS, COUNT, silence, a held tone, and the time it takes.
#include "onset-detector.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

#ifndef PT_TREE
#error "PT_TREE must name the source tree (for the piano fixture)"
#endif

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

// A 16-bit PCM mono WAV, as the fixture is.
std::vector<float> read_wav(const char* path, int& rate) {
    std::vector<float> out;
    FILE* f = std::fopen(path, "rb");
    if (!f) return out;
    std::vector<unsigned char> d;
    unsigned char buf[65536];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) d.insert(d.end(), buf, buf + n);
    std::fclose(f);
    for (size_t p = 12; p + 8 <= d.size();) {
        uint32_t size;
        std::memcpy(&size, &d[p + 4], 4);
        if (!std::memcmp(&d[p], "fmt ", 4) && p + 16 <= d.size()) std::memcpy(&rate, &d[p + 12], 4);
        if (!std::memcmp(&d[p], "data", 4))
            for (size_t i = 0; i + 2 <= size && p + 8 + i + 2 <= d.size(); i += 2) {
                int16_t s;
                std::memcpy(&s, &d[p + 8 + i], 2);
                out.push_back(s / 32768.f);
            }
        p += 8 + size + (size & 1);
    }
    return out;
}

std::vector<int> find(const std::vector<float>& pcm, int rate, int type, int sens, int count = 0) {
    pt::OnsetRequest rq;
    rq.end = static_cast<int>(pcm.size());
    rq.rate = rate;
    rq.type = type;
    rq.sensitivity = sens;
    rq.count = count;
    return pt::find_onsets(pt::OnsetSource{pcm.data(), nullptr, 0, static_cast<int>(pcm.size())}, rq, 128);
}

double nearest(const std::vector<int>& hits, int rate, double t) {
    double best = 1e9;
    for (const int h : hits) best = std::min(best, std::fabs(h / double(rate) - t));
    return best;
}
} // namespace

int main() {
    // ── The lesson piano: Gymno Flip's 18 chops, where each note of the opening starts (demo_song.cpp). ──
    int rate = 0;
    const auto piano = read_wav(PT_TREE "/tests/studio/fixtures/piano-gymnopedie-chops.wav", rate);
    check(rate == 22050 && piano.size() > size_t(rate) * 19, "the piano fixture loads");
    const double cuts[] = {0.81, 2.39, 3.19, 4.90, 5.72, 7.39, 8.21, 9.87, 10.61, 11.28, 11.99,
                           12.77, 13.45, 14.13, 14.82, 15.56, 16.29, 17.10};

    const auto t0 = std::chrono::steady_clock::now();
    const auto hits = find(piano, rate, pt::ONSET_TONAL, 64);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("      TONAL at SENS 40: %zu hits in %.0f ms\n", hits.size(), ms);
    int found = 0, stray = 0;
    for (const double c : cuts) found += nearest(hits, rate, c) < .03;
    for (const int h : hits) {
        const double t = h / double(rate);
        if (t < cuts[0] - .1 || t > 17.5) continue;   // past the 18 chops the piece goes on: real notes
        bool near = false;
        for (const double c : cuts) near = near || std::fabs(t - c) < .03;
        stray += !near;
    }
    check(found == 18, "TONAL: every chop point has a hit within 30 ms");
    check(stray == 0, "TONAL: no hit inside the opening that is not a note start");
    check(hits.size() >= 16 && hits.size() <= 22, "TONAL: 16-22 hits on the whole 20 s (was 93)");

    const auto eight = find(piano, rate, pt::ONSET_TONAL, 64, 8);
    int eightNear = 0;
    for (const int h : eight)
        for (const double c : cuts)
            if (std::fabs(h / double(rate) - c) < .03) { ++eightNear; break; }
    check(eight.size() == 8, "COUNT 08: exactly 8 hits");
    check(eightNear == 8, "COUNT 08: all 8 on note starts");
    check(find(piano, rate, pt::ONSET_TONAL, 0).size() < hits.size(), "SENS 00 finds fewer than SENS 40");
    check(ms < 2000, "a 20 s scan takes under 2 s");

    // ── A drum loop: 2 bars at 120 BPM, kick on 1 and 3, snare on 2 and 4, hats on every eighth. ──
    const int r = 44100;
    std::vector<float> loop(size_t(r) * 4 + r / 2, 0.f);
    unsigned seed = 1;
    const auto noise = [&] {
        seed = seed * 1664525u + 1013904223u;
        return int(seed >> 9) / 4194304.f - 1.f;
    };
    std::vector<double> times;
    for (int k = 0; k < 16; ++k) {
        const double t = .05 + k * .25;
        times.push_back(t);
        for (int what : {2, k % 4 == 0 ? 0 : k % 4 == 2 ? 1 : -1}) {
            if (what < 0) continue;
            const int len = what == 0 ? r / 4 : what == 1 ? r / 6 : r / 20;
            const float gain = what == 0 ? .9f : what == 1 ? .7f : k % 2 ? .25f : .4f;
            for (int i = 0; i < len; ++i) {
                const float e = std::exp(-6.f * i / len);
                float v = noise();
                if (what == 0) v = std::sin(6.2831853f * (50.f + 80.f * std::exp(-30.f * i / r)) * i / r);
                if (what == 1) v = .5f * v + .5f * std::sin(6.2831853f * 190.f * i / r);
                loop[size_t(int(t * r) + i)] += gain * e * v;
            }
        }
    }
    for (const int sens : {64, 255}) {
        const auto drums = find(loop, r, pt::ONSET_DRUMS, sens);
        bool all = drums.size() == 16;
        for (const double t : times) all = all && nearest(drums, r, t) < .01;
        if (!all) { for (int h : drums) std::printf(" %.4f", h / double(r)); std::printf("\n"); }
        check(all, sens == 64 ? "DRUMS at SENS 40: 16 hits, each within 10 ms, no doubles"
                              : "DRUMS at SENS FF: still 16, no doubles");
    }

    // ── Nothing to find: silence and a held tone. ──
    const std::vector<float> silence(size_t(r) * 3, 0.f);
    std::vector<float> tone(size_t(r) * 3);
    for (size_t i = 0; i < tone.size(); ++i) tone[i] = .5f * std::sin(6.2831853f * 440.f * i / r);
    for (const int type : {pt::ONSET_DRUMS, pt::ONSET_TONAL}) {
        check(find(silence, r, type, 255).empty(), type ? "TONAL: no hits in silence" : "DRUMS: no hits in silence");
        for (int h : find(tone, r, type, 255)) std::printf("      tone hit %.4f\n", h / double(r));
        check(find(tone, r, type, 255).empty(), type ? "TONAL: no hits in a held tone" : "DRUMS: no hits in a held tone");
    }

    std::printf("%s\n", failures ? "ptslicer-check FAILED" : "ptslicer-check passed");
    return failures ? 1 : 0;
}
