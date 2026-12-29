#include "instrument-rack.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "modules/delay-module.h"
#include "modules/eq-module.h"
#include "modules/filter-module.h"
#include "modules/ott-module.h"
#include "primitives/bus-sleep.h"
#include "primitives/daisysp/compressor.h"
#include "primitives/daisysp/decimator.h"
#include "primitives/daisysp/delayline.h"
#include "primitives/daisysp/overdrive.h"
#include "primitives/daisysp/svf.h"
#include "studio/rack_mutable.h"

namespace fxrack {
namespace {

constexpr float kTwoPi = 6.28318530717958647692f;
constexpr int kBlock = 256;   // the most frames one effect call takes

// ── the effects' names, modes and knobs ──────────────────────────────────────────────────────
struct KnobInfo { const char* name; int def; };
struct EffectInfo {
    const char* name;
    std::array<const char*, 9> modes;   // nullptr ends the list
    std::array<KnobInfo, kKnobs> knobs;   // name nullptr = none
    int mix;     // MIX's starting value
    int main;    // the knob RK1-RK4 move: an index, -1 = MIX
};
const EffectInfo kInfo[EFFECT_COUNT] = {
    {"EMPTY", {}, {}, 255, -1},
    {"DISTORTION", {"SOFT", "TUBE", "HARD CLIP", "FOLD", "ASYMMETRIC", "RECTIFY", "BITCRUSH", "DOWNSAMPLE", "TAPE"},
     {{{"DRIVE", 96}, {"TONE", 255}, {"LEVEL", 128}, {nullptr, 0}}}, 255, 0},
    {"FILTER", {"LOW PASS", "HIGH PASS", "BAND PASS", "NOTCH", "LADDER", "COMB", "VOWEL"},
     {{{"CUTOFF", 160}, {"RESO", 64}, {"DRIVE", 0}, {nullptr, 0}}}, 255, 0},
    {"EQ", {}, {{{"LOW", 128}, {"MID", 128}, {"HIGH", 128}, {"TILT", 128}}}, 255, 3},
    {"COMPRESSOR", {"NORMAL", "OTT"}, {{{"AMOUNT", 128}, {"RATIO", 64}, {"ATTACK", 32}, {"RELEASE", 96}}}, 255, 0},
    {"CHORUS", {"CHORUS", "ENSEMBLE", "DIMENSION"}, {{{"RATE", 64}, {"DEPTH", 128}, {nullptr, 0}, {nullptr, 0}}}, 128, 1},
    {"FLANGER", {}, {{{"RATE", 40}, {"DEPTH", 160}, {"FEEDBACK", 128}, {nullptr, 0}}}, 128, 2},
    {"PHASER", {}, {{{"RATE", 48}, {"DEPTH", 192}, {"FEEDBACK", 96}, {nullptr, 0}}}, 128, 1},
    {"RING / SHIFT", {"RING", "SHIFT"}, {{{"FREQ", 128}, {"SPREAD", 0}, {nullptr, 0}, {nullptr, 0}}}, 255, 0},
    {"DELAY", {"MONO", "PING-PONG", "DUB"}, {{{"TIME", 64}, {"FEEDBACK", 96}, {"TONE", 255}, {"SYNC", 0}}}, 160, 1},
    {"REVERB", {"ROOM", "PLATE", "SMALL HALL"}, {{{"DECAY", 128}, {"TONE", 160}, {nullptr, 0}, {nullptr, 0}}}, 64, -1},
    {"COMP", {}, {{{"THRESH", 85}, {"RATIO", 40}, {"ATTACK", 170}, {"RELEASE", 130}, {"MAKEUP", 0}, {"SOURCE", 0}}}, 255, 0},
};
const EffectInfo& info(int e) { return kInfo[std::clamp(e, 0, EFFECT_COUNT - 1)]; }

const char* kSyncNames[] = {"OFF", "1/1", "1/2", "1/4", "1/8", "1/16", "1/32", "1/4T", "1/8T", "1/16T", "1/4.", "1/8.", "1/16."};

float unit(int v) { return static_cast<float>(v) / 255.0f; }
float db_to_gain(float db) { return std::pow(10.0f, db / 20.0f); }
float exp_hz(int v, float lo, float hi) { return lo * std::pow(hi / lo, unit(v)); }
// A triangle LFO, -1..1, from a phase 0..1.
float tri(float p) { return 4.0f * std::fabs(p - std::floor(p + 0.5f)) - 1.0f; }
float wrap1(float p) { return p - std::floor(p); }

// COMP's knobs. A time is how long the gain takes to get 95 % of the way.
float comp_thresh_db(int v) { return -60.0f * unit(v); }
float comp_ratio(int v) { return 1.0f + 19.0f * static_cast<float>(v) / 254.0f; }   // 255 = LIMIT
float comp_attack_ms(int v) { return 0.1f * std::pow(1000.0f, unit(v)); }
float comp_release_ms(int v) { return 10.0f * std::pow(200.0f, unit(v)); }
float comp_makeup_db(int v) { return 24.0f * unit(v); }

struct Params { int mode; std::array<int, kKnobs> k; float bpm; const float* side; };

// ── the effects ──────────────────────────────────────────────────────────────────────────────
// One effect's state. process() turns l / r (n <= kBlock frames) into the effect's full signal; the slot does
// the MIX. quietSpan: how long a sound can sit inside unheard (BusSleep's rule).
struct Unit {
    virtual ~Unit() = default;
    virtual void reset(float sr) = 0;
    virtual void process(float* l, float* r, int n, const Params& p, float sr) = 0;
    virtual int quietSpan(float sr) const { return static_cast<int>(sr * 0.05f); }
    float reduction = 0;   // COMP's, in dB
};

// The DC a rectifier or a biased curve leaves: removed after them.
struct DcBlock {
    float x1 = 0, y1 = 0;
    float run(float x) { const float y = x - x1 + 0.995f * y1; x1 = x; y1 = y; return y; }
};

struct Distortion : Unit {
    daisysp::Overdrive od;   // stateless: one for both sides
    daisysp::Decimator dec[2];
    DcBlock dc[2];
    float lp[2] = {};
    void reset(float) override {
        od.Init();
        for (auto& d : dec) { d.Init(); d.SetDownsampleFactor(0.0f); d.SetBitsToCrush(0); }
        dc[0] = dc[1] = DcBlock{};
        lp[0] = lp[1] = 0;
    }
    void process(float* l, float* r, int n, const Params& p, float sr) override {
        const float d = unit(p.k[0]), g = 1.0f + 31.0f * d * d;
        const float level = db_to_gain((p.k[2] - 128) / 128.0f * 12.0f);
        const bool toned = p.k[1] < 255;
        const float toneCoeff = 1.0f - std::exp(-kTwoPi * std::min(exp_hz(p.k[1], 200.0f, 20000.0f), sr * 0.45f) / sr);
        if (p.mode == 0) od.SetDrive(0.3f + 0.6f * d);   // below 0.3 DaisySP's stage only attenuates (drive-module.h)
        // 4 to 15 bits dropped: 12-bit down to 1-bit
        if (p.mode == 6) for (auto& x : dec) { x.SetBitsToCrush(static_cast<uint8_t>(4 + std::lround(d * 11.0f))); x.SetDownsampleFactor(0.0f); }
        if (p.mode == 7) for (auto& x : dec) { x.SetBitsToCrush(0); x.SetDownsampleFactor(d); }
        float* side[2] = {l, r};
        for (int c = 0; c < 2; ++c) {
            float* x = side[c];
            if (p.mode == 3) warps_fold(x, n, 0.02f + d);   // Warps' wavefolder
            for (int i = 0; i < n; ++i) {
                float v = x[i], y = v;
                switch (p.mode) {
                    case 0: y = od.Process(v); break;
                    case 1: y = dc[c].run(std::tanh(g * v + 0.3f) - 0.2913126f); break;   // tanh(0.3): a tube's bias
                    case 2: y = std::clamp(g * v, -1.0f, 1.0f); break;
                    case 4: { const float u = g * v; y = dc[c].run(u >= 0 ? std::tanh(u) : 0.5f * std::tanh(2.0f * u)); break; }
                    case 5: y = dc[c].run(std::tanh(std::fabs(g * v))); break;
                    case 6: case 7: y = dec[c].Process(v); break;
                    case 8: { const float u = std::clamp(g * v * (2.0f / 3.0f), -1.0f, 1.0f); y = 1.5f * (u - u * u * u / 3.0f); break; }
                    default: break;   // 3: folded above
                }
                if (toned) { lp[c] += toneCoeff * (y - lp[c]); y = lp[c]; }
                x[i] = y * level;
            }
        }
    }
};

struct Filter : Unit {
    FilterModule fm;   // the voice filter: LP / HP / BP / notch (state-variable) and the ladder
    daisysp::DelayLine<float, 4096> comb[2];
    daisysp::Svf formant[2][3];
    float sr_ = 48000.0f;
    void reset(float sr) override {
        sr_ = sr;
        fm.sampleRate = sr;
        fm.reset();
        for (auto& c : comb) c.Init();
        for (auto& side : formant) for (auto& f : side) { f.Init(sr); f.SetDrive(0.0f); }
    }
    void process(float* l, float* r, int n, const Params& p, float sr) override {
        if (p.mode <= 4) {
            static const int kType[] = {1, 2, 3, 4, FilterModule::TYPE_LADDER};
            fm.snapshotCoeffs();
            fm.setParams(kType[p.mode], p.k[0], p.k[1], p.k[2], sr);
            for (int i = 0; i < n; ++i) {
                fm.setInterpolatedCoeffs(static_cast<float>(i + 1) / static_cast<float>(n));
                fm.processStereo(l[i], r[i]);
            }
            return;
        }
        const float drive = 1.0f + 3.0f * unit(p.k[2]);
        float* side[2] = {l, r};
        if (p.mode == 5) {   // comb: a feedback comb tuned to CUTOFF
            const float delay = std::clamp(sr / exp_hz(p.k[0], 20.0f, 8000.0f), 2.0f, 4090.0f);
            const float fb = 0.97f * unit(p.k[1]);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i) {
                    const float y = std::tanh(drive * side[c][i]) / drive + fb * comb[c].Read(delay);
                    comb[c].Write(y);
                    side[c][i] = y * (1.0f - 0.5f * fb);
                }
            return;
        }
        // vowel: three band-pass formants, CUTOFF moving through A E I O U
        static const float kF[5][3] = {{800, 1150, 2900}, {350, 2000, 2800}, {270, 2140, 2950}, {450, 800, 2830}, {325, 700, 2700}};
        const float pos = unit(p.k[0]) * 3.999f;
        const int a = static_cast<int>(pos);
        const float f = pos - static_cast<float>(a);
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 3; ++k) {
                formant[c][k].SetFreq(std::min(kF[a][k] + f * (kF[a + 1][k] - kF[a][k]), sr * 0.45f));
                formant[c][k].SetRes(0.5f + 0.45f * unit(p.k[1]));
            }
        static const float kGain[3] = {1.0f, 0.7f, 0.45f};
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i) {
                const float x = std::tanh(drive * side[c][i]) / drive;
                float y = 0;
                for (int k = 0; k < 3; ++k) { formant[c][k].Process(x); y += kGain[k] * formant[c][k].Band(); }
                side[c][i] = y;
            }
    }
};

