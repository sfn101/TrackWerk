#pragma once

// TRANSIT's pen: the smooth lines, stops, pills and lettering of the approved drawings
// (specs/themes/sketch), ported pixel for pixel. Used by theme_transit.cpp and transit_*.cpp.

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "ui/look_dx.h"
#include "ui/pattern_dx.h"
#include "ui/theme_dx.h"
#include "ui/smooth.h"

namespace pt::ui::transit {

struct Pt { double x, y; };

inline std::string num(int n) { return std::to_string(n); }

// The sketches cut the fraction off, so the two match to the last bit.
inline Argb mix(Argb a, Argb b, float f) {
    Argb o = 0xFF000000u;
    for (int s = 0; s < 24; s += 8) {
        const int p = static_cast<int>((a >> s) & 255), q = static_cast<int>((b >> s) & 255);
        o |= static_cast<Argb>(static_cast<int>(static_cast<float>(p) + static_cast<float>(q - p) * f)) << s;
    }
    return o;
}

// "PITCH ENV" -> "Pitch env": the shared screens write in capitals, a transit map does not. Names of up to
// three letters and words with a digit (LFO, OSC1, EQ, C-4) stay as they are.
std::string sentence(const std::string& s);
std::string title_case(const std::string& s);   // GLASS LEAD -> Glass Lead

struct Pen {
    Canvas& c;
    const DxLook& l;
    Argb bg, pan, ink, soft, dim, panInk, panSoft;

    Pen(Canvas& cv, const DxLook& lk)
        : c(cv), l(lk), bg(lk.pal.ground), pan(lk.pal.panel), ink(ground_ink(lk.pal)), soft(lk.label_ink()),
          dim(lk.empty_ink()), panInk(lk.pal.text), panSoft(lk.pal.label) {}

    Argb tk(int t) const { return l.track(t); }
    // Lettering on a coloured disc or tab.
    static Argb on(Argb fill) {
        const unsigned y = ((fill >> 16) & 255) * 3 + ((fill >> 8) & 255) * 6 + (fill & 255);
        const Argb dark = 0xFF1B1A1C, light = 0xFFFFFFFF, first = y > 950 ? dark : light;
        return contrast_ratio(first, fill) >= 3.2f ? first : first == dark ? light : dark;   // the drawing's choice while it reads
    }
    bool wide() const { return DESIGN_W > 640; }

