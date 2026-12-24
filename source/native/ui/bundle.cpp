#include "bundle.h"

#include <algorithm>
#include <filesystem>

#include "common/zip_file.h"
#include "songcore/media_path.h"
#include "ui/filesystem.h"

namespace pt::ui {
namespace {

const char* const CACHE = ".cache/bundle";
constexpr uint64_t FREE_MARGIN = 100u << 20;

std::string slashed(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    return path;
}

std::string media_path_of(const songcore::Instrument& ins) {
    if (ins.instrumentType == songcore::InstrumentType::SOUNDFONT && ins.soundfontPath) return *ins.soundfontPath;
    return ins.sampleFilePath.value_or(std::string());
}

bool is_song_entry(const std::string& name) {
    return name.rfind("__MACOSX/", 0) != 0 && name.size() > 4 &&
           songcore::to_lower_ascii(name.substr(name.size() - 4)) == ".twx";
}

}  // namespace

bool in_bundle_cache(const std::string& path) { return slashed(path).find("/.cache/bundle/") != std::string::npos; }

bool uses_bundle_cache(const songcore::Project& project) {
    for (const songcore::Instrument& ins : project.instruments)
        if (in_bundle_cache(media_path_of(ins))) return true;
    return false;
}

std::string open_bundle(FileSystem& fs, const std::string& zip, std::string& songPath,
                        const std::function<bool(float)>& progress) {
    std::vector<pt::ZipEntry> entries;
    std::string id;
    const std::string refused = pt::zip_list(zip, entries, &id);
    if (!refused.empty()) return "ZIP REFUSED: " + refused;

    const pt::ZipEntry* song = nullptr;
    int songs = 0;
    uint64_t total = 0;
    for (const pt::ZipEntry& e : entries) {
        total += e.size;
        if (is_song_entry(e.name)) { song = &e; ++songs; }
    }
    if (songs == 0) return "NO SONG IN ZIP";
    if (songs > 1) return "SEVERAL SONGS IN ZIP: UNPACK IT FIRST";

    const std::string cache = fs.make_app_folder(CACHE);
    if (cache.empty()) return "LOAD FAILED";
    const std::string sub    = std::string(CACHE) + "/" + id;
    const std::string dir    = cache + "/" + id;
    const std::string marker = cache + "/" + id + ".ok";   // written last: a half unpack is never reused
    songPath = dir + "/" + song->name;
    if (fs.file_exists(marker) && fs.file_exists(songPath)) return std::string();

    // Unknown free space (Android's granted folders) is not a refusal: a full disk fails the unpack.
    std::error_code ec;
    const auto space = std::filesystem::space(std::filesystem::u8path(cache), ec);
    if (!ec && total + FREE_MARGIN > space.available) return "ZIP REFUSED: NOT ENOUGH SPACE";

    fs.delete_path(dir);
    const std::string failed = pt::zip_unpack(
        zip, entries, sub, [&fs](const std::string& s) { return fs.make_app_folder(s); }, progress);
    if (failed.empty() && fs.write_file(marker, "1")) return std::string();
    fs.delete_path(dir);
    if (failed == "CANCELLED") return "LOAD CANCELLED";
    return failed.empty() ? "LOAD FAILED" : "ZIP REFUSED: " + failed;
}

void absolutize_bundle_media(songcore::Project& project, FileSystem& fs, const std::string& songDir) {
    for (songcore::Instrument& ins : project.instruments) {
        std::optional<std::string>& stored =
            ins.instrumentType == songcore::InstrumentType::SOUNDFONT && ins.soundfontPath ? ins.soundfontPath
                                                                                          : ins.sampleFilePath;
        if (!stored || stored->empty() || songcore::path_is_absolute(*stored)) continue;
        const std::string there = slashed(songDir + "/" + *stored);
        if (fs.file_exists(there)) stored = there;
    }
}

void prune_bundle_cache(FileSystem& fs, const std::string& songPath) {
    const std::string cache = fs.make_app_folder(CACHE);
    const std::string song  = slashed(songPath);
    const size_t at = song.find("/.cache/bundle/");
    if (cache.empty() || at == std::string::npos) return;
    const std::string keep = song.substr(at + 15, song.find('/', at + 15) - (at + 15));

    std::string recovery;
    if (fs.file_exists(fs.autosave_file_path())) fs.read_file(fs.autosave_file_path(), recovery);
    fs.forget_listing(cache);
    for (const FileInfo& f : fs.list_files(cache)) {
        if (f.isAction || f.isRoot) continue;
        const std::string id = f.isDirectory ? f.name : f.name.substr(0, f.name.find('.'));
        if (id == keep || recovery.find("bundle/" + id + "/") != std::string::npos) continue;
        fs.delete_path(f.path);
    }
}

}  // namespace pt::ui
