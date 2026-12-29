// POCKET's pieces (theme_pocket.h). Sizes come from the approved drawings (specs/themes/*-pocket.png).

#include "ui/look_dx.h"
#include "ui/themes/theme_pocket.h"

#include <algorithm>
#include <cstdlib>

#include "ui/helpers.h"
#include "ui/parts_dx.h"
#include "ui/smooth.h"

namespace pt::ui {

namespace {
constexpr int BIG_FONT = 7;   // the block digits of the value at the top, and the shared code's own style

// The value of a short setting stands in cells of 12 px, so digits do not dance; longer words are plain text.
bool in_cells(const std::string& s) { return s != "%" && s != "OFF" && s != "Off" && s != "ON" && s != "On" && Canvas::glyph_count(s) <= 3; }   // "%" is wider than a cell; on and off are words

}  // namespace

// ── The pen ──────────────────────────────────────────────────────────────────────────────────────

Argb PocketPen::mix(Argb a, Argb b, float f) {
    Argb out = 0xFF000000u;
    for (int shift = 0; shift < 24; shift += 8) {
        const int x = int(a >> shift & 0xFF), y = int(b >> shift & 0xFF);
        out |= Argb(std::clamp(int(float(x) + float(y - x) * f), 0, 255)) << shift;
    }
    return out;
}

void PocketPen::l(const std::string& s, int x, int y, Argb k, int size) const {
    if (s.empty()) return;
    c.set_themed(true);
    if (font == FONT_DEFAULT) c.set_font_style(0);
    c.draw_label(s, x, y, k, size);
    if (font == FONT_DEFAULT) c.set_font_style(BIG_FONT);
    c.set_themed(false);
}

std::string PocketPen::fit(const std::string& s, int w, int size) const {
    if (lw(s, size) <= w) return s;
    std::string t = s;
    while (!t.empty() && lw(t + "..", size) > w) {
        while (!t.empty() && (static_cast<unsigned char>(t.back()) & 0xC0) == 0x80) t.pop_back();   // a whole letter
        if (!t.empty()) t.pop_back();
    }
    return t.empty() ? t : t + "..";
}

void PocketPen::m(const std::string& s, int x, int y, Argb k) const {
    c.set_themed(true);
    if (font == FONT_DEFAULT) c.set_font_style(0);
    c.draw_label_cells(s, x, y, k, 18, 12);
    if (font == FONT_DEFAULT) c.set_font_style(BIG_FONT);
    c.set_themed(false);
}

void PocketPen::g(const std::string& s, int x, int y, Argb k, int scale) const {
    c.set_themed(true);
    c.draw_text(s, x, y, k, scale, scale);
    c.set_themed(false);
}

void PocketPen::rr(int x, int y, int w, int h, int q, Argb k) const {
    if (smooth::on(c)) return smooth::round(c, x, y, w, h, q, k);
    for (int j = 0; j < h; ++j) {
        const int e = std::max(q - j, q - (h - 1 - j));
        const double z = e > 0 ? q - std::sqrt(std::max(0., double(q * q) - (e - .5) * (e - .5))) : 0;
        const int i = int(z + .5);
        r(x + i, y + j, w - 2 * i, 1, k);
    }
}

void PocketPen::ol(int x, int y, int w, int h, int q, Argb edge, Argb in) const {
    rr(x, y, w, h, q, edge);
    rr(x + 1, y + 1, w - 2, h - 2, std::max(0, q - 1), in);
}

void PocketPen::disc(int x, int y, int radius, Argb k) const {
    if (smooth::on(c)) return smooth::disc(c, x, y, radius + .3, k);
    for (int j = -radius; j <= radius; ++j) {
        const int w = int(std::sqrt(double(radius * radius - j * j)));
        r(x - w, y + j, 2 * w + 1, 1, k);
    }
}

void PocketPen::px(int x, int y, double a, Argb k) const {
    if (a <= 0) return;
    c.fill_rect(x, y, 1, 1, a >= 1 ? k : (k & 0xFFFFFFu) | Argb(int(a * 255)) << 24);
}

void PocketPen::track(const std::vector<std::pair<double, double>>& points, double w, Argb k) const {
    if (smooth::on(c)) return smooth::stroke(c, points, w, k);
    double x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9;
    for (const auto& p : points) x0 = std::min(x0, p.first), y0 = std::min(y0, p.second), x1 = std::max(x1, p.first), y1 = std::max(y1, p.second);
    for (int j = int(y0 - w - 1); j <= int(y1 + w + 1); ++j)
        for (int i = int(x0 - w - 1); i <= int(x1 + w + 1); ++i) {
            double near = 1e9;
            for (size_t n = 0; n + 1 < points.size(); ++n) {
                const double ax = points[n].first, ay = points[n].second, dx = points[n + 1].first - ax, dy = points[n + 1].second - ay;
                const double len = dx * dx + dy * dy, t = len > 0 ? std::clamp(((i - ax) * dx + (j - ay) * dy) / len, 0., 1.) : 0;
                near = std::min(near, std::hypot(i - ax - t * dx, j - ay - t * dy));
            }
            px(i, j, w / 2 + .5 - near, k);
        }
}

void PocketPen::chev(int x, int y, bool right, Argb k) const {
    for (int j = 0; j < 5; ++j)
        for (int s : {-1, 1}) r(right ? x + j : x + 4 - j, y + s * (4 - j), 2, 2, k);
}

void PocketPen::down(int x, int y, char dir, Argb k) const {
    for (int j = 0; j < 5; ++j)
        for (int e : {-1, 1}) r(x + e * (4 - j), dir == '^' ? y + 4 - j : y + j, 2, 2, k);
}

void PocketPen::cell(int x, int y, int w, int h, const std::string& label, const std::string& value, float level, bool cur, bool word) const {
    const int right = x + w - 6;
    if (cur) cursor(x - 4, y - 1, w + 4, h + 2, 5);
    const Argb a = cur ? bg : soft, b = cur ? bg : ink;
    const bool bar = level >= 0.f;
    if (bar) {
        const int n = (w - 40) / 8, f8 = c.tween(0xE1000000u | uint32_t(x) << 12 | uint32_t(y), int(std::min(level, 1.f) * 255.f + .5f));
        for (int z = 0; z < n; ++z) r(x + z * 8, y + h - 4, 6, 3, z < (f8 * n + 127) / 255 ? b : mix(bg, ink, cur ? .7f : .16f));
    }
    const int room = value.empty() ? w - 4 : right - (word ? lw(value) : vw(value)) - 2 - x - 6;
    l(fit(label, room), x, y + (h - 12) / 2 - (bar ? 2 : 0), a);
    if (word) lr(value, right - 2, y + (h - 12) / 2 - (bar ? 2 : 0), b);
    else v(value, right - vw(value) - 2, y - (bar ? 2 : 0), h, b);
}

void PocketPen::button(int x, int y, int w, int h, const std::string& s, bool cur) const {
    if (cur) cursor(x, y, w, h, 5);
    else ol(x, y, w, h, 5, ink, bg);
    lc(fit(s, w - 8), x, w, y + (h - 12) / 2, cur ? bg : ink);
}

void PocketPen::head(const std::string& s, int x, int y, int right) const {
    l(s, x, y + 2, ink);
    const int a = x + lw(s) + 10;
    r(a, y + 7, right - a, 1, dim);
}

// ── The look ─────────────────────────────────────────────────────────────────────────────────────

void PocketTheme::light(DxLook& l, int track) const {
    const Argb glow = l.chosen.track[track & 7];
    // The dark is the track's own colour nearly black; a palette whose tracks are dark gets a light one.
    Argb dark = PocketPen::mix(glow, 0xFF10131Au, .9f);
    if (contrast_ratio(glow, dark) < 4.5f) dark = PocketPen::mix(glow, 0xFFFFFFFFu, .97f);
    const Argb bg = l.reverse ? dark : glow, ink = l.reverse ? glow : dark;
    l.lit = true;
    l.body = ink;
    l.pal.ground = bg;
    l.pal.text = ink;
    l.pal.label = PocketPen::mix(bg, ink, l.reverse ? .72f : .68f);
    l.pal.empty = PocketPen::mix(bg, ink, .35f);
    l.pal.panel = PocketPen::mix(bg, ink, .13f);
    // A weak pair of colours needs a stronger soft ink, on the panels too.
    for (float t = .7f; t < 1.f && contrast_ratio(l.pal.label, l.pal.panel) < 3.2f; t += .04f) l.pal.label = PocketPen::mix(bg, ink, t);
    for (Argb& t : l.pal.track) t = ink;
}

DxLook PocketTheme::body_look(const DxLook& l) const {
    if (!l.lit) return l;
    DxLook b = l;
    const Argb base = l.body, glow = l.pal.ground;
    b.lit = false;
    b.pal = l.chosen;
    b.pal.ground = base;
    if (l.reverse) {
        b.pal.text = glow;
        b.pal.label = PocketPen::mix(base, glow, .72f);
        b.pal.panel = PocketPen::mix(base, glow, .16f);
        b.pal.empty = PocketPen::mix(base, glow, .35f);
        for (float t = .76f; t < 1.f && contrast_ratio(b.pal.label, b.pal.panel) < 3.2f; t += .04f) b.pal.label = PocketPen::mix(base, glow, t);
        return b;
    }
    const Argb away = contrast_ratio(base, 0xFFFFFFFFu) > 4.5f ? 0xFFFFFFFFu : 0xFF10131Au;
    b.pal.panel = PocketPen::mix(base, away, .1f);
    if (contrast_ratio(b.pal.text, b.pal.panel) < 4.5f) b.pal.text = PocketPen::mix(base, away, .92f);
    if (contrast_ratio(b.pal.label, b.pal.panel) < 3.5f) b.pal.label = PocketPen::mix(base, away, .72f);
    if (contrast_ratio(b.pal.empty, base) < 2.f) b.pal.empty = PocketPen::mix(base, away, .4f);
    return b;
}

Rect PocketTheme::status_rect(const DxLook& l) const { return {14 + shift(l), 462, DESIGN_W - 136, 10}; }

std::string PocketTheme::say(const std::string& s) {
    for (char ch : s) if (ch >= 'a' && ch <= 'z') return s;   // written as it is meant
    static const char* const small[] = {"TO", "OF", "ON", "IS", "IT", "NO", "IN", "AT", "BY", "UP", "OR", "AS", "BE", "IF", "SO", "DO", "GO", "MY", "ST"};
    static const char* const names[] = {"NNA", "MCA", "MCB", "MCC", "SLE", "RK1", "RK2", "RK3", "RK4", "TK1", "TK2", "TK3", "TK4", "BPM", "LFO", "CPU", "MIDI", "USB", "TSP", "ADSR", "AHD", "ASIO", "WAV", "MP3", "OTT", "DB", "HZ", "KHZ", "MS", "VST", "PWM", "ROM", "RAM", "FM", "AM", "BBD", "MPE", "CC", "RMS", "LR", "XY", "ID"};
    std::string out, word;
    bool first = true;
    const auto flush = [&] {
        if (word.empty()) return;
        bool keep = word.size() == 1 && word != "A";
        for (char ch : word) keep |= ch >= '0' && ch <= '9';
        for (const char* n : names) keep |= word == n;
        if (word.size() == 2) {
            keep = true;
            for (const char* n : small) keep &= word != n;
        }
        if (!keep) for (size_t i = first ? 1 : 0; i < word.size(); ++i) if (word[i] >= 'A' && word[i] <= 'Z') word[i] = static_cast<char>(word[i] + 32);
        out += word;
        word.clear();
        first = false;
    };
    for (char ch : s) {
        const bool letter = (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '\'' || ch == '#';
        if (letter) { word += ch; continue; }
        flush();
        out += ch;
        if (ch == '.' || ch == ':' || ch == '?' || ch == '!') first = true;
    }
    flush();
    return out;
}

// ── The frame ────────────────────────────────────────────────────────────────────────────────────

void PocketTheme::shell(Canvas& c, const DxLook& l, const std::string& title, const SidebarInfo& side, bool full, bool tall, const std::string& extra) const {
    c.set_themed(true);
    if (l.pal.font != FONT_DEFAULT) c.set_palette_font(l.pal.font);
    else c.set_font_style(BIG_FONT);
    c.set_themed(false);
    const DxLook body = body_look(l);
    const PocketPen d(c, l), b(c, body);
    const Argb glow = l.pal.ground;   // the lamps, and what is written on the dark block
    const int w = DESIGN_W, x0 = full ? 0 : shift(l), sw = full ? w - 16 : w - 122;
    b.r(0, 0, w, DESIGN_H, b.bg);
    d.rr(8 + x0, 12, sw, tall ? 440 : 396, 9, glow);
    if (!tall) for (int i = 0; i < 16; ++i) {
        const int x = x0 + (full ? 31 + i * 38 + (i / 4) * 3 : 24 + i * 32 + (i / 4) * 2);
        const bool now = side.playing && i == side.step, on = now || (side.steps >> i & 1u);
        const Argb k = now ? 0xFFFFFFFFu : l.reverse ? b.ink : glow;
        if (on && !l.reverse) d.disc(x, 431, 11, PocketPen::mix(k, b.bg, .72f));
        d.disc(x, 431, 8, on ? k : b.pan);
    }
    const int current = std::max(0, side.currentTrack);
    head_.title = title;
    head_.line = "Track " + std::to_string(current + 1);
    if (current < 8 && !side.name[current].empty()) head_.line += "  " + side.name[current];
    if (!extra.empty()) head_.line += "     " + extra;
    head_.column.clear();
    head_.x = x0;
    head_.width = sw;
    head_.tempo = side.tempo;
    head_.playing = full && side.playing;
    head_.live = true;
    head_.bottom = tall ? 452 : 408;
    page_says(c, say(title), -1, side, !full, {full ? 12 : x0 + 12, 68, full ? w - 24 : sw - 8, (tall ? 452 : 408) - 70});
    c.mark_strip({0, 0, 0, 0});   // the screen's top line holds the value, not the scope
    if (full) {
        if (!side.page.empty()) b.lr(side.page, w - 18, 460, b.ink);
        const int room = w - 36 - (side.page.empty() ? 0 : PocketPen::lw(side.page) + 12);
        std::string one = say(side.hints), two;
        if (!tall && PocketPen::lw(one) > room) {   // long keys: two lines
            size_t cut = one.size();
            while (cut && PocketPen::lw(one.substr(0, cut)) > room) cut = cut ? one.rfind(' ', cut - 1) : 0, cut = cut == std::string::npos ? 0 : cut;
            if (cut) two = one.substr(one.find_first_not_of(' ', cut)), one.resize(cut);
        }
        if (!one.empty()) b.l(b.fit(one, room), 18, two.empty() ? 460 : 451, b.soft);
        if (!two.empty()) b.l(b.fit(two, room), 18, 465, b.soft);
        return;
    }
    const int sx = l.sideLeft ? 2 : w - 106, rows = std::min(side.tracks, 16);
    for (int t = 0; t < rows; ++t) {
        const int y = 18 + t * 23;
        if (t == side.currentTrack) b.rr(sx + 1, y - 11, 103, 22, 6, b.pan);
        const Argb k = side.audible[t] ? body.pal.track[t & 7] : b.pan;
        b.disc(sx + 13, y, 9, k);
        b.lc(std::to_string(t + 1), sx + 2, 23, y - 6, side.audible[t] ? body.ink_on(k) : b.soft);
        const std::string note = side.note[t].empty() ? "-" : side.note[t];
        b.l(Canvas::clip_label(side.name[t], 101 - 28 - PocketPen::lw(note) - 5, 12), sx + 28, y - 6, side.audible[t] ? b.ink : b.soft);
        b.lr(note, sx + 101, y - 6, b.soft);
    }
    const int foot = std::max(352, rows * 23 + 11);
    page_map(c, body, side, {sx + 1, foot, 103, 456 - foot > 100 ? 100 : 456 - foot});
    if (side.playing) b.l("Playing", sx + 8, 460, b.soft);
    if (!side.page.empty()) b.lr(side.page, sx + 101, 460, b.ink);
}

void PocketTheme::show(Canvas& c, const DxLook& l, const std::string& what, const std::string& value) const {
    if (!head_.live || head_.width <= 0) return;
    Canvas::OriginScope at(c, head_.x);
    Canvas::ClipScope all(c, 0, 0, DESIGN_W, DESIGN_H);
    const PocketPen d(c, l);
    const int right = head_.width - 10;
    c.forget_text({16, 17, head_.width - 16, 48});
    d.rr(16, 17, head_.width - 16, 48, 6, d.ink);
    d.lr(head_.title, right, 22, d.bg, 18);
    const std::string tempo = std::to_string(head_.tempo) + " BPM";
    d.lr(tempo, right, 45, d.bg);
    int free = right - PocketPen::lw(tempo) - 12;
    if (head_.playing) {
        const int x = right - 16 - PocketPen::lw(tempo);
        for (int j = 0; j < 9; ++j) d.r(x + j, 46 + j / 2, 1, 9 - j / 2 * 2, d.bg);
        free = x - 12;
    }
    int bx = 28;
    const int n = Canvas::glyph_count(value), room = right - PocketPen::lw(head_.title, 18) - 40;
    if (n > 0 && n <= 3) {
        d.g(value, 28, 24, d.bg, 7);
        bx = 44 + Canvas::text_width(value, 7, 7);
    } else if (n == 4) {
        d.g(value, 28, 29, d.bg, 5);
        bx = 44 + Canvas::text_width(value, 5, 5);
    } else if (n > 0) {   // a word: as large as it can stand beside the title
        const std::string word = d.fit(value, room / 2, 18);
        d.l(word, 28, 32, d.bg, 18);
        bx = 44 + PocketPen::lw(word, 18);
    }
    d.l(d.fit(what, right - PocketPen::lw(head_.title, 18) - 12 - bx, 18), bx, 22, d.bg, 18);
    d.l(d.fit(head_.line, free - bx), bx, 45, d.bg);
}

Rect PocketTheme::frame(Canvas& c, const DxLook& l, const std::string& title, int, const SidebarInfo& side) const {
    shell(c, l, title, side, false, true, side.subtitle);
    const size_t cut = title.rfind(' ');
    const std::string number = cut == std::string::npos ? "" : title.substr(cut + 1);
    const bool numbered = !number.empty() && number.size() <= 3;
    show(c, l, say(numbered ? title.substr(0, cut) : title), numbered ? number : "");
    return {18 + shift(l), 68, DESIGN_W - 140, 384};
}

Rect PocketTheme::frame_full(Canvas& c, const DxLook& l, const std::string& title, int, const SidebarInfo& side) const {
    // The Studio, the sampler and the sounds are drawn with the lamps; they lay themselves out for it.
    const bool lamps = title.rfind("STUDIO ", 0) == 0 || title == "SAMPLER" || title == "SOUNDS" || title == "SYNTHS" || title == "ENGINES";
    shell(c, l, title, side, true, !lamps, side.subtitle);
    show(c, l, say(title), "");
    return lamps ? Rect{18, 72, DESIGN_W - 36, 326} : Rect{18, 68, DESIGN_W - 36, 384};
}

void PocketTheme::page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const {
    const PocketPen b(c, l);
    const ScreenMap& m = side.map;
    const int edge = 6, cw = (r.w - 2 * edge) / ScreenMap::COLS, ch = r.h / ScreenMap::ROWS;
    for (int row = 0; row < ScreenMap::ROWS; ++row)
        for (int col = 0; col < ScreenMap::COLS; ++col) {
            const std::string& s = m.label[row][col];
            if (s.empty()) continue;
            const bool lit = row == m.litRow && col == m.litCol, main = row == ScreenMap::MAIN;
            const int w = PocketPen::lw(s), x = r.x + edge + col * cw + (cw - w) / 2 + (!main && s.size() == 1 ? 4 : 0), y = r.y + row * ch;
            if (lit) b.rr(std::min(x - 3, x + (w - 18) / 2), y - 1, std::max(w + 6, 18), std::min(ch, 17), 4, b.ink);
            b.l(s, x, y + 1, lit ? b.bg : main ? b.ink : b.soft);
        }
    const int mid = r.y + ScreenMap::MAIN * ch + 7;
    if (m.left)  b.chev(r.x, mid - 1, false, b.soft);
    if (m.right) b.chev(r.x + r.w - 6, mid - 1, true, b.soft);
}

// ── Texts and grid ───────────────────────────────────────────────────────────────────────────────

int PocketTheme::text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size) const {
    if (l.lit && head_.live && y >= head_.bottom) {   // under the lit screen: the inks of the case
        const DxLook body = body_look(l);
        return text(c, body, s, x, y, ink == l.pal.label || ink == l.label_ink() ? body.pal.label : body.pal.text, size);
    }
    const PocketPen d(c, l);
    if (size < 15) d.l(say(s), x, y - 2, ink);
    else if (size >= 40) d.l(s, x, y - 2, ink, 26);
    else if (in_cells(s)) d.m(s, x, y - 2, ink);
    else d.l(s, x, y - 2, ink, 18);
    return text_width(l, s, size);
}

int PocketTheme::text_width(const DxLook&, const std::string& s, int size) const {
    if (size < 15) return PocketPen::lw(say(s));
    if (size >= 40) return PocketPen::lw(s, 26);
    return in_cells(s) ? PocketPen::vw(s) : PocketPen::lw(s, 18);
}

void PocketTheme::box(Canvas& c, const DxLook& l, int x, int y, int w, int h, Argb fill) const {
    PocketPen(c, l).rr(x, y, w, h, std::min(5, h / 3), fill);
}

// The start-up and idle pictures: the lit screen alone in its case.
Rect PocketTheme::backdrop(Canvas& c, const DxLook& l) const {
    const PocketPen d(c, l);
    head_.live = false;
    d.r(0, 0, DESIGN_W, DESIGN_H, l.body);
    d.rr(8, 8, DESIGN_W - 16, DESIGN_H - 16, 9, d.bg);
    return {12, 12, DESIGN_W - 24, DESIGN_H - 24};
}

// ── Motion ───────────────────────────────────────────────────────────────────────────────────────
// An LCD is slow to clear: the dark block leaves a fading ghost on its way, for the cursor and the playing row;
// a value fills its segments one after the other (ring, value_bar, cell).

bool PocketTheme::cursor_trail(Canvas& c, const DxLook& l, int x, int y, int w, int h, float fade) const {
    PocketPen(c, l).rr(x, y, w, h, std::min(5, h / 3), with_alpha(l.pal.text, .45f * fade));
    return true;
}

void PocketPen::playing(int x, int y, int w, int h, bool lead) const {
    r(x, y, w, h, ink);
    if (!lead) return;
    const int at = c.tween(0xE0000000u | uint32_t(x), y, true);
    if (at < y) r(x, at, w, std::min(h, y - at), with_alpha(ink, .35f));
}

void PocketTheme::column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track, bool current) const {
    const PocketPen d(c, l);
    const std::string t = say(s);
    if (current) head_.column = t;
    if (track >= 0 && w > 0) {
        if (current) d.rr(x, y - 3, w, 14, 4, d.ink);
        d.lc(t, x, w, y - 2, current ? d.bg : d.ink);
    } else d.l(t, x, y - 2, current ? d.ink : d.soft);
}

