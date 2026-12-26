// TRANSIT's own drawing of the parts every screen is made of. Sizes and shapes: specs/themes/sketch.

#include "ui/themes/theme_transit.h"

#include "ui/helpers.h"
#include "ui/modules/oscilloscope.h"
#include "ui/parts_dx.h"

namespace pt::ui {

using transit::Pen;
using transit::Pt;

namespace transit {

const TransitTheme& theme() { return static_cast<const TransitTheme&>(theme_parts(ThemeKind::TRANSIT)); }

int origin(const DxLook& l) { return l.sideLeft ? 106 : 0; }

namespace {
bool big(const std::string& s) { return s.size() <= 3 && s != "Off" && s != "OFF" && s != "On" && s != "ON"; }   // words: their letters fall apart in digit cells
}

void pill(const Pen& p, const Pill& k, int x, int y, int w, int h) {
    const Argb line = p.tk(std::max(0, k.track)), ink = k.cursor ? p.bg : p.panInk;
    p.rr(x, y, w, h, h / 2, k.cursor ? p.ink : p.pan);
    if (k.cursor) p.c.mark_cursor(x, y, w, h);
    const bool bar = k.bar >= 0.f;
    const int up = bar && k.lift ? 2 : 0;
    if (bar) {
        const int a = x + 12, b = x + w - 42, m = a + static_cast<int>(static_cast<float>(b - a) * p.ease(x, y, std::min(k.bar, 1.f)));
        p.r(a, y + h - 4, b - a, 1, k.cursor ? p.soft : p.dim);
        p.r(a, y + h - 5, m - a, 3, line);
    }
    const bool large = big(k.value) && Pen::mw(k.value) + p.tw(k.label) + 22 <= w;
    const std::string v = large ? k.value : p.fit(k.value, w - 20 - (k.label.empty() ? 0 : std::min(p.tw(k.label), w / 2) + 6));
    const int vw = large ? Pen::mw(v) : p.tw(v);
    p.t(p.fit(k.label, w - 22 - vw), x + 10, y + (h - 12) / 2 - up, k.cursor ? mix(p.bg, p.ink, .2f) : p.panSoft);
    if (large) p.m(v, x + w - 8 - vw, y + (h - 18) / 2 - up, ink);
    else p.tr(v, x + w - 10, y + (h - 12) / 2, ink);
}

void pill_button(const Pen& p, const std::string& s, int x, int y, int w, int h, bool cursor, bool more) {
    const Argb ink = cursor ? p.bg : p.ink;
    if (cursor) p.rr(x, y, w, h, h / 2, p.ink), p.c.mark_cursor(x, y, w, h);
    else p.ol(x, y, w, h, h / 2, p.soft, p.bg);
    const std::string v = p.fit(s, w - 10 - (more ? 14 : 0));
    p.tc(v, x, w - (more ? 14 : 0), y + (h - 12) / 2, ink);
    if (more) p.chev(x + (w - 14 + p.tw(v)) / 2 + 8, y + h / 2 - 1, 1, ink);
}

void head(const Pen& p, const std::string& s, int x, int y, int right, Argb k) {
    const int a = x + p.tw(s) + 26;
    p.t(s, x + 16, y + 2, p.ink);
    if (right - 2 > a) p.track({{double(a), y + 8.}, {right - 2., y + 8.}}, 3, k);
    p.stop(x + 5, y + 8, 5, k, 2.5, p.bg);
}

// A word too long for its place takes two lines, or ends in "..".
static std::vector<std::string> lines_of(const Pen& p, const std::string& s, int w) {
    if (p.tw(s) <= w) return {s};
    auto v = dx_wrap(theme(), p.l, s, w);
    for (size_t i = 2; i < v.size(); ++i) v[1] += " " + v[i];
    v.resize(std::min<size_t>(v.size(), 2));
    for (auto& q : v) q = p.fit(q, w);
    return v;
}

static Pt on_arc(double cx, double cy, double R, double f) {
    const double a = (135. + 270. * f) * 3.14159265358979 / 180.;
    return {cx + R * std::cos(a), cy + R * std::sin(a)};
}

void knob_big(const Pen& p, const std::string& label, const std::string& value, const Rect& r, float f, bool cursor, Argb k) {
    const int R0 = std::min(46, (r.h - 24) / 2), cx = r.x + r.w / 2, cy = r.y + R0 + 1;
    f = p.ease(cx, cy, std::clamp(f, 0.f, 1.f));
    p.arc(cx, cy, R0 - 4, 4, 1, p.dim);
    if (f > 0.f) p.arc(cx, cy, R0 - 4, 7, f, k);
    const Pt at = on_arc(cx, cy, R0 - 4, f);
    p.stop(at.x, at.y, 7, cursor ? p.ink : k, 3.5, cursor ? k : p.bg);
    const bool large = big(value);
    if (!large && p.tw(value) > 2 * R0 - 24) {   // a word wider than the arc: under it, after the label
        const std::string word = p.fit(value, r.w * 3 / 5), name = p.fit(label, r.w - 14 - p.tw(word));
        const int nw = p.tw(name), ww = p.tw(word), left = cx - (nw + 10 + ww) / 2, y = r.y + r.h - 15;
        if (cursor) p.rr(left + nw + 4, y - 4, ww + 12, 20, 10, p.ink), p.c.mark_cursor(left + nw + 4, y - 4, ww + 12, 20);
        p.t(name, left, y, p.ink);
        p.t(word, left + nw + 10, y, cursor ? p.bg : p.ink);
        return;
    }
    const int vw = large ? Pen::mw(value) : p.tw(value), bw = std::max(34, vw + 10);
    if (cursor) p.rr(cx - bw / 2, cy - 11, bw, 22, 10, p.ink), p.c.mark_cursor(cx - bw / 2, cy - 11, bw, 22);
    if (large) p.m(value, cx - vw / 2, cy - 9, cursor ? p.bg : p.ink);
    else p.t(value, cx - vw / 2, cy - 6, cursor ? p.bg : p.ink);
    p.tc(p.fit(label, r.w + 8), r.x, r.w, r.y + r.h - 15, p.ink);
}

void knob_small(const Pen& p, const std::string& label, const std::string& value, const Rect& r, float f, bool cursor, Argb k) {
    const int R0 = std::min(20, r.h / 2 - 3), cx = r.x + R0 + 4, cy = r.y + R0 + 1, lx = cx + R0 + 12, room = r.x + r.w - lx + 6;
    f = p.ease(cx, cy, std::clamp(f, 0.f, 1.f));
    p.arc(cx, cy, R0 - 4, 3, 1, p.dim);
    if (f > 0.f) p.arc(cx, cy, R0 - 4, 5, f, k);
    const Pt at = on_arc(cx, cy, R0 - 4, f);
    p.stop(at.x, at.y, 5, cursor ? p.ink : k, 2.5, cursor ? k : p.bg);
    const auto name = lines_of(p, label, room);
    const int up = name.size() > 1 ? 7 : 0;
    for (size_t i = 0; i < name.size(); ++i) p.t(name[i], lx, cy - 17 - up + static_cast<int>(i) * 14, p.soft);
    const bool large = big(value);
    const std::string v = large ? value : p.fit(value, room);
    const int vw = large ? Pen::mw(v) : p.tw(v), vy = cy - 3 + up;
    if (cursor) p.rr(lx - 6, vy, vw + 12, 21, 10, p.ink), p.c.mark_cursor(lx - 6, vy, vw + 12, 21);
    if (large) p.m(v, lx, vy + 2, cursor ? p.bg : p.ink);
    else p.t(v, lx, vy + 5, cursor ? p.bg : p.ink);
}

void toggle(const Pen& p, const std::string& label, bool on, const Rect& r, bool cursor, Argb k) {
    const int cy = r.y + r.h / 2 - (r.h > 46 ? (r.h - 46) / 2 : 0), ox = r.x + 6;
    p.track({{ox + 6., double(cy)}, {ox + 30., double(cy)}}, on ? 5 : 3, on ? k : p.dim);
    p.stop(on ? ox + 30 : ox + 6, cy, 7, on ? k : p.dim, 3.5, p.bg);
    const auto name = lines_of(p, label, r.w - 50);
    const int up = name.size() > 1 ? 7 : 0;
    for (size_t i = 0; i < name.size(); ++i) p.t(name[i], r.x + 56, cy - 13 - up + static_cast<int>(i) * 14, p.ink);
    const std::string v = on ? "On" : "Off";
    if (cursor) p.rr(r.x + 48, cy + up, p.tw(v) + 16, 17, 8, p.ink), p.c.mark_cursor(r.x + 48, cy + up, p.tw(v) + 16, 17);
    p.t(v, r.x + 56, cy + 2 + up, cursor ? p.bg : p.soft);
}

void level(const Pen& p, int x, int y, int w, float f, Argb k) {
    f = std::clamp(f, 0.f, 1.f);
    p.track({{x + 3., y + 4.}, {x + w - 3., y + 4.}}, 2, p.dim);
    if (f > 0.f) p.track({{x + 3., y + 4.}, {x + 3. + static_cast<int>(static_cast<float>(w - 6) * f), y + 4.}}, 6, k);
}

void foot(const Pen& p, const std::string& hints) { p.t(hints, 16, 460, p.soft); }

void side_list(const Pen& p, const SidebarInfo& side) {
    const Canvas::OriginScope here(p.c, p.l.sideLeft ? 0 : DESIGN_W - 106);
    for (int t = 0; t < side.tracks && t < 16; ++t) {
        const int y = 20 + t * 22;
        const bool plays = side.audible[t] && (!side.playing || !side.note[t].empty());
        const Argb k = plays ? p.tk(t) : mix(p.tk(t), p.bg, .45f);
        p.ad(12, y, 9, k);
        p.tc(num(t + 1), 1, 23, y - 6, Pen::on(k));
        const std::string note = side.note[t].empty() ? "-" : side.note[t];
        p.tr(note, 101, y - 6, p.soft);
        p.t(p.fit(side.name[t], 70 - p.tw(note)), 27, y - 6, plays ? p.ink : p.soft);
    }
    if (!side.page.empty()) p.t(side.page, 3, 418, p.ink);
    p.t(num(side.tempo) + " BPM", 6, 436, p.ink, 18);
    theme().page_map(p.c, p.l, side, {0, 308, 103, 100});
}

}  // namespace transit

using namespace transit;

// The disc and the title; returns where the subtitle ends.
static int title_of(const Pen& p, const std::string& title, int track, const std::string& subtitle, int right) {
    { const Canvas::OriginScope whole(p.c, 0); draw_ground(p.c, p.l); }   // under the sidebar too
    int x = 16;
    if (track >= 0) { p.disc(26, 24, 12, num(track + 1), p.tk(track), 12); x = 46; }
    const std::string name = p.fit(sentence(title), right - x, 18);
    p.t(name, x, 16, p.ink, 18);
    x += p.tw(name, 18) + 14;
    if (subtitle.empty() || x >= right) return x;
    const std::string sub = p.fit(subtitle, right - x);
    return x + p.t(sub, x, 21, p.soft) + 14;
}

Rect TransitTheme::frame(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const {
    const Pen p(c, l);
    const int o = origin(l), w = DESIGN_W;
    int free = 0;
    { const Canvas::OriginScope here(c, o); free = title_of(p, title, titleTrack, side.subtitle, w - 250); }
    const int a = std::max(free + 6, 280), b = w - 122;
    c.mark_strip({o + a, 12, b - a, 32});
    side_list(p, side);
    page_says(c, sentence(title), titleTrack, side, true, {o + 4, 46, w - 124, 416});
    return {o + 16, 54, w - 138, 408};
}

Rect TransitTheme::frame_full(Canvas& c, const DxLook& l, const std::string& title, int titleTrack, const SidebarInfo& side) const {
    const Pen p(c, l);
    const std::string bpm = num(side.tempo) + " BPM";
    const int bx = DESIGN_W - 16 - p.tw(bpm, 18), pw = side.page.empty() ? 0 : p.tw(side.page) + 16;
    const int free = title_of(p, title, titleTrack, side.subtitle, bx - 40 - pw), e = bx - 34 - pw;
    if (e - free - 2 >= 96) c.mark_strip({free + 2, 12, e - free - 2, 26});
    p.t(bpm, bx, 16, p.ink, 18);
    if (side.playing) p.tri(bx - 18, 20, p.ink);
    if (pw) p.tr(side.page, bx - 34, 21, p.soft);
    if (!side.hints.empty()) foot(p, p.fit(sentence(side.hints), DESIGN_W - 32));
    page_says(c, sentence(title), titleTrack, side, false, {8, 46, DESIGN_W - 16, 416});
    return {24, 54, DESIGN_W - 48, 408};
}

Rect TransitTheme::status_rect(const DxLook& l) const { return {origin(l) + 16, 465, DESIGN_W - 138, 10}; }

bool TransitTheme::scope(Canvas& c, const DxLook& l, const Rect& at, const float* wave, int count, Argb ink) const {
    std::vector<Pt> line;
    for (int x = 0; x <= at.w; x += 3) {   // the middle half of the buffer, the zoom of the shared scope
        const float v = wave ? wave[count / 4 + static_cast<int>(static_cast<int64_t>(x) * (count / 2 - 1) / at.w)] : 0.f;
        line.push_back({double(at.x + x), at.y + at.h / 2 + .85 * std::tanh(v * OscilloscopeModule::WAVEFORM_GAIN) * (at.h / 2 - 3)});
    }
    Pen(c, l).track(line, 2, ink);
    return true;
}

void TransitTheme::page_map(Canvas& c, const DxLook& l, const SidebarInfo& side, const Rect& r) const {
    const Pen p(c, l);
    const ScreenMap& m = side.map;
    const Argb line = p.tk(std::max(0, side.currentTrack));
    const int cw = (r.w - 12) / ScreenMap::COLS, ch = r.h / ScreenMap::ROWS;
    for (int row = 0; row < ScreenMap::ROWS; ++row) for (int col = 0; col < ScreenMap::COLS; ++col) {
        const std::string& s = m.label[row][col];
        if (s.empty()) continue;
        const bool lit = row == m.litRow && col == m.litCol, main = row == ScreenMap::MAIN;
        const int w = p.tw(s), x = r.x + 6 + col * cw + (cw - w) / 2 + (!main && s.size() == 1 ? 4 : 0), y = r.y + row * ch;
        // Where you are: a stop on a short piece of the track's line, under the letters.
        if (lit) {
            p.track({{x - 1., y + 16.}, {x + w + 1., y + 16.}}, 3, line);
        }
        p.t(s, x, y + 1, lit || main ? p.ink : p.soft);
    }
    const int mid = r.y + ScreenMap::MAIN * ch + 7;
    if (m.left) p.chev(r.x, mid - 1, 0, p.soft);
    if (m.right) p.chev(r.x + r.w - 6, mid - 1, 1, p.soft);
}

// ---- lettering
static std::string worded(const std::string& s) { return sentence(s); }

int TransitTheme::text(Canvas& c, const DxLook& l, const std::string& s, int x, int y, Argb ink, int size) const {
    const Pen p(c, l);
    return size < 15 ? p.t(worded(s), x, y - 2, ink) : p.t(s, x, y - 3, ink, size >= 40 ? 26 : 18);
}

int TransitTheme::text_width(const DxLook& l, const std::string& s, int size) const {
    (void)l;
    return size < 15 ? Canvas::label_width(worded(s), 12) : Canvas::label_width(s, size >= 40 ? 26 : 18);
}

void TransitTheme::key_hints(Canvas& c, const DxLook& l, const std::string& hints, int x, int y) const {
    if (y >= l.px(460)) x -= 8, y += 2;   // the last line stands at the drawings' edge
    text(c, l, hints, x, y, l.label_ink(), 12);
}

// ---- the grid screens
void TransitTheme::column_head(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track, bool current) const {
    const Pen p(c, l);
    if (track < 0) { p.t(worded(s), x, y - 2, current ? p.ink : p.soft); return; }
    if (s.size() <= 2) p.disc(x + w / 2, y + 5, 9, s, p.tk(track));
    else { const int n = p.tw(s) + 16; p.rr(x + (w - n) / 2, y - 4, n, 18, 9, p.tk(track)); p.tc(s, x, w, y - 1, Pen::on(p.tk(track))); }
}

static Argb cell_ground(const Pen& p, CellState st, int track) {
    return st == CellState::CURSOR ? p.ink : mix(p.tk(std::max(0, track)), p.bg, .6f);
}

void TransitTheme::play_mark(Canvas& c, const DxLook& l, int x, int y, int w, int h) const { Pen(c, l).r(x, y + h - 2, w, 3, ground_ink(l.pal)); }

void TransitTheme::cell(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, CellState st, int track) const {
    const Pen p(c, l);
    const bool marked = st == CellState::CURSOR || st == CellState::SELECTED;
    if (st == CellState::HOLLOW) p.ol(x, y, w, h, 10, p.dim, p.bg);
    if (marked) p.rr(x, y - 1, w, h + 2, 10, cell_ground(p, st, track));
    if (st == CellState::PLAYING) p.r(x, y + h - 2, w, 3, p.ink);
    if (st == CellState::EMPTY && s.find_first_not_of("-. ") == std::string::npos) { p.r(x + w / 2 - 1, y + h / 2 - 1, 3, 3, p.dim); return; }
    const Argb ink = st == CellState::CURSOR ? p.bg : st == CellState::EMPTY || st == CellState::DIM ? p.dim : st == CellState::SOFT || st == CellState::HOLLOW ? p.soft
                     : st == CellState::SELECTED ? Pen::on(cell_ground(p, st, track)) : p.ink;
    if (Pen::mw(s) <= w + 4 && s.size() <= 3) p.m(s, x + (w - Pen::mw(s)) / 2, y + (h - 18) / 2, ink);
    else p.tc(p.tw(s, 18) <= w ? s : p.fit(s, w), x, w, y + (h - (p.tw(s, 18) <= w ? 18 : 12)) / 2, ink, p.tw(s, 18) <= w ? 18 : 12);
}

void TransitTheme::effect(Canvas& c, const DxLook& l, const std::string& name, const std::string& value, int x, int y, int w, int h,
                          CellState ns, CellState vs, int track) const {
    (void)w;
    const Pen p(c, l);
    const auto marked = [](CellState st) { return st == CellState::CURSOR || st == CellState::SELECTED; };
    if (marked(ns)) p.rr(x - 5, y - 1, 36, h + 2, 9, cell_ground(p, ns, track));
    if (marked(vs)) p.rr(x + 32, y - 1, 28, h + 2, 9, cell_ground(p, vs, track));
    const bool none = ns == CellState::EMPTY || vs == CellState::EMPTY;
    const auto ink = [&](CellState st) { return st == CellState::CURSOR ? p.bg : st == CellState::SELECTED ? Pen::on(cell_ground(p, st, track))
                                                : st == CellState::SOFT ? p.soft : p.ink; };
    if (none) {
        if (!marked(ns) && !marked(vs)) p.r(x + 11, y + h / 2 - 1, 3, 3, p.dim);
        return;
    }
    p.t(name, x, y + (h - 12) / 2, ink(ns));
    p.m(value, x + 34, y + (h - 18) / 2, ink(vs));
}

void TransitTheme::signed_bar(Canvas& c, const DxLook& l, int v, int x, int y, int h, int left, int right, int track) const {
    const Pen p(c, l);
    if (!v) { p.r(x - 3, y + h / 2 - 1, 7, 3, p.soft); return; }
    const std::string n = (v > 0 ? "+" : "") + num(v);
    const int nw = p.tw(n), len = std::min(std::abs(v) * 3, v > 0 ? right - nw - 10 : left - 5), ny = y + (h - 12) / 2;
    p.r(v > 0 ? x + 1 : x - len, y + h / 2 - 4, len, 8, p.tk(std::max(0, track)));
    if (v > 0) p.t(n, x + len + 6, ny, p.soft);
    else if (len + nw + 10 <= left) p.tr(n, x - len - 5, ny, p.soft);
    else p.t(n, x + 6, ny, p.soft);
}

void TransitTheme::side_view(Canvas& c, const DxLook& l, const std::string& title, int x, int y, int w, int h) const {
    const Pen p(c, l);
    p.rr(x - 8, y - 4, w + 14, h + 6, 10, p.pan);
    if (title.empty()) return;
    p.t(sentence(title), x, l.px(22), p.ink);
    p.tr("view only", x + w, l.px(22), p.soft);
}

void TransitTheme::row_label(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, bool beat, bool cursorRow,
                             bool playing, bool quiet) const {
    (void)quiet;
    const Pen p(c, l);
    if (playing) p.rr(x, y, w, 18, 6, p.ink);
    p.tc(p.fit(s, w), x, w, y + 4, playing ? p.bg : beat || cursorRow ? p.ink : p.soft);
}

// ---- values
void TransitTheme::value_bar(Canvas& c, const DxLook& l, int x, int y, int w, float f, int track) const {
    const Pen p(c, l);
    transit::level(p, x, y - 3, w, f, track >= 0 ? p.tk(track) : p.soft);
}

void TransitTheme::meter(Canvas& c, const DxLook& l, int x, int y, int w, int h, float v, int track) const {
    const Pen p(c, l);
    v = std::clamp(v, 0.f, 1.f);
    const Argb k = track >= 0 ? p.tk(track) : p.soft;
    const double t = std::min(w, h) - 1, e = t / 2;
    const Pt a = h > w ? Pt{x + e, y + h - 1 - e} : Pt{x + e, y + e}, b = h > w ? Pt{x + e, y + e} : Pt{x + w - 1 - e, y + e};
    p.track({a, b}, std::min(t, 2.), p.dim);
    if (v > 0.f) p.track({a, {a.x + (b.x - a.x) * v, a.y + (b.y - a.y) * v}}, t, k);
}

void TransitTheme::control(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w,
                           float bar, bool cursor, int track) const {
    Pill k{sentence(label), value, bar, cursor, track, bar >= 0.f};
    pill(Pen(c, l), k, x, y, w, 23);
}

void TransitTheme::field(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, int x, int y, int w, int h, bool cursor, int track) const {
    const int ph = std::min(h, 24);
    pill(Pen(c, l), {sentence(label), value, -1.f, cursor, track, false}, x, y + (h - ph) / 2, w, ph);
}

void TransitTheme::button(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int h, bool cursor, int track) const {
    (void)track;
    std::string t = sentence(s);
    const bool more = t.size() > 2 && t.compare(t.size() - 2, 2, " >") == 0;
    if (more) t.resize(t.size() - 2);
    pill_button(Pen(c, l), t, x, y, w, h, cursor, more);
}

void TransitTheme::section(Canvas& c, const DxLook& l, const std::string& s, int x, int y, int w, int track) const {
    const Pen p(c, l);
    head(p, sentence(s), x, y - 4, x + w, p.tk(std::max(0, track)));
}

void TransitTheme::macro(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float f, bool cursor, int track) const {
    const Pen p(c, l);
    knob_big(p, sentence(label), value, r, f, cursor, p.tk(std::max(0, track)));
}

void TransitTheme::knob(Canvas& c, const DxLook& l, const std::string& label, const std::string& value, const Rect& r, float f, int on, bool cursor, int track) const {
    const Pen p(c, l);
    const Argb k = p.tk(std::max(0, track));
    if (on >= 0 && (value == "ON" || value == "OFF" || value == "On" || value == "Off")) toggle(p, sentence(label), on > 0, r, cursor, k);
    else knob_small(p, sentence(label), value, r, on >= 0 ? float(on) : f, cursor, k);
}

// ---- lines
void TransitTheme::plot(Canvas& c, const DxLook& l, const DxPlot& q, const Rect& r, int track) const {
    const Pen p(c, l);
    const Argb k = p.tk(std::max(0, track));
    p.rr(r.x, r.y, r.w, r.h, 8, p.pan);
    if (q.middle) p.r(r.x + 8, r.y + r.h / 2, r.w - 16, 1, p.dim);
    const int nh = q.name.empty() ? 0 : 18;
    if (nh) p.t(sentence(q.name), r.x + 8, r.y + 5, p.panSoft);
    const int x0 = r.x + 8, ww = r.w - 16, y0 = r.y + 4 + nh, hh = r.h - 8 - nh;
    const auto at = [&](const std::pair<float, float>& v) {
        return Pt{x0 + double(std::clamp(v.first, 0.f, 1.f)) * ww, y0 + (1. - double(std::clamp(v.second, 0.f, 1.f))) * (hh - 1)};
    };
    std::vector<Pt> line;
    for (const auto& v : q.line) line.push_back(at(v));
    p.track(line, 4, k);
    for (const auto& v : q.stops) { const Pt s = at(v); p.stop(s.x, s.y, 5.5, k, 3, p.bg); }
}

void TransitTheme::blocks(Canvas& c, const DxLook& l, const std::vector<DxBlock>& b, const Rect& r, int track) const {
    const Pen p(c, l);
    for (const DxBlock& k : b) {
        const int x0 = r.x + int(std::clamp(k.x, 0.f, 1.f) * float(r.w)), x1 = r.x + int(std::clamp(k.x + k.w, 0.f, 1.f) * float(r.w));
        const int y0 = r.y + int(std::clamp(k.y, 0.f, 1.f) * float(r.h)), y1 = r.y + int(std::clamp(k.y + k.h, 0.f, 1.f) * float(r.h));
        const int w = std::max(1, x1 - x0), h = std::max(1, y1 - y0);
        p.rr(x0, y0, w, h, std::min(w, h) / 2, k.tone == BlockTone::QUIET ? p.dim : k.tone == BlockTone::LIT ? p.ink : p.tk(std::max(0, track)));
    }
}

void TransitTheme::keyboard(Canvas& c, const DxLook& l, const std::vector<DxPianoKey>& keys, const Rect& r, int track) const {
    static constexpr int WHITE_OF[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6}, WHITES_BEFORE[12] = {0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6};
    const int n = int(keys.size()), last = n - 1;
    if (n <= 0) return;
    const Pen p(c, l);
    const int whites = last / 12 * 7 + WHITES_BEFORE[last % 12] + (WHITE_OF[last % 12] >= 0 ? 1 : 0);
    const Argb tr = p.tk(std::max(0, track));
    const auto edge = [&](int i) { return r.x + i * r.w / whites; };
    const int bw = std::max(6, r.w / whites * 6 / 10), bh = r.h * 6 / 10;
    for (const bool black : {false, true}) for (int i = 0; i < n; ++i) {
        if ((WHITE_OF[i % 12] < 0) != black) continue;
        const DxPianoKey& k = keys[size_t(i)];
        const int at = i / 12 * 7 + WHITES_BEFORE[i % 12];
        const int x = black ? edge(at) - bw / 2 : edge(at) + 1, w = black ? bw : edge(at + 1) - edge(at) - 2, h = black ? bh : r.h;
        const int q = std::min(6, w / 2);
        const Argb fill = k.lit ? p.ink : k.on ? tr : black ? p.soft : p.pan;
        if (black) p.rr(x - 1, r.y - 1, w + 2, h + 2, q, p.bg);
        p.rr(x, r.y, w, h, q, fill);
        const Argb mark = k.lit ? p.bg : k.on ? Pen::on(tr) : black ? p.bg : p.panSoft;
        // A stop: the root is an open one, a note of the scale a dot.
        const double sx = x + (w - 1) / 2., sy = r.y + h - 1 - std::min(8, w / 2 + 2), R = std::min(4., w / 2. - 1);
        if (k.root) p.stop(sx, sy, R, mark, R - 2, fill);
        else if (k.dot) p.ad(sx, sy, std::min(2., R), mark);
        if (k.cursor) for (int o = 0; o < 2; ++o) c.stroke_rect(x - 1 - o, r.y - 1 - o, w + 2 * (1 + o), h + 2 * (1 + o), p.ink);
    }
}

// ---- tabs
void TransitTheme::tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int current, int x, int y, int w, bool cursor, int track) const {
    const Pen p(c, l);
    const Argb k = p.tk(std::max(0, track));
    const int n = int(names.size());
    if (!n) return;
    std::vector<std::string> s;
    for (const auto& name : names) s.push_back(sentence(name));
    // All of them with their names in a row, or the ones about the current stop when they do not fit.
    int first = 0, end = n, total = 0;
    const auto sum = [&](int a, int b) { int q = 0; for (int i = a; i < b; ++i) q += p.tw(s[size_t(i)]); return q; };
    const auto fits = [&](int a, int b) { return sum(a, b) + 10 * (b - a) <= w; };
    while (!fits(first, end) && end - first > 1) { if (current - first > end - 1 - current) ++first; else --end; }
    total = sum(first, end);
    const int gap = (w - total) / (end - first);
    std::vector<int> at;
    int xx = x;
    for (int i = first; i < end; ++i) { const int tw = p.tw(s[size_t(i)]); at.push_back(xx + (gap + tw) / 2); xx += gap + tw; }
    const double ly = y + 7, x0 = first > 0 ? x : at.front(), x1 = end < n ? x + w - 1 : at.back();
    p.track({{x0, ly}, {x1, ly}}, 3, p.dim);
    if (current >= first && current < end) p.track({{x0, ly}, {double(at[size_t(current - first)]), ly}}, 4, k);
    for (int i = first; i < end; ++i) {
        const int cx = at[size_t(i - first)];
        const bool here = i == current;
        p.stop(cx, ly, here ? 7 : 5, here ? p.ink : i < current ? k : p.dim, here ? 3.5 : 2.5, here ? k : p.bg);
        const int tw = p.tw(s[size_t(i)]);
        if (here && cursor) p.rr(cx - tw / 2 - 7, y + 15, tw + 14, 16, 8, p.ink), c.mark_cursor(cx - tw / 2 - 7, y + 15, tw + 14, 16);
        p.t(s[size_t(i)], cx - tw / 2, y + 17, here ? (cursor ? p.bg : p.ink) : p.soft);
    }
}

int TransitTheme::page_tabs(Canvas& c, const DxLook& l, const std::vector<std::string>& names, int open, int x, int y, int w, Argb mark) const {
    const Pen p(c, l);
    int tx = x;
    p.track({{x + 4., y + 5.}, {x + w - 4., y + 5.}}, 3, p.dim);
    for (size_t i = 0; i < names.size(); ++i) {
        const std::string s = sentence(names[i]);
        const int tw = p.tw(s) + 28;
        const bool here = static_cast<int>(i) == open;
        p.rr(tx - 2, y - 4, tw + 4, 18, 9, p.bg);
        p.stop(tx + 8, y + 5, here ? 7 : 5, here ? p.ink : p.dim, here ? 3.5 : 2.5, here ? mark : p.bg);
        p.t(s, tx + 20, y - 1, here ? p.ink : p.soft);
        tx += tw + 14;
    }
    return 18;
}

int TransitTheme::next_tab(Canvas& c, const DxLook& l, const std::string& s, int right, int y, int track) const {
    const Pen p(c, l);
    const std::string t = sentence(s);
    const int w = p.tab_width(t), x = right - w;
    p.tab(1, t, x, y + 1, w, p.tk(std::max(0, track)));
    return x;
}

void TransitTheme::scroll_tab(Canvas& c, const DxLook& l, const std::string& s, char dir, int x, int y) const {
    const Pen p(c, l);
    const Argb k = p.tk(2);
    const int w = text_width(l, s, 12);
    if (dir == '<' || dir == '>') { p.tab(dir == '>', s, x, y + 1, w + 28, k); return; }
    p.rr(x, y + 1, w + 28, 18, 6, k);
    p.t(s, x + 7, y + 4, Pen::on(k));
    const int cx = x + w + 17;
    if (dir == 'v') p.chev_down(cx, y + 7, Pen::on(k));
    else for (int j = 0; j < 5; ++j) for (int e = -1; e < 2; e += 2) p.r(cx + e * j, y + 7 + j, 2, 2, Pen::on(k));
}

// ---- boxes
void TransitTheme::picture_box(Canvas& c, const DxLook& l, int x, int y, int w, int h, const std::string& title) const {
    const Pen p(c, l);
    p.rr(x, y, w, h, 8, p.pan);
    if (!title.empty()) p.t(sentence(title), x + 8, y + 5, p.panSoft);
}

Argb TransitTheme::icon_frame(Canvas& c, const DxLook& l, const Rect& r, const std::string&) const {
    const Pen p(c, l);
    p.rr(r.x, r.y, r.w, r.h, 8, p.pan);
    return p.pan;
}

void TransitTheme::dialog(Canvas& c, const DxLook& l, const Rect& r, const std::string& title) const {
    const Pen p(c, l);
    const Argb k = p.tk(2);
    p.rr(r.x - 1, r.y - 1, r.w + 2, r.h + 2, 13, l.pal.empty);
    p.rr(r.x, r.y, r.w, r.h, 12, p.pan);
    const std::string s = sentence(title);
    if (s.empty()) return;
    p.stop(r.x + 21, r.y + 20, 6, k, 3, p.pan);
    const int end = r.x + 34 + p.t(s, r.x + 34, r.y + 11, p.panInk, 18) + 12;
    if (end < r.x + r.w - 20) p.track({{double(end), r.y + 20.}, {r.x + r.w - 20., r.y + 20.}}, 3, k);
}

void TransitTheme::box(Canvas& c, const DxLook& l, int x, int y, int w, int h, Argb fill) const {
    if (w < 8 || h < 8) { c.fill_rect(x, y, w, h, fill); return; }
    Pen(c, l).rr(x, y, w, h, std::min({h / 2, w / 2, 11}), fill);
}

// The cursor travels as a pill that thins out on arrival; an edited value lights up in its pill.
bool TransitTheme::cursor_trail(Canvas& c, const DxLook& l, int x, int y, int w, int h, float fade) const {
    Pen(c, l).rr(x, y, w, h, std::min(h / 2, 11), with_alpha(ground_ink(l.pal), .4f * fade));
    return true;
}
bool TransitTheme::edit_flash(Canvas& c, const DxLook& l, int x, int y, int w, int h, float a) const {
    Pen(c, l).rr(x, y, w, h, std::min(h / 2, 11), with_alpha(l.pal.ground, a));
    return true;
}

void TransitTheme::outline(Canvas& c, const DxLook& l, const Rect& r, Argb line) const {
    if (r.w < 8 || r.h < 8) { c.stroke_rect(r.x, r.y, r.w, r.h, line); return; }
    // Open: what is under it stays.
    const int q = std::min({r.h / 2, r.w / 2, 11});
    const Pen p(c, l);
    int before = -1;
    for (int j = 0; j < r.h; ++j) {
        const int e = std::max(q - j, q - (r.h - 1 - j));
        const int i = static_cast<int>((e > 0 ? q - std::sqrt(std::max(0., q * q - (e - .5) * (e - .5))) : 0.) + .5);
        const bool edge = j == 0 || j == r.h - 1;
        const int n = edge ? r.w / 2 - i : std::max(1, std::abs((before < 0 ? i : before) - i));
        const int from = j < r.h / 2 ? i : std::min(i, before);
        p.r(r.x + from, r.y + j, n, 1, line);
        p.r(r.x + r.w - from - n, r.y + j, n, 1, line);
        before = i;
    }
}

// ---- the Studio's strips and parts
void TransitTheme::channel_strip(Canvas& c, const DxLook& l, const ChannelStrip& s, int x, int y, int w, int h) const {
    const Pen p(c, l);
    const Argb q = s.track < 0 ? p.soft : s.audible ? p.tk(s.track) : mix(p.tk(s.track), p.bg, .55f);
    const int cx = x + w / 2, fy = y + 22, fb = y + h - 40, xl = cx - 8;
    if (s.track < 0) p.tc(sentence(s.name), x, w, y + 3, p.ink);
    else p.disc(cx, y + 9, 9, s.name, q);
    const double yh = fb - 6 - static_cast<int>(static_cast<float>(fb - fy - 14) * std::clamp(s.fader, 0.f, 1.f));
    p.track({{double(xl), fy + 4.}, {double(xl), fb - 4.}}, 2, p.dim);
    p.track({{double(xl), yh}, {double(xl), fb - 4.}}, 6, q);
    p.stop(xl, yh, 9, s.cursor ? p.ink : q, 5, s.cursor ? q : p.bg);
    for (int k = 0; k < 2; ++k) {
        const int n = static_cast<int>(static_cast<float>(fb - fy) * std::clamp(s.level[k], 0.f, 1.f));
        if (n > 4) p.track({{cx + 8. + 7 * k, double(fb - n)}, {cx + 8. + 7 * k, fb - 3.}}, 4, mix(q, p.bg, .35f));
    }
    const int vw = Pen::mw(s.value);
    if (s.cursor) p.rr(cx - vw / 2 - 6, fb + 5, vw + 12, 20, 10, p.ink), c.mark_cursor(cx - vw / 2 - 6, fb + 5, vw + 12, 20);
    p.m(s.value, cx - vw / 2, fb + 6, s.cursor ? p.bg : s.audible ? p.ink : p.soft);
    if (!s.note.empty()) p.tc(p.fit(sentence(s.note), w + 6), x, w, fb + 27, p.soft);
}

void TransitTheme::part_row(Canvas& c, const DxLook& l, const std::vector<DxPart>& parts, int current, const Rect& r, bool cursor) const {
    const Pen p(c, l);
    const int n = std::max(1, int(parts.size())), gap = 10, each = std::min(150, (r.w + gap) / n - gap), h = 24, y = r.y + r.h - h;
    const auto middle = [&](int i) { return r.x + i * (each + gap) + each / 2; };
    const auto tone = [](Argb k) { return mix(k, 0xFF000000u, .13f); };
    for (int i = 0; i < int(parts.size()); ++i) for (int to = 0; to < int(parts.size()); ++to) {
        if (to == i || !(parts[size_t(i)].feeds >> to & 1u)) continue;
        const Argb k = tone(parts[size_t(i)].ink);
        const double lane = y - 18 + (i % 3) * 4, x0 = middle(i) - 6, x1 = middle(to) + 6, d = x1 > x0 ? 4 : -4;
        p.track({{x0, double(y)}, {x0, lane + 4}, {x0 + d, lane}, {x1 - d, lane}, {x1, lane + 4}, {x1, y - 3.}}, 3, k);
        for (int j = 0; j < 5; ++j) p.r(int(x1) - j, y - 2 - j, 2 * j + 1, 1, k);
    }
    for (int i = 0; i < int(parts.size()); ++i) {
        const DxPart& part = parts[size_t(i)];
        const Argb k = tone(part.ink);
        if (!part.pair.empty() && i + 1 < int(parts.size())) {   // two parts joined: what joins them stands between
            const double a = middle(i), b = middle(i + 1), m = (a + b) / 2, half = p.tw(part.pair) / 2. + 8;
            p.tc(part.pair, int(a), int(b - a), y - 19, p.ink);
            p.track({{a, y - 2.}, {a, y - 13.}, {m - half, y - 13.}}, 4, k);
            p.track({{m + half, y - 13.}, {b, y - 13.}, {b, y - 2.}}, 4, tone(parts[size_t(i) + 1].ink));
        }
        const int x = r.x + i * (each + gap);
        const std::string name = p.fit(part.on ? part.name : part.name + " off", each - 10);
        if (i == current) p.rr(x, y, each, h, h / 2, k);
        else { p.rr(x, y, each, h, h / 2, k); p.rr(x + 2, y + 2, each - 4, h - 4, h / 2 - 2, p.bg); }
        if (i == current && cursor) { outline(c, l, {x - 3, y - 3, each + 6, h + 6}, p.ink); c.mark_cursor(x, y, each, h); }
        p.tc(name, x, each, y + 6, i == current ? Pen::on(k) : part.on ? p.ink : p.soft);
    }
}

const ThemeParts& theme_transit() {
    static const TransitTheme t;
    return t;
}

}  // namespace pt::ui
