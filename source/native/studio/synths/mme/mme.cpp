// MME's voice (synth.h): the Warps module TrackWerk already carries, played as a synth voice. GPL-3.0-or-later.
//
// Per block of 48 frames: the modulator oscillator renders 96 samples at 96 kHz, the module (warps::Modulator, as
// rack.cpp uses it, internal carrier on) takes them as input 2, and its main output comes down to 48 kHz through the
// half-band of effects/primitives/halfband-os2.h. Nothing of Warps is copied or changed.
#include "synth.h"

#include <cmath>
#include <cstring>
#include <memory>
#include <new>

#include "effects/primitives/halfband-os2.h"
#include "warps/dsp/modulator.h"

namespace tw_synth_mme {
namespace {

enum K { kAlgorithm, kTimbre, kCarrier, kInterval, kDetune, kModWave, kModLevel, kFm, kMode, kFeedback, kCount };
constexpr int kShown = kFm + 1;
constexpr int kPresets = 12;

float mix(int byte, float macro) {
    const float v = byte / 255.f + (macro - 0.5f);
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}
float unit(int byte) { return byte < 0 ? 0.f : byte > 255 ? 1.f : byte / 255.f; }
int choice(int byte, int n) { const int c = byte * n / 256; return c < 0 ? 0 : c >= n ? n - 1 : c; }

// 2:1 down: the polyphase half-band of HalfbandOS2's down stage. `early` is the first sample of a 96 kHz pair.
struct Down2 {
    float a[8] = {}, b[32] = {};
    int n = 0;
    float push(float early, float late) {
        n = (n + 1) & 15;
        a[n & 7] = early;
        b[n] = b[n + 16] = late;
        float out = 0.5f * a[(n - 7) & 7];
        const float* bs = &b[n + 16];
        for (int j = 0; j < 16; ++j) out += HalfbandOS2::H[j] * bs[-j];
        return out;
    }
};

class Voice final : public studio::FolderVoice {
public:
    // The module is bigger than a voice's 64 KB (its vocoder's filter banks): made here, when the model is picked.
    Voice() : warps_(new Module) { fresh(); }
    void start(float) override { fresh(); }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        for (int i = 0; i < frames; ++i) {
            if (used_ >= kBlock) block(hz, a, b, c, k);
            out[i] = out_[used_++];
        }
    }

private:
    // Every note starts from a fresh module: zeroed first, as rack.cpp does (Mutable's Init doesn't set every member).
    void fresh() {
        std::memset(static_cast<void*>(&warps_->m), 0, sizeof(warps_->m));
        new (&warps_->m) warps::Modulator();
        warps_->m.Init(96000.f);
        std::memset(static_cast<void*>(&osc_), 0, sizeof(osc_));
        new (&osc_) warps::Oscillator();
        osc_.Init(96000.f);
        down_ = Down2();
        used_ = kBlock;
    }
    void block(float hz, float a, float b, float c, const int* k) {
        warps::Modulator& w = warps_->m;
        warps::Parameters* p = w.mutable_parameters();
        const float algorithm = mix(k[kAlgorithm], a);
        const bool shifter = choice(k[kMode], 2) == 1;
        w.set_easter_egg(shifter);
        p->modulation_algorithm = algorithm;
        p->modulation_parameter = mix(k[kTimbre], b);
        // LEVEL 1: unused with the internal carrier, the shifter's feedback; LEVEL 2: the modulator's level (the
        // shifter's dry / wet).
        p->channel_drive[0] = unit(k[kFeedback]);
        p->channel_drive[1] = mix(k[kModLevel], c);
        p->carrier_shape = 1 + choice(k[kCarrier], 3);   // the module's button: sine, triangle, saw (vocoder: saw, pulse, noise)
        p->frequency_shift_pot = algorithm;              // the shifter: ALGORITHM is its frequency, as on the module
        p->frequency_shift_cv = 0.f;
        p->phase_shift = 0.f;
        const float note = 69.f + 12.f * std::log2((hz >= 8.f && hz <= 20000.f ? hz : 440.f) / 440.f);
        p->note = note + static_cast<float>(choice(k[kInterval], 49) - 24) + (unit(k[kDetune]) * 255.f - 128.f) / 127.f;
        static const warps::OscillatorShape kShapes[] = {warps::OSCILLATOR_SHAPE_SINE, warps::OSCILLATOR_SHAPE_TRIANGLE,
                                                         warps::OSCILLATOR_SHAPE_SAW, warps::OSCILLATOR_SHAPE_PULSE};
        float zero[2 * kBlock] = {}, mod[2 * kBlock];
        const float gain = osc_.Render(kShapes[choice(k[kModWave], 4)], note, zero, mod, 2 * kBlock);
        const float fm = unit(k[kFm]);
        warps::ShortFrame in[2 * kBlock], res[2 * kBlock];
        for (int i = 0; i < 2 * kBlock; ++i) {
            const float m = mod[i] * gain * 0.8f;   // input 2; input 1 (the carrier's phase / frequency modulation) by FM
            in[i].l = static_cast<short>(stmlib::Clip16(static_cast<int32_t>(m * fm * 32767.f)));
            in[i].r = static_cast<short>(stmlib::Clip16(static_cast<int32_t>(m * 32767.f)));
        }
        w.Process(in, res, 2 * kBlock);
        // 0.7: the module plays at full scale; the DX7's level
        for (int i = 0; i < kBlock; ++i) out_[i] = 0.7f * down_.push(res[2 * i].l / 32768.f, res[2 * i + 1].l / 32768.f);
        used_ = 0;
    }

