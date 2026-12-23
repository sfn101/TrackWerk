// PIANO: Paul Kellett's mda Piano (a sampled acoustic piano, upstream/, MIT; commit in upstream/COMMIT), as a
// TrackWerk folder synth (studio/folder_synth.h). The original is one polyphonic object; here one voice plays one
// note, with the same sample table (data.cpp, shared), keygroups, tuning, envelope and muffling filter.
// Adapter: GPL-3.0-or-later.
//
// Left out: Polyphony (TrackWerk's voices), and the stereo comb and per-note pan of Stereo width (mono: they cancel;
// the knob still sets the original's level trim). A folder voice has no note-off or velocity: the instrument's
// envelope plays the release, and macro C is the velocity the note is struck with (hardness, muffling and level
// follow it, as in the original).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <new>
#include "studio/folder_synth.h"

namespace tw_synth_mda_piano {

const short* waves();   // data.cpp: the original's sample table (22.05 kHz)

struct Keygroup { int root, high, pos, end, loop; };
inline constexpr Keygroup kKeygroups[15] = {
    {36, 37, 0, 36275, 14774},       {40, 41, 36278, 83135, 16268},   {43, 45, 83137, 146756, 33541},
    {48, 49, 146758, 204997, 21156}, {52, 53, 204999, 244908, 17191}, {55, 57, 244910, 290978, 23286},
    {60, 61, 290980, 342948, 18002}, {64, 65, 342950, 391750, 19746}, {67, 69, 391752, 436915, 22253},
    {72, 73, 436917, 468807, 8852},  {76, 77, 468809, 492772, 9693},  {79, 81, 492774, 532293, 10596},
    {84, 85, 532295, 560192, 6011},  {88, 89, 560194, 574121, 3414},  {93, 999, 574123, 586343, 2399},
};

// Knobs: the original's parameters (0..1 there, 0..255 here). Hardness, Muffle and velocity are macros A, B, C.
// Soft pedal is the original's mod wheel / soft pedal controller (0: up).
enum { kDecay, kVelHard, kVelMuff, kVelSense, kFine, kRandom, kStretch, kWidth, kSoftPedal, kCount };
inline constexpr int kShown = 4;

inline int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

class Voice final : public studio::FolderVoice {
public:
    void start(float hz) override {
        key_ = static_cast<int>(std::lround(note_for(hz)));
        key_ = key_ < 0 ? 0 : key_ > 127 ? 127 : key_;
        struck_ = false;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        if (!struck_) strike(a, b, c, controls);
        if (hz != hz_) pitch(hz, controls);
        if (env_ < kSilence) { for (int n = 0; n < frames; ++n) out[n] = 0.f; return; }
        const short* w = waves();
        for (int n = 0; n < frames; ++n) {
            frac_ += delta_;
            pos_ += frac_ >> 16;
            frac_ &= 0xFFFF;
            if (pos_ > end_) pos_ -= loop_;
            const int i = w[pos_] + ((frac_ * (w[pos_ + 1] - w[pos_])) >> 16);
            sc_ += se_ * ss_;   // the string's fundamental (magic circle), which the bass and mid samples lack
            ss_ -= se_ * sc_;
            atk_ += (1.f - atk_) * atkRate_;
            bloom_ *= kBloom;
            float x = atk_ * (1.f - bloom_) * (env_ * (aftersound_ + prompt_) * float(i) / 32768.0f + fund_ * ss_);
            if (knock_ > kSilence * 0.01f) {   // the hammer's knock in the soundboard: band-passed noise, 150 Hz-2 kHz
                seed_ = seed_ * 1664525u + 1013904223u;
                kl_ += kKnockLow * (knock_ * float(int32_t(seed_)) * 4.656613e-10f - kl_);
                kh_ += kKnockHigh * (kl_ - kh_);
                x += kl_ - kh_;
                knock_ *= kKnockDecay;
            }
            env_ *= decay_;
            prompt_ *= promptDecay_;
            fund_ *= fundDecay_;
            f0_ += ff_ * (x + f1_ - f0_);   // muffling: two stages, 12 dB per octave, as felt hammers
            f1_ = x;
            g0_ += ff_ * (f0_ + g1_ - g0_);
            g1_ = f0_;
            const float y = gain_ * g0_;
            out[n] = y < -2.f || y > 2.f ? 0.f : y;
        }
    }

private:
    static constexpr float kSilence = 0.0001f, kVolume = 0.106f, kInvRate = 1.f / 48000.f, kLonger = 1.3f;
    // Onset: the hammer's contact (1.5 ms), then the soundboard builds up the last 8 dB over about 15 ms.
    // Knock: noise at up to kKnock of the string's level (most in the treble, where the strings are lightest), dying
    // in 90 ms; its band is 150 Hz (one-pole high-pass) to 2 kHz.
    static constexpr float kBloom = 0.998612f, kBloomDepth = 0.6f, kKnock = 0.2f, kKnockDecay = 0.999769f,
                           kKnockLow = 0.230335f, kKnockHigh = 0.019441f;
    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }
    // The original's noteOn, at the note's first render (the macros arrive with it).
    void strike(float hardness, float muffle, float velocityMacro, const int* controls) {
        struck_ = true;
        const int velocity = 1 + static_cast<int>(std::lround(velocityMacro * 126.f));
        int s = int(12.0f * hardness - 6.0f);
        if (velocity > 40) s += int(0.12f * (controls[kVelHard] / 255.f) * float(velocity - 40));
        int kg = 0;
        while (key_ > kKeygroups[kg].high + s) kg++;
        root_ = kKeygroups[kg].root;
        frac_ = 0;
        pos_ = kKeygroups[kg].pos;
        end_ = kKeygroups[kg].end;
        loop_ = kKeygroups[kg].loop;
        const float soft = 1.f - controls[kSoftPedal] / 255.f;
        const float muff = 160.f * soft * soft;
        const float p5 = controls[kVelMuff] / 255.f;
        const float m2 = muffle * muffle;
        float f = 50.0f + m2 * m2 * m2 * muff + p5 * p5 * 5.0f * float(velocity - 64);
        if (f < 55.0f + 0.25f * float(key_)) f = 55.0f + 0.25f * float(key_);
        if (f > 210.0f) f = 210.0f;
        ff_ = f * f * kInvRate;
        f0_ = f1_ = g0_ = g1_ = 0.f;
        const float p7 = controls[kWidth] / 255.f;
        gain_ = kVolume * (1.50f - 0.79f * p7 * p7);
        const float p6 = controls[kVelSense] / 255.f;
        float vs = 1.0f + p6 + p6;
        if (p6 < 0.25f) vs -= 0.75f - 3.0f * p6;
        // The original's level, (0.5 + vs) * (0.0078 velocity)^vs, flattens out at the top: mf to ff gained 3 dB where
        // a grand gains 10-14. Here the level is the same at full velocity (100) and falls 0.26 vs dB per step below it
        // (0.45 dB at the default Velocity sense), as a grand's does from ff down.
        env_ = (0.5f + vs) * std::pow(0.78f, vs) * std::pow(10.f, 0.013f * vs * float(velocity - 100));
        const float p0 = controls[kDecay] / 255.f;
        float envDecay = 2.0f * p0;
        if (envDecay < 1.0f) envDecay += 0.25f - 0.5f * p0;
        const int note = key_ < 44 ? 44 : key_ > 108 ? 108 : key_;
        // kLonger: the original's aftersound dies 3-4 times sooner than a grand's.
        decay_ = std::exp(-kInvRate * std::exp(-0.6f + 0.033f * float(note) - envDecay - kLonger));
        // Two-stage decay, as a grand's: a prompt drop (2 dB at C2, 13 at C4, 8 at C6) then the slow aftersound.
        const int kk = key_ < 36 ? 36 : key_ > 84 ? 84 : key_;
        aftersound_ = std::pow(10.f, (kk <= 60 ? -2.f - 0.45f * float(kk - 36) : -12.8f + 0.2f * float(kk - 60)) / 20.f);
        prompt_ = 1.f - aftersound_;
        const float promptTime = 0.15f - 0.00375f * float(key_ < 60 ? 0 : key_ > 84 ? 24 : key_ - 60);
        promptDecay_ = std::exp(-kInvRate / promptTime);
        // The fundamental put back (the samples carry little of it); from the tenor up it dies first (the
        // grand's prompt sound: at C4 H1 falls 25 dB under H2 within a second).
        // Level against each keygroup's sample, measured against the Iowa grand: C2 0.04, C4 and up 0.6.
        const float k = float(key_ < 36 ? 36 : key_ > 60 ? 60 : key_);
        fund_ = env_ * (0.04f + 0.56f * (k - 36.f) / 24.f);
        const float fade = key_ < 40 ? 0.f : 0.2f * float(key_ - 40);   // extra decay, nepers per second
        fundDecay_ = decay_ * std::exp(-kInvRate * fade);
        sc_ = 0.f; ss_ = 0.f;
        atk_ = 0.f;
        atkRate_ = 1.f - std::exp(-1.f / (0.0015f * 48000.f));   // hammer contact
        bloom_ = kBloomDepth;
        knock_ = kKnock * env_ * (0.6f + 0.4f * float(std::clamp(key_, 36, 84) - 36) / 48.f);
        kl_ = kh_ = 0.f;
        seed_ = 0x2545F491u;   // every strike the same knock (a re-used voice plays as a fresh one)
        hz_ = -1.f;
    }
    // The step through the table, from the sounding pitch (slides and fine tuning follow it).
    void pitch(float hz, const int* controls) {
        hz_ = hz;
        const int k = (key_ - 60) * (key_ - 60);
        const float p10 = controls[kRandom] / 255.f;
        float l = (controls[kFine] / 255.f - 0.5f) + 0.077f * p10 * p10 * (float(k % 13) - 6.5f);
        if (key_ > 60) l += 0.000434f * (controls[kStretch] / 255.f - 0.5f) * float(k);
        l += note_for(hz) - float(root_);
        delta_ = int(65536.0f * 22050.0f * kInvRate * std::exp(0.05776226505f * l));
        se_ = 2.f * std::sin(3.14159265f * std::min(hz, 8000.f) * kInvRate);
        if (ss_ == 0.f && sc_ == 0.f) sc_ = 1.f;   // a new note: start the oscillator
    }
    int key_ = 60, root_ = 60, delta_ = 0, frac_ = 0, pos_ = 0, end_ = 0, loop_ = 1;
    float env_ = 0.f, decay_ = 0.f, f0_ = 0.f, f1_ = 0.f, g0_ = 0.f, g1_ = 0.f, ff_ = 0.f, gain_ = 0.f, hz_ = -1.f;
    float aftersound_ = 1.f, prompt_ = 0.f, promptDecay_ = 1.f, fund_ = 0.f, fundDecay_ = 0.f, sc_ = 0.f, ss_ = 0.f, se_ = 0.f, atk_ = 1.f, atkRate_ = 1.f;
    float bloom_ = 0.f, knock_ = 0.f, kl_ = 0.f, kh_ = 0.f;
    uint32_t seed_ = 0x2545F491u;
    bool struck_ = false;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    // The original's eight factory programs, 0..1: Decay, Release, Hardness, Vel>Hard, Muffle, Vel>Muff, Vel curve,
    // Stereo, Polyphony, Tune, Random, Stretch.
    struct Sound { const char* name; float p[12]; float velocity; };
    static const Sound kSounds[] = {
        {"mda Piano",     {.500f, .500f, .500f, .5f, .803f, .251f, .376f, .500f, .330f, .500f, .246f, .500f}, .79f},
        {"Plain Piano",   {.500f, .500f, .500f, .5f, .751f, .000f, .452f, .000f, .000f, .500f, .000f, .500f}, .79f},
        {"Compressed",    {.902f, .399f, .623f, .5f, 1.00f, .331f, .299f, .499f, .330f, .500f, .000f, .500f}, .79f},
        {"Dance Piano",   {.399f, .251f, 1.00f, .5f, .672f, .124f, .127f, .249f, .330f, .500f, .283f, .667f}, .79f},
        {"Concert Piano", {.648f, .500f, .500f, .5f, .298f, .602f, .550f, .850f, .356f, .500f, .339f, .660f}, .79f},
        {"Dark Piano",    {.500f, .602f, .000f, .5f, .304f, .200f, .336f, .651f, .330f, .500f, .317f, .500f}, .79f},
        {"School Piano",  {.450f, .598f, .626f, .5f, .603f, .500f, .174f, .331f, .330f, .500f, .421f, .801f}, .79f},
        {"Broken Piano",  {.050f, .957f, .500f, .5f, .299f, 1.00f, .000f, .500f, .330f, .450f, .718f, .000f}, .79f},
    };
    static constexpr int kPresets = static_cast<int>(sizeof(kSounds) / sizeof(kSounds[0]));
    static const int kParam[kCount - 1] = {0, 3, 5, 6, 9, 10, 11, 7};   // each knob's parameter (Soft pedal: none)
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
    };
    // Filled in place: the presets point into the same tables, so a copy would leave them dangling.
    static Tables t{};
    static const bool filled = [] {
        const char* const names[kCount] = {"Decay", "Velocity > hardness", "Velocity > muffle", "Velocity sense",
                                           "Fine tune", "Random tune", "Stretch tune", "Width (level trim)", "Soft pedal"};
        const char* const groups[kCount] = {"Envelope", "Velocity", "Velocity", "Velocity",
                                            "Tuning", "Tuning", "Tuning", "Output", "Output"};
        for (int i = 0; i < kCount; ++i)
            t.controls[i] = {names[i], groups[i], "", i < kCount - 1 ? to_byte(kSounds[0].p[kParam[i]]) : 0};
        for (int p = 0; p < kPresets; ++p) {
            for (int i = 0; i < kCount; ++i) t.values[p][i] = i < kCount - 1 ? to_byte(kSounds[p].p[kParam[i]]) : 0;
            t.presets[p] = {kSounds[p].name, {to_byte(kSounds[p].p[2]), to_byte(kSounds[p].p[4]), to_byte(kSounds[p].velocity)},
                            t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = [] {
        studio::FolderSynthInfo x = {
            "PIANO", {"Hardness", "Muffle (open)", "Velocity"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
            true, sizeof(Voice), alignof(Voice),
            [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        };
        x.ownsVelocity = true;  // the original's velocity to hardness, muffling and level
        x.velocityMacro = 2;
        return x;
    }();
    return i;
}

}  // namespace tw_synth_mda_piano
