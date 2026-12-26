// TPO: a phrase cell that changes the tempo while playing (songcore/scheduler.cpp). Step positions exact,
// live and offline identical, the same tempo for stems, MIDI export and a saved song.
#include "songcore/midi_export.h"
#include "songcore/project_io.h"
#include "songcore/scheduler.h"

#include <cassert>
#include <iostream>
#include <set>
#include <string>
#include <vector>

using namespace songcore;
namespace {
constexpr int RATE = 48000;
int64_t F(int bpm) { return frames_per_step(bpm, RATE); }

struct Capture : IMidiConsumer {
    std::vector<Event> events;
    void consume(const Event& e) override { events.push_back(e); }
    void on_play(const std::string&, const std::string&, int64_t, int, int) override {}
    void on_stop() override {}
    std::vector<int64_t> notes(int track = 0) const {
        std::vector<int64_t> r;
        for (const auto& e : events) if (e.type == EV_NOTE_ON && e.track == track) r.push_back(e.frame);
        return r;
    }
    std::vector<std::pair<int64_t, int>> tempos() const {
        std::vector<std::pair<int64_t, int>> r;
        for (const auto& e : events) if (e.type == EV_EXT_TEMPO) r.emplace_back(e.frame, e.extTempo.bpm);
        return r;
    }
};

// Track t plays chain t, whose phrases are 2t and 2t+1; a note on every row, 120 BPM.
Project score(int tracks = 1, int phrases = 1) {
    auto p = make_default_project();
    normalize_project(p);
    p.tempo = 120;
    for (int t = 0; t < tracks; ++t) {
        p.tracks[t].chainRefs = {t};
        for (int i = 0; i < phrases; ++i) {
            p.chains[t].phraseRefs[i] = 2 * t + i;
            for (auto& step : p.phrases[2 * t + i].steps) step.note = Note::C4();
        }
    }
    return p;
}

void put(Project& p, int phrase, int row, int fx, int value, int slot = 1) {
    auto& s = p.phrases[phrase].steps[row];
    (slot == 1 ? s.fx1Type : slot == 2 ? s.fx2Type : s.fx3Type) = fx;
    (slot == 1 ? s.fx1Value : slot == 2 ? s.fx2Value : s.fx3Value) = value;
}

int64_t render(const Project& p, Capture& c, const std::set<int>* only = nullptr, int repeat = 1) {
    MidiRouter router(&c);
    Sequencer seq(router, p, RATE);
    seq.seed_rng(0x12345678);
    return seq.scheduleSongRowRange(0, 0, only, repeat);
}

// The rows' starts for a list of per-row tempos.
void expect_rows(const std::vector<int64_t>& notes, const std::vector<int>& bpm) {
    assert(notes.size() == bpm.size());
    int64_t at = 0;
    for (size_t i = 0; i < bpm.size(); ++i) { assert(notes[i] == at); at += F(bpm[i]); }
}

void halves_and_returns() {
    auto p = score(2);
    put(p, 0, 8, FX_TPO, 0x3C);   // 60: half speed
    Capture c;
    assert(render(p, c) == 8 * F(120) + 8 * F(60));
    std::vector<int> bpm(16, 120);
    for (int i = 8; i < 16; ++i) bpm[i] = 60;
    expect_rows(c.notes(0), bpm);
    expect_rows(c.notes(1), bpm);   // every track
    assert((c.tempos() == std::vector<std::pair<int64_t, int>>{{8 * F(120), 60}}));

    put(p, 2, 12, FX_TPO, 0);     // back to the song's, from the other track
    Capture back;
    assert(render(p, back) == 12 * F(120) + 4 * F(60));
    for (int i = 12; i < 16; ++i) bpm[i] = 120;
    expect_rows(back.notes(0), bpm);
    expect_rows(back.notes(1), bpm);
    assert(back.tempos().back().second == 0);
    assert(p.tempo == 120);       // the PROJECT row is never written
}

void highest_track_and_limits() {
    auto p = score(3);
    put(p, 0, 4, FX_TPO, 200); put(p, 2, 4, FX_TPO, 90); put(p, 4, 4, FX_TPO, 150);
    Capture c; render(p, c);
    std::vector<int> bpm(16, 150);
    for (int i = 0; i < 4; ++i) bpm[i] = 120;
    for (int t = 0; t < 3; ++t) expect_rows(c.notes(t), bpm);

    auto low = score(); put(low, 0, 0, FX_TPO, 1);
    Capture l; assert(render(low, l) == 16 * F(20));

    // SYNC IN: a leading clock wins, and the engine is not told of a tempo that does not play.
    auto led = score(); put(led, 0, 1, FX_TPO, 60); led.clockTempo = 240;
    Capture h;
    MidiRouter router(&h);
    Sequencer seq(router, led, RATE);
    seq.playSong(0); seq.updatePlaybackBuffer();
    const auto n = h.notes();
    assert(n.size() >= 3 && n[1] - n[0] == F(240) && n[2] - n[1] == F(240) && h.tempos().empty());
}

void ramp_moves_by_steps() {
    auto p = score();
    put(p, 0, 0, FX_TPO, 100, 1); put(p, 0, 0, FX_AUS, 0, 2);
    put(p, 0, 8, FX_TPO, 180, 1); put(p, 0, 8, FX_AUF, 0, 2);
    Capture c; render(p, c);
    const auto n = c.notes();
    for (int i = 1; i <= 8; ++i) assert(n[i] - n[i - 1] <= F(100) && (i == 1 || n[i] - n[i - 1] <= n[i - 1] - n[i - 2]));
    assert(n[8] - n[7] < n[1] - n[0]);
    for (int i = 9; i < 16; ++i) assert(n[i] - n[i - 1] == F(180));
}

void stems_match_the_mix() {
    auto p = score(3);
    put(p, 0, 4, FX_TPO, 90); put(p, 4, 10, FX_TPO, 200);
    Capture mix; const auto length = render(p, mix);
    for (int t = 0; t < 3; ++t) {
        const std::set<int> only{t};
        Capture stem;
        assert(render(p, stem, &only) == length);
        assert(stem.notes(t) == mix.notes(t) && stem.tempos() == mix.tempos());
        for (int o = 0; o < 3; ++o) if (o != t) assert(stem.notes(o).empty());
    }
    p.tracks[0].mute = true;
    Capture muted;
    assert(render(p, muted) == length);
    assert(muted.notes(0).empty() && muted.notes(1) == mix.notes(1));
}

void live_equals_offline() {
    auto p = score(3, 2);
    put(p, 0, 5, FX_TPO, 77); put(p, 3, 3, FX_TPO, 213); put(p, 4, 9, FX_TPO, 0);
    put(p, 1, 2, FX_REPEAT, 0x03); put(p, 5, 1, FX_ARPEGGIO, 0x37);
    put(p, 5, 12, FX_TPO, 45);
    Capture off; const int64_t length = render(p, off);

    Capture live;
    MidiRouter router(&live);
    Sequencer seq(router, p, RATE);
    seq.seed_rng(0x12345678);
    seq.set_clock(0);
    seq.playSong(0);
    int64_t start = -1;
    for (int64_t now = 0; now < length; now += 701) {
        seq.set_clock(now);
        seq.updatePlaybackBuffer();
        if (start < 0 && !live.notes(0).empty()) start = live.notes(0)[0];
        // What is heard now is what the last tempo event at or before now said.
        int heard = 0;
        for (const auto& [f, b] : live.tempos()) if (f <= now) heard = b;
        assert(seq.command_tempo_at(now) == heard);
    }
    for (int t = 0; t < 3; ++t) {
        const auto a = off.notes(t); const auto b = live.notes(t);
        assert(b.size() >= a.size());
        for (size_t i = 0; i < a.size(); ++i) assert(b[i] - start == a[i]);
    }
    seq.stop();
    // A new play starts at the song's TEMPO.
    live.events.clear(); seq.set_clock(0); seq.playPhrase(2, 1); seq.updatePlaybackBuffer();
    const auto n = live.notes(1);
    assert(n.size() >= 2 && n[1] - n[0] == F(120));
}

void no_command_no_event() {
    auto p = score(4, 2);
    Capture c; assert(render(p, c, nullptr, 2) == 64 * F(120));
    assert(c.tempos().empty());
}

void midi_export() {
    auto p = score(2);
    put(p, 0, 8, FX_TPO, 60); put(p, 2, 8, FX_TPO, 100); put(p, 2, 12, FX_TPO, 0);
    const std::string file = export_midi_file(p);
    const auto tempo = [](uint32_t delta, int bpm) {
        std::string s; detail::put_vlq(s, delta);
        const uint32_t us = 60000000u / static_cast<uint32_t>(bpm);
        s += std::string("\xFF\x51\x03", 3);
        s.push_back(char(us >> 16)); s.push_back(char(us >> 8)); s.push_back(char(us));
        return s;
    };
    const uint32_t step = detail::kMidiStepTicks;
    assert(file.find(tempo(8 * step, 100) + tempo(4 * step, 120)) != std::string::npos);
    assert(file.find(tempo(8 * step, 60)) == std::string::npos);
}

void save_load() {
    auto p = score();
    for (int v : {0, 1, 20, 90, 255}) {
        put(p, 0, 3, FX_TPO, v);
        auto q = parse_project(json::parse(serialize_project(p)));
        normalize_project(q);
        assert(q.phrases[0].steps[3].fx1Type == FX_TPO && q.phrases[0].steps[3].fx1Value == v);
    }
    // Out of range in the file: loads, and plays inside the limits.
    for (int v : {-5, 256, 99999, -2147483647}) {
        put(p, 0, 3, FX_TPO, v);
        auto q = parse_project(json::parse(serialize_project(p)));
        normalize_project(q);
        Capture c; const auto length = render(q, c);
        assert(length >= 3 * F(120) + 13 * F(255) && length <= 3 * F(120) + 13 * F(20));
    }
}
}  // namespace

int main() {
    halves_and_returns();
    highest_track_and_limits();
    ramp_moves_by_steps();
    stems_match_the_mix();
    live_equals_offline();
    no_command_no_event();
    midi_export();
    save_load();
    std::cout << "TPO ok\n";
}
