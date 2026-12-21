#pragma once
// The Synth Lab's own settings (specs/synth-lab.md "Settings") and its device budget table.
// Kept in <app root>/SynthLab/synthlab.ini, apart from TrackWerk's settings.

#include <array>
#include <cstdint>
#include <string>

#include "effects/instrument-rack.h"

namespace lab {

inline constexpr int kPianoKeys = 48;   // four octaves on the drawn piano
// The default General MIDI SoundFont (never copied into the repository).
inline constexpr const char* kDefaultSoundfont = "H:/Semple Packs/sfzs/GeneralUser-GS/GeneralUser-GS.sf2";
// The most notes TrackWerk sounds at once from live keys (MIDI KEYS POLY 8: one per song track).
inline constexpr int kAppVoices = 8;

// A target device. Its numbers are ESTIMATES from published specs (CPU type, cores, clock, RAM),
// relative to a recent desktop PC core; no device was measured.
struct Device {
    const char* name;
    double      cpuFactor;   // how many times slower than the PC; 0 = UNLIMITED
    int         ramMB;       // 0 = UNLIMITED
    int         voices;      // song voices TrackWerk plays there
    int         cores;       // cores at the speed cpuFactor describes (synth voices on spare cores); 0 = the PC's
    const char* basis;       // where the estimate comes from, for the tooltip
};
int           device_count();
const Device& device(int index);   // clamped

// Which PC key plays each piano key, and which keys move the octave. SDL scancodes, 0 = none.
struct Layout {
    std::array<int, kPianoKeys> keys{};
    int octaveDown = 0, octaveUp = 0;
};
inline constexpr int kLayouts = 2;
// Raised when the split layout's defaults change, so saved edits of the old one are dropped.
inline constexpr int kSplitLayoutVersion = 7;
// The split keyboard plays as a button accordion (specs/accessible-accordion.md): 10 columns (left to
// right on the desk, both hands) of 3 buttons (0 bottom, 1 home, 2 top). Button `col * 3 + row` is piano
// key `col * 3 + row`. Columns 1..9 play notes; the left pinky column 0 holds the function keys.
inline constexpr int kAccordionCols = 10, kAccordionRows = 3, kAccordionKeys = kAccordionCols * kAccordionRows;
const char* layout_name(int index);   // 0 the default (most keyboards), 1 the user's split keyboard
Layout      default_layout(int index);

inline constexpr int kMelodyOctMin = 2, kMelodyOctMax = 5;   // the melody from C2 to C5: its 15 notes stay in MIDI range
inline constexpr int kMaxOutputDb = 24;
struct Settings {
    std::array<Layout, kLayouts> layouts{default_layout(0), default_layout(1)};
    int layout = 0;
    int device = 0;
    int octave = 3;          // the piano's first C is C<octave>
    std::string midiIn;      // the MIDI input's name, empty = none
    std::string soundfont;   // the MIDI player's other parts; empty = GeneralUser GS
    int outputDb = 0;        // the Lab's output boost, 0 to kMaxOutputDb, after everything else
    int scaleRoot = 0, scale = 0;   // single notes: the Key (0 = C) and the Scale menu's entry
    bool visuals = true;     // the synth pictures (specs/synth-visuals.md); off: none drawn
    bool wheelEdits = false; // the mouse wheel changes a knob (at its centre) or a slider (over its line); off: it only scrolls
    int synthCores = -1;     // helper threads for synth voices (specs/synth-cores.md): -1 Auto, 0 off, 1 to 3
    std::string audioOut;    // the audio output device's name, empty = the system's default
    std::string romsDir;     // the ROM engines' folders' parent (roms.h), empty = <app root>/ROMS
    // Gamepad: pad[f] is the button that does button f's job (kPadButtons order); pad[f] == f = as printed.
    std::array<int, 12> pad{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
    // The accordion's switches (specs/accessible-accordion.md).
    bool accSplit = true;        // Split (left chords, right melody), else Both hands
    bool accRightFollow = false;  // Split: the right hand's Follow (the scale fitted to the last chord, from its root)
    bool accChords = false;      // Both hands: every button a chord
    bool accLatch = false;       // a chord keeps sounding after its key is let go
    bool accColour = false;      // add9 / sus4 chords
    int  accStrum = 0;           // 0 together, 1 strum, 2 arp
    // Split's own octaves (Both hands uses `octave`): the chords low / middle / high (-1, 0, 1), and the
    // melody's first C (C<accMelodyOct>, kMelodyOctMin..kMelodyOctMax), an octave above the chords by default.
    int  accChordOct = 0;
    int  accMelodyOct = 4;
    // The left hand's chord set: empty for "In key" (the grid), "preset:<name>" or "user:<file name>".
    std::string accChordSet;
    int  accPage = 0;            // the chord page: 0 (page 1) or 1 (page 2), Enter switches
    // The instrument effects rack of A and B (specs/instrument-effects.md), slot by slot as shown.
    std::array<fxrack::Settings, 2> rack{};
    Layout&       keys() { return layouts[static_cast<size_t>(layout)]; }
    const Layout& keys() const { return layouts[static_cast<size_t>(layout)]; }
};

// The gamepad buttons the mapping covers, in Settings::pad order: SDL's mapping names and what each does.
inline constexpr int kPadButtons = 12;
const char* pad_button(int index);   // "a", "b", ... "dpright"
const char* pad_label(int index);    // "A", "B", ... "D-pad right"
const char* pad_job(int index);      // "press / with D-pad: turn a knob"...

// A missing or unreadable file leaves `out` as it was. Unknown lines are skipped.
bool load_settings(const std::string& path, Settings& out);
bool save_settings(const std::string& path, const Settings& s);
// The piano key a PC key plays in the chosen layout, or -1.
int piano_key_for(const Settings& s, int scancode);

}  // namespace lab
