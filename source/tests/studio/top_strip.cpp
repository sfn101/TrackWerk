// ptstrip-views-check: the top strip's views (specs/top-strip-views.md). SELECT+LEFT/RIGHT and what each
// screen remembers, how long a phrase's notes last, and that every view draws, follows what it shows and
// leaves the song alone. Builds with GCC and MSVC; no assert.
// usage: ptstrip-views-check <new run directory>   (it also writes each view there as a .bmp)
#include "songcore/effects.h"
#include "songcore/host.h"
#include "songcore/project_io.h"
#include "songcore/project_ops.h"
#include "songcore/wav_writer.h"
#include "ui/theme_dx.h"
#include "ui/engine_feed.h"
#include "ui/input_dispatcher.h"
#include "ui/layout.h"
#include "ui/modules/strip_views.h"
#include "ui/std_filesystem.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace pt::ui;
using songcore::Note;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s  %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

// The parts the engine feeds: a real voice's sample, its position and a modulation's stage.
void engine_views(const std::filesystem::path& dir) {
    std::vector<float> ramp(48000);
    for (size_t i = 0; i < ramp.size(); ++i) ramp[i] = i < 24000 ? .1f : .8f;
    const std::string wav = std::filesystem::absolute(dir / "two-levels.wav").generic_string();
    check(songcore::write_wav_mono(wav, ramp, 48000), "engine: the test sample is written");
    auto engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), 48000};
    engine->setDeviceSampleRate(48000);
    auto p = songcore::make_default_project();
    p.tracks[0].chainRefs = {0};
    p.chains[0].phraseRefs[0] = 0;
    p.phrases[0].steps[0].note = Note::C4();
    p.phrases[0].steps[0].instrument = 0;
    p.instruments[0].sampleFilePath = wav;
    auto& mod = p.instruments[0].modSlots[1];
    mod.type = songcore::ModType::ADSR;
    mod.dest = songcore::ModDest::VOLUME;
    mod.attack = 0xF0;
    check(host.push_project(songcore::serialize_project(p)) && host.load_media("").failed == 0, "engine: the song loads");
    host.push_params();

    AppState state; state.settings.look = LOOK_OLD;
    state.project = &host.edit_project();
    state.currentInstrument = 0;
    state.stripViews = ~0u;
    state.modCursorPair = 0;
    state.modCursorSide = 1;
    EngineFeed feed;
    std::vector<float> out(512 * 2);
    const auto run = [&](ScreenType screen, int blocks) {
        for (int i = 0; i < blocks; ++i) { host.poll(); engine->processLiveBlock(out.data(), 512, 2, 48000); }
        state.currentScreen = screen;
        feed.poll(*engine, host, state, 0);
    };
    run(ScreenType::INSTRUMENT, 1);
    const size_t n = state.stripWave.size();
    check(n == static_cast<size_t>(strip_plot_width()) * 2 && state.stripFrames == 48000, "engine: the waveform arrives");
    const auto peak = [&](size_t bin) { return n > bin * 2 + 1 ? std::max(std::abs(state.stripWave[bin * 2]), std::abs(state.stripWave[bin * 2 + 1])) : 0.f; };
    check(std::abs(peak(n / 8) - .1f) < .02f && std::abs(peak(n * 3 / 8) - .8f) < .02f, "engine: quiet half, then loud half");
    check(state.stripPosition < 0 && state.stripMod.stage == 0, "engine: stopped, no playhead and no dot");
    host.play_song(0);
    run(ScreenType::INSTRUMENT, 10);
    const float first = state.stripPosition;
    run(ScreenType::INSTRUMENT, 10);
    check(first >= 0 && state.stripPosition > first && state.stripPosition < 1, "engine: the playhead moves");
    run(ScreenType::MODS, 1);
    const auto was = state.stripMod;
    run(ScreenType::MODS, 5);
    std::printf("      stage %d, %.3f then %.3f\n", state.stripMod.stage, was.progress, state.stripMod.progress);
    check(was.stage != 0 && (state.stripMod.stage != was.stage || state.stripMod.progress > was.progress), "engine: the mod's dot moves");
    state.modCursorSide = 0;
    run(ScreenType::MODS, 1);
    check(state.stripMod.stage == 0, "engine: an empty slot has no dot");
    state.stripViews = 0;
    state.modCursorSide = 1;
    run(ScreenType::MODS, 1);
    check(state.stripMod.stage == 0, "engine: the view off reads nothing");
    host.stop();
}

