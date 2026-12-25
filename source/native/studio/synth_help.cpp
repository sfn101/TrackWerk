// What each synth control does (synth_help.h). Plaits and Braids follow Mutable Instruments' manuals and engine
// sources (native/vendor/mutable); the others follow TrackWerk's own engines in native/studio.
#include "synth_help.h"
#include <cstring>
#include "synth.h"
#include "synth_controls.h"
#include "folder_synth.h"

namespace studio {
namespace {

// Plaits: HARMONICS, TIMBRE, MORPH (macros A, B, C), then what its second (AUX) output is.
const char* const kPlaits[24][4] = {
    {"Resonance of the filter, and its slope: steep (24 dB) at the bottom, gentle (12 dB) at the top.",
     "The filter's cutoff: dark at the bottom, open at the top.",
     "The wave going into the filter, and the sub-oscillator's level.",
     "the same oscillator through a 12 dB high-pass filter"},
    {"The ratio of the distorting oscillator: whole numbers give harmonic tones, in between gives clangy ones.",
     "How much the wave is phase-distorted: from a plain sine to bright, buzzy shapes.",
     "The distortion's asymmetry, like a pulse width: changes the colour of the tone.",
     "the free-running version (phase modulation instead of phase distortion)"},
    {"Picks one of the bank's 32 six-operator FM patches (DX7 sounds).",
     "Brightness: the level of the modulating operators, so the amount of FM.",
     "Stretches the patch's envelopes and modulation: short and plucky to slow and evolving.",
     "the same sound"},
    {"Picks one of the bank's 32 six-operator FM patches (DX7 sounds).",
     "Brightness: the level of the modulating operators, so the amount of FM.",
     "Stretches the patch's envelopes and modulation: short and plucky to slow and evolving.",
     "the same sound"},
    {"Picks one of the bank's 32 six-operator FM patches (DX7 sounds).",
     "Brightness: the level of the modulating operators, so the amount of FM.",
     "Stretches the patch's envelopes and modulation: short and plucky to slow and evolving.",
     "the same sound"},
    {"Picks the terrain: the 3D surface whose height becomes the wave.",
     "The radius of the circle the oscillator traces on the terrain: small is soft, large is rich.",
     "Moves the circle across the terrain, changing which part of the surface is played.",
     "the terrain's height used as phase distortion"},
    {"Picks the chord the string machine plays from each note. A chord command replaces it.",
     "The ensemble and filter: from a dry, dark tone to a wide, chorused string sound.",
     "Registration: which octaves and waves sound, from organ-like to string-like.",
     "voices 2 and 4 (the main output plays 1 and 3)"},
    {"Picks the chord, played as fast arpeggios, the 8-bit way. A chord command replaces it.",
     "The arpeggio type, or the chord's inversion.",
     "The pulse width and sync of the four square waves.",
     "an NES-style triangle wave"},
    {"Detune between the two oscillators: thick and beating as it rises.",
     "Variable square: from a narrow pulse to a full square, then into hard-sync sweeps.",
     "Variable saw: from a triangle to a saw with a widening notch, then hard sync.",
     "the two hard-synced oscillators summed"},
    {"Picks the waveshaper's curve, from smooth to complex.",
     "Wavefolding: folds the wave back on itself for brighter, metallic overtones.",
     "The wave's asymmetry before folding: changes which overtones appear.",
     "a variant with another shaping curve"},
    {"The ratio between the two FM operators: whole numbers sound harmonic, others bell-like.",
     "FM index: how strongly one operator modulates the other, from pure to bright.",
     "Feedback: past the middle the modulator feeds back on itself (raspy), before it the carrier does.",
     "a sub-oscillator an octave down"},
    {"The ratio between the two formants: changes the vowel-like character.",
     "The formant's frequency: sweeps like a resonant filter.",
     "The formant's width and shape: narrow and nasal to wide and soft.",
     "filtered waveforms simulated with windowed sine waves"},
    {"How many bumps there are in the spectrum: one peak or many.",
     "Which harmonic is the loudest: sweeps the brightness like a filter.",
     "The bumps' shape: wide and flat (organ-like) to narrow and peaked.",
     "only the harmonics of an organ's drawbars"},
    {"Picks the wavetable bank: four smooth banks, then the same four again without smoothing.",
     "Moves along the table's rows (the X axis).",
     "Moves along the table's columns (the Y axis).",
     "a low-fi 5-bit version"},
    {"Picks the chord type played from each note. A chord command replaces it.",
     "The chord's inversion and transposition: which notes are on top.",
     "The waveform: from raw shapes to string-machine-like, then a scan through wavetables.",
     "the chord's root alone"},
    {"Picks the speech method: formant filter, SAM-style robot, vowels, then banks of spoken words.",
     "The species: shifts the formants from a deep voice to a chipmunk-like one.",
     "Picks the phoneme or the part of the word that is spoken.",
     "the raw vocal cords, unfiltered"},
    {"How far the swarm's eight saws are spread in pitch.",
     "The density of the grains: sparse clicks to a continuous cloud.",
     "The length and overlap of the grains.",
     "the same swarm made of sine waves"},
    {"The filter's type: low-pass at the bottom, band-pass in the middle, high-pass at the top.",
     "The noise's clock: low is a rumble, high is hiss.",
     "The filter's resonance: from plain noise to a whistling tone.",
     "noise through two band-pass filters"},
    {"How randomly the particles' pitches spread.",
     "The density of the particles: a few crackles to rain.",
     "The particles' filter: reverberating all-pass at the bottom, resonant band-pass at the top.",
     "the raw dust, unfiltered"},
    {"The string's material: plain, then inharmonic, metallic tones as it rises.",
     "The exciter's brightness, and how much dust (noise) excites the string.",
     "How long the string rings.",
     "the exciter alone"},
    {"The resonator's material: from wood to glass to metal, more inharmonic as it rises.",
     "The exciter's brightness: soft mallet to hard strike.",
     "How long the resonator rings.",
     "the exciter alone"},
    {"The attack's punch and the amount of overdrive.",
     "The kick's brightness.",
     "How long the kick rings.",
     "a different kick made from an FM triangle"},
    {"The balance between the drum's tone and the snare wires' noise.",
     "The balance between the drum's modes: its pitch character.",
     "How long the snare rings.",
     "a different snare: two FM sines with high-passed noise"},
    {"The balance between metallic tones and filtered noise.",
     "The high-pass filter: thick at the bottom, thin at the top.",
     "How long the hi-hat rings: closed to open.",
     "a different hi-hat: ring-modulated squares through a clean VCA"},
};

// Braids: TIMBRE and COLOR (macros A and B) for each of its 48 shapes.
const char* const kBraids[48][2] = {
    {"The width of the notch in the saw (the CS-80's saw).", "The notch's depth and polarity: phasing."},
    {"Morphs triangle, saw, square and pulse in turn.", "Tone: a low-pass filter, then a waveshaper's fuzz."},
    {"Dephasing of the saw, or the square's pulse width.", "Blends from saw to square."},
    {"Wavefolding: how far the wave folds back on itself.", "Blends sine to triangle before the fold."},
    {"Morphs from a sine to a buzzy comb of harmonics.", "Detunes the two waves against each other."},
    {"The square's pulse width.", "The sub-oscillator's level, one octave down then two."},
    {"The saw's shape.", "The sub-oscillator's level, one octave down then two."},
    {"The synced oscillator's pitch: sweeps the formant of hard sync.", "Mixes the master oscillator with the synced one."},
    {"The synced oscillator's pitch: sweeps the formant of hard sync.", "Mixes the master oscillator with the synced one."},
    {"The second saw's interval.", "The third saw's interval: from unison to chords. A chord command turns it off."},
    {"The second square's interval.", "The third square's interval: from unison to chords. A chord command turns it off."},
    {"The second triangle's interval.", "The third triangle's interval: from unison to chords. A chord command turns it off."},
    {"The second sine's interval.", "The third sine's interval: from unison to chords. A chord command turns it off."},
    {"The pitch of the first ring-modulating oscillator.", "The pitch of the second ring-modulating oscillator."},
    {"How far the seven saws are detuned: unison to a thick swarm.", "A high-pass filter on the swarm."},
    {"The comb filter's delay: its pitch.", "The comb's feedback: left negative (hollow), right positive (metallic)."},
    {"Bends the clock rate, like a circuit-bent toy.", "Converter and memory glitches."},
    {"The low-pass filter's cutoff.", "The wave going in: saw, square, then triangle."},
    {"The peaking filter's frequency.", "The wave going in: saw, square, then triangle."},
    {"The band-pass filter's frequency.", "The wave going in: saw, square, then triangle."},
    {"The high-pass filter's cutoff.", "The wave going in: saw, square, then triangle."},
    {"The first formant's frequency.", "The second formant's frequency."},
    {"Picks the vowel.", "Shifts the formants: deep voice to small voice."},
    {"Picks the vowel (FOF synthesis, a sung tone).", "Shifts the formants: deep voice to small voice."},
    {"Which harmonic is the loudest.", "How wide the band of harmonics is."},
    {"FM index: how strongly the modulator acts.", "The modulator's ratio to the note."},
    {"FM index: how strongly the modulator acts.", "The modulator's ratio; the modulator feeds back on itself."},
    {"FM index: how strongly the modulator acts.", "The modulator's ratio; its feedback turns chaotic."},
    {"Damping: how quickly the plucked string loses energy.", "Where the string is plucked: near the end is thin, the middle round."},
    {"The bow's pressure: smooth to scratchy.", "Where the bow touches the string."},
    {"The breath's pressure.", "The instrument's body: from flute-like to reed-like."},
    {"The air flow's pressure.", "The jet's shape: changes the flute's tone."},
    {"Damping: how long the bell rings.", "How inharmonic the bell is."},
    {"Damping: how long the drum rings.", "The drum's brightness."},
    {"How long the kick rings.", "The kick's tone."},
    {"The cymbal's band-pass cutoff.", "The balance between the square-wave drone and noise."},
    {"Tone: the balance of the drum's two modes.", "Snappy: how much noise from the wires."},
    {"Moves through the wavetable.", "Picks the wavetable bank."},
    {"Moves across the 2D map of waves (X).", "Moves across the 2D map of waves (Y)."},
    {"Moves along a line of waves.", "How it moves between waves: stepped, smoothed samples, fully smooth, or a lo-fi blend."},
    {"The waveform of the paraphonic voices.", "Picks the chord the four voices play. A chord command replaces it."},
    {"The filter's resonance (the note sets the cutoff).", "Crossfades from low-pass to high-pass."},
    {"The two resonant peaks' resonance.", "The distance between the two peaks."},
    {"How periodic the noise is: down to a two-sample loop, a tone.", "How many levels the noise steps between, 2 to 32."},
    {"The grains' density and overlap.", "How far the grains spread in pitch."},
    {"The particles' density and overlap.", "How far the decaying pings spread in pitch."},
    {"The bit rate of the data stream (QPSK, a modem-like warble).", "The 8-bit value sent on the carrier."},
    {"The hidden Braids easter egg (Morse code).", "Its tone."},
};

// Rings: STRUCTURE, BRIGHTNESS, DAMPING for each resonator (72 modal, 73 sympathetic strings, 74 modulated string,
// 75 FM voice, 76 quantized sympathetic strings, 77 string and reverb).
const char* const kRingsBright = "The high frequencies: wood and nylon at the bottom, glass and steel at the top.";
const char* const kRingsDamp = "How long it rings: from under a tenth of a second to about ten seconds.";
const char* const kRings[6][3] = {
    {"The ratios between the partials: from a plate to a bar to a string.", kRingsBright, kRingsDamp},
    {"The tuning between the sympathetic strings; it settles on octaves and fifths.", kRingsBright, kRingsDamp},
    {"How much the string is modulated and detuned: plain, then metallic and inharmonic.", kRingsBright, kRingsDamp},
    {"The FM ratio between the two operators: whole numbers harmonic, others bell-like.",
     "The FM index: how bright the FM voice is.", "How long the FM voice rings."},
    {"Picks the chord the sympathetic strings are tuned to. A chord command replaces it.", kRingsBright, kRingsDamp},
    {"The string's structure (its stiffness), ringing into a built-in reverb.", kRingsBright,
     "How long the string and its reverb ring."},
};

// The other built-in models' macros (models 78 up), by the names synth.cpp gives them.
struct Named { const char* name; const char* help; };
const Named kMacroNames[] = {
    {"Structure", "The resonator's structure: its material or tuning, from harmonic to inharmonic."},
    {"Brightness", "The high frequencies: wood and nylon at the bottom, glass and steel at the top."},
    {"Damping", "How long the sound rings: short at the bottom, long at the top."},
    {"Geometry", "The resonator's shape: plates, strings, bars and tubes, then bells and bowls."},
    {"Filter mode / Q", "The filter's type and its resonance."},
    {"Cutoff", "The filter's cutoff: dark to bright."},
    {"Source color", "The colour of the sound the grains are cut from."},
    {"Grain size", "How long each grain is: short clicks to long, smooth pieces."},
    {"Spread / density", "How many grains there are and how widely they spread."},
    {"Formant", "The formant's frequency: the vowel-like colour."},
    {"Pitch spread", "How far the pieces spread in pitch."},
    {"Partial spread", "How far the grains' partials spread."},
    {"Read position", "Where in the source the stutter reads."},
    {"Gap / spread", "The gap between repeats, and their spread."},
    {"Detune", "How far the voices are detuned: thicker as it rises."},
    {"Side level", "The level of the side voices around the centre one."},
    {"Sub level", "The level of the sub-oscillator."},
    {"Shape X", "Moves across the vector of waves (X)."},
    {"Shape Y", "Moves across the vector of waves (Y)."},
    {"Phase blend", "Blends the waves' phases."},
    {"Ratio", "The FM ratio: whole numbers harmonic, others bell-like."},
    {"Index", "The FM index: how strongly one oscillator modulates the other."},
    {"Feedback", "The modulator feeds back on itself: raspier as it rises."},
    {"Ring ratio 1", "The first ring modulator's pitch ratio."},
    {"Ring ratio 2", "The second ring modulator's pitch ratio."},
    {"Ring blend", "Blends the two ring modulators."},
    {"Rolloff", "How fast the harmonics fade: bright to soft."},
    {"Even harmonics", "The level of the even harmonics: hollow to full."},
    {"Phase warp", "Warps the harmonics' phases."},
    {"Decay", "How long the sound rings."},
    {"Dispersion", "Makes the string stiff: higher harmonics go sharp, like a piano."},
    {"Bow speed", "How fast the bow moves."},
    {"Friction", "The bow's friction: smooth to scratchy."},
    {"Formant 1", "The first formant's frequency."},
    {"Formant 2", "The second formant's frequency."},
    {"Upper formant", "The higher formants: the voice's size."},
    {"Sync ratio", "The synced oscillator's pitch: sweeps the hard-sync formant."},
    {"Wave blend", "Blends between the waves."},
    {"Pulse width", "The pulse's width: thin to hollow."},
    {"Fold amount", "How far the wave folds back on itself."},
    {"Symmetry", "The fold's symmetry: changes which overtones appear."},
    {"Glide rate", "How fast the octaves glide."},
    {"Octave spread", "How many octaves the voices spread across."},
    {"Root anchor", "How strongly the root note holds."},
    {"Gravity", "How strongly the balls fall: faster bounces."},
    {"Rebound", "How much energy each bounce keeps."},
    {"Orbit speed", "How fast the bodies orbit."},
    {"Eccentricity", "How stretched the orbits are."},
    {"Rain density", "How many drops fall."},
    {"Spectral comb", "A comb over the spectrum: hollow, phaser-like."},
    {"Stretch", "Stretches the partials: harmonic to bell-like."},
    {"Position", "Where in the frozen sound it plays."},
    {"Smear", "Smears the frozen spectrum over time."},
    {"Tilt", "Tilts the spectrum: darker or brighter."},
    {"Morph", "Morphs between the two spectral shapes."},
    {"Motion", "How much the spectrum moves."},
    {"Warp", "Warps the spectrum's frequencies."},
    {"Vowel", "Picks the vowel the choir sings."},
    {"Ensemble", "How many singers and how loose they are."},
    {"Breath", "The breath noise in the voices."},
    {"Colour", "The chip's wave colour."},
    {"Arp", "The chip-style arpeggio."},
    {"Resonance", "The filter's resonance."},
    {"Chorus", "The chorus: dry to wide."},
    {"Envelope", "Stretches the patch's envelopes."},
    {"Velocity", "How strongly the patch reacts as if played harder."},
    {"LFO rate", "The siren's LFO speed."},
    {"LFO depth", "How far the LFO moves the pitch."},
    {"Sweep", "The siren's pitch sweep."},
    {"Croak", "The croak's roughness."},
    {"Throat", "The throat's size: the formant."},
    {"Dip", "The pitch dip of each croak."},
    {"Mouth", "How open the mouth is."},
    {"Env mod", "How far the filter envelope opens the cutoff on each note."},
    {"Movement", "How much the detuned voices move."},
};

// Controls by name. Family-specific names are looked up first (control_help).
const Named kControlNames[] = {
    {"Output tone", "A low-pass on the synth's output: darker to the left, open at the right."},
    {"Drive", "Saturation on the synth's output: warmer and louder, then distorted."},
    {"Aux mix", "Blends in the engine's second output."},
    {"Accent", "How hard the note is played: louder and, through the low-pass gate, brighter."},
    {"LPG colour", "The low-pass gate's character: a plain volume fade at the left, a filter that closes with the volume at the right."},
    {"Bit depth", "Fewer bits: gritty, lo-fi steps in the wave."},
    {"Sample rate", "Holds each sample longer: aliasing and lo-fi grit as it drops."},
    {"Exciter position", "Where the resonator is struck or bowed: the middle sounds hollow, like a square wave."},
    {"Polyphony", "How many notes ring at once, each on its own resonator. More costs more CPU."},
    {"Chord", "The chord the resonator's strings are tuned to. A chord command replaces it."},
    {"Bow level", "How much the bow excites the resonator; more is also more pressure (brighter, noisier)."},
    {"Bow timbre", "The bow's material: smooth to granular."},
    {"Blow level", "How much breath excites the resonator."},
    {"Blow texture", "Flow: the air flow, a scan through colours of noise."},
    {"Blow timbre", "The breath noise's pitch and granulation rate."},
    {"Strike level", "How much the strike (mallet, plectrum, particles) excites the resonator."},
    {"Strike type", "What strikes: samples (hammers, sticks), then mallet and plectrum models, then bouncing particles."},
    {"Strike timbre", "The strike's brightness and speed."},
    {"Space", "Stereo spread at first, then past the middle the reverb's amount and length."},
    {"Exciter envelope", "Contour: the bow and breath envelope, from a short attack-decay to a sustained one, then a fast attack-release."},
    {"Excitation strength", "How strongly the exciters drive the resonator."},
    {"Modulation rate", "The speed of the resonator's modulation."},
    {"Modulation depth", "How far the resonator's modulation moves."},
    {"Reverb diffusion", "How dense the reverb is: echoes to a smooth wash."},
    {"Reverb tone", "The reverb's brightness."},
    {"Grain density", "How many grains play at once."},
    {"Grain level", "The grains' level against the source."},
    {"Source noise", "Noise mixed into the grains' source."},
    {"Pitch scale", "The scale the bounces' pitches snap to."},
    {"Source slot", "The sample slot the spectrum is frozen from."},
    {"Jitter", "Random movement in the frozen spectrum."},
    {"Shape A", "The first spectral shape."},
    {"Shape B", "The second spectral shape."},
    {"Partials", "How many partials make the sound: fewer is purer, more is richer."},
    {"Motion rate", "How fast the spectrum moves."},
    {"Even harmonics", "The level of the even harmonics: hollow to full."},
    {"Shimmer", "Shimmering movement in the partials."},
    {"Voice", "The voice type."},
    {"Singers", "How many singers make the choir."},
    {"Vibrato", "How far the pitch wavers."},
    {"Vibrato rate", "How fast the pitch wavers."},
    {"Chip", "The SID chip model: 6581 (gritty waves with a thump at each note, a rough filter that never quite closes and opens fast in the middle of Cutoff) or 8580 (clean, even filter)."},
    {"Filter", "The chip filter's type."},
    {"PWM", "Pulse-width modulation: the pulse's width moves over time."},
    {"Arp speed", "How fast a chord is arpeggiated (in frames, the chip-music way). A chord command steps at this speed too."},
    {"Bank", "The DX7 bank the voice comes from."},
    {"Squash", "Compression and saturation: punchier as it rises."},
    {"Sub", "The sub-oscillator's level."},
    {"Voices", "How many detuned voices: thicker as it rises."},
    {"Drift speed", "How fast the voices drift against each other."},
    {"Lyrics", "The words it sings, a syllable a note."},
    {"Croak", "The croak's roughness in the voice."},
    {"Glide", "How fast the pitch slides between notes."},
    {"Coda", "When the frog's ending sound comes."},
    {"Syllable", "Which syllable is sung: 0 sings the next one each note."},
    {"Pitch source", "Note: the note sets the pitch. Mic: the pitch the microphone hears."},
    {"Species", "The frog species: its call's character."},
    {"Pulses", "How many pulses each call has."},
    {"Croak depth", "How deep the croak is."},
    {"Chirp", "The chirp's amount."},
    {"Bubble", "The bubbly sound's amount."},
    {"LFO shape", "The LFO's shape: triangle, square and others."},
    {"Sweep time", "How long the siren's sweep takes."},
    {"Fine tune", "Fine pitch."},
    {"Ping", "A delay-like ping on each note."},
    {"Saw", "The saw wave's level."},
    {"Pulse", "The pulse wave's level."},
    {"Noise", "The noise's level."},
    {"HPF", "The high-pass filter: removes the low end."},
    {"Env amount", "How far the envelope opens the filter."},
    {"Env decay", "How fast the filter envelope falls."},
    {"Env sustain", "Where the filter envelope holds."},
    {"Vibrato", "Pitch vibrato from the LFO."},
    {"Key follow", "How far the filter follows the keyboard: brighter high notes."},
    {"Osc 2 detune", "The second oscillator's detune."},
    {"Osc 1 level", "The first oscillator's level."},
    {"Osc 1 ratio", "The first oscillator's frequency ratio."},
    {"Osc 1 FM index", "How strongly the first oscillator is frequency-modulated."},
    {"Osc 2 level", "The second oscillator's level."},
    {"Osc 2 ratio", "The second oscillator's frequency ratio."},
    {"Osc 2 FM index", "How strongly the second oscillator is frequency-modulated."},
    {"Spatial position", "Where the sound sits in the stereo space."},
    {"Envelope shape", "The envelope's shape over the note."},
    {"Filter separation", "The distance between the two filters."},
    // Hidden knobs (synth.cpp's table)
    {"Env to FM", "How far the engine's own envelope moves its pitch (FM) on each note: left down, right up."},
    {"Env to timbre", "How far the engine's own envelope moves the timbre on each note: left down, right up."},
    {"Env to morph", "How far the engine's own envelope moves the morph on each note: left down, right up."},
    {"DX gate", "Pluck: each note is a short trigger and the patch plays its envelopes through. Held: the note holds until the key is let go, then the patch releases."},
    {"Trigger", "Sustain: the note holds at full level (as before). Pluck: every note strikes the low-pass gate, so Decay and LPG colour shape it, as on the module with its trigger patched (Accent then rests)."},
    {"Filter attack", "How long the filter envelope takes to rise: 0 is instant."},
    {"Sweep depth", "How many octaves the filter envelope sweeps."},
    {"ADSR bug", "The real chip's bug: a note started too soon after the last one stays silent."},
    {"Release", "The chip's release: how long the note fades after the key is let go."},
    {"Sustain", "The chip's sustain level, 0 to 15."},
    {"Drift", "The module's DRFT setting, OFF to FULL: a slow, random pitch wander, like an analogue oscillator."},
    {"Signature", "The module's SIGN setting, OFF to FULL: the small per-unit imperfections that make each Braids sound its own."},
    {"Env attack", "The module's ATT setting, 0 to 15: how long its own envelope rises (0 is the fastest, under a millisecond)."},
    {"Env decay", "The module's DEC setting, 0 to 15: how long its own envelope falls (7 is the module's default)."},
    {"Env to color", "The module's COL setting, 0 to 15: how far its envelope moves Color on each note."},
    {"Env to pitch", "The module's FM setting, 0 to 15: how far its envelope bends the pitch up on each note."},
    {"Ping length", "How long the ping rings."},
    {"Strike decay", "How long each bounce or strike rings."},
};

const char* find(const Named* table, size_t n, const char* name) {
    for (size_t i = 0; i < n; ++i)
        if (std::strcmp(table[i].name, name) == 0) return table[i].help;
    return "";
}
template <size_t N> const char* find(const Named (&table)[N], const char* name) { return find(table, N, name); }

}  // namespace

std::string synth_macro_help(int model, int index) {
    if (const FolderSynthInfo* f = model >= kFirstFolderModel ? folder_synth(model) : nullptr; f && f->velocityMacro == index)
        return "How hard every note strikes, times the note's own velocity (the V column). The patch's own velocity response "
               "shapes its tone and level, as on the hardware: full is played 1:1.";
    if (index < 0 || index >= macro_count(model) || model >= kFirstFolderModel) return "";
    if (model < 24) return kPlaits[model][index];
    if (model < 72) return kBraids[model - 24][index];
    if (model < 78) return kRings[model - 72][index];
    return find(kMacroNames, macro_name(model, index));
}

std::string synth_control_help(int model, int slot) {
    if (model < 0 || model >= kFirstFolderModel) return "";
    std::string name;
    for (int i = 0; i < synth_control_count(model); ++i) {
        const SynthControl c = synth_control(model, i);
        if (c.slot == slot) { name = c.name; break; }
    }
    if (name.empty()) return "";
    // Names that mean something else in some families.
    if (const FolderSynthInfo* f = folder_synth(model); f && f->rom) {   // PICO D5, PICO M1: the user's banks
        if (name == "Bank")
            return "Which bank of sounds: A is the factory dump (PND50-00.syx, M1preld.syx), then B, C... each SysEx dump "
                   "or D-50 card image LOAD ROMS added, in the order they came. Banks are only ever added. A song asking for a bank that isn't "
                   "loaded plays bank A. PICO M1 also reads the M1's cards: a program card (MPC) is a bank, and its sound card "
                   "(MSC) plays with it. (no card) means the bank uses card sounds and that card isn't loaded.";
        if (name == "Patch" || name == "Program")
            return "Picks a sound of the bank, by its number and its name as on the hardware's display (11 Fantasia, 00 Universe).";
    }
    if (model < 24 && name == "Decay") return "How long the low-pass gate takes to close after each pluck (with Trigger on Pluck).";
    if (model >= 72 && model < 78 && name == "Aux mix") return "Blends the odd output with the even one: odd and even partials, or odd and even strings.";
    if (model < 24 && name == "Aux mix") return std::string("Blends in the engine's second output: ") + kPlaits[model][3] + ".";
    if (model >= 24 && model < 72 && name == "Env to timbre") return "The module's TIM setting, 0 to 15: how far its envelope moves Timbre on each note.";
    if (model == kSidChipModel && name == "Attack") return "The chip's attack: how long the note takes to reach full level.";
    if (model == kSidChipModel && name == "Decay") return "The chip's decay: how long it falls to the sustain level.";
    if (model == kSidChipModel && name == "Wave") return "The chip's wave: triangle, saw, pulse, noise or their mixes.";
    if (model == kSidChipModel && name == "Resonance") return "The chip filter's resonance.";
    if (model == kAcidBoxModel && name == "Wave") return "Saw or square, as on the classic bass box.";
    if (model == kAcidBoxModel && name == "Decay") return "How fast the filter envelope falls after each note.";
    if (model == kAcidBoxModel && name == "Accent") return "How much accent: louder notes with a sharper filter peak.";
    if (model == kDubSirenModel && name == "Wave") return "The siren's oscillator wave.";
    if (model == kDubSirenModel && name == "Cutoff") return "The filter's cutoff.";
    if (model == kFmSysexModel && name == "Voice") return "The voice in the bank (32 voices).";
    if (model == kFmSysexModel && name == "Algorithm")
        return "The DX7's algorithm, 1 to 32: which operators modulate which, and which ones you hear. Patch plays the voice's own. The picture draws it. Picking another voice puts every operator control back to Patch.";
    if (model == kFmSysexModel && name == "Feedback")
        return "The looped operator's feedback, 0 to 7: more turns it from a sine towards a saw, then noise. Patch plays the voice's own.";
    if (model == kFmSysexModel && name.rfind("Op ", 0) == 0 && name.find("level") != std::string::npos)
        return "This operator's output level, 0 to 99 as on the DX7: on a carrier its loudness, on a modulator how bright it makes its carrier. Patch plays the voice's own.";
    if (model == kFmSysexModel && name.rfind("Op ", 0) == 0)
        return "Switches this operator off, as the DX7's operator buttons do: silent, and its modulation gone. The voice itself keeps its level.";
    if (model == kFormantChoirModel && name == "Voice") return "The voice type: bass, tenor, alto or soprano.";
    if (model == kSingFrogModel && name == "Voice") return "The singing frog's voice.";
    if (model >= 24 && model < 72 && name == "Output tone") return "A low-pass on the output, after the module: darker to the left.";
    return find(kControlNames, name.c_str());
}

}  // namespace studio
