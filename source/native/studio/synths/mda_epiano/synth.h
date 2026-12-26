// E.PIANO: Paul Kellett's mda ePiano (a sampled Rhodes, upstream/, MIT; commit in upstream/COMMIT), as a TrackWerk
// folder synth (studio/folder_synth.h). The original is one polyphonic object; here one voice plays one note, with
// the same sample table (data.cpp, shared), keygroups, pitch, envelope and treble boost. Adapter: GPL-3.0-or-later.
//
// Left out (the instrument effects rack and TrackWerk do them): the tremolo / autopan LFO (Modulation, LFO rate),
// Overdrive, Polyphony, and the stereo width (a per-note pan: one voice out in mono is the same sound without it).
// The note-off drops the original's damper (Release). A folder voice has no velocity: macro C is the
// velocity the note is struck with (it picks the soft, middle or hard sample, as the original's velocity did).
#pragma once
#include <cmath>
#include <new>
#include "studio/folder_synth.h"

namespace tw_synth_mda_epiano {

const short* waves();   // data.cpp: the original's sample table, 22 kHz-ish (32 kHz step base), loops crossfaded

struct Keygroup { int root, high, pos, end, loop; };
// mdaEPiano's keygroups: 11 notes, three velocity layers each (soft, middle, hard).
inline constexpr Keygroup kKeygroups[33] = {
    {36, 39, 0, 8476, 4400},          {0, 0, 8477, 16248, 4903},        {0, 0, 16249, 34565, 6398},
    {43, 45, 34566, 41384, 3938},     {0, 0, 41385, 45760, 1633},       {0, 0, 45761, 65211, 5245},
    {48, 51, 65212, 72897, 2937},     {0, 0, 72898, 78626, 2203},       {0, 0, 78627, 100387, 6368},
    {55, 57, 100388, 116297, 10452},  {0, 0, 116298, 127661, 5217},     {0, 0, 127662, 144113, 3099},
    {60, 63, 144114, 152863, 4284},   {0, 0, 152864, 173107, 3916},     {0, 0, 173108, 192734, 2937},
    {67, 69, 192735, 204598, 4732},   {0, 0, 204599, 218995, 4733},     {0, 0, 218996, 233801, 2285},
    {72, 75, 233802, 248011, 4098},   {0, 0, 248012, 265287, 4099},     {0, 0, 265288, 282255, 3609},
    {79, 81, 282256, 293776, 2446},   {0, 0, 293777, 312566, 6278},     {0, 0, 312567, 330200, 2283},
    {84, 87, 330201, 348889, 2689},   {0, 0, 348890, 365675, 4370},     {0, 0, 365676, 383661, 5225},
    {91, 93, 383662, 393372, 2811},   {0, 0, 383662, 393372, 2811},     {0, 0, 393373, 406045, 4522},
    {96, 999, 406046, 414486, 2306},  {0, 0, 406046, 414486, 2306},     {0, 0, 414487, 422408, 2169},
};

// Knobs: the original's parameters (0..1 there, 0..255 here). Hardness, Treble and velocity are macros A, B, C.
enum { kDecay, kVelSense, kFine, kRandom, kRelease, kCount };
inline constexpr int kShown = 2;   // Decay and Velocity sense; tuning and the damper's Release are hidden

inline int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

class Voice final : public studio::FolderVoice {
public:
    void start(float hz) override {
        key_ = static_cast<int>(std::lround(note_for(hz)));
        key_ = key_ < 0 ? 0 : key_ > 127 ? 127 : key_;
        struck_ = released_ = damped_ = false;
    }
    void release() override { released_ = true; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        if (!struck_) strike(a, c, controls);
        if (released_ && !damped_) {   // the original's noteOn with velocity 0
            damped_ = true;
            decay_ = std::exp(-kInvRate * std::exp(6.0f + 0.01f * float(key_) - 5.0f * (controls[kRelease] / 255.f)));
        }
        set_treble(b);
        if (hz != hz_) pitch(hz, controls);
        if (env_ < kSilence) { for (int n = 0; n < frames; ++n) out[n] = 0.f; return; }
        const short* w = waves();
        for (int n = 0; n < frames; ++n) {
            frac_ += delta_;
            pos_ += frac_ >> 16;
            frac_ &= 0xFFFF;
            if (pos_ > end_) pos_ -= loop_;
            const int i = w[pos_] + ((frac_ * (w[pos_ + 1] - w[pos_])) >> 16);
            float x = kVolume * env_ * float(i) / 32768.0f;
            env_ *= decay_;
            if (x < -2.f || x > 2.f) x = 0.f;
            filt_ += filtCoef_ * (x - filt_);
            out[n] = x + treble_ * (x - filt_);
        }
        if (std::fabs(filt_) < 1.0e-10f) filt_ = 0.f;
    }

private:
    static constexpr float kSilence = 0.0001f, kVolume = 0.2f, kInvRate = 1.f / 48000.f;
    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }
    // The original's noteOn, at the note's first render (the macros arrive with it).
    void strike(float hardness, float velocityMacro, const int* controls) {
        struck_ = true;
        const int velocity = 1 + static_cast<int>(std::lround(velocityMacro * 126.f));
        const int s = int(12.0f * hardness - 6.0f);
        int kg = 0;
        while (key_ > kKeygroups[kg].high + s) kg += 3;
        root_ = kKeygroups[kg].root;
        if (velocity > 48) kg++;
        if (velocity > 80) kg++;
        frac_ = 0;
        filt_ = 0.f;   // each note starts clean (the original's filter sat on the mix of every note: here the last note is cut)
        pos_ = kKeygroups[kg].pos;
        end_ = kKeygroups[kg].end - 1;
        loop_ = kKeygroups[kg].loop;
        const float p6 = controls[kVelSense] / 255.f;
        float vs = 1.0f + p6 + p6;
        if (p6 < 0.25f) vs -= 0.75f - 3.0f * p6;
        int note = key_ < 12 ? 12 : key_ > 108 ? 108 : key_;
        env_ = (3.0f + 2.0f * vs) * std::pow(0.0078f * velocity, vs);
        if (note > 60) env_ *= std::exp(0.01f * float(60 - note));
        if (note < 44) note = 44;
        decay_ = std::exp(-kInvRate * std::exp(-1.0f + 0.03f * float(note) - 2.0f * (controls[kDecay] / 255.f)));
        hz_ = -1.f;
    }
    void set_treble(float p3) {
        if (p3 == trebleIn_) return;
        trebleIn_ = p3;
        treble_ = 4.0f * p3 * p3 - 1.0f;
        filtCoef_ = 1.0f - std::exp(-kInvRate * (p3 > 0.5f ? 14000.0f : 5000.0f));
    }
    // The step through the table, from the sounding pitch (slides and fine tuning follow it).
    void pitch(float hz, const int* controls) {
        hz_ = hz;
        const int k = (key_ - 60) * (key_ - 60);
        const float p10 = controls[kRandom] / 255.f;
        float l = (controls[kFine] / 255.f - 0.5f) + 0.077f * p10 * p10 * (float(k % 13) - 6.5f);
        l += note_for(hz) - float(root_);
        delta_ = int(65536.0f * 32000.0f * kInvRate * std::exp(0.05776226505f * l));
    }
    int key_ = 60, root_ = 60, delta_ = 0, frac_ = 0, pos_ = 0, end_ = 0, loop_ = 1;
    float env_ = 0.f, decay_ = 0.f, filt_ = 0.f, treble_ = 0.f, filtCoef_ = 0.f, trebleIn_ = -1.f, hz_ = -1.f;
    bool struck_ = false, released_ = false, damped_ = false;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    // The original's parameters, 0..1: Decay, Release, Hardness, Treble, Modulation, LFO rate, Velocity sense,
    // Width, Polyphony, Fine, Random, Overdrive. Its three factory sounds without the LFO, then new ones.
    struct Sound { const char* name; float p[12]; float velocity; };
    static const Sound kSounds[] = {
        {"Default",      {.5f, .5f, .5f, .5f, .5f, .65f, .25f, .5f, .5f, .5f, .146f, 0}, .79f},
        {"Bright",       {.5f, .5f, 1.f, .8f, .5f, .65f, .25f, .5f, .5f, .5f, .146f, 0}, .79f},
        {"Mellow",       {.5f, .5f, 0.f, 0.f, .5f, .65f, .25f, .5f, .5f, .5f, .246f, 0}, .79f},
        {"Soft Touch",   {.6f, .5f, .3f, .4f, .5f, .65f, .25f, .5f, .5f, .5f, .146f, 0}, .3f},
        {"Bell Tine",    {.7f, .5f, .9f, .95f, .5f, .65f, .5f, .5f, .5f, .5f, .1f, 0}, 1.f},
        {"Short Pluck",  {.1f, .5f, .6f, .6f, .5f, .65f, .25f, .5f, .5f, .5f, .146f, 0}, .79f},
        {"Long Ballad",  {1.f, .5f, .4f, .3f, .5f, .65f, .2f, .5f, .5f, .5f, .2f, 0}, .55f},
        {"Detuned",      {.5f, .5f, .5f, .5f, .5f, .65f, .25f, .5f, .5f, .5f, .6f, 0}, .79f},
    };
    static constexpr int kPresets = static_cast<int>(sizeof(kSounds) / sizeof(kSounds[0]));
    static const int kParam[kCount] = {0, 6, 9, 10, 1};   // each knob's parameter in the original
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
    };
    // Filled in place: the presets point into the same tables, so a copy would leave them dangling.
    static Tables t{};
    static const bool filled = [] {
        const char* const names[kCount] = {"Decay", "Velocity sense", "Fine tune", "Random tune", "Release"};
        const char* const groups[kCount] = {"Envelope", "Envelope", "Tuning", "Tuning", "Envelope"};
        for (int i = 0; i < kCount; ++i)
            t.controls[i] = {names[i], groups[i], "", to_byte(kSounds[0].p[kParam[i]])};
        for (int p = 0; p < kPresets; ++p) {
            for (int i = 0; i < kCount; ++i) t.values[p][i] = to_byte(kSounds[p].p[kParam[i]]);
            t.presets[p] = {kSounds[p].name, {to_byte(kSounds[p].p[2]), to_byte(kSounds[p].p[3]), to_byte(kSounds[p].velocity)},
                            t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "E.PIANO", {"Hardness", "Treble", "Velocity"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        true, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,   // plays its own release
    };
    return i;
}

}  // namespace tw_synth_mda_epiano
