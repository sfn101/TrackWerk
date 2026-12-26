// PICO D5: the Roland D-50 engine from Michi71's PicoVintageSynthCollection (upstream/, GPL-3.0-or-later, commit in
// upstream/COMMIT), a native re-implementation of the D-50's LA synthesis over its own PCM, as a TrackWerk folder
// synth (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// It plays only from the user's own D-50 ROMs in ROMS\D5\ (rom.cpp, specs/rom-files.md); until they load it is
// silent and the Lab says which files are missing. Each SysEx dump or card image there is a bank of 64 patches, by
// name as on the D-50's display (11 Fantasia...): PND50-00.syx is A, the others B, C... as they arrive; without any,
// upstream's 8 hand-built patches are A. The Bank knob picks one; banks are added at once, never replaced.
// One note at a time per voice: upstream's d5::Patch (two tones, 24 slots and the reverb, 164 KB) is too big for a
// voice, so the voice runs the same two d5::Tone objects with 2 slots each, the Lower tone 128 samples behind the
// Upper as d5::Patch does, and the same tone balance, output-mode mix, reverb and soft clip. Each patch's EQ, chorus
// and reverb play as stored (upstream's reverb, as the creator plays it; a card's own reverb types 17-32 play the
// card's programs, chip_reverb.h); the Effects knob Off leaves
// chorus and reverb out. Stereo out, as the hardware's two jacks (FolderSynthInfo::stereo).
//   macro A  Cutoff     every synth partial's TVF cutoff, ±0.5 (centre = as stored)
//   macro B  Resonance  every synth partial's TVF resonance, ±0.5 (centre = as stored)
//   macro C  Velocity   the note's velocity, 1..127
// The engine runs at the D-50's 32 kHz, resampled to 48 kHz linearly. Pitch: the note's fraction goes into the master
// tune at the strike, slides into the bender (±12 semitones; past 11 the voice re-keys).
#pragma once
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
#include "sample-interp.h"
#include "studio/folder_synth.h"
#include "rom.h"
#include "big.h"
#include "chip_reverb.h"

