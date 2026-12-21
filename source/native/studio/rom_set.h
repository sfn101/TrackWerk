#pragma once
// ROM files for the ROM engines (specs/rom-files.md). TrackWerk never ships, downloads or searches for a ROM:
// the user drops their own dumps into ROMS\<folder>\ (default under Documents\TrackWerk). A ROM synth stays
// listed but silent until its files are found and check out. ROM files are untrusted input: every size and
// offset is checked before use. Nothing here runs on the audio thread.
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <vector>

namespace studio {

struct RomFile { std::string name; bool found = false; };   // one line of the ROMs setting
struct RomReport {
    std::vector<RomFile> files;   // what the synth needs, each found (and checked) or missing
    std::string error;            // empty: loaded; else "ROM missing: <files>" or what failed
};

// One file offered to an import (the Lab's LOAD ROMS): its bare name and its bytes (already size-capped).
struct RomCandidate { std::string name; std::vector<uint8_t> data; };

// A folder synth that plays from the user's ROMs (FolderSynthInfo::rom).
struct RomSpec {
    const char* folder;   // its folder under ROMS: "M1"
    // Reads `dir` and, when every needed file is there and checks out, makes the synth's voices play from then on
    // (once loaded it stays loaded). Fills `report` either way. Any thread but the audio one; thread-safe.
    bool (*load)(const std::string& dir, RomReport& report);
    bool (*ready)();      // loaded: its voices play
    // One held note's CPU, % of one core, on synthetic tables (a sine for PCM): the engine's cost without the user's
    // ROMs, so ROM synths can be compared before any ROM is there. Real ROMs cost about the same (same code paths).
    double (*bench)() = nullptr;
    // Which of `files` this synth's loader would use, by its own rules (names, sizes, content): sets keep[i] = 1.
    // Used by the Lab's LOAD ROMS to copy only those into the synth's folder. nullptr: no import.
    void (*recognise)(const std::vector<RomCandidate>& files, std::vector<char>& keep) = nullptr;
};

namespace rom {

inline std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
inline std::filesystem::path path(const std::string& utf8) { return std::filesystem::u8path(utf8); }

// Every regular file in `dir`, sorted by name (none when it doesn't exist).
inline std::vector<std::filesystem::path> files(const std::string& dir) {
    std::vector<std::filesystem::path> out;
    std::error_code ec;
    for (std::filesystem::directory_iterator it(path(dir), ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(ec)) out.push_back(it->path());
    std::sort(out.begin(), out.end());
    return out;
}

// The file in `dir` called `name`, any case; empty when there is none.
inline std::filesystem::path find(const std::string& dir, const std::string& name) {
    const std::string want = lower(name);
    for (const auto& p : files(dir))
        if (lower(p.filename().u8string()) == want) return p;
    return {};
}

inline uintmax_t size_of(const std::filesystem::path& p) {
    std::error_code ec;
    const uintmax_t n = std::filesystem::file_size(p, ec);
    return ec ? 0 : n;
}

// The whole file, only when its size is in [minSize, maxSize]; false otherwise (nothing read).
inline bool read(const std::filesystem::path& p, std::vector<uint8_t>& out, uintmax_t minSize, uintmax_t maxSize) {
    out.clear();
    if (p.empty()) return false;
    const uintmax_t n = size_of(p);
    if (n < minSize || n > maxSize || n == 0) return false;
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.resize(static_cast<size_t>(n));
    f.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(n));
    if (static_cast<uintmax_t>(f.gcount()) != n) { out.clear(); return false; }
    return true;
}

// "ROM missing: a, b" for the report's missing files, or "" when none is missing.
inline std::string missing(const RomReport& r) {
    std::string s;
    for (const RomFile& f : r.files)
        if (!f.found) s += (s.empty() ? "ROM missing: " : ", ") + f.name;
    return s;
}

}  // namespace rom
}  // namespace studio
