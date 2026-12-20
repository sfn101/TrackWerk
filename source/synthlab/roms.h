#pragma once
// The Lab's ROMs setting (specs/rom-files.md): one folder per ROM synth, <ROMS>\<synth>\ (default
// Documents\TrackWerk\ROMS), each needed file shown found or missing. Loading runs on a worker thread; a ROM
// synth stays silent, with "ROM missing: <files>", until its set loads. TrackWerk never ships, downloads or
// searches for a ROM.
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "studio/folder_synth.h"
#include "studio/rom_set.h"

namespace lab {

struct RomSynth {
    int model = 0;
    const studio::FolderSynthInfo* info = nullptr;
    std::string dir;              // its folder
    studio::RomReport report;
    bool loading = true;
};

class Roms {
public:
    ~Roms() { join(); }
    // Every built ROM synth's folder under `root` (made when missing), loaded on the worker thread, except those
    // already playing.
    void start(const std::string& root);
    std::string root() const { std::lock_guard<std::mutex> l(m_); return root_; }
    std::vector<RomSynth> list() const { std::lock_guard<std::mutex> l(m_); return synths_; }
    // "" when `model` plays (or needs no ROM); "ROM loading..." or the report's error otherwise.
    std::string message(int model) const;
    void join() { if (worker_.joinable()) worker_.join(); }

private:
    mutable std::mutex m_;
    std::string root_;
    std::vector<RomSynth> synths_;
    std::thread worker_;
};

}  // namespace lab
