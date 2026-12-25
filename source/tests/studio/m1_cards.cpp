// PICO M1's sound cards and program cards (specs/m1-cards.md), on an invented ROM set and invented cards: each sound is
// a sine of its own pitch, so what plays is known by its frequency. No Korg data. Usage: ptm1-cards-check <scratch folder>
#include "studio/synth_params.h"
#include "studio/synths/pico_m1/synth.h"
#include "studio/synths/pico_m1/card.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

using namespace tw_synth_pico_m1;
using Bytes = std::vector<uint8_t>;
namespace fs = std::filesystem;

static int gFailures = 0, gAge = 0;
static void check(bool ok, const char* what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what);
    gFailures += !ok;
}
static void put16(Bytes& d, size_t at, int v) { d[at] = static_cast<uint8_t>(v); d[at + 1] = static_cast<uint8_t>(v >> 8); }
static void put24(Bytes& d, size_t at, int v) { put16(d, at, v); d[at + 2] = static_cast<uint8_t>(v >> 16); }
static void text(Bytes& d, size_t at, const char* s) { for (int i = 0; i < 10; ++i) d[at + i] = static_cast<uint8_t>(*s ? *s++ : ' '); }
static int sine(int i, int period) { return static_cast<int>(std::lround(12000.0 * std::sin(i * 6.283185307 / period))); }

// Files get rising times: banks and cards come in the order they were written.
static void save(const fs::path& p, const Bytes& d) {
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(d.data()), static_cast<std::streamsize>(d.size()));
    fs::last_write_time(p, fs::file_time_type::clock::now() + std::chrono::seconds(10 * ++gAge));
}

// A ROM set the loader takes: internal multisound n has period 64 (32 for number 1), all drums period 128.
static void fake_roms(const fs::path& dir) {
    constexpr size_t kDs = 0x175C0;
    Bytes os(0x20000, 0);
    for (int i = 0; i < 256; ++i) { put16(os, 0x10C22 + 2 * i, 0x400); put16(os, 0x10E22 + 2 * i, 0x400); put16(os, 0x116AB + 2 * i, 15629); }
    put16(os, 0x109CA + 2 * 99, 8191);
    for (int k = 0; k < 153; ++k) put16(os, kDs + 0x616 + 2 * k, static_cast<int>(std::lround(4096.0 * std::exp2((k - 128) / 12.0))));
    for (int j = 0; j < 128; ++j) put16(os, kDs + 0x748 + 2 * j, static_cast<int>(std::lround(65536.0 * (std::exp2(j / 1536.0) - 1.0))));
    os[kDs + 0x849] = static_cast<uint8_t>(-38);
    os[kDs + 0x84A] = 5;
    for (int i = 0; i < 14; ++i) put16(os, kDs + 0x854 + 2 * i, 0xFFF);
    for (int i = 0; i <= 100; ++i) put16(os, kDs + 0x8272 + 2 * i, i == 50 ? 360 : 511 * i / 100);
    for (int n = 0; n < 2; ++n) {   // two split and sample records
        const size_t split = kDs + 0x1000 + 10 * n, smp = kDs + 0x1100 + 14 * n;
        put16(os, split, 0x1100 + 14 * n);
        os[split + 2] = 127; os[split + 3] = 5; os[split + 5] = 60;
        put24(os, smp + 2, 0x1000 * (n + 1)); put24(os, smp + 6, 0x1000 * (n + 1)); os[smp + 9] = 4; put24(os, smp + 10, 0x1000 * (n + 1) + 640);
    }
    for (int i = 0; i < 100; ++i) {
        const size_t m = kDs + 0x6978 + 14 * i;
        put16(os, m, 0x1000 + (i == 1 ? 10 : 0));
        os[m + 3] = 1;
        text(os, m + 4, i == 0 ? "Piano" : i == 1 ? "E.Piano 1" : "x");
    }
    for (int i = 0; i < 44; ++i) {
        const size_t r = kDs + 0x5B9E + 14 * i;
        put24(os, r + 2, 0x5000); put24(os, r + 6, 0x5000); os[r + 9] = 4; put24(os, r + 10, 0x5000 + 1280);
    }
    text(os, kDs + 0x6F48, "Kick 1");
    Bytes even(0x10000), odd(0x10000);
    for (size_t i = 0; i < 0x10000; ++i) { even[i] = os[2 * i]; odd[i] = os[2 * i + 1]; }
    save(dir / "even.bin", even);
    save(dir / "odd.bin", odd);
    Bytes coef(0x10000, 0);
    for (int ph = 0; ph < 4096; ++ph) { coef[ph * 8 + 2] = 1; coef[ph * 8 + 3] = 76; coef[ph * 8 + 4] = 77; }
    for (int i = 0; i < 4096; ++i)
        for (int bank : {0x8000, 0xC000}) {
            const int t0 = i * 4 - 8191, k = i * 2;
            coef[bank + i] = static_cast<uint8_t>(t0); coef[bank + 0x1000 + i] = static_cast<uint8_t>(t0 >> 8);
            coef[bank + 0x2000 + i] = static_cast<uint8_t>(k); coef[bank + 0x3000 + i] = static_cast<uint8_t>(k >> 8);
        }
    save(dir / "IC30.bin", coef);
    for (int k = 0; k < 4; ++k) {
        Bytes lo(0x80000, 0), hi(0x80000, 0);
        if (k == 0)
            for (int i = 0; i < 0x800; ++i)
                for (int z = 0; z < 3; ++z) {
                    const int at = z == 2 ? 0x5000 : 0x1000 * (z + 1), v = sine(i, z == 0 ? 64 : z == 1 ? 32 : 128);
                    lo[at + i] = static_cast<uint8_t>(v); hi[at + i] = static_cast<uint8_t>(v >> 8);
                }
        save(dir / ("IC" + std::to_string(36 + k) + ".bin"), lo);
        save(dir / ("IC" + std::to_string(40 + k) + ".bin"), hi);
    }
}

