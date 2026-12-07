#pragma once
// FM SYSEX's and DX7's bank list for the Studio (UI thread). The first banks are the model's built-in ones
// (FM SYSEX: Plaits' three; DX7: the DX7's eight ROMs, studio::fm_factory_banks); after them the .syx files
// of the app's "SysEx" folder, by name, as many as fit (studio::kFmMaxBanks in all). A file
// is read only up to fm_sysex::kMaxFileSize; one that holds no bank or voice message is left out and
// counted, never half-loaded. The chosen voice's bytes go into the instrument (songcore Instrument::
// fmVoice), so nothing here is needed to play a song back.
#include <array>
#include <string>
#include <vector>

#include "studio/fm_sysex.h"
#include "studio/synth.h"

namespace pt::ui {

class FileSystem;

struct FmLibraryBank {
    std::string name;                    // file name without ".syx"
    studio::fm_sysex::Bank bank;
};

struct FmLibrary {
    std::vector<FmLibraryBank> files;
    bool scanned = false;
    int skipped = 0;                     // .syx files that held nothing usable (or were too large)
    int badChecksums = 0;                // loaded, but their checksum did not match
};

// Rescan the folder. Leaves `library` as it was if listing fails outright.
void fm_library_scan(FmLibrary& library, FileSystem& fs);

// `model`: studio::kFmSysexModel or studio::kDx7Model, whose built-in banks come first.
int fm_library_bank_count(const FmLibrary& library, int model = studio::kFmSysexModel);
// "Built-in A" … (DX7: "ROM1A" …) or the file's name.
std::string fm_library_bank_label(const FmLibrary& library, int bank, int model = studio::kFmSysexModel);
// How many voices bank `bank` holds (32, or 1 for a single-voice file; 0 if out of range).
int fm_library_voice_count(const FmLibrary& library, int bank, int model = studio::kFmSysexModel);
// The voice's bytes; false if out of range.
bool fm_library_voice(const FmLibrary& library, int bank, int voice, studio::fm_sysex::PackedVoice& out,
                      int model = studio::kFmSysexModel);

}  // namespace pt::ui
