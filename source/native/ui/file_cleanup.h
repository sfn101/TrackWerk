#pragma once

// PROJECT > COMPACT > FILES (specs/render-and-files.md §2): the audio files nothing plays. It only
// reports; the caller moves them with `move_to_trash`. ⚠️ Anything uncertain counts as used, and one
// song or preset that cannot be read reports nothing at all.

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "songcore/model.h"
#include "ui/filesystem.h"

namespace pt::ui {

struct CleanupScan {
    std::string              failed;   // a file that could not be read; non-empty = `unused` is empty
    std::vector<std::string> unused;
    int64_t                  bytes = 0;
};

// `open` is the song in memory, `songPath` its file ("" = never saved), `keep` other files in hand.
CleanupScan scan_unused_files(FileSystem& fs, const songcore::Project& open, const std::string& songPath,
                              const std::vector<std::string>& keep,
                              const std::function<void(float)>& progress = nullptr);

}  // namespace pt::ui