void PocketTheme::cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int) const {
    const PocketPen d(c, l);
    const bool cur = st == CellState::CURSOR, dashes = s.find_first_not_of('-') == std::string::npos;
    if (cur) d.cursor(x, y, w, h + 1, 4), show(c, l, head_.column, s);
    if (st == CellState::SELECTED) d.rr(x, y, w, h + 1, 4, d.tint(.3f));
    if (st == CellState::PLAYING) d.r(x, y + h - 2, w, 3, d.ink);
    if (s.empty()) return;   // only the block under a text of its own
    if (dashes) { d.r(x + w / 2 - 4, y + h / 2 - 1, 8, 2, cur ? d.bg : st == CellState::SELECTED ? d.ink : d.dim); return; }
    const Argb k = cur ? d.bg : st == CellState::EMPTY || st == CellState::DIM ? d.dim : st == CellState::SOFT ? d.soft : d.ink;
    if (in_cells(s) && PocketPen::vw(s) <= w) d.v(s, x + (w - PocketPen::vw(s)) / 2, y, h, k);
    else if (PocketPen::lw(s, 18) <= w) d.lc(s, x, w, y + (h - 18) / 2 - 1, k, 18);
    else d.lc(d.fit(s, w), x, w, y + (h - 12) / 2, k);
}

