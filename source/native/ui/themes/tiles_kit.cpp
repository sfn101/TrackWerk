#include "ui/themes/tiles_kit.h"

#include <algorithm>

#include "ui/parts_dx.h"

namespace pt::ui {

Tiles::Tiles(Canvas& canvas, const DxLook& look)
    : Desk(canvas, look), pan(look.pal.panel), X(look.sideLeft ? 114 : 8), R(look.sideLeft ? DESIGN_W - 8 : DESIGN_W - 114) {
}

Argb Tiles::under(Argb k, Argb base, float f, Argb text) const {
    Argb q = mix(k, base, f);
    for (; f < 1.f && contrast_ratio(text, q) < 3.05f; f += .05f) q = mix(k, base, std::min(1.f, f + .05f));
    return q;
}

bool Tiles::number(const std::string& s) {
    if (s.empty() || Canvas::glyph_count(s) > 5 || s.find_first_of("abcdefghijklmnopqrstuvwxyz ") != std::string::npos) return false;
    return s.size() <= 3 || s.find_first_not_of("0123456789+-.%/#:") == std::string::npos;
}

void Tiles::digits(const std::string& s, int x, int y, int scale, Argb k) const {
    const int was = c.font_style();
    c.set_font_style(7);
    c.set_themed(true);
    c.draw_text(s, x, y, k, scale == 3 ? 2 : scale, scale);
    c.set_themed(false);
    if (l.pal.font > 16) c.set_palette_font(l.pal.font); else c.set_font_style(was);
}

// ── Controls ────────────────────────────────────────────────────────────────────────────────────

void Tiles::row_number(const std::string& s, int x, int y, int w, int h, int textY, bool playing, bool strong) const {
    const int on = laid(playing, x, y, w);
    r(x, y, on, h, ink);
    tc(s, x, w, textY, on > w / 2 ? bg : strong ? ink : soft);
}

void Tiles::cell(int x, int y, int w, int h, const std::string& label, const std::string& value, float bar, bool cur, Kind kind, int track) const {
    const Argb k = tk(track);
    mark(cur, x, y, w, h);
    if (kind != FIELD) {
        const std::string s = value.empty() ? nice(label) : nice(value);
        const int e = kind == OPENS ? 14 : 0;
        const std::string shown = fit(s, w - e - 6);
        const Argb f = cur ? k : mix(k, bg, .35f), q = on(f, INK);
        r(x, y, w, h, f);
        tc(shown, x, w - e, y + (h - 12) / 2, q);
        if (e) chev(x + (w - e + lw(shown)) / 2 + 8, y + h / 2 - 1, true, q);
        return;
    }
    const int filled = bar < 0.f ? 0 : int(float(w) * std::clamp(bar, 0.f, 1.f));
    const Argb fill = cur ? k : under(k, pan, .6f, ink);
    r(x, y, w, h, cur ? ink : pan);
    r(x, y, filled, h, fill);
    // The value keeps its room; a long name gives way first.
    const bool big = !l.small && number(value) && vw(value) + 14 + lw(nice(label)) <= w - 8;
    const int most = label.empty() ? w - 16 : std::max(w - 24 - lw(nice(label)), w / 2 - 8);
    const std::string word = big ? value : fit(value, most);
    const int used = value.empty() ? 0 : big ? vw(value) : lw(word);
    const auto text_on = [&](int at, Argb wanted) { return on(filled > at - x ? fill : cur ? ink : pan, wanted); };
    if (!label.empty()) t(fit(nice(label), w - 8 - (used ? used + 14 : 8)), x + 8, y + (h - 12) / 2, text_on(x + 8, cur ? INK : ink));
    if (value.empty()) return;
    const int vx = label.empty() && !big ? x + 8 : x + w - (big ? 6 : 8) - used;
    const Argb kv = text_on(vx, cur ? bg : ink);
    if (big) v(value, vx, y, h, kv); else t(word, vx, y + (h - 12) / 2, kv);
}

void Tiles::tabs(int y, const std::vector<std::string>& names, int cur, int x0, int x1, int track, bool cursor) const {
    const int n = int(names.size());
    if (!n) return;
    const Argb k = cursor ? ink : tk(std::max(0, track));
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
    float x = float(x0);
    if (first > 0) { chev(x0 + 2, y + 10, false, soft); x += 14.f; }
    for (int i = first; i < n; ++i) {
        const int tw = lw(s[size_t(i)]), w = int(gap + float(tw));
        if (over && int(x) + w > x1 - (i + 1 < n ? 14 : 0)) { chev(x1 - 9, y + 10, true, soft); break; }
        const bool a = i == cur;
        r(int(x), y, w - 3, 22, a ? k : pan);
        tc(s[size_t(i)], int(x), w - 3, y + 5, a ? on(k, INK) : quiet());
        x += gap + float(tw);
    }
}

void Tiles::head(int x, int y, const std::string& s, int x1, int track) const {
    t(s, x, y + 2, ink);
    const int a = x + lw(s) + 10;
    r(a, y + 7, x1 - a, 3, tk(std::max(0, track)));
}
void Tiles::tab_right(int right, int y, const std::string& s, int track) const {
    const Argb k = tk(std::max(0, track)), q = on(k, INK);
    const int n = lw(s), w = n + 24, x = right - w, g = (w - n - 9) / 2;
    r(x, y, w, 18, k);
    t(s, x + g, y + 3, q);
    chev(x + w - g - 6, y + 8, true, q);
}
void Tiles::tab_down(int x, int y, int w, const std::string& s, int track) const {
    const Argb k = tk(std::max(0, track)), q = on(k, INK);
    const int n = lw(s), x0 = x + (w - n - 15) / 2;
    r(x, y, w, 18, k);
    t(s, x0, y + 3, q);
    chev_down(x0 + n + 9, y + 6, q);
}

void Tiles::knob(int x, int y, int w, int h, const std::string& name, const std::string& value, float f, bool cur, bool big, int track) const {
    f = std::clamp(f, 0.f, 1.f);
    const Argb k = tk(std::max(0, track)), e = cur ? k : under(k, pan, .6f, ink), q = cur ? ink : pan;
    mark(cur, x, y, w, h);
    r(x, y, w, h, q);
    const int tall = int(float(h) * f), wide = int(float(w) * f), pad = big ? 10 : 8;
    if (big) r(x, y + h - tall, w, tall, e); else r(x, y, wide, h, e);
    const auto at = [&](int ty) { return on((big ? ty >= h - tall : wide > pad) ? e : q, cur ? INK : ink); };
    t(fit(nice(name), w - 2 * pad), x + pad, y + (big ? 10 : h < 44 ? 3 : 7), at(16));
    if (value.empty()) return;
    const bool plain = number(value) && vw(value) <= w - 2 * pad;
    if (big && plain && Canvas::text_width(value, 5, 5) <= w - 2 * pad) digits(value, x + pad, y + h - 36, 5, at(h - 24));
    else if (big) t(fit(nice(value), w - 2 * pad, 18), x + pad, y + h - 30, at(h - 21), 18);
    else if (plain) m(value, x + pad, y + h - (h < 44 ? 20 : 23), at(0));
    else t(fit(nice(value), w - 2 * pad), x + pad, y + h - (h < 44 ? 15 : 19), at(0));
}
void Tiles::toggle(int x, int y, int w, int h, const std::string& name, bool o, bool cur, int track) const {
    const Argb q = cur ? ink : pan, kt = cur ? on(q, bg) : ink;
    mark(cur, x, y, w, h);
    r(x, y, w, h, q);
    t(fit(nice(name), w - 16), x + 8, y + (h < 44 ? 3 : 7), kt);
    t(o ? "On" : "Off", x + 8, y + h - (h < 44 ? 15 : 19), o || cur ? kt : quiet());
    const int ty = y + h - (h < 44 ? 16 : 20);
    r(x + w - 38, ty, 30, 12, bg);
    r(x + w - (o ? 23 : 38), ty, 15, 12, o ? tk(std::max(0, track)) : dim);
}

void Tiles::plot(int x, int y, int w, int h, const DxPlot& p, int track) const {
    r(x, y, w, h, pan);
    const int nh = p.name.empty() ? 0 : 18, x0 = x + 4, ww = w - 8, y0 = y + 4 + nh, hh = h - 8 - nh, n = ww / 6;
    if (nh) t(fit(nice(p.name), w - 16), x + 8, y + 5, quiet());
    if (p.line.empty()) return;
    const auto level = [&](float at) {   // the curve's height at `at`
        size_t i = 1;
        while (i < p.line.size() && p.line[i].first < at) ++i;
        if (i >= p.line.size()) return p.line.back().second;
        const auto &a = p.line[i - 1], &b = p.line[i];
        const float run = b.first - a.first;
        return run <= 0.f ? b.second : a.second + (b.second - a.second) * std::clamp((at - a.first) / run, 0.f, 1.f);
    };
    const auto up = [&](float q) { return float(y0) + (1.f - std::clamp(q, 0.f, 1.f)) * float(hh - 1); };
    for (int i = 0; i < n; ++i) {
        float a = up(level((float(i) + .5f) / float(n))), b = p.middle ? up(.5f) : float(y0 + hh);
        if (a > b) std::swap(a, b);
        r(x0 + i * 6, int(a), 5, std::max(2, int(b - a)), tk(std::max(0, track)));
    }
}
void Tiles::level(int x, int y, int w, float f, int track) const {
    const int n = w / 8;
    for (int i = 0; i < n; ++i) r(x + i * 8, y, 6, 8, float(i) < float(n) * f ? tk(std::max(0, track)) : pan);
}

// ── The frames ──────────────────────────────────────────────────────────────────────────────────

void Tiles::title(const std::string& s, const std::string& sub, int right) const {
    const std::string big = fit(nice(s), right - X, 18);
    t(big, X, 12, ink, 18);
    const int x = X + 14 + lw(big, 18);
    if (!sub.empty() && right - x > 30) t(fit(nice(sub), right - x), x, 17, soft);
}

void Tiles::hints(const std::string& s) const {
    if (s.empty()) return;   // the status line (draw_status_dx) says the keys of a page with a sidebar
    const std::string line = nice(s);
    if (lw(line) <= W - 16) { t(line, 8, 459, soft); return; }
    const auto lines = dx_wrap(theme_tiles(), l, line, W - 16);
    for (size_t i = 0; i < lines.size() && i < 2; ++i) t(i ? fit(lines[i], W - 16) : lines[i], 8, 452 + int(i) * 14, soft);
}

void Tiles::side_bar(const SidebarInfo& side, int bpmY) const {
    const int x = rail(), pitch = side.tracks > 12 ? 19 : 23;   // 16 tracks and the screen map both fit
    for (int i = 0; i < side.tracks; ++i) {
        const int y = 12 + i * pitch, h = pitch - 2, ty = y + (h - 12) / 2;
        const bool lit = side.audible[i] && (!side.playing || !side.note[i].empty());
        const Argb q = lit ? tk(i) : pan, k = lit ? on(q, INK) : quiet();
        r(x, y, 105, h, q);
        t(std::to_string(i + 1), x + 5, ty, k);
        tr(side.note[i].empty() ? "-" : side.note[i], x + 101, ty, k);
    }
    if (!side.page.empty()) t(side.page, x, 419, ink);
    t(std::to_string(side.tempo) + " BPM", x, bpmY, ink, 18);
}

void Tiles::full(const std::string& s, int track, const SidebarInfo& side) const {
    page_says(c, nice(s), track, side, false, {0, 40, W, 410});
    r(0, 0, W, 480, bg);
    const std::string bpm = std::to_string(side.tempo) + " BPM", big = nice(s);
    const int bx = W - 8 - lw(bpm, 18);
    t(big, 8, 12, ink, 18);
    t(bpm, bx, 12, ink, 18);
    if (side.playing) tri(bx - 18, 16, ink);
    if (!side.page.empty()) tr(side.page, bx - 34, 16, soft);
    int x = 20 + lw(big, 18);
    const int end = bx - 34 - (side.page.empty() ? 0 : lw(side.page) + 14);
    if (track >= 0) {
        std::string name = "Track " + std::to_string(track + 1);
        const int n = lw(name) + 12;
        r(x, 10, n, 21, tk(track));
        t(name, x + 6, 14, on(tk(track), INK));
        x += n + 12;
    }
    if (!side.subtitle.empty() && end - x > 30) t(fit(nice(side.subtitle), end - x), x, 15, soft);
}

}  // namespace pt::ui
