// The commands that act on the sounding note (specs/new-phrase-commands.md): VSL, EAT EDC ESU ERL, MRT, MKL,
// SEN, SLP and M1A-M8A, each rendered through the engine and its level measured tic by tic.
// And TPO, on the synced delay and the MIDI clock.
#include "audio-engine.h"
#include "songcore/host.h"
#include "songcore/midi_out.h"
#include "ui/fx_helper.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace songcore;
namespace {
constexpr int kRate = 48000, kTic = 500;   // 120 BPM: a row is 12 tics of 500 frames
int bad = 0;
void check(bool ok, const std::string& what) { if (!ok) { std::printf("FAIL %s\n", what.c_str()); ++bad; } }

using Build = std::function<void(Project&)>;
using Levels = std::vector<float>;

// Two seconds of a 480 Hz sine (five cycles a tic), or the test soundfont, on instrument 0: the level of each tic.
Levels play(const Build& build, int rows, int block = 250, bool soundfont = false) {
    auto engine = std::make_unique<AudioEngine>();
    SongcoreHost host{engine.get(), kRate};
    host.new_project();
    if (soundfont) check(host.load_soundfont(0, std::string(PT_TREE) + "/tests/studio/fixtures/tone.sf2"), "soundfont");
    Project& p = host.edit_project();
    p.tempo = 120;
    p.tracks[0].chainRefs = {0};
    p.chains[0].phraseRefs[0] = 0;
    p.phrases[0].steps[0].note = Note::C4();
    p.phrases[0].steps[0].instrument = 0;
    if (!soundfont) {
        std::vector<float> wave(kRate * 2);
        for (size_t i = 0; i < wave.size(); ++i) wave[i] = 0.25f * std::sin(6.283185307f * 480.f * float(i) / kRate);
        p.instruments[0].sampleFilePath = "sine.wav";
        engine->loadSample(0, wave.data(), int(wave.size()));
    }
    build(p);
    host.push_params();
    host.play_song(0);
    std::vector<float> buf(size_t(block) * 2), all;
    while (int(all.size()) < rows * 12 * kTic) {
        host.poll();
        engine->renderOffline(block, buf.data(), kRate);
        for (int i = 0; i < block; ++i) all.push_back(buf[size_t(i) * 2]);
    }
    Levels out;
    for (int t = 0; t < rows * 12; ++t) {
        double sum = 0;
        for (int i = 0; i < kTic; ++i) { const float x = all[size_t(t * kTic + i)]; sum += double(x) * x; }
        check(std::isfinite(sum), "a finite level");
        out.push_back(float(std::sqrt(sum / kTic)));
    }
    return out;
}
void put(Project& p, int row, int fx, int value, int slot = 1) { step_set_fx(p.phrases[0].steps[size_t(row)], slot, fx, value); }
// The same command from row 0 of a table the note plays, one row a phrase row.
void table(Project& p, int row, int fx, int value) {
    p.instruments[0].tableId = 0;
    p.instruments[0].tableTicRate = 12;
    p.tables[0].rows[size_t(row)].fx1Type = fx;
    p.tables[0].rows[size_t(row)].fx1Value = value;
}
ModSlot envelope(ModType type, int attack, int decay, int sustain, int release) {
    ModSlot m;
    m.type = type; m.dest = ModDest::VOLUME; m.amount = 0xFF;
    m.attack = attack; m.decay = decay; m.sustain = sustain; m.release = release;
    return m;
}
Levels plain;   // the note without a command: the engine's own first milliseconds aren't level
void at(const Levels& l, int tic, float want, const std::string& what, float slack = 0.06f) {
    const float got = l[size_t(tic)] / plain[size_t(tic)];
    if (std::fabs(got - want) > slack) { std::printf("FAIL %s: tic %d is %.3f, not %.3f\n", what.c_str(), tic, got, want); ++bad; }
}

void slide() {
    const float step = 8 / 255.f;
    auto l = play([](Project& p) { put(p, 0, songcore::FX_VSL, 0x78); put(p, 1, songcore::FX_VSL, 0x80); }, 3);
    at(l, 0, 1, "VSL starts at the note"); at(l, 6, 1 - 6 * step, "VSL down"); at(l, 30, 1 - 11 * step, "VSL 80 stops it");
    l = play([](Project& p) { put(p, 0, songcore::FX_VSL, 0x78); }, 5);
    at(l, 16, 1 - 16 * step, "VSL runs on"); at(l, 40, 0, "VSL stops at nothing");
    l = play([](Project& p) { put(p, 0, songcore::FX_VOLUME, 0); put(p, 0, songcore::FX_VSL, 0x84, 2); put(p, 2, songcore::FX_VOLUME, 0x40); }, 4);
    at(l, 12, 12 * 4 / 255.f, "VSL up"); at(l, 40, 0x40 / 255.f, "a VOL ends VSL");
    l = play([](Project& p) { put(p, 0, songcore::FX_VSL, 0x78); p.phrases[0].steps[2].note = Note::C4(); }, 4);
    at(l, 40, 1, "a note ends VSL");
    l = play([](Project& p) { table(p, 0, songcore::FX_VSL, 0x78); table(p, 1, songcore::FX_VSL, 0x80); }, 3);
    at(l, 6, 1 - 6.5f * step, "table VSL"); at(l, 30, 1 - 12 * step, "table VSL 80");
    l = play([](Project& p) { table(p, 0, songcore::FX_VSL, 0x70); table(p, 2, songcore::FX_VOLUME, 0xFF); }, 4);
    at(l, 22, 0, "table VSL to nothing"); at(l, 40, 1, "a table VOL ends VSL");
}

void envelopes() {
    for (const bool inTable : {false, true}) {
        const std::string where = inTable ? "table " : "";
        const auto set = [&](Project& p, int fx, int v) { inTable ? table(p, 0, fx, v) : put(p, 0, fx, v); };
        auto l = play([&](Project& p) { set(p, songcore::FX_EAT, 24); }, 3);
        at(l, 0, 0.02f, where + "EAT from nothing"); at(l, 12, 0.52f, where + "EAT half way");
        l = play([&](Project& p) { p.instruments[0].modSlots[1] = envelope(ModType::ADSR, 0, 0, 0xFF, 0); set(p, songcore::FX_EAT, 24); }, 3);
        at(l, 12, 0.52f, where + "EAT on the instrument's own"); at(l, 30, 1, where + "EAT there");
        l = play([&](Project& p) { p.instruments[0].modSlots[0] = envelope(ModType::ADSR, 0, 24, 0, 0); set(p, songcore::FX_EDC, 0); }, 2);
        at(l, 6, 0, where + "EDC");
        l = play([&](Project& p) { p.instruments[0].modSlots[0] = envelope(ModType::ADSR, 0, 0, 0xFF, 0); set(p, songcore::FX_ESU, 0x40); }, 2);
        at(l, 12, 0x40 / 255.f, where + "ESU");
        l = play([&](Project& p) { p.instruments[0].modSlots[0] = envelope(ModType::ADSR, 0, 0, 0xFF, 0); set(p, songcore::FX_ERL, 24);
                                   p.phrases[0].steps[1].note = Note::OFF(); }, 4);
        at(l, 10, 1, where + "ERL held"); at(l, 24, 0.48f, where + "ERL half way"); at(l, 40, 0, where + "ERL over");
    }
    auto l = play([](Project& p) { put(p, 0, songcore::FX_ERL, 24); p.phrases[0].steps[1].note = Note::OFF(); put(p, 1, songcore::FX_LAT, 6); }, 4);
    at(l, 16, 0x80 / 255.f, "LAT holds the OFF back"); at(l, 30, 0x80 / 510.f, "and then it releases");
    // The temporary ADSR sounds as the same one on the MODS screen, from the first tic.
    l = play([](Project& p) { put(p, 0, songcore::FX_EDC, 24); }, 3);
    const auto own = play([](Project& p) { p.instruments[0].modSlots[0] = envelope(ModType::ADSR, 0, 24, 0x80, 0); }, 3);
    for (int i = 0; i < 36; ++i) at(l, i, own[size_t(i)] / plain[size_t(i)], "EDC as the MODS screen's", 0.02f);
    l = play([](Project& p) { put(p, 1, songcore::FX_EDC, 24); }, 5);
    at(l, 10, 1, "before a late EDC"); at(l, 12, 1, "no jump at a late EDC"); at(l, 50, 0x80 / 255.f, "a late EDC decays");
    l = play([](Project& p) { p.instruments[0].modSlots[0] = envelope(ModType::ADSR, 0, 0, 0xFF, 0); put(p, 0, songcore::FX_ESU, 0x40);
                              p.phrases[0].steps[2].note = Note::C4(); }, 4);
    at(l, 40, 1, "ESU is one note's");
    l = play([](Project& p) { for (auto& m : p.instruments[0].modSlots) { m.type = ModType::LFO; m.dest = ModDest::PAN; m.amount = 0; } put(p, 0, songcore::FX_EAT, 24); }, 2);
    at(l, 6, 1, "EAT with no MOD free");
    l = play([](Project& p) { put(p, 0, songcore::FX_EAT, 24); put(p, 0, songcore::FX_REPEAT, 0x06, 2); }, 2);   // every retrigger takes it too
    at(l, 6, 0.02f, "EAT on a retrigger", 0.1f);
}

void mods() {
    const auto down = [](Project& p) { p.instruments[0].modSlots[0] = envelope(ModType::ADSR, 0, 12, 0, 0); };
    auto l = play([&](Project& p) { down(p); put(p, 2, songcore::FX_MRT, 0x01); }, 5);
    at(l, 20, 0, "before MRT"); at(l, 30, 0.45f, "MRT", 0.1f); at(l, 40, 0, "MRT runs down");
    l = play([&](Project& p) { down(p); put(p, 2, songcore::FX_MRT, 0xFE); }, 5);
    at(l, 30, 0, "MRT leaves the MODs outside its mask");
    const auto held = [](Project& p) { p.instruments[0].modSlots[0] = envelope(ModType::ADSR, 0, 0, 0xFF, 0); };
    l = play([&](Project& p) { held(p); put(p, 1, songcore::FX_MKL, 0x01); put(p, 3, songcore::FX_MRT, 0x01); put(p, 4, songcore::FX_MKL, 0xF1); p.phrases[0].steps[5].note = Note::C4(); }, 7);
    at(l, 10, 1, "before MKL"); at(l, 20, 0, "MKL"); at(l, 44, 1, "MRT lets go"); at(l, 56, 0, "MKL again"); at(l, 70, 1, "a note lets go");
    l = play([&](Project& p) { held(p); table(p, 1, songcore::FX_MKL, 0x01); table(p, 3, songcore::FX_MRT, 0x01); }, 5);
    at(l, 20, 0, "table MKL"); at(l, 44, 1, "table MRT");
    const auto silent = [](Project& p) { p.instruments[0].modSlots[1] = envelope(ModType::ADSR, 0, 0, 0, 0); };
    for (const bool inTable : {false, true}) {
        l = play([&](Project& p) { silent(p); inTable ? table(p, 0, 0xB9, 0x00) : put(p, 0, 0xB9, 0x00); }, 2);
        at(l, 12, 128 / 255.f, "M2A");
        l = play([&](Project& p) { silent(p); inTable ? table(p, 0, 0xB9, 0xFF) : put(p, 0, 0xB9, 0xFF); }, 2);
        at(l, 12, 0, "M2A is clamped");
    }
    for (const int code : {songcore::FX_M1A, 0xBC, songcore::FX_M8A}) {
        l = play([&](Project& p) { silent(p); put(p, 0, code, 0x00); }, 2);
        at(l, 12, 0, "another MOD's amount");
    }
}

void sample_window() {
    for (const bool inTable : {false, true}) {
        const std::string where = inTable ? "table " : "";
        const auto set = [&](Project& p, int fx, int v) { inTable ? table(p, 0, fx, v) : put(p, 0, fx, v); };
        auto l = play([&](Project& p) { set(p, songcore::FX_SEN, 0x20); }, 4);   // 12047 frames: 24.1 tics
        at(l, 22, 1, where + "SEN plays to the end"); at(l, 26, 0, where + "SEN ends there");
        for (const int mode : {2, 3}) {
            l = play([&](Project& p) { p.instruments[0].sampleEnd = 0x20; set(p, songcore::FX_SLP, mode); }, 6);
            at(l, 60, 1, where + "SLP loops", 0.15f);
        }
        l = play([&](Project& p) { p.instruments[0].sampleEnd = 0x20; p.instruments[0].loopMode = "fwd"; set(p, songcore::FX_SLP, 1); }, 6);
        at(l, 60, 0, where + "SLP one-shot");
        l = play([&](Project& p) { p.instruments[0].sampleEnd = 0x20; p.instruments[0].loopMode = "fwd"; set(p, songcore::FX_SLP, 0); }, 6);
        at(l, 60, 1, where + "SLP 00", 0.15f);
    }
    auto l = play([](Project& p) { p.instruments[0].reverse = true; put(p, 0, songcore::FX_SEN, 0x20); }, 4);
    at(l, 12, 1, "SEN backwards"); at(l, 26, 0, "SEN backwards is as short");
}

// Any value on any source, whatever the block size.
void everywhere() {
    const auto small = play([](Project&) {}, 4, 100);
    for (int code = songcore::FX_VSL; code <= songcore::FX_M8A; ++code) {
        if (code != songcore::FX_VSL && !is_note_cmd(code)) continue;
        for (const int value : {0, 1, 0x7F, 0x80, 0xFF, -5, 99999}) {
            const auto build = [&](Project& p) { put(p, 0, code, value); put(p, 1, code, value); table(p, 2, code, value); };
            const auto a = play(build, 4, 250), b = play(build, 4, 100);
            for (size_t i = 2; i < a.size(); ++i)   // the engine ramps a volume MOD over one block, so the first tics differ
                if (std::fabs(a[i] / plain[i] - b[i] / small[i]) > 0.06f) { std::printf("FAIL %s %02X in other blocks: tic %d is %.3f, not %.3f\n", effect_name(code), value, int(i), b[i] / small[i], a[i] / plain[i]); ++bad; }
            play(build, 4, 250, true);
            play([&](Project& p) { build(p); p.instruments[0].reverse = true; p.instruments[0].loopMode = "png"; }, 4);
        }
    }
    const auto tone = play([](Project&) {}, 1, 250, true);
    const auto eat = play([](Project& p) { put(p, 0, songcore::FX_EAT, 24); }, 1, 250, true);
    check(tone[0] > 0.01f && eat[0] > 0 && eat[0] < tone[0] * 0.1f, "EAT on a soundfont");
}

// TPO (specs/tempo-command.md) reaches the synced delay and the MIDI clock.
struct Clock : IMidiOut {
    int ticks = 0;
    int device_count() override { return 1; }
    std::string device_name(int) override { return "TEST"; }
    bool open(int) override { return true; }
    void close() override {}
    bool is_open() const override { return true; }
    void send(const uint8_t* data, int len) override { if (len > 0 && data[0] == 0xF8) ++ticks; }
};
void tempo() {
    const auto echo = [](int bpm) {   // a six-tic note, its echo a beat later
        return play([=](Project& p) {
            p.delaySync = true; p.delayTime = 2; p.instruments[0].delaySend = 0xFF; p.delayFeedback = 0;
            put(p, 0, songcore::FX_SEN, 0x08);
            if (bpm) put(p, 0, songcore::FX_TPO, bpm, 2);
        }, 5);
    };
    const auto song = echo(0), fast = echo(240);
    check(song[26] < 0.001f && song[50] > 0.01f, "the echo is a beat at the song's tempo");
    check(fast[20] < 0.001f && fast[26] > 0.01f && fast[50] < 0.001f, "the echo is a beat at TPO's tempo");

    auto engine = std::make_unique<AudioEngine>();
    SongcoreHost host{engine.get(), kRate};
    Clock clock;
    host.set_midi_out(&clock);
    host.set_midi_sync_out(true);
    host.new_project();
    Project& p = host.edit_project();
    p.tempo = 120; p.tracks[0].chainRefs = {0}; p.chains[0].phraseRefs[0] = 0;
    put(p, 8, songcore::FX_TPO, 240);
    host.push_params();
    host.play_song(0);
    clock.ticks = 0;
    std::vector<float> buf(200);
    int half = 0;
    for (int frame = 0; frame < 72000; frame += 100) {
        if (frame == 48000) half = clock.ticks;
        host.poll();
        engine->renderOffline(100, buf.data(), kRate);
    }
    // Six ticks a row: eight rows at 120, eight at 240.
    if (std::abs(half - 48) > 1 || std::abs(clock.ticks - 96) > 1) { std::printf("FAIL MIDI clock: %d ticks at row 8, %d at row 16\n", half, clock.ticks); ++bad; }
    host.set_midi_out(nullptr);
}

// What the helper says about the cell's own value.
void words() {
    const auto is = [](int code, int value, const std::string& want) {
        const auto got = pt::ui::fx_value_words(code, value);
        check(got == want, "the helper says " + got + ", not " + want);
    };
    is(songcore::FX_VSL, 0x7C, "VSL 7C: -4 PER TICK");   is(songcore::FX_VSL, 0x80, "VSL 80: STOP");
    is(songcore::FX_EAT, 0x18, "EAT 18: 24 TICKS");      is(songcore::FX_ESU, 0xFF, "ESU FF: LEVEL 100%");
    is(songcore::FX_MRT, 0x05, "MRT 05: RESTART MOD 1 3"); is(songcore::FX_MKL, 0x10, "MKL 10: MOD 5-8: NOT YET");
    is(songcore::FX_SLP, 0x03, "SLP 03: PING-PONG");     is(songcore::FX_M1A, 0x90, "M1A 90: MOD 1 AMT +16");
    is(songcore::FX_EUC, 0x37, "EUC 37: 3 HITS IN 8 ROWS"); is(songcore::FX_SNG, 0x7E, "SNG 7E: BACK 1");
    is(songcore::FX_TPO, 0x5A, "TPO 5A: 90 BPM");        is(songcore::FX_TPO, 0x00, "TPO 00: SONG TEMPO");
    is(songcore::FX_VOLUME, 0x40, "");
    // The overlay's header is one line.
    for (int code = songcore::FX_VSL; code <= songcore::FX_M8A; ++code)
        for (int v = 0; v < 256; ++v) check(pt::ui::fx_value_words(code, v).size() <= 32, "the helper's words fit");
}
}  // namespace

int main() {
    plain = play([](Project&) {}, 7);
    for (float level : plain) check(level > 0.01f, "a plain note sounds");
    if (bad) return 1;
    slide();
    envelopes();
    mods();
    sample_window();
    everywhere();
    words();
    tempo();
    if (!bad) std::printf("note commands ok\n");
    return bad ? 1 : 0;
}
