#pragma once
// Built-in sounds (specs/built-in-sounds.md): General MIDI SoundFont banks in Documents\TrackWerk\Sounds\Built-in,
// each with a hand-written index, <bank file>.sounds.txt, that names its good sounds in 8 groups.
//
// The index, one sound a line ('#' starts a comment, blank lines are skipped):
//     tag | GU                                  the bank's short tag, shown when two banks have the same sound
//     group | name | bank:preset | A B C         A B C: the macros' starting positions, 0..255 (128 = as the bank plays)
//     group | name | bank:preset | A B C | N     N, optional: the General MIDI program it sorts as (a bank not in GM order)
//     Synth & FX | All patches | all | 128 128 128    the whole bank, every preset by its own name
// Every line is checked against the bank's real preset list; a bad one is skipped and reported, never trusted.

#include <string>
#include <vector>

#include "soundfont-trim.h"

namespace lab {

inline constexpr int kSoundGroups = 8;
extern const char* const kSoundGroupNames[kSoundGroups];

struct Sound {
    int         group = 0;     // kSoundGroupNames
    std::string name;          // what it is: "Alto Sax"
    std::string bankFile;      // "GeneralUser-GS.sf2" (a plain file name, builtin_sound_name_ok)
    std::string tag;           // the bank's tag: "GU"
    int         sfBank = 0, sfPreset = 0;
    bool        all = false;   // "All patches": the bank's whole list, picked by preset
    int         macro[3] = {128, 128, 128};
    int         order = 0;     // where it sorts in its group: the GM program, drum kits (bank 128) after every program
    int         line = 0;      // in the index, for the problems
};

struct SoundBank {
    std::string file, tag;
    std::vector<pt::SfPreset> presets;   // the file's own list (sf_read_preset_list)
    long long   bytes = 0;
    int         curated = 0;             // the index's good lines, All patches not counted
};

struct SoundCatalog {
    std::vector<SoundBank>   banks;      // by file name
    std::vector<Sound>       sounds;     // every good line of every index
    std::vector<std::string> problems;   // "<index>:<line>: why", one per skipped line or bank
};

// One index's text, checked against its bank's presets: good lines go to `out`, the rest to `problems`.
// Returns the bank's tag ("" when the index names none: the file name stands in).
std::string parse_sound_index(const std::string& text, const std::string& indexName, const std::string& bankFile,
                              const std::vector<pt::SfPreset>& presets, std::vector<Sound>& out,
                              std::vector<std::string>& problems);

// Every .sf2 / .sf3 in `dir` that has its .sounds.txt beside it. Reads only the banks' indexes (no samples).
SoundCatalog scan_sounds(const std::string& dir);

// One group's list, ordered by instrument (the General MIDI number, so flutes sit together, then recorders),
// then the bank's variation number (main sounds before GS variations), then by bank. Each label says what the sound is, with the bank's tag when another bank has the same name.
struct ListedSound { const Sound* sound; std::string label; };
std::vector<ListedSound> group_list(const SoundCatalog& c, int group);

// The macros onto the instrument's SoundFont controls. A Tone: the instrument filter (128 off, lower darker
// through a low pass, higher thinner through a high pass); B Attack, C Release: the ADSR overrides
// (128 = -1, the bank's own; lower shorter, higher longer). Values as Instrument stores them.
struct SoundShape { const char* filterType; int filterCut; int attack, release; };
SoundShape shape_of(int tone, int attack, int release);
// The macro positions that give these values (the closest): a loaded song shows its knobs where they were.
void macros_of(const std::string& filterType, int filterCut, int attack, int release, int macro[3]);

}  // namespace lab