struct Eq : Unit {
    EqModule eq;   // the instrument EQ's 3 bands: low shelf, bell, high shelf
    std::array<int, kKnobs> last{};
    bool primed = false;
    void reset(float sr) override { eq.reset(sr); primed = false; }
    void process(float* l, float* r, int n, const Params& p, float) override {
        if (!primed || p.k != last) {   // new coefficients only when a knob moved
            const float tilt = (p.k[3] - 128) / 128.0f * 6.0f;
            auto db = [](int v) { return (v - 128) / 128.0f * 12.0f; };
            eq.bands[0].setParams(1, 150.0f, db(p.k[0]) - tilt, 0.7f);
            eq.bands[1].setParams(3, 1000.0f, db(p.k[1]), 0.7f);
            eq.bands[2].setParams(4, 5000.0f, db(p.k[2]) + tilt, 0.7f);
            eq.active = true;
            last = p.k;
            primed = true;
        }
        for (int i = 0; i < n; ++i) eq.processStereo(l[i], r[i]);
    }
};

// The track's compressor: a peak detector on its own sound or another track's (`side`), stereo-linked.
struct Comp : Unit {
    float peak = 0, release = 0;   // the detector; RELEASE's time constant in seconds
    void reset(float) override { peak = reduction = release = 0; }
    void process(float* l, float* r, int n, const Params& p, float sr) override {
        const float thresh = comp_thresh_db(p.k[COMP_THRESH]), floor = db_to_gain(thresh);
        const float slope = p.k[COMP_RATIO] >= 255 ? 1.0f : 1.0f - 1.0f / comp_ratio(p.k[COMP_RATIO]);
        release = comp_release_ms(p.k[COMP_RELEASE]) / 3000.0f;
        const float up = 1.0f - std::exp(-1.0f / (sr * comp_attack_ms(p.k[COMP_ATTACK]) / 3000.0f));
        const float down = 1.0f - std::exp(-1.0f / (sr * release)), fall = std::exp(-1.0f / (sr * 0.01f));
        const float makeup = db_to_gain(comp_makeup_db(p.k[COMP_MAKEUP]));
        for (int i = 0; i < n; ++i) {
            const float in = p.side ? std::max(std::fabs(p.side[2 * i]), std::fabs(p.side[2 * i + 1])) : std::max(std::fabs(l[i]), std::fabs(r[i]));
            peak = std::max(in, peak * fall);
            const float want = peak > floor ? (20.0f * std::log10(peak) - thresh) * slope : 0.0f;
            reduction += (want - reduction) * (want > reduction ? up : down);
            if (reduction < 1e-4f) reduction = 0.0f;
            const float g = reduction > 0.0f ? makeup * std::exp(reduction * -0.11512925f) : makeup;
            l[i] *= g;
            r[i] *= g;
        }
    }
    int quietSpan(float sr) const override { return static_cast<int>(sr * (0.2f + 14.0f * release)); }   // it has let go
};

