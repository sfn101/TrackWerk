// PIPE ORGAN: Aeolus's computed pipe ranks as a TrackWerk folder synth. Adapter: GPL-3.0-or-later (Aeolus is
// GPL-3.0-or-later; upstream/ holds the reference files and upstream/COMMIT the exact commit).
//
// Each stop is one Aeolus rank: an additive model (.ae0: per-note volume, tuning offset and randomisation, attack
// time and detune, release time and detune, instability, and per harmonic its level, randomisation, attack time and
// attack profile) from which every pipe from C2 to C7 (MIDI 36..96) is computed once as a wavetable: an attack
// segment, then a loop of whole cycles (Pipewave::genwave, Pipewave::looplen, Pipewave::attgain). A rank is built
// when a knob first pulls its stop, on a worker thread, never on the audio thread; the first preset's rank is built
// in info(). The play loop, the release (from wherever the pipe is, fading over the model's release time) and the
// slow pitch instability are Pipewave::play's; the wind chiff is the plugin's Chiff (noise into a one-period pipe
// resonator with a low-pass in its feedback) and the pipe sound is delayed half a period so the chiff speaks first
// (Voice::trigger). Left out, as the instrument side does them: reverb, tremulant, swell, spatial placement.
//
// Differences, all for a tracker voice: the play state lives in the voice (an Aeolus pipe sounds once; here two
// voices may play the same note), `hz` is followed on every block (the nearest pipe is read faster or slower, also
// for notes outside 36..96), and one chiff per voice at the note's pitch stands for the plugin's chiff per pipe.
// Temperament: Aeolus's tables, as a ratio on the note's pitch class (TrackWerk plays equal temperament).
//   macro A  Upperwork  the 4', 2 2/3', 2', 1 3/5' and Mixture stops, off .. twice as stored
//   macro B  Chiff      the wind noise at each note's start, off .. twice as stored
//   macro C  Reeds      the Trumpet, Krumhorn and Oboe stops, off .. twice as stored
#include "synth.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <thread>
#include <vector>

