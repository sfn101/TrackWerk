// The general phrase commands (specs/new-phrase-commands.md), each rendered against a row-by-row answer
// worked out by hand: RNN, RNS, EUC, REP / RTO, SPD, GGR, SNG, VSL. The note commands are measured in note_commands.cpp.
#include "songcore/project_io.h"
#include "songcore/project_ops.h"
#include "songcore/scheduler.h"

#include <cassert>
#include <iostream>
#include <set>
#include <string>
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
    std::vector<Event> notes(int track = 0) const {
        std::vector<Event> r;
        for (const auto& e : events) if (e.type == EV_NOTE_ON && e.track == track) r.push_back(e);
        return r;
    }
    std::vector<int64_t> frames(int track = 0) const {
        std::vector<int64_t> r;
        for (const auto& e : notes(track)) r.push_back(e.frame);
        return r;
    }
    // The rows notes start on, on a plain 120 BPM grid.
    std::vector<int> rows(int track = 0) const {
        std::vector<int> r;
        for (const int64_t f : frames(track)) { assert(f % ROW == 0); r.push_back(static_cast<int>(f / ROW)); }
        return r;
    }
};

// Song row r of track t plays chain 8r+t with phrase 8r+t. Notes only where a test puts them.
Project song(int tracks = 1, int rows = 1) {
    auto p = make_default_project();
    normalize_project(p);
    p.tempo = 120;
    for (int t = 0; t < tracks; ++t) {
        p.tracks[t].chainRefs.assign(static_cast<size_t>(rows), -1);
        for (int r = 0; r < rows; ++r) {
            p.tracks[t].chainRefs[r] = 8 * r + t;
            p.chains[8 * r + t].phraseRefs[0] = 8 * r + t;
        }
    }
    return p;
}
void note(Project& p, int phrase, int row) { p.phrases[phrase].steps[row].note = Note::C4(); }
void fill(Project& p, int phrase) { for (int i = 0; i < 16; ++i) note(p, phrase, i); }
void put(Project& p, int phrase, int row, int fx, int value, int slot = 1) {
    step_set_fx(p.phrases[phrase].steps[row], slot, fx, value);
}
int64_t render(const Project& p, Capture& c, int lastRow = 0, const std::set<int>* only = nullptr, int repeat = 1) {
    MidiRouter router(&c);
    Sequencer seq(router, p, RATE);
    seq.seed_rng(0x12345678);
    return seq.scheduleSongRowRange(0, lastRow, only, repeat);
}
std::vector<int> played(const Project& p, int lastRow = 0, int track = 0) {
    Capture c; render(p, c, lastRow); return c.rows(track);
}
int midi(const Event& e) { return e.noteOn.note; }
std::vector<int> every(int from, int to) { std::vector<int> r; for (int i = from; i < to; ++i) r.push_back(i); return r; }
std::vector<int> join(std::vector<int> a, const std::vector<int>& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

// Live playback starts the same notes as the export, over the export's length.
void live_is_the_same(const Project& p, int lastRow, int tracks) {
    Capture off; const int64_t length = render(p, off, lastRow);
    Capture live;
    MidiRouter router(&live);
    Sequencer seq(router, p, RATE);
    seq.seed_rng(0x12345678);
    seq.set_clock(0);
    seq.playSong(0);
    for (int64_t now = 0; now < length; now += 701) { seq.set_clock(now); seq.updatePlaybackBuffer(); }
    for (int t = 0; t < tracks; ++t) {
        const auto a = off.notes(t); const auto b = live.notes(t);
        assert(b.size() >= a.size());
        for (size_t i = 0; i < a.size(); ++i) assert(b[i].frame == a[i].frame && midi(b[i]) == midi(a[i]));
    }
}

void euclid() {
    const auto text = [](int hits, int rows) {
        std::string s;
        for (int i = 0; i < rows; ++i) s += (euclid_mask(hits, rows) >> i) & 1 ? 'x' : '.';
        return s;
    };
    assert(text(3, 8) == "x..x..x." && text(5, 8) == "x.xx.xx." && text(4, 16) == "x...x...x...x...");
    assert(text(2, 5) == "x.x.." && text(9, 4) == "xxxx" && text(0, 8) == "........" && text(1, 1) == "x");
    for (int n = 1; n <= 16; ++n)
        for (int k = 1; k <= n; ++k) {
            int count = 0; for (const char c : text(k, n)) count += c == 'x';
            assert(count == k && text(k, n)[0] == 'x');
        }

    auto p = song(1, 2);   // on across the phrase end, till an OFF
    note(p, 0, 0); put(p, 0, 0, FX_EUC, 0x37);
    p.phrases[8].steps[4].note = Note::OFF();
    assert(played(p, 1) == (std::vector<int>{0, 3, 6, 8, 11, 14, 16, 19}));
    live_is_the_same(p, 0, 1);

    auto q = song();   // a new note, a KIL and EUC 00 end it
    note(q, 0, 0); put(q, 0, 0, FX_EUC, 0x10);
    note(q, 0, 4);
    put(q, 0, 8, FX_EUC, 0x10); put(q, 0, 10, FX_KILL, 0);
    put(q, 0, 12, FX_EUC, 0x11); put(q, 0, 15, FX_EUC, 0);
    assert(played(q) == (std::vector<int>{0, 1, 2, 3, 4, 8, 9, 12, 14}));
}

void random_note_and_slice() {
    auto p = song();
    fill(p, 0);
    for (int i = 0; i < 16; ++i) put(p, 0, i, FX_RNN, 0x05);
    Capture a, b; render(p, a, 0, nullptr, 8); render(p, b, 0, nullptr, 8);
    const auto n = a.notes(); const auto m = b.notes();
    assert(n.size() == 128 && m.size() == 128);
    std::set<int> seen; bool passesDiffer = false;
    for (size_t i = 0; i < n.size(); ++i) {
        assert(midi(n[i]) == midi(m[i]) && midi(n[i]) >= 55 && midi(n[i]) <= 65);
        seen.insert(midi(n[i]));
        if (i >= 16) passesDiffer = passesDiffer || midi(n[i]) != midi(n[i - 16]);
    }
    assert(seen.size() == 11 && passesDiffer);
    live_is_the_same(p, 0, 1);

    for (int i = 0; i < 16; ++i) put(p, 0, i, FX_RNN, 0x22);   // octaves
    Capture o; render(p, o, 0, nullptr, 8); seen.clear();
    for (const auto& e : o.notes()) seen.insert(midi(e));
    assert((seen == std::set<int>{36, 48, 60, 72, 84}));

    for (int i = 0; i < 16; ++i) put(p, 0, i, FX_RNN, 0x1C);   // the scale's notes, evenly
    p.scales[0].enabled = {1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1};
    Capture s0; render(p, s0, 0, nullptr, 16); seen.clear();
    for (const auto& e : s0.notes()) seen.insert(midi(e));
    assert((seen == std::set<int>{48, 50, 52, 53, 55, 57, 59, 60, 62, 64, 65, 67, 69, 71, 72}));

    auto q = song();
    fill(q, 0);
    for (int i = 0; i < 16; ++i) { put(q, 0, i, FX_RNS, i % 2 ? 0x25 : 0x52); put(q, 0, i, FX_SLI, 9, 2); }
    Capture s; render(q, s, 0, nullptr, 8); seen.clear();
    for (const auto& e : s.notes()) seen.insert(e.noteOn.slice);
    assert((seen == std::set<int>{2, 3, 4, 5}));
}

void repeat_down_the_column() {
    // Pan on rows 0-6: 40, +10 a row, held at 80 by RTO; row 5 has its own command and ends it.
    auto p = song();
    fill(p, 0);
    put(p, 0, 0, FX_PAN, 0x40, 1); put(p, 0, 0, FX_REP, 0x90, 2); put(p, 0, 0, FX_RTO, 0x68, 3);
    put(p, 0, 5, FX_PIT, 1, 2);
    Capture c; render(p, c);
    std::vector<int> pans;
    for (const auto& e : c.events) if (e.type == EV_CC && e.cc.param == CC_PAN && e.track == 0) pans.push_back(static_cast<int>(f32_from_bits(e.cc.valueBits) * 255 + 0.5f));
    const auto n = c.notes();
    std::vector<int> onNotes;
    for (const auto& e : n) onNotes.push_back(static_cast<int>(f32_from_bits(e.noteOn.panBits) * 255 + 0.5f));
    assert(onNotes.size() == 16);
    const int expected[] = {0x40, 0x50, 0x60, 0x68, 0x68};
    for (int i = 0; i < 5; ++i) assert(onNotes[i] == expected[i]);
    assert(onNotes[6] != 0x68);

    // The arithmetic alone: down to 00, up to the command's own ceiling, a held row still counts.
    const auto run = [](int fx, int value, int step, int rows, int heldRow = -1) {
        RepColumn rep[4]; std::vector<int> r;
        for (int i = 0; i < rows; ++i) {
            PhraseStep authored; if (i == 0) { step_set_fx(authored, 1, fx, value); step_set_fx(authored, 2, FX_REP, step); }
            PhraseStep s = i == heldRow ? PhraseStep{} : authored;
            repeat_columns(rep, authored, i != heldRow, s);
            r.push_back(step_fx_type(s, 2) == fx ? step_fx_value(s, 2) : -1);
        }
        return r;
    };
    assert((run(FX_VOLUME, 0x30, 0x70, 6) == std::vector<int>{-1, 0x20, 0x10, 0, 0, 0}));
    assert((run(FX_GRV, 0x7D, 0x81, 5) == std::vector<int>{-1, 0x7E, 0x7F, 0x7F, 0x7F}));
    assert((run(FX_VOLUME, 0x10, 0x81, 5, 2) == std::vector<int>{-1, 0x11, -1, 0x13, 0x14}));
    assert((run(FX_VOLUME, 0x10, 0x80, 3) == std::vector<int>{-1, 0x10, 0x10}));
    assert((run(FX_PRB, 0x10, 0x81, 3) == std::vector<int>{-1, -1, -1}));
    assert((run(FX_VOLUME, 0x10, 0x81, 3, 0) == std::vector<int>{-1, -1, -1}));

    // A TPO repeated reaches the tracks walked before it.
    auto q = song(2);
    fill(q, 0); fill(q, 1);
    put(q, 1, 0, FX_TPO, 60, 1); put(q, 1, 0, FX_REP, 0x80 + 30, 2); put(q, 1, 0, FX_RTO, 120, 3);
    Capture t; render(q, t);
    assert(t.frames(0) == t.frames(1));
    assert(t.frames(0)[1] == frames_per_step(60, RATE) && t.frames(0)[2] - t.frames(0)[1] == frames_per_step(90, RATE));
}

void track_speed_command() {
    auto p = song(2);
    fill(p, 0); fill(p, 1);
    Capture plain; render(p, plain);
    put(p, 0, 4, FX_SPD, 4); put(p, 0, 8, FX_SPD, 1); put(p, 0, 12, FX_SPD, 2);
    Capture c; assert(render(p, c) == 4 * ROW + 2 * ROW + 8 * ROW + 4 * ROW);
    int64_t at = 0;
    const auto f = c.frames(0);
    for (int i = 0; i < 16; ++i) { assert(f[i] == at); at += i < 4 || i >= 12 ? ROW : i < 8 ? ROW / 2 : ROW * 2; }
    assert(c.frames(1) == plain.frames(1));

    // An odd step length loses nothing: two rows at double speed are one row.
    auto q = song();
    q.tempo = 121; fill(q, 0); put(q, 0, 0, FX_SPD, 4);
    Capture o; render(q, o);
    const int64_t odd = frames_per_step(121, RATE);
    for (int i = 0; i < 16; i += 2) assert(o.frames()[i] == i / 2 * odd);
    // The retriggers of a row at half speed are its own twelve ticks.
    auto r = song(); note(r, 0, 0); put(r, 0, 0, FX_SPD, 1); put(r, 0, 0, FX_REPEAT, 0x06, 2);
    note(r, 0, 1);
    Capture h; render(r, h);
    assert(h.frames()[1] == ROW && h.frames()[2] == 2 * ROW);
    assert(track_speed(0) == 1 && track_speed(3) == 2 && track_speed(5) == 4 && track_speed(255) == 4);
}

void groove_everywhere() {
    auto p = song(3);
    for (int t = 0; t < 3; ++t) fill(p, t);
    p.grooves[2].steps[0] = 24; p.grooves[2].steps[1] = 0;
    put(p, 1, 4, FX_GGR, 2);
    Capture all; render(p, all);
    auto own = song(3);
    own.grooves = p.grooves;
    for (int t = 0; t < 3; ++t) { fill(own, t); put(own, t, 4, FX_GRV, 2); }
    Capture each; render(own, each);
    Capture none; render(song(3), none);
    for (int t = 0; t < 3; ++t) assert(all.frames(t) == each.frames(t));
    assert(all.frames(0)[5] - all.frames(0)[4] != ROW);
    // CLEAN keeps the groove it names; phrases whose draws hang on their number never merge.
    p.grooves[5].steps[0] = 24;
    clean_unused_inst(p);
    assert(p.grooves[2].steps[0] == 24 && p.grooves[5].steps[0] != 24);
    for (const int fx : {FX_RNN, FX_RNS, FX_EUC}) { Phrase h(0); step_set_fx(h.steps[0], 1, fx, 1); assert(!phrase_mergeable(h)); }
}

void song_jump() {
    // Track 1 cuts its phrase at row 8 (HOP) with SNG 81: rows 0 → 2, and track 0's bar is cut with it.
    auto p = song(2, 4);
    for (int r = 0; r < 4; ++r) { note(p, 8 * r, 0); note(p, 8 * r, 12); note(p, 8 * r + 1, 0); }
    put(p, 1, 2, FX_SNG, 0x81); put(p, 1, 8, FX_HOP, 0);
    assert(played(p, 3, 0) == (std::vector<int>{0, 8, 20, 24, 36}));
    assert(played(p, 3, 1) == (std::vector<int>{0, 8, 24}));
    live_is_the_same(p, 3, 2);
    Capture stem; const std::set<int> only{0}; render(p, stem, 3, &only);
    assert(stem.rows(0) == played(p, 3, 0));

    // Clamped to the song; a blank row goes on to the next one written.
    auto q = song(1, 6);
    for (int r = 0; r < 6; ++r) note(q, 8 * r, r);
    q.tracks[0].chainRefs[1] = -1;
    put(q, 0, 0, FX_SNG, 0x80);
    assert(played(q, 5) == (std::vector<int>{0, 18, 35, 52, 69}));
    put(q, 0, 0, FX_SNG, 0xFF);
    assert(played(q, 5) == (std::vector<int>{0, 21}));

    // Back: the song goes round for ever, an export stops there — unless a condition lets it through.
    auto b = song(1, 3);
    for (int r = 0; r < 3; ++r) note(b, 8 * r, r);
    put(b, 8, 0, FX_SNG, 0x7E);
    assert(played(b, 2) == (std::vector<int>{0, 17}));
    put(b, 8, 1, FX_NONE, 0); put(b, 8, 0, FX_NTH, 0x12, 2);
    assert(played(b, 2) == join({0, 17}, {32, 49, 66}));
    {
        auto live = song(1, 3);
        for (int r = 0; r < 3; ++r) note(live, 8 * r, r);
        put(live, 8, 0, FX_SNG, 0x7E);
        Capture c; MidiRouter router(&c); Sequencer seq(router, live, RATE);
        seq.set_clock(0); seq.playSong(0);
        for (int64_t now = 0; now < 90 * ROW; now += 997) { seq.set_clock(now); seq.updatePlaybackBuffer(); }
        const auto r = c.rows();
        assert(r.size() >= 6 && r[0] == 0 && r[1] == 17 && r[2] == 32 && r[3] == 49 && r[4] == 64 && r[5] == 81);
        // Outside SONG it does nothing.
        c.events.clear(); seq.stop(); seq.set_clock(0); seq.playPhrase(8, 0);
        for (int64_t now = 0; now < 40 * ROW; now += 997) { seq.set_clock(now); seq.updatePlaybackBuffer(); }
        assert(c.rows().size() >= 2 && c.rows()[1] - c.rows()[0] == 16);
    }

    // A track with nothing on the new row falls silent; one that had finished comes back.
    auto s = song(2, 4);
    for (int r = 0; r < 4; ++r) { fill(s, 8 * r); fill(s, 8 * r + 1); }
    s.tracks[0].chainRefs = {0, -1, -1, 24};
    s.tracks[1].chainRefs = {1, 9, 17, -1};
    put(s, 9, 0, FX_SNG, 0x81);
    Capture c; assert(render(s, c, 3) == 48 * ROW);
    assert(c.rows(0) == join(every(0, 16), every(32, 48)) && c.rows(1) == every(0, 32));
    bool off = false;
    for (const auto& e : c.events) off = off || (e.type == EV_NOTE_OFF && e.track == 1 && e.frame == 32 * ROW);
    assert(off);
}

// VSL's tics on the wire: 4/255 a tic from the note's own, over the row's end, and a retrigger starts where it is.
void volume_slide() {
    auto p = song();
    note(p, 0, 0); put(p, 0, 0, FX_VOLUME, 0x20); put(p, 0, 0, FX_VSL, 0x84, 2);
    put(p, 0, 1, FX_REPEAT, 0x06); put(p, 0, 2, FX_VSL, 0x80);
    Capture c; render(p, c);
    std::vector<int64_t> at; float last = 0;
    for (const auto& e : c.events)
        if (e.type == EV_CC && e.cc.param == CC_VOLUME && e.frame > 1) { at.push_back(e.frame); last = f32_from_bits(e.cc.valueBits); }
    assert(at.size() == 23 && at[0] == ROW / 12 && at.back() == 23 * (ROW / 12));
    for (size_t i = 1; i < at.size(); ++i) assert(at[i] - at[i - 1] == ROW / 12);
    assert(std::abs(last - (0x20 + 23 * 4) / 255.0f) < 1e-4f);
    live_is_the_same(p, 0, 1);

    auto q = song();   // a note command crosses once, one frame behind its note
    note(q, 0, 0); put(q, 0, 0, FX_ESU, 0x40); put(q, 0, 3, 0xB9, 0x90);
    Capture d; render(q, d);
    std::vector<std::pair<int, int64_t>> seen;
    for (const auto& e : d.events) if (e.type == EV_CC && is_note_cmd(e.cc.param)) seen.push_back({e.cc.param, e.frame});
    assert((seen == std::vector<std::pair<int, int64_t>>{{FX_ESU, 1}, {0xB9, 3 * ROW + 1}}) || (seen.size() == 2 && seen[1].second == 3 * ROW));
}

void save_load() {
    auto p = song(1, 2);
    fill(p, 0); fill(p, 8);
    for (const int fx : {FX_RNN, FX_RNS, FX_EUC, FX_REP, FX_RTO, FX_SPD, FX_GGR, FX_SNG, FX_VSL, FX_EAT, FX_EDC,
                         FX_ESU, FX_ERL, FX_MRT, FX_MKL, FX_SEN, FX_SLP, FX_M1A, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, FX_M8A}) {
        for (const int v : {0, 1, 0x80, 0xFF, -5, 99999, -2147483647}) {
            for (int slot = 1; slot <= 3; ++slot) for (int row : {0, 3, 7}) put(p, 0, row, slot == 1 && fx == FX_REP ? FX_VOLUME : fx, v, slot);
            auto q = parse_project(json::parse(serialize_project(p)));
            normalize_project(q);
            const auto& s = q.phrases[0].steps[3];
            assert(s.fx2Type == fx);
            if (v >= 0 && v <= effect_value_max(fx)) assert(s.fx2Value == v);
            Capture c; assert(render(q, c, 1) > 0);
            Capture d; render(q, d, 1);
            assert(c.events.size() == d.events.size());
        }
    }
}
}  // namespace

int main() {
    euclid();
    random_note_and_slice();
    repeat_down_the_column();
    track_speed_command();
    groove_everywhere();
    song_jump();
    volume_slide();
    save_load();
    std::cout << "phrase commands ok\n";
}
