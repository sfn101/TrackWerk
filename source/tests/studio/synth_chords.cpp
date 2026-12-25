// Chord commands on synths (specs/chords-on-synths.md): the synths with a built-in chord play the written notes and
// no others, the rest get a synth voice per note in POLY and the root alone in MONO. `cost` as the argument prints
// what a chord costs instead.
#include "audio-engine.h"
#include "songcore/effects.h"
#include "songcore/host.h"
#include "studio/folder_synth.h"
#include "studio/synth_groups.h"
#include "ui/button_mapper.h"
#include "ui/input_dispatcher.h"
#include "ui/std_filesystem.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace studio;

namespace {
constexpr int kRate = 48000;
float root = 220.f;
bool dump = false;   // the spectrum behind every verdict
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += !ok;
}
std::vector<int> models() {
    std::vector<int> all;
    for (int m = 0; m < model_count(); ++m) all.push_back(m);
    for (int i = 0; i < folder_built_count(); ++i) all.push_back(folder_built_model(i));
    return all;
}
int model_named(const std::string& name) {
    for (int m : models()) if (name == model_name(m)) return m;
    check(false, "no synth is called " + name);
    return 0;
}

std::vector<float> play(Synth& s, int code, const std::vector<int>& notes, float seconds) {
    auto params = default_synth_params();
    if (preset_model(code) == kSidChipModel) params[7] = 255;   // the slowest arpeggio: its steps can be told apart
    float ratios[4];
    for (size_t i = 0; i < notes.size(); ++i) ratios[i] = std::exp2(notes[i] / 12.f);
    s.start(code);
    std::vector<float> out(size_t(seconds * kRate));
    for (size_t i = 0; i < out.size(); ++i) {
        if (i % 256 == 0) {
            s.update(code, params);
            s.set_chord(ratios, int(notes.size()));
        }
        out[i] = s.next(root, float(kRate));
    }
    return out;
}
// The strongest partial within a third of a semitone of `semis` above the root.
double at(const float* x, size_t n, double semis) {
    double best = 0;
    for (double cents = -30; cents <= 30; cents += 5) {
        const double w = 2 * 3.14159265358979 * root * std::exp2((semis + cents / 100) / 12) / kRate;
        const std::complex<double> turn = std::polar(1., w), fade = std::polar(1., 2 * 3.14159265358979 / n);
        std::complex<double> sum = 0, t = 1, f = 1;
        for (size_t i = 0; i < n; ++i, t *= turn, f *= fade) sum += x[i] * (.5 - .5 * f.real()) * t;
        best = std::max(best, std::abs(sum) / n);
    }
    return best;
}
double rms(const std::vector<float>& x, size_t from) {
    double sum = 0;
    for (size_t i = from; i < x.size(); ++i) sum += double(x[i]) * x[i];
    return std::sqrt(sum / (x.size() - from));
}

// The twelve semitones up from the root, over a few notes: a pluck is noise and can leave a partial out.
std::array<double, 12> semitones(Synth& s, int code, const std::vector<int>& notes, int plays, float seconds) {
    std::array<double, 12> power{};
    for (int i = 0; i < plays; ++i) {
        const auto x = play(s, code, notes, seconds);
        for (int k = 0; k < 12; ++k) power[k] += std::pow(at(x.data() + kRate / 4, x.size() - kRate / 4, k), 2) / plays;
    }
    for (double& p : power) p = std::sqrt(p);
    return power;
}

struct Case { const char* name; int code; int a, b, c; bool steps; float root = 220; };   // code < 0: the macros a, b, c

