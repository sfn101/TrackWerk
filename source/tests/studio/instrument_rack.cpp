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
    for (int e = 1; e < fxrack::kInstrumentEffects; ++e) {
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

// A track's own effects and COMP (specs/track-inserts.md).
fxrack::SlotSettings comp(int source, int thresh, int ratio) {
    fxrack::SlotSettings s = fxrack::default_slot(fxrack::COMP);
    s.knob = {thresh, ratio, 0, 0, 0, source};
    return s;
}

void track_files() {
    Project p = make_default_project();
    fxrack::Settings rack;
    rack[1] = fxrack::duck_slot(fxrack::PUMP, 3, 120.f);
    rack[1].pick = 4;
    p.tracks[4].rack = rack;
    const Project back = parse_project(json::parse(serialize_project(p)));
    check(back.tracks[4].rack == rack && back.tracks[3].rack == fxrack::Settings{}, ".twx keeps a track's rack, COMP's six knobs and its picked one");
    for (const char* bad : {"5", "[[12]]", "[[11,1,0,255,0,0,0,0,0,9]]", "[[11,1,0,255,0,0,0,0,-1]]", "[[11,1,0,255,0,0,0,0,0,0,7]]",
                            "[[11,1,0,255,0,0,0,0,0,0,0,0]]", "[[99999999999999]]", "[[1],[1],[1]]", "[[11,1,0,1e9]]"}) {
        const auto j = json::parse(bad);
        check(!detail::valid_rack(j, true), std::string("refused on a track: ") + bad);
        const auto read = detail::parse_rack(j, true);
        check(std::all_of(read.begin(), read.end(), [](const auto& s) { return fxrack::clamped(s) == s; }) && read[2].effect == fxrack::NONE, "  and in range when a song has it");
    }
    check(!detail::valid_rack(json::parse("[[11]]")), "an instrument's rack refuses COMP");
    fxrack::SlotSettings source = fxrack::default_slot(fxrack::COMP);
    source.pick = fxrack::COMP_SOURCE + 1;
    check(fxrack::clamped(source).pick == 0, "no command moves COMP's SOURCE");
}

// A steady level comes down by exactly what THRESH and RATIO say, on its own level or on another track's.
void comp_level() {
    for (const int source : {0, 3}) {
        fxrack::Settings s;
        s[0] = comp(source, 85, 40);
        fxrack::Rack rack;
        rack.set(s);
        std::vector<float> buf(kBlock * 2), key(kBlock * 2, .5f);
        const float* side[fxrack::kTracks] = {};
        side[2] = key.data();
        for (int b = 0; b < 200; ++b) { std::fill(buf.begin(), buf.end(), source ? .1f : .5f); rack.process(buf.data(), kBlock, kRate, side); }
        const double want = (20 * std::log10(.5) + 20) * (1 - 1 / (1 + 19 * 40 / 254.)), got = -20 * std::log10(buf.back() / (source ? .1 : .5));
        check(std::fabs(got - want) < .05 && std::fabs(rack.reduction(0) - want) < .05,
              std::string(source ? "another track's" : "its own") + " level turns COMP down " + std::to_string(got) + " dB, asked " + std::to_string(want));
    }
}

void track_racks(const std::string& sound) {
    // The pad plays on track `pad`, the kick on the other; the kick's fader is down, so only the pad is heard.
    const auto take = [&](int pad, const fxrack::Settings& rack, const Edit& more = {}, int stem = 0, bool live = false) {
        const int kick = 1 - pad;
        Song song(sound, [&](Project& p) {
            note(p, pad, 0); note(p, pad, 2); note(p, kick, 1); note(p, kick, 3);
            p.tracks[size_t(kick)].volume = 0;
            p.tracks[size_t(pad)].rack = rack;
            if (more) more(p);
        });
        song.engine->setStemsMode(stem);
        if (live) song.more(1.f, true);
        return song.play(1.2f, live);
    };
    fxrack::Settings off, duck;
    off[0] = fxrack::default_slot(fxrack::REVERB); off[0].on = false;
    off[1] = comp(2, 212, 255); off[1].on = false;
    duck[1] = comp(2, 212, 255);
    const Sound plain = take(0, {});
    check(energy(plain) > 1 && take(0, off) == plain, "a track's slots that are off are bit for bit the empty rack");

    const Sound ducked = take(0, duck);
    const auto span = [](const Sound& s, double from, double to) { return energy(Sound(s.begin() + long(from * kRate) * 2, s.begin() + long(to * kRate) * 2)); };
    check(span(ducked, .05, .2) > .9 * span(plain, .05, .2), "the pad is whole until the kick");
    check(span(ducked, .3, .45) < .05 * span(plain, .3, .45), "the kick's sound ducks it, its fader down");
    check(take(0, duck, [](Project& p) { p.tracks[1].mute = true; }) == ducked, "a muted source ducks the same");
    check(take(0, duck, {}, 1) == ducked, "the track's stem is ducked too");

    duck[1].knob[fxrack::COMP_SOURCE] = 1;
    check(take(1, duck) == ducked, "the order of source and ducked track changes nothing");
    const auto both = [&](int first) {   // each ducks under the other, one of them also distorted
        return take(first, {}, [&](Project& p) {
            for (int t = 0; t < 2; ++t) {
                p.tracks[size_t(t)].volume = 0x40;
                p.tracks[size_t(t)].rack[1] = comp(2 - t, 128, 94);
            }
            p.tracks[size_t(first)].rack[0] = fxrack::default_slot(fxrack::DISTORTION);
        });
    };
    check(both(0) == both(1), "two tracks ducking each other, either way round");

    fxrack::Settings dist;
    dist[0] = fxrack::default_slot(fxrack::DISTORTION);
    fxrack::Settings wide = dist, half = dist, crushed = dist;
    wide[0].knob[0] = 0xF0; half[0].mix = 0x20;
    const auto with = [&](int type, int value) { return take(0, dist, [&](Project& p) { fx(p, 0, type, value); }); };
    check(apart(take(0, wide), take(0, dist)) > .01 && apart(with(FX_TK1, 0xF0), take(0, wide)) < 1e-5, "TK1 plays slot 1's main knob");
    check(apart(take(0, half), take(0, dist)) > .01 && apart(with(FX_TK1 + 2, 0x20), take(0, half)) < 1e-5, "TK3 plays slot 1's MIX");
    crushed[0].pick = 2;
    fxrack::Settings tone = crushed;
    tone[0].knob[1] = 0x10;
    check(apart(take(0, crushed, [&](Project& p) { fx(p, 0, FX_TK1, 0x10); }), take(0, tone)) < 1e-5, "TK1 plays the knob picked instead");
    check(take(0, dist, [&](Project& p) { fx(p, 0, FX_TK1 + 1, 0x10); }) == take(0, dist), "TK2 leaves slot 1 alone");
    check(take(0, dist, [&](Project& p) {
              p.tables[0].rows[0].fx1Type = FX_TK1; p.tables[0].rows[0].fx1Value = 0xF0;
          }) != take(0, dist), "a table plays TK1");
    check(apart(take(0, duck, {}, 0, true), take(0, duck)) < 1e-6, "a track's rack is the same live and in a render");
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
    track_files();
    comp_level();
    track_racks(kWav);
    std::remove(kWav);
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures != 0;
}
