#include "ui/loop_render.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

#include "songcore/render.h"

namespace pt::ui {
namespace {

constexpr int TAIL_SECONDS = 10;
constexpr int MAX_REPEAT   = 4096;

uint32_t le32(const std::string& s, size_t at) {
    uint32_t v = 0;
    for (int i = 3; i >= 0; --i) v = v << 8 | static_cast<unsigned char>(s[at + static_cast<size_t>(i)]);
    return v;
}
void put(std::string& s, uint32_t v, int bytes) {
    for (int i = 0; i < bytes; ++i) s.push_back(static_cast<char>(v >> (8 * i) & 0xFF));
}

// The render's 16-bit stereo WAV cut to `frames`, the rest added from the start, plus the loop points.
std::string fold_loop(const std::string& wav, int64_t frames, int rate) {
    size_t at = 12, data = 0, size = 0;
    while (at + 8 <= wav.size()) {
        const size_t length = le32(wav, at + 4);
        if (std::memcmp(wav.data() + at, "data", 4) == 0) {
            data = at + 8;
            size = std::min(length, wav.size() - data);
            break;
        }
        at += 8 + length + (length & 1);
    }
    const int64_t have = static_cast<int64_t>(size / 4);
    if (!data || have < frames) return "";

    std::vector<int32_t> mix(static_cast<size_t>(frames) * 2);
    const int64_t end = std::min(have, frames + static_cast<int64_t>(rate) * TAIL_SECONDS);
    for (int64_t i = 0; i < end * 2; ++i) {
        const size_t o = data + static_cast<size_t>(i) * 2;
        mix[static_cast<size_t>(i % (frames * 2))] += static_cast<int16_t>(
            static_cast<unsigned char>(wav[o]) | static_cast<unsigned char>(wav[o + 1]) << 8);
    }

    const uint32_t bytes = static_cast<uint32_t>(frames * 4);
    std::string out = "RIFF";
    put(out, 4 + 24 + 8 + bytes + 68, 4);
    out += "WAVEfmt ";
    put(out, 16, 4); put(out, 1, 2); put(out, 2, 2); put(out, static_cast<uint32_t>(rate), 4);
    put(out, static_cast<uint32_t>(rate) * 4, 4); put(out, 4, 2); put(out, 16, 2);
    out += "data";
    put(out, bytes, 4);
    out.reserve(out.size() + bytes + 68);
    for (int32_t v : mix) put(out, static_cast<uint16_t>(std::clamp(v, -32768, 32767)), 2);
    out += "smpl";
    put(out, 60, 4);
    for (uint32_t v : {0u, 0u, static_cast<uint32_t>(1000000000 / rate), 60u, 0u, 0u, 0u, 1u, 0u,
                       0u, 0u, 0u, static_cast<uint32_t>(frames - 1), 0u, 0u})
        put(out, v, 4);
    return out;
}

}  // namespace

int step_loop_bars(int bars, int direction) {
    return std::clamp(direction > 0 ? bars * 2 : bars / 2, 1, 32);
}

LoopRender render_loop(songcore::SongcoreHost& host, FileSystem& fs, int startRow, int endRow, int bars,
                       const std::function<void(float)>& progress) {
    const songcore::Project& p = host.project();
    startRow = std::clamp(startRow, 0, 255);
    if (!songcore::song_row_filled(p, startRow)) startRow = songcore::song_section_start(p, startRow);
    if (!songcore::song_row_filled(p, startRow)) return {"NOTHING TO RENDER", ""};
    if (endRow < startRow) endRow = songcore::song_section_end(p, startRow);
    bars = std::clamp(bars, 1, 32);

    // A bar is four beats of the song's TEMPO. shortcut: tempo commands inside the range are heard but
    // do not move the cut; count the scheduler's steps if someone needs that.
    const int     rate   = host.sample_rate();
    const int     tempo  = std::max(1, p.tempo);
    const int64_t frames = std::llround(bars * 240.0 * rate / tempo);

    const std::string dir = fs.make_app_folder("Samples/Loops");
    if (dir.empty()) return {"LOOP RENDER FAILED", ""};
    const std::string stem = songcore::project_file_name(p.name) + "-" + std::to_string(bars) + "bar-" +
                             std::to_string(tempo) + "bpm";
    std::string path = dir + "/" + stem + ".wav";
    for (int n = 2; n < 10000 && fs.file_exists(path); ++n) path = dir + "/" + stem + "_" + std::to_string(n) + ".wav";
    if (fs.file_exists(path)) return {"LOOP RENDER FAILED: NO FREE NUMBER", ""};
    const std::string take = path + ".take";

    host.prepare_render(startRow, endRow);
    int64_t scheduled = host.schedule_song_range(startRow, endRow, nullptr, 1);
    if (scheduled > 0 && scheduled < frames) {
        const int repeat = static_cast<int>(std::min<int64_t>(MAX_REPEAT, frames / scheduled + 1));
        host.finish_render();
        host.prepare_render(startRow, endRow);
        scheduled = host.schedule_song_range(startRow, endRow, nullptr, repeat);
    }
    songcore::RenderStats stats;
    if (scheduled > 0) stats = host.render_to_wav(take, frames, /*stemsMode=*/0, /*applyMasterBus=*/true, progress);
    host.finish_render();

    std::string wav, loop;
    if (stats.ok && fs.read_file(take, wav)) loop = fold_loop(wav, frames, rate);
    if (fs.file_exists(take)) fs.delete_path(take);
    if (loop.empty() || !fs.write_bytes(path, loop.data(), loop.size())) return {"LOOP RENDER FAILED", ""};
    return {"", path};
}

}  // namespace pt::ui
