#include "ui/synth_visuals.h"

#include <algorithm>
#include <cctype>
#include <cmath>

#include "studio/folder_synth.h"
#include "ui/premium.h"

namespace pt::ui::visuals {
void frog(Canvas& c, const AppState& s, int x, int y, int w, int h);   // studio_view.cpp: Studio's frog stage
namespace {
constexpr float kPi = 3.14159265359f;
using premium::mix;

// A two-pixel line: the pictures are read at arm's length on a handheld.
void thick(Canvas& c, int x0, int y0, int x1, int y1, Argb ink) {
    c.line(x0, y0, x1, y1, ink);
    c.line(x0, y0 + 1, x1, y1 + 1, ink);
}
// The frame and title every small picture shares; returns the drawing area inside it.
struct Area { int x, y, w, h; };
Area frame(Canvas& c, int x, int y, int w, int h, const std::string& title, const Theme& t) {
    c.panel_rect(x, y, w, h, darken(t.vizBackground, .85f), with_alpha(t.textParam, .25f), 5);
    if (!title.empty()) premium::label(c, title, x + 6, y + 3, with_alpha(t.textParam, .9f), w - 12, 12);
    return {x + 6, y + 18, w - 12, h - 23};
}
// A curve of `n` points (0..1 up) over the area, filled below and stroked.
void curve(Canvas& c, const Area& a, const float* v, int n, Argb ink) {
    int px = a.x, py = a.y + a.h - static_cast<int>(std::clamp(v[0], 0.f, 1.f) * a.h);
    for (int i = 1; i < n; ++i) {
        const int qx = a.x + i * (a.w - 1) / (n - 1), qy = a.y + a.h - static_cast<int>(std::clamp(v[i], 0.f, 1.f) * a.h);
        for (int fx = px; fx < qx; ++fx) c.fill_rect(fx, std::min(py, qy), 1, a.y + a.h - std::min(py, qy), with_alpha(ink, .14f));
        thick(c, px, py, qx, qy, ink);
        px = qx;
        py = qy;
    }
}
uint32_t next(uint32_t& seed) { return seed = seed * 1664525u + 1013904223u; }
float rnd(uint32_t& seed) { return static_cast<float>(next(seed) >> 8 & 0xFFFF) / 65535.f; }
float hash01(uint32_t k) { k ^= k >> 16; k *= 0x7feb352du; k ^= k >> 15; k *= 0x846ca68bu; k ^= k >> 16; return (k & 0xFFFF) / 65535.f; }

float lfo_value(int shape, float ph, uint32_t& seed, float& walk, int i) {
    switch (shape) {
        case 0: return ph < .5f ? ph * 2.f : 2.f - ph * 2.f;
        case 1: return .5f + .5f * std::sin(2 * kPi * ph);
        case 2: return ph;
        case 3: return 1.f - ph;
        case 4: return ph * ph * ph;
        case 5: return (1.f - ph) * (1.f - ph) * (1.f - ph);
        case 6: return ph < .5f ? 1.f : 0.f;
        case 7: return ph < .5f ? 0.f : 1.f;
        case 8: if (i % 8 == 0) next(seed); return static_cast<float>(seed >> 8 & 0xFF) / 255.f;
        default: walk = std::clamp(walk + (static_cast<float>(next(seed) >> 8 & 0xFF) / 255.f - .5f) * .25f, 0.f, 1.f); return walk;
    }
}
float wave_value(Wave w, float ph) {
    switch (w) {
        case Wave::SINE: return std::sin(2 * kPi * ph);
        case Wave::TRIANGLE: return ph < .5f ? 4 * ph - 1 : 3 - 4 * ph;
        case Wave::SAW: return 1 - 2 * ph;
        case Wave::RAMP: return 2 * ph - 1;
        case Wave::SQUARE: return ph < .5f ? 1.f : -1.f;
        case Wave::PULSE: return ph < .3f ? 1.f : -1.f;
        case Wave::NARROW: return ph < .12f ? 1.f : -1.f;
        case Wave::NOISE: return hash01(static_cast<uint32_t>(ph * 977.f) + 11u) * 2 - 1;
        case Wave::SHARK: return ph < .5f ? std::sin(kPi * ph) * 2 - 1 : 3 - 4 * ph;
    }
    return 0.f;
}
// The filter's level in dB at position `f` (0..1 over ten octaves) for a cutoff `fc` on the same scale.
float filter_db(int type, float f, float fc, float res) {
    const float r = std::pow(2.f, (f - fc) * 10.f), q = .7f + res * 9.f;
    const float den = std::sqrt((1 - r * r) * (1 - r * r) + (r / q) * (r / q));
    const float mag = type == 1 ? 1 / den : type == 2 ? r * r / den : (r / q) / den;
    return 20.f * std::log10(std::max(mag, 1e-4f));
}
// Draws the filter response over an area; the shared part of draw_filter and the scenes.
void filter_curve(Canvas& c, const Area& a, int type, float cutoff, float res, Argb ink, const Theme& t) {
    c.fill_rect(a.x, a.y + a.h * 20 / 50, a.w, 1, with_alpha(t.textParam, .25f));   // 0 dB
    if (type <= 0) return;
    float v[64];
    for (int i = 0; i < 64; ++i) v[i] = (std::clamp(filter_db(type, i / 63.f, cutoff, res), -30.f, 20.f) + 30.f) / 50.f;
    curve(c, a, v, 64, ink);
    const int cx = a.x + static_cast<int>(cutoff * (a.w - 1));
    c.fill_rect(cx, a.y, 1, a.h, with_alpha(ink, .35f));
}
// The live wave, from a rising zero crossing so it stands still, scaled to fill the height (the shape
// matters here, not the level).
void live_wave(Canvas& c, const Area& a, const float* s, int n, Argb ink) {
    if (!s || n < 64) return;
    float peak = .05f;
    for (int i = 0; i < n; ++i) if (std::isfinite(s[i])) peak = std::max(peak, std::fabs(s[i]));
    const float gain = .9f / peak;
    int start = 0;
    for (int i = 1; i < n / 2; ++i) if (s[i - 1] < 0 && s[i] >= 0) { start = i; break; }
    const int span = std::min(n - start, n / 2);
    int py = 0;
    for (int i = 0; i < a.w; ++i) {
        const float v = s[start + i * span / a.w] * gain;
        const int qy = a.y + a.h / 2 - static_cast<int>(std::clamp(std::isfinite(v) ? v : 0.f, -1.f, 1.f) * (a.h / 2 - 2));
        if (i) thick(c, a.x + i - 1, py, a.x + i, qy, ink);
        py = qy;
    }
}
void ellipse(Canvas& c, int cx, int cy, int rx, int ry, Argb ink) {
    int px = cx + rx, py = cy;
    for (int i = 1; i <= 32; ++i) {
        const float a = 2 * kPi * i / 32;
        const int qx = cx + static_cast<int>(rx * std::cos(a)), qy = cy + static_cast<int>(ry * std::sin(a));
        c.line(px, py, qx, qy, ink);
        px = qx;
        py = qy;
    }
}
bool has(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
}  // namespace

// ── small pictures ──────────────────────────────────────────────────────────────────────────────
void draw_envelope(Canvas& c, int x, int y, int w, int h, const Envelope& e, float dot, const std::string& title, const Theme& t) {
    const Area a = frame(c, x, y, w, h, title, t);
    // Segment widths follow the knobs (+ a little, so a zero still shows); a sustain holds for a fixed stretch.
    const float wa = .04f + e.attack, wh = e.hold > 0 ? .04f + e.hold : 0.f, wd = .04f + e.decay;
    const float ws = e.sustains ? .35f : 0.f, wr = e.sustains ? .04f + e.release : 0.f;
    const float total = wa + wh + wd + ws + wr, sus = e.sustains ? std::clamp(e.sustain, 0.f, 1.f) : 0.f;
    float v[64];
    for (int i = 0; i < 64; ++i) {
        const float p = total * i / 63.f;
        float y01;
        if (p < wa) y01 = p / wa;
        else if (p < wa + wh) y01 = 1;
        else if (p < wa + wh + wd) y01 = 1 - (1 - sus) * (p - wa - wh) / wd;
        else if (p < wa + wh + wd + ws) y01 = sus;
        else y01 = sus * (1 - (p - wa - wh - wd - ws) / std::max(wr, 1e-3f));
        v[i] = y01;
    }
    curve(c, a, v, 64, t.rowCursor);
    if (dot >= 0 && dot <= 1) {
        const int i = std::clamp(static_cast<int>(dot * 63.f + .5f), 0, 63);
        const int dx = a.x + i * (a.w - 1) / 63, dy = a.y + a.h - static_cast<int>(v[i] * a.h);
        c.fill_rect(dx - 3, dy - 3, 7, 7, t.textValue);
    }
}

float envelope_dot(const Envelope& e, float held, float released) {
    auto secs = [](float v) { return .005f + 4.f * v * v; };   // a knob's position as a time, for the dot only
    const float wa = .04f + e.attack, wh = e.hold > 0 ? .04f + e.hold : 0.f, wd = .04f + e.decay;
    const float ws = e.sustains ? .35f : 0.f, wr = e.sustains ? .04f + e.release : 0.f, total = wa + wh + wd + ws + wr;
    const float ta = secs(e.attack), th = e.hold > 0 ? secs(e.hold) : 0.f, td = secs(e.decay);
    if (released >= 0 && e.sustains) {
        const float tr = secs(e.release);
        return released > tr ? -1.f : (wa + wh + wd + ws + wr * released / tr) / total;
    }
    float p;
    if (held < ta) p = wa * held / ta;
    else if (held < ta + th) p = wa + wh * (held - ta) / th;
    else if (held < ta + th + td) p = wa + wh + wd * (held - ta - th) / td;
    else if (!e.sustains) return -1.f;
    else p = wa + wh + wd + ws * std::min(1.f, (held - ta - th - td) / 2.f);
    return p / total;
}

void draw_filter(Canvas& c, int x, int y, int w, int h, int type, float cutoff, float resonance, const std::string& title, const Theme& t) {
    const Area a = frame(c, x, y, w, h, title, t);
    filter_curve(c, a, type, std::clamp(cutoff, 0.f, 1.f), std::clamp(resonance, 0.f, 1.f), t.rowCursor, t);
    if (type <= 0) premium::label(c, "OFF", a.x + a.w / 2 - 10, a.y + a.h / 2 - 14, with_alpha(t.textParam, .6f), 40, 12);
}

void draw_lfo(Canvas& c, int x, int y, int w, int h, int shape, float phase, const std::string& title, const Theme& t) {
    const Area a = frame(c, x, y, w, h, title, t);
    float v[64];
    uint32_t seed = 0x5EEDu;
    float walk = .5f;
    for (int i = 0; i < 64; ++i) v[i] = lfo_value(shape, std::fmod(2.f * i / 63.f, 1.f), seed, walk, i);
    curve(c, a, v, 64, t.rowCursor);
    if (phase >= 0) {
        const int i = std::clamp(static_cast<int>(std::fmod(phase, 1.f) * 31.5f), 0, 63);
        c.fill_rect(a.x + i * (a.w - 1) / 63 - 3, a.y + a.h - static_cast<int>(v[i] * a.h) - 3, 7, 7, t.textValue);
    }
}

Wave wave_from_name(const std::string& raw) {
    std::string n = raw;
    std::transform(n.begin(), n.end(), n.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    if (has(n, "shark")) return Wave::SHARK;
    if (has(n, "tri")) return Wave::TRIANGLE;
    if (has(n, "rev") || has(n, "ramp")) return Wave::RAMP;
    if (has(n, "saw")) return Wave::SAW;
    if (has(n, "narrow")) return Wave::NARROW;
    if (has(n, "wide") || has(n, "pulse")) return Wave::PULSE;
    if (has(n, "square") || has(n, "sqr")) return Wave::SQUARE;
    if (has(n, "noise")) return Wave::NOISE;
    return Wave::SINE;
}

void draw_wave(Canvas& c, int x, int y, int w, int h, Wave wave, const std::string& title, const Theme& t) {
    const Area a = frame(c, x, y, w, h, title, t);
    c.fill_rect(a.x, a.y + a.h / 2, a.w, 1, with_alpha(t.textParam, .25f));
    int py = 0;
    for (int i = 0; i < a.w; ++i) {
        const float ph = std::fmod(2.f * i / a.w, 1.f);   // two cycles
        const int qy = a.y + a.h / 2 - static_cast<int>(wave_value(wave, ph) * (a.h / 2 - 2));
        if (i) thick(c, a.x + i - 1, py, a.x + i, qy, t.rowCursor);
        py = qy;
    }
}

void draw_shaper(Canvas& c, int x, int y, int w, int h, float drive, bool fold, const std::string& title, const Theme& t) {
    const Area a = frame(c, x, y, w, h, title, t);
    const int s = std::min(a.w, a.h), ox = a.x + (a.w - s) / 2;
    c.stroke_rect(ox, a.y, s, s, with_alpha(t.textParam, .2f));
    c.line(ox, a.y + s - 1, ox + s - 1, a.y, with_alpha(t.textParam, .3f));   // straight through
    const float k = 1.f + 9.f * std::clamp(drive, 0.f, 1.f);
    int py = 0;
    for (int i = 0; i < s; ++i) {
        const float in = 2.f * i / (s - 1) - 1.f;
        const float out = fold ? std::sin(in * (1.f + 3.f * drive) * kPi / 2) : std::tanh(k * in) / std::tanh(k);
        const int qy = a.y + s / 2 - static_cast<int>(out * (s / 2 - 1));
        if (i) thick(c, ox + i - 1, py, ox + i, qy, t.rowCursor);
        py = qy;
    }
}

// ── the XY pad (moved from Studio's synth page, which now calls this) ──────────────────────────
void draw_xy_pad(Canvas& c, int px, int py, int pw, int ph, int a, int b, uint64_t ms, bool motion, const std::string& hint, const Theme& t) {
    const int inner = 8;
    c.panel_rect(px, py, pw, ph, mix(t.rowEvery4th, t.background, .5f), with_alpha(t.rowCursor, .55f), 5);
    for (int g = 1; g < 4; ++g) {
        c.fill_rect(px + inner + g * (pw - 2 * inner) / 4, py + inner, 1, ph - 2 * inner, with_alpha(t.textParam, .18f));
        c.fill_rect(px + inner, py + inner + g * (ph - 2 * inner) / 4, pw - 2 * inner, 1, with_alpha(t.textParam, .18f));
    }
    const int gx = c.tween(0x2100000u, std::clamp(a, 0, 255)), gy = c.tween(0x2100001u, std::clamp(b, 0, 255));
    const int dx = px + inner + gx * (pw - 2 * inner - 1) / 255, dy = py + ph - inner - 1 - gy * (ph - 2 * inner - 1) / 255;
    c.fill_rect(px + inner, dy, pw - 2 * inner, 1, with_alpha(t.rowCursor, .35f));   // the crosshair
    c.fill_rect(dx, py + inner, 1, ph - 2 * inner, with_alpha(t.rowCursor, .35f));
    if (motion) {
        const int phase = static_cast<int>((ms / 90) % 6);
        c.stroke_rect(dx - 4 - phase, dy - 4 - phase, 9 + 2 * phase, 9 + 2 * phase, with_alpha(t.rowCursor, .5f - .08f * phase));
    }
    c.fill_rect(dx - 2, dy - 2, 5, 5, t.rowCursor);
    if (!hint.empty()) premium::label(c, hint, px + 10, py + ph - 20, with_alpha(t.textParam, .8f), pw - 20, 10);
}

// ── the big animation ───────────────────────────────────────────────────────────────────────────
// The DX7's 32 algorithms, decoded from Plaits' operator table (vendor plaits/dsp/fm/algorithms.cc): per operator
// (OP1..OP6) the operators modulating it (bit k = OP k+1), the carriers, and the feedback loop's source and
// destination operator.
struct FmAlgorithm { uint8_t mods[6]; uint8_t carriers, fbSource, fbDest; };
const FmAlgorithm kFmAlgorithms[32] = {
    {{2,0,8,16,32,0}, 5, 6, 6},   // 1
    {{2,0,8,16,32,0}, 5, 2, 2},   // 2
    {{2,4,0,16,32,0}, 9, 6, 6},   // 3
    {{2,4,0,16,32,0}, 9, 4, 6},   // 4
    {{2,0,8,0,32,0}, 21, 6, 6},   // 5
    {{2,0,8,0,32,0}, 21, 5, 6},   // 6
    {{2,0,24,0,32,0}, 5, 6, 6},   // 7
    {{2,0,24,0,32,0}, 5, 4, 4},   // 8
    {{2,0,24,0,32,0}, 5, 2, 2},   // 9
    {{2,4,0,48,0,0}, 9, 3, 3},   // 10
    {{2,4,0,48,0,0}, 9, 6, 6},   // 11
    {{2,0,56,0,0,0}, 5, 2, 2},   // 12
    {{2,0,56,0,0,0}, 5, 6, 6},   // 13
    {{2,0,8,48,0,0}, 5, 6, 6},   // 14
    {{2,0,8,48,0,0}, 5, 2, 2},   // 15
    {{22,0,8,0,32,0}, 1, 6, 6},   // 16
    {{22,0,8,0,32,0}, 1, 2, 2},   // 17
    {{14,0,0,16,32,0}, 1, 3, 3},   // 18
    {{2,4,0,32,32,0}, 25, 6, 6},   // 19
    {{4,4,0,48,0,0}, 11, 3, 3},   // 20
    {{4,4,0,32,32,0}, 27, 3, 3},   // 21
    {{2,0,32,32,32,0}, 29, 6, 6},   // 22
    {{0,4,0,32,32,0}, 27, 6, 6},   // 23
    {{0,0,32,32,32,0}, 31, 6, 6},   // 24
    {{0,0,0,32,32,0}, 31, 6, 6},   // 25
    {{0,4,0,48,0,0}, 11, 6, 6},   // 26
    {{0,4,0,48,0,0}, 11, 3, 3},   // 27
    {{2,0,8,16,0,0}, 37, 5, 5},   // 28
    {{0,0,8,0,32,0}, 23, 6, 6},   // 29
    {{0,0,8,16,0,0}, 39, 5, 5},   // 30
    {{0,0,0,0,32,0}, 31, 6, 6},   // 31
    {{0,0,0,0,0,0}, 63, 6, 6},   // 32
};

// The voice's algorithm: carriers on the bottom row into the output line, each modulator above the operator
// it modulates, the feedback loop. A box is as bright as its operator's level; one at 0 is a dim outline.
// `level` (0..1) makes the boxes glow with the sound.
void fm_algorithm(Canvas& c, const Area& a, const uint8_t* voice, float level, uint64_t ms, const Theme& t) {
    const Argb ink = t.rowCursor, dim = with_alpha(t.textParam, .35f);
    int algorithm = 0, feedback = 0, opLevel[6] = {99, 99, 99, 99, 99, 99};
    if (voice) {
        algorithm = std::min(voice[110] & 31, 31);
        feedback = voice[111] & 7;
        for (int op = 0; op < 6; ++op) opLevel[op] = std::min(voice[(5 - op) * 17 + 14] & 127, 99);
    }
    const FmAlgorithm& alg = kFmAlgorithms[algorithm];
    // Rows: a carrier is row 0, a modulator one above the operator it modulates (its highest).
    int row[6] = {}, col[6], cols = 0;
    for (int pass = 0; pass < 6; ++pass)
        for (int op = 0; op < 6; ++op)
            for (int m = 0; m < 6; ++m)
                if (alg.mods[op] >> m & 1) row[m] = std::max(row[m], row[op] + 1);
    // Columns: each carrier's tree from the left, a modulator over the first operator it reaches.
    bool placed[6] = {};
    const auto place = [&](auto&& self, int op) -> void {
        placed[op] = true;
        int sum = 0, count = 0;
        for (int m = 0; m < 6; ++m)
            if ((alg.mods[op] >> m & 1) && !placed[m]) { self(self, m); sum += col[m]; ++count; }
        col[op] = count ? sum / count : 2 * cols++;
    };
    for (int op = 0; op < 6; ++op) if ((alg.carriers >> op & 1) && !placed[op]) place(place, op);
    for (int m = 0; m < 6; ++m) {   // a modulator of several operators sits centred over them
        int sum = 0, count = 0;
        for (int op = 0; op < 6; ++op) if (alg.mods[op] >> m & 1) { sum += col[op]; ++count; }
        if (count > 1) col[m] = sum / count;
    }
    int rows = 1;
    for (int op = 0; op < 6; ++op) rows = std::max(rows, row[op] + 1);
    const int bw = 46, bh = 18, outY = a.y + a.h - 4;
    const int rowH = std::min(30, (a.h - 14) / rows), span = std::max(1, 2 * cols - 1);
    const int left = a.x + 96, wide = std::min(a.w - 120, 2 * cols * 64);
    int bx[6], by[6];
    for (int op = 0; op < 6; ++op) {
        bx[op] = left + (cols == 1 ? wide / 2 : col[op] * (wide - bw) / std::max(1, span - 1)) - (cols == 1 ? bw / 2 : 0);
        by[op] = outY - 10 - (row[op] + 1) * rowH + (rowH - bh);
    }
    for (int op = 0; op < 6; ++op) {
        for (int m = 0; m < 6; ++m)
            if (alg.mods[op] >> m & 1) thick(c, bx[m] + bw / 2, by[m] + bh, bx[op] + bw / 2, by[op], dim);
        if (alg.carriers >> op & 1) c.line(bx[op] + bw / 2, by[op] + bh, bx[op] + bw / 2, outY, dim);
    }
    int outL = a.x + a.w, outR = a.x;
    for (int op = 0; op < 6; ++op)
        if (alg.carriers >> op & 1) { outL = std::min(outL, bx[op] + bw / 2); outR = std::max(outR, bx[op] + bw / 2); }
    c.fill_rect(outL, outY, std::max(2, outR - outL + 1), 2, with_alpha(ink, .4f + .6f * level));
    {   // the feedback loop: out of the source's right side, round, into the destination's
        const int s0 = alg.fbSource - 1, d0 = alg.fbDest - 1;
        const Argb fc = feedback ? ink : dim;
        const int sx = bx[s0] + bw, sy = by[s0] + bh / 2, dx = bx[d0] + bw, dy = by[d0] + bh / 2, ex = std::max(sx, dx) + 8;
        c.line(sx, sy, ex, sy, fc);
        c.line(ex, std::min(sy, dy - bh / 2 - 3), ex, sy, fc);
        c.line(dx - bw / 2, dy - bh / 2 - 3, ex, std::min(sy, dy - bh / 2 - 3), fc);
        c.line(dx - bw / 2, dy - bh / 2 - 3, dx - bw / 2, dy - bh / 2, fc);
    }
    for (int op = 0; op < 6; ++op) {
        const float lv = opLevel[op] / 99.f;
        const float pulse = .6f + .4f * std::sin(ms * .003f + op);
        const Argb fill = opLevel[op] ? mix(t.rowEvery4th, ink, std::clamp(lv * (.35f + .45f * level * pulse), 0.f, 1.f))
                                      : darken(t.vizBackground, .85f);
        c.panel_rect(bx[op], by[op], bw, bh, fill, with_alpha(ink, opLevel[op] ? .6f : .2f), 3);
        premium::label(c, std::to_string(op + 1), bx[op] + bw / 2 - 3, by[op] + 3, opLevel[op] ? t.textValue : dim, bw - 4, 12);
    }
    premium::label(c, "ALG " + std::to_string(algorithm + 1), a.x + 2, a.y + 4, t.textValue, 90, 12);
    premium::label(c, "FEEDBACK " + std::to_string(feedback), a.x + 2, a.y + 20, with_alpha(t.textParam, .8f), 90, 11);
}

void draw_fm_algorithm(Canvas& c, int x, int y, int w, int h, const uint8_t* voice, const std::string& title, const Theme& t) {
    const Area a = frame(c, x, y, w, h, title, t);
    fm_algorithm(c, a, voice, .5f, 0, t);
}

void draw_dx7_envelope(Canvas& c, int x, int y, int w, int h, const uint8_t rate[4], const uint8_t level[4], bool pitch,
                       const std::string& title, const Theme& t) {
    const Area a = frame(c, x, y, w, h, title, t);
    if (pitch) c.fill_rect(a.x, a.y + a.h / 2, a.w, 1, with_alpha(t.textParam, .35f));   // level 50: the note itself
    // From L4, rate k runs to level k; level 3 holds while the key is down, then rate 4 returns to L4. A segment
    // is as long as its rate is slow (99 fastest) and its distance far.
    float len[5];
    for (int k = 0; k < 4; ++k) {
        const float from = level[(k + 3) % 4] / 99.f, to = level[k] / 99.f, slow = 1.f - std::min(rate[k], uint8_t(99)) / 99.f;
        len[k < 3 ? k : 4] = .02f + slow * slow * (.25f + std::fabs(to - from));
    }
    len[3] = .3f;   // the held key
    const float total = len[0] + len[1] + len[2] + len[3] + len[4];
    const float at[6] = {level[3] / 99.f, level[0] / 99.f, level[1] / 99.f, level[2] / 99.f, level[2] / 99.f, level[3] / 99.f};
    float v[64];
    for (int i = 0; i < 64; ++i) {
        float p = total * i / 63.f;
        int k = 0;
        while (k < 4 && p > len[k]) p -= len[k++];
        v[i] = at[k] + (at[k + 1] - at[k]) * std::clamp(p / std::max(len[k], 1e-4f), 0.f, 1.f);
    }
    curve(c, a, v, 64, t.rowCursor);
}

void draw_dx7_scaling(Canvas& c, int x, int y, int w, int h, int breakPoint, int leftDepth, int rightDepth, int leftCurve,
                      int rightCurve, const std::string& title, const Theme& t) {
    const Area a = frame(c, x, y, w, h, title, t);
    // Across, the keys A-1..C8 (0..99); the middle line is the operator's own level, up louder, down softer.
    const Argb dim = with_alpha(t.textParam, .35f);
    c.fill_rect(a.x, a.y + a.h / 2, a.w, 1, dim);
    const int bp = std::clamp(breakPoint, 0, 99);
    c.fill_rect(a.x + bp * (a.w - 1) / 99, a.y, 1, a.h, dim);
    float v[64];
    for (int i = 0; i < 64; ++i) {
        const int key = i * 99 / 63;
        const bool left = key < bp;
        const float span = left ? std::max(bp, 1) : std::max(99 - bp, 1);
        const float d = std::fabs(key - bp) / span;              // 0 at the break point, 1 at the keyboard's end
        const int curveType = left ? leftCurve : rightCurve;     // -LIN, -EXP, +EXP, +LIN
        const float shape = (curveType == 1 || curveType == 2) ? d * d * d : d;
        const float sign = curveType <= 1 ? -1.f : 1.f;
        v[i] = .5f + .5f * sign * shape * std::clamp(left ? leftDepth : rightDepth, 0, 99) / 99.f;
    }
    curve(c, a, v, 64, t.rowCursor);
}

void draw_scene(Canvas& c, int x, int y, int w, int h, const SceneInput& in, SceneState& st, const Theme& t) {
    if (st.model != in.model) { st = SceneState{}; st.model = in.model; st.lastMs = in.ms; }
    const float dt = std::clamp((in.ms - st.lastMs) / 1000.f, 0.f, .1f);
    st.lastMs = in.ms;
    // The sound's level and its onsets: what makes the pictures strike with the notes.
    float level = 0;
    const int n = std::min(in.waveCount, 256);
    for (int i = in.waveCount - n; i < in.waveCount; ++i) level += std::fabs(in.wave[i]);
    level = n ? std::min(1.f, std::sqrt(level / n * 4.f)) : 0.f;   // perceptual: quiet notes still move the pictures
    const bool onset = level > .15f && level > st.slowLevel * 1.3f + .05f;
    st.slowLevel += (level - st.slowLevel) * std::min(1.f, dt * 4.f);
    st.level += (level - st.level) * std::min(1.f, dt * 20.f);
    st.flash = onset ? 1.f : std::max(0.f, st.flash - dt * 3.f);
    const float A = in.macro[0], B = in.macro[1];
    const std::string& name = in.name;
    const Argb ink = t.rowCursor, dim = with_alpha(t.textParam, .35f);

    if ((name == "FROGGY" || name == "CROAKER") && in.app) { frog(c, *in.app, x, y, w, h); return; }
    c.panel_rect(x, y, w, h, darken(t.vizBackground, .85f), with_alpha(t.rowCursor, .30f), 6);
    premium::label(c, name, x + 8, y + 4, with_alpha(t.textParam, .9f), w - 16, 12);
    const Area a{x + 10, y + 20, w - 20, h - 28};

    // ── designs drawn from the engine's own values (studio::SynthVisual), one figure per sounding voice ──
    using SV = studio::SynthVisual;
    const SV* vs = in.voices;
    const int nv = vs ? std::min(in.voiceCount, 8) : 0;
    const auto struck = [&](const SV& v) {   // a new strike or grain since the last frame: glow
        const int k = v.voice & 31;
        if (v.events != st.events[k]) { st.events[k] = v.events; st.hit[k] = 1.f; }
        return st.hit[k];
    };
    for (float& h : st.hit) h = std::max(0.f, h - dt * 4.f);
    const auto idle = [&](const char* hint) {
        premium::label(c, hint, a.x + 4, a.y + a.h / 2 - 6, with_alpha(t.textParam, .5f), a.w - 8, 11);
    };
    const bool engineDesign = name == "S GRAVITY BOUNCE" || name == "S ORBIT BELLS" || name == "S GRAVITY RAIN" ||
                              name == "DUB SIREN" || name == "ACID BOX" || name.rfind("G ", 0) == 0;
    if (engineDesign && vs) {
        // The bells each voice is ringing: v[13+3k] ratio, v[14+3k] level.
        const auto ring = [&](const SV& v) { float s = 0; for (int k = 0; k < 4; ++k) s += v.v[14 + 3 * k]; return std::min(1.f, s); };
        if (name == "S GRAVITY BOUNCE" || name == "S ORBIT BELLS" || name == "S GRAVITY RAIN") {
            // The strike field: every bell you hear is a dot where it sounds (time runs to the left, 4 s across),
            // as high as its pitch, as big as it was struck; its tail fades exactly as that bell does (its decay
            // per sample at the engine's 48 kHz). A strike is a bell whose level jumps or whose pitch changes.
            // shortcut: a bell struck twice within one drawn frame shows once; rare (only the quietest bell is reused).
            const Area field{a.x + 170, a.y, a.w - 170, a.h};
            const float nowS = in.ms / 1000.f, span = 4.f;
            const Argb palette[4] = {ink, t.textValue, mix(ink, t.textValue, .5f), mix(ink, t.textParam, .5f)};
            for (int i = 0; i < nv; ++i) {
                const SV& v = vs[i];
                const int s = v.voice & 31;
                for (int k = 0; k < 4; ++k) {
                    const float ratio = v.v[13 + 3 * k], env = v.v[14 + 3 * k];
                    if (env > st.bell[s][k] + .05f || (ratio != st.bellRatio[s][k] && env > .1f)) {
                        float* e = st.strikes[st.strikeAt++ % 96];
                        e[0] = nowS;
                        e[1] = 69.f + 12.f * std::log2(std::max(1.f, v.hz * ratio) / 440.f);
                        e[2] = std::min(1.f, env);
                        e[3] = v.v[15 + 3 * k];
                        e[4] = static_cast<float>(s);
                        e[5] = 1.f;
                    }
                    st.bell[s][k] = env;
                    st.bellRatio[s][k] = ratio;
                }
            }
            c.fill_rect(field.x - 6, field.y, 1, field.h, dim);
            float lo = 1e9f, hi = -1e9f;
            for (const auto& e : st.strikes)
                if (e[5] > 0 && nowS - e[0] <= span) { lo = std::min(lo, e[1]); hi = std::max(hi, e[1]); }
            if (lo > hi) { lo = 48.f; hi = 72.f; }
            lo -= 3.f;
            hi = std::max(hi + 3.f, lo + 24.f);
            for (auto& e : st.strikes) {
                if (e[5] <= 0) continue;
                const float age = nowS - e[0];
                if (age < 0 || age > span) { e[5] = 0; continue; }
                const int right = field.x + field.w - 1;
                const int x0 = right - static_cast<int>(age / span * (field.w - 1));
                const int y0 = field.y + field.h - 5 - static_cast<int>((e[1] - lo) / (hi - lo) * (field.h - 10));
                const Argb col = palette[static_cast<int>(e[4]) & 3];
                const float perSec = std::log(std::max(e[3], 1e-6f)) * 48000.f;   // ln(level) per second, < 0
                float now = e[2];
                for (int px = 0; x0 + px < right; px += 2) {
                    const float l = e[2] * std::exp(perSec * px / (field.w - 1.f) * span);
                    if (l < .01f) break;
                    now = l;
                    c.fill_rect(x0 + px, y0, 2, 1, with_alpha(col, std::min(1.f, l * 1.6f)));
                }
                premium::disc(c, x0, y0, 2 + static_cast<int>(e[2] * 6), with_alpha(col, std::max(.35f, std::min(1.f, now * 2.f))));
            }
            if (!nv) premium::label(c, "Each dot is a bell you hear: height its pitch, size how hard, the tail how long it rings.",
                                    field.x + 4, field.y + 4, with_alpha(t.textParam, .5f), field.w - 8, 10);
            // Where the strikes come from: the scene itself, small, on the left.
            const Area sceneArea{a.x, a.y, 160, a.h};
            {
                const Area a = sceneArea;   // the figures below draw in the left part
            if (name == "S GRAVITY BOUNCE") {
                // Each voice's ball at the engine's height (v[0], from 1 when it is dropped); a strike lights the floor.
                const int floorY = a.y + a.h - 6, r = 7;
                c.fill_rect(a.x, floorY, a.w, 3, dim);
                if (!nv) { (void)0; return; }
                for (int i = 0; i < nv; ++i) {
                    const SV& v = vs[i];
                    const float glow = struck(v), lvl = ring(v);
                    const int bx = a.x + a.w * (2 * i + 1) / (2 * nv);
                    const float hgt = std::clamp(v.v[0], 0.f, 1.f);
                    const int by = floorY - r - static_cast<int>(hgt * (a.h - 2 * r - 6));
                    for (int k = 0; k < 4; ++k) {   // each bell's ring spreads as it fades
                        const float l = v.v[14 + 3 * k];
                        if (l < .01f) continue;
                        const int rx = 8 + static_cast<int>((1.f - std::min(1.f, l * 2.f)) * 34);
                        ellipse(c, bx, floorY + 1, rx, std::max(2, rx / 5), with_alpha(ink, std::min(1.f, l * 2.f)));
                    }
                    if (glow > 0) c.fill_rect(bx - 22, floorY - 1, 44, 2, with_alpha(ink, glow));
                    const int shadow = 4 + static_cast<int>(14 * (1 - hgt));
                    c.fill_rect(bx - shadow, floorY + 3, 2 * shadow, 2, with_alpha(t.textParam, .3f));
                    premium::disc(c, bx, by, r, mix(mix(ink, t.textValue, .35f), ink, std::max(glow, lvl)));
                }
                return;
            }
            if (name == "S ORBIT BELLS") {
                // Each voice's body at the engine's orbit phase (v[2]); it strikes as it crosses a spoke, fastest near
                // the sun (phase 0, on the right).
                const int cx = a.x + a.w / 2, cy = a.y + a.h / 2, rx = std::min(a.w / 2 - 12, a.h * 3 / 2), ry = a.h / 2 - 6;
                ellipse(c, cx, cy, rx, ry, dim);
                float spoke[4] = {};
                for (int i = 0; i < nv; ++i) {
                    const float g = struck(vs[i]);
                    const int s = static_cast<int>(vs[i].v[2] * 4.f) & 3;   // the spoke it last crossed
                    spoke[s] = std::max(spoke[s], g);
                }
                for (int s = 0; s < 4; ++s) {
                    const float ang = s * kPi / 2;
                    c.line(cx, cy, cx + static_cast<int>(rx * std::cos(ang)), cy + static_cast<int>(ry * std::sin(ang)),
                           mix(dim, ink, spoke[s]));
                }
                premium::disc(c, cx + rx * 6 / 10, cy, 8, mix(ink, t.textValue, .3f));
                if (!nv) { (void)0; return; }
                for (int i = 0; i < nv; ++i) {
                    const SV& v = vs[i];
                    const float ang = 2 * kPi * v.v[2], glow = st.hit[v.voice & 31];
                    const int bx = cx + static_cast<int>(rx * std::cos(ang)), by = cy + static_cast<int>(ry * std::sin(ang));
                    if (glow > 0) ellipse(c, bx, by, 8 + static_cast<int>(10 * (1 - glow)), 8 + static_cast<int>(10 * (1 - glow)), with_alpha(ink, glow));
                    premium::disc(c, bx, by, 5 + std::min(3, static_cast<int>(ring(v) * 4)), ink);
                }
                return;
            }
            if (name == "S GRAVITY RAIN") {
                // Each voice's streams (v[3]): a drop falls from its height (v[6+3i]) as the engine counts its time to
                // landing (v[4+3i] of v[5+3i]); where it lands, a ripple and a bell.
                const int surface = a.y + a.h - 10;
                c.fill_rect(a.x, surface, a.w, 2, dim);
                int columns = 0;
                for (int i = 0; i < nv; ++i) columns += std::clamp(static_cast<int>(vs[i].v[3]), 1, 3);
                int col = 0;
                for (int i = 0; i < nv; ++i) {
                    const SV& v = vs[i];
                    struck(v);
                    const int streams = std::clamp(static_cast<int>(v.v[3]), 1, 3), k = v.voice & 31;
                    for (int d = 0; d < streams; ++d, ++col) {
                        const float left = v.v[4 + 3 * d], whole = std::max(1e-4f, v.v[5 + 3 * d]), from = v.v[6 + 3 * d];
                        const int sx = a.x + a.w * (2 * col + 1) / (2 * columns);
                        if (left > st.drop[k][d] + 1e-4f)   // a new drop: the last one has landed
                            for (auto& r : st.dots)
                                if (r[2] <= 0) { r[0] = static_cast<float>(sx); r[2] = 1.f; r[3] = .4f + ring(v); break; }
                        st.drop[k][d] = left;
                        const float f = std::clamp(1.f - left / whole, 0.f, 1.f);   // falling under gravity: height x (1 - f²)
                        const float hgt = std::clamp(from / 1.05f, 0.f, 1.f) * (1.f - f * f);
                        const int sy = surface - 7 - static_cast<int>(hgt * (surface - a.y - 8));
                        c.fill_rect(sx, sy, 2, 7, ink);
                    }
                }
                for (auto& r : st.dots) {
                    if (r[2] <= 0) continue;
                    const int rx = 4 + static_cast<int>((1 - r[2]) * 40 * r[3]);
                    ellipse(c, static_cast<int>(r[0]), surface, rx, std::max(2, rx / 5), with_alpha(ink, r[2]));
                    r[2] -= dt * 1.2f;
                }
                if (!nv) (void)0;
                return;
            }
            }
        }
        if (name == "DUB SIREN") {
            // The pitch the engine plays now (v[0], octaves from the note: LFO plus sweep), traced over time.
            std::copy(st.trail + 1, st.trail + 160, st.trail);
            st.trail[159] = nv ? vs[0].v[0] : 0.f;
            const int mid = a.y + a.h / 2;
            c.fill_rect(a.x, mid, a.w, 1, dim);
            float span = .25f;   // scaled to the widest sweep on screen, at least a quarter octave either way
            for (float o : st.trail) span = std::max(span, std::fabs(o));
            int py = mid;
            for (int i = 0; i < 160; ++i) {
                const int qx = a.x + i * (a.w - 8) / 159;
                const int qy = mid - static_cast<int>(std::clamp(st.trail[i] / span, -1.f, 1.f) * (a.h / 2 - 4));
                if (i) thick(c, a.x + (i - 1) * (a.w - 8) / 159, py, qx, qy, i > 130 ? ink : with_alpha(ink, .55f));
                py = qy;
            }
            if (nv) c.fill_rect(a.x + a.w - 12, py - 4, 9, 9, ink);
            else idle("Play a note: the trace is the pitch the siren sweeps.");
            return;
        }
        if (name == "ACID BOX") {
            // The four-pole filter where the engine has it now (v[0] Hz, swept by the envelope v[1]).
            live_wave(c, a, in.wave, in.waveCount, dim);
            if (!nv) { filter_curve(c, a, 1, std::clamp(.2f + .6f * A, 0.f, 1.f), B, dim, t); return; }
            const float hz = std::max(20.f, vs[0].v[0]);
            filter_curve(c, a, 1, std::clamp(std::log2(hz / 20.f) / 10.f, 0.f, 1.f), std::clamp(vs[0].v[2], 0.f, 1.f), ink, t);
            return;
        }
        if (name.rfind("G ", 0) == 0) {
            // Each voice's 16 grain heads: across, how far through its window (v[3g]); up, its pitch against the
            // note (v[3g+1], two octaves down to four up); size, the window's level now.
            c.fill_rect(a.x, a.y + a.h * 2 / 3, a.w, 1, dim);   // the note's own pitch
            if (!nv) { idle("Play notes: every grain each voice plays is a dot, crossing as its window plays."); return; }
            for (int i = 0; i < nv; ++i) {
                struck(vs[i]);
                for (int g = 0; g < 16; ++g) {
                    const float amp = vs[i].v[3 * g + 2];
                    if (amp <= 0.f) continue;
                    const float age = std::clamp(vs[i].v[3 * g], 0.f, 1.f), ratio = std::fabs(vs[i].v[3 * g + 1]);
                    const float win = .5f - .5f * std::cos(2 * kPi * age);
                    const float oct = std::clamp(std::log2(std::max(ratio, 1e-3f)), -2.f, 4.f);
                    const int s = 2 + static_cast<int>(win * 6);
                    const int gx = a.x + static_cast<int>(age * (a.w - s));
                    const int gy = a.y + a.h * 2 / 3 - static_cast<int>(oct / 6.f * a.h) - s / 2;
                    c.fill_rect(gx, std::clamp(gy, a.y, a.y + a.h - s), s, s, with_alpha(ink, .3f + .7f * win));
                }
            }
            return;
        }
    }
    if (name == "S GRAVITY BOUNCE") {
        const float g = (5.f + 105.f * A * A) * .08f;
        st.ballV -= g * dt;
        st.ballY += st.ballV * dt;
        if (st.ballY <= 0 || (onset && st.ballY > .3f)) {
            st.ballY = 0;
            st.ballV = std::fabs(st.ballV) * (.35f + .6f * B);
            if (st.ballV < .5f) st.ballV = std::sqrt(2 * g * (.4f + .6f * rnd(st.seed)));
            st.flash = 1;
        }
        const int floorY = a.y + a.h - 6, r = 11, bx = a.x + a.w / 2;
        const int by = floorY - r - static_cast<int>(std::min(st.ballY, 1.2f) / 1.2f * (a.h - 2 * r - 6));
        c.fill_rect(a.x, floorY, a.w, 3, mix(dim, ink, st.flash));
        if (st.flash > 0) c.fill_rect(bx - 60, floorY - 2, 120, 2, with_alpha(ink, st.flash * .6f));
        const int shadow = 6 + static_cast<int>(24 * (1 - std::min(st.ballY, 1.f)));
        c.fill_rect(bx - shadow, floorY + 3, 2 * shadow, 2, with_alpha(t.textParam, .3f));
        premium::disc(c, bx, by, r, ink);
        return;
    }
    if (name == "S ORBIT BELLS") {
        const float e = .2f + .6f * B, speed = (.3f + 2.f * A) * (1 + e * std::cos(st.orbit)) * (1 + e * std::cos(st.orbit));
        st.orbit = std::fmod(st.orbit + speed * dt, 2 * kPi);
        const int cx = a.x + a.w / 2, cy = a.y + a.h / 2, rx = a.h * 3 / 2, ry = a.h / 2 - 4;
        const int sector = static_cast<int>(st.orbit / (2 * kPi) * 4) & 3;
        for (int s = 0; s < 4; ++s) {
            const float ang = s * kPi / 2;
            c.line(cx, cy, cx + static_cast<int>(rx * std::cos(ang)), cy + static_cast<int>(ry * std::sin(ang)),
                   s == sector ? mix(dim, ink, std::max(.3f, st.flash)) : dim);
        }
        ellipse(c, cx, cy, rx, ry, dim);
        const int fx = cx - static_cast<int>(rx * e * .8f);
        premium::disc(c, fx, cy, 9, mix(ink, t.textValue, .3f));
        const int pxp = cx + static_cast<int>(rx * std::cos(st.orbit)), pyp = cy + static_cast<int>(ry * std::sin(st.orbit));
        premium::disc(c, pxp, pyp, 6, ink);
        return;
    }
    if (name == "S GRAVITY RAIN") {
        const int surface = a.y + a.h - 10;
        const int streaks = 6 + static_cast<int>(B * 18);
        for (int k = 0; k < streaks; ++k) {   // the rain still falling
            const float fx = hash01(k * 7u + 1u), off = hash01(k * 13u + 5u);
            const float yy = std::fmod(in.ms * (.0004f + .0012f * A) + off, 1.f);
            const int sx = a.x + static_cast<int>(fx * a.w), sy = a.y + static_cast<int>(yy * (surface - a.y));
            c.fill_rect(sx, sy, 1, 6, dim);
        }
        if (onset) {   // a strike: a ripple where a drop lands
            for (auto& d : st.dots)
                if (d[2] <= 0) { d[0] = rnd(st.seed); d[2] = 1.f; d[3] = .5f + level; break; }
        }
        c.fill_rect(a.x, surface, a.w, 2, dim);
        for (auto& d : st.dots) {
            if (d[2] <= 0) continue;
            const float age = 1 - d[2];
            const int rx = 4 + static_cast<int>(age * 50 * d[3]), cx = a.x + static_cast<int>(d[0] * a.w);
            ellipse(c, cx, surface, rx, std::max(2, rx / 5), with_alpha(ink, d[2]));
            d[2] -= dt * .9f;
        }
        return;
    }
    if (name == "DUB SIREN") {
        const float rate = .5f + 6.f * A, depth = .15f + .8f * B;
        int py = 0;
        for (int i = 0; i < a.w; ++i) {
            const float tt = in.ms / 1000.f - (a.w - i) / 200.f;
            const int qy = a.y + a.h / 2 - static_cast<int>(std::sin(tt * rate * 2 * kPi) * depth * (a.h / 2 - 4));
            if (i) thick(c, a.x + i - 1, py, a.x + i, qy, i > a.w - 40 ? ink : dim);
            py = qy;
        }
        c.fill_rect(a.x + a.w - 5, py - 4, 9, 9, ink);
        return;
    }
    if (name == "FM SYSEX") {
        // The voice's algorithm as it plays (the patch, or the Algorithm knob); drawn by fm_algorithm.
        fm_algorithm(c, a, in.fmVoice, st.level, in.ms, t);
        return;
    }
    if (name == "ACID BOX") {
        live_wave(c, a, in.wave, in.waveCount, dim);
        filter_curve(c, a, 1, std::clamp(.2f + .6f * A + st.level * .2f, 0.f, 1.f), B, ink, t);
        return;
    }
    if (name == "MD MINI") {
        const studio::FolderSynthInfo* f = studio::folder_synth(in.model);
        const int col = a.w / 4;
        for (int o = 0; o < 3; ++o) {
            Wave wv = Wave::SAW;
            if (f && in.controls && o < f->controlCount && f->controls[o].choices > 0 && f->controls[o].choiceNames)
                wv = wave_from_name(f->controls[o].choiceNames[std::clamp(in.controls[o] * f->controls[o].choices / 256, 0, f->controls[o].choices - 1)]);
            const int oy = a.y + o * a.h / 3, oh = a.h / 3 - 6;
            int py = 0;
            for (int i = 0; i < col; ++i) {
                const int qy = oy + oh / 2 - static_cast<int>(wave_value(wv, std::fmod(2.f * i / col, 1.f)) * (oh / 2 - 1));
                if (i) thick(c, a.x + i - 1, py, a.x + i, qy, ink);
                py = qy;
            }
            c.line(a.x + col + 6, oy + oh / 2, a.x + col + 30, a.y + a.h / 2, dim);   // into the filter
        }
        const Area fa{a.x + col + 36, a.y, a.w - col - 36, a.h};
        live_wave(c, fa, in.wave, in.waveCount, dim);
        filter_curve(c, fa, 1, A, B, ink, t);
        return;
    }
    if (name == "SID CHIP") {
        if (!in.wave || in.waveCount < 64) return;
        const int cols = 48, cw = a.w / cols;
        float peak = .05f;
        for (int i = 0; i < in.waveCount; ++i) if (std::isfinite(in.wave[i])) peak = std::max(peak, std::fabs(in.wave[i]));
        for (int i = 0; i < cols; ++i) {
            const float v = in.wave[in.waveCount / 2 + i * (in.waveCount / 2) / cols] / peak;
            const int lvl = static_cast<int>(std::lround(std::clamp(std::isfinite(v) ? v : 0.f, -1.f, 1.f) * 6));
            const int top = a.y + a.h / 2 - lvl * (a.h / 14);
            c.fill_rect(a.x + i * cw, std::min(top, a.y + a.h / 2), cw - 1, std::max(2, std::abs(lvl) * (a.h / 14)), ink);
        }
        return;
    }
    if (name.rfind("SP ", 0) == 0) {
        // 24 bands by a small direct transform of the newest 256 samples; FREEZE holds them.
        const bool freeze = name == "SP FREEZE";
        const int bands = 24, bw = a.w / bands;
        float mags[24], top = 1e-3f;
        for (int b = 0; b < bands; ++b) {
            float re = 0, im = 0;
            const float k = 2 * kPi * (1 + b * b * .35f) / 256.f;
            for (int i = 0; i < n; ++i) { const float s = in.wave[in.waveCount - n + i]; re += s * std::cos(k * i); im += s * std::sin(k * i); }
            mags[b] = std::sqrt(re * re + im * im);
            top = std::max(top, mags[b]);
        }
        for (int b = 0; b < bands; ++b) {   // relative to the strongest band, scaled by the level
            const float mag = std::sqrt(mags[b] / top) * st.level;
            st.bars[b] = mag > st.bars[b] ? mag : st.bars[b] - dt * (freeze ? .05f : 1.5f);
            const int bh2 = static_cast<int>(std::max(0.f, st.bars[b]) * a.h);
            c.fill_rect(a.x + b * bw, a.y + a.h - bh2, bw - 2, bh2, mix(dim, ink, std::max(0.f, st.bars[b])));
        }
        return;
    }
    if (name.rfind("G ", 0) == 0) {
        // Grains: born with the sound, placed by the first macro, spread by the second.
        const int births = static_cast<int>(st.level * 150.f * dt + rnd(st.seed));
        for (int b = 0; b < births; ++b)
            for (auto& d : st.dots)
                if (d[2] <= 0) {
                    d[0] = std::clamp(A + (rnd(st.seed) - .5f) * (.2f + .8f * B), 0.f, 1.f);
                    d[1] = rnd(st.seed);
                    d[2] = 1.f;
                    d[3] = 2 + rnd(st.seed) * 4;
                    break;
                }
        for (auto& d : st.dots) {
            if (d[2] <= 0) continue;
            const int s = static_cast<int>(d[3]);
            c.fill_rect(a.x + static_cast<int>(d[0] * (a.w - s)), a.y + static_cast<int>(d[1] * (a.h - s)), s, s, with_alpha(ink, d[2]));
            d[2] -= dt * 1.5f;
        }
        return;
    }
    if (name.rfind("R ", 0) == 0 || name == "P STRING" || name == "S KARPLUS NYLON") {
        const int modes = 1 + static_cast<int>(A * 5), mid = a.y + a.h / 2;
        const float amp = st.level * (a.h / 2 - 4), wob = std::sin(in.ms * .025f);
        c.fill_rect(a.x, mid - 8, 3, 17, dim);
        c.fill_rect(a.x + a.w - 3, mid - 8, 3, 17, dim);
        int py = mid;
        for (int i = 0; i < a.w; ++i) {
            const float u = static_cast<float>(i) / (a.w - 1);
            const float d = std::sin(kPi * u) * wob + .5f * std::sin(kPi * modes * u) * std::sin(in.ms * .041f);
            const int qy = mid - static_cast<int>(d * amp * .7f);
            if (i) thick(c, a.x + i - 1, py, a.x + i, qy, ink);
            py = qy;
        }
        return;
    }
    if (name.rfind("E ", 0) == 0) {
        const int kx = 1 + static_cast<int>(A * 3), ky = 1 + static_cast<int>(B * 2);
        const float amp = st.level * 14.f * std::sin(in.ms * .02f);
        for (int gy = 0; gy < 5; ++gy)
            for (int gx = 0; gx < 13; ++gx) {
                const float u = gx / 12.f, v = gy / 4.f;
                const float z = std::sin(kPi * kx * u) * std::sin(kPi * ky * v + kPi / 2) * amp;
                const int px2 = a.x + 20 + gx * (a.w - 40) / 12, py2 = a.y + 10 + gy * (a.h - 20) / 4 - static_cast<int>(z);
                c.fill_rect(px2 - 2, py2 - 2, 5, 5, mix(dim, ink, std::min(1.f, std::fabs(z) / 10.f + .3f)));
            }
        return;
    }
    // Every other synth: the live wave, with the macros as bars at the right.
    const Area wa{a.x, a.y, a.w - 60, a.h};
    c.fill_rect(wa.x, wa.y + wa.h / 2, wa.w, 1, dim);
    live_wave(c, wa, in.wave, in.waveCount, ink);
    for (int m = 0; m < 3; ++m) {
        const int bx = a.x + a.w - 52 + m * 18, bh2 = static_cast<int>(std::clamp(in.macro[m], 0.f, 1.f) * (a.h - 14));
        c.fill_rect(bx, a.y, 12, a.h - 14, with_alpha(t.textParam, .12f));
        c.fill_rect(bx, a.y + a.h - 14 - bh2, 12, bh2, ink);
        c.draw_text(std::string(1, static_cast<char>('A' + m)), bx + 1, a.y + a.h - 10, t.textParam, 1, 2);
    }
}

}  // namespace pt::ui::visuals
