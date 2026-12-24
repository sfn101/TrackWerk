// VECTOR adapter (synth.h says what it is). GPL-3.0-or-later.
//
// One TrackWerk voice is one Prophet VS engine with one key down: four wave oscillators, the vector mix with its
// 5-point mix envelope, the CEM3379 4-pole low-pass, the filter and amp envelopes and LFO 1. The amp envelope has a
// release, so the voice owns its note-off. Left out: the chorus / ensemble (the instrument rack's chorus), the
// arpeggiator, split / double layers, unison and glide (TrackWerk's slides). The VS ships no factory programs (the
// user's own SysEx banks fill it): the 12 presets are made for it.
//
// Knobs stay within 48: the filter and amp envelopes are the VS's 5-point envelopes set up as attack / decay /
// sustain / release (L0 0, L1 1, L2 = L3 sustain, L4 0); the mix envelope keeps all five points, its three rates,
// release and loop. Macros: A the cutoff, B and C the joystick (the mix point's X and Y offset, centre = as stored).
#include "synth.h"

#include <cmath>
#include <cstdio>
#include <new>

#include "provs/engine.h"
#include "studio/synth_params.h"

namespace tw_synth_pico_vs {
namespace {

enum Slot {
    kWaveA, kWaveB, kWaveC, kWaveD, kMixRate1, kMixRate2, kMixRate3, kLoop, kRes, kEnvAmt, kAmpAttack, kAmpRelease,
    // hidden from here on
    kCoarseA, kCoarseB, kCoarseC, kCoarseD, kFineA, kFineB, kFineC, kFineD,
    kX0, kX1, kX2, kX3, kX4, kY0, kY1, kY2, kY3, kY4, kMixRelease, kMixAmount,
    kKeyTrack, kFAttack, kFDecay, kFSustain, kFRelease, kAmpDecay, kAmpSustain,
    kLfoShape, kLfoRate, kLfoAmount, kLfoDest, kVolume, kCount
};
inline constexpr int kShown = 12;
inline constexpr float kTrim = 2.f;   // first sound peaks about 0.5 at 220 Hz, 3 dB under the DX7, as its neighbours
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

inline constexpr int kFirstWave = 32;   // waves 0..31 are the original's user RAM: silent without the user's waves
inline constexpr int kWaves = 128 - kFirstWave;
const char* const kLoops[] = {"Off", "3>0", "3>1", "3>2", "0<>3", "1<>3", "2<>3"};
const char* const kShapes[] = {"Triangle", "Square", "Saw", "Ramp", "Random"};
const char* const kDests[] = {"Off", "Pitch", "Filter", "Mix X", "Mix Y", "Mix X+Y"};
inline constexpr uint16_t kDestBits[] = {0, provs::kLfoFreqA | provs::kLfoFreqB | provs::kLfoFreqC | provs::kLfoFreqD,
                                         provs::kLfoFilter, provs::kLfoMixAC, provs::kLfoMixBD,
                                         provs::kLfoMixAC | provs::kLfoMixBD};

// Times: 1 ms .. 10 s, exponential over the knob.
float seconds(int byte) { return 0.001f * std::pow(10000.f, byte / 255.f); }
int seconds_byte(float s) { return static_cast<int>(std::lround(255.0 * std::log(s / 0.001) / std::log(10000.0))); }
float point(int byte) { const float v = (byte - 128) / 127.f; return v < -1.f ? -1.f : v > 1.f ? 1.f : v; }
int point_byte(float v) { return static_cast<int>(std::lround(128.f + v * 127.f)); }
int step_byte(int step, int choices) { return (step * 256 + 128) / choices; }
int step_of(int byte, int choices) { return byte * choices / 256; }
float centre_offset(float m) { return (m - 128.f / 255.f) * 2.f; }   // a macro as a joystick offset, -1..+1

struct Def { const char* name; const char* group; int choices; const char* const* names; };
const char* gWaveNames[kWaves];
const char* gCoarseNames[25];
const Def kDefs[kCount] = {
    {"Wave A", "Waves", kWaves, gWaveNames}, {"Wave B", "Waves", kWaves, gWaveNames},
    {"Wave C", "Waves", kWaves, gWaveNames}, {"Wave D", "Waves", kWaves, gWaveNames},
    {"Mix rate 1", "Mix envelope", 0, nullptr}, {"Mix rate 2", "Mix envelope", 0, nullptr},
    {"Mix rate 3", "Mix envelope", 0, nullptr}, {"Mix loop", "Mix envelope", 7, kLoops},
    {"Resonance", "Filter", 0, nullptr}, {"Filter env", "Filter", 0, nullptr},
    {"Attack", "Amp envelope", 0, nullptr}, {"Release", "Amp envelope", 0, nullptr},
    {"Coarse A", "Waves", 25, gCoarseNames}, {"Coarse B", "Waves", 25, gCoarseNames},
    {"Coarse C", "Waves", 25, gCoarseNames}, {"Coarse D", "Waves", 25, gCoarseNames},
    {"Fine A", "Waves", 0, nullptr}, {"Fine B", "Waves", 0, nullptr},
    {"Fine C", "Waves", 0, nullptr}, {"Fine D", "Waves", 0, nullptr},
    {"Mix X 0", "Mix envelope", 0, nullptr}, {"Mix X 1", "Mix envelope", 0, nullptr},
    {"Mix X 2", "Mix envelope", 0, nullptr}, {"Mix X 3", "Mix envelope", 0, nullptr},
    {"Mix X 4", "Mix envelope", 0, nullptr}, {"Mix Y 0", "Mix envelope", 0, nullptr},
    {"Mix Y 1", "Mix envelope", 0, nullptr}, {"Mix Y 2", "Mix envelope", 0, nullptr},
    {"Mix Y 3", "Mix envelope", 0, nullptr}, {"Mix Y 4", "Mix envelope", 0, nullptr},
    {"Mix release", "Mix envelope", 0, nullptr}, {"Mix env amount", "Mix envelope", 0, nullptr},
    {"Key track", "Filter", 0, nullptr},
    {"Filter attack", "Filter envelope", 0, nullptr}, {"Filter decay", "Filter envelope", 0, nullptr},
    {"Filter sustain", "Filter envelope", 0, nullptr}, {"Filter release", "Filter envelope", 0, nullptr},
    {"Decay", "Amp envelope", 0, nullptr}, {"Sustain", "Amp envelope", 0, nullptr},
    {"LFO shape", "LFO", 5, kShapes}, {"LFO rate", "LFO", 0, nullptr},
    {"LFO amount", "LFO", 0, nullptr}, {"LFO dest", "LFO", 6, kDests},
    {"Volume", "Output", 0, nullptr},
};

// An ADSR on a VS 5-point envelope.
void adsr(provs::Env5& e, float a, float d, float s, float r) {
    e.level[0] = 0.f; e.level[1] = 1.f; e.level[2] = s; e.level[3] = s; e.level[4] = 0.f;
    e.time[0] = a; e.time[1] = d; e.time[2] = 0.001f;
    e.releaseTau = r / 3.f;   // the exponential release has fallen about 26 dB by r
    e.loop = 0;
}

provs::Params params_from(const int* c, float cutoff) {
    provs::Params p;
    for (int i = 0; i < 4; ++i) {
        p.osc[i].wave = kFirstWave + step_of(c[kWaveA + i], kWaves);
        p.osc[i].coarse = step_of(c[kCoarseA + i], 25);
        p.osc[i].fine = c[kFineA + i] * 99 / 255;
        p.osc[i].level = 1.f;
    }
    for (int k = 0; k < 5; ++k) { p.mixEnvX.level[k] = point(c[kX0 + k]); p.mixEnvY.level[k] = point(c[kY0 + k]); }
    for (provs::Env5* e : {&p.mixEnvX, &p.mixEnvY}) {
        e->time[0] = seconds(c[kMixRate1]); e->time[1] = seconds(c[kMixRate2]); e->time[2] = seconds(c[kMixRate3]);
        e->releaseTau = seconds(c[kMixRelease]) / 3.f;
        e->loop = step_of(c[kLoop], 7);
        e->repeat = 0;
    }
    p.mixAmount = c[kMixAmount] / 255.f;
    p.cutoff = cutoff;
    p.resonance = c[kRes] / 255.f;
    p.envAmount = c[kEnvAmt] / 255.f;
    p.keyAmount = (c[kKeyTrack] - 128) * 99 / 127;
    p.keyDest = provs::kKeyFilter;
    adsr(p.filterEnv, seconds(c[kFAttack]), seconds(c[kFDecay]), c[kFSustain] / 255.f, seconds(c[kFRelease]));
    adsr(p.ampEnv, seconds(c[kAmpAttack]), seconds(c[kAmpDecay]), c[kAmpSustain] / 255.f, seconds(c[kAmpRelease]));
    p.lfo[0].shape = step_of(c[kLfoShape], 5);
    p.lfo[0].rate = c[kLfoRate] * 99 / 255;
    p.lfo[0].amount = c[kLfoAmount] * 99 / 255;
    p.lfo[0].dest = kDestBits[step_of(c[kLfoDest], 6)];
    p.lfo[1].amount = 0;
    p.wheelDest = 0;
    p.gain = c[kVolume] / 255.f;
    p.fxType = provs::Fx::kOff;
    p.chorusOn = 0;
    p.bendRange = 2.f;
    return p;
}

class Voice final : public studio::FolderVoice {
public:
    Voice() {
        engine_.init(48000.0);
        for (int& v : last_) v = -1;
    }
    void start(float hz) override {
        if (held_) engine_.noteOff(key_);
        key_ = key_for(hz);
        held_ = true;
        strike_ = true;   // the key goes down in render(), once the engine has this patch
    }
    void release() override {
        if (held_ && !strike_) engine_.noteOff(key_);
        held_ = false;
        strike_ = false;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        bool changed = false;
        for (int i = 0; i < kCount; ++i)
            if (controls[i] != last_[i]) { last_[i] = controls[i]; changed = true; }
        const int ma = static_cast<int>(std::lround(a * 255.f));
        if (ma != last_[kCount]) { last_[kCount] = ma; changed = true; }
        if (changed) {
            params_ = params_from(controls, ma / 255.f);
            engine_.setParams(params_);
        }
        const float x = centre_offset(b), y = centre_offset(c);
        if (x != mix_[0] || y != mix_[1]) {
            mix_[0] = x; mix_[1] = y;
            engine_.setJoystick(0, x);
            engine_.setJoystick(1, y);
        }
        if (strike_) {
            strike_ = false;
            key_ = key_for(hz);
            bend(hz);
            engine_.noteOn(key_, 100);
        }
        if (std::fabs(note_for(hz) - key_) > 1.9f && held_) {   // a slide past the bender's reach: the nearer key
            const int old = key_;
            key_ = key_for(hz);
            bend(hz);
            engine_.noteOn(key_, 100);
            engine_.noteOff(old);
        }
        bend(hz);
        float st[2 * 24];
        while (frames > 0) {
            const int n = frames < 24 ? frames : 24;
            engine_.render(st, n);
            for (int i = 0; i < n; ++i) out[i] = (st[2 * i] + st[2 * i + 1]) * 0.5f * kTrim;
            out += n;
            frames -= n;
        }
    }

private:
    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }
    static int key_for(float hz) {
        const int k = static_cast<int>(std::lround(note_for(hz)));
        return k < 0 ? 0 : k > 127 ? 127 : k;
    }
    void bend(float hz) {
        const float semis = note_for(hz) - key_;
        const float amount = semis < -2.f ? -1.f : semis > 2.f ? 1.f : semis / 2.f;
        if (amount != bend_) { bend_ = amount; engine_.pitchBend(amount); }
    }
    provs::Engine engine_;
    provs::Params params_;
    int key_ = 60;
    float bend_ = 2.f;
    float mix_[2] = {2.f, 2.f};
    bool held_ = false;
    bool strike_ = false;
    int last_[kCount + 1];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

// The presets, in the knobs' own units.
struct PresetDef {
    const char* name;
    int wave[4], coarse[4], fine[4];
    float x[5], y[5], rate[3], mixRelease; int loop; float mixAmount;
    float cutoff, res, envAmt, key;
    float fenv[4], amp[4];   // attack, decay (s), sustain (0..1), release (s)
    int lfoShape, lfoRate, lfoAmount, lfoDest;
};
const PresetDef kPresetDefs[] = {
    {"Vector Pad", {33, 34, 45, 47}, {0, 0, 12, 0}, {0, 6, 0, 0},
     {-1, 0, 1, 0, 0}, {0, -1, 0, 1, 0}, {1.5f, 1.5f, 1.5f}, 1.5f, 1, 1.f,
     0.72f, 0.1f, 0.1f, 0.f, {0.5f, 1.f, 0.6f, 1.f}, {0.6f, 1.f, 0.85f, 1.5f}, 0, 30, 0, 0},
    {"Glass Sweep", {32, 51, 52, 53}, {0, 12, 0, 19}, {0, 0, 4, 0},
     {1, -1, 0, 0, 0}, {0, 0, 1, -1, 0}, {2.f, 2.f, 2.f}, 2.f, 4, 1.f,
     0.85f, 0.05f, 0.f, 0.f, {0.01f, 1.f, 1.f, 1.f}, {0.3f, 1.f, 0.8f, 2.f}, 0, 20, 0, 0},
    {"Digital Bass", {33, 34, 38, 40}, {0, 0, 0, 12}, {0, 0, 0, 0},
     {-0.6f, -0.6f, -0.6f, -0.6f, -0.6f}, {0.2f, 0.2f, 0.2f, 0.2f, 0.2f}, {0.01f, 0.01f, 0.01f}, 0.1f, 0, 1.f,
     0.33f, 0.35f, 0.45f, 0.f, {0.002f, 0.35f, 0.f, 0.2f}, {0.002f, 0.6f, 0.7f, 0.12f}, 0, 30, 0, 0},
    {"Brass Vector", {33, 33, 34, 45}, {0, 0, 0, 0}, {0, 8, 0, 0},
     {-1, -0.4f, -0.2f, -0.2f, -1}, {0, 0.3f, 0.2f, 0.2f, 0}, {0.08f, 0.3f, 0.5f}, 0.3f, 0, 1.f,
     0.45f, 0.15f, 0.4f, 0.f, {0.06f, 0.5f, 0.5f, 0.3f}, {0.04f, 0.4f, 0.9f, 0.3f}, 0, 55, 4, 1},
    {"Bell Morph", {32, 37, 51, 52}, {0, 12, 24, 19}, {0, 0, 0, 5},
     {1, -1, -1, -1, -1}, {0, 0, 0, 0, 0}, {1.2f, 1.f, 1.f}, 1.f, 0, 1.f,
     0.9f, 0.f, 0.f, 0.f, {0.001f, 1.f, 1.f, 1.f}, {0.002f, 3.f, 0.f, 2.f}, 0, 30, 0, 0},
    {"Choir Space", {47, 48, 55, 32}, {0, 0, 12, 0}, {0, 7, 0, 0},
     {0, 0.5f, 0, -0.5f, 0}, {-1, 0, 1, 0, 0}, {2.5f, 2.5f, 2.5f}, 2.f, 1, 0.8f,
     0.6f, 0.1f, 0.f, 0.f, {0.01f, 1.f, 1.f, 1.f}, {0.8f, 1.f, 0.9f, 2.5f}, 0, 40, 6, 1},
    {"Wobble Mix", {33, 34, 39, 43}, {0, 0, 0, 0}, {0, 0, 0, 0},
     {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0.01f, 0.01f, 0.01f}, 0.1f, 0, 1.f,
     0.55f, 0.3f, 0.f, 0.f, {0.01f, 1.f, 1.f, 0.3f}, {0.01f, 1.f, 1.f, 0.3f}, 0, 60, 99, 5},
    {"Pluck Scan", {34, 41, 42, 49}, {0, 12, 0, 0}, {0, 0, 0, 0},
     {1, 0, -1, -1, -1}, {0, 1, 0, 0, 0}, {0.05f, 0.1f, 0.3f}, 0.2f, 0, 1.f,
     0.4f, 0.2f, 0.5f, 0.f, {0.001f, 0.3f, 0.f, 0.3f}, {0.002f, 0.8f, 0.f, 0.4f}, 0, 30, 0, 0},
    {"Sine Organ", {32, 32, 32, 32}, {0, 12, 19, 24}, {0, 0, 0, 0},
     {0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}, {0.01f, 0.01f, 0.01f}, 0.1f, 0, 1.f,
     1.f, 0.f, 0.f, 0.f, {0.01f, 1.f, 1.f, 0.1f}, {0.005f, 1.f, 1.f, 0.08f}, 0, 30, 0, 0},
    {"Noise Wind", {127, 32, 127, 46}, {0, 0, 0, 0}, {0, 0, 0, 0},
     {-1, 1, -1, 1, -1}, {0, 0, 0, 0, 0}, {3.f, 3.f, 3.f}, 2.f, 4, 1.f,
     0.4f, 0.6f, 0.f, 0.f, {0.01f, 1.f, 1.f, 1.f}, {1.f, 1.f, 1.f, 2.f}, 0, 25, 40, 2},
    {"Hollow Lead", {47, 34, 33, 35}, {0, 0, 12, 0}, {0, 0, 5, 0},
     {-1, 0, 0, 0, -1}, {0, 0.5f, 0.5f, 0.5f, 0}, {0.1f, 0.2f, 0.3f}, 0.2f, 0, 1.f,
     0.6f, 0.25f, 0.2f, 0.f, {0.02f, 0.4f, 0.6f, 0.2f}, {0.01f, 0.3f, 0.9f, 0.25f}, 0, 62, 3, 1},
    {"Evolving Drone", {36, 44, 50, 54}, {0, 7, 12, 0}, {0, 0, 0, 3},
     {-1, 1, 0, 0, 0}, {0, 0, -1, 1, 0}, {4.f, 3.f, 5.f}, 3.f, 5, 1.f,
     0.55f, 0.3f, 0.1f, 0.f, {1.f, 2.f, 0.7f, 2.f}, {2.f, 1.f, 1.f, 3.f}, 1, 15, 10, 2},
};
inline constexpr int kPresets = static_cast<int>(sizeof(kPresetDefs) / sizeof(kPresetDefs[0]));

void to_controls(const PresetDef& d, int* v) {
    for (int i = 0; i < 4; ++i) {
        v[kWaveA + i] = step_byte(d.wave[i] - kFirstWave, kWaves);
        v[kCoarseA + i] = step_byte(d.coarse[i], 25);
        v[kFineA + i] = (d.fine[i] * 255 + 98) / 99;
    }
    for (int k = 0; k < 5; ++k) { v[kX0 + k] = point_byte(d.x[k]); v[kY0 + k] = point_byte(d.y[k]); }
    v[kMixRate1] = seconds_byte(d.rate[0]); v[kMixRate2] = seconds_byte(d.rate[1]); v[kMixRate3] = seconds_byte(d.rate[2]);
    v[kMixRelease] = seconds_byte(d.mixRelease);
    v[kLoop] = step_byte(d.loop, 7);
    v[kMixAmount] = static_cast<int>(std::lround(d.mixAmount * 255.f));
    v[kRes] = static_cast<int>(std::lround(d.res * 255.f));
    v[kEnvAmt] = static_cast<int>(std::lround(d.envAmt * 255.f));
    v[kKeyTrack] = point_byte(d.key);
    v[kFAttack] = seconds_byte(d.fenv[0]); v[kFDecay] = seconds_byte(d.fenv[1]);
    v[kFSustain] = static_cast<int>(std::lround(d.fenv[2] * 255.f)); v[kFRelease] = seconds_byte(d.fenv[3]);
    v[kAmpAttack] = seconds_byte(d.amp[0]); v[kAmpDecay] = seconds_byte(d.amp[1]);
    v[kAmpSustain] = static_cast<int>(std::lround(d.amp[2] * 255.f)); v[kAmpRelease] = seconds_byte(d.amp[3]);
    v[kLfoShape] = step_byte(d.lfoShape, 5);
    v[kLfoRate] = (d.lfoRate * 255 + 98) / 99;
    v[kLfoAmount] = (d.lfoAmount * 255 + 98) / 99;
    v[kLfoDest] = step_byte(d.lfoDest, 6);
    v[kVolume] = static_cast<int>(std::lround(0.7f * 255.f));
}

}  // namespace

const studio::FolderSynthInfo& info() {
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
        char waveNames[kWaves][12];
        char coarseNames[25][4];
    };
    static Tables t{};   // filled in place: the presets point into it
    static const bool filled = [] {
        for (int w = 0; w < kWaves; ++w) {
            const int n = kFirstWave + w;
            std::snprintf(t.waveNames[w], sizeof t.waveNames[w], n == 32 ? "32 sine" : n == 33 ? "33 saw"
                          : n == 34 ? "34 square" : n == 127 ? "127 noise" : "%d", n);
            gWaveNames[w] = t.waveNames[w];
        }
        for (int s = 0; s < 25; ++s) { std::snprintf(t.coarseNames[s], sizeof t.coarseNames[s], "+%d", s); gCoarseNames[s] = t.coarseNames[s]; }
        for (int p = 0; p < kPresets; ++p) {
            to_controls(kPresetDefs[p], t.values[p]);
            t.presets[p] = {kPresetDefs[p].name, {static_cast<int>(std::lround(kPresetDefs[p].cutoff * 255.f)), 128, 128},
                            t.values[p]};
        }
        for (int i = 0; i < kCount; ++i)
            t.controls[i] = {kDefs[i].name, kDefs[i].group, "", t.values[0][i], kDefs[i].choices, kDefs[i].names};
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "VECTOR", {"Cutoff", "Mix X", "Mix Y"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,
    };
    return i;
}

}  // namespace tw_synth_pico_vs
