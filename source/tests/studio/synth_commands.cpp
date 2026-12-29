// The synth commands MCA-MCC, SLE and P01-P16 (specs/synth-control-commands.md): a command against the same setting in
// the Studio, the glide, the slow controls, what clears them, the song file, and their words in the command list.
#include "audio-engine.h"
#include "songcore/effects.h"
#include "songcore/host.h"
#include "songcore/project_io.h"
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "studio/synth_controls.h"
#include "stmlib/utils/random.h"
#include "ui/app_state.h"
#include "ui/fx_helper.h"
#include "ui/synth_commands.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace studio;
using namespace songcore;

namespace {
constexpr int kRate = 48000, kBlock = 64;
constexpr int kTic = 1000, kStep = 12 * kTic;   // frames, at 60 BPM
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += !ok;
}

struct Take {
    std::vector<float> sound;
    std::vector<int> at;      // the control's command value after each block, -1 = not held
    bool operator==(const Take& o) const { return sound == o.sound; }
    float loudest() const { float m = 0; for (float x : sound) m = std::max(m, std::fabs(x)); return m; }
};
using Edit = std::function<void(Project&)>;

int model_named(const std::string& name) {
    for (int m = 0; m < model_count(); ++m) if (name == model_name(m)) return m;
    for (int i = 0; i < folder_built_count(); ++i) if (name == model_name(folder_built_model(i))) return folder_built_model(i);
    check(false, "no synth is called " + name);
    return 0;
}
void note(Project& p, int row, int instrument = 0) {
    auto& s = p.phrases[0].steps[size_t(row)];
    s.note = Note{0, 4};
    s.instrument = instrument;
}
void fx(Project& p, int row, int type, int value) {
    auto& s = p.phrases[0].steps[size_t(row)];
    if (!s.fx1Type) { s.fx1Type = type; s.fx1Value = value; }
    else { s.fx2Type = type; s.fx2Value = value; }
}
// Track 1 plays phrase 0 with instrument 0 (and 1), each on `code`. `control`: 0-2 macros, 3-18 knobs.
Take render(const std::string& sound, const Edit& edit, int control = 0, float seconds = 1.f, const std::string& sound2 = "") {
    stmlib::Random::Seed(0x21);
    const auto engine = std::make_unique<AudioEngine>();
    SongcoreHost host{engine.get(), kRate};
    host.new_project();
    auto& p = host.edit_project();
    p.tempo = 60;
    p.tracks[0].chainRefs = {0};
    p.chains[0].phraseRefs[0] = 0;
    host.load_sample(0, sound);
    if (!sound2.empty()) host.load_sample(1, sound2);
    edit(p);
    host.push_params();
    engine->setOfflineRendering(true);
    host.sequencer().seed_rng(1);
    host.play_song(0);
    Take out;
    float buf[kBlock * 2];
    for (int b = 0; b < int(seconds * kRate / kBlock); ++b) {
        host.poll();
        engine->renderOffline(kBlock, buf, kRate);
        out.sound.insert(out.sound.end(), buf, buf + kBlock * 2);
        const auto v = engine->studioVoiceState(0);
        out.at.push_back(v.active && (v.moved >> control & 1u) ? int(v.moves[size_t(control)]) : -1);
    }
    return out;
}
int changes(const Take& t) {
    int n = 0, last = -1;
    for (int v : t.at) if (v >= 0) { n += last >= 0 && v != last; last = v; }
    return n;
}

void same_as_studio() {
    for (int m : {0, 30}) {   // a Plaits engine and a Braids one
        for (int byte : {0x00, 0xC0}) {
            const Take command = render(custom_uri(m, 128, 128, 128), [&](Project& p) { note(p, 0); fx(p, 0, FX_MCA, byte); });
            const Take studio  = render(custom_uri(m, byte, 128, 128), [&](Project& p) { note(p, 0); });
            const Take plain   = render(custom_uri(m, 128, 128, 128), [&](Project& p) { note(p, 0); });
            check(command == studio && command.loudest() > .001f && !(command == plain),
                  std::string(model_name(m)) + ": MCA " + hex2(byte) + " is macro A set in the Studio, bit for bit");
        }
        int values[kMaxChoices], wrong = 0, heard = 0;
        const int knobs = std::min(synth_control_count(m), 16);
        const Take plain = render(uri(preset_code(m, 0)), [&](Project& p) { note(p, 0); }, 0, .3f);
        for (int k = 0; k < knobs; ++k) {
            const int n = synth_control_choices(m, k, values), byte = n > 0 ? n - 1 : 0xD0;
            const Take command = render(uri(preset_code(m, 0)), [&](Project& p) { note(p, 0); fx(p, 0, FX_P01 + k, byte); }, 0, .3f);
            const Take studio  = render(uri(preset_code(m, 0)), [&](Project& p) {
                note(p, 0);
                p.instruments[0].studioSynthParams[size_t(synth_control(m, k).slot)] = n > 0 ? values[byte] : byte;
            }, 0, .3f);
            wrong += !(command == studio);
            heard += !(command == plain);
        }
        check(!wrong && heard > 0, std::string(model_name(m)) + ": all " + std::to_string(knobs) + " P commands match their knob in the Studio (" +
                                       std::to_string(heard) + " heard)");
    }
}