struct Compressor : Unit {
    daisysp::Compressor comp;   // stereo-linked, as OTT's bands are
    OttModule ott;              // the master bus's OTT
    float buf[2 * kBlock];
    void reset(float sr) override {
        comp.Init(sr);
        comp.AutoMakeup(false);   // it pops on the first note (ott-module.h): the makeup is ours
        comp.SetMakeup(0.0f);
        ott.reset(sr);
        ott.enabled = false;
        ott.depth = 0;
    }
    void process(float* l, float* r, int n, const Params& p, float) override {
        if (p.mode == 1) {
            ott.setDepth(unit(p.k[0]));
            for (int i = 0; i < n; ++i) { buf[2 * i] = l[i]; buf[2 * i + 1] = r[i]; }
            ott.process(buf, n, 2);
            for (int i = 0; i < n; ++i) { l[i] = buf[2 * i]; r[i] = buf[2 * i + 1]; }
            return;
        }
        const float thresh = -40.0f * unit(p.k[0]), ratio = 1.0f + 19.0f * unit(p.k[1]);
        const float at = unit(p.k[2]), rt = unit(p.k[3]);
        comp.SetThreshold(thresh);
        comp.SetRatio(ratio);
        comp.SetAttack(0.0005f + 0.1f * at * at);
        comp.SetRelease(0.01f + 1.0f * rt * rt);
        const float makeup = db_to_gain(-thresh * (1.0f - 1.0f / ratio) * 0.5f);
        for (int i = 0; i < n; ++i) {
            comp.Process(daisysp::fmax(std::fabs(l[i]), std::fabs(r[i])));
            l[i] = comp.Apply(l[i]) * makeup;
            r[i] = comp.Apply(r[i]) * makeup;
        }
    }
};

