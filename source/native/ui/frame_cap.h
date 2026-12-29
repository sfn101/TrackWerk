#pragma once

// SETTINGS > FRAME RATE (specs/draw-rate-cap.md): when the screen is held to 30 frames a second, and when
// the next one is due. Pure, so a host check can run it on a fake clock.

#include <algorithm>
#include <cstdint>
#include <vector>

namespace pt::ui {

enum { FRAME_RATE_AUTO = 0, FRAME_RATE_60 = 1, FRAME_RATE_30 = 2 };

inline constexpr uint64_t CAP_FRAME_MS = 33;

inline bool frame_capped(int setting, bool playing, bool slowDevice) {
    return setting == FRAME_RATE_30 || (setting == FRAME_RATE_AUTO && playing && slowDevice);
}

// The deadline after a presented frame: half a display period early, so the vblank is not missed.
inline uint64_t present_deadline(bool capped, uint64_t presentedAt, uint64_t period) {
    return presentedAt + (capped ? CAP_FRAME_MS : period) - period / 2;
}

// Applied to every drawn frame: capped, the next one starts at least CAP_FRAME_MS after this one did.
inline uint64_t cap_deadline(bool capped, uint64_t drawnAt, uint64_t next) {
    return capped ? std::max(next, drawnAt + CAP_FRAME_MS) : next;
}

// Android's `cpu_capacity` per core: the cores above the smallest are the big ones. All alike (or nothing
// readable, `capacities` empty) leaves every core counted.
inline int big_core_count(const std::vector<int>& capacities, int cores) {
    if (capacities.empty()) return cores;
    const int little = *std::min_element(capacities.begin(), capacities.end());
    const int big = static_cast<int>(std::count_if(capacities.begin(), capacities.end(),
                                                   [little](int c) { return c > little; }));
    return big ? big : cores;
}

// Fast phones have 4 or more big cores (1+3+4, 2+2+4); slow ones 2, or only 4 cores in all.
// shortcut: 8 small cores that look alike count as fast, SETTINGS > FRAME RATE 30 covers them.
inline bool slow_chip(const std::vector<int>& capacities, int cores) {
    return cores <= 4 || big_core_count(capacities, cores) < 4;
}

}  // namespace pt::ui
