// D500: Michi71's Donald D500, a ROM-free LA synth in the D-50's manner (upstream/, AGPL-3.0-or-later, v0.6.3,
// commit in upstream/COMMIT), as a TrackWerk folder synth (studio/folder_synth.h). Only its sound engine: no JUCE,
// no output effects (chorus, EQ, reverb, 80s DAC, echo: TrackWerk's instrument side). Adapter: GPL-3.0-or-later;
// params.h is a port of the plugin's parameters and keeps their AGPL-3.0-or-later.
//
// A patch is two tones (Upper, Lower; key mode Whole, Dual or Split), each two partials joined by one of seven
// structures: a band-limited synth wave (saw, square with PWM, sine) or a short PCM sample, ring modulation between
// them, a resonant filter and five-stage envelopes. The samples and the 100 factory patches are not compiled in:
// make-data.py writes them to Sounds/Built-in/d500-data.bin and data.cpp reads them; without the file notes are silent.
//
// Patch picks a factory patch; the other knobs change it, and their first value (or the centre of an offset) keeps
// it as stored:
//   macro A  Cutoff    every TVF's cutoff, +-4 octaves
//   macro B  Envelope  every TVA and TVF envelope time, 1/8 to 8 times
//   macro C  Balance   the partial balance of both tones, P1 <-> P2
// The voice runs at 96 kHz (the plugin's 2x oversampling) into its half-band decimator. The note's key is the
// nearest one; a slide or fine tune reaches every partial through the engine's tuning, so TrackWerk's slides follow.
#pragma once
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
#include "big.h"
#include "data.h"
#include "studio/folder_synth.h"
#include "upstream/include/la/resampler.h"