    // ---- shapes
    void r(int x, int y, int w, int h, Argb k) const { if (w > 0 && h > 0) c.fill_rect(x, y, w, h, k); }
    void px(int x, int y, double a, Argb k) const {
        if (a <= 0.) return;
        if (smooth::on(c)) return c.fill_rect(x, y, 1, 1, (k & 0xFFFFFFu) | static_cast<Argb>(std::min(a, 1.) * 255) << 24);
        const int ax = x + c.origin_x();
        if (ax < 0 || y < 0 || ax >= DESIGN_W || y >= DESIGN_H) return;
        c.fill_rect(x, y, 1, 1, a >= 1. ? k : mix(c.pixels()[y * DESIGN_W + ax] | 0xFF000000u, k, static_cast<float>(a)));
    }
    void ad(double x, double y, double R, Argb k) const {
        if (smooth::on(c)) return smooth::disc(c, x, y, R, k);
        for (int j = static_cast<int>(y - R - 1); j <= y + R + 1; ++j)
            for (int i = static_cast<int>(x - R - 1); i <= x + R + 1; ++i) px(i, j, R + .5 - std::hypot(i - x, j - y), k);
    }
    // A smooth line through the points, `w` thick.
    void track(const std::vector<Pt>& p, double w, Argb k) const;
    // A stop on a line: a filled ring with an open middle.
    void stop(double x, double y, double R, Argb ring, double in, Argb mid) const { ad(x, y, R, ring); ad(x, y, in, mid); }
    void rr(int x, int y, int w, int h, int q, Argb k) const {
        if (smooth::on(c)) return smooth::round(c, x, y, w, h, q, k);
        q = std::min({q, w / 2, h / 2});
        for (int j = 0; j < h; ++j) {
            const int e = std::max(q - j, q - (h - 1 - j));
            const double z = e > 0 ? q - std::sqrt(std::max(0., q * q - (e - .5) * (e - .5))) : 0.;
            const int i = static_cast<int>(z + .5);
            r(x + i, y + j, w - 2 * i, 1, k);
        }
    }
    void ol(int x, int y, int w, int h, int q, Argb line, Argb in) const {
        rr(x, y, w, h, q, line);
        rr(x + 1, y + 1, w - 2, h - 2, std::max(0, q - 1), in);
    }
    // ---- motion (Canvas::tween: 120 ms, still without a clock or with Motion OFF)
    // A control's stop travels along its line to a new value. `f` 0..1.
    float ease(int x, int y, float f) const {
        return static_cast<float>(c.tween(0xF1000000u | static_cast<uint32_t>(x & 0xFFF) << 12 | static_cast<uint32_t>(y & 0xFFF), static_cast<int>(f * 1000.f + .5f))) / 1000.f;
    }
    // The playing row's train: the line lights up behind it from the last stop to this one. Drawn under the stops.
    void train(int x, int y) const {
        const int at = c.tween(0xF2000000u | static_cast<uint32_t>(x & 0xFFF), y, true);
        if (at < y) track({{double(x), double(at)}, {double(x), double(y)}}, 6, ink);
    }
    void tri(int x, int y, Argb k) const { for (int j = 0; j < 9; ++j) r(x + j, y + j / 2, 1, 9 - j / 2 * 2, k); }
    void chev(int x, int y, int right, Argb k) const {
        for (int j = 0; j < 5; ++j) for (int s = -1; s < 2; s += 2) r(right ? x + j : x + 4 - j, y + s * (4 - j), 2, 2, k);
    }
    void chev_down(int x, int y, Argb k) const {
        for (int j = 0; j < 5; ++j) for (int s = -1; s < 2; s += 2) r(x + s * (4 - j), y + j, 2, 2, k);
    }
    void star(int cx, int cy, double R, Argb k) const;
    void arc(double cx, double cy, double R, double w, double f, Argb k) const;

    // ---- lettering: small 12, big 18; `m` sets big figures in even cells of 12
    void face() const { if (l.pal.font == FONT_DEFAULT) c.set_font_style(0); }
    int  tw(const std::string& s, int z = 12) const { face(); return Canvas::label_width(s, z); }
    int  t(const std::string& s, int x, int y, Argb k, int z = 12) const {
        face();
        c.set_themed(true);
        c.draw_label(s, x, y, k, z);
        c.set_themed(false);
        return Canvas::label_width(s, z);
    }
    void tc(const std::string& s, int x, int w, int y, Argb k, int z = 12) const { t(s, x + (w - tw(s, z)) / 2, y, k, z); }
    void tr(const std::string& s, int right, int y, Argb k, int z = 12) const { t(s, right - tw(s, z), y, k, z); }
    void m(const std::string& s, int x, int y, Argb k) const {
        face();
        c.set_themed(true);
        c.draw_label_cells(s, x, y, k, 18, 12);
        c.set_themed(false);
    }
    static int mw(const std::string& s) { return static_cast<int>(s.size()) * 12; }
    // `s` cut to `w`, with ".." where it was cut.
    std::string fit(const std::string& s, int w, int z = 12) const {
        if (tw(s, z) <= w) return s;
        std::string q = s;
        while (!q.empty() && tw(q + "..", z) > w) q.pop_back();
        while (!q.empty() && q.back() == ' ') q.pop_back();
        return q.empty() ? q : q + "..";
    }
    // A scroll or page tab: a coloured pill with its chevron.
    int  tab_width(const std::string& s) const { return tw(s) + 24; }
    void tab(int right, const std::string& s, int x, int y, int w, Argb k) const {
        rr(x, y, w, 18, 6, k);
        const int n = tw(s), g = (w - n - 9) / 2;
        t(s, right ? x + g : x + w - g - n, y + 3, on(k));
        chev(right ? x + w - g - 6 : x + g, y + 8, right, on(k));
    }
    // The numbered disc of a track.
    void disc(int x, int y, int R, const std::string& s, Argb k, int z = 12) const {
        ad(x, y, R, k);
        tc(s, x - 11, 22, y - (z == 18 ? 9 : 6), on(k), z);
    }
};

}  // namespace pt::ui::transit
