// D-50 memory cards (specs/d50-cards.md): a made-up card in the real layout (no Roland data) is recognised by its
// content under any name, its 64 patches and 16 reverb types land in the right places, and truncated, damaged, wrongly
// marked and noise files are refused. A card's reverb program plays, and a hostile one can't run away.
// Usage: ptd50-cards-check [folder; when it holds a COPY of the D5 ROMs, made-up cards are written into it, then removed]
#include "../../native/studio/synths/pico_d5/rom.cpp"   // its internals are the subject

using namespace tw_synth_pico_d5;
namespace fs = std::filesystem;
using Bytes = std::vector<uint8_t>;

static int failures = 0;
static void ok(bool good, const char* what) {
    std::printf("%s: %s\n", good ? "ok  " : "FAIL", what);
    failures += !good;
}

static size_t patch_at(int p) { return p < 36 ? 0x40u + p * 448u : 0x4000u + (p - 36) * 448u; }

// Every patch zeroed but for its name, "Aa" to "Hh" (its bank and number); reverb word w is w itself.
static Bytes made_up_card() {
    Bytes d(32768, 0);
    std::memcpy(d.data(), "Roland D-50 ", 12);
    for (int p = 0; p < 64; ++p) {
        d[patch_at(p) + 384] = static_cast<uint8_t>(1 + p / 8);
        d[patch_at(p) + 385] = static_cast<uint8_t>(27 + p % 8);
        d[patch_at(p) + 384 + 30] = static_cast<uint8_t>(p % 32);
    }
    for (int w = 0; w < 16 * 94; ++w) {
        d[0x7100u + 2u * w] = static_cast<uint8_t>(w & 255);
        d[0x7101u + 2u * w] = static_cast<uint8_t>(w >> 8);
    }
    return d;
}

static bool kept(const char* name, const Bytes& d) {
    std::vector<char> keep(1, 0);
    kRom.recognise({{name, d}}, keep);
    return keep[0] != 0;
}

// Two seconds of a held note: its peak, or -1 when a sample isn't finite. `wet` gets the RMS of what `reverb` adds.
static float render(Engine& e, std::vector<float>& out) {
    e.strike(60, .8f);
    float l[64], r[64], peak = 0.f;
    out.clear();
    for (int b = 0; b < 1000; ++b) {
        if (b == 300) e.release();
        e.render(l, r, 64);
        for (int i = 0; i < 64; ++i) {
            if (!std::isfinite(l[i]) || !std::isfinite(r[i])) return -1.f;
            peak = std::max({peak, std::fabs(l[i]), std::fabs(r[i])});
            out.push_back(l[i]);
            out.push_back(r[i]);
        }
    }
    return peak;
}
static double rms(const std::vector<float>& a) {
    double s = 0;
    for (float v : a) s += double(v) * v;
    return std::sqrt(s / std::max<size_t>(1, a.size()));
}

static void write(const fs::path& p, const Bytes& d) {
    std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(d.data()), static_cast<std::streamsize>(d.size()));
}

