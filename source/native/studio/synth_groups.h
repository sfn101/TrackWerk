// What each synth is for: the purpose groups the Synth Lab's list and the app's model picker share, a one-line
// label per synth, and the EXTRA SYNTHS the app does not offer (they stay in the code: songs that use one still play).
// GPL-3.0-or-later.
#pragma once
#include "synth.h"
#include "folder_synth.h"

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

struct SynthGroupEntry { unsigned char group; const char* label; };

namespace synth_groups_detail {
enum : unsigned char { K = kGroupKeys, ST = kGroupStringsPads, LD = kGroupSynthsLeads, BS = kGroupBass, PL = kGroupPluckedMallets,
                       VO = kGroupVoices, FM = kGroupFmDigital, CH = kGroupChips, DR = kGroupDrums, TX = kGroupTextures,
                       EX = kGroupExperimental, XT = kGroupExtra };
// The built-in models 0..127, in number order (synth.cpp's names).
inline const SynthGroupEntry kBuiltIn[kFirstFolderModel] = {
    {LD, "Filtered analog wave: leads and bass"},       // 0 P VCF
    {FM, "Casio CZ-style phase distortion"},            // 1 P PHASE DIST
    {XT, "DX7 patch bank inside Plaits"},               // 2 P DX BANK A
    {XT, "DX7 patch bank inside Plaits"},               // 3 P DX BANK B
    {XT, "DX7 patch bank inside Plaits"},               // 4 P DX BANK C
    {FM, "Wave terrain: moving digital tones"},         // 5 P WAVE TERRAIN
    {XT, "String-machine chords (Plaits)"},             // 6 P STRING MACHINE
    {CH, "Chip square chords and arpeggios"},           // 7 P CHIPTUNE
    {LD, "Two analog oscillators: leads, bass"},        // 8 P VIRTUAL ANALOG
    {FM, "Folded waves: bright, growling tones"},       // 9 P WAVESHAPER
    {XT, "Two-operator FM (Plaits)"},                   // 10 P FM
    {FM, "Grain formants: vocal digital buzz"},         // 11 P GRAINS
    {XT, "Additive partials (Plaits)"},                 // 12 P ADDITIVE
    {FM, "Wavetables: evolving digital tones"},         // 13 P WAVETABLE
    {ST, "Chord machine: organ and string chords"},     // 14 P CHORD
    {VO, "Speech synth: robot words, vowels"},          // 15 P SPEECH
    {XT, "Swarm of detuned saws (Plaits)"},             // 16 P SWARM
    {TX, "Filtered noise: wind, sweeps, hiss"},         // 17 P NOISE
    {XT, "Dust and particles (Plaits)"},                // 18 P PARTICLES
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
    {XT, "Vowel synthesis (Braids)"},                   // 46 B VOWEL
    {VO, "FOF vowels: sung ah, ee, oh"},                // 47 B VOWEL FOF
    {FM, "Additive harmonics: organ-like"},             // 48 B HARMONICS
    {FM, "Two-operator FM: bells, keys, bass"},         // 49 B FM
    {FM, "FM with feedback: gritty, brassy"},           // 50 B FEEDBACK FM
    {XT, "Chaotic feedback FM noise (Braids)"},         // 51 B CHAOTIC FEEDBACK FM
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
    {XT, "Wave line scanning (Braids)"},                // 63 B WAVE LINE
    {ST, "Paraphonic wavetable chords: pads"},          // 64 B WAVE PARAPHONIC
    {TX, "Resonant noise: wind and whoosh"},            // 65 B FILTERED NOISE
    {XT, "Two resonant noise peaks (Braids)"},          // 66 B TWIN PEAKS NOISE
    {TX, "Clocked noise: chip-like hiss, buzz"},        // 67 B CLOCKED NOISE
    {TX, "Grain cloud: shimmering textures"},           // 68 B GRANULAR CLOUD
    {TX, "Noise particles: rain, crackle"},             // 69 B PARTICLE NOISE
    {EX, "Modem-like digital data tones"},              // 70 B DIGITAL MODULATION
    {EX, "Braids' hidden easter-egg engine"},           // 71 B QUESTION MARK
    {PL, "Modal resonator: bells, marimba"},            // 72 R MODAL
    {PL, "Sympathetic strings: sitar-like"},            // 73 R SYMPATHETIC
    {PL, "Ringing string: plucks, harp"},               // 74 R STRING
    {XT, "FM resonator (Rings)"},                       // 75 R FM
    {XT, "Strings tuned to a scale (Rings)"},           // 76 R QUANT STRINGS
    {XT, "String with built-in reverb (Rings)"},        // 77 R STRING REVERB
    {PL, "Modal bars: struck or bowed"},                // 78 E MODAL
    {PL, "String: plucked or bowed"},                   // 79 E STRING
    {ST, "Chord-tuned strings: ringing pads"},          // 80 E CHORD
    {TX, "Dark drone: ominous resonance"},              // 81 E OMINOUS
    {TX, "Bowed metal plate: eerie drones"},            // 82 E BOWED PLATE
    {XT, "Blown metal plate (Elements)"},               // 83 E AIR PLATE
    {PL, "Mallet on a plate: vibes, bells"},            // 84 E MALLET PLATE
    {XT, "Bowed, blown and struck plate"},              // 85 E HYBRID PLATE
    {ST, "Bowed string: violin, cello lines"},          // 86 E BOWED STRING
    {XT, "Blown string (Elements)"},                    // 87 E AIR STRING
    {PL, "Plucked string: harp, koto"},                 // 88 E PLUCK STRING
    {XT, "Bowed, blown and struck string"},             // 89 E HYBRID STRING
    {ST, "Bowed chord: string section pads"},           // 90 E BOWED CHORD
    {XT, "Blown chord (Elements)"},                     // 91 E AIR CHORD
    {PL, "Struck chord: bright strums"},                // 92 E STRUCK CHORD
    {XT, "Bowed, blown and struck chord"},              // 93 E HYBRID CHORD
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
    {XT, "Bowed comb-filter string"},                   // 108 S BOWED COMB
    {XT, "Formant-filter vowels"},                      // 109 S FORMANT VOWEL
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
    {XT, "FM with DX7 voice banks you load"},           // 122 FM SYSEX
    {EX, "Dub siren: wails, sweeps, pings"},            // 123 DUB SIREN
    {XT, "A croaking frog: ri-bbit"},                   // 124 CROAKER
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
    {133, {XT, "Yamaha OPM arcade FM chip"}},                // YM2151
    {134, {CH, "PC sound card FM (Sound Blaster)"}},         // OPL3
    {135, {XT, "Yamaha OPLL (MSX) FM chip"}},                // OPLL
    {136, {CH, "Game Boy sound chip"}},                      // GAME BOY
    {137, {CH, "NES chip: pulses, triangle, noise"}},        // NES
    {138, {CH, "AY chip: ZX Spectrum, Atari ST"}},           // AY-3-8910
    {139, {CH, "SN76489: Master System, BBC Micro"}},        // SN76489
    {140, {DR, "Analog hand clap, drum-machine style"}},     // ANALOG CLAP
    {141, {DR, "Analog drum-machine percussion"}},           // ANALOG PERC
    {142, {EX, "Subharmonic undertones: Trautonium"}},       // UNDERTOW
    {143, {EX, "Scanned synthesis: a moving string"}},       // SCANNED
    {144, {XT, "Flock of phase-locked oscillators"}},        // PHASE FLOCK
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
    {167, {XT, "Roland JX-10 style analog poly"}},           // JX10
    {168, {K, "Hohner Clavinet: funky keys"}},               // CLAVINET
    {169, {VO, "Chanting monks: FOF choir"}},                // MONK
    {170, {XT, "Warps cross-modulation voice"}},             // MME
    {171, {K, "Mellotron tapes: strings, flutes, choir"}},   // MELLOTRON
    {172, {XT, "Roland D-50 copy: 80s pads and bells"}},     // D500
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
inline bool synth_is_extra(int model) { return synth_group(model) == kGroupExtra; }
// One plain line: what the synth is and what it is for. nullptr: none.
inline const char* synth_label(int model) { const SynthGroupEntry* e = synth_group_entry(model); return e ? e->label : nullptr; }
// The synths made of many engines (PLAITS, BRAIDS, RINGS, ELEMENTS, GRANULAR, STUDIO, GRAVITY, SPECTRAL) list once, under this
// name, not once per purpose group: their engines are picked inside the synth, by type (the purpose groups above).
inline const char* kMultiEngineGroupName = "MULTI-ENGINE";
inline const char* kMultiEngineInfo =
    "One synth, many engines: pick the engine inside the synth, sorted by type (leads, bass, keys...).";
inline const char* kExtraSynthsInfo =
    "These synths are kept in the Lab, not in the app: they overlap others or are niche. Songs that use one still "
    "play. A step to add one to the app is planned (not built yet).";

}  // namespace studio
