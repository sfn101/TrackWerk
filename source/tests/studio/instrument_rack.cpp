// The instrument effects rack (specs/instrument-effects.md): saved in songs and .pti files, silent when empty, heard with
// each effect, moved by RK1-RK4, one copy a track, the same live and in a render, asleep on silence.
//   ptinstrument-rack-check [--bench]     --bench prints what four filled slots cost
#include "audio-engine.h"
#include "effects/instrument-rack.h"
#include "songcore/effects.h"
#include "songcore/host.h"
#include "songcore/project_io.h"
#include "studio/synth.h"
#include "stmlib/utils/random.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace songcore;

namespace {
constexpr int kRate = 48000, kBlock = 64;
const char* const kWav = "ptinstrument-rack-check.wav";
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += !ok;
}

using Edit = std::function<void(Project&)>;
using Sound = std::vector<float>;
double energy(const Sound& s, size_t from = 0) { double e = 0; for (size_t i = from; i < s.size(); ++i) e += double(s[i]) * s[i]; return e; }
double apart(const Sound& a, const Sound& b) {
    double d = 0;
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) d = std::max(d, double(std::fabs(a[i] - b[i])));
    return a.size() == b.size() ? d : 9;
}

void write_wav() {   // half a second of a 220 Hz saw, mono 16-bit
    std::vector<int16_t> pcm(kRate / 2);
    for (size_t i = 0; i < pcm.size(); ++i) pcm[i] = int16_t((double(i * 220 % kRate) / kRate - .5) * 20000);
    const uint32_t data = uint32_t(pcm.size() * 2);
    std::FILE* f = std::fopen(kWav, "wb");
    if (!f) return;
    const auto u32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); };
    const auto u16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); u32(36 + data); std::fwrite("WAVEfmt ", 1, 8, f);
    u32(16); u16(1); u16(1); u32(kRate); u32(kRate * 2); u16(2); u16(16);
    std::fwrite("data", 1, 4, f); u32(data); std::fwrite(pcm.data(), 2, pcm.size(), f);
    std::fclose(f);
}

struct Song {
    std::unique_ptr<AudioEngine> engine = std::make_unique<AudioEngine>();
    SongcoreHost host{engine.get(), kRate};
    // Instruments 0 and 1 play `sound`; track 1 plays phrase 0, track 2 phrase 1. 60 BPM: a row is a quarter second.
    Song(const std::string& sound, const Edit& edit) {
        stmlib::Random::Seed(0x21);
        host.new_project();
        auto& p = host.edit_project();
        p.tempo = 60;
        for (int t = 0; t < 2; ++t) {
            p.tracks[size_t(t)].chainRefs = {t};
            p.chains[size_t(t)].phraseRefs[0] = t;
        }
        host.load_sample(0, sound);
        host.load_sample(1, sound);
        edit(p);
        host.push_params();
    }
    Sound play(float seconds, bool live = false, const std::function<void(int)>& each = {}) {
        engine->setOfflineRendering(!live);
        host.sequencer().seed_rng(1);
        host.play_song(0);
        return more(seconds, live, each);
    }
    Sound more(float seconds, bool live = false, const std::function<void(int)>& each = {}) {
        Sound out;
        float buf[kBlock * 2];
        for (int b = 0; b < int(seconds * kRate / kBlock); ++b) {
            host.poll();
            if (live) engine->processLiveBlock(buf, kBlock, 2, kRate);
            else engine->renderOffline(kBlock, buf, kRate);
            out.insert(out.end(), buf, buf + kBlock * 2);
            if (each) each(b);
        }
        return out;
    }
};
void note(Project& p, int track, int row, int instrument = 0) {
    auto& s = p.phrases[size_t(track)].steps[size_t(row)];
    s.note = Note{0, 4};
    s.instrument = instrument;
}
void fx(Project& p, int row, int type, int value) {
    auto& s = p.phrases[0].steps[size_t(row)];
    if (!s.fx1Type) { s.fx1Type = type; s.fx1Value = value; }
    else { s.fx2Type = type; s.fx2Value = value; }
}

