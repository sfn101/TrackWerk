#include "ui/themes/transit_draw.h"

namespace pt::ui::transit {

std::string sentence(const std::string& s) {
    std::string out = s;
    size_t i = 0;
    bool first = true;
    while (i < s.size()) {
        if (!((s[i] >= 'A' && s[i] <= 'Z') || (s[i] >= '0' && s[i] <= '9'))) { ++i; continue; }
        size_t e = i;
        bool digit = false, lower = false;
        while (e < s.size() && s[e] != ' ' && s[e] != '/' && s[e] != '+') {
            digit |= s[e] >= '0' && s[e] <= '9';
            lower |= s[e] >= 'a' && s[e] <= 'z';
            ++e;
        }
        static const char* const keep[] = {"NNA", "MCA", "MCB", "MCC", "SLE", "RK1", "RK2", "RK3", "RK4", "TK1", "TK2", "TK3", "TK4", "LFO", "FM", "EQ", "DB", "XY", "AM", "PM", "FX", "OTT", "DUST", "MIDI", "USB",
                                           "ASIO", "CPU", "BPM", "CC", "SF2", "WAV", "LP", "HP", "BP", "DX", "ADSR", "AHD",
                                           "ID", "OK", "VA", "PW", "A", "B", "L", "R", "X", "Y"};
        const std::string word = s.substr(i, e - i);
        bool same = digit || lower;
        for (const char* k : keep) same |= word == k;
        if (!same) for (size_t j = i + (first ? 1 : 0); j < e; ++j) if (out[j] >= 'A' && out[j] <= 'Z') out[j] = static_cast<char>(out[j] + 32);
        first = false;
        i = e;
    }
    return out;
}

std::string title_case(const std::string& s) {
    std::string out = s;
    bool start = true;
    for (char& ch : out) {
        if (!start && ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch + 32);
        start = ch == ' ' || ch == '-' || (ch >= '0' && ch <= '9');
    }
    return out;
}

void Pen::track(const std::vector<Pt>& p, double w, Argb k) const {
    if (p.empty()) return;
    if (smooth::on(c)) return smooth::stroke(c, p, w, k);
    // The coverage of the whole line first, then one blend per pixel: joints stay clean.
    static thread_local std::vector<float> cover;
    static thread_local std::vector<int> touched;
    const size_t cells = static_cast<size_t>(DESIGN_W) * DESIGN_H;
    if (cover.size() != cells) cover.assign(cells, 0.f);
    touched.clear();
    const int ox = c.origin_x();
    for (size_t s = 0; s + 1 < p.size() || s == 0; ++s) {
        const Pt a = p[s], b = p[std::min(s + 1, p.size() - 1)];
        const double dx = b.x - a.x, dy = b.y - a.y, len = dx * dx + dy * dy;
        const int y0 = std::max(0, static_cast<int>(std::min(a.y, b.y) - w - 1)), y1 = std::min(DESIGN_H - 1, static_cast<int>(std::max(a.y, b.y) + w + 1));
        const int x0 = std::max(-ox, static_cast<int>(std::min(a.x, b.x) - w - 1)), x1 = std::min(DESIGN_W - 1 - ox, static_cast<int>(std::max(a.x, b.x) + w + 1));
        for (int j = y0; j <= y1; ++j) for (int i = x0; i <= x1; ++i) {
            const double u = len > 0. ? std::clamp(((i - a.x) * dx + (j - a.y) * dy) / len, 0., 1.) : 0.;
            const double v = w / 2 + .5 - std::hypot(i - a.x - u * dx, j - a.y - u * dy);
            if (v <= 0.) continue;
            float& q = cover[static_cast<size_t>(j) * DESIGN_W + i + ox];
            if (q == 0.f) touched.push_back(j * DESIGN_W + i + ox);
            q = std::max(q, static_cast<float>(std::min(v, 1.)));
        }
    }
    for (int at : touched) {
        px(at % DESIGN_W - ox, at / DESIGN_W, cover[static_cast<size_t>(at)], k);
        cover[static_cast<size_t>(at)] = 0.f;
    }
}

void Pen::star(int cx, int cy, double R, Argb k) const {
    if (smooth::on(c)) return smooth::star(c, cx, cy, R, k);
    constexpr double PI = 3.14159265358979, FIFTH = 1.2566371, A = .6283185, e = .42;
    for (int j = -8; j <= 8; ++j) for (int i = -8; i <= 8; ++i) {
        double z = std::fmod(std::atan2(static_cast<double>(i), static_cast<double>(-j)) + 4 * PI, FIFTH);
        z = std::min(z, FIFTH - z);
        const double lim = R * e * std::sin(A) / (std::sin(z) * (1 - e * std::cos(A)) + e * std::sin(A) * std::cos(z));
        px(cx + i, cy + j, lim - std::hypot(i, j) + .5, k);
    }
}

void Pen::arc(double cx, double cy, double R, double w, double f, Argb k) const {
    std::vector<Pt> q;
    for (int i = 0; i <= 40; ++i) {
        const double a = (135. + 270. * f * i / 40.) * 3.14159265358979 / 180.;
        q.push_back({cx + R * std::cos(a), cy + R * std::sin(a)});
    }
    track(q, w, k);
}

}  // namespace pt::ui::transit