namespace tw_synth_pipe_organ {
namespace {

constexpr int kStops = 15, kNotes = 11, kHarm = 64, kSub = 64;   // Aeolus: N_NOTES, N_HARM, SUB_FRAME_LENGTH
constexpr int kFileBytes = 12864;                                    // a version 2 .ae0 with 64 harmonics
constexpr float kFs = 48000.f;

const uint8_t kStopFiles[kStops][kFileBytes] = {
#include "pipe_organ_stops.inc"
};

// Per stop: name, the plugin's default_organ.json chiff and gain, upperwork (macro A) or reed (macro C).
struct StopInfo { const char* name; float chiff, gain; int group; };   // group 0 foundation, 1 upperwork, 2 reed
const StopInfo kStopInfo[kStops] = {
    {"Subbass 16", 1.4f, 1.8f, 0},     {"Principal 8", 0.6f, 1.f, 0}, {"Flute 8", 0.4f, 1.f, 0},
    {"Gemshorn 8", 0.6f, 1.f, 0},      {"Celesta 8", 0.4f, 1.f, 0},   {"Harm. flute 8", 0.8f, 1.f, 0},
    {"Principal 4", 0.9f, 1.f, 1},     {"Flute 4", 0.4f, 1.6f, 1},    {"Nasard 2 2/3", 0.4f, 2.f, 1},
    {"Octave 2", 0.9f, 1.8f, 1},       {"Tertia 1 3/5", 0.2f, 10.f, 1}, {"Mixture", 0.3f, 1.f, 1},
    {"Trumpet 8", 0.8f, 1.f, 2},       {"Krumhorn 8", 0.5f, 1.f, 2},  {"Oboe 8", 0.8f, 1.f, 2},
};

// Aeolus's temperaments (scale.cpp), C..B; A is the reference.
constexpr int kTemps = 11;
const float kScale[kTemps][12] = {
    {1.00000000f, 1.06787109f, 1.12500000f, 1.18518519f, 1.26562500f, 1.33333333f, 1.42382812f, 1.50000000f, 1.60180664f, 1.68750000f, 1.77777778f, 1.89843750f},
    {1.0000000f, 1.0449067f, 1.1180340f, 1.1962790f, 1.2500000f, 1.3374806f, 1.3975425f, 1.4953488f, 1.5625000f, 1.6718508f, 1.7888544f, 1.8691860f},
    {1.00000000f, 1.05349794f, 1.11740331f, 1.18518519f, 1.25282725f, 1.33333333f, 1.40466392f, 1.49492696f, 1.58024691f, 1.67043633f, 1.77777778f, 1.87924088f},
    {1.00000000f, 1.05349794f, 1.11848107f, 1.18518519f, 1.25000021f, 1.33333333f, 1.40625000f, 1.49542183f, 1.58024691f, 1.67176840f, 1.77777778f, 1.87500000f},
    {1.00000000f, 1.05468828f, 1.12246205f, 1.18652432f, 1.25282725f, 1.33483985f, 1.40606829f, 1.49830708f, 1.58203242f, 1.67705161f, 1.77978647f, 1.87711994f},
    {1.00000000f, 1.05946309f, 1.12246205f, 1.18920712f, 1.25992105f, 1.33483985f, 1.41421356f, 1.49830708f, 1.58740105f, 1.68179283f, 1.78179744f, 1.88774863f},
    {1.00000000f, 1.05064661f, 1.11891853f, 1.18518519f, 1.25197868f, 1.33695184f, 1.40086215f, 1.49594019f, 1.57596992f, 1.67383521f, 1.78260246f, 1.87288523f},
    {1.00000000f, 1.05647631f, 1.12035146f, 1.18808855f, 1.25518740f, 1.33609659f, 1.40890022f, 1.49689777f, 1.58441623f, 1.67705160f, 1.78179744f, 1.87888722f},
    {1.00000000f, 1.05349794f, 1.11891853f, 1.18518519f, 1.25197868f, 1.33333333f, 1.40466392f, 1.49594019f, 1.58024691f, 1.67383521f, 1.77777778f, 1.87796802f},
    {1.00000000f, 1.05826737f, 1.11992982f, 1.18786496f, 1.25424281f, 1.33634808f, 1.41102316f, 1.49661606f, 1.58560949f, 1.67610496f, 1.77978647f, 1.88136421f},
    {1.00000000f, 1.04166667f, 1.12500000f, 1.18920000f, 1.25000000f, 1.33333333f, 1.40625000f, 1.50000000f, 1.58740000f, 1.66666667f, 1.77777778f, 1.87500000f},
};
constexpr int kEqual = 5;

// A small generator per rank (building) and per voice (instability, chiff noise): the same sound every run.
struct Rng {
    uint32_t s;
    float next() { s = s * 1664525u + 1013904223u; return (s >> 8) * (1.f / 16777216.f); }   // [0, 1)
};

// Addsynth: the .ae0 model. N_func::operator[] is vi(): 11 points, 6 notes apart, linear between.
struct Model {
    int n0 = 36, n1 = 96, fn = 1, fd = 1;
    float nvol[kNotes], noff[kNotes], nran[kNotes], nins[kNotes], natt[kNotes], natd[kNotes], ndct[kNotes], ndcd[kNotes];
    float hlev[kHarm][kNotes], hran[kHarm][kNotes], hatt[kHarm][kNotes], hatp[kHarm][kNotes];
    static float vi(const float* v, int note) {
        const int i = note / 6, k = note - 6 * i;
        return k ? v[i] + k * (v[i + 1] - v[i]) / 6.f : v[i];
    }
    // Addsynth::read for a version 2 file with 64 harmonics (the only kind compiled in); false: not one.
    bool read(const uint8_t* b) {
        if (std::memcmp(b, "AEOLUS", 6) != 0 || b[7] < 2 || b[26] != kHarm) return false;
        n0 = b[28]; n1 = b[29]; fn = b[30]; fd = b[31];
        if (n1 > 127 || n1 < n0 || n1 - n0 > 6 * (kNotes - 1) || fn < 1 || fd < 1) return false;
        const uint8_t* p = b + 32 + 32 + 56 + 8 + 56 + 8;   // header, name, copyright, mnemonic, comments, reserved
        auto func = [&p](float* v) {                       // N_func: an int mask, then 11 little-endian floats
            p += 4;
            for (int i = 0; i < kNotes; ++i, p += 4) std::memcpy(&v[i], p, 4);
        };
        for (float* v : {nvol, noff, nran, nins, natt, natd, ndct, ndcd}) func(v);
        for (auto* h : {hlev, hran, hatt, hatp})
            for (int i = 0; i < kHarm; ++i) func(h[i]);
        return true;
    }
};

// One computed pipe (Pipewave's tables; its play state is in the voice).
struct Pipe {
    std::vector<float> wave;
    int attackLen = 0, loopLen = 1, step = 1, releaseLen = 1;
    float releaseMul = 0.f, releaseDetune = 0.f, instability = 0.f, hz = 440.f;   // hz: its nominal pitch
};

void looplen(float f, float fsamp, int lmax, int& aa, int& bb) {   // Pipewave::looplen
    constexpr int N = 8;
    int z[N], a = 1, b = 1;
    float g = fsamp / f;
    for (int i = 0; i < N; ++i) {
        a = z[i] = static_cast<int>(std::floor(g + 0.5f));
        g -= a;
        b = 1;
        int j = i;
        while (j > 0) { const int t = a; a = z[--j] * a + b; b = t; }
        if (a < 0) { a = -a; b = -b; }
        if (a <= lmax) {
            const float d = fsamp * b / a - f;
            if (std::fabs(d) < 0.1f && std::fabs(d) < 3e-4f * f) break;
            g = (std::fabs(g) < 1e-6f) ? 1e6f : 1.f / g;
        } else {
            b = static_cast<int>(lmax * f / fsamp);
            a = static_cast<int>(b * fsamp / f + 0.5f);
            break;
        }
    }
    aa = a > 1 ? a : 1;
    bb = b > 1 ? b : 1;
}

void attgain(float* att, int n, float p) {   // Pipewave::attgain
    float w = 0.05f, y = 0.6f, z = 0.f;
    if (p > 0.f) y += 0.11f * p;
    int j = 0;
    for (int i = 1; i <= 24; i++) {
        const int k = n * i / 24;
        const float x = 1.f - z - 1.5f * y;
        y += w * x;
        const float d = k == j ? 0.f : w * y * p / (k - j);
        while (j < k) {
            const float m = static_cast<float>(j) / n;
            att[j++] = (1.f - m) * z + m;
            z += d;
        }
    }
}

// Pipewave::genwave, for note index `n` (0 = the model's n0) at nominal pitch `freq`.
void genwave(Pipe& pp, const Model& M, int n, float freq, Rng& rnd) {
    pp.hz = freq;
    float m = Model::vi(M.natt, n);
    for (int h = 0; h < kHarm; ++h) m = std::max(m, Model::vi(M.hatt[h], n));
    pp.attackLen = static_cast<int>(kFs * m + 0.5f);
    pp.attackLen = (pp.attackLen + kSub - 1) & ~(kSub - 1);
    // Aeolus: randomisation * (2 urand - 1); the plugin's "+ 1" makes every pipe sharp, a slip
    const float f1 = (freq + Model::vi(M.noff, n) + Model::vi(M.nran, n) * (2.f * rnd.next() - 1.f)) / kFs;
    const float f0 = f1 * std::exp2(Model::vi(M.natd, n) / 1200.f);
    float f = 0.f;
    for (int h = kHarm - 1; h >= 0; --h) {
        f = (h + 1) * f1;
        if (f < 0.45f && Model::vi(M.hlev[h], n) >= -40.f) break;
    }
    pp.step = f > 0.25f ? 3 : f > 0.125f ? 2 : 1;
    int nc = 0;
    looplen(f1 * kFs, pp.step * kFs, static_cast<int>(kFs / 6.f), pp.loopLen, nc);
    if (pp.loopLen < pp.step * kSub) {
        const int k = (pp.step * kSub - 1) / pp.loopLen + 1;
        pp.loopLen *= k;
        nc *= k;
    }
    const int len = pp.attackLen + pp.loopLen + pp.step * (kSub + 4);
    pp.wave.assign(len, 0.f);
    std::vector<float> arg(len), att(len);
    pp.releaseLen = static_cast<int>(std::ceil(Model::vi(M.ndct, n) * kFs / kSub) + 1);
    pp.releaseMul = 1.f - std::pow(0.1f, 1.f / pp.releaseLen);
    pp.releaseDetune = pp.step * (std::exp2(Model::vi(M.ndcd, n) / 1200.f) - 1.f);
    pp.instability = Model::vi(M.nins, n);
    int k = static_cast<int>(kFs * Model::vi(M.natt, n) + 0.5f);
    float t = 0.f;
    for (int i = 0; i <= pp.attackLen; ++i) {   // the attack glides from f0 to f1
        arg[i] = t - std::floor(t + 0.5f);
        t += (i < k) ? (((k - i) * f0 + i * f1) / k) : f1;
    }
    for (int i = 1; i < pp.loopLen; ++i) {      // the loop: nc whole cycles
        const float u = arg[pp.attackLen] + static_cast<float>(i) * nc / pp.loopLen;
        arg[i + pp.attackLen] = u - std::floor(u + 0.5f);
    }
    const float v0 = std::exp2(0.1661f * Model::vi(M.nvol, n));
    float* w = pp.wave.data();
    for (int h = 0; h < kHarm; ++h) {
        if ((h + 1) * f1 > 0.45f) break;
        float v = Model::vi(M.hlev[h], n);
        if (v < -80.f) continue;
        v = v0 * std::exp2(0.1661f * (v + Model::vi(M.hran[h], n) * (2.f * rnd.next() - 1.f)));
        k = static_cast<int>(kFs * Model::vi(M.hatt[h], n) + 0.5f);
        if (k > static_cast<int>(att.size())) att.resize(k);
        attgain(att.data(), k, Model::vi(M.hatp[h], n));
        for (int i = 0; i < pp.attackLen + pp.loopLen; ++i) {
            float u = arg[i] * (h + 1);
            u -= std::floor(u);
            float s = v * std::sin(6.283185307f * u);
            if (i < k) s *= att[i];
            w[i] += s;
        }
    }
    for (int i = 0; i < pp.step * (kSub + 4); ++i) w[i + pp.attackLen + pp.loopLen] = w[i + pp.attackLen];
}

// Every stop's rank: built once (in info() or on the worker), then read-only. Never freed: the worker may still run
// while the program ends.
struct Rank {
    Model model;
    bool valid = false;
    std::vector<Pipe> pipes;            // n0..n1
    std::atomic<bool> ready{false};
    void build(int stop) {
        valid = model.read(kStopFiles[stop]);
        if (valid) {
            Rng rnd{0x5EEDu + 7919u * stop};
            pipes.resize(model.n1 - model.n0 + 1);
            for (int i = model.n0; i <= model.n1; ++i)   // Scale::getFrequencyForMidoNote at A = 440, equal temperament
                genwave(pipes[i - model.n0], model, i - model.n0,
                        440.f * model.fn / model.fd * std::exp2((i - 69) / 12.f), rnd);
        }
        ready.store(true, std::memory_order_release);
    }
};

struct Bank {
    Rank ranks[kStops];
    std::atomic<uint32_t> wanted{0};
    void worker() {
        for (;;) {
            const uint32_t w = wanted.load();
            int s = 0;
            while (s < kStops && (!(w >> s & 1u) || ranks[s].ready.load())) ++s;
            if (s < kStops) ranks[s].build(s);
            else std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
    }
};
Bank* g_bank = nullptr;

// The plugin's dsp::Envelope (earlevel.com's ADSR).
struct Env {
    enum { Off, Attack, Decay, Sustain, Release } state = Off;
    float level = 0, aCoef = 0, aBase = 0, dCoef = 0, dBase = 0, rCoef = 0, rBase = 0, sus = 0;
    static float coef(float rate, float ratio) { return rate <= 0 ? 0.f : std::exp(-std::log((1.f + ratio) / ratio) / rate); }
    void trigger(float a, float d, float s, float r) {
        sus = s;
        aCoef = coef(a * kFs, 0.3f); aBase = 1.3f * (1.f - aCoef);
        dCoef = coef(d * kFs, 1e-4f); dBase = (s - 1e-4f) * (1.f - dCoef);
        rCoef = coef(r * kFs, 1e-4f); rBase = -1e-4f * (1.f - rCoef);
        state = Attack; level = 0.f;
    }
    void release() { if (state != Off) state = Release; }
    float next() {
        switch (state) {
            case Attack: level = aBase + level * aCoef; if (level >= 1.f) { level = 1.f; state = Decay; } break;
            case Decay: level = dBase + level * dCoef; if (level <= sus) { level = sus; state = level > 0.f ? Sustain : Off; } break;
            case Release: level = rBase + level * rCoef; if (level <= 0.f) { level = 0.f; state = Off; } break;
            default: break;
        }
        return level;
    }
};

inline int choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }

enum K { kChiff = kStops, kTemper, kCount };
constexpr float kTrim = 6.6f;   // the voice's level: Principal 8 alone peaks near 0.6 at 220 Hz (measured)

class Voice final : public studio::FolderVoice {
public:
    void start(float hz) override {
        hz = clampHz(hz);
        startHz_ = hz;
        note_ = static_cast<int>(std::lround(69.f + 12.f * std::log2(hz / 440.f)));
        for (auto& s : st_) s = PipeState{};
        released_ = false;
        rnd_.s = 0x9E3779B9u + 2654435761u * ++notes_;
        fill_ = kSub;   // the next render computes a block
        temper_ = -1;
        // Voice::trigger: the pipes wait half a period, so the chiff builds first
        delay_ = static_cast<int>(std::min(static_cast<float>(kDelay - 1), 0.5f * kFs / hz));
        std::memset(dl_, 0, sizeof dl_);
        std::memset(res_, 0, sizeof res_);
        dw_ = rw_ = 0;
        chiffOn_ = false;
    }
    void release() override {
        released_ = true;
        for (auto& s : st_)
            if (s.env == Play) s.env = Fade, s.g = 1.f, s.count = s.pipe->releaseLen;
        noise_.release();
        chiff_.release();
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        for (int i = 0; i < frames; ++i) {
            if (fill_ == kSub) { block(clampHz(hz), a, b, c, k); fill_ = 0; }
            out[i] = buf_[fill_++];
        }
    }

private:
    enum { Idle, Play, Fade, Over };
    struct PipeState {
        const Pipe* pipe = nullptr;
        int env = Idle, pos = 0, count = 0;
        float y = 0.f, speed = 0.f, g = 1.f, gain = 0.f, k = 1.f;   // k: the pipe's speed per Hz played
    };
    static constexpr int kDelay = 1024, kRes = 2048;
    static float clampHz(float hz) { return hz >= 24.f ? (hz <= 12000.f ? hz : 12000.f) : 24.f; }   // also NaN