fxrack::Settings all_different() {
    fxrack::Settings r;
    r[0] = fxrack::default_slot(fxrack::DISTORTION);
    r[0].mode = 3; r[0].mix = 200; r[0].knob = {1, 2, 3, 0};
    r[1] = fxrack::default_slot(fxrack::DELAY);
    r[1].on = false; r[1].knob = {250, 100, 255, 12};
    r[3] = fxrack::default_slot(fxrack::REVERB);   // slot 3 stays empty
    return r;
}

void files() {
    const auto rack = all_different();
    Project p = make_default_project();
    const std::string plain = serialize_project(p);
    check(plain.find("\"rack\"") == std::string::npos, "an empty rack writes nothing into the song");
    check(parse_project(json::parse(plain)).instruments[0].rack == fxrack::Settings{}, "a song without racks loads empty ones");
    p.instruments[7].rack = rack;
    const Project back = parse_project(json::parse(serialize_project(p)));
    check(back.instruments[7].rack == rack && back.instruments[6].rack == fxrack::Settings{}, ".twx keeps every setting of a rack");
    InstrumentPreset preset;
    preset.instrument.rack = rack;
    check(parse_instrument_preset(json::parse(serialize_instrument_preset(preset))).instrument.rack == rack, ".pti keeps it too");

    for (const char* bad : {"5", "[5]", "[[]]", "[[99]]", "[[-1]]", "[[1,2]]", "[[1,1,9]]", "[[1,1,0,256]]", "[[1,1,0,255,-1]]", "[[1.5]]", "[[\"1\"]]",
                            "[[9,1,0,255,0,0,0,13]]", "[[1,1,0,255,0,0,0,0,0]]", "[[99999999999999]]", "[[0],[0],[0],[0],[0]]"}) {
        const auto j = json::parse(bad);
        check(!detail::valid_rack(j), std::string("refused: ") + bad);
        const auto read = detail::parse_rack(j);
        check(std::all_of(read.begin(), read.end(), [](const auto& s) { return fxrack::clamped(s) == s; }), "  and in range when a song has it");
    }
}

void sounds(const std::string& sound, const std::string& name) {
    const auto take = [&](const fxrack::Settings& rack) {
        return Song(sound, [&](Project& p) { note(p, 0, 0); p.instruments[0].rack = rack; }).play(1.f);
    };
    const Sound dry = take({});
    check(energy(dry) > 1, name + " sounds");
    fxrack::Settings off;
    off[1] = fxrack::default_slot(fxrack::REVERB);
    off[1].on = false;
    check(take(off) == dry, name + ": a slot that is off is bit for bit the dry sound");
    for (int e = 1; e < fxrack::EFFECT_COUNT; ++e) {
        fxrack::Settings r;
        r[size_t(e % fxrack::kSlots)] = fxrack::default_slot(e);
        if (e == fxrack::EQ) r[size_t(e % fxrack::kSlots)].knob[3] = 200;   // flat until it is set
        const Sound wet = take(r);
        const bool sane = std::all_of(wet.begin(), wet.end(), [](float x) { return std::isfinite(x) && std::fabs(x) < 8; });
        check(sane && apart(wet, dry) > 1e-3, name + ": " + fxrack::effect_name(e) + " is heard");
    }
}