// Chorus, ensemble and dimension: short delay lines read by slow triangle LFOs.
struct Chorus : Unit {
    daisysp::DelayLine<float, 2048> line[2];
    float phase = 0, vib = 0;
    void reset(float) override { for (auto& d : line) d.Init(); phase = vib = 0; }
    void process(float* l, float* r, int n, const Params& p, float sr) override {
        const float rate = exp_hz(p.k[0], 0.05f, 5.0f) / sr, depth = unit(p.k[1]);
        const float ms = sr / 1000.0f;
        for (int i = 0; i < n; ++i) {
            phase = wrap1(phase + rate);
            if (p.mode == 0) {   // two voices, a quarter turn apart
                line[0].Write(l[i]); line[1].Write(r[i]);
                l[i] = line[0].Read(ms * (12.0f + 6.0f * depth * (0.5f + 0.5f * tri(phase))));
                r[i] = line[1].Read(ms * (12.0f + 6.0f * depth * (0.5f + 0.5f * tri(phase + 0.25f))));
            } else if (p.mode == 1) {   // ensemble (string machine): three voices a third apart, plus a quick vibrato
                vib = wrap1(vib + 6.3f / sr);
                const float x = 0.5f * (l[i] + r[i]), v = 0.3f * depth * tri(vib);
                line[0].Write(x);
                float out[2] = {0, 0};
                for (int k = 0; k < 3; ++k)
                    for (int c = 0; c < 2; ++c) {
                        const float ph = phase + k / 3.0f + c / 6.0f;
                        out[c] += line[0].Read(ms * (10.0f + 3.0f * depth * (0.5f + 0.5f * tri(ph)) + v + 0.3f));
                    }
                l[i] = out[0] / 3.0f;
                r[i] = out[1] / 3.0f;
            } else {   // dimension: two short lines moving opposite ways, each side heard against the other's
                const float x = 0.5f * (l[i] + r[i]), m = 0.5f + 0.5f * tri(phase);
                line[0].Write(x);
                const float a = line[0].Read(ms * (5.0f + 1.5f * depth * m));
                const float b = line[0].Read(ms * (5.0f + 1.5f * depth * (1.0f - m)));
                l[i] = a - 0.3f * b;
                r[i] = b - 0.3f * a;
            }
        }
    }
};

struct Flanger : Unit {
    daisysp::DelayLine<float, 1024> line[2];
    float phase = 0;
    void reset(float) override { for (auto& d : line) d.Init(); phase = 0; }
    void process(float* l, float* r, int n, const Params& p, float sr) override {
        const float rate = exp_hz(p.k[0], 0.02f, 2.0f) / sr, depth = unit(p.k[1]), fb = 0.9f * unit(p.k[2]);
        const float ms = sr / 1000.0f;
        float* side[2] = {l, r};
        for (int i = 0; i < n; ++i) {
            phase = wrap1(phase + rate);
            for (int c = 0; c < 2; ++c) {
                const float d = ms * (0.1f + 5.0f * depth * (0.5f + 0.5f * tri(phase + 0.25f * c)));
                const float wet = line[c].Read(d);
                line[c].Write(side[c][i] + fb * wet);
                side[c][i] = wet;
            }
        }
    }
};