void PocketTheme::effect(Canvas& c, const DxLook& l, const std::string& name, const std::string& value, int x, int y, int, int h,
                         CellState nameState, CellState valueState, int) const {
    const PocketPen d(c, l);
    const Argb marked = d.tint(.3f);
    if (nameState == CellState::CURSOR) d.cursor(x - 4, y, 38, h + 1, 4), show(c, l, head_.column, name);
    if (nameState == CellState::SELECTED) d.rr(x - 4, y, 38, h + 1, 4, marked);
    if (valueState == CellState::CURSOR) d.cursor(x + 35, y, 34, h + 1, 4), show(c, l, name.find_first_not_of('-') == std::string::npos ? head_.column : name, value);
    if (valueState == CellState::SELECTED) d.rr(x + 35, y, 34, h + 1, 4, marked);
    if (name.find_first_not_of('-') == std::string::npos) d.r(x + 8, y + h / 2 - 1, 8, 2, nameState == CellState::CURSOR ? d.bg : d.dim);
    else d.l(name, x, y + (h - 12) / 2, nameState == CellState::CURSOR ? d.bg : nameState == CellState::EMPTY ? d.dim : d.ink);
    if (valueState == CellState::EMPTY || value.find_first_not_of('-') == std::string::npos) {
        if (valueState == CellState::CURSOR) d.r(x + 48, y + h / 2 - 1, 8, 2, d.bg);
        return;
    }
    d.v(value, x + 40, y, h, valueState == CellState::CURSOR ? d.bg : valueState == CellState::SOFT ? d.soft : d.ink);
}

