#pragma once

// Studio > RECORD > LOOP RENDER (specs/render-and-files.md §1): the song from a row, exactly N bars,
// with what still rings past the end added onto the start, as a WAV in Samples/Loops/.

#include <functional>
#include <string>

#include "songcore/host.h"
#include "ui/filesystem.h"

namespace pt::ui {

struct LoopRender {
    std::string message;   // why not, when `path` is empty
    std::string path;
};

// The next LOOP RENDER length after `bars`, stepping through 1 2 4 8 16 32.
int step_loop_bars(int bars, int direction);

// Rows [startRow, endRow] repeat until they fill the bars; endRow < 0 = to the end of startRow's
// section. Synchronous: the caller pauses the audio first.
LoopRender render_loop(songcore::SongcoreHost& host, FileSystem& fs, int startRow, int endRow, int bars,
                       const std::function<void(float)>& progress = nullptr);

}  // namespace pt::ui
