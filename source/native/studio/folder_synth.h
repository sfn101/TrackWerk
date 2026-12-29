#pragma once
// Folder synths: a synth that lives in its own folder (studio/synths/<name>/, or the Synth Lab's
// synthlab/candidates/<name>/) and is picked up by the build. Moving it in or out of TrackWerk is moving
// the folder and rebuilding; synths/README.md says how to write one.
//
// Each folder has a synth.h that defines, in namespace tw_synth_<name>, a function
//   const studio::FolderSynthInfo& info();
// studio/CMakeLists.txt finds the folders, gives each one its number from synths/registry.txt (a new
// folder gets the next free number, written there once; a number is never reused) and compiles them in.
// A song or preset stores a synth by that number, so one whose folder is gone still loads: it shows
// MISSING SYNTH and plays silence until the folder comes back.
#include <atomic>
#include <cstddef>
#include <vector>
#include <string>
#include <cstdint>

namespace studio {

// Set by an offline render (the Lab's --render-song): a folder synth that builds tables on a worker thread waits for
// them instead of dropping the note, since an offline render runs faster than the worker. Never set in the app.
inline std::atomic<bool> folder_offline{false};

struct RomSpec;   // rom_set.h

// One knob. Values are bytes 0..255, stored in the instrument's synth parameter slots in this order.
struct FolderControl {
    const char* name;
    const char* group;                 // "Oscillators", "Filter", "Envelope"... (pages in the Synth Lab)
    const char* unit;                  // shown after the value: "", "%", "Hz", "s", "st"...
    int         def;                   // 0..255
    int         choices = 0;           // 0: continuous; N: N named choices, value * N / 256
    const char* const* choiceNames = nullptr;
    int         role = 0;              // a studio::ControlRole (synth_controls.h); 0: from the name
    bool        slow = false;          // as SynthControl::slow (synth_controls.h)
};

// A named sound: three macro positions and, optionally, every control's value (controlCount entries).
struct FolderPreset {
    const char* name;
    int         macros[3];
    const int*  controls = nullptr;
};

// The voice. Made in the synth's own memory (zeroed, then placement new, no allocation) when a note of
// the model starts, and used from the audio thread only: no allocation, locks, files or printing.
class FolderVoice {
public:
    virtual ~FolderVoice() = default;
    // A new note at `hz`.
    virtual void start(float hz) = 0;
    // `frames` samples at 48 kHz into `out`, mono, about -1..1. a, b, c: the macros, 0..1.
    // controls[i]: control i's value, 0..255 (defaults already filled in).
    virtual void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) = 0;
    // The instrument's own patch, 128 packed bytes in the DX7 bank layout (songcore Instrument::fmVoice, as
    // FM SYSEX keeps it), or nullptr: called before every render, the bytes valid until the next call. A synth
    // that keeps no patch (all but DX7) ignores it.
    virtual void set_patch(const uint8_t* packed) { (void)packed; }
    // Big synths (big_synth.h): the instrument's settings past the 48 slots, kSynthExtMax bytes (each value - min of its
    // setting, 255 = the sound's own) or nullptr; called with set_patch, valid until the render that follows.
    virtual void set_extra(const uint8_t* ext) { (void)ext; }
    // The note-off, before the next render, for a synth whose info says ownsRelease: it plays its own release
    // from here (a pipe dying away, a pad fading) and must then fall silent; the host neither fades nor cuts it.
    // Without ownsRelease it is never called and the instrument's envelope ends the note.
    virtual void release() {}
    // A stereo synth (FolderSynthInfo::stereo): right after each render(), the same `frames` of the right channel;
    // render()'s `out` is then the left. Mono synths never get it.
    virtual void render_right(float* out, int frames) { (void)out; (void)frames; }
    // The note's velocity, 0..1 (1: full, as a note without a V column), right before start(). A synth whose
    // info says ownsVelocity shapes its level and tone from it; the others may ignore it.
    virtual void set_velocity(float velocity) { (void)velocity; }
    // A chord command's notes, ratios to `hz`, lowest first (at most 4; the first is 1), before start() and every
    // render(); 0: a plain note. Only a synth whose info has playsChord ever gets a count above 0.
    virtual void set_chord(const float* ratios, int count) { (void)ratios; (void)count; }
};

