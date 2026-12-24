// ORGAN adapter (synth.h says what it is). GPL-3.0-or-later.
//
// One TrackWerk voice is one reface YC with one key down: the tone generator (the nine footages), the percussion,
// the vibrato / chorus and the rotary speaker. The keys' own attack and release (2 and 3 ms) are the organ's, so the
// voice owns its note-off. Kept: vibrato / chorus and the rotary, part of the organ's sound (the rotary is stereo,
// heard here as its mid). Left out: the distortion and the reverb (held at 0): the instrument rack covers them.
//
// Engine switches (upstream/COMMIT lists the marked edits): 48 kHz, and every voice reads its own wave's const
// table instead of the one RAM mirror upstream shares between voices.
#include "synth.h"

#include <cmath>
#include <cstdint>
#include <new>

#define YC_SAMPLE_RATE_HZ 48000.0f
#define YC_WAVE_TABLE(state) yc_wavetables[(state).wave < YC_NUM_WAVE_TYPES ? (state).wave : 0]
#include "yc_engine/yc_engine.h"
#include "studio/synth_params.h"

namespace tw_synth_pico_yc {
namespace {

enum Slot { kWave, kF16, kF513, kF8, kF4, kF223, kF2, kF135, kF113, kF1, kPercOn, kPercType, kPercLength, kVibcho,
            kOctave, kVolume, kCount };
inline constexpr int kShown = 12;
inline constexpr float kTrim = 2.5f;   // first sound peaks about 0.5 at 220 Hz, 3 dB under the DX7, as its neighbours
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

const char* const kWaves[] = {"H tonewheel", "V Vox", "F Farfisa", "A Ace Tone", "Y Yamaha"};
const char* const kLevels[] = {"0", "1", "2", "3", "4", "5", "6"};
const char* const kSwitch[] = {"Off", "On"};
const char* const kHarmonic[] = {"2nd", "3rd"};
const char* const kLengths[] = {"80 ms", "210 ms", "340 ms", "470 ms", "600 ms"};
const char* const kVibchoNames[] = {"Vibrato", "Chorus"};
const char* const kOctaves[] = {"-2", "-1", "0", "+1", "+2"};
struct Def { const char* name; const char* group; int choices; const char* const* names; };
const Def kDefs[kCount] = {
    {"Wave", "Voice", 5, kWaves},
    {"16'", "Drawbars", 7, kLevels},       {"5 1/3'", "Drawbars", 7, kLevels},  {"8'", "Drawbars", 7, kLevels},
    {"4'", "Drawbars", 7, kLevels},        {"2 2/3'", "Drawbars", 7, kLevels},  {"2'", "Drawbars", 7, kLevels},
    {"1 3/5'", "Drawbars", 7, kLevels},    {"1 1/3'", "Drawbars", 7, kLevels},  {"1'", "Drawbars", 7, kLevels},
    {"Percussion", "Percussion", 2, kSwitch}, {"Perc harmonic", "Percussion", 2, kHarmonic},
    // hidden from here on
    {"Perc length", "Percussion", 5, kLengths}, {"Vibrato / chorus", "Vibrato", 2, kVibchoNames},
    {"Octave", "Voice", 5, kOctaves},      {"Volume", "Output", 0, nullptr},
};
int to_byte(int step, int choices) { return (step * 256 + 128) / choices; }
int to_step(int byte, int choices) { return byte * choices / 256; }

// Presets: wave, the nine footages, percussion (on, harmonic, length), vibrato or chorus; macros rotary, depth, swell.
struct PresetDef { const char* name; int wave; int f[9]; int perc, harm, len, vibcho; int rotary, depth; };
const PresetDef kPresetDefs[] = {
    {"Jazz Tonewheel", 0, {6, 6, 6, 0, 0, 0, 0, 0, 0}, 1, 1, 1, 1, 2, 2},
    {"Full Drawbars", 0, {6, 6, 6, 6, 6, 6, 6, 6, 6}, 0, 0, 2, 1, 3, 2},
    {"Gospel", 0, {6, 6, 6, 4, 0, 0, 0, 4, 6}, 1, 0, 2, 1, 2, 3},
    {"Ballad", 0, {0, 0, 6, 4, 0, 0, 0, 0, 0}, 0, 0, 2, 1, 2, 3},
    {"Perc Jazz", 0, {0, 0, 6, 0, 0, 0, 0, 0, 0}, 1, 1, 0, 0, 1, 0},
    {"Bright Rock", 0, {6, 6, 6, 6, 4, 4, 2, 2, 0}, 0, 0, 2, 1, 3, 1},
    {"Vox Continental", 1, {6, 0, 6, 6, 0, 6, 0, 0, 0}, 0, 0, 2, 0, 0, 2},
    {"Farfisa", 2, {0, 0, 6, 6, 0, 6, 0, 0, 0}, 0, 0, 2, 0, 0, 2},
    {"Ace Tone", 3, {6, 0, 6, 6, 0, 0, 0, 0, 0}, 0, 0, 2, 0, 0, 1},
    {"Yamaha YC", 4, {0, 0, 6, 6, 4, 6, 0, 0, 0}, 0, 0, 2, 1, 2, 2},
};
inline constexpr int kPresets = static_cast<int>(sizeof(kPresetDefs) / sizeof(kPresetDefs[0]));

class Voice final : public studio::FolderVoice {
public:
    Voice() {
        yc_engine_init(state_);
        for (int& v : last_) v = -1;
    }
    void start(float hz) override {
        if (held_) yc_tonegen_note_off(state_, static_cast<uint8_t>(key_), false);
        key_ = key_for(hz);
        held_ = true;
        strike_ = true;   // the key goes down in render(), once the engine has this patch
    }
    void release() override {
        if (held_ && !strike_) yc_tonegen_note_off(state_, static_cast<uint8_t>(key_), false);
        held_ = false;
        strike_ = false;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        for (int i = 0; i < kCount; ++i) {
            if (controls[i] == last_[i]) continue;
            last_[i] = controls[i];
            const int s = kDefs[i].choices ? to_step(controls[i], kDefs[i].choices) : 0;
            if (i >= kF16 && i <= kF1) yc_engine_set_param(state_, static_cast<uint8_t>(YC_PARAM_FOOTAGE_16 + i - kF16), s);
            else if (i == kWave) state_.wave = static_cast<uint8_t>(s);
            else if (i == kPercOn) state_.perc_on = static_cast<uint8_t>(s);
            else if (i == kPercType) state_.perc_type = static_cast<uint8_t>(s);
            else if (i == kPercLength) state_.perc_length = static_cast<uint8_t>(s);
            else if (i == kVibcho) state_.vibcho_select = static_cast<uint8_t>(s);
            else if (i == kOctave) state_.octave = static_cast<int8_t>(s - 2);
            else if (i == kVolume) yc_engine_set_param(state_, YC_PARAM_VOLUME, static_cast<uint16_t>(controls[i] / 2));
        }
        state_.rotary_speed = static_cast<uint8_t>(a >= 1.f ? 3 : a * 4.f);       // Off, Stop, Slow, Fast
        state_.vibcho_depth = static_cast<uint8_t>(b >= 1.f ? 4 : b * 5.f);       // 0..4
        const int swell = static_cast<int>(std::lround(c * 127.f));               // the expression pedal
        if (swell != state_.expression) yc_engine_set_expression(state_, static_cast<uint8_t>(swell < 0 ? 0 : swell > 127 ? 127 : swell));
        state_.distortion = 0;
        state_.reverb = 0;
        if (strike_) {
            strike_ = false;
            key_ = key_for(hz);
            bend(hz);
            yc_tonegen_note_on(state_, static_cast<uint8_t>(key_), 127);
            // Every note strikes the percussion: a TrackWerk voice is one key, so "nothing held before" is always true.
            yc_percussion_trigger(perc_, state_, static_cast<uint8_t>(key_), true);
        }
        if (std::fabs(note_for(hz) - key_) > 1.9f && held_) {   // a slide past the bender's reach: the nearer key
            yc_tonegen_note_off(state_, static_cast<uint8_t>(key_), false);
            key_ = key_for(hz);
            bend(hz);
            yc_tonegen_note_on(state_, static_cast<uint8_t>(key_), 127);
        }
        bend(hz);
        float l[24], r[24];
        while (frames > 0) {
            const int n = frames < 24 ? frames : 24;
            yc_engine_render_block(state_, rotary_, vibrato_, perc_, reverb_, l, r, static_cast<size_t>(n));
            for (int i = 0; i < n; ++i) out[i] = (l[i] + r[i]) * 0.5f * kTrim;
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
        if (b14 != bend_) { bend_ = b14; yc_engine_set_pitch_bend(state_, static_cast<uint16_t>(b14 > 16383 ? 16383 : b14)); }
    }
    yc_engine_state_t state_{};
    yc_rotary_state_t rotary_{};
    yc_vibrato_state_t vibrato_{};
    yc_percussion_state_t perc_{};
    yc_reverb_state_t reverb_{};   // held at 0 (bypassed); the engine's render takes it
    int key_ = 60;
    int bend_ = -1;
    bool held_ = false;
    bool strike_ = false;
    int last_[kCount];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

}  // namespace

const studio::FolderSynthInfo& info() {
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
    };
    static Tables t{};   // filled in place: the presets point into it
    static const bool filled = [] {
        for (int p = 0; p < kPresets; ++p) {
            const PresetDef& d = kPresetDefs[p];
            int* v = t.values[p];
            v[kWave] = to_byte(d.wave, 5);
            for (int f = 0; f < 9; ++f) v[kF16 + f] = to_byte(d.f[f], 7);
            v[kPercOn] = to_byte(d.perc, 2);
            v[kPercType] = to_byte(d.harm, 2);
            v[kPercLength] = to_byte(d.len, 5);
            v[kVibcho] = to_byte(d.vibcho, 2);
            v[kOctave] = to_byte(2, 5);
            v[kVolume] = 255;
            t.presets[p] = {d.name, {(d.rotary * 256 + 128) / 4, (d.depth * 256 + 128) / 5, 255}, v};
        }
        for (int i = 0; i < kCount; ++i)
            t.controls[i] = {kDefs[i].name, kDefs[i].group, "", t.values[0][i], kDefs[i].choices, kDefs[i].names};
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "ORGAN", {"Rotary", "Vibrato depth", "Swell"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,
    };
    return i;
}

}  // namespace tw_synth_pico_yc
