#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include "synth_params.h"
#include "dx7_factory.h"
namespace studio {
constexpr int variations = 4; // Legacy URI stride; never change.
int variation_count();            // the older models: 16 each
int variation_count(int model);   // this model's: a folder synth has as many as its presets
int preset_code(int model,int variation);
int preset_model(int code);
int preset_variation(int code);
std::array<int,3> preset_macros(int code);
// IDs 0..81 are the original Mutable models; 82..93 add Elements articulations,
// 94..101 synthetic granular oscillators, 102 onward original Studio algorithms.
// Synth codes are persisted in project and preset URIs (/@mutable/N.wav, /@mutable/pM-a-b-c.wav),
// so their layout never changes; it only grows into bits that were always zero:
//   factory, legacy    model*4 + variation(0..3)
//   factory, extended  (1<<29) | model<<4 | variation&15 | (variation>>4)<<12   model: bits 4..11, variation: 12 bit
//   custom             (1<<30) | model&127 | a<<7 | b<<14 | c<<21 | (model>>7)<<28   (a,b,c: 7 bit)
// Up to 1.1.0-dev.2 the model fields were 7 bits wide and bit 11 / bit 28 were zero, so every
// existing code decodes unchanged.
inline constexpr int kMaxModels = 256;
inline constexpr int kExtendedFlag = 1 << 29;
inline constexpr int kCustomFlag = 1 << 30;
inline constexpr int kMaxVariations = 4096;   // a folder synth's sounds; the older models have 16
inline constexpr int encode_extended(int model, int variation) {
    return kExtendedFlag | (model << 4) | (variation & 15) | ((variation >> 4) << 12);
}
inline constexpr int extended_variation(int code) { return (code & 15) | (((code >> 12) & 255) << 4); }
inline constexpr int extended_model(int code) { return (code >> 4) & 255; }
inline constexpr int encode_custom(int model, int a7, int b7, int c7) {
    return kCustomFlag | (model & 127) | (a7 << 7) | (b7 << 14) | (c7 << 21) | (((model >> 7) & 1) << 28);
}
inline constexpr int custom_model(int code) { return (code & 127) | (((code >> 28) & 1) << 7); }
inline constexpr int custom_macro(int code, int index) { return (code >> (7 + 7 * index)) & 127; }
inline constexpr int kOctaveOrbitModel = 112;
inline constexpr int kGravityFirstModel = 113;
inline constexpr int kGravityModelCount = 3;
inline constexpr bool is_gravity_model(int model) {
    return model >= kGravityFirstModel && model < kGravityFirstModel + kGravityModelCount;
}
// The Spectral family (Studio > Synth > Spectral): 116 SP ADDITIVE (spectral_additive.h),
// 117 SP FREEZE (spectral_freeze.h), 118 SP MORPH (spectral_morph.h).
inline constexpr int kSpectralFirstModel = kGravityFirstModel + kGravityModelCount;
inline constexpr int kSpectralModelCount = 3;
inline constexpr int kSpectralAdditiveModel = kSpectralFirstModel;
inline constexpr int kSpectralFreezeModel = kSpectralFirstModel + 1;
inline constexpr int kSpectralMorphModel = kSpectralFirstModel + 2;
// SP FREEZE reads a sample slot; its parameter 2 names it (studio::synth_param_*).
inline constexpr int kFreezeSourceParam = 2;
inline constexpr bool is_spectral_model(int model) {
    return model >= kSpectralFirstModel && model < kSpectralFirstModel + kSpectralModelCount;
}
// The Voice family (Studio > Synth > Voice): 119 FORMANT CHOIR (formant_choir.h).
inline constexpr int kVoiceFirstModel = kSpectralFirstModel + kSpectralModelCount;
inline constexpr int kVoiceModelCount = 1;
inline constexpr int kFormantChoirModel = kVoiceFirstModel;
inline constexpr bool is_voice_model(int model) {
    return model >= kVoiceFirstModel && model < kVoiceFirstModel + kVoiceModelCount;
}
// The Vintage family (Studio > Synth > Vintage): 120 SID CHIP (sid_chip.h), 121 DCO POLY (dco_poly.h),
// 122 FM SYSEX (fm_sysex_voice.h), 123 DUB SIREN (dub_siren.h).
inline constexpr int kVintageFirstModel = kVoiceFirstModel + kVoiceModelCount;
inline constexpr int kVintageModelCount = 8;
inline constexpr int kSidChipModel = kVintageFirstModel;
inline constexpr int kDcoPolyModel = kVintageFirstModel + 1;
inline constexpr int kFmSysexModel = kVintageFirstModel + 2;
inline constexpr int kDubSirenModel = kVintageFirstModel + 3;
inline constexpr int kFrogVoiceModel = kVintageFirstModel + 4;   // 124 CROAKER (frog_voice.h)
inline constexpr int kSingFrogModel = kVintageFirstModel + 5;    // 125 FROGGY (sing_frog.h): sings typed words
inline constexpr int kAcidBoxModel = kVintageFirstModel + 6;     // 126 ACID BOX (bass_synths.h)
inline constexpr int kReeseBassModel = kVintageFirstModel + 7;   // 127 REESE BASS (bass_synths.h)
// Whether a model's engine may draw on stmlib::Random, the one generator all the Mutable code shares
// (specs/synth-cores.md). Such voices render on one lane, in voice order, so their noise stays exactly as it
// was. Our own models (94 onward) never draw on it, which the Lab's --check proves, except FM SYSEX, which
// runs Plaits' FM voice and LFO. A model added later counts as sharing until it is checked and listed here.
inline constexpr bool uses_shared_random(int model) {
    return !(model >= 94 && model <= kReeseBassModel && model != kFmSysexModel);
}
// The same for one voice's model and settings: also frees the Plaits engines and Braids shapes that never draw on it
// (synth.cpp).
bool draws_shared_random(int code, const SynthParams& params);
// FROGGY parameters: 2 Lyrics, 3 Voice, 4 Croak, 5 Vibrato, 6 Glide, 7 Coda, 8 Syllable (0 = next one per note)
// (a row that opens the keyboard; the text itself belongs to the instrument, not to the parameters).
inline constexpr int kSingLyricParam = 2;
inline constexpr int kSingVoiceParam = 3;
inline constexpr int kSingSyllableParam = 8;
inline constexpr int kSingPitchParam = 9;   // 0 Note: the note sets the pitch; 1 Mic: the pitch the microphone hears (studio/mic_pitch.h)
// FM SYSEX parameters 2 and 3 pick a bank and a voice in it (banks 0…2 are Plaits' built-in ones).
inline constexpr int kFmBankParam = 2;
inline constexpr int kFmVoiceParam = 3;
inline constexpr int kFmFactoryBanks = 3;
inline constexpr int kFmMaxBanks = 32;
inline constexpr int fm_bank_index(int value) { return value < 0 ? 0 : (value > 255 ? 255 : value) / 8; }
inline constexpr int fm_voice_index(int value) { return value < 0 ? 0 : (value > 255 ? 255 : value) / 8; }
inline constexpr int fm_index_value(int index) { return (index < 0 ? 0 : index > 31 ? 31 : index) * 8 + 4; }
// The built-in bank and voice of FM SYSEX's named sound `variation` (0…15); {0, 0} otherwise.
std::array<int, 2> fm_preset_voice(int variation);
// Copies built-in voice `voice` (0…31) of built-in bank `bank` (0…2), 128 packed bytes, into `out`;
// out-of-range indices are clamped.
void fm_builtin_voice(int bank, int voice, uint8_t* out);
// DX7 (studio/synths/dx7/): a folder synth, number 129 in synths/registry.txt. It shares FM SYSEX's bank list
// and stored voice; its Bank and Voice are its controls 0 and 1, and its first banks are the DX7's eight
// factory banks (dx7_factory.h) where FM SYSEX has Plaits' three.
inline constexpr int kDx7Model = 129;
inline constexpr bool is_fm_bank_model(int model) { return model == kFmSysexModel || model == kDx7Model; }
inline constexpr int fm_bank_param(int model) { return model == kDx7Model ? 0 : kFmBankParam; }
inline constexpr int fm_voice_param(int model) { return fm_bank_param(model) + 1; }
inline constexpr int fm_factory_banks(int model) { return model == kDx7Model ? kDx7FactoryBanks : kFmFactoryBanks; }
// The bank's built-in voice (Plaits' for FM SYSEX, the DX7's ROMs for DX7), 128 packed bytes; clamped.
void fm_factory_voice(int model, int bank, int voice, uint8_t* out);
// The bank and voice of a named sound of FM SYSEX or DX7; {0, 0} otherwise.
std::array<int, 2> fm_preset_voice(int model, int variation);
// FM SYSEX's voice as it plays, 128 packed bytes into `out`: `own` (the instrument's voice) or the built-in one
// its bank and voice (else its named sound) pick, with the ALGORITHM, FEEDBACK, OP LEVEL and OP switch knobs
// over it. The engine plays exactly this; the picture draws its algorithm.
void fm_playing_voice(int code, const std::array<int, 48>& params, const uint8_t* own, uint8_t* out);
// FM SYSEX retired (specs/fm-sysex-retire.md): an FM SYSEX instrument's synth URI, knobs and voice become the
// DX7's, playing the bytes FM SYSEX played (fm_playing_voice) as its own voice, the macros kept. False, with
// nothing changed: not FM SYSEX, or no DX7 in this build.
bool fm_sysex_to_dx7(std::string& uri, std::array<int, 48>& params, std::optional<std::array<uint8_t, 128>>& voice);
// Puts the operator knobs back to Patch: picking another voice plays it as stored, its own algorithm included.
void fm_reset_operator_knobs(std::array<int, 48>& params);
inline constexpr bool is_vintage_model(int model) {
    return model >= kVintageFirstModel && model < kVintageFirstModel + kVintageModelCount;
}
int model_count();
const char* model_name(int model);
bool synth_needs_strike(int model);
// UI traits describe the controls actually consumed by each renderer. Invalid models/indices
// have zero controls / an empty label; URI parameter packing remains unchanged.
int macro_count(int model);
const char* macro_name(int model,int index);
std::string preset_name(int code);
int custom_code(int model,int a,int b,int c);
std::string custom_uri(int model,int a,int b,int c);
int uri_code(const char* path);
bool valid_code(int code);
std::string uri(int code);
// What a voice's engine is doing now, for its live picture (ui/synth_visuals.h). Filled only by engines whose
// picture follows their sound (kind > 0); reading it never changes the sound.
struct SynthVisual {
 enum Kind { NONE, BOUNCE, ORBIT, RAIN, GRAINS, SIREN, ACID };
 int kind=NONE, model=-1;
 uint32_t events=0;   // the strikes (gravity) or grains born so far: a change is a new one
 float hz=0;          // the note, set by the engine
 float v[48]={};      // the engine's values; the layout per kind is in Synth::visual (synth.cpp)
 int voice=-1; int64_t frame=0;   // set by the engine when it publishes: the voice slot, the frame
};

// How a chord command (CHD) plays on a synth (specs/chords-on-synths.md): the engine plays the notes itself, each
// note gets a voice, or only the root sounds (a synth with one voice by nature). No allocation: any thread.
enum class ChordWay { Engine, Voices, Mono };
ChordWay synth_chord_way(int code,const SynthParams& params);
// With these settings one plain note already sounds as several; a chord command replaces them.
bool synth_own_chord(int code,const SynthParams& params);
// What a sound plays where nothing is set: control `index` of its list (0..255), and its macros (0..127). No allocation.
int synth_played_param(int code,int index);
std::array<float,3> synth_played_macros(int code);

class Synth {
public:
 Synth(); ~Synth();
 Synth(const Synth&)=delete; Synth& operator=(const Synth&)=delete;
 // Call with processing stopped, before a fresh project or offline render.
 void reset();
 void start(int code);
 // Audio thread only: updates never allocate and same-model edits retain oscillator/envelope state.
 // glide: a live UI move: plain knobs and unquantised macros that changed since the last call reach their new value over
 // 10 ms instead of stepping. Song, preset and MOD values pass false and jump, as does the first call after start().
 void update(int code,const SynthParams& params,bool glide=false);
 // A track's macros in place of the sound's own (the synth commands): 0..127 each, -1 = the sound's; nullptr = none.
 // Before update(). glide: a changed one slews in 10 ms, else (and on a fresh note) it jumps. Audio thread.
 void set_macros(const float* values,bool glide);
 // FM SYSEX's voice (128 packed bytes, fm_sysex.h) or nullptr for the built-in banks. Audio thread;
 // copies the bytes, so the caller's buffer may change afterwards.
 void set_fm_voice(const uint8_t* packed);
 // Big synths: the instrument's extension bytes (kSynthExtMax, synth_params.h) or nullptr. Audio thread; keeps the
 // pointer (no copy), so it must stay valid through the update/next calls of this block.
 void set_extra(const uint8_t* ext);
 // FROGGY: the instrument's packed lyric (sing_text.h, 385 bytes, copied) or nullptr for the built-in one,
 // and the number of the note being started (the engine counts notes per instrument).
 void set_lyric(const uint8_t* packed);
 void set_note_index(uint32_t index);
 // The started note's velocity, 0..1, after start() (which sets 1: full). The models that copy a real
 // instrument (PIANO, PICO D5, PICO M1, ACCORDION, S KARPLUS NYLON) shape their tone from it; the rest ignore it.
 void set_velocity(float velocity);
 // Whether the model sets the note's level from its velocity itself (FolderSynthInfo::ownsVelocity): the host
 // must then not scale the level by the velocity as well. Fixed per model.
 bool owns_velocity() const;
 // SP FREEZE's source PCM, lent for one rendering section. The voice reads it only while the loan
 // lives; the destructor ends it on every way out of the scope (early returns included). The engine
 // opens a loan only inside a piece it mixes under the sample-edit lock.
 class SourceLoan {
 public:
  SourceLoan(Synth& synth,const float* data,int length,uint32_t generation,int sampleRate);
  ~SourceLoan();
  SourceLoan(const SourceLoan&)=delete; SourceLoan& operator=(const SourceLoan&)=delete;
 private:
  Synth& synth_;
 };
 // A chord command's notes, ratios to next()'s hz, lowest first, the first 1 (at most 4): a ChordWay::Engine synth
 // plays exactly these in place of its own chord, a B TRIPLE drops its intervals, the rest ignore them. 0: a plain
 // note. After start() (which clears it) and update(). Audio thread; copies.
 void set_chord(const float* ratios,int count);
 // Starts another note of `root`'s chord: the same code, velocity and note index, a voice of its own.
 void start_like(const Synth& root);
 int code() const { return code_; }
 // For the glide check: whether a 10 ms glide is running, and the value being played now (a slot, a custom macro 0..127).
 bool gliding() const;
 int played_param(int slot) const;
 float played_macro(int index) const;
 float next(float hz, float sampleRate);
 // The right channel of the sample next() just returned: a stereo folder synth's own, otherwise the same as next().
 float right() const;
 // Whether the model renders stereo (right() differs from next()); fixed per model.
 bool stereo() const;
 bool active() const { return code_>=0; }
 // A struck model (synth_needs_strike) that has been below -80 dBFS for kDecayedSeconds: it cannot
 // sound again without a new note, so the host may fade the voice out and stop rendering it. A held model
 // too, once it has been heard (a slow swell is waited for) and its pitch and controls have stood still since.
 static constexpr float kDecayedSeconds = 1.5f;
 bool decayed() const;
 // The note-off. A synth that ends its own notes (owns_release: the SID with its ADSR on, a DX patch with
 // its gate held, a folder synth with ownsRelease) plays its release from here and rings out like a struck model; the host then neither
 // fades it nor cuts it, and frees the voice once decayed(). The instrument's VOL MOD release, when set, wins: the
 // synth then holds its note while the instrument fades it (synthEndsNote). Audio thread.
 bool owns_release() const;
 void release();
 // Its live picture's values. Any thread that owns the voice (the audio thread); copies only.
 void visual(SynthVisual& out) const;
 // The engine's own output, without the output trim and limiter (synth.cpp kTrims): for checks of an engine's
 // design (its headroom, loudness across a morph). Kept through reset(). Set before start.
 void raw_output(bool on){raw_=on;}
private:
 struct State; std::unique_ptr<State> s_;
 float next_stereo(float hz);
 bool raw_=false;
 int code_=-1;
};
}