void PocketTheme::side_view(Canvas& c, const DxLook& l, const std::string&, int x, int y, int w, int h) const {
    const PocketPen d(c, l);
    d.rr(x - 8, y - 4, w + 14, h + 8, 6, d.pan);
}

void PocketTheme::row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool, bool playing, bool) const {
    const PocketPen d(c, l);
    if (playing) d.playing(x, y + 1, w, 16, true);
    d.lc(s, x, w, y + 3, playing ? d.bg : beat ? d.ink : d.soft);
}

void PocketTheme::value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float fraction, int) const {
    const PocketPen d(c, l);
    const int n = w / 8, on = c.tween(0xE1000000u | uint32_t(x) << 12 | uint32_t(y), int(std::clamp(fraction, 0.f, 1.f) * float(n) + .5f));
    for (int z = 0; z < n; ++z) d.r(x + z * 8, y - 1, 6, 3, z < on ? d.ink : PocketPen::mix(d.bg, d.ink, .16f));
}

// ── Settings ─────────────────────────────────────────────────────────────────────────────────────

void PocketTheme::control(Canvas& c, const DxLook& l, const std::string& label, const std::string& given, int x, int y, int w,
                          float bar, bool cursor, int) const {
    const PocketPen d(c, l);
    std::string value = given;   // "50%": in cells and big blocks a space is as wide as a digit
    if (value.size() > 2 && value.compare(value.size() - 2, 2, " %") == 0) value.erase(value.size() - 2, 1);
    const std::string name = say(label);
    const bool word = !in_cells(value);
    if (cursor) show(c, l, name, value);
    d.cell(x, y + 1, w, 21, name, word ? d.fit(say(value), w - std::min(PocketPen::lw(name), 90) - 14) : value, value.empty() ? -1.f : bar, cursor, word);
}

