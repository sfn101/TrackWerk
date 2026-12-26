// What a note does when the next one starts (specs/new-note-action.md): NNA and DUP on a sample, a SoundFont and a
// synth, the NNA command, the voice limit, MONO, the song file and the POLY question. Two notes ringing together must
// be the sum of the two played alone, so every tail is checked as what is left when the new note is taken away.
// `cost` as the argument prints what eight tails cost instead.
#include "audio-engine.h"
#include "mods/modules/adsr-module.h"
#include "songcore/effects.h"
#include "songcore/host.h"
#include "songcore/project_io.h"
#include "studio/folder_synth.h"
#include "studio/synth_groups.h"
#include "stmlib/utils/random.h"
#include "ui/button_mapper.h"
#include "ui/input_dispatcher.h"
#include "ui/std_filesystem.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace studio;
using songcore::Note;
using songcore::Project;

namespace {
constexpr int kRate = 48000;
constexpr double kPi = 3.14159265358979;
constexpr float kRow = .25f;   // seconds a row lasts at 60 BPM
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    failures += !ok;
}

using Load = std::function<void(songcore::SongcoreHost&)>;
using Edit = std::function<void(Project&)>;
using Sound = std::vector<float>;
enum Mode { MONO, POLY, RENDER_IN_MONO, RENDER_IN_POLY };

// Track 1 plays phrases 0 to 3 with instrument 0, left channel. `most`: the most tails there were at once.
Sound render(const Load& load, const Edit& edit, float seconds = 1.2f, Mode mode = POLY, int* most = nullptr, double* cost = nullptr) {
    stmlib::Random::Seed(0x21);
    const auto engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), kRate};
    host.new_project();
    auto& p = host.edit_project();
    p.tempo = 60;
    p.tracks[0].chainRefs = {0};
    p.chains[0].phraseRefs[0] = 0;
    for (int i = 1; i < 4; ++i) p.chains[0].phraseRefs[i] = i;   // the empty ones keep the song from looping
    load(host);
    p.instruments[0].volume = 0x40;
    edit(p);
    host.push_params();
    engine->setVoiceMode(mode == POLY || mode == RENDER_IN_POLY);
    engine->setOfflineRendering(mode >= RENDER_IN_MONO);
    host.sequencer().seed_rng(1);
    host.play_song(0);
    Sound out;
    float buf[512];
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < int(seconds * kRate / 256); ++b) {
        host.poll();
        engine->renderOffline(256, buf, kRate);
        for (int i = 0; i < 256; ++i) out.push_back(buf[i * 2]);
        if (most) *most = std::max(*most, engine->tailsOnTrack(0));
    }
    if (cost) *cost = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / seconds;
    return out;
}
void note(Project& p, int row, int semis, int octave = 4) {
    auto& s = p.phrases[row / 16].steps[row % 16];
    s.note = Note{semis % 12, octave + semis / 12};
    s.instrument = 0;
}
void command(Project& p, int row, int value) {
    p.phrases[0].steps[row].fx1Type = songcore::FX_NNA;
    p.phrases[0].steps[row].fx1Value = value;
}

Sound minus(Sound a, const Sound& b) {
    for (size_t i = 0; i < a.size(); ++i) a[i] -= b[i];
    return a;
}
double loudest(const Sound& x, double from, double to) {
    double most = 0;
    for (size_t i = size_t(from * kRate); i < std::min(x.size(), size_t(to * kRate)); ++i) most = std::max(most, std::fabs(double(x[i])));
    return most;
}
bool same(const Sound& a, const Sound& b, double within = .02) {
    return loudest(minus(a, b), 0, 99) <= within * loudest(a, 0, 99) && loudest(a, 0, 99) > .001;
}
std::string num(double v) {
    char t[32];
    std::snprintf(t, sizeof t, "%.4f", v);
    return t;
}

