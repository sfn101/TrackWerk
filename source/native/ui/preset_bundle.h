#pragma once

// Presets that carry their sample (specs/preset-bundles.md): a .ptiz is a zip of "preset.pti" and
// "samples/<file>". Loading unpacks the sample to Samples/Presets/; the .ptiz is never changed.

#include <string>

#include "songcore/model.h"

namespace songcore { class SongcoreHost; }

namespace pt::ui {

class FileSystem;

// The instrument plays a sample or SoundFont file that another machine would not have.
bool preset_has_media(const songcore::Instrument& ins);

// "" or the status line. A failure leaves an older file of that name as it was.
std::string save_preset_bundle(const songcore::SongcoreHost& host, FileSystem& fs, int id, const std::string& path);

// "" or the status line. A refused file leaves the instrument and the Samples folder as they were.
std::string load_preset_bundle(songcore::SongcoreHost& host, FileSystem& fs, int id, const std::string& path);

}  // namespace pt::ui