void written_notes(const Case& c) {
    const int code = c.code >= 0 ? c.code : custom_code(model_named(c.name), c.a, c.b, c.c);
    const std::string name = std::string(c.name) + (c.steps ? " (steps)" : "");
    check(synth_chord_way(code, default_synth_params()) == ChordWay::Engine, name + " plays a chord on its one engine");
    // A minor 7 and pieces of it: the notes the synths' own chords here clash with, all inside one octave.
    const std::vector<std::vector<int>> chords = {{0, 3}, {0, 3, 8}, {0, 3, 5, 10}};
    root = c.root;
    double loud = 0, quiet = 1e9;
    for (const auto& notes : chords) {
        Synth s;
        const auto x = play(s, code, notes, 2.5f);
        const size_t from = kRate / 4, n = x.size() - from;
        const auto bins = semitones(s, code, notes, 3, 2.5f);
        double top = 0, low = 1e9, stray = 0;
        int strayAt = 0;
        for (int k = 0; k < 12; ++k) top = std::max(top, bins[k]);
        for (int k = 0; k < 12; ++k) {
            if (std::find(notes.begin(), notes.end(), k) != notes.end()) low = std::min(low, bins[k]);
            else if (bins[k] > stray) { stray = bins[k]; strayAt = k; }
        }
        if (dump) {
            std::printf("   ");
            for (int k = 0; k < 12; ++k) std::printf(" %5.0f", 20 * std::log10(bins[k] + 1e-9));
            std::printf("\n");
        }
        const double lowDb = 20 * std::log10(low / top), strayDb = 20 * std::log10(stray / low);
        char text[160];
        std::snprintf(text, sizeof text, "%s, %d notes: the weakest written %.1f dB, the strongest other %.1f dB (+%d)",
                      name.c_str(), int(notes.size()), lowDb, strayDb, strayAt);
        // The same few steps over and over cancel in one long look: steps are judged one by one below.
        if (!c.steps) check(lowDb > -24 && strayDb < -12, text);
        double power = 0;   // over eight notes: a pluck is noise, and no two are as loud
        for (int i = 0; i < 8; ++i) power += std::pow(rms(play(s, code, notes, 1), 0), 2) / 8;
        const double level = 10 * std::log10(power + 1e-12);
        if (dump) std::printf("    level %.1f\n", level);
        loud = notes.size() == 2 ? level : std::max(loud, level);
        quiet = std::min(quiet, level);
        if (c.steps) {   // one written note at a time, each of them in its turn
            std::vector<int> turns(12);
            int other = 0;
            double peak = 0;
            for (size_t i = from; i < x.size(); ++i) peak = std::max(peak, std::fabs(double(x[i])));
            constexpr size_t kWindow = 2400;
            for (size_t i = from; i + kWindow < x.size(); i += kWindow) {
                int best = 0;
                double most = 0, in = 0;
                for (size_t j = 0; j < kWindow; ++j) in = std::max(in, std::fabs(double(x[i + j])));
                if (in < .1 * peak) continue;   // the gap before the next step
                for (int k = 0; k < 24; ++k) { const double v = at(x.data() + i, kWindow, k); if (v > most) { most = v; best = k % 12; } }
                const bool written = std::find(notes.begin(), notes.end(), best) != notes.end();
                if (written) ++turns[best]; else ++other;
            }
            int heard = 0;
            for (int t : turns) heard += t > 0;
            check(heard == int(notes.size()) && other * 5 <= int(n / kWindow),
                  name + ", " + std::to_string(notes.size()) + " notes: every one gets its step (" + std::to_string(other) + " windows between steps)");
        }
    }
    char text[120];
    std::snprintf(text, sizeof text, "%s: 2, 3 and 4 notes within 3 dB (%.1f)", name.c_str(), loud - quiet);
    check(loud - quiet <= 3, text);

    // A plain note after a chord is the synth's own again: what a plain note after a plain one is.
    Synth fresh, used;
    play(fresh, code, {}, 1.f);
    play(used, code, {0, 3, 5, 10}, 1.f);
    const auto a = semitones(fresh, code, {}, 4, 1.25f), b = semitones(used, code, {}, 4, 1.25f);
    const double most = *std::max_element(a.begin(), a.end());
    double wrong = 0;
    // A note clear in one and missing in the other; free-running oscillators and noise move the levels a little.
    for (int k = 0; k < 12; ++k)
        if (std::max(a[k], b[k]) > .25 * most) wrong = std::max(wrong, std::max(a[k], b[k]) / (std::min(a[k], b[k]) + 1e-9));
    std::snprintf(text, sizeof text, "%s: a plain note after it has its own chord back (%.1f times apart)", name.c_str(), wrong);
    check(wrong < 4, text);
}

