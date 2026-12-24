// JX10 adapter (synth.h says what it is). MIT, like mda JX10.
//
// One TrackWerk voice is one JX10 voice: two band-limited (sinc) oscillators, osc 2 subtracted from osc 1 (saw, or a
// pulse when the LFO is set to PWM), noise, the resonant state-variable low-pass and its two envelopes, and the LFO.
// upstream/PluginProcessor.cpp.ref is the reference: update() and the voice loop of processBlock() are ported line by
// line, noteOn() for one voice. JX10 has no effects to leave out. Its amp envelope has a release: the voice owns it.
//
// Macros A, B, C are VCF Freq, VCF Reso and VCF Env (absolute, as stored in each preset). Every other parameter is a
// knob, except: Mode (one TrackWerk voice is one key; legato and glide between keys are TrackWerk's slides), VCF Vel
// (folder synths get no velocity: notes play as with VCF Vel off, the original's own fixed velocity) and Tuning
// (the instrument's fine tune does it). Glide Bend and Glide Rate stay: every note swoops in from Glide Bend.
#include "synth.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>

#include "studio/synth_params.h"

namespace tw_synth_mda_jx10 {
namespace {

constexpr float kRate = 48000.f;
constexpr float kInverseRate = 1.f / kRate;
constexpr float SILENCE = 0.0001f;   // voice choking
constexpr float PI = 3.1415926535897932f;
constexpr float TWOPI = 6.2831853071795864f;
constexpr int LFO_MAX = 32;
constexpr float kTrim = 1.4f;   // first sound peaks about 0.5 at 220 Hz, 3 dB under the DX7, as its neighbours

// JX10's parameter numbers (its createParameterLayout() order, the programs' value order).
enum Param {
    kOscMix, kOscTune, kOscFine, kMode, kGlideRate, kGlideBend, kVcfFreq, kVcfReso, kVcfEnv, kVcfLfo, kVcfVel,
    kVcfAtt, kVcfDec, kVcfSus, kVcfRel, kEnvAtt, kEnvDec, kEnvSus, kEnvRel, kLfoRate, kVibrato, kNoise, kOctave,
    kTuning, kParams
};

const char* const kOctaveNames[] = {"-2 oct", "-1 oct", "0", "+1 oct", "+2 oct"};

struct Knob { int param; const char* name; const char* group; int choices; const char* const* names; };
inline constexpr Knob kKnobs[] = {
    {kOscMix, "Osc mix", "Oscillators", 0, nullptr},       {kOscTune, "Osc 2 tune", "Oscillators", 0, nullptr},
    {kOscFine, "Osc 2 fine", "Oscillators", 0, nullptr},   {kGlideBend, "Glide bend", "Oscillators", 0, nullptr},
    {kGlideRate, "Glide rate", "Oscillators", 0, nullptr}, {kVcfLfo, "Filter LFO", "Filter", 0, nullptr},
    {kVcfAtt, "Filter attack", "Filter envelope", 0, nullptr}, {kVcfDec, "Filter decay", "Filter envelope", 0, nullptr},
    {kEnvAtt, "Attack", "Amp envelope", 0, nullptr},       {kEnvDec, "Decay", "Amp envelope", 0, nullptr},
    {kEnvSus, "Sustain", "Amp envelope", 0, nullptr},      {kEnvRel, "Release", "Amp envelope", 0, nullptr},
    // hidden from here on
    {kVcfSus, "Filter sustain", "Filter envelope", 0, nullptr}, {kVcfRel, "Filter release", "Filter envelope", 0, nullptr},
    {kLfoRate, "LFO rate", "LFO", 0, nullptr},             {kVibrato, "PWM < > vibrato", "LFO", 0, nullptr},
    {kNoise, "Noise", "Oscillators", 0, nullptr},          {kOctave, "Octave", "Output", 5, kOctaveNames},
};
inline constexpr int kCount = static_cast<int>(sizeof(kKnobs) / sizeof(kKnobs[0]));
inline constexpr int kShown = 12;
inline constexpr int kMacroParam[3] = {kVcfFreq, kVcfReso, kVcfEnv};
static_assert(kCount <= studio::kSynthParams, "a folder synth has at most kSynthParams knobs");

// All 52 factory programs (createPrograms(), values copied unchanged; the [SA] / [ZF] author tags left out): 16 favourites,
// then the rest.
struct Program { const char* name; float v[kParams]; };
const Program kPrograms[] = {
    {"5th Sweep Pad", {1.0f, 0.37f, 0.25f, 0.3f, 0.32f, 0.5f, 0.9f, 0.6f, 0.12f, 0.0f, 0.5f, 0.9f, 0.89f, 0.9f, 0.73f, 0.0f, 0.5f, 1.0f, 0.71f, 0.81f, 0.65f, 0.0f, 0.5f, 0.5f}},
    {"Echo Pad", {0.88f, 0.51f, 0.5f, 0.0f, 0.49f, 0.5f, 0.46f, 0.76f, 0.69f, 0.1f, 0.69f, 1.0f, 0.86f, 0.76f, 0.57f, 0.3f, 0.8f, 0.68f, 0.66f, 0.79f, 0.13f, 0.25f, 0.45f, 0.5f}},
    {"Solid Backing", {1.0f, 0.26f, 0.14f, 0.0f, 0.35f, 0.5f, 0.3f, 0.25f, 0.7f, 0.0f, 0.63f, 0.0f, 0.35f, 0.0f, 0.25f, 0.0f, 0.5f, 1.0f, 0.3f, 0.81f, 0.5f, 0.5f, 0.5f, 0.5f}},
    {"808 State Lead", {1.0f, 0.65f, 0.24f, 0.4f, 0.34f, 0.85f, 0.65f, 0.63f, 0.75f, 0.16f, 0.5f, 0.0f, 0.3f, 0.0f, 0.25f, 0.17f, 0.5f, 1.0f, 0.03f, 0.81f, 0.5f, 0.0f, 0.68f, 0.5f}},
    {"Detuned Techno Lead", {0.84f, 0.51f, 0.15f, 0.45f, 0.41f, 0.42f, 0.54f, 0.01f, 0.58f, 0.21f, 0.67f, 0.0f, 0.09f, 1.0f, 0.25f, 0.2f, 0.85f, 1.0f, 0.3f, 0.83f, 0.09f, 0.4f, 0.49f, 0.5f}},
    {"Hard Lead", {0.71f, 0.75f, 0.53f, 0.18f, 0.24f, 1.0f, 0.56f, 0.52f, 0.69f, 0.19f, 0.7f, 1.0f, 0.14f, 0.65f, 0.95f, 0.07f, 0.91f, 1.0f, 0.15f, 0.84f, 0.33f, 0.0f, 0.49f, 0.5f}},
    {"Bubble", {0.0f, 0.25f, 0.43f, 0.0f, 0.71f, 0.48f, 0.23f, 0.77f, 0.8f, 0.32f, 0.63f, 0.4f, 0.18f, 0.66f, 0.14f, 0.0f, 0.38f, 0.65f, 0.16f, 0.48f, 0.5f, 0.0f, 0.67f, 0.5f}},
    {"303 Saw Bass", {0.0f, 0.51f, 0.5f, 0.83f, 0.49f, 0.5f, 0.55f, 0.75f, 0.69f, 0.35f, 0.5f, 0.0f, 0.56f, 0.0f, 0.56f, 0.0f, 0.8f, 1.0f, 0.24f, 0.26f, 0.49f, 0.0f, 0.07f, 0.5f}},
    {"Analog Bass", {1.0f, 0.25f, 0.2f, 0.81f, 0.19f, 0.5f, 0.3f, 0.51f, 0.85f, 0.09f, 0.0f, 0.0f, 0.88f, 0.0f, 0.21f, 0.0f, 0.5f, 1.0f, 0.46f, 0.81f, 0.5f, 0.0f, 0.27f, 0.5f}},
    {"Wobble Bass", {1.0f, 0.26f, 0.22f, 0.64f, 0.82f, 0.59f, 0.72f, 0.47f, 0.34f, 0.34f, 0.82f, 0.2f, 0.69f, 1.0f, 0.15f, 0.09f, 0.5f, 1.0f, 0.07f, 0.81f, 0.46f, 0.0f, 0.24f, 0.5f}},
    {"Synth Strings", {1.0f, 0.51f, 0.24f, 0.0f, 0.0f, 0.35f, 0.42f, 0.26f, 0.75f, 0.14f, 0.69f, 0.0f, 0.67f, 0.55f, 0.97f, 0.82f, 0.7f, 1.0f, 0.42f, 0.84f, 0.67f, 0.3f, 0.47f, 0.5f}},
    {"Hard Organ", {0.89f, 0.91f, 0.37f, 0.0f, 0.35f, 0.5f, 0.51f, 0.62f, 0.54f, 0.0f, 0.0f, 0.0f, 0.37f, 0.0f, 1.0f, 0.04f, 0.08f, 0.72f, 0.04f, 0.77f, 0.49f, 0.0f, 0.58f, 0.5f}},
    {"Synth Brass", {0.4f, 0.51f, 0.25f, 0.0f, 0.3f, 0.28f, 0.39f, 0.15f, 0.75f, 0.0f, 0.5f, 0.39f, 0.3f, 0.82f, 0.25f, 0.33f, 0.74f, 0.76f, 0.41f, 0.81f, 0.47f, 0.23f, 0.5f, 0.5f}},
    {"Power PWM", {1.0f, 0.27f, 0.22f, 0.0f, 0.35f, 0.5f, 0.82f, 0.13f, 0.75f, 0.0f, 0.0f, 0.24f, 0.3f, 0.88f, 0.34f, 0.0f, 0.5f, 1.0f, 0.48f, 0.71f, 0.37f, 0.0f, 0.35f, 0.5f}},
    {"Soft E.Piano", {0.31f, 0.51f, 0.43f, 0.0f, 0.35f, 0.5f, 0.34f, 0.26f, 0.53f, 0.0f, 0.63f, 0.0f, 0.22f, 0.0f, 0.39f, 0.0f, 0.8f, 0.0f, 0.44f, 0.81f, 0.51f, 0.0f, 0.5f, 0.5f}},
    {"Steel Drums", {0.81f, 0.76f, 0.19f, 0.0f, 0.18f, 0.7f, 0.4f, 0.3f, 0.54f, 0.17f, 0.4f, 0.0f, 0.42f, 0.23f, 0.47f, 0.12f, 0.48f, 0.0f, 0.49f, 0.53f, 0.36f, 0.34f, 0.56f, 0.5f}},
    // The rest of the bank, in its order.
    {"Space Chimes", {0.88f, 0.51f, 0.5f, 0.16f, 0.49f, 0.5f, 0.49f, 0.82f, 0.66f, 0.08f, 0.89f, 0.85f, 0.69f, 0.76f, 0.47f, 0.12f, 0.22f, 0.55f, 0.66f, 0.89f, 0.34f, 0.0f, 1.0f, 0.5f}},
    {"Velocity Backing", {0.41f, 0.5f, 0.79f, 0.0f, 0.08f, 0.32f, 0.49f, 0.01f, 0.34f, 0.0f, 0.93f, 0.61f, 0.87f, 1.0f, 0.93f, 0.11f, 0.48f, 0.98f, 0.32f, 0.81f, 0.5f, 0.0f, 0.5f, 0.5f}},
    {"Rubber Backing", {0.29f, 0.76f, 0.26f, 0.0f, 0.18f, 0.76f, 0.35f, 0.15f, 0.77f, 0.14f, 0.54f, 0.0f, 0.42f, 0.13f, 0.21f, 0.0f, 0.56f, 0.0f, 0.32f, 0.2f, 0.58f, 0.22f, 0.53f, 0.5f}},
    {"Mono Glide", {0.0f, 0.25f, 0.5f, 1.0f, 0.46f, 0.5f, 0.51f, 0.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.3f, 0.0f, 0.25f, 0.37f, 0.5f, 1.0f, 0.38f, 0.81f, 0.62f, 0.0f, 0.5f, 0.5f}},
    {"Monosynth", {0.62f, 0.26f, 0.51f, 0.79f, 0.35f, 0.54f, 0.64f, 0.39f, 0.51f, 0.65f, 0.0f, 0.07f, 0.52f, 0.24f, 0.84f, 0.13f, 0.3f, 0.76f, 0.21f, 0.58f, 0.3f, 0.0f, 0.36f, 0.5f}},
    {"Moogcury Lite", {0.81f, 1.0f, 0.21f, 0.78f, 0.15f, 0.35f, 0.39f, 0.17f, 0.69f, 0.4f, 0.62f, 0.0f, 0.47f, 0.19f, 0.37f, 0.0f, 0.5f, 0.2f, 0.33f, 0.38f, 0.53f, 0.0f, 0.12f, 0.5f}},
    {"Gangsta Whine", {0.0f, 0.51f, 0.52f, 0.96f, 0.44f, 0.5f, 0.41f, 0.46f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.25f, 0.15f, 0.5f, 1.0f, 0.32f, 0.81f, 0.49f, 0.0f, 0.83f, 0.5f}},
    {"Higher Synth", {0.48f, 0.51f, 0.22f, 0.0f, 0.0f, 0.5f, 0.5f, 0.47f, 0.73f, 0.3f, 0.8f, 0.0f, 0.1f, 0.0f, 0.07f, 0.0f, 0.42f, 0.0f, 0.22f, 0.21f, 0.59f, 0.16f, 0.98f, 0.5f}},
    {"303 Square Bass", {0.75f, 0.51f, 0.5f, 0.83f, 0.49f, 0.5f, 0.55f, 0.75f, 0.69f, 0.35f, 0.5f, 0.14f, 0.49f, 0.0f, 0.39f, 0.0f, 0.8f, 1.0f, 0.24f, 0.26f, 0.49f, 0.0f, 0.07f, 0.5f}},
    {"Analog Bass 2", {1.0f, 0.25f, 0.2f, 0.72f, 0.19f, 0.86f, 0.48f, 0.43f, 0.94f, 0.0f, 0.8f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.61f, 1.0f, 0.32f, 0.81f, 0.5f, 0.0f, 0.27f, 0.5f}},
    {"Low Pulses", {0.97f, 0.26f, 0.3f, 0.0f, 0.35f, 0.5f, 0.8f, 0.4f, 0.52f, 0.0f, 0.5f, 0.0f, 0.77f, 0.0f, 0.25f, 0.0f, 0.5f, 1.0f, 0.3f, 0.81f, 0.16f, 0.0f, 0.0f, 0.5f}},
    {"Sine Infra-Bass", {0.0f, 0.25f, 0.5f, 0.65f, 0.35f, 0.5f, 0.33f, 0.76f, 0.53f, 0.0f, 0.5f, 0.0f, 0.3f, 0.0f, 0.25f, 0.0f, 0.55f, 0.25f, 0.3f, 0.81f, 0.52f, 0.0f, 0.14f, 0.5f}},
    {"Squelch Bass", {1.0f, 0.26f, 0.22f, 0.71f, 0.35f, 0.5f, 0.67f, 0.7f, 0.26f, 0.0f, 0.5f, 0.48f, 0.69f, 1.0f, 0.15f, 0.0f, 0.5f, 1.0f, 0.07f, 0.81f, 0.46f, 0.0f, 0.24f, 0.5f}},
    {"Rubber Bass", {0.49f, 0.25f, 0.66f, 0.81f, 0.35f, 0.5f, 0.36f, 0.15f, 0.75f, 0.2f, 0.5f, 0.0f, 0.38f, 0.0f, 0.25f, 0.0f, 0.6f, 1.0f, 0.22f, 0.19f, 0.5f, 0.0f, 0.17f, 0.5f}},
    {"Soft Pick Bass", {0.37f, 0.51f, 0.77f, 0.71f, 0.22f, 0.5f, 0.33f, 0.47f, 0.71f, 0.16f, 0.59f, 0.0f, 0.0f, 0.0f, 0.25f, 0.04f, 0.58f, 0.0f, 0.22f, 0.15f, 0.44f, 0.33f, 0.15f, 0.5f}},
    {"Fretless Bass", {0.5f, 0.51f, 0.17f, 0.8f, 0.34f, 0.5f, 0.51f, 0.0f, 0.58f, 0.0f, 0.67f, 0.0f, 0.09f, 0.0f, 0.25f, 0.2f, 0.85f, 0.0f, 0.3f, 0.81f, 0.7f, 0.0f, 0.0f, 0.5f}},
    {"Whistler", {0.23f, 0.51f, 0.38f, 0.0f, 0.35f, 0.5f, 0.33f, 1.0f, 0.5f, 0.0f, 0.5f, 0.0f, 0.29f, 0.0f, 0.25f, 0.68f, 0.39f, 0.58f, 0.36f, 0.81f, 0.64f, 0.38f, 0.92f, 0.5f}},
    {"Very Soft Pad", {0.39f, 0.51f, 0.27f, 0.38f, 0.12f, 0.5f, 0.35f, 0.78f, 0.5f, 0.0f, 0.5f, 0.0f, 0.3f, 0.0f, 0.25f, 0.35f, 0.5f, 0.8f, 0.7f, 0.81f, 0.5f, 0.0f, 0.5f, 0.5f}},
    {"Pizzicato", {0.0f, 0.25f, 0.5f, 0.0f, 0.35f, 0.5f, 0.23f, 0.2f, 0.75f, 0.0f, 0.5f, 0.0f, 0.22f, 0.0f, 0.25f, 0.0f, 0.47f, 0.0f, 0.3f, 0.81f, 0.5f, 0.8f, 0.5f, 0.5f}},
    {"Synth Strings 2", {0.75f, 0.51f, 0.29f, 0.0f, 0.49f, 0.5f, 0.55f, 0.16f, 0.69f, 0.08f, 0.2f, 0.76f, 0.29f, 0.76f, 1.0f, 0.46f, 0.8f, 1.0f, 0.39f, 0.79f, 0.27f, 0.0f, 0.68f, 0.5f}},
    {"Leslie Organ", {0.0f, 0.5f, 0.53f, 0.0f, 0.13f, 0.39f, 0.38f, 0.74f, 0.54f, 0.2f, 0.0f, 0.0f, 0.55f, 0.52f, 0.31f, 0.0f, 0.17f, 0.73f, 0.28f, 0.87f, 0.24f, 0.0f, 0.29f, 0.5f}},
    {"Click Organ", {0.5f, 0.77f, 0.52f, 0.0f, 0.35f, 0.5f, 0.44f, 0.5f, 0.65f, 0.16f, 0.0f, 0.0f, 0.0f, 0.18f, 0.0f, 0.0f, 0.75f, 0.8f, 0.0f, 0.81f, 0.49f, 0.0f, 0.44f, 0.5f}},
    {"Bass Clarinet", {1.0f, 0.51f, 0.51f, 0.37f, 0.0f, 0.5f, 0.51f, 0.1f, 0.5f, 0.11f, 0.5f, 0.0f, 0.0f, 0.0f, 0.25f, 0.35f, 0.65f, 0.65f, 0.32f, 0.79f, 0.49f, 0.2f, 0.35f, 0.5f}},
    {"Trumpet", {0.0f, 0.51f, 0.51f, 0.82f, 0.06f, 0.5f, 0.57f, 0.0f, 0.32f, 0.15f, 0.5f, 0.21f, 0.15f, 0.0f, 0.25f, 0.24f, 0.6f, 0.8f, 0.1f, 0.75f, 0.55f, 0.25f, 0.69f, 0.5f}},
    {"Soft Horn", {0.12f, 0.9f, 0.67f, 0.0f, 0.35f, 0.5f, 0.5f, 0.21f, 0.29f, 0.12f, 0.6f, 0.0f, 0.35f, 0.36f, 0.25f, 0.08f, 0.5f, 1.0f, 0.27f, 0.83f, 0.51f, 0.1f, 0.25f, 0.5f}},
    {"Brass Section", {0.43f, 0.76f, 0.23f, 0.0f, 0.28f, 0.36f, 0.5f, 0.0f, 0.59f, 0.0f, 0.5f, 0.24f, 0.16f, 0.91f, 0.08f, 0.17f, 0.5f, 0.8f, 0.45f, 0.81f, 0.5f, 0.0f, 0.58f, 0.5f}},
    {"Detuned Syn Brass", {0.68f, 0.5f, 0.93f, 0.0f, 0.31f, 0.62f, 0.26f, 0.07f, 0.85f, 0.0f, 0.66f, 0.0f, 0.83f, 0.0f, 0.05f, 0.0f, 0.75f, 0.54f, 0.32f, 0.76f, 0.37f, 0.29f, 0.56f, 0.5f}},
    {"Water Velocity", {0.76f, 0.51f, 0.35f, 0.0f, 0.49f, 0.5f, 0.87f, 0.67f, 1.0f, 0.32f, 0.09f, 0.95f, 0.56f, 0.72f, 1.0f, 0.04f, 0.76f, 0.11f, 0.46f, 0.88f, 0.72f, 0.0f, 0.38f, 0.5f}},
    {"Ghost", {0.75f, 0.51f, 0.24f, 0.45f, 0.16f, 0.48f, 0.38f, 0.58f, 0.75f, 0.16f, 0.81f, 0.0f, 0.3f, 0.4f, 0.31f, 0.37f, 0.5f, 1.0f, 0.54f, 0.85f, 0.83f, 0.43f, 0.46f, 0.5f}},
    {"Thumb Piano", {0.72f, 0.82f, 1.0f, 0.0f, 0.35f, 0.5f, 0.37f, 0.47f, 0.54f, 0.0f, 0.5f, 0.0f, 0.45f, 0.0f, 0.39f, 0.0f, 0.39f, 0.0f, 0.48f, 0.81f, 0.6f, 0.0f, 0.71f, 0.5f}},
    {"Car Horn", {0.57f, 0.49f, 0.31f, 0.0f, 0.35f, 0.5f, 0.46f, 0.0f, 0.68f, 0.0f, 0.5f, 0.46f, 0.3f, 1.0f, 0.23f, 0.3f, 0.5f, 1.0f, 0.31f, 1.0f, 0.38f, 0.0f, 0.5f, 0.5f}},
    {"Helicopter", {0.0f, 0.25f, 0.5f, 0.0f, 0.35f, 0.5f, 0.08f, 0.36f, 0.69f, 1.0f, 0.5f, 1.0f, 1.0f, 0.0f, 1.0f, 0.96f, 0.5f, 1.0f, 0.92f, 0.97f, 0.5f, 1.0f, 0.0f, 0.5f}},
    {"Arctic Wind", {0.0f, 0.25f, 0.5f, 0.0f, 0.35f, 0.5f, 0.16f, 0.85f, 0.5f, 0.28f, 0.5f, 0.37f, 0.3f, 0.0f, 0.25f, 0.89f, 0.5f, 1.0f, 0.89f, 0.24f, 0.5f, 1.0f, 1.0f, 0.5f}},
    {"Thip", {1.0f, 0.37f, 0.51f, 0.0f, 0.35f, 0.5f, 0.0f, 1.0f, 0.97f, 0.0f, 0.5f, 0.02f, 0.2f, 0.0f, 0.2f, 0.0f, 0.46f, 0.0f, 0.3f, 0.81f, 0.5f, 0.78f, 0.48f, 0.5f}},
    {"Synth Tom", {0.0f, 0.25f, 0.5f, 0.0f, 0.76f, 0.94f, 0.3f, 0.33f, 0.76f, 0.0f, 0.68f, 0.0f, 0.59f, 0.0f, 0.59f, 0.1f, 0.5f, 0.0f, 0.5f, 0.81f, 0.5f, 0.7f, 0.0f, 0.5f}},
    {"Squelchy Frog", {0.5f, 0.41f, 0.23f, 0.45f, 0.77f, 0.0f, 0.4f, 0.65f, 0.95f, 0.0f, 0.5f, 0.33f, 0.5f, 0.0f, 0.25f, 0.0f, 0.7f, 0.65f, 0.18f, 0.32f, 1.0f, 0.0f, 0.06f, 0.5f}},
};
inline constexpr int kPresets = static_cast<int>(sizeof(kPrograms) / sizeof(kPrograms[0]));

int to_byte(float v) { return static_cast<int>(std::lround((v < 0.f ? 0.f : v > 1.f ? 1.f : v) * 255.f)); }
// Octave is read as floor(4.9 * value): a choice gets the middle of its step, a program's value its own step.
int value_to_byte(const Knob& k, float v) {
    if (!k.choices) return to_byte(v);
    int s = static_cast<int>(std::floor(v * 4.9f));
    s = s < 0 ? 0 : s >= k.choices ? k.choices - 1 : s;
    return (s * 256 + 128) / k.choices;
}
float byte_to_value(const Knob& k, int byte) { return k.choices ? (byte * k.choices / 256 + 0.5f) / 4.9f : byte / 255.f; }

// JX10's Voice struct, the fields one voice uses.
struct JxVoice {
    float period, target, detune;
    float p1, pmax1, dp1, sin01, sin11, sinx1, dc1, lev1;
    float p2, pmax2, dp2, sin02, sin12, sinx2, dc2, lev2;
    float saw, fc, ff, f0, f1, f2;
    float env, envd, envl, fenv, fenvd, fenvl;
};

class Voice final : public studio::FolderVoice {
public:
    Voice() {
        for (float& v : param_) v = 0.5f;   // Tuning stays at its middle; the rest come in render()
        for (int& v : last_) v = -1;
        v_.dp1 = v_.dp2 = 1.f;               // resetState()
    }
    void start(float) override { strike_ = true; }   // the key goes down in render(), once the voice has this patch
    void release() override {
        strike_ = false;
        v_.envl = 0.f;
        v_.envd = envRelease_;
        v_.fenvl = 0.f;
        v_.fenvd = filterRelease_;
    }
    void render(float* out, int frames, float hz, float a, float b, float c, const int* controls) override {
        bool changed = false;
        for (int i = 0; i < kCount; ++i)
            if (controls[i] != last_[i]) {
                last_[i] = controls[i];
                param_[kKnobs[i].param] = byte_to_value(kKnobs[i], controls[i]);
                changed = true;
            }
        const float macro[3] = {a, b, c};
        for (int m = 0; m < 3; ++m) {
            const int byte = to_byte(macro[m]);
            if (byte != last_[kCount + m]) { last_[kCount + m] = byte; param_[kMacroParam[m]] = byte / 255.f; changed = true; }
        }
        if (changed) update();
        // The pitch follows hz all the time (bends and slides), the key-tracked cutoff with it, as JX10's pitch bend does.
        const float note = 69.f + 12.f * std::log2((hz < 8.f ? 8.f : hz) / 440.f);
        v_.target = period_for(note);
        v_.fc = 1.f / v_.target;
        if (strike_) { strike_ = false; note_on(); }
        if (v_.env <= SILENCE) {   // nothing sounding: JX10 writes silence
            for (int i = 0; i < frames; ++i) out[i] = 0.f;
            return;
        }
        JxVoice* V = &v_;
        const float fq = filterQ_;
        const float fx = 1.97f - 0.85f * fq;
        float sine = std::sin(lfo_);
        float fmod = filterMultiplier_ + filterLFODepth_ * sine;
        float pwm = 1.0f + sine * pwmDepth_;
        float vib = 1.0f + sine * vibrato_;
        for (int n = 0; n < frames; ++n) {
            float o = 0.0f;
            noiseSeed_ = noiseSeed_ * 196314165u + 907633515u;
            const uint32_t r = (noiseSeed_ & 0x7FFFFFu) + 0x40000000u;
            float noise;
            std::memcpy(&noise, &r, sizeof noise);
            noise = noiseMix_ * (noise - 3.0f);
            if (--lfoStep_ < 0) {
                lfo_ += lfoInc_;
                if (lfo_ > PI) lfo_ -= TWOPI;
                sine = std::sin(lfo_);
                fmod = filterMultiplier_ + filterLFODepth_ * sine;
                pwm = 1.0f + sine * pwmDepth_;
                vib = 1.0f + sine * vibrato_;
                lfoStep_ = LFO_MAX;
            }
            if (V->env > SILENCE) {
                const float hpf = 0.997f;
                const float min = 1.0f;
                float x1 = V->p1 + V->dp1;
                if (x1 > min) {
                    if (x1 > V->pmax1) {
                        x1 = V->pmax1 + V->pmax1 - x1;
                        V->dp1 = -V->dp1;
                    }
                    V->p1 = x1;
                    x1 = V->sin01 * V->sinx1 - V->sin11;
                    V->sin11 = V->sin01;
                    V->sin01 = x1;
                    x1 = x1 / V->p1;
                } else {
                    V->dp1 = V->period * vib;
                    V->p1 = x1 = -x1;
                    V->pmax1 = std::floor(0.5f + V->dp1) - 0.5f;
                    V->dc1 = -0.5f * V->lev1 / V->pmax1;
                    V->pmax1 *= PI;
                    V->dp1 = V->pmax1 / V->dp1;
                    V->sin01 = V->lev1 * std::sin(x1);
                    V->sin11 = V->lev1 * std::sin(x1 - V->dp1);
                    V->sinx1 = 2.0f * std::cos(V->dp1);
                    if (x1 * x1 > 0.1f) x1 = V->sin01 / x1;
                    else x1 = V->lev1;
                }
                float x2 = V->p2 + V->dp2;
                if (x2 > min) {
                    if (x2 > V->pmax2) {
                        x2 = V->pmax2 + V->pmax2 - x2;
                        V->dp2 = -V->dp2;
                    }
                    V->p2 = x2;
                    x2 = V->sin02 * V->sinx2 - V->sin12;
                    V->sin12 = V->sin02;
                    V->sin02 = x2;
                    x2 = x2 / V->p2;
                } else {
                    V->dp2 = V->period * V->detune * pwm;
                    V->p2 = x2 = -x2;
                    V->pmax2 = std::floor(0.5f + V->dp2) - 0.5f;
                    V->dc2 = -0.5f * V->lev2 / V->pmax2;
                    V->pmax2 *= PI;
                    V->dp2 = V->pmax2 / V->dp2;
                    V->sin02 = V->lev2 * std::sin(x2);
                    V->sin12 = V->lev2 * std::sin(x2 - V->dp2);
                    V->sinx2 = 2.0f * std::cos(V->dp2);
                    if (x2 * x2 > 0.1f) x2 = V->sin02 / x2;
                    else x2 = V->lev2;
                }
                V->saw = V->saw * hpf + V->dc1 + x1 - V->dc2 - x2;
                const float x = V->saw + noise;
                V->env += V->envd * (V->envl - V->env);
                if (lfoStep_ == LFO_MAX) {
                    if (V->env + V->envl > 3.0f) {
                        V->envd = envDecay_;
                        V->envl = envSustain_;
                    }
                    V->fenv += V->fenvd * (V->fenvl - V->fenv);
                    if (V->fenv + V->fenvl > 3.0f) {
                        V->fenvd = filterDecay_;
                        V->fenvl = filterSustain_;
                    }
                    filterZip_ += 0.005f * (fmod - filterZip_);
                    float y = V->fc * std::exp(filterZip_ + filterEnvDepth_ * V->fenv);
                    if (y < 0.005f) y = 0.005f;
                    V->ff = y;
                    V->period += glideRate_ * (V->target - V->period);
                }
                if (V->ff > fx) V->ff = fx;
                V->f0 += V->ff * V->f1;
                V->f1 -= V->ff * (V->f0 + fq * V->f1 - x - V->f2);
                V->f1 -= 0.2f * V->f1 * V->f1 * V->f1;
                V->f2 = x;
                o += V->env * V->f0;
            }
            out[n] = o * kTrim;
        }
        if (V->env < SILENCE) {   // the end of processBlock(): a finished voice is cleared
            V->env = V->envl = 0.f;
            V->f0 = V->f1 = V->f2 = V->ff = 0.f;
        }
    }

private:
    // noteOn()'s period: _tune * exp(-ln2/12 * note), doubled until both oscillators are above 3 samples.
    float period_for(float note) const {
        float p = tune_ * std::exp(-0.05776226505f * note);
        while (p < 3.0f || (p * detune_) < 3.0f) p += p;
        return p;
    }
    // noteOn() for one voice in POLY mode (no other key held, so no legato distance), velocity off (80).
    void note_on() {
        const float p = v_.target;
        v_.detune = detune_;
        v_.period = p * std::pow(1.059463094359f, -glideBend_);
        if (v_.period < 3.0f) v_.period = 3.0f;
        const float vel = 0.004f * float((80 + 64) * (80 + 64)) - 8.0f;
        v_.lev1 = volumeTrim_ * kVolume * vel;
        v_.lev2 = v_.lev1 * oscMix_;
        if (param_[kVibrato] < 0.5f) {   // PWM: osc 2 starts half a period after osc 1
            float q = 0.0f;
            if (v_.dp1 > 0.0f) {
                q = v_.pmax1 + v_.pmax1 - v_.p1;
                v_.dp2 = -v_.dp1;
            } else {
                q = v_.p1;
                v_.dp2 = v_.dp1;
            }
            v_.p2 = v_.pmax2 = q + PI * v_.period;
            v_.dc2 = 0.0f;
            v_.sin02 = 0.0f;
            v_.sin12 = 0.0f;
            v_.sinx2 = 0.0f;
        }
        v_.env += SILENCE + SILENCE;
        v_.envl = 2.0f;
        v_.envd = envAttack_;
        v_.fenvl = 2.0f;
        v_.fenvd = filterAttack_;
    }
    // update(), from param_ (Mode, VCF Vel and the MIDI controllers are left at their fixed values).
    void update() {
        const float* P = param_;
        oscMix_ = P[kOscMix];
        const float semi = std::floor(48.0f * P[kOscTune]) - 24.0f;
        float cent = 15.876f * P[kOscFine] - 7.938f;
        cent = 0.1f * std::floor(cent * cent * cent);
        detune_ = std::pow(1.059463094359f, -semi - 0.01f * cent);
        const float inverseUpdateRate = kInverseRate * LFO_MAX;
        if (P[kGlideRate] < 0.02f) glideRate_ = 1.0f;
        else glideRate_ = 1.0f - std::exp(-inverseUpdateRate * std::exp(6.0f - 7.0f * P[kGlideRate]));
        glideBend_ = 6.604f * P[kGlideBend] - 3.302f;
        glideBend_ *= glideBend_ * glideBend_;
        filterMultiplier_ = 8.0f * P[kVcfFreq] - 1.5f;
        filterQ_ = (1.0f - P[kVcfReso]) * (1.0f - P[kVcfReso]);
        filterEnvDepth_ = 12.0f * P[kVcfEnv] - 6.0f;
        filterLFODepth_ = 2.5f * P[kVcfLfo] * P[kVcfLfo];
        filterAttack_ = 1.0f - std::exp(-inverseUpdateRate * std::exp(5.5f - 7.5f * P[kVcfAtt]));
        filterDecay_ = 1.0f - std::exp(-inverseUpdateRate * std::exp(5.5f - 7.5f * P[kVcfDec]));
        filterSustain_ = P[kVcfSus] * P[kVcfSus];
        filterRelease_ = 1.0f - std::exp(-inverseUpdateRate * std::exp(5.5f - 7.5f * P[kVcfRel]));
        envAttack_ = 1.0f - std::exp(-kInverseRate * std::exp(5.5f - 7.5f * P[kEnvAtt]));
        envDecay_ = 1.0f - std::exp(-kInverseRate * std::exp(5.5f - 7.5f * P[kEnvDec]));
        envSustain_ = P[kEnvSus];
        envRelease_ = 1.0f - std::exp(-kInverseRate * std::exp(5.5f - 7.5f * P[kEnvRel]));
        if (P[kEnvRel] < 0.01f) envRelease_ = 0.1f;
        const float lfoRate = std::exp(7.0f * P[kLfoRate] - 4.0f);
        lfoInc_ = lfoRate * inverseUpdateRate * TWOPI;
        vibrato_ = 0.2f * (P[kVibrato] - 0.5f) * (P[kVibrato] - 0.5f);
        pwmDepth_ = vibrato_;
        if (P[kVibrato] < 0.5f) vibrato_ = 0.0f;
        noiseMix_ = P[kNoise] * P[kNoise];
        volumeTrim_ = (3.2f - oscMix_ - 1.5f * noiseMix_) * (1.5f - 0.5f * P[kVcfReso]);
        noiseMix_ *= 0.06f;
        tune_ = -23.376f - 2.0f * P[kTuning] - 12.0f * std::floor(P[kOctave] * 4.9f);
        tune_ = kRate * std::pow(1.059463094359f, tune_);
    }

