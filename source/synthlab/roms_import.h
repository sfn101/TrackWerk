#pragma once
// LOAD ROMS: copies the files each ROM synth's own loader recognises from folders, .zip files or loose files into
// <root>\<synth folder>\. The sources are only read, never changed or deleted. Sources are untrusted input.
#include <string>
#include <vector>

namespace lab {

struct RomImport {
    int copied = 0;          // files written into a ROMS folder
    int present = 0;         // recognised, already there with the same bytes
    int ignored = 0;         // offered, but no ROM synth uses them
    std::vector<std::string> notes;   // what was copied where, and what could not be read
    std::string error;       // nothing could be read at all
};

// `sources`: folders (searched 3 levels down), .zip files (stored or deflated; no zip64 or passwords) or files.
RomImport import_roms(const std::vector<std::string>& sources, const std::string& root);

}  // namespace lab
