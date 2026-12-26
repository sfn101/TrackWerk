// The phrase conditions FIL, PRE, NXT and 1ST over four passes, FILL held and not, and the rows the
// shapes BUILD, SWELL, WOBBLE and PUMP write (specs/conditions-and-shapes.md).
#include "audio-engine.h"
#include "songcore/host.h"
#include "songcore/project_io.h"
#include "songcore/scheduler.h"
#include "ui/button_mapper.h"
#include "ui/input_dispatcher.h"
#include "ui/phrase_fill.h"
#include "ui/std_filesystem.h"

#include <cassert>
#include <filesystem>
#include <iostream>
#include <memory>
#include <vector>

using namespace songcore;
namespace {
constexpr int RATE = 48000;
const int64_t ROW = frames_per_step(120, RATE);

struct Capture : IMidiConsumer {
    std::vector<Event> events;
    void consume(const Event& e) override { events.push_back(e); }
    void on_play(const std::string&, const std::string&, int64_t, int, int) override {}
    void on_stop() override {}
    std::vector<int> rows() const {
        std::vector<int> r;
        for (const auto& e : events) if (e.type == EV_NOTE_ON) r.push_back(static_cast<int>(e.frame / ROW));
        return r;
    }
};
Project song() {
    auto p = make_default_project();
    normalize_project(p);
    p.tempo = 120;
    p.tracks[0].chainRefs.assign(1, 0);
    p.chains[0].phraseRefs[0] = 0;
    return p;
}
void cell(Project& p, int row, int fx, int value, int slot = 1) {
    p.phrases[0].steps[row].note = Note::C4();
    step_set_fx(p.phrases[0].steps[row], slot, fx, value);
}
// Four passes of the phrase as a render does them, twice over: the same both times.
std::vector<int> render(const Project& p) {
    Capture a, b;
    for (Capture* c : {&a, &b}) {
        MidiRouter router(c);
        Sequencer seq(router, p, RATE);
        seq.set_fill(true);   // a render plays with FILL off
        seq.scheduleSongRowRange(0, 0, nullptr, 4);
    }
    assert(a.rows() == b.rows());
    return a.rows();
}
// Four passes in playback, FILL held or not; played twice on one sequencer, so PLAY resets PRE.
std::vector<int> live(const Project& p, bool fill) {
    Capture c;
    MidiRouter router(&c);
    Sequencer seq(router, p, RATE);
    std::vector<int> first;
    for (int run = 0; run < 2; ++run) {
        c.events.clear();
        seq.stop(); seq.set_clock(0); seq.playPhrase(0, 0);
        assert(!seq.fill());
        if (fill) { seq.set_clock(0); seq.set_fill(true); }
        for (int64_t now = 0; now < 62 * ROW; now += 997) { seq.set_clock(now); seq.updatePlaybackBuffer(); }
        std::vector<int> r;
        for (const int row : c.rows()) if (row < 64) r.push_back(row);
        if (run == 0) first = r;
        else assert(r == first);
    }
    return first;
}
// Rows within a pass, repeated over the four passes.
std::vector<int> passes(const std::vector<int>& each) {
    std::vector<int> r;
    for (int pass = 0; pass < 4; ++pass)
        for (const int row : each) r.push_back(16 * pass + row);
    return r;
}
using V = std::vector<int>;

void conditions() {
    Project fil = song();
    cell(fil, 0, songcore::FX_FIL, 0);
    cell(fil, 1, songcore::FX_FIL, 1);
    assert(render(fil) == passes({1}));
    assert(live(fil, false) == passes({1}));
    // playPhrase has scheduled the first rows before FILL goes down, so only the later passes are sure.
    const V held = live(fil, true);
    assert(held.size() == 4 && held[1] == 16 && held[2] == 32 && held[3] == 48);

    Project pre = song();
    cell(pre, 0, songcore::FX_FST, 0);
    cell(pre, 1, songcore::FX_PRE, 0);
    cell(pre, 2, songcore::FX_PRE, 1);
    assert(render(pre) == (V{0, 1, 18, 34, 50}));
    assert(live(pre, false) == (V{0, 1, 18, 34, 50}));
    Project first = song();
    cell(first, 0, songcore::FX_PRE, 0);
    assert(render(first).empty());   // nothing has played yet at PLAY
    cell(first, 0, songcore::FX_PRE, 1);
    assert(render(first) == (V{0, 32}));

    Project nxt = song();
    nxt.phrases[0].steps[2].note = Note::C4();
    nxt.phrases[0].steps[12].note = Note::C4();
    cell(nxt, 4, songcore::FX_NXT, 0x20);    // the note two before
    cell(nxt, 7, songcore::FX_NXT, 0x01);    // nothing one after
    cell(nxt, 10, songcore::FX_NXT, 0x02);   // the note two after
    assert(render(nxt) == passes({2, 4, 10, 12}));

    Project fst = song();
    cell(fst, 0, songcore::FX_FST, 0);
    cell(fst, 1, songcore::FX_FST, 1);
    assert(render(fst) == (V{0, 17, 33, 49}));
    cell(fst, 2, songcore::FX_FIL, 1);
    cell(fst, 2, songcore::FX_FST, 0, 2);    // both on one row must pass
    assert(render(fst) == (V{0, 2, 17, 33, 49}));
    assert(live(fst, true)[1] == 17);
    std::cout << "ok conditions\n";
}

// The FX column of slot 1 and slot 2 of a phrase holding `cmd value` on row 0 only, after a shape.
Phrase shaped(int cmd, int value, int shape) {
    Project p = song();
    step_set_fx(p.phrases[0].steps[0], 1, cmd, value);
    return pt::ui::fill_at_stop(p.phrases[0], {0, 15, 4, 5, false}, shape, p);
}
V values(const Phrase& ph) { V r; for (const auto& s : ph.steps) r.push_back(s.fx1Value); return r; }
bool is(const Phrase& ph, int row, int fx1, int v1, int fx2 = songcore::FX_NONE, int v2 = 0) {
    const PhraseStep& s = ph.steps[static_cast<size_t>(row)];
    return s.fx1Type == fx1 && s.fx1Value == v1 && s.fx2Type == fx2 && s.fx2Value == v2;
}

void shapes() {
    using namespace pt::ui;
    const Phrase build = shaped(songcore::FX_VOLUME, 0x40, SHAPE_BUILD);
    for (int i = 0; i < 16; ++i)
        assert(i == 0 ? is(build, i, songcore::FX_VOLUME, 0x40, songcore::FX_AUS, 0x00) : i == 15 ? is(build, i, songcore::FX_AUF, 0xFF) : is(build, i, songcore::FX_NONE, 0));
    assert(find_ramps(build).size() == 1);

    const Phrase swell = shaped(songcore::FX_VOLUME, 0x40, SHAPE_SWELL);
    for (int i = 0; i < 16; ++i)
        assert(i == 0 ? is(swell, i, songcore::FX_VOLUME, 0x40, songcore::FX_AUS, 0x80) : i == 7 ? is(swell, i, songcore::FX_AUF, 0xFF)
             : i == 8 ? is(swell, i, songcore::FX_VOLUME, 0xFF, songcore::FX_AUS, 0x80) : i == 15 ? is(swell, i, songcore::FX_AUF, 0x40) : is(swell, i, songcore::FX_NONE, 0));
    assert(find_ramps(swell).size() == 2);

    assert(values(shaped(songcore::FX_VOLUME, 0x80, SHAPE_WOBBLE)) ==
           (V{128, 128, 64, 64, 128, 128, 64, 64, 128, 128, 64, 64, 128, 128, 64, 64}));
    assert(values(shaped(songcore::FX_VOLUME, 0xFF, SHAPE_PUMP)) ==
           (V{63, 127, 191, 255, 63, 127, 191, 255, 63, 127, 191, 255, 63, 127, 191, 255}));

    // ARP does not ramp: a value on every row, easing in from 00 to FF.
    const Phrase arp = shaped(songcore::FX_ARPEGGIO, 0x00, SHAPE_BUILD);
    assert(values(arp) == (V{0, 1, 5, 10, 18, 28, 41, 56, 73, 92, 113, 137, 163, 192, 222, 255}));
    for (const auto& s : arp.steps) assert(s.fx1Type == songcore::FX_ARPEGGIO && s.fx2Type == songcore::FX_NONE);
    assert(values(shaped(songcore::FX_ARPEGGIO, 0x00, SHAPE_SWELL)) ==
           (V{0, 36, 73, 109, 146, 182, 219, 255, 255, 219, 182, 146, 109, 73, 36, 0}));

    Project empty = song();
    assert(fill_stops(empty.phrases[0], {0, 15, 4, 5, false}) == V{FILL_AS_IT_WAS});
    std::cout << "ok shapes\n";
}

// L+RIGHT on a TABLE mark, and FILL from the dispatcher.
void dispatcher() {
    using namespace pt::ui;
    auto engine = std::make_unique<AudioEngine>();
    SongcoreHost host{engine.get(), RATE};
    AppState s;
    StdFileSystem fs(std::filesystem::temp_directory_path().string());   // nothing is saved here
    InputDispatcher dispatch(s, host, fs);
    host.new_project();
    s.project = &host.edit_project();
    s.currentScreen = ScreenType::TABLE;
    s.selection.scope = SelectionScope::CELL;
    s.selection.active = true;
    s.selection.start = {0, 3};
    s.selection.end = {15, 4};
    auto& rows = host.edit_project().tables[0].rows;
    s.currentTable = 0;

    dispatch.on_l_right();
    assert(s.statusMessage == "PICK A COMMAND FOR THE COLUMN FIRST");
    rows[0].fx1Type = songcore::FX_VOLUME;
    rows[0].fx1Value = 0x80;
    for (int i = 0; i < 3; ++i) dispatch.on_l_right();   // BUILD, SWELL, WOBBLE
    for (int i = 0; i < 16; ++i) assert(rows[i].fx1Type == songcore::FX_VOLUME && rows[i].fx1Value == (i % 2 ? 64 : 128));
    dispatch.on_l_right();                               // PUMP
    dispatch.on_l_right();                               // as it was
    assert(rows[0].fx1Value == 0x80 && rows[1].fx1Type == songcore::FX_NONE);

    dispatch.on_l_start();
    assert(!s.fillHeld);                                 // nothing is playing
    host.play_phrase(0);
    dispatch.on_l_start();
    assert(s.fillHeld && host.fill());
    dispatch.on_fill_release();
    assert(!s.fillHeld && !host.fill());
    dispatch.on_l_start();
    MapperState mapper;   // a focus loss arrives as a cancelled release
    handle_button({Button::L_SHIFT, ButtonAction::RELEASED, ButtonMods{}, true}, dispatch, mapper, 1000);
    assert(!s.fillHeld && !host.fill());
    dispatch.on_l_start();
    host.stop();
    assert(!host.fill());
    std::cout << "ok dispatcher\n";
}
}

int main() {
    conditions();
    shapes();
    dispatcher();
}
