#pragma once

// The themes' round shapes at the bigger sizes (Canvas::zoom above 2): the same shapes, measured at the canvas's
// own pixels, so a circle twice as big is smooth and not made of 2 x 2 blocks. At X1 each theme draws its own.

#include <cmath>
#include <vector>

#include "ui/canvas.h"

namespace pt::ui::smooth {

inline bool on(const Canvas& c) { return c.zoom() > 2; }

inline void round(Canvas& c, int x, int y, int w, int h, int q, Argb k) {
    if (w <= 0 || h <= 0) return;
    const double r = std::max(0, std::min({q, w / 2, h / 2})), hw = w / 2., hh = h / 2., mx = x - .5 + hw, my = y - .5 + hh;
    c.shape(x, y, x + w, y + h, k, [=](double px, double py) {
        const double dx = std::fabs(px - mx) - hw + r, dy = std::fabs(py - my) - hh + r;
        return dx > 0 && dy > 0 ? r - std::hypot(dx, dy) : r - std::max(dx, dy);
    });
}

inline void disc(Canvas& c, double x, double y, double r, Argb k) {
    c.shape(x - r, y - r, x + r, y + r, k, [=](double px, double py) { return r - std::hypot(px - x, py - y); });
}

inline void star(Canvas& c, int x, int y, double r, Argb k) {
    constexpr double FIFTH = 1.2566370614, A = FIFTH / 2, e = .42;
    c.shape(x - r, y - r, x + r, y + r, k, [=](double px, double py) {
        double z = std::fmod(std::atan2(px - x, y - py) + 10 * FIFTH, FIFTH);
        z = std::min(z, FIFTH - z);
        return r * e * std::sin(A) / (std::sin(z) * (1 - e * std::cos(A)) + e * std::sin(A) * std::cos(z)) - std::hypot(px - x, py - y);
    });
}

// A line through the points, `w` thick.
template <class P> void stroke(Canvas& c, const std::vector<P>& p, double w, Argb k) {
    std::vector<std::pair<double, double>> q;
    q.reserve(p.size());
    for (const P& a : p) { const auto [x, y] = a; q.push_back({double(x), double(y)}); }
    c.stroke(q, w, k);
}

}  // namespace pt::ui::smooth