void commands(const std::string& sound) {
    fxrack::Settings rack;
    for (int k = 0; k < fxrack::kSlots; ++k) rack[size_t(k)] = fxrack::default_slot(k == 1 ? fxrack::REVERB : fxrack::FILTER);
    const Sound still = Song(sound, [&](Project& p) { note(p, 0, 0); p.instruments[0].rack = rack; }).play(1.f);
    for (int k = 0; k < fxrack::kSlots; ++k) {
        Song song(sound, [&](Project& p) {
            note(p, 0, 0);
            note(p, 1, 0);
            p.instruments[0].rack = rack;
            fx(p, 1, FX_RK1 + k, 0x30);
        });
        AudioEngine::RackMovesState one, two;
        song.play(1.f, false, [&](int) { one = song.engine->rackMovesState(0); two = song.engine->rackMovesState(1); });
        check(one.moved == 1u << k && one.moves[size_t(k)] == 0x30 && !two.moved, "RK" + std::to_string(k + 1) + " holds its own slot, on its own track");
        song.host.stop();
        song.more(.1f);
        check(!song.engine->rackMovesState(0).moved, "  and Stop lets it go");
        const Sound moved = Song(sound, [&](Project& p) { note(p, 0, 0); p.instruments[0].rack = rack; fx(p, 1, FX_RK1 + k, 0x30); }).play(1.f);
        const size_t row = size_t(kRate / 4) * 2;
        check(std::equal(moved.begin(), moved.begin() + std::ptrdiff_t(row) - 256, still.begin()) && apart(moved, still) > 1e-4, "  heard from its row on");
    }
    {   // the command does what the same knob does
        auto set = rack;
        fxrack::set_main(set[0], 0x30);
        const Sound knob = Song(sound, [&](Project& p) { note(p, 0, 0); p.instruments[0].rack = set; }).play(1.f);
        const Sound rk = Song(sound, [&](Project& p) { note(p, 0, 0); p.instruments[0].rack = rack; fx(p, 0, FX_RK1, 0x30); }).play(1.f);
        const size_t late = knob.size() / 2;
        const double d = apart(Sound(knob.begin() + std::ptrdiff_t(late), knob.end()), Sound(rk.begin() + std::ptrdiff_t(late), rk.end()));
        check(d < 1e-3, "RK1 30 sounds like the knob at 30 (" + std::to_string(d) + ")");
    }
    {   // another instrument on the track clears it; a glide passes through the values between
        Song song(sound, [&](Project& p) {
            note(p, 0, 0);
            p.instruments[0].rack = p.instruments[1].rack = rack;
            fx(p, 0, FX_RK1, 0x00);
            fx(p, 1, FX_SLE, 0x0C);
            fx(p, 1, FX_RK1, 0xF0);
            note(p, 0, 3, 1);
        });
        std::vector<int> seen;
        song.play(1.f, false, [&](int) {
            const auto r = song.engine->rackMovesState(0);
            const int v = r.moved & 1u ? r.moves[0] : -1;
            if (seen.empty() || seen.back() != v) seen.push_back(v);
        });
        check(seen.size() > 20 && std::find(seen.begin(), seen.end(), 0xF0) != seen.end(), "SLE glides RK1");
        check(seen.back() == -1, "another instrument on the track clears RK1");
    }
    {   // from a table
        Song song(sound, [&](Project& p) {
            note(p, 0, 0);
            p.instruments[0].rack = rack;
            p.instruments[0].tableId = 0;
            p.instruments[0].tableTicRate = 1;
            for (int r = 0; r < 16; ++r) { p.tables[0].rows[size_t(r)].fx1Type = FX_RK1 + 2; p.tables[0].rows[size_t(r)].fx1Value = r * 16; }
        });
        int most = 0;
        song.play(1.f, false, [&](int) { const auto r = song.engine->rackMovesState(0); if (r.moved == 4u) most = std::max(most, int(r.moves[2])); });
        check(most == 0xF0, "a table steps RK3");
    }
}

void tracks(const std::string& sound) {
    // Drive makes a shared rack audible: two sounds through one distortion are not the sum of two distortions.
    fxrack::Settings rack;
    rack[0] = fxrack::default_slot(fxrack::DISTORTION);
    rack[0].knob[0] = 220;
    rack[1] = fxrack::default_slot(fxrack::DELAY);
    const auto take = [&](bool one, bool two) {
        return Song(sound, [&](Project& p) {
            p.instruments[0].rack = rack;
            p.masterVolume = 0x20;   // far below the limiter
            if (one) note(p, 0, 0);
            if (two) note(p, 1, 1);
        }).play(1.5f);
    };
    const Sound a = take(true, false), b = take(false, true), both = take(true, true);
    Sound sum(a.size());
    for (size_t i = 0; i < a.size(); ++i) sum[i] = a[i] + b[i];
    const double d = apart(both, sum);
    check(energy(a) > 0 && energy(b) > 0 && d < 1e-4, "two tracks on one instrument have a rack each (" + std::to_string(d) + ")");
}

