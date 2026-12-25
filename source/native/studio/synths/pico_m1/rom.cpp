// PICO M1's ROM loader: a C++ port of upstream's tools/m1_extract/m1_rom.py and the voice half of
// m1_make_blob.py (MIT, Michi71), reading the user's own Korg M1 files at run time instead of at build time.
// The effect tables are not read: TrackWerk's synths are dry. Every offset into the OS is range-checked.
#include "card.h"
#include "rom.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>

namespace tw_synth_pico_m1 {
namespace {

constexpr size_t kOsSize = 0x20000;      // the OS image, E0000-FFFFF
constexpr size_t kDs = 0x175C0;          // DS = F75C in the Rev 19 OS, as a linear offset
constexpr size_t kMsTable = 0x6978;      // DS offset of the multisound table
constexpr int kMsCount = 100, kMsRec = 14, kSplitRec = 10, kSampleRec = 14, kDwgsFirst = 77, kDwgsStride = 0x3FC;
constexpr int32_t kPcmWords = 0x200000;

struct Set {
    std::vector<int16_t> pcm;
    std::vector<uint8_t> coef, os;
    std::vector<m1::Multisound> ms;
    std::vector<m1::Split> splits;
    std::vector<m1::DrumSound> drums;
    uint16_t vdf1k[4096], vdf2k[4096];
    int16_t vdf1t0[4096], vdf2t0[4096];
    uint16_t egRise[256], egFall[256], velCurve[256], mgFreq[100], mgDelay[100], mgIntP[100], mgIntF[100];
    uint16_t pitchS[153], pitchF[128], panReg[14], pan101[101], delayStart[100];
    int8_t scale[12];
    uint8_t global[21], kits[4 * 210], combis[100 * 124], programs[100 * 143];
    m1::FxTables fx{};
    m1::RomTables rom{};
};

std::atomic<const m1::RomTables*> gTables{nullptr};
std::mutex gLoad;

const m1::RomTables* gBase = nullptr;    // the ROM's own tables: no bank, no card (under gLoad)

// A sound card and the ROM's tables with that card's sounds after the internal ones. Never changed or freed.
struct LoadedCard {
    std::string name;
    uint32_t crc;
    Card card;
    std::vector<m1::Multisound> ms;
    std::vector<m1::Split> splits;
    std::vector<m1::DrumSound> drums;
    m1::RomTables rom;
};
constexpr size_t kMaxCards = 16;
std::vector<std::unique_ptr<const LoadedCard>> gCards;   // in the order they arrived (under gLoad)

// A bank's own bytes, behind what the voices see. Banks are append-only, under gLoad: gBankCount publishes a new one
// (release); a bank whose sound card arrives later is replaced by a copy, and the old copy is never freed.
struct BankData : Bank {
    uint8_t global[21], kits[4 * 210], combis[100 * 124], programs[100 * 143];
    uint32_t crc;
    std::string stem;                    // its file's name
    const LoadedCard* card = nullptr;
};
std::atomic<const BankData*> gBanks[kMaxBanks] = {};
std::atomic<int> gBankCount{0};

uint32_t crc32(const std::vector<uint8_t>& d) {
    uint32_t c = 0xFFFFFFFFu;
    for (uint8_t b : d) {
        c ^= b;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return c ^ 0xFFFFFFFFu;
}

struct Fail { std::string what; };

// `n` bytes at linear offset `off` of the OS, or a Fail: an offset read from the ROM can point anywhere.
const uint8_t* lin(const Set& s, size_t off, size_t n) {
    if (off > kOsSize || n > kOsSize - off) throw Fail{"the OS points outside itself: not a Rev 19 OS"};
    return s.os.data() + off;
}
const uint8_t* ds(const Set& s, size_t off, size_t n) { return lin(s, kDs + off, n); }
template <class T> void u16s(const Set& s, size_t off, T* out, int n) {
    const uint8_t* p = lin(s, off, static_cast<size_t>(n) * 2);
    for (int i = 0; i < n; ++i) out[i] = static_cast<T>(p[2 * i] | p[2 * i + 1] << 8);
}
inline int s8(uint8_t v) { return static_cast<int8_t>(v); }
inline int32_t addr24(const uint8_t* r) { return r[0] | r[1] << 8 | r[2] << 16; }

#include "fx_tables.h"

void load_pcm(Set& s, const std::string& dir, studio::RomReport& rep) {
    s.pcm.assign(kPcmWords, 0);
    static const int kLo[4] = {36, 37, 38, 39};
    bool ok = true;
    std::vector<uint8_t> lo, hi;
    for (int k = 0; k < 4; ++k) {
        const std::string ln = "IC" + std::to_string(kLo[k]) + ".bin", hn = "IC" + std::to_string(kLo[k] + 4) + ".bin";
        const bool gotLo = studio::rom::read(studio::rom::find(dir, ln), lo, 0x80000, 0x80000);
        const bool gotHi = studio::rom::read(studio::rom::find(dir, hn), hi, 0x80000, 0x80000);
        rep.files[k].found = gotLo;
        rep.files[k + 4].found = gotHi;
        if (!gotLo || !gotHi) { ok = false; continue; }
        for (size_t i = 0; i < 0x80000; ++i)
            s.pcm[k * 0x80000 + i] = static_cast<int16_t>(lo[i] | hi[i] << 8);
    }
    if (!ok) s.pcm.clear();
}

// The interpolation kernel's tap sum is the same at every phase: the cheapest proof it is the right chip.
bool coef_ok(const std::vector<uint8_t>& c) {
    for (int ph = 0; ph < 4096; ph += 97) {
        const uint8_t* r = c.data() + ph * 8;
        const int sum = s8(r[0]) + s8(r[1]) + s8(r[2]) * 2 + (r[3] + r[4]) * 8 + s8(r[5]) * 2 + s8(r[6]) + s8(r[7]);
        if (sum != 1226) return false;
    }
    return true;
}

void load_coef(Set& s, const std::string& dir, studio::RomReport& rep) {
    for (const char* n : {"IC30.bin", "IC26.bin", "IC20.bin"})
        if (studio::rom::read(studio::rom::find(dir, n), s.coef, 0x10000, 0x10000)) break;
    if (s.coef.empty()) return;
    if (!coef_ok(s.coef)) { s.coef.clear(); rep.error = "IC30.bin is not the M1 coefficient ROM"; return; }
    rep.files[8].found = true;
}

// The OS image from two 64 KB halves (a: even bytes, b: odd), or false when they are not a Rev 19 OS.
bool os_pair(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b, std::vector<uint8_t>& img) {
    img.assign(kOsSize, 0);
    for (size_t i = 0; i < 0x10000; ++i) { img[2 * i] = a[i]; img[2 * i + 1] = b[i]; }
    const size_t o = kDs + kMsTable;
    return std::memcmp(&img[o + 4], "Piano     ", 10) == 0 && std::memcmp(&img[o + 18], "E.Piano 1 ", 10) == 0;
}

void load_os(Set& s, const std::string& dir, studio::RomReport& rep) {
    std::vector<std::vector<uint8_t>> halves;
    for (const auto& p : studio::rom::files(dir)) {
        const std::string n = studio::rom::lower(p.filename().u8string());
        if (n == "ic20.bin" || n == "ic26.bin" || n == "ic30.bin" || p.extension().u8string().size() != 4 ||
            studio::rom::lower(p.extension().u8string()) != ".bin")
            continue;
        std::vector<uint8_t> d;
        if (studio::rom::read(p, d, 0x10000, 0x10000)) halves.push_back(std::move(d));
    }
    // Which half holds the even bytes is found by content: the first two multisound names.
    for (size_t a = 0; a < halves.size(); ++a)
        for (size_t b = 0; b < halves.size(); ++b) {
            if (a == b) continue;
            std::vector<uint8_t> img;
            if (os_pair(halves[a], halves[b], img)) {
                s.os = std::move(img);
                rep.files[9].found = true;
                return;
            }
        }
}

std::vector<uint8_t> unpack7(const uint8_t* b, size_t n) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i < n; i += 8)   // the last group may be short
        for (size_t j = 0; j < 7 && i + 1 + j < n; ++j) out.push_back(static_cast<uint8_t>(b[i + 1 + j] | ((b[i] >> j) & 1) << 7));
    return out;
}

// The unpacked ALL DATA of a Korg M1 dump (global, kits, combis, then the 100 programs at 13261), or empty.
// An ALL PROGRAM dump (function 4C): the 100 programs in all_data()'s layout, with no kits or global. Empty when it isn't one.
std::vector<uint8_t> all_programs(const std::vector<uint8_t>& d) {
    if (d.size() < 7 || !(d[0] == 0xF0 && d[1] == 0x42 && (d[2] & 0xF0) == 0x30 && d[3] == 0x19 && d[4] == 0x4C)) return {};
    const auto end = std::find(d.begin() + 6, d.end(), uint8_t(0xF7));
    if (end == d.end()) return {};
    const std::vector<uint8_t> p = unpack7(d.data() + 6, static_cast<size_t>(end - d.begin()) - 6);
    if (p.size() < 143 * 100) return {};
    for (int i = 0; i < 100; ++i)
        for (int k = 0; k < 10; ++k)
            if (p[143 * i + k] > 127) return {};
    std::vector<uint8_t> u(13261 + 143 * 100, 0);
    std::memcpy(&u[13261], p.data(), 143 * 100);
    return u;
}

std::vector<uint8_t> all_data(const std::vector<uint8_t>& d) {
    if (d.size() < 9 || !(d[0] == 0xF0 && d[1] == 0x42 && (d[2] & 0xF0) == 0x30 && d[3] == 0x19 && d[4] == 0x50)) return {};
    size_t end = 8;
    while (end < d.size() && d[end] != 0xF7) ++end;
    if (end >= d.size()) return {};
    std::vector<uint8_t> u = unpack7(d.data() + 8, end - 8);
    if (u.size() < 13261 + 143 * 100) return {};
    for (int i = 0; i < 100; ++i)   // every program's name is 7-bit (the M1 writes 0 for a space): noise is not
        for (int k = 0; k < 10; ++k)
            if (u[13261 + 143 * i + k] > 127) return {};
    return u;
}

// What kind of card dump the file is, by its first bytes.
CardKind peek_card(const std::filesystem::path& p) {
    char b[6] = {};
    std::ifstream f(p, std::ios::binary);
    f.read(b, sizeof b);
    return card_kind(reinterpret_cast<const uint8_t*>(b), static_cast<size_t>(f.gcount()));
}

// Oldest first (file time), so a song's bank letter and a bank's sound card stay the same as files are added.
void by_age(std::vector<std::filesystem::path>& v) {
    auto when = [](const std::filesystem::path& p) {
        std::error_code ec;
        return std::filesystem::last_write_time(p, ec);
    };
    std::sort(v.begin(), v.end(), [&](const auto& x, const auto& y) {
        const auto tx = when(x), ty = when(y);
        return tx != ty ? tx < ty : x < y;
    });
}

// Loads the sound cards in `dir` that are not loaded yet. The report's line on them, or "" when there are none.
std::string load_cards(const std::string& dir) {
    std::vector<std::filesystem::path> found;
    for (const auto& p : studio::rom::files(dir))
        if (peek_card(p) == CardKind::Sound) found.push_back(p);
    by_age(found);
    std::string refused, full;
    for (const auto& p : found) {
        const std::string file = p.filename().u8string();
        std::vector<uint8_t> d;
        if (!studio::rom::read(p, d, 6, 1 << 21)) { refused += " " + file + " (over 2 MB)"; continue; }
        auto c = std::make_unique<LoadedCard>();
        c->crc = crc32(d);
        bool loaded = false;
        for (const auto& o : gCards) loaded = loaded || o->crc == c->crc;
        if (loaded) continue;
        if (gCards.size() >= kMaxCards) { full += " " + file; continue; }
        std::string why;
        if (!read_sound_card(d, c->card, why)) { refused += " " + file + " (" + why + ")"; continue; }
        c->name = p.stem().u8string();
        const m1::Multisound& last = gBase->ms[kMsCount - 1];
        const int splits = last.first + last.count;
        c->ms.assign(gBase->ms, gBase->ms + kMsCount);
        for (m1::Multisound m : c->card.ms) {
            m.first = static_cast<uint16_t>(m.first + splits);
            c->ms.push_back(m);
        }
        c->splits.assign(gBase->splits, gBase->splits + splits);
        c->splits.insert(c->splits.end(), c->card.splits.begin(), c->card.splits.end());
        c->drums.assign(gBase->drums, gBase->drums + kCardDrum);
        c->drums.insert(c->drums.end(), c->card.drums.begin(), c->card.drums.end());
        c->rom = *gBase;
        c->rom.ms = c->ms.data();
        c->rom.nMs = static_cast<int>(c->ms.size());
        c->rom.splits = c->splits.data();
        c->rom.drums = c->drums.data();
        c->rom.nDrums = static_cast<int>(c->drums.size()) - 1;
        c->rom.cardPcm = c->card.pcm.data();
        gCards.push_back(std::move(c));
    }
    std::string s;
    for (const auto& c : gCards) {
        s += (s.empty() ? "Sound cards: " : ", ") + c->name + " (" + std::to_string(c->card.ms.size()) + " multisounds, " +
             std::to_string(c->card.drumCount) + " drums";
        if (c->card.bad) s += ", " + std::to_string(c->card.bad) + " damaged and silent";
        s += ")";
    }
    if (!refused.empty()) s += (s.empty() ? "Sound cards: " : "; ") + ("not read:" + refused);
    if (!full.empty()) s += "; no room past " + std::to_string(kMaxCards) + " cards:" + full;
    return s;
}

// The number of a Korg card name ("MSC-03", "mpc 3", "MCR03"), or -1.
int card_number(const std::string& name) {
    const std::string n = studio::rom::lower(name);
    for (const char* tag : {"msc", "mpc", "mcr"}) {
        size_t i = n.find(tag);
        if (i == std::string::npos) continue;
        for (i += 3; i < n.size() && (n[i] == ' ' || n[i] == '-' || n[i] == '_'); ++i) {}
        int v = -1;
        for (int k = 0; k < 4 && i < n.size() && n[i] >= '0' && n[i] <= '9'; ++k, ++i) v = (v < 0 ? 0 : v * 10) + (n[i] - '0');
        if (v >= 0) return v;
    }
    return -1;
}

// The sound card a bank plays with, as its owner would pick one for the slot: the one of the same name, else of the
// same Korg number (MPC-03 with MSC-03), else the oldest loaded whose number doesn't say it belongs to another.
const LoadedCard* card_for(const std::string& stem) {
    for (const auto& c : gCards) if (studio::rom::lower(c->name) == studio::rom::lower(stem)) return c.get();
    const int n = card_number(stem);
    if (n >= 0) for (const auto& c : gCards) if (card_number(c->name) == n) return c.get();
    for (const auto& c : gCards) if (n < 0 || card_number(c->name) < 0) return c.get();
    return nullptr;
}

// Whether program `p` plays sounds of a sound card, and whether `r` lacks one of them.
void card_use(const uint8_t* p, const m1::RomTables& r, bool& uses, bool& lacks) {
    auto see = [&](bool card, bool there) { uses = uses || card; lacks = lacks || (card && !there); };
    if (p[10] == 2) {
        for (int i = 0; i < 30; ++i) {
            const int n = r.kits[210 * (p[12] & 3) + 7 * i];
            see(n >= kCardDrum, n <= r.nDrums && !(r.drums[n].flags & m1::kSilent));
        }
        return;
    }
    see(p[12] >= kCardMs, p[12] < r.nMs && r.ms[p[12]].count > 0);
    if (p[10] == 1) see(p[14] >= kCardMs, p[14] < r.nMs && r.ms[p[14]].count > 0);
}

// Points the bank at its own bytes and its sound card's tables, and names it and its programs.
void finish_bank(BankData& b, int index, const LoadedCard* card) {
    b.card = card;
    b.rom = card ? card->rom : *gBase;
    b.rom.programs = b.programs;
    b.rom.combis = b.combis;
    b.rom.kits = b.kits;
    b.rom.global = b.global;
    bool any = false;
    for (int i = 0; i < 100; ++i) {
        char name[11] = {};
        for (int k = 0; k < 10; ++k) {
            const uint8_t ch = b.programs[143 * i + k];
            name[k] = ch >= 32 && ch < 127 ? static_cast<char>(ch) : ' ';
        }
        for (int k = 9; k >= 0 && name[k] == ' '; --k) name[k] = 0;
        bool uses = false, lacks = false;
        card_use(b.programs + 143 * i, b.rom, uses, lacks);
        any = any || uses;
        std::snprintf(b.names[i], sizeof b.names[i], "%02d %s%s", i, name, lacks ? " (no card)" : "");
    }
    const std::string with = !any ? "" : card ? " + " + card->name : " (no card)";
    std::snprintf(b.label, sizeof b.label, "%c %s%s", 'A' + index, b.stem.c_str(), with.c_str());
}

// The ALL DATA dumps and program cards in `dir`, factory M1preld.syx first, then in the order they arrived (file time), so a song's
// bank letter stays the same; those already loaded (same bytes) left out.
struct Dump { std::string name; uint32_t crc; std::vector<uint8_t> data; bool programsOnly; };
std::vector<Dump> dumps(const std::string& dir, std::string& refused, bool& any) {
    std::vector<std::filesystem::path> syx;
    for (const auto& p : studio::rom::files(dir))
        if (studio::rom::lower(p.extension().u8string()) == ".syx" || peek_card(p) == CardKind::Program) syx.push_back(p);
    by_age(syx);
    std::stable_partition(syx.begin(), syx.end(), [](const auto& p) {
        return studio::rom::lower(p.filename().u8string()) == "m1preld.syx";
    });
    std::vector<Dump> out;
    const int have = gBankCount.load(std::memory_order_relaxed);
    for (const auto& p : syx) {
        std::vector<uint8_t> d;
        if (!studio::rom::read(p, d, 9, 1 << 20)) { refused += " " + p.filename().u8string(); continue; }
        const uint32_t c = crc32(d);
        bool loaded = false, twice = false;
        for (int k = 0; k < have; ++k) loaded = loaded || gBanks[k].load(std::memory_order_relaxed)->crc == c;
        for (const Dump& o : out) twice = twice || o.crc == c;
        any = any || loaded;
        if (loaded || twice) continue;
        std::vector<uint8_t> u = card_kind(d.data(), d.size()) == CardKind::Program ? read_program_card(d) : all_data(d);
        const bool programsOnly = u.empty();
        if (programsOnly) u = all_programs(d);
        if (u.empty()) { refused += " " + p.filename().u8string(); continue; }
        any = any || !programsOnly;   // the set needs one dump with drum kits
        out.push_back({p.stem().u8string(), c, std::move(u), programsOnly});
    }
    return out;
}

// Publishes the dumps as banks after those there, and again any bank whose sound card changed. Returns the banks' list.
std::string add_banks(std::vector<Dump>& ds, std::string& full) {
    int count = gBankCount.load(std::memory_order_relaxed);
    for (int k = 0; k < count; ++k) {
        const BankData* old = gBanks[k].load(std::memory_order_relaxed);
        const LoadedCard* card = card_for(old->stem);
        if (card == old->card) continue;
        auto b = std::make_unique<BankData>(*old);
        finish_bank(*b, k, card);
        gBanks[k].store(b.release(), std::memory_order_release);
    }
    for (Dump& d : ds) {
        if (count >= kMaxBanks) { full += " " + d.name; continue; }
        auto b = std::make_unique<BankData>();
        b->crc = d.crc;
        std::memcpy(b->global, d.data.data(), 21);
        std::memcpy(b->kits, d.data.data() + 21, sizeof b->kits);
        if (d.programsOnly) {   // it plays with the kits and global the synth already has, as on the M1: bank A's
            const BankData* a = gBanks[0].load(std::memory_order_relaxed);
            const auto full0 = std::find_if(ds.begin(), ds.end(), [](const Dump& o) { return !o.programsOnly; });
            if (a) {
                std::memcpy(b->global, a->global, sizeof b->global);
                std::memcpy(b->kits, a->kits, sizeof b->kits);
            } else if (full0 != ds.end()) {
                std::memcpy(b->global, full0->data.data(), 21);
                std::memcpy(b->kits, full0->data.data() + 21, sizeof b->kits);
            }
        }
        std::memcpy(b->combis, d.data.data() + 861, sizeof b->combis);
        std::memcpy(b->programs, d.data.data() + 13261, sizeof b->programs);
        b->stem = d.name;
        finish_bank(*b, count, card_for(d.name));
        gBanks[count].store(b.release(), std::memory_order_relaxed);
        gBankCount.store(++count, std::memory_order_release);
    }
    std::string list;
    for (int k = 0; k < count; ++k) list += std::string(k ? ", " : " (") + gBanks[k].load(std::memory_order_relaxed)->label + (k + 1 == count ? ")" : "");
    return std::to_string(count) + (count == 1 ? " bank" : " banks") + list;
}

void read_tables(Set& s) {
    u16s(s, 0x10C22, s.egRise, 256);
    u16s(s, 0x10E22, s.egFall, 256);
    u16s(s, 0x116AB, s.velCurve, 256);
    u16s(s, 0x10B5A, s.mgDelay, 100);
    u16s(s, 0x109CA, s.mgIntP, 100);
    u16s(s, 0x10A92, s.mgIntF, 100);
    u16s(s, kDs + 0x738E, s.mgFreq, 100);
    u16s(s, kDs + 0x0616, s.pitchS, 153);
    u16s(s, kDs + 0x0748, s.pitchF, 128);
    u16s(s, kDs + 0x0854, s.panReg, 14);
    u16s(s, kDs + 0x8272, s.pan101, 101);
    u16s(s, kDs + 0x7230, s.delayStart, 100);
    std::memcpy(s.scale, ds(s, 0x0848, 12), 12);
    // They have to look like what they are (upstream's checks): else this is another OS revision.
    if (s.pan101[0] != 0 || s.pan101[100] != 511 || s.pan101[50] != 360 || s.velCurve[252] != 15629 ||
        s.pitchS[128] != 4096 || s.mgIntP[99] != 8191 || s.scale[0] != 0 || s.scale[1] != -38 || s.scale[2] != 5 ||
        s.egRise[0] == 0)
        throw Fail{"the OS's tables are not where Rev 19 has them (the Plus+1 OS is not supported)"};

    // Coefficient ROM: VDF one-pole tables, two per 16 KB half.
    const uint8_t* d = s.coef.data();
    for (int i = 0; i < 4096; ++i) {
        s.vdf1k[i] = static_cast<uint16_t>(d[0xA000 + i] | d[0xB000 + i] << 8);
        s.vdf2k[i] = static_cast<uint16_t>(d[0xE000 + i] | d[0xF000 + i] << 8);
        s.vdf1t0[i] = static_cast<int16_t>(d[0x8000 + i] | d[0x9000 + i] << 8);
        s.vdf2t0[i] = static_cast<int16_t>(d[0xC000 + i] | d[0xD000 + i] << 8);
    }

    for (int i = 0; i < kMsCount; ++i) {
        const uint8_t* m = ds(s, kMsTable + kMsRec * i, kMsRec);
        const int ptr = m[0] | m[1] << 8, kind = m[2], count = m[3];
        const bool dwgs = kind == 2;
        const int32_t off = dwgs ? (i - kDwgsFirst) * kDwgsStride : 0;
        m1::Multisound ms{};
        ms.first = static_cast<uint16_t>(s.splits.size());
        ms.count = static_cast<uint8_t>(count);
        ms.dwgs = dwgs ? 1 : 0;
        std::memcpy(ms.name, m + 4, 10);
        for (int k = 9; k >= 0 && ms.name[k] == ' '; --k) ms.name[k] = 0;
        for (int k = 0; k < count; ++k) {
            const uint8_t* r = ds(s, ptr + kSplitRec * k, 9);
            const uint8_t* smp = ds(s, r[0] | r[1] << 8, kSampleRec);
            const int32_t end24 = addr24(smp + 10);
            const int bank = (end24 >> 20) & 0xF;
            if (bank > 1) throw Fail{"a multisound points past the internal PCM"};
            auto a = [&](int32_t x) { return ((bank << 20) | (x & 0xFFFFF)) + off; };
            m1::Split sp{};
            sp.start = static_cast<uint32_t>(a(addr24(smp + 2)));
            sp.loop = static_cast<uint32_t>(a(addr24(smp + 6)));
            sp.end = static_cast<uint32_t>(a(end24));
            if (a(addr24(smp + 2)) < 0 || a(addr24(smp + 6)) < 0 || !(sp.start <= sp.end && sp.end < uint32_t(kPcmWords) && sp.loop <= sp.end))
                throw Fail{"a multisound's addresses are out of range"};
            sp.tune128 = static_cast<int16_t>(smp[0] | smp[1] << 8);
            sp.top = r[2];
            sp.pan = r[3];
            sp.tune = static_cast<int8_t>(r[4]);
            sp.root = r[5] & 0x7F;
            sp.flags = static_cast<uint8_t>(((smp[9] & 4) ? 1 : 0) | ((r[5] & 0x80) ? 2 : 0));
            sp.level = static_cast<int8_t>(r[6]);
            sp.cutoff = static_cast<int8_t>(r[7]);
            sp.decay = static_cast<int8_t>(r[8]);
            s.splits.push_back(sp);
        }
        s.ms.push_back(ms);
    }

    s.drums.push_back(m1::DrumSound{});   // index 0: none
    for (int i = 0; i < 44; ++i) {
        const uint8_t* r = ds(s, 0x5B9E + kSampleRec * i, kSampleRec);
        const int32_t end24 = addr24(r + 10);
        const int bank = (end24 >> 20) & 0xF;
        auto a = [&](int32_t x) { return static_cast<uint32_t>((bank << 20) | (x & 0xFFFFF)); };
        m1::DrumSound dr{};
        dr.start = a(addr24(r + 2));
        dr.loop = a(addr24(r + 6));
        dr.end = a(end24);
        dr.tune128 = static_cast<int16_t>(r[0] | r[1] << 8);
        dr.flags = (r[9] & 4) ? 1 : 0;
        if (bank > 1 || !(dr.start <= dr.end && dr.end < uint32_t(kPcmWords)) || ((dr.flags & 1) && dr.loop > dr.end))
            throw Fail{"a drum sound's addresses are out of range"};
        s.drums.push_back(dr);
    }
    if (std::memcmp(ds(s, 0x6F48, 10), "Kick 1    ", 10) != 0) throw Fail{"the drum names are not where Rev 19 has them"};
}

bool load(const std::string& dir, studio::RomReport& rep) {
    std::lock_guard<std::mutex> lock(gLoad);
    rep = {};
    for (const char* n : {"IC36.bin", "IC37.bin", "IC38.bin", "IC39.bin", "IC40.bin", "IC41.bin", "IC42.bin", "IC43.bin",
                          "IC30.bin (or IC20 / IC26)", "OS Rev 19: two 64 KB halves (IC32 + IC23)", "ALL DATA dump (*.syx) or program card"})
        rep.files.push_back({n, false});
    auto s = std::make_unique<Set>();
    load_pcm(*s, dir, rep);
    load_coef(*s, dir, rep);
    load_os(*s, dir, rep);
    std::string refused, full;
    bool any = false;
    std::vector<Dump> ds = dumps(dir, refused, any);
    rep.files[10].found = any;
    if (gTables.load(std::memory_order_acquire)) {   // playing already: only new banks
        if (rep.error.empty()) rep.error = studio::rom::missing(rep);
        const std::string cards = load_cards(dir);
        rep.files[10].name += ": " + add_banks(ds, full);
        if (!refused.empty()) rep.files[10].name += "; not M1 ALL DATA dumps or program cards:" + refused;
        if (!full.empty()) rep.files[10].name += "; no room past bank P:" + full;
        if (!cards.empty()) rep.files.push_back({cards, true});
        return true;
    }
    if (rep.error.empty()) rep.error = studio::rom::missing(rep);
    if (!rep.error.empty()) return false;
    try {
        read_tables(*s);
    } catch (const Fail& f) {
        rep.error = f.what;
        rep.files[9].found = false;
        return gTables.load(std::memory_order_acquire) != nullptr;
    }
    m1::RomTables& t = s->rom;
    t.pcm = s->pcm.data();
    t.pcmWords = kPcmWords;
    t.ms = s->ms.data();
    t.splits = s->splits.data();
    t.drums = s->drums.data();
    t.nDrums = 44;
    t.kernel = s->coef.data();
    t.vdf1k = s->vdf1k; t.vdf2k = s->vdf2k; t.vdf1t0 = s->vdf1t0; t.vdf2t0 = s->vdf2t0;
    t.egRise = s->egRise; t.egFall = s->egFall; t.velCurve = s->velCurve;
    t.mgFreq = s->mgFreq; t.mgDelay = s->mgDelay; t.mgIntP = s->mgIntP; t.mgIntF = s->mgIntF;
    t.pitchS = s->pitchS; t.pitchF = s->pitchF; t.panReg = s->panReg; t.pan101 = s->pan101;
    t.delayStart = s->delayStart;
    try {   // the effects are extra: an OS whose effect code differs still plays, dry
        read_fx_tables(*s, s->fx);
        t.fx = &s->fx;
    } catch (const Fail& f) {
        rep.error = "no effects: " + f.what;
        t.fx = nullptr;
    }
    t.scale = s->scale;
    s->os.clear();
    s->os.shrink_to_fit();
    gBase = &t;
    const std::string cards = load_cards(dir);
    rep.files[10].name += ": " + add_banks(ds, full);
    if (!refused.empty()) rep.files[10].name += "; not M1 ALL DATA dumps or program cards:" + refused;
    if (!full.empty()) rep.files[10].name += "; no room past bank P:" + full;
    if (!cards.empty()) rep.files.push_back({cards, true});   // optional: never "missing"
    // shortcut: a loaded set, its banks and its sound cards live until the Lab quits (voices may hold them); never unloaded.
    s.release();
    gTables.store(&gBanks[0].load(std::memory_order_relaxed)->rom, std::memory_order_release);   // after bank A: a voice always finds one
    return true;
}

bool ready() { return gTables.load(std::memory_order_acquire) != nullptr; }

// One held note of a Double program (two TG channels, the M1's dearest case) on made-up tables: a looped sine for
// the PCM, plausible EG / pitch / velocity tables, filter and amp wide open, a chorus into a hall.
double bench() {
    auto s = std::make_unique<Set>();
    s->pcm.resize(kPcmWords);
    for (int32_t i = 0; i < kPcmWords; ++i) s->pcm[i] = static_cast<int16_t>(12000.0 * std::sin(i * 6.2831853 / 64.0));
    s->coef.assign(0x10000, 0);
    for (int ph = 0; ph < 4096; ++ph) { s->coef[ph * 8 + 3] = 76; s->coef[ph * 8 + 4] = 77; s->coef[ph * 8 + 2] = 1; s->coef[ph * 8 + 5] = 1; }
    for (int i = 0; i < 4096; ++i) { s->vdf1k[i] = s->vdf2k[i] = static_cast<uint16_t>(i * 2); s->vdf1t0[i] = s->vdf2t0[i] = static_cast<int16_t>(i * 4 - 8191); }
    for (int i = 0; i < 256; ++i) { s->egRise[i] = s->egFall[i] = 0x400; s->velCurve[i] = 15629; }
    for (int i = 0; i < 100; ++i) { s->mgFreq[i] = s->mgDelay[i] = static_cast<uint16_t>(i * 10); s->mgIntP[i] = s->mgIntF[i] = static_cast<uint16_t>(i * 82); s->delayStart[i] = 0; }
    for (int k = 0; k < 153; ++k) s->pitchS[k] = static_cast<uint16_t>(std::lround(4096.0 * std::exp2((k - 128) / 12.0)));
    for (int j = 0; j < 128; ++j) s->pitchF[j] = static_cast<uint16_t>(std::lround(65536.0 * (std::exp2(j / 1536.0) - 1.0)));
    for (int i = 0; i < 14; ++i) s->panReg[i] = 0x4000;
    for (int i = 0; i <= 100; ++i) s->pan101[i] = static_cast<uint16_t>(511 * i / 100);
    m1::Split sp{};
    sp.start = 0; sp.loop = 0; sp.end = 64 * 100; sp.top = 127; sp.root = 60; sp.flags = 1;
    s->splits.push_back(sp);
    m1::Multisound ms{};
    ms.count = 1;
    s->ms.assign(100, ms);
    s->drums.assign(45, m1::DrumSound{});
    uint8_t* p = s->programs;
    p[10] = 1;   // Double
    for (int o : {63, 103}) { p[o + 8] = 99; p[o + 23] = 99; p[o + 30] = 99; p[o + 32] = 99; p[o + 34] = 99; p[o + 35] = 10; }
    for (int k = 0; k < 4; ++k) {   // the effects' CPU: any plausible delay lengths and gains
        s->fx.rev[0].ap_d[k] = 200; s->fx.rev[0].comb_d[k] = 1500; s->fx.rev[0].tap_l[k] = s->fx.rev[0].tap_r[k] = 500;
        s->fx.rev[0].g[k] = 0.5f;
        for (float& v : s->fx.rev[0].fb[k]) v = 0.7f;
    }
    for (float& v : s->fx.rev[0].comb_out) v = 0.3f;
    for (int i = 0; i < 130; ++i) s->fx.wt[i] = s->fx.wt2[i] = static_cast<float>(0.5 + 0.5 * std::sin(i * 6.2831853 / 128.0));
    for (int32_t& v : s->fx.lfo_inc) v = 40;
    p[38] = 11;                       // effect 1: chorus
    p[39] = 0;                        // effect 2: hall
    p[40] = p[41] = p[42] = p[43] = 50;
    p[46] = 0x0F;                     // both on, parallel
    p[44] = p[45] = 51;               // effect 2 to outputs 1/2, centre
    m1::RomTables& t = s->rom;
    t = m1::RomTables{s->pcm.data(), kPcmWords, s->ms.data(), s->splits.data(), s->drums.data(), 44, s->coef.data(),
                      s->vdf1k, s->vdf2k, s->vdf1t0, s->vdf2t0, s->egRise, s->egFall, s->velCurve, s->mgFreq, s->mgDelay,
                      s->mgIntP, s->mgIntF, s->pitchS, s->pitchF, s->panReg, s->pan101, s->delayStart, &s->fx,
                      s->programs, s->combis, s->kits, s->global, s->scale};
    auto eng = std::make_unique<m1::Engine>();
    std::vector<int16_t> fxMem(65536);
    eng->init(t, fxMem.data());
    eng->playProgram(s->programs);
    eng->noteOn(0, 60, 100);
    float l[64], r[64];
    const int seconds = 5, blocks = 31250 * seconds / 64;
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b) eng->render(l, r, 64);
    const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    return eng->activeVoices() > 0 ? 100.0 * sec / seconds : -1.0;   // -1: the note died, the measure is void
}