void PocketTheme::field(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, int h, bool cursor, int) const {
    const PocketPen d(c, l);
    const std::string name = say(label);
    if (cursor) show(c, l, name, value);
    const bool word = !in_cells(value);
    const int vw = word ? PocketPen::lw(value) : PocketPen::vw(value), high = std::min(h, 22), top = y + (h - high) / 2;
    const bool both = PocketPen::lw(name) + vw + 18 <= w;
    d.cell(x, top, w, high, both ? name : "", word ? d.fit(value, w - 12) : value, -1.f, cursor, word);
}

void PocketTheme::channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const {
    const PocketPen d(c, l);
    const int top = y + 22, fh = h - 80, foot = top + fh, n = fh / 8, cx = x + w / 2;
    if (s.cursor) d.rr(x, y, w, 16, 4, d.ink), show(c, l, s.track < 0 ? "Mix volume" : "Volume", s.value);
    d.lc(say(s.name), x, w, y + 2, s.cursor ? d.bg : d.ink);
    const Argb off = PocketPen::mix(d.bg, d.ink, .14f);
    for (int j = 0; j < n; ++j) {
        const int yy = foot - (j + 1) * 8 + 2;
        d.r(x + 2, yy, w - 22, 6, float(j) < float(n) * s.fader ? d.ink : off);
        d.r(x + w - 17, yy, 7, 6, float(j) < float(n) * s.level[0] ? d.soft : off);
        d.r(x + w - 8, yy, 7, 6, float(j) < float(n) * s.level[1] ? d.soft : off);
    }
    if (!s.audible) d.lc("Off", x, w, foot + 6, d.ink);
    const int vw = PocketPen::vw(s.value);
    if (s.cursor) d.cursor(cx - vw / 2 - 6, foot + 21, vw + 12, 20, 4);
    d.v(s.value, cx - vw / 2, foot + 22, 18, s.cursor ? d.bg : d.ink);
    d.lc(s.note, x, w, foot + 43, d.soft);
}

void PocketTheme::button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int) const {
    if (cursor) show(c, l, say(s), "");
    const PocketPen d(c, l);
    if (s.size() > 2 && s.compare(s.size() - 2, 2, " >") == 0) {   // it opens the other view
        const std::string t = say(s.substr(0, s.size() - 2));
        const int tw = PocketPen::lw(t);
        d.button(x, y, w, h, "", cursor);
        d.l(t, x + (w - 14 - tw) / 2, y + (h - 12) / 2, cursor ? d.bg : d.ink);
        d.chev(x + (w - 14 + tw) / 2 + 8, y + h / 2 - 1, true, cursor ? d.bg : d.ink);
    } else d.button(x, y, w, h, say(s), cursor);
}

void PocketTheme::section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int) const {
    PocketPen(c, l).head(say(s), x, y - 4, x + w);
}

void PocketTheme::scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const {
    const PocketPen d(c, l);
    const int n = PocketPen::lw(s);
    d.rr(x, y + 1, n + 28, 18, 6, d.ink);
    d.l(s, x + 7, y + 4, d.bg);
    if (dir == '^' || dir == 'v') d.down(x + n + 16, y + 7, dir, d.bg);
    else d.chev(x + n + 14, y + 9, dir != '<', d.bg);
}

int PocketTheme::next_tab(Canvas& c, const DxLook& l, const std::string& s, int right, int y, int) const {
    const int w = PocketPen::lw(say(s)) + 28;
    scroll_tab(c, l, say(s), '>', right - w, y);
    return right - w;
}