void live(const std::string& sound) {
    for (const bool filled : {false, true}) {
        const Edit edit = [&](Project& p) {
            note(p, 0, 0);
            if (filled) { p.instruments[0].rack = all_different(); fx(p, 1, FX_RK1, 0xE0); }
        };
        Song heard(sound, edit);
        heard.more(1.f, true);   // the faders glide to the song's levels live; a render starts on them
        const double d = apart(heard.play(1.f, true), Song(sound, edit).play(1.f));
        check(d < 1e-6, std::string(filled ? "a filled rack" : "an empty rack") + " is the same live and in a render (" + std::to_string(d) + ")");
    }
}

void sleeps() {
    fxrack::Rack rack;
    rack.set_tempo(120);
    fxrack::Settings r;
    r[0] = fxrack::default_slot(fxrack::DELAY);
    r[1] = fxrack::default_slot(fxrack::REVERB);
    rack.set(r);
    float buf[kBlock * 2];
    for (int b = 0; b < 100; ++b) {
        for (int i = 0; i < kBlock * 2; ++i) buf[i] = float(std::sin(i / 2 * .1)) * .5f;
        rack.process(buf, kBlock, kRate);
    }
    check(!rack.asleep(0) && !rack.asleep(1), "slots run while there is sound");
    for (int b = 0; b < 60 * kRate / kBlock && !(rack.asleep(0) && rack.asleep(1)); ++b) { std::fill(buf, buf + kBlock * 2, 0.f); rack.process(buf, kBlock, kRate); }
    const long before = rack.runs(0) + rack.runs(1);
    for (int b = 0; b < 100; ++b) { std::fill(buf, buf + kBlock * 2, 0.f); rack.process(buf, kBlock, kRate); }
    check(rack.asleep(0) && rack.asleep(1) && rack.runs(0) + rack.runs(1) == before, "silent slots stop processing");
}

void bench(const std::string& sound) {
    const auto cost = [&](const fxrack::Settings& rack) {
        Song song(sound, [&](Project& p) { for (int r = 0; r < 16; ++r) note(p, 0, r); p.instruments[0].rack = rack; });
        const auto from = std::chrono::steady_clock::now();
        song.play(20.f);
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count() / 20 * 100;
    };
    const double none = cost({});
    const auto four = [](int a, int b, int c, int d) {
        fxrack::Settings r;
        r[0] = fxrack::default_slot(a); r[1] = fxrack::default_slot(b); r[2] = fxrack::default_slot(c); r[3] = fxrack::default_slot(d);
        return r;
    };
    std::printf("one track, %% of a core: empty %.2f, distortion+EQ+delay+reverb %.2f, compressor+chorus+phaser+filter %.2f\n", none,
                cost(four(fxrack::DISTORTION, fxrack::EQ, fxrack::DELAY, fxrack::REVERB)), cost(four(fxrack::COMPRESSOR, fxrack::CHORUS, fxrack::PHASER, fxrack::FILTER)));
}
}  // namespace

int main(int argc, char** argv) {
    const std::string synth = studio::uri(studio::preset_code(0, 0));
    if (argc > 1 && !std::strcmp(argv[1], "--bench")) { bench(synth); return 0; }
    write_wav();
    files();
    sounds(synth, "a synth");
    sounds(kWav, "a sample");
    commands(synth);
    commands(kWav);
    tracks(kWav);
    live(synth);
    live(kWav);
    sleeps();
    std::remove(kWav);
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures != 0;
}
