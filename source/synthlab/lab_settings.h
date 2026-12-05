#pragma once
// The Synth Lab's own settings (specs/synth-lab.md "Settings") and its device budget table.
// Kept in <app root>/SynthLab/synthlab.ini, apart from TrackWerk's settings.

#include <array>
#include <cstdint>
#include <string>

namespace lab {

inline constexpr int kPianoKeys = 48;   // four octaves on the drawn piano
// The default General MIDI SoundFont (never copied into the repository).
inline constexpr const char* kDefaultSoundfont = "H:/Semple Packs/sfzs/GeneralUser-GS/GeneralUser-GS.sf2";

// A target device. Its numbers are ESTIMATES from published specs (CPU type, cores, clock, RAM),
// relative to a recent desktop PC core; no device was measured.
struct Device {
    const char* name;
    double      cpuFactor;   // how many times slower than the PC; 0 = UNLIMITED
    int         ramMB;       // 0 = UNLIMITED
    int         voices;      // song voices TrackWerk plays there
    const char* basis;       // where the estimate comes from, for the tooltip
};
int           device_count();
const Device& device(int index);   // clamped

struct Settings {
    std::array<int, kPianoKeys> keyScancode{};   // SDL_Scancode per piano key, 0 = none
    int device = 0;
    int octave = 3;                               // the piano's first C is C<octave>
    std::string midiIn;                           // the MIDI input's name, empty = none
    std::string soundfont;                        // the MIDI player's other parts; empty = GeneralUser GS
};

Settings default_settings();
// A missing or unreadable file leaves `out` as it was. Unknown lines are skipped.
bool load_settings(const std::string& path, Settings& out);
bool save_settings(const std::string& path, const Settings& s);
// The piano key a PC key plays, or -1.
int piano_key_for(const Settings& s, int scancode);

}  // namespace lab
