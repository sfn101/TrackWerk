// MELLOTRON: the tape replay keyboard of Michi71's PicoVintageSynthCollection (PicoFaceMT, upstream/,
// GPL-3.0-or-later, commit in upstream/COMMIT), as a TrackWerk folder synth (studio/folder_synth.h). Adapter:
// GPL-3.0-or-later. The tapes (Taijiguy's Mellotron M400S recordings, CC BY 4.0) are not compiled in: make-tapes.py
// writes them to Sounds/Built-in/mellotron-tapes.bin and tapes.cpp reads them; without the file every key is silent.
//
// Each TrackWerk voice runs its own engine (a key's tape, three tracks, the capstan's wow and flutter, the head
// filters and the tape saturation) and plays one key of it. The tapes cover G2-F5 (MIDI 43-77) as on the
// instrument; a note outside that plays the nearest end key's tape at the note's pitch, and a slide bends the tape.
//   macro A  Track    the selector: A, A+B, B, B+C, C, anything between blends (read when a note starts)
//   macro B  Tone     treble cut
//   macro C  Wow      the capstan's slow speed drift
// The tape plays its own release at the note-off (ownsRelease): the Release knob, then the spring rewinds it, so a
// key struck again soon plays from where its tape stands, without its attack (Rewind 0: always from the start).
#pragma once
#include <cmath>
#include <new>
#include "studio/folder_synth.h"
#include "tapes.h"
#include "upstream/include/mello/engine.h"

namespace tw_synth_mellotron {

enum Control { kTapeA, kTapeB, kTapeC, kFlutter, kDrive, kClick, kAttack, kRelease,
               kDrag, kLimit, kRewind, kVolume, kCount };
inline constexpr int kShown = 8;
inline constexpr int kLowKey = 43, kHighKey = 77;   // G2..F5, the tapes' keys
inline constexpr float kBendRange = 48.f;           // semitones the engine's bend reaches: notes past the tapes' ends

inline constexpr int kSets = 10;      // the tape sets in the file, in its order
inline constexpr int kPresets = 16;
inline constexpr int tape(int i) { return (i * 256 + 128) / kSets; }   // the middle of tape choice i

inline int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }

class Voice final : public studio::FolderVoice {
public:
    Voice() {
        engine_.init(48000.f);
        engine_.setBendRange(kBendRange);
        for (int& v : last_) v = -1;
    }
    void start(float hz) override {
        if (down_) engine_.noteOff(static_cast<uint8_t>(key_));
        key_ = key_for(hz);
        apply_pending_ = true;
        down_ = true;
    }
    void release() override {
        if (down_) engine_.noteOff(static_cast<uint8_t>(key_));
        down_ = false;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        for (int t = 0; t < 3; ++t)
            if (controls[kTapeA + t] != last_[kTapeA + t]) {
                last_[kTapeA + t] = controls[kTapeA + t];
                engine_.setTrackInstrument(t, controls[kTapeA + t] * mello::kBankSize / 256);
            }
        static const mello::Param kParam[] = {mello::kFlutter, mello::kDrive, mello::kClick, mello::kAttack,
                                              mello::kRelease, mello::kKeyDrag, mello::kTapeLimit, mello::kRewind,
                                              mello::kVolume};
        for (int i = kFlutter; i < kCount; ++i) set(i, kParam[i - kFlutter], controls[i]);
        set(kCount, mello::kTrack, to_byte(a));
        set(kCount + 1, mello::kTone, to_byte(b));
        set(kCount + 2, mello::kWow, to_byte(c));
        bend(hz);
        if (apply_pending_) {   // after the knobs, so the note takes this render's tapes and track
            apply_pending_ = false;
            engine_.noteOn(static_cast<uint8_t>(key_), 100);
        }
        engine_.process(out, frames);
    }

private:
    static float note_for(float hz) { return 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f); }
    static int key_for(float hz) {
        const int k = static_cast<int>(std::lround(note_for(hz)));
        return k < kLowKey ? kLowKey : k > kHighKey ? kHighKey : k;
    }
    void bend(float hz) {
        float b = (note_for(hz) - static_cast<float>(key_)) / kBendRange;
        b = b < -1.f ? -1.f : b > 1.f ? 1.f : b;
        if (b != bend_) { bend_ = b; engine_.pitchBend(b); }   // it recomputes the engine's derived values
    }
    void set(int slot, mello::Param p, int byte) {
        if (byte != last_[slot]) { last_[slot] = byte; engine_.setParam(p, byte / 255.f); }
    }
    mello::Engine engine_;
    int key_ = 60;
    float bend_ = 0.f;
    bool down_ = false, apply_pending_ = false;
    int last_[kCount + 3];
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

