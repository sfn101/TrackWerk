// PROTOTYPE tool (never merged): the sample editor as the app draws it. PT_SLICE_ROW picks the variant.
//   sampleshot <out.png>   default theme, cursor on row 12 (variant 1) or row 11 (variant 2)
#include "ui/modules/sample_editor.h"
#include "ui/canvas.h"
#include "ui/theme.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
static uint32_t crc_table[256];
static uint32_t crc(const unsigned char* p, size_t n, uint32_t c = 0xffffffffu) { for (size_t i = 0; i < n; ++i) c = crc_table[(c ^ p[i]) & 255] ^ (c >> 8); return c; }
static void chunk(FILE* f, const char* type, const std::vector<unsigned char>& data) {
    const uint32_t n = uint32_t(data.size());
    const unsigned char len[4] = {(unsigned char)(n >> 24), (unsigned char)(n >> 16), (unsigned char)(n >> 8), (unsigned char)n};
    fwrite(len, 1, 4, f);
    std::vector<unsigned char> body(type, type + 4); body.insert(body.end(), data.begin(), data.end());
    fwrite(body.data(), 1, body.size(), f);
    const uint32_t c = crc(body.data(), body.size()) ^ 0xffffffffu;
    const unsigned char cc[4] = {(unsigned char)(c >> 24), (unsigned char)(c >> 16), (unsigned char)(c >> 8), (unsigned char)c};
    fwrite(cc, 1, 4, f);
}
static void png(const std::string& path, const uint32_t* px, int w, int h) {
    for (uint32_t i = 0; i < 256; ++i) { uint32_t c = i; for (int k = 0; k < 8; ++k) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; crc_table[i] = c; }
    std::vector<unsigned char> raw;
    for (int y = 0; y < h; ++y) { raw.push_back(0); for (int x = 0; x < w; ++x) { const uint32_t p = px[size_t(y) * w + x]; raw.push_back((unsigned char)(p >> 16)); raw.push_back((unsigned char)(p >> 8)); raw.push_back((unsigned char)p); } }
    std::vector<unsigned char> z = {0x78, 0x01}; uint32_t a = 1, b = 0;
    for (unsigned char v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
    for (size_t i = 0; i < raw.size(); i += 65535) { const size_t n = std::min<size_t>(65535, raw.size() - i); z.push_back(i + n == raw.size()); z.push_back((unsigned char)n); z.push_back((unsigned char)(n >> 8)); z.push_back((unsigned char)~n); z.push_back((unsigned char)(~n >> 8)); z.insert(z.end(), raw.begin() + i, raw.begin() + i + n); }
    const uint32_t ad = (b << 16) | a; z.push_back((unsigned char)(ad >> 24)); z.push_back((unsigned char)(ad >> 16)); z.push_back((unsigned char)(ad >> 8)); z.push_back((unsigned char)ad);
    FILE* f = fopen(path.c_str(), "wb"); const unsigned char sig[8] = {137, 80, 78, 71, 13, 10, 26, 10}; fwrite(sig, 1, 8, f);
    std::vector<unsigned char> ihdr = {(unsigned char)(w >> 24), (unsigned char)(w >> 16), (unsigned char)(w >> 8), (unsigned char)w, (unsigned char)(h >> 24), (unsigned char)(h >> 16), (unsigned char)(h >> 8), (unsigned char)h, 8, 2, 0, 0, 0};
    chunk(f, "IHDR", ihdr); chunk(f, "IDAT", z); chunk(f, "IEND", {}); fclose(f);
}
int main(int argc, char** argv) {
    if (argc < 2) return 2;
    if (std::getenv("SHOT_WIDE")) pt::ui::set_design_width(true);
    pt::ui::SampleEditorState s;
    s.sampleName = "AMEN BREAK.WAV";
    s.sampleRate = 44100; s.totalFrames = 44100 * 2;
    const int W = pt::ui::SampleEditorModule::waveform_w();
    auto amp = [&](double f) {   // eight drum hits
        const double ph = std::fmod(f * 8.0 / s.totalFrames, 1.0);
        return std::exp(-ph * 7) * (0.55 + 0.45 * std::abs(std::sin(f * 0.0021)));
    };
    auto fill = [&](std::vector<float>& out, double a, double b) {
        out.clear();
        for (int i = 0; i < W; ++i) { const double e = amp(a + (b - a) * i / W); out.push_back(float(-e)); out.push_back(float(e)); }
    };
    fill(s.overviewData, 0, s.totalFrames);
    s.selectionStart = 0; s.selectionEnd = s.totalFrames;
    s.sliceMethod = 3;
    for (int k = 1; k < 8; ++k) { pt::ui::SliceMarker m; m.frame = s.totalFrames * k / 8; s.manualMarkers.push_back(m); }
    s.manualKeyMethod = 3; s.manualKeyParam = s.manual_key_param();
    s.sliceIndex = 2;
    const int mode = std::getenv("PT_SLICE_ROW") ? std::atoi(std::getenv("PT_SLICE_ROW")) : 0;
    s.cursorRow = mode == 2 ? 11 : 12;
    s.cursorCol = mode == 2 ? 3 : (mode == 1 ? 6 : 4);
    if (const char* pg = std::getenv("PT_SE_PAGE")) {
        const int page = std::atoi(pg);
        if (page == 1) { s.selectionStart = s.totalFrames / 4; s.selectionEnd = s.totalFrames / 2; }
        else { s.selectionStart = s.totalFrames / 4; s.selectionEnd = s.totalFrames * 3 / 8; }
    }
    if (std::getenv("SHOT_ZOOM")) { s.set_zoom(std::atoi(std::getenv("SHOT_ZOOM"))); s.viewCenter = (s.selectionStart + s.selectionEnd) / 2; }
    fill(s.waveformData, double(s.view_start()), double(s.view_end()));
    pt::ui::Canvas c;
    pt::ui::SampleEditorModule().draw(c, 0, 0, s, pt::ui::theme_default());
    png(argv[1], c.pixels(), pt::ui::DESIGN_W, pt::ui::DESIGN_H);
    return 0;
}