void glide() {
    const Take t = render(custom_uri(0, 0, 128, 128), [](Project& p) {
        note(p, 0); fx(p, 0, FX_MCA, 0x00);
        fx(p, 1, FX_MCA, 0xFF); fx(p, 1, FX_SLE, 0x08);
    });
    int start = -1, end = -1, biggest = 0;
    for (size_t b = 1; b < t.at.size(); ++b) {
        if (start < 0 && t.at[b] > 0) start = int(b);
        if (end < 0 && t.at[b] == 0xFF) end = int(b);
        if (t.at[b - 1] >= 0) biggest = std::max(biggest, std::abs(t.at[b] - t.at[b - 1]));
    }
    const int share = int(std::ceil(255. * kBlock / (8 * kTic))) + 1;
    check(end > 0 && std::abs(end * kBlock - (kStep + 8 * kTic)) <= 2 * kBlock,
          "SLE 08 arrives after 8 ticks (frame " + std::to_string(end * kBlock) + " of " + std::to_string(kStep + 8 * kTic) + ")");
    check(biggest <= share, "no step of the glide is larger than a block's share (" + std::to_string(biggest) + " of " + std::to_string(share) + ")");
    const Take jump = render(custom_uri(0, 0, 128, 128), [](Project& p) { note(p, 0); fx(p, 1, FX_MCA, 0xFF); });
    check(changes(jump) == 0 && jump.at.back() == 0xFF, "without SLE it is there at once");
}

void table_rows(Project& p, int type, int a, int b) {
    for (int r = 0; r < 16; ++r) {
        p.tables[0].rows[size_t(r)].fx1Type = type;
        p.tables[0].rows[size_t(r)].fx1Value = r & 1 ? b : a;
    }
    p.instruments[0].tableId = 0;
    p.instruments[0].tableTicRate = 1;
}

void slow_controls() {
    const int m = model_named("DX7");
    int slow = -1;
    for (int k = 0; k < std::min(synth_control_count(m), 16) && slow < 0; ++k) if (synth_control(m, k).slow) slow = k;
    check(slow >= 0, "the DX7 has a slow control");
    const Take s = render(uri(preset_code(m, 0)), [&](Project& p) { note(p, 0); table_rows(p, FX_P01 + slow, 0, 1); }, 3 + slow);
    check(changes(s) >= 2 && changes(s) <= 4, "a table at tick 1 changes a slow control once a step (" + std::to_string(changes(s)) + " in 4 steps)");
    const Take f = render(uri(preset_code(0, 0)), [&](Project& p) { note(p, 0); table_rows(p, FX_P01, 0, 1); }, 3);
    check(changes(f) > 30, "and a plain one every tick (" + std::to_string(changes(f)) + ")");
}

void who_keeps_what() {
    const std::string code = custom_uri(0, 128, 128, 128);
    Take t = render(code, [](Project& p) { note(p, 0); fx(p, 0, FX_MCA, 0xF0); note(p, 2); });
    check(t.at.back() == 0xF0, "the next note of the instrument keeps the value");
    t = render(code, [](Project& p) { note(p, 0); fx(p, 0, FX_MCA, 0xF0); note(p, 2, 1); }, 0, 1.f, code);
    check(t.at.front() == 0xF0 && t.at.back() == -1, "another instrument clears it");

    // Stop, then play again without the command.
    stmlib::Random::Seed(0x21);
    const auto engine = std::make_unique<AudioEngine>();
    SongcoreHost host{engine.get(), kRate};
    host.new_project();
    auto& p = host.edit_project();
    p.tempo = 60;
    p.tracks[0].chainRefs = {0};
    p.chains[0].phraseRefs[0] = 0;
    host.load_sample(0, code);
    note(p, 0);
    fx(p, 1, FX_MCA, 0xF0);
    host.push_params();
    engine->setOfflineRendering(true);
    const std::string before = serialize_project(p);
    float buf[kBlock * 2];
    const auto run = [&](int blocks) {
        for (int b = 0; b < blocks; ++b) { host.poll(); engine->renderOffline(kBlock, buf, kRate); }
        return engine->studioVoiceState(0);
    };
    host.play_song(0);
    const bool held = run(300).moved & 1u;
    host.stop();
    run(20);
    host.play_song(0);
    const auto again = run(20);
    check(held && again.active && !again.moved, "stop puts the instrument's value back");
    check(serialize_project(p) == before, "the instrument and the song never change");
}