// LOAD ROMS: the files the loaders above would use, by the same rules (names and sizes for the PCM and coefficient
// chips, content for the OS halves, the dumps and the cards).
void recognise(const std::vector<studio::RomCandidate>& files, std::vector<char>& keep) {
    std::vector<size_t> halves;
    for (size_t i = 0; i < files.size(); ++i) {
        const std::string n = studio::rom::lower(files[i].name);
        const size_t sz = files[i].data.size();
        const CardKind card = card_kind(files[i].data.data(), sz);
        if (card != CardKind::None) {   // whatever its name
            Card c;
            std::string why;
            if (card == CardKind::Sound ? read_sound_card(files[i].data, c, why) : !read_program_card(files[i].data).empty())
                keep[i] = 1;
            continue;
        }
        const bool bin = n.size() > 4 && n.compare(n.size() - 4, 4, ".bin") == 0;
        if (bin && sz == 0x80000) {
            for (int k = 36; k <= 43; ++k) if (n == "ic" + std::to_string(k) + ".bin") keep[i] = 1;
        } else if (bin && sz == 0x10000) {
            if (n == "ic30.bin" || n == "ic26.bin" || n == "ic20.bin") { if (coef_ok(files[i].data)) keep[i] = 1; }
            else halves.push_back(i);
        } else if (n.size() > 4 && n.compare(n.size() - 4, 4, ".syx") == 0 && sz >= 9 && sz <= (1u << 20)) {
            if (!all_data(files[i].data).empty() || !all_programs(files[i].data).empty()) keep[i] = 1;
        }
    }
    std::vector<uint8_t> img;
    for (size_t a : halves)
        for (size_t b : halves)
            if (a != b && os_pair(files[a].data, files[b].data, img)) keep[a] = keep[b] = 1;
}

}  // namespace

const m1::RomTables* tables() { return gTables.load(std::memory_order_acquire); }
int bank_count() { return gBankCount.load(std::memory_order_acquire); }
const Bank* bank(int i) { return i >= 0 && i < bank_count() ? gBanks[i].load(std::memory_order_acquire) : nullptr; }
const studio::RomSpec kRom = {"M1", &load, &ready, &bench, &recognise};

}  // namespace tw_synth_pico_m1
