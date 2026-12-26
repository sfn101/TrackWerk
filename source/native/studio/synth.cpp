// Host integration: GPL-3.0-or-later. Mutable DSP retains Emilie Gillet's MIT notices.
#include "synth.h"
#include "native_clock.h"
#include "synth_extra.h"
#include "spectral_additive.h"
#include "spectral_freeze.h"
#include "spectral_morph.h"
#include "formant_choir.h"
#include "sid_chip.h"
#include "dco_poly.h"
#include "dub_siren.h"
#include "frog_voice.h"
#include "sing_frog.h"
#include "bass_synths.h"
#include "mic_pitch.h"
#include "fm_sysex_voice.h"
#include <cctype>
#include "folder_synth.h"
#include "synth_controls.h"
#include "plaits/resources.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>
// Each firmware's generated resources use global macro names. Its inline DSP is
// parsed with its own values; discard conflicting names before the next module.
#include "plaits/dsp/voice.h"
#undef LUT_FM_FREQUENCY_QUANTIZER
#undef LUT_FM_FREQUENCY_QUANTIZER_SIZE
#include "braids/envelope.h"
#include "braids/macro_oscillator.h"
#include "braids/signature_waveshaper.h"
#include "braids/vco_jitter_source.h"
#undef LUT_FM_FREQUENCY_QUANTIZER
#undef LUT_SINE_SIZE
#undef LUT_SVF_SHIFT
#undef LUT_STIFFNESS
#undef LUT_STIFFNESS_SIZE
#include "rings/dsp/part.h"
#undef LUT_SINE_SIZE
#undef LUT_4_DECADES
#undef LUT_STIFFNESS
#undef LUT_ENV_EXPO
#undef LUT_ENV_EXPO_SIZE
#undef LUT_FM_FREQUENCY_QUANTIZER
#undef LUT_SVF_SHIFT
#include "elements/dsp/part.h"
namespace studio {
namespace {
constexpr int N=24;
const char* plaitsNames[]={"P VCF","P PHASE DIST","P DX BANK A","P DX BANK B","P DX BANK C","P WAVE TERRAIN","P STRING MACHINE","P CHIPTUNE","P VIRTUAL ANALOG","P WAVESHAPER","P FM","P GRAINS","P ADDITIVE","P WAVETABLE","P CHORD","P SPEECH","P SWARM","P NOISE","P PARTICLES","P STRING","P MODAL","P KICK","P SNARE","P HI HAT"};
const char* ringsNames[]={"R MODAL","R SYMPATHETIC","R STRING","R FM","R QUANT STRINGS","R STRING REVERB"};
const char* elementsNames[]={"E MODAL","E STRING","E CHORD","E OMINOUS"};
constexpr int braidsCount=static_cast<int>(braids::MACRO_OSC_SHAPE_LAST);
constexpr int legacyModels = 24 + braidsCount + 6 + 4;
constexpr int elementsProfiles = 12;
constexpr int additionalModels = 34 + kSpectralModelCount + kVoiceModelCount + kVintageModelCount;
static_assert(legacyModels == 82, "Existing model IDs must remain stable");
static_assert(legacyModels + additionalModels <= kMaxModels, "Synth codes carry an eight-bit model field (synth.h)");
const char* additionalNames[] = {
 "E BOWED PLATE", "E AIR PLATE", "E MALLET PLATE", "E HYBRID PLATE",
 "E BOWED STRING", "E AIR STRING", "E PLUCK STRING", "E HYBRID STRING",
 "E BOWED CHORD", "E AIR CHORD", "E STRUCK CHORD", "E HYBRID CHORD",
 "G TAPE CLOUD", "G SHIMMER CLOUD", "G REVERSE DUST", "G CHORD SWARM",
 "G FORMANT GRAINS", "G SPRAY CLOUD", "G RESONANT GRAINS", "G STUTTER CLOUD",
 "S SUPER SAW", "S VECTOR", "S PHASE FM", "S RING BANK", "S ADDITIVE TILT",
 "S KARPLUS NYLON", "S BOWED COMB", "S FORMANT VOWEL", "S HARD SYNC", "S WAVEFOLD",
 "S OCTAVE ORBIT", "S GRAVITY BOUNCE", "S ORBIT BELLS", "S GRAVITY RAIN",
 "SP ADDITIVE", "SP FREEZE", "SP MORPH",
 "FORMANT CHOIR",
 "SID CHIP", "DCO POLY", "FM SYSEX", "DUB SIREN", "CROAKER", "FROGGY", "ACID BOX", "REESE BASS"
};
static_assert(sizeof(additionalNames) / sizeof(*additionalNames) == additionalModels);
static_assert(kGravityFirstModel + kGravityModelCount == kSpectralFirstModel);
static_assert(kSpectralFirstModel + kSpectralModelCount == kVoiceFirstModel);
static_assert(kVoiceFirstModel + kVoiceModelCount == kVintageFirstModel);
static_assert(kVintageFirstModel + kVintageModelCount == legacyModels + additionalModels);
static_assert(kOctaveOrbitModel + 1 == kGravityFirstModel);
constexpr int extendedFlag = kExtendedFlag;
const char* variants[]={"WARM","GLASS","DARK","AIR","PLUCK","BELL","HOLLOW","SOFT","ORGAN","METALLIC","THIN","MOTION","TAPE","PUNCH","VAPOUR","BIT DUST"};
constexpr float macroA[]={.35f,.72f,.17f,.88f,.28f,.61f,.12f,.47f,.78f,.93f,.08f,.56f,.29f,.66f,.84f,.21f};
constexpr float macroB[]={.42f,.63f,.24f,.77f,.21f,.82f,.54f,.16f,.38f,.94f,.69f,.46f,.29f,.74f,.57f,.89f};
constexpr float macroC[]={.50f,.23f,.75f,.60f,.14f,.37f,.85f,.29f,.68f,.48f,.11f,.92f,.59f,.18f,.77f,.33f};
struct NamedPreset { const char* name; std::array<int, 3> macros; };
constexpr NamedPreset kOrbitPresets[] = {
    {"Slow Rise",     {162, 186, 102}}, {"Slow Descent", { 90, 186, 102}},
    {"Deep Drift",    {109, 204, 181}}, {"Still Choir",  {128, 255,  75}},
    {"Gravity Keys",  {136, 107, 232}}, {"Crystal Lift", {183, 112,  44}},
    {"Falling Glass", { 68, 104,  51}}, {"Low Orbit",    {120, 161, 251}},
    {"Wide Halo",     {150, 254,  19}}, {"High Spiral",  {224, 238,  32}},
    {"Falling Debris",{ 16, 209,  49}}, {"Fast Ascent",  {255, 161,   8}},
};
constexpr int kLegacyNamedVariations = std::size(kOrbitPresets);
static_assert(std::size(variants) == 16);
static_assert(std::size(macroA) == std::size(variants) &&
              std::size(macroB) == std::size(variants) && std::size(macroC) == std::size(variants));
constexpr NamedPreset kGravityPresets[kGravityModelCount][kLegacyNamedVariations] = {
    {{"Pinball Keys", {164,192, 96}}, {"Rubber Mallet", {111,165, 38}},
     {"Drop Counter", {202, 32, 65}}, {"Coin Cascade",  {237,222,184}},
     {"Low Rebound",  { 78,144, 13}}, {"Copper Spring", {175,255,137}},
     {"Slow Hopper",  { 33,186, 80}}, {"Moon Drop",     { 12,102,214}},
     {"Loose Marbles",{209,126,213}}, {"Skitter",        {255,234,246}},
     {"One Pitch",    {125,205,  0}}, {"Glass Floor",   {157, 64,239}}},
    {{"Clock Bells",  {119, 75,154}}, {"Dorian Moon",    { 65,160,200}},
     {"Tidal Clock",  { 88,239, 96}}, {"Two Satellites",{164,207,130}},
     {"Slow Halo",    { 26,137,231}}, {"Bright Crossing",{192,171,185}},
     {"Pendulum",     {126,249, 63}}, {"Soft Ellipse",   { 56, 48,163}},
     {"Bell Dial",    {185, 15, 40}}, {"Comet Tail",     {239,233,255}},
     {"Single Moon",  {111,162,  0}}, {"Fast Eclipse",   {255,255,219}}},
    {{"Tin Roof",     {135,164, 96}}, {"Light Shower",  { 58, 26,145}},
     {"Metal Drizzle",{104,108,187}}, {"Spring Rain",   { 79,142,205}},
     {"Low Weather",  { 36,173, 36}}, {"Hail Bells",    {196,198,247}},
     {"Window Drops", { 43, 76,113}}, {"Chime Mist",    { 21,216,254}},
     {"Tin Spouts",   {154,233, 59}}, {"Glass Storm",   {246,238,229}},
     {"Mono Rain",    {123,173,  0}}, {"Cloudburst",    {255,255,255}}},
};

// SP ADDITIVE: A brightness, B spectral comb, C stretch (spectral_additive.h).
constexpr NamedPreset kSpectralAdditivePresets[16] = {
    {"Glass Organ",   {150,  0,   0}}, {"Hollow Pipe",   { 90,  0,   0}},
    {"Bright Choir",  {205, 40,  20}}, {"Comb Sweep",    {170,190,   0}},
    {"Stretched Bell",{180,  0, 200}}, {"Dark Drone",    { 30, 60,   0}},
    {"Metal Plate",   {225, 90, 255}}, {"Soft Pad",      { 70, 25,  30}},
    {"Laser Comb",    {245,255,  40}}, {"Frozen Bell",   {140,120, 150}},
    {"Gamelan",       {165, 70, 230}}, {"Night Strings", {120,150,  15}},
    {"Sub Hum",       { 10,  0,   0}}, {"Prism",         {235,215, 110}},
    {"Tape Organ",    {110, 95,  60}}, {"Spectral Rain", {200,240, 185}},
};

// SP FREEZE: A position, B smear, C tilt (spectral_freeze.h); the source slot is a parameter.
constexpr NamedPreset kSpectralFreezePresets[16] = {
    {"First Breath",  {  8,  0, 128}}, {"Held Middle",   {128,  0, 128}},
    {"Last Ring",     {240,  0, 128}}, {"Slow Bloom",    {110, 120, 140}},
    {"Glass Freeze",  {128,  0, 230}}, {"Velvet Freeze", {128, 40,  50}},
    {"Drift Cloud",   { 90, 220, 128}}, {"Attack Shard",  {  0,  0, 200}},
    {"Dark Sustain",  {170, 60,  20}}, {"Bright Halo",   {150, 90, 250}},
    {"Moving Choir",  { 60, 180, 150}}, {"Still Water",   {200,  0, 100}},
    {"Tape Ghost",    {100, 140,  70}}, {"Ice Pad",       {180, 30, 200}},
    {"Wide Smear",    {128, 255, 128}}, {"Low Hum",       { 40, 20,   0}},
};

// SP MORPH: A morph, B motion, C warp (spectral_morph.h, 128 = formants as drawn). Each sound also
// brings its own pair of shapes (kSpectralMorphShapes), used while Shape A/B stay at Factory.
constexpr NamedPreset kSpectralMorphPresets[16] = {
    {"Vowel Glide",   {128,  0, 128}}, {"Talking Pad",   {100,150, 128}},
    {"Saw to Bell",   { 70,  0, 128}}, {"Breathing Organ",{128, 90, 110}},
    {"Glass Chorus",  {150,110, 170}}, {"Metal Mouth",   { 90,170, 140}},
    {"Reed Bloom",    { 60, 70, 128}}, {"Brass Vowel",   {128,120, 120}},
    {"Hollow Sweep",  {128,200, 128}}, {"Low Choir",     {110, 80,  60}},
    {"Bright Wah",    {128,230, 200}}, {"String Morph",  { 90, 60, 140}},
    {"Bell Choir",    {160, 50, 150}}, {"Square Speak",  {128,140, 110}},
    {"Flute to Reed", { 80, 90, 128}}, {"Shifting Prism",{140,255, 180}},
};
// Shape A, shape B per sound (indices into SpectralMorph::kShapeNames).
constexpr std::array<int, 2> kSpectralMorphShapes[16] = {
    {{3, 6}}, {{4, 7}}, {{0, 8}}, {{2, 6}}, {{9, 5}}, {{10, 3}}, {{11, 7}}, {{12, 3}},
    {{14, 4}}, {{7, 6}}, {{3, 5}}, {{13, 4}}, {{8, 3}}, {{1, 4}}, {{15, 11}}, {{9, 10}},
};

// FORMANT CHOIR: A vowel (A 0, E 64, I 128, O 191, U 255), B ensemble, C breath (formant_choir.h).
// Each sound sings with its own voice type (kFormantChoirVoices), used while Voice stays at Factory.
constexpr NamedPreset kFormantChoirPresets[16] = {
    {"Ah Choir",       {  0, 200,  40}}, {"Oo Pad",         {255, 220,  70}},
    {"Monks",          {191, 150,  20}}, {"Soprano Ah",     { 10, 180,  45}},
    {"Solo Tenor",     { 30,   0,  15}}, {"Whisper Choir",  { 64, 200, 235}},
    {"Eh Ensemble",    { 64, 170,  35}}, {"Bright Ee",      {128, 160,  25}},
    {"Low Drone",      {240, 255,  50}}, {"Cathedral",      {191, 255,  60}},
    {"Between Vowels", { 96, 190,  50}}, {"Breath Pad",     {220, 230, 170}},
    {"Duet",           { 20,  40,  25}}, {"Chant",          {170, 120,  15}},
    {"Angels",         {110, 255,  95}}, {"Night Hum",      {255, 100, 140}},
};
// Voice type per sound: 0 Bass, 1 Tenor, 2 Alto, 3 Soprano.
constexpr int kFormantChoirVoices[16] = {1, 2, 0, 3, 1, 2, 1, 3, 0, 3, 2, 2, 1, 0, 3, 0};

// SID CHIP: A colour, B arp (chord = B·9/256: Off 14, Octave 43, Fifth 71, Major 99, Minor 128,
// Major 7 156, Minor 7 184, Sus 4 212, Diminished 241), C cutoff (sid_chip.h).
// The 6581 sounds' cutoffs sit where they were in Hz on the chip's measured curve (sid_chip.h).
constexpr NamedPreset kSidChipPresets[16] = {
    {"Lead Pulse",   { 60,  14, 200}}, {"Major Arp",    { 30,  99, 190}},
    {"Minor Arp",    {  0, 128, 103}}, {"Fat Bass",     {  0,  14,  80}},
    {"Sync Lead",    {120,  14, 230}}, {"Ring Bell",    {150,  14, 255}},
    {"Noise Wind",   {  0,  14, 130}}, {"Thin PWM",     {180,  14, 119}},
    {"Chip Organ",   {  0,  14, 220}}, {"Pulse Brass",  { 80,  14,  98}},
    {"Soft Flute",   { 40,  14, 160}}, {"Octave Jump",  { 50,  43, 200}},
    {"Power Fifths", { 20,  71, 106}}, {"Wah Bass",     { 60,  14,  69}},
    {"Dim Arp",      { 70, 241, 200}}, {"Tri Bass",     {  0,  14, 255}},
};
// Each sound's own chip settings, used while the parameter stays at Factory:
// wave, chip (0 = 6581, 1 = 8580), filter mode, resonance 0..255, PWM 0..255, arp speed in frames.
struct SidSound { int wave, chip, mode, resonance, pwm, speed; };
constexpr SidSound kSidChipSounds[16] = {
    {SidChip::kPulse, 1, 0, 60, 140, 1},     {SidChip::kPulse, 1, 0, 40, 60, 1},
    {SidChip::kSaw, 0, 0, 90, 0, 1},         {SidChip::kSaw, 0, 0, 170, 0, 1},
    {SidChip::kSync, 1, 0, 30, 0, 1},        {SidChip::kRing, 1, 3, 0, 0, 1},
    {SidChip::kNoise, 1, 1, 200, 0, 1},      {SidChip::kPulse, 0, 0, 50, 230, 1},
    {SidChip::kSawTri, 1, 0, 20, 0, 1},      {SidChip::kPulseSaw, 0, 0, 120, 90, 1},
    {SidChip::kPulseTri, 1, 0, 30, 40, 1},   {SidChip::kPulse, 1, 0, 40, 100, 2},
    {SidChip::kSaw, 0, 0, 80, 0, 1},         {SidChip::kPulse, 0, 1, 150, 120, 1},
    {SidChip::kPulseSaw, 1, 0, 40, 60, 1},   {SidChip::kTriangle, 1, 3, 0, 0, 1},
};

// DCO POLY: A cutoff, B resonance, C chorus (Off 32, I 96, II 160, I+II 224) (dco_poly.h).
constexpr NamedPreset kDcoPolyPresets[16] = {
    {"Poly Strings",   {150,  30,  96}}, {"PWM Pad",        {140,  40, 160}},
    {"Brass Stab",     { 90,  60,  32}}, {"Sub Bass",       { 62,  80,  32}},
    {"Pluck Keys",     {110,  70,  96}}, {"Reso Sweep",     {110, 215,  32}},
    {"Hollow Square",  {200,  20,  96}}, {"Warm Organ",     {170,  10, 224}},
    {"Wide Choir",     {160,  50, 160}}, {"Funk Bass",      { 85, 150,  32}},
    {"Noise Sweep",    {130, 190,  96}}, {"Thin Lead",      {180,  90,  96}},
    {"Glass Keys",     {130, 120, 160}}, {"Night Drive",    {120, 100,  96}},
    {"Bright Lead",    {210,  60,  32}}, {"Ensemble",       {175,  30, 224}},
};
// Each sound's own voice settings (parameter rows 2…14, 0..255; HPF as position 0…3), used while a
// parameter stays at Factory: saw, pulse, width, PWM, sub, noise, HPF, env amount, decay, sustain,
// LFO rate, vibrato, key follow.
constexpr std::array<int, 13> kDcoPolySounds[16] = {
    {{255,   0,   0,   0,   0,   0, 1,  60, 150, 150, 120,  30, 128}},
    {{  0, 255,  60, 200,  80,   0, 1,  40, 180, 180,  90,   0, 128}},
    {{255,   0,   0,   0,  60,   0, 1, 200, 110,  90, 120,   0, 128}},
    {{180,   0,   0,   0, 200,   0, 0, 120,  90,  40, 120,   0,  60}},
    {{255, 120,  40,   0,   0,   0, 1, 220,  70,  70, 120,   0, 128}},
    {{255,   0,   0,   0,   0,   0, 1, 150, 160,  60, 120,   0, 128}},
    {{  0, 255,   0,   0, 100,   0, 1,  30, 128, 200, 120,   0, 128}},
    {{  0, 200,   0,   0, 200,   0, 1,   0, 128, 255, 120,   0, 128}},
    {{200, 150, 100, 150,   0,  20, 1,  40, 200, 200, 110,  20, 128}},
    {{  0, 255, 120,   0, 120,   0, 0, 230,  60,  40, 120,   0,  80}},
    {{  0,   0,   0,   0,   0, 255, 1, 200, 200,  30, 120,   0, 128}},
    {{  0, 255, 200,   0,   0,   0, 1,  80, 120, 150, 140,  60, 128}},
    {{  0, 255, 150,   0,   0,   0, 2, 160,  80,  70, 120,   0, 128}},
    {{255,   0,   0,   0, 180,   0, 1, 100, 140, 120,  40,  10, 128}},
    {{255, 180,  60, 100,   0,   0, 1,  70, 120, 180, 130,  50, 128}},
    {{255, 200,   0, 255,   0,   0, 1,  30, 128, 200, 100,   0, 128}},
};

// FM SYSEX: A brightness, B envelope, C velocity (fm_sysex_voice.h). The named sounds are voices of
// Plaits' built-in banks with neutral names of our own (several stored names carry trademarks).
constexpr NamedPreset kFmSysexPresets[16] = {
    {"Solid Bass",     {128, 128, 180}}, {"Electric Piano", {128, 128, 160}},
    {"Grand Piano",    {128, 128, 170}}, {"Clavinet",       {128, 128, 180}},
    {"Harpsichord",    {128, 128, 170}}, {"Koto",           {128, 128, 170}},
    {"Marimba",        {128, 128, 170}}, {"Vibraphone",     {128, 128, 160}},
    {"Glockenspiel",   {128, 128, 160}}, {"Tubular Bells",  {128, 128, 170}},
    {"Pipe Organ",     {128, 128, 170}}, {"Ice Pad",        {128, 128, 150}},
    {"Soft Touch",     {128, 128, 150}}, {"String Section", {128, 128, 160}},
    {"Brass Section",  {128, 128, 180}}, {"Wine Glass",     {128, 128, 160}},
};
// Bank and voice of each named sound in Plaits' built-in banks (resources.cc, fm_patches_table).
constexpr std::array<int, 2> kFmSysexVoices[16] = {
    {{0, 0}}, {{1, 0}}, {{1, 9}}, {{1, 7}}, {{1, 14}}, {{1, 13}}, {{1, 17}}, {{1, 18}},
    {{1, 19}}, {{1, 22}}, {{2, 5}}, {{2, 10}}, {{2, 13}}, {{2, 23}}, {{2, 29}}, {{0, 23}},
};

// DUB SIREN: A rate, B depth, C sweep (dub_siren.h). Eight sounds of the shape the siren is known for
// and eight of our own; the names are neutral.
constexpr NamedPreset kDubSirenPresets[16] = {
    {"Sonar Ping",     { 40,  10, 128}}, {"Depth Charge",   { 70, 150,  30}},
    {"Hull Creak",     { 25,  60, 110}}, {"Periscope",      {110,  90, 170}},
    {"Ballast Drain",  { 60, 120,  10}}, {"Dive Alarm",     {170, 200, 128}},
    {"Cold Current",   { 35,  45, 150}}, {"Trench Wail",    { 90, 230,  95}},
    {"Kelp Warble",    {140, 110, 128}}, {"Pressure Siren", {120, 255, 190}},
    {"Abyss Pulse",    {200, 170, 128}}, {"Surface Call",   { 55, 140, 235}},
    {"Engine Room",    {230,  70, 128}}, {"Submerge",       { 45,  80,   0}},
    {"Radar Sweep",    {150,  30, 255}}, {"Last Bubble",    {185, 215,  60}},
};
// Each sound's own voice settings (parameter rows 2…8, 0..255), used while a parameter stays at
// Factory: wave (value/64), LFO shape (value/32), cutoff, resonance, sweep time, fine tune, ping.
constexpr std::array<int, 7> kDubSirenSounds[16] = {
    {{ 32,  16, 255,  40, 100, 128, 220}}, {{ 96,  48, 140,  90, 150, 128,   0}},
    {{ 32,  80, 100, 120, 200, 124,   0}}, {{ 32, 112, 230,  30, 120, 128, 120}},
    {{160,  16, 120, 100, 180, 128,   0}}, {{ 96,  16, 200, 140,  80, 128,   0}},
    {{ 32,  80, 110,  60, 210, 128,  60}}, {{160, 144, 190, 130, 140, 132,   0}},
    {{ 32, 144, 230,  50, 100, 128,   0}}, {{ 96, 208, 220,  90, 120, 128, 140}},
    {{ 96, 240, 255,  50,  90, 128,   0}}, {{ 32,  16, 255,  30, 160, 128, 255}},
    {{160,  48, 150, 150, 120, 128,   0}}, {{ 32,  16,  90, 110, 230, 128,   0}},
    {{ 32, 208, 255,  60,  60, 128, 180}}, {{ 32, 176, 245,  70, 110, 128,  80}},
};

// CROAKER: A croak rate, B throat, C dip (frog_voice.h). Sixteen animals and ponds.
constexpr NamedPreset kFrogVoicePresets[16] = {
    {"Pond Starter",  { 70, 128,  60}}, {"Big Ribbit",    { 60,  60, 110}},
    {"Tiny Peep",     {120, 190,  20}}, {"Night Chorus",  { 95, 140,  70}},
    {"Grumpy Toad",   { 45,  90, 140}}, {"Rain Frog",     {150, 170,  40}},
    {"Lily Pad",      { 55, 150,  30}}, {"Swamp Bass",    { 35,  30, 160}},
    {"Bubble Talk",   { 85, 110,  90}}, {"Jumpy",         {180, 150,  50}},
    {"Moon Croak",    { 40, 100, 180}}, {"Marsh Machine", {210,  80,  70}},
    {"Froggy Phone",  {100, 200, 120}}, {"Deep Pond",     { 30,  20,  90}},
    {"Tadpole",       {230, 220,  10}}, {"King of Frogs", { 65,  45, 200}},
};
// Each sound's own settings (rows 2…7, 0..255): species (value/64), pulses (1 + value/64), croak depth,
// throat, chirp, bubble.
constexpr std::array<int, 6> kFrogVoiceSounds[16] = {
    {{  32,  64, 200, 128,  80,  60}}, {{  96, 128, 230,  90, 120,  90}},
    {{ 224,   0, 160, 170,  60,   0}}, {{  32, 192, 210, 128,  70,  40}},
    {{ 160,  64, 240,  70, 140, 120}}, {{ 224,  64, 180, 160,  50,  20}},
    {{  32, 128, 170, 140,  40,  30}}, {{  96,   0, 255,  40, 160, 150}},
    {{ 160, 128, 190, 120, 100, 220}}, {{  32,  64, 220, 150, 130,  20}},
    {{  96,  64, 200, 100, 180,  80}}, {{ 160, 192, 255,  90,  60,  60}},
    {{ 224, 128, 150, 180,  90,  10}}, {{  96, 128, 230,  50,  70, 100}},
    {{ 224, 192, 120, 200,  30,   0}}, {{  96, 192, 255,  60, 200, 110}},
};

// FROGGY: A mouth, B breath, C throat (sing_frog.h). Sixteen singers.
constexpr NamedPreset kSingFrogPresets[16] = {
    {"Pond Choir",    {128,  20, 128}}, {"Lily Lead",     {150,  10, 150}},
    {"Deep Ribbit",   {110,  30,  60}}, {"Tadpole Pop",   {170,  40, 190}},
    {"Night Singer",  {120,  60, 110}}, {"Marsh Man",     {128,  15,  90}},
    {"Rain Diva",     {140,  25, 170}}, {"Croaky Bass",   {100,  50,  30}},
    {"Whisper Frog",  {128, 200, 128}}, {"Bell Frog",     {160,   5, 200}},
    {"Toad Tenor",    {130,  20,  80}}, {"Kero Lead",     {145,  15, 140}},
    {"Glass Voice",   {128,  35, 230}}, {"Mud Crooner",   { 95,  45,  50}},
    {"Moon Chant",    {115,  70, 120}}, {"Frog King",     {105,  20,  40}},
};
// Each singer's own settings (rows 3…8, 0..255): voice (value/64), croak, vibrato, glide, coda, syllable.
constexpr std::array<int, 6> kSingFrogSounds[16] = {
    {{  32, 100,  80,  85, 120,   0}}, {{  32,  60, 120,  60, 100,   0}},
    {{  32, 180,  40, 110, 140,   0}}, {{ 224,  60,  90,  40,  90,   0}},
    {{  32, 120, 100,  90, 150,   0}}, {{  96,  40,  90,  70, 130,   0}},
    {{ 160,  20, 150,  60, 110,   0}}, {{  32, 230,  20, 120, 160,   0}},
    {{  32,  80,  40,  90, 100,   0}}, {{ 160,  10, 130,  30,  60,   0}},
    {{  96,  50,  80,  80, 130,   0}}, {{ 160,  30,  60,  50,  90,   0}},
    {{ 224,  10, 160,  45,  80,   0}}, {{  96,  70,  60, 100, 150,   0}},
    {{  32,  90,  70, 100, 170,   0}}, {{  32, 200,  60,  95, 120,   0}},
};

// ACID BOX: A cutoff, B resonance, C env mod (bass_synths.h).
constexpr NamedPreset kAcidBoxPresets[16] = {
    {"Basic Line",    { 70, 150, 120}}, {"Squelch",       { 60, 210, 170}},
    {"Rubber",        { 90, 110, 140}}, {"Wobble Acid",   { 80, 190, 200}},
    {"Deep Acid",     { 40, 130, 110}}, {"Hard Accent",   {100, 170, 230}},
    {"Sweep Up",      { 30, 200, 255}}, {"Dusty Box",     { 75, 120,  80}},
    {"Liquid",        { 85, 160, 150}}, {"Screamer",      {120, 240, 190}},
    {"Short Tick",    { 95, 140, 180}}, {"Long Slide",    { 55, 180, 210}},
    {"Rave Stab",     {110, 200, 220}}, {"Mellow",        { 65,  90,  90}},
    {"Night Drive",   { 50, 170, 160}}, {"Chrome",        {130, 150, 200}},
};
// Each sound's own settings (rows 2…6, 0..255): wave (value/64), decay, accent, squash, sub.
constexpr std::array<int, 5> kAcidBoxSounds[16] = {
    {{ 32, 100,  60,  90,   0}}, {{ 32,  80, 180, 140,   0}}, {{ 96, 120,  60,  70,  60}}, {{ 32, 160, 120, 120,   0}},
    {{ 96, 140,  40,  60, 120}}, {{ 32,  60, 255, 170,   0}}, {{ 32, 180, 140, 110,   0}}, {{ 96,  90,  80, 100,  40}},
    {{ 32, 130, 100,  80,   0}}, {{ 32,  50, 220, 200,   0}}, {{ 96,  20, 150, 110,   0}}, {{ 32, 220, 120, 100,   0}},
    {{ 96,  40, 200, 150,   0}}, {{ 96, 150,  40,  50,  80}}, {{ 32, 170, 110,  90,  30}}, {{ 32,  70, 170, 160,   0}},
};
// REESE BASS: A detune, B cutoff, C movement (bass_synths.h).
constexpr NamedPreset kReeseBassPresets[16] = {
    {"Neuro Growl",   {160, 120, 180}}, {"Dark Rolling",  {110,  80, 120}},
    {"Detuned Sub",   {200,  60,  60}}, {"Wide Mono",     {230, 140,  80}},
    {"Moving Wall",   {140, 110, 230}}, {"Tight Reese",   { 90, 130,  40}},
    {"Phase Rider",   {180, 100, 200}}, {"Fat Saw",       {210, 150,  60}},
    {"Hollow Reese",  {120,  70, 160}}, {"Wobble Slow",   {150,  90, 255}},
    {"Rumble",        {100,  50,  90}}, {"Cavern",        {170,  60, 140}},
    {"Rusty",         {190, 170, 110}}, {"Steel Bass",    {130, 190,  50}},
    {"Slow Tide",     {145,  85, 210}}, {"Heavy Weather", {220, 100, 150}},
};
// Each sound's own settings (rows 2…6, 0..255): voices (value/128 + 2), sub, resonance, squash, drift speed.
constexpr std::array<int, 5> kReeseBassSounds[16] = {
    {{192, 128,  70, 140, 120}}, {{192, 170,  40,  90,  60}}, {{ 64, 200,  20,  60,  40}}, {{192, 110,  50, 100,  90}},
    {{192, 140,  90, 120, 130}}, {{ 64, 140,  60, 110,  50}}, {{192, 100, 110, 100, 150}}, {{192, 160,  30, 160,  70}},
    {{ 64,  90, 120,  80,  80}}, {{192, 150, 100, 130, 100}}, {{192, 220,  30, 120,  30}}, {{192, 120,  80,  70,  50}},
    {{192, 100,  60, 180, 110}}, {{ 64, 130, 140, 150,  90}}, {{192, 150,  60,  90,  40}}, {{192, 180,  50, 170, 100}},
};

const NamedPreset* named_preset(int model, int variation) {
    if (model == kAcidBoxModel && variation >= 0 && variation < 16) return &kAcidBoxPresets[variation];
    if (model == kReeseBassModel && variation >= 0 && variation < 16) return &kReeseBassPresets[variation];
    if (model == kSingFrogModel && variation >= 0 && variation < 16) return &kSingFrogPresets[variation];
    if (model == kFrogVoiceModel && variation >= 0 && variation < 16) return &kFrogVoicePresets[variation];
    if (model == kDubSirenModel && variation >= 0 && variation < 16) return &kDubSirenPresets[variation];
    if (model == kFmSysexModel && variation >= 0 && variation < 16) return &kFmSysexPresets[variation];
    if (model == kDcoPolyModel && variation >= 0 && variation < 16) return &kDcoPolyPresets[variation];
    if (model == kSidChipModel && variation >= 0 && variation < 16) return &kSidChipPresets[variation];
    if (model == kFormantChoirModel && variation >= 0 && variation < 16) return &kFormantChoirPresets[variation];
    if (model == kSpectralMorphModel && variation >= 0 && variation < 16) return &kSpectralMorphPresets[variation];
    if (model == kSpectralFreezeModel && variation >= 0 && variation < 16) return &kSpectralFreezePresets[variation];
    if (model == kSpectralAdditiveModel && variation >= 0 && variation < 16) return &kSpectralAdditivePresets[variation];
    static constexpr NamedPreset gravityExtras[4][4] = {
        {{"Cassette Drift",{121,168,112}},{"Octave Drop",{57,110,82}},{"Long Ascent",{160,240,28}},{"Jump Cut",{255,191,15}}},
        {{"Felt Ball",{94,152,46}},{"Fast Bounce",{235,182,28}},{"Slow Moon",{31,199,150}},{"Split Pin",{202,85,233}}},
        {{"Reel Bells",{87,58,160}},{"Bright Ellipse",{186,227,78}},{"Far Orbit",{42,176,197}},{"Broken Clock",{239,249,236}}},
        {{"Tape Rain",{97,115,166}},{"Heavy Drops",{215,126,55}},{"Thin Mist",{39,56,225}},{"Static Shower",{229,246,181}}},
    };
    static constexpr NamedPreset drumExtras[4] = {
        {"Tape Drum",{78,77,145}}, {"Hard Transient",{158,196,39}},
        {"Soft Room",{101,65,191}}, {"Digital Grit",{179,210,92}},
    };
    if (variation >= kLegacyNamedVariations) {
        const int extra = variation - kLegacyNamedVariations;
        if (model >= kOctaveOrbitModel && model < kGravityFirstModel + kGravityModelCount)
            return &gravityExtras[model-kOctaveOrbitModel][extra];
        if ((model >= 21 && model <= 23) || (model >= 57 && model <= 60))
            return &drumExtras[extra];
        return nullptr;
    }
    if (model == kOctaveOrbitModel) return &kOrbitPresets[variation];
    if (is_gravity_model(model)) return &kGravityPresets[model - kGravityFirstModel][variation];
    return nullptr;
}

constexpr const char* kGravityScaleNames[] = {"Minor pentatonic", "Major pentatonic", "Dorian", "Chromatic"};
constexpr int kGravityScaleValues[] = {0, 85, 170, 255};
int gravity_scale_index(int value) { return std::clamp(value, 0, 255) * 4 / 256; }
int gravity_default_scale(int model) {
    return model == kGravityFirstModel + 1 ? 2 : model == kGravityFirstModel + 2 ? 1 : 0;
}
bool factory_code_valid(int code) {
 if(code<0 || (code&(1<<30)))return false;
 // Folder synths always use the extended form, any of their sounds (a missing folder's too).
 if((code&extendedFlag)&&(code&~(extendedFlag|0xfffff))==0&&extended_model(code)>=kFirstFolderModel){
  const int m=extended_model(code);if(!folder_registered(m))return false;
  const auto* f=folder_synth(m);return f?extended_variation(code)<f->presetCount:true;
 }
 if(code&extendedFlag)return (code&~(extendedFlag|0xfff))==0 && extended_model(code)<model_count() && (code&15)>=4 && (code&15)<variation_count();
 return code<model_count()*variations;
}
}
static const char* braidsNames[]={"B CSAW","B MORPH","B SAW SQUARE","B SINE TRIANGLE","B BUZZ","B SQUARE SUB","B SAW SUB","B SQUARE SYNC","B SAW SYNC","B TRIPLE SAW","B TRIPLE SQUARE","B TRIPLE TRIANGLE","B TRIPLE SINE","B TRIPLE RING MOD","B SAW SWARM","B SAW COMB","B TOY","B DIGITAL FILTER LP","B DIGITAL FILTER PK","B DIGITAL FILTER BP","B DIGITAL FILTER HP","B VOSIM","B VOWEL","B VOWEL FOF","B HARMONICS","B FM","B FEEDBACK FM","B CHAOTIC FEEDBACK FM","B PLUCKED","B BOWED","B BLOWN","B FLUTED","B STRUCK BELL","B STRUCK DRUM","B KICK","B CYMBAL","B SNARE","B WAVETABLES","B WAVE MAP","B WAVE LINE","B WAVE PARAPHONIC","B FILTERED NOISE","B TWIN PEAKS NOISE","B CLOCKED NOISE","B GRANULAR CLOUD","B PARTICLE NOISE","B DIGITAL MODULATION","B QUESTION MARK"};
int model_count(){return legacyModels + additionalModels;}
namespace {
// A model a code may name: a built-in one, or a folder synth's number, whether its folder is built or not.
bool known_model(int m){return (m>=0&&m<model_count())||folder_registered(m);}
}
bool synth_needs_strike(int model){
 if(model>=kFirstFolderModel){const auto* f=folder_synth(model);return f&&f->struck;}
 return (model>=2&&model<=4)||(model>=19&&model<=23)||model==52||(model>=56&&model<=60)||
        (model>=72&&model<=81)||(model>=82&&model<94&&(model-82)%4==2)||model==107;
}
const char* model_name(int m){
 if(m>=kFirstFolderModel){if(const auto* f=folder_synth(m))return f->name;return folder_registered(m)?"MISSING SYNTH":"UNKNOWN";}
 if(m<0||m>=model_count())return "UNKNOWN";
 if(m>=legacyModels)return additionalNames[m-legacyModels];
 if(m<24)return plaitsNames[m];m-=24;
 if(m<braidsCount)return braidsNames[m];m-=braidsCount;
 if(m<6)return ringsNames[m];return elementsNames[m-6];
}
int macro_count(int model){
 if(model>=kFirstFolderModel){const auto* f=folder_synth(model);return f?f->macroCount:0;}
 if(model<0||model>=model_count())return 0;
 return model>=24&&model<24+braidsCount?2:3;
}
const char* macro_name(int model,int index){
 if(index<0||index>=macro_count(model))return "";
 if(model>=kFirstFolderModel)return folder_synth(model)->macros[index];
 // Names follow the parameter derivations in the corresponding Plaits engine*/..._engine.cc.
 // Several macros deliberately span two functions; both are named rather than implying an
 // independent control that the firmware does not expose.
 static const char* plaits[24][3]={
  {"Resonance / slope","Cutoff","Wave / sub"},
  {"Ratio","PD amount","Pulse width"},
  {"DX patch","Brightness","Envelope"},{"DX patch","Brightness","Envelope"},{"DX patch","Brightness","Envelope"},
  {"Terrain","Radius","Offset"},{"Chord","Filter / ensemble","Registration"},{"Chord","Arp / inversion","Waveform"},
  {"Detune","Square / sync","Saw shape"},{"Wave shape","Fold amount","Pulse / slope"},
  {"FM ratio","FM index","Feedback"},{"Ratio / bleed","Formant","Grain shape"},
  {"Spectral bumps","Centroid","Slope"},{"Table Z","Table X","Table Y"},
  {"Chord","Inversion","Registration"},{"Speech model","Formant shift","Vowel / word"},
  {"Spread","Density","Grain size"},{"Mode / cutoff","Clock","Resonance"},
  {"Spread","Density","Diffusion / Q"},{"Structure","Brightness","Decay"},
  {"Structure","Brightness","Damping"},{"FM / drive","Tone","Decay"},
  {"Snappy","Tone","Decay"},{"Noisiness","Tone","Decay"}
 };
 static const char* braids[]={"Timbre","Color"};
 static const char* rings[]={"Structure","Brightness","Damping"};
 static const char* elements[]={"Geometry","Brightness","Damping"};
 static const char* extras[][3]={
  {"Source color","Grain size","Spread / density"}, // Tape cloud
  {"Source color","Grain size","Spread / density"}, // Shimmer cloud
  {"Source color","Grain size","Spread / density"}, // Reverse dust
  {"Source color","Grain size","Spread / density"}, // Chord swarm
  {"Formant","Grain size","Pitch spread"},          // Formant grains: density follows the note
  {"Source color","Grain size","Spread / density"}, // Spray cloud
  {"Partial spread","Grain size","Spread / density"},
  {"Read position","Grain size","Gap / spread"},    // Stutter: C sets a gap, not overlap density
  {"Detune","Side level","Sub level"},
  {"Shape X","Shape Y","Phase blend"},
  {"Ratio","Index","Feedback"},
  {"Ring ratio 1","Ring ratio 2","Ring blend"},
  {"Rolloff","Even harmonics","Phase warp"},
  {"Decay","Brightness","Dispersion"},
  {"Bow speed","Friction","Brightness"},
  {"Formant 1","Formant 2","Upper formant"},
  {"Sync ratio","Wave blend","Pulse width"},
  {"Fold amount","Wave blend","Symmetry"},
  {"Glide rate","Octave spread","Root anchor"},
  {"Gravity","Rebound","Pitch spread"},
  {"Orbit speed","Eccentricity","Pitch spread"},
  {"Gravity","Rain density","Pitch spread"},
  {"Brightness","Spectral comb","Stretch"},         // SP ADDITIVE
  {"Position","Smear","Tilt"},                      // SP FREEZE
  {"Morph","Motion","Warp"},                        // SP MORPH
  {"Vowel","Ensemble","Breath"},                    // FORMANT CHOIR
  {"Colour","Arp","Cutoff"},                        // SID CHIP
  {"Cutoff","Resonance","Chorus"},                  // DCO POLY
  {"Brightness","Envelope","Velocity"},             // FM SYSEX
  {"LFO rate","LFO depth","Sweep"},                 // DUB SIREN
  {"Croak","Throat","Dip"},                         // CROAKER
  {"Mouth","Breath","Throat"},                      // FROGGY
  {"Cutoff","Resonance","Env mod"},                 // ACID BOX
  {"Detune","Cutoff","Movement"}                    // REESE BASS
 };
 if(model<24)return plaits[model][index];
 if(model<24+braidsCount){
  // Braids digital_oscillator.cc: parameter0 is FM depth, parameter1 modulator frequency.
  if(model>=49&&model<=51)return index==0?"FM index":"FM ratio";
  if(model==46)return index==0?"Vowel":"Formant shift";
  if(model==48)return index==0?"Harmonic peak":"Spectral width";
  if(model==52)return index==0?"Decay / loss":"Pick position";
  if(model==56)return index==0?"Damping":"Inharmonicity";
  if(model==57)return index==0?"Damping":"Brightness";
  if(model==58)return index==0?"Decay":"Tone";
  if(model==59)return index==0?"Cutoff":"Metal / noise";
  if(model==60)return index==0?"Tone balance":"Snappy / decay";
  if(model==61)return index==0?"Table position":"Table bank";
  if(model==62)return index==0?"Wave X":"Wave Y";
  if(model==63)return index==0?"Wave position":"Wave mix";
  if(model==64)return index==0?"Waveform":"Chord";
  return braids[index];
 }
 if(model<24+braidsCount+6)return rings[index];
 if(model==81){static const char* ominous[]={"Filter mode / Q","Cutoff","Damping"};return ominous[index];}
 if(model<legacyModels+elementsProfiles)return elements[index];
 return extras[model-legacyModels-elementsProfiles][index];
}
int variation_count(){return static_cast<int>(sizeof(variants)/sizeof(*variants));}
int variation_count(int model){
 const auto* f=model>=kFirstFolderModel?folder_synth(model):nullptr;return f?f->presetCount:variation_count();
}
int preset_code(int model,int variant){
 if(model>=kFirstFolderModel){
  const auto* f=folder_synth(model);
  if(!folder_registered(model)||variant<0||variant>=(f?f->presetCount:kMaxVariations))return -1;
  return encode_extended(model,variant);
 }
 if(model<0||model>=model_count()||variant<0||variant>=variation_count())return -1;
 return variant<variations?model*variations+variant:encode_extended(model,variant);
}
int preset_model(int code){return (code&kCustomFlag)?custom_model(code):(code&extendedFlag)?extended_model(code):code/variations;}
int preset_variation(int code){return (code&(1<<30))?0:(code&extendedFlag)?extended_variation(code):code%variations;}
std::array<int,3> preset_macros(int code){
 if(preset_model(code)>=kFirstFolderModel){
  const auto* f=folder_synth(preset_model(code));const int v=preset_variation(code);
  if(!f||v<0||v>=f->presetCount)return {128,128,128};
  const auto& m=f->presets[v].macros;return {m[0],m[1],m[2]};
 }
 const int v=std::clamp(preset_variation(code),0,variation_count()-1);
 if(const auto* preset=named_preset(preset_model(code),v))return preset->macros;
 return {static_cast<int>(std::lround(macroA[v]*255)),static_cast<int>(std::lround(macroB[v]*255)),static_cast<int>(std::lround(macroC[v]*255))};
}
std::string preset_name(int code){
 if(!factory_code_valid(code))return "UNKNOWN";
 const int model=preset_model(code),variant=preset_variation(code);
 if(model>=kFirstFolderModel){
  const auto* f=folder_synth(model);
  return std::string(model_name(model))+" / "+(f?f->presets[variant].name:"SOUND "+std::to_string(variant+1));
 }
 const auto* preset=named_preset(model,variant);
 const char* name=preset?preset->name:variants[variant];
 return std::string(model_name(model))+" / "+name;
}
std::string uri(int code){return "/@mutable/"+std::to_string(code)+".wav";}
int custom_code(int model,int a,int b,int c){return encode_custom(known_model(model)?model:std::clamp(model,0,model_count()-1),std::clamp(a,0,255)/2,std::clamp(b,0,255)/2,std::clamp(c,0,255)/2);}
std::string custom_uri(int model,int a,int b,int c){return "/@mutable/p"+std::to_string(model)+"-"+std::to_string(a)+"-"+std::to_string(b)+"-"+std::to_string(c)+".wav";}
int model_id(int code){return preset_model(code);}
bool valid_code(int code){return code>=0&&(factory_code_valid(code)||((code&kCustomFlag)&&!(code&kExtendedFlag)&&known_model(model_id(code))));}
namespace {
bool plaits_lpg(int model){return !(model>=2&&model<=4)&&model<19;}
bool elements_modal(int model){return model==78||(model>=82&&model<86);}
// Physical firmware parameter slot <-> the visible, contiguous per-model control array.
int elements_slot(int model,int row){return row<12?row:model==81?row+1:elements_modal(model)?row:row+2;}
int elements_row(int model,int slot){
 if(slot<12)return slot;
 if(model==81)return slot==12?-1:slot-1;
 if(elements_modal(model))return slot;
 return slot<14?-1:slot-2;
}
}

int synth_param_count(int model){
 if(model>=kFirstFolderModel){const auto* f=folder_synth(model);return f?f->shownControls:0;}
 if(model<0||model>=model_count())return 0;
 if(is_gravity_model(model))return 3;
 if(model==kSpectralFreezeModel)return 4;
 if(is_voice_model(model))return 6;
 if(model==kSidChipModel)return 8;
 if(model==kDcoPolyModel)return 15;
 if(model==kDubSirenModel)return 9;
 if(model==kFrogVoiceModel)return 8;
 if(model==kSingFrogModel)return 10;
 if(model==kAcidBoxModel||model==kReeseBassModel)return 7;
 if(model==kFmSysexModel)return 4;
 if(is_spectral_model(model))return 6;
 if(model<24)return plaits_lpg(model)?4:2;if(model<72)return 3;if(model<78)return model==76?4:3;
 if(model<94)return model==81?15:elements_modal(model)?16:14;if(model<102)return 5;return 2;
}
const char* synth_param_name(int model,int index){
 if(index<0||index>=synth_param_count(model))return "";
 if(model>=kFirstFolderModel)return folder_synth(model)->controls[index].name;
 static const char* plaits[]={"Decay","LPG colour","Aux mix","Accent"};
 static const char* braids[]={"Bit depth","Sample rate","Output tone"};
 static const char* rings[]={"Exciter position","Polyphony","Aux mix","Chord"};
 static const char* elements[]={"Bow level","Bow timbre","Blow level","Blow texture","Blow timbre","Strike level","Strike type","Strike timbre","Exciter position","Space","Exciter envelope","Excitation strength","Modulation rate","Modulation depth","Reverb diffusion","Reverb tone"};
 static const char* ominous[]={"Osc 2 detune","Feedback","Osc 1 level","Osc 1 ratio","Osc 1 FM index","Osc 2 level","Osc 2 ratio","Osc 2 FM index","Spatial position","Space","Envelope shape","Excitation strength","Filter separation","Reverb diffusion","Reverb tone"};
 static const char* granular[]={"Grain density","Pitch spread","Grain level","Source noise","Output tone"};
 static const char* original[]={"Output tone","Drive"};
 if(is_gravity_model(model)&&index==2)return "Pitch scale";
 if(model==kSpectralFreezeModel){static const char* freeze[]={"Output tone","Drive","Source slot","Jitter"};return freeze[index];}
 if(model==kSpectralMorphModel){static const char* morph[]={"Output tone","Drive","Shape A","Shape B","Partials","Motion rate"};return morph[index];}
 if(model==kFormantChoirModel){static const char* choir[]={"Output tone","Drive","Voice","Singers","Vibrato","Vibrato rate"};return choir[index];}
 if(model==kSidChipModel){static const char* sid[]={"Output tone","Drive","Wave","Chip","Filter","Resonance","PWM","Arp speed"};return sid[index];}
 if(model==kFmSysexModel){static const char* fm[]={"Output tone","Drive","Bank","Voice"};return fm[index];}
 if(model==kAcidBoxModel){static const char* acid[]={"Output tone","Drive","Wave","Decay","Accent","Squash","Sub"};return acid[index];}
 if(model==kReeseBassModel){static const char* reese[]={"Output tone","Drive","Voices","Sub","Resonance","Squash","Drift speed"};return reese[index];}
 if(model==kSingFrogModel){static const char* sing[]={"Output tone","Drive","Lyrics","Voice","Croak","Vibrato","Glide","Coda","Syllable","Pitch source"};return sing[index];}
 if(model==kFrogVoiceModel){static const char* frog[]={"Output tone","Drive","Species","Pulses","Croak depth","Throat","Chirp","Bubble"};return frog[index];}
 if(model==kDubSirenModel){static const char* dub[]={"Output tone","Drive","Wave","LFO shape","Cutoff","Resonance","Sweep time","Fine tune","Ping"};return dub[index];}
 if(model==kDcoPolyModel){static const char* dco[]={"Output tone","Drive","Saw","Pulse","Pulse width","PWM","Sub","Noise","HPF","Env amount","Env decay","Env sustain","LFO rate","Vibrato","Key follow"};return dco[index];}
 if(is_spectral_model(model)){static const char* spectral[]={"Output tone","Drive","Partials","Even harmonics","Formant","Shimmer"};return spectral[index];}
 if(model<24)return plaits[plaits_lpg(model)?index:index+2];
 if(model==81)return ominous[index];
 return model<72?braids[index]:model<78?rings[index]:model<94?elements[elements_slot(model,index)]:model<102?granular[index]:original[index];
}
int synth_param_default(int model,int index){
 if(index<0||index>=synth_param_count(model))return 0;
 if(model>=kFirstFolderModel)return folder_synth(model)->controls[index].def;
 if(is_gravity_model(model)&&index==2)return kGravityScaleValues[gravity_default_scale(model)];
 // SP FREEZE: tone, drive, source slot 00, a little jitter
 if(model==kSpectralFreezeModel){static constexpr int freeze[]={255,0,0,24};return freeze[index];}
 // SP MORPH: tone, drive, Vowel A → Vowel O (shown when no sound's own pair applies), 64 partials, ~0.4 Hz
 if(model==kSpectralMorphModel){static constexpr int morph[]={255,0,3*16+8,6*16+8,119,96};return morph[index];}
 // FORMANT CHOIR: tone, drive, Tenor (shown when no sound's own voice applies), 8 singers, 20 cents, 5.5 Hz
 if(model==kFormantChoirModel){static constexpr int choir[]={255,0,1*64+32,255,64,128};return choir[index];}
 // SID CHIP: tone, drive, Pulse, 8580, low pass, some resonance, no PWM, 1 frame per arp step
 // (wave, chip, filter, resonance, PWM and speed shown when no sound's own settings apply)
 if(model==kSidChipModel){static constexpr int sid[]={255,0,2*28+14,192,32,64,0,0};return sid[index];}
 // DCO POLY: tone, drive, a plain saw through the open-ish filter, HPF flat, a little envelope, key follow half
 // (shown when no sound's own settings apply)
 // FM SYSEX: tone, drive, built-in bank A, voice 1 (shown when no sound's own voice applies)
 if(model==kFmSysexModel){static constexpr int fm[]={255,0,fm_index_value(0),fm_index_value(0)};return fm[index];}
 if(model==kDcoPolyModel){static constexpr int dco[]={255,0,255,0,0,0,0,0,1*64+32,64,128,128,120,0,128};return dco[index];}
 // DUB SIREN: tone, drive, sine, triangle LFO, filter open, a little resonance, ~1.5 s sweep, in tune, no ping
 // CROAKER: tone, drive, tree frog, two pulses, deep croak, throat centred, a little chirp and bubble
 // FROGGY: tone, drive, frog voice, some croak, a little vibrato, medium glide, coda after ~0.55 s, next syllable
 // ACID BOX: tone, drive, saw, a medium decay, a little accent, some squash, no sub
 if(model==kAcidBoxModel){static constexpr int acid[]={255,0,32,100,40,90,0};return acid[index];}
 // REESE BASS: tone, drive, three voices, half sub, a little resonance, some squash, a slow drift
 if(model==kReeseBassModel){static constexpr int reese[]={255,0,192,128,40,90,80};return reese[index];}
 if(model==kSingFrogModel){static constexpr int sing[]={255,0,0,32,128,77,85,120,0,0};return sing[index];}
 if(model==kFrogVoiceModel){static constexpr int frog[]={255,0,32,64,204,128,77,51};return frog[index];}
 if(model==kDubSirenModel){static constexpr int dub[]={255,0,32,16,255,51,128,128,0};return dub[index];}
 // SP ADDITIVE: tone, drive, partials (119 → 64), even harmonics, formant (off), shimmer
 if(is_spectral_model(model)){static constexpr int spectral[]={255,0,119,255,0,48};return spectral[index];}
 const int plaits[]={204,128,0,255},braids[]={255,255,255},rings[]={77,0,0,0},granular[]={128,128,128,0,255},original[]={255,0};
 const int elements[]={0,128,0,128,128,166,128,128,77,77,128,179,23,51,159,179};
 if(model>=78&&model<94){
  index=elements_slot(model,index);
  if(model>=82){int articulation=(model-82)%4;
   if(index==0)return articulation==0?242:articulation==3?153:0;
   if(index==2)return articulation==1?230:articulation==3?115:0;
   if(index==5)return articulation==2?199:articulation==3?102:28;
   if(index==10)return articulation==2?64:219;
   if(index==11)return 204;
  }return elements[index];
 }
 return model<24?plaits[plaits_lpg(model)?index:index+2]:model<72?braids[index]:model<78?rings[index]:model<102?granular[index]:original[index];
}
namespace {
int braids_rate(int value){static constexpr int rates[]={4000,6000,8000,12000,16000,24000,32000,48000,96000};return rates[(std::clamp(value,0,255)*8+127)/255];}
// The two string models a chord command plays exactly: 73 SYMPATHETIC, 76 QUANT STRINGS.
bool rings_sympathetic(int model){return model==73||model==76;}
int rings_polyphony(int value){return value<64?1:value<192?2:4;}
int choir_singers(int value){return 1+(std::clamp(value,0,255)*7+127)/255;}
int sid_wave(int value){return std::min(std::clamp(value,0,255)/28,SidChip::kWaveCount-1);}
}
int synth_param_adjust(int model,int index,int value,int direction,bool coarse){
 if(index<0||index>=synth_param_count(model))return -1;
 value=value<0?synth_param_default(model,index):std::clamp(value,0,255);
 const int sign=direction>0?1:direction<0?-1:0;
 if(model>=kFirstFolderModel){
  const int n=folder_synth(model)->controls[index].choices;   // one press, one choice (value = choice's middle)
  if(n>1)return (std::clamp(value*n/256+sign,0,n-1)*256+128)/n;
  return std::clamp(value+sign*(coarse?16:1),0,255);
 }
 if(is_gravity_model(model)&&index==2)return kGravityScaleValues[std::clamp(gravity_scale_index(value)+sign,0,3)];
 if(model>=24&&model<72&&index==0){const int bits=std::clamp(4+value*12/255+sign,4,16);return ((bits-4)*255+11)/12;}
 if(model>=24&&model<72&&index==1){const int step=std::clamp((value*8+127)/255+sign,0,8);return (step*255+4)/8;}
 if(model>=72&&model<78&&index==1){const int current=value<64?0:value<192?1:2;const int step=std::clamp(current+sign,0,2);return step==0?0:step==1?128:255;}
 if(model==76&&index==3){const int chord=std::clamp(value*10/255+sign,0,10);return (chord*255+9)/10;}
 // SP MORPH shapes: one press, one shape (value = shape·16 + 8)
 if(model==kSpectralMorphModel&&(index==2||index==3))return std::clamp(value/16+sign,0,SpectralMorph::kShapeCount-1)*16+8;
 // FORMANT CHOIR voice and singers: one press, one step
 if(model==kFormantChoirModel&&index==2)return std::clamp(value/64+sign,0,FormantChoir::kVoiceCount-1)*64+32;
 if(model==kFormantChoirModel&&index==3){const int n=std::clamp(choir_singers(value)+sign,1,FormantChoir::kMaxSingers);return ((n-1)*255+6)/7;}
 // SID CHIP wave, chip, filter and arp speed: one press, one step
 if(model==kSidChipModel&&index==2)return std::clamp(sid_wave(value)+sign,0,SidChip::kWaveCount-1)*28+14;
 if(model==kSidChipModel&&index==3)return std::clamp(value/128+sign,0,1)*128+64;
 if(model==kSidChipModel&&index==4)return std::clamp(value/64+sign,0,SidChip::kModeCount-1)*64+32;
 if(model==kSidChipModel&&index==7){const int n=std::clamp(choir_singers(value)+sign,1,8);return ((n-1)*255+6)/7;}
 // FM SYSEX bank and voice: one press, one step (the app limits the bank to what it found)
 if(model==kFmSysexModel&&index==kFmBankParam)return fm_index_value(std::clamp(fm_bank_index(value)+sign,0,kFmMaxBanks-1));
 if(model==kFmSysexModel&&index==kFmVoiceParam)return fm_index_value(std::clamp(fm_voice_index(value)+sign,0,fm_sysex::kVoicesPerBank-1));
 // DCO POLY HPF: one press, one position
 if(model==kDcoPolyModel&&index==8)return std::clamp(value/64+sign,0,DcoPoly::kHpfCount-1)*64+32;
 // DUB SIREN wave and LFO shape: one press, one step
 if(model==kAcidBoxModel&&index==2)return std::clamp(value/64+sign,0,AcidBox::kWaveCount-1)*64+32;
 if(model==kReeseBassModel&&index==2)return std::clamp(value/128+sign,0,1)*128+64;
 if(model==kSingFrogModel&&index==kSingVoiceParam)return std::clamp(value/64+sign,0,SingFrog::kVoiceCount-1)*64+32;
 if(model==kSingFrogModel&&index==kSingPitchParam)return std::clamp(value/128+sign,0,1)*128+64;
 if(model==kSingFrogModel&&index==kSingSyllableParam)return std::clamp(value/5+sign*(coarse?4:1),0,sing::kMaxSyllables)*5;
 if(model==kSingFrogModel&&index==kSingLyricParam)return value;
 if(model==kFrogVoiceModel&&index==2)return std::clamp(value/64+sign,0,FrogVoice::kSpeciesCount-1)*64+32;
 if(model==kFrogVoiceModel&&index==3)return std::clamp(value/64+sign,0,3)*64+32;
 if(model==kDubSirenModel&&index==2)return std::clamp(value/64+sign,0,DubSiren::kWaveCount-1)*64+32;
 if(model==kDubSirenModel&&index==3)return std::clamp(value/32+sign,0,DubSiren::kLfoCount-1)*32+16;
 return std::clamp(value+sign*(coarse?16:1),0,255);
}
namespace {
int spectral_partials(int value){return 8+std::clamp(value,0,255)*(SpectralAdditive::kMaxPartials-8)/255;}
int morph_shape(int value){return std::clamp(value,0,255)/16;}
float morph_rate_hz(int value){return .05f*std::exp2(6.32f*std::clamp(value,0,255)/255.f);}
float spectral_formant_hz(int value){return 200.f*std::exp2(6.3f*std::clamp(value,0,255)/255.f);}
int choir_voice(int value){return std::clamp(value,0,255)/64;}
float choir_vibrato_cents(int value){return 80.f*std::clamp(value,0,255)/255.f;}
float choir_vibrato_hz(int value){return 3.5f+4.f*std::clamp(value,0,255)/255.f;}
float dco_decay_seconds(int value){return .01f*std::exp2(8.6f*std::clamp(value,0,255)/255.f);}
float dco_lfo_hz(int value){return .1f*std::exp2(7.6f*std::clamp(value,0,255)/255.f);}
float dco_vibrato_cents(int value){return 60.f*std::clamp(value,0,255)/255.f;}
}
std::string synth_param_value(int model,int index,int value,const int* all){
 if(model>=kFirstFolderModel){
  const auto* f=folder_synth(model);if(!f||index<0||index>=f->controlCount)return "";
  const auto& c=f->controls[index];if(value<0)value=c.def;value=std::clamp(value,0,255);
  if(c.choices>1&&f->choiceName)if(const char* n=f->choiceName(index,std::min(value*c.choices/256,c.choices-1),all))return n;
  if(c.choices>1&&c.choiceNames)return c.choiceNames[std::min(value*c.choices/256,c.choices-1)];
  char text[48];std::snprintf(text,sizeof(text),"%.0f %%",100.f*value/255.f);
  if(c.unit&&*c.unit&&std::string(c.unit)!="%")std::snprintf(text,sizeof(text),"%d %s",value,c.unit);
  return text;
 }
 if(is_gravity_model(model)&&index==2)return kGravityScaleNames[value<0?gravity_default_scale(model):gravity_scale_index(value)];
 if(value<0)return "Factory";
 value=std::clamp(value,0,255);char text[48];
 if(model>=24&&model<72&&index==0)std::snprintf(text,sizeof(text),"%d bit",4+value*12/255);
 else if(model>=24&&model<72&&index==1)std::snprintf(text,sizeof(text),"%.1f kHz",braids_rate(value)/1000.f);
 else if(model>=72&&model<78&&index==1)std::snprintf(text,sizeof(text),"%d voices",rings_polyphony(value));
 else if(model==76&&index==3)std::snprintf(text,sizeof(text),"Chord %d",1+value*10/255);
 else if(model==kSpectralFreezeModel&&index==kFreezeSourceParam)std::snprintf(text,sizeof(text),"Slot %02X",value);
 else if(model==kSpectralAdditiveModel&&index==2)std::snprintf(text,sizeof(text),"%d partials",spectral_partials(value));
 else if(model==kSpectralMorphModel&&(index==2||index==3))std::snprintf(text,sizeof(text),"%s",SpectralMorph::kShapeNames[morph_shape(value)]);
 else if(model==kSpectralMorphModel&&index==4)std::snprintf(text,sizeof(text),"%d partials",spectral_partials(value));
 else if(model==kSpectralMorphModel&&index==5)std::snprintf(text,sizeof(text),"%.2f Hz",morph_rate_hz(value));
 else if(model==kFormantChoirModel&&index==2)std::snprintf(text,sizeof(text),"%s",FormantChoir::kVoiceNames[choir_voice(value)]);
 else if(model==kFormantChoirModel&&index==3)std::snprintf(text,sizeof(text),choir_singers(value)==1?"%d singer":"%d singers",choir_singers(value));
 else if(model==kFormantChoirModel&&index==4)std::snprintf(text,sizeof(text),"%.0f cents",choir_vibrato_cents(value));
 else if(model==kFormantChoirModel&&index==5)std::snprintf(text,sizeof(text),"%.1f Hz",choir_vibrato_hz(value));
 else if(model==kSidChipModel&&index==2)std::snprintf(text,sizeof(text),"%s",SidChip::kWaveNames[sid_wave(value)]);
 else if(model==kSidChipModel&&index==3)std::snprintf(text,sizeof(text),"%s",value<128?"6581":"8580");
 else if(model==kSidChipModel&&index==4)std::snprintf(text,sizeof(text),"%s",SidChip::kModeNames[value/64]);
 else if(model==kFmSysexModel&&index==kFmBankParam&&fm_bank_index(value)<kFmFactoryBanks)std::snprintf(text,sizeof(text),"Built-in %c",'A'+fm_bank_index(value));
 else if(model==kFmSysexModel&&index==kFmBankParam)std::snprintf(text,sizeof(text),"Bank %d",fm_bank_index(value)-kFmFactoryBanks+1);
 else if(model==kFmSysexModel&&index==kFmVoiceParam)std::snprintf(text,sizeof(text),"Voice %d",fm_voice_index(value)+1);
 else if(model==kAcidBoxModel&&index==2)std::snprintf(text,sizeof(text),"%s",AcidBox::kWaveNames[std::min(value/64,AcidBox::kWaveCount-1)]);
 else if(model==kAcidBoxModel&&index==3)std::snprintf(text,sizeof(text),"%.2f s",AcidBox::decay_seconds(value/255.f));
 else if(model==kReeseBassModel&&index==2)std::snprintf(text,sizeof(text),"%d voices",value>=128?3:2);
 else if(model==kReeseBassModel&&index==6)std::snprintf(text,sizeof(text),"%.2f Hz",ReeseBass::drift_hz(value/255.f));
 else if(model==kSingFrogModel&&index==kSingVoiceParam)std::snprintf(text,sizeof(text),"%s",SingFrog::kVoiceNames[std::min(value/64,SingFrog::kVoiceCount-1)]);
 else if(model==kSingFrogModel&&index==5)std::snprintf(text,sizeof(text),"%.0f cents",45.f*value/255.f);
 else if(model==kSingFrogModel&&index==6)std::snprintf(text,sizeof(text),"%.0f ms",SingFrog::glide_ms(value/255.f));
 else if(model==kSingFrogModel&&index==7){const float ms=SingFrog::coda_ms(value/255.f);if(ms<=0.f)std::snprintf(text,sizeof(text),"Off");else std::snprintf(text,sizeof(text),"%.2f s",ms/1000.f);}
 else if(model==kSingFrogModel&&index==kSingSyllableParam){if(value<5)std::snprintf(text,sizeof(text),"Auto");else std::snprintf(text,sizeof(text),"No. %d",value/5);}
 else if(model==kSingFrogModel&&index==kSingPitchParam)std::snprintf(text,sizeof(text),"%s",value>=128?"Mic":"Note");
 else if(model==kSingFrogModel&&index==kSingLyricParam)std::snprintf(text,sizeof(text),"A+Right: type");
 else if(model==kFrogVoiceModel&&index==2)std::snprintf(text,sizeof(text),"%s",FrogVoice::kSpeciesNames[std::min(value/64,FrogVoice::kSpeciesCount-1)]);
 else if(model==kFrogVoiceModel&&index==3)std::snprintf(text,sizeof(text),value<64?"%d pulse":"%d pulses",1+std::min(value/64,3));
 else if(model==kDubSirenModel&&index==2)std::snprintf(text,sizeof(text),"%s",DubSiren::kWaveNames[std::min(value/64,DubSiren::kWaveCount-1)]);
 else if(model==kDubSirenModel&&index==3)std::snprintf(text,sizeof(text),"%s",DubSiren::kLfoNames[std::min(value/32,DubSiren::kLfoCount-1)]);
 else if(model==kDubSirenModel&&index==4)std::snprintf(text,sizeof(text),"%.0f Hz",DubSiren::cutoff_hz(value/255.f));
 else if(model==kDubSirenModel&&index==6)std::snprintf(text,sizeof(text),"%.2f s",DubSiren::sweep_seconds(value/255.f));
 else if(model==kDubSirenModel&&index==7)std::snprintf(text,sizeof(text),"%+.0f cents",(value-128)*50.f/128.f);
 else if(model==kDcoPolyModel&&index==8)std::snprintf(text,sizeof(text),"%s",DcoPoly::kHpfNames[value/64]);
 else if(model==kDcoPolyModel&&index==10)std::snprintf(text,sizeof(text),"%.2f s",dco_decay_seconds(value));
 else if(model==kDcoPolyModel&&index==12)std::snprintf(text,sizeof(text),"%.2f Hz",dco_lfo_hz(value));
 else if(model==kDcoPolyModel&&index==13)std::snprintf(text,sizeof(text),"%.0f cents",dco_vibrato_cents(value));
 else if(model==kSidChipModel&&index==7)std::snprintf(text,sizeof(text),choir_singers(value)==1?"%d frame":"%d frames",choir_singers(value));
 else if(model==kSpectralAdditiveModel&&index==4&&value==0)std::snprintf(text,sizeof(text),"Off");
 else if(model==kSpectralAdditiveModel&&index==4)std::snprintf(text,sizeof(text),"%.0f Hz",spectral_formant_hz(value));
 else if(model>=78&&model<94&&elements_slot(model,index)==12)std::snprintf(text,sizeof(text),"%.2f Hz",.05f+4.95f*value/255.f);
 else std::snprintf(text,sizeof(text),"%.0f %%",100.f*value/255.f);
 return text;
}
namespace {
// Hidden knobs (synth_controls.h): every one plays as today while unset (-1).
enum HiddenFormat{kSignedPercent,kChoice,kAttackTime,kSeconds,kOctaves,kTimes,kFmLevel};
constexpr int kFmAlgorithmSlot=kHiddenSlot0, kFmLevelSlot=kHiddenSlot0+2, kFmSwitchSlot=kHiddenSlot0+8;
// An OP LEVEL knob: 0 is Patch, 1..255 the DX7's levels 0..99 (fm_level_value is the lowest byte of each).
constexpr int fm_level(int v){return (v-1)*99/254;}
constexpr int fm_level_value(int level){return 1+(level*254+98)/99;}
// notched: a list whose choices are the clicks of one dial on the hardware (Braids' encoder settings), shown as a
// knob that turns in those clicks.
struct HiddenKnob{const char* name;const char* group;int slot;int def;int format;int choices;const char* const* names;bool notched=false;};
const char* const kGateNames[]={"Pluck","Held"};
const char* const kOffOnNames[]={"Off","On"};
const char* const kIntensityNames[]={"OFF","1","2","3","FULL"};   // Braids' DRFT and SIGN, as its display shows them
const char* const kSidAttackNames[]={"2 ms","8 ms","16 ms","24 ms","38 ms","56 ms","68 ms","80 ms","100 ms","250 ms","500 ms","800 ms","1 s","3 s","5 s","8 s"};
const char* const kSidDecayNames[]={"6 ms","24 ms","48 ms","72 ms","114 ms","168 ms","204 ms","240 ms","300 ms","750 ms","1.5 s","2.4 s","3 s","9 s","15 s","24 s"};
const char* const kSidSustainNames[]={"0","1","2","3","4","5","6","7","8","9","10","11","12","13","14","15"};
const char* const kPluckNames[]={"Sustain","Pluck"};
// Braids' AD envelope steps (settings 0-15, firmware index ×8 into lut_env_portamento_increments, 4 kHz blocks).
// The module shows the step number; the time beside it is what that step measures.
const char* const kBraidsEnvNames[]={"0 (0.8 ms)","1 (2.6 ms)","2 (7.1 ms)","3 (17 ms)","4 (35 ms)","5 (68 ms)","6 (124 ms)","7 (212 ms)",
                                     "8 (346 ms)","9 (543 ms)","10 (825 ms)","11 (1.2 s)","12 (1.8 s)","13 (2.5 s)","14 (3.4 s)","15 (4.6 s)"};
constexpr int choice_value(int k,int n){return (k*256+128)/n;}
const HiddenKnob kPlaitsEnv[]={{"Env to FM","Modulation",kPlaitsEnvFmSlot,128,kSignedPercent,0,nullptr},
                              {"Env to timbre","Modulation",kPlaitsEnvTimbreSlot,128,kSignedPercent,0,nullptr},
                              {"Env to morph","Modulation",kPlaitsEnvMorphSlot,128,kSignedPercent,0,nullptr}};
// Plaits' oscillator engines: Pluck triggers the low-pass gate on every note (the module with its trigger patched),
// so Decay, LPG colour and the envelope amounts act.
const HiddenKnob kPlaitsPluck[]={{"Trigger","Envelope",kHiddenSlot0,choice_value(0,2),kChoice,2,kPluckNames},
                                {"Env to FM","Modulation",kPlaitsEnvFmSlot,128,kSignedPercent,0,nullptr},
                                {"Env to timbre","Modulation",kPlaitsEnvTimbreSlot,128,kSignedPercent,0,nullptr},
                                {"Env to morph","Modulation",kPlaitsEnvMorphSlot,128,kSignedPercent,0,nullptr}};
const HiddenKnob kDx[]={{"Env to FM","Modulation",kPlaitsEnvFmSlot,128,kSignedPercent,0,nullptr},
                       {"Env to timbre","Modulation",kPlaitsEnvTimbreSlot,128,kSignedPercent,0,nullptr},
                       {"Env to morph","Modulation",kPlaitsEnvMorphSlot,128,kSignedPercent,0,nullptr},
                       {"DX gate","Envelope",kHiddenSlot0,choice_value(0,2),kChoice,2,kGateNames}};
const HiddenKnob kAcid[]={{"Filter attack","Envelope",kHiddenSlot0,0,kAttackTime,0,nullptr},
                         {"Sweep depth","Envelope",kHiddenSlot0+1,128,kOctaves,0,nullptr}};
const HiddenKnob kSid[]={{"Attack","Envelope",kHiddenSlot0,choice_value(0,16),kChoice,16,kSidAttackNames},
                        {"Decay","Envelope",kHiddenSlot0+1,choice_value(0,16),kChoice,16,kSidDecayNames},
                        {"Sustain","Envelope",kHiddenSlot0+2,choice_value(15,16),kChoice,16,kSidSustainNames},
                        {"ADSR bug","Envelope",kHiddenSlot0+3,choice_value(0,2),kChoice,2,kOffOnNames},
                        {"Release","Envelope",kHiddenSlot0+4,choice_value(0,16),kChoice,16,kSidDecayNames}};
const HiddenKnob kDco[]={{"Filter attack","Envelope",kHiddenSlot0,23,kSeconds,0,nullptr}};
// Braids' own settings menu, step for step (vendor braids/settings.cc): DRFT and SIGN OFF..FULL, ATT, DEC, TIM, COL
// and FM 0..15, so a patch from the manual or a tutorial dials in the same numbers.
const HiddenKnob kBraids[]={{"Drift","Character",kHiddenSlot0,choice_value(0,5),kChoice,5,kIntensityNames,true},
                           {"Signature","Character",kHiddenSlot0+1,choice_value(0,5),kChoice,5,kIntensityNames,true},
                           {"Env attack","Envelope",kHiddenSlot0+2,choice_value(0,16),kChoice,16,kBraidsEnvNames,true},
                           {"Env decay","Envelope",kHiddenSlot0+3,choice_value(7,16),kChoice,16,kBraidsEnvNames,true},
                           {"Env to timbre","Envelope",kHiddenSlot0+4,choice_value(0,16),kChoice,16,kSidSustainNames,true},
                           {"Env to color","Envelope",kHiddenSlot0+5,choice_value(0,16),kChoice,16,kSidSustainNames,true},
                           {"Env to pitch","Envelope",kHiddenSlot0+6,choice_value(0,16),kChoice,16,kSidSustainNames,true}};
// FM SYSEX: the DX7 panel's ALGORITHM, FEEDBACK, each operator's OUTPUT LEVEL and its on/off switch, over the
// voice. "Patch" (the default) keeps the voice's own value. Off is the panel's switch: level 0, not saved in the voice.
const char* const kFmAlgorithmNames[]={"Patch","1","2","3","4","5","6","7","8","9","10","11","12","13","14","15","16",
                                       "17","18","19","20","21","22","23","24","25","26","27","28","29","30","31","32"};
const char* const kFmFeedbackNames[]={"Patch","0","1","2","3","4","5","6","7"};
const char* const kOnOffNames[]={"On","Off"};
const HiddenKnob kFm[]={{"Algorithm","Operators",kFmAlgorithmSlot,choice_value(0,33),kChoice,33,kFmAlgorithmNames},
                       {"Feedback","Operators",kFmAlgorithmSlot+1,choice_value(0,9),kChoice,9,kFmFeedbackNames},
                       {"Op 1 level","Operators",kFmLevelSlot,0,kFmLevel,0,nullptr},
                       {"Op 2 level","Operators",kFmLevelSlot+1,0,kFmLevel,0,nullptr},
                       {"Op 3 level","Operators",kFmLevelSlot+2,0,kFmLevel,0,nullptr},
                       {"Op 4 level","Operators",kFmLevelSlot+3,0,kFmLevel,0,nullptr},
                       {"Op 5 level","Operators",kFmLevelSlot+4,0,kFmLevel,0,nullptr},
                       {"Op 6 level","Operators",kFmLevelSlot+5,0,kFmLevel,0,nullptr},
                       {"Op 1","Operators",kFmSwitchSlot,choice_value(0,2),kChoice,2,kOnOffNames},
                       {"Op 2","Operators",kFmSwitchSlot+1,choice_value(0,2),kChoice,2,kOnOffNames},
                       {"Op 3","Operators",kFmSwitchSlot+2,choice_value(0,2),kChoice,2,kOnOffNames},
                       {"Op 4","Operators",kFmSwitchSlot+3,choice_value(0,2),kChoice,2,kOnOffNames},
                       {"Op 5","Operators",kFmSwitchSlot+4,choice_value(0,2),kChoice,2,kOnOffNames},
                       {"Op 6","Operators",kFmSwitchSlot+5,choice_value(0,2),kChoice,2,kOnOffNames}};
const HiddenKnob kDub[]={{"Ping length","Sound",kHiddenSlot0,114,kSeconds,0,nullptr}};
const HiddenKnob kGravity[]={{"Strike decay","Sound",kHiddenSlot0,128,kTimes,0,nullptr}};
template<size_t N> int knobs(const HiddenKnob (&a)[N],const HiddenKnob** out){*out=a;return int(N);}
int hidden_knobs(int model,const HiddenKnob** out){
 *out=nullptr;
 if(model>=2&&model<=4)return knobs(kDx,out);
 if(model>=19&&model<24)return knobs(kPlaitsEnv,out);
 if(model>=0&&model<19)return knobs(kPlaitsPluck,out);
 if(model>=24&&model<72)return knobs(kBraids,out);
 if(model==kAcidBoxModel)return knobs(kAcid,out);
 if(model==kSidChipModel)return knobs(kSid,out);
 if(model==kDcoPolyModel)return knobs(kDco,out);
 if(model==kDubSirenModel)return knobs(kDub,out);
 if(model==kFmSysexModel)return knobs(kFm,out);
 if(is_gravity_model(model))return knobs(kGravity,out);
 return 0;
}
// The engine's values from a hidden knob's byte (also its text): seconds, octaves, a factor.
float hidden_attack_seconds(int v){return v<=0?0.f:.001f*std::exp2(11.f*v/255.f);}   // 0 (instant), 1 ms … 2 s
float hidden_seconds(int v){return .001f*std::exp2(11.f*v/255.f);}                   // 1 ms … 2 s
float hidden_ping_seconds(int v){return .01f*std::exp2(8.f*v/255.f);}                // 10 ms … 2.56 s
float hidden_octaves(int v){return v/32.f;}                                          // 0 … 8 octaves
float hidden_times(int v){return std::exp2((v-128)/64.f);}                           // × 0.25 … 3.9
int hidden_choice(int v,int n){return std::clamp(v,0,255)*n/256;}
// The SID's ADSR is on once any of its envelope knobs is set; a DX patch holds its gate when DX gate is Held.
bool sid_adsr_on(const SynthParams& p){for(int i:{0,1,2,4})if(p[size_t(kHiddenSlot0+i)]>=0)return true;return false;}
bool dx_held(int model,const SynthParams& p){return model>=2&&model<=4&&p[kHiddenSlot0]>=0&&hidden_choice(p[kHiddenSlot0],2)==1;}
// A Plaits oscillator engine with Trigger on Pluck: its low-pass gate is struck on every note.
bool plaits_pluck(int model,const SynthParams& p){return model>=0&&model<19&&!(model>=2&&model<=4)&&p[kHiddenSlot0]>=0&&hidden_choice(p[kHiddenSlot0],2)==1;}
}
int uri_code(const char* p){
 int code=-1,n=0,model=0,a=0,b=0,c=0;
 if(p&&std::sscanf(p,"/@mutable/p%d-%d-%d-%d.wav%n",&model,&a,&b,&c,&n)==4&&n>0&&p[n]==0&&known_model(model)&&a>=0&&a<=255&&b>=0&&b<=255&&c>=0&&c<=255)return custom_code(model,a,b,c);
 n=0;if(p&&std::sscanf(p,"/@mutable/%d.wav%n",&code,&n)==1&&n>0&&p[n]==0&&factory_code_valid(code))return code;return -1;
}
struct Synth::State {
 plaits::Voice plaits{}; braids::MacroOscillator braids{};
 rings::Part rings{}; elements::Part elements{}; extra::Voice additional{}; SpectralAdditive spectral{}; SpectralFreeze freeze; SpectralMorph morph; FormantChoir choir; SidChip sid; DcoPoly dco; DubSiren dub; FrogVoice frog; SingFrog singer; AcidBox acid; ReeseBass reese; FmSysexVoice fm;
 uint8_t lyric[sing::kPackedSize]{},defaultLyric[sing::kPackedSize]{}; bool lyricSet=false; uint32_t noteIndex=0; float micSmooth=0.f; float velocity=1.f;
 fm_sysex::PackedVoice fmVoice{}; bool fmVoiceSet=false;
 const uint8_t* ext=nullptr;   // big synths: the engine row's extension bytes, valid for the block
 alignas(8) char memory[65536]{};
 // The folder synth's voice, made here (placement new) when one of its notes starts; folderModel -1 = none.
 // Allocated only in builds that carry a folder synth, so TrackWerk without one pays nothing.
 struct alignas(16) FolderMemory{unsigned char bytes[kFolderVoiceBytes];};
 std::unique_ptr<FolderMemory> folderMemory{folder_built_count()>0?new FolderMemory:nullptr};
 FolderVoice* folderVoice=nullptr; int folderModel=-1; int folderControls[kSynthParams]{};
 void folder_drop(){if(folderVoice){folderVoice->~FolderVoice();folderVoice=nullptr;}folderModel=-1;}
 ~State(){folder_drop();}
 uint16_t reverbR[32768]{},reverbE[32768]{};
 float out[48]{}, aux[48]{},zero[48]{},outR[48]{};   // outR: a stereo folder synth's right channel
 plaits::Voice::Frame frames[24]{};
 uint8_t sync[48]{}; int16_t shorts[48]{};
 NativeClock clock{24,0}; int size=24; bool strike=false; int triggerBlocks=0;
 bool released=false,releaseEdge=false;   // the note-off came (Synth::release); this block is its first
 SynthParams params=default_synth_params();
 // Live glide (specs/soft-cut-and-smoothing.md): `params` is what plays; `want` is what the host last asked for.
 // They differ only while a UI move glides. All audio thread, no allocation.
 SynthParams want=default_synth_params();
 SynthParams gFrom{},gTo{};bool gSlot[kSynthParams]{};float mNow[3]{},mFrom[3]{},mTo[3]{};bool mGlide=false;
 int gElapsed=0,gTotal=0;bool primed=false;   // gTotal>0: a glide is running; primed: update() has run since start()
 // A new glide restarts the 10 ms clock; the ones already running continue from where they are.
 void rebase(){
  for(int i=0;i<kSynthParams;++i)if(gSlot[i])gFrom[i]=params[i];
  if(mGlide)for(int k=0;k<3;++k)mFrom[k]=mNow[k];
  gElapsed=0;
 }
 void glideStep(){
  if(gTotal<=0)return;
  const float f=std::min(1.f,float(gElapsed)/float(gTotal));
  for(int i=0;i<kSynthParams;++i)if(gSlot[i]){
   const int v=f>=1.f?want[i]:gFrom[i]+int(std::lround((gTo[i]-gFrom[i])*f));
   if(v!=params[i]){params[i]=v;heard=false;}
   if(f>=1.f)gSlot[i]=false;
  }
  for(int k=0;k<3;++k)mNow[k]=mFrom[k]+(mTo[k]-mFrom[k])*f;
  if(f>=1.f){gTotal=0;gElapsed=0;mGlide=false;}
 }
 float lastOutput=0,transitionFrom=0,tone=0,braidsHeld=0,lastRight=0,transitionFromR=0;bool stereo=false;
 braids::VcoJitterSource braidsJitter; braids::SignatureWaveshaper braidsSignature; braids::Envelope braidsEnv;
 int transitionRemaining=0;float braidsHold=0;
 // The module's AC-coupled outputs (a few Hz high-pass): P VCF's pulse and B VOSIM carry a large DC the jack never shows.
 float plaitsDcX=0,plaitsDcY=0,braidsDcX=0,braidsDcY=0;int dcAge=0;
 // A new voice has no settled coupling cap: the corner starts near 30 Hz and slides to its few Hz over 50 ms, so short notes carry no offset either.
 static float dc_pole(int age,int warm,float from,float to){return age>=warm?to:from+(to-from)*float(age)/float(warm);}
 int silentSamples=0;float lastRate=48000;
 // set_macros: a track's macro in place of the sound's, 0..127 (-1 none); `now` slews to it.
 float cmdMacro[3]={-1,-1,-1},cmdMacroNow[3]={-1,-1,-1};
 bool heard=false;   // sounded since the start or the last change of pitch or control: a held model may then be reported as decayed
 // Synth::next's per-sample constants, worked out again only when the code or the output rate changes.
 int clockCode=-1;float clockRate=0;double advance=1;float trim=1,limEnv=0,limRelease=0;int limHold=0,limHoldFrames=0;bool limit=false;
 float noteHz=-1,noteValue=0;   // fill's note, worked out again only when the pitch changes
 float chord[4]={1,1,1,1},chordSemis[4]={};int chordCount=0;   // Synth::set_chord
 float parameter(int index,float authored) const{return params[index]<0?authored:params[index]/255.f;}
 void elements_chord(elements::Patch* p) const{p->num_notes=chordCount;std::copy(std::begin(chordSemis),std::end(chordSemis),p->notes);}
 void elements_controls(elements::Patch* p,int model){
  const auto ep=[&](int slot,float value){const int row=elements_row(model,slot);return row<0?value:parameter(row,value);};
  p->exciter_bow_level=ep(0,p->exciter_bow_level);p->exciter_bow_timbre=ep(1,p->exciter_bow_timbre);
  p->exciter_blow_level=ep(2,p->exciter_blow_level);p->exciter_blow_meta=ep(3,p->exciter_blow_meta);p->exciter_blow_timbre=ep(4,p->exciter_blow_timbre);
  p->exciter_strike_level=ep(5,p->exciter_strike_level);p->exciter_strike_meta=ep(6,p->exciter_strike_meta);p->exciter_strike_timbre=ep(7,p->exciter_strike_timbre);
  p->resonator_position=ep(8,p->resonator_position);p->space=ep(9,p->space);p->exciter_envelope_shape=ep(10,p->exciter_envelope_shape);
  const int rateRow=elements_row(model,12);
  p->resonator_modulation_frequency=rateRow<0||params[rateRow]<0?.5f/32000:(.05f+4.95f*parameter(rateRow,0))/32000;
  p->resonator_modulation_offset=ep(13,.2f)*.5f;
  p->reverb_diffusion=ep(14,.625f);p->reverb_lp=ep(15,.7f);
 }
 // Braids' empty constructor leaves interpolation history (DigitalOscillator::pitch_ among it) as the
 // heap left it; the firmware ran from zeroed static storage, so start from that (PT-LOCAL-PATCHES.md).
 // In practice State is big enough to arrive as fresh zero pages; this keeps it so on any allocator.
 // Rings and Elements likewise: OminousVoice::Init leaves damping_ and feedback_ unset, and with a
 // reused heap block the Ominous model read them as garbage (ptperform-check, MallocPreScribble=1).
 // Plaits too: FMEngine::Init leaves carrier_fir_ and sub_fir_ unset, so P FM's first notes varied from run to run.
 // Its engines have virtual functions, so the zeroed Voice is constructed again in place (its destructor is empty).
 State(){std::memset(static_cast<void*>(&plaits),0,sizeof(plaits));new(&plaits) plaits::Voice();sing::pack_lyric("ribbit ribbit quack la la",defaultLyric);std::memset(static_cast<void*>(&braids),0,sizeof(braids));
  std::memset(static_cast<void*>(&rings),0,sizeof(rings));std::memset(static_cast<void*>(&elements),0,sizeof(elements));stmlib::BufferAllocator a(memory,sizeof(memory));plaits.Init(&a);braids.Init();braidsJitter.Init();braidsEnv.Init();braidsEnv.Trigger(braids::ENV_SEGMENT_DEAD);braidsSignature.Init(0x2B5E1D37u);rings.Init(reverbR);rings.set_polyphony(1);elements.Init(reverbE);}
 // Whole range in 10 ms at most, as a live knob; `step` false reads without moving on.
 void command_macros(float& a,float& b,float& c,bool step=true){
  float* const out3[3]={&a,&b,&c};
  for(int k=0;k<3;++k){
   if(cmdMacro[k]<0)continue;
   float& now=cmdMacroNow[k];
   if(step&&now!=cmdMacro[k]){const float most=127.f*24/std::max(1.f,lastRate*.01f);now+=std::clamp(cmdMacro[k]-now,-most,most);heard=false;}
   *out3[k]=now/127.f;
  }
 }
 void fill(int code,float hz){
  const int model=model_id(code),var=code&(1<<30)?0:preset_variation(code);
  const int macroVar=var<variation_count()?var:0;   // a folder synth's later sounds: its own macros, set below
  float a=macroA[macroVar],b=macroB[macroVar],c=macroC[macroVar];
  if(code&kCustomFlag){a=custom_macro(code,0)/127.f;b=custom_macro(code,1)/127.f;c=custom_macro(code,2)/127.f;
   if(mGlide){a=mNow[0]/127.f;b=mNow[1]/127.f;c=mNow[2]/127.f;}}
  else if(const auto* preset=named_preset(model,var)){const auto& m=preset->macros;a=m[0]/255.f;b=m[1]/255.f;c=m[2]/255.f;}
  command_macros(a,b,c);
  if(hz!=noteHz){noteHz=hz;heard=false;noteValue=69.f+12.f*std::log2(std::max(8.f,hz)/440.f);}
  const float note=noteValue;
  if(model>=kFirstFolderModel){
   size=24;
   const auto* f=folder_synth(model);
   if(!f){std::fill(out,out+size,0.f);strike=false;return;}   // MISSING SYNTH: silence
   if(folderModel!=model){folder_drop();std::memset(folderMemory->bytes,0,f->voiceBytes);folderVoice=f->construct(folderMemory->bytes);folderModel=model;strike=true;}
   const bool named=!(code&kCustomFlag)&&var>=0&&var<f->presetCount;
   if(named){const auto& m=f->presets[var].macros;a=m[0]/255.f;b=m[1]/255.f;c=m[2]/255.f;command_macros(a,b,c,false);}
   if(f->velocityMacro==0)a*=velocity;else if(f->velocityMacro==1)b*=velocity;else if(f->velocityMacro==2)c*=velocity;
   for(int i=0;i<f->controlCount;++i)
    folderControls[i]=params[i]>=0?params[i]:named&&f->presets[var].controls?f->presets[var].controls[i]:f->controls[i].def;
   folderVoice->set_extra(ext);
   if(f->playsChord)folderVoice->set_chord(chord,chordCount);
   folderVoice->set_patch(fmVoiceSet?fmVoice.data():nullptr);   // DX7: the voice the instrument keeps
   if(strike){folderVoice->set_velocity(velocity);folderVoice->start(hz);}
   if(releaseEdge&&f->ownsRelease)folderVoice->release();
   folderVoice->render(out,size,hz,a,b,c,folderControls);
   for(int i=0;i<size;++i)out[i]=std::isfinite(out[i])?std::clamp(out[i],-2.f,2.f):0.f;
   if(f->stereo){folderVoice->render_right(outR,size);for(int i=0;i<size;++i)outR[i]=std::isfinite(outR[i])?std::clamp(outR[i],-2.f,2.f):0.f;}
   strike=false;releaseEdge=false;return;
  }
  if(model<24){
   const bool lpg=plaits_lpg(model);
   plaits::Patch p{};p.engine=model;p.note=note;p.harmonics=a;p.timbre=b;p.morph=c;p.decay=lpg?parameter(0,.8f):.8f;p.lpg_colour=lpg?parameter(1,.5f):.5f;
   // Hidden knobs (synth_controls.h): how much the struck models' internal envelope moves FM, timbre and
   // morph, as the module's attenuverters. Unset, they stay 0 as before.
   const auto amount=[&](int slot){return params[slot]<0?0.f:(params[slot]-128)/127.f;};
   p.frequency_modulation_amount=amount(kPlaitsEnvFmSlot);p.timbre_modulation_amount=amount(kPlaitsEnvTimbreSlot);p.morph_modulation_amount=amount(kPlaitsEnvMorphSlot);
   plaits::Modulations m{};m.trigger=strike?1.f:0.f;// FM velocity LUT interpolates index+1: keep the endpoint below 1.
   m.level=std::min(parameter(lpg?3:1,1.f),std::nextafter(1.f,0.f));
   // Keep oscillator models sustained; struck engines receive their trigger pulse.
   const bool pluck=plaits_pluck(model,params);
   // Pluck: LEVEL unpatched, so the trigger strikes the low-pass gate (voice.cc ProcessPing) and Accent rests.
   m.trigger_patched=model>=19||(model>=2&&model<=4)||pluck;m.level_patched=!pluck;
   if(triggerBlocks>0){m.trigger=triggerBlocks==7?0.f:1.f;--triggerBlocks;}
   else if(dx_held(model,params)&&!released)m.trigger=1.f;   // DX gate: held until the note-off
   plaits.use_notes(chord,chordCount);
   plaits.Render(p,m,frames,24);size=24;
   const float auxMix=parameter(lpg?2:0,0);
   for(int i=0;i<size;++i){const float v=(frames[i].out*(1-auxMix)+frames[i].aux*auxMix)/32768.f;if(model==0){const float y=v-plaitsDcX+dc_pole(dcAge++,2400,.996f,.9995f)*plaitsDcY;plaitsDcX=v;plaitsDcY=y;out[i]=y;}else out[i]=v;}
  }else if(model<24+braidsCount){
   braids.set_shape(static_cast<braids::MacroOscillatorShape>(model-24));
   // Drift (the module's VCO drift: a slow, random pitch wander) and signature (its per-unit waveshaper).
   const int drift=params[kHiddenSlot0]<0?0:hidden_choice(params[kHiddenSlot0],5),signature=params[kHiddenSlot0+1]<0?0:hidden_choice(params[kHiddenSlot0+1],5);
   const int jitter=drift>0?braidsJitter.Render(drift):0;
   braids.set_pitch(static_cast<int16_t>(std::clamp(note*128.f+jitter,0.f,16383.f)));
   // The module's AD envelope (braids.cc RenderBlock): once a block, moving timbre, color and pitch. Unset, it doesn't run.
   int32_t timbre=static_cast<int32_t>(a*32767),color=static_cast<int32_t>(b*32767);
   const auto setting=[&](int i,int def){return params[kHiddenSlot0+i]<0?def:hidden_choice(params[kHiddenSlot0+i],16);};
   const int adTimbre=setting(4,0),adColor=setting(5,0),adPitch=setting(6,0);
   if(adTimbre||adColor||adPitch){
    if(strike)braidsEnv.Trigger(braids::ENV_SEGMENT_ATTACK);
    braidsEnv.Update(setting(2,0)*8,setting(3,7)*8);
    const int32_t ad=braidsEnv.Render();
    timbre=std::clamp(timbre+(ad*adTimbre>>5),0,32767);color=std::clamp(color+(ad*adColor>>5),0,32767);
    braids.set_pitch(static_cast<int16_t>(std::clamp(note*128.f+jitter+float(ad*adPitch>>7),0.f,16383.f)));
   }
   braids.set_parameters(static_cast<int16_t>(timbre),static_cast<int16_t>(color));
   braids.use_notes(chord,chordCount);
   if(strike)braids.Strike();braids.Render(sync,shorts,24);size=24;
   for(int i=0;i<size;++i){
    if(signature>0){const int32_t mix=signature*signature*4095;const int32_t warped=braidsSignature.Transform(shorts[i]);
     shorts[i]=static_cast<int16_t>(shorts[i]+((warped-shorts[i])*mix>>16));}
    float sample=shorts[i]/32768.f;
    if(model==24+braids::MACRO_OSC_SHAPE_VOSIM){const float y=sample-braidsDcX+dc_pole(dcAge++,4800,.998f,.9997f)*braidsDcY;braidsDcX=sample;braidsDcY=y;sample=y;}   // 30 Hz sliding to 5 Hz at 96 kHz
    if(params[0]>=0){const float levels=std::exp2(float(3+params[0]*12/255));sample=std::round(sample*levels)/levels;}
    if(params[1]>=0){if(braidsHold<=0){braidsHeld=sample;braidsHold+=96000.f/braids_rate(params[1]);}braidsHold-=1;sample=braidsHeld;}
    out[i]=sample;
   }
  }else if(model<24+braidsCount+6){
   rings.set_model(static_cast<rings::ResonatorModel>(model-24-braidsCount));
   int poly=params[1]<0?1:rings_polyphony(params[1]);
   if(chordCount>0&&rings_sympathetic(model))poly=std::min(poly,8/chordCount);   // eight strings: one at least per written note
   if(rings.polyphony()!=poly)rings.set_polyphony(poly);
   rings::Patch p{};p.structure=a;p.brightness=b;p.damping=c;p.position=parameter(0,.3f);
   rings::PerformanceState v{};v.note=note;v.strum=strike;v.internal_exciter=true;v.chord=params[3]<0?0:params[3]*10/255;
   v.num_notes=chordCount;std::copy(std::begin(chordSemis),std::end(chordSemis),v.notes);
   rings.Process(v,p,zero,out,aux,24);size=24;
   const float auxMix=parameter(2,0);for(int i=0;i<size;++i)out[i]=out[i]*(1-auxMix)+aux[i]*auxMix;
  }else if(model<legacyModels){
   int mode=model-24-braidsCount-6;
   elements.set_resonator_model(static_cast<elements::ResonatorModel>(std::min(mode,2)));elements.set_easter_egg(mode==3);
   auto p=elements.mutable_patch();p->resonator_geometry=a;p->resonator_brightness=b;p->resonator_damping=c;p->resonator_position=.3f;
   p->exciter_strike_level=.65f;p->exciter_strike_meta=.5f;p->exciter_strike_timbre=b;p->exciter_bow_level=var==3?.7f:0.f;p->exciter_bow_timbre=.5f;p->exciter_blow_level=var==1?.5f:0.f;p->exciter_blow_timbre=.5f;p->exciter_envelope_shape=.5f;p->space=.3f;
   elements_controls(p,model);elements_chord(p);
   elements::PerformanceState v{};v.note=note;v.gate=triggerBlocks>0?(triggerBlocks<7):(var==3);if(triggerBlocks>0)--triggerBlocks;v.strength=parameter(11,.7f);
   elements.Process(v,zero,zero,out,aux,16);size=16;
  }else if(model<legacyModels+elementsProfiles){
   // These are additional authored exciter articulations of the three real Elements
   // resonators, not additional Mutable firmware models. A=geometry/exciter, B=colour,
   // C=damping. Sustaining articulations keep the exciter's gate open; the instrument
   // envelope and note-off still control the host voice amplitude.
   const int profile=model-legacyModels,mode=profile/4,articulation=profile%4;
   elements.set_resonator_model(static_cast<elements::ResonatorModel>(mode));elements.set_easter_egg(false);
   auto p=elements.mutable_patch();
   p->resonator_geometry=.04f+.92f*a;p->resonator_brightness=.15f+.8f*b;
   p->resonator_damping=.08f+.88f*c;p->resonator_position=.15f+.65f*a;
   p->exciter_bow_level=articulation==0?.95f:articulation==3?.6f:0.f;
   p->exciter_bow_timbre=.2f+.7f*b;
   p->exciter_blow_level=articulation==1?.9f:articulation==3?.45f:0.f;
   p->exciter_blow_meta=.05f+.9f*a;p->exciter_blow_timbre=.25f+.7f*b;
   p->exciter_strike_level=articulation==2?.78f:articulation==3?.4f:.11f;
   p->exciter_strike_meta=articulation==2?(mode==1?.64f:.47f+.09f*a):.53f;
   p->exciter_strike_timbre=.2f+.75f*b;p->exciter_envelope_shape=articulation==2?.25f:.86f;
   p->space=.15f+.2f*c;
   elements_controls(p,model);elements_chord(p);
   elements::PerformanceState v{};v.note=note;v.strength=parameter(11,.8f);
   v.gate=triggerBlocks>0?(triggerBlocks<7):(articulation!=2);
   if(triggerBlocks>0)--triggerBlocks;
   elements.Process(v,zero,zero,out,aux,16);size=16;
   for(int i=0;i<size;++i)out[i]*=.7f;
  }else if(model==kSpectralFreezeModel){
   if(strike)freeze.start();
   const auto fp=[&](int index){return params[index]<0?synth_param_default(model,index):params[index];};
    freeze.render(out,24,hz,a,b,c,fp(3));size=24;
  }else if(model==kSpectralMorphModel){
   if(strike)morph.start();
   const auto mp=[&](int index){return params[index]<0?synth_param_default(model,index):params[index];};
   // Shapes at Factory: the sound's own pair (a custom macro patch uses the model defaults).
   const bool named=!(code&kCustomFlag)&&var>=0&&var<16;
   const int shapeA=params[2]>=0?morph_shape(params[2]):named?kSpectralMorphShapes[var][0]:morph_shape(mp(2));
   const int shapeB=params[3]>=0?morph_shape(params[3]):named?kSpectralMorphShapes[var][1]:morph_shape(mp(3));
   morph.render(out,24,hz,a,b,c,shapeA,shapeB,spectral_partials(mp(4)),mp(5));size=24;
  }else if(model==kFormantChoirModel){
   if(strike)choir.start();
   const auto cp=[&](int index){return params[index]<0?synth_param_default(model,index):params[index];};
   // Voice at Factory: the sound's own voice type (a custom macro patch uses the model default).
   const bool named=!(code&kCustomFlag)&&var>=0&&var<16;
   const int voice=params[2]>=0?choir_voice(params[2]):named?kFormantChoirVoices[var]:choir_voice(cp(2));
   choir.render(out,24,hz,a,b,c,voice,choir_singers(cp(3)),choir_vibrato_cents(cp(4)),choir_vibrato_hz(cp(5)));size=24;
  }else if(model==kFmSysexModel){
   if(strike)fm.start();
   fm_sysex::PackedVoice playing;
   fm_playing_voice(code,params,fmVoiceSet?fmVoice.data():nullptr,playing.data());
   fm.set_voice(playing);   // reloads only when the bytes change
   fm.render(out,24,hz,a,b,c);size=24;
  }else if(model==kAcidBoxModel){
   if(strike)acid.start();
   const bool named=!(code&kCustomFlag)&&var>=0&&var<16;
   const auto ap=[&](int index){
    if(params[index]>=0)return params[index];
    if(named)return kAcidBoxSounds[var][size_t(index-2)];
    return synth_param_default(model,index);
   };
   AcidBox::Settings set;
   set.wave=std::clamp(ap(2)/64,0,AcidBox::kWaveCount-1);set.decay=ap(3)/255.f;set.accent=ap(4)/255.f;set.drive=ap(5)/255.f;set.sub=ap(6)/255.f;
   if(params[kHiddenSlot0]>=0)set.attackSeconds=hidden_attack_seconds(params[kHiddenSlot0]);
   if(params[kHiddenSlot0+1]>=0)set.sweepOctaves=hidden_octaves(params[kHiddenSlot0+1]);
   acid.render(out,24,hz,a,b,c,set);size=24;
  }else if(model==kReeseBassModel){
   if(strike)reese.start();
   const bool named=!(code&kCustomFlag)&&var>=0&&var<16;
   const auto rp=[&](int index){
    if(params[index]>=0)return params[index];
    if(named)return kReeseBassSounds[var][size_t(index-2)];
    return synth_param_default(model,index);
   };
   ReeseBass::Settings set;
   set.voices=rp(2)>=128?3:2;set.sub=rp(3)/255.f;set.resonance=rp(4)/255.f;set.drive=rp(5)/255.f;set.drift=rp(6)/255.f;
   reese.render(out,24,hz,a,b,c,set);size=24;
  }else if(model==kSingFrogModel){
   const bool named=!(code&kCustomFlag)&&var>=0&&var<16;
   const auto sp=[&](int index){
    if(params[index]>=0)return params[index];
    if(named)return kSingFrogSounds[var][size_t(index-3)];
    return synth_param_default(model,index);
   };
   SingFrog::Settings set;
   set.voice=std::clamp(sp(3)/64,0,SingFrog::kVoiceCount-1);set.croak=sp(4)/255.f;set.vibrato=sp(5)/255.f;
   set.glideMs=SingFrog::glide_ms(sp(6)/255.f);set.codaMs=SingFrog::coda_ms(sp(7)/255.f);
   if(strike){
    const uint8_t* packed=lyricSet?lyric:defaultLyric;const int count=packed[0];
    sing::Syllable syl{};
    if(count>0){
     const int fixed=sp(kSingSyllableParam)/5;   // 0 = auto
     const int pick=fixed>0?(fixed-1)%count:int(noteIndex%uint32_t(count));
     std::memcpy(&syl,packed+1+pick*sing::kSyllableBytes,sizeof syl);
    }
    singer.start(syl,set);micSmooth=0.f;
   }
   // Pitch source Mic: the voice sings the pitch the microphone hears (while the recorder is listening); when nothing
   // is heard it holds the last pitch, and before any it uses the note.
   float singHz=hz;
   if(params[kSingPitchParam]>=128){
    const float heard=mic_pitch_read();
    if(heard>=60.f&&heard<=1200.f)micSmooth=micSmooth>0.f?micSmooth+(heard-micSmooth)*.35f:heard;
    if(micSmooth>0.f)singHz=micSmooth;
   }
   singer.render(out,24,singHz,a,b,c,set);size=24;
  }else if(model==kFrogVoiceModel){
   if(strike)frog.start();
   const bool named=!(code&kCustomFlag)&&var>=0&&var<16;
   const auto fp=[&](int index){
    if(params[index]>=0)return params[index];
    if(named)return kFrogVoiceSounds[var][size_t(index-2)];
    return synth_param_default(model,index);
   };
   FrogVoice::Settings set;
   set.species=std::clamp(fp(2)/64,0,FrogVoice::kSpeciesCount-1);set.pulses=1+std::clamp(fp(3)/64,0,3);
   set.depth=fp(4)/255.f;set.throat=fp(5)/255.f;set.chirp=fp(6)/255.f;set.bubble=fp(7)/255.f;
   frog.render(out,24,hz,a,b,c,set);size=24;
  }else if(model==kDubSirenModel){
   if(strike)dub.start();
   // Settings at Factory: the sound's own (a custom macro patch uses the model defaults).
   const bool named=!(code&kCustomFlag)&&var>=0&&var<16;
   const auto up=[&](int index){
    if(params[index]>=0)return params[index];
    if(named)return kDubSirenSounds[var][size_t(index-2)];
    return synth_param_default(model,index);
   };
   DubSiren::Settings set;
   set.wave=std::clamp(up(2)/64,0,DubSiren::kWaveCount-1);set.lfoShape=std::clamp(up(3)/32,0,DubSiren::kLfoCount-1);
   set.cutoff=up(4)/255.f;set.resonance=up(5)/255.f;set.sweepSeconds=DubSiren::sweep_seconds(up(6)/255.f);
   set.fineCents=(up(7)-128)*50.f/128.f;set.ping=up(8)/255.f;
   if(params[kHiddenSlot0]>=0)set.pingSeconds=hidden_ping_seconds(params[kHiddenSlot0]);
   dub.render(out,24,hz,a,b,c,set);size=24;
  }else if(model==kDcoPolyModel){
   if(strike)dco.start();
   // Settings at Factory: the sound's own (a custom macro patch uses the model defaults).
   const bool named=!(code&kCustomFlag)&&var>=0&&var<16;
   const auto dp=[&](int index){
    if(params[index]>=0)return params[index];
    if(named)return index==8?kDcoPolySounds[var][6]*64+32:kDcoPolySounds[var][size_t(index-2)];
    return synth_param_default(model,index);
   };
   DcoPoly::Settings set;
   set.saw=dp(2)/255.f;set.pulse=dp(3)/255.f;set.width=dp(4)/255.f;set.pwm=dp(5)/255.f;set.sub=dp(6)/255.f;set.noise=dp(7)/255.f;
   set.hpf=std::clamp(dp(8)/64,0,DcoPoly::kHpfCount-1);set.envAmount=dp(9)/255.f;set.decaySeconds=dco_decay_seconds(dp(10));
   set.sustain=dp(11)/255.f;set.lfoHz=dco_lfo_hz(dp(12));set.vibratoCents=dco_vibrato_cents(dp(13));set.keyFollow=dp(14)/255.f;
   if(params[kHiddenSlot0]>=0)set.attackSeconds=hidden_seconds(params[kHiddenSlot0]);
   dco.render(out,24,hz,a,b,c,set);size=24;
  }else if(model==kSidChipModel){
   {   // the chip's ADSR: on once any of its three knobs is set; unset, no envelope as before
    SidChip::Adsr env;
    const int* p=params.data()+kHiddenSlot0;
    env.on=sid_adsr_on(params);
    env.attack=p[0]<0?0:hidden_choice(p[0],16);env.decay=p[1]<0?0:hidden_choice(p[1],16);
    env.sustain=p[2]<0?15:hidden_choice(p[2],16);env.bug=p[3]>=0&&hidden_choice(p[3],2)==1;env.release=p[4]<0?0:hidden_choice(p[4],16);
    sid.set_adsr(env);
   }
   if(strike)sid.start();
   if(releaseEdge)sid.release();
   const auto sp=[&](int index){return params[index]<0?synth_param_default(model,index):params[index];};
   // Settings at Factory: the sound's own (a custom macro patch uses the model defaults).
   const bool named=!(code&kCustomFlag)&&var>=0&&var<16;
   const SidSound* own=named?&kSidChipSounds[var]:nullptr;
   const int wave=params[2]>=0||!own?sid_wave(sp(2)):own->wave;
   const int chip=params[3]>=0||!own?sp(3)/128:own->chip;
   const int mode=params[4]>=0||!own?sp(4)/64:own->mode;
   const float resonance=(params[5]>=0||!own?sp(5):own->resonance)/255.f;
   const float pwm=(params[6]>=0||!own?sp(6):own->pwm)/255.f;
   const int speed=params[7]>=0||!own?choir_singers(sp(7)):own->speed;
   sid.render(out,24,hz,a,b,c,wave,chip,mode,resonance,pwm,speed,chord,chordCount);size=24;
  }else if(is_spectral_model(model)){
   if(strike)spectral.start();
   const auto sp=[&](int index){return params[index]<0?synth_param_default(model,index):params[index];};
   spectral.render(out,24,hz,a,b,c,spectral_partials(sp(2)),sp(3),sp(4),sp(5));size=24;
  }else{
   const int extraModel=model-legacyModels-elementsProfiles;
   if(strike){additional.set_velocity(velocity);additional.start(extraModel,a,b,c);}
   if(releaseEdge)additional.release();   // S KARPLUS NYLON: the finger damps the string
   additional.set_chord(chord,chordCount);
   additional.update(a,b,c,params);
   if(is_gravity_model(model)){
    additional.set_gravity_scale(params[2]<0?gravity_default_scale(model):gravity_scale_index(params[2]));
    additional.set_gravity_decay(params[kHiddenSlot0]<0?1.f:hidden_times(params[kHiddenSlot0]));
   }
   size=24;for(int i=0;i<size;++i)out[i]=additional.next(hz,a,b,c);
  }
  const int toneIndex=model>=24&&model<72?2:model>=94&&model<102?4:model>=102?0:-1;   // folder synths returned above
  if(toneIndex>=0&&params[toneIndex]>=0&&params[toneIndex]<255){
   const float nativeRate=model<72?96000.f:48000.f;
   const float cutoff=120.f*std::pow((nativeRate*.45f)/120.f,parameter(toneIndex,1));
   const float coefficient=1-std::exp(-6.283185307f*cutoff/nativeRate);
   for(int i=0;i<size;++i){tone+=coefficient*(out[i]-tone);out[i]=tone;}
  }else tone=out[size-1];
  if(model>=102&&params[1]>0){const float drive=1+7*parameter(1,0);for(int i=0;i<size;++i)out[i]=std::tanh(out[i]*drive)/std::tanh(drive);}
  strike=false;releaseEdge=false;
 }
};
Synth::Synth():s_(new State){}
Synth::~Synth()=default;
void Synth::reset(){s_->~State();new(s_.get()) State;code_=-1;}
void Synth::start(int code){code_=valid_code(code)?code:-1;s_->clock.restart(s_->size);std::fill(std::begin(s_->out),std::end(s_->out),0.f);std::fill(std::begin(s_->outR),std::end(s_->outR),0.f);s_->lastRight=0;s_->strike=true;s_->triggerBlocks=7;s_->transitionRemaining=0;s_->lastOutput=0;s_->silentSamples=0;s_->heard=false;s_->limEnv=0;s_->limHold=0;s_->released=s_->releaseEdge=false;s_->plaitsDcX=s_->plaitsDcY=s_->braidsDcX=s_->braidsDcY=0.f;s_->dcAge=0;s_->params=default_synth_params();s_->want=s_->params;s_->gTotal=0;s_->gElapsed=0;s_->mGlide=false;s_->primed=false;std::fill(std::begin(s_->cmdMacro),std::end(s_->cmdMacro),-1.f);std::fill(std::begin(s_->gSlot),std::end(s_->gSlot),false);s_->velocity=1.f;s_->chordCount=0;}
void Synth::start_like(const Synth& root){start(root.code_);s_->velocity=root.s_->velocity;s_->noteIndex=root.s_->noteIndex;}
void Synth::set_chord(const float* ratios,int count){
 count=std::clamp(count,0,4);
 bool same=count==s_->chordCount;
 for(int i=0;i<count;++i){
  const float r=std::isfinite(ratios[i])?std::clamp(ratios[i],1.f/64,64.f):1.f;
  if(r==s_->chord[i])continue;
  s_->chord[i]=r;s_->chordSemis[i]=12.f*std::log2(r);same=false;
 }
 if(!same){s_->chordCount=count;s_->heard=false;}
}
namespace {
// A folder synth's control values as fill() gives them: the parameter, else the sound's, else the default.
bool folder_plays_chord(const FolderSynthInfo& f,int code,const SynthParams& p){
 if(!f.playsChord)return false;
 const int var=preset_variation(code);const bool named=!(code&kCustomFlag)&&var>=0&&var<f.presetCount;
 int values[kSynthParams]={};
 for(int i=0;i<f.controlCount;++i)values[i]=p[i]>=0?std::min(p[i],255):named&&f.presets[var].controls?f.presets[var].controls[i]:f.controls[i].def;
 return f.playsChord(values);
}
bool braids_triple(int model){const int s=model-24;return s>=braids::MACRO_OSC_SHAPE_TRIPLE_SAW&&s<=braids::MACRO_OSC_SHAPE_TRIPLE_SINE;}
}
ChordWay synth_chord_way(int code,const SynthParams& params){
 const int model=code<0?-1:model_id(code);
 if(model==kAcidBoxModel)return ChordWay::Mono;
 if(model>=kFirstFolderModel){
  const auto* f=folder_synth(model);
  if(!f)return ChordWay::Voices;
  return f->monophonic?ChordWay::Mono:folder_plays_chord(*f,code,params)?ChordWay::Engine:ChordWay::Voices;
 }
 // P STRING MACHINE, P CHIPTUNE, P CHORD; G CHORD SWARM; E CHORD and its four profiles
 const bool engine=model==6||model==7||model==14||model==97||model==kSidChipModel||model==80||(model>=90&&model<94)||
                   model==24+braids::MACRO_OSC_SHAPE_WAVE_PARAPHONIC||rings_sympathetic(model);
 return engine?ChordWay::Engine:ChordWay::Voices;
}
bool synth_own_chord(int code,const SynthParams& params){
 if(code<0)return false;
 const int model=model_id(code);
 const auto m=preset_macros(code);
 if(model==kSidChipModel)return m[1]*SidChip::kChordCount>=255;   // the Arp macro past Off
 if(model<kFirstFolderModel&&braids_triple(model))return braids::MacroOscillator::TripleIsChord(int16_t(m[0]/255.f*32767),int16_t(m[1]/255.f*32767));
 return synth_chord_way(code,params)==ChordWay::Engine;
}
// A control that moves smoothly (a plain knob): lists, switches and notched dials step or rebuild, so they jump.
static bool glidable_slot(int model,int slot,int& def){
 const int n=synth_control_count(model);
 for(int c=0;c<n;++c){const SynthControl k=synth_control(model,c);if(k.slot==slot){def=k.def;return synth_control_kind(model,c)==ControlKind::CONTINUOUS;}}
 return false;
}
void Synth::set_macros(const float* values,bool glide){
 for(int k=0;k<3;++k){
  const float to=values?std::clamp(values[k],-1.f,127.f):-1.f;
  if(to==s_->cmdMacro[k])continue;
  int choices[kMaxChoices];
  const bool slew=glide&&s_->primed&&to>=0&&code_>=0&&synth_macro_choices(model_id(code_),k,choices)==0;
  s_->cmdMacroNow[k]=slew?played_macro(k):to;
  s_->cmdMacro[k]=to;s_->heard=false;
 }
}
int synth_played_param(int code,int index){
 const int model=model_id(code);
 if(model>=kFirstFolderModel&&!(code&kCustomFlag)){
  const auto* f=folder_synth(model);const int var=preset_variation(code);
  if(f&&index>=0&&index<f->controlCount&&var>=0&&var<f->presetCount&&f->presets[var].controls)return f->presets[var].controls[index];
 }
 return synth_control(model,index).def;
}
std::array<float,3> synth_played_macros(int code){
 const int model=model_id(code);
 if(code&kCustomFlag)return {float(custom_macro(code,0)),float(custom_macro(code,1)),float(custom_macro(code,2))};
 const int var=preset_variation(code);
 if(model>=kFirstFolderModel){const auto* f=folder_synth(model);if(f&&var>=0&&var<f->presetCount){const auto& m=f->presets[var].macros;return {m[0]*127.f/255,m[1]*127.f/255,m[2]*127.f/255};}}
 else if(const auto* p=named_preset(model,var)){const auto& m=p->macros;return {m[0]*127.f/255,m[1]*127.f/255,m[2]*127.f/255};}
 const int v=code&(1<<30)?0:var<variation_count()?var:0;
 return {macroA[v]*127.f,macroB[v]*127.f,macroC[v]*127.f};
}
void Synth::update(int code,const SynthParams& params,bool glide){
 if(!valid_code(code))return;
 if(code!=code_){
  if(code_<0||model_id(code)!=model_id(code_)){const float previous=s_->lastOutput,previousR=s_->lastRight;start(code);s_->transitionFrom=previous;s_->transitionFromR=previousR;s_->transitionRemaining=96;glide=false;}
  else{
   // Same model, macros moved by a live knob: they glide, unless the engine quantises that macro itself.
   const int model=model_id(code);
   if(glide&&s_->primed&&(code&kCustomFlag)&&(code_&kCustomFlag)){
    int values[kMaxChoices];bool any=false;s_->rebase();
    for(int k=0;k<3;++k){
     const float now=s_->mGlide?s_->mNow[k]:float(custom_macro(code_,k)),to=float(custom_macro(code,k));
     const bool move=to!=now&&synth_macro_choices(model,k,values)==0;
     s_->mFrom[k]=s_->mNow[k]=now;s_->mTo[k]=to;any|=move;
     if(!move)s_->mFrom[k]=s_->mNow[k]=to;
    }
    if(any){s_->mGlide=true;s_->gTotal=std::max(1,int(s_->lastRate*.01f));}
    else s_->mGlide=false;
   }else s_->mGlide=false;
   code_=code;s_->heard=false;
  }
 }
 const bool may=glide&&s_->primed;
 const int model=code_>=0?model_id(code_):-1;
 for(int i=0;i<kSynthParams;++i){
  const int v=std::clamp(params[i],-1,255);
  if(v==s_->want[i])continue;
  s_->want[i]=v;s_->heard=false;
  int def=0;
  if(may&&glidable_slot(model,i,def)){
   s_->rebase();
   const int now=s_->params[i]<0?def:s_->params[i],to=v<0?def:v;
   s_->gFrom[i]=now;s_->gTo[i]=to;s_->gSlot[i]=true;s_->gTotal=std::max(1,int(s_->lastRate*.01f));
  }else{s_->params[i]=v;s_->gSlot[i]=false;}
 }
 s_->primed=true;
}
std::array<int,2> fm_preset_voice(int variation){
 return variation>=0&&variation<16?kFmSysexVoices[variation]:std::array<int,2>{{0,0}};
}
void fm_builtin_voice(int bank,int voice,uint8_t* out){
 std::memcpy(out,plaits::fm_patches_table[std::clamp(bank,0,kFmFactoryBanks-1)]+std::clamp(voice,0,31)*fm_sysex::kPackedSize,fm_sysex::kPackedSize);
}
void fm_playing_voice(int code,const SynthParams& p,const uint8_t* own,uint8_t* out){
 if(own)std::memcpy(out,own,fm_sysex::kPackedSize);
 else{
  // No voice of its own: a built-in one — the bank and voice parameters, else the named sound's.
  const int var=code<0||(code&kCustomFlag)?-1:preset_variation(code);
  int bank=0,index=0;
  if(p[kFmBankParam]>=0||p[kFmVoiceParam]>=0||var<0||var>=16){
   bank=fm_bank_index(p[kFmBankParam]);index=fm_voice_index(p[kFmVoiceParam]);
   if(bank>=kFmFactoryBanks)bank=0;   // a file bank without its bytes: nothing to read, built-in A
  }else{bank=kFmSysexVoices[var][0];index=kFmSysexVoices[var][1];}
  fm_builtin_voice(bank,index,out);
 }
 const auto pick=[&](int slot,int n){return p[size_t(slot)]<0?-1:hidden_choice(p[size_t(slot)],n)-1;};   // -1: Patch
 if(const int a=pick(kFmAlgorithmSlot,33);a>=0)out[110]=uint8_t(a);
 if(const int f=pick(kFmAlgorithmSlot+1,9);f>=0)out[111]=uint8_t((out[111]&~7)|f);
 for(int op=0;op<6;++op){   // knob k is the DX7's OP k+1; the packed voice runs OP6 first
  uint8_t& level=out[size_t((5-op)*17+14)];
  if(p[size_t(kFmLevelSlot+op)]>0)level=uint8_t(fm_level(std::min(p[size_t(kFmLevelSlot+op)],255)));
  if(p[size_t(kFmSwitchSlot+op)]>=0&&hidden_choice(p[size_t(kFmSwitchSlot+op)],2)==1)level=0;
 }
}
bool fm_sysex_to_dx7(std::string& uri,SynthParams& params,std::optional<fm_sysex::PackedVoice>& voice){
 const int code=uri_code(uri.c_str());
 if(code<0||preset_model(code)!=kFmSysexModel||!folder_synth(kDx7Model))return false;
 int model=0,a=0,b=0,c=0;
 if(std::sscanf(uri.c_str(),"/@mutable/p%d-%d-%d-%d.wav",&model,&a,&b,&c)!=4){const auto m=preset_macros(code);a=m[0];b=m[1];c=m[2];}
 fm_sysex::PackedVoice playing{};
 fm_playing_voice(code,params,voice?voice->data():nullptr,playing.data());
 uri=custom_uri(kDx7Model,a,b,c);
 params=default_synth_params();   // Output tone and Drive have no DX7 knob; the voice holds the rest
 voice=playing;
 return true;
}
void fm_reset_operator_knobs(SynthParams& p){for(int i=kFmAlgorithmSlot;i<kFmSwitchSlot+6;++i)p[size_t(i)]=-1;}
void Synth::set_lyric(const uint8_t* packed){
 if(!packed){s_->lyricSet=false;return;}
 std::memcpy(s_->lyric,packed,sizeof(s_->lyric));
 if(s_->lyric[0]>sing::kMaxSyllables)s_->lyric[0]=sing::kMaxSyllables;
 s_->lyricSet=true;
}
void Synth::set_note_index(uint32_t index){s_->noteIndex=index;}
void Synth::set_velocity(float velocity){s_->velocity=std::isfinite(velocity)?std::clamp(velocity,0.f,1.f):1.f;}
bool Synth::owns_velocity() const{
 if(code_<0)return false;
 const int model=model_id(code_);
 const auto* f=model>=kFirstFolderModel?folder_synth(model):nullptr;
 return f&&f->ownsVelocity;
}
void fm_factory_voice(int model,int bank,int voice,uint8_t* out){
 if(model==kDx7Model)dx7_factory_voice(bank,voice,out);
 else fm_builtin_voice(bank,voice,out);
}
std::array<int,2> fm_preset_voice(int model,int variation){
 if(model==kFmSysexModel)return fm_preset_voice(variation);
 const auto* f=model==kDx7Model?folder_synth(model):nullptr;
 if(!f||variation<0||variation>=f->presetCount||!f->presets[variation].controls||f->controlCount<2)return {{0,0}};
 const int* c=f->presets[variation].controls;
 return {{fm_bank_index(c[0]),fm_voice_index(c[1])}};
}
void Synth::set_extra(const uint8_t* ext){s_->ext=ext;}
void Synth::set_fm_voice(const uint8_t* packed){
 if(!packed){s_->fmVoiceSet=false;return;}
 std::memcpy(s_->fmVoice.data(),packed,s_->fmVoice.size());
 s_->fmVoiceSet=true;
}
Synth::SourceLoan::SourceLoan(Synth& synth,const float* data,int length,uint32_t generation,int sampleRate):synth_(synth){synth_.s_->freeze.set_source(data,length,generation,sampleRate);}
Synth::SourceLoan::~SourceLoan(){synth_.s_->freeze.release();}
namespace {
// std::isfinite, inline: MSVC calls a library function for it, three times a sample here.
inline bool finite(float x){uint32_t b;std::memcpy(&b,&x,4);return (b&0x7f800000u)!=0x7f800000u;}
// Output trims (synth-build-notes.md, Loudness): the quiet models raised to -12 LUFS, one voice, as synthlab
// --loudness measures it. Every model listed here (a raised one, or one whose sounds pass 0 dBFS) also gets the
// output limiter below; the others are untouched, bit for bit. Never below 0 dB: loud ones are never lowered.
struct Trim{int model;float db;};
constexpr Trim kTrims[]={
{  2, 6.7f},  // P DX BANK A, -18.0 LUFS, peak -1.7 dBFS
{  3, 7.3f},  // P DX BANK B, -18.5 LUFS, peak -1.1 dBFS
{  4,19.8f},  // P DX BANK C, -22.5 LUFS, peak -1.2 dBFS
{  6, 6.6f},  // P STRING MACHINE, -18.6 LUFS, peak -7.5 dBFS
{  7, 2.2f},  // P CHIPTUNE, -14.2 LUFS, peak -6.0 dBFS
{ 11, 1.7f},  // P GRAINS, -13.7 LUFS, peak -3.4 dBFS
{ 13, 1.7f},  // P WAVETABLE, -13.7 LUFS, peak -0.8 dBFS
{ 15, 3.5f},  // P SPEECH, -14.7 LUFS, peak -0.5 dBFS
{ 16, 1.4f},  // P SWARM, -12.9 LUFS, peak 0.0 dBFS
{ 18, 9.9f},  // P PARTICLES, -21.9 LUFS, peak -0.1 dBFS
{ 19,17.6f},  // P STRING, -27.9 LUFS, peak -5.2 dBFS
{ 20, 7.0f},  // P MODAL, -16.8 LUFS, peak 0.0 dBFS
{ 21, 1.0f},  // P KICK, -12.8 LUFS, peak -1.9 dBFS
{ 22,12.6f},  // P SNARE, -18.2 LUFS, peak 0.0 dBFS
{ 23,15.2f},  // P HI HAT, -22.1 LUFS, peak 0.0 dBFS
{ 37, 4.2f},  // B TRIPLE RING MOD, -16.2 LUFS, peak -6.4 dBFS
{ 38, 2.6f},  // B SAW SWARM, -13.6 LUFS, peak -0.0 dBFS
{ 47, 4.5f},  // B VOWEL FOF, -16.5 LUFS, peak -6.1 dBFS
{ 52, 4.3f},  // B PLUCKED, -15.3 LUFS, peak -2.6 dBFS
{ 53, 2.8f},  // B BOWED, -14.5 LUFS, peak -1.5 dBFS
{ 56,10.2f},  // B STRUCK BELL, -20.3 LUFS, peak -3.5 dBFS
{ 57, 2.4f},  // B STRUCK DRUM, -14.3 LUFS, peak -1.3 dBFS
{ 58,11.1f},  // B KICK, -17.6 LUFS, peak -0.0 dBFS
{ 59, 3.5f},  // B CYMBAL, -15.1 LUFS, peak -0.9 dBFS
{ 60, 8.3f},  // B SNARE, -20.3 LUFS, peak -0.0 dBFS
{ 64, 1.6f},  // B WAVE PARAPHONIC, -13.6 LUFS, peak -0.5 dBFS
{ 65, 0.9f},  // B FILTERED NOISE, -12.9 LUFS, peak -0.5 dBFS
{ 66, 0.5f},  // B TWIN PEAKS NOISE, -12.5 LUFS, peak -0.3 dBFS
{ 68, 4.2f},  // B GRANULAR CLOUD, -15.7 LUFS, peak -0.3 dBFS
{ 69, 9.6f},  // B PARTICLE NOISE, -21.6 LUFS, peak -1.1 dBFS
{ 72,10.4f},  // R MODAL, -22.3 LUFS, peak -0.7 dBFS
{ 73, 4.5f},  // R SYMPATHETIC, -16.4 LUFS, peak -2.7 dBFS
{ 74,24.0f},  // R STRING, -30.2 LUFS, peak -2.4 dBFS
{ 75, 1.4f},  // R FM, -13.4 LUFS, peak -3.2 dBFS
{ 76, 8.8f},  // R QUANT STRINGS, -20.0 LUFS, peak -3.2 dBFS
{ 77,19.3f},  // R STRING REVERB, -29.9 LUFS, peak -7.7 dBFS
{ 78,10.8f},  // E MODAL, -21.6 LUFS, peak -0.0 dBFS
{ 79, 3.8f},  // E STRING, -15.0 LUFS, peak -0.8 dBFS
{ 80,13.6f},  // E CHORD, -22.1 LUFS, peak -2.1 dBFS
{ 81, 9.7f},  // E OMINOUS, -21.7 LUFS, peak -6.3 dBFS
{ 82,10.4f},  // E BOWED PLATE, -21.9 LUFS, peak -4.2 dBFS
{ 83, 0.0f},  // E AIR PLATE, -7.9 LUFS, peak 2.9 dBFS
{ 84,10.8f},  // E MALLET PLATE, -20.3 LUFS, peak -2.9 dBFS
{ 86, 6.9f},  // E BOWED STRING, -18.5 LUFS, peak -3.3 dBFS
{ 88, 2.3f},  // E PLUCK STRING, -14.2 LUFS, peak -3.1 dBFS
{ 90,12.6f},  // E BOWED CHORD, -23.0 LUFS, peak -5.4 dBFS
{ 92,13.9f},  // E STRUCK CHORD, -22.3 LUFS, peak -3.6 dBFS
{ 93, 5.0f},  // E HYBRID CHORD, -16.7 LUFS, peak -3.2 dBFS
{ 94, 5.5f},  // G TAPE CLOUD, -16.7 LUFS, peak -1.5 dBFS
{ 95, 9.7f},  // G SHIMMER CLOUD, -20.9 LUFS, peak -5.7 dBFS
{ 96, 5.3f},  // G REVERSE DUST, -16.8 LUFS, peak -0.4 dBFS
{ 97, 5.3f},  // G CHORD SWARM, -16.5 LUFS, peak -1.3 dBFS
{ 98, 4.8f},  // G FORMANT GRAINS, -16.8 LUFS, peak -4.9 dBFS
{ 99, 4.4f},  // G SPRAY CLOUD, -16.4 LUFS, peak -1.5 dBFS
{100, 1.9f},  // G RESONANT GRAINS, -13.9 LUFS, peak -2.6 dBFS
{101, 8.4f},  // G STUTTER CLOUD, -19.5 LUFS, peak -5.5 dBFS
{102, 4.5f},  // S SUPER SAW, -15.6 LUFS, peak 0.6 dBFS
{103, 3.6f},  // S VECTOR, -15.6 LUFS, peak -6.9 dBFS
{107,14.1f},  // S KARPLUS NYLON, -30.4 LUFS, peak -15.1 dBFS (commuted rebuild: bound by the peak, -16.3 LUFS after)
{108,18.9f},  // S BOWED COMB, -30.9 LUFS, peak -17.6 dBFS
{109, 3.4f},  // S FORMANT VOWEL, -15.4 LUFS, peak -4.9 dBFS
{110, 1.4f},  // S HARD SYNC, -13.4 LUFS, peak -7.0 dBFS
{112, 1.7f},  // S OCTAVE ORBIT, -13.7 LUFS, peak -5.4 dBFS
{113, 8.1f},  // S GRAVITY BOUNCE, -19.8 LUFS, peak -5.1 dBFS
{114, 8.8f},  // S ORBIT BELLS, -20.3 LUFS, peak -4.2 dBFS
{115,10.5f},  // S GRAVITY RAIN, -21.6 LUFS, peak -5.8 dBFS
{116, 2.8f},  // SP ADDITIVE, -13.8 LUFS, peak 1.8 dBFS
{117, 4.3f},  // SP FREEZE, -16.3 LUFS, peak -4.1 dBFS
{118, 2.2f},  // SP MORPH, -14.0 LUFS, peak 1.7 dBFS
{119, 3.4f},  // FORMANT CHOIR, -15.3 LUFS, peak -2.3 dBFS
{120, 1.3f},  // SID CHIP, -13.3 LUFS, peak -2.4 dBFS (6581 DAC and cutoff curve, 2026-12-22)
{121, 3.2f},  // DCO POLY, -15.2 LUFS, peak -2.3 dBFS
{124,14.2f},  // CROAKER, -24.0 LUFS, peak -4.5 dBFS
{125, 3.0f},  // FROGGY, -14.3 LUFS, peak -1.0 dBFS
{126, 2.3f},  // ACID BOX, -14.3 LUFS, peak -3.8 dBFS
{127, 5.5f},  // REESE BASS, -17.5 LUFS, peak -6.1 dBFS
{128, 3.5f},  // MD MINI, -15.5 LUFS, peak -4.9 dBFS
{129, 1.3f},  // DX7, -12.4 LUFS, peak 1.0 dBFS
{130, 8.9f},  // E.PIANO, -20.9 LUFS, peak -2.8 dBFS
{131, 8.8f},  // PIANO, -19.6 LUFS, peak -3.4 dBFS
{133, 2.9f},  // YM2151, -13.4 LUFS, peak 3.7 dBFS
{135, 2.3f},  // OPLL, -14.2 LUFS, peak -1.1 dBFS
{136, 0.0f},  // GAME BOY, -9.1 LUFS, peak 0.6 dBFS
{137, 0.0f},  // NES, -8.5 LUFS, peak 0.9 dBFS
{138, 0.0f},  // AY-3-8910, -10.6 LUFS, peak 0.2 dBFS
{139, 0.0f},  // SN76489, -11.4 LUFS, peak 0.4 dBFS
{140,12.7f},  // ANALOG CLAP, -24.7 LUFS, peak -2.7 dBFS
{141,21.8f},  // ANALOG PERC, -24.7 LUFS, peak -3.1 dBFS
{142, 5.5f},  // UNDERTOW, -17.5 LUFS, peak 1.0 dBFS
{144, 1.1f},  // PHASE FLOCK, -13.1 LUFS, peak -3.1 dBFS
{152,15.7f},  // SHAKERS, -27.7 LUFS, peak 6.0 dBFS
{157,11.4f},  // OPEN303, -21.3 LUFS, peak -1.3 dBFS
{159, 3.9f},  // ACCORDION, -15.7 LUFS, peak -2.5 dBFS
{161, 5.5f},  // PADSYNTH, -17.1 LUFS, peak -3.9 dBFS
{163, 6.4f},  // VECTOR, -18.1 LUFS, peak -4.6 dBFS
{164, 2.6f},  // JUNO-60, -13.5 LUFS, peak 2.4 dBFS
{165, 1.3f},  // ORGAN, -11.2 LUFS, peak 1.7 dBFS
{166, 4.1f},  // OB POLY, -15.1 LUFS, peak -0.0 dBFS
{167, 6.4f},  // JX10, -18.0 LUFS, peak -4.4 dBFS
{168,22.5f},  // CLAVINET, -30.9 LUFS, peak -11.9 dBFS
{169,10.5f},  // MONK, -21.6 LUFS, peak -2.6 dBFS
{171, 9.5f},  // MELLOTRON, -21.5 LUFS, peak -7.8 dBFS
{172,12.0f},  // D500, -23.6 LUFS, peak -5.0 dBFS
{173,14.5f},  // PICO M1, -25.5 LUFS, peak -7.9 dBFS
};
const Trim* output_trim(int model){for(const Trim& t:kTrims)if(t.model==model)return &t;return nullptr;}
// The limiter: soft knee from -3 dBFS, ceiling -1 dBFS, no look-ahead. The envelope jumps to each new peak at once,
// holds it 20 ms (a 50 Hz cycle, so no ripple on low notes) and lets go over about 60 ms, and the gain maps the envelope e above the knee to T + K tanh((e - T) / K) < -1 dBFS,
// so no sample passes the ceiling. Below the knee the gain is exactly 1.
constexpr float kLimKnee=.70794578f,kLimRange=.89125094f-.70794578f;
}
float Synth::next(float hz,float sampleRate){
 if(code_<0||!finite(hz)||hz<=0||!finite(sampleRate)||sampleRate<8000)return 0;
 if(code_!=s_->clockCode||sampleRate!=s_->clockRate){
  const int model=model_id(code_);
  const double rate=model<24?48000:(model<24+braidsCount?96000:(model<24+braidsCount+6?48000:(model<legacyModels+elementsProfiles?32000:48000)));
  // Native clock conversion (native_clock.h): interpolation across block boundaries, box-filtered decimation.
  s_->advance=rate/std::max(8000.f,sampleRate);s_->clockCode=code_;s_->clockRate=sampleRate;
  const FolderSynthInfo* fs=model>=kFirstFolderModel?folder_synth(model):nullptr;s_->stereo=fs&&fs->stereo;
  const Trim* t=raw_?nullptr:output_trim(model);s_->trim=t?std::pow(10.f,t->db/20.f):1.f;s_->limit=t!=nullptr;s_->limRelease=std::exp(-1.f/(.06f*sampleRate));s_->limHoldFrames=static_cast<int>(.02f*sampleRate);
 }
 if(s_->stereo)return next_stereo(hz);
 const float value=s_->clock.next(s_->out,s_->size,s_->advance,[&]{s_->glideStep();s_->fill(code_,hz);});
 float output=finite(value)?value*s_->trim:0.f;
 if(s_->limit){
  const float a=std::fabs(output);
  if(a>=s_->limEnv){s_->limEnv=a;s_->limHold=s_->limHoldFrames;}else if(s_->limHold>0)--s_->limHold;else s_->limEnv*=s_->limRelease;
  if(s_->limEnv>kLimKnee)output*=(kLimKnee+kLimRange*std::tanh((s_->limEnv-kLimKnee)/kLimRange))/s_->limEnv;
 }
 output=std::clamp(output,-2.f,2.f);
 if(s_->transitionRemaining>0){const float mix=(97-s_->transitionRemaining)/96.f;output=s_->transitionFrom*(1-mix)+output*mix;--s_->transitionRemaining;}
 s_->silentSamples=std::fabs(output)<1e-4f?std::min(s_->silentSamples+1,1<<24):0;s_->heard|=s_->silentSamples==0&&s_->transitionRemaining==0;s_->lastRate=sampleRate;if(s_->gTotal>0)++s_->gElapsed;
 s_->lastOutput=output;s_->lastRight=output;return output;
}
// next() for a stereo folder synth: the same trim, limiter (one gain on both sides, from the louder), clamp and
// model-change crossfade, on both channels.
float Synth::next_stereo(float hz){
 float r=0;
 const float value=s_->clock.next2(s_->out,s_->outR,r,s_->size,s_->advance,[&]{s_->glideStep();s_->fill(code_,hz);});
 float output=finite(value)?value*s_->trim:0.f,right=finite(r)?r*s_->trim:0.f;
 if(s_->limit){
  const float a=std::max(std::fabs(output),std::fabs(right));
  if(a>=s_->limEnv){s_->limEnv=a;s_->limHold=s_->limHoldFrames;}else if(s_->limHold>0)--s_->limHold;else s_->limEnv*=s_->limRelease;
  if(s_->limEnv>kLimKnee){const float g=(kLimKnee+kLimRange*std::tanh((s_->limEnv-kLimKnee)/kLimRange))/s_->limEnv;output*=g;right*=g;}
 }
 output=std::clamp(output,-2.f,2.f);right=std::clamp(right,-2.f,2.f);
 if(s_->transitionRemaining>0){const float mix=(97-s_->transitionRemaining)/96.f;output=s_->transitionFrom*(1-mix)+output*mix;right=s_->transitionFromR*(1-mix)+right*mix;--s_->transitionRemaining;}
 s_->silentSamples=std::max(std::fabs(output),std::fabs(right))<1e-4f?std::min(s_->silentSamples+1,1<<24):0;s_->heard|=s_->silentSamples==0&&s_->transitionRemaining==0;
 if(s_->gTotal>0)++s_->gElapsed;
 s_->lastOutput=output;s_->lastRight=right;return output;
}
float Synth::right() const{return s_->lastRight;}
bool Synth::gliding() const{return s_->gTotal>0;}
int Synth::played_param(int slot) const{return slot>=0&&slot<kSynthParams?s_->params[slot]:0;}
float Synth::played_macro(int index) const{return index<0||index>2||code_<0?0.f:s_->cmdMacro[index]>=0?s_->cmdMacroNow[index]:!(code_&kCustomFlag)?synth_played_macros(code_)[index]:s_->mGlide?s_->mNow[index]:float(custom_macro(code_,index));}
bool Synth::stereo() const{
 if(code_<0)return false;
 const int model=model_id(code_);
 const FolderSynthInfo* f=model>=kFirstFolderModel?folder_synth(model):nullptr;
 return f&&f->stereo;
}
// A held model that can sound again on its own after a silence: P SPEECH speaks its word again.
static bool held_may_return(int model){return model==15;}
bool Synth::decayed() const{
 return code_>=0&&(synth_needs_strike(model_id(code_))||s_->released||(s_->heard&&!held_may_return(model_id(code_))))&&s_->transitionRemaining==0&&
        s_->silentSamples>=static_cast<int>(kDecayedSeconds*s_->lastRate);
}
bool Synth::owns_release() const{
 if(code_<0)return false;
 const int model=model_id(code_);
 if(model>=kFirstFolderModel){const auto* f=folder_synth(model);return f&&f->ownsRelease;}
 return (model==kSidChipModel&&sid_adsr_on(s_->params))||dx_held(model,s_->params)||model==107;   // 107: S KARPLUS NYLON damps at the note-off
}
void Synth::release(){if(!s_->released){s_->released=true;s_->releaseEdge=true;}}
// The values are the engines' own (their visual() says the layout): the gravity scenes and the granular clouds
// (extra::Voice), DUB SIREN and ACID BOX. Other models leave kind NONE and their picture follows the output.
void Synth::visual(SynthVisual& out) const{
 out=SynthVisual{};
 if(code_<0)return;
 const int model=model_id(code_);out.model=model;
 if(is_gravity_model(model)||(model>=94&&model<102)){
  const int k=s_->additional.visual(out.v,out.events);
  out.kind=k==0?SynthVisual::BOUNCE:k==1?SynthVisual::ORBIT:k==2?SynthVisual::RAIN:k==8?SynthVisual::GRAINS:SynthVisual::NONE;
 }else if(model==kDubSirenModel){s_->dub.visual(out.v);out.kind=SynthVisual::SIREN;}
 else if(model==kAcidBoxModel){s_->acid.visual(out.v);out.kind=SynthVisual::ACID;}
}
}

