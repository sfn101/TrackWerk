#include "ui/look_dx.h"

#include <algorithm>
#include <cmath>

#include "ui/demo_font_style.h"
#include "ui/font_dx.h"
#include "ui/helpers.h"
#include "ui/pattern_dx.h"

namespace pt::ui {

namespace {
float lin(unsigned v) {
    const float x = float(v) / 255.f;
    return x <= .03928f ? x / 12.92f : std::pow((x + .055f) / 1.055f, 2.4f);
}
float lum(Argb c) { return .2126f * lin(c >> 16 & 0xFF) + .7152f * lin(c >> 8 & 0xFF) + .0722f * lin(c & 0xFF); }
Argb mixc(Argb a, Argb b, float t) {
    const auto ch = [&](int sh) { return unsigned(float(a >> sh & 0xFF) * (1.f - t) + float(b >> sh & 0xFF) * t + .5f) & 0xFF; };
    return 0xFF000000u | ch(16) << 16 | ch(8) << 8 | ch(0);
}
int g_track = 0;   // set_look_track
}  // namespace

void set_look_track(int track) { g_track = std::clamp(track, 0, 15); }

float contrast_ratio(Argb a, Argb b) {
    const float x = lum(a) + .05f, y = lum(b) + .05f;
    return x > y ? x / y : y / x;
}

Argb DxLook::ink_on(Argb fill) const {
    if (lit) return contrast_ratio(pal.ground, fill) >= contrast_ratio(pal.text, fill) ? pal.ground : pal.text;   // the screen has two inks
    constexpr Argb kDark = 0xFF1B1A1C, kLight = 0xFFF6F3EC;
    return contrast_ratio(kDark, fill) >= contrast_ratio(kLight, fill) ? kDark : kLight;
}

Argb DxLook::label_ink() const {
    return ground_ink(pal) == pal.text ? pal.label : mixc(ground_ink(pal), pal.ground, .12f);
}
Argb DxLook::empty_ink() const {
    return pal.empty;
}

Argb DxLook::track_text(int t) const {
    // A track colour as text: as it is on a dark ground, mixed towards the ink on a light one.
    Argb c = track(t);
    for (int i = 0; i < 8 && contrast_ratio(c, pal.ground) < 3.2f; ++i) c = mixc(c, ground_ink(pal), .25f);   // pale colours on LAGOON, dark ones on light grounds
    return c;
}

DxLook make_look(const SettingsValues& v) {
    DxLook l;
    const int k = v.look >= 0 && v.look < THEME_COUNT ? v.look : 0;
    l.kind = static_cast<ThemeKind>(k);
    l.pal = palette_at(std::clamp(v.lookPalette[k], 0, palette_count() - 1));
    if (v.lookColors[k][0]) l.pal = palette_from_colors(v.lookColors[k], l.pal.font);
    if (v.lookFont[k] >= 0 && v.lookFont[k] < dx_font_count()) l.pal.font = v.lookFont[k];
    l.pattern = v.lookPattern[k] > 0 && v.lookPattern[k] < PATTERN_COUNT ? v.lookPattern[k] : 0;
    const int side = std::clamp(v.lookSide[k], 0, 2);
    l.sideLeft = side == 0 ? theme_parts(l.kind).default_side_left() : side == 1;
    l.wide = DESIGN_W > DESIGN_W_4_3;
    l.reverse = v.lookReverse;
    l.size = 1;   // SIZE is the zoom of the canvas the page is drawn on (ui/big_view.h)
    if (l.kind == ThemeKind::DESKTOP) {   // text stands on windows, boxes in a window are a little lighter (darker on a dark one)
        l.desk = l.pal.ground, l.pal.ground = l.pal.panel;
        l.pal.panel = contrast_ratio(0xFFFFFFFFu, l.pal.panel) > 4.5f ? mix_rgb(l.pal.panel, 0xFF000000, 30) : mix_rgb(l.pal.panel, 0xFFFFFFFF, 25);
    }
    if ((l.kind == ThemeKind::TILES || l.kind == ThemeKind::FIELD) && ground_ink(l.pal) != l.pal.text) {   // LAGOON: one ink for the ground and the blocks, so the blocks are of the ground
        const Argb ink = l.pal.panel, ground = l.pal.ground;
        l.pal.text = ink, l.pal.label = mixc(ink, ground, .12f), l.pal.empty = mixc(ink, ground, .45f), l.pal.panel = mixc(ground, 0xFF000000, .3f);
    }
    l.chosen = l.pal;
    theme_parts(l.kind).light(l, g_track);
    return l;
}

int dx_font_count() { return kDemoFontStyleCount + detail::kDxFontCount - 1; }
const char* dx_font_name(int font) {
    if (font >= kDemoFontStyleCount && font < dx_font_count()) return detail::kDxFonts[font - kDemoFontStyleCount + 1].name;
    return font > 0 && font < kDemoFontStyleCount ? demo_font_style_name(font) : detail::kDxFonts[0].name;
}

void colors_of_palette(const PaletteDx& p, Argb (&out)[LOOK_COLORS]) {
    const Argb first[5] = {p.ground, p.panel, p.text, p.label, p.empty};
    std::copy(first, first + 5, out);
    std::copy(p.track, p.track + 8, out + 5);
}

PaletteDx palette_from_colors(const Argb (&from)[LOOK_COLORS], int font) {
    PaletteDx p{"YOUR OWN", from[0], from[1], from[2], from[3], from[4], {}, lum(from[0]) > .18f, font};
    std::copy(from + 5, from + LOOK_COLORS, p.track);
    return p;
}

void colors_of_theme(const Theme& t, const PaletteDx& base, Argb (&out)[LOOK_COLORS]) {
    if (t.dxColors[0]) { std::copy(t.dxColors, t.dxColors + LOOK_COLORS, out); return; }
    colors_of_palette(base, out);
    const Argb first[9] = {t.background, t.rowEvery4th, t.textValue, t.textParam, t.textEmpty, t.rowCursor, t.vizWave, t.textPlayhead, t.textTitle};
    for (int i = 0; i < 9; ++i) out[i] = first[i] | 0xFF000000u;
}

PaletteDx roll_palette(uint32_t& seed) {
    const auto rnd = [&](float lo, float hi) {
        seed = seed * 1664525u + 1013904223u;
        return lo + (hi - lo) * float(seed >> 8 & 0xFFFF) / 65535.f;
    };
    const auto hsl = [](float h, float s, float v) {
        const auto ch = [&](float n) {
            const float k = std::fmod(n + h * 12.f, 12.f);
            return Argb(std::lround(255.f * (v - s * std::min(v, 1.f - v) * std::max(-1.f, std::min({k - 3.f, 9.f - k, 1.f})))));
        };
        return 0xFF000000u | ch(0.f) << 16 | ch(8.f) << 8 | ch(4.f);
    };
    const bool light = rnd(0.f, 1.f) < .35f;
    const float hue = rnd(0.f, 1.f), sat = rnd(.1f, .4f), first = rnd(0.f, 1.f), strong = rnd(.55f, .85f);
    const float g = light ? rnd(.9f, .95f) : rnd(.07f, .13f);
    Argb v[LOOK_COLORS] = {hsl(hue, sat, g), hsl(hue, sat, light ? g - .06f : g + .06f), hsl(hue, .3f, light ? .12f : .95f)};
    v[3] = mixc(v[2], v[0], .25f);
    v[4] = mixc(v[2], v[0], .6f);
    for (int i = 0; i < 8; ++i) v[5 + i] = hsl(std::fmod(first + float(i) / 8.f, 1.f), strong, light ? .6f : .75f);
    return palette_from_colors(v, FONT_DEFAULT);
}

DxLook default_look() { return make_look(SettingsValues{}); }

Theme theme_from_look(const DxLook& l, VisualizerType viz) {
    const PaletteDx& p = l.lit ? l.chosen : l.pal;
    Theme t;
    t.name = p.name;
    // Text sits on the panel when the ground is too close to the ink (LAGOON's teal).
    const Argb ground = contrast_ratio(p.text, p.ground) >= 4.5f ? p.ground : p.panel;
    t.background = ground;
    t.rowEvery4th = mixc(ground, p.panel, .6f);
    t.rowCursor = p.track[0];
    t.rowSelection = p.track[1];
    t.textTitle = p.text;
    t.textParam = p.label;
    t.textValue = p.text;
    t.textEmpty = p.empty;
    t.textCursor = p.track[0];
    t.textSelection = p.track[1];
    t.textPlayhead = p.track[2];
    t.vizBackground = ground;
    t.vizCenterLine = p.empty;
    t.vizWave = p.track[0];
    t.eqBg = ground;
    t.eqFill = p.panel;
    t.eqBorder = p.label;
    t.eqTxt = p.empty;
    t.meterBackground = p.panel;
    t.meterLow = p.track[0];
    t.meterMid = p.track[2];
    t.meterHigh = p.track[3];
    t.meterBorder = p.empty;
    t.visualizerType = viz;
    colors_of_palette(p, t.dxColors);
    return t;
}

}  // namespace pt::ui