    float stopGain(int s, float a, float c, const int* k) const {
        float v = k[s] / 255.f;
        v *= v * kStopInfo[s].gain;
        if (kStopInfo[s].group == 1) v *= 2.f * a;
        if (kStopInfo[s].group == 2) v *= 2.f * c;
        return v;
    }

    void block(float hz, float a, float b, float c, const int* k) {
        if (temper_ != k[kTemper]) {   // a ratio on the note's pitch class, A as the reference (Scale)
            temper_ = k[kTemper];
            const float* t = kScale[choice(temper_, kTemps)];
            const float* e = kScale[kEqual];
            const int pc = ((note_ % 12) + 12) % 12;
            tratio_ = (t[pc] / t[9]) / (e[pc] / e[9]);
        }
        float x[kSub] = {};
        float chiffSum = 0.f;
        for (int s = 0; s < kStops; ++s) {
            PipeState& p = st_[s];
            const float want = stopGain(s, a, c, k);
            Rank& r = g_bank->ranks[s];
            if (p.env == Idle && want > 0.f && !released_) {   // a stop pulled while the key is down speaks then
                if (!r.ready.load(std::memory_order_acquire)) {
                    g_bank->wanted.fetch_or(1u << s);
                    continue;
                }
                if (!r.valid) continue;
                const int n = note_ < r.model.n0 ? r.model.n0 : note_ > r.model.n1 ? r.model.n1 : note_;
                p = PipeState{};
                p.pipe = &r.pipes[n - r.model.n0];
                p.env = Play;
                p.k = static_cast<float>(r.model.fn) / r.model.fd / p.pipe->hz;
                p.gain = want;
                chiffSum += want * kStopInfo[s].chiff;
            }
            if (p.env == Idle || p.env == Over) continue;
            if (want <= 0.f && p.gain <= 0.f && p.env == Play) { p.env = Idle; continue; }   // a stop pushed in
            play(p, hz * tratio_ * p.k, want, x);
        }
        if (chiffSum > 0.f) startChiff(chiffSum * 2.f * b * k[kChiff] / 128.f);
        // the half-period delay, then the chiff
        for (int i = 0; i < kSub; ++i) {
            dl_[dw_] = x[i];
            buf_[i] = dl_[(dw_ - delay_ + kDelay) & (kDelay - 1)] * kTrim;
            dw_ = (dw_ + 1) & (kDelay - 1);
        }
        if (chiffOn_) chiff();
    }

