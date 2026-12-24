// ptthemedata-check (specs/themes.md, Tests): look-alike characters stay apart in every typeface at its
// smallest size, and every palette has readable text and eight clearly different track colours.
// `ptthemedata-check -v` also lists the closest look-alike pair of each typeface.
#include "ui/canvas.h"
#include "ui/demo_font_style.h"
#include "ui/font_dx.h"
#include "ui/palettes_dx.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <vector>
using namespace pt::ui;

static int failures = 0;
#define EXPECT(ok, ...) do { if (!(ok)) { std::printf("FAIL: " __VA_ARGS__); std::printf("\n"); ++failures; } } while (0)

// ─── Look-alikes ─────────────────────────────────────────────────────────────
constexpr int kW = 24, kH = 24;
using Ink = std::vector<int>;   // kW × kH coverage, 0..255

static Ink baked(const detail::DxFontSize& f, char c) {
    const auto& g = f.glyphs[c - 32];
    Ink ink(kW * kH, 0);
    for (int y = 0; y < f.height; ++y)
        for (int x = 0; x < g.width; ++x)
            ink[y * kW + 2 + g.left + x] = f.alpha(g.offset + static_cast<uint32_t>(y * g.width + x));
    return ink;
}

// grid: the tracker's cell text (draw_text, scale 2); otherwise a 12-px label.
static Ink drawn(int style, bool grid, char c) {
    Canvas canvas;
    canvas.set_font_style(style);
    canvas.fill_rect(0, 0, kW, kH, 0xFF000000u);
    if (grid) canvas.draw_text(std::string(1, c), 2, 2, 0xFFFFFFFFu, 0, 2);
    else canvas.draw_label(std::string(1, c), 2, 2, 0xFFFFFFFFu, 12);
    Ink ink(kW * kH, 0);
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) ink[y * kW + x] = static_cast<int>(canvas.pixels()[y * DESIGN_W + x] & 255u);
    return ink;
}

// How many whole pixels' worth two letters differ, at their most alike alignment.
static double differ(const Ink& a, const Ink& b) {
    double best = 1e9;
    for (int shift = -1; shift <= 1; ++shift) {
        long sum = 0;
        for (int y = 0; y < kH; ++y)
            for (int x = 0; x < kW; ++x) {
                const int bx = x + shift;
                sum += std::abs(a[y * kW + x] - (bx >= 0 && bx < kW ? b[y * kW + bx] : 0));
            }
        best = std::min(best, sum / 255.0);
    }
    return best;
}

template <class Glyph>
static void look_alikes(const std::string& font, double need, bool verbose, Glyph glyph) {
    static const char* pairs[] = {"0O", "0D", "OD", "8B", "1I", "5S", "6G"};
    double least = 1e9;
    const char* worst = pairs[0];
    for (const char* p : pairs) {
        const double d = differ(glyph(p[0]), glyph(p[1]));
        if (d < least) { least = d; worst = p; }
        EXPECT(d >= need, "%s: %c and %c differ by %.1f pixels, need %.1f", font.c_str(), p[0], p[1], d, need);
    }
    if (verbose) std::printf("  %-32s closest %c/%c %.1f\n", font.c_str(), worst[0], worst[1], least);
}

// ─── Palettes ────────────────────────────────────────────────────────────────
static double linear(int v) { const double c = v / 255.0; return c <= .04045 ? c / 12.92 : std::pow((c + .055) / 1.055, 2.4); }
static double contrast(uint32_t a, uint32_t b) {
    const auto lum = [](uint32_t c) { return .2126 * linear((c >> 16) & 255) + .7152 * linear((c >> 8) & 255) + .0722 * linear(c & 255); };
    const double x = lum(a), y = lum(b);
    return (std::max(x, y) + .05) / (std::min(x, y) + .05);
}
struct Lab { double l, a, b; };
// view: 0 normal sight, 1 protanopia, 2 deuteranopia (Machado et al. 2009, full strength).
static Lab lab(uint32_t c, int view) {
    static const double m[2][3][3] = {
        {{.152286, 1.052583, -.204868}, {.114503, .786281, .099216}, {-.003882, -.048116, 1.051998}},
        {{.367322, .860646, -.227968}, {.280085, .672501, .047413}, {-.011820, .042940, .968881}}};
    double v[3] = {linear((c >> 16) & 255), linear((c >> 8) & 255), linear(c & 255)};
    if (view) {
        double s[3];
        for (int i = 0; i < 3; ++i) {
            const double* r = m[view - 1][i];
            s[i] = std::clamp(r[0] * v[0] + r[1] * v[1] + r[2] * v[2], 0.0, 1.0);
        }
        std::copy(s, s + 3, v);
    }
    const auto f = [](double t) { return t > .008856 ? std::cbrt(t) : 7.787 * t + 16.0 / 116.0; };
    const double x = f((.4124 * v[0] + .3576 * v[1] + .1805 * v[2]) / .95047);
    const double y = f(.2126 * v[0] + .7152 * v[1] + .0722 * v[2]);
    const double z = f((.0193 * v[0] + .1192 * v[1] + .9505 * v[2]) / 1.08883);
    return {116 * y - 16, 500 * (x - y), 200 * (y - z)};
}
static double delta(uint32_t a, uint32_t b, int view) {
    const Lab p = lab(a, view), q = lab(b, view);
    return std::sqrt((p.l - q.l) * (p.l - q.l) + (p.a - q.a) * (p.a - q.a) + (p.b - q.b) * (p.b - q.b));
}
static bool bright_green(uint32_t c) {
    const int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255;
    const int hi = std::max({r, g, b}), lo = std::min({r, g, b});
    if (g != hi || hi == lo || hi <= 153 || (hi - lo) * 10 <= hi * 6) return false;
    const double hue = 120.0 + 60.0 * (b - r) / (hi - lo);
    return hue >= 90 && hue <= 160;
}