void PocketTheme::tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int current, int x, int y, int w, bool cursor, int) const {
    const PocketPen d(c, l);
    const int n = static_cast<int>(names.size());
    if (!n) return;
    current = std::clamp(current, 0, n - 1);
    std::vector<int> tw;
    int sum = 0;
    for (const auto& s : names) tw.push_back(PocketPen::lw(say(s))), sum += tw.back();
    const int most = n > 0 ? (w - sum) / n : 0;
    const bool all = most >= 9;
    const int gap = all ? std::min(26, most) : 18, more = 14;
    int first = 0, last = n - 1;
    if (!all) {   // as many as fit, the current one and the next among them
        const int room = w - 2 * more;
        const auto span = [&](int a, int b) { int z = 0; for (int i = a; i <= b; ++i) z += tw[size_t(i)] + gap; return z; };
        const int next = std::min(current + 1, n - 1);
        while (first < current && span(first, next) > room) ++first;
        last = first;
        while (last + 1 < n && span(first, last + 1) <= room) ++last;
        if (first > 0) d.chev(x, y + 10, false, d.ink);
        if (last < n - 1) d.chev(x + w - 7, y + 10, true, d.ink);
    }
    d.r(x, y + 21, w, 1, d.dim);
    int at = x + (all ? 0 : more);
    for (int i = first; i <= last; ++i) {
        const int cw = tw[size_t(i)] + gap;
        if (i == current) {
            if (cursor) d.rr(at - 4, y - 4, cw + 8, 28, 7, d.ink), d.rr(at - 2, y - 2, cw + 4, 24, 6, d.bg), c.mark_focus(at, y, cw, 22);
            d.rr(at, y, cw, 22, 5, d.ink);
            d.r(at, y + 17, cw, 5, d.ink);
            if (cursor) show(c, l, say(names[size_t(i)]), "");
        }
        d.lc(say(names[size_t(i)]), at, cw, y + 5, i == current ? d.bg : d.soft);
        at += cw;
    }
}

// ── Studio ───────────────────────────────────────────────────────────────────────────────────────

namespace {
// The ring of segments round a value.
void ring(const PocketPen& d, int cx, int cy, int radius, bool big, float level, bool cur) {
    const int n = big ? 15 : 11, lit = d.c.tween(0xE2000000u | uint32_t(cx) << 12 | uint32_t(cy), int(std::clamp(level, 0.f, 1.f) * float(n) + .5f));
    for (int i = 0; i < n; ++i) {
        const double a = (135. + 270. * i / (n - 1)) * 3.14159265358979 / 180., s = std::sin(a), k = std::cos(a);
        const double out = radius - 1.5, in = radius - (big ? 10 : 5);
        d.track({{cx + k * out, cy + s * out}, {cx + k * in, cy + s * in}}, big ? 5 : 3.6,
                i < lit ? (cur ? d.bg : d.ink) : PocketPen::mix(d.bg, d.ink, cur ? .72f : .16f));
    }
}

// A long name on two lines, each shortened to `w`.
std::vector<std::string> lines_of(const PocketPen& d, const std::string& s, int w) {
    if (PocketPen::lw(s) <= w) return {s};
    std::vector<std::string> out(1);
    for (size_t i = 0; i < s.size();) {
        const size_t e = std::min(s.find(' ', i), s.size());
        const std::string word = s.substr(i, e - i), longer = out.back().empty() ? word : out.back() + " " + word;
        if (out.size() < 2 && !out.back().empty() && PocketPen::lw(longer) > w) out.push_back(word);
        else out.back() = longer;
        i = e + 1;
    }
    for (auto& line : out) line = d.fit(line, w);
    return out;
}
}  // namespace

void PocketTheme::macro(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, bool cursor, int) const {
    const PocketPen d(c, l);
    const int radius = std::max(16, std::min(46, (r.h - 24) / 2)), cx = r.x + r.w / 2, cy = r.y + radius + 1;
    if (cursor) d.cursor(r.x, r.y - 4, r.w, r.h + 4, 8), show(c, l, say(label), value);
    ring(d, cx, cy, radius, true, level, cursor);
    const Argb k = cursor ? d.bg : d.ink;
    const int foot = r.y + r.h - 15;
    const std::string shown = radius < 32 && value.size() == 4 && value.back() == '%' ? value.substr(0, 3) : say(value);   // the block at the top has the sign
    if (PocketPen::lw(shown) > 2 * radius - (in_cells(value) ? 22 : 34)) {   // a word wider than the ring: under it, after the label
        const std::string word = d.fit(shown, r.w * 3 / 5), name = d.fit(say(label), r.w - 14 - PocketPen::lw(word));
        const int nw = PocketPen::lw(name), left = cx - (nw + 8 + PocketPen::lw(word)) / 2;
        d.l(name, left, foot, cursor ? d.bg : d.soft);
        d.l(word, left + nw + 8, foot, k);
        return;
    }
    if (Canvas::glyph_count(value) <= 2) d.v(value, cx - PocketPen::vw(value) / 2, cy - 9, 18, k);
    else d.lc(shown, cx - 40, 80, cy - 6, k);
    d.lc(d.fit(say(label), r.w - 6), r.x, r.w, foot, k);
}

void PocketTheme::knob(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float level, int on, bool cursor, int) const {
    const PocketPen d(c, l);
    if (cursor) d.cursor(r.x - 2, r.y - 2, r.w - 2, r.h, 8), show(c, l, say(label), value);
    const Argb k = cursor ? d.bg : d.ink, q = cursor ? d.bg : d.soft, bg = cursor ? d.ink : d.bg;
    int tx, cy;
    if (on >= 0) {
        const int x = r.x + 6;
        cy = r.y + r.h / 2;
        d.rr(x, cy - 10, 36, 20, 5, on ? k : PocketPen::mix(bg, k, .3f));
        d.rr(x + 2, cy - 8, 32, 16, 4, bg);
        d.rr(x + (on ? 18 : 4), cy - 6, 14, 12, 3, on ? k : PocketPen::mix(bg, k, .45f));
        tx = r.x + 56;
    } else {
        const int radius = std::min(20, r.h / 2 - 3);
        cy = r.y + radius + 1;
        ring(d, r.x + radius + 4, cy, radius, false, level, cursor);
        tx = r.x + 2 * radius + 14;
    }
    const int room = r.x + r.w - 6 - tx;
    const auto name = lines_of(d, say(label), room);
    const int up = name.size() > 1 ? 7 : 0;
    for (size_t i = 0; i < name.size(); ++i) d.l(name[i], tx, cy - (on >= 0 ? 13 : 16) - up + int(i) * 14, k);
    const int vy = cy + (on >= 0 ? 2 : -1) + (up ? 7 : 0);
    if (on < 0 && Canvas::glyph_count(value) <= 4) d.v(value, tx, vy, 18, k);
    else d.l(d.fit(say(value), room), tx, vy + (on < 0 ? 1 : 0), on >= 0 ? q : k);
}

