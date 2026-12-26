// DX7 (synth.h): the folder synth's voice and its table. The engine is PocketTracker's FmNote (fm.cpp).
#include "synth.h"

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <new>

#include "dexed_engines.h"
#include "dx7_patch.h"
#include "fm.h"
#include "studio/dx7_factory.h"
#include "studio/synth.h"
#include "big.h"

namespace tw_synth_dx7 {
namespace {

constexpr float kRate = 48000.f;
// The core puts one full carrier at half of full scale; 0.6 brings E.PIANO 1 to FM SYSEX's level (ptdx7-check
// prints both) and keeps a loud factory voice (BRASS 1) well inside the engine's limit.
constexpr float kGain = .6f;

int knob(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

int pick(int value, int choices) { return value * choices / 256; }

// Dexed's operator edits over the stored voice (155-byte layout, OP6 first); a first choice of "Stored" keeps it.
void edit_operators(uint8_t* single, const int* controls) {
    for (int n = 0; n < 6; ++n) {
        uint8_t* o = single + 21 * (5 - n);   // OP1 is the last
        const int* k = controls + kFirstOpControl + n * kOpControls;
        if (const int v = pick(k[1], 101)) o[16] = static_cast<uint8_t>(v - 1);   // output level 0..99
        if (const int v = pick(k[2], 33)) o[18] = static_cast<uint8_t>(v - 1);    // coarse 0..31
        if (const int v = pick(k[3], 101)) o[19] = static_cast<uint8_t>(v - 1);   // fine 0..99
        if (const int v = pick(k[4], 16)) o[20] = static_cast<uint8_t>(v - 1);    // detune 0..14, 7 = none
    }
}

class Voice final : public studio::FolderVoice {
public:
    void set_patch(const uint8_t* packed) override { own_ = packed; }
    void set_extra(const uint8_t* ext) override { ext_ = ext; }
    void start(float hz) override {
        // Legato (the DX7's mono, single trigger): a note while the last still sounds keeps its envelopes.
        legatoNext_ = sounding_ && !released_ && !note_.finished();
        pending_ = true;
        released_ = false;
        fade_ = 1.f;
        if (lastHz_ > 0.f) glideOct_ = std::log2(lastHz_ / (hz > 1.f ? hz : 1.f));
    }
    void release() override {
        released_ = true;
        if (sounding_ && !pending_) note_.key_up();
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        if (pending_ && legatoNext_ && pick(controls[kLegatoControl], 2) == 1) {
            pending_ = false;   // the sounding note goes on at the new pitch
        } else if (pending_) {
            pending_ = false;
            uint8_t bytes[128];
            if (own_) {
                std::memcpy(bytes, own_, sizeof(bytes));
            } else {
                int bank = studio::fm_bank_index(controls[kBankControl]);
                if (bank >= studio::kDx7FactoryBanks) bank = 0;   // a file bank without its bytes: ROM1A, as FM SYSEX
                studio::dx7_factory_voice(bank, studio::fm_voice_index(controls[kVoiceControl]), bytes);
            }
            uint8_t single[155];
            dx7_patch::unpack(bytes, single);
            edit_operators(single, controls);
            int opOn[6];
            apply_ext(single, ext_, opOn);   // the settings past the 48 slots (big.h) win over the knobs
            if (!loaded_ || std::memcmp(single, loaded_single_, sizeof(single)) != 0) {
                std::memcpy(loaded_single_, single, sizeof(single));
                dx7_patch::to_patch(single, patch_);
                loaded_ = true;
            }
            note_.engine = pick(controls[kEngineControl], dexed_engines::kEngines);
            // OSC KEY SYNC: On (as before: every note from phase 0), Off, or the voice's own setting.
            const int sync = pick(controls[kSyncControl], 3);
            note_.keepPhase = sync == 1 || (sync == 2 && single[136] == 0);
            // Velocity 1..127; 100 (C at about 200) is the DX7's neutral.
            note_.start(patch_, hz, 1 + knob(c) * 126 / 255, kRate, knob(a), knob(b));
            for (int n = 0; n < 6; ++n)   // an operator switched off: silent, and no modulation from it
                if (opOn[n] >= 0 ? opOn[n] == 0 : pick(controls[kFirstOpControl + n * kOpControls], 2) == 1)
                    note_.live[5 - n] = false;
            sounding_ = true;
            if (released_) note_.key_up();
        }
        if (pick(controls[kGlideControl], 256) == 0) glideOct_ = 0.f;
        if (!sounding_) {
            std::memset(out, 0, sizeof(float) * static_cast<size_t>(frames < 0 ? 0 : frames));
            return;
        }
        if (glideOct_ == 0.f) {
            note_.render(out, frames, hz, kRate);
        } else {
            // Portamento: from the last note's pitch, a third of the way left every Glide time / 3.
            const float seconds = 0.005f * std::pow(400.f, controls[kGlideControl] / 255.f);
            const float keep = std::exp(-3.f * synth::FmNote::BLOCK / (seconds * kRate));
            for (int i = 0; i < frames; i += synth::FmNote::BLOCK) {
                const int n = frames - i < synth::FmNote::BLOCK ? frames - i : synth::FmNote::BLOCK;
                note_.render(out + i, n, hz * std::exp2(glideOct_), kRate);
                glideOct_ *= keep;
                if (std::fabs(glideOct_) < 1e-5f) glideOct_ = 0.f;
            }
        }
        lastHz_ = hz * std::exp2(glideOct_);
        // shortcut: a voice whose carrier ends above zero (L4) drones for ever on a DX7; here it fades after the
        // note-off, about 2 s. Make it a knob if someone wants the drone.
        const float keep = released_ && drones() ? std::exp(-1.f / (0.4f * kRate)) : 1.f;
        for (int i = 0; i < frames; ++i) out[i] *= kGain * (fade_ *= keep);
    }

private:
    bool drones() const {   // loaded_single_: 21 bytes an operator, OP6 first as in the note; byte 7 is L4
        for (int k = 0; k < 6; ++k)
            if (note_.carrier[k] && loaded_single_[k * 21 + 7] > 0) return true;
        return false;
    }
    synth::FmNote note_;
    songcore::FmPatch patch_;
    const uint8_t* own_ = nullptr;
    const uint8_t* ext_ = nullptr;
    uint8_t loaded_single_[155] = {};
    float lastHz_ = 0.f, glideOct_ = 0.f, fade_ = 1.f;
    bool loaded_ = false, pending_ = false, sounding_ = false, legatoNext_ = false, released_ = false;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

// Every factory voice is a named sound: these favourites (bank, voice) first, then the banks in order.
struct Named { const char* name; int bank, voice; };
constexpr Named kNamed[] = {
    {"E.Piano 1", 0, 10}, {"Piano 1", 0, 7},      {"Brass 1", 0, 0},       {"Strings 1", 0, 3},
    {"Bass 1", 0, 14},    {"E.Organ 1", 0, 16},   {"Harpsichord 1", 0, 18}, {"Clav 1", 0, 19},
    {"Vibe 1", 0, 20},    {"Marimba", 0, 21},     {"Koto", 0, 22},         {"Flute 1", 0, 23},
    {"Tubular Bells", 0, 25}, {"Syn-Lead 1", 0, 13}, {"Syn-Bass 1", 3, 14}, {"Shimmer", 3, 22},
};
constexpr int kFirst = static_cast<int>(sizeof(kNamed) / sizeof(kNamed[0]));
constexpr int kPresets = studio::kDx7FactoryBanks * 32;

}  // namespace

void own_voice(const int* controls, uint8_t single[155], const uint8_t* fileVoice) {
    if (fileVoice) {
        dx7_patch::unpack(fileVoice, single);
        edit_operators(single, controls);
        return;
    }
    uint8_t bytes[128];
    int bank = studio::fm_bank_index(controls[kBankControl]);
    if (bank >= studio::kDx7FactoryBanks) bank = 0;   // as the voice does: a file bank without its bytes plays ROM1A
    studio::dx7_factory_voice(bank, studio::fm_voice_index(controls[kVoiceControl]), bytes);
    dx7_patch::unpack(bytes, single);
    edit_operators(single, controls);
}

const studio::FolderSynthInfo& info() {
    static const char* const kBanks[32] = {
        "ROM1A", "ROM1B", "ROM2A", "ROM2B", "ROM3A", "ROM3B", "ROM4A", "ROM4B",
        "File 1", "File 2", "File 3", "File 4", "File 5", "File 6", "File 7", "File 8",
        "File 9", "File 10", "File 11", "File 12", "File 13", "File 14", "File 15", "File 16",
        "File 17", "File 18", "File 19", "File 20", "File 21", "File 22", "File 23", "File 24"};
    static const char* const kVoices[32] = {
        "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16",
        "17", "18", "19", "20", "21", "22", "23", "24", "25", "26", "27", "28", "29", "30", "31", "32"};
    static const char* const kEngines[] = {"Modern", "Mark I", "OPL"};
    static const char* const kOnOff[] = {"Off", "On"};
    static const char* const kSync[] = {"On", "Off", "Patch"};
    static const char* const kOpOn[] = {"On", "Off"};
    // "Stored", then the DX7's values: 0..99 (level, fine), 0..31 (coarse), -7..+7 (detune).
    static char numbers[101][4];
    static const char* kTo99[101];
    static const char* kTo31[33];
    static const char* kDetunes[16];
    static const char* const kDetuneNames[15] = {"-7", "-6", "-5", "-4", "-3", "-2", "-1", "0",
                                                 "+1", "+2", "+3", "+4", "+5", "+6", "+7"};
    static const char* const kOpNames[6][5] = {
        {"OP1 on", "OP1 level", "OP1 coarse", "OP1 fine", "OP1 detune"},
        {"OP2 on", "OP2 level", "OP2 coarse", "OP2 fine", "OP2 detune"},
        {"OP3 on", "OP3 level", "OP3 coarse", "OP3 fine", "OP3 detune"},
        {"OP4 on", "OP4 level", "OP4 coarse", "OP4 fine", "OP4 detune"},
        {"OP5 on", "OP5 level", "OP5 coarse", "OP5 fine", "OP5 detune"},
        {"OP6 on", "OP6 level", "OP6 coarse", "OP6 fine", "OP6 detune"}};
    static const char* const kOpGroups[6] = {"Operator 1", "Operator 2", "Operator 3", "Operator 4", "Operator 5",
                                             "Operator 6"};
    // Bank and voice keep FM SYSEX's values: index * 8 + 4, one choice of 32 per step. Every later control's
    // first value (0, its default) leaves the voice as it was before they came, so old sounds don't change.
    static studio::FolderControl kControlTable[kControls] = {
        {"Bank", "Voice", "", studio::fm_index_value(0), 32, kBanks, 0, true},
        {"Voice", "Voice", "", studio::fm_index_value(0), 32, kVoices, 0, true},
        {"Engine", "Engine", "", 0, 3, kEngines},
        {"Glide", "Play", "", 0},
        {"Legato", "Play", "", 0, 2, kOnOff},
        {"Osc key sync", "Play", "", 0, 3, kSync},
    };
    static const bool tablesMade = [] {
        kTo99[0] = kTo31[0] = kDetunes[0] = "Stored";
        for (int i = 0; i < 100; ++i) {
            std::snprintf(numbers[i], sizeof(numbers[i]), "%d", i);
            kTo99[i + 1] = numbers[i];
            if (i < 32) kTo31[i + 1] = numbers[i];
        }
        for (int i = 0; i < 15; ++i) kDetunes[i + 1] = kDetuneNames[i];
        for (int n = 0; n < 6; ++n) {
            studio::FolderControl* c = kControlTable + kFirstOpControl + n * kOpControls;
            c[0] = {kOpNames[n][0], kOpGroups[n], "", 0, 2, kOpOn};
            c[1] = {kOpNames[n][1], kOpGroups[n], "", 0, 101, kTo99};
            c[2] = {kOpNames[n][2], kOpGroups[n], "", 0, 33, kTo31};
            c[3] = {kOpNames[n][3], kOpGroups[n], "", 0, 101, kTo99};
            c[4] = {kOpNames[n][4], kOpGroups[n], "", 0, 16, kDetunes};
        }
        return true;
    }();
    (void)tablesMade;
    struct Tables {
        int values[kPresets][kControls] = {};
        studio::FolderPreset presets[kPresets];
        char names[kPresets][11];
    };
    // Filled in place: the presets point into the same tables, so a copy would leave them dangling.
    static Tables t{};
    static const bool filled = [] {
        int favourites[kFirst], order[kPresets];
        for (int p = 0; p < kFirst; ++p) favourites[p] = kNamed[p].bank * 32 + kNamed[p].voice;
        studio::favourites_first(favourites, order);
        for (int p = 0; p < kPresets; ++p) {
            const int bank = order[p] / 32, voice = order[p] % 32;
            t.values[p][kBankControl] = studio::fm_index_value(bank);
            t.values[p][kVoiceControl] = studio::fm_index_value(voice);
            if (p >= kFirst) {   // the bank's own name: 10 characters, runs of spaces made one
                unsigned char packed[128];
                studio::dx7_factory_voice(bank, voice, packed);
                int n = 0;
                for (int c = 118; c < 128; ++c)
                    if (packed[c] != ' ' || (n && t.names[p][n - 1] != ' ')) t.names[p][n++] = static_cast<char>(packed[c]);
                if (n && t.names[p][n - 1] == ' ') t.names[p][n - 1] = 0;
            }
            t.presets[p] = {p < kFirst ? kNamed[p].name : t.names[p], {128, 128, 200}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "DX7", {"Brightness", "Envelope", "Velocity"}, 3, kControlTable, kControls, kShownControls, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,   // plays its own release
    };
    return i;
}

}  // namespace tw_synth_dx7
