#pragma once
// The synth showroom tools (specs/showroom.md): a catalog of every model for composers, a score renderer that
// masters a song from one synth model, and a measure of any WAV. Offline only: no SDL, no Lab settings.
#include <functional>
#include <string>
#include <vector>

namespace showroom {
// What only the Lab's own code knows about a model (main.cpp fills it).
struct LabInfo {
    std::vector<int> models;                                    // every model the Lab offers
    std::function<std::string(int)> family, group, synth;       // family, subgroup, merged synth name ("" if none)
    std::function<float(int)> cpu;                              // % of one core, one voice
    std::function<bool(int, double&, double&)> loudness;        // integrated LUFS and sample peak dBFS, as --loudness
};
// `synthlab --catalog <out.json>`
int catalog(const char* out, const LabInfo& lab);
// `synthlab --render-song <score.json> <out.wav>`: also <out>.mp3 (when an ffmpeg with libmp3lame is found) and
// <out>.txt (the measurements).
int render_song(const char* score, const char* wav);
// `synthlab --measure <in.wav> [<report.txt>]`: the report to the file, else to stdout.
int measure(const char* wav, const char* report);
// The ROMS folder the renderer and the catalog read (Documents\TrackWerk\ROMS).
std::string roms_root();
}  // namespace showroom