    // Pipewave::play for one block, the pipe read at `ratio` of its own speed, the gain ramped over the block.
    void play(PipeState& p, float ratio, float want, float* x) {
        const Pipe& pp = *p.pipe;
        ratio = ratio < 0.125f ? 0.125f : ratio > 8.f ? 8.f : ratio;
        const float* w = pp.wave.data();
        const int loopStart = pp.attackLen, loopEnd = pp.attackLen + pp.loopLen;
        float dy;
        float g = 1.f, dg = 0.f;
        if (p.env == Play) {
            p.speed += pp.instability * 0.0005f * (0.05f * pp.instability * (rnd_.next() - 0.5f) - p.speed);
            dy = p.speed * pp.step;
        } else {   // Fade: Aeolus's release, ~exponential to -20 dB over the release time, then linear to 0
            dy = pp.releaseDetune;
            g = p.g;
            dg = g / kSub;
            if (p.count - 1 > 0) dg *= pp.releaseMul;
        }
        const float g0 = p.gain, dgain = (want - g0) / kSub;
        float y = p.y;
        int pos = p.pos;
        for (int i = 0; i < kSub; ++i) {
            const float v = w[pos] + y * (w[pos + 1] - w[pos]);
            x[i] += v * g * (g0 + dgain * (i + 1));
            g -= dg;
            y += pos < loopStart ? ratio : pp.step * ratio + dy;
            const int adv = static_cast<int>(std::floor(y));
            pos += adv;
            y -= adv;
            if (pos >= loopEnd) pos -= pp.loopLen;
        }
        p.y = y;
        p.pos = pos;
        p.gain = want;
        if (p.env == Fade) {
            if (--p.count > 0) p.g = g;
            else p.env = Over;
        }
    }