// A card with two multisounds (the first: `p0` up to key 71, then p1 to key 96) and two drums (p2, p0).
static Bytes fake_card(int p0, int p1, int p2) {
    Bytes d(2 * 0x4000, 0);
    std::memcpy(d.data(), "KORG\x0F\x00TESTCARD01", 16);
    const int head[4][3] = {{0x100, 2, 0x08}, {0x200, 2, 0x0C}, {0x300, 3, 0x10}, {0x400, 3, 0x14}};
    for (auto& h : head) { put16(d, 2 * h[2], h[0]); put16(d, 2 * h[2] + 4, h[1]); }
    put16(d, 0x200, 0); d[0x203] = 2; text(d, 0x204, "Test Low");
    put16(d, 0x20E, 2); d[0x211] = 1; text(d, 0x212, "Test High");
    put16(d, 0x400, 2); text(d, 0x402, "Drum A");
    put16(d, 0x40C, 0); text(d, 0x40E, "Drum B");
    const int splits[3][3] = {{0, 71, 60}, {1, 96, 60}, {1, 127, 60}};
    for (int i = 0; i < 3; ++i) { const size_t r = 0x600 + 10 * i; put16(d, r, splits[i][0]); d[r + 2] = static_cast<uint8_t>(splits[i][1]); d[r + 3] = 5; d[r + 5] = 60; }
    const int per[3] = {p0, p1, p2};
    for (int n = 0; n < 3; ++n) {
        const size_t r = 0x800 + 14 * n;
        const int at = 0x1000 * (n + 1);
        put24(d, r + 2, at | 0x380000); put24(d, r + 6, at | 0x380000); d[r + 9] = 4; put24(d, r + 10, at + per[n] * 20);
        for (int i = 0; i < per[n] * 20 + 8; ++i) put16(d, 2 * (at + i), sine(i, per[n]));
    }
    return d;
}

static Bytes program(const char* name, int mode, int ms) {
    Bytes p(143, 0);
    text(p, 0, name);
    p[10] = static_cast<uint8_t>(mode);
    p[12] = static_cast<uint8_t>(ms);
    const int o = 63;
    p[o + 8] = 99; p[o + 23] = 99; p[o + 30] = 99; p[o + 32] = 99; p[o + 34] = 99; p[o + 35] = 10;
    return p;
}

