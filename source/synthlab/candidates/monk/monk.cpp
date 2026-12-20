// MONK's voice (synth.h): MonkSynth's engine (upstream/synth.c and voice.c) without its delay. GPL-3.0-or-later.
//
// The parameters reach the engine as ChooChooTracker's MonkSynthVoice::configure sets them (same scaling: ADSR 0..5 s,
// detune 0..50 cents, spread 0..0.5, 1..10 singers), and only when they change, so a vowel or a pitch ramp isn't
// restarted every block. The output is monk_synth_process's pipeline (singers summed, the unison gain, the pitch
// compensation times CC7 times Level) with the delay taken out: at delay mix 0 MonkSynth's delay returns its input,
// so this is the engine's own dry sound, bit for bit.
#include "synth.h"

#include <cmath>
#include <cstring>
#include <new>

#include "upstream/synth_internal.h"

namespace tw_synth_monk {
namespace {

enum K { kVowel, kVoice, kBreath, kGlide, kVibrato, kVibRate, kSingers, kDetune, kSpread,
         kAttack, kDecay, kSustain, kRelease, kLevel, kCount };
constexpr int kShown = kSpread + 1;
constexpr int kPresets = 11;

float mix(int byte, float macro) {
    const float v = byte / 255.f + (macro - 0.5f);
    return v < 0.f ? 0.f : v > 1.f ? 1.f : v;
}
float unit(int byte) { return byte < 0 ? 0.f : byte > 255 ? 1.f : byte / 255.f; }
int singers(int byte) { const int n = 1 + byte * 10 / 256; return n < 1 ? 1 : n > 10 ? 10 : n; }

class Voice final : public studio::FolderVoice {
public:
    // The engine is 1.8 MB (ten singers, each with its tables): made here, when the model is picked, never per note.
    Voice() : s_(monk_synth_new(48000.f)) {
        if (s_) monk_synth_set_delay_mix(s_, 0.f);   // the Rabten default is 0.8; the delay is never run here anyway
    }
    ~Voice() override { monk_synth_free(s_); }
    void start(float) override { pending_ = true; }
    void release() override {
        if (s_) for (auto& v : s_->voices) monk_voice_note_off(&v);
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* k) override {
        if (!s_) {
            for (int i = 0; i < frames; ++i) out[i] = 0.f;
            return;
        }
        configure(hz, a, b, c, k);
        if (pending_) strike();
        while (frames > 0) {
            const int n = frames < MONK_MAX_BUF ? frames : MONK_MAX_BUF;
            dry(out, n);
            out += n;
            frames -= n;
        }
    }

private:
    float detuned(int i) const {
        const int n = s_->unison_count;
        const float offset = n > 1 ? s_->unison_detune * (2.f * i / (n - 1) - 1.f) : 0.f;
        return hz_ * std::pow(2.f, offset / 1200.f);
    }
    void configure(float hz, float a, float b, float c, const int* k) {
        MonkSynthEngine* s = s_;
        hz = hz >= 8.f && hz <= 20000.f ? hz : 440.f;   // also NaN
        const bool first = !configured_;
        const bool glideChanged = first || k[kGlide] != last_[kGlide];
        monk_synth_set_glide(s, unit(k[kGlide]));
        if (first || k[kSingers] != last_[kSingers]) monk_synth_set_unison(s, singers(k[kSingers]));
        if (first || k[kDetune] != last_[kDetune]) monk_synth_set_unison_detune(s, unit(k[kDetune]) * 50.f);
        monk_synth_set_voice(s, mix(k[kVoice], b));
        monk_synth_set_unison_voice_spread(s, unit(k[kSpread]) * 0.5f);
        const float vowel = mix(k[kVowel], a);
        if (first || vowel != vowel_ || glideChanged) monk_synth_set_vowel(s, vowel);
        vowel_ = vowel;
        monk_synth_set_aspiration(s, unit(k[kBreath]));
        monk_synth_set_vibrato(s, mix(k[kVibrato], c));
        monk_synth_set_vibrato_rate(s, unit(k[kVibRate]));
        monk_synth_set_attack(s, unit(k[kAttack]) * 5.f);
        monk_synth_set_decay(s, unit(k[kDecay]) * 5.f);
        monk_synth_set_sustain(s, unit(k[kSustain]));
        monk_synth_set_release(s, unit(k[kRelease]) * 5.f);
        monk_synth_set_level(s, unit(k[kLevel]));
        s->last_base_hz = hz;
        if (first || hz != hz_ || glideChanged || k[kSingers] != last_[kSingers] || k[kDetune] != last_[kDetune]) {
            hz_ = hz;
            for (int n = 0; n < s->unison_count; ++n) monk_voice_set_pitch_target(&s->voices[n], detuned(n));
        }
        for (int i = 0; i < kCount; ++i) last_[i] = k[i];
        configured_ = true;
    }
    // ChooChooTracker's noteOn: every singer starts (or glides on, if it still sings) at its detuned pitch.
    void strike() {
        pending_ = false;
        const int count = s_->unison_count;
        for (int n = 0; n < count; ++n) {
            MonkVoice& v = s_->voices[n];
            const bool idle = !monk_voice_is_active(&v);
            const float f = detuned(n);
            monk_voice_note_on(&v, f, 1.f);
            monk_voice_set_pitch_target(&v, f);
            // An idle singer fires its first grain at once; all of them on one sample add up to a burst of about
            // sqrt(singers) x the chant's level. Singer n starts n/count of a pitch period later instead (only here,
            // the engine is untouched); from the second grain on each runs at its own period, as in MonkSynth.
            if (idle && n > 0) {
                const float period = 48000.f / f;
                v.grain_dirty = false;
                v.overlap_offset = static_cast<uint32_t>(period * static_cast<float>(count - n) / count);
            }
        }
    }
    // synth.c's process_chunk without the delay (whose output at mix 0 is its input).
    void dry(float* out, int n) {
        MonkSynthEngine* s = s_;
        std::memset(s->scratch_mono, 0, n * sizeof(float));
        for (int v = 0; v < MONK_MAX_UNISON; v++) {
            if (v >= s->unison_count && !monk_voice_is_active(&s->voices[v])) continue;
            std::memset(s->scratch_voice, 0, n * sizeof(float));
            monk_voice_process(&s->voices[v], s->scratch_voice, static_cast<uint32_t>(n));
            for (int i = 0; i < n; i++) s->scratch_mono[i] += s->scratch_voice[i];
        }
        const float g = s->gain_coeff;
        for (int i = 0; i < n; i++) {
            s->current_voice_gain += g * (s->target_voice_gain - s->current_voice_gain);
            s->scratch_mono[i] *= s->current_voice_gain;
        }
        const float target = monk_voice_amplitude(&s->voices[0]) * s->cc_volume * s->level;
        if (s->current_out_gain < 0.f) s->current_out_gain = target;
        for (int i = 0; i < n; i++) {
            s->current_out_gain += g * (target - s->current_out_gain);
            out[i] = s->scratch_mono[i] * s->current_out_gain * kTrim;
        }
    }