int model_named(const std::string& name) {
    for (int m = 0; m < model_count(); ++m) if (name == model_name(m)) return m;
    for (int i = 0; i < folder_built_count(); ++i) if (name == model_name(folder_built_model(i))) return folder_built_model(i);
    check(false, "no synth is called " + name);
    return 0;
}
Load synth(const char* name) {
    const std::string source = uri(preset_code(model_named(name), 0));
    return [=](songcore::SongcoreHost& h) { h.load_sample(0, source); };
}

// A held envelope with a release, so that OFF has something to play.
void envelope(Project& p) {
    auto& m = p.instruments[0].modSlots[0];
    m.type = songcore::ModType::ADSR;
    m.dest = songcore::ModDest::VOLUME;
    m.sustain = 0xFF;
    m.release = 0x20;
}

void actions(const std::string& name, const Load& load) {
    const auto two = [&](int nna, int dup, int second, const Edit& more = {}, Mode mode = POLY) {
        return render(load, [&](Project& p) {
            envelope(p);
            p.instruments[0].nna = nna;
            p.instruments[0].dup = dup;
            note(p, 0, 0);
            note(p, 1, second);
            if (more) more(p);
        }, 1.2f, mode);
    };
    const auto alone = [&](int row, int semis, bool off = false) {
        return render(load, [&](Project& p) {
            envelope(p);
            note(p, row, semis);
            if (off) p.phrases[0].steps[1].note = Note::OFF();
        });
    };
    const Sound first = alone(0, 0), let_go = alone(0, 0, true), second = alone(1, 7), again = alone(1, 0);
    const double held = loudest(first, .5, 1), cutBy = kRow + .02, fadedBy = kRow + .13;
    check(held > .01, name + ": the first note rings by itself");

    // `x` holds the tail to one of the four fates.
    const auto fate = [&](const std::string& what, const Sound& x, const Sound& under, int nna) {
        const Sound tail = minus(x, under);
        const double early = loudest(tail, kRow + .03, kRow + .06), late = loudest(tail, fadedBy, 1.1);
        const bool ok = nna == 3 ? same(tail, first) : nna == 1 ? same(tail, let_go)
                      : nna == 2 ? early > .3 * held && late < .01 * held
                                 : loudest(tail, cutBy, 1.1) < .01 * held;
        check(ok, name + ": " + what + " (early " + num(early / held) + ", late " + num(late / held) + ")");
    };
    fate("NNA CUT stops the note", two(0, 0, 7), second, 0);
    fate("NNA OFF plays its release", two(1, 0, 7), second, 1);
    fate("NNA FADE is silent in 120 ms", two(2, 0, 7), second, 2);
    fate("NNA CONT leaves it ringing", two(3, 0, 7), second, 3);

    fate("DUP -- lets a repeat pile up", two(3, 0, 0), again, 3);
    fate("DUP CUT stops the old one", two(3, 1, 0), again, 0);
    fate("DUP OFF releases the old one", two(3, 2, 0), again, 1);
    fate("DUP FADE fades the old one", two(3, 3, 0), again, 2);
    fate("DUP leaves another note alone", two(3, 1, 7), second, 3);

    // y: what this note does, over the instrument's.
    const auto y = [&](int nna, int value) { return two(nna, 0, 7, [=](Project& p) { command(p, 0, value); }); };
    fate("NNA 00 is the instrument's", y(3, 0x00), second, 3);
    fate("NNA 01 cuts", y(3, 0x01), second, 0);
    fate("NNA 02 releases", y(0, 0x02), second, 1);
    fate("NNA 03 fades", y(0, 0x03), second, 2);
    fate("NNA 04 rings on", y(0, 0x04), second, 3);
    fate("NNA F9 is NNA 00", y(3, 0xF9), second, 3);

    // x: the tails, half a second in, with the sounding note left alone.
    const auto x = [&](int value, bool table) {
        return two(3, 0, 7, [=](Project& p) {
            if (!table) { command(p, 2, value); return; }
            p.instruments[0].tableId = 0;
            p.instruments[0].tableTicRate = 6;
            for (int r = 0; r < 16; ++r) p.tables[0].rows[r].volume = -1;
            p.tables[0].rows[1].fx1Type = songcore::FX_NNA;
            p.tables[0].rows[1].fx1Value = value;
        });
    };
    const double when = 2 * kRow;
    for (const bool table : {false, true}) {
        const std::string where = table ? " in a table" : "";
        const double at = table ? kRow + .2 : when;   // the second note's own table reaches row 1 before that
        const Sound cut = minus(x(0x10, table), second), fade = minus(x(0x30, table), second), off = minus(x(0x20, table), second);
        check(loudest(cut, kRow - .05, kRow) > .5 * held && loudest(cut, at + .03, 1.1) < .01 * held, name + ": NNA 10" + where + " cuts the tails only");
        check(loudest(fade, at + .15, 1.1) < .01 * held, name + ": NNA 30" + where + " fades the tails only");
        check(loudest(off, 1, 1.1) < .5 * held, name + ": NNA 20" + where + " releases the tails only (" + num(loudest(off, 1, 1.1) / held) + ")");
        check(same(minus(x(0x00, table), second), first), name + ": NNA 00" + where + " leaves them");
    }

    check(two(3, 0, 7, {}, MONO) == two(0, 0, 7, {}, MONO), name + ": in MONO, CONT is CUT to the bit");
    check(two(0, 0, 7, {}, MONO) == two(0, 0, 7, {}, POLY), name + ": with CUT, MONO is POLY to the bit");
    check(two(3, 0, 7, {}, RENDER_IN_MONO) == two(3, 0, 7, {}, RENDER_IN_POLY), name + ": a render in MONO is the POLY one");
}