namespace tw_synth_pico_d5 {

// Two tones of 2 slots each: one note, and its release under the next.
class Engine {
public:
    // `reverb`: a card's own reverb program (94 words), or nullptr: upstream's own reverb, as in the creator's engine.
    void play(const d5::PatchSpec& spec, const uint16_t* reverb) {
        spec_ = spec;
        upper_.configure(spec.upper, 32000.f);
        lower_.configure(spec.lower, 32000.f);
        upper_.set_voice_limit(2);
        lower_.set_voice_limit(2);
        card_ = reverb != nullptr;
        if (card_) { chip_.program(reverb); chip_.set_balance(spec.reverb.balance); }
        else reverb_.configure(spec.reverb, 32000.f);
        pending_ = -1;
        key_ = -1;
    }
    // New macros on the same patch: heard from the next note (a voice copies its spec at the strike).
    void retune(const d5::PatchSpec& spec) {
        reverb_.set_balance(spec.reverb.balance);
        chip_.set_balance(spec.reverb.balance);   // the type only changes with the patch
        spec_ = spec;
        upper_.reconfigure(spec.upper);
        lower_.reconfigure(spec.lower);
    }
    void strike(int note, float velocity, float cents = 0.f) {
        release();
        upper_.set_master_cents(spec_.upper.voice.master_cents + cents);
        lower_.set_master_cents(spec_.lower.voice.master_cents + cents);
        upper_.set_bend_semis(0.f);
        lower_.set_bend_semis(0.f);
        key_ = note;
        vel_ = velocity;
        reverb_.note_activity();   // the reverse gates time themselves from the note
        const bool upperSide = spec_.key_mode != d5::KeyMode::kSplit || note >= spec_.split_point;
        if (spec_.key_mode == d5::KeyMode::kDual) { upper_.note_on(note, velocity); pending_ = 128; }
        else if (upperSide) upper_.note_on(note, velocity);
        else pending_ = 128;   // the Lower tone always starts 128 samples late (d5::Patch's kLowerLag)
    }
    void release() {
        if (key_ < 0) return;
        upper_.note_off(key_);
        if (pending_ < 0) lower_.note_off(key_);
        pending_ = -1;
        key_ = -1;
    }
    void bend(float semis) { upper_.set_bend_semis(semis); lower_.set_bend_semis(semis); }
    bool sounding() const { return upper_.sounding() || lower_.sounding(); }
    // `n` stereo samples at 32 kHz: d5::Patch::next_stereo(), 2-slot tones, then the line out's AC coupling.
    void render(float* outL, float* outR, int n) {
        float uw = 1.f, lw = 1.f;
        if (spec_.key_mode != d5::KeyMode::kWhole) {
            const float b = spec_.balance < 0 ? 0 : (spec_.balance > 1 ? 1 : spec_.balance);
            uw = 2.f * b; if (uw > 1.275f) uw = 1.275f;
            lw = 2.f * (1.f - b); if (lw > 1.275f) lw = 1.275f;
        }
        const int om = spec_.key_mode == d5::KeyMode::kWhole ? 0 : spec_.output_mode;
        for (int i = 0; i < n; ++i) {
            if (pending_ >= 0 && pending_-- == 0) { lower_.note_on(key_, vel_); pending_ = -1; }
            float ul, ur, ll, lr, l, r;
            upper_.next_stereo(ul, ur);
            lower_.next_stereo(ll, lr);
            // d5::Patch::next_stereo's mix. Output mode 1 (and every whole patch): both tones at half on both sides;
            // modes 2-4: Lower left, Upper right at full, the reverb fed and returned by mode.
            if (om == 0) {
                const float xl = .5f * (ul * uw + ll * lw), xr = .5f * (ur * uw + lr * lw);
                reverb(xl, xl, xr, l, r);
            } else {
                const float lo = ll * lw, up = ul * uw;
                if (om == 1) reverb(.5f * (lo + up), lo, up, l, r);
                else if (om == 2) { reverb(up, 0.f, up, l, r); l = lo; }
                else { reverb(lo, lo, 0.f, l, r); r = up; }
            }
            l = d5::Patch::saturate(l * spec_.volume);
            r = d5::Patch::saturate(r * spec_.volume);
            // The D-50's outputs are AC-coupled (a ~5 Hz high-pass): a ring product of two partials on one pitch
            // carries DC (PressureMe Strings: a fifth of full scale) that the hardware never lets out.
            dcL_ = l - xL_ + kDcPole * dcL_; xL_ = l;
            dcR_ = r - xR_ + kDcPole * dcR_; xR_ = r;
            outL[i] = dcL_;
            outR[i] = dcR_;
        }
    }

private:
    void reverb(float send, float xl, float xr, float& l, float& r) {
        if (card_) chip_.process(send, xl, xr, l, r);
        else reverb_.process(send, xl, xr, l, r);
    }
    d5::PatchSpec spec_{};
    d5::Tone<2> upper_{};
    d5::Tone<2> lower_{};
    d5::Reverb reverb_{};
    ChipReverb chip_{};
    bool card_ = false;   // chip_ plays, not reverb_
    static constexpr float kDcPole = 0.999f;   // 1 - 2 pi 5 Hz / 32 kHz
    float xL_ = 0.f, xR_ = 0.f, dcL_ = 0.f, dcR_ = 0.f;
    int pending_ = -1, key_ = -1;
    float vel_ = 0.f;
};

inline constexpr int kPresets = 16;
inline int patch_byte(int k) { return (2 * k + 1) * 128 / kBankSize; }   // the middle of choice k
inline int bank_byte(int k) { return (2 * k + 1) * 128 / kMaxBanks; }

class Voice final : public studio::FolderVoice {
public:
    Voice() { for (int& v : last_) v = -1; std::memset(extCopy_, studio::kExtUnset, sizeof(extCopy_)); }
    void start(float hz) override {
        if (!set_) set_ = tables();
        note_ = note_for(hz);
        key_ = key_for(note_);
        strike_ = true;
    }
    void set_extra(const uint8_t* ext) override { ext_ = ext; }
    void release() override {
        if (set_) eng_.release();
        strike_ = false;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        if (!set_) { std::memset(out, 0, sizeof(float) * static_cast<size_t>(frames)); return; }
        edit(controls, a, b);
        const float note = note_for(hz);
        if (strike_ || std::fabs(note - key_) > 11.f) {   // a slide past an octave re-keys, as a player would
            if (!strike_) { note_ = note; key_ = key_for(note); }
            strike_ = false;
            vel_ = (1.f + std::round((c < 0.f ? 0.f : c > 1.f ? 1.f : c) * 126.f)) / 127.f;
            eng_.strike(key_, vel_, (note_ - key_) * 100.f);
        }
        eng_.bend(note - note_);
        for (int i = 0; i < frames; ++i) {
            while (phase_ >= 1.f) {
                if (pos_ >= kBlock) { eng_.render(buf_, bufR_, kBlock); pos_ = 0; }
                std::memmove(hist_, hist_ + 1, sizeof(float) * 7);
                std::memmove(histR_, histR_ + 1, sizeof(float) * 7);
                hist_[7] = buf_[pos_];
                histR_[7] = bufR_[pos_++];
                phase_ -= 1.f;
            }
            // SINC 8 between the engine's samples, as its DAC's reconstruction filter: linear interpolation
            // left the images (f mirrored to rate - f, 16-21 kHz) only about 8 dB down, a gritty top end.
            out[i] = interp_read(hist_, 8, 3, phase_, INTERP_SINC8, 1.f);
            right_[i < kMaxFrames ? i : kMaxFrames - 1] = interp_read(histR_, 8, 3, phase_, INTERP_SINC8, 1.f);
            phase_ += kStep;
        }
    }
    void render_right(float* out, int frames) override {
        if (!set_) { std::memset(out, 0, sizeof(float) * static_cast<size_t>(frames)); return; }
        std::memcpy(out, right_, sizeof(float) * static_cast<size_t>(frames < kMaxFrames ? frames : kMaxFrames));
    }

private:
    static constexpr int kBlock = 32, kMaxFrames = 64;   // the host renders 24 frames a call
    static constexpr float kStep = 32000.f / 48000.f;
    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }
    static int key_for(float note) {
        const int k = static_cast<int>(std::lround(note));
        return k < 0 ? 0 : k > 127 ? 127 : k;
    }
    // The patch with the macros applied: a new patch is played (stops what sounds), new macros retune it.
    void edit(const int* controls, float a, float b) {
        const int ma = static_cast<int>(std::lround(a * 255.f)), mb = static_cast<int>(std::lround(b * 255.f));
        const bool fx = controls[1] >= 128;
        // A bank that isn't loaded (a song from another set of dumps) plays bank A.
        const Bank* bk = bank(controls[2] * kMaxBanks / 256);
        if (!bk) bk = bank(0);
        // The settings past the 48 slots (big.h): a change retunes the patch like a macro does.
        uint8_t ext[studio::kSynthExtMax];
        if (ext_) std::memcpy(ext, ext_, sizeof(ext)); else std::memset(ext, studio::kExtUnset, sizeof(ext));
        const bool extSame = std::memcmp(ext, extCopy_, sizeof(ext)) == 0;
        if (extSame && controls[0] == last_[0] && ma == last_[1] && mb == last_[2] && fx == fx_ && bk == bank_) return;
        std::memcpy(extCopy_, ext, sizeof(ext));
        const bool newPatch = controls[0] != last_[0] || bk != bank_;
        bank_ = bk;
        last_[0] = controls[0];
        last_[1] = ma;
        last_[2] = mb;
        fx_ = fx;
        d5::PatchSpec spec = bk->patches[static_cast<size_t>(controls[0] * kBankSize / 256) % bk->patches.size()];
        apply_ext(spec, ext);   // the settings past the 48 slots win over the patch's own, before the macros
        auto clamp01 = [](float v) { return v < 0.f ? 0.f : v > 1.f ? 1.f : v; };
        for (d5::ToneSpec* t : {&spec.upper, &spec.lower})
            for (d5::SynthSpec& s : t->voice.synth) {
                s.cutoff = clamp01(s.cutoff + (ma - 128) / 255.f);
                s.resonance = clamp01(s.resonance + (mb - 128) / 255.f);
            }
        if (!fx) spec.reverb.balance = spec.upper.chorus.balance = spec.lower.chorus.balance = 0.f;   // dry
        if (newPatch) eng_.play(spec, bk->card_reverb(spec.reverb.type));
        else eng_.retune(spec);
    }

