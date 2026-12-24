// SPDX-License-Identifier: GPL-3.0-or-later
// ptsong-bundles-check: COLLECT as ZIP and opening a zip (specs/song-bundles.md): the zipped song renders
// bit for bit, reopening reuses the unpacked copy, hostile zips leave nothing behind, and the cache the
// recovery file names is never pruned.
#include "common/zip_file.h"
#include "songcore/host.h"
#include "ui/bundle.h"
#include "ui/project_actions.h"
#include "ui/std_filesystem.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using namespace songcore;
namespace fsys = std::filesystem;

namespace {

std::string slurp(const fsys::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

void spit(const fsys::path& p, const std::string& s) {
    fsys::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << s;
}

std::string render(SongcoreHost& host, const fsys::path& out) {
    host.sequencer().seed_rng(1234);
    assert(host.render_song_to_wav(out.generic_string()).ok);
    return slurp(out);
}

size_t cached(const fsys::path& home) {
    std::error_code ec;
    size_t n = 0;
    for (const auto& e : fsys::directory_iterator(home / ".cache" / "bundle", ec)) { (void)e; ++n; }
    return n;
}

std::string open(pt::ui::StdFileSystem& fs, const fsys::path& zip, std::string& song) {
    return pt::ui::open_bundle(fs, zip.generic_string(), song, [](float) { return true; });
}

// A zip of these names, each holding `body`; `edit` damages the bytes afterwards.
template <class Edit>
fsys::path make_zip(const fsys::path& dir, const std::string& name, const std::vector<std::string>& names,
                    const std::string& body, Edit edit) {
    spit(dir / "body", body);
    std::vector<pt::ZipSource> sources;
    for (const std::string& n : names) sources.push_back({n, (dir / "body").generic_string()});
    const fsys::path zip = dir / name;
    assert(pt::zip_write(zip.generic_string(), sources, {}));
    std::string bytes = slurp(zip);
    edit(bytes);
    spit(zip, bytes);
    return zip;
}

void same(std::string&) {}

}  // namespace

int main(int argc, char** argv) {
    const fsys::path dir = fsys::absolute(argc > 1 ? argv[1] : "bundles-out");
    fsys::remove_all(dir);
    const fsys::path from = dir / "from", to = dir / "to", zips = dir / "zips";
    fsys::create_directories(zips);

    // Make, COLLECT as ZIP.
    pt::ui::StdFileSystem fsFrom(from.generic_string()), fsTo(to.generic_string());
    fsys::create_directories(from / "Samples");
    fsys::copy_file(PT_TREE "/content/Samples/TrackWerk Lessons/clap.wav", from / "Samples" / "clap.wav");
    fsys::copy_file(PT_TREE "/tests/studio/fixtures/tone.sf2", from / "Samples" / "tone.sf2");
    std::string original;
    const std::string zip = fsFrom.songs_directory() + "/Mine.zip";
    {
        auto engine = std::make_unique<AudioEngine>();
        SongcoreHost host{engine.get(), 48000};
        host.new_project();
        host.edit_project().tempo = 240;
        assert(host.load_sample(0, (from / "Samples" / "clap.wav").generic_string()));
        assert(host.load_soundfont(1, (from / "Samples" / "tone.sf2").generic_string()));
        host.set_instrument_type(1, InstrumentType::SOUNDFONT);
        Project& p = host.edit_project();
        p.name = "Mine";
        p.phrases[0].steps[0].note = Note{0, 4};
        p.phrases[0].steps[8].note = Note{7, 4};
        p.phrases[0].steps[8].instrument = 1;
        p.chains[0].phraseRefs[0] = 0;
        p.tracks[0].chainRefs = {0};
        host.push_params();
        original = render(host, dir / "original.wav");
        assert(original.find_first_not_of('\0', 44) != std::string::npos);
        assert(pt::ui::zip_project(host, fsFrom, zip, {}).ok);
        assert(fsys::exists(zip));
        assert(!fsys::exists(from / ".cache" / "zipstage"));
    }

    // Open it somewhere that has none of the files.
    fsys::remove_all(from / "Samples");
    std::string song;
    assert(open(fsTo, zip, song).empty());
    assert(pt::ui::in_bundle_cache(song));
    {
        auto engine = std::make_unique<AudioEngine>();
        SongcoreHost host{engine.get(), 48000};
        const std::string songDir = fsTo.parent_path(song);
        assert(host.load_project_file(song, songDir));
        pt::ui::absolutize_bundle_media(host.edit_project(), fsTo, songDir);
        assert(pt::ui::uses_bundle_cache(host.project()));
        assert(render(host, dir / "opened.wav") == original);
    }

    // The same zip again: the same copy, a recording made into it still there.
    const fsys::path take = fsys::path(song).parent_path() / "samples" / "take.wav";
    spit(take, "x");
    std::string again;
    assert(open(fsTo, zip, again).empty() && again == song && fsys::exists(take));

    // Another zip replaces it, unless the recovery file names it.
    const fsys::path other = make_zip(zips, "other.zip", {"Other.twx"}, "{}", same);
    std::string otherSong;
    assert(open(fsTo, other, otherSong).empty() && otherSong != song);
    spit(fsTo.autosave_file_path(), "{\"sampleFilePath\":\"" + take.generic_string() + "\"}");
    pt::ui::prune_bundle_cache(fsTo, otherSong);
    assert(fsys::exists(take));
    fsys::remove(fsTo.autosave_file_path());
    pt::ui::prune_bundle_cache(fsTo, otherSong);
    assert(!fsys::exists(take) && fsys::exists(otherSong));
    fsys::remove_all(to / ".cache");

    // Refusals, each with nothing left behind.
    const auto refused = [&](const fsys::path& z, const std::string& why) {
        std::string s;
        const std::string got = open(fsTo, z, s);
        if (got != why) std::cerr << z.filename().string() << ": " << got << "\n";
        assert(got == why && cached(to) == 0);
    };
    refused(make_zip(zips, "escape.zip", {"Song.twx", "aa/x.wav"}, "x", [](std::string& b) {
        for (size_t at = b.find("aa/x.wav"); at != std::string::npos; at = b.find("aa/x.wav")) b.replace(at, 2, "..");
    }), "ZIP REFUSED: BAD FILE NAME");
    refused(make_zip(zips, "many.zip", std::vector<std::string>(4096, "a"), "", [](std::string& b) {
        const size_t end = b.size() - 22;   // the end record claims 5000
        b[end + 10] = static_cast<char>(5000 & 0xFF);
        b[end + 11] = static_cast<char>(5000 >> 8);
    }), "ZIP REFUSED: TOO MANY FILES");
    refused(make_zip(zips, "bomb.zip", {"Song.twx"}, "0123456789", [](std::string& b) {
        const size_t cd = b.find("PK\x01\x02");
        b[cd + 10] = 8;       // deflated…
        b[cd + 26] = 0x10;    // …into 1 MB from 10 bytes
    }), "ZIP REFUSED: UNPACKS TOO BIG");
    refused(make_zip(zips, "two.zip", {"a/One.twx", "b/Two.twx"}, "{}", same),
            "SEVERAL SONGS IN ZIP: UNPACK IT FIRST");
    refused(make_zip(zips, "none.zip", {"readme.txt"}, "x", same), "NO SONG IN ZIP");
    refused(make_zip(zips, "crc.zip", {"Song.twx"}, "{}", [](std::string& b) { b[b.find("{}")] = '['; }),
            "ZIP REFUSED: DAMAGED");

    std::cout << "song-bundles: ok\n";
}
