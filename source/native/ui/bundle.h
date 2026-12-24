#pragma once

// Song bundles (specs/song-bundles.md): a .zip opened from LOAD is unpacked into ".cache/bundle/<id>/" and
// the song plays from there until its first SAVE makes a normal song folder.

#include <functional>
#include <string>

#include "songcore/model.h"

namespace pt::ui {

class FileSystem;

bool in_bundle_cache(const std::string& path);
bool uses_bundle_cache(const songcore::Project& project);   // any sample or SoundFont still in it

// Unpacks the zip, or reuses the copy of the same content. "" and `songPath` set, or the status line;
// a refused zip leaves nothing behind.
std::string open_bundle(FileSystem& fs, const std::string& zip, std::string& songPath,
                        const std::function<bool(float)>& progress);

// The loaded song's relative media paths become absolute, so SAVE, COLLECT and the recovery file find them.
void absolutize_bundle_media(songcore::Project& project, FileSystem& fs, const std::string& songDir);

// One cache at most: removes every other one, except one the recovery file still names.
void prune_bundle_cache(FileSystem& fs, const std::string& songPath);

}  // namespace pt::ui
