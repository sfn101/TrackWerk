// SPDX-License-Identifier: GPL-3.0-or-later
// ptrender-and-files-check: COMPACT > FILES never takes a file that might be in use, the trash never
// overwrites, and a loop render is exactly N bars with its tail on the start (specs/render-and-files.md).
#include "songcore/host.h"
#include "songcore/project_io.h"
#include "ui/file_cleanup.h"
#include "ui/loop_render.h"
#include "ui/std_filesystem.h"
#include "ui/trash.h"

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using namespace songcore;
namespace fsys = std::filesystem;

namespace {

void put(const fsys::path& p, const std::string& data) {
    fsys::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << data;
}
std::string slurp(const fsys::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
std::string song_naming(const std::string& sample) {
    Project p = make_default_project();
    p.instruments[0].sampleFilePath = sample;
    return serialize_project(p);
}
bool listed(const pt::ui::CleanupScan& s, const std::string& name) {
    return std::any_of(s.unused.begin(), s.unused.end(), [&](const std::string& p) {
        return fsys::u8path(p).filename().u8string() == name;
    });
}

void cleaning(const fsys::path& dir) {
    const fsys::path home = dir / "home";
    pt::ui::StdFileSystem fs(home.generic_string());
    const fsys::path rec = home / "Samples" / "Recordings";
    for (const char* name : {"sub.wav", "preset.wav", "auto.wav", "open.wav", "kept.wav", "old.wav", "unused.wav"})
        put(rec / name, "x");
    put(home / "Samples" / "Loops" / "loop.wav", "xx");
    put(home / "Recordings" / "take.wav", "xxx");
    put(home / "Samples" / "mine.wav", "x");                 // outside the named folders
    put(dir / "outside.wav", "x");                           // outside the home
    put(home / "Songs" / "Coll" / "own.wav", "x");           // a collected song's sample
    put(home / "Songs" / "Coll" / "spare.wav", "x");         // and one it no longer names
    // Another case and the other slash, from a song in a subfolder.
    put(home / "Songs" / "deep" / "er" / "a.twx", song_naming("..\\..\\Samples\\Recordings\\SUB.WAV"));
    put(home / "Songs" / "Coll" / "Coll.twx", song_naming("own.wav"));
    put(home / "Songs" / "b.twx.bak", song_naming("C:/elsewhere/old.wav"));
    InstrumentPreset ip;
    ip.instrument.sampleFilePath = (rec / "preset.wav").generic_string();
    put(home / "Instruments" / "p.pti", serialize_instrument_preset(ip));
    put(fsys::u8path(fs.autosave_file_path()), song_naming((rec / "auto.wav").generic_string()));

    Project open = make_default_project();   // unsaved: only in memory
    open.instruments[3].sampleFilePath = (rec / "open.wav").generic_string();
    const std::vector<std::string> keep = {(rec / "kept.wav").generic_string()};
    const std::string songPath = (home / "Songs" / "Coll" / "Coll.twx").generic_string();

    pt::ui::CleanupScan scan = pt::ui::scan_unused_files(fs, open, songPath, keep);
    assert(scan.failed.empty());
    for (const char* name : {"sub.wav", "preset.wav", "auto.wav", "open.wav", "kept.wav", "old.wav", "own.wav",
                             "mine.wav", "outside.wav"})
        assert(!listed(scan, name));
    for (const char* name : {"unused.wav", "loop.wav", "take.wav", "spare.wav"}) assert(listed(scan, name));
    assert(scan.unused.size() == 4 && scan.bytes == 7);

    // An old .ptp with a higher version number does not block the scan, and what it names is in use.
    put(home / "Songs" / "old.ptp", "{\"version\":3,\"instruments\":[{\"sampleFilePath\":\"x/unused.wav\"}]}");
    scan = pt::ui::scan_unused_files(fs, open, songPath, keep);
    assert(scan.failed.empty() && !listed(scan, "unused.wav") && scan.unused.size() == 3);
    fsys::remove(home / "Songs" / "old.ptp");

    // One song or preset that cannot be read: nothing at all.
    for (const auto& [file, text] : std::vector<std::pair<fsys::path, std::string>>{
             {home / "Songs" / "deep" / "bad.twx", "{ not json"},
             {home / "Songs" / "new.twx", "{\"version\":999}"},
             {home / "Instruments" / "bad.pti", "nonsense"}}) {
        put(file, text);
        scan = pt::ui::scan_unused_files(fs, open, songPath, keep);
        assert(scan.failed == file.filename().u8string() && scan.unused.empty());
        fsys::remove(file);
    }
}

void trash(const fsys::path& dir) {
    const fsys::path home = dir / "home";
    pt::ui::StdFileSystem fs(home.generic_string());
    const fsys::path a = home / "Samples" / "a.wav";
    const int64_t now = 1800000000;

    // The same name twice in the same second: two items, neither overwritten.
    put(a, "one");
    assert(pt::ui::move_to_trash(fs, a.generic_string(), now));
    put(a, "two");
    assert(pt::ui::move_to_trash(fs, a.generic_string(), now));
    auto items = pt::ui::list_trash(fs);
    assert(items.size() == 2 && !fsys::exists(a));
    assert(slurp(fsys::u8path(items[0].path)) != slurp(fsys::u8path(items[1].path)));

    // Restore over a taken place takes `_2`.
    put(a, "three");
    for (const auto& item : items) {
        const std::string to = pt::ui::restore_trash(fs, item);
        assert(!to.empty() && to != a.generic_string());
    }
    assert(slurp(a) == "three" && pt::ui::list_trash(fs).empty());
    assert(slurp(home / "Samples" / "a_2.wav") != slurp(home / "Samples" / "a_3.wav"));

    // A folder goes and comes back whole.
    put(home / "Songs" / "S" / "x.wav", "bytes");
    assert(pt::ui::trash_or_delete(fs, (home / "Songs" / "S").generic_string(), now));
    items = pt::ui::list_trash(fs);
    assert(items.size() == 1 && items[0].files == 1 && items[0].size == 5);
    assert(!pt::ui::restore_trash(fs, items[0]).empty() && slurp(home / "Songs" / "S" / "x.wav") == "bytes");

    // The home itself, and anything outside it, is never moved; nothing outside `.trash` is emptied.
    put(dir / "out.wav", "x");
    assert(!pt::ui::move_to_trash(fs, home.generic_string(), now));
    assert(!pt::ui::move_to_trash(fs, (dir / "out.wav").generic_string(), now));
    assert(!pt::ui::move_to_trash(fs, (home / ".." / "out.wav").generic_string(), now));
    assert(!pt::ui::delete_trash_item(fs, {home.generic_string(), "", "", 0, 0, 0}));
    assert(fsys::exists(dir / "out.wav") && fsys::exists(a));

    // 30 days: the old one goes, the young one stays.
    assert(pt::ui::move_to_trash(fs, a.generic_string(), now - 31 * 86400));
    assert(pt::ui::move_to_trash(fs, (home / "Samples" / "a_2.wav").generic_string(), now - 29 * 86400));
    assert(pt::ui::purge_trash(fs, now) == 1 && pt::ui::list_trash(fs).size() == 1);
}

uint32_t le32(const std::string& s, size_t at) {
    uint32_t v = 0;
    for (int i = 3; i >= 0; --i) v = v << 8 | static_cast<unsigned char>(s[at + i]);
    return v;
}
int sample(const std::string& wav, size_t i) {
    return static_cast<int16_t>(static_cast<unsigned char>(wav[44 + i * 2]) |
                                static_cast<unsigned char>(wav[45 + i * 2]) << 8);
}

void loop(const fsys::path& dir) {
    pt::ui::StdFileSystem fs((dir / "home").generic_string());
    const auto render = [&](int bars, bool onlyLast = false) {
        auto engine = std::make_unique<AudioEngine>();
        SongcoreHost host{engine.get(), 48000};
        host.new_project();
        Project& p = host.edit_project();
        p.tempo = 240;   // a bar = 48000 frames
        assert(host.load_sample(0, PT_TREE "/content/Samples/TrackWerk Lessons/clap.wav"));
        if (onlyLast) p.instruments[0].reverbSend = 0xFF;
        else p.phrases[0].steps[0].note = Note{0, 4};
        p.phrases[0].steps[15].note = Note{0, 4};   // rings past the end of the bar
        p.chains[0].phraseRefs[0] = 0;
        p.tracks[0].chainRefs = {0};
        host.push_params();
        host.sequencer().seed_rng(1234);
        const pt::ui::LoopRender r = pt::ui::render_loop(host, fs, 0, -1, bars);
        assert(!r.path.empty());
        const std::string wav = slurp(fsys::u8path(r.path));
        const uint32_t frames = static_cast<uint32_t>(bars) * 48000u;
        assert(le32(wav, 40) == frames * 4 && wav.size() == 44 + frames * 4 + 68);
        const size_t smpl = 44 + frames * 4;
        assert(wav.compare(smpl, 4, "smpl") == 0 && le32(wav, smpl + 8 + 44) == 0 &&
               le32(wav, smpl + 8 + 48) == frames - 1);
        return wav;
    };
    // A note on the last step only: what it leaves ringing (reverb) is all the start of the loop holds.
    const std::string rung = render(1, true);
    long long start = 0;
    for (size_t k = 0; k < 24000 * 2; ++k) start += std::abs(sample(rung, k));
    assert(start > 0);
    // And a longer loop's inside bar hears the bar before it, as the one-bar loop's start must.
    const std::string one = render(1), two = render(2);
    long long off = 0, loud = 0;
    for (size_t k = 0; k < 24000 * 2; ++k) {
        off += std::abs(sample(one, k) - sample(two, 48000 * 2 + k));
        loud += std::abs(sample(one, k));
    }
    assert(loud > 0 && off < loud / 20);
}

}  // namespace

int main(int argc, char** argv) {
    const fsys::path dir = fsys::absolute(argc > 1 ? argv[1] : "render-and-files-out");
    fsys::remove_all(dir);
    cleaning(dir / "clean");
    trash(dir / "trash");
    loop(dir / "loop");
    std::puts("render-and-files: PASS");
    return 0;
}
