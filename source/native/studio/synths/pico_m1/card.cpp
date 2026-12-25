#include "card.h"

#include <cstring>

namespace tw_synth_pico_m1 {
namespace {

constexpr int kMaxMs = 50, kMaxSplits = 70;
constexpr int kDwgsFirst = 77, kDwgsStride = 0x3FC;   // as the internal DWGS sounds: the address moves with the number
constexpr int32_t kLongest = 0x7FF00;                 // words: the engine's 20.12 position must not overflow

int s8(uint8_t v) { return static_cast<int8_t>(v); }

}  // namespace

CardKind card_kind(const uint8_t* d, size_t n) {
    if (n < 6) return CardKind::None;
    if (std::memcmp(d, "KORG\x0F\x00", 6) == 0 || std::memcmp(d, "OKGR\x00\x0F", 6) == 0) return CardKind::Sound;
    if (std::memcmp(d, "KORG", 4) == 0 && (d[4] == 0x10 || d[4] == 0x11)) return CardKind::Program;
    return CardKind::None;
}

bool read_sound_card(const std::vector<uint8_t>& d, Card& c, std::string& why) {
    c = Card();
    if (card_kind(d.data(), d.size()) != CardKind::Sound) { why = "not an M1 sound card"; return false; }
    const int lo = d[0] == 'K' ? 0 : 1;               // which byte of a word is the low one
    const int32_t words = static_cast<int32_t>(d.size() / 2 < size_t(kCardWords) ? d.size() / 2 : size_t(kCardWords));
    if (words < 0x18) { why = "cut short"; return false; }
    c.pcm.assign(kCardWords + 16, 0);
    for (int32_t i = 0; i < words; ++i)
        c.pcm[i] = static_cast<int16_t>(d[2 * size_t(i) + lo] | d[2 * size_t(i) + 1 - lo] << 8);
    auto word = [&](int32_t i) { return static_cast<uint16_t>(c.pcm[i]); };

    struct Table { int32_t at; int count; };
    auto table = [&](int head, int most, int len, Table& t) {
        const uint32_t at = word(head) | uint32_t(word(head + 1)) << 16;
        t.count = word(head + 2);
        t.at = static_cast<int32_t>(at & (kCardWords - 1));
        return t.count <= most && t.at + t.count * len <= words;
    };
    Table ms, dr, sp, sm;
    if (!table(0x08, kMaxMs, 7, ms) || !table(0x0C, kMaxCardDrums, 6, dr) || !table(0x10, kMaxSplits, 5, sp) ||
        !table(0x14, kMaxCardSamples, 7, sm)) {
        why = "its tables are damaged or cut off";
        return false;
    }
    auto byte = [&](int32_t at, int i) { return static_cast<uint8_t>(word(at + i / 2) >> (i & 1 ? 8 : 0)); };
    // Sample `n`, its addresses moved by `off`; false when it is not wholly in the file.
    auto sample = [&](int n, int32_t off, auto& s) {
        s = {};
        s.flags = m1::kSilent;
        if (n >= sm.count) return false;
        const int32_t r = sm.at + 7 * n;
        auto addr = [&](int i) { return ((byte(r, i) | byte(r, i + 1) << 8 | byte(r, i + 2) << 16) & (kCardWords - 1)) + off; };
        const int32_t start = addr(2), loop = addr(6), end = addr(10);
        const bool looped = byte(r, 9) & 4;
        if (start < 0 || end < start || end >= words || end - start > kLongest || (looped && (loop < 0 || loop > end))) return false;
        s.start = static_cast<uint32_t>(start);
        s.loop = static_cast<uint32_t>(looped ? loop : start);
        s.end = static_cast<uint32_t>(end);
        s.tune128 = static_cast<int16_t>(word(r));
        s.flags = static_cast<uint8_t>(m1::kCard | (looped ? 1 : 0));
        return true;
    };

    for (int i = 0; i < ms.count; ++i) {
        const int32_t m = ms.at + 7 * i;
        const int first = word(m), count = byte(m, 3);
        const int32_t off = byte(m, 2) == 2 ? (kCardMs + i - kDwgsFirst) * kDwgsStride : 0;
        m1::Multisound out{};
        out.first = static_cast<uint16_t>(c.splits.size());
        out.dwgs = off ? 1 : 0;
        for (int k = 0; k < 10; ++k) out.name[k] = static_cast<char>(byte(m, 4 + k));
        bool ok = count > 0 && first + count <= sp.count;
        if (ok) {
            out.count = static_cast<uint8_t>(count);
            for (int k = 0; k < count; ++k) {
                const int32_t r = sp.at + 5 * (first + k);
                m1::Split s;
                ok = sample(word(r), off, s) && ok;   // a bad zone is silent, the others play
                s.top = byte(r, 2);
                s.pan = byte(r, 3);
                s.tune = static_cast<int8_t>(byte(r, 4));
                s.root = byte(r, 5) & 0x7F;
                if (byte(r, 5) & 0x80) s.flags |= 2;
                s.level = static_cast<int8_t>(byte(r, 6));
                s.cutoff = static_cast<int8_t>(byte(r, 7));
                s.decay = static_cast<int8_t>(byte(r, 8));
                c.splits.push_back(s);
            }
        }
        c.bad += !ok;
        c.ms.push_back(out);
    }
    c.drumCount = dr.count;
    c.drums.resize(kMaxCardDrums + kMaxCardSamples);
    for (int i = 0; i < kMaxCardDrums; ++i) {
        const bool ok = sample(i < dr.count ? word(dr.at + 6 * i) : kMaxCardSamples, 0, c.drums[i]);
        c.bad += i < dr.count && !ok;
    }
    for (int i = 0; i < kMaxCardSamples; ++i) sample(i, 0, c.drums[kMaxCardDrums + i]);
    return true;
}

std::vector<uint8_t> read_program_card(const std::vector<uint8_t>& d) {
    if (card_kind(d.data(), d.size()) != CardKind::Program) return {};
    constexpr size_t kKits = 0x29, kCombis = 0x4D9;
    const size_t n = d[4] == 0x10 ? 100 : 50, programs = kCombis + 124 * n;   // formatted for 100 + 100, or 50 + 50
    if (d.size() < programs + 143 * n) return {};
    for (size_t i = 0; i < n; ++i)
        for (size_t k = 0; k < 10; ++k)
            if (d[programs + 143 * i + k] > 127) return {};   // names are 7-bit, as in a dump
    std::vector<uint8_t> u(13261 + 143 * 100, 0);
    // The card keeps a kit's instruments as split records (sample, key, pan, cents, root, level, cutoff, decay); a dump
    // keeps them as the panel shows them (instrument, key, pan, 10-cent steps, level, decay).
    for (size_t i = 0; i < 4 * 30; ++i) {
        const uint8_t* r = &d[kKits + 10 * i];
        uint8_t* k = &u[21 + 7 * i];
        const int num = r[0] | (r[1] & 0x7F) << 8;
        if (r[1] & 0x80) k[0] = static_cast<uint8_t>(num < kMaxCardSamples ? kCardSample + num : 0);   // FFFF: no sound
        else k[0] = static_cast<uint8_t>(num < kCardDrum - 1 ? num + 1 : 0);
        int tune = 10 * (r[2] - r[5]) + s8(r[4]) / 10;
        tune = tune < -120 ? -120 : tune > 120 ? 120 : tune;
        k[1] = r[2];
        k[2] = r[3];
        k[3] = static_cast<uint8_t>(tune);
        k[4] = r[6];
        k[5] = r[8];
    }
    std::memcpy(&u[861], &d[kCombis], 124 * n);
    std::memcpy(&u[13261], &d[programs], 143 * n);
    return u;
}

}  // namespace tw_synth_pico_m1