// Programs 0 internal 0, 1 card 0, 2 card 1, 3 card 40, 4 drum kit 1; kit 1: C2 card drum 0, D2 card drum 1, E2 internal 1.
static std::vector<Bytes> programs() {
    std::vector<Bytes> v(100, program("Init", 0, 0));
    v[1] = program("Card Low", 0, 100);
    v[2] = program("Card High", 0, 101);
    v[3] = program("Card None", 0, 140);
    v[4] = program("Card Kit", 2, 0);
    return v;
}
static Bytes all_data_syx(int salt, bool programsOnly = false) {
    Bytes u(13261, 0);
    const uint8_t kit[3][6] = {{45, 36, 5, 0, 0, 0}, {46, 38, 5, 0, 0, 0}, {1, 40, 5, 0, 0, 0}};
    for (int i = 0; i < 3; ++i) std::memcpy(&u[21 + 7 * i], kit[i], 6);
    for (const Bytes& p : programs()) u.insert(u.end(), p.begin(), p.end());
    u[900] = static_cast<uint8_t>(salt);
    if (programsOnly) u.erase(u.begin(), u.begin() + 13261);
    const size_t real = u.size();   // the M1 sends a short last group
    while (u.size() % 7) u.push_back(0);
    Bytes d = {0xF0, 0x42, 0x30, 0x19, 0x50, 0, 0, 0};
    if (programsOnly) d = {0xF0, 0x42, 0x30, 0x19, 0x4C, 0};
    for (size_t i = 0; i < u.size(); i += 7) {
        uint8_t hi = 0;
        for (int j = 0; j < 7; ++j) hi |= static_cast<uint8_t>((u[i + j] >> 7) << j);
        d.push_back(hi);
        for (int j = 0; j < 7; ++j) d.push_back(u[i + j] & 127);
    }
    d.resize(d.size() - (u.size() - real));
    d.push_back(0xF7);
    return d;
}
static Bytes program_card() {
    Bytes d(0x8000, 0);
    std::memcpy(d.data(), "KORG\x10\x01", 6);
    for (size_t i = 0; i < 120; ++i) d[0x29 + 10 * i] = d[0x2A + 10 * i] = 0xFF;
    // sample 2 of the sound card on C2 (its Drum A), tuned -170 cents as the M1 stores it; internal 1 on E2
    const uint8_t kit[2][10] = {{2, 0x80, 36, 5, 30, 38, 0, 0, 0, 0}, {0, 0, 40, 5, 0, 40, 0, 0, 0, 0}};
    for (int i = 0; i < 2; ++i) std::memcpy(&d[0x29 + 10 * i], kit[i], 10);
    const std::vector<Bytes> ps = programs();
    for (size_t i = 0; i < 100; ++i) std::memcpy(&d[0x3549 + 143 * i], ps[i].data(), 143);
    return d;
}

struct Player {
    std::unique_ptr<Voice> v = std::make_unique<Voice>();
    int c[kCount] = {program_byte(0), 128, 128, 128, 128, 0, bank_byte(0)};
    float hz = 440.f;
    void strike(int bank, int prog, int key) {
        c[kProgram] = program_byte(prog);
        c[kBank] = bank_byte(bank);
        hz = 440.f * std::exp2((key - 69) / 12.f);
        v->start(hz);
    }
    // What sounds, in Hz, over the next fifth of a second; 0 when silent.
    float heard() {
        float b[24], peak = 0, last = 0;
        int ups = 0;
        double first = -1, end = -1;
        for (int n = 0; n < 600; ++n) {
            v->render(b, 24, hz, .5f, .5f, 1.f, c);
            for (int i = 0; i < 24; ++i) {
                if (!std::isfinite(b[i])) return -1.f;
                peak = std::max(peak, std::fabs(b[i]));
                if (n > 100 && last < 0 && b[i] >= 0) { const double t = 24 * n + i - b[i] / (b[i] - last); if (first < 0) first = t; else ++ups; end = t; }
                last = b[i];
            }
        }
        return peak < 1e-4f || ups < 1 ? 0.f : static_cast<float>(ups * 48000.0 / (end - first));
    }
};
static bool near_hz(float got, double want) {
    const bool ok = std::fabs(got - want) < 0.01 * want + 0.01;
    if (!ok) std::printf("      heard %.1f Hz, expected %.1f\n", got, want);
    return ok;
}
static float play(int bank, int prog, int key) { Player p; p.strike(bank, prog, key); return p.heard(); }
static double tone(int period, double semis = 0) { return 31250.0 / period * std::exp2(semis / 12.0); }

