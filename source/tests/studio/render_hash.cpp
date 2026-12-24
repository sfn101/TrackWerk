// ptrender-hash: a hash of the exact rendered audio, to prove that an engine change is bit-identical.
//   ptrender-hash [song files]   default: the demo songs, then the built cases below
// Run it before and after the change on the same machine and compare the lines: hashes differ between compilers.
// The time is the best of three renders.
#include "audio-engine.h"
#include "songcore/host.h"
#include "studio/punch.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <string>
#include <vector>

namespace {
namespace fsys = std::filesystem;
constexpr int kRate = 48000, kBlock = 256;

// The engine seeds its RND and DRNK shapes from the clock: pinned here, or no two renders match.
template <auto Member>
struct Grab { friend uint32_t& entropy(AudioEngine& e) { return e.*Member; } };
template struct Grab<&AudioEngine::noteSeedEntropy>;
uint32_t& entropy(AudioEngine& e);

struct Hash {
    uint64_t h = 1469598103934665603ull;
    void add(const float* p, int n) {
        for (int i = 0; i < n; ++i) { uint32_t w; std::memcpy(&w, p + i, 4); h = (h ^ w) * 1099511628211ull; }
    }
};
struct Rig {
    std::unique_ptr<AudioEngine> engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), kRate};
};

// `before(block)` runs ahead of each block: the pads, mutes and stops a case plays.
bool play(const char* name, int seconds, const std::function<bool(Rig&)>& build,
          const std::function<void(Rig&, int)>& before = nullptr) {
    Hash h;   // over all three runs: some engines count their notes across the process, so run 2 may differ from run 1
    double best = 1e9;
    float peak = 0.f;
    for (int run = 0; run < 3; ++run) {
        Rig r;
        if (!build(r)) { std::printf("%-28s could not be built\n", name); return false; }
        r.host.sequencer().seed_rng(1);
        r.host.play_song(0);
        entropy(*r.engine) = 1;
        double busy = 0;
        float buf[kBlock * 2];
        for (int b = 0; b < seconds * kRate / kBlock; ++b) {
            r.host.poll();
            if (before) before(r, b);
            const auto t0 = std::chrono::steady_clock::now();
            r.engine->renderOffline(kBlock, buf, kRate);
            busy += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
            h.add(buf, kBlock * 2);
            for (float x : buf) peak = std::max(peak, std::fabs(x));
        }
        best = std::min(best, busy);
    }
    std::printf("%-28s %016llx  peak %.3f  %8.1f ms for %d s\n", name, (unsigned long long)h.h,
                peak, best, seconds);
    std::fflush(stdout);
    return true;
}

// Notes on two tracks with long gaps, so the returns wake, ring out and sleep.
void notes(songcore::Project& p, int instrument, int second) {
    p.tempo = 120;
    for (int t = 0; t < 2; ++t) {
        p.tracks[t].chainRefs = {t};
        p.chains[t].phraseRefs[0] = t;
        auto& s = p.phrases[t].steps;
        s[0].note = songcore::Note{0, 3 + t}; s[0].instrument = t ? second : instrument; s[0].volume = 0x7F;
        s[6 + t].note = songcore::Note{7, 3}; s[6 + t].instrument = t ? second : instrument; s[6 + t].volume = 0x60;
    }
}
bool soundfont(Rig& r, bool chain, bool sends) {
    r.host.new_project();
    const std::string sf = std::string(PT_TREE) + "/tests/studio/fixtures/tone.sf2";
    if (!r.host.load_soundfont(0, sf) || !r.host.load_soundfont(1, sf)) return false;
    auto& p = r.host.edit_project();
    notes(p, 0, 1);
    if (chain) { p.instruments[0].drive = 0x40; p.instruments[1].filterType = "lp"; p.instruments[1].filterCut = 0x60; p.instruments[1].filterRes = 0x40; }
    if (sends) for (int i = 0; i < 2; ++i) { p.instruments[i].reverbSend = 0x60; p.instruments[i].delaySend = 0x50; }
    r.host.push_params();
    return true;
}

// Punch alone, on samples no song holds: -0, NaN and infinity, at block sizes that cross the ring's end.
void punch_alone() {
    studio::PunchProcessor p;
    Hash h;
    uint32_t seed = 1;
    const auto rnd = [&] { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; };
    std::vector<float> buf(1024);
    double busy = 0;
    for (int b = 0; b < 12000; ++b) {
        const int frames = 1 + int(rnd() % 512);
        for (int i = 0; i < frames * 2; ++i) buf[i] = (int(rnd() % 20001) - 10000) / 9000.f;
        if (b % 7 == 0) buf[rnd() % (frames * 2)] = -0.f;
        if (b % 97 == 0) buf[rnd() % (frames * 2)] = std::numeric_limits<float>::quiet_NaN();
        if (b % 131 == 0) buf[rnd() % (frames * 2)] = -std::numeric_limits<float>::infinity();
        const int request = b % 120 >= 100 ? 1 + (b / 120) % studio::kPunchCount : 0;
        const auto t0 = std::chrono::steady_clock::now();
        p.process(buf.data(), frames, kRate, request, 120);
        if (!request) busy += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        h.add(buf.data(), frames * 2);
    }
    std::printf("%-28s %016llx  %38.1f ms idle\n", "punch alone", (unsigned long long)h.h, busy);
}
}  // namespace

int main(int argc, char** argv) {
    std::vector<fsys::path> songs;
    for (int i = 1; i < argc; ++i)   // the host-check runner passes a scratch path: not a song
        if (fsys::path(argv[i]).extension() == ".twx") songs.push_back(argv[i]);
    const bool given = !songs.empty();
    if (songs.empty())
        for (const auto& e : fsys::recursive_directory_iterator(fsys::path(PT_TREE) / "content/Projects/Demos"))
            if (e.path().extension() == ".twx") songs.push_back(e.path());
    std::sort(songs.begin(), songs.end());
    bool ok = true;
    for (const auto& s : songs)
        ok &= play(s.stem().string().c_str(), 40, [&](Rig& r) { return r.host.load_project_file(s.string(), s.parent_path().string()); });
    if (given) return ok ? 0 : 1;

    const fsys::path demo = songs.empty() ? fsys::path() : songs.front();
    const auto load = [&](Rig& r) { return r.host.load_project_file(demo.string(), demo.parent_path().string()); };
    ok &= play("punch pads in a song", 30, load, [](Rig& r, int b) {
        r.engine->studioRack.punch.store(b % 400 >= 340 ? 1 + (b / 400) % studio::kPunchCount : 0);
    });
    ok &= play("mutes, solos and a stop", 20, load, [](Rig& r, int b) {
        if (b % 200 == 90) r.engine->setTrackMuted((b / 200) % 8, true);
        if (b % 200 == 180) r.engine->setTrackMuted((b / 200) % 8, false);
        if (b == 3000) r.host.stop();
        if (b == 3200) r.host.play_song(0);
    });
    for (int c = 0; c < 4; ++c) {
        static const char* names[] = {"soundfont, dry", "soundfont, drive + filter", "soundfont, sends", "soundfont, all"};
        ok &= play(names[c], 40, [c](Rig& r) { return soundfont(r, c & 1, c & 2); }, [](Rig& r, int b) {
            if (b == 1000) r.engine->setTrackMuted(1, true);
            if (b == 1500) r.engine->setTrackMuted(1, false);
            if (b == 2600) r.host.stop();        // 20 s of tail: the returns fall asleep
            if (b == 6200) r.host.play_song(0);  // ...and wake
        });
    }
    punch_alone();
    return ok ? 0 : 1;
}
