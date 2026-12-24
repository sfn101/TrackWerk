// SPDX-License-Identifier: GPL-3.0-or-later
// ptclean-dups-check: PROJECT > COMPACT > DUPS (specs/clean-dups.md): what merges, what stays, undo, and
// that the song renders bit for bit the same.
#include "songcore/host.h"
#include "songcore/project_ops.h"
#include "ui/sequence_history.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>

using namespace songcore;
namespace fsys = std::filesystem;

namespace {

PhraseStep note(int pitch, int fx = 0, int value = 0) {
    PhraseStep s;
    s.note = Note{pitch, 4};
    s.fx1Type = fx;
    s.fx1Value = value;
    return s;
}

// Phrases 0-2 identical; 3, 4 identical with CHA / CHD / HOP; 5, 6 identical with PRB; 7, 8 with NTH.
// Chains 0, 1 name copies of one another, as do 2, 3 (transposed); 4 is 2 untransposed. Played on two tracks.
void build(Project& p) {
    p.tempo = 240;
    for (int i : {0, 1, 2}) {
        p.phrases[i].steps[0] = note(0);
        p.phrases[i].steps[4] = note(4, songcore::FX_CHD, 0x01);
        p.phrases[i].steps[8] = note(7, songcore::FX_RNL, 0x40);
    }
    for (int i : {3, 4}) {
        p.phrases[i].steps[0] = note(2, songcore::FX_CHA, 0x80);
        p.phrases[i].steps[4] = note(5);
        p.phrases[i].steps[8] = note(9, songcore::FX_HOP, 0x00);
    }
    for (int i : {5, 6}) p.phrases[i].steps[0] = note(0, songcore::FX_PRB, 0x80);
    for (int i : {7, 8}) p.phrases[i].steps[0] = note(7, songcore::FX_NTH, 0x12);

    const int rows[5][5] = {{0, 3, 5, 7, -1}, {1, 4, 5, 7, -1}, {2, 4, 6, 8, -1}, {2, 4, 6, 8, -1}, {2, 4, 6, 8, -1}};
    for (int c = 0; c < 5; ++c)
        for (int r = 0; r < 5; ++r) p.chains[c].phraseRefs[r] = rows[c][r];
    for (int r = 0; r < 4; ++r) p.chains[2].transposeValues[r] = p.chains[3].transposeValues[r] = 5;
    p.tracks[0].chainRefs = {0, 1, 2, 3, 0, 1};
    p.tracks[1].chainRefs = {1, 0, 3, 2, 4};
}

std::string render(bool merge, const fsys::path& out) {
    auto engine = std::make_unique<AudioEngine>();
    SongcoreHost host{engine.get(), 48000};
    host.new_project();
    Project& p = host.edit_project();
    assert(host.load_sample(0, PT_TREE "/content/Samples/TrackWerk Lessons/clap.wav"));
    build(p);
    if (merge) {
        const DupCounts n = merge_duplicates(p);
        assert(n.phrases == 3);   // 1, 2 → 0 and 4 → 3; PRB and NTH keep theirs
        assert(n.chains == 2);    // 1 → 0 and 3 → 2; 4 differs only by transpose
    }
    host.sequencer().seed_rng(1234);
    assert(host.render_song_to_wav(out.string()).ok);
    std::ifstream in(out, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

}  // namespace

int main(int argc, char** argv) {
    const fsys::path dir = argc > 1 ? argv[1] : "clean-dups-out";
    fsys::create_directories(dir);

    // Three copies report two merged; a factory phrase or chain is not a duplicate.
    Project p = make_default_project();
    assert(merge_duplicates(p).phrases == 0 && merge_duplicates(p).chains == 0);
    for (int i : {10, 20, 30}) p.phrases[i].steps[3] = note(1);
    p.chains[0].phraseRefs[0] = 20;
    p.chains[0].transposeValues[0] = 3;
    // The phrase open on screen is left out.
    Project kept = p;
    assert(merge_duplicates(kept, 30).phrases == 1 && !same_steps(kept.phrases[30], kept.phrases[20]));
    assert(merge_duplicates(p).phrases == 2);
    assert(p.chains[0].phraseRefs[0] == 10 && p.chains[0].transposeValues[0] == 3);

    // Undo restores the exact grid, chains and phrases; redo merges again.
    Project u = make_default_project();
    build(u);
    const auto before = pt::ui::SequenceHistory::take(u, -1);
    pt::ui::SequenceHistory history;
    merge_duplicates(u);
    const Project merged = u;
    history.record(before, u);
    assert(history.apply(u, false) == pt::ui::SequenceHistory::Result::DONE);
    for (size_t t = 0; t < u.tracks.size(); ++t) assert(u.tracks[t].chainRefs == before.grid[t]);
    for (size_t i = 0; i < u.phrases.size(); ++i) assert(same_steps(u.phrases[i], before.phrases[i]));
    for (size_t i = 0; i < u.chains.size(); ++i) assert(u.chains[i].phraseRefs == before.chains[i].phraseRefs);
    assert(history.apply(u, true) == pt::ui::SequenceHistory::Result::DONE);
    for (size_t i = 0; i < u.chains.size(); ++i) assert(u.chains[i].phraseRefs == merged.chains[i].phraseRefs);

    const std::string a = render(false, dir / "before.wav");
    const std::string b = render(true, dir / "after.wav");
    assert(a.size() > 100000 && a.find_first_not_of('\0', 44) != std::string::npos);
    assert(a == b);
    std::cout << "clean-dups: ok\n";
}