int main(int argc, char** argv) {
    if (argc < 2) return std::puts("usage: ptm1-cards-check <scratch folder>"), 2;
    // The reader alone.
    const Bytes good = fake_card(16, 24, 40);
    Bytes swapped = good;
    for (size_t i = 0; i + 1 < swapped.size(); i += 2) std::swap(swapped[i], swapped[i + 1]);
    Card a, b;
    std::string why;
    check(read_sound_card(good, a, why) && a.ms.size() == 2 && a.splits.size() == 3 && a.drumCount == 2 && a.bad == 0 &&
              std::strcmp(a.ms[1].name, "Test High ") == 0 && a.splits[1].start == 0x2000, "a card is read");
    check(read_sound_card(swapped, b, why) && b.pcm == a.pcm && b.bad == 0, "the other byte order reads the same");
    auto sane = [](const Card& c) {
        for (const auto& m : c.ms) if (m.count && size_t(m.first) + m.count > c.splits.size()) return false;
        auto in = [](const auto& s) { return (s.flags & m1::kSilent) || (s.start <= s.end && s.loop <= s.end && s.end < uint32_t(kCardWords)); };
        for (const auto& s : c.splits) if (!in(s)) return false;
        for (const auto& s : c.drums) if (!in(s)) return false;
        return c.ms.size() <= 50 && c.pcm.size() == size_t(kCardWords) + 16;
    };
    bool ok = true;
    const size_t lastEnd = 2 * (0x3000 + 40 * 20);   // where its last sound ends
    int cutRead = 0, damagedRead = 0;
    for (size_t n = 0; n < good.size(); n += n < 0x900 ? 1 : 211) {
        const bool r = read_sound_card(Bytes(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(n)), b, why);
        cutRead += r;
        ok = ok && (!r || (sane(b) && (b.bad > 0 || n > lastEnd)));
    }
    check(ok && cutRead > 0, "a card cut anywhere is refused, or loses only the sounds past the cut");
    std::srand(1);
    ok = true;
    for (int t = 0; t < 1500; ++t) {
        Bytes d = good;
        for (int k = 0; k < 1 + t % 12; ++k) d[6 + std::rand() % (t & 1 ? 0x2A : 0x830)] = static_cast<uint8_t>(std::rand());
        const bool r = read_sound_card(d, b, why);
        damagedRead += r;
        ok = ok && (!r || sane(b));
    }
    check(ok && damagedRead > 100, "1500 damaged cards never point outside the card");
    Bytes pc = program_card();
    check(read_program_card(pc).size() == 13261 + 14300 && read_program_card(Bytes(pc.begin(), pc.begin() + 0x3549)).empty(),
          "a program card is read, a cut one refused");
    {
        Bytes fifty(0x8000, 0);
        std::memcpy(fifty.data(), "KORG\x11\x01", 6);
        std::memcpy(&fifty[0x1D11], program("Half Card", 0, 0).data(), 143);
        const Bytes u = read_program_card(fifty);
        check(!u.empty() && std::memcmp(&u[13261], "Half Card", 9) == 0, "a 50-program card is read");
    }

    // The loader and the voice.
    const fs::path dir = fs::u8path(argv[1]) / "m1";
    fs::remove_all(dir);
    fs::create_directories(dir);
    fake_roms(dir);
    save(dir / "M1preld.syx", all_data_syx(1));
    save(dir / "MPC-07.syx", all_data_syx(2));
    studio::RomReport rep;
    auto load = [&] { const bool r = kRom.load(dir.u8string(), rep); for (const auto& f : rep.files) if (!f.found) std::printf("      missing: %s\n", f.name.c_str()); return r; };
    check(load() && bank_count() == 2 && rep.files.size() == 11, "the invented ROMs and two dumps load without a card");
    check(near_hz(play(0, 0, 60), tone(64)), "an internal sound plays");
    check(near_hz(play(0, 1, 60), tone(64)) && near_hz(play(0, 2, 60), tone(32)), "no card: a card sound plays the internal one 100 lower");
    check(play(0, 4, 36) == 0.f && near_hz(play(0, 4, 40), tone(128)), "no card: a card drum is silent, an internal one plays");
    check(std::string(bank(0)->label) == "A M1preld (no card)" && std::string(bank(0)->names[1]) == "01 Card Low (no card)" &&
              std::string(bank(0)->names[0]) == "00 Init" && std::string(bank(0)->names[4]) == "04 Card Kit (no card)", "no card: the names say so");

    Player held;
    held.strike(0, 1, 60);
    check(near_hz(held.heard(), tone(64)), "a note is held");
    save(dir / "MSC-03 dump.rom", good);
    save(dir / "MSC-07.bin", fake_card(20, 28, 48));
    Bytes many = good;
    put16(many, 2 * 0x0A, 51);
    save(dir / "broken.bin", many);
    save(dir / "MSC-11 cut.bin", Bytes(good.begin(), good.begin() + 2 * 0x2800));   // its third sound is gone
    check(load() && bank_count() == 2 && rep.files.size() == 12, "cards are added while the synth plays");
    std::printf("      %s\n      %s\n", rep.files[10].name.c_str(), rep.files[11].name.c_str());
    check(rep.files[11].name.find("broken.bin (its tables") != std::string::npos && rep.files[11].name.find("MSC-11 cut (2 multisounds, 2 drums, 1 damaged") != std::string::npos,
          "the report lists the cards, the refused one and the damaged sound");
    check(near_hz(held.heard(), tone(64)), "the held note keeps its sound");
    held.strike(0, 1, 60);
    check(near_hz(held.heard(), tone(16)), "the next note plays the card");
    check(near_hz(play(0, 2, 60), tone(24)) && near_hz(play(0, 1, 72), tone(24, 12)), "multisounds and key zones");
    check(play(0, 1, 97) == 0.f, "above the highest zone: silent");
    check(play(0, 3, 60) == 0.f && std::string(bank(0)->names[3]) == "03 Card None (no card)", "a sound the card lacks: silent, and marked");
    check(near_hz(play(0, 4, 36), tone(40)) && near_hz(play(0, 4, 38), tone(16)) && near_hz(play(0, 4, 40), tone(128)), "card and internal drums");
    check(near_hz(play(1, 1, 60), tone(20)) && std::string(bank(1)->label) == "B MPC-07 + MSC-07", "MPC-07 plays with MSC-07, not with the older card");
    check(std::string(bank(0)->label) == "A M1preld + MSC-03 dump", "a bank with no number plays with the oldest card");

    save(dir / "MPC-03 image", pc);
    save(dir / "MPC-09.syx", all_data_syx(3));
    save(dir / "MPC-11.syx", all_data_syx(4));
    check(load() && bank_count() == 5, "a program card is a bank");
    check(std::string(bank(2)->label) == "C MPC-03 image + MSC-03 dump" && near_hz(play(2, 1, 60), tone(16)), "a program card plays with its sound card");
    check(near_hz(play(2, 4, 36), tone(40, -1.7)) && near_hz(play(2, 4, 40), tone(128)), "a program card's drum kit, with its tuning");
    check(std::string(bank(3)->label) == "D MPC-09 (no card)", "a bank whose number no card has: no card");
    check(near_hz(play(4, 1, 60), tone(16)) && near_hz(play(4, 2, 60), tone(24)) && play(4, 4, 36) == 0.f, "a cut card: only the lost sound is silent");
    save(dir / "PROGRAMS.syx", all_data_syx(0, true));
    check(load() && bank_count() == 6 && near_hz(play(5, 1, 60), tone(16)), "an ALL PROGRAM dump is a bank");
    check(near_hz(play(5, 4, 40), tone(128)), "its drum programs play bank A's kits");
    check(load() && bank_count() == 6, "loading again adds nothing");

    std::vector<studio::RomCandidate> files = {{"a.rom", good}, {"b", pc}, {"c.bin", many}, {"d.bin", Bytes(good.size(), 0)},
                                              {"e.syx", all_data_syx(0, true)}};
    std::vector<char> keep(files.size(), 0);
    kRom.recognise(files, keep);
    check(keep[0] && keep[1] && !keep[2] && !keep[3] && keep[4], "LOAD ROMS keeps cards by content, whatever their names");
    std::printf(gFailures ? "%d FAILED\n" : "all passed\n", gFailures);
    return gFailures != 0;
}
