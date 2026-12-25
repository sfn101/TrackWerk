// SPDX-License-Identifier: GPL-3.0-or-later
#include "ui/synth_icons.h"

#include <algorithm>
#include <cmath>

namespace pt::ui {

namespace {

struct Cache {
    int model = -1, w = 0, h = 0;
    Argb ground = 0;
    std::vector<Argb> inks;
    std::vector<uint32_t> px;
};

// One path of a drawing: its colour and where its contours start in the blob.
struct Walk {
    const unsigned char* at;   // first contour count byte of the path
    Argb rgb;
};

// Reads the paths' colours and places; the blob is our own data, but a bad table must not run off its end.
bool walk(int model, int& iw, int& ih, std::vector<Walk>& out) {
    if (!synth_icon_exists(model)) return false;
    const unsigned char* p = kSynthIconBlob + kSynthIconAt[model];
    const unsigned char* end = kSynthIconBlob + kSynthIconBlobSize;
    if (end - p < 3) return false;
    iw = p[0], ih = p[1];
    const int n = p[2];
    p += 3;
    for (int i = 0; i < n; ++i) {
        if (end - p < 4) return false;
        out.push_back({p + 3, 0xFF000000u | unsigned(p[0]) << 16 | unsigned(p[1]) << 8 | p[2]});
        int contours = p[3];
        p += 4;
        while (contours-- > 0) {
            if (end - p < 2) return false;
            const int pts = p[0] | p[1] << 8;
            p += 2 + 2 * pts;
            if (p > end) return false;
        }
    }
    return iw > 0 && ih > 0;
}

struct Edge { float x0, y0, x1, y1; };

// Paints the path into `px` (w x h): non-zero winding, 4 x 4 samples a pixel, blended over what is there.
void paint(const unsigned char* at, Argb ink, double z, double ox, double oy, int w, int h, std::vector<uint32_t>& px, std::vector<unsigned char>& cov) {
    std::vector<Edge> edges;
    double top = 1e9, bottom = -1e9;
    int contours = at[0];
    const unsigned char* p = at + 1;
    while (contours-- > 0) {
        const int pts = p[0] | p[1] << 8;
        p += 2;
        for (int i = 0; i < pts; ++i) {
            const unsigned char* a = p + 2 * i;
            const unsigned char* b = p + 2 * ((i + 1) % pts);
            const Edge e{float(a[0] * z + ox), float(a[1] * z + oy), float(b[0] * z + ox), float(b[1] * z + oy)};
            top = std::min<double>(top, e.y0), bottom = std::max<double>(bottom, e.y0);
            edges.push_back(e);
        }
        p += 2 * pts;
    }
    if (edges.empty()) return;
    constexpr int N = 4;
    const int row0 = std::max(0, int(std::floor(top))), row1 = std::min(h, int(std::ceil(bottom)) + 1);
    std::fill(cov.begin() + std::ptrdiff_t(row0) * w, cov.begin() + std::ptrdiff_t(row1) * w, 0);
    std::vector<std::pair<float, int>> xs;
    for (int j = row0 * N; j < row1 * N; ++j) {
        const float y = (float(j) + .5f) / N;
        xs.clear();
        for (const Edge& e : edges) {
            if ((e.y0 <= y) == (e.y1 <= y)) continue;
            xs.push_back({e.x0 + (y - e.y0) / (e.y1 - e.y0) * (e.x1 - e.x0), e.y1 > e.y0 ? 1 : -1});
        }
        std::sort(xs.begin(), xs.end());
        int wind = 0;
        for (size_t i = 0; i + 1 < xs.size(); ++i) {
            wind += xs[i].second;
            if (!wind) continue;
            const int from = std::max(0, int(std::ceil(xs[i].first * N - .5f))), to = std::min(w * N, int(std::ceil(xs[i + 1].first * N - .5f)));
            for (int k = from; k < to; ++k) ++cov[size_t(j / N) * w + size_t(k / N)];
        }
    }
    for (int y = row0; y < row1; ++y)
        for (int x = 0; x < w; ++x) {
            const unsigned n = cov[size_t(y) * w + size_t(x)];
            if (!n) continue;
            uint32_t& d = px[size_t(y) * w + size_t(x)];
            const auto mix = [&](int sh) { return ((d >> sh & 255) * (N * N - n) + (ink >> sh & 255) * n + N * N / 2) / (N * N); };
            d = 0xFF000000u | mix(16) << 16 | mix(8) << 8 | mix(0);
        }
}

Cache g_cache;

}  // namespace

bool synth_icon_exists(int model) { return model >= 0 && model < 256 && kSynthIconAt[model] != 0xFFFFFFFFu; }

bool draw_synth_icon(Canvas& c, const ThemeParts& p, const DxLook& l, int model, const Canvas::Rect& r, Argb ground) {
    int iw = 0, ih = 0;
    std::vector<Walk> paths;
    if (r.w < 4 || r.h < 4 || !walk(model, iw, ih, paths)) return false;
    std::vector<Argb> inks;
    for (const Walk& wk : paths) inks.push_back(p.icon_ink(l, wk.rgb, ground));
    Cache& k = g_cache;
    if (k.model != model || k.w != r.w || k.h != r.h || k.ground != ground || k.inks != inks) {
        k.model = model, k.w = r.w, k.h = r.h, k.ground = ground, k.inks = inks;
        k.px.assign(size_t(r.w) * size_t(r.h), ground);
        std::vector<unsigned char> cov(size_t(r.w) * size_t(r.h));
        const double z = std::min(double(r.w) / iw, double(r.h) / ih);
        const double ox = (r.w - z * iw) / 2, oy = (r.h - z * ih) / 2;
        for (size_t i = 0; i < paths.size(); ++i) paint(paths[i].at, inks[i], z, ox, oy, r.w, r.h, k.px, cov);
    }
    c.copy_pixels(k.px.data(), r.x, r.y, r.w, r.h);
    return true;
}

IconPanelLayout icon_panel_layout(const DxLook& l, int w, int listMin) {
    IconPanelLayout o;
    const int gap = l.px(8), most = l.px(l.wide ? 224 : 170), least = l.px(100);
    o.panelW = std::clamp(w - listMin - gap, least, most);
    o.listW = w - o.panelW - gap;
    o.panelX = w - o.panelW;
    return o;
}

}  // namespace pt::ui
