// DX7 (synth.h): the folder synth's voice and its table. The engine is PocketTracker's FmNote (fm.cpp).
#include "synth.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>

#include "dx7_patch.h"
#include "fm.h"
#include "studio/dx7_factory.h"
#include "studio/synth.h"

namespace tw_synth_dx7 {
namespace {

constexpr float kRate = 48000.f;
// The core puts one full carrier at half of full scale; 0.6 brings E.PIANO 1 to FM SYSEX's level (ptdx7-check
// prints both) and keeps a loud factory voice (BRASS 1) well inside the engine's limit.
constexpr float kGain = .6f;

int knob(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

class Voice final : public studio::FolderVoice {
public:
    void set_patch(const uint8_t* packed) override { own_ = packed; }
    void start(float) override { pending_ = true; }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        if (pending_) {
            pending_ = false;
            uint8_t bytes[128];
            if (own_) {
                std::memcpy(bytes, own_, sizeof(bytes));
            } else {
                int bank = studio::fm_bank_index(controls[kBankControl]);
                if (bank >= studio::kDx7FactoryBanks) bank = 0;   // a file bank without its bytes: ROM1A, as FM SYSEX
                studio::dx7_factory_voice(bank, studio::fm_voice_index(controls[kVoiceControl]), bytes);
            }
            if (!loaded_ || std::memcmp(bytes, loaded_bytes_, sizeof(bytes)) != 0) {
                std::memcpy(loaded_bytes_, bytes, sizeof(bytes));
                uint8_t single[155];
                dx7_patch::unpack(bytes, single);
                dx7_patch::to_patch(single, patch_);
                loaded_ = true;
            }
            // Velocity 1..127; 100 (C at about 200) is the DX7's neutral.
            note_.start(patch_, hz, 1 + knob(c) * 126 / 255, kRate, knob(a), knob(b));
            sounding_ = true;
        }
        if (!sounding_) {
            std::memset(out, 0, sizeof(float) * static_cast<size_t>(frames < 0 ? 0 : frames));
            return;
        }
        note_.render(out, frames, hz, kRate);
        for (int i = 0; i < frames; ++i) out[i] *= kGain;
    }

private:
    synth::FmNote note_;
    songcore::FmPatch patch_;
    const uint8_t* own_ = nullptr;
    uint8_t loaded_bytes_[128] = {};
    bool loaded_ = false, pending_ = false, sounding_ = false;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

// Sixteen named sounds from the factory banks (bank, voice), with the banks' own names.
struct Named { const char* name; int bank, voice; };
constexpr Named kNamed[] = {
    {"E.Piano 1", 0, 10}, {"Piano 1", 0, 7},      {"Brass 1", 0, 0},       {"Strings 1", 0, 3},
    {"Bass 1", 0, 14},    {"E.Organ 1", 0, 16},   {"Harpsichord 1", 0, 18}, {"Clav 1", 0, 19},
    {"Vibe 1", 0, 20},    {"Marimba", 0, 21},     {"Koto", 0, 22},         {"Flute 1", 0, 23},
    {"Tubular Bells", 0, 25}, {"Syn-Lead 1", 0, 13}, {"Syn-Bass 1", 3, 14}, {"Shimmer", 3, 22},
};
constexpr int kPresets = static_cast<int>(sizeof(kNamed) / sizeof(kNamed[0]));
static_assert(kPresets == 16, "a folder synth has 1..16 named sounds");

}  // namespace

const studio::FolderSynthInfo& info() {
    static const char* const kBanks[32] = {
        "ROM1A", "ROM1B", "ROM2A", "ROM2B", "ROM3A", "ROM3B", "ROM4A", "ROM4B",
        "File 1", "File 2", "File 3", "File 4", "File 5", "File 6", "File 7", "File 8",
        "File 9", "File 10", "File 11", "File 12", "File 13", "File 14", "File 15", "File 16",
        "File 17", "File 18", "File 19", "File 20", "File 21", "File 22", "File 23", "File 24"};
    static const char* const kVoices[32] = {
        "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16",
        "17", "18", "19", "20", "21", "22", "23", "24", "25", "26", "27", "28", "29", "30", "31", "32"};
    // Bank and voice keep FM SYSEX's values: index * 8 + 4, one choice of 32 per step.
    static const studio::FolderControl kControlTable[kControls] = {
        {"Bank", "Voice", "", studio::fm_index_value(0), 32, kBanks},
        {"Voice", "Voice", "", studio::fm_index_value(0), 32, kVoices},
    };
    struct Tables {
        int values[kPresets][kControls];
        studio::FolderPreset presets[kPresets];
    };
    // Filled in place: the presets point into the same tables, so a copy would leave them dangling.
    static Tables t{};
    static const bool filled = [] {
        for (int p = 0; p < kPresets; ++p) {
            t.values[p][kBankControl] = studio::fm_index_value(kNamed[p].bank);
            t.values[p][kVoiceControl] = studio::fm_index_value(kNamed[p].voice);
            t.presets[p] = {kNamed[p].name, {128, 128, 200}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "DX7", {"Brightness", "Envelope", "Velocity"}, 3, kControlTable, kControls, kControls, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
    };
    return i;
}

}  // namespace tw_synth_dx7
