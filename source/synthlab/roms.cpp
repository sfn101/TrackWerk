#include "roms.h"

#include <filesystem>

namespace lab {

void Roms::start(const std::string& root) {
    join();
    std::vector<RomSynth> list;
    for (int i = 0; i < studio::folder_built_count(); ++i) {
        const int m = studio::folder_built_model(i);
        const auto* f = studio::folder_synth(m);
        if (!f || !f->rom) continue;
        RomSynth r;
        r.model = m;
        r.info = f;
        r.dir = root + "/" + f->rom->folder;
        std::error_code ec;
        std::filesystem::create_directories(studio::rom::path(r.dir), ec);   // where to drop the files
        list.push_back(std::move(r));
    }
    {
        std::lock_guard<std::mutex> l(m_);
        root_ = root;
        synths_ = list;
    }
    worker_ = std::thread([this, list] {
        for (const RomSynth& r : list) {
            studio::RomReport rep;
            r.info->rom->load(r.dir, rep);
            std::lock_guard<std::mutex> l(m_);
            for (RomSynth& s : synths_)
                if (s.model == r.model && s.dir == r.dir) { s.report = rep; s.loading = false; }
        }
    });
}

std::string Roms::message(int model) const {
    const auto* f = studio::folder_synth(model);
    if (!f || !f->rom || f->rom->ready()) return "";
    std::lock_guard<std::mutex> l(m_);
    for (const RomSynth& s : synths_)
        if (s.model == model) return s.loading ? "ROM loading..." : s.report.error;
    return "ROM missing";
}

}  // namespace lab
