// SOPHIE: DigiSophie's metallic percussion (Matt Estela and the digisophie contributors, upstream/, MIT, commit in
// upstream/COMMIT), as a TrackWerk folder synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// A two-operator FM core at 24 kHz (an inharmonic modulator, a pitched carrier, feedback, a soft clip), four models:
// FUSE, BOOM (a clean low body under the FM edge), PIPE (ring-modulated) and SHARD (stepped carrier, filtered noise
// bloom). The FM index, the ring mix and the bloom fall away after each hit; the level does not: as on the Digitakt,
// whose AMP envelope shapes it, the instrument's envelope gives the hit its length. Held (not struck).
//   macro A  Metal  FM / ring intensity;  macro B  Color  the inharmonic ratio;  macro C  Sweep  the pitch sweep
//   toward the note (below the centre it starts below the note, above it above). Centre = as stored.
// The voice renders sophie.c's 32-frame blocks, then its FOLD wavefolder, as the Digitakt adapter does.
#pragma once
#include <cmath>
#include <new>
#include <stdint.h>
#include "studio/folder_synth.h"

namespace tw_sophie {
#include "upstream/sophie.h"
}  // namespace tw_sophie

namespace tw_synth_sophie {

enum K { kModel, kColor, kMetal, kSweep, kFeedback, kFold, kVelocity, kCount };
inline constexpr int kShown = kCount;
inline constexpr int kPresets = 12;

// A knob moved by its macro: the macro's centre leaves the knob as stored, its ends move it by half the range.
inline float mix(int byte, float macro) {
    const float v = byte / 255.f + (macro - 0.5f);
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}
// 0..1 to the Digitakt's 0..127.
inline uint8_t u7(float v) { return static_cast<uint8_t>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 127.f)); }

class Voice final : public studio::FolderVoice {
public:
    Voice() { tw_sophie::ds_voice_init(&v_); }
    void start(float) override {
        tw_sophie::ds_voice_init(&v_);   // a fresh voice: phases, noise seed, smoothing, the transition
        trigger_ = true;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        tw_sophie::ds_params p{};
        // The carrier steps hz * 32768 / 24000 phase units per synth sample (the Digitakt: 50 Hz = 68).
        const float f = hz >= 6.f ? (hz <= 12000.f ? hz : 12000.f) : 6.f;   // also NaN
        p.phase_inc = static_cast<uint16_t>(std::lround(f * (32768.f / 24000.f)));
        p.model = static_cast<uint8_t>(k[kModel] * 4 / 256 > 3 ? 3 : k[kModel] < 0 ? 0 : k[kModel] * 4 / 256);
        p.color = u7(mix(k[kColor], b));
        p.metal = u7(mix(k[kMetal], a));
        p.sweep = static_cast<int8_t>(u7(mix(k[kSweep], c)) - 64);
        p.feedback = u7(k[kFeedback] / 255.f);
        p.velocity = u7(k[kVelocity] / 255.f);
        p.fold = u7(k[kFold] / 255.f);
        int32_t buf[DS_BLOCK_SIZE];
        for (int done = 0; done < frames;) {
            const int n = frames - done < DS_BLOCK_SIZE ? frames - done : DS_BLOCK_SIZE;
            tw_sophie::ds_voice_render(&v_, &p, trigger_ ? 1 : 0, buf, static_cast<uint32_t>(n));
            trigger_ = false;
            tw_sophie::ds_fold_block(buf, static_cast<uint32_t>(n), p.fold);
            for (int i = 0; i < n; ++i) out[done + i] = static_cast<float>(buf[i]) * kGain;
            done += n;
        }
    }

private:
    static constexpr float kGain = 3.0f / 2147483648.f;   // 16.16 of a Q15 sample to float, to the neighbours' level
    tw_sophie::ds_voice v_;
    bool trigger_ = true;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    static const char* const kModels[] = {"FUSE", "BOOM", "PIPE", "SHARD"};
    // The Digitakt's defaults: Metal 40, Feedback 32, Color 64 of 127, Sweep 0, Fold 0, velocity 100.
    static const studio::FolderControl kControls[kCount] = {
        {"Model", "Sophie", "", 32, 4, kModels},
        {"Color", "Sophie", "", 128},
        {"Metal", "Sophie", "", 80},
        {"Sweep", "Sophie", "", 128},     // centre = none; left starts below the note, right above
        {"Feedback", "Sophie", "", 64},
        {"Fold", "Sophie", "", 0},        // 0 = off
        {"Velocity", "Sophie", "", 201},
    };
    constexpr int kFu = 32, kBo = 96, kPi = 160, kSh = 224;   // the model choice bytes
    //                                           model color metal sweep  fbk fold  vel
    static const int kValues[kPresets][kCount] = {{kFu, 128, 80, 128, 64, 0, 201},     // Fuse
                                                  {kBo, 60, 70, 209, 30, 0, 201},      // Boom Kick
                                                  {kPi, 128, 110, 128, 64, 0, 201},    // Pipe
                                                  {kSh, 100, 120, 128, 40, 0, 201},    // Shard
                                                  {kFu, 200, 50, 128, 20, 0, 201},     // Bell
                                                  {kPi, 60, 160, 110, 100, 0, 201},    // Gong
                                                  {kFu, 128, 140, 255, 64, 0, 201},    // Laser
                                                  {kSh, 180, 200, 150, 120, 60, 201},  // Clank
                                                  {kBo, 128, 100, 160, 64, 160, 201},  // Fold Hit
                                                  {kBo, 90, 90, 175, 40, 0, 201},      // Metal Tom
                                                  {kPi, 128, 100, 0, 64, 0, 201},      // Rise
                                                  {kFu, 220, 220, 128, 255, 0, 160}};  // Feedback Noise
    static const studio::FolderPreset kPresetTable[kPresets] = {
        {"Fuse", {128, 128, 128}, kValues[0]},       {"Boom Kick", {128, 128, 128}, kValues[1]},
        {"Pipe", {128, 128, 128}, kValues[2]},       {"Shard", {128, 128, 128}, kValues[3]},
        {"Bell", {128, 128, 128}, kValues[4]},       {"Gong", {128, 128, 128}, kValues[5]},
        {"Laser", {128, 128, 128}, kValues[6]},      {"Clank", {128, 128, 128}, kValues[7]},
        {"Fold Hit", {128, 128, 128}, kValues[8]},   {"Metal Tom", {128, 128, 128}, kValues[9]},
        {"Rise", {128, 128, 128}, kValues[10]},      {"Feedback Noise", {128, 128, 128}, kValues[11]},
    };
    static const studio::FolderSynthInfo i = {
        "SOPHIE", {"Metal", "Color", "Sweep"}, 3, kControls, kCount, kShown, kPresetTable, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
    };
    return i;
}

}  // namespace tw_synth_sophie