struct Phaser : Unit {
    static constexpr int kStages = 6;
    float x1[2][kStages] = {}, y1[2][kStages] = {}, last[2] = {}, a = 0, phase = 0;
    void reset(float) override { *this = Phaser{}; }
    void process(float* l, float* r, int n, const Params& p, float sr) override {
        const float rate = exp_hz(p.k[0], 0.02f, 4.0f) / sr, depth = unit(p.k[1]), fb = 0.8f * unit(p.k[2]);
        float* side[2] = {l, r};
        for (int i = 0; i < n; ++i) {
            phase = wrap1(phase + rate);
            if ((i & 15) == 0) {   // the sweep's coefficient every 16 frames: tan is the cost
                const float hz = 200.0f * std::pow(20.0f, 0.5f + 0.5f * depth * tri(phase));
                const float t = std::tan(3.14159265f * std::min(hz, sr * 0.45f) / sr);
                a = (1.0f - t) / (1.0f + t);
            }
            for (int c = 0; c < 2; ++c) {
                float x = side[c][i] + fb * last[c];
                for (int s = 0; s < kStages; ++s) {   // first-order all-passes
                    const float y = -a * x + x1[c][s] + a * y1[c][s];
                    x1[c][s] = x; y1[c][s] = y; x = y;
                }
                last[c] = x;
                side[c][i] = x;
            }
        }
    }
};

struct Ring : Unit {
    MiRingShift rs;
    void reset(float sr) override { rs.reset(sr); }
    void process(float* l, float* r, int n, const Params& p, float) override {
        const float spread = unit(p.k[1]);
        if (p.mode == 0) {
            const float hz = exp_hz(p.k[0], 1.0f, 4000.0f);
            rs.process(l, r, n, 0, hz, hz * (1.0f + spread));
        } else {
            const float v = (p.k[0] - 128) / 127.0f;
            const float hz = (v < 0 ? -1.0f : 1.0f) * (std::pow(2001.0f, std::fabs(v)) - 1.0f);
            rs.process(l, r, n, 1, hz, hz + 20.0f * spread);
        }
    }
};

struct Delay : Unit {
    DelayModule dm;   // the song's delay send, as one slot's echo
    float wl[kBlock], wr[kBlock];
    void reset(float sr) override { dm.reset(sr); }
    void process(float* l, float* r, int n, const Params& p, float) override {
        const int tone = p.mode == 2 ? p.k[2] * 140 / 255 : p.k[2];   // dub: darker with every repeat
        dm.setCharacter(p.mode == 1, tone, p.mode == 2 ? 0x30 : 0);
        if (p.k[3] > 0) dm.setTimeSync(std::min(p.k[3], kDelaySyncCount) - 1, p.bpm);
        else            dm.setTimeFree(p.k[0]);
        dm.feedback = unit(p.k[1]);
        dm.process(l, r, wl, wr, n);
        for (int i = 0; i < n; ++i) { l[i] += wl[i]; r[i] += wr[i]; }   // dry + echoes: MIX is the echoes' level
    }
    int quietSpan(float) const override { return static_cast<int>(DELAY_MAX_SAMPLES); }
};

struct Reverb : Unit {
    MiReverb rv;   // Rings' reverb
    void reset(float) override { rv.clear(); }
    void process(float* l, float* r, int n, const Params& p, float) override {
        static const float kTime[3][2] = {{0.35f, 0.75f}, {0.5f, 0.9f}, {0.6f, 0.95f}};
        static const float kDiffusion[3] = {0.6f, 0.75f, 0.65f};
        const int m = std::clamp(p.mode, 0, 2);
        rv.process(l, r, n, kTime[m][0] + unit(p.k[0]) * (kTime[m][1] - kTime[m][0]), 0.3f + 0.65f * unit(p.k[1]), kDiffusion[m]);
    }
    int quietSpan(float sr) const override { return static_cast<int>(sr); }
};

std::unique_ptr<Unit> make_unit(int e) {
    switch (e) {
        case DISTORTION: return std::make_unique<Distortion>();
        case FILTER:     return std::make_unique<Filter>();
        case EQ:         return std::make_unique<Eq>();
        case COMPRESSOR: return std::make_unique<Compressor>();
        case CHORUS:     return std::make_unique<Chorus>();
        case FLANGER:    return std::make_unique<Flanger>();
        case PHASER:     return std::make_unique<Phaser>();
        case RING:       return std::make_unique<Ring>();
        case DELAY:      return std::make_unique<Delay>();
        case REVERB:     return std::make_unique<Reverb>();
        case COMP:       return std::make_unique<Comp>();
        default:         return nullptr;
    }
}

}  // namespace