int main(int argc, char** argv) {
    const Bytes card = made_up_card();

    ok(kept("anything.bin", card) && kept("CARD", card) && kept("card.syx", card), "a card is recognised under any name");
    Bytes twice = card, padded = card;
    twice.insert(twice.end(), card.begin(), card.end());
    padded.resize(65536, 0xFF);
    ok(kept("a.bin", twice) && kept("a.bin", padded), "a 64 KB read, doubled or padded, is the same card");

    const auto got = card_patches(card);
    bool order = got.size() == 64;
    for (int p = 0; order && p < 64; ++p) {
        char name[24], want[24];
        patch_name(got[static_cast<size_t>(p)], p, name, sizeof name);
        std::snprintf(want, sizeof want, "%d%d %c%c", p / 8 + 1, p % 8 + 1, 'A' + p / 8, 'a' + p % 8);
        order = std::string(name) == want;
    }
    ok(order, "64 patches in order, over the gap between 36 and 37");
    const auto words = card_reverbs(card);
    bool same = words.size() == 16 * 94;
    for (size_t w = 0; same && w < words.size(); ++w) same = words[w] == w;
    ok(same, "16 reverb types, 94 words each, low byte first");
    Bank bk;
    bk.reverbs = words;
    const bool sysex = !bk.card_reverb(16);
    bk.card = true;
    ok(sysex && !bk.card_reverb(15) && !bk.card_reverb(32) && *bk.card_reverb(16) == 0 && *bk.card_reverb(31) == 15 * 94,
       "types 17-32 come from the card, others and SysEx banks don't");

    bool refused = !kept("a.bin", {}) && !kept("a.bin", Bytes(card.begin(), card.begin() + 12));
    for (size_t n : {size_t(11), size_t(0x4000), size_t(0x7CC0), size_t(32767)}) refused = refused && !kept("a.bin", Bytes(card.begin(), card.begin() + static_cast<std::ptrdiff_t>(n)));
    ok(refused, "truncated cards are refused");
    Bytes bad = card;
    bad[0] = 'r';
    Bytes high = card, range = card, blank(32768, 0xFF);
    high[patch_at(63) + 447] = 0x80;
    range[patch_at(36) + 384 + 30] = 32;   // the last reverb type is 31
    std::memcpy(blank.data(), "Roland D-50 ", 12);
    ok(!kept("a.bin", bad) && !kept("a.bin", high) && !kept("a.bin", range) && !kept("a.bin", blank),
       "a wrong ID, a damaged patch and a blank card are refused");
    uint32_t seed = 1;
    auto rnd = [&] { seed = seed * 1664525u + 1013904223u; return static_cast<uint8_t>(seed >> 24); };
    bool noise = false;
    for (int t = 0; t < 50; ++t) {
        Bytes d(32768);
        for (uint8_t& b : d) b = rnd();
        noise = noise || kept("a.bin", d);
        std::memcpy(d.data(), "Roland D-50 ", 12);
        noise = noise || kept("a.bin", d);
    }
    ok(!noise, "noise is refused, with the ID too");

    // The sound, on a sine for PCM: one of upstream's own patches.
    std::vector<int16_t> pcm(d5::kPcmWords);
    for (size_t i = 0; i < pcm.size(); ++i) pcm[i] = static_cast<int16_t>(12000.0 * std::sin(i * 6.2831853 / 64.0));
    d5::Preset pr = d5::preset(0);
    d5::preset_bind(pr.spec, pcm.data(), pr.pcm1, pr.pcm2);
    pr.spec.reverb.type = 16;
    pr.spec.reverb.balance = .5f;
    auto eng = std::make_unique<Engine>();
    std::vector<float> own, silent, stock, out;
    std::vector<uint16_t> prog(94, 0);
    eng->play(pr.spec, prog.data());
    ok(render(*eng, silent) > .001f, "an empty reverb program leaves the dry note");
    prog[13] = 8000; prog[2] = 1600; prog[19] = 13181;            // a delay: write, right and left reads (steps 15, 03, 37)
    prog[39 + 53] = prog[39 + 27] = 0x2200; prog[39 + 17] = 0x1400;   // its mark, steps 7A and 3F at 1; left level 1/2
    eng = std::make_unique<Engine>();   // the last note's state gone: only the reverb differs
    eng->play(pr.spec, prog.data());
    ok(render(*eng, own) > .001f, "a card's delay program renders");
    size_t start = 0, first = 0;
    while (start < silent.size() && std::fabs(silent[start]) < 1e-6f) ++start;
    while (first < own.size() && own[first] == silent[first]) ++first;
    std::printf("      the note starts at frame %zu, its echo at %zu\n", start / 2, first / 2);
    ok(first / 2 >= start / 2 + 6300 && first / 2 < start / 2 + 6500, "its echo comes after its own 200 ms");
    eng = std::make_unique<Engine>();
    eng->play(pr.spec, nullptr);
    ok(render(*eng, stock) > .001f && stock != own, "without a card program upstream's reverb plays");
    bool finite = true;
    for (int t = 0; t < 40; ++t) {
        for (uint16_t& w : prog) w = static_cast<uint16_t>(rnd() << 8 | rnd());
        if (t & 1) for (size_t k = 39; k < 94; ++k) prog[k] = static_cast<uint16_t>(0x3000 | (rnd() & 1 ? 0x7FF : 0x800));   // x16, both signs
        eng->play(pr.spec, prog.data());
        finite = finite && render(*eng, out) >= 0.f;
    }
    ok(finite, "hostile reverb programs stay finite");
    finite = true;
    for (int t = 0; t < 60; ++t) {   // any patch the reader lets through
        std::vector<Bytes> body(1, Bytes(448));
        for (uint8_t& b : body[0]) b = rnd() & 127;
        for (const auto& c : {std::pair<int, int>{138, 6}, {330, 6}, {170, 7}, {402, 8}, {414, 31}, {7, 99}, {6, 1}, {14, 30}})
            body[0][static_cast<size_t>(c.first)] = static_cast<uint8_t>(body[0][static_cast<size_t>(c.first)] % (c.second + 1));
        finite = finite && sane(body);
        eng->play(d5::patch_from_bytes(body[0].data(), pcm.data()), nullptr);
        finite = finite && render(*eng, out) >= 0.f;
    }
    ok(finite, "patches of random values stay finite");

    studio::RomReport rep;
    if (argc < 2 || !kRom.load(argv[1], rep)) std::printf("      the loader itself not run: no D5 ROMs given\n");
    else {
        const fs::path dir = fs::u8path(argv[1]);
        const Bytes cut(card.begin(), card.begin() + 20000);
        write(dir / "made-up.bin", card);
        write(dir / "cut.bin", cut);
        kRom.load(argv[1], rep);
        std::string said;
        for (const auto& f : rep.files) said += f.name + "\n";
        const int n = bank_count();
        ok(n >= 2 && bank(n - 1)->card && std::string(bank(n - 1)->label + 2) == "made-up" && std::string(bank(n - 1)->names[36]) == "55 Ee",
           "the card is the bank after the dumps, by its file's name");
        ok(said.find("damaged: cut.bin") != std::string::npos, "the cut card is named");
        write(dir / "made-up copy.bin", twice);
        kRom.load(argv[1], rep);
        ok(bank_count() == n, "the same card again adds nothing");
        fs::remove(dir / "made-up copy.bin");
        Bytes one = {0xF0, 0x41, 0, 0x14, 0x12, 0, 0, 0};   // one patch, as the D-50 sends its edit buffer
        one.insert(one.end(), card.begin() + 0x40, card.begin() + 0x40 + 448);
        int sum = 0;
        for (size_t i = 5; i < one.size(); ++i) sum += one[i];
        one.push_back(static_cast<uint8_t>((128 - sum % 128) % 128));
        one.push_back(0xF7);
        write(dir / "one.syx", one);
        kRom.load(argv[1], rep);
        ok(bank_count() == n + 1 && bank(n)->patches.size() == 1, "a single-patch dump is a bank of one");
        const size_t head = one.size();
        one.insert(one.end(), one.begin(), one.begin() + static_cast<std::ptrdiff_t>(head));
        one[head + 20] ^= 1;
        write(dir / "one.syx", one);
        kRom.load(argv[1], rep);
        ok(bank_count() == n + 1, "a dump that lost a patch to a wrong checksum is refused");
        one.resize(head);
        one[8 + 384 + 30] += 40;   // reverb type past 31, checksum put right
        one[head - 2] = static_cast<uint8_t>((one[head - 2] + 128 - 40) % 128);
        write(dir / "one.syx", one);
        kRom.load(argv[1], rep);
        ok(bank_count() == n + 2 && bank(n + 1)->patches[0].reverb.type == 31, "a value out of range is clamped");
        fs::remove(dir / "one.syx");
        fs::remove(dir / "cut.bin");
        fs::remove(dir / "made-up.bin");
        // Bank A's patches with bank A's own reverb types, as a card would hold them: the two reverbs side by side.
        const Bank& a = *bank(0);
        int used = 0;
        double low = 1e9, high2 = 0;
        for (const auto& spec : a.patches) {
            if (spec.reverb.type < 16 || a.reverbs.empty() || spec.reverb.balance <= 0.f) continue;
            eng->play(spec, a.reverbs.data() + (spec.reverb.type - 16) * 94);
            finite = finite && render(*eng, own) >= 0.f;
            eng->play(spec, nullptr);
            finite = finite && render(*eng, stock) >= 0.f;
            const double ratio = rms(own) / std::max(1e-9, rms(stock));
            low = std::min(low, ratio);
            high2 = std::max(high2, ratio);
            ++used;
        }
        std::printf("      %d patches on types 17-32: card reverb / upstream reverb level %.2f to %.2f\n", used, low, high2);
        ok(finite, "they stay finite");
    }
    std::printf("voice memory %zu of %zu bytes\n", sizeof(Voice), studio::kFolderVoiceBytes);
    std::printf(failures ? "FAILED: %d\n" : "all passed\n", failures);
    return failures != 0;
}