// A transpose: segments from the axis, a semitone each, and the number past their end.
void PocketTheme::signed_bar(Canvas& c, const DxLook& l, int v, int x, int y, int h, int left, int right, int) const {
    const PocketPen d(c, l);
    const int mid = y + h / 2;
    if (!v) { d.r(x - 4, mid - 1, 8, 2, d.dim); return; }
    const std::string n = (v > 0 ? "+" : "") + std::to_string(v);
    const int nw = PocketPen::lw(n), room = (v > 0 ? right : left) - nw - 8;
    const int count = std::clamp(std::abs(v), 1, std::max(1, room / 4));
    for (int i = 0; i < count; ++i) d.r(v > 0 ? x + 1 + i * 4 : x - 4 - i * 4, mid - 4, 3, 8, d.ink);
    d.l(n, v > 0 ? x + count * 4 + 6 : x - count * 4 - 6 - nw, mid - 6, d.soft);
}

void PocketTheme::plot(Canvas& c, const DxLook& l, const DxPlot& p, const Rect& r, int) const {
    const PocketPen d(c, l);
    const int nh = p.name.empty() ? 0 : 18, y0 = r.y + nh, hh = r.h - nh - 1, n = r.w / 7;
    if (nh) d.l(d.fit(say(p.name), r.w - 12), r.x + 8, r.y + 5, d.soft);
    if (n < 1 || hh < 7) return;
    const Argb off = PocketPen::mix(d.bg, d.ink, .13f);
    const auto at = [&](float q) {   // the curve's height at q
        if (p.line.empty()) return 0.f;
        size_t i = 1;
        while (i < p.line.size() && p.line[i].first < q) ++i;
        if (i >= p.line.size()) return p.line.back().second;
        const auto& a = p.line[i - 1];
        const auto& b = p.line[i];
        const float w = b.first - a.first;
        return w <= 0.f ? b.second : a.second + (b.second - a.second) * std::clamp((q - a.first) / w, 0.f, 1.f);
    };
    const auto Yv = [&](float v) { return y0 + int((1.f - std::clamp(v, 0.f, 1.f)) * float(hh - 1)); };
    for (int i = 0; i < n; ++i) {
        int a = Yv(at((float(i) + .5f) / float(n))), b = p.middle ? Yv(.5f) : y0 + hh;
        if (a > b) std::swap(a, b);
        for (int j = 0; j < hh / 7; ++j) {
            const int yy = y0 + hh - (j + 1) * 7;
            const bool lit = !p.line.empty() && yy + 3 >= a - 3 && yy + 3 <= b + (p.middle ? 3 : 0);
            d.r(r.x + i * 7, yy, 5, 5, lit ? d.ink : off);
        }
    }
}

void PocketTheme::part_row(Canvas& c, const DxLook& l, const std::vector<DxPart>& parts, int current, const Rect& r, bool cursor) const {
    const PocketPen d(c, l);
    const int n = static_cast<int>(parts.size());
    if (!n) return;
    static const int four[4] = {0, 1, 3, 5};
    const bool pairs = n == 4 && !parts[0].pair.empty();
    const auto ink = [&](int i) { return l.pal.track[pairs ? four[i & 3] : i % 6]; };
    // Two pairs (D500) stand a little apart.
    const int pair = pairs ? 12 : 0, h = 20, y = r.y + r.h - h;
    const double pitch = (r.w - pair + 6) / double(n);
    const int w = int(pitch) - 6;
    const auto left = [&](int i) { return r.x + int(i * pitch) + (i >= 2 ? pair : 0); };
    // Who feeds whom: an arrow over the names; one to a part further away runs higher.
    int side = 0;
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < n; ++k)
            if (k != i && (parts[size_t(i)].feeds >> k & 1u) && !side) side = k < i ? 1 : -1;
    if (!side) side = 1;
    for (int i = 0; i < n; ++i)
        for (int k = 0; k < n; ++k) {
            if (!(parts[size_t(i)].feeds >> k & 1u)) continue;
            const int g = k < i ? -1 : 1, mid = left(i) + w / 2;
            const double from = i == k ? mid + 4 * side : mid + 10 * g, to = i == k ? from + 18 * side : left(k) + w / 2 - 10 * g;
            const double up = y - 15 - 3 * std::clamp(std::abs(k - i) - 1, 0, 2), foot = y - 4;
            d.track({{from, y - 2.}, {from, up}, {to, up}, {to, foot}}, 3, d.ink);
            d.track({{to - 4, foot - 4}, {to, foot + .5}, {to + 4, foot - 4}}, 3, d.ink);
        }
    for (int i = 0; i < n; ++i) {
        const DxPart& part = parts[size_t(i)];
        const int x = left(i);
        const bool here = i == current;
        if (!part.pair.empty() && i + 1 < n) {   // what joins the two stands between them
            const double a = x + w / 2, b = left(i + 1) + w / 2, m = (a + b) / 2, half = PocketPen::lw(part.pair) / 2. + 8;
            d.lc(part.pair, int(a), int(b - a), y - 19, d.ink);
            d.track({{a, y - 2.}, {a, y - 13.}, {m - half, y - 13.}}, 3, d.ink);
            d.track({{m + half, y - 13.}, {b, y - 13.}, {b, y - 2.}}, 3, d.ink);
        }
        if (here && cursor) d.rr(x - 3, y - 3, w + 6, h + 6, 7, d.ink), d.rr(x - 1, y - 1, w + 2, h + 2, 6, d.bg), c.mark_focus(x, y, w, h);
        d.rr(x, y, w, h, 5, d.ink);
        if (!here) d.rr(x + 1, y + 1, w - 2, h - 2, 4, part.on ? ink(i) : d.bg);
        else d.rr(x + 2, y + 2, w - 4, h - 4, 3, d.bg), d.rr(x + 4, y + 4, w - 8, h - 8, 2, d.ink);   // a ring: with one ink for all, the fill says nothing
        if (here && cursor) show(c, l, say(part.name), part.on ? "ON" : "OFF");
        d.lc(d.fit(part.name + (part.on ? "" : " off"), w - 6), x, w, y + 4, here ? d.bg : part.on ? l.ink_on(ink(i)) : d.soft);
    }
}

