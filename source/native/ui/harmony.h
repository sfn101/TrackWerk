#pragma once

#include "ui/buttons.h"
#include "songcore/model.h"
#include <array>
#include <cstdint>
#include <string>

class AudioEngine;
namespace songcore { class SongcoreHost; struct Project; }
namespace pt::ui {
class Canvas;
struct AppState;
struct HarmonySlot {
    int note = 48;
    int chord = 0;   // a chord reference (songcore/chords.h): slot 0-63 << 4 | voicing
    bool locked = false;
};

struct HarmonyState {
    std::array<HarmonySlot, 8> slots{};
    int count = 4, key = 0, style = 0, preset = 0, cursor = 0, slot = 0;
    int strum = 0, instrument = -1, sounding = -1, loopSlot = 0;
    std::array<int, 2> secret{};
    int sparkKind = 0;
    uint32_t seed = 1;
    int64_t nextFrame = 0;
    uint64_t sparkUntil = 0;
    bool initialized = false, loop = false, held = false, write = false, confirm = false;
    bool loadChord = false;   // A on SHAPE: the dispatcher opens Presets/Chords (harmony_take_chord)
    std::string status;
};

// `project` gives the song's chords, for the closest inversions; null = the built-in shapes.
void harmony_load(HarmonyState&, bool keepLocks, const songcore::Project* project = nullptr);
void harmony_stop(HarmonyState&, songcore::SongcoreHost&);
bool harmony_button(const ButtonEvent&, AppState&, songcore::SongcoreHost&, AudioEngine&);
bool harmony_tick(AppState&, songcore::SongcoreHost&, AudioEngine&, uint64_t now);
void harmony_draw(Canvas&, const AppState&);
// What the new look draws the page from (screens_dx_harmony.cpp).
std::string harmony_degree(const AppState&, int slot);      // "ii", "bVII"
std::string harmony_chord(const AppState&, int slot);       // "D MINOR 7"
std::string harmony_root(int note);
void harmony_notes(const AppState&, int slot, int out[4]);
const char* harmony_row_label(int row);                     // rows 0..12
std::string harmony_row_value(const AppState&, int row);    // rows 0..9
bool harmony_supported(const songcore::Instrument&);
bool harmony_fill_phrase(const HarmonyState&, songcore::Phrase&);
// A loaded .ptc goes into the song's first empty slot of bank 3, else bank 4 (the same chord already
// there is reused), and becomes the current slot's shape. False, with h.status set, when both are full.
bool harmony_take_chord(HarmonyState&, songcore::Project&, songcore::Chord chord);
}
