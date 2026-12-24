// D500 (synth.h): reads d500-data.bin (make-data.py writes it). The file is untrusted: every count, size and
// index is checked, and a fault drops the whole file (no patches, silent notes). Adapter: GPL-3.0-or-later.
#include "data.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "studio/folder_synth.h"

namespace tw_synth_d500 {
namespace {

uint32_t u32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
float f32(const unsigned char* p) { const uint32_t u = u32(p); float f; std::memcpy(&f, &u, 4); return f; }

bool read_data(const std::string& path, Data& d) {
    std::FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    std::vector<unsigned char> b;
    unsigned char chunk[65536];
    for (size_t n; (n = std::fread(chunk, 1, sizeof(chunk), f)) > 0;) {
        b.insert(b.end(), chunk, chunk + n);
        if (b.size() > (128u << 20)) break;   // far larger than the real file
    }
    std::fclose(f);
    size_t at = 0;
    auto need = [&](size_t n) { return b.size() - at >= n; };
    if (!need(12) || std::memcmp(b.data(), "TWD500D1", 8) != 0) return false;
    const uint32_t samples = u32(&b[8]);
    at = 12;
    if (samples > 255) return false;
    for (uint32_t s = 0; s < samples; ++s) {
        if (!need(52)) return false;
        la::Sample smp;
        smp.id.assign(reinterpret_cast<const char*>(&b[at]), strnlen(reinterpret_cast<const char*>(&b[at]), 32));
        smp.rate = f32(&b[at + 32]);
        smp.root_note = f32(&b[at + 36]);
        smp.loop_start = static_cast<int32_t>(u32(&b[at + 40]));
        smp.loop_end = static_cast<int32_t>(u32(&b[at + 44]));
        const uint32_t frames = u32(&b[at + 48]);
        at += 52;
        if (!(smp.rate >= 8000.f && smp.rate <= 192000.f) || !(smp.root_note >= 0.f && smp.root_note <= 127.f) ||
            frames == 0 || frames > (8u << 20) || !need(size_t(frames) * 4))
            return false;
        // A loop must lie inside the sample, or be none at all (-1).
        if (!(smp.loop_start == -1 && smp.loop_end == -1) &&
            (smp.loop_start < 0 || smp.loop_end <= smp.loop_start || static_cast<uint32_t>(smp.loop_end) > frames))
            return false;
        smp.data.resize(frames);
        for (uint32_t i = 0; i < frames; ++i) {
            const float v = f32(&b[at + 4 * i]);
            smp.data[i] = v >= -4.f && v <= 4.f ? v : 0.f;   // NaN and wild values: silence
        }
        at += size_t(frames) * 4;
        d.bank.add(std::move(smp));
    }
    if (!need(4)) return false;
    const uint32_t patches = u32(&b[at]);
    at += 4;
    if (patches == 0 || patches > static_cast<uint32_t>(kMaxPatches)) return false;
    const int p1 = d.bank.find("atk_marimba"), p2 = d.bank.find("loop_strings");
    for (uint32_t p = 0; p < patches; ++p) {
        if (!need(36)) return false;
        std::memcpy(d.names[p], &b[at], 32);
        const uint32_t values = u32(&b[at + 32]);
        at += 36;
        if (values > 1000 || !need(size_t(values) * 28)) return false;
        Patch& patch = d.patches[p] = init_patch(p1, p2);
        for (float& x : d.panel[p]) x = std::numeric_limits<float>::quiet_NaN();
        for (uint32_t v = 0; v < values; ++v, at += 28) {
            char id[25] = {};
            std::memcpy(id, &b[at], 24);
            const float x = f32(&b[at + 24]);
            if (!std::isfinite(x)) continue;
            apply(patch, id, x);
            for (int i = 0; i < kExtCount; ++i)
                if (std::strcmp(entries()[i].id, id) == 0) { d.panel[p][i] = x; break; }
        }
        // What the engine indexes with: a sample in the bank (or none), a structure 1..7, a key in range.
        for (la::ToneSpec& t : patch.spec.tone) {
            for (la::PartialSpec& ps : t.partial) {
                if (ps.sample >= d.bank.size()) ps.sample = -1;
                for (la::LfoRoute* r : {&ps.pw_lfo, &ps.pitch_lfo, &ps.tva_lfo, &ps.tvf.lfo})
                    if (r->lfo < 0 || r->lfo >= la::kNumLfos) r->lfo = 0;
            }
            if (t.structure < 1 || t.structure > 7) t.structure = 1;
        }
        d.namePtrs[p] = d.names[p];
    }
    d.patchCount = static_cast<int>(patches);
    return true;
}

}  // namespace

const Data& data() {
    // Made once and kept for the program's life: the voices read its samples on the audio thread.
    static const Data* const d = [] {
        auto* fresh = new Data;
        if (!read_data(studio::data_root() + "/Sounds/Built-in/" + kDataFile, *fresh)) {
            delete fresh;
            fresh = new Data;
        }
        fresh->sampleNames[0] = "Stored";
        for (int i = 0; i < fresh->bank.size() && i < 255; ++i) fresh->sampleNames[i + 1] = fresh->bank.get(i)->id.c_str();
        return fresh;
    }();
    return *d;
}

}  // namespace tw_synth_d500