// A 24-bit BMP of the canvas, to look at.
void write_bmp(const Canvas& c, const std::filesystem::path& path) {
    const int w = DESIGN_W, h = DESIGN_H, row = (w * 3 + 3) & ~3;
    const uint32_t size = 54 + static_cast<uint32_t>(row) * h;
    unsigned char head[54] = {'B', 'M'};
    const auto put = [&](int at, uint32_t v) { for (int i = 0; i < 4; ++i) head[at + i] = (v >> (8 * i)) & 255; };
    put(2, size); put(10, 54); put(14, 40); put(18, w); put(22, h);
    head[26] = 1; head[28] = 24;
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(head), 54);
    std::string line(static_cast<size_t>(row), '\0');
    for (int y = h - 1; y >= 0; --y) {
        for (int x = 0; x < w; ++x) {
            const uint32_t p = c.pixels()[static_cast<size_t>(y) * w + x];
            for (int i = 0; i < 3; ++i)
                line[static_cast<size_t>(x) * 3 + i] = static_cast<char>((p >> (8 * i)) & 255);
        }
        out.write(line.data(), row);
    }
}

// The strip's pixels: the rows above the editor.
std::vector<uint32_t> strip(const AppState& s) {
    TrackerLayout layout;
    auto c = std::make_unique<Canvas>();
    layout.draw(*c, s);
    return {c->pixels(), c->pixels() + static_cast<size_t>(82) * DESIGN_W};
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s <new run directory>\n", argv[0]);
        return 2;
    }
    const std::filesystem::path dir = argv[1];
    std::filesystem::create_directories(dir);

    // ── How long each note lasts ──
    {
        songcore::Phrase p = songcore::make_default_project().phrases[0];
        p.steps[0].note = Note::C4();
        p.steps[2].note = Note{2, 4};
        p.steps[4].note = Note::OFF();
        p.steps[6].note = Note::C4();
        p.steps[7].fx1Type = songcore::FX_KILL;
        p.steps[7].fx1Value = 6;
        p.steps[8].note = Note::C4();
        p.steps[8].fx2Type = songcore::FX_KILL;
        p.steps[8].fx2Value = 3;
        p.steps[12].note = Note::C4();
        NoteBar b[songcore::PHRASE_ROWS];
        const int n = phrase_note_bars(p, b);
        check(n == 5, "five notes, five bars");
        check(b[0].start == 0 && b[0].end == 24, "a note runs to the next note");
        check(b[1].start == 24 && b[1].end == 48, "...or to OFF");
        check(b[2].start == 72 && b[2].end == 90, "...or to a KIL on a later step, at its tic");
        check(b[3].start == 96 && b[3].end == 99, "a KIL on the note's own step cuts it short");
        check(b[4].start == 144 && b[4].end == 192, "the last note runs to the end of the phrase");
        p.steps[8].fx2Off = true;
        phrase_note_bars(p, b);
        check(b[3].end == 144, "a switched-off KIL ends nothing");
    }

    // ── A song with something to see on every screen ──
    auto project = songcore::make_default_project();
    for (int i = 0; i < 16; i += 2) project.phrases[0].steps[i].note = Note{(i * 2) % 12, 4};
    project.phrases[0].steps[0].fx1Type = songcore::FX_CHD;
    project.phrases[0].steps[0].fx1Value = 0x01;
    project.phrases[0].steps[5].fx2Type = songcore::FX_KILL;
    project.phrases[0].steps[9].note = Note::OFF();
    for (int r = 0; r < 4; ++r) project.chains[0].phraseRefs[r] = 0;
    project.chains[0].transposeValues[1] = 5;
    project.chains[0].transposeValues[2] = 0xFB;
    for (size_t t = 0; t < project.tracks.size(); ++t) {
        auto& refs = project.tracks[t].chainRefs;
        refs.resize(24, -1);
        for (size_t r = 0; r < 24; ++r) refs[r] = r != 8 && r != 17 && (r + t) % 5 ? 0 : -1;
    }
    auto& ins = project.instruments[0];
    ins.sampleStart = 0x20; ins.sampleEnd = 0xE0;
    ins.loopMode = "fwd"; ins.loopStart = 0x60; ins.loopEnd = 0xA0;
    ins.sliceMarkers = {12000, 30000};
    ins.modSlots[0].type = songcore::ModType::ADSR;
    ins.modSlots[0].dest = songcore::ModDest::VOLUME;
    ins.modSlots[0].amount = 0xFF;
    ins.modSlots[0].attack = 0x20; ins.modSlots[0].decay = 0x30;
    ins.modSlots[0].sustain = 0x80; ins.modSlots[0].release = 0x40;
    ins.modSlots[1].type = songcore::ModType::LFO;
    ins.modSlots[1].dest = songcore::ModDest::PITCH;
    ins.modSlots[1].amount = 0xC0;
    for (int r = 0; r < 16; ++r) {
        project.tables[0].rows[r].volume = 0xFF - r * 14;
        project.tables[0].rows[r].transpose = (r % 4) * 3;
        project.tables[0].rows[r].fx1Type = songcore::FX_KILL;
        project.tables[0].rows[r].fx1Value = r * 15;
    }
    for (int d : {1, 3, 6, 8, 10}) project.scales[0].enabled[d] = false;
    project.scaleKey = 2;
    const std::string before = songcore::serialize_project(project);

    AppState state; state.settings.look = LOOK_OLD;
    state.project = &project;
    state.theme = theme_default();
    std::vector<float> wave;
    for (int i = 0; i < 320; ++i) { const float a = 1.f - i / 320.f; wave.push_back(-a); wave.push_back(a * .8f); }

    // ── SELECT+LEFT/RIGHT: AUDIO and the screen's own view, remembered per screen ──
    const ScreenType screens[] = {ScreenType::SONG, ScreenType::CHAIN, ScreenType::INSTRUMENT,
                                  ScreenType::MODS, ScreenType::TABLE, ScreenType::SCALE};
    const char* names[] = {"song", "chain", "instrument", "mods", "table", "scale"};
    songcore::SongcoreHost host(nullptr, 48000);
    StdFileSystem fs((dir / "data").string());
    InputDispatcher dispatcher(state, host, fs);
    for (const ScreenType& s : screens) {
        state.currentScreen = s;
        check(!strip_view_on(state), std::string(names[&s - screens]) + ": AUDIO is the default");
        check(dispatcher.on_strip_view(Button::DPAD_RIGHT) && strip_view_on(state), "...SELECT+RIGHT shows its view");
    }
    state.currentScreen = ScreenType::CHAIN;
    dispatcher.on_strip_view(Button::DPAD_LEFT);
    check(!strip_view_on(state), "CHAIN back on AUDIO");
    state.currentScreen = ScreenType::SONG;
    check(strip_view_on(state), "...and SONG keeps its own choice");
    state.currentScreen = ScreenType::CHAIN;
    dispatcher.on_strip_view(Button::DPAD_LEFT);
    state.currentScreen = ScreenType::MIXER;
    check(!dispatcher.on_strip_view(Button::DPAD_RIGHT), "MIXER has no view, so the key does nothing there");
    state.currentScreen = ScreenType::PHRASE;
    for (PhraseOverview v : {PhraseOverview::NOTES, PhraseOverview::VELOCITY, PhraseOverview::AUDIO})
        check(dispatcher.on_strip_view(Button::DPAD_RIGHT) && state.phraseOverview == v, "PHRASE cycles its three");

    // ── Each view draws, moves with its data, and writes nothing ──
    struct Change { const char* what; ScreenType screen; std::function<void()> make, undo; };
    auto& step = project.phrases[0].steps[0];
    const Change changes[] = {
        {"PHRASE: a chord", ScreenType::PHRASE, [&] { step.fx1Type = songcore::FX_NONE; }, [&] { step.fx1Type = songcore::FX_CHD; }},
        {"PHRASE: a command's mark", ScreenType::PHRASE, [&] { project.phrases[0].steps[14].fx3Type = songcore::FX_VOLUME; }, [&] { project.phrases[0].steps[14].fx3Type = songcore::FX_NONE; }},
        {"PHRASE: a note's length", ScreenType::PHRASE, [&] { project.phrases[0].steps[9].note = Note::EMPTY(); }, [&] { project.phrases[0].steps[9].note = Note::OFF(); }},
        {"CHAIN: a transpose", ScreenType::CHAIN, [&] { project.chains[0].transposeValues[1] = 0; }, [&] { project.chains[0].transposeValues[1] = 5; }},
        {"CHAIN: the playhead", ScreenType::CHAIN, [&] { state.playheads[0] = {2, 0, 1, 0, 4}; }, [&] { state.playheads[0] = {}; }},
        {"SONG: a cell", ScreenType::SONG, [&] { project.tracks[0].chainRefs[1] = -1; }, [&] { project.tracks[0].chainRefs[1] = 0; }},
        {"SONG: a playhead", ScreenType::SONG, [&] { state.playheads[0] = {2, 0, 1, 0, 4}; }, [&] { state.playheads[0] = {}; }},
        {"INSTRUMENT: START", ScreenType::INSTRUMENT, [&] { ins.sampleStart = 0x40; }, [&] { ins.sampleStart = 0x20; }},
        {"INSTRUMENT: a slice", ScreenType::INSTRUMENT, [&] { ins.sliceMarkers[0] = 9000; }, [&] { ins.sliceMarkers[0] = 12000; }},
        {"INSTRUMENT: the playhead", ScreenType::INSTRUMENT, [&] { state.stripPosition = .5f; }, [&] { state.stripPosition = -1.f; }},
        {"MODS: ATK", ScreenType::MODS, [&] { ins.modSlots[0].attack = 0x60; }, [&] { ins.modSlots[0].attack = 0x20; }},
        {"MODS: the dot", ScreenType::MODS, [&] { state.stripMod = {2, .5f, .7f}; }, [&] { state.stripMod = {}; }},
        {"TABLE: a volume", ScreenType::TABLE, [&] { project.tables[0].rows[3].volume = 5; }, [&] { project.tables[0].rows[3].volume = 0xFF - 42; }},
        {"TABLE: the FX column under the cursor", ScreenType::TABLE, [&] { state.tableCursorColumn = 5; }, [&] { state.tableCursorColumn = 1; }},
        {"SCALE: a note", ScreenType::SCALE, [&] { project.scales[0].enabled[4] = false; }, [&] { project.scales[0].enabled[4] = true; }},
        {"SCALE: the key", ScreenType::SCALE, [&] { project.scaleKey = 7; }, [&] { project.scaleKey = 2; }},
    };
    state.phraseOverview = PhraseOverview::NOTES;
    state.stripWave = wave;
    state.stripFrames = 48000;
    for (const bool wide : {false, true}) {
        set_design_width(wide);
        const std::string size = wide ? "16:9 " : "4:3 ";
        for (const Change& change : changes) {
            state.currentScreen = change.screen;
            const auto was = strip(state);
            change.make();
            const auto now = strip(state);
            change.undo();
            check(was != now && strip(state) == was, size + change.what + " shows");
        }
        const auto shot = [&](ScreenType s, const std::string& name) {
            state.currentScreen = s;
            TrackerLayout layout;
            auto c = std::make_unique<Canvas>();
            layout.draw(*c, state);
            write_bmp(*c, dir / (name + (wide ? "-wide.bmp" : ".bmp")));
        };
        state.playheads[0] = {2, 0, 1, 0, 4};
        state.stripPosition = .4f;
        state.stripMod = {2, .5f, .75f};
        shot(ScreenType::PHRASE, "phrase-notes");
        state.phraseOverview = PhraseOverview::VELOCITY;
        shot(ScreenType::PHRASE, "phrase-velocity");
        state.phraseOverview = PhraseOverview::NOTES;
        for (const ScreenType& s : screens) shot(s, names[&s - screens]);
        state.modCursorSide = 1;
        state.stripMod = {1, .25f, 1.f};
        shot(ScreenType::MODS, "mods-lfo");
        state.modCursorSide = 0;
        state.playheads[0] = {};
        state.stripPosition = -1.f;
        state.stripMod = {};
        // A chain and a song with nothing in them, and an instrument without a sample.
        state.currentChain = 9;
        state.stripWave.clear();
        shot(ScreenType::CHAIN, "chain-empty");
        shot(ScreenType::INSTRUMENT, "instrument-empty");
        state.currentChain = 0;
        state.stripWave = wave;
    }
    check(songcore::serialize_project(project) == before, "no view changed the song");
    set_design_width(false);
    engine_views(dir);

    std::printf("%s\n", failures ? "FAILED" : "PASSED");
    return failures ? 1 : 0;
}
