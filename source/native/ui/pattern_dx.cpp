#include "ui/pattern_dx.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace pt::ui {

namespace {

bool pattern_on(int pattern, int x, int y) {
    const float fx = float(x), fy = float(y);
    switch (pattern) {
        case 1: return x % 16 < 2 && y % 16 < 2;                                            // DOTS
        case 2: return x % 24 == 0 || y % 24 == 0;                                          // GRID
        case 3: return (x + y) % 18 < 2;                                                    // DIAGONAL
        case 4: return (y + int(std::lround(5.f * std::sin(fx * .07f))) + 24) % 18 == 0;    // WAVES
        case 5: {                                                                           // CONTOUR: height lines
            const float v = 3.f * (std::sin(fx * .011f) + std::cos(fy * .014f) + std::sin((fx + fy) * .007f)) + 12.f;
            return v - std::floor(v) < .09f;
        }
        case 6: return (x / 12 + y / 12) % 2 ? y % 4 == 0 : x % 4 == 0;                     // WEAVE
        case 7: {                                                                           // STARS: one per 40 px square
            const unsigned h = unsigned(x / 40) * 73856093u ^ unsigned(y / 40) * 19349663u;
            const int dx = std::abs(x % 40 - 4 - int(h >> 4 & 31)), dy = std::abs(y % 40 - 4 - int(h >> 11 & 31));
            return dx + dy <= (h >> 18 & 1 ? 2 : 1);
        }
        case 8: {                                                                           // RINGS from the lower corner
            const int r = int(std::sqrt((fx - float(DESIGN_W)) * (fx - float(DESIGN_W)) + (fy - float(DESIGN_H)) * (fy - float(DESIGN_H))));
            return r % 26 < 2;
        }
        default: return false;
    }
}

}  // namespace

const char* pattern_name(int pattern) {
    static constexpr const char* names[PATTERN_COUNT] = {"NONE", "DOTS", "GRID", "DIAGONAL", "WAVES", "CONTOUR", "WEAVE", "STARS", "RINGS"};
    return names[pattern > 0 && pattern < PATTERN_COUNT ? pattern : 0];
}

void draw_ground(Canvas& c, const DxLook& l) {
    if (l.pattern <= 0 || l.pattern >= PATTERN_COUNT) {
        c.fill_rect(0, 0, DESIGN_W, DESIGN_H, l.pal.ground);
        return;
    }
    static std::vector<uint32_t> kept;
    static Argb ground = 0, ink = 0;
    static int pattern = 0, width = 0;
    if (pattern != l.pattern || ground != l.pal.ground || ink != ground_ink(l.pal) || width != DESIGN_W) {
        pattern = l.pattern; ground = l.pal.ground; ink = ground_ink(l.pal); width = DESIGN_W;
        const float t = l.pal.light ? .095f : .075f;
        const auto ch = [&](int sh) { return Argb(float(ground >> sh & 0xFF) * (1.f - t) + float(ink >> sh & 0xFF) * t + .5f) << sh; };
        const Argb mark = 0xFF000000u | ch(16) | ch(8) | ch(0);
        kept.resize(size_t(DESIGN_W) * DESIGN_H);
        for (int y = 0; y < DESIGN_H; ++y)
            for (int x = 0; x < DESIGN_W; ++x) kept[size_t(y) * DESIGN_W + x] = pattern_on(pattern, x, y) ? mark : ground;
    }
    c.copy_pixels(kept.data(), 0, 0, DESIGN_W, DESIGN_H);
}

}  // namespace pt::ui