// ── Boxes and pictures ───────────────────────────────────────────────────────────────────────────

void PocketTheme::dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const {
    const PocketPen d(c, l);
    head_.live = false;   // what stands under a card keeps the value it had
    d.ol(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 10, d.bg, d.ink);
    d.rr(r.x, r.y, r.w, r.h, 9, d.bg);
    if (title.empty()) return;
    d.rr(r.x + 6, r.y + 6, r.w - 12, 28, 6, d.ink);
    d.l(d.fit(title, r.w - 32, 18), r.x + 16, r.y + 10, d.bg, 18);
}

void PocketTheme::key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const {
    int wide = 0, n = 0;   // 15 px between two keys, as drawn, where there is room
    const auto each = [&](const auto& f) { for (size_t a = 0; a < hints.size();) { size_t b = hints.find("  ", a); if (b == std::string::npos) b = hints.size(); f(hints.substr(a, b - a)); a = std::min(hints.size(), hints.find_first_not_of(' ', b)); } };
    each([&](const std::string& s) { wide += text_width(l, s, 12) + 15, ++n; });
    if (n < 2 || x + wide - 15 > DESIGN_W - 18) { text(c, l, hints, x, y, l.pal.label, 12); return; }
    each([&](const std::string& s) { x += text(c, l, s, x, y, l.pal.label, 12) + 15; });
}

void PocketTheme::picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const {
    const PocketPen d(c, l);
    d.rr(x, y, w, h, 6, d.pan);
    if (!title.empty()) d.l(d.fit(say(title), w - 16), x + 8, y + 5, d.soft);
}

Argb PocketTheme::icon_frame(Canvas& c, const DxLook& l, const Rect& r, const std::string&) const {
    const PocketPen d(c, l);
    d.ol(r.x, r.y, r.w, r.h, 8, d.ink, d.bg);
    return d.bg;
}

// One ink for the drawing's lines and pale parts, a lighter one for its colours; its near-black stays the screen.
Argb PocketTheme::icon_ink(const DxLook& l, Argb drawn, Argb ground) const {
    const int r = int(drawn >> 16 & 255), g = int(drawn >> 8 & 255), b = int(drawn & 255), hi = std::max({r, g, b}), lo = std::min({r, g, b});
    if (hi < 56) return ground;
    return float(hi - lo) > .18f * float(hi) ? PocketPen::mix(ground, l.pal.text, .55f) : l.pal.text;
}

void PocketTheme::meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int) const {
    const PocketPen d(c, l);
    v = std::clamp(v, 0.f, 1.f);
    const auto rest = PocketPen::mix(d.pan, d.ink, .12f);
    if (h > w) {
        d.r(x, y, w, h, rest);
        d.r(x, y + h - int(float(h) * v), w, int(float(h) * v), d.ink);
        return;
    }
    const int n = std::max(1, (w + 1) / 8), lit = int(float(n) * v + .5f);   // blocks of 7, one apart
    for (int i = 0; i < n; ++i) d.r(x + i * 8, y, 7, h, i < lit ? d.ink : rest);
}

void PocketTheme::blocks(Canvas& c, const DxLook& l, const std::vector<DxBlock>& all, const Rect& r, int) const {
    const PocketPen d(c, l);
    for (const DxBlock& b : all) {
        const int x = r.x + int(b.x * float(r.w)), y = r.y + int(b.y * float(r.h));
        const int w = std::max(1, int(b.w * float(r.w))), h = std::max(1, int(b.h * float(r.h)));
        const Argb k = b.tone == BlockTone::QUIET ? d.dim : b.tone == BlockTone::LIT ? d.ink : PocketPen::mix(d.bg, d.ink, .72f);
        if (w > 4 && h > 4) d.rr(x, y, w, h, 2, k);
        else d.r(x, y, w, h, k);
    }
}

void PocketTheme::keyboard(Canvas& c, const DxLook& l, const std::vector<DxPianoKey>& keys, const Rect& r, int) const {
    static const int WHITE_OF[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6}, BEFORE[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    const PocketPen d(c, l);
    int whites = 0;
    for (size_t i = 0; i < keys.size(); ++i) whites += WHITE_OF[i % 12] >= 0;
    if (!whites) return;
    const double ww = double(r.w) / whites;
    const Argb held = PocketPen::mix(d.bg, d.ink, .5f);
    for (const bool black : {false, true})
        for (size_t i = 0; i < keys.size(); ++i) {
            const int pc = int(i % 12), octave = int(i / 12);
            if ((WHITE_OF[pc] < 0) != black) continue;
            const DxPianoKey& key = keys[i];
            const int w = black ? int(ww * .6) : int(ww) - 1, h = black ? r.h * 6 / 10 : r.h;
            const int x = r.x + (black ? int((octave * 7 + BEFORE[pc]) * ww) - w / 2 : int((octave * 7 + WHITE_OF[pc]) * ww));
            const Argb fill = key.lit ? d.ink : key.on ? held : black ? d.dim : d.pan;
            if (key.cursor) d.rr(x - 1, r.y - 1, w + 2, h + 2, 4, d.ink), d.rr(x + 1, r.y + 1, w - 2, h - 2, 3, d.bg), d.rr(x + 3, r.y + 3, w - 6, h - 6, 2, fill), c.mark_focus(x, r.y, w, h);
            else if (black) d.ol(x, r.y, w, h, 3, d.bg, fill);
            else d.rr(x, r.y, w, h, 3, fill);
            const Argb mark = key.lit ? d.bg : d.ink;
            if (key.root) d.r(x + 4, r.y + h - 7, w - 8, 3, mark);
            if (key.dot) d.r(x + w / 2 - 2, r.y + h - 16, 5, 5, mark);
        }
}

const ThemeParts& theme_pocket() { static const PocketTheme t; return t; }

}  // namespace pt::ui
