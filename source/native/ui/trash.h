#pragma once

// The trash (specs/render-and-files.md §3): a browser delete moves into `.trash/` in the TrackWerk
// home instead of deleting. One folder per deletion: `.trash/<seconds>_<n>/from` (the path relative
// to the home) and `.trash/<seconds>_<n>/item/<name>`. Only empty, delete-forever and the 30-day
// purge delete, and only inside `.trash`.

#include <cstdint>
#include <string>
#include <vector>

#include "ui/filesystem.h"

namespace pt::ui {

// A path for comparing: forward slashes, no trailing one, lower-case on Windows.
std::string compare_path(std::string path);
// Strictly inside `root` (never `root` itself), with no "." or ".." on the way.
bool path_inside(const std::string& root, const std::string& path);
// The TrackWerk folder itself.
std::string home_directory(FileSystem& fs);
std::string size_label(int64_t bytes);
// Every file under `folder` (or `folder` itself if it is one), hidden ones included.
std::vector<FileInfo> walk_files(FileSystem& fs, const std::string& folder, int depth = 16);

struct TrashItem {
    std::string batch;      // `.trash/<seconds>_<n>`
    std::string path;       // what was deleted, inside the batch
    std::string rel;        // where it was, relative to the home
    int64_t     when  = 0;  // seconds since 1970; 0 = unknown
    int         files = 0;
    int64_t     size  = 0;
};

// Inside the home and not the trash itself: a delete here can be undone.
bool trash_takes(FileSystem& fs, const std::string& path);
bool move_to_trash(FileSystem& fs, const std::string& path, int64_t now);
// The browser's delete: to the trash when it takes the path, deleted as before when not (outside the
// home, or already in the trash).
bool trash_or_delete(FileSystem& fs, const std::string& path, int64_t now);

// Newest first.
std::vector<TrashItem> list_trash(FileSystem& fs);
// Where it went, "" if it could not. A taken place gets `_2`, `_3`…; nothing is overwritten.
std::string restore_trash(FileSystem& fs, const TrashItem& item);
bool delete_trash_item(FileSystem& fs, const TrashItem& item);
// Items older than 30 days; how many went.
int purge_trash(FileSystem& fs, int64_t now);

}  // namespace pt::ui
