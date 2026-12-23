// MELLOTRON (synth.h): reads mellotron-tapes.bin (make-tapes.py writes it) into mello::kBank. The file is
// untrusted: every count, offset and zone is checked, and a bad or missing file leaves the bank empty (silent
// keys). Adapter: GPL-3.0-or-later. The tapes: Taijiguy, CC BY 4.0 (make-tapes.py).
#include "tapes.h"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "ui/std_filesystem.h"

namespace mello {
Instrument kBank[tw_synth_mellotron::kMaxSets] = {};
int kBankSize = 0;
}  // namespace mello

namespace tw_synth_mellotron {
namespace {

struct Set {
    char name[33] = {}, label[17] = {};
    mello::Zone zones[kMaxZones] = {};
    std::vector<int16_t> pcm;
};
Set g_sets[kMaxSets];

uint32_t u32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }

// Reads the file into g_sets; the number of sets read, or 0 on any fault.
int read_tapes(const std::string& path) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return 0;
    std::vector<unsigned char> b;
    unsigned char chunk[65536];
    for (size_t n; (n = std::fread(chunk, 1, sizeof(chunk), f)) > 0;) {
        b.insert(b.end(), chunk, chunk + n);
        if (b.size() > (64u << 20)) break;   // far larger than any tape file
    }
    std::fclose(f);
    size_t at = 0;
    auto need = [&](size_t n) { return b.size() - at >= n; };
    if (!need(12) || std::memcmp(b.data(), "TWMELLO1", 8) != 0) return 0;
    const uint32_t sets = u32(&b[8]);
    at = 12;
    if (sets == 0 || sets > kMaxSets) return 0;
    for (uint32_t s = 0; s < sets; ++s) {
        Set& set = g_sets[s];
        if (!need(56)) return 0;
        std::memcpy(set.name, &b[at], 32);
        std::memcpy(set.label, &b[at + 32], 16);
        const uint32_t rate = u32(&b[at + 48]), zones = u32(&b[at + 52]);
        at += 56;
        if (rate < 8000 || rate > 192000 || zones == 0 || zones > kMaxZones || !need(zones * 20 + 4)) return 0;
        for (uint32_t z = 0; z < zones; ++z, at += 20) {
            mello::Zone& d = set.zones[z];
            d.keyLo = b[at];
            d.keyHi = b[at + 1];
            d.root = b[at + 2];
            d.cents = static_cast<int8_t>(b[at + 3]);
            d.start = u32(&b[at + 4]);
            d.end = u32(&b[at + 8]);
            d.loopStart = u32(&b[at + 12]);
            d.loopEnd = u32(&b[at + 16]);
        }
        const uint32_t samples = u32(&b[at]);
        at += 4;
        if (samples > (16u << 20) || !need(size_t(samples) * 2)) return 0;
        set.pcm.resize(samples);
        for (uint32_t i = 0; i < samples; ++i) set.pcm[i] = static_cast<int16_t>(b[at + 2 * i] | b[at + 2 * i + 1] << 8);
        at += size_t(samples) * 2;
        // The engine's interpolation reads one sample past the loop end (or the end of a one-shot).
        for (uint32_t z = 0; z < zones; ++z) {
            const mello::Zone& d = set.zones[z];
            const bool looped = d.loopEnd > d.loopStart;
            if (d.keyLo > d.keyHi || d.keyHi > 127 || d.root > 127 || d.start >= d.end || d.end > samples ||
                d.loopStart > d.loopEnd || d.loopEnd > d.end || (looped && d.loopStart < d.start) ||
                (looped ? d.loopEnd : d.end) + 2 > samples)
                return 0;
        }
        mello::kBank[s] = {set.name, set.label, set.pcm.data(), set.zones, static_cast<uint8_t>(zones), rate};
    }
    return static_cast<int>(sets);
}

}  // namespace

int load_tapes() {
    static const int sets = [] {
        // shortcut: the Lab's data folder (pt-ui's), read here; at the move into the app the host passes its root.
        const int n = read_tapes(pt::ui::default_app_root() + "/Sounds/Built-in/" + kTapesFile);
        mello::kBankSize = n;
        return n;
    }();
    return sets;
}

}  // namespace tw_synth_mellotron
