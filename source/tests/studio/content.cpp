// ptcontent-check: the demo songs and sample packs that ship with the app (native/ui/bundled_content.h)
// land once, never over a user's file, and never outside Projects/ and Samples/.
#include "songcore/engine_setup.h"
#include "songcore/project_io.h"
#include "ui/bundled_content.h"
#include "ui/std_filesystem.h"

#include <algorithm>
#include <cassert>
#include <filesystem>
#include <iostream>
#include <string>

#ifndef PT_TREE
#error "PT_TREE must name the source tree (for content/)"
#endif

using namespace pt::ui;
namespace fsys = std::filesystem;

int main(int argc, char** argv) {
    if (argc != 2 || fsys::exists(argv[1])) {
        std::cerr << "usage: ptcontent-check <new run directory>\n";
        return 2;
    }
    const fsys::path dir = argv[1];
    fsys::create_directories(dir);

    // ── The bundled content: the demo songs and the lessons' samples land once, never over a user's file ──
    {
        StdFileSystem data((dir / "content-home").string());
        const fsys::path content = fsys::path(PT_TREE) / "content";
        auto read = [&](const std::string& rel, std::string& out) { return data.read_file((content / rel).string(), out); };
        std::string manifest;
        assert(read("MANIFEST.txt", manifest));
        const int files = static_cast<int>(std::count(manifest.begin(), manifest.end(), '\n')) - 1;
        int seen = 0;
        assert(seed_bundled_content(data, seen, read) == files && seen >= 1);
        assert(seed_bundled_content(data, seen, read) == 0);   // once per version
        {   // A refused file (no storage granted yet) leaves the version unseen, so the next try fills the gap.
            StdFileSystem late((dir / "content-late").string());
            auto refuse = [&](const std::string& rel, std::string& out) {
                return rel.find("SUNSET-DRIVE.ptp") == std::string::npos && read(rel, out);
            };
            int lateSeen = 0;
            assert(seed_bundled_content(late, lateSeen, refuse) == files - 1 && lateSeen == 0);
            assert(seed_bundled_content(late, lateSeen, read) == 1 && lateSeen >= 1);
        }
        const std::string demo = data.projects_directory() + "/Demos/SUNSET-DRIVE.ptp";
        assert(data.write_file(demo, "mine"));
        seen = 0;
        assert(seed_bundled_content(data, seen, read) == 0);   // all there: nothing written
        std::string kept;
        assert(data.read_file(demo, kept) && kept == "mine");   // never over the user's file
        // Gymno Flip ships in a folder of its own with its own samples beside it (never the lessons' copies), and
        // its piano carries the song's chop points: a WAV's cue points replace a song's slice markers on load.
        const std::string demoDir = data.projects_directory() + "/Demos/Gymno Flip";
        std::string song;
        assert(data.read_file(demoDir + "/GYMNO-FLIP.ptp", song));
        const songcore::Project gymno = songcore::parse_project(songcore::json::parse(song));
        int samples = 0, chopped = 0;
        for (const auto& ins : gymno.instruments) {
            if (!ins.sampleFilePath || ins.sampleFilePath->rfind("/@mutable/", 0) == 0) continue;
            assert(ins.sampleFilePath->find('/') == std::string::npos);   // a bare name: found beside the song
            const std::string file = demoDir + "/" + *ins.sampleFilePath;
            assert(fsys::exists(file));
            if (!ins.sliceMarkers.empty()) {
                assert(songcore::read_cue_markers(file) == ins.sliceMarkers);
                ++chopped;
            }
            ++samples;
        }
        assert(samples >= 9 && chopped == 2);   // the chords and the hook both play the chopped piano
        // A damaged manifest cannot write outside Projects/ and Samples/.
        StdFileSystem other((dir / "content-evil").string());
        auto evil = [&](const std::string& rel, std::string& out) {
            out = rel == "MANIFEST.txt" ? "version 5\nProjects/../escape.txt\nRenders/x/y.txt\nSamples/a/b/c/d.wav\nSamples/a/b/c.wav\nProjects/ok/fine.txt\n" : "x";
            return true;
        };
        seen = 0;
        assert(seed_bundled_content(other, seen, evil) == 2 && seen == 5);   // two folders deep at most
        assert(!fsys::exists(dir / "escape.txt") && !fsys::exists(dir / "content-evil" / "escape.txt"));
    }

    std::cout << "content check passed: demos and samples land once, the user's files kept, Gymno Flip complete\n";
    return 0;
}
