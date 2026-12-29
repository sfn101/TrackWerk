// The synth showroom tools (specs/showroom.md). Offline, single-threaded and deterministic: the same score gives the
// same bytes. The synths run exactly as in the app (studio::Synth, the instrument rack); nothing here touches the
// real-time paths.
#include "showroom.h"
#include "studio/synth_groups.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <filesystem>
#include <map>
#include <memory>
#include <stdexcept>
#include <sstream>

#include "vendor/nlohmann/json.hpp"
#include "effects/instrument-rack.h"
#include "songcore/wav_writer.h"
#include "stmlib/utils/random.h"
#include "studio/folder_synth.h"
#include "studio/rom_set.h"
#include "studio/synth.h"
#include "studio/synth_controls.h"
#include "studio/synth_help.h"
#include "ui/std_filesystem.h"

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

using json = nlohmann::json;

namespace showroom {
namespace {

constexpr int kRate = 48000;
constexpr double kPi = 3.14159265358979323846;

std::string upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
double db(double x) { return 20 * std::log10(std::max(x, 1e-12)); }

// ── measuring ────────────────────────────────────────────────────────────────────────────────
// Interleaved stereo throughout.
using Stereo = std::vector<float>;

// ITU-R BS.1770-4 at 48 kHz: K-weighting, 400 ms blocks every 100 ms; per block the mean square of both channels.
std::vector<double> k_blocks(const Stereo& x, int blockMs) {
    const double s[2][5] = {{1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241, 0.73248077421585},
                            {1.0, -2.0, 1.0, -1.99004745483398, 0.99007225036621}};
    const size_t n = x.size() / 2;
    std::vector<double> p(n, 0.0);
    for (int ch = 0; ch < 2; ++ch) {
        double z[2][2] = {};
        for (size_t i = 0; i < n; ++i) {
            double v = x[2 * i + static_cast<size_t>(ch)];
            for (int st = 0; st < 2; ++st) {
                const double y = s[st][0] * v + z[st][0];
                z[st][0] = s[st][1] * v - s[st][3] * y + z[st][1];
                z[st][1] = s[st][2] * v - s[st][4] * y;
                v = y;
            }
            p[i] += v * v;
        }
    }
    const size_t len = static_cast<size_t>(kRate) * static_cast<size_t>(blockMs) / 1000, hop = kRate / 10;
    std::vector<double> blocks;
    double sum = 0;
    for (size_t i = 0; i < std::min(len, n); ++i) sum += p[i];
    for (size_t b = 0; b + len <= n; b += hop) {
        blocks.push_back(sum / static_cast<double>(len));
        for (size_t i = b; i < b + hop && i + len < n; ++i) sum += p[i + len] - p[i];
    }
    return blocks;
}
double to_lufs(double ms) { return -0.691 + 10 * std::log10(std::max(ms, 1e-30)); }
double gated(const std::vector<double>& blocks, double rel) {
    auto mean = [&](double gate) {
        double sum = 0; int k = 0;
        for (double b : blocks) if (to_lufs(b) > gate) { sum += b; ++k; }
        return k ? sum / k : 0.0;
    };
    return to_lufs(mean(std::max(-70.0, to_lufs(mean(-70.0)) + rel)));
}
double integrated_lufs(const Stereo& x) { return gated(k_blocks(x, 400), -10); }

// 4x oversampled peak (BS.1770 annex 2 style): a 12-tap windowed sinc at 1/4, 1/2 and 3/4 between samples.
struct TruePeak {
    float h[3][12];
    TruePeak() {
        for (int f = 0; f < 3; ++f)
            for (int k = 0; k < 12; ++k) {
                const double u = (f + 1) / 4.0 - (k - 5);   // distance from tap k (sample t-5+k) to t + (f+1)/4
                const double sinc = std::sin(kPi * u) / (kPi * u);
                const double w = 0.42 + 0.5 * std::cos(kPi * u / 6.5) + 0.08 * std::cos(2 * kPi * u / 6.5);
                h[f][k] = static_cast<float>(sinc * w);
            }
    }
    // The highest |value| between sample t and t+1 of channel ch (both ends included).
    float around(const Stereo& x, size_t t, int ch) const {
        const size_t n = x.size() / 2;
        auto at = [&](long long i) { return i < 0 || i >= static_cast<long long>(n) ? 0.f : x[2 * static_cast<size_t>(i) + static_cast<size_t>(ch)]; };
        float m = std::max(std::fabs(at(static_cast<long long>(t))), std::fabs(at(static_cast<long long>(t) + 1)));
        for (int f = 0; f < 3; ++f) {
            float v = 0;
            for (int k = 0; k < 12; ++k) v += h[f][k] * at(static_cast<long long>(t) - 5 + k);
            m = std::max(m, std::fabs(v));
        }
        return m;
    }
};
double true_peak(const Stereo& x) {
    static const TruePeak tp;
    float m = 0;
    for (size_t t = 0; t < x.size() / 2; ++t) m = std::max({m, tp.around(x, t, 0), tp.around(x, t, 1)});
    return m;
}

void fft(std::vector<double>& re, std::vector<double>& im) {
    const size_t n = re.size();
    for (size_t a = 1, b = 0; a < n; ++a) {
        size_t bit = n >> 1;
        for (; b & bit; bit >>= 1) b ^= bit;
        b ^= bit;
        if (a < b) { std::swap(re[a], re[b]); std::swap(im[a], im[b]); }
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2 * kPi / static_cast<double>(len);
        for (size_t a = 0; a < n; a += len)
            for (size_t k = 0; k < len / 2; ++k) {
                const double wr = std::cos(ang * static_cast<double>(k)), wi = std::sin(ang * static_cast<double>(k));
                const size_t p = a + k, q = p + len / 2;
                const double xr = re[q] * wr - im[q] * wi, xi = re[q] * wi + im[q] * wr;
                re[q] = re[p] - xr; im[q] = im[p] - xi;
                re[p] += xr; im[p] += xi;
            }
    }
}

// Spectral balance of the mid signal: Hann frames of 8192, half overlap, energy per band.
std::string spectrum(const Stereo& x) {
    constexpr size_t kN = 8192;
    std::vector<double> power(kN / 2, 0.0), re(kN), im(kN);
    const size_t n = x.size() / 2;
    for (size_t s = 0; s + kN <= n; s += kN / 2) {
        for (size_t i = 0; i < kN; ++i) {
            re[i] = 0.5 * (x[2 * (s + i)] + x[2 * (s + i) + 1]) * (0.5 - 0.5 * std::cos(2 * kPi * static_cast<double>(i) / kN));
            im[i] = 0;
        }
        fft(re, im);
        for (size_t k = 1; k < kN / 2; ++k) power[k] += re[k] * re[k] + im[k] * im[k];
    }
    static const struct { const char* name; double lo, hi; } kBands[] = {
        {"sub", 20, 60}, {"low", 60, 250}, {"mid", 250, 2000}, {"high", 2000, 8000}, {"air", 8000, 20000}};
    double band[5] = {}, total = 0;
    for (size_t k = 1; k < kN / 2; ++k) {
        const double hz = static_cast<double>(k) * kRate / kN;
        for (int b = 0; b < 5; ++b) if (hz >= kBands[b].lo && hz < kBands[b].hi) { band[b] += power[k]; total += power[k]; }
    }
    std::string out = "spectrum (share of energy, 20 Hz-20 kHz):";
    char line[96];
    auto put = [&](const char* fmt, auto... a) { std::snprintf(line, sizeof line, fmt, a...); out += line; };
    for (int b = 0; b < 5; ++b)
        put(" %s %.1f%% (%.1f dB)%s", kBands[b].name, total > 0 ? 100 * band[b] / total : 0.0,
            total > 0 ? 10 * std::log10(std::max(band[b] / total, 1e-12)) : -120.0, b < 4 ? "," : "\n");
    return out;
}

std::string report(const Stereo& x, int bits) {
    const size_t n = x.size() / 2;
    std::string out;
    char line[256];
    auto put = [&](const char* fmt, auto... a) { std::snprintf(line, sizeof line, fmt, a...); out += line; };
    put("length: %.2f s (%d Hz, %d-bit, stereo)\n", static_cast<double>(n) / kRate, kRate, bits);
    if (!n) return out;
    const std::vector<double> st = k_blocks(x, 3000);
    double stMax = -200;
    for (double b : st) stMax = std::max(stMax, to_lufs(b));
    const double integ = integrated_lufs(x);
    std::vector<double> loud;   // loudness range (EBU Tech 3342): short-term blocks gated at -70 and 20 LU under
    for (double b : st) if (to_lufs(b) > -70) loud.push_back(b);
    double lra = 0;
    if (!loud.empty()) {
        double sum = 0;
        for (double b : loud) sum += b;
        const double gate = to_lufs(sum / static_cast<double>(loud.size())) - 20;
        std::vector<double> v;
        for (double b : loud) if (to_lufs(b) > gate) v.push_back(to_lufs(b));
        std::sort(v.begin(), v.end());
        if (v.size() > 1) lra = v[static_cast<size_t>(0.95 * static_cast<double>(v.size() - 1))] - v[static_cast<size_t>(0.10 * static_cast<double>(v.size() - 1))];
    }
    double peak = 0, sum2 = 0, ll = 0, rr = 0, lr = 0, mid = 0, side = 0;
    long long clips = 0;
    size_t first = n, last = 0;
    const double floor = std::pow(10.0, -60.0 / 20);
    for (size_t i = 0; i < n; ++i) {
        const double l = x[2 * i], r = x[2 * i + 1];
        const double a = std::max(std::fabs(l), std::fabs(r));
        peak = std::max(peak, a);
        sum2 += l * l + r * r;
        ll += l * l; rr += r * r; lr += l * r;
        mid += 0.25 * (l + r) * (l + r); side += 0.25 * (l - r) * (l - r);
        clips += (std::fabs(l) >= 0.99997) + (std::fabs(r) >= 0.99997);
        if (a > floor) { first = std::min(first, i); last = i; }
    }
    const double rms = std::sqrt(sum2 / (2.0 * static_cast<double>(n)));
    put("integrated: %.1f LUFS\n", integ);
    put("short-term max: %.1f LUFS\n", stMax);
    put("loudness range: %.1f LU\n", lra);
    put("true peak: %.2f dBTP\n", db(true_peak(x)));
    put("sample peak: %.2f dBFS\n", db(peak));
    put("crest: %.1f dB (peak over RMS)\n", db(peak) - db(rms));
    put("clipped samples: %lld\n", clips);
    put("stereo correlation: %.2f (1 mono, 0 wide, <0 out of phase)\n", ll > 0 && rr > 0 ? lr / std::sqrt(ll * rr) : 1.0);
    put("stereo width: %.1f dB (side under mid)\n", db(std::sqrt(side)) - db(std::sqrt(mid)));
    if (first < n) put("silence: %.3f s at start, %.3f s at end (under -60 dBFS)\n", static_cast<double>(first) / kRate, static_cast<double>(n - 1 - last) / kRate);
    else put("silence: all of it (nothing over -60 dBFS)\n");
    out += spectrum(x);
    return out;
}

// ── WAV in ───────────────────────────────────────────────────────────────────────────────────
// PCM 16/24/32 or float 32, mono or stereo; anything else (or a damaged file) is refused.
bool read_wav(const std::string& path, Stereo& x, int& bits, std::string& err) {
    std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
    if (!f) { err = "can't open " + path; return false; }
    std::vector<unsigned char> b((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    auto u32 = [&](size_t o) { return static_cast<uint32_t>(b[o] | b[o + 1] << 8 | b[o + 2] << 16 | static_cast<uint32_t>(b[o + 3]) << 24); };
    auto u16 = [&](size_t o) { return static_cast<int>(b[o] | b[o + 1] << 8); };
    if (b.size() < 12 || std::memcmp(b.data(), "RIFF", 4) || std::memcmp(b.data() + 8, "WAVE", 4)) { err = "not a WAV file"; return false; }
    int fmt = 0, ch = 0, rate = 0;
    bits = 0;
    for (size_t o = 12; o + 8 <= b.size();) {
        const size_t len = u32(o + 4), body = o + 8;
        if (len > b.size() - body) { err = "damaged WAV chunk"; return false; }
        if (!std::memcmp(b.data() + o, "fmt ", 4) && len >= 16) {
            fmt = u16(body); ch = u16(body + 2); rate = static_cast<int>(u32(body + 4)); bits = u16(body + 14);
            if (fmt == 0xFFFE && len >= 26) fmt = u16(body + 24);
        } else if (!std::memcmp(b.data() + o, "data", 4)) {
            if (!(fmt == 1 && (bits == 16 || bits == 24 || bits == 32)) && !(fmt == 3 && bits == 32)) { err = "unsupported WAV format"; return false; }
            if (ch < 1 || ch > 2) { err = "only mono or stereo"; return false; }
            if (rate != kRate) { err = "measured at 48000 Hz only (this file is " + std::to_string(rate) + ")"; return false; }
            const size_t step = static_cast<size_t>(bits / 8), frames = len / (step * static_cast<size_t>(ch));
            x.assign(2 * frames, 0.f);
            for (size_t i = 0; i < frames; ++i)
                for (int c = 0; c < 2; ++c) {
                    const size_t p = body + (i * static_cast<size_t>(ch) + static_cast<size_t>(std::min(c, ch - 1))) * step;
                    float v;
                    if (fmt == 3) { uint32_t w = u32(p); std::memcpy(&v, &w, 4); }
                    else if (bits == 16) v = static_cast<float>(static_cast<int16_t>(u16(p))) / 32768.f;
                    else if (bits == 24) v = static_cast<float>(static_cast<int32_t>(static_cast<uint32_t>(b[p] << 8 | b[p + 1] << 16 | static_cast<uint32_t>(b[p + 2]) << 24)) >> 8) / 8388608.f;
                    else v = static_cast<float>(static_cast<double>(static_cast<int32_t>(u32(p))) / 2147483648.0);
                    x[2 * i + static_cast<size_t>(c)] = v;
                }
            return true;
        }
        o = body + len + (len & 1);
    }
    err = "no audio in the WAV";
    return false;
}

// ── the score ────────────────────────────────────────────────────────────────────────────────
struct Fail : std::runtime_error { using std::runtime_error::runtime_error; };

// "C4" = 60 (middle C), "F#2", "Bb5"; or a MIDI number.
int pitch_of(const json& j) {
    if (j.is_number()) return std::clamp(j.get<int>(), 0, 127);
    const std::string s = j.get<std::string>();
    static const int kStep[7] = {9, 11, 0, 2, 4, 5, 7};   // A..G
    if (s.empty() || std::toupper(static_cast<unsigned char>(s[0])) < 'A' || std::toupper(static_cast<unsigned char>(s[0])) > 'G') throw Fail("bad pitch \"" + s + "\"");
    int p = kStep[std::toupper(static_cast<unsigned char>(s[0])) - 'A'];
    size_t i = 1;
    for (; i < s.size() && (s[i] == '#' || s[i] == 'b'); ++i) p += s[i] == '#' ? 1 : -1;
    char* end = nullptr;
    const long oct = std::strtol(s.c_str() + i, &end, 10);
    if (i >= s.size() || *end) throw Fail("bad pitch \"" + s + "\"");
    return std::clamp(static_cast<int>(p + 12 * (oct + 1)), 0, 127);
}

fxrack::SlotSettings slot_of(const json& j) {
    const std::string name = upper(j.value("effect", std::string()));
    int e = 0;
    for (int k = 1; k < fxrack::kInstrumentEffects; ++k)
        if (name == fxrack::effect_name(k) || (k == fxrack::RING && (name == "RING" || name == "SHIFT"))) e = k;
    if (!e) throw Fail("unknown effect \"" + name + "\"");
    fxrack::SlotSettings s = fxrack::default_slot(e);
    if (j.contains("mode")) {
        const std::string m = upper(j["mode"].get<std::string>());
        bool found = false;
        for (int k = 0; k < fxrack::mode_count(e); ++k) if (m == fxrack::mode_name(e, k)) { s.mode = k; found = true; }
        if (!found) throw Fail(std::string("effect ") + fxrack::effect_name(e) + " has no mode \"" + m + "\"");
    }
    s.mix = j.value("mix", s.mix);
    s.on = j.value("on", true);
    if (j.contains("knobs")) {
        const json& k = j["knobs"];
        if (k.is_array()) {
            for (size_t i = 0; i < k.size() && i < fxrack::kKnobs; ++i) s.knob[i] = k[i].get<int>();
        } else {
            for (auto it = k.begin(); it != k.end(); ++it) {
                int idx = -1;
                for (int i = 0; i < fxrack::kKnobs; ++i) {
                    const char* kn = fxrack::knob_name(e, s.mode, i);
                    if (kn && upper(it.key()) == kn) idx = i;
                }
                if (idx < 0) throw Fail(std::string("effect ") + fxrack::effect_name(e) + " has no knob \"" + it.key() + "\"");
                s.knob[static_cast<size_t>(idx)] = it.value().get<int>();
            }
        }
    }
    return fxrack::clamped(s);
}
fxrack::Settings rack_of(const json& list) {
    fxrack::Settings s{};
    if (list.is_null()) return s;
    if (!list.is_array() || list.size() > fxrack::kSlots) throw Fail("an fx list holds at most 4 effects");
    for (size_t i = 0; i < list.size(); ++i) s[i] = slot_of(list[i]);
    return s;
}
void run_rack(fxrack::Rack& r, Stereo& x, double bpm) {
    r.set_tempo(static_cast<float>(bpm));
    if (!r.active()) return;
    for (size_t i = 0; i < x.size() / 2; i += 256)
        r.process(x.data() + 2 * i, static_cast<int>(std::min<size_t>(256, x.size() / 2 - i)), static_cast<float>(kRate));
}

struct Note { double t, d; int p, v; bool slide = false; int accent = -1; };   // accent -1: not given
struct Auto { int target; std::vector<std::pair<double, double>> pts; };   // target 0..2 macro A..C, 100+slot a knob
struct Part {
    std::string name;
    int variation = 0;
    std::array<int, 3> macros{};
    bool custom = false;
    studio::SynthParams params = studio::default_synth_params();
    std::vector<Note> notes;
    std::vector<Auto> autos;
    double gain = 1, pan = 0, release = 0.3, sendRev = 0, sendDel = 0, tuneCents = 0;
    bool legato = false;    // mono: a note that starts while the last one is held retunes it
    double glide = 0.06;    // seconds a legato or slide note takes to reach its pitch, as the app's LEG (linear in semitones)
    int accentTarget = -1;  // the synth's Accent macro or knob, when notes give "accent"
    fxrack::Settings fx{};
};

// A knob or macro by name ("A", "B", "C", the macro's name, a control's name or "slot:N"): 0..2 macros, 100+slot.
int target_of(int model, const std::string& key) {
    const std::string k = upper(key);
    for (int i = 0; i < studio::macro_count(model); ++i)
        if (k == std::string(1, static_cast<char>('A' + i)) || k == upper(studio::macro_name(model, i))) return i;
    if (k.rfind("SLOT:", 0) == 0) return 100 + std::clamp(std::atoi(k.c_str() + 5), 0, studio::kSynthParams - 1);
    for (int i = 0; i < studio::synth_control_count(model); ++i) {
        const studio::SynthControl c = studio::synth_control(model, i);
        if (k == upper(c.name) && c.slot >= 0) return 100 + c.slot;
    }
    throw Fail(std::string(studio::model_name(model)) + " has no macro or knob \"" + key + "\"");
}
// A value: 0..255, or a choice's name for a list knob ("ROM1A").
int value_of(int model, int target, const json& v) {
    if (v.is_number()) return std::clamp(v.get<int>(), 0, 255);
    const std::string want = upper(v.get<std::string>());
    if (target >= 100)
        for (int i = 0; i < studio::synth_control_count(model); ++i) {
            if (studio::synth_control(model, i).slot != target - 100) continue;
            int values[studio::kMaxChoices];
            const int n = studio::synth_control_choices(model, i, values);
            for (int c = 0; c < n; ++c) if (upper(studio::synth_control_value(model, i, values[c])) == want) return values[c];
        }
    throw Fail("no choice \"" + v.get<std::string>() + "\" for that knob");
}

int model_of(const json& j) {
    if (j.is_number()) return j.get<int>();
    const std::string want = upper(j.get<std::string>());
    for (int m = 0; m < studio::kMaxModels; ++m)
        if (std::strcmp(studio::model_name(m), "UNKNOWN") && upper(studio::model_name(m)) == want) return m;
    throw Fail("no synth model \"" + j.get<std::string>() + "\"");
}

int variation_of(int model, const json& j) {
    const studio::FolderSynthInfo* fs = studio::folder_synth(model);
    const int count = fs ? fs->presetCount : 16;
    if (j.is_number()) {
        const int v = j.get<int>();
        if (v < 0 || v >= count || studio::preset_code(model, v) < 0) throw Fail("no preset " + std::to_string(v));
        return v;
    }
    const std::string want = upper(j.get<std::string>());
    for (int v = 0; v < count; ++v) {
        const int code = studio::preset_code(model, v);
        if (code < 0 || studio::preset_model(code) != model) continue;
        std::string n = upper(studio::preset_name(code));
        const size_t slash = n.rfind(" / ");
        if (n == want || (slash != std::string::npos && n.substr(slash + 3) == want)) return v;
    }
    throw Fail("no preset \"" + j.get<std::string>() + "\"");
}

// ── rendering ────────────────────────────────────────────────────────────────────────────────
int code_of(int model, const Part& p, const std::array<int, 3>& macros) {
    return p.custom ? studio::custom_code(model, macros[0], macros[1], macros[2]) : studio::preset_code(model, p.variation);
}

// One part's voices, interleaved stereo (a mono synth on both sides): each note its own studio::Synth (chords on any model). A voice that owns its release
// gets the note-off and rings out; any other fades out over the part's `release` (-60 dB at that time).
std::vector<float> render_part(int model, const Part& p, double spb, size_t frames) {
    std::vector<float> out(2 * frames, 0.f);
    // semi: the note in semitones; slide: semitones off it, moving to 0 by slideStep a sample (LEG's pitch slide).
    struct Voice { std::unique_ptr<studio::Synth> s; float hz, g; int64_t off, age = 0, sinceOff = 0; float fade = 1; bool rel = false, owns = false;
                   double semi = 0, slide = 0, slideStep = 0; int accent = -1; };
    std::vector<Voice> live;
    std::array<int, 3> macros = p.macros;
    studio::SynthParams params = p.params;
    int code = code_of(model, p, macros);
    const float relK = static_cast<float>(std::exp(std::log(1e-3) / std::max(0.005, p.release) / kRate));
    // A voice's own accent: on, the Accent macro at full (OPEN303: the ACCENT pot's amount) or the Accent knob as set; off, 0.
    const auto voice_update = [&](Voice& v) {
        if (p.accentTarget < 0 || v.accent < 0) { v.s->update(code, params); return; }
        std::array<int, 3> m = macros;
        studio::SynthParams pp = params;
        if (p.accentTarget < 3) m[static_cast<size_t>(p.accentTarget)] = v.accent ? 255 : 0;
        else if (!v.accent) pp[static_cast<size_t>(p.accentTarget - 100)] = 0;
        v.s->update(p.accentTarget < 3 ? studio::custom_code(model, m[0], m[1], m[2]) : code, pp);
    };
    std::vector<Note> notes = p.notes;
    std::stable_sort(notes.begin(), notes.end(), [](const Note& a, const Note& b) { return a.t < b.t; });
    // A slide ties the note before it into this one (the 303's gate stays up): that note is held at least until here.
    for (size_t k = 1; k < notes.size(); ++k)
        if (notes[k].slide)
            for (size_t j = k; j-- > 0;)
                if (notes[j].t < notes[k].t) { notes[j].d = std::max(notes[j].d, notes[k].t - notes[j].t); break; }
    size_t ni = 0;
    for (size_t i = 0; i < frames; ++i) {
        if (!p.autos.empty() && i % 32 == 0) {   // automation, every 32 samples (0.7 ms)
            const double beat = static_cast<double>(i) / (spb * kRate);
            std::array<int, 3> m2 = macros;
            studio::SynthParams p2 = params;
            for (const Auto& a : p.autos) {
                double v = a.pts.front().second;
                for (size_t k = 0; k < a.pts.size(); ++k) {
                    if (beat >= a.pts[k].first) v = a.pts[k].second;
                    if (k + 1 < a.pts.size() && beat >= a.pts[k].first && beat < a.pts[k + 1].first)
                        v = a.pts[k].second + (a.pts[k + 1].second - a.pts[k].second) * (beat - a.pts[k].first) / (a.pts[k + 1].first - a.pts[k].first);
                }
                const int iv = static_cast<int>(std::lround(std::clamp(v, 0.0, 255.0)));
                if (a.target < 3) m2[static_cast<size_t>(a.target)] = iv; else p2[static_cast<size_t>(a.target - 100)] = iv;
            }
            if (m2 != macros || p2 != params) {
                macros = m2; params = p2;
                code = code_of(model, p, macros);
                for (Voice& v : live) voice_update(v);
            }
        }
        while (ni < notes.size() && static_cast<size_t>(std::llround(notes[ni].t * spb * kRate)) <= i) {
            const Note& n = notes[ni++];
            const double semi = n.p + p.tuneCents / 100.0;
            // Legato or slide: the part's newest voice, still held, moves to this pitch; no new voice, no envelope restart.
            Voice* held = live.empty() ? nullptr : &live.back();
            if (held && !held->rel && (n.slide || (p.legato && static_cast<int64_t>(i) < held->off))) {
                held->slide += held->semi - semi;
                held->semi = semi;
                held->slideStep = p.glide > 0 ? std::fabs(held->slide) / (p.glide * kRate) : 0;
                if (held->slideStep == 0) held->slide = 0;
                held->hz = static_cast<float>(440.0 * std::pow(2.0, (held->semi + held->slide - 69) / 12.0));
                held->off = std::llround((n.t + n.d) * spb * kRate);
                if (n.accent >= 0 && n.accent != held->accent) { held->accent = n.accent; voice_update(*held); }
                continue;
            }
            Voice v;
            v.s = std::make_unique<studio::Synth>();
            v.s->start(code);
            v.s->set_velocity(std::clamp(n.v, 1, 127) / 127.f);
            v.accent = n.accent;
            voice_update(v);
            v.semi = semi;
            v.hz = static_cast<float>(440.0 * std::pow(2.0, (semi - 69) / 12.0));
            // A synth that copies a real instrument's velocity response sets its own level from it.
            v.g = static_cast<float>((v.s->owns_velocity() ? 1.0 : std::pow(std::clamp(n.v, 1, 127) / 127.0, 1.5)) * p.gain);
            v.off = std::llround((n.t + n.d) * spb * kRate);
            live.push_back(std::move(v));
        }
        float sum = 0, sumR = 0;
        for (Voice& v : live) {
            if (!v.rel && static_cast<int64_t>(i) >= v.off) {
                v.rel = true;
                v.owns = v.s->owns_release();
                if (v.owns) v.s->release();
            }
            if (v.slide != 0) {
                v.slide = v.slide > 0 ? std::max(0.0, v.slide - v.slideStep) : std::min(0.0, v.slide + v.slideStep);
                v.hz = static_cast<float>(440.0 * std::pow(2.0, (v.semi + v.slide - 69) / 12.0));
            } else if (v.slideStep != 0) {
                v.slideStep = 0;
                v.hz = static_cast<float>(440.0 * std::pow(2.0, (v.semi - 69) / 12.0));
            }
            const float x = v.s->next(v.hz, static_cast<float>(kRate));
            const float ramp = v.age < 48 ? static_cast<float>(v.age + 1) / 48.f : 1.f;   // 1 ms against a start click
            if (v.rel) { ++v.sinceOff; if (!v.owns) v.fade *= relK; }
            const float g = v.g * v.fade * ramp;
            sum += x * g;
            sumR += v.s->right() * g;
            ++v.age;
        }
        out[2 * i] = sum;
        out[2 * i + 1] = sumR;
        live.erase(std::remove_if(live.begin(), live.end(), [](const Voice& v) {
            return (v.rel && !v.owns && v.fade < 1e-4f) || v.s->decayed() || (v.rel && v.sinceOff > 12 * kRate);
        }), live.end());
    }
    return out;
}

// The lookahead limiter: per sample the gain the true peak allows, its minimum over +-L samples, averaged over +-L
// (so every peak is under the ceiling, with a smooth 2.7 ms attack), then a 80 ms release. Offline, so it looks both
// ways. Returns the deepest gain reduction in dB.
double limit(const Stereo& in, Stereo& out, double gain, double ceiling) {
    static const TruePeak tp;
    const size_t n = in.size() / 2;
    constexpr size_t L = 64;
    std::vector<float> need(n, 1.f), m(n), g(n);
    for (size_t t = 0; t < n; ++t) {
        const double pk = gain * std::max(tp.around(in, t, 0), tp.around(in, t, 1));
        if (pk > ceiling) { need[t] = std::min(need[t], static_cast<float>(ceiling / pk)); if (t + 1 < n) need[t + 1] = std::min(need[t + 1], static_cast<float>(ceiling / pk)); }
    }
    std::deque<size_t> q;   // sliding minimum over [t-L, t+L]
    for (size_t t = 0, k = 0; t < n; ++t) {
        for (; k < n && k <= t + L; ++k) {
            while (!q.empty() && need[q.back()] >= need[k]) q.pop_back();
            q.push_back(k);
        }
        while (q.front() + L < t) q.pop_front();
        m[t] = need[q.front()];
    }
    double sum = 0;   // box average over [t-L, t+L], the edges padded with 1
    for (size_t k = 0; k <= L && k < n; ++k) sum += m[k];
    sum += static_cast<double>(L);
    const double rel = 1 - std::exp(-1.0 / (0.08 * kRate));
    double held = 1, deepest = 1;
    for (size_t t = 0; t < n; ++t) {
        const double avg = std::min(1.0, sum / (2 * L + 1));
        held = std::min(avg, held + (1 - held) * rel);
        deepest = std::min(deepest, held);
        g[t] = static_cast<float>(held);
        sum += (t + L + 1 < n ? m[t + L + 1] : 1.0) - (t >= L ? m[t - L] : 1.0);
    }
    out.resize(in.size());
    for (size_t t = 0; t < n; ++t)
        for (int c = 0; c < 2; ++c) out[2 * t + static_cast<size_t>(c)] = static_cast<float>(in[2 * t + static_cast<size_t>(c)] * gain * g[t]);
    return std::max(0.0, -db(deepest));
}

#ifdef _WIN32
// Runs a command line with no window; true on exit code 0.
bool run_hidden(const std::wstring& cmd) {
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    std::wstring line = cmd;
    if (!CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return false;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return code == 0;
}
std::wstring wide(const std::string& s) { return std::filesystem::u8path(s).wstring(); }
// An ffmpeg that can encode MP3: SHOWROOM_FFMPEG, else the first ffmpeg.exe on PATH. The repo's helper ffmpeg is a
// remux-only build (no encoders), so it is no use here.
std::wstring find_ffmpeg() {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"SHOWROOM_FFMPEG", buf, MAX_PATH);
    if (n > 0 && n < MAX_PATH) return buf;
    return SearchPathW(nullptr, L"ffmpeg.exe", nullptr, MAX_PATH, buf, nullptr) ? std::wstring(buf) : std::wstring();
}
#endif

std::string read_text(const std::string& path) {
    std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

}  // namespace

std::string roms_root() { return pt::ui::default_app_root() + "/ROMS"; }

// ── the catalog ──────────────────────────────────────────────────────────────────────────────
int catalog(const char* out, const LabInfo& lab) {
    // specs/synth-build-notes.md: each folder synth's "### <number> <NAME>" section, kept as it is written.
    std::map<int, std::string> notes;
    {
        std::istringstream in(read_text(std::string(PT_SOURCE_ROOT) + "/../specs/synth-build-notes.md"));
        std::string line;
        int cur = -1;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("## ", 0) == 0 || line.rfind("### ", 0) == 0) {
                cur = line.rfind("### ", 0) == 0 && std::isdigit(static_cast<unsigned char>(line[4])) ? std::atoi(line.c_str() + 4) : -1;
                continue;
            }
            if (cur >= 0 && !line.empty()) notes[cur] += line + "\n";
        }
    }
    const std::string roms = roms_root();
    json models = json::array();
    std::vector<std::string> skipped;
    int builtIn = 0, folder = 0;
    for (int m : lab.models) {
        if (m == studio::kFmSysexModel && studio::folder_synth(studio::kDx7Model)) { skipped.push_back("123 FM SYSEX (retired: the DX7 plays its sounds)"); continue; }
        const studio::FolderSynthInfo* fs = studio::folder_synth(m);
        if (fs && fs->rom) { studio::RomReport rep; fs->rom->load(roms + "/" + fs->rom->folder, rep); }
        json e;
        e["number"] = m;
        e["name"] = studio::model_name(m);
        e["synth"] = lab.synth(m).empty() ? std::string(studio::model_name(m)) : lab.synth(m);
        e["family"] = lab.family(m);
        e["group"] = lab.group(m);
        e["purpose"] = studio::synth_group_name(studio::synth_group(m));   // the Lab and app group (synth_groups.h)
        e["extra"] = studio::synth_is_extra(m);
        if (const char* about = studio::synth_label(m)) e["label"] = about;
        e["candidate"] = studio::folder_is_candidate(m);
        if (fs && fs->rom) e["rom"] = fs->rom->folder;
        e["struck"] = studio::synth_needs_strike(m);   // decays on its own; else it holds while the note is held
        {
            studio::Synth s;
            const int code = studio::preset_code(m, 0);
            s.start(code);
            s.update(code, studio::default_synth_params());
            e["ownsRelease"] = s.owns_release();   // plays its own release at the note-off; else the part's release fades it
        }
        e["voices"] = "one note per voice; the renderer stacks voices, so chords play on any model";
        json macros = json::array();
        for (int i = 0; i < studio::macro_count(m); ++i) {
            json mj = {{"key", std::string(1, static_cast<char>('A' + i))}, {"name", studio::macro_name(m, i)}, {"help", studio::synth_macro_help(m, i)}};
            int values[studio::kMaxChoices];
            const int n = studio::synth_macro_choices(m, i, values);
            for (int c = 0; c < n; ++c) mj["choices"].push_back({{"value", values[c]}, {"name", studio::synth_macro_choice_name(m, i, c)}});
            macros.push_back(mj);
        }
        e["macros"] = macros;
        json presets = json::array();
        for (int v = 0; v < (fs ? fs->presetCount : 16); ++v) {
            const int code = studio::preset_code(m, v);
            if (code < 0 || studio::preset_model(code) != m) break;
            std::string n = studio::preset_name(code);
            const size_t slash = n.rfind(" / ");
            if (slash != std::string::npos) n = n.substr(slash + 3);
            const auto mac = studio::preset_macros(code);
            presets.push_back({{"index", v}, {"name", n}, {"macros", {mac[0], mac[1], mac[2]}}});
        }
        e["presets"] = presets;
        json knobs = json::array();
        for (int i = 0; i < studio::synth_control_count(m); ++i) {
            const studio::SynthControl c = studio::synth_control(m, i);
            if (c.slot < 0) continue;
            json k = {{"name", c.name}, {"group", c.group}, {"slot", c.slot}, {"default", c.def}, {"shown", c.shown},
                      {"at0", studio::synth_control_value(m, i, 0)}, {"atDefault", studio::synth_control_value(m, i, c.def)},
                      {"at255", studio::synth_control_value(m, i, 255)}};
            static const char* const kKinds[] = {"continuous", "list", "switch", "text", "notched"};
            k["kind"] = kKinds[static_cast<int>(studio::synth_control_kind(m, i))];
            int values[studio::kMaxChoices];
            const int n = studio::synth_control_choices(m, i, values);
            for (int ch = 0; ch < n; ++ch) k["choices"].push_back({{"value", values[ch]}, {"name", studio::synth_control_value(m, i, values[ch])}});
            const std::string help = studio::synth_control_help(m, c.slot);
            if (!help.empty()) k["help"] = help;
            knobs.push_back(k);
        }
        e["knobs"] = knobs;
        double lufs = 0, peak = 0;
        if (lab.loudness(m, lufs, peak)) e["loudness"] = {{"lufs", std::round(lufs * 10) / 10}, {"peakDbfs", std::round(peak * 10) / 10}};
        e["cpuPercent"] = std::round(static_cast<double>(lab.cpu(m)) * 100) / 100;
        if (notes.count(m)) e["notes"] = notes[m];
        models.push_back(e);
        (m < studio::kFirstFolderModel ? builtIn : folder)++;
    }
    json effects = json::array();
    for (int e = 1; e < fxrack::kInstrumentEffects; ++e) {
        const fxrack::SlotSettings d = fxrack::default_slot(e);
        json ej = {{"effect", fxrack::effect_name(e)}, {"mixDefault", d.mix}};
        for (int md = 0; md < fxrack::mode_count(e); ++md) ej["modes"].push_back(fxrack::mode_name(e, md));
        for (int k = 0; k < fxrack::kKnobs; ++k)
            if (const char* kn = fxrack::knob_name(e, d.mode, k))
                ej["knobs"].push_back({{"name", kn}, {"max", fxrack::knob_max(e, k)}, {"default", d.knob[static_cast<size_t>(k)]},
                                       {"atDefault", fxrack::knob_text(e, d.mode, k, d.knob[static_cast<size_t>(k)])}});
        effects.push_back(ej);
    }
    json doc = {{"about", "Synth Lab catalog for the showroom (specs/showroom.md). Values are 0..255 unless a range says otherwise."},
                {"count", static_cast<int>(models.size())}, {"builtIn", builtIn}, {"folder", folder}, {"skipped", skipped},
                {"models", models}, {"effects", effects}};
    std::ofstream f(std::filesystem::u8path(out), std::ios::binary);
    if (!f) return 1;
    f << doc.dump(1);
    return f ? 0 : 1;
}

// ── measure ──────────────────────────────────────────────────────────────────────────────────
int measure(const char* wav, const char* reportPath) {
    Stereo x;
    int bits = 0;
    std::string err;
    if (!read_wav(wav, x, bits, err)) { std::fprintf(stderr, "measure: %s\n", err.c_str()); return 1; }
    const std::string r = report(x, bits);
    if (reportPath) {
        std::ofstream f(std::filesystem::u8path(reportPath), std::ios::binary);
        f << r;
        return f ? 0 : 1;
    }
    std::fputs(r.c_str(), stdout);
    return 0;
}

// ── render ───────────────────────────────────────────────────────────────────────────────────
int render_song(const char* scorePath, const char* wavPath) {
    studio::folder_offline.store(true);
    try {
        json s;
        try { s = json::parse(read_text(scorePath)); }
        catch (const json::exception& e) { throw Fail(std::string("score is not valid JSON: ") + e.what()); }
        if (!s.contains("model")) throw Fail("the score needs \"model\" (a number or a name from the catalog)");
        const int model = model_of(s["model"]);
        if (std::strcmp(studio::model_name(model), "UNKNOWN") == 0 || std::strcmp(studio::model_name(model), "MISSING SYNTH") == 0)
            throw Fail("model " + std::to_string(model) + " isn't built in this Lab");
        const studio::FolderSynthInfo* fs = studio::folder_synth(model);
        if (fs && fs->rom) {
            studio::RomReport rep;
            fs->rom->load(roms_root() + "/" + fs->rom->folder, rep);
        }
        const double bpm = s.value("tempo", 120.0);
        if (bpm < 20 || bpm > 400) throw Fail("tempo must be 20..400");
        const double spb = 60.0 / bpm;
        const double tpb = s.value("ticksPerBeat", 0.0);   // 0: note times are in beats
        const double unit = tpb > 0 ? 1.0 / tpb : 1.0;
        int beatsPerBar = 4;
        if (s.contains("meter")) beatsPerBar = std::max(1, std::atoi(s["meter"].get<std::string>().c_str()));
        double lengthBeats = s.contains("bars") ? s["bars"].get<double>() * beatsPerBar
                           : s.contains("beats") ? s["beats"].get<double>()
                           : s.value("seconds", 60.0) / spb;
        const double tail = std::clamp(s.value("tail", 3.0), 0.0, 15.0);

        std::vector<Part> parts;
        if (!s.contains("parts") || !s["parts"].is_array() || s["parts"].empty()) throw Fail("the score needs \"parts\"");
        if (s["parts"].size() > 16) throw Fail("at most 16 parts");
        double lastEnd = 0;
        size_t noteCount = 0;
        for (const json& pj : s["parts"]) {
            Part p;
            p.name = pj.value("name", std::string("part ") + std::to_string(parts.size() + 1));
            p.variation = pj.contains("preset") ? variation_of(model, pj["preset"]) : 0;
            const auto pm = studio::preset_macros(studio::preset_code(model, p.variation));
            p.macros = {pm[0], pm[1], pm[2]};
            if (fs && fs->presets[p.variation].controls)   // a named sound's own knobs, kept when macros make a custom code
                for (int i = 0; i < fs->controlCount; ++i) p.params[static_cast<size_t>(i)] = fs->presets[p.variation].controls[i];
            if (pj.contains("macros")) {
                const json& mj = pj["macros"];
                for (size_t i = 0; i < 3 && i < mj.size(); ++i) if (!mj[i].is_null()) p.macros[i] = std::clamp(mj[i].get<int>(), 0, 255);
                p.custom = true;
            }
            if (pj.contains("knobs"))
                for (auto it = pj["knobs"].begin(); it != pj["knobs"].end(); ++it) {
                    const int t = target_of(model, it.key());
                    const int v = value_of(model, t, it.value());
                    if (t < 3) { p.macros[static_cast<size_t>(t)] = v; p.custom = true; }
                    else p.params[static_cast<size_t>(t - 100)] = v;
                }
            if (pj.contains("auto"))
                for (const json& aj : pj["auto"]) {
                    Auto a;
                    a.target = target_of(model, aj.at("knob").get<std::string>());
                    for (const json& pt : aj.at("points")) a.pts.push_back({pt.at(0).get<double>() * unit, static_cast<double>(value_of(model, a.target, pt.at(1)))});
                    if (a.pts.empty()) throw Fail("automation of \"" + aj["knob"].get<std::string>() + "\" has no points");
                    std::stable_sort(a.pts.begin(), a.pts.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
                    if (a.target < 3) p.custom = true;
                    p.autos.push_back(a);
                }
            p.gain = std::pow(10.0, pj.value("level", 0.0) / 20);
            p.pan = std::clamp(pj.value("pan", 0.0), -1.0, 1.0);
            p.release = std::clamp(pj.value("release", 0.3), 0.005, 10.0);
            p.sendRev = std::clamp(pj.value("reverb", 0.0), 0.0, 1.0);
            p.sendDel = std::clamp(pj.value("delay", 0.0), 0.0, 1.0);
            p.tuneCents = std::clamp(pj.value("tune", 0.0), -1200.0, 1200.0);
            p.fx = rack_of(pj.value("fx", json()));
            p.legato = pj.value("legato", false);
            p.glide = std::clamp(pj.value("glide", 0.06), 0.0, 10.0);
            for (const json& nj : pj.value("notes", json::array())) {
                json pitch, t, d, v = 100;
                if (nj.is_array()) {
                    if (nj.size() < 3) throw Fail("a note is [pitch, start, length, velocity]");
                    pitch = nj[0]; t = nj[1]; d = nj[2];
                    if (nj.size() > 3) v = nj[3];
                } else { pitch = nj.at("p"); t = nj.at("t"); d = nj.at("d"); v = nj.value("v", json(100)); }
                const bool slide = nj.is_object() && nj.value("slide", false);
                const int accent = nj.is_object() && nj.contains("accent") ? (nj["accent"].get<bool>() ? 1 : 0) : -1;
                if (accent >= 0 && p.accentTarget < 0) p.accentTarget = target_of(model, "Accent");
                const double start = t.get<double>() * unit, len = d.get<double>() * unit;
                if (start < 0 || len <= 0 || start > 4096) throw Fail("a note in \"" + p.name + "\" has a bad start or length");
                for (const json& one : pitch.is_array() ? pitch : json::array({pitch}))   // a list of pitches is a chord
                    p.notes.push_back({start, len, pitch_of(one), std::clamp(v.get<int>(), 1, 127), slide, accent});
                lastEnd = std::max(lastEnd, start + len);
            }
            if (p.accentTarget >= 0) for (Note& n : p.notes) n.accent = std::max(n.accent, 0);   // a part with accents: the rest are plain
            noteCount += p.notes.size();
            parts.push_back(std::move(p));
        }
        if (!noteCount) throw Fail("the score has no notes");
        lengthBeats = std::max(lengthBeats, lastEnd);
        const size_t frames = static_cast<size_t>((lengthBeats * spb + tail) * kRate);
        if (frames > static_cast<size_t>(600) * kRate) throw Fail("a song is at most 10 minutes");

        stmlib::Random::Seed(0x21);   // the Mutable engines' shared noise, as at program start: same score, same bytes
        Stereo mix(2 * frames, 0.f), revIn(2 * frames, 0.f), delIn(2 * frames, 0.f);
        std::string partLevels;
        for (const Part& p : parts) {
            const std::vector<float> lr = render_part(model, p, spb, frames);
            const double th = (p.pan + 1) * kPi / 4;   // equal power, centre at unity per side
            const float gl = static_cast<float>(std::cos(th) * std::sqrt(2.0)), gr = static_cast<float>(std::sin(th) * std::sqrt(2.0));
            Stereo x(2 * frames);
            for (size_t i = 0; i < frames; ++i) { x[2 * i] = lr[2 * i] * gl; x[2 * i + 1] = lr[2 * i + 1] * gr; }
            fxrack::Rack rack;
            rack.set(p.fx);
            run_rack(rack, x, bpm);
            char pl[160];
            std::snprintf(pl, sizeof pl, "part %s: %.1f LUFS before the master (after its fx, before sends); ", p.name.c_str(), integrated_lufs(x));
            partLevels += pl + spectrum(x);
            for (size_t i = 0; i < x.size(); ++i) {
                mix[i] += x[i];
                revIn[i] += x[i] * static_cast<float>(p.sendRev);
                delIn[i] += x[i] * static_cast<float>(p.sendDel);
            }
        }
        // The shared returns: the reverb rack at MIX 255 is the reverb alone; the delay's output is dry + echoes,
        // so its dry is taken off.
        auto bus = [&](const char* key, int effect, Stereo& in, bool takeDry) {
            const json b = s.value(key, json::object());
            json slot = b;
            slot["effect"] = fxrack::effect_name(effect);
            slot["mix"] = 255;
            slot.erase("return");
            fxrack::Rack r;
            r.set(rack_of(json::array({slot})));
            Stereo wet = in;
            run_rack(r, wet, bpm);
            const float g = static_cast<float>(std::pow(10.0, b.value("return", 0.0) / 20));
            for (size_t i = 0; i < wet.size(); ++i) mix[i] += (takeDry ? wet[i] - in[i] : wet[i]) * g;
        };
        bus("reverb", fxrack::REVERB, revIn, false);
        bus("delay", fxrack::DELAY, delIn, true);

        // Master: its rack (EQ, compressor / OTT...), then gain to the loudness target and the true-peak limiter,
        // a few rounds until both hold.
        const json master = s.value("master", json::object());
        {
            fxrack::Rack r;
            r.set(rack_of(master.value("fx", json())));
            run_rack(r, mix, bpm);
        }
        const double target = master.value("lufs", -14.0), tpTarget = master.value("truePeak", -1.0);
        const double before = integrated_lufs(mix);
        if (before < -69) throw Fail("the mix is silent");
        double gain = std::pow(10.0, (target - before) / 20), ceiling = std::pow(10.0, (tpTarget - 0.1) / 20);
        Stereo out;
        double gr = 0, lufs = before, tpk = 0;
        for (int round = 0; round < 8; ++round) {
            gr = limit(mix, out, gain, ceiling);
            lufs = integrated_lufs(out);
            tpk = db(true_peak(out));
            if (tpk > tpTarget) { ceiling *= std::pow(10.0, (tpTarget - tpk - 0.05) / 20); continue; }
            if (std::fabs(lufs - target) < 0.1) break;
            gain *= std::pow(10.0, (target - lufs) / 20);
        }
        const size_t fade = std::min<size_t>(frames, kRate / 50);   // 20 ms at the very end: never a cut
        for (size_t i = 0; i < fade; ++i)
            for (int c = 0; c < 2; ++c) out[2 * (frames - fade + i) + static_cast<size_t>(c)] *= static_cast<float>(fade - i) / static_cast<float>(fade);

        std::vector<float> l(frames), r(frames);
        for (size_t i = 0; i < frames; ++i) { l[i] = out[2 * i]; r[i] = out[2 * i + 1]; }
        if (!songcore::write_wav(wavPath, l, r, kRate, {}, 2, 24)) throw Fail(std::string("can't write ") + wavPath);

        // Read back what was written (24-bit) and measure that.
        Stereo back;
        int bits = 0;
        std::string err;
        if (!read_wav(wavPath, back, bits, err)) throw Fail("written WAV unreadable: " + err);
        std::string rep = "score: " + std::string(scorePath) + "\nmodel: " + std::to_string(model) + " " + studio::model_name(model) +
                          "\nparts: " + std::to_string(parts.size()) + ", notes: " + std::to_string(noteCount) + "\n";
        char line[200];
        std::snprintf(line, sizeof line, "mix before mastering: %.1f LUFS; master gain %+.1f dB; limiter deepest %.1f dB%s\n", before, db(gain),
                      gr, gr > 6 ? " (working hard: turn parts down or soften peaks)" : "");
        rep += partLevels + line;
        rep += report(back, bits);

        std::string mp3 = wavPath;
        if (mp3.size() > 4 && upper(mp3.substr(mp3.size() - 4)) == ".WAV") mp3.resize(mp3.size() - 4);
        mp3 += ".mp3";
#ifdef _WIN32
        const std::wstring ff = find_ffmpeg();
        const std::string title = s.value("title", std::string(studio::model_name(model)));
        std::string safeTitle;
        for (char c : title) if (c != '"') safeTitle += c;
        if (ff.empty()) rep += "mp3: not made (no ffmpeg.exe on PATH; set SHOWROOM_FFMPEG to one with libmp3lame)\n";
        else if (run_hidden(L"\"" + ff + L"\" -nostdin -y -loglevel error -i \"" + wide(wavPath) + L"\" -c:a libmp3lame -b:a 192k -id3v2_version 3 -metadata title=\"" +
                            wide(safeTitle) + L"\" \"" + wide(mp3) + L"\""))
            rep += "mp3: " + mp3 + " (192 kbps)\n";
        else rep += "mp3: ffmpeg failed (does it have libmp3lame?)\n";
#endif
        std::string txt = wavPath;
        txt += ".txt";
        std::ofstream(std::filesystem::u8path(txt), std::ios::binary) << rep;
        std::fputs(rep.c_str(), stdout);
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "render-song: %s\n", e.what());
        std::ofstream(std::filesystem::u8path(std::string(wavPath) + ".txt"), std::ios::binary) << "error: " << e.what() << "\n";
        return 1;
    }
}

}  // namespace showroom