    // dsp::Chiff (trigger, then process), with the gain voice.cpp gives it.
    void startChiff(float chiffGain) {
        const float f = startHz_, dt = 1.f / f;
        chiffGain_ = std::min(1.f, 0.02f * chiffGain * (1.f - std::exp(-f / 3000.f)));
        if (chiffGain_ <= 0.f) return;
        resDelay_ = std::min(static_cast<float>(kRes - 2), kFs / f);
        const float w0 = 6.283185307f * std::min(0.45f * kFs, 4.f * f) / kFs, alpha = std::sin(w0) / (2.f * 0.7071f);
        const float cw = std::cos(w0), a0 = 1.f + alpha;
        b0_ = (1.f - cw) / 2.f / a0; b1_ = (1.f - cw) / a0; b2_ = b0_; a1_ = -2.f * cw / a0; a2_ = (1.f - alpha) / a0;
        x1_ = x2_ = y1_ = y2_ = 0.f;
        noise_.trigger(0.01f, 0.f, 1.f, 0.02f);
        chiff_.trigger(5.f * dt, 100.f * dt, 0.01f, 100.f * dt);
        chiffOn_ = true;
    }
    void chiff() {
        if (chiff_.state == Env::Off) { chiffOn_ = false; return; }
        if (noise_.state == Env::Sustain && chiff_.state == Env::Sustain && chiff_.level * chiffGain_ < 1e-4f) return;
        for (int i = 0; i < kSub; ++i) {
            const float n = (2.f * rnd_.next() - 1.f) * noise_.next();
            const float d = resDelay_;
            const int di = static_cast<int>(d);
            const float fr = d - di;
            const float ra = res_[(rw_ + di) & (kRes - 1)], rb = res_[(rw_ + di + 1) & (kRes - 1)];
            float yv = ra + fr * (rb - ra);
            const float lp = b0_ * yv + b1_ * x1_ + b2_ * x2_ - a1_ * y1_ - a2_ * y2_;
            x2_ = x1_; x1_ = yv; y2_ = y1_; y1_ = lp;
            yv = lp + n;
            rw_ = (rw_ - 1) & (kRes - 1);   // DelayLine::write: the write index walks down
            res_[rw_] = yv;
            buf_[i] += yv * chiffGain_ * chiff_.next() * kTrim;
        }
    }

