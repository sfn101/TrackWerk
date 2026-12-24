#include "ui/look_dx.h"

#include <algorithm>
#include <cmath>

#include "ui/helpers.h"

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
}  // namespace

float contrast_ratio(Argb a, Argb b) {
    const float x = lum(a) + .05f, y = lum(b) + .05f;
    return x > y ? x / y : y / x;
}

Argb DxLook::ink_on(Argb fill) const {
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
    const int k = std::clamp(v.look, 0, THEME_COUNT - 1);
    l.kind = static_cast<ThemeKind>(k);
    l.pal = palette_at(std::clamp(v.lookPalette[k], 0, palette_count() - 1));
    const int side = std::clamp(v.lookSide[k], 0, 2);
    l.sideLeft = side == 0 ? theme_parts(l.kind).default_side_left() : side == 1;
    l.wide = DESIGN_W > DESIGN_W_4_3;
    l.reverse = v.lookReverse;
    l.size = std::clamp(v.lookSize, 1, 2);
    return l;
}

DxLook default_look() { return make_look(SettingsValues{}); }

Theme theme_from_look(const DxLook& l, VisualizerType viz) {
    const PaletteDx& p = l.pal;
    Theme t;
    t.name = p.name;
    // Text sits on the panel when the ground is too close to the ink (LAGOON's teal).
    const Argb ground = contrast_ratio(p.text, p.ground) >= 4.5f ? p.ground : p.panel;
    t.background = ground;
    t.rowEvery4th = mixc(ground, p.panel, .6f);
    t.rowCursor = l.track(0);
    t.rowSelection = l.track(1);
    t.textTitle = p.text;
    t.textParam = p.label;
    t.textValue = p.text;
    t.textEmpty = p.empty;
    t.textCursor = l.track(0);
    t.textSelection = l.track(1);
    t.textPlayhead = l.track(2);
    t.vizBackground = ground;
    t.vizCenterLine = p.empty;
    t.vizWave = l.track(0);
    t.eqBg = ground;
    t.eqFill = p.panel;
    t.eqBorder = p.label;
    t.eqTxt = p.empty;
    t.meterBackground = p.panel;
    t.meterLow = l.track(0);
    t.meterMid = l.track(2);
    t.meterHigh = l.track(3);
    t.meterBorder = p.empty;
    t.visualizerType = viz;
    return t;
}

}  // namespace pt::ui
