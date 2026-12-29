// FRAME RATE (specs/draw-rate-cap.md): the frame loop's timing on a fake clock, plus the saved value.
#include "ui/frame_cap.h"
#include "ui/settings_store.h"
#include "ui/std_filesystem.h"

#include <cassert>
#include <cstdio>
#include <filesystem>

using namespace pt::ui;

// FrameLoop::tick()'s deadlines, one tick a millisecond: the gap between drawn frames, and how long a
// press waits for its frame. `vsync` makes the present return on the next display refresh.
static void run(bool capped, uint64_t period, bool vsync, uint64_t& minGap, uint64_t& pressWait, int& frames) {
    uint64_t next = 0, last = 0, pressedAt = 0;
    minGap = 1000;
    pressWait = 0;
    frames = 0;
    for (uint64_t now = 1; now <= 3000; ++now) {
        const bool due = now >= next;
        if (now % 500 == 7) {   // a press, seen after `due` is read
            pressedAt = now;
            if (capped) next = std::min(next, now);
        }
        if (!due) continue;
        const bool pressFrame = pressedAt != 0;
        if (pressFrame) {
            pressWait = std::max(pressWait, now - pressedAt);
            pressedAt = 0;
        } else if (last) {
            minGap = std::min(minGap, now - last);
        }
        last = now;
        ++frames;
        const uint64_t presented = vsync ? (now / period + 1) * period : now;
        next = cap_deadline(capped, now, present_deadline(capped, presented, period));
    }
}

int main(int argc, char** argv) {
    if (argc != 2) { std::puts("usage: ptframe-cap-check <scratch folder>"); return 2; }
    std::filesystem::create_directories(argv[1]);
    StdFileSystem files(std::filesystem::absolute(argv[1]).string());
    assert(frame_capped(FRAME_RATE_30, false, false));
    assert(frame_capped(FRAME_RATE_AUTO, true, true));
    assert(!frame_capped(FRAME_RATE_AUTO, false, true));
    assert(!frame_capped(FRAME_RATE_AUTO, true, false));
    assert(!frame_capped(FRAME_RATE_60, true, true));

    for (const uint64_t period : {8, 16, 33}) {
        for (const bool vsync : {false, true}) {
            uint64_t gap, wait;
            int frames;
            run(true, period, vsync, gap, wait, frames);
            assert(gap >= 33);
            assert(wait <= 1);
            assert(frames <= 3000 / 33 + 6);   // the six presses are extra
            run(false, period, vsync, gap, wait, frames);
            assert(gap < 33 || period == 33);
        }
    }

    assert(big_core_count({}, 8) == 8);
    assert(big_core_count({1024, 1024, 1024, 1024}, 4) == 4);
    assert(big_core_count({400, 400, 400, 400, 400, 400, 1024, 1024}, 8) == 2);
    assert(slow_chip({400, 400, 400, 400, 400, 400, 1024, 1024}, 8));       // RG505
    assert(slow_chip({1024, 1024, 1024, 1024}, 4));
    assert(!slow_chip({250, 250, 250, 250, 800, 800, 800, 1024}, 8));       // 1 + 3 + 4 phones

    // settings.json: saved only off AUTO, and a bad value reads as AUTO.
    Theme t;
    const auto loaded = [&](const char* text) {
        assert(files.write_file(files.settings_path(), text));
        SettingsValues v;
        v.frameRate = 2;
        load_settings(files, v, t);
        return v.frameRate;
    };
    assert(loaded("{\"frameRate\":2}") == 2);
    assert(loaded("{\"frameRate\":1}") == 1);
    assert(loaded("{\"frameRate\":9}") == 0);
    assert(loaded("{\"frameRate\":\"30\"}") == 0);
    assert(save_settings(files, SettingsValues{}, t));
    std::string json;
    assert(files.read_file(files.settings_path(), json) && json.find("frameRate") == std::string::npos);
    std::puts("frame cap: ok");
}