    PipeState st_[kStops];
    float buf_[kSub] = {};
    float dl_[kDelay];
    float res_[kRes];
    int fill_ = kSub, note_ = 69, temper_ = -1, delay_ = 0, dw_ = 0, rw_ = 0;
    float startHz_ = 440.f, tratio_ = 1.f;
    bool released_ = false, chiffOn_ = false;
    uint32_t notes_ = 0;
    Rng rnd_{1};
    Env noise_, chiff_;
    float chiffGain_ = 0.f, resDelay_ = 1.f, b0_ = 0, b1_ = 0, b2_ = 0, a1_ = 0, a2_ = 0, x1_ = 0, x2_ = 0, y1_ = 0, y2_ = 0;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

}  // namespace

const studio::FolderSynthInfo& info() {
    static const char* const kTempNames[kTemps] = {"Pythagorean", "Meantone", "Werckmeister III", "Kirnberger III",
        "Well-tempered", "Equal", "Ahrend", "Vallotti", "Kellner", "Lehman", "Pure"};
    static studio::FolderControl kControls[kCount];
    constexpr int ON = 200, SOFT = 140, EQ = (kEqual * 256 + 128) / kTemps, MEAN = (1 * 256 + 128) / kTemps,
                  WERCK = (2 * 256 + 128) / kTemps;
    //  S16 P8  F8  Gem Cel HF8 P4  F4  Nas O2  Ter Mix Tr  Kr  Ob  Chiff Temper
    static const int kValues[][kCount] = {
        {0,   ON, 0,   0,   0,   0,   0,  0,  0,  0,  0,  0,  0,  0,  0,  128, EQ},      // Principal 8
        {0,   0,  ON,  0,   0,   0,   0,  ON, 0,  0,  0,  0,  0,  0,  0,  128, EQ},      // Flutes 8 + 4
        {0,   ON, 0,   0,   0,   0,   ON, 0,  0,  ON, 0,  0,  0,  0,  0,  128, EQ},      // Principal Chorus
        {ON,  ON, 0,   0,   0,   0,   ON, 0,  0,  ON, 0,  ON, 0,  0,  0,  128, EQ},      // Plenum
        {ON,  ON, ON,  0,   0,   0,   ON, ON, 0,  ON, 0,  ON, ON, 0,  0,  128, EQ},      // Full Organ
        {0,   0,  ON,  0,   0,   0,   0,  ON, ON, ON, ON, 0,  0,  0,  0,  128, EQ},      // Cornet
        {0,   0,  0,   ON,  0,   0,   0,  0,  0,  0,  0,  0,  0,  0,  0,  128, EQ},      // Gemshorn
        {0,   0,  SOFT, 0,  ON,  0,   0,  0,  0,  0,  0,  0,  0,  0,  0,  96,  EQ},      // Celesta
        {0,   0,  0,   0,   0,   ON,  0,  0,  0,  0,  0,  0,  0,  0,  0,  128, EQ},      // Harmonic Flute
        {0,   SOFT, 0, 0,   0,   0,   0,  0,  0,  0,  0,  0,  ON, 0,  0,  128, EQ},      // Trumpet
        {0,   0,  0,   0,   0,   0,   0,  0,  0,  0,  0,  0,  0,  ON, 0,  128, EQ},      // Krumhorn
        {0,   0,  SOFT, 0,  0,   0,   0,  0,  0,  0,  0,  0,  0,  0,  ON, 128, EQ},      // Oboe
        {0,   0,  ON,  0,   0,   0,   0,  0,  ON, 0,  ON, 0,  0,  0,  0,  128, EQ},      // Sesquialtera
        {ON,  0,  ON,  0,   0,   0,   0,  0,  0,  0,  0,  0,  0,  0,  0,  160, EQ},      // Bass Flutes 16 + 8
        {0,   ON, 0,   0,   0,   0,   ON, 0,  ON, 0,  0,  0,  0,  0,  0,  160, MEAN},    // Baroque Meantone
        {0,   ON, ON,  0,   0,   0,   ON, 0,  0,  ON, 0,  0,  0,  0,  0,  128, WERCK},   // Werckmeister Chorus
    };
    constexpr int kPresets = sizeof kValues / sizeof kValues[0];
    static const char* const kNames[kPresets] = {"Principal 8", "Flutes 8+4", "Principal Chorus", "Plenum",
        "Full Organ", "Cornet", "Gemshorn", "Celesta", "Harmonic Flute", "Trumpet", "Krumhorn", "Oboe", "Sesquialtera",
        "Bass Flutes 16+8", "Baroque Meantone", "Werckmeister"};
    static studio::FolderPreset kPresetTable[kPresets];
    static const studio::FolderSynthInfo i = [&] {
        for (int s = 0; s < kStops; ++s) kControls[s] = {kStopInfo[s].name, "Stops", "", kValues[0][s]};
        kControls[kChiff] = {"Chiff", "Wind", "%", 128};
        kControls[kTemper] = {"Temperament", "Tuning", "", EQ, kTemps, kTempNames};
        for (int p = 0; p < kPresets; ++p) kPresetTable[p] = {kNames[p], {128, 128, 128}, kValues[p]};
        // The ranks: the first preset's now, the rest on the worker when a knob first pulls them.
        g_bank = new Bank;
        for (int s = 0; s < kStops; ++s)
            if (kValues[0][s] > 0) g_bank->ranks[s].build(s);
        std::thread([] { g_bank->worker(); }).detach();
        return studio::FolderSynthInfo{
            "PIPE ORGAN", {"Upperwork", "Chiff", "Reeds"}, 3, kControls, kCount, kCount, kPresetTable, kPresets,
            false, sizeof(Voice), alignof(Voice),
            [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
            {0, 0, 0}, true};
    }();
    return i;
}

}  // namespace tw_synth_pipe_organ