// How loud the sine sample is `semis` above C-2, once every note has started.
double among(const Sound& s, int semis) {
    const size_t from = size_t(1.9 * kRate), n = size_t(1. * kRate);
    const double w = 2 * kPi * 440 * std::exp2((semis - 24) / 12.) / kRate;
    std::complex<double> sum = 0;
    for (size_t i = 0; i < n; ++i) sum += double(s[from + i]) * (.5 - .5 * std::cos(2 * kPi * i / n)) * std::polar(1., w * i);
    return std::abs(sum) / n;
}
// Twenty-eight notes that all ring on, the third far quieter than the rest.
void limit(const Load& load) {
    constexpr int kNotes = 28, kQuiet = 2;
    int most = 0;
    const Sound x = render(load, [&](Project& p) {
        p.tempo = 240;
        p.instruments[0].volume = 0x10;
        p.instruments[0].nna = 3;
        for (int i = 0; i < kNotes; ++i) note(p, i, i, 2);
        for (int i = 0; i < kNotes; ++i) p.phrases[i / 16].steps[i % 16].volume = i == kQuiet ? 1 : 0x7F;
    }, 3.f, POLY, &most);
    check(most == MAX_TAILS, "28 notes: " + std::to_string(most) + " tails at the most");
    const double loud = among(x, kNotes - 1);
    int ringing = 0;
    for (int i = 0; i < kNotes; ++i) ringing += among(x, i) > .3 * loud;
    check(ringing == MAX_TAILS + 1, "28 notes: the last one and 24 tails are heard (" + std::to_string(ringing) + ")");

    // One note over the limit: only the quiet one goes, though two are older.
    int count = 0;
    const Sound y = render(load, [&](Project& p) {
        p.tempo = 240;
        p.instruments[0].volume = 0x10;
        p.instruments[0].nna = 3;
        for (int i = 0; i < MAX_TAILS + 2; ++i) {
            note(p, i, i, 2);
            p.phrases[i / 16].steps[i % 16].volume = i == kQuiet ? 1 : 0x7F;
        }
    }, 3.f, POLY, &count);
    const double top = among(y, MAX_TAILS + 1);
    bool rest = true;
    for (int i = 0; i < MAX_TAILS + 2; ++i) if (i != kQuiet) rest &= among(y, i) > .3 * top;
    check(rest && count == MAX_TAILS, "one note over the limit takes the quiet tail, not the oldest");
}

