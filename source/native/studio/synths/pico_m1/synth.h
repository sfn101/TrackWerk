// PICO M1: the Korg M1 engine from Michi71's PicoVintageSynthCollection (upstream/, GPL-3.0-or-later, commit in
// upstream/COMMIT), a native re-implementation of the M1's voice over its own PCM, as a TrackWerk folder synth
// (studio/folder_synth.h). Adapter: GPL-3.0-or-later.
//
// It plays only from the user's own M1 ROM set in ROMS\M1\ (rom.cpp, specs/rom-files.md); until that loads it is
// silent and the Lab says which files are missing. One engine per voice, one note at a time, in Program mode: the
// knob picks one of the 100 programs (by name, as the M1's display: 00 Universe...) of the Bank knob's ALL DATA dump
// (M1preld.syx is A, the others B, C... as they arrive, added at once, never replaced), and the voice plays its own copy of it, which the
// macros and knobs edit (centre = as stored). The program's two effects (upstream's 33 types, parameters from the
// program, values from the OS: fx_tables.h) play unless the Effects knob is Off.
//   macro A  Cutoff     both oscillators' VDF cutoff, ±99
//   macro B  Filter EG  both oscillators' VDF EG intensity, ±99
//   macro C  Velocity   the note's velocity, 1..127
// The engine runs at its own 31.25 kHz and is resampled to 48 kHz linearly. Pitch follows TrackWerk's slides and
// fine tuning through the master tune, which the M1 applies every 20.8 ms, as it does its own pitch changes.
// Stereo: outputs 1/2 (L/R), with the oscillators' pans and the effects' stereo, as on the hardware.
#pragma once
#include <cmath>
#include <cstring>
#include <new>
#include "sample-interp.h"
#include "studio/folder_synth.h"
#include "rom.h"

