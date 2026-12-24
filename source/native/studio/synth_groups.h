// What each synth is for: the purpose groups the Synth Lab's list and the app's model picker share, a one-line
// label per synth, and which are EXTRA SYNTHS: not offered until added (they stay in the code: songs still play them).
// GPL-3.0-or-later.
#pragma once
#include "synth.h"
#include "folder_synth.h"
#include <bitset>
#include <string>
#include <vector>

namespace studio {

enum SynthGroup {
    kGroupKeys, kGroupStringsPads, kGroupSynthsLeads, kGroupBass, kGroupPluckedMallets, kGroupVoices, kGroupFmDigital,
    kGroupChips, kGroupDrums, kGroupTextures, kGroupExperimental,
    kGroupExtra,   // the Lab only: kept in the code, not offered in the app's picker
    kSynthGroupCount
};

inline const char* synth_group_name(int group) {
    static const char* const kNames[kSynthGroupCount] = {
        "KEYS", "STRINGS & PADS", "SYNTHS & LEADS", "BASS", "PLUCKED & MALLETS", "VOICES", "FM & DIGITAL",
        "CHIPS & RETRO", "DRUMS & PERC", "TEXTURES & GRAINS", "EXPERIMENTAL", "EXTRA SYNTHS"};
    return group >= 0 && group < kSynthGroupCount ? kNames[group] : "";
}

// `extra`: kept out of the app's lists until the user adds it (SETTINGS > EXTRA SYNTHS); songs that use it always play.
struct SynthGroupEntry { unsigned char group; const char* label; bool extra = false; };

namespace synth_groups_detail {
enum : unsigned char { K = kGroupKeys, ST = kGroupStringsPads, LD = kGroupSynthsLeads, BS = kGroupBass, PL = kGroupPluckedMallets,
                       VO = kGroupVoices, FM = kGroupFmDigital, CH = kGroupChips, DR = kGroupDrums, TX = kGroupTextures,
                       EX = kGroupExperimental };
// The built-in models 0..127, in number order (synth.cpp's names).
inline const SynthGroupEntry kBuiltIn[kFirstFolderModel] = {
    {LD, "Filtered analog wave: leads and bass"},       // 0 P VCF
    {FM, "Casio CZ-style phase distortion"},            // 1 P PHASE DIST
    {FM, "DX7 patch bank inside Plaits", true},             // 2 P DX BANK A
    {FM, "DX7 patch bank inside Plaits", true},             // 3 P DX BANK B
    {FM, "DX7 patch bank inside Plaits", true},             // 4 P DX BANK C
    {FM, "Wave terrain: moving digital tones"},         // 5 P WAVE TERRAIN
    {ST, "String-machine chords (Plaits)", true},           // 6 P STRING MACHINE
    {CH, "Chip square chords and arpeggios"},           // 7 P CHIPTUNE
    {LD, "Two analog oscillators: leads, bass"},        // 8 P VIRTUAL ANALOG
    {FM, "Folded waves: bright, growling tones"},       // 9 P WAVESHAPER
    {FM, "Two-operator FM (Plaits)", true},                 // 10 P FM
    {FM, "Grain formants: vocal digital buzz"},         // 11 P GRAINS
    {FM, "Additive partials (Plaits)", true},               // 12 P ADDITIVE
    {FM, "Wavetables: evolving digital tones"},         // 13 P WAVETABLE
    {ST, "Chord machine: organ and string chords"},     // 14 P CHORD
    {VO, "Speech synth: robot words, vowels"},          // 15 P SPEECH
    {LD, "Swarm of detuned saws (Plaits)", true},           // 16 P SWARM
    {TX, "Filtered noise: wind, sweeps, hiss"},         // 17 P NOISE
    {TX, "Dust and particles (Plaits)", true},              // 18 P PARTICLES
    {PL, "Plucked string model: guitar, harp"},         // 19 P STRING
    {PL, "Struck resonator: bells, mallets"},           // 20 P MODAL
    {DR, "808-style analog kick"},                      // 21 P KICK
    {DR, "Analog snare drum"},                          // 22 P SNARE
    {DR, "Analog hi-hat, open or closed"},              // 23 P HI HAT
    {LD, "Classic saw with a notch: leads"},            // 24 B CSAW
    {LD, "Morphs triangle, saw, square"},               // 25 B MORPH
    {LD, "Saw and square mix: leads, bass"},            // 26 B SAW SQUARE
    {LD, "Sine and triangle: mellow leads"},            // 27 B SINE TRIANGLE
    {LD, "Buzzy harmonics: reedy leads"},               // 28 B BUZZ
    {BS, "Square with a sub octave: bass"},             // 29 B SQUARE SUB
    {BS, "Saw with a sub octave: fat bass"},            // 30 B SAW SUB
    {LD, "Hard-synced square: biting leads"},           // 31 B SQUARE SYNC
    {LD, "Hard-synced saw: sync leads"},                // 32 B SAW SYNC
    {LD, "Three saws: chords and leads"},               // 33 B TRIPLE SAW
    {LD, "Three squares: hollow chords"},               // 34 B TRIPLE SQUARE
    {LD, "Three triangles: soft chords"},               // 35 B TRIPLE TRIANGLE
    {LD, "Three sines: pure chords"},                   // 36 B TRIPLE SINE
    {FM, "Ring-modulated sines: metallic"},             // 37 B TRIPLE RING MOD
    {LD, "Seven detuned saws: trance leads"},           // 38 B SAW SWARM
    {FM, "Saw through a comb: flanged tones"},          // 39 B SAW COMB
    {CH, "Toy keyboard: lo-fi, bit-crushed"},           // 40 B TOY
    {FM, "Digital low-pass filter sweep"},              // 41 B DIGITAL FILTER LP
    {FM, "Digital peak filter sweep"},                  // 42 B DIGITAL FILTER PK
    {FM, "Digital band-pass filter sweep"},             // 43 B DIGITAL FILTER BP
    {FM, "Digital high-pass filter sweep"},             // 44 B DIGITAL FILTER HP
    {VO, "VOSIM pulses: nasal vocal tones"},            // 45 B VOSIM
    {VO, "Vowel synthesis (Braids)", true},                 // 46 B VOWEL
    {VO, "FOF vowels: sung ah, ee, oh"},                // 47 B VOWEL FOF
    {FM, "Additive harmonics: organ-like"},             // 48 B HARMONICS
    {FM, "Two-operator FM: bells, keys, bass"},         // 49 B FM
    {FM, "FM with feedback: gritty, brassy"},           // 50 B FEEDBACK FM
    {FM, "Chaotic feedback FM noise (Braids)", true},       // 51 B CHAOTIC FEEDBACK FM
    {PL, "Plucked string: guitar and harp"},            // 52 B PLUCKED
    {ST, "Bowed string model: violin, cello"},          // 53 B BOWED
    {ST, "Blown pipe model: breathy reeds"},            // 54 B BLOWN
    {ST, "Flute model: airy, breathy lines"},           // 55 B FLUTED
    {PL, "Struck bell: chimes and gongs"},              // 56 B STRUCK BELL
    {DR, "Struck drum: toms, hand drums"},              // 57 B STRUCK DRUM
    {DR, "Analog kick drum"},                           // 58 B KICK
    {DR, "Cymbal and hat noise"},                       // 59 B CYMBAL
    {DR, "Analog snare drum"},                          // 60 B SNARE
    {FM, "Wavetables: 80s digital tones"},              // 61 B WAVETABLES
    {FM, "2D wave map: morphing tones"},                // 62 B WAVE MAP
    {FM, "Wave line scanning (Braids)", true},              // 63 B WAVE LINE
    {ST, "Paraphonic wavetable chords: pads"},          // 64 B WAVE PARAPHONIC
    {TX, "Resonant noise: wind and whoosh"},            // 65 B FILTERED NOISE
    {TX, "Two resonant noise peaks (Braids)", true},        // 66 B TWIN PEAKS NOISE
    {TX, "Clocked noise: chip-like hiss, buzz"},        // 67 B CLOCKED NOISE
    {TX, "Grain cloud: shimmering textures"},           // 68 B GRANULAR CLOUD
    {TX, "Noise particles: rain, crackle"},             // 69 B PARTICLE NOISE
    {EX, "Modem-like digital data tones"},              // 70 B DIGITAL MODULATION
    {EX, "Braids' hidden easter-egg engine"},           // 71 B QUESTION MARK
    {PL, "Modal resonator: bells, marimba"},            // 72 R MODAL
    {PL, "Sympathetic strings: sitar-like"},            // 73 R SYMPATHETIC
    {PL, "Ringing string: plucks, harp"},               // 74 R STRING
    {FM, "FM resonator (Rings)", true},                     // 75 R FM
    {PL, "Strings tuned to a scale (Rings)", true},         // 76 R QUANT STRINGS
    {PL, "String with built-in reverb (Rings)", true},      // 77 R STRING REVERB
    {PL, "Modal bars: struck or bowed"},                // 78 E MODAL
    {PL, "String: plucked or bowed"},                   // 79 E STRING
    {ST, "Chord-tuned strings: ringing pads"},          // 80 E CHORD
    {TX, "Dark drone: ominous resonance"},              // 81 E OMINOUS
    {TX, "Bowed metal plate: eerie drones"},            // 82 E BOWED PLATE
    {TX, "Blown metal plate (Elements)", true},             // 83 E AIR PLATE
    {PL, "Mallet on a plate: vibes, bells"},            // 84 E MALLET PLATE
    {TX, "Bowed, blown and struck plate", true},            // 85 E HYBRID PLATE
    {ST, "Bowed string: violin, cello lines"},          // 86 E BOWED STRING
    {ST, "Blown string (Elements)", true},                  // 87 E AIR STRING
    {PL, "Plucked string: harp, koto"},                 // 88 E PLUCK STRING
    {ST, "Bowed, blown and struck string", true},           // 89 E HYBRID STRING
    {ST, "Bowed chord: string section pads"},           // 90 E BOWED CHORD
    {ST, "Blown chord (Elements)", true},                   // 91 E AIR CHORD
    {PL, "Struck chord: bright strums"},                // 92 E STRUCK CHORD
    {ST, "Bowed, blown and struck chord", true},            // 93 E HYBRID CHORD
    {TX, "Tape-like grain cloud: lo-fi pads"},          // 94 G TAPE CLOUD
    {TX, "Shimmering octave grains: ambient"},          // 95 G SHIMMER CLOUD
    {TX, "Reversed grains: swelling dust"},             // 96 G REVERSE DUST
    {ST, "Grain swarm in chords: pads"},                // 97 G CHORD SWARM
    {VO, "Vocal formant grains: airy choir"},           // 98 G FORMANT GRAINS
    {TX, "Sprayed grains: scattered sparkle"},          // 99 G SPRAY CLOUD
    {TX, "Pitched resonant grains: glassy"},            // 100 G RESONANT GRAINS
    {TX, "Stuttering grains: glitch rhythms"},          // 101 G STUTTER CLOUD
    {LD, "Supersaw: trance and EDM leads"},             // 102 S SUPER SAW
    {FM, "Vector crossfade of four waves"},             // 103 S VECTOR
    {FM, "Phase FM: bells and digital keys"},           // 104 S PHASE FM
    {PL, "Bank of ringing resonators: bells"},          // 105 S RING BANK
    {FM, "Additive partials with tilt: organs"},        // 106 S ADDITIVE TILT
    {PL, "Nylon classical guitar (Karplus)"},           // 107 S KARPLUS NYLON
    {ST, "Bowed comb-filter string", true},                 // 108 S BOWED COMB
    {VO, "Formant-filter vowels", true},                    // 109 S FORMANT VOWEL
    {LD, "Hard-sync sweep: biting leads"},              // 110 S HARD SYNC
    {FM, "West-coast wavefolder: rich tones"},          // 111 S WAVEFOLD
    {EX, "Endless rising tone (Shepard)"},              // 112 S OCTAVE ORBIT
    {EX, "Each rebound strikes a resonator"},           // 113 S GRAVITY BOUNCE
    {EX, "Crossing orbit sectors strikes bells"},       // 114 S ORBIT BELLS
    {EX, "Falling drops strike tuned bars"},            // 115 S GRAVITY RAIN
    {FM, "Spectral additive: glassy partials"},         // 116 SP ADDITIVE
    {TX, "Spectral freeze: frozen drones"},             // 117 SP FREEZE
    {EX, "Morphs between two spectra"},                 // 118 SP MORPH
    {VO, "A choir of vowels: ah, oh, ee"},              // 119 FORMANT CHOIR
    {CH, "Commodore 64 SID: pulse, noise, arps"},       // 120 SID CHIP
    {LD, "Juno-style DCO poly: pads, brass"},           // 121 DCO POLY
    {FM, "FM with DX7 voice banks you load", true},         // 122 FM SYSEX
    {EX, "Dub siren: wails, sweeps, pings"},            // 123 DUB SIREN
    {VO, "A croaking frog: ri-bbit", true},                 // 124 CROAKER
    {VO, "Sings the words you type"},                   // 125 FROGGY
    {BS, "Squelchy 303-style acid bass"},               // 126 ACID BOX
    {BS, "Detuned Reese bass: drum and bass"},          // 127 REESE BASS
};
// Folder synths by their registry number (synths/registry.txt: a number is never reused).
struct FolderEntry { int model; SynthGroupEntry e; };
inline const FolderEntry kFolder[] = {
    {128, {LD, "Minimoog model: fat leads and bass"}},       // MD MINI
    {129, {FM, "Yamaha DX7: FM e-piano, bells, bass"}},      // DX7
    {130, {K, "Rhodes-style electric piano"}},               // E.PIANO
    {131, {K, "Acoustic piano model"}},                      // PIANO
    {132, {CH, "Sega Genesis FM chip (YM2612)"}},            // YM2612
    {133, {CH, "Yamaha OPM arcade FM chip", true}},                  // YM2151
    {134, {CH, "PC sound card FM (Sound Blaster)"}},         // OPL3
    {135, {CH, "Yamaha OPLL (MSX) FM chip", true}},                  // OPLL
    {136, {CH, "Game Boy sound chip"}},                      // GAME BOY
    {137, {CH, "NES chip: pulses, triangle, noise"}},        // NES
    {138, {CH, "AY chip: ZX Spectrum, Atari ST"}},           // AY-3-8910
    {139, {CH, "SN76489: Master System, BBC Micro"}},        // SN76489
    {140, {DR, "Analog hand clap, drum-machine style"}},     // ANALOG CLAP
    {141, {DR, "Analog drum-machine percussion"}},           // ANALOG PERC
    {142, {EX, "Subharmonic undertones: Trautonium"}},       // UNDERTOW
    {143, {EX, "Scanned synthesis: a moving string"}},       // SCANNED
    {144, {TX, "Flock of phase-locked oscillators", true}},          // PHASE FLOCK
    {152, {DR, "Shakers, maracas, tambourine"}},             // SHAKERS
    {155, {BS, "TR-808 sub bass: hip-hop, trap"}},           // 808 BASS
    {156, {DR, "Metallic FM percussion (SOPHIE)"}},          // SOPHIE
    {157, {BS, "TB-303 model: acid basslines"}},             // OPEN303
    {158, {FM, "Warped wavetables: modern digital"}},        // WARP WAVETABLE
    {159, {K, "Accordion: musette, tango, folk"}},           // ACCORDION
    {160, {K, "Church pipe organ (Aeolus)"}},                // PIPE ORGAN
    {161, {ST, "PADsynth: lush, wide pads"}},                // PADSYNTH
    {162, {ST, "Solina string ensemble: 70s strings"}},      // SOLINA
    {163, {FM, "Prophet VS vector synth: 80s pads"}},        // VECTOR
    {164, {LD, "Roland Juno-60: pads, brass, bass"}},        // JUNO-60
    {165, {K, "Drawbar and combo organs (reface YC)"}},      // ORGAN
    {166, {LD, "Oberheim poly: brassy 80s synths"}},         // OB POLY
    {167, {LD, "Roland JX-10 style analog poly", true}},             // JX10
    {168, {K, "Hohner Clavinet: funky keys"}},               // CLAVINET
    {169, {VO, "Chanting monks: FOF choir"}},                // MONK
    {170, {K, "Warps cross-modulation voice", true}},                // MME
    {171, {K, "Mellotron tapes: strings, flutes, choir"}},   // MELLOTRON
    {172, {LD, "Roland D-50 copy: 80s pads and bells", true}},       // D500
    {173, {FM, "Korg M1 from your ROMs: 90s house"}},        // PICO M1
    {175, {FM, "Roland D-5 LA synth from your ROMs"}},       // PICO D5
};
}  // namespace synth_groups_detail

// The entry of a model, or nullptr: an unknown number or a folder synth not in the table yet.
inline const SynthGroupEntry* synth_group_entry(int model) {
    using namespace synth_groups_detail;
    if (model >= 0 && model < kFirstFolderModel) return &kBuiltIn[model];
    for (const FolderEntry& f : kFolder)
        if (f.model == model) return &f.e;
    return nullptr;
}
// The purpose group (SynthGroup). A folder synth missing from the table: EXPERIMENTAL, until it gets its line.
inline int synth_group(int model) { const SynthGroupEntry* e = synth_group_entry(model); return e ? e->group : kGroupExperimental; }
inline bool synth_is_extra(int model) { const SynthGroupEntry* e = synth_group_entry(model); return e && e->extra; }
// The extras the user added (settings.json "extraSynths"). UI thread only.
inline std::bitset<256>& added_extras() { static std::bitset<256> added; return added; }
// Shown after an extra synth's name in the app.
inline const char* extra_mark(int model) { return synth_is_extra(model) ? " +" : ""; }
inline void set_added_extras(const std::vector<int>& models) {
    added_extras().reset();
    for (int m : models)
        if (m >= 0 && m < 256 && synth_is_extra(m)) added_extras().set(static_cast<size_t>(m));
}
// One plain line: what the synth is and what it is for. nullptr: none.
inline const char* synth_label(int model) { const SynthGroupEntry* e = synth_group_entry(model); return e ? e->label : nullptr; }

// ── The multi-engine synths ─────────────────────────────────────────────────────────────────────
// One synth made of many engines, each with its own model number. The Lab's list and the app's Studio both read this
// table, so they never disagree. An engine's CPU cost, from the lightest to the heaviest: what one voice asks for.
enum EngineCpu : unsigned char { kCpuLight, kCpuMid, kCpuHeavy };
inline const char* engine_cpu_name(int tier) { return tier == kCpuLight ? "LIGHT" : tier == kCpuMid ? "MID" : "HEAVY"; }
struct MultiEngineItem { short model; unsigned char cpu; };

namespace multi_engine_detail {
// Display order: by type (synth_group), lightest first in each. Printed by `synthlab --cpu-table`, pasted here: run it
// again when an engine is added, changes its cost or moves to another type (ptengine-picker-check tells).
// cpu-table begin
inline constexpr MultiEngineItem kPlaits[] = {
    {14, kCpuLight},   // P CHORD, STRINGS & PADS: 1.3
    {6, kCpuLight},   // P STRING MACHINE, STRINGS & PADS: 1.4
    {8, kCpuLight},   // P VIRTUAL ANALOG, SYNTHS & LEADS: 1.0
    {0, kCpuLight},   // P VCF, SYNTHS & LEADS: 1.3
    {16, kCpuLight},   // P SWARM, SYNTHS & LEADS: 1.5
    {20, kCpuLight},   // P MODAL, PLUCKED & MALLETS: 1.4
    {19, kCpuLight},   // P STRING, PLUCKED & MALLETS: 1.5
    {15, kCpuLight},   // P SPEECH, VOICES: 1.1
    {2, kCpuLight},   // P DX BANK A, FM & DIGITAL: 0.8
    {4, kCpuLight},   // P DX BANK C, FM & DIGITAL: 0.8
    {3, kCpuLight},   // P DX BANK B, FM & DIGITAL: 0.8
    {9, kCpuLight},   // P WAVESHAPER, FM & DIGITAL: 1.1
    {1, kCpuLight},   // P PHASE DIST, FM & DIGITAL: 1.2
    {13, kCpuLight},   // P WAVETABLE, FM & DIGITAL: 1.3
    {5, kCpuLight},   // P WAVE TERRAIN, FM & DIGITAL: 1.5
    {11, kCpuLight},   // P GRAINS, FM & DIGITAL: 1.6
    {12, kCpuLight},   // P ADDITIVE, FM & DIGITAL: 1.8
    {10, kCpuLight},   // P FM, FM & DIGITAL: 2.0
    {7, kCpuLight},   // P CHIPTUNE, CHIPS & RETRO: 1.0
    {22, kCpuLight},   // P SNARE, DRUMS & PERC: 1.4
    {21, kCpuLight},   // P KICK, DRUMS & PERC: 1.4
    {23, kCpuLight},   // P HI HAT, DRUMS & PERC: 1.4
    {17, kCpuLight},   // P NOISE, TEXTURES & GRAINS: 1.1
    {18, kCpuLight},   // P PARTICLES, TEXTURES & GRAINS: 2.0
};
inline constexpr MultiEngineItem kBraids[] = {
    {53, kCpuLight},   // B BOWED, STRINGS & PADS: 0.6
    {54, kCpuLight},   // B BLOWN, STRINGS & PADS: 0.6
    {55, kCpuLight},   // B FLUTED, STRINGS & PADS: 0.7
    {64, kCpuLight},   // B WAVE PARAPHONIC, STRINGS & PADS: 0.9
    {24, kCpuLight},   // B CSAW, SYNTHS & LEADS: 0.6
    {28, kCpuLight},   // B BUZZ, SYNTHS & LEADS: 0.7
    {32, kCpuLight},   // B SAW SYNC, SYNTHS & LEADS: 0.7
    {26, kCpuLight},   // B SAW SQUARE, SYNTHS & LEADS: 0.7
    {36, kCpuLight},   // B TRIPLE SINE, SYNTHS & LEADS: 0.7
    {35, kCpuLight},   // B TRIPLE TRIANGLE, SYNTHS & LEADS: 0.7
    {31, kCpuLight},   // B SQUARE SYNC, SYNTHS & LEADS: 0.7
    {25, kCpuLight},   // B MORPH, SYNTHS & LEADS: 0.8
    {33, kCpuLight},   // B TRIPLE SAW, SYNTHS & LEADS: 0.8
    {34, kCpuLight},   // B TRIPLE SQUARE, SYNTHS & LEADS: 0.8
    {27, kCpuLight},   // B SINE TRIANGLE, SYNTHS & LEADS: 1.0
    {38, kCpuLight},   // B SAW SWARM, SYNTHS & LEADS: 1.0
    {30, kCpuLight},   // B SAW SUB, BASS: 0.7
    {29, kCpuLight},   // B SQUARE SUB, BASS: 0.7
    {52, kCpuLight},   // B PLUCKED, PLUCKED & MALLETS: 0.7
    {56, kCpuLight},   // B STRUCK BELL, PLUCKED & MALLETS: 0.9
    {45, kCpuLight},   // B VOSIM, VOICES: 0.6
    {46, kCpuLight},   // B VOWEL, VOICES: 0.6
    {47, kCpuLight},   // B VOWEL FOF, VOICES: 1.0
    {49, kCpuLight},   // B FM, FM & DIGITAL: 0.5
    {61, kCpuLight},   // B WAVETABLES, FM & DIGITAL: 0.6
    {39, kCpuLight},   // B SAW COMB, FM & DIGITAL: 0.7
    {43, kCpuLight},   // B DIGITAL FILTER BP, FM & DIGITAL: 0.7
    {44, kCpuLight},   // B DIGITAL FILTER HP, FM & DIGITAL: 0.7
    {41, kCpuLight},   // B DIGITAL FILTER LP, FM & DIGITAL: 0.7
    {42, kCpuLight},   // B DIGITAL FILTER PK, FM & DIGITAL: 0.7
    {50, kCpuLight},   // B FEEDBACK FM, FM & DIGITAL: 0.7
    {37, kCpuLight},   // B TRIPLE RING MOD, FM & DIGITAL: 0.8
    {62, kCpuLight},   // B WAVE MAP, FM & DIGITAL: 0.8
    {63, kCpuLight},   // B WAVE LINE, FM & DIGITAL: 0.8
    {51, kCpuLight},   // B CHAOTIC FEEDBACK FM, FM & DIGITAL: 0.8
    {48, kCpuLight},   // B HARMONICS, FM & DIGITAL: 1.1
    {40, kCpuLight},   // B TOY, CHIPS & RETRO: 0.5
    {58, kCpuLight},   // B KICK, DRUMS & PERC: 0.7
    {59, kCpuLight},   // B CYMBAL, DRUMS & PERC: 0.8
    {60, kCpuLight},   // B SNARE, DRUMS & PERC: 0.8
    {57, kCpuLight},   // B STRUCK DRUM, DRUMS & PERC: 0.8
    {67, kCpuLight},   // B CLOCKED NOISE, TEXTURES & GRAINS: 0.5
    {65, kCpuLight},   // B FILTERED NOISE, TEXTURES & GRAINS: 0.6
    {66, kCpuLight},   // B TWIN PEAKS NOISE, TEXTURES & GRAINS: 0.6
    {69, kCpuLight},   // B PARTICLE NOISE, TEXTURES & GRAINS: 0.7
    {68, kCpuLight},   // B GRANULAR CLOUD, TEXTURES & GRAINS: 0.8
    {70, kCpuLight},   // B DIGITAL MODULATION, EXPERIMENTAL: 0.5
    {71, kCpuLight},   // B QUESTION MARK, EXPERIMENTAL: 0.6
};
inline constexpr MultiEngineItem kRings[] = {
    {74, kCpuLight},   // R STRING, PLUCKED & MALLETS: 1.3
    {77, kCpuLight},   // R STRING REVERB, PLUCKED & MALLETS: 1.8
    {73, kCpuMid},   // R SYMPATHETIC, PLUCKED & MALLETS: 3.2
    {76, kCpuMid},   // R QUANT STRINGS, PLUCKED & MALLETS: 3.2
    {72, kCpuHeavy},   // R MODAL, PLUCKED & MALLETS: 4.4
    {75, kCpuLight},   // R FM, FM & DIGITAL: 0.9
};
inline constexpr MultiEngineItem kElements[] = {
    {89, kCpuLight},   // E HYBRID STRING, STRINGS & PADS: 1.6
    {87, kCpuLight},   // E AIR STRING, STRINGS & PADS: 1.6
    {86, kCpuLight},   // E BOWED STRING, STRINGS & PADS: 1.7
    {90, kCpuMid},   // E BOWED CHORD, STRINGS & PADS: 3.1
    {80, kCpuMid},   // E CHORD, STRINGS & PADS: 3.1
    {91, kCpuMid},   // E AIR CHORD, STRINGS & PADS: 3.1
    {93, kCpuMid},   // E HYBRID CHORD, STRINGS & PADS: 3.1
    {79, kCpuLight},   // E STRING, PLUCKED & MALLETS: 1.7
    {88, kCpuLight},   // E PLUCK STRING, PLUCKED & MALLETS: 1.7
    {92, kCpuMid},   // E STRUCK CHORD, PLUCKED & MALLETS: 3.1
    {84, kCpuHeavy},   // E MALLET PLATE, PLUCKED & MALLETS: 3.5
    {78, kCpuHeavy},   // E MODAL, PLUCKED & MALLETS: 3.9
    {82, kCpuMid},   // E BOWED PLATE, TEXTURES & GRAINS: 3.3
    {83, kCpuMid},   // E AIR PLATE, TEXTURES & GRAINS: 3.3
    {85, kCpuMid},   // E HYBRID PLATE, TEXTURES & GRAINS: 3.3
    {81, kCpuHeavy},   // E OMINOUS, TEXTURES & GRAINS: 6.4
};
inline constexpr MultiEngineItem kGranular[] = {
    {97, kCpuLight},   // G CHORD SWARM, STRINGS & PADS: 1.5
    {98, kCpuLight},   // G FORMANT GRAINS, VOICES: 1.0
    {101, kCpuLight},   // G STUTTER CLOUD, TEXTURES & GRAINS: 0.8
    {100, kCpuLight},   // G RESONANT GRAINS, TEXTURES & GRAINS: 1.3
    {96, kCpuLight},   // G REVERSE DUST, TEXTURES & GRAINS: 1.4
    {99, kCpuLight},   // G SPRAY CLOUD, TEXTURES & GRAINS: 1.4
    {95, kCpuLight},   // G SHIMMER CLOUD, TEXTURES & GRAINS: 1.4
    {94, kCpuLight},   // G TAPE CLOUD, TEXTURES & GRAINS: 1.7
};
inline constexpr MultiEngineItem kStudio[] = {
    {108, kCpuLight},   // S BOWED COMB, STRINGS & PADS: 1.1
    {110, kCpuLight},   // S HARD SYNC, SYNTHS & LEADS: 0.5
    {102, kCpuLight},   // S SUPER SAW, SYNTHS & LEADS: 0.9
    {107, kCpuLight},   // S KARPLUS NYLON, PLUCKED & MALLETS: 0.6
    {105, kCpuLight},   // S RING BANK, PLUCKED & MALLETS: 0.6
    {109, kCpuLight},   // S FORMANT VOWEL, VOICES: 0.7
    {111, kCpuLight},   // S WAVEFOLD, FM & DIGITAL: 0.6
    {103, kCpuLight},   // S VECTOR, FM & DIGITAL: 0.6
    {104, kCpuLight},   // S PHASE FM, FM & DIGITAL: 0.6
    {106, kCpuLight},   // S ADDITIVE TILT, FM & DIGITAL: 1.1
    {112, kCpuLight},   // S OCTAVE ORBIT, EXPERIMENTAL: 1.0
};
inline constexpr MultiEngineItem kGravity[] = {
    {113, kCpuLight},   // S GRAVITY BOUNCE, EXPERIMENTAL: 0.8
    {114, kCpuLight},   // S ORBIT BELLS, EXPERIMENTAL: 0.9
    {115, kCpuLight},   // S GRAVITY RAIN, EXPERIMENTAL: 1.2
};
inline constexpr MultiEngineItem kSpectral[] = {
    {116, kCpuLight},   // SP ADDITIVE, FM & DIGITAL: 1.2
    {117, kCpuMid},   // SP FREEZE, TEXTURES & GRAINS: 2.4
    {118, kCpuLight},   // SP MORPH, EXPERIMENTAL: 1.0
};
// cpu-table end
}  // namespace multi_engine_detail

struct MultiEngineSynth {
    const char* name;
    const char* picker;   // what its engine row is called
    const char* unit;     // what its engines are called, plural
    const char* family;   // the Lab's catalog heading
    short home;           // the engine it opens on, never an extra
    const MultiEngineItem* engines;
    int count;
    const MultiEngineItem* begin() const { return engines; }
    const MultiEngineItem* end() const { return engines + count; }
};
template <int N>
constexpr MultiEngineSynth multi_engine(const char* name, const char* picker, const char* unit, const char* family, short home,
                                        const MultiEngineItem (&engines)[N]) {
    return {name, picker, unit, family, home, engines, N};
}
inline constexpr MultiEngineSynth kMultiEngineSynths[] = {
    multi_engine("PLAITS", "ENGINE", "engines", "Macro oscillators", 8, multi_engine_detail::kPlaits),   // its virtual analog
    multi_engine("BRAIDS", "SHAPE", "shapes", "Macro oscillators", 24, multi_engine_detail::kBraids),
    multi_engine("RINGS", "RESONATOR", "resonators", "Physical models", 72, multi_engine_detail::kRings),
    multi_engine("ELEMENTS", "MODEL", "models", "Physical models", 78, multi_engine_detail::kElements),
    multi_engine("GRANULAR", "CLOUD", "clouds", "Granular", 94, multi_engine_detail::kGranular),
    multi_engine("STUDIO", "ENGINE", "engines", "Studio engines", 102, multi_engine_detail::kStudio),
    multi_engine("GRAVITY", "SCENE", "scenes", "Physics", kGravityFirstModel, multi_engine_detail::kGravity),
    multi_engine("SPECTRAL", "ENGINE", "engines", "Spectral (FFT)", kSpectralFirstModel, multi_engine_detail::kSpectral),
};
// An engine's line in its synth's table, or nullptr: the model is a synth of its own.
inline const MultiEngineItem* multi_engine_item(int model) {
    for (const MultiEngineSynth& s : kMultiEngineSynths)
        for (const MultiEngineItem& e : s)
            if (e.model == model) return &e;
    return nullptr;
}
// The multi-engine synth a model is an engine of, or nullptr.
inline const MultiEngineSynth* multi_engine_of(int model) {
    for (const MultiEngineSynth& s : kMultiEngineSynths)
        for (const MultiEngineItem& e : s)
            if (e.model == model) return &s;
    return nullptr;
}
// An engine's own name, without its family's prefix (P, B, R, E, G, S, SP); any other model's name as it is.
inline std::string engine_name(int model) {
    std::string n = model_name(model);
    const size_t space = n.find(' ');
    if (multi_engine_of(model) && space != std::string::npos && space <= 2) n.erase(0, space + 1);
    return n;
}

// The synths made of many engines (PLAITS, BRAIDS, RINGS, ELEMENTS, GRANULAR, STUDIO, GRAVITY, SPECTRAL) list once, under this
// name, not once per purpose group: their engines are picked inside the synth, by type (the purpose groups above).
inline const char* kMultiEngineGroupName = "MULTI-ENGINE";
inline const char* kMultiEngineInfo =
    "One synth, many engines: pick one inside it, by type.";
inline const char* kExtraSynthsInfo =
    "These synths stay out of the app's list until you add them: ADD TO APP on the synth's page here, or SETTINGS > "
    "EXTRA SYNTHS in TrackWerk. Songs that use one always play.";

}  // namespace studio
