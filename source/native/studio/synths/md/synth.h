// MD MINI: the Minimoog Model D voice from Michi71's PicoVintageSynthCollection (upstream/, GPL-3.0-or-later,
// commit in upstream/COMMIT), as a TrackWerk folder synth (studio/folder_synth.h). Only the voice is used:
// its chorus, delay and reverb are left out, TrackWerk has its own. Adapter: GPL-3.0-or-later.
//
// Macros A, B, C are the panel's Cutoff, Emphasis and Contour amount; every other panel control is a knob.
// The voice runs at 48 kHz; the note's pitch is the nearest key plus the pitch wheel (12 semitones), so
// TrackWerk's slides and fine tuning follow it.
#pragma once
#include <cmath>
#include <new>
#include "studio/folder_synth.h"
#include "upstream/include/moog/moog_voice.h"
#include "upstream/include/moog/moog_presets.h"

namespace tw_synth_md {

struct Knob { int param; const char* name; const char* group; };
// Shown on TrackWerk's screens first (the oscillators' shape, detune and both contours), then the rest.
inline constexpr Knob kKnobs[] = {
    {MOOG_OSC1_WAVE, "Osc 1 wave", "Oscillators"},       {MOOG_OSC2_WAVE, "Osc 2 wave", "Oscillators"},
    {MOOG_OSC3_WAVE, "Osc 3 wave", "Oscillators"},       {MOOG_OSC2_FREQ, "Osc 2 detune", "Oscillators"},
    {MOOG_OSC3_FREQ, "Osc 3 detune", "Oscillators"},     {MOOG_NOISE_VOL, "Noise level", "Mixer"},
    {MOOG_FILT_ATTACK, "Filter attack", "Filter contour"},    {MOOG_FILT_DECAY, "Filter decay", "Filter contour"},
    {MOOG_FILT_SUSTAIN, "Filter sustain", "Filter contour"},  {MOOG_LOUD_ATTACK, "Loud attack", "Loudness contour"},
    {MOOG_LOUD_DECAY, "Loud decay", "Loudness contour"},        {MOOG_LOUD_SUSTAIN, "Loud sustain", "Loudness contour"},
    // hidden from here on
    {MOOG_OSC1_RANGE, "Osc 1 range", "Oscillators"},     {MOOG_OSC2_RANGE, "Osc 2 range", "Oscillators"},
    {MOOG_OSC3_RANGE, "Osc 3 range", "Oscillators"},     {MOOG_OSC3_CTRL, "Osc 3 keyboard", "Oscillators"},
    {MOOG_OSC1_VOL, "Osc 1 level", "Mixer"},             {MOOG_OSC1_ON, "Osc 1 on", "Mixer"},
    {MOOG_OSC2_VOL, "Osc 2 level", "Mixer"},             {MOOG_OSC2_ON, "Osc 2 on", "Mixer"},
    {MOOG_OSC3_VOL, "Osc 3 level", "Mixer"},             {MOOG_OSC3_ON, "Osc 3 on", "Mixer"},
    {MOOG_NOISE_ON, "Noise on", "Mixer"},                {MOOG_NOISE_COLOR, "Noise colour", "Mixer"},
    {MOOG_FEEDBACK_VOL, "Feedback level", "Mixer"},      {MOOG_FEEDBACK_ON, "Feedback on", "Mixer"},
    {MOOG_FILTER_MOD, "Filter modulation", "Filter"},    {MOOG_KB_CTRL_1, "Key follow 1", "Filter"},
    {MOOG_KB_CTRL_2, "Key follow 2", "Filter"},          {MOOG_DECAY_SW, "Decay switch", "Loudness contour"},
    {MOOG_TUNE, "Tune", "Controllers"},                  {MOOG_GLIDE, "Glide time", "Controllers"},
    {MOOG_GLIDE_ON, "Glide on", "Controllers"},          {MOOG_MOD_MIX, "Mod mix (osc 3 / noise)", "Controllers"},
    {MOOG_MOD_WHEEL, "Mod wheel", "Controllers"},        {MOOG_OSC_MOD, "Osc modulation", "Controllers"},
    {MOOG_VOLUME, "Volume", "Output"},                   {MOOG_DRIVE, "Mixer drive", "Output"},
    {MOOG_DRIFT, "Drift", "Output"},                     {MOOG_TONE, "Tone", "Output"},
    {MOOG_NOTE_PRIORITY, "Note priority", "Output"},     {MOOG_TRIGGER, "Trigger", "Output"},
};
inline constexpr int kCount = static_cast<int>(sizeof(kKnobs) / sizeof(kKnobs[0]));
inline constexpr int kShown = 12;
inline constexpr int kPresets = MOOG_NPROGRAMS;   // all 25 factory programs
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

inline int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

class Voice final : public studio::FolderVoice {
public:
    Voice() {
        voice_.init(48000.f);
        voice_.setParameter(MOOG_A440, 0.f);
        voice_.setParameter(MOOG_TRANSPOSE, moogParamFromStep(2, 5));   // no octave shift: TrackWerk plays the notes
        voice_.setParameter(MOOG_BEND_RANGE, moogParamFromStep(12, 13));
        for (int& v : last_) v = -1;
    }
    void start(float hz) override {
        voice_.allNotesOff();
        voice_.resetContours();
        released_ = false;
        key_ = key_for(hz);
        voice_.noteOn(key_);
        bend(hz);
    }
    void release() override {   // both contours fall: at Decay with the Decay switch on, else at once
        voice_.allNotesOff();
        released_ = true;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        set(kCount, MOOG_CUTOFF, a);
        set(kCount + 1, MOOG_EMPHASIS, b);
        set(kCount + 2, MOOG_CONTOUR_AMT, c);
        for (int i = 0; i < kCount; ++i)
            if (controls[i] != last_[i]) {
                last_[i] = controls[i];
                voice_.setParameter(kKnobs[i].param, controls[i] / 255.f);
            }
        // A slide past the wheel's reach moves to the nearer key, as a player would.
        const float note = note_for(hz);
        if (!released_ && std::fabs(note - key_) > 11.f) {
            const int old = key_;
            key_ = key_for(hz);
            voice_.noteOn(key_);
            voice_.noteOff(old);
        }
        bend(hz);
        voice_.process(out, frames);
    }

private:
    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }
    static int key_for(float hz) {
        const int k = static_cast<int>(std::lround(note_for(hz)));
        return k < 0 ? 0 : k > 127 ? 127 : k;
    }
    void bend(float hz) {
        float b = (note_for(hz) - key_) / 12.f;
        voice_.setPitchBend(b < -1.f ? -1.f : b > 1.f ? 1.f : b);
    }
    void set(int slot, int param, float v) {
        const int byte = to_byte(v);
        if (byte != last_[slot]) { last_[slot] = byte; voice_.setParameter(param, byte / 255.f); }
    }
    MoogVoice voice_;
    int key_ = 60;
    bool released_ = false;
    int last_[kCount + 3];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    static const char* const kSwitch[] = {"Off", "On"};
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
        char names[kPresets][16];
    };
    // Filled in place: the presets point into the same tables, so a copy would leave them dangling.
    static Tables t{};
    static const bool filled = [] {
        for (int i = 0; i < kCount; ++i) {
            const MoogParamDesc& d = kMoogParams[kKnobs[i].param];
            const bool sw = d.type == MOOG_T_SWITCH, rotary = d.type == MOOG_T_ENUM;
            t.controls[i] = {kKnobs[i].name, kKnobs[i].group, "", to_byte(moogPrograms[0].param[kKnobs[i].param]),
                             sw ? 2 : rotary ? d.steps : 0, sw ? kSwitch : rotary ? d.labels : nullptr};
        }
        for (int p = 0; p < kPresets; ++p) {
            const MoogProgram& prog = moogPrograms[p];
            for (int i = 0; i < kCount; ++i) t.values[p][i] = to_byte(prog.param[kKnobs[i].param]);
            for (int k = 0; k < 15 && prog.name[k]; ++k) t.names[p][k] = prog.name[k];
            t.presets[p] = {t.names[p], {to_byte(prog.param[MOOG_CUTOFF]), to_byte(prog.param[MOOG_EMPHASIS]),
                                         to_byte(prog.param[MOOG_CONTOUR_AMT])}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "MD MINI", {"Cutoff", "Emphasis", "Contour"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true, false, nullptr, false, false, -1, nullptr, nullptr, true,   // monophonic
    };
    return i;
}

}  // namespace tw_synth_md