// One note through the whole engine: `chord` (its CHD, or none) on a phrase's first row.
struct Song { int code; std::vector<int> chord; int semis = 0; int arc = -1; bool poly = false; std::vector<int> leg; };   // `leg`: a LEG onto this chord, two rows on
std::vector<float> render(const Song& song, float seconds, double* cost = nullptr, bool* cut = nullptr) {
    const auto engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), kRate};
    host.new_project();
    host.load_sample(0, uri(song.code));
    auto& p = host.edit_project();
    p.tempo = 60;
    p.tracks[0].chainRefs = {0};
    p.chains[0].phraseRefs[0] = 0;
    auto& s = p.phrases[0].steps[0];
    s.note = songcore::Note{(9 + song.semis) % 12, 3 + (9 + song.semis) / 12};
    s.instrument = 0;
    if (!song.chord.empty()) {
        p.chords[0x20].notes = song.chord;
        s.fx1Type = songcore::FX_CH3;
        s.fx1Value = 0;
    }
    if (!song.leg.empty()) {
        p.chords[0x21].notes = song.leg;
        auto& to = p.phrases[0].steps[2];
        to.note = s.note;
        to.instrument = 0;
        to.fx1Type = songcore::FX_CH3;
        to.fx1Value = 0x10;   // x is the chord, y its inversion
        to.fx2Type = songcore::FX_LEG;
        to.fx2Value = 6;
    }
    if (song.arc >= 0) { s.fx2Type = songcore::FX_ARC; s.fx2Value = song.arc; }
    host.push_params();
    engine->setVoiceMode(song.poly);
    host.sequencer().seed_rng(1);
    host.play_song(0);
    std::vector<float> out;
    float buf[512];
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < int(seconds * kRate / 256); ++b) {
        host.poll();
        engine->renderOffline(256, buf, kRate);
        for (int i = 0; i < 256; ++i) out.push_back(buf[i * 2]);
        if (b == 20 && cut) *cut = engine->chordCutOnTrack(0);
    }
    if (cost) *cost = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / seconds;
    return out;
}
double worst(const std::vector<float>& a, const std::vector<float>& b) {
    double most = 1e-9, diff = 0;
    for (size_t i = 0; i < a.size(); ++i) { most = std::max(most, std::fabs(double(a[i]))); diff = std::max(diff, std::fabs(double(a[i]) - b[i])); }
    return diff / most;
}

