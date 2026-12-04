// PROTOTYPE tool (proto/bank-display, never merged): SONG and CHAIN as the app draws them, with chain
// and phrase ids in banks 0-7, through the real TrackerLayout. PT_BANK_MODE picks the display (helpers.h).
//   bankshot <out.png> [cvd]   one sheet: a row per theme, columns SONG 4:3, CHAIN 4:3, SONG 16:9
//   with cvd, three more sheets of the first theme as seen with protanopia, deuteranopia, tritanopia.
#include "ui/layout.h"
#include "ui/app_state.h"
#include "ui/canvas.h"
#include "ui/theme.h"
#include "songcore/model.h"
#include "songcore/project_io.h"

#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <vector>

static uint32_t crc_table[256];
static uint32_t crc(const unsigned char* p, size_t n, uint32_t c = 0xffffffffu) {
    for (size_t i = 0; i < n; ++i) c = crc_table[(c ^ p[i]) & 255] ^ (c >> 8);
    return c;
}
static void chunk(FILE* f, const char* type, const std::vector<unsigned char>& data) {
    const uint32_t n = uint32_t(data.size());
    const unsigned char len[4] = {(unsigned char)(n >> 24), (unsigned char)(n >> 16), (unsigned char)(n >> 8), (unsigned char)n};
    fwrite(len, 1, 4, f);
    std::vector<unsigned char> body(type, type + 4);
    body.insert(body.end(), data.begin(), data.end());
    fwrite(body.data(), 1, body.size(), f);
    const uint32_t c = crc(body.data(), body.size()) ^ 0xffffffffu;
    const unsigned char cc[4] = {(unsigned char)(c >> 24), (unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c};
    fwrite(cc, 1, 4, f);
}
static void png(const std::string& path, const std::vector<uint32_t>& px, int w, int h) {
    for (uint32_t i = 0; i < 256; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
        crc_table[i] = c;
    }
    std::vector<unsigned char> raw;
    for (int y = 0; y < h; ++y) {
        raw.push_back(0);
        for (int x = 0; x < w; ++x) {
            const uint32_t p = px[size_t(y) * w + x];
            raw.push_back((unsigned char)(p >> 16)); raw.push_back((unsigned char)(p >> 8)); raw.push_back((unsigned char)p);
        }
    }
    std::vector<unsigned char> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (unsigned char v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    for (size_t i = 0; i < raw.size(); i += 65535) {
        const size_t n = std::min<size_t>(65535, raw.size() - i);
        z.push_back(i + n == raw.size());
        z.push_back((unsigned char)n); z.push_back((unsigned char)(n >> 8));
        z.push_back((unsigned char)~n); z.push_back((unsigned char)(~n >> 8));
        z.insert(z.end(), raw.begin() + i, raw.begin() + i + n);
    }
    const uint32_t ad = (b << 16) | a;
    z.push_back((unsigned char)(ad >> 24)); z.push_back((unsigned char)(ad >> 16)); z.push_back((unsigned char)(ad >> 8)); z.push_back((unsigned char)ad);
    FILE* f = fopen(path.c_str(), "wb");
    const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);
    std::vector<unsigned char> ihdr = {(unsigned char)(w >> 24), (unsigned char)(w >> 16), (unsigned char)(w >> 8), (unsigned char)w,
                                       (unsigned char)(h >> 24), (unsigned char)(h >> 16), (unsigned char)(h >> 8), (unsigned char)h,
                                       8, 2, 0, 0, 0};
    chunk(f, "IHDR", ihdr);
    chunk(f, "IDAT", z);
    chunk(f, "IEND", {});
    fclose(f);
}

// Machado, Oliveira & Fernandes 2009, severity 1, on linear RGB.
static double lin(int v) { const double c = v / 255.0; return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); }
static int gam(double c) { c = c < 0 ? 0 : c > 1 ? 1 : c; const double v = c <= 0.0031308 ? c * 12.92 : 1.055 * std::pow(c, 1 / 2.4) - 0.055; return int(std::lround(v * 255)); }
static const double CVD[3][9] = {
    {0.152286, 1.052583, -0.204868, 0.114503, 0.786281, 0.099216, -0.003882, -0.048116, 1.051998},
    {0.367322, 0.860646, -0.227968, 0.280085, 0.672501, 0.047413, -0.011820, 0.042940, 0.968881},
    {1.255528, -0.076749, -0.178779, -0.078411, 0.930809, 0.147602, 0.004733, 0.691367, 0.303900}};
static std::vector<uint32_t> simulate(const std::vector<uint32_t>& in, int k) {
    std::vector<uint32_t> out(in.size());
    const double* m = CVD[k];
    for (size_t i = 0; i < in.size(); ++i) {
        const double r = lin((in[i] >> 16) & 255), g = lin((in[i] >> 8) & 255), b = lin(in[i] & 255);
        out[i] = 0xFF000000u | (uint32_t(gam(m[0] * r + m[1] * g + m[2] * b)) << 16) |
                 (uint32_t(gam(m[3] * r + m[4] * g + m[5] * b)) << 8) | uint32_t(gam(m[6] * r + m[7] * g + m[8] * b));
    }
    return out;
}