// ── names ────────────────────────────────────────────────────────────────────────────────────
const char* effect_name(int e) { return info(e).name; }
int mode_count(int e) {
    int n = 0;
    while (n < 9 && info(e).modes[static_cast<size_t>(n)]) ++n;
    return n;
}
const char* mode_name(int e, int m) { return mode_count(e) ? info(e).modes[static_cast<size_t>(std::clamp(m, 0, mode_count(e) - 1))] : ""; }
const char* knob_name(int e, int mode, int k) {
    if (k < 0 || k >= kKnobs) return nullptr;
    if (e == COMPRESSOR && mode == 1 && k > 0) return nullptr;   // OTT: AMOUNT only
    return info(e).knobs[static_cast<size_t>(k)].name;
}
int knob_max(int e, int k) { return e == DELAY && k == 3 ? kDelaySyncCount : e == COMP && k == COMP_SOURCE ? kTracks : 255; }
const char* short_name(int e) {
    static const char* const names[EFFECT_COUNT] = {"--", "DST", "FLT", "EQ", "CPR", "CHO", "FLG", "PHS", "RNG", "DLY", "REV", "CMP"};
    return names[std::clamp(e, 0, EFFECT_COUNT - 1)];
}
const char* duck_name(int style) { return style == SOFT ? "SOFT" : style == GATE ? "GATE" : "PUMP"; }
SlotSettings duck_slot(int style, int source, float bpm) {
    SlotSettings s = default_slot(COMP);
    const auto release = [](float ms) { return std::clamp(static_cast<int>(std::lround(255.0f * std::log(ms / 10.0f) / std::log(200.0f))), 0, 255); };
    s.knob = style == SOFT ? std::array<int, kKnobs>{85, 40, 170, release(250.0f), 0, 0}
           : style == GATE ? std::array<int, kKnobs>{212, 255, 0, release(80.0f), 0, 0}
                           : std::array<int, kKnobs>{128, 94, 60, release(60000.0f / std::max(bpm, 20.0f)), 0, 0};
    s.knob[COMP_SOURCE] = std::clamp(source, 0, kTracks);
    return s;
}
bool pickable(int e, int k) { return k >= 0 && k < kKnobs && knob_name(e, 0, k) && !(e == COMP && k == COMP_SOURCE); }
static int command_knob(const SlotSettings& s) { return pickable(s.effect, s.pick - 1) ? s.pick - 1 : main_knob(s.effect); }
int main_knob(int e) { return info(e).main; }
int main_value(const SlotSettings& s) {
    const int k = command_knob(s);
    return k < 0 ? s.mix : s.knob[static_cast<size_t>(k)];
}
void set_main(SlotSettings& s, int byte) {
    const int k = command_knob(s);
    (k < 0 ? s.mix : s.knob[static_cast<size_t>(k)]) = k < 0 ? byte : std::min(byte, knob_max(s.effect, k));
}

std::string knob_text(int e, int mode, int k, int v) {
    char s[32];
    const char* name = knob_name(e, mode, k);
    const std::string n = name ? name : "";
    if (e == DELAY && k == 3) return kSyncNames[std::clamp(v, 0, kDelaySyncCount)];
    if (e == COMP) {
        if (k == COMP_SOURCE) return v <= 0 ? "SELF" : "T" + std::to_string(std::min(v, kTracks));
        if (k == COMP_RATIO && v >= 255) return "LIMIT";
        const float ms = k == COMP_ATTACK ? comp_attack_ms(v) : comp_release_ms(v);
        if (k == COMP_THRESH) std::snprintf(s, sizeof s, "%.1f dB", comp_thresh_db(v));
        else if (k == COMP_RATIO) std::snprintf(s, sizeof s, "%.1f:1", comp_ratio(v));
        else if (k == COMP_MAKEUP) std::snprintf(s, sizeof s, "+%.1f dB", comp_makeup_db(v));
        else std::snprintf(s, sizeof s, ms < 10.0f ? "%.1f ms" : "%.0f ms", ms);
        return s;
    }
    auto hz = [&](float f) { if (f >= 1000.0f) std::snprintf(s, sizeof s, "%.1f kHz", f / 1000.0f); else std::snprintf(s, sizeof s, "%.0f Hz", f); return std::string(s); };
    if (e == FILTER && k == 0 && mode <= 4) return hz(std::min(20.0f * std::pow(1000.0f, unit(v)), 20000.0f));
    if (e == FILTER && k == 0 && mode == 5) return hz(exp_hz(v, 20.0f, 8000.0f));
    if (e == RING && k == 0) {
        if (mode == 0) return hz(exp_hz(v, 1.0f, 4000.0f));
        const float f = (v - 128) / 127.0f;
        const float x = (f < 0 ? -1.0f : 1.0f) * (std::pow(2001.0f, std::fabs(f)) - 1.0f);
        return (x < 0 ? "-" : "+") + hz(std::fabs(x));
    }
    if (e == EQ) { std::snprintf(s, sizeof s, "%+.1f dB", (v - 128) / 128.0f * (k == 3 ? 6.0f : 12.0f)); return s; }
    if (e == DISTORTION && k == 2) { std::snprintf(s, sizeof s, "%+.1f dB", (v - 128) / 128.0f * 12.0f); return s; }
    if (e == DELAY && k == 0) { std::snprintf(s, sizeof s, "%.0f ms", unit(v) * 2000.0f); return s; }
    if (e == COMPRESSOR && k == 0 && mode == 0) { std::snprintf(s, sizeof s, "%.0f dB", -40.0f * unit(v)); return s; }
    if (e == COMPRESSOR && k == 1) { std::snprintf(s, sizeof s, "%.1f:1", 1.0f + 19.0f * unit(v)); return s; }
    if (n == "RATE") {
        const float lo = e == CHORUS ? 0.05f : 0.02f, hi = e == CHORUS ? 5.0f : e == FLANGER ? 2.0f : 4.0f;
        std::snprintf(s, sizeof s, "%.2f Hz", exp_hz(v, lo, hi));
        return s;
    }
    std::snprintf(s, sizeof s, "%d", v);
    return s;
}

