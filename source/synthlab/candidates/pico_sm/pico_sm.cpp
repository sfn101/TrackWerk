// SOLINA adapter (synth.h says what it is). GPL-3.0-or-later.
//
// One TrackWerk voice is one Solina with one key down: the divider chain, that key's gate and sustain circuit, the
// register filters of its keyboard group, the bass circuit and the ensemble. The Solina has its own release (the
// SUSTAIN control), so the voice owns its note-off. The ensemble is the Solina's sound, so it stays (a switch); the
// Behringer phaser is left out (SM_NO_PHASER, synth.cmake): the instrument rack's phaser does it.
#include "synth.h"

#include <cmath>
#include <new>

#include "solina/solina.h"
#include "studio/synth_params.h"

namespace tw_synth_pico_sm {
namespace {

struct Knob { int param; const char* name; const char* group; };
inline constexpr Knob kKnobs[] = {
    {SOLINA_CONTRABASS, "Contrabass 16'", "Registers"}, {SOLINA_CELLO, "Cello 8'", "Registers"},
    {SOLINA_VIOLA, "Viola 8'", "Registers"},            {SOLINA_VIOLIN, "Violin 4'", "Registers"},
    {SOLINA_TRUMPET, "Trumpet 8'", "Registers"},        {SOLINA_HORN, "Horn 4'", "Registers"},
    {SOLINA_BASS_VOLUME, "Bass volume", "Registers"},   {SOLINA_ENSEMBLE, "Ensemble", "Ensemble"},
    {SOLINA_TREMOLO_RATE, "Tremolo rate", "Ensemble"},  {SOLINA_TREMOLO_DEPTH, "Tremolo depth", "Ensemble"},
    {SOLINA_CHORUS_RATE, "Chorus rate", "Ensemble"},    {SOLINA_ENSEMBLE_TONE, "Ensemble tone", "Ensemble"},
    // hidden from here on: the output and the voicing trimmers (component values in the original)
    {SOLINA_VOLUME, "Volume", "Output"},                {SOLINA_TUNE, "Tune", "Output"},
    {SOLINA_TONE_LOWPASS, "Tone low-pass", "Voicing"},  {SOLINA_TONE_HIGHPASS, "Tone high-pass", "Voicing"},
    {SOLINA_TONE_SHELF, "Tone shelf", "Voicing"},       {SOLINA_FORMANT, "Formant", "Voicing"},
    {SOLINA_SHAPER, "Shaper", "Voicing"},
};
inline constexpr int kCount = static_cast<int>(sizeof(kKnobs) / sizeof(kKnobs[0]));
inline constexpr int kShown = 12;
inline constexpr int kMacroParam[3] = {SOLINA_CRESCENDO, SOLINA_SUSTAIN, SOLINA_CHORUS_DEPTH};
inline constexpr int kPresets = SOLINA_NPROGRAMS;
// One key of the Solina is quiet: its output stage is scaled for a keyboard full of them (0.115). A TrackWerk voice
// is one key, so it is brought up to its neighbours' level here (Violin at 220 Hz peaks near DCO POLY's).
inline constexpr float kTrim = 28.f;   // first sound peaks about 0.5 at 220 Hz, 3 dB under the DX7, as its neighbours
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

bool is_switch(int param) { return param <= SOLINA_HORN || param == SOLINA_ENSEMBLE; }
int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }
// A switch knob reads Off / On by halves (choices 2); the engine wants 0 or 1.
float to_value(int param, int byte) { return is_switch(param) ? (byte >= 128 ? 1.f : 0.f) : byte / 255.f; }

class Voice final : public studio::FolderVoice {
public:
    Voice() {
        solina_.setSampleRate(48000.f);
        solina_.setParameter(SOLINA_PHASER, 0.f);
        for (int& v : last_) v = -1;
    }
    void start(float hz) override {
        solina_.stopVoices();   // the last key releases (its sustain circuit rings on); the new one starts
        key_ = key_for(hz);
        strike_ = true;   // the key goes down in render(), once the engine has this patch
    }
    void release() override {
        solina_.stopVoices();
        strike_ = false;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        const float macro[3] = {a, b, c};
        for (int m = 0; m < 3; ++m) {
            const int byte = to_byte(macro[m]);
            if (byte != last_[kCount + m]) { last_[kCount + m] = byte; solina_.setParameter(kMacroParam[m], byte / 255.f); }
        }
        for (int i = 0; i < kCount; ++i)
            if (controls[i] != last_[i]) {
                last_[i] = controls[i];
                solina_.setParameter(kKnobs[i].param, to_value(kKnobs[i].param, controls[i]));
            }
        if (strike_) {
            strike_ = false;
            key_ = key_for(hz);
            solina_.noteOn(key_, 100);
        }
        // The bender reaches 2 semitones; a slide past it moves to the nearer key, as a player would.
        if (std::fabs(note_for(hz) - key_) > 1.9f) {
            const int old = key_;
            key_ = key_for(hz);
            solina_.noteOn(key_, 100);
            solina_.noteOff(old);
        }
        bend(hz);
        float l[SOLINA_BLOCK], r[SOLINA_BLOCK];
        while (frames > 0) {
            const int n = frames < SOLINA_BLOCK ? frames : SOLINA_BLOCK;
            solina_.processFloat(l, r, n);
            for (int i = 0; i < n; ++i) out[i] = (l[i] + r[i]) * 0.5f * kTrim;   // mid: the original is mono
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
        float semis = note_for(hz) - key_;
        semis = semis < -2.f ? -2.f : semis > 2.f ? 2.f : semis;
        const int b14 = static_cast<int>(std::lround(8192.f + semis * 4096.f));
        if (b14 != bend_) { bend_ = b14; solina_.setPitchBend(b14 > 16383 ? 16383 : b14); }
    }
    Solina solina_;
    int key_ = 60;
    bool strike_ = false;
    int bend_ = -1;
    int last_[kCount + 3];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

}  // namespace

const studio::FolderSynthInfo& info() {
    static const char* const kSwitch[] = {"Off", "On"};
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
    };
    static Tables t{};   // filled in place: the presets point into it
    static const bool filled = [] {
        const SolinaProgram& first = solinaPrograms[0];
        for (int i = 0; i < kCount; ++i) {
            const int p = kKnobs[i].param;
            t.controls[i] = {kKnobs[i].name, kKnobs[i].group, "", to_byte(first.param[p]), is_switch(p) ? 2 : 0,
                             is_switch(p) ? kSwitch : nullptr};
        }
        for (int p = 0; p < kPresets; ++p) {
            const SolinaProgram& prog = solinaPrograms[p];
            for (int i = 0; i < kCount; ++i) t.values[p][i] = to_byte(prog.param[kKnobs[i].param]);
            t.presets[p] = {prog.name, {to_byte(prog.param[kMacroParam[0]]), to_byte(prog.param[kMacroParam[1]]),
                                        to_byte(prog.param[kMacroParam[2]])}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "SOLINA", {"Crescendo", "Sustain", "Chorus depth"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,
    };
    return i;
}

}  // namespace tw_synth_pico_sm