static songcore::Project make_song() {
    auto p = songcore::make_default_project();
    p.name = "SCORE SKETCH";
    p.chains.clear();
    for (int i = 0; i < 2048; ++i) p.chains.emplace_back(i);   // the pool as eight banks would hold it
    p.phrases.clear();
    for (int i = 0; i < 2048; ++i) p.phrases.emplace_back(i);
    const int E = -1;
    const int rows[10][8] = {
        {0x001, 0x002, 0x003, 0x004, 0x110, E, E, E},
        {0x001, 0x002, 0x003, 0x005, 0x111, 0x2A0, E, E},
        {0x001, 0x102, 0x003, 0x004, 0x112, 0x2A1, 0x3F0, E},
        {0x101, 0x102, 0x1A3, 0x104, 0x113, 0x2A2, 0x3F1, 0x700},
        {0x101, 0x102, 0x1A3, 0x104, 0x114, 0x2A3, 0x3F2, 0x701},
        {0x001, 0x002, 0x003, 0x004, 0x110, 0x2A4, E, 0x702},
        {0x201, 0x202, 0x203, 0x204, 0x210, 0x2A5, 0x3F3, E},
        {0x201, 0x202, 0x203, 0x204, 0x211, E, 0x3F4, E},
        {0x501, 0x502, 0x503, 0x504, 0x610, E, E, E},
        {0x401, 0x402, 0x403, 0x404, 0x610, E, E, 0x7FF}};
    for (int t = 0; t < 8; ++t) {
        auto& refs = p.tracks[size_t(t)].chainRefs;
        refs.assign(10, -1);
        for (int r = 0; r < 10; ++r) refs[size_t(r)] = rows[r][t];
    }
    // Every chain on SONG holds a phrase, except a few left empty (placed, nothing written yet).
    const int emptyOnes[] = {0x005, 0x2A4, 0x3F3, 0x702, 0x610, 0x404};
    for (int t = 0; t < 8; ++t)
        for (int id : p.tracks[size_t(t)].chainRefs) {
            if (id < 0) continue;
            bool skip = false;
            for (int e : emptyOnes) skip = skip || e == id;
            if (!skip) p.chains[size_t(id)].phraseRefs[0] = id & 0xFF;
        }
    auto& ch = p.chains[0x1A3];
    const int ph[7] = {0x1A0, 0x1A1, 0x1A0, 0x1B7, 0x0C0, 0x1C1, 0x4F2};
    const int tsp[7] = {0, 0, 5, 0, 0, 7, 0xF4};
    for (int i = 0; i < 7; ++i) { ch.phraseRefs[size_t(i)] = ph[i]; ch.transposeValues[size_t(i)] = tsp[i]; }
    return p;
}

static std::vector<uint32_t> shot(songcore::Project& p, const pt::ui::Theme& theme, bool wide, pt::ui::ScreenType screen) {
    pt::ui::set_design_width(wide);
    pt::ui::AppState s;
    s.project = &p;
    s.theme = theme;
    s.currentScreen = screen;
    s.currentChain = 0x1A3;
    s.isPlaying = true;
    if (const char* ph = std::getenv("BANKSHOT_PHASE")) s.blinkPhaseMs = std::atoi(ph);
    for (int k = 0; k < 8; ++k) s.playheads[k].songRow = std::getenv("BANKSHOT_NOPLAY") ? -1 : (k == 1 || k == 5) ? 4 : (k == 6 ? 6 : -1);
    if (screen == pt::ui::ScreenType::SONG) { s.cursorRow = 3; s.cursorColumn = 3; }
    else { s.cursorRow = 1; s.cursorColumn = 1; }
    pt::ui::TrackerLayout layout;
    pt::ui::Canvas c;
    layout.draw(c, s);
    return std::vector<uint32_t>(c.pixels(), c.pixels() + size_t(pt::ui::DESIGN_W) * pt::ui::DESIGN_H);
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const std::string out = argv[1];
    const bool cvd = argc > 2;
    auto p = make_song();
    std::vector<pt::ui::Theme> themes;
    themes.push_back(pt::ui::theme_default());
    if (!std::getenv("BANKSHOT_ONE"))
    for (const auto& t : pt::ui::theme_builtins())
        if (t.name == "AMBER" || t.name == "DAYLIGHT" || t.name == "SUNNY LCD" || t.name == "MONO") themes.push_back(t);
    const int W = 640 + 640 + 854 + 16, H = 480;
    const int n = int(themes.size());
    std::vector<uint32_t> sheet(size_t(W) * H * n, 0xFF303030u);
    for (int k = 0; k < n; ++k) {
        std::printf("theme %s\n", themes[size_t(k)].name.c_str());
        const struct { bool wide; pt::ui::ScreenType s; int x; } cols[3] = {
            {false, pt::ui::ScreenType::SONG, 0}, {false, pt::ui::ScreenType::CHAIN, 648}, {true, pt::ui::ScreenType::SONG, 1296}};
        for (const auto& col : cols) {
            const auto img = shot(p, themes[size_t(k)], col.wide, col.s);
            const int w = col.wide ? 854 : 640;
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < w; ++x) sheet[size_t(k * H + y) * W + col.x + x] = img[size_t(y) * w + x];
        }
    }
    png(out + ".png", sheet, W, H * n);
    if (cvd) {
        const std::vector<uint32_t> first(sheet.begin(), sheet.begin() + size_t(W) * H);
        const char* names[3] = {"-protan", "-deutan", "-tritan"};
        for (int k = 0; k < 3; ++k) png(out + names[k] + ".png", simulate(first, k), W, H);
    }
    return 0;
}
