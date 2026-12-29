// The folder synth registry (folder_synth.h), from the list the build writes. A unit of its own, so the
// folders' headers never meet the Mutable firmware's macros in synth.cpp.
#include "folder_synth.h"

#include <cstdio>
#include "synth.h"
#include "synth_params.h"
#include "folder_synths.gen.h"

namespace studio {
namespace {
const folder_gen::Built* find(int model) {
    for (const auto& b : folder_gen::kBuilt)
        if (b.info && b.number == model) return &b;
    return nullptr;
}
// What a folder promises, checked once: a broken synth.h fails here, not in the audio thread.
bool usable(const FolderSynthInfo& i) {
    return i.name && i.macroCount >= 0 && i.macroCount <= 3 && i.controlCount >= 0 && i.controlCount <= kSynthParams &&
           (i.controlCount == 0 || i.controls) && i.shownControls >= 0 && i.shownControls <= i.controlCount &&
           i.presets && i.presetCount >= 1 && i.presetCount <= kMaxVariations && i.voiceBytes <= kFolderVoiceBytes &&
           i.voiceAlign <= 16 && i.construct;
}
}  // namespace

const FolderSynthInfo* folder_synth(int model) {
    if (model < kFirstFolderModel) return nullptr;
    const auto* b = find(model);
    if (!b) return nullptr;
    const FolderSynthInfo& i = b->info();
    return usable(i) ? &i : nullptr;
}

bool folder_registered(int model) {
    if (model < kFirstFolderModel) return false;
    for (int n : folder_gen::kRegistered)
        if (n == model) return true;
    return false;
}

int folder_built_count() {
    int n = 0;
    for (const auto& b : folder_gen::kBuilt)
        if (b.info && folder_synth(b.number)) ++n;
    return n;
}

int folder_built_model(int index) {
    // The index-th smallest built number; the list is short, so a plain count does.
    for (const auto& b : folder_gen::kBuilt) {
        if (!b.info || !folder_synth(b.number)) continue;
        int below = 0;
        for (const auto& o : folder_gen::kBuilt)
            if (o.info && folder_synth(o.number) && o.number < b.number) ++below;
        if (below == index) return b.number;
    }
    return -1;
}

namespace {
std::string g_root;
AssetReader g_asset = nullptr;
}
void set_data_root(const std::string& root) { g_root = root; }
const std::string& data_root() { return g_root; }
void set_asset_reader(AssetReader read) { g_asset = read; }

std::vector<std::uint8_t> read_sound(const std::string& file) {
    std::vector<std::uint8_t> b;
    if (std::FILE* f = std::fopen((g_root + "/Sounds/Built-in/" + file).c_str(), "rb")) {
        unsigned char chunk[65536];
        for (size_t n; (n = std::fread(chunk, 1, sizeof(chunk), f)) > 0 && b.size() <= (128u << 20);)
            b.insert(b.end(), chunk, chunk + n);   // 128 MiB: far larger than any real one
        std::fclose(f);
    }
    if (b.empty() && g_asset) b = g_asset("content/" + file);
    return b;
}

void load_user_files() {
    for (int i = 0, n = folder_built_count(); i < n; ++i) {   // folder_synth() calls info(), which reads data files
        const FolderSynthInfo* f = folder_synth(folder_built_model(i));
        if (!f || !f->rom) continue;
        RomReport report;
        f->rom->load(g_root + "/ROMS/" + f->rom->folder, report);
    }
}

const char* folder_missing(int model) {
    const FolderSynthInfo* f = folder_synth(model);
    if (!f) return nullptr;
    if (f->rom) return f->rom->ready() ? nullptr : "NEEDS YOUR ROM FILES IN THE ROMS FOLDER: SEE THE MANUAL";
    return f->missing ? f->missing() : nullptr;
}

bool folder_is_candidate(int model) {
    const auto* b = find(model);
    return b && b->candidate;
}

}  // namespace studio