inline const studio::FolderSynthInfo& info() {
    load_tapes();   // the first call, at the synth list's making: off the audio thread
    // The ten tape sets of the file make-tapes.py writes, in its order.
    static const char* const kTapes[] = {"Gc3 Brass", "M300A Violins", "M300B Violin", "M400 Cello", "Choir",
                                         "Strings", "Woodwind", "3 Violins", "MKII Brass", "Flute"};
    static const char* const kSwitch[] = {"Off", "On"};
    static const studio::FolderControl kControls[kCount] = {
        {"Tape A", "Tapes", "", tape(9), kSets, kTapes},
        {"Tape B", "Tapes", "", tape(7), kSets, kTapes},
        {"Tape C", "Tapes", "", tape(3), kSets, kTapes},
        {"Flutter", "Motor", "", to_byte(.25f)},
        {"Drive", "Tone", "", to_byte(.2f)},
        {"Click", "Keys", "", to_byte(.4f)},
        {"Attack", "Keys", "", 0},
        {"Release", "Keys", "", to_byte(.12f)},
        // hidden from here on
        {"Drag", "Motor", "", to_byte(.3f)},
        {"Tape limit", "Tape", "", 0, 2, kSwitch},
        {"Rewind", "Tape", "", to_byte(.3f)},
        {"Volume", "Output", "", to_byte(.8f)},
    };
    // A, B, C tapes and the selector: the ten sets alone on track A, then blends of two neighbouring tracks.
    struct Named { const char* name; int a, b, c, track; };
    static const Named kNamed[] = {
        {"Flute", 9, 7, 3, 0},       {"3 Violins", 7, 9, 3, 0},   {"Cello", 3, 7, 9, 0},     {"Choir", 4, 5, 3, 0},
        {"Strings", 5, 4, 3, 0},     {"M300A Violins", 1, 5, 3, 0}, {"M300B Violin", 2, 5, 3, 0}, {"Woodwind", 6, 9, 3, 0},
        {"MKII Brass", 8, 0, 3, 0},  {"Gc3 Brass", 0, 8, 3, 0},   {"Flute+Violins", 9, 7, 3, 64}, {"Violins+Cello", 9, 7, 3, 191},
        {"Choir+Strings", 4, 5, 3, 64}, {"Flute+Choir", 9, 4, 3, 64}, {"Brass+Woodwind", 8, 6, 3, 64}, {"Cello+Choir", 9, 3, 4, 191},
    };
    static_assert(sizeof(kNamed) / sizeof(kNamed[0]) == kPresets, "a folder synth has 1..16 named sounds");
    struct Tables {
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
    };
    // Filled in place: the presets point into the same tables, so a copy would leave them dangling.
    static Tables t{};
    static const bool filled = [] {
        for (int p = 0; p < kPresets; ++p) {
            for (int i = 0; i < kCount; ++i) t.values[p][i] = kControls[i].def;
            t.values[p][kTapeA] = tape(kNamed[p].a);
            t.values[p][kTapeB] = tape(kNamed[p].b);
            t.values[p][kTapeC] = tape(kNamed[p].c);
            t.presets[p] = {kNamed[p].name, {kNamed[p].track, to_byte(.75f), to_byte(.25f)}, t.values[p]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "MELLOTRON", {"Track", "Tone", "Wow"}, 3, kControls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,   // ownsRelease
        false, nullptr, false, false, -1, nullptr,   // no rom, mono, host velocity, fixed names
        []() -> const char* { return load_tapes() ? nullptr : "NEEDS MELLOTRON TAPES: SEE THE MANUAL"; },
    };
    return i;
}

}  // namespace tw_synth_mellotron
