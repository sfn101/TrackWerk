#include "ui/themes/field_kit.h"

#include <algorithm>
#include <cstdlib>

#include "ui/parts_dx.h"

namespace pt::ui {

Field::Field(Canvas& canvas, const DxLook& look)
    : Desk(canvas, look), pan(look.pal.panel), X(look.sideLeft ? PANEL + 12 : 12), R(look.sideLeft ? DESIGN_W - 12 : DESIGN_W - PANEL - 12) {
}

Argb Field::sunk(Argb k, float f) const {
    Argb q = mix(k, bg, f);
    for (; f < 1.f && contrast_ratio(ink, q) < 4.5f; f += .05f) q = mix(k, bg, std::min(1.f, f + .05f));
    return q;
}

bool Field::number(const std::string& s) {
    if (s.empty() || Canvas::glyph_count(s) > 5 || s.find_first_of("abcdefghijklmnopqrstuvwxyz ") != std::string::npos) return false;
    return s.size() <= 3 || s.find_first_not_of("0123456789+-.%/#:") == std::string::npos;
}

void Field::digits(const std::string& s, int x, int y, int scale, Argb k) const {
    const int was = c.font_style();
    c.set_font_style(7);
    c.set_themed(true);
    c.draw_text(s, x, y, k, scale, scale);
    c.set_themed(false);
    if (l.pal.font > 16) c.set_palette_font(l.pal.font); else c.set_font_style(was);
}

// ── Controls ────────────────────────────────────────────────────────────────────────────────────

void Field::row_number(const std::string& s, int x, int y, int w, int h, int textY, bool playing, bool strong) const {
    const int up = raised(playing, x, y, h);
    r(x, y + h - up, w, up, ink);
    tc(s, x, w, textY, up > h / 2 ? bg : strong ? ink : soft);
}

void Field::cell(int x, int y, int w, int h, const std::string& label, const std::string& value, float bar, bool cur, Kind kind, int track) const {
    const Argb k = hue(track);
    if (kind != FIELD) {
        const std::string s = value.empty() ? nice(label) : nice(value);
        const int e = kind == OPENS ? 14 : 0;
        const std::string shown = fit(s, w - e - 6);
        const Argb f = cur ? k : low(track, .6f), q = cur ? on(k, INK) : ink;
        mark(cur, x, y, w, h);
        r(x, y, w, h, f);
        tc(shown, x, w - e, y + (h - 12) / 2, q);
        if (e) chev(x + (w - e + lw(shown)) / 2 + 8, y + h / 2 - 1, true, q);
        return;
    }
    const Argb lit = on(k, INK);
    mark(cur, x - 4, y - 1, w + 4, h + 2);
    if (cur) r(x - 4, y - 1, w + 4, h + 2, k);
    if (bar >= 0.f) {
        r(x, y + h - 2, w - 42, 2, cur ? edge(k) : pan);
        r(x, y + h - 2, int(float(w - 42) * std::clamp(bar, 0.f, 1.f)), 2, cur ? lit : k);
    }
    const int up = bar >= 0.f ? 1 : 0;
    // The value keeps its room; a long name gives way first.
    const bool big = !l.small && number(value) && vw(value) + 10 + lw(nice(label)) <= w - 4;
    const int most = label.empty() ? w - 6 : std::max(w - 14 - lw(nice(label)), w / 2 - 6);
    const std::string word = big ? value : fit(value, most);
    const int used = value.empty() ? 0 : big ? vw(value) : lw(word);
    if (!label.empty()) t(fit(nice(label), w - 4 - (used ? used + 8 : 0)), x, y + (h - 12) / 2 - 2 * up, cur ? lit : soft);
    if (value.empty()) return;
    const int vx = label.empty() && !big ? x + 2 : x + w - 4 - used;
    if (big) v(value, vx, y - up, h, cur ? lit : ink); else t(word, vx, y + (h - 12) / 2 - 2 * up, cur ? lit : ink);
}

void Field::tabs(int y, const std::vector<std::string>& names, int cur, int x0, int x1, int track, bool cursor) const {
    const int n = int(names.size());
    if (!n) return;
    const Argb k = hue(track), fill = cursor ? k : low(track);
    std::vector<std::string> s;
    int total = 0;
    for (const auto& name : names) { s.push_back(nice(name)); total += lw(s.back()); }
    float gap = std::min(26.f, float(x1 - x0 - total) / float(n));
    int first = 0;
    const bool over = gap < 10.f;
    if (over) {   // too many: the chosen one and those around it, an arrow at each side that has more
        gap = 16.f;
        const auto upto = [&](int from) { int sum = 0; for (int i = from; i <= std::min(cur + 1, n - 1); ++i) sum += lw(s[size_t(i)]) + 16; return sum; };
        while (first < cur && upto(first) > x1 - x0 - 32) ++first;
    }
    r(x0, y + 21, x1 - x0, 1, pan);
    float x = float(x0);
    if (first > 0) { chev(x0 + 2, y + 10, false, soft); x += 14.f; }
    for (int i = first; i < n; ++i) {
        const int tw = lw(s[size_t(i)]), w = int(gap + float(tw));
        if (over && int(x) + w > x1 - (i + 1 < n ? 14 : 0)) { chev(x1 - 9, y + 10, true, soft); break; }
        const bool a = i == cur;
        if (a) { r(int(x), y, w, 22, fill); r(int(x), y, w, 3, cursor ? edge(k) : k); }
        tc(s[size_t(i)], int(x), w, y + 6, a ? (cursor ? on(k, INK) : ink) : soft);
        x += gap + float(tw);
    }
}

void Field::head(int x, int y, const std::string& s, int x1, int track) const {
    t(s, x, y + 2, on(bg, hue(track)));
    const int a = x + lw(s) + 10;
    r(a, y + 7, x1 - a, 3, hue(track));
}
void Field::tab_right(int right, int y, const std::string& s, int track) const {
    const Argb k = hue(track), q = on(k, INK);
    const int n = lw(s), w = n + 24, x = right - w, g = (w - n - 9) / 2;
    r(x, y, w, 18, k);
    t(s, x + g, y + 3, q);
    chev(x + w - g - 6, y + 8, true, q);
}
void Field::tab_down(int x, int y, int w, const std::string& s, int track) const {
    const Argb k = hue(track), q = on(k, INK);
    const int n = lw(s), x0 = x + (w - n - 15) / 2;
    r(x, y, w, 18, k);
    t(s, x0, y + 3, q);
    chev_down(x0 + n + 9, y + 6, q);
}

void Field::knob(int x, int y, int w, int h, const std::string& name, const std::string& value, float f, bool cur, bool big, int track) const {
    const Argb k = hue(track), fill = cur ? k : low(track), q = cur ? on(k, INK) : ink;
    const int thick = big ? 5 : 3, pad = big ? 10 : 8;
    mark(cur, x, y, w, h);
    r(x, y, w, h, fill);
    r(x, y, w, thick, cur ? edge(k) : low(track, .5f));
    r(x, y, int(float(w) * std::clamp(f, 0.f, 1.f)), thick, cur ? q : k);
    t(fit(nice(name), w - 2 * pad), x + pad, y + (big ? 14 : h < 44 ? 5 : 9), cur ? q : big ? ink : quiet(fill));
    if (value.empty()) return;
    const bool plain = number(value) && vw(value) <= w - 2 * pad;
    if (big && plain && h >= 80 && Canvas::text_width(value, 7, 7) <= w - 2 * pad) digits(value, x + pad, y + h - 46, 7, q);
    else if (big) t(fit(nice(value), w - 2 * pad, 18), x + pad, y + h - 30, q, 18);
    else if (plain) m(value, x + pad, y + h - (h < 44 ? 20 : 23), q);
    else t(fit(nice(value), w - 2 * pad), x + pad, y + h - (h < 44 ? 15 : 19), q);
}
void Field::toggle(int x, int y, int w, int h, const std::string& name, bool o, bool cur, int track) const {
    const Argb k = hue(track), fill = cur ? k : low(track), q = cur ? on(k, INK) : ink;
    mark(cur, x, y, w, h);
    r(x, y, w, h, fill);
    r(x, y, w, 3, cur ? edge(k) : o ? k : low(track, .5f));
    t(fit(nice(name), w - 16), x + 8, y + (h < 44 ? 5 : 9), cur ? q : quiet(fill));
    const int foot = y + h - (h < 44 ? 15 : 19);
    t(o ? "On" : "Off", x + 8, foot, o || cur ? q : quiet(fill));
    r(x + w - 38, foot - 1, 30, 12, cur ? edge(k) : low(track, .5f));
    r(x + w - (o ? 23 : 38), foot - 1, 15, 12, cur ? q : o ? k : dim);
}

void Field::plot(int x, int y, int w, int h, const DxPlot& p, int track) const {
    const Argb k = hue(track), under = low(track, .45f), ground = low(track, .86f);
    r(x, y, w, h, ground);
    const int nh = p.name.empty() ? 0 : 18, y0 = y + 4 + nh, hh = h - nh - 8;
    if (nh) t(fit(nice(p.name), w - 16), x + 8, y + 5, quiet(ground));
    if (p.line.empty() || hh < 2) return;
    const auto up = [&](float q) { return y0 + int((1.f - std::clamp(q, 0.f, 1.f)) * float(hh - 3)); };
    const int base = p.middle ? up(.5f) + 1 : y0 + hh;
    size_t i = 1;
    int before = -1;
    for (int j = 0; j < w; ++j) {
        const float at = float(j) / float(std::max(1, w - 1));
        while (i < p.line.size() && p.line[i].first < at) ++i;
        float v = p.line.back().second;
        if (i < p.line.size()) {
            const auto &a = p.line[i - 1], &b = p.line[i];
            const float run = b.first - a.first;
            v = run <= 0.f ? b.second : a.second + (b.second - a.second) * std::clamp((at - a.first) / run, 0.f, 1.f);
        }
        const int now = up(v), from = before < 0 ? now : before, m0 = std::min(from, now), m1 = std::max(from, now);
        r(x + j, std::min(now, base), 1, std::abs(base - now), under);
        r(x + j, m0, 1, m1 - m0 + 3, k);
        before = now;
    }
}

// A channel: the number under a bar of its colour, the field up to its fader, the sound rising in it.
void Field::strip(int x, int y, int w, int fh, const std::string& head, const std::string& who, const std::string& value, const std::string& note,
                  float fader, const float* level, bool audible, bool cur, int track) const {
    const Argb k = tk(track), q = audible ? k : mix(k, bg, .6f);
    r(x, y, w, 4, q);
    tc(fit(head, w), x, w, y + 7, ink);
    const int fy = y + 22, b = fy + fh, up = int(float(fh) * std::clamp(fader, 0.f, 1.f)), mid = x + w / 2;
    r(x, fy, w, fh, mix(q, bg, .84f));
    r(x, b - up, w, up, mix(q, bg, .6f));
    for (int ch = 0; ch < 2; ++ch) {
        const int lh = int(float(fh) * std::clamp(level[ch], 0.f, 1.f));
        r(ch ? mid + 1 : x, b - lh, ch ? x + w - mid - 1 : w / 2 - 1, lh, q);
    }
    r(x, b - up, w, 4, ink);
    int ty = b + 6;
    if (!who.empty()) { tc(fit(who, w - 1), x, w, ty, soft); ty += 16; }
    const int n = vw(value);
    if (cur) r(mid - n / 2 - 6, ty - 1, n + 12, 20, k);
    mark(cur, mid - n / 2 - 6, ty - 1, n + 12, 20);
    v(value, mid - n / 2, ty, 18, cur ? on(k, INK) : audible ? ink : soft);
    if (!note.empty()) tc(fit(note, w + 4), x, w, ty + 21, soft);
}

// ── The frames ──────────────────────────────────────────────────────────────────────────────────

void Field::hints(const std::string& s) const {
    if (s.empty()) return;   // the status line (draw_status_dx) says the keys of a page with a panel
    const std::string line = nice(s);
    if (lw(line) <= W - 28) { t(line, 14, 462, soft); return; }
    const auto lines = dx_wrap(theme_field(), l, line, W - 28);
    for (size_t i = 0; i < lines.size() && i < 2; ++i) t(i ? fit(lines[i], W - 28) : lines[i], 14, 454 + int(i) * 13, soft);
}

void Field::panel(const std::string& title, int track, const SidebarInfo& side) const {
    const int x = rail(), cur = std::clamp(track >= 0 ? track : side.currentTrack, 0, 15);
    const Argb f = tk(cur), q = on(f, INK);
    r(0, 0, W, 480, bg);
    r(x, 0, PANEL, 480, f);
    page_says(c, nice(title), track, side, true, {l.sideLeft ? PANEL : 0, 4, W - PANEL, 446});
    digits(std::to_string(cur + 1), x + 12, 14, cur > 8 ? 6 : 9, q);
    // The title, a word to a line beside the number.
    const std::string all = nice(title);
    const size_t cut = all.find(' ');
    const std::string one = all.substr(0, cut), two = cut == std::string::npos ? "" : all.substr(cut + 1);
    if (lw(one, 18) <= 60) t(one, x + 64, 18, q, 18); else t(fit(one, 64), x + 62, 22, q);
    if (lw(two, 18) <= 60) t(two, x + 64, 40, q, 18); else t(fit(two, 64), x + 62, 42, q);
    // The tracks. Sixteen stand closer, so the screen map keeps its place under them.
    const int pitch = side.tracks > 8 ? 15 : 20, first = 80;
    const int here = c.tween(0x7100000u, cur * pitch);
    r(x, first + here - 1, PANEL, pitch, q);
    for (int i = 0; i < side.tracks; ++i) {
        const int y = first + i * pitch, ty = y + (pitch - 14) / 2;
        const bool under = std::abs(here - i * pitch) < pitch / 2;
        const Argb k = under ? f : side.audible[i] ? q : on(f, mix(q, f, .4f));
        t(std::to_string(i + 1), x + 10, ty, k);
        const int n = side.note[i].empty() ? 0 : lw(side.note[i]);
        if (n) tr(side.note[i], x + 120, ty, k);
        t(fit(nice(side.name[i]), 84 - (n ? n + 6 : 0)), x + 32, ty, k);
    }
    theme_field().page_map(c, l, side, {x + 4, 332, PANEL - 8, 90});
    if (!side.page.empty()) t(side.page, x + 10, 436, q);
    const std::string bpm = std::to_string(side.tempo) + " BPM";
    t(bpm, x + 10, 456, q);
    if (side.playing) tri(x + 18 + lw(bpm), 457, q);
}

void Field::full(const std::string& s, int track, const SidebarInfo& side) const {
    const int cur = std::max(0, track >= 0 ? track : side.currentTrack);
    const Argb f = tk(cur), q = on(f, INK);
    r(0, 0, W, 480, bg);
    r(0, 0, W, 46, f);
    page_says(c, nice(s), track, side, false, {0, 46, W, 404});
    const std::string n = std::to_string(cur + 1), bpm = std::to_string(side.tempo) + " BPM";
    digits(n, 14, 8, 6, q);
    const int x = 26 + Canvas::text_width(n, 6, 6), bx = W - 14 - lw(bpm, 18);
    t(bpm, bx, 7, q, 18);
    if (side.playing) tri(bx - 18, 11, q);
    if (!side.page.empty()) tr(side.page, W - 14, 28, q);
    t(fit(nice(s), bx - 30 - x, 18), x, 7, q, 18);
    if (!side.subtitle.empty()) t(fit(nice(side.subtitle), W - 28 - x - (side.page.empty() ? 0 : lw(side.page) + 14)), x, 28, q);
}

}  // namespace pt::ui