void files() {
    songcore::Project p;
    {
        const auto engine = std::make_unique<AudioEngine>();
        songcore::SongcoreHost host{engine.get(), kRate};
        host.new_project();
        p = host.edit_project();
    }
    p.instruments[0].nna = 3;
    p.instruments[0].dup = 2;
    command(p, 0, 0x34);
    auto j = songcore::json::parse(songcore::serialize_project(p));
    const auto back = songcore::parse_project(j);
    check(back.instruments[0].nna == 3 && back.instruments[0].dup == 2 && back.instruments[1].nna == 0 && back.instruments[1].dup == 0 &&
          back.phrases[0].steps[0].fx1Type == songcore::FX_NNA && back.phrases[0].steps[0].fx1Value == 0x34, "a song keeps NNA, DUP and the command");
    for (const auto& bad : {std::pair{4, -1}, {-7, 4}, {2147483647, -2147483647}}) {
        j["instruments"][0]["nna"] = bad.first;
        j["instruments"][0]["dup"] = bad.second;
        const auto r = songcore::parse_project(j);
        check(r.instruments[0].nna == 0 && r.instruments[0].dup == 0, "a song's NNA " + std::to_string(bad.first) + " and DUP " + std::to_string(bad.second) + " load as the defaults");
    }
}

// NNA one step up from `from` on INSTRUMENT, the question answered with `yes`.
void asks(int row, int column, bool poly, bool wanted, bool yes) {
    using namespace pt::ui;
    auto engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), kRate};
    AppState s;
    StdFileSystem fs(std::filesystem::temp_directory_path().string());   // nothing is saved here
    InputDispatcher dispatch(s, host, fs);
    host.new_project();
    auto& p = host.edit_project();
    s.project = &p;
    s.settings.voiceMode = poly;
    s.currentScreen = ScreenType::INSTRUMENT;
    s.instrumentCursorRow = row;
    s.instrumentCursorColumn = column;
    MapperState mapper;
    ButtonMods held{};
    uint64_t now = 1000;
    const auto send = [&](Button b, ButtonAction a) {
        dispatch.set_now(static_cast<long long>(now += 400));
        handle_button(ButtonEvent{b, a, held}, dispatch, mapper, now);
    };
    const auto tap = [&](Button b) { send(b, ButtonAction::PRESSED); send(b, ButtonAction::RELEASED); };
    const std::string before = songcore::serialize_project(p);
    send(Button::A, ButtonAction::PRESSED);
    held.a = true;
    tap(Button::DPAD_RIGHT);
    held.a = false;
    send(Button::A, ButtonAction::RELEASED);
    const auto& ins = p.instruments[0];
    const bool nna = column == 1, asked = s.confirm.kind == ConfirmDialogState::Kind::NEED_POLY;
    const bool set = (nna ? ins.nna : ins.dup) == 1;
    if (asked) tap(yes ? Button::A : Button::B);
    const bool kept = (nna ? ins.nna : ins.dup) == 1, undone = songcore::serialize_project(p) == before;
    check(set && asked == wanted && (!asked || yes ? kept : undone) && s.settings.voiceMode == int(poly || (asked && yes)) && !s.confirm.is_open(),
          std::string(nna ? "NNA" : "DUP") + (poly ? " in POLY" : " in MONO") + (wanted ? yes ? " asks for POLY, YES keeps it" : " asks for POLY, NO changes nothing" : " asks nothing"));
}

void cost() {
    std::printf("share of one core's real time, one note a row for 8 rows, then all held\n");
    for (const char* name : {"DCO POLY", "E OMINOUS"}) {
        double cut = 0, ring = 0;
        int most = 0;
        for (int nna : {0, 3}) {
            render(synth(name), [&](Project& p) {
                p.tempo = 240;
                p.instruments[0].nna = nna;
                for (int i = 0; i < 9; ++i) note(p, i, i);
            }, 3.9f, POLY, nna ? &most : nullptr, nna ? &ring : &cut);
        }
        std::printf("%-20s one note %5.2f %%   with %d tails %5.2f %%\n", name, cut * 100, most, ring * 100);
    }
}
}  // namespace