SlotSettings default_slot(int e) {
    SlotSettings s;
    s.effect = std::clamp(e, 0, EFFECT_COUNT - 1);
    s.mix = info(e).mix;
    for (int k = 0; k < kKnobs; ++k) s.knob[static_cast<size_t>(k)] = info(e).knobs[static_cast<size_t>(k)].def;
    return s;
}

SlotSettings clamped(const SlotSettings& in) {
    SlotSettings s = in;
    s.effect = std::clamp(s.effect, 0, EFFECT_COUNT - 1);
    s.mode = mode_count(s.effect) ? std::clamp(s.mode, 0, mode_count(s.effect) - 1) : 0;
    s.mix = std::clamp(s.mix, 0, 255);
    for (int k = 0; k < kKnobs; ++k) s.knob[static_cast<size_t>(k)] = std::clamp(s.knob[static_cast<size_t>(k)], 0, knob_max(s.effect, k));
    s.pick = pickable(s.effect, s.pick - 1) ? s.pick : 0;
    return s;
}

// ── the rack ─────────────────────────────────────────────────────────────────────────────────
struct Rack::Slot {
    // Written by the UI, read by the audio thread once per block. `effect` last, with release: the unit it names
    // exists before the audio thread can see it.
    std::atomic<int> effect{NONE}, on{1}, mode{0}, mix{255};
    std::array<std::atomic<int>, kKnobs> knob{};
    std::array<std::unique_ptr<Unit>, EFFECT_COUNT> unit;   // made by prepare() on the UI thread, never freed while the rack lives
    // Audio thread only.
    int running = NONE;   // the effect whose state is live; another (or off) restarts it
    float sr = 0, lastMix = -1;
    BusSleep sleep;
    std::atomic<bool> sleeping{false};
    std::atomic<long> runCount{0};
    std::atomic<float> reduction{0};
    float dryL[kBlock], dryR[kBlock];
};

Rack::Rack() { for (auto& s : slot_) s = std::make_unique<Slot>(); }
Rack::~Rack() = default;

void Rack::prepare(const Settings& settings) {
    for (int pos = 0; pos < kSlots; ++pos) {
        const int e = std::clamp(settings[static_cast<size_t>(pos)].effect, 0, EFFECT_COUNT - 1);
        std::unique_ptr<Unit>& u = slot_[static_cast<size_t>(physical(pos))]->unit[static_cast<size_t>(e)];
        if (e != NONE && !u) u = make_unit(e);
    }
}

void Rack::apply(const Settings& settings) {
    bool any = false;
    for (int pos = 0; pos < kSlots; ++pos) {
        const SlotSettings s = clamped(settings[static_cast<size_t>(pos)]);
        Slot& d = *slot_[static_cast<size_t>(physical(pos))];
        d.mode.store(s.mode, std::memory_order_relaxed);
        d.mix.store(s.mix, std::memory_order_relaxed);
        for (int k = 0; k < kKnobs; ++k) d.knob[static_cast<size_t>(k)].store(s.knob[static_cast<size_t>(k)], std::memory_order_relaxed);
        d.on.store(s.on ? 1 : 0, std::memory_order_relaxed);
        d.effect.store(s.effect, std::memory_order_release);
        any |= s.effect != NONE && s.on;
    }
    active_.store(any, std::memory_order_release);
}

void Rack::restart() { for (auto& s : slot_) s->running = NONE; }