    Engine eng_;
    const uint8_t* ext_ = nullptr;
    uint8_t extCopy_[studio::kSynthExtMax];
    const Set* set_ = nullptr;
    const Bank* bank_ = nullptr;
    int last_[3];
    bool fx_ = true;
    int key_ = 60;
    float note_ = 60.f, vel_ = 100.f / 127.f;
    bool strike_ = false;
    float buf_[kBlock] = {}, bufR_[kBlock] = {}, right_[kMaxFrames] = {}, histR_[8] = {};
    int pos_ = kBlock;
    float phase_ = 1.f, hist_[8] = {};   // the engine's last 8 samples; the read sits between [3] and [4]
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

// The Patch and Bank knobs' names from the loaded banks: "11 Fantasia", "A PND50-00".
inline const char* choice_name(int control, int choice, const int* controls) {
    if (control == 2) { const Bank* b = bank(choice); return b ? b->label : nullptr; }
    if (control != 0) return nullptr;
    const Bank* b = bank(controls && controls[2] >= 0 ? controls[2] * kMaxBanks / 256 : 0);
    if (!b) b = bank(0);   // what plays: bank A
    return b && choice < static_cast<int>(b->patches.size()) ? b->names[choice] : nullptr;
}

inline const studio::FolderSynthInfo& info() {
    struct Tables {
        char names[kBankSize][4];
        const char* choices[kBankSize];
        char bankNames[kMaxBanks][2];
        const char* banks[kMaxBanks];
        studio::FolderControl controls[3];
        int values[kPresets][3];
        char presetNames[kPresets][12];
        studio::FolderPreset presets[kPresets];
    };
    // Filled in place: everything points into the same tables. Until the ROMs load, numbers only.
    static Tables t{};
    static const bool filled = [] {
        for (int p = 0; p < kBankSize; ++p) {   // the D-50's own numbering: 11..88
            std::snprintf(t.names[p], sizeof t.names[p], "%d%d", p / 8 + 1, p % 8 + 1);
            t.choices[p] = t.names[p];
        }
        for (int k = 0; k < kMaxBanks; ++k) {
            t.bankNames[k][0] = static_cast<char>('A' + k);
            t.banks[k] = t.bankNames[k];
        }
        static const char* const kOnOff[2] = {"Off", "On"};
        t.controls[0] = {"Patch", "Patch", "", patch_byte(0), kBankSize, t.choices, 0, true};
        t.controls[1] = {"Effects", "Effects", "", 192, 2, kOnOff};
        t.controls[2] = {"Bank", "Patch", "", bank_byte(0), kMaxBanks, t.banks, 0, true};
        for (int p = 0; p < kPresets; ++p) {
            t.values[p][0] = patch_byte(p);
            t.values[p][1] = 192;
            t.values[p][2] = bank_byte(0);
            std::snprintf(t.presetNames[p], sizeof t.presetNames[p], "Patch %s", t.names[p]);
            t.presets[p] = {t.presetNames[p], {128, 128, 200}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static studio::FolderSynthInfo i = [] {
        studio::FolderSynthInfo x = {
            "PICO D5", {"Cutoff", "Resonance", "Velocity"}, 3, t.controls, 3, 3, t.presets, kPresets,
            false, sizeof(Voice), alignof(Voice),
            [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        };
        x.ownsRelease = true;   // the patch's own TVA release
        x.ownsVelocity = true;  // each partial's TVA/TVF velocity sensitivity, as the patch sets it
        x.velocityMacro = 2;
        x.rom = &kRom;
        x.choiceName = &choice_name;
        x.stereo = true;   // the chorus and reverb are stereo, as on the hardware's two outputs
        return x;
    }();
    return i;
}

}  // namespace tw_synth_pico_d5
