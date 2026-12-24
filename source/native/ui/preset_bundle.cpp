#include "preset_bundle.h"

#include <algorithm>
#include <cstring>
#include <filesystem>

#include "common/byte_source.h"
#include "common/zip_file.h"
#include "songcore/engine_setup.h"
#include "songcore/host.h"
#include "songcore/media_path.h"
#include "songcore/project_io.h"
#include "soundfont-trim.h"
#include "ui/filesystem.h"
#include "ui/std_filesystem.h"

namespace pt::ui {
namespace {

const char* const STAGE = ".cache/preset";
constexpr int      MAX_ENTRIES   = 16;
constexpr uint32_t MAX_PTI_BYTES = 4u << 20;

bool is_soundfont(const songcore::Instrument& ins) {
    return ins.instrumentType == songcore::InstrumentType::SOUNDFONT;
}

std::string media_of(const songcore::Instrument& ins) {
    const auto& p = is_soundfont(ins) ? ins.soundfontPath : ins.sampleFilePath;
    return p.value_or(std::string());
}

void set_media(songcore::Instrument& ins, const std::string& path) {
    (is_soundfont(ins) ? ins.soundfontPath : ins.sampleFilePath) = path;
}

bool same_bytes(const std::string& a, const std::string& b) {
    std::FILE* fa = pt_fopen(a.c_str(), "rb");
    std::FILE* fb = pt_fopen(b.c_str(), "rb");
    bool same = fa && fb;
    char ba[4096], bb[4096];
    while (same) {
        const size_t na = std::fread(ba, 1, sizeof ba, fa);
        const size_t nb = std::fread(bb, 1, sizeof bb, fb);
        same = na == nb && std::memcmp(ba, bb, na) == 0;
        if (na < sizeof ba) break;
    }
    if (fa) std::fclose(fa);
    if (fb) std::fclose(fb);
    return same;
}

// The same content already unpacked under Samples/Presets/, or "".
std::string already_unpacked(FileSystem& fs, const std::string& root, const std::string& file) {
    std::error_code ec;
    const auto size = std::filesystem::file_size(std::filesystem::u8path(file), ec);
    if (ec) return std::string();
    fs.forget_listing(root);
    for (const FileInfo& dir : fs.list_files(root)) {
        if (!dir.isDirectory || dir.isAction || dir.isRoot || dir.name == "..") continue;
        fs.forget_listing(dir.path);
        for (const FileInfo& f : fs.list_files(dir.path)) {
            if (f.isDirectory || f.isAction || f.isRoot) continue;
            std::error_code e;
            if (std::filesystem::file_size(std::filesystem::u8path(f.path), e) == size && !e && same_bytes(f.path, file))
                return f.path;
        }
    }
    return std::string();
}

}  // namespace

bool preset_has_media(const songcore::Instrument& ins) {
    const std::string path = media_of(ins);
    // A synth has no file; a built-in sound is on every install.
    return !path.empty() && path.rfind("/@mutable/", 0) != 0 && path.rfind(songcore::BUILTIN_SOUNDS_PREFIX, 0) != 0;
}

std::string save_preset_bundle(const songcore::SongcoreHost& host, FileSystem& fs, int id, const std::string& path) {
    songcore::InstrumentPreset ip = songcore::make_instrument_preset(host.project(), id);
    if (!preset_has_media(ip.instrument)) return "SAVE FAILED";
    const std::string source = songcore::resolve_media_path(media_of(ip.instrument), host.media_roots());
    if (!fs.file_exists(source)) return "SAMPLE MISSING";

    std::string name = source.substr(source.find_last_of("/\\") + 1);
    for (char& c : name) if (c == ':' || c == '\\') c = '_';
    for (size_t at; (at = name.find("..")) != std::string::npos;) name.replace(at, 2, "__");

    const std::string stage = fs.make_app_folder(STAGE);
    if (stage.empty()) return "SAVE FAILED";
    set_media(ip.instrument, "samples/" + name);
    std::vector<pt::ZipSource> files = {{"preset.pti", stage + "/preset.pti"}, {"samples/" + name, source}};

    bool ok = fs.write_file(files[0].path, songcore::serialize_instrument_preset(ip));
    std::vector<uint8_t> trimmed;   // only the chosen patch of a SoundFont; false means store the whole bank
    if (ok && is_soundfont(ip.instrument) &&
        pt::sf_build_trimmed_font(source.c_str(), ip.instrument.sfBank, ip.instrument.sfPreset, trimmed)) {
        files[1].path = stage + "/" + name;
        ok = fs.write_bytes(files[1].path, trimmed.data(), trimmed.size());
    }
    ok = ok && pt::zip_write(path, files, [](float) { return true; });
    fs.delete_path(stage);
    fs.forget_listing(fs.parent_path(path));
    return ok ? std::string() : "SAVE FAILED";
}

std::string load_preset_bundle(songcore::SongcoreHost& host, FileSystem& fs, int id, const std::string& path) {
    std::vector<pt::ZipEntry> entries;
    const std::string refused = pt::zip_list(path, entries);
    if (!refused.empty()) return "PRESET REFUSED: " + refused;
    if (entries.size() > MAX_ENTRIES) return "PRESET REFUSED: TOO MANY FILES";
    const auto has = [&entries](const std::string& n) {
        return std::find_if(entries.begin(), entries.end(), [&n](const pt::ZipEntry& e) { return e.name == n; });
    };
    const auto pti = has("preset.pti");
    if (pti == entries.end() || pti->size > MAX_PTI_BYTES) return "PRESET REFUSED: NO PRESET";

    const std::string stage = fs.make_app_folder(STAGE);
    if (stage.empty()) return "LOAD FAILED";
    fs.delete_path(stage);   // an interrupted one

    const auto run = [&]() -> std::string {
        const std::string failed = pt::zip_unpack(
            path, entries, STAGE, [&fs](const std::string& s) { return fs.make_app_folder(s); },
            [](float) { return true; });
        if (!failed.empty()) return "PRESET REFUSED: " + failed;

        std::string blob;
        songcore::InstrumentPreset ip;
        if (!fs.read_file(stage + "/preset.pti", blob) || !songcore::parse_instrument_preset_checked(blob, ip))
            return "PRESET REFUSED: BAD PRESET";
        // The sample must be one the zip carries: never a path elsewhere on this machine.
        const std::string rel = media_of(ip.instrument);
        if (rel.rfind("samples/", 0) != 0 || rel.find('/', 8) != std::string::npos || has(rel) == entries.end())
            return "PRESET REFUSED: BAD SAMPLE PATH";

        const std::string root = fs.make_app_folder("Samples/Presets");
        if (root.empty()) return "LOAD FAILED";
        const std::string unpacked = stage + "/" + rel;
        std::string sample = already_unpacked(fs, root, unpacked);
        std::string made;
        if (sample.empty()) {
            std::string stem = path_sanitize(path_stem(path), /*allow_dot=*/false);
            if (stem.empty()) stem = "PRESET";
            std::string folder = stem;
            for (int n = 2; fs.file_exists(root + "/" + folder) && n < 1000; ++n) folder = stem + "_" + std::to_string(n);
            if (fs.file_exists(root + "/" + folder)) return "LOAD FAILED";
            made = fs.make_app_folder("Samples/Presets/" + folder);
            sample = made + "/" + rel.substr(8);
            if (made.empty() || !fs.move_file(unpacked, sample)) return "LOAD FAILED";
        }

        set_media(ip.instrument, sample);
        const std::string tmp = stage + "/load.pti";
        if (fs.write_file(tmp, songcore::serialize_instrument_preset(ip)) && host.load_instrument_preset(id, tmp))
            return std::string();
        if (!made.empty()) fs.delete_path(made);   // the copy this load made, nothing else
        return "LOAD FAILED";
    };
    const std::string result = run();
    fs.delete_path(stage);
    return result;
}

}  // namespace pt::ui