void Rack::move(int from, int to) {
    if (from < 0 || to < 0 || from >= kSlots || to >= kSlots || from == to) return;
    unsigned o = order_.load(std::memory_order_acquire);
    const unsigned a = (o >> (8 * from)) & 0xFFu, b = (o >> (8 * to)) & 0xFFu;
    o &= ~((0xFFu << (8 * from)) | (0xFFu << (8 * to)));
    o |= (a << (8 * to)) | (b << (8 * from));
    order_.store(o, std::memory_order_release);
}

void Rack::set_tempo(float bpm) { tempo_.store(std::clamp(static_cast<int>(std::lround(bpm)), 20, 999), std::memory_order_relaxed); }

bool Rack::asleep(int position) const { return slot_[static_cast<size_t>(physical(position))]->sleeping.load(); }
float Rack::reduction(int position) const { return slot_[static_cast<size_t>(physical(position))]->reduction.load(std::memory_order_relaxed); }
long Rack::runs(int position) const { return slot_[static_cast<size_t>(physical(position))]->runCount.load(); }

void Rack::process(float* lr, int frames, float sampleRate, const float* const* side) {
    if (!lr || frames <= 0 || !(sampleRate >= 8000.0f)) return;
    const unsigned order = order_.load(std::memory_order_acquire);
    const float bpm = static_cast<float>(tempo_.load(std::memory_order_relaxed));
    float L[kBlock], R[kBlock];
    for (int done = 0; done < frames;) {
        const int n = std::min(frames - done, kBlock);
        float* io = lr + 2 * done;
        for (int i = 0; i < n; ++i) { L[i] = io[2 * i]; R[i] = io[2 * i + 1]; }
        bool touched = false;
        for (int pos = 0; pos < kSlots; ++pos) {
            Slot& s = *slot_[(order >> (8 * pos)) & 3u];
            const int e = s.effect.load(std::memory_order_acquire);
            Unit* u = e > NONE && e < EFFECT_COUNT ? s.unit[static_cast<size_t>(e)].get() : nullptr;
            if (!u || !s.on.load(std::memory_order_relaxed)) {   // bypass: the sound passes untouched
                s.running = NONE;
                s.reduction.store(0.0f, std::memory_order_relaxed);
                continue;
            }
            if (s.running != e || s.sr != sampleRate) {   // a new effect, or back from off: nothing old may sound
                u->reset(sampleRate);
                s.sleep.reset();
                s.running = e;
                s.sr = sampleRate;
                s.lastMix = -1;
            }
            const float* key = nullptr;   // COMP's SOURCE
            if (e == COMP && side) {
                const int source = std::min(s.knob[COMP_SOURCE].load(std::memory_order_relaxed), kTracks);
                if (source > 0 && side[source - 1]) {
                    key = side[source - 1] + 2 * done;
                    for (int i = 0; i < 2 * n; ++i)
                        if (std::fabs(key[i]) >= BusSleep::FLOOR) { s.sleep.reset(); break; }   // it follows its source through a rest
                }
            }
            if (s.sleep.skip(L, R, n)) {   // silent input and tail: no CPU until sound arrives
                s.sleeping.store(true, std::memory_order_relaxed);
                s.reduction.store(0.0f, std::memory_order_relaxed);
                continue;
            }
            s.sleeping.store(false, std::memory_order_relaxed);
            Params p{s.mode.load(std::memory_order_relaxed), {}, bpm, key};
            for (int k = 0; k < kKnobs; ++k) p.k[static_cast<size_t>(k)] = s.knob[static_cast<size_t>(k)].load(std::memory_order_relaxed);
            std::memcpy(s.dryL, L, sizeof(float) * static_cast<size_t>(n));
            std::memcpy(s.dryR, R, sizeof(float) * static_cast<size_t>(n));
            u->process(L, R, n, p, sampleRate);
            s.reduction.store(u->reduction, std::memory_order_relaxed);
            // MIX glides across the block from where the last one left it.
            const float mix = unit(s.mix.load(std::memory_order_relaxed));
            const float from = s.lastMix < 0 ? mix : s.lastMix;
            for (int i = 0; i < n; ++i) {
                const float m = from + (mix - from) * static_cast<float>(i + 1) / static_cast<float>(n);
                L[i] = s.dryL[i] + m * (L[i] - s.dryL[i]);
                R[i] = s.dryR[i] + m * (R[i] - s.dryR[i]);
            }
            s.lastMix = mix;
            s.sleep.observe(s.dryL, s.dryR, L, R, n, u->quietSpan(sampleRate));
            s.runCount.fetch_add(1, std::memory_order_relaxed);
            touched = true;
        }
        if (touched)
            for (int i = 0; i < n; ++i) { io[2 * i] = L[i]; io[2 * i + 1] = R[i]; }
        done += n;
    }
}

}  // namespace fxrack
