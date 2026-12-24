#include "ui/file_cleanup.h"

#include <cctype>
#include <set>

#include "songcore/host.h"
#include "songcore/project_io.h"
#include "ui/trash.h"

namespace pt::ui {
namespace {

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool ends_with(const std::string& s, const char* end) {
    const std::string e(end);
    return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0;
}

// Every string in the file, by its last path component: whatever folder, slash or case a reference
// is written with, a file of that name counts as used.
void collect_names(const songcore::json& j, std::set<std::string>& names) {
    if (j.is_string()) {
        const std::string& s = j.get_ref<const std::string&>();
        names.insert(lower(s.substr(s.find_last_of("/\\") + 1)));
    } else if (j.is_structured()) {
        for (const auto& v : j) collect_names(v, names);
    }
}

enum class Kind { SONG, OLD_SONG, PRESET };

bool read_references(FileSystem& fs, const std::string& path, Kind kind, std::set<std::string>& names) {
    std::string blob;
    if (!fs.read_file(path, blob)) return false;
    const songcore::json j = songcore::json::parse(blob, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return false;
    if (kind == Kind::OLD_SONG) {
        // Another TrackWerk's .ptp in the same folder: its version numbers are not ours, its samples are in use.
    } else if (kind == Kind::PRESET) {
        songcore::InstrumentPreset ip;
        if (!songcore::parse_instrument_preset_checked(blob, ip)) return false;
    } else if (songcore::check_format(j, songcore::SONG_FORMAT) != songcore::FormatCheck::OK) {
        return false;   // a newer TrackWerk's song may name files in ways this one cannot see
    } else if (!songcore::project_damages(j).empty()) {
        return false;
    }
    collect_names(j, names);
    return true;
}

bool is_audio(const std::string& name) {
    for (const char* ext : {".wav", ".aif", ".aiff", ".flac", ".mp3", ".ogg", ".sf2", ".sf3"})
        if (ends_with(name, ext)) return true;
    return false;
}

}  // namespace

CleanupScan scan_unused_files(FileSystem& fs, const songcore::Project& open, const std::string& songPath,
                              const std::vector<std::string>& keep,
                              const std::function<void(float)>& progress) {
    CleanupScan out;
    const std::string home = home_directory(fs);
    const std::string trash = home + "/.trash";

    // Every song and preset anywhere in the home: subfolders, collected songs, the bundle cache.
    struct Source { std::string path; Kind kind; };
    std::vector<Source> sources;
    for (const FileInfo& f : walk_files(fs, home)) {
        if (path_inside(trash, f.path)) continue;
        const std::string name = lower(f.name);
        if (ends_with(name, ".pti")) sources.push_back({f.path, Kind::PRESET});
        else if (ends_with(name, ".ptp")) sources.push_back({f.path, Kind::OLD_SONG});
        else if (ends_with(name, ".twx") || ends_with(name, ".twx.bak")) sources.push_back({f.path, Kind::SONG});
    }
    // The boot files may sit outside the home, under any name.
    for (const std::string& path : {fs.autosave_file_path(), fs.template_project_path()})
        if (fs.file_exists(path)) sources.push_back({path, Kind::SONG});

    std::set<std::string> used;
    for (size_t i = 0; i < sources.size(); ++i) {
        if (!read_references(fs, sources[i].path, sources[i].kind, used)) {
            out.failed = sources[i].path.substr(sources[i].path.find_last_of("/\\") + 1);
            return out;
        }
        if (progress) progress(static_cast<float>(i + 1) / static_cast<float>(sources.size()));
    }
    // The open song, saved or not.
    const songcore::json now = songcore::json::parse(songcore::serialize_project(open), nullptr, false);
    if (now.is_discarded()) { out.failed = "THE OPEN SONG"; return out; }
    collect_names(now, used);
    for (const std::string& path : keep)
        if (!path.empty()) used.insert(lower(path.substr(path.find_last_of("/\\") + 1)));

    std::vector<std::string> folders = {fs.samples_directory() + "/Recordings", home + "/Recordings",
                                        fs.resampled_directory(), fs.samples_directory() + "/Loops"};
    // The open song's own folder, `Songs/<name>/`.
    if (path_inside(fs.songs_directory(), songPath)) {
        const std::string own = fs.parent_path(songPath);
        if (path_inside(fs.songs_directory(), own)) folders.push_back(own);
    }

    std::set<std::string> seen;
    for (const std::string& folder : folders) {
        if (!path_inside(home, folder)) continue;
        for (const FileInfo& f : walk_files(fs, folder)) {
            const std::string name = lower(f.name);
            if (name.empty() || name[0] == '.' || !is_audio(name) || used.count(name) || path_inside(trash, f.path))
                continue;
            if (!seen.insert(compare_path(f.path)).second) continue;
            out.unused.push_back(f.path);
            out.bytes += f.size;
        }
    }
    return out;
}

}  // namespace pt::ui