void not_a_synth() {
    const auto play = [](bool commands) {
        const auto engine = std::make_unique<AudioEngine>();
        SongcoreHost host{engine.get(), kRate};
        host.new_project();
        auto& p = host.edit_project();
        p.tempo = 60;
        p.tracks[0].chainRefs = {0};
        p.chains[0].phraseRefs[0] = 0;
        std::vector<float> wave(kRate);
        for (size_t i = 0; i < wave.size(); ++i) wave[i] = .5f * std::sin(float(i) * .05f);
        p.instruments[0].sampleFilePath = "sine.wav";
        engine->loadSample(0, wave.data(), int(wave.size()));
        note(p, 0);
        if (commands) { fx(p, 0, FX_MCA, 0xFF); fx(p, 0, FX_P01 + 1, 0x10); fx(p, 1, FX_SLE, 8); fx(p, 1, FX_P16, 0xFF); }
        host.push_params();
        engine->setOfflineRendering(true);
        host.play_song(0);
        Take out;
        float buf[kBlock * 2];
        for (int b = 0; b < 600; ++b) {
            host.poll();
            engine->renderOffline(kBlock, buf, kRate);
            out.sound.insert(out.sound.end(), buf, buf + kBlock * 2);
        }
        return out;
    };
    const Take plain = play(false);
    check(plain.loudest() > .001f && plain == play(true), "a sample plays the same with the commands as without");
}

void song_file() {
    Project p;
    new_project(p);
    std::vector<int> codes = {FX_MCA, FX_MCB, FX_MCC, FX_SLE};
    for (int c = FX_P01; c <= FX_P16; ++c) codes.push_back(c);
    for (int c = FX_RK1; c <= FX_RK4; ++c) codes.push_back(c);
    for (int c = FX_TK1; c <= FX_TK4; ++c) codes.push_back(c);
    for (size_t i = 0; i < codes.size(); ++i) {
        auto& s = p.phrases[i / 16].steps[i % 16];
        s.fx1Type = codes[i]; s.fx1Value = int(i) * 7;
        auto& r = p.tables[i / 16].rows[i % 16];
        r.fx3Type = codes[i]; r.fx3Value = 255 - int(i);
    }
    Project back = parse_project(json::parse(serialize_project(p)));
    normalize_project(back);
    bool ok = true;
    for (size_t i = 0; i < codes.size(); ++i) {
        const auto& s = back.phrases[i / 16].steps[i % 16];
        const auto& r = back.tables[i / 16].rows[i % 16];
        ok &= s.fx1Type == codes[i] && s.fx1Value == int(i) * 7 && r.fx3Type == codes[i] && r.fx3Value == 255 - int(i);
    }
    check(ok, "all 28 codes come back from a saved song, in phrases and tables");
}

void words() {
    using namespace pt::ui;
    SynthTarget t;
    t.model = 0;
    FxLayout l = fx_layout_for(EFFECT_TYPE_COUNT, true);
    const auto group = [](const FxLayout& layout) {
        for (const FxGroup& g : layout.groups) if (std::find(g.codes.begin(), g.codes.end(), int(FX_MCA)) != g.codes.end()) return g;
        return FxGroup{};
    };
    fx_name_synth(l, t, 0);
    const FxGroup g = group(l);
    std::string named;
    for (size_t i = 0; i < g.codes.size() && i < g.names.size(); ++i) if (g.codes[i] == FX_MCA) named = g.names[i];
    check(g.size() > 4 && g.names.size() == g.codes.size() && named == synth_command_name(0, FX_MCA) && !named.empty(),
          "the SYNTH group carries the synth's names: MCA " + named);
    int missing = 0, long_ = 0;
    for (int m = 0; m < 256; ++m) {
        if (m < kFirstFolderModel ? m >= model_count() : !folder_registered(m)) continue;
        for (int k = 0; k < 16; ++k) {
            missing += (k < synth_control_count(m)) != synth_has_command(m, FX_P01 + k);
            if (!synth_has_command(m, FX_P01 + k)) continue;
            SynthTarget each; each.model = m;
            FxHelperState s;
            FxLayout all = fx_layout_for(EFFECT_TYPE_COUNT, true);
            fx_name_synth(all, each, FX_P01 + k);
            s = fx_helper_opened_at(FX_P01 + k, std::move(all));
            s.synth = each;
            s.cellCode = FX_P01 + k;
            s.cellValue = 0xFF;
            long_ += fx_helper_title(s).size() > 32 || s.selected_effect_code() != FX_P01 + k;
        }
    }
    check(!missing && !long_, "every synth lists the knobs it has, and their values fit the helper's title");
    FxLayout none = fx_layout_for(EFFECT_TYPE_COUNT, true);
    t.model = SynthTarget::kNotSynth;
    fx_name_synth(none, t, 0);
    check(group(none).size() == 0, "a row on another instrument has no SYNTH group");
}
}  // namespace

int main() {
    same_as_studio();
    glide();
    slow_controls();
    who_keeps_what();
    not_a_synth();
    song_file();
    words();
    std::printf("%s\n", failures ? "FAILED" : "all passed");
    return failures != 0;
}