// B TRIPLE's preset is a chord of its own, which CHD takes away: it is compared with a CHD of one note, and that
// one must be the root and nothing else.
void voices(const char* name, bool triple = false) {
    const int code = preset_code(model_named(name), 0);
    const std::vector<int> chord = {0, 4, 7, 11}, alone = triple ? std::vector<int>{0} : std::vector<int>{};
    const float len = .8f;
    bool cut = false;
    const auto mono = render({code, chord}, len, nullptr, &cut), plain = render({code, alone}, len);
    check(mono == plain && cut, std::string(name) + ": MONO plays the root alone, as without CHD, and says so");
    if (triple) {
        root = 220;
        auto stray = [&](const std::vector<float>& x) {
            double most = 0;
            for (int k = 1; k < 12; ++k) most = std::max(most, at(x.data(), x.size(), k));
            return most / at(x.data(), x.size(), 0);
        };
        const double under = stray(mono);
        check(under < .05 && mono != render({code, {}}, len), std::string(name) + ": under CHD its own intervals are gone (" + std::to_string(under) + ")");
    }
    const auto poly = render({code, chord, 0, -1, true}, len, nullptr, &cut);
    std::vector<float> sum(poly.size());
    for (int n : chord) {
        const auto one = render({code, alone, n}, len);
        for (size_t i = 0; i < sum.size(); ++i) sum[i] += one[i] / 2;
    }
    char text[160];
    std::snprintf(text, sizeof text, "%s: POLY is the four notes at half gain each (off by %.4f)", name, worst(sum, poly));
    check(worst(sum, poly) < .02 && !cut, text);
}
// LEG onto another chord: every note goes on to the new chord's, a voice per note or in one engine.
void slides(const char* name) {
    const auto x = render({preset_code(model_named(name), 0), {0, 4, 7}, 0, -1, true, {0, 3, 8}}, 1.6f);
    root = 220;
    const float* late = x.data() + kRate;   // the slide starts at .5 s and is over well before 1 s
    const size_t n = x.size() - kRate;
    const double kept = std::max(at(late, n, 4), at(late, n, 7)), came = std::min(at(late, n, 3), at(late, n, 8));
    char text[160];
    std::snprintf(text, sizeof text, "%s: LEG slides the chord onto the new one (old %.4f, new %.4f)", name, kept, came);
    check(came > 4 * kept && came > 0, text);
}
// ARC right of the CHD strums it: 15 tics (.3125 s) between notes, bottom to top. A chord engine sounds whole.
void strums() {
    const auto x = render({preset_code(model_named("DCO POLY"), 0), {0, 4, 7}, 0, 0x0F, true}, 1.2f);
    root = 220;
    const auto level = [&](double from, double to, int n) { return at(x.data() + size_t(from * kRate), size_t((to - from) * kRate), n); };
    const double early = std::max(level(.05, .3, 4), level(.05, .3, 7)) / level(.05, .3, 0);
    const double third = level(.36, .61, 4), fifth = level(.36, .61, 7);
    const double all = std::min({level(.7, 1.2, 0), level(.7, 1.2, 4), level(.7, 1.2, 7)});
    char text[160];
    std::snprintf(text, sizeof text, "DCO POLY: ARC strums root, third, fifth (early %.3f, third %.4f, fifth %.4f, all %.4f)", early, third, fifth, all);
    check(early < .1 && third > 4 * fifth && all > .25 * third, text);
    const int machine = preset_code(model_named("P STRING MACHINE"), 0);
    check(render({machine, {0, 4, 7}, 0, 0x0F, true}, .8f) == render({machine, {0, 4, 7}, 0, -1, true}, .8f), "P STRING MACHINE: one engine plays the chord whole, ARC or not");
}
// A chord command put in on PHRASE (`table`: on a table) with instrument 0 playing `model`; does it ask for POLY?
// The box is answered with `yes`; the row must end as that answer says.
void asks(const char* model, bool wanted, bool yes, bool table = false) {
    using namespace pt::ui;
    auto engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), 48000};
    AppState s;
    StdFileSystem fs(std::filesystem::temp_directory_path().string());   // nothing is saved here
    InputDispatcher dispatch(s, host, fs);
    host.new_project();
    auto& p = host.edit_project();
    s.project = &p;
    p.instruments[0].instrumentType = songcore::InstrumentType::SAMPLER;
    p.instruments[0].sampleFilePath = uri(preset_code(model_named(model), 0));
    p.instruments[0].tableId = 0;
    s.currentScreen = table ? ScreenType::TABLE : ScreenType::PHRASE;
    s.cursorColumn = 4;
    s.tableCursorColumn = 3;
    auto& step = p.phrases[0].steps[0];
    auto& row = p.tables[0].rows[0];
    step.instrument = 0;
    int& type = table ? row.fx1Type : step.fx1Type;
    int& value = table ? row.fx1Value : step.fx1Value;
    type = songcore::FX_NONE;
    value = 0x12;
    s.lastEditedFxType = songcore::FX_CHD;
    s.lastEditedFxValue = 0x34;
    MapperState mapper;
    uint64_t now = 1000;
    const auto tap = [&](Button b) {
        for (const auto a : {ButtonAction::PRESSED, ButtonAction::RELEASED}) {
            dispatch.set_now(static_cast<long long>(now += 400));
            handle_button(ButtonEvent{b, a, ButtonMods{}}, dispatch, mapper, now);
        }
    };
    tap(Button::A);
    const bool asked = s.confirm.kind == ConfirmDialogState::Kind::NEED_POLY;
    if (asked) tap(yes ? Button::A : Button::B);
    const bool kept = type == songcore::FX_CHD && value == 0x34, back = type == songcore::FX_NONE && value == 0x12;
    check(asked == wanted && (!asked || yes ? kept : back) && s.settings.voiceMode == int(asked && yes) && !s.confirm.is_open(),
          std::string(model) + (table ? " on a table" : "") + (wanted ? yes ? ": CHD asks for POLY, YES keeps it" : ": CHD asks for POLY, NO puts the row back"
                                                                      : ": CHD goes in without a question"));
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && !std::strcmp(argv[1], "cost")) {
        std::printf("share of one core's real time: one note, a 4-note chord in POLY\n");
        for (int m : models()) {
            if (synth_is_extra(m)) continue;
            double one = 0, four = 0;
            render({preset_code(m, 0), {}}, 2, &one);
            render({preset_code(m, 0), {0, 4, 7, 11}, 0, -1, true}, 2, &four);
            std::printf("%6.2f %%  %6.2f %%  %s\n", one * 100, four * 100, model_name(m));
        }
        return 0;
    }
    dump = argc > 1 && !std::strcmp(argv[1], "dump");
    // A step or a grain is short: only a high note is told from its neighbour in it.
    for (const Case& c : std::initializer_list<Case>{
             {"P CHORD", -1, 200, 60, 60}, {"P STRING MACHINE", -1, 200, 90, 60}, {"P CHIPTUNE", -1, 200, 90, 60},
             {"B WAVE PARAPHONIC", -1, 60, 200, 60}, {"G CHORD SWARM", -1, 200, 250, 60, false, 440},
             {"SID CHIP", -1, 60, 200, 250, true, 880}, {"SID CHIP", -1, 60, 0, 250, true, 880},
             {"E CHORD", -1, 100, 100, 200}, {"E BOWED CHORD", -1, 100, 100, 200}, {"E AIR CHORD", -1, 100, 100, 200},
             {"E STRUCK CHORD", -1, 100, 100, 200}, {"E HYBRID CHORD", -1, 100, 100, 200},
             {"R SYMPATHETIC", -1, 60, 100, 200}, {"R QUANT STRINGS", -1, 60, 100, 200}})
        written_notes(c);
    int popcorn = -1;   // the JUNO-60's arpeggiator preset
    const int juno = model_named("JUNO-60");
    for (int v = 0; v < variation_count(juno); ++v)
        if (preset_name(preset_code(juno, v)).find("Popcorn Arp") != std::string::npos) popcorn = preset_code(juno, v);
    written_notes({"JUNO-60", popcorn, 0, 0, 0, true, 880});
    for (const char* name : {"B TRIPLE SAW", "B TRIPLE SQUARE", "B TRIPLE TRIANGLE", "B TRIPLE SINE"}) voices(name, true);
    for (const char* name : {"S SUPER SAW", "DCO POLY",
                             "P VIRTUAL ANALOG", "R MODAL", "E MALLET PLATE", "JUNO-60"})
        voices(name);
    for (const char* name : {"DCO POLY", "P STRING MACHINE"}) slides(name);
    strums();
    check(synth_chord_way(preset_code(model_named("ACID BOX"), 0), default_synth_params()) == ChordWay::Mono, "ACID BOX stays mono");
    asks("DCO POLY", true, true);
    asks("DCO POLY", true, false);
    asks("DCO POLY", true, false, true);
    asks("P CHORD", false, true);
    asks("ACID BOX", false, true);
    return failures != 0;
}
