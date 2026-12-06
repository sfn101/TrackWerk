#include "midi_file.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace lab {

namespace {
constexpr size_t kMaxEvents = 4000000;   // a bound on a hostile file, far above any real song

struct Raw {
    uint64_t tick;
    uint32_t order;   // file order, so equal ticks keep their sequence
    bool     tempo;
    uint32_t usPerQuarter;
    uint8_t  status, d1, d2;
};

struct Reader {
    const uint8_t* p;
    const uint8_t* end;
    bool ok = true;
    uint8_t byte() {
        if (p >= end) { ok = false; return 0; }
        return *p++;
    }
    uint32_t be(int n) {
        uint32_t v = 0;
        for (int i = 0; i < n; ++i) v = (v << 8) | byte();
        return v;
    }
    uint32_t varlen() {
        uint32_t v = 0;
        for (int i = 0; i < 4; ++i) {
            const uint8_t b = byte();
            v = (v << 7) | (b & 0x7F);
            if (!(b & 0x80)) return v;
        }
        ok = false;
        return 0;
    }
    bool skip(uint32_t n) {
        if (static_cast<size_t>(end - p) < n) { ok = false; return false; }
        p += n;
        return true;
    }
};
}  // namespace

bool parse_midi(const std::vector<uint8_t>& data, MidiFile& out) {
    out = MidiFile{};
    Reader r{data.data(), data.data() + data.size()};
    if (r.be(4) != 0x4D546864 /*MThd*/) return false;
    const uint32_t hlen = r.be(4);
    if (!r.ok || hlen < 6) return false;
    r.be(2);   // format: 0 and 1 read the same way here
    const uint32_t tracks = r.be(2);
    const uint32_t division = r.be(2);
    if (!r.ok || !r.skip(hlen - 6)) return false;
    if (division == 0 || (division & 0x8000)) return false;   // shortcut: SMPTE time is not read

    std::vector<Raw> raw;
    uint32_t order = 0;
    for (uint32_t t = 0; t < tracks && r.p < r.end; ++t) {
        const uint32_t id = r.be(4), len = r.be(4);
        if (!r.ok || static_cast<size_t>(r.end - r.p) < len) return false;
        if (id != 0x4D54726B /*MTrk*/) { r.skip(len); continue; }
        Reader tr{r.p, r.p + len};
        r.p += len;
        uint64_t tick = 0;
        uint8_t running = 0;
        while (tr.ok && tr.p < tr.end) {
            tick += tr.varlen();
            uint8_t s = tr.byte();
            if (s == 0xFF) {   // meta
                const uint8_t type = tr.byte();
                const uint32_t n = tr.varlen();
                if (type == 0x51 && n == 3) raw.push_back({tick, order++, true, tr.be(3), 0, 0, 0});
                else if (!tr.skip(n)) break;
                if (type == 0x2F) break;   // end of track
                continue;
            }
            if (s == 0xF0 || s == 0xF7) { tr.skip(tr.varlen()); continue; }
            uint8_t d1;
            if (s < 0x80) {   // running status: this byte is the first data byte
                if (!running) return false;
                d1 = s;
                s = running;
            } else {
                running = s;
                d1 = tr.byte();
            }
            const uint8_t hi = s & 0xF0;
            const uint8_t d2 = (hi == 0xC0 || hi == 0xD0) ? 0 : tr.byte();
            if (!tr.ok) break;
            raw.push_back({tick, order++, false, 0, s, static_cast<uint8_t>(d1 & 0x7F), static_cast<uint8_t>(d2 & 0x7F)});
            if (raw.size() > kMaxEvents) return false;
        }
    }
    std::sort(raw.begin(), raw.end(), [](const Raw& a, const Raw& b) {
        return a.tick != b.tick ? a.tick < b.tick : a.order < b.order;
    });

    double seconds = 0, secPerTick = 0.5 / division;   // 120 BPM until a tempo says otherwise
    uint64_t lastTick = 0;
    MidiPart parts[16];
    for (int c = 0; c < 16; ++c) parts[c].channel = c;
    for (const Raw& e : raw) {
        seconds += static_cast<double>(e.tick - lastTick) * secPerTick;
        lastTick = e.tick;
        if (e.tempo) {
            if (e.usPerQuarter > 0) secPerTick = e.usPerQuarter / 1e6 / division;
            continue;
        }
        out.events.push_back({seconds, e.status, e.d1, e.d2});
        MidiPart& p = parts[e.status & 0x0F];
        if ((e.status & 0xF0) == 0xC0 && p.program < 0) p.program = e.d1;
        if ((e.status & 0xF0) == 0x90 && e.d2 > 0) ++p.notes;
    }
    for (const MidiPart& p : parts) if (p.notes > 0) out.parts.push_back(p);
    out.length = seconds;
    return !out.events.empty();
}

bool read_midi_file(const std::string& path, MidiFile& out) {
    out = MidiFile{};
    std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
    if (!f) return false;
    std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (data.size() > 64u * 1024u * 1024u) return false;
    return parse_midi(data, out);
}

}  // namespace lab