int main(int argc, char** argv) {
    if (argc > 1 && !std::strcmp(argv[1], "cost")) { cost(); return 0; }
    const auto dir = std::filesystem::temp_directory_path() / "ptnew-note-action-check";
    std::filesystem::create_directories(dir);
    const std::string wav = (dir / "sine.wav").string(), font = (dir / "tone.sf2").string();
    {
        std::vector<char> b;
        const auto put = [&](uint32_t v, int n) { for (int i = 0; i < n; ++i) b.push_back(char(v >> 8 * i)); };
        const auto tag = [&](const char* t) { b.insert(b.end(), t, t + 4); };
        const int frames = 3 * kRate;
        tag("RIFF"); put(36 + frames * 2, 4); tag("WAVE"); tag("fmt "); put(16, 4); put(1, 2); put(1, 2);
        put(kRate, 4); put(kRate * 2, 4); put(2, 2); put(16, 2); tag("data"); put(frames * 2, 4);
        for (int i = 0; i < frames; ++i) put(uint32_t(int(12000 * std::sin(2 * kPi * 440 * i / kRate))) & 0xFFFF, 2);
        std::ofstream(wav, std::ios::binary).write(b.data(), std::streamsize(b.size()));
        // The tone font looped, as in scale_tuning.cpp.
        std::ifstream in(std::filesystem::path(__FILE__).parent_path() / "fixtures/tone.sf2", std::ios::binary);
        std::vector<char> f((std::istreambuf_iterator<char>(in)), {});
        check(f.size() == 1020 && f[912] == 38, "the tone font is the one this check edits");
        if (failures) return 1;
        const uint8_t zone[16] = {54, 0, 1, 0, 34, 0, 0x20, 0xD1, 38, 0, 1200 & 255, 1200 >> 8, 53, 0, 0, 0};
        std::copy(zone, zone + 16, f.begin() + 900);
        std::ofstream(font, std::ios::binary).write(f.data(), std::streamsize(f.size()));
    }
    const Load sample = [&](songcore::SongcoreHost& h) { if (!h.load_sample(0, wav)) check(false, "the sine loads"); };
    const Load soundfont = [&](songcore::SongcoreHost& h) { if (!h.load_soundfont(0, font)) check(false, "the font loads"); };
    actions("sample", sample);
    actions("SoundFont", soundfont);
    actions("DCO POLY", synth("DCO POLY"));
    limit(sample);

    // A chord's tail keeps all its notes.
    const auto chord = [&](bool first, bool second) {
        return render(synth("DCO POLY"), [&](Project& p) {
            p.instruments[0].nna = 3;
            if (first) {
                note(p, 0, 0);
                p.phrases[0].steps[0].fx1Type = songcore::FX_CHD;
                p.phrases[0].steps[0].fx1Value = 0x00;
            }
            if (second) note(p, 1, 11);
        });
    };
    check(same(minus(chord(true, true), chord(false, true)), chord(true, false)), "DCO POLY: a chord rings on whole");

    // An ADSR let go during its attack falls from where it stands, whatever its sustain or destination.
    VoiceModSlot env;
    env.type = 2; env.dest = 5; env.stage = 1;
    env.attackSamples = 1000; env.decaySamples = 1000; env.releaseSamples = 1000; env.sustainLevel = 1.f;
    tickADSR(env, 250, 1.f);
    const float reached = env.envValue;
    check(env.startRelease(), "ADSR: a filter envelope releases");
    tickADSR(env, 500, 1.f);
    check(reached > 0.2f && reached < 0.3f && std::fabs(env.envValue - reached * 0.5f) < 0.01f,
          "ADSR: the release starts from the level reached");

    files();
    using pt::ui::InstrumentCell;
    int at = -1;
    const auto type = songcore::InstrumentType::SAMPLER;
    for (int r = 0; r < pt::ui::instrument_row_count(type); ++r)
        if (pt::ui::instrument_row(type, r).cells[0] == InstrumentCell::NNA) at = r;
    check(at >= 0, "INSTRUMENT has the row");
    asks(at, 1, false, true, true);
    asks(at, 1, false, true, false);
    asks(at, 1, true, false, false);
    asks(at, 3, false, false, false);
    std::filesystem::remove_all(dir);
    std::printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures != 0;
}