struct FolderSynthInfo {
    const char* name;                  // as on screen: "MD MINI"
    const char* macros[3];
    int         macroCount;            // 0..3
    const FolderControl* controls;
    int         controlCount;          // at most kSynthParams
    int         shownControls;         // the first ones TrackWerk's screens show; the rest are hidden knobs
    const FolderPreset* presets;
    int         presetCount;           // 1..kMaxVariations: its creators' whole bank, never a pick
    bool        struck;                // decays on its own (synth_needs_strike)
    std::size_t voiceBytes;            // at most kFolderVoiceBytes
    std::size_t voiceAlign;            // at most 16
    FolderVoice* (*construct)(void* memory);
    int         macroRoles[3] = {0, 0, 0};   // studio::ControlRole of each macro; 0: from its name
    bool        ownsRelease = false;         // ends its own notes: gets FolderVoice::release() at the note-off
    bool        variesPerNote = false;       // its noise is seeded per note (the voice's own note count), so a
                                             // struck note differs a little from the last: the Lab's check matches
                                             // its second note with a fresh voice's second note (the same seed)
    const RomSpec* rom = nullptr;            // plays from the user's ROM files (rom_set.h); silent until they load
    bool        stereo = false;              // renders left and right (render_right); the host keeps both
    // Velocity, as the hardware: the synth sets the note's level (and tone) from it, so the host does not also
    // scale the level by it. velocityMacro >= 0: that macro is the strike velocity; the host multiplies it by
    // each note's velocity (a note at full velocity plays the macro as before).
    bool        ownsVelocity = false;
    int         velocityMacro = -1;
    // Optional: the name of choice `choice` of control `control`, given every control's value (`controls`, 0..255,
    // a negative one or nullptr meaning its default), or nullptr to show choiceNames. For names that come from the
    // user's files (a ROM synth's loaded banks); the text it returns must stay valid and unchanged for good.
    const char* (*choiceName)(int control, int choice, const int* controls) = nullptr;
    // Optional: a data file the user makes from their own files is absent (every note is silent): the line
    // the Studio shows, or nullptr. ROM synths use `rom` instead.
    const char* (*missing)() = nullptr;
    // One note at a time by nature (a 303, a Minimoog): a chord command plays its root only.
    bool        monophonic = false;
    // Optional: with these control values (as choiceName gets them, defaults filled in) one voice plays a chord
    // command's notes itself, through FolderVoice::set_chord. Otherwise each note gets a voice.
    bool        (*playsChord)(const int* controls) = nullptr;
};

// A bank of N sounds, the favourites first and the rest in the bank's own order: a synth ships every one.
template <int M, int N>
constexpr void favourites_first(const int (&favourites)[M], int (&order)[N]) {
    static_assert(M <= N, "more favourites than sounds");
    int n = 0;
    for (int f : favourites) order[n++] = f;
    for (int i = 0; i < N && n < N; ++i) {
        bool have = false;
        for (int f : favourites) have = have || f == i;
        if (!have) order[n++] = i;
    }
}

inline constexpr int kFirstFolderModel = 128;   // built-in models are 0..127
inline constexpr std::size_t kFolderVoiceBytes = 256 * 1024;   // room for a synth's own effects (PICO M1: 128 KB of delay RAM)

// The synth folder `model` names, or nullptr: not a folder synth, or its folder isn't built.
const FolderSynthInfo* folder_synth(int model);
// A number registry.txt gave a folder synth, whether or not its folder is built now.
bool folder_registered(int model);
// The built folder synths, in number order.
int folder_built_count();
int folder_built_model(int index);
// The app's data folder, where folder synths find the user's files (Sounds/Built-in, ROMS). The host sets it
// before the first folder_synth() call.
void set_data_root(const std::string& root);
const std::string& data_root();
// Reads a file shipped with the program (content/: beside it, or in the APK). The host sets it with the root.
using AssetReader = std::vector<std::uint8_t> (*)(const std::string&);
void set_asset_reader(AssetReader read);
// A synth's data file: the user's copy in Sounds/Built-in, else the shipped content/<file>. Empty: neither.
std::vector<std::uint8_t> read_sound(const std::string& file);
// Off the audio thread, once at start: reads every synth's data file and the user's ROMs (ROMS/<folder>).
void load_user_files();
// Why `model` is silent: its ROMs or its data file are not there. nullptr: it plays.
const char* folder_missing(int model);
// Whether `model` is built from the Synth Lab's candidates (never true in TrackWerk itself).
bool folder_is_candidate(int model);

}  // namespace studio
