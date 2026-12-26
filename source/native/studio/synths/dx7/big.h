// DX7's settings past the 48 slots (studio/big_synth.h): every byte of the voice (the 155-byte layout of
// dx7_patch::unpack, OP6 first), as extension bytes. Extension byte i is voice byte i for i < 145, with
// value = byte - min (only the transpose has a min: -24, so its byte is the voice's own, 24 = C3); extension byte
// 145 + n switches OP(n+1) on (1) or off (0). Public DX7 voice parameters; no ROM, no voice data.
#pragma once
#include <cstdint>
#include "studio/synth_params.h"
#include "vendor/msfa/fm_core.h"

namespace tw_synth_dx7 {

struct Setting {
    const char* name;
    const char* group;
    int min, max, def;
    const char* const* names;
};

inline constexpr int kVoiceBytes = 145;     // 6 * 21 operator bytes, then 19 voice bytes
inline constexpr int kOpExt = 145;          // + operator number 0..5 (OP1..OP6): on / off
inline constexpr int kExtUsed = 151;
static_assert(kExtUsed <= studio::kSynthExtMax, "DX7's settings must fit the extension bytes");

inline const char* const kCurveNames[] = {"-LIN", "-EXP", "+EXP", "+LIN"};
inline const char* const kModeNames[] = {"Ratio", "Fixed"};
inline const char* const kOnOffNames[] = {"Off", "On"};
inline const char* const kLfoWaveNames[] = {"Triangle", "Saw down", "Saw up", "Square", "Sine", "S&H"};
inline const char* const kAlgorithmNames[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16",
                                              "17", "18", "19", "20", "21", "22", "23", "24", "25", "26", "27", "28", "29", "30", "31", "32"};

// An operator's 21 bytes. The default output level is 99 for OP1 only (the DX7's init voice).
inline constexpr Setting kOpSettings[21] = {
    {"Rate 1", "Envelope", 0, 99, 99, nullptr}, {"Rate 2", "Envelope", 0, 99, 99, nullptr},
    {"Rate 3", "Envelope", 0, 99, 99, nullptr}, {"Rate 4", "Envelope", 0, 99, 99, nullptr},
    {"Level 1", "Envelope", 0, 99, 99, nullptr}, {"Level 2", "Envelope", 0, 99, 99, nullptr},
    {"Level 3", "Envelope", 0, 99, 99, nullptr}, {"Level 4", "Envelope", 0, 99, 0, nullptr},
    {"Breakpoint", "Scaling", 0, 99, 39, nullptr}, {"Left depth", "Scaling", 0, 99, 0, nullptr},
    {"Right depth", "Scaling", 0, 99, 0, nullptr}, {"Left curve", "Scaling", 0, 3, 0, kCurveNames},
    {"Right curve", "Scaling", 0, 3, 0, kCurveNames}, {"Rate scaling", "Scaling", 0, 7, 0, nullptr},
    {"Amp mod sens", "Level", 0, 3, 0, nullptr}, {"Velocity sens", "Level", 0, 7, 0, nullptr},
    {"Output level", "Level", 0, 99, 0, nullptr}, {"Freq mode", "Frequency", 0, 1, 0, kModeNames},
    {"Coarse", "Frequency", 0, 31, 1, nullptr}, {"Fine", "Frequency", 0, 99, 0, nullptr},
    {"Detune", "Frequency", 0, 14, 7, nullptr},
};
inline constexpr int kOpOutputLevel = 16;
inline constexpr Setting kOpOn = {"On", "Level", 0, 1, 1, kOnOffNames};

// The voice's 19 bytes after the operators (bytes 126..144).
inline constexpr Setting kVoiceSettings[19] = {
    {"Pitch rate 1", "Pitch env", 0, 99, 99, nullptr}, {"Pitch rate 2", "Pitch env", 0, 99, 99, nullptr},
    {"Pitch rate 3", "Pitch env", 0, 99, 99, nullptr}, {"Pitch rate 4", "Pitch env", 0, 99, 99, nullptr},
    {"Pitch level 1", "Pitch env", 0, 99, 50, nullptr}, {"Pitch level 2", "Pitch env", 0, 99, 50, nullptr},
    {"Pitch level 3", "Pitch env", 0, 99, 50, nullptr}, {"Pitch level 4", "Pitch env", 0, 99, 50, nullptr},
    {"Algorithm", "Voice", 0, 31, 0, kAlgorithmNames}, {"Feedback", "Voice", 0, 7, 0, nullptr},
    {"Osc key sync", "Voice", 0, 1, 1, kOnOffNames}, {"LFO speed", "LFO", 0, 99, 35, nullptr},
    {"LFO delay", "LFO", 0, 99, 0, nullptr}, {"LFO pitch depth", "LFO", 0, 99, 0, nullptr},
    {"LFO amp depth", "LFO", 0, 99, 0, nullptr}, {"LFO key sync", "LFO", 0, 1, 1, kOnOffNames},
    {"LFO wave", "LFO", 0, 5, 0, kLfoWaveNames}, {"LFO pitch sens", "LFO", 0, 7, 3, nullptr},
    {"Transpose", "Voice", -24, 24, 0, nullptr},
};
inline constexpr int kAlgorithmByte = 134;

inline const Setting& setting_of(int voiceByte) {
    return voiceByte < 126 ? kOpSettings[voiceByte % 21] : kVoiceSettings[voiceByte - 126];
}

// The set bytes over an unpacked voice (the 155-byte layout), clamped to each setting's range; the operator switches
// are applied by the voice (`opOn`: 1 on, 0 off, -1 as the voice has it).
inline void apply_ext(uint8_t* single, const uint8_t* ext, int* opOn) {
    for (int n = 0; n < 6; ++n) opOn[n] = -1;
    if (!ext) return;
    for (int i = 0; i < kVoiceBytes; ++i) {
        if (ext[i] == studio::kExtUnset) continue;
        const Setting& s = setting_of(i);
        const int v = s.min + ext[i];
        single[i] = static_cast<uint8_t>((v > s.max ? s.max : v) - (s.min < 0 ? s.min : 0));
    }
    for (int n = 0; n < 6; ++n)
        if (ext[kOpExt + n] != studio::kExtUnset) opOn[n] = ext[kOpExt + n] ? 1 : 0;
}

// The voice (155 bytes, OP6 first) a sound plays when nothing is set past the slots: the factory voice the Bank and
// Voice controls name, with the knobs' operator edits. `controls` are the 48 resolved slot values. (dx7.cpp)
void own_voice(const int* controls, uint8_t single[155], const uint8_t* fileVoice = nullptr);   // fileVoice: the 128 bytes of a .syx voice, when the instrument has one

// The parts an operator feeds, from the algorithm's bus flags (the core's table): bit n = OP(n+1). outputs: the
// carriers. Feedback is not a link.
inline void routing(int algorithm, uint32_t modulates[6], uint32_t* outputs) {
    for (int n = 0; n < 6; ++n) modulates[n] = 0;
    *outputs = 0;
    uint32_t bus[2] = {0, 0};   // the operators in each bus
    for (int k = 0; k < 6; ++k) {   // core order: OP6 first
        const int f = msfa::FmCore::flags(algorithm, k), me = 5 - k;
        const int in = (f >> 4) & 3, out = f & 3;
        if (in) for (int s = 0; s < 6; ++s) if (bus[in - 1] >> s & 1) modulates[s] |= 1u << me;
        if (out == 0) *outputs |= 1u << me;
        else bus[out - 1] = (f & 4 ? bus[out - 1] : 0u) | (1u << me);
    }
}

}  // namespace tw_synth_dx7