namespace tw_synth_pico_m1 {

enum Ctl { kProgram, kAttack, kDecay, kSustain, kRelease, kEffects, kBank, kCount };
inline constexpr int kShown = kCount;
inline constexpr int kPresets = 16;   // programs 00..15
inline constexpr int kOsc[2] = {63, 103};   // the program's OSC 1 and OSC 2 blocks (m1_params.h P_OSC1 / P_OSC2)
// Offsets inside an OSC block (m1_params.h): VDF cutoff, VDF EG intensity, VDA attack, decay, sustain, release.
enum : int { kOCutoff = 8, kOVdfEgi = 11, kOVdaAt = 29, kOVdaDt = 31, kOVdaSl = 34, kOVdaRt = 35 };
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

inline int program_byte(int k) { return (2 * k + 1) * 128 / 100; }   // the middle of choice k of 100
inline int bank_byte(int k) { return (2 * k + 1) * 128 / kMaxBanks; }
inline int clamp99(int v) { return v < 0 ? 0 : v > 99 ? 99 : v; }

class Voice final : public studio::FolderVoice {
public:
    Voice() { for (int& v : last_) v = -1; }
    void start(float hz) override {
        if (!rom_ && (rom_ = tables()) != nullptr) {
            bank_ = bank(0);
            rom_ = &bank_->rom;
            eng_.init(*rom_, fxMem_);
            eng_.setVoiceLimit(4);   // a Double program takes two per note, twice while a slide changes key
        }
        key_ = key_for(hz);
        strike_ = true;
    }
    void release() override {
        if (rom_) eng_.noteOff(0, static_cast<uint8_t>(key_));
        strike_ = false;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        if (!rom_) {
            std::memset(out, 0, sizeof(float) * static_cast<size_t>(frames));
            std::memset(right_, 0, sizeof right_);
            return;
        }
        edit(controls, a, b);
        if (strike_) {
            strike_ = false;
            eng_.allSoundOff();
            const int vel = 1 + static_cast<int>(std::lround((c < 0.f ? 0.f : c > 1.f ? 1.f : c) * 126.f));
            eng_.noteOn(0, static_cast<uint8_t>(key_), static_cast<uint8_t>(vel));
            vel_ = vel;
        }
        // A slide past an octave moves to the nearer key, as a player would; the rest is the master tune.
        const float note = note_for(hz);
        if (std::fabs(note - key_) > 11.f) {
            const int old = key_;
            key_ = key_for(hz);
            eng_.noteOn(0, static_cast<uint8_t>(key_), static_cast<uint8_t>(vel_));
            eng_.noteOff(0, static_cast<uint8_t>(old));
        }
        eng_.setMasterTune(static_cast<int>(std::lround((note - key_) * 100.f)));
        for (int i = 0; i < frames; ++i) {
            while (phase_ >= 1.f) {
                if (pos_ >= kBlock) refill();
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
        std::memcpy(out, right_, sizeof(float) * static_cast<size_t>(frames < kMaxFrames ? frames : kMaxFrames));
    }

private:
    static constexpr int kBlock = 32, kMaxFrames = 64;   // the host renders 24 frames a call
    static constexpr float kStep = 31250.f / 48000.f;
    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }
    static int key_for(float hz) {
        const int k = static_cast<int>(std::lround(note_for(hz)));
        return k < 0 ? 0 : k > 127 ? 127 : k;
    }
    void refill() {
        eng_.render(buf_, bufR_, kBlock);
        pos_ = 0;
    }
    // The voice's own copy of the program, with the macros and knobs applied; the engine reads it live.
    void edit(const int* controls, float a, float b) {
        const int ma = static_cast<int>(std::lround((a - .5f) * 198.f)), mb = static_cast<int>(std::lround((b - .5f) * 198.f));
        bool changed = ma != last_[kCount] || mb != last_[kCount + 1];
        for (int i = 0; i < kCount; ++i) changed = changed || controls[i] != last_[i];
        // A bank that isn't loaded (a song from another set of dumps) plays bank A. A held note keeps the bank it
        // started with, even when that bank's sound card has just loaded.
        const Bank* bk = bank_;
        if (strike_ || controls[kBank] != last_[kBank]) {
            bk = bank(controls[kBank] * kMaxBanks / 256);
            if (!bk) bk = bank(0);
        }
        const bool newBank = bk != bank_;
        if (!changed && !newBank) return;
        const int prog = controls[kProgram] * 100 / 256;
        // A new bank re-inits the engine (its drum kits and scale come with it) and, like a new program, starts with
        // the next note.
        if (newBank) {
            bank_ = bk;
            eng_.init(bk->rom, fxMem_);
            eng_.setVoiceLimit(4);
        }
        const bool newProg = newBank || prog != last_[kProgram] * 100 / 256 || last_[kProgram] < 0;
        for (int i = 0; i < kCount; ++i) last_[i] = controls[i];
        last_[kCount] = ma;
        last_[kCount + 1] = mb;
        const uint8_t* base = bk->rom.programs + 143 * prog;
        std::memcpy(prog_, base, sizeof prog_);
        auto off = [&](int ctl) { return (controls[ctl] - 128) * 99 / 127; };
        for (int o : kOsc) {
            prog_[o + kOCutoff] = static_cast<uint8_t>(clamp99(base[o + kOCutoff] + ma));
            prog_[o + kOVdfEgi] = static_cast<uint8_t>(clamp99(base[o + kOVdfEgi] + mb));
            prog_[o + kOVdaAt] = static_cast<uint8_t>(clamp99(base[o + kOVdaAt] + off(kAttack)));
            prog_[o + kOVdaDt] = static_cast<uint8_t>(clamp99(base[o + kOVdaDt] + off(kDecay)));
            prog_[o + kOVdaSl] = static_cast<uint8_t>(clamp99(base[o + kOVdaSl] + off(kSustain)));
            prog_[o + kOVdaRt] = static_cast<uint8_t>(clamp99(base[o + kOVdaRt] + off(kRelease)));
        }
        eng_.setBypassFx(!rom_->fx || controls[kEffects] < 128);
        if (newProg) eng_.playProgram(prog_);   // stops what sounds: a new program starts with the next note
    }

    m1::Engine eng_;
    const m1::RomTables* rom_ = nullptr;
    const Bank* bank_ = nullptr;
    uint8_t prog_[143] = {};
    int16_t fxMem_[65536];   // the effects' delay RAM; EffectSection::configure clears it
    int last_[kCount + 2];
    int key_ = 60, vel_ = 100;
    bool strike_ = false;
    float buf_[kBlock] = {}, bufR_[kBlock] = {}, right_[kMaxFrames] = {}, histR_[8] = {};
    int pos_ = kBlock;
    float phase_ = 1.f, hist_[8] = {};   // the engine's last 8 samples; the read sits between [3] and [4]
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

// The Program and Bank knobs' names from the loaded banks: "00 Universe", "A M1preld".
inline const char* choice_name(int control, int choice, const int* controls) {
    if (control == kBank) { const Bank* b = bank(choice); return b ? b->label : nullptr; }
    if (control != kProgram) return nullptr;
    const Bank* b = bank(controls && controls[kBank] >= 0 ? controls[kBank] * kMaxBanks / 256 : 0);
    if (!b) b = bank(0);   // what plays: bank A
    return b && choice >= 0 && choice < 100 ? b->names[choice] : nullptr;
}

inline const studio::FolderSynthInfo& info() {
    static const char* const kNames[100] = {
        "00", "01", "02", "03", "04", "05", "06", "07", "08", "09", "10", "11", "12", "13", "14", "15", "16", "17", "18", "19",
        "20", "21", "22", "23", "24", "25", "26", "27", "28", "29", "30", "31", "32", "33", "34", "35", "36", "37", "38", "39",
        "40", "41", "42", "43", "44", "45", "46", "47", "48", "49", "50", "51", "52", "53", "54", "55", "56", "57", "58", "59",
        "60", "61", "62", "63", "64", "65", "66", "67", "68", "69", "70", "71", "72", "73", "74", "75", "76", "77", "78", "79",
        "80", "81", "82", "83", "84", "85", "86", "87", "88", "89", "90", "91", "92", "93", "94", "95", "96", "97", "98", "99"};
    static const char* const kOnOff[2] = {"Off", "On"};
    static const char* const kBanks[kMaxBanks] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M", "N", "O", "P"};
    static const studio::FolderControl kControls[kCount] = {
        {"Program", "Program", "", program_byte(0), 100, kNames, 0, true},
        {"Attack", "Amp EG", "", 128}, {"Decay", "Amp EG", "", 128},
        {"Sustain", "Amp EG", "", 128}, {"Release", "Amp EG", "", 128},
        {"Effects", "Effects", "", 192, 2, kOnOff},
        {"Bank", "Program", "", bank_byte(0), kMaxBanks, kBanks, 0, true},
    };
    struct Tables { int values[kPresets][kCount]; studio::FolderPreset presets[kPresets]; };
    static const char* const kPresetNames[kPresets] = {
        "Program 00", "Program 01", "Program 02", "Program 03", "Program 04", "Program 05", "Program 06", "Program 07",
        "Program 08", "Program 09", "Program 10", "Program 11", "Program 12", "Program 13", "Program 14", "Program 15"};
    // Filled in place: the presets point into the same tables.
    static Tables t{};
    static const bool filled = [] {
        for (int p = 0; p < kPresets; ++p) {
            t.values[p][kProgram] = program_byte(p);
            for (int i = 1; i < kCount; ++i) t.values[p][i] = 128;
            t.values[p][kEffects] = 192;
            t.values[p][kBank] = bank_byte(0);
            t.presets[p] = {kPresetNames[p], {128, 128, 200}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static studio::FolderSynthInfo i = [] {
        studio::FolderSynthInfo x = {
            "PICO M1", {"Cutoff", "Filter EG", "Velocity"}, 3, kControls, kCount, kShown, t.presets, kPresets,
            false, sizeof(Voice), alignof(Voice),
            [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        };
        x.ownsRelease = true;
        x.ownsVelocity = true;  // the program's VDA/VDF velocity sensitivity
        x.velocityMacro = 2;
        x.stereo = true;   // the oscillators' pans and both effects are stereo, as on outputs 1/2   // the program's own VDA release
        x.rom = &kRom;
        x.choiceName = &choice_name;
        return x;
    }();
    return i;
}

}  // namespace tw_synth_pico_m1
