#include "ui/themes/desktop_kit.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "ui/look_dx.h"
#include "ui/parts_dx.h"
#include "ui/pattern_dx.h"
#include "ui/smooth.h"

namespace pt::ui {

using P2 = std::pair<float, float>;

Desk::Desk(Canvas& canvas, const DxLook& look)
    : c(canvas), l(look), W(DESIGN_W), bg(look.pal.ground), ink(look.pal.text), soft(look.pal.label), dim(look.pal.empty),
      desk(look.desk ? look.desk : look.pal.ground) {
    const auto readable = [&](Argb k, float least) {   // some palettes write their text on the ground, not on the panel
        for (int i = 0; i < 12 && contrast_ratio(k, bg) < least; ++i) k = mix(k, look.ink_on(bg), .2f);
        return k;
    };
    ink = readable(ink, 4.5f);
    soft = readable(soft, 4.5f);
    if (look.pal.font == 0) c.set_font_style(0);
}

Argb Desk::mix(Argb a, Argb b, float f) {
    const auto ch = [&](int s) {
        const int x = int(a >> s & 255), y = int(b >> s & 255);
        return unsigned(std::clamp(int(float(x) + float(y - x) * f), 0, 255)) << s;
    };
    return 0xFF000000u | ch(16) | ch(8) | ch(0);
}
Argb Desk::on(Argb fill, Argb wanted) const { return contrast_ratio(wanted, fill) >= 4.5f ? wanted : l.ink_on(fill); }
Argb Desk::marked(int track) const {
    const Argb fill = mix(tk(track), bg, .45f);
    return contrast_ratio(on(fill, ink), fill) >= 3.1f ? fill : mix(tk(track), bg, .75f);
}

void Desk::vg(int x, int y, int w, int h, Argb a, Argb b) const {
    for (int i = 0; i < h; ++i) r(x, y + i, w, 1, mix(a, b, float(i) / float(std::max(1, h - 1))));
}
// Its outline steps down from the row above, as a window is dragged. Only one row a column may glide.
void Desk::play_chip(int x, int y, int w, int h, bool glides) const {
    r(x, y, w, h, ink);
    if (!glides) return;
    const int at = c.tween(0xD0000000u | uint32_t(x), y, true);
    if (at < y) c.stroke_rect(x, at, w, h, ink, 1);
}
void Desk::bev(int x, int y, int w, int h, Argb f, bool in) const {
    Argb a = sh(f, .55f), b = sh(f, -.38f);
    if (in) std::swap(a, b);
    if (in && f == ink) c.mark_cursor(x, y, w, h);
    r(x, y, w, h, f);
    r(x, y, w, 1, a);
    r(x, y, 1, h, a);
    r(x, y + h - 1, w, 1, b);
    r(x + w - 1, y, 1, h, b);
}
void Desk::px(int x, int y, float a, Argb k) const {
    if (a <= 0.f) return;
    c.fill_rect(x, y, 1, 1, a >= 1.f ? k : (k & 0xFFFFFFu) | unsigned(a * 255.f) << 24);
}
void Desk::disc(float x, float y, float R, Argb k) const {
    if (smooth::on(c)) return smooth::disc(c, x, y, R, k);
    for (int j = int(y - R - 1); j <= int(y + R + 1); ++j)
        for (int i = int(x - R - 1); i <= int(x + R + 1); ++i) px(i, j, R + .5f - std::hypot(float(i) - x, float(j) - y), k);
}
void Desk::stroke(const std::vector<P2>& p, float w, Argb k) const {
    if (p.size() < 2) return;
    if (smooth::on(c)) return smooth::stroke(c, p, w, k);
    // Column by column: only the segments near a column are measured, so a long line stays cheap.
    float x0 = p[0].first, x1 = x0;
    for (const P2& q : p) { x0 = std::min(x0, q.first); x1 = std::max(x1, q.first); }
    const float reach = w / 2 + 1.f;
    std::vector<size_t> seg;
    for (int i = int(x0 - reach); i <= int(x1 + reach) + 1; ++i) {
        float y0 = 1e9f, y1 = -1e9f;
        seg.clear();
        for (size_t n = 1; n < p.size(); ++n) {
            const P2 &a = p[n - 1], &b = p[n];
            if (std::max(a.first, b.first) < float(i) - reach || std::min(a.first, b.first) > float(i) + reach) continue;
            seg.push_back(n);
            const float dx = b.first - a.first;
            float t0 = 0.f, t1 = 1.f;
            if (std::fabs(dx) > 1e-4f) {
                t0 = std::clamp((float(i) - reach - a.first) / dx, 0.f, 1.f);
                t1 = std::clamp((float(i) + reach - a.first) / dx, 0.f, 1.f);
            }
            for (const float t : {t0, t1}) { const float y = a.second + (b.second - a.second) * t; y0 = std::min(y0, y); y1 = std::max(y1, y); }
        }
        if (seg.empty()) continue;
        for (int j = int(y0 - reach); j <= int(y1 + reach) + 1; ++j) {
            float best = 1e9f;
            for (const size_t n : seg) {
                const P2 &a = p[n - 1], &b = p[n];
                const float dx = b.first - a.first, dy = b.second - a.second, len = dx * dx + dy * dy;
                const float t = len > 0.f ? std::clamp(((float(i) - a.first) * dx + (float(j) - a.second) * dy) / len, 0.f, 1.f) : 0.f;
                best = std::min(best, std::hypot(float(i) - a.first - t * dx, float(j) - a.second - t * dy));
            }
            px(i, j, w / 2 + .5f - best, k);
        }
    }
}
void Desk::chev(int x, int y, bool right, Argb k) const {
    for (int j = 0; j < 5; ++j) for (int s = -1; s < 2; s += 2) r(right ? x + j : x + 4 - j, y + s * (4 - j), 2, 2, k);
}
void Desk::hatch(int x, int y, int w, int h, Argb k) const {
    for (int j = 0; j < h; ++j) for (int i = (12 - j % 12) % 12; i < w; i += 12) r(x + i, y + j, std::min(2, w - i), 1, k);
}
void Desk::star(int cx, int cy, float R, Argb k) const {
    if (smooth::on(c)) return smooth::star(c, cx, cy, R, k);
    constexpr float A = .6283185f, e = .42f;
    for (int j = -8; j <= 8; ++j) for (int i = -8; i <= 8; ++i) {
        float z = std::fmod(std::atan2(float(i), float(-j)) + 12.5663706f, 2 * A);
        z = std::min(z, 2 * A - z);
        const float lim = R * e * std::sin(A) / (std::sin(z) * (1 - e * std::cos(A)) + e * std::sin(A) * std::cos(z));
        px(cx + i, cy + j, lim - std::hypot(float(i), float(j)) + .5f, k);
    }
}
void Desk::desktop() const {
    if (l.pattern) {
        DxLook bare = l;
        bare.pal.ground = desk;
        draw_ground(c, bare);
        return;
    }
    r(0, 0, W, 480, desk);
    for (int y = 6; y < 480; y += 12) for (int x = 6 + (y / 12 % 2) * 6; x < W; x += 12) r(x, y, 2, 2, sh(desk, .09f));
}
void Desk::window(int x, int y, int w, int h, const std::string& title, Argb k, bool active) const {
    if (c.hints) {   // the first window names the page; its neighbours widen it
        Canvas::PageHints& p = *c.hints;
        const int left = x + 3 + c.origin_x();
        if (p.body.w <= 0) p.title = title, p.body = {left, y + 24, w - 6, h - 27};
        else {
            const int x1 = std::max(p.body.x + p.body.w, left + w - 6), y1 = std::max(p.body.y + p.body.h, y + h - 3);
            p.body.x = std::min(p.body.x, left), p.body.y = std::min(p.body.y, y + 24);
            p.body.w = x1 - p.body.x, p.body.h = y1 - p.body.y;
        }
    }
    r(x + 4, y + 4, w, h, sh(desk, -.3f));
    bev(x, y, w, h, bg);
    const Argb q = active ? k : mix(k, bg, .55f), i = on(q, INK);
    vg(x + 3, y + 3, w - 6, 20, sh(q, .32f), sh(q, -.08f));
    t(fit(title, w - 56), x + 10, y + 6, i);
    for (int n = 0; n < 2; ++n) {
        const int bx = x + w - 20 - n * 17;
        bev(bx, y + 6, 14, 14, sh(q, .2f));
        if (n == 0) { c.line(bx + 4, y + 10, bx + 9, y + 15, i); c.line(bx + 9, y + 10, bx + 4, y + 15, i); }
        else r(bx + 4, y + 15, 6, 2, i);
    }
}

// ── Text ────────────────────────────────────────────────────────────────────────────────────────

void Desk::t(const std::string& s, int x, int y, Argb k, int size) const {
    c.set_themed(true);
    c.draw_label(s, x, y, k, size);
    c.set_themed(false);
}
void Desk::v(const std::string& s, int x, int y, int h, Argb k) const {
    for (const char ch : s) if (lw(std::string(1, ch), 18) > 12) {   // letters wider than their place would run into each other
        const int size = lw(s, 18) <= vw(s) + 6 ? 18 : 12;
        return t(s, x + (vw(s) - lw(s, size)) / 2, y + (h - size) / 2, k, size);
    }
    m(s, x, y + (h - 18) / 2, k);
}
void Desk::m(const std::string& s, int x, int y, Argb k) const {
    if (!s.empty() && s.back() == '%') { t(s, x, y, k, 18); return; }
    c.set_themed(true);
    c.draw_label_cells(s, x, y, k, 18, 12);
    c.set_themed(false);
}
std::string Desk::fit(const std::string& s, int w, int size) const {
    if (lw(s, size) <= w) return s;
    std::string cut = s;
    // A number first loses its unit.
    if (const size_t unit = s.rfind(' '); unit != std::string::npos && s.find_first_of("0123456789") <= 1 && s.find_first_of("0123456789", unit) == std::string::npos) {
        cut.erase(unit);
        if (lw(cut, size) <= w) return cut;
        cut = s;
    }
    while (!cut.empty() && lw(cut + "..", size) > w) cut.pop_back();
    return cut + "..";
}
std::string Desk::nice(const std::string& s) {
    const auto low = [](char ch) { return ch >= 'a' && ch <= 'z'; };
    for (size_t i = 1; i < s.size(); ++i) if (low(s[i]) && std::isalpha(static_cast<unsigned char>(s[i - 1]))) return s;   // already written as it should be
    static const char* const kKept[] = {"NNA", "MCA", "MCB", "MCC", "SLE", "RK1", "RK2", "RK3", "RK4", "TK1", "TK2", "TK3", "TK4", "FX", "EQ", "OTT", "BPM", "CC", "LFO", "FM", "AM", "PM", "PWM", "ADSR", "AHD", "VCA", "VCF", "VCO", "DCO",
        "HP", "LP", "BP", "HPF", "LPF", "MIDI", "OK", "PCM", "CPU", "USB", "BBD", "WAV", "XY", "PW", "DJ", "OP",
        "CV", "ID", "SD", "TV", "L+R", "S/H", "A/B", "KB", "MB", "GB", "RAM", "HDMI", "CHD", "ASIO", "WASAPI", "CD", "LR", "L/R", "NRPN", "PC"};
    static const std::pair<const char*, const char*> kUnits[] = {{"HZ", "Hz"}, {"KHZ", "kHz"}, {"MS", "ms"}, {"DB", "dB"}, {"DBFS", "dBFS"}};
    static const char* const kBeforeA[] = {"TICKS", "WITH", "IN", "OF", "FOR", "TO", "HOLDS", "IS", "AS", "ON", "AT", "FROM", "AND", "OR"};   // "ticks a beat": the word, not the key
    if (s.size() == 2 && s.find_first_not_of("0123456789ABCDEF") == std::string::npos) return s;   // a hex value
    std::string out, word, last;
    bool first = true, after = false;   // after a number: S is seconds
    const auto flush = [&] {
        if (word.empty()) return;
        const std::string was = word;
        const bool digit = word.find_first_of("0123456789") != std::string::npos;
        const bool keep = word.size() == 1 || digit || std::find(std::begin(kKept), std::end(kKept), word) != std::end(kKept);
        const auto* unit = std::find_if(std::begin(kUnits), std::end(kUnits), [&](const auto& u) { return word == u.first; });
        if (unit != std::end(kUnits)) word = unit->second;
        else if (word == "S" && after) word = "s";
        else if (word == "A" && std::find(std::begin(kBeforeA), std::end(kBeforeA), last) != std::end(kBeforeA)) word = "a";
        else if (!keep) for (size_t i = first || word[1] == '/' ? 1 : 0; i < word.size(); ++i) if (word[i] >= 'A' && word[i] <= 'Z') word[i] = static_cast<char>(word[i] + 32);
        after = std::isdigit(static_cast<unsigned char>(word.back()));
        out += word;
        word.clear();
        last = was;
        first = was.back() == '.';
    };
    for (const char ch : s) {
        if (ch == ' ' && !out.empty() && word.empty() && out.back() == ' ') first = true, out += ch;   // the next pair of a row of keys
        else if (ch == ' ' || ch == '-' || ch == ',' || ch == '(' || ch == ')' || ch == ':' || (ch == '+' && s != "L+R")) {
            flush();
            out += ch;
            if (ch == ':') first = true;
        } else word += ch;
    }
    flush();
    return out;
}

// ── Controls ────────────────────────────────────────────────────────────────────────────────────

namespace {
bool number(const std::string& s) {   // written large, every character the same width: numbers, notes and short codes
    if (s.empty() || Canvas::glyph_count(s) > 5 || s.find_first_of("abcdefghijklmnopqrstuvwxyz ") != std::string::npos) return false;
    if (s.size() <= 3 && s.find_first_not_of("0123456789ABCDEF-+#%./") == std::string::npos) return true;
    return s.size() <= 3 ? s.find_first_of("0123456789") != std::string::npos : s.find_first_not_of("0123456789+-.%/#") == std::string::npos;
}
}  // namespace

void Desk::cell(int x, int y, int w, int h, const std::string& label, const std::string& value, float bar, bool cur, Kind kind, int track) const {
    const Argb k = tk(track);
    if (kind != FIELD) {
        const std::string s = value.empty() ? nice(label) : nice(value);
        const int e = kind == OPENS ? 14 : 0;
        const std::string shown = fit(s, w - e - 6);
        if (cur) r(x, y, w, h, k); else bev(x, y, w, h, sh(bg, -.06f));
        const Argb q = cur ? on(k, INK) : ink;
        tc(shown, x, w - e, y + (h - 12) / 2, q);
        if (e) chev(x + (w - e + lw(shown)) / 2 + 8, y + h / 2 - 1, true, q);
        return;
    }
    bev(x, y, w, h, cur ? ink : field_fill(), true);
    const bool barred = bar >= 0.f;
    if (barred) r(x + 6, y + h - 5, int(float(w - 50) * std::clamp(bar, 0.f, 1.f)), 3, k);
    const Argb kl = cur ? mix(bg, ink, .15f) : soft, kv = cur ? bg : ink;
    // The value keeps its room; a long name gives way first.
    const bool big = !l.small && number(value) && vw(value) + 14 + lw(nice(label)) <= w - 8;
    const int most = label.empty() ? w - 16 : std::max(w - 24 - lw(nice(label)), w / 2 - 8);
    const std::string word = big ? value : fit(value, most);
    const int used = value.empty() ? 0 : big ? vw(value) : lw(word);
    if (!label.empty()) t(fit(nice(label), w - 8 - (used ? used + 14 : 8)), x + 8, y + (h - 12) / 2 - (barred ? 2 : 0), kl);
    if (value.empty()) return;
    if (big) v(value, x + w - 6 - used, y, h, kv);
    else t(word, label.empty() ? x + 8 : x + w - 8 - used, y + (h - 12) / 2, kv);
}

void Desk::tabs(int y, const std::vector<std::string>& names, int cur, int x0, int x1, int track, bool cursor) const {
    const int n = int(names.size());
    if (!n) return;
    const Argb k = tk(std::max(0, track));
    std::vector<std::string> s;
    int total = 0;
    for (const auto& name : names) { s.push_back(nice(name)); total += lw(s.back()); }
    r(x0, y + 21, x1 - x0, 1, sh(bg, -.38f));
    int gap = std::min(26, (x1 - x0 - total) / n), first = 0;
    const bool over = gap < 10;
    if (over) {   // too many: the chosen one and those around it, an arrow at each side that has more
        gap = 16;
        const auto upto = [&](int from) { int sum = 0; for (int i = from; i <= std::min(cur + 1, n - 1); ++i) sum += lw(s[size_t(i)]) + gap; return sum; };
        while (first < cur && upto(first) > x1 - x0 - 32) ++first;
    }
    int x = x0;
    if (first > 0) { chev(x + 2, y + 10, false, soft); x += 14; }
    for (int i = first; i < n; ++i) {
        const int w = gap + lw(s[size_t(i)]);
        if (over && x + w > x1 - (i + 1 < n ? 14 : 0)) { chev(x1 - 9, y + 10, true, soft); break; }
        const bool a = i == cur;
        bev(x, y + (a ? 0 : 3), w, 22 - (a ? 0 : 4), a ? (cursor ? ink : bg) : sh(bg, -.1f));
        if (a) { if (!cursor) r(x + 1, y + 21, w - 2, 1, bg); r(x + 1, y + 1, w - 2, 3, k); }
        tc(s[size_t(i)], x, w, y + 6, a ? (cursor ? bg : ink) : soft);
        x += w;
    }
}

void Desk::head(int x, int y, const std::string& s, int x1) const {
    t(s, x, y + 2, ink);
    const int a = x + lw(s) + 10;
    r(a, y + 7, x1 - a, 1, dim);
}
void Desk::tab_right(int right, int y, const std::string& s, int track) const {
    const Argb k = tk(std::max(0, track));
    const int n = lw(s), w = n + 24, x = right - w, g = (w - n - 9) / 2;
    bev(x, y, w, 18, k);
    t(s, x + g, y + 3, on(k, INK));
    chev(x + w - g - 6, y + 8, true, on(k, INK));
}
void Desk::tab_down(int x, int y, int w, const std::string& s, int track) const {
    const Argb k = tk(std::max(0, track));
    const int n = lw(s), x0 = x + (w - n - 15) / 2;
    bev(x, y, w, 18, k);
    t(s, x0, y + 3, on(k, INK));
    chev_down(x0 + n + 9, y + 6, on(k, INK));
}

void Desk::knob(int x, int y, int w, int h, const std::string& name, const std::string& value, float f, bool cur, bool big, int track) const {
    f = std::clamp(f, 0.f, 1.f);
    const Argb k = tk(std::max(0, track));
    const int R = big ? std::min(38, (h - 46) / 2) : std::min(20, h / 2 - 3);
    const float cx = float(big ? x + w / 2 : x + R + 4), cy = float(y + R + 1);
    const auto at = [&](float radius, float v) {
        const float a = (135.f + 270.f * v) * 3.14159265f / 180.f;
        return P2{cx + radius * std::cos(a), cy + radius * std::sin(a)};
    };
    for (int i = 0; i < 11; ++i) {
        const P2 a = at(float(R - 1), float(i) / 10.f);
        disc(a.first, a.second, big ? 2.6f : 1.9f, i <= int(f * 10.f + .5f) ? mix(k, ink, .12f) : sh(bg, -.18f));
    }
    const float q = float(R - (big ? 8 : 6));
    const Argb cap = cur ? mix(ink, k, .12f) : sh(bg, -.12f);
    disc(cx + 1.5f, cy + 2.5f, q, sh(bg, -.28f));
    disc(cx, cy, q, sh(cap, -.35f));
    for (int i = 0; i < 8; ++i)
        disc(cx - float(i) * .25f, cy - 1.f - float(i) * .35f, q - 1.2f - float(i) * .5f, sh(cap, cur ? .03f * float(i) : -.06f + .05f * float(i)));
    stroke({at(q * .35f, f), at(q - 3.f, f)}, big ? 4.f : 3.f, cur ? k : ink);

    const int tx = big ? x : int(cx) + R + 8, room = big ? w : x + w - tx;
    const std::string label = fit(nice(name), room);
    if (big) tc(label, x, w, y + h - 15, ink); else t(label, tx, y + (h < 46 ? 1 : 4), ink);
    if (value.empty()) return;
    const bool digits = number(value) && Canvas::glyph_count(value) <= 4;
    const std::string word = digits ? value : fit(value, room - 12);
    const int bw = digits ? 10 + 12 * Canvas::glyph_count(value) : std::min(room, std::max(44, lw(word) + 12));
    const int bx = big ? int(cx) - bw / 2 : tx, by = big ? y + h - 39 : y + (h < 46 ? 16 : 21);
    bev(bx, by, bw, 20, cur ? ink : field_fill(), true);
    if (digits) m(word, bx + 5, by + 1, cur ? bg : ink);
    else tc(word, bx, bw, by + 4, cur ? bg : ink);
}
void Desk::toggle(int x, int y, int w, int h, const std::string& name, bool o, bool cur, int track) const {
    const int ox = x + 6, cy = y + h / 2;
    if (cur) r(x, cy - 21, w, 42, ink);
    bev(ox, cy - 10, 36, 20, o ? mix(tk(std::max(0, track)), ink, .1f) : sh(bg, -.18f), true);
    bev(ox + (o ? 19 : 2), cy - 8, 15, 16, sh(bg, .3f));
    t(fit(nice(name), w - 58), x + 56, cy - 13, cur ? bg : ink);
    t(o ? "On" : "Off", x + 56, cy + 2, cur ? mix(bg, ink, .15f) : soft);
}

void Desk::plot(int x, int y, int w, int h, const DxPlot& p, int track) const {
    const Argb q = well(), pale = this->pale(), k = tk(std::max(0, track));
    bev(x, y, w, h, q, true);
    for (int i = 1; i < 8; ++i) r(x + w * i / 8, y + 2, 1, h - 4, sh(q, .1f));
    for (int i = 1; i < 4; ++i) r(x + 2, y + h * i / 4, w - 4, 1, sh(q, .1f));
    const int nh = p.name.empty() ? 0 : 18, x0 = x + 8, ww = w - 16, y0 = y + 4 + nh, hh = h - 8 - nh;
    if (nh) t(fit(nice(p.name), w - 16), x + 8, y + 5, on(q, pale));
    const auto at = [&](const P2& v) {
        return P2{float(x0) + std::clamp(v.first, 0.f, 1.f) * float(ww), float(y0) + (1.f - std::clamp(v.second, 0.f, 1.f)) * float(hh - 1)};
    };
    std::vector<P2> line;
    for (const P2& v : p.line) line.push_back(at(v));
    stroke(line, 2.4f, k);
    for (const P2& v : p.stops) { const P2 a = at(v); disc(a.first, a.second, 3.5f, on(q, pale)); }
}
void Desk::level(int x, int y, int w, float f, int track) const {
    bev(x, y - 1, w, 10, sh(bg, -.08f), true);
    r(x + 2, y + 1, int(float(w - 4) * std::clamp(f, 0.f, 1.f)), 6, tk(std::max(0, track)));
}

// ── The taskbar ─────────────────────────────────────────────────────────────────────────────────

void Desk::map(const SidebarInfo& side, const Rect& at) const {
    const ScreenMap& sm = side.map;
    const Argb tb = sh(desk, -.32f), pale = on(tb, 0xFFF6F1EA), quiet = mix(pale, tb, .25f);
    const int edge = 6, cw = (at.w - 2 * edge) / ScreenMap::COLS, ch = at.h / ScreenMap::ROWS;
    for (int row = 0; row < ScreenMap::ROWS; ++row)
        for (int col = 0; col < ScreenMap::COLS; ++col) {
            const std::string& s = sm.label[row][col];
            if (s.empty()) continue;
            const bool lit = row == sm.litRow && col == sm.litCol, main = row == ScreenMap::MAIN;
            const int w = lw(s), x = at.x + edge + col * cw + (cw - w) / 2 + (!main && s.size() == 1 ? 4 : 0), y = at.y + row * ch;
            if (lit) bev(x - 4, y, w + 8, 18, bg);
            t(s, x, y + 3, lit ? ink : main ? pale : quiet);
        }
    const int mid = at.y + ScreenMap::MAIN * ch + 8;
    if (sm.left) chev(at.x - 1, mid, false, quiet);
    if (sm.right) chev(at.x + at.w - 6, mid, true, quiet);
}

void Desk::side_bar(const SidebarInfo& side) const {
    if (c.hints) c.hints->side = true, c.hints->tempo = side.tempo, c.hints->page = side.page;
    const Argb tb = sh(desk, -.32f), pale = 0xFFF6F1EA;
    const int x = bar_x();
    vg(x, 0, 112, 480, sh(tb, .14f), tb);
    r(l.sideLeft ? x + 111 : x, 0, 1, 480, sh(tb, .35f));
    bev(x + 5, 5, 101, 26, bg);
    tc(std::to_string(side.tempo) + " BPM", x + 5, 101, 9, ink, 18);
    const int pitch = side.tracks > 8 ? 17 : 23;
    for (int i = 0; i < side.tracks; ++i) {
        const int y = 35 + i * pitch, ty = y + (pitch - 15) / 2;
        const bool lit = side.audible[i] && (!side.playing || !side.note[i].empty()), chosen = i == side.currentTrack;
        const Argb q = lit ? tk(i) : mix(tk(i), tb, .62f), fill = chosen ? sh(q, -.12f) : q, k = on(fill, lit ? INK : pale);
        bev(x + 5, y, 101, pitch - 2, fill, chosen);
        t(std::to_string(i + 1), x + 9, ty, k);
        if (side.note[i].empty()) tr("-", x + 101, ty, k); else tr(side.note[i], x + 101, ty, k);
    }
    const Argb low = on(tb, pale);
    if (!side.page.empty()) t(side.page, x + 8, 430, low);
    const char* keys = "A edit  B back";   // wide letters: closer, or the first alone
    if (lw(keys) > 100) keys = "A edit B back";
    if (lw(keys) > 100) keys = "A edit";
    t(keys, x + 8, 445, low);
    t("Select help", x + 8, 461, low);
}

void Desk::top_bar(const SidebarInfo& side, const std::string& hints) const {
    if (c.hints) c.hints->tempo = side.tempo, c.hints->page = side.page, c.hints->hints = nice(side.hints.empty() ? hints : side.hints);
    const Argb tb = sh(desk, -.32f), low = on(tb, 0xFFF6F1EA);
    vg(0, 0, W, 31, sh(tb, .14f), tb);
    r(0, 30, W, 1, sh(tb, .35f));
    int x = 8;
    if (side.currentTrack >= 0) {
        const Argb f = tk(side.currentTrack);
        const std::string name = "Track " + std::to_string(side.currentTrack + 1);
        const int n = lw(name) + 20;
        bev(8, 4, n, 22, f, true);
        tc(name, 8, n, 9, on(f, INK));
        x += n + 16;
    }
    // What a page says may take two lines.
    const int room = W - 124 - (side.page.empty() ? 0 : lw(side.page) + 14) - x;
    const std::string line = nice(side.hints.empty() ? hints : side.hints);
    if (lw(line) <= room) t(line, x, 9, low);
    else {
        const auto lines = dx_wrap(theme_desktop(), l, line, room);
        for (size_t i = 0; i < lines.size() && i < 2; ++i) t(i ? fit(lines[i], room) : lines[i], x, 2 + int(i) * 14, low);
    }
    bev(W - 108, 4, 100, 22, bg);
    if (side.playing) tri(W - 100, 10, ink);
    tr(std::to_string(side.tempo) + " BPM", W - 16, 9, ink);
    if (!side.page.empty()) tr(side.page, W - 122, 9, low);
}

}  // namespace pt::ui