    static constexpr int kBlock = 48;   // 48 kHz frames per module block (96 at 96 kHz, warps::kMaxBlockSize)
    struct Module { warps::Modulator m; };
    std::unique_ptr<Module> warps_;
    warps::Oscillator osc_;
    Down2 down_;
    float out_[kBlock] = {};
    int used_ = kBlock;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

}  // namespace

const studio::FolderSynthInfo& info() {
    static const char* const kCarriers[] = {"Sine", "Triangle", "Saw"};
    static const char* const kWaves[] = {"Sine", "Triangle", "Saw", "Pulse"};
    static const char* const kModes[] = {"Warps", "Shifter"};
    static const char* const kIntervals[] = {
        "-24", "-23", "-22", "-21", "-20", "-19", "-18", "-17", "-16", "-15", "-14", "-13", "-12", "-11", "-10", "-9", "-8",
        "-7", "-6", "-5", "-4", "-3", "-2", "-1", "0", "+1", "+2", "+3", "+4", "+5", "+6", "+7", "+8", "+9", "+10", "+11",
        "+12", "+13", "+14", "+15", "+16", "+17", "+18", "+19", "+20", "+21", "+22", "+23", "+24"};
    static const studio::FolderControl kControls[kCount] = {
        {"Algorithm", "Module", "", 64},            // 0 crossfade .. 5.4/8 comparator, 0.7 .. 1 vocoder
        {"Timbre", "Module", "%", 128},
        {"Carrier", "Carrier", "", 0, 3, kCarriers},
        {"Interval", "Carrier", "st", 128, 49, kIntervals},
        {"Detune", "Carrier", "st", 128},           // -1 .. +1 semitone
        {"Mod wave", "Modulator", "", 0, 4, kWaves},
        {"Mod level", "Modulator", "%", 128},
        {"FM", "Modulator", "%", 0},                // the modulator into the carrier's frequency (Warps' input 1)
        {"Mode", "Module", "", 0, 2, kModes},       // Shifter: the module's hidden frequency shifter
        {"Feedback", "Module", "%", 0},             // the shifter's feedback (LEVEL 1)
    };
    // Algorithm bytes: crossfade 0, fold 32, analog ring 64, digital ring 96, XOR 128, comparator 160, vocoder 200+.
    // Interval: choice bytes (n*256+128)/49; 0 st = 128, +7 = 165, +12 = 191, -12 = 66, +19 = 227, +5 = 154.
    //                                       Alg Tmb Car Int  Det Wav Lvl FM  Mod Fb
    static const int kValues[kPresets][kCount] = {
        {64, 128, 0, 128, 128, 0, 128, 0, 0, 0},       // Analog Ring: sine x sine
        {64, 200, 1, 165, 128, 1, 160, 0, 0, 0},       // Ring Fifth
        {96, 128, 0, 227, 131, 0, 128, 0, 0, 0},       // Digital Bells: +19, a little detuned
        {32, 90, 1, 128, 128, 2, 150, 0, 0, 0},        // Fold Bass
        {32, 210, 2, 191, 128, 1, 200, 0, 0, 0},       // Fold Lead
        {128, 140, 2, 154, 128, 3, 150, 0, 0, 0},      // XOR Grit
        {160, 100, 1, 128, 140, 2, 140, 0, 0, 0},      // Comparator
        {10, 128, 0, 191, 128, 2, 128, 0, 0, 0},       // Crossfade
        {64, 128, 0, 128, 128, 0, 128, 140, 0, 0},     // FM Ring: the modulator also bends the carrier
        {230, 128, 1, 128, 128, 2, 180, 0, 0, 0},      // Vocoder Pulse: a saw spoken through a pulse carrier
        {240, 200, 0, 191, 128, 3, 180, 0, 0, 0},      // Vocoder Formant
        {150, 128, 0, 128, 128, 2, 160, 0, 255, 60},   // Shifter: the module's frequency shifter
    };
    static const studio::FolderPreset kPresetTable[kPresets] = {
        {"Analog Ring", {128, 128, 128}, kValues[0]},   {"Ring Fifth", {128, 128, 128}, kValues[1]},
        {"Digital Bells", {128, 128, 128}, kValues[2]}, {"Fold Bass", {128, 128, 128}, kValues[3]},
        {"Fold Lead", {128, 128, 128}, kValues[4]},     {"XOR Grit", {128, 128, 128}, kValues[5]},
        {"Comparator", {128, 128, 128}, kValues[6]},    {"Crossfade", {128, 128, 128}, kValues[7]},
        {"FM Ring", {128, 128, 128}, kValues[8]},       {"Vocoder Pulse", {128, 128, 128}, kValues[9]},
        {"Vocoder Formant", {128, 128, 128}, kValues[10]}, {"Shifter", {128, 128, 128}, kValues[11]},
    };
    static const studio::FolderSynthInfo i = {
        "MME", {"Algorithm", "Timbre", "Mod level"}, 3, kControls, kCount, kShown, kPresetTable, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
    };
    return i;
}

}  // namespace tw_synth_mme
