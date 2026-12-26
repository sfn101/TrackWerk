// Big synths: the control and part lists of the synths with more settings than the 48 slots (D500, PICO D5, DX7)
// and of the operator synths (YM2612, YM2151, OPL3, OPLL), for a screen that shows one part at a time (an Op, a
// partial) and for the checks. Engine side only: no screens here. The design is in specs/studio-redesign.md
// ("Big synths: settings past the 48 slots").
//
// A control is either one of the first 48 slots (`slot`, as before) or one of the extension bytes (`ext`): a byte
// holds `raw - min` (0..254), 255 = "the sound's own" (what the sound's patch or the factory patch has). The real
// value is raw * step. A control with a `part` belongs to one part; `setting` numbers the same setting in every part,
// so a screen can copy or compare "the same knob" of another part (big_same_setting).
#pragma once
#include <cstdint>
#include <vector>
#include "studio/synth_params.h"

namespace studio {

inline constexpr int kBigMaxParts = 8;

struct BigControl {
    const char* name;
    const char* group;                 // the tab
    const char* unit;                  // "", "st", "cents", "dB"...
    int slot;                          // 0..kSynthParams-1: one of the synth's own slots, else -1
    int ext;                           // index into the extension bytes, else -1
    int min, max;                      // raw values, max - min <= 254
    float step;                        // real value = raw * step
    int def;                           // raw: the synth's own default
    int part;                          // -1: the whole synth
    int setting;                       // the same number = the same setting in every part; -1: global
    bool partOn;                       // switches its part on (1) or off (0)
    const char* const* names;          // name of raw min + i, or nullptr
};

struct BigPart {
    const char* name;                  // "Op 1", "Upper P1", "Modulator"
    int onControl;                     // index in controls of the part's on/off control, or -1
    int tone;                          // parts of one tone / pair share a number, else -1
};

// Which part feeds which, from the algorithm / structure the values choose (bit n = part n).
struct BigRouting {
    uint32_t modulates[kBigMaxParts];  // the parts this part modulates (FM) or ring-modulates
    uint32_t outputs;                  // the parts heard directly
    uint32_t paired[kBigMaxParts];     // the part's partner(s) in a pair (a D500 tone's two partials)
};

struct BigSynth {
    const char* name;
    int partCount;
    const BigPart* parts;
    int controlCount;
    const BigControl* controls;
    const char* partNoun;              // "Op", "Partial"
    BigRouting (*route)(const BigSynth&, const SynthParams&, const std::vector<uint8_t>&);
};

// The lists of a model (a folder synth number), or nullptr when it is not a big synth. Built once, on first call; call
// it from the UI thread, never from the audio thread.
const BigSynth* big_synth(int model);

// The raw value of control `c` (own = false: the sound's own, value is the default) and a change of it. `ext` is
// Instrument::studioSynthExt (empty or kSynthExtMax bytes); big_set grows it, big_clear leaves an empty one empty.
int  big_get(const BigControl& c, const SynthParams& p, const std::vector<uint8_t>& ext, bool* own = nullptr);
// What the control shows for a sound (`code`, its model's own named sound or a custom one, with the instrument's
// slot values `p` and extension bytes `ext`): the value set, else the one the sound's own patch has, so an untouched
// control shows the patch's value and a first nudge starts from it (big_get gives the default instead). `exact` =
// false where the number shown is only the nearest step (a D500 preset may hold a fraction, e.g. 56.1). Write with
// big_put, never with big_set, so that the value shown keeps the sound. UI thread only; the last sound's values are
// kept. `fileVoice`: the 128 bytes of the instrument's own .syx voice (Instrument::fmVoice, DX7), or nullptr.
int  big_get_own(const BigSynth& s, int code, int controlIndex, const SynthParams& p, const std::vector<uint8_t>& ext, bool* exact = nullptr, const uint8_t* fileVoice = nullptr);
void big_set(const BigControl& c, SynthParams& p, std::vector<uint8_t>& ext, int raw);
// The screen's write: the sound's own value leaves the control unset (so the sound's data, fraction and all, stays),
// any other value is big_set.
void big_put(const BigSynth& s, int code, int controlIndex, SynthParams& p, std::vector<uint8_t>& ext, int raw, const uint8_t* fileVoice = nullptr);
void big_clear(const BigControl& c, SynthParams& p, std::vector<uint8_t>& ext);

// The control of `part` that is the same setting as `controlIndex`, or -1.
int big_same_setting(const BigSynth& s, int controlIndex, int part);

}  // namespace studio