    static constexpr float kTrim = 1.f;   // MonkSynth's own level (CC7 at its default, Level 100 %)
    MonkSynthEngine* s_;
    int last_[kCount] = {};
    float hz_ = 0.f, vowel_ = -1.f;
    bool configured_ = false, pending_ = false;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

}  // namespace

const studio::FolderSynthInfo& info() {
    static const char* const kCounts[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10"};
    static const studio::FolderControl kControls[kCount] = {
        {"Vowel", "Voice", "", 128},          // a e i o u
        {"Voice", "Voice", "", 128},          // the singer's character
        {"Breath", "Voice", "%", 128},        // aspiration noise, 0.5 as MonkSynth
        {"Glide", "Pitch", "", 128},          // pitch and vowel ramps: 10 ticks of 10 ms, longer above the centre
        {"Vib depth", "Pitch", "%", 0},
        {"Vib rate", "Pitch", "%", 128},
        {"Singers", "Unison", "", 0, 10, kCounts},
        {"Detune", "Unison", "ct", 0},        // 0..50 cents, spread -detune .. +detune
        {"Spread", "Unison", "", 0},          // 0..0.5: the character spread across the singers
        {"Attack", "Envelope", "s", 0},       // 0..5 s; all four at rest: MonkSynth's instant on and off
        {"Decay", "Envelope", "s", 0},
        {"Sustain", "Envelope", "%", 255},
        {"Release", "Envelope", "s", 0},
        {"Level", "Output", "%", 255},
    };
    // Singers: choice bytes (n*256+128)/10 for 1..10 singers
    constexpr int S1 = 12, S3 = 64, S5 = 140, S7 = 192, S10 = 243;
    //                                       Vow Voi Brt Gld Vib VRt Sng Det Spr  A  D   S   R  Lvl
    static const int kValues[kPresets][kCount] = {
        {128, 128, 128, 128, 0, 128, S1, 0, 0, 0, 0, 255, 0, 255},       // Rabten (MonkSynth's default)
        {128, 0, 128, 102, 0, 128, S1, 0, 0, 0, 0, 255, 0, 255},         // Dorje
        {128, 191, 128, 128, 0, 128, S1, 0, 0, 0, 0, 255, 0, 255},       // Jamyang
        {128, 64, 128, 204, 0, 128, S1, 0, 0, 0, 0, 255, 0, 255},        // Ngawang
        {128, 255, 128, 255, 0, 128, S1, 0, 0, 0, 0, 255, 0, 255},       // Tinley
        {128, 100, 128, 128, 40, 100, S10, 77, 102, 0, 0, 255, 0, 255},  // Chant Ten: ten singers, 15 cents, spread 0.2
        {200, 30, 90, 128, 30, 90, S7, 51, 77, 0, 0, 255, 0, 255},       // Low Drone
        {64, 170, 160, 128, 60, 150, S5, 41, 128, 0, 0, 255, 0, 255},    // Choir Ah
        {230, 128, 220, 128, 0, 128, S3, 26, 51, 0, 0, 255, 0, 255},     // Breathy Oo
        {128, 128, 128, 160, 120, 180, S1, 0, 0, 0, 0, 255, 0, 255},     // Vibrato Monk
        {100, 128, 128, 128, 30, 120, S5, 51, 77, 60, 0, 255, 60, 255},  // Swell: its own attack and release
    };
    static const studio::FolderPreset kPresetTable[kPresets] = {
        {"Rabten", {128, 128, 128}, kValues[0]},     {"Dorje", {128, 128, 128}, kValues[1]},
        {"Jamyang", {128, 128, 128}, kValues[2]},    {"Ngawang", {128, 128, 128}, kValues[3]},
        {"Tinley", {128, 128, 128}, kValues[4]},     {"Chant Ten", {128, 128, 128}, kValues[5]},
        {"Low Drone", {128, 128, 128}, kValues[6]},  {"Choir Ah", {128, 128, 128}, kValues[7]},
        {"Breathy Oo", {128, 128, 128}, kValues[8]}, {"Vibrato Monk", {128, 128, 128}, kValues[9]},
        {"Swell", {128, 128, 128}, kValues[10]},
    };
    static const studio::FolderSynthInfo i = [] {
        studio::FolderSynthInfo s = {
            "MONK", {"Vowel", "Voice", "Vibrato"}, 3, kControls, kCount, kShown, kPresetTable, kPresets,
            false, sizeof(Voice), alignof(Voice),
            [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        };
        s.ownsRelease = true;   // the note-off releases the singers; their grains drain, then silence
        return s;
    }();
    return i;
}

}  // namespace tw_synth_monk