    static constexpr float kVolume = 0.0005f;   // resetState()'s _volume (MIDI CC 7 at its default)
    JxVoice v_{};
    float param_[kParams];
    int last_[kCount + 3];
    bool strike_ = false;
    float lfo_ = 0.f;
    int lfoStep_ = 0;
    float filterZip_ = 0.f;
    uint32_t noiseSeed_ = 22222;
    float oscMix_ = 0.f, detune_ = 1.f, tune_ = 1.f, glideRate_ = 1.f, glideBend_ = 0.f;
    float filterQ_ = 1.f, filterMultiplier_ = 0.f, filterLFODepth_ = 0.f, filterEnvDepth_ = 0.f;
    float filterAttack_ = 0.f, filterDecay_ = 0.f, filterSustain_ = 0.f, filterRelease_ = 0.f;
    float envAttack_ = 0.f, envDecay_ = 0.f, envSustain_ = 0.f, envRelease_ = 0.f;
    float lfoInc_ = 0.f, noiseMix_ = 0.f, volumeTrim_ = 0.f, vibrato_ = 0.f, pwmDepth_ = 0.f;
};

static_assert(sizeof(Voice) <= studio::kFolderVoiceBytes && alignof(Voice) <= 16, "the voice must fit the synth's memory");

}  // namespace

const studio::FolderSynthInfo& info() {
    struct Tables {
        studio::FolderControl controls[kCount];
        int values[kPresets][kCount];
        studio::FolderPreset presets[kPresets];
    };
    static Tables t{};   // filled in place: the presets point into it
    static const bool filled = [] {
        for (int i = 0; i < kCount; ++i)
            t.controls[i] = {kKnobs[i].name, kKnobs[i].group, "", value_to_byte(kKnobs[i], kPrograms[0].v[kKnobs[i].param]),
                             kKnobs[i].choices, kKnobs[i].names};
        for (int k = 0; k < kPresets; ++k) {
            const Program& pr = kPrograms[k];
            for (int i = 0; i < kCount; ++i) t.values[k][i] = value_to_byte(kKnobs[i], pr.v[kKnobs[i].param]);
            t.presets[k] = {pr.name, {to_byte(pr.v[kMacroParam[0]]), to_byte(pr.v[kMacroParam[1]]), to_byte(pr.v[kMacroParam[2]])},
                            t.values[k]};
        }
        return true;
    }();
    (void)filled;
    static const studio::FolderSynthInfo i = {
        "JX10", {"Cutoff", "Resonance", "Env amount"}, 3, t.controls, kCount, kShown, t.presets, kPresets,
        false, sizeof(Voice), alignof(Voice),
        [](void* memory) -> studio::FolderVoice* { return new (memory) Voice; },
        {0, 0, 0}, true,
    };
    return i;
}

}  // namespace tw_synth_mda_jx10