namespace tw_synth_d500 {

enum Control { kPatch, kStructure, kP1Sample, kP2Sample, kP1Wave, kP2Wave, kResonance, kRelease,
               kKeyMode, kToneBalance, kDetune, kGlide, kCount };
inline constexpr int kShown = 8;
inline constexpr int kChunk = 64;
inline constexpr float kRate = 48000.f;

inline float unit(int byte) { return static_cast<float>(byte) / 255.f; }
inline float centred(int byte) { return (static_cast<float>(byte) - 128.f) / 127.f; }   // -1..1, 128 = 0
inline int choice(int byte, int n) { return byte * n / 256; }
inline float centred(float macro) { return centred(static_cast<int>(std::lround(macro * 255.f))); }

class Voice final : public studio::FolderVoice {
public:
    Voice() { voice_.prepare(2.f * kRate); }
    void start(float hz) override {
        key_ = static_cast<int>(std::lround(note_for(hz)));
        key_ = key_ < 0 ? 0 : key_ > 127 ? 127 : key_;
        pending_ = true;
    }
    void set_extra(const uint8_t* ext) override { ext_ = ext; }
    void release() override { voice_.note_off(); }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        const Data& d = data();
        if (pending_) {
            pending_ = false;
            if (d.patchCount > 0) {
                patch_ = d.patches[choice(controls[kPatch], d.patchCount)];
                shape(patch_, a, b, c, controls, d.bank.size());
                apply_ext(patch_, ext_, d.bank.size());   // the settings past the 48 slots (big.h) win over the knobs
                gain_ = la::curves::db_to_gain(patch_.level_db) * kVoiceGain;
                // Glide starts from the last note this voice played.
                const float from = last_key_ >= 0 && patch_.spec.portamento ? static_cast<float>(last_key_)
                                                                             : static_cast<float>(key_);
                ++notes_;
                if (voice_.active())   // the engine's 3 ms fade, then the new note
                    voice_.steal(&patch_.spec, key_, kVelocity, from, kFreePhase, notes_ * 2654435761u, notes_, &d.bank);
                else
                    voice_.note_on(patch_.spec, key_, kVelocity, from, kFreePhase, notes_ * 2654435761u, notes_, &d.bank);
                last_key_ = key_;
            }
        }
        ctl_.tune_cents = (note_for(hz) - static_cast<float>(key_)) * 100.f;
        for (int done = 0; done < frames; done += kChunk) {
            const int n = frames - done < kChunk ? frames - done : kChunk;
            float* o = out + done;
            if (!voice_.active()) {
                for (int i = 0; i < n; ++i) o[i] = 0.f;
                continue;
            }
            for (int i = 0; i < 2 * n; ++i) buf_[i] = 0.f;
            voice_.render_add(buf_, 2 * n, ctl_);
            decimator_.process(buf_, o, n);
            for (int i = 0; i < n; ++i) {   // the engine's DC blocker after the voice sum
                const float x = o[i] * gain_;
                dc_y_ = x - dc_x_ + kDcR * dc_y_;
                dc_x_ = x;
                o[i] = dc_y_;
            }
        }
    }

private:
    static constexpr float kVoiceGain = 0.25f;   // the engine's, for four partials in a voice
    static constexpr float kVelocity = 100.f / 127.f;
    static constexpr float kDcR = 0.99934573f;   // exp(-2 pi 5 Hz / 48 kHz): la::Engine's 5 Hz DC blocker
    static constexpr std::array<std::array<float, la::kNumLfos>, 2> kFreePhase{};

    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }

    // The knobs and macros over the stored patch.
    static void shape(Patch& p, float a, float b, float c, const int* k, int samples) {
        const float cutoffOct = 4.f * centred(a), timeScale = std::exp2(-3.f * centred(b)), balance = centred(c);
        const float reso = centred(k[kResonance]), release = std::exp2(3.f * centred(k[kRelease]));
        if (const int m = choice(k[kKeyMode], 4)) p.spec.key_mode = static_cast<la::KeyMode>(m - 1);
        if (k[kToneBalance] != 128) p.spec.tone_balance = clamp01(p.spec.tone_balance + .5f * centred(k[kToneBalance]));
        if (const int g = choice(k[kGlide], 3)) p.spec.portamento = g == 2;
        for (la::ToneSpec& t : p.spec.tone) {
            if (const int s = choice(k[kStructure], 8)) t.structure = s;
            if (balance != 0.f) t.balance = clamp01(t.balance + .5f * balance);
            t.partial[1].fine_cents += 50.f * centred(k[kDetune]);
            for (int pi = 0; pi < 2; ++pi) {
                la::PartialSpec& ps = t.partial[pi];
                if (const int s = choice(k[pi ? kP2Sample : kP1Sample], samples + 1)) ps.sample = s - 1;
                if (const int w = choice(k[pi ? kP2Wave : kP1Wave], 4)) ps.waveform = static_cast<la::Waveform>(w - 1);
                if (cutoffOct != 0.f) ps.tvf.cutoff_hz = std::fmin(20000.f, ps.tvf.cutoff_hz * std::exp2(cutoffOct));
                if (reso != 0.f) ps.tvf.q = std::fmax(.5f, ps.tvf.q * std::exp2(2.f * reso));
                for (float& tm : ps.tva.time) tm *= timeScale;
                for (float& tm : ps.tvf.env.time) tm *= timeScale;
                ps.tva.time[4] *= release;
                ps.tvf.env.time[4] *= release;
            }
        }
    }
    static float clamp01(float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; }

    la::Voice voice_;
    la::HalfbandDecimator decimator_;
    la::Controllers ctl_;
    Patch patch_;
    float buf_[2 * kChunk] = {};
    float gain_ = 0.f, dc_x_ = 0.f, dc_y_ = 0.f;
    int key_ = 60, last_key_ = -1;
    uint32_t notes_ = 0;
    bool pending_ = false;
    const uint8_t* ext_ = nullptr;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    (void)entries();   // built here, on the UI thread, before any note reads it on the audio thread
    const Data& d = data();   // the first call, at the synth list's making: off the audio thread
    static const char* const kNoData[] = {"(no data)"};
    static const char* const kStructures[] = {"Stored", "1 S+S", "2 S*S", "3 P+S", "4 P*S", "5 S*P", "6 P+P", "7 P*P"};
    static const char* const kWaves[] = {"Stored", "Saw", "Square", "Sine"};
    static const char* const kKeyModes[] = {"Stored", "Whole", "Dual", "Split"};
    static const char* const kGlides[] = {"Stored", "Off", "On"};
    const int patches = d.patchCount > 0 ? d.patchCount : 1;
    const int samples = d.bank.size() + 1;
    auto pick = [](int i, int n) { return (i * 256 + 128) / n; };
    static const studio::FolderControl kControls[kCount] = {
        {"Patch", "Patch", "", pick(0, patches), patches, d.patchCount > 0 ? d.namePtrs : kNoData, 0, true},
        {"Structure", "Tones", "", 0, 8, kStructures},
        {"P1 sample", "Partials", "", 0, samples, d.sampleNames},
        {"P2 sample", "Partials", "", 0, samples, d.sampleNames},
        {"P1 wave", "Partials", "", 0, 4, kWaves},
        {"P2 wave", "Partials", "", 0, 4, kWaves},
        {"Resonance", "TVF", "", 128},
        {"Release", "TVA", "", 128},
        // hidden from here on
        {"Key mode", "Tones", "", 0, 4, kKeyModes},
        {"Tone balance", "Tones", "", 128},
        {"P2 detune", "Partials", "", 128},
        {"Glide", "Tones", "", 0, 3, kGlides},
    };
    // All 101 patches of the data file: sixteen that show the LA sound first, then the rest in order. The count is
    // fixed, so a song's sound number stays valid on a machine without the data file.
    static constexpr int kFirst = 16, kPresets = 101;
    static const char* const kNamed[kFirst] = {
        "Digital Brass 80s", "Glass EP", "LA Strings", "Crystal Canopy", "Fingered LA Bass", "Ring Bells",
        "Digital Pluck", "Choir Aah", "Synth Brass Stab", "Glass Horizon", "Ring Lead", "Orchestra Hit 80s",
        "Kalimba Drops", "Sweep Pad", "Square Lead", "Bass / Piano Split"};
    struct Tables {
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
        char numbers[kPresets][12];
    };
    // Filled in place: the presets point into the same tables, so a copy would leave them dangling.
    static Tables t{};
    static const bool filled = [&] {
        int favourites[kFirst], order[kPresets];
        for (int p = 0; p < kFirst; ++p) {
            favourites[p] = p;
            for (int i = 0; i < d.patchCount && i < kPresets; ++i)
                if (std::strcmp(d.names[i], kNamed[p]) == 0) favourites[p] = i;
        }
        studio::favourites_first(favourites, order);
        for (int p = 0; p < kPresets; ++p) {
            const int at = order[p] < patches ? order[p] : 0;
            std::snprintf(t.numbers[p], sizeof(t.numbers[p]), "Patch %d", p + 1);
            for (int i = 0; i < kCount; ++i) t.values[p][i] = kControls[i].def;
            t.values[p][kPatch] = pick(at, patches);
            t.presets[p] = {p < kFirst ? kNamed[p] : order[p] < d.patchCount ? d.names[order[p]] : t.numbers[p],
                            {128, 128, 128}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "D500", {"Cutoff", "Envelope", "Balance"}, 3, kControls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,   // ownsRelease: the TVA's own release ends the note
        false, nullptr, false, false, -1, nullptr,   // no rom, mono, host velocity, fixed names
        []() -> const char* { return data().patchCount ? nullptr : "NEEDS D500 DATA: SEE THE MANUAL"; },
    };
    return i;
}

}  // namespace tw_synth_d500
