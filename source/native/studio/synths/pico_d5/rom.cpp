// PICO D5's ROM loader: a C++ port of upstream's tools/d5_extract/d5_rom.py (identification by CRC32, PCM decoding)
// and d5_syx_to_patches.py (SysEx banks), MIT, Michi71, reading the user's own D-50 files at run time. The sample
// table is upstream's frozen one (upstream/include/d5_pcm_table.h), no ROM data.
#include "rom.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <mutex>

#include "d5_engine/d5_patch_map.h"
#include "d5_presets.h"

namespace tw_synth_pico_d5 {
namespace {

constexpr uint32_t kPcmA = 0x1461C0FB, kPcmB = 0xE50599BF, kPcmCombined = 0xE2AED2D9;

std::atomic<const Set*> gTables{nullptr};
std::mutex gLoad;
// Append-only: gBanks[i] is written once, under gLoad, before gBankCount publishes it (release).
const Bank* gBanks[kMaxBanks] = {};
std::atomic<int> gBankCount{0};

// A patch's name: 18 characters at 384 (the Patch common block), the D-50's own code: 0 space, 1-26 A-Z, 27-52 a-z,
// 53-61 1-9, 62 0, 63 '-'.
void patch_name(const std::vector<uint8_t>& body, int index, char* out, size_t n) {
    static const char kChars[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz1234567890-";
    char name[19] = {};
    for (int k = 0; k < 18; ++k) name[k] = body[384 + static_cast<size_t>(k)] < 64 ? kChars[body[384 + static_cast<size_t>(k)]] : ' ';
    for (int k = 17; k >= 0 && name[k] == ' '; --k) name[k] = 0;
    std::snprintf(out, n, "%d%d %s", index / 8 + 1, index % 8 + 1, name);
}

uint32_t crc32(const std::vector<uint8_t>& d) {
    static uint32_t table[256];
    static const bool made = [] {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        return true;
    }();
    (void)made;
    uint32_t c = 0xFFFFFFFFu;
    for (uint8_t b : d) c = table[(c ^ b) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

// A DT1 message's Roland checksum: address, data and checksum add up to a multiple of 128.
bool sum_ok(const uint8_t* m, size_t n) {
    int total = 0;
    for (size_t k = 5; k + 1 < n; ++k) total += m[k];
    return total % 128 == 0;
}

// A D-50 bulk dump's reverb types 17-32: after the 64 patches at 7-bit address 03 60 00, 16 records of 188 bytes, each
// byte sent as two nibbles, low first (vhla-synth docs/mb87126.md, "Reverb programs"). 16 x 94 words, or empty.
std::vector<uint16_t> sysex_reverbs(const std::vector<uint8_t>& raw) {
    constexpr size_t kBase = 0xF000, kLen = 16 * 376;
    std::vector<int16_t> mem(kLen, -1);
    size_t i = 0;
    while (true) {
        const auto a = std::find(raw.begin() + static_cast<std::ptrdiff_t>(i), raw.end(), uint8_t(0xF0));
        if (a == raw.end()) break;
        const auto b = std::find(a, raw.end(), uint8_t(0xF7));
        if (b == raw.end()) break;
        i = static_cast<size_t>(b - raw.begin()) + 1;
        const size_t n = static_cast<size_t>(b - a) + 1;
        const uint8_t* m = &*a;
        if (n < 10 || m[1] != 0x41 || m[3] != 0x14 || m[4] != 0x12 || !sum_ok(m, n)) continue;
        const size_t addr = m[5] * 16384u + m[6] * 128u + m[7];
        for (size_t k = 8; k + 2 < n; ++k)
            if (addr + (k - 8) >= kBase && addr + (k - 8) < kBase + kLen) mem[addr + (k - 8) - kBase] = m[k];
    }
    std::vector<uint16_t> out(16 * 94);
    for (size_t w = 0; w < out.size(); ++w) {
        int v[4];
        for (int k = 0; k < 4; ++k) {
            v[k] = mem[4 * w + static_cast<size_t>(k)];
            if (v[k] < 0) return {};
        }
        out[w] = static_cast<uint16_t>((v[0] & 15) | (v[1] & 15) << 4 | (v[2] & 15) << 8 | (v[3] & 15) << 12);
    }
    return out;
}

// The program EPROM's reverb types 1-16: 94 little-endian words each at 0x9668, then the silent program (all 55
// coefficients 0) at 0xA228, in the D-50's v2.22 as in the D-550's EPROM. Checked by that silent record and by type 1's
// six combs growing in length; empty if another version keeps them elsewhere.
std::vector<uint16_t> eprom_reverbs(const std::vector<uint8_t>& prom) {
    constexpr size_t kTable = 0x9668, kRec = 188;
    if (prom.size() < kTable + 17 * kRec) return {};
    for (size_t k = 78; k < kRec; ++k)
        if (prom[kTable + 16 * kRec + k]) return {};
    std::vector<uint16_t> out(16 * 94);
    for (size_t w = 0; w < out.size(); ++w)
        out[w] = static_cast<uint16_t>(prom[kTable + 2 * w] | prom[kTable + 2 * w + 1] << 8);
    // type 1's comb lengths: write address minus read address (steps 48-3D, 4A-41, 51-42, 54-44, 59-4B, 60-4E)
    static const int kR[6] = {24, 25, 26, 27, 30, 31}, kW[6] = {28, 29, 32, 34, 35, 36};
    int last = 0;
    for (int c = 0; c < 6; ++c) {
        const int len = (out[static_cast<size_t>(kW[c])] - out[static_cast<size_t>(kR[c])]) & 0x3fff;
        if (len <= last || len > 8000) return {};
        last = len;
    }
    return out;
}

// A doubled dump (a 256 KB mask ROM read out as 512 KB) folds to one copy.
void fold(std::vector<uint8_t>& d) {
    while (d.size() >= 2 && d.size() % 2 == 0 && std::equal(d.begin(), d.begin() + d.size() / 2, d.begin() + d.size() / 2))
        d.resize(d.size() / 2);
}

// 16-bit big-endian words, bits permuted by the board, each a sign and a 15-bit log2 magnitude.
void decode(const std::vector<uint8_t>& raw, std::vector<int16_t>& out) {
    for (size_t i = 0; i + 1 < raw.size(); i += 2) {
        const int w = raw[i] << 8 | raw[i + 1];
        int o = w & 0x8000;
        o |= (w << 8) & 0x4000;
        o |= (w >> 1) & 0x3F80;
        o |= (w << 1) & 0x007E;
        o |= (w >> 7) & 0x0001;
        const double amp = std::pow(2.0, ((o & 0x7FFF) - 32767.0) / 2048.0);
        const int v = static_cast<int>((o & 0x8000 ? -amp : amp) * 32767.0);
        out.push_back(static_cast<int16_t>(std::clamp(v, -32767, 32767)));
    }
}

// Upstream's sanity net: if the block layout were wrong these would leave their ranges at once.
constexpr int kChecks[8][3] = {{2, 10, 6}, {5, 10, 6}, {2, 42, 7}, {6, 18, 8}, {6, 30, 31}, {0, 7, 99}, {0, 6, 1}, {0, 14, 30}};
bool sane(const std::vector<std::vector<uint8_t>>& bodies) {
    for (const auto& body : bodies)
        for (const auto& c : kChecks)
            if (body[static_cast<size_t>(c[0] * 64 + c[1])] > c[2]) return false;
    return true;
}

// A D-50 memory card's raw image (specs/d50-cards.md): "Roland D-50 " at 0, as the hardware checks it, patches 1-36 at
// 0x40, 37-64 at 0x4000, reverb types 17-32 at 0x7100. It has no samples and no checksum.
constexpr size_t kCardSize = 32768;
bool is_card(const std::vector<uint8_t>& d) {
    static const char kId[] = "Roland D-50 ";
    return d.size() >= 12 && std::equal(kId, kId + 12, d.begin());
}

// The card's 64 patches; empty when the image is cut short or damaged (a byte above 127 or out of range).
std::vector<std::vector<uint8_t>> card_patches(const std::vector<uint8_t>& d) {
    if (!is_card(d) || d.size() < kCardSize) return {};
    std::vector<std::vector<uint8_t>> out;
    for (size_t p = 0; p < 64; ++p) {
        const auto at = d.begin() + static_cast<std::ptrdiff_t>(p < 36 ? 0x40 + p * 448 : 0x4000 + (p - 36) * 448);
        out.emplace_back(at, at + 448);
        for (uint8_t b : out.back()) if (b > 127) return {};
    }
    if (!sane(out)) return {};
    return out;
}

std::vector<uint16_t> card_reverbs(const std::vector<uint8_t>& d) {   // d: an image card_patches() accepted
    std::vector<uint16_t> out(16 * 94);
    for (size_t w = 0; w < out.size(); ++w) out[w] = static_cast<uint16_t>(d[0x7100 + 2 * w] | d[0x7101 + 2 * w] << 8);
    return out;
}

// The patches of one SysEx bulk dump: DT1 messages, 448 bytes per patch from 02-00-00. A message with a wrong
// checksum is skipped, as the D-50 does; the dump is refused if a patch was lost with it. Old editors left a few values
// out of range in otherwise good banks: they are clamped. Empty when it isn't a D-50 dump.
std::vector<std::vector<uint8_t>> sysex_patches(const std::vector<uint8_t>& raw) {
    constexpr size_t kBase = 0x8000, kSize = 448, kEnd = kBase + 64 * kSize;
    std::vector<int16_t> mem(kEnd, -1);
    bool lost = false;
    size_t i = 0;
    while (true) {
        const auto a = std::find(raw.begin() + static_cast<std::ptrdiff_t>(i), raw.end(), uint8_t(0xF0));
        if (a == raw.end()) break;
        const auto b = std::find(a, raw.end(), uint8_t(0xF7));
        if (b == raw.end()) break;
        i = static_cast<size_t>(b - raw.begin()) + 1;
        const size_t n = static_cast<size_t>(b - a) + 1;
        const uint8_t* m = &*a;
        if (n < 10 || m[1] != 0x41 || m[3] != 0x14 || m[4] != 0x12) continue;
        if (!sum_ok(m, n)) {
            lost = true;
            continue;
        }
        const size_t addr = m[5] * 16384u + m[6] * 128u + m[7];
        for (size_t k = 8; k + 2 < n; ++k)
            if (addr + (k - 8) < kEnd) mem[addr + (k - 8)] = m[k];
    }
    std::vector<std::vector<uint8_t>> out;
    const auto whole = [&](size_t at) { return std::all_of(&mem[at], &mem[at] + kSize, [](int16_t v) { return v >= 0; }); };
    for (size_t p = 0; p < 64 && whole(kBase + p * kSize); ++p) {
        std::vector<uint8_t> body(kSize);
        for (size_t k = 0; k < kSize; ++k) body[k] = static_cast<uint8_t>(mem[kBase + p * kSize + k] & 0x7F);
        out.push_back(std::move(body));
    }
    if (lost && out.size() < 64) return {};
    if (out.empty() && whole(0)) {
        out.emplace_back(kSize);   // one patch, sent to the edit buffer at 00-00-00
        for (size_t k = 0; k < kSize; ++k) out[0][k] = static_cast<uint8_t>(mem[k] & 0x7F);
    }
    for (auto& body : out)
        for (const auto& c : kChecks) {
            uint8_t& v = body[static_cast<size_t>(c[0] * 64 + c[1])];
            v = std::min(v, static_cast<uint8_t>(c[2]));
        }
    return out;
}

bool load(const std::string& dir, studio::RomReport& rep) {
    std::lock_guard<std::mutex> lock(gLoad);
    rep = {};
    std::vector<uint8_t> a, b, prom;
    std::vector<std::filesystem::path> syx;   // the banks: SysEx dumps and card images
    for (const auto& p : studio::rom::files(dir)) {
        if (studio::rom::lower(p.extension().u8string()) == ".syx") { syx.push_back(p); continue; }
        std::vector<uint8_t> d;
        if (!studio::rom::read(p, d, 1, 2u << 20)) continue;
        if (is_card(d)) { syx.push_back(p); continue; }
        fold(d);
        const uint32_t c = crc32(d);
        if (c == kPcmA) a = d;
        else if (c == kPcmB) b = d;
        else if (c == kPcmCombined && a.empty()) {
            a.assign(d.begin(), d.begin() + static_cast<std::ptrdiff_t>(d.size() / 2));
            b.assign(d.begin() + static_cast<std::ptrdiff_t>(d.size() / 2), d.end());
        } else if (d.size() == 65536 && prom.empty()) {
            static const char kName[] = "Marmba";
            if (std::search(d.begin(), d.end(), kName, kName + 6) != d.end()) prom = d;
        }
    }
    rep.files = {{"PCM ROM A (IC30, 256 KB, CRC32 1461C0FB) or the combined PCM (512 KB, E2AED2D9)", !a.empty()},
                 {"PCM ROM B (IC29, 256 KB, CRC32 E50599BF)", !b.empty()},
                 {"Program EPROM (IC22, 64 KB: v1.04 to v2.22)", !prom.empty()}};
    rep.error = studio::rom::missing(rep);

    if (!rep.error.empty() && !gTables.load(std::memory_order_acquire)) {
        rep.files.push_back({"SysEx and card patch banks (optional): read once the ROMs are there", true});
        return false;
    }
    std::unique_ptr<Set> fresh;
    const Set* set = gTables.load(std::memory_order_acquire);
    if (!set) {   // the first load: the PCM and the reverb ROM, for good
        fresh = std::make_unique<Set>();
        fresh->pcm.reserve(a.size() / 2 + b.size() / 2);
        decode(a, fresh->pcm);
        decode(b, fresh->pcm);
        if (fresh->pcm.size() != d5::kPcmWords) {
            rep.error = "the PCM ROMs decode to the wrong size";
            return false;
        }
        fresh->romReverbs = eprom_reverbs(prom);
        set = fresh.get();
    }

    // Banks, one per SysEx dump or card image, added after those already loaded (never replaced): the factory PND50-00.syx first,
    // then the rest in the order they arrived (file time), so a song's bank letter stays the same.
    auto when = [](const std::filesystem::path& p) {
        std::error_code ec;
        return std::filesystem::last_write_time(p, ec);
    };
    std::sort(syx.begin(), syx.end(), [&](const auto& x, const auto& y) {
        const bool fx = studio::rom::lower(x.filename().u8string()) == "pnd50-00.syx";
        const bool fy = studio::rom::lower(y.filename().u8string()) == "pnd50-00.syx";
        if (fx != fy) return fx;
        const auto tx = when(x), ty = when(y);
        return tx != ty ? tx < ty : x < y;
    });
    int count = gBankCount.load(std::memory_order_relaxed);
    std::string refused, full;
    auto add = [&](std::unique_ptr<Bank> bk, const std::string& file) {
        std::snprintf(bk->label, sizeof bk->label, "%c %s", 'A' + count, file.c_str());
        gBanks[count] = bk.release();
        gBankCount.store(++count, std::memory_order_release);
    };
    for (const auto& p : syx) {
        std::vector<uint8_t> d;
        if (!studio::rom::read(p, d, 10, 2u << 20)) { refused += " " + p.filename().u8string(); continue; }
        const bool card = is_card(d);
        if (card && d.size() > kCardSize) d.resize(kCardSize);   // a 32 KB card read as 64 KB: doubled or padded
        const uint32_t c = crc32(d);
        bool have = false;
        for (int k = 0; k < count; ++k) have = have || gBanks[k]->crc == c;
        if (have) continue;
        const auto got = card ? card_patches(d) : sysex_patches(d);
        if (got.empty()) { refused += " " + p.filename().u8string(); continue; }
        if (count >= kMaxBanks) { full += " " + p.filename().u8string(); continue; }
        auto bk = std::make_unique<Bank>();
        bk->crc = c;
        bk->card = card;
        bk->reverbs = card ? card_reverbs(d) : sysex_reverbs(d);
        for (size_t k = 0; k < got.size(); ++k) {
            bk->patches.push_back(d5::patch_from_bytes(got[k].data(), set->pcm.data()));
            patch_name(got[k], static_cast<int>(k), bk->names[k], sizeof bk->names[k]);
        }
        add(std::move(bk), p.stem().u8string());
    }
    if (count == 0) {   // no dump: upstream's 8 hand-built patches are bank A
        auto bk = std::make_unique<Bank>();
        for (int i = 0; i < d5::kPresetCount; ++i) {
            d5::Preset pr = d5::preset(i);
            d5::preset_bind(pr.spec, set->pcm.data(), pr.pcm1, pr.pcm2);
            bk->patches.push_back(pr.spec);
            std::snprintf(bk->names[i], sizeof bk->names[i], "%d%d %s", i / 8 + 1, i % 8 + 1, pr.name);
        }
        add(std::move(bk), "built-in");
    }
    std::string list;
    for (int k = 0; k < count; ++k) list += std::string(k ? ", " : " (") + gBanks[k]->label + (k + 1 == count ? ")" : "");
    rep.files.push_back({"SysEx and card patch banks (optional): " + std::to_string(count) + " bank" + (count == 1 ? "" : "s") + list +
                         (refused.empty() ? "" : "; not D-50 dumps, or damaged:" + refused) +
                         (full.empty() ? "" : "; no room past bank P:" + full), true});
    // shortcut: a loaded set and its banks live until the Lab quits (voices may hold them); never unloaded.
    if (fresh) gTables.store(fresh.release(), std::memory_order_release);   // after bank A: a voice always finds one
    return true;
}

bool ready() { return gTables.load(std::memory_order_acquire) != nullptr; }

// LOAD ROMS: the files load() above would use, by its rules (CRC32 of the PCM dumps, "Marmba" in the program EPROM,
// a valid SysEx bank or card image).
void recognise(const std::vector<studio::RomCandidate>& files, std::vector<char>& keep) {
    for (size_t i = 0; i < files.size(); ++i) {
        const std::string n = studio::rom::lower(files[i].name);
        std::vector<uint8_t> d = files[i].data;
        if (d.empty() || d.size() > (2u << 20)) continue;
        if (is_card(d)) { keep[i] = !card_patches(d).empty(); continue; }
        if (n.size() > 4 && n.compare(n.size() - 4, 4, ".syx") == 0) {
            if (d.size() >= 10 && d.size() <= (1u << 20) && !sysex_patches(d).empty()) keep[i] = 1;
            continue;
        }
        fold(d);
        const uint32_t c = crc32(d);
        static const char kName[] = "Marmba";
        if (c == kPcmA || c == kPcmB || c == kPcmCombined ||
            (d.size() == 65536 && std::search(d.begin(), d.end(), kName, kName + 6) != d.end()))
            keep[i] = 1;
    }
}

double bench();

}  // namespace

const Set* tables() { return gTables.load(std::memory_order_acquire); }
int bank_count() { return gBankCount.load(std::memory_order_acquire); }
const Bank* bank(int i) { return i >= 0 && i < bank_count() ? gBanks[i] : nullptr; }
const studio::RomSpec kRom = {"D5", &load, &ready, &bench, &recognise};

}  // namespace tw_synth_pico_d5

#include "synth.h"

namespace tw_synth_pico_d5 {
namespace {

// One held note on made-up PCM (a sine): the dearest of the 8 built-in patches, played as a Dual patch (both tones,
// as many factory patches are), which is the voice's worst case.
double bench() {
    Set s;
    s.pcm.resize(d5::kPcmWords);
    for (size_t i = 0; i < s.pcm.size(); ++i) s.pcm[i] = static_cast<int16_t>(12000.0 * std::sin(i * 6.2831853 / 64.0));
    double worst = -1.0;
    for (int i = 0; i < d5::kPresetCount; ++i) {
        d5::Preset pr = d5::preset(i);
        d5::preset_bind(pr.spec, s.pcm.data(), pr.pcm1, pr.pcm2);
        pr.spec.lower = pr.spec.upper;
        pr.spec.key_mode = d5::KeyMode::kDual;
        auto v = std::make_unique<Engine>();
        v->play(pr.spec, nullptr);   // no reverb program on synthetic tables: the engine alone
        v->strike(60, 100.f / 127.f);
        float out[64], outR[64];
        const int seconds = 2, blocks = 32000 * seconds / 64;
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < blocks; ++b) v->render(out, outR, 64);
        const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        if (v->sounding()) worst = std::max(worst, 100.0 * sec / seconds);
    }
    return worst;   // -1: no note sounded, the measure is void
}

}  // namespace
}  // namespace tw_synth_pico_d5
