#pragma once

// The one zip reader and writer (song bundles, specs/song-bundles.md). A zip is untrusted input:
// zip_list refuses anything odd before a byte is written.

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace pt {

struct ZipEntry {
    std::string name;   // '/' separators, checked: relative, no "..", no ':'; a folder ends in '/'
    uint32_t packed = 0, size = 0, crc = 0, offset = 0;
    uint16_t method = 0;   // 0 stored, 8 deflate
};

struct ZipSource {
    std::string name;   // inside the zip
    std::string path;   // the file to read
};

using ZipProgress = std::function<bool(float fraction)>;          // false: cancel
using ZipMakeDir  = std::function<std::string(const std::string& sub)>;   // "": refused

inline constexpr int      ZIP_MAX_ENTRIES  = 4096;
inline constexpr uint64_t ZIP_MAX_UNPACKED = 2ull << 30;
inline constexpr uint64_t ZIP_MAX_RATIO    = 200;
// shortcut: a deflated file is unpacked in memory; stream it if bigger bundles from other tools matter.
inline constexpr uint32_t ZIP_MAX_DEFLATED = 512u << 20;

// "" when the zip is sound, else why not. `id` names this exact content (size + central directory).
std::string zip_list(const std::string& zip, std::vector<ZipEntry>& out, std::string* id = nullptr);

// Writes every file entry under `destSub` (folders come from `makeDir`). "" or why not; a failure can
// leave files behind, so the caller removes `destSub`. Never writes outside it.
std::string zip_unpack(const std::string& zip, const std::vector<ZipEntry>& entries, const std::string& destSub,
                       const ZipMakeDir& makeDir, const ZipProgress& progress);

// Stored, not deflated. Through "<zip>.tmp" + rename, so a failure leaves an old zip as it was.
bool zip_write(const std::string& zip, const std::vector<ZipSource>& files, const ZipProgress& progress);

}  // namespace pt
