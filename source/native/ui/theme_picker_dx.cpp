#include "ui/theme_picker_dx.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "ui/app_state.h"
#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/parts_dx.h"
#include "ui/pattern_dx.h"
#include "ui/screens_dx.h"
#include "ui/settings_store.h"

namespace pt::ui {

namespace {

// LINE writes the default font in its own wide pixel letters (themes/theme_line.cpp).
constexpr int LINE_OWN_FONT = 7;
const char* picker_font_name(const DxLook& l) {
    return dx_font_name(l.kind == ThemeKind::LINE && l.pal.font == FONT_DEFAULT ? LINE_OWN_FONT : l.pal.font);
}

int wrap(int v, int n) { return ((v % n) + n) % n; }

// A theme's SONG screen, made small once and kept until something in it changes.
struct Thumb {
    LookValues look;
    uint32_t seed = 0;
    int canvasW = 0, w = 0, h = 0;
    std::vector<uint32_t> px;
};

bool same_look(const LookValues& a, const LookValues& b, int k) {
    return a.lookPalette[k] == b.lookPalette[k] && a.lookSide[k] == b.lookSide[k] && a.lookFont[k] == b.lookFont[k] &&
           a.lookPattern[k] == b.lookPattern[k] && a.lookReverse == b.lookReverse && std::equal(a.lookColors[k], a.lookColors[k] + LOOK_COLORS, b.lookColors[k]);
}

void draw_thumb(Canvas& c, const AppState& s, ThemeKind kind, int x, int y, int w, int h) {
    const int k = static_cast<int>(kind);
    static Thumb kept[THEME_COUNT];
    Thumb& t = kept[k];
    if (t.seed != s.themePicker.seed || t.canvasW != DESIGN_W || t.w != w || t.h != h || !same_look(t.look, s.settings, k)) {
        t.look = s.settings; t.seed = s.themePicker.seed; t.canvasW = DESIGN_W; t.w = w; t.h = h;
        SettingsValues v;
        static_cast<LookValues&>(v) = s.settings;
        v.look = k;
        const auto big = std::make_unique<Canvas>();
        draw_song_dx(*big, s, make_look(v));
        t.px.resize(static_cast<size_t>(w) * h);
        const uint32_t* src = big->pixels();
        // Each small pixel is the average of the block it covers; what is below the picture is cut.
        for (int ty = 0; ty < h; ++ty)
            for (int tx = 0; tx < w; ++tx) {
                const int x0 = tx * DESIGN_W / w, x1 = std::max(x0 + 1, (tx + 1) * DESIGN_W / w);
                const int y0 = std::min(ty * DESIGN_W / w, DESIGN_H - 1), y1 = std::clamp((ty + 1) * DESIGN_W / w, y0 + 1, DESIGN_H);
                unsigned r = 0, g = 0, b = 0, n = 0;
                for (int py = y0; py < y1; ++py)
                    for (int px = x0; px < x1; ++px, ++n) {
                        const uint32_t p = src[static_cast<size_t>(py) * DESIGN_W + px];
                        r += p >> 16 & 0xFF; g += p >> 8 & 0xFF; b += p & 0xFF;
                    }
                t.px[static_cast<size_t>(ty) * w + tx] = 0xFF000000u | r / n << 16 | g / n << 8 | b / n;
            }
    }
    c.copy_pixels(t.px.data(), x, y, w, h);
}

void draw_cards(const Dx& d, const AppState& s, const Rect& r) {
    Canvas& c = d.c;
    const DxLook& l = d.l;
    const bool desk = l.kind == ThemeKind::DESKTOP;   // its window begins lower
    const int GAP = 8, H = desk ? 110 : l.lit ? 94 : 118, NAME = 24;
    const int w = (r.w - 2 * GAP) / 3;
    for (int k = 0; k < THEME_COUNT; ++k) {
        const int x = r.x + k % 3 * (w + GAP), y = r.y - (desk ? 1 : l.lit ? 0 : 6) + k / 3 * (H + GAP);
        const bool on = s.settings.look == k;
        const Argb fill = on ? ground_ink(l.pal) : l.pal.panel, ink = on ? l.pal.ground : l.pal.text;
        d.p.box(c, l, x, y, w, H, fill);
        draw_thumb(c, s, static_cast<ThemeKind>(k), x + 4, y + 4, w - 8, H - 4 - NAME);
        const int nw = d.text(theme_name(static_cast<ThemeKind>(k)), x + 8, y + H - NAME + 5, ink, 18);
        const std::string mark = nw + d.width("IN USE") + 24 <= w ? "IN USE" : "ON";   // wide letters: the short word
        if (on) d.text(mark, x + w - 8 - d.width(mark), y + H - NAME + 8, ink);
        if (s.themePicker.row == PICK_THEME && (on || (s.settings.look == LOOK_OLD && k == 0))) c.mark_focus(x - 3, y - 3, w + 6, H + 6), d.p.outline(c, l, {x - 3, y - 3, w + 6, H + 6}, ground_ink(l.pal));
    }
}

void draw_rows(const Dx& d, const AppState& s, const Rect& r) {
    const DxLook& l = d.l;
    const int k = static_cast<int>(l.kind);
    const bool own = s.settings.lookColors[k][0] != 0, ownFont = s.settings.lookFont[k] >= 0;
    const struct { const char* label; std::string value, note; } rows[] = {
        {"PALETTE", l.pal.name, own ? "" : std::to_string(s.settings.lookPalette[k] + 1) + " OF " + std::to_string(palette_count())},
        {"FONT", picker_font_name(l), ownFont ? "" : "FROM THE PALETTE"},
        {"SIZE", s.settings.lookSize == 3 ? "X2" : s.settings.lookSize == 2 ? "X1.5" : "X1", s.settings.lookSize == 1 ? "UP TO X2" : ""},
        {"SIDEBAR", l.sideLeft ? "LEFT" : "RIGHT", ""},
        {"BACKGROUND", pattern_name(l.pattern), l.pattern ? "" : "OR 8 FAINT PATTERNS"},
        {"REVERSE COLOURS", l.reverse ? "ON" : "OFF", ""},
        {"COLOURS", "EDIT ONE BY ONE", "RANDOM, SAVE, LOAD"},
        {"EARLIER", s.settings.look == LOOK_OLD ? "IN USE" : "OPEN", "THE LOOKS BEFORE"},
    };
    const int valueX = r.x + 8 + r.w * 22 / 100, noteX = r.x + 8 + r.w * 58 / 100;
    int y = r.y + (l.kind == ThemeKind::DESKTOP ? 235 : l.lit ? 207 : 249) - 21;
    for (int i = 0; i < PICK_ROWS - 1; ++i) {
        if (i + 1 == PICK_REVERSE && !l.lit) continue;
        y += 21;
        const bool cur = s.themePicker.row == i + 1;
        const Argb fill = cur ? ground_ink(l.pal) : l.pal.panel, ink = cur ? l.pal.ground : l.pal.text;
        if (cur) d.c.mark_focus(r.x, y, r.w, 19);
        d.p.box(d.c, l, r.x, y, r.w, 19, fill);
        const int right = i == 0 ? r.x + r.w - 142 : r.x + r.w - 8;   // the swatches
        dx_label(d, rows[i].label, r.x + 8, y, valueX - r.x - 12, 19, cur ? ink : l.pal.label);
        const std::string value = dx_fit(d, rows[i].value, right - valueX);
        d.text(value, valueX, y + 5, ink);
        if (i == 0) {   // the eight track colours, right-aligned
            for (int t = 0; t < 8; ++t) d.c.fill_rect(r.x + r.w - 6 - (8 - t) * 16, y + 3, 14, 13, l.chosen.track[t]);
        }
        const int x = std::max(noteX, valueX + d.width(value) + 12);
        if (x + d.width(rows[i].note) <= right) d.text(rows[i].note, x, y + 5, cur ? ink : l.pal.label);
    }
}

const char* kColorNames[LOOK_COLORS] = {"GROUND", "PANEL", "TEXT", "LABEL", "EMPTY", "TRACK 1", "TRACK 2",
                                        "TRACK 3", "TRACK 4", "TRACK 5", "TRACK 6", "TRACK 7", "TRACK 8"};

void draw_colors(const Dx& d, const AppState& s, const Rect& r) {
    Canvas& c = d.c;
    const DxLook& l = d.l;
    const ThemePickerState& e = s.themePicker;
    Argb v[LOOK_COLORS];
    colors_of_palette(l.written(), v);
    const Argb mark = ground_ink(l.pal);
    for (int i = 0; i < LOOK_COLORS; ++i) {
        const int y = r.y + i * 25;
        const bool cur = e.colorRow == i;
        if (cur) c.mark_focus(r.x, y, 300, 21);
        d.text(kColorNames[i], r.x, y + 5, cur ? mark : l.label_ink());
        c.fill_rect(r.x + 112, y + 1, 32, 19, v[i]);
        c.stroke_rect(r.x + 112, y + 1, 32, 19, l.label_ink());
        for (int ch = 0; ch < 3; ++ch) {
            const bool on = cur && e.colorColumn == ch;
            const std::string hex = hex2(static_cast<int>(v[i] >> (16 - 8 * ch) & 0xFF));
            const int x = r.x + 164 + ch * 44;
            if (on && l.kind == ThemeKind::TRANSIT) d.p.box(c, l, x - 4, y, d.width(hex, 18) + 8, 21, mark);
            else if (on) c.fill_rect(x - 4, y, d.width(hex, 18) + 8, 21, mark);
            d.text(hex, x, y + 3, on ? l.pal.ground : mark, 18);
        }
    }
    const int px = r.x + 312, pw = r.x + r.w - px;
    draw_thumb(c, s, l.kind, px, r.y, pw, std::min(pw * DESIGN_H / DESIGN_W, 260));
    const int below = r.y + std::min(pw * DESIGN_H / DESIGN_W, 260) + 10;
    if (contrast_ratio(l.chosen.text, l.chosen.ground) < 4.5f || contrast_ratio(l.chosen.text, l.chosen.panel) < 4.5f)
        d.text("TEXT IS HARD TO READ", px, below, mark);
    else if (contrast_ratio(l.chosen.label, l.chosen.panel) < 3.f)
        d.text("LABELS: HARD TO READ", px, below, mark);
    int x = r.x;
    const char* names[3] = {"RANDOM", "SAVE", "LOAD"};
    for (int i = 0; i < 3; ++i) {
        const bool on = e.colorRow == LOOK_COLORS && e.colorColumn == i;
        const int w = d.width(names[i]) + 24;
        if (on) c.mark_focus(x, r.y + 346, w, 24);
        dx_button(d, names[i], x, r.y + 346, w, 24, on, mark);
        x += w + 8;
    }
}

}  // namespace

void apply_look(AppState& s, int look) {
    const auto viz = s.theme.visualizerType;
    if (s.settings.look == LOOK_OLD && look != LOOK_OLD) earlier_theme() = s.theme;
    if (look != LOOK_OLD) {
        s.settings.look = look;
        s.theme = theme_from_look(make_look(s.settings), viz);
    } else if (s.settings.look != LOOK_OLD) {
        s.settings.look = LOOK_OLD;
        s.theme = earlier_theme();
        s.theme.visualizerType = viz;
    }
}

void open_theme_picker(AppState& s, uint32_t seed) {
    s.themePicker = ThemePickerState{};
    s.themePicker.isOpen = true;
    s.themePicker.seed = seed | 1u;
    s.themePicker.before = s.settings;
    if (s.settings.look == LOOK_OLD) s.themePicker.row = PICK_EARLIER;
}

void theme_picker_undo(AppState& s) {
    const LookValues before = s.themePicker.before;
    const int now = s.settings.look;
    static_cast<LookValues&>(s.settings) = before;
    s.settings.look = now;   // apply_look sees which way it goes
    apply_look(s, before.look);
}

void theme_picker_step(AppState& s, int by) {
    LookValues& v = s.settings;
    const int row = s.themePicker.row, k = static_cast<int>(make_look(s.settings).kind);
    if (row == PICK_THEME) {
        apply_look(s, v.look == LOOK_OLD ? 0 : wrap(k + by, THEME_COUNT));
        return;
    }
    if (row == PICK_PALETTE) {
        v.lookPalette[k] = wrap(v.lookPalette[k] + by, palette_count());
        v.lookFont[k] = -1;   // a palette brings its own font and colours
        std::fill(std::begin(v.lookColors[k]), std::end(v.lookColors[k]), Argb{0});
    } else if (row == PICK_FONT) {
        const DxLook l = make_look(s.settings);
        int font = wrap(l.pal.font + by, dx_font_count());
        if (l.kind == ThemeKind::LINE && font == LINE_OWN_FONT) font = wrap(font + by, dx_font_count());   // the same letters as 0
        v.lookFont[k] = font == palette_at(v.lookPalette[k]).font ? -1 : font;
    } else if (row == PICK_SIZE) {
        v.lookSize = wrap(v.lookSize - 1 + by, 3) + 1;
    } else if (row == PICK_SIDE) {
        v.lookSide[k] = make_look(s.settings).sideLeft ? 2 : 1;
    } else if (row == PICK_PATTERN) {
        v.lookPattern[k] = wrap(v.lookPattern[k] + by, PATTERN_COUNT);
    } else if (row == PICK_REVERSE) {
        v.lookReverse = !v.lookReverse;
    } else {
        return;
    }
    apply_look(s, k);
}

void theme_picker_color(AppState& s, int by) {
    const ThemePickerState& e = s.themePicker;
    if (e.colorRow >= LOOK_COLORS) return;
    const DxLook l = make_look(s.settings);
    Argb(&v)[LOOK_COLORS] = s.settings.lookColors[static_cast<int>(l.kind)];
    colors_of_palette(l.written(), v);
    const int sh = 16 - 8 * e.colorColumn;
    const int ch = std::clamp(static_cast<int>(v[e.colorRow] >> sh & 0xFF) + by, 0, 255);
    v[e.colorRow] = (v[e.colorRow] & ~(Argb{0xFF} << sh)) | static_cast<Argb>(ch) << sh;
    apply_look(s, static_cast<int>(l.kind));
}

void theme_picker_random(AppState& s) {
    const int k = static_cast<int>(make_look(s.settings).kind);
    uint32_t seed = s.themePicker.seed;
    colors_of_palette(roll_palette(seed), s.settings.lookColors[k]);
    s.themePicker.seed = seed;
    apply_look(s, k);
}

void theme_picker_use_theme(AppState& s, const Theme& loaded) {
    const DxLook l = make_look(s.settings);
    colors_of_theme(loaded, l.written(), s.settings.lookColors[static_cast<int>(l.kind)]);
    apply_look(s, static_cast<int>(l.kind));
}

void draw_theme_picker(Canvas& c, const AppState& s) {
    const Dx d = dx_begin(c, s);
    const bool colors = s.themePicker.colors;
    const Rect r = d.p.frame_full(c, d.l, colors ? "COLOURS" : "THEME", -1, top_line(s, theme_name(d.l.kind)));
    if (colors) {
        draw_colors(d, s, r);
    } else {
        draw_cards(d, s, r);
        draw_rows(d, s, r);
    }
    d.p.key_hints(c, d.l, dx_fit(d, !s.statusMessage.empty() ? s.statusMessage
                                    : colors ? "A+D-PAD CHANGE   B BACK   SELECT HELP"
                                             : "D-PAD CHOOSE   A KEEP   B UNDO   SELECT HELP", r.w), r.x, 456);
}

}  // namespace pt::ui