// ── control lists (synth_controls.h) ─────────────────────────────────────────────────────────────
namespace studio {
namespace {
// Built-in models' shown knobs get a group from their name; a folder synth names its own.
const char* control_group(const char* name){
 const std::string n=name;
 const auto has=[&](const char* w){return n.find(w)!=std::string::npos;};
 if(n=="Output tone"||n=="Drive"||has("Aux mix")||has("Accent")||has("Bit depth")||has("Sample rate"))return "Output";
 if(has("Decay")||has("Sustain")||has("Env")||has("envelope")||has("Sweep")||has("Glide")||has("Coda"))return "Envelope";
 if(has("LFO")||has("Vibrato")||has("Modulation")||has("PWM")||has("Motion")||has("Drift")||has("Arp")||has("Jitter")||has("Shimmer"))return "Modulation";
 if(has("Cutoff")||has("Resonance")||has("HPF")||has("Filter")||has("colour")||has("Key follow")||has("Formant")||has("Throat"))return "Filter";
 if(has("Bow")||has("Blow")||has("Strike")||has("Exciter")||has("Excitation"))return "Exciter";
 if(has("Space")||has("Reverb")||has("Spatial"))return "Space";
 return "Sound";
}
}
ControlRole control_role_from_name(const char* name){
 std::string n=name?name:"";
 for(char& ch:n)ch=static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
 const auto has=[&](const char* w){return n.find(w)!=std::string::npos;};
 if(has("fold"))return ControlRole::FOLD;
 if(has("drive")||has("saturat")||has("shaper"))return ControlRole::DRIVE;
 if(has("lfo")||has("vibrato")){
  if(has("rate")||has("speed")||has("freq"))return ControlRole::LFO_RATE;
  if(has("shape")||has("wave"))return ControlRole::LFO_SHAPE;
  return ControlRole::NONE;
 }
 if(has("attack"))return ControlRole::ENV_ATTACK;
 if(has("hold")&&!has("threshold"))return ControlRole::ENV_HOLD;
 if(has("release"))return ControlRole::ENV_RELEASE;
 if(has("sustain"))return ControlRole::ENV_SUSTAIN;
 if(has("decay")&&!has("switch"))return ControlRole::ENV_DECAY;
 if(has("cutoff"))return ControlRole::FILTER_CUTOFF;
 if(has("resonance")||has("emphasis"))return ControlRole::FILTER_RES;
 if(has("filter type")||has("filter mode"))return ControlRole::FILTER_TYPE;
 if(has("wave")&&!has("table")&&!has("terrain"))return ControlRole::WAVE_SHAPE;
 return ControlRole::NONE;
}
ControlRole synth_macro_role(int model,int index){
 if(index<0||index>=macro_count(model))return ControlRole::NONE;
 if(model>=kFirstFolderModel){const auto* f=folder_synth(model);if(f&&f->macroRoles[index])return static_cast<ControlRole>(f->macroRoles[index]);}
 return control_role_from_name(macro_name(model,index));
}
ControlKind synth_control_kind(int model,int index){
 if(model==kSingFrogModel&&index==kSingLyricParam)return ControlKind::TEXT;
 int values[kMaxChoices];
 const int n=synth_control_choices(model,index,values);
 if(n>2&&!synth_control(model,index).shown){
  const HiddenKnob* k;const int count=hidden_knobs(model,&k);const int at=index-synth_param_count(model);
  if(at>=0&&at<count&&k[at].notched)return ControlKind::NOTCHED;
 }
 return n==2?ControlKind::SWITCH:n>2?ControlKind::LIST:ControlKind::CONTINUOUS;
}
int synth_control_choices(int model,int index,int* values){
 if(index<0||index>=synth_control_count(model))return 0;
 if(model>=kFirstFolderModel){
  const int n=folder_synth(model)->controls[index].choices;
  if(n<2||n>kMaxChoices)return 0;
  for(int k=0;k<n;++k)values[k]=(k*256+128)/n;
  return n;
 }
 const SynthControl c=synth_control(model,index);
 if(!c.shown){   // a hidden list knob
  const HiddenKnob* k;const int n=hidden_knobs(model,&k);const int at=index-synth_param_count(model);
  if(at<0||at>=n||k[at].format!=kChoice)return 0;
  for(int i=0;i<k[at].choices;++i)values[i]=choice_value(i,k[at].choices);
  return k[at].choices;
 }
 if(model==kSingFrogModel&&index==kSingLyricParam)return 0;
 // The app steps a listed control one choice a press: walk those steps from the lowest.
 int v=synth_param_adjust(model,c.slot,0,-1,false),n=0;
 if(v<0)return 0;
 while(n<kMaxChoices){
  values[n++]=v;
  const int next=synth_param_adjust(model,c.slot,v,1,false);
  if(next<=v)return n>1?n:0;
  if(next-v==1&&n>8)return 0;   // single steps: a continuous control
  v=next;
 }
 return 0;
}
namespace {
// Plaits' engines read these macros through a HysteresisQuantizer2 (not symmetric) after `* 1.02`: choice k
// is centred at (k + .5) / (count * 1.02).
int quantised_choices(int count,int* values){
 for(int k=0;k<count;++k)values[k]=std::clamp(static_cast<int>(std::lround((k+.5f)/(count*1.02f)*255.f)),0,255);
 return count;
}
bool plaits_chord_macro(int model,int index){return index==0&&(model==6||model==7||model==14);}
}
int synth_macro_choices(int model,int index,int* values){
 if(model>=2&&model<=4&&index==0)return quantised_choices(32,values);    // DX patch: 32 per bank
 if(plaits_chord_macro(model,index))return quantised_choices(11,values); // chord_bank.cc's eleven chords
 return 0;
}
std::string synth_macro_choice_name(int model,int index,int choice){
 if(model>=2&&model<=4&&index==0&&choice>=0&&choice<32){
  const uint8_t* v=plaits::fm_patches_table[model-2]+choice*128;   // packed DX7 voices, the name at 118
  std::string name;
  for(int i=118;i<128;++i){const char ch=static_cast<char>(v[i]);name+=(ch>=32&&ch<127)?ch:'?';}
  while(!name.empty()&&name.back()==' ')name.pop_back();
  return std::to_string(choice+1)+" "+name;
 }
 if(plaits_chord_macro(model,index)&&choice>=0&&choice<11){
  static const char* chords[]={"OCT","5","sus4","m","m7","m9","m11","69","M9","M7","M"};
  return chords[choice];
 }
 return {};
}
bool synth_control_active(int model,int slot,const SynthParams& params){
 if(model>=0&&model<19&&!(model>=2&&model<=4)){   // Plaits' oscillator engines
  const bool pluck=plaits_pluck(model,params);
  if(slot==0||slot==kPlaitsEnvFmSlot||slot==kPlaitsEnvTimbreSlot||slot==kPlaitsEnvMorphSlot)return pluck;
  if(slot==3)return !pluck;                        // Accent: the struck gate sets the level
 }
 if(model>=2&&model<=4&&slot==0)return false;     // DX: the aux output is the main one
 if(model>=24&&model<72&&(slot==kHiddenSlot0+2||slot==kHiddenSlot0+3)){
  for(int i=4;i<=6;++i)if(params[size_t(kHiddenSlot0+i)]>=0&&hidden_choice(params[size_t(kHiddenSlot0+i)],16)>0)return true;
  return false;
 }
 return true;
}
const char* synth_control_inactive_reason(int model,int slot){
 if(model>=2&&model<=4&&slot==0)return "No effect on the DX engines: their second output is the same sound.";
 if(model>=0&&model<19&&slot==3)return "With Trigger on Pluck the gate sets the level, so Accent rests.";
 if(model>=0&&model<19)return "Acts only with Trigger on Pluck.";
 if(model>=24&&model<72)return "Acts only when the envelope moves something (Env to timbre, color or pitch).";
 return "";
}

int synth_control_count(int model){
 if(model>=kFirstFolderModel){const auto* f=folder_synth(model);return f?f->controlCount:0;}
 const HiddenKnob* k;return synth_param_count(model)+hidden_knobs(model,&k);
}
SynthControl synth_control(int model,int index){
 SynthControl c;
 if(index<0||index>=synth_control_count(model))return c;
 if(model>=kFirstFolderModel){
  const auto& f=folder_synth(model)->controls[index];
  c.name=f.name;c.group=f.group;c.slot=index;c.def=f.def;c.shown=index<folder_synth(model)->shownControls;
  c.role=f.role?static_cast<ControlRole>(f.role):control_role_from_name(f.name);c.slow=f.slow;return c;
 }
 const int shown=synth_param_count(model);
 if(index<shown){c.name=synth_param_name(model,index);c.group=control_group(c.name);c.slot=index;c.def=synth_param_default(model,index);c.shown=true;c.role=control_role_from_name(c.name);
  // Plaits' LPG "Decay" only shapes a level that moves mid-note: a held note is the gate, so no envelope picture.
  if(model<24&&plaits_lpg(model)&&index==0)c.role=ControlRole::NONE;
  // Rings' Polyphony re-initialises its strings, SP FREEZE's Source captures a sample, FM SYSEX's knobs load a voice.
  c.slow=(model>=72&&model<78&&index==1)||(model==kSpectralFreezeModel&&index==kFreezeSourceParam)||model==kFmSysexModel;
  return c;}
 const HiddenKnob* k;const int n=hidden_knobs(model,&k);
 if(index-shown>=n)return c;
 const HiddenKnob& h=k[index-shown];
 c.name=h.name;c.group=h.group;c.slot=h.slot;c.def=h.def;c.role=control_role_from_name(h.name);c.slow=model==kFmSysexModel;return c;
}
std::string synth_control_value(int model,int index,int value,const int* all){
 const SynthControl c=synth_control(model,index);
 if(c.slot<0)return "";
 if(c.shown||model>=kFirstFolderModel)return synth_param_value(model,c.slot,value,all);
 const HiddenKnob* k;const int n=hidden_knobs(model,&k);const int at=index-synth_param_count(model);
 if(at<0||at>=n)return "";
 const HiddenKnob& h=k[at];
 const int v=value<0?h.def:std::clamp(value,0,255);
 char text[24];
 switch(h.format){
  case kChoice:return h.names[hidden_choice(v,h.choices)];
  case kAttackTime:if(v==0)return "Instant";[[fallthrough]];
  case kSeconds:{const float t=model==kDubSirenModel?hidden_ping_seconds(v):h.format==kAttackTime?hidden_attack_seconds(v):hidden_seconds(v);
   if(t<1.f)std::snprintf(text,sizeof(text),"%.0f ms",t*1000.f);else std::snprintf(text,sizeof(text),"%.2f s",t);return text;}
  case kOctaves:std::snprintf(text,sizeof(text),"%.1f oct",hidden_octaves(v));return text;
  case kTimes:std::snprintf(text,sizeof(text),"x %.2f",hidden_times(v));return text;
  case kFmLevel:if(v<=0)return "Patch";std::snprintf(text,sizeof(text),"%d",fm_level(v));return text;
  default:std::snprintf(text,sizeof(text),"%+.0f %%",value<0?0.f:(v-128)*100.f/127.f);return text;
 }
}
int synth_control_adjust(int model,int index,int value,int direction,bool coarse){
 const SynthControl c=synth_control(model,index);
 if(c.slot<0)return value;
 if(model>=kFirstFolderModel&&!c.shown){
  const auto& f=folder_synth(model)->controls[index];
  value=value<0?f.def:std::clamp(value,0,255);const int sign=direction>0?1:direction<0?-1:0;
  if(f.choices>1)return (std::clamp(value*f.choices/256+sign,0,f.choices-1)*256+128)/f.choices;
  return std::clamp(value+sign*(coarse?16:1),0,255);
 }
 if(c.shown)return synth_param_adjust(model,c.slot,value,direction,coarse);
 value=value<0?c.def:std::clamp(value,0,255);
 const int sign=direction>0?1:direction<0?-1:0;
 const HiddenKnob* k;const int n=hidden_knobs(model,&k);const int at=index-synth_param_count(model);
 if(at>=0&&at<n&&k[at].format==kChoice){const int m=k[at].choices;return choice_value(std::clamp(hidden_choice(value,m)+sign,0,m-1),m);}
 if(at>=0&&at<n&&k[at].format==kFmLevel){
  const int level=value<=0?(sign>0?-1:0):fm_level(value);
  if(value<=0&&sign<=0)return 0;
  const int next=level+sign*(coarse?10:1);
  return next<0?0:fm_level_value(std::min(next,99));
 }
 return std::clamp(value+sign*(coarse?16:1),0,255);
}
// Whether a voice of `code` with these parameters may draw on stmlib::Random (specs/synth-cores.md). From the
// vendor code: Plaits' VCF, PHASE DIST, WAVE TERRAIN, STRING MACHINE, VA, WAVESHAPER, FM, GRAINS, ADDITIVE,
// WAVETABLE and CHORD engines never do; nor do Braids' analog shapes (CSAW to TRIPLE SINE, SAW COMB:
// MacroOscillator's own render functions) while DRIFT, the jitter source, is off. The Lab's --cores check
// proves every model this calls free.
bool draws_shared_random(int code,const SynthParams& params){
 if(code<0)return false;
 const int model=preset_model(code);
 if(model<24)return !(model<=1||model==5||model==6||(model>=8&&model<=14));
 if(model<24+braidsCount){
  const int shape=model-24;
  const bool analog=shape<=12||shape==15;
  const int drift=params[kHiddenSlot0]<0?0:hidden_choice(params[kHiddenSlot0],5);
  return !(analog&&drift==0);
 }
 return uses_shared_random(model);
}
}
