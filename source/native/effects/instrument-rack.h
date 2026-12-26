#pragma once
// The instrument effects rack (specs/instrument-effects.md): 4 slots, each one of 10 effects or empty, run in
// order after the instrument's filter, amp and pan and before the track fader. Stereo in and out. One Rack per
// track the instrument plays on, each with its own state and tails.
//
// Threads: the UI calls set() / move() / set_tempo(); the audio thread calls process(). Settings cross as atomics
// (read once per block). An effect's memory is made by set() the first time a slot picks it, on the UI thread,
// before the slot's effect is published; process() never allocates, locks or does I/O.
#include <array>
#include <atomic>
#include <memory>
#include <string>

namespace fxrack {

enum Effect { NONE, DISTORTION, FILTER, EQ, COMPRESSOR, CHORUS, FLANGER, PHASER, RING, DELAY, REVERB, EFFECT_COUNT };
inline constexpr int kSlots = 4, kKnobs = 4;

// One slot as the user sets it. Knobs and MIX are 0..knob_max (255 but SYNC). Every knob has a stable id
// (effect, index) and range, ready for MODs and the RK1-RK4 commands.
struct SlotSettings {
    int  effect = NONE;
    bool on = true;
    int  mode = 0;
    int  mix = 255;
    std::array<int, kKnobs> knob{};
    bool operator==(const SlotSettings& o) const {
        return effect == o.effect && on == o.on && mode == o.mode && mix == o.mix && knob == o.knob;
    }
    bool operator!=(const SlotSettings& o) const { return !(*this == o); }
};
using Settings = std::array<SlotSettings, kSlots>;

const char*  effect_name(int effect);                  // "DISTORTION"...; "EMPTY" for NONE
int          mode_count(int effect);                   // 0 = no modes
const char*  mode_name(int effect, int mode);
// A knob's name in this mode, or nullptr when the effect (or this mode) has no such knob.
const char*  knob_name(int effect, int mode, int knob);
int          knob_max(int effect, int knob);           // 255, or 12 for the delay's SYNC
std::string  knob_text(int effect, int mode, int knob, int value);   // what the value means ("1.2 kHz", "1/8")
int          main_knob(int effect);                    // what RK1-RK4 move: a knob index, or -1 for MIX
int          main_value(const SlotSettings& s);        // the main knob's value, 0..255 (every main knob spans it)
void         set_main(SlotSettings& s, int byte);
SlotSettings default_slot(int effect);                 // the effect's starting values
SlotSettings clamped(const SlotSettings& s);           // every field in range (settings files are untrusted)

class Rack {
public:
    Rack();
    ~Rack();
    Rack(const Rack&) = delete;
    Rack& operator=(const Rack&) = delete;

    // UI thread. `s` is by position (slot 1..4 as shown); move() keeps each effect's state with it.
    void set(const Settings& s) { prepare(s); apply(s); }
    // set() in its two halves, for an owner that changes instruments on the audio thread: prepare() makes the
    // effects `s` names (it allocates), then apply() switches to them from either thread.
    void prepare(const Settings& s);
    void apply(const Settings& s);
    void move(int from, int to);
    void set_tempo(float bpm);
    // Any slot holding an effect that is on. Empty or all off: the engine leaves the track's sound as it was.
    bool active() const { return active_.load(std::memory_order_acquire); }

    // Audio thread: interleaved stereo, in place.
    void process(float* lr, int frames, float sampleRate);
    void restart();   // every effect starts from silence at the next process()
    // Test and bench helpers (not for the audio thread): is the slot at `position` sleeping (silent input and tail)?
    bool asleep(int position) const;
    // How many blocks the slot at `position` ran its effect (asleep and bypassed blocks don't count).
    long runs(int position) const;

private:
    struct Slot;
    std::array<std::unique_ptr<Slot>, kSlots> slot_;
    std::atomic<unsigned> order_{0x03020100u};   // byte p = the physical slot at position p
    std::atomic<bool> active_{false};
    std::atomic<int> tempo_{120};
    int physical(int position) const { return static_cast<int>((order_.load(std::memory_order_acquire) >> (8 * position)) & 3u); }
};

}  // namespace fxrack
