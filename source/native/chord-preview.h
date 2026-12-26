#pragma once

// The CHORD screen's own preview player (specs/chord-editor.md): four voices that play the chord being
// edited on a built-in sound, whatever the song's instruments are. Not part of any song: mixed after the
// master chain, beside the metronome, live output only.
//
// Threads: the UI thread installs the bank once at start, then calls play()/stop() as often as it likes;
// one atomic word carries the request. The audio thread compares it with what it plays and starts only
// the voices whose note or sound changed, so editing a ringing chord re-strikes just the edited note.

#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace pt {

// One recorded or generated note: mono 16-bit, looped from loopStart to loopEnd when loopEnd > 0.
struct ChordPreviewNote {
    std::vector<int16_t> pcm;
    int sampleRate = 44100;
    int rootMidi   = 60;
    int loopStart  = 0;
    int loopEnd    = 0;
};

struct ChordPreviewSound {
    std::vector<ChordPreviewNote> notes;   // a voice plays the one whose root is nearest
};

// The built-in sounds, in the SOUND row's order. INST (the current instrument) comes after them.
inline constexpr const char* CHORD_SOUND_NAMES[] = {"PIANO", "E.PIANO", "PAD", "STRINGS", "VIOLIN", "BOWED",
                                                     "ORGAN", "HARP", "VIBES"};
inline constexpr int CHORD_SOUND_COUNT = static_cast<int>(sizeof CHORD_SOUND_NAMES / sizeof CHORD_SOUND_NAMES[0]);

// Reads one bundled file (a path under content/) into bytes.
using BundledReader = std::function<bool(const std::string&, std::string&)>;

// The bank: VCSL and VSCO 2 CE notes from content/Preview/Chords/ and the pad and e-piano made here.
// A file that is missing or damaged leaves its sound empty (silent), nothing else.
std::vector<ChordPreviewSound> load_chord_preview_sounds(const BundledReader& read);

// A 16-bit PCM WAV, any channel count (mixed to mono), with its first `smpl` loop if it has one. False
// on anything else. `rootMidi` is left as it was.
bool parse_preview_wav(const std::string& bytes, ChordPreviewNote& out);

class ChordPreview {
public:
    static constexpr int SLOTS  = 4;   // the chord's notes
    static constexpr int VOICES = 8;   // four sounding, four fading out after a re-strike

    // UI thread, once, before the first play(). The bank is never changed afterwards.
    void install(std::vector<ChordPreviewSound> bank);
    bool installed() const { return ready_.load(std::memory_order_acquire); }

    // UI thread. `cents` holds `count` notes (at most four), 100 a MIDI note; calling again with other notes or another
    // sound changes only what differs.
    void play(int sound, const int* cents, int count);
    void stop();

    // Audio thread: adds into `out`. No allocation, no locks.
    void render(float* out, int frames, int channels, float sampleRate);

private:
    struct Voice {
        const ChordPreviewNote* note = nullptr;
        double pos   = 0.0;
        double step  = 0.0;
        float  env   = 0.0f;
        float  attack  = 0.0f;   // per frame, while rising
        float  release = 0.0f;   // per frame, once released; 0 = holding
    };
    void startVoice(int slot, int sound, int cents, float sampleRate);
    void releaseSlot(int slot, float seconds, float sampleRate);

    std::vector<ChordPreviewSound> bank_;
    std::atomic<bool>     ready_{false};
    std::atomic<uint64_t> word_{0};   // bit 63 on, 59-62 sound, 56-58 count, 14 bits of cents a note below

    // Audio thread only.
    uint64_t applied_ = 0;
    Voice    voices_[VOICES];
    int      slotVoice_[SLOTS] = {-1, -1, -1, -1};
};

}  // namespace pt
