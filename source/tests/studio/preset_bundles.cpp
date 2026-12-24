// SPDX-License-Identifier: GPL-3.0-or-later
// ptpreset-bundles-check: a .ptiz plays bit for bit where the sample is gone, a second load reuses the
// unpacked file, and hostile ones change nothing (specs/preset-bundles.md).
#include "common/zip_file.h"
#include "songcore/host.h"
#include "ui/preset_bundle.h"
#include "ui/std_filesystem.h"

#include <cassert>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>

using namespace songcore;
namespace fsys = std::filesystem;

namespace {

std::string slurp(const fsys::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

size_t files_under(const fsys::path& dir) {
    size_t n = 0;
    std::error_code ec;
    for (const auto& e : fsys::recursive_directory_iterator(dir, ec)) n += e.is_regular_file();
    return n;
}

// The instrument played once by a fresh host.
struct Rig {
    std::unique_ptr<AudioEngine> engine = std::make_unique<AudioEngine>();
    SongcoreHost host{engine.get(), 48000};
    Rig() {
        host.new_project();
        host.edit_project().tempo = 240;
    }
    std::string render(const fsys::path& out) {
        Project& p = host.edit_project();
        p.phrases[0].steps[0].note = Note{0, 4};
        p.chains[0].phraseRefs[0] = 0;
        p.tracks[0].chainRefs = {0};
        host.push_params();
        host.sequencer().seed_rng(1234);
        assert(host.render_song_to_wav(out.generic_string()).ok);
        return slurp(out);
    }
};

}  // namespace

int main(int argc, char** argv) {
    const fsys::path dir = fsys::absolute(argc > 1 ? argv[1] : "preset-bundles-out");
    fsys::remove_all(dir);
    const fsys::path from = dir / "from", to = dir / "to";
    pt::ui::StdFileSystem fsFrom(from.generic_string()), fsTo(to.generic_string());
    fsys::create_directories(from / "Samples");

    for (const bool soundfont : {false, true}) {
        const fsys::path src = from / "Samples" / (soundfont ? "tone.sf2" : "clap.wav");
        fsys::copy_file(soundfont ? PT_TREE "/tests/studio/fixtures/tone.sf2"
                                  : PT_TREE "/content/Samples/TrackWerk Lessons/clap.wav", src);
        const std::string ptiz = fsFrom.instruments_directory() + (soundfont ? "/Tone.ptiz" : "/Clap.ptiz");
        std::string original;
        {
            Rig r;
            if (soundfont) {
                assert(r.host.load_soundfont(0, src.generic_string()));
                r.host.set_instrument_type(0, InstrumentType::SOUNDFONT);
            } else {
                assert(r.host.load_sample(0, src.generic_string()));
            }
            assert(pt::ui::preset_has_media(r.host.project().instruments[0]));
            original = r.render(dir / "original.wav");
            assert(original.find_first_not_of('\0', 44) != std::string::npos);
            assert(pt::ui::save_preset_bundle(r.host, fsFrom, 0, ptiz).empty());
        }
        fsys::remove(src);
        const std::string before = slurp(fsys::u8path(ptiz));
        const size_t      had    = files_under(to / "Samples");
        for (int load = 0; load < 2; ++load) {
            Rig r;
            assert(pt::ui::load_preset_bundle(r.host, fsTo, 0, ptiz).empty());
            assert(r.render(dir / "loaded.wav") == original);
            assert(files_under(to / "Samples") == had + 1);   // the second load reuses it
        }
        assert(slurp(fsys::u8path(ptiz)) == before);
        assert(!fsys::exists(to / ".cache" / "preset"));
    }

    // Refusals leave the instrument and the Samples folder alone.
    Rig r;
    const size_t had = files_under(to);
    const fsys::path bad = dir / "bad.ptiz";
    const auto refused = [&](std::vector<pt::ZipSource> sources, const std::string& pti, bool climb) {
        std::ofstream(dir / "preset.pti", std::ios::binary) << pti;
        std::ofstream(dir / "body", std::ios::binary) << "x";
        for (pt::ZipSource& s : sources) s.path = (dir / (s.name == "preset.pti" ? "preset.pti" : "body")).generic_string();
        assert(pt::zip_write(bad.generic_string(), sources, {}));
        if (climb) {   // zip_write is honest; damage the name afterwards
            std::string bytes = slurp(bad);
            for (size_t at; (at = bytes.find("samples/zz")) != std::string::npos;) bytes.replace(at, 10, "../../zzzz");
            std::ofstream(bad, std::ios::binary) << bytes;
        }
        assert(!pt::ui::load_preset_bundle(r.host, fsTo, 0, bad.generic_string()).empty());
        assert(!r.host.project().instruments[0].sampleFilePath);
        assert(files_under(to) == had);
    };
    const auto pti = [](const std::string& sample) {
        return "{\"instrument\":{\"sampleFilePath\":\"" + sample + "\"}}";
    };
    refused({{"preset.pti", ""}, {"samples/zz", ""}}, pti("samples/zz"), true);
    refused({{"preset.pti", ""}, {"samples/a", ""}}, pti((dir / "body").generic_string()), false);   // elsewhere
    refused({{"preset.pti", ""}, {"samples/a", ""}}, pti("samples/missing"), false);
    refused({{"preset.pti", ""}, {"samples/a", ""}}, "not json", false);
    refused({{"samples/a", ""}}, "", false);
    std::vector<pt::ZipSource> many{{"preset.pti", ""}};
    for (int i = 0; i < 16; ++i) many.push_back({"samples/" + std::to_string(i), ""});
    refused(many, pti("samples/0"), false);
    return 0;
}