static void palettes() {
    std::set<std::string> names;
    for (const PaletteDx& p : kPalettesDx) {
        EXPECT(names.insert(p.name).second, "%s: listed twice", p.name);
        EXPECT(p.font >= 0 && p.font < kDemoFontStyleCount + detail::kDxFontCount - 1, "%s: font %d", p.name, p.font);
        EXPECT(p.light == (contrast(p.panel, 0xFF000000u) > contrast(p.panel, 0xFFFFFFFFu)), "%s: light flag", p.name);
        for (uint32_t ground : {p.panel, p.ground}) {
            const uint32_t ink = ground == p.panel ? p.text : ground_ink(p);
            const uint32_t label = ink == p.text ? p.label : ink;
            EXPECT(contrast(ink, ground) >= 4.5, "%s: text contrast %.2f", p.name, contrast(ink, ground));
            EXPECT(contrast(label, ground) >= 3.0, "%s: label contrast %.2f", p.name, contrast(label, ground));
        }
        for (int i = 0; i < 8; ++i) {
            const Lab c = lab(p.track[i], 0);
            EXPECT(std::hypot(c.a, c.b) >= 17.5, "%s: track %d is grey", p.name, i + 1);
            EXPECT(!bright_green(p.track[i]), "%s: track %d is bright green", p.name, i + 1);
            for (int j = i + 1; j < 8; ++j) {
                EXPECT(delta(p.track[i], p.track[j], 0) >= 15.5, "%s: tracks %d and %d look alike", p.name, i + 1, j + 1);
                for (int view = 1; view <= 2; ++view)
                    EXPECT(delta(p.track[i], p.track[j], view) >= 8.7, "%s: tracks %d and %d look alike with weak red-green sight",
                           p.name, i + 1, j + 1);
            }
        }
    }
    for (int i = 0; i < 6; ++i)
        EXPECT(std::strcmp(kPalettesDx[i].name, kDefaultPalettes[i].name) == 0, "%s: not in the place of the default %s",
               kPalettesDx[i].name, kDefaultPalettes[i].name);
    for (const auto& m : kPaletteMergedDx)
        EXPECT(names.count(m[1]), "%s is merged into %s, which is not listed", m[0], m[1]);
}

int main(int argc, char** argv) {
    const bool verbose = argc > 1 && std::strcmp(argv[1], "-v") == 0;
    palettes();
    // The smallest size: 12 for labels, scale 2 for the tracker's cells. The same letters need two
    // pixels' worth of difference in both.
    for (int style = 0; style < kDemoFontStyleCount; ++style)
        for (bool grid : {false, true})
            look_alikes(std::string(demo_font_style_name(style)) + (grid ? " cells" : " 12"), 2.0, verbose,
                        [&](char c) { return drawn(style, grid, c); });
    for (int i = 1; i < detail::kDxFontCount; ++i)
        look_alikes(std::string(detail::kDxFonts[i].name) + " 12", 2.0, verbose,
                    [&](char c) { return baked(detail::kDxFonts[i].sizes[0], c); });
    // Every baked glyph stays inside its box and its advance.
    for (const auto& font : detail::kDxFonts)
        for (const auto& f : font.sizes)
            for (int i = 0; i < 192; ++i)
                EXPECT(f.glyphs[i].left + f.glyphs[i].width <= f.glyphs[i].advance, "%s %d: glyph %d is wider than its advance",
                       font.name, f.size, i);
    if (failures) { std::printf("%d failures\n", failures); return 1; }
    std::printf("PASS: %d palettes; look-alikes apart in %d typefaces\n", kPaletteDxCount,
                kDemoFontStyleCount + detail::kDxFontCount - 1);
    return 0;
}
