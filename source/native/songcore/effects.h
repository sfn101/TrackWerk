#ifndef POCKETTRACKER_SONGCORE_EFFECTS_H
#define POCKETTRACKER_SONGCORE_EFFECTS_H

// The FX_* codes and `resolve_step_params`, which folds a step's three FX slots into one bundle,
// last-wins from slot 1 to 3. CHA/RND/RNL rewrite the step before it (scheduler); ARP and TIC are
// track state.

#include <cstdint>
#include <optional>
#include <string>
#include "model.h"
#include "../studio/granular_step.h"

namespace songcore {

// ─── Effect codes ─────────────────────────────────────────────────────────────────────────────────
// ⚠️ A code is a saved cell's identity: never renumber or reuse one.
constexpr int FX_NONE     = 0x00;
constexpr int FX_ARC      = 0x03;  // Cxx  arpeggio config (mode/speed)
constexpr int FX_CHA      = 0x04;  // CHA  chance: x = nearest filled neighbour left (or the note), y = right
constexpr int FX_LAT      = 0x05;  // LAT  latency (delay row trigger by xx ticks)
constexpr int FX_GRV      = 0x07;  // GRV  assign groove table
constexpr int FX_HOP      = 0x08;  // Hxx  hop (FF = stop track)
constexpr int FX_TIC      = 0x09;  // Txx  table tick rate (resolved elsewhere)
constexpr int FX_ARPEGGIO = 0x0A;  // Axx  arpeggio (applied from track state)
constexpr int FX_KILL     = 0x0B;  // K00  kill sample
constexpr int FX_OFFSET   = 0x0F;  // Oxx  sample start point
constexpr int FX_RND      = 0x10;  // RND  randomize previous FX column
constexpr int FX_RNL      = 0x11;  // RNL  randomize FX column to the left
constexpr int FX_REPEAT   = 0x12;  // Rxy  retrigger
constexpr int FX_TBL      = 0x14;  // TBL  set table for this instrument
constexpr int FX_THO      = 0x15;  // THO  table hop
constexpr int FX_VOLUME   = 0x16;  // Vxx  volume automation
constexpr int FX_PSL      = 0x19;  // PSL  pitch slide (portamento)
constexpr int FX_PBN      = 0x1A;  // PBN  pitch bend
constexpr int FX_PVB      = 0x1B;  // PVB  vibrato
constexpr int FX_PVX      = 0x1C;  // PVX  extreme vibrato
constexpr int FX_PIT      = 0x1D;  // PIT  pitch offset (signed semitones)
constexpr int FX_SLI      = 0x1E;  // SLI  slice index override
constexpr int FX_PAN      = 0x1F;  // PAN  per-note pan
constexpr int FX_RSEND    = 0x20;  // REV  per-note reverb send
constexpr int FX_DSEND    = 0x21;  // DEL  per-note delay send
constexpr int FX_BCK      = 0x22;  // BCK  playback direction
constexpr int FX_EQN      = 0x23;  // EQN  per-note EQ preset slot
constexpr int FX_EQM      = 0x24;  // EQM  master/mixer EQ preset slot

// ─── The MIDI commands ────────────────────────────────────────────────────────────────────────────
// A CC slot is named by letter; the consumer resolves it to the instrument's controller (event.h
// `CC_SLOT_A`), since an FX-only step's instrument column is not the sounding instrument.
constexpr int FX_MPG      = 0x25;  // MPG  MIDI program change (00-7F)
constexpr int FX_MPB      = 0x26;  // MPB  MIDI pitch bend, absolute (00-FF, 80 = centre)
constexpr int FX_CCA      = 0x27;  // CCA  instrument CC slot A
constexpr int FX_CCB      = 0x28;  // CCB  instrument CC slot B
constexpr int FX_CCC      = 0x29;  // CCC  instrument CC slot C
constexpr int FX_CCD      = 0x2A;  // CCD  instrument CC slot D

// ─── The mixer faders, as effects ─────────────────────────────────────────────────────────────────
// ⚠️ VTR REPLACES the fader (the screen keeps the authored value); `SongcoreHost::stop()` restores it.
constexpr int FX_VTR      = 0x2B;  // VTR  this track's mixer fader (00-FF)
constexpr int FX_VMV      = 0x2C;  // VMV  the master fader (00-FF), global

// ─── The automation pair (automation.h) ───────────────────────────────────────────────────────────
// AUS ramps the effect to its LEFT; AUF carries the destination. Not resolved below — resolution
// discards slot position.
constexpr int FX_AUS      = 0x2D;  // AUS  automation start: xx = curve (00 ease-in, 80 linear, FF ease-out)
constexpr int FX_AUF      = 0x2E;  // AUF  automation finish: xx = destination value

// ─── The instrument filter, per note ──────────────────────────────────────────────────────────────
// They move the instrument's filter and never turn one on. Gone at the next note-on.
constexpr int FX_CUT      = 0x2F;  // CUT  filter cutoff  (00-FF)
constexpr int FX_RES      = 0x30;  // RES  filter resonance (00-FF)

// ─── The scale commands ───────────────────────────────────────────────────────────────────────────
// High nibble = key (0 = C … 11 = B), low = scale slot; capped at 0xBF. Track state, never saved.
constexpr int FX_SCA      = 0x31;  // SCA  this track's scale: x = key, y = slot
constexpr int FX_SCG      = 0x32;  // SCG  every track's scale, same byte layout

// ─── The filter, switched ON from a cell: type AND cutoff ─────────────────────────────────────────
// ⚠️ Both ride ONE bus record (CC id = type, value = cutoff): split, they could land a block apart and
// click at the head of every sweep.
constexpr int FX_LPF      = 0x33;  // LPF  low-pass ON at this cutoff  (00-FF)
constexpr int FX_HPF      = 0x34;  // HPF  high-pass ON at this cutoff (00-FF)
constexpr int FX_BPF      = 0x35;  // BPF  band-pass ON at this cutoff (00-FF)

/** The FilterModule type an LPF/HPF/BPF cell turns on (1 lp | 2 hp | 3 bp), or 0 for anything else. */
inline constexpr int fx_filter_mode(int code) {
    return code == FX_LPF ? 1 : code == FX_HPF ? 2 : code == FX_BPF ? 3 : 0;
}

// ─── The two dirt commands: on the sounding note, reset at the next ───────────────────────────────
// ⚠️ 0x36 is retired and must never be reused.
constexpr int FX_DRV      = 0x37;  // DRV  overdrive amount (00 = clean, FF = heavy)

// One cell, two 4-bit values: left digit crushes bits, right one downsamples.
// ⚠️ Not rampable (automation.h): interpolating the byte wraps the right digit sixteen times.
constexpr int FX_CRU      = 0x38;  // CRU  xy: x = bits crushed (0-F), y = downsample (0-F)

/** The two halves of a CRU byte: bits to crush, and the downsample factor. Both 0 = clean. */
inline constexpr int crush_cmd_bits(int value)       { return (value >> 4) & 0x0F; }
inline constexpr int crush_cmd_downsample(int value) { return value & 0x0F; }

// ─── Fine tune: a semitone either way in 256 steps, on the sounding note ─────────────────────────
constexpr int FX_FIN      = 0x39;  // FIN  fine tune (00 = a semitone flat, 80 = in tune, FF = sharp)

/** A FIN byte in semitones. The engine has its own copy; engine_consumer.h holds them equal. */
inline constexpr float fine_tune_semitones(int value) { return (value - 128) / 128.0f; }

// ─── How far a step follows the chain and project transposes ──────────────────────────────────────
// A signed multiplier: 01 normal, 02 double, 00 immune, FF mirrored. Phrase only.
constexpr int FX_TSX      = 0x3A;  // TSX  transpose multiplier (00 immune, 01 normal, FF mirrored)

// ─── The loop window, slid by signed sixteenths of its own length (`10` = one loop) ──────────────
// ⚠️ Cumulative; the engine keeps the total in SIXTEENTHS, since summing rounded offsets would drift.
// Stops at the sample's ends; resets on every new note.
constexpr int FX_LPO      = 0x3B;  // LPO  slide the loop window, signed sixteenths of its own length

/** A LPO byte to signed sixteenths of a loop length: 00-7F forward, 80-FF back. */
inline constexpr int loop_slide_sixteenths(int value) { return (value & 0xFF) < 0x80 ? (value & 0xFF)
                                                                                     : (value & 0xFF) - 256; }

// INS xx: this step's note plays instrument `xx` instead of its I column. Applied after CHA/RND/RNL,
// so they can pick the instrument. Phrase only, and only on a step with a note.
constexpr int FX_INS      = 0x3C;  // INS  play this note on instrument xx

// ─── The delay's echo time, always on the free 0-2 s scale ───────────────────────────────────────
// ⚠️ Replaces the screen's TIME until STOP, like VTR (`MixerHeld`, `SongcoreHost::stop()`).
constexpr int FX_TIM      = 0x3D;  // TIM  delay echo time, free scale (00-FF = 0-2 s), global

// ─── A row for some passes only ───────────────────────────────────────────────────────────────────
// NTH xy: the row plays on pass x of every y entries of its phrase (y = 0: on pass x only); 00 always.
constexpr int FX_NTH      = 0x3E;

inline constexpr bool nth_plays(int value, int pass) {
    const int x = (value >> 4) & 0x0F, y = value & 0x0F;
    if (x == 0 && y == 0) return true;
    if (y == 0) return pass == x;
    return (pass - 1) % y + 1 == x;
}
/** True when no pass can hold the row back: `00`, or one of every one. */
inline constexpr bool nth_always(int value) { return (value & 0xFF) == 0x00 || (value & 0xFF) == 0x11; }

// CHD xy: the note sounds as a chord — x the chord, y how its notes are laid out (chords.h). On a
// phrase row with a note, or a table row in a column that steps once per note; ARP and RPT repeat it.
constexpr int FX_CHD      = 0x3F;
// CH2, CH3, CH4 xy: the same for chord banks 2-4 (x = chord 16b + x of the song's 64).
constexpr int FX_CH2      = 0x80;
constexpr int FX_CH3      = 0x81;
constexpr int FX_CH4      = 0x82;

// Which chord bank a command reads: 0 for CHD, 1-3 for CH2-CH4, -1 for anything else.
inline constexpr int chord_bank_of(int code) {
    return code == FX_CHD ? 0 : code == FX_CH2 ? 1 : code == FX_CH3 ? 2 : code == FX_CH4 ? 3 : -1;
}
inline constexpr bool is_chord_fx(int code) { return chord_bank_of(code) >= 0; }
// The chord reference (chords.h) a CHD-family cell names: bank in bits 8-9, the byte below.
inline constexpr int chord_ref(int code, int value) { return (chord_bank_of(code) << 8) | (value & 0xFF); }
// The command that plays bank `bank` (0-3).
inline constexpr int chord_fx_for_bank(int bank) {
    return bank == 1 ? FX_CH2 : bank == 2 ? FX_CH3 : bank == 3 ? FX_CH4 : FX_CHD;
}

// PRB xx: the row plays with the chance xx/256 on each pass of its phrase; 00 and FF always. The draw is
// a fixed function of the row's place (`salt`: track, phrase and row) and the pass, never of a clock or
// a random stream, so a render, a second play-through and the MIDI export all hold back the same rows
// (and a different row or pass draws differently, so a 50 % row does not copy its neighbour).
constexpr int FX_PRB      = 0x40;

// LEG xx: the row's note does not restart the sound — the note still sounding on the track moves to
// its pitch, at once (00) or sliding over xx ticks. Nothing sounding, or another instrument: a plain
// note. Phrase only.
// ⚠️ 0x41 and 0x42 are kept free for PocketTracker's TMB and CLR.
constexpr int FX_LEG      = 0x43;

// TPO xx: the tempo of every track from this row on, in BPM (values under 20 play as 20); 00 goes back
// to the song's TEMPO. Read with GRV, before the row is timed, so CHA and RND do not act on it.
constexpr int FX_TPO      = 0x83;

// NNA xy (specs/new-note-action.md): x on the notes still ringing on this track: 0 leave, 1 cut, 2 release, 3 fade;
// y the new-note action of this row's note: 0 the instrument's, 1 CUT, 2 OFF, 3 FADE, 4 CONT. In a table, x only.
constexpr int FX_NNA      = 0x84;
inline constexpr int nna_tails(int value) { const int x = (value >> 4) & 0x0F; return x > 3 ? 0 : x; }
inline constexpr int nna_note(int value)  { const int y = value & 0x0F;        return y > 4 ? 0 : y; }

// The row, column and song commands (phrase_commands.h, scheduler.cpp). Phrase only. Signed: 80 = zero.
constexpr int FX_RNN      = 0xA1;  // RNN  xy: a random note within y of the row's; x 0 any, 1 scale, 2 octaves
constexpr int FX_RNS      = 0xA2;  // RNS  xy: a random slice, x to y
constexpr int FX_EUC      = 0xA3;  // EUC  xy: x hits spread over y+1 rows, looping; 00 ends it
constexpr int FX_REP      = 0xA4;  // REP  the command at left again on the rows below, its value moved by xx
constexpr int FX_RTO      = 0xA5;  // RTO  where the REP on this row stops
constexpr int FX_SPD      = 0xA6;  // SPD  this track's speed: 01 half, 02 normal, 04 double
constexpr int FX_GGR      = 0xA7;  // GGR  GRV on every track
constexpr int FX_SNG      = 0xA8;  // SNG  at the end of this phrase the song moves signed rows past the next one
// Phrase conditions: the row plays only if they pass (step_plays_on_pass).
constexpr int FX_FIL      = 0xC0;  // FIL  00 only while FILL is held, 01 never then
constexpr int FX_PRE      = 0xC1;  // PRE  00 if the track's last conditional row played, 01 if it did not
constexpr int FX_NXT      = 0xC2;  // NXT  xy: a note within x rows before or y after
constexpr int FX_FST      = 0xC3;  // 1ST  00 the first pass only, 01 never the first
inline constexpr bool is_condition(int code) { return code >= FX_FIL && code <= FX_FST; }
constexpr int FX_VSL      = 0xA0;  // VSL  the volume slides by a signed step every tic; 80 stops it
// The note commands: the engine's own work on the sounding voice (note_command in engine-voice-ops.h).
// Each one's CC id is its code.
constexpr int FX_EAT      = 0xAC;  // EAT-ERL  the volume envelope's attack, decay, sustain, release
constexpr int FX_EDC      = 0xAD;
constexpr int FX_ESU      = 0xAE;
constexpr int FX_ERL      = 0xAF;
constexpr int FX_MRT      = 0xB0;  // MRT  restart the MODs in a bit mask
constexpr int FX_MKL      = 0xB1;  // MKL  hold the MODs in a bit mask at zero until the next note
constexpr int FX_SEN      = 0xB2;  // SEN  the sample's end
constexpr int FX_SLP      = 0xB3;  // SLP  loop: 00 the instrument's, 01 one-shot, 02 loop, 03 ping-pong
constexpr int FX_M1A      = 0xB8;  // M1A-M8A  a signed offset on that MOD's AMT
constexpr int FX_M8A      = 0xBF;
constexpr int NOTE_CMD_FIRST = FX_EAT;
constexpr int NOTE_CMD_COUNT = FX_M8A - FX_EAT + 1;
inline constexpr bool is_note_cmd(int code) {
    return (code >= FX_EAT && code <= FX_SLP) || (code >= FX_M1A && code <= FX_M8A);
}

// The synth commands (specs/synth-control-commands.md): they move the track's synth without touching its instrument.
// MCA-MCC the macros, SLE the tics the next moves take, P01-P16 the first 16 knobs of its control list. RK1-RK4 move
// the main knob of each slot of the instrument's effects rack (specs/instrument-effects.md), for samples too.
constexpr int FX_RK1      = 0x85;
constexpr int FX_RK4      = 0x88;
constexpr int FX_MCA      = 0x89;
constexpr int FX_MCB      = 0x8A;
constexpr int FX_MCC      = 0x8B;
constexpr int FX_SLE      = 0x8C;
constexpr int FX_P01      = 0x90;
constexpr int FX_P16      = 0x9F;
constexpr int SYNTH_CMD_FIRST = FX_RK1;
constexpr int SYNTH_CMD_COUNT = FX_P16 - FX_RK1 + 1;
// TK1 / TK2 move a knob of slot 1 / 2 of the track's own rack, TK3 / TK4 the slot's MIX (specs/track-inserts.md).
constexpr int FX_TK1      = 0xC4;
constexpr int FX_TK4      = 0xC7;
inline constexpr bool is_track_cmd(int code) { return code >= FX_TK1 && code <= FX_TK4; }
inline constexpr bool is_rack_cmd(int code) { return code >= FX_RK1 && code <= FX_RK4; }
inline constexpr bool is_synth_cmd(int code) { return (code >= FX_RK1 && code <= FX_SLE) || (code >= FX_P01 && code <= FX_P16); }
// All of them as the engine numbers them: the synth commands from SYNTH_CMD_FIRST, then TK1-TK4.
constexpr int ENGINE_CMD_COUNT = SYNTH_CMD_COUNT + 4;
inline constexpr bool is_engine_cmd(int code) { return is_synth_cmd(code) || is_track_cmd(code); }
inline constexpr int engine_cmd_index(int code) { return is_track_cmd(code) ? SYNTH_CMD_COUNT + code - FX_TK1 : code - SYNTH_CMD_FIRST; }

inline constexpr bool prb_always(int value) { return (value & 0xFF) == 0x00 || (value & 0xFF) == 0xFF; }
inline constexpr uint32_t prb_hash(uint32_t salt, int pass) {
    uint32_t x = salt * 0x9E3779B1u + static_cast<uint32_t>(pass) * 0x85EBCA6Bu + 0x27D4EB2Fu;
    x ^= x >> 15; x *= 0x2C1B3C6Du; x ^= x >> 12; x *= 0x297A2D39u; x ^= x >> 15;
    return x;
}
inline constexpr bool prb_plays(int value, uint32_t salt, int pass) {
    return prb_always(value) || static_cast<int>(prb_hash(salt, pass) >> 24) < (value & 0xFF);
}
/** The identity a PRB draw is keyed on: which track, phrase and row. */
inline constexpr uint32_t prb_salt(int track, int phrase, int row) {
    return (static_cast<uint32_t>(track) + 1u) * 0x1000193u ^ (static_cast<uint32_t>(phrase) + 1u) * 0x2545F491u ^
           (static_cast<uint32_t>(row) + 1u) * 0x6C8E9CF5u;
}

/** What the conditions read besides the pass count. */
struct StepCond {
    const Phrase* phrase = nullptr;  // NXT counts its written notes, around `row`
    int   row  = 0;
    bool  fill = false;              // FIL
    bool* prev = nullptr;            // PRE: did the track's last conditional row play; updated here
};

/** NXT xy: a written note up to x rows before this one or y after. 00 passes. */
inline bool nxt_passes(int value, const Phrase* phrase, int row) {
    const int before = (value >> 4) & 0x0F, after = value & 0x0F;
    if (before == 0 && after == 0) return true;
    if (!phrase) return false;
    const int last = static_cast<int>(phrase->steps.size()) - 1;
    for (int i = row - before < 0 ? 0 : row - before; i <= row + after && i <= last; ++i)
        if (i != row && note_is_pitch(phrase->steps[static_cast<size_t>(i)].note)) return true;
    return false;
}

/** Every NTH, PRB and condition on the row must agree. */
inline bool step_plays_on_pass(const PhraseStep& s, int pass, uint32_t salt = 0, const StepCond& c = {}) {
    bool plays = true, conditional = false;
    for (int slot = 1; slot <= 3; ++slot) {
        const int type = step_fx_type(s, slot), value = step_fx_value(s, slot) & 0xFF;
        bool ok = true;
        if (type == FX_NTH) ok = nth_plays(value, pass);
        else if (type == FX_PRB) ok = prb_plays(value, salt ^ static_cast<uint32_t>(slot) * 0x68E31DA4u, pass);
        else if (type == FX_FIL) ok = c.fill == (value == 0);
        else if (type == FX_PRE) ok = (c.prev && *c.prev) == (value == 0);
        else if (type == FX_NXT) ok = nxt_passes(value, c.phrase, c.row);
        else if (type == FX_FST) ok = (pass == 1) == (value == 0);
        else continue;
        conditional = true;
        plays = plays && ok;
    }
    if (conditional && c.prev) *c.prev = plays;
    return plays;
}

// The instrument an INS cell on this step names, or -1. Rightmost wins.
inline int step_ins_instrument(const PhraseStep& s) {
    if (s.fx3Type == FX_INS) return s.fx3Value & 0xFF;
    if (s.fx2Type == FX_INS) return s.fx2Value & 0xFF;
    if (s.fx1Type == FX_INS) return s.fx1Value & 0xFF;
    return -1;
}

/** Slot index 0-3 for FX_CCA..FX_CCD, or -1 for any other effect code. */
inline int fx_cc_slot(int code) {
    return (code >= FX_CCA && code <= FX_CCD) ? code - FX_CCA : -1;
}

// Effect code → 3-letter display name, or "---". (RPT is FX_REPEAT; DEL/REV are the sends.)
inline std::string effect_name(int code) {
    if (studio::granular::step::isFx(code)) return studio::granular::step::command(code).name;
    if (code >= FX_P01 && code <= FX_P16) {
        const int n = code - FX_P01 + 1;
        return {'P', static_cast<char>('0' + n / 10), static_cast<char>('0' + n % 10)};
    }
    if (is_rack_cmd(code)) return {'R', 'K', static_cast<char>('1' + code - FX_RK1)};
    if (is_track_cmd(code)) return {'T', 'K', static_cast<char>('1' + code - FX_TK1)};
    switch (code) {
        case FX_MCA: return "MCA"; case FX_MCB: return "MCB"; case FX_MCC: return "MCC"; case FX_SLE: return "SLE";
        case FX_ARC: return "ARC"; case FX_CHA: return "CHA"; case FX_LAT: return "LAT";
        case FX_GRV: return "GRV"; case FX_HOP: return "HOP"; case FX_TIC: return "TIC";
        case FX_ARPEGGIO: return "ARP"; case FX_KILL: return "KIL"; case FX_OFFSET: return "OFF";
        case FX_RND: return "RND"; case FX_RNL: return "RNL"; case FX_REPEAT: return "RPT";
        case FX_TBL: return "TBL"; case FX_THO: return "THO"; case FX_VOLUME: return "VOL";
        case FX_PSL: return "PSL"; case FX_PBN: return "PBN"; case FX_PVB: return "PVB";
        case FX_PVX: return "PVX"; case FX_PIT: return "PIT"; case FX_SLI: return "SLI";
        case FX_PAN: return "PAN"; case FX_RSEND: return "REV"; case FX_DSEND: return "DEL";
        case FX_BCK: return "BCK"; case FX_EQN: return "EQN"; case FX_EQM: return "EQM";
        case FX_CUT: return "CUT"; case FX_RES: return "RES";
        case FX_LPF: return "LPF"; case FX_HPF: return "HPF"; case FX_BPF: return "BPF";
        case FX_DRV: return "DRV"; case FX_CRU: return "CRU";
        case FX_FIN: return "FIN"; case FX_TSX: return "TSX"; case FX_LPO: return "LPO";
        case FX_INS: return "INS"; case FX_TIM: return "TIM"; case FX_NTH: return "NTH"; case FX_PRB: return "PRB";
        case FX_CHD: return "CHD"; case FX_CH2: return "CH2"; case FX_CH3: return "CH3"; case FX_CH4: return "CH4";
        case FX_LEG: return "LEG"; case FX_TPO: return "TPO"; case FX_NNA: return "NNA";
        case FX_RNN: return "RNN"; case FX_RNS: return "RNS"; case FX_EUC: return "EUC"; case FX_REP: return "REP";
        case FX_RTO: return "RTO"; case FX_SPD: return "SPD"; case FX_GGR: return "GGR"; case FX_SNG: return "SNG";
        case FX_VSL: return "VSL";
        case FX_FIL: return "FIL"; case FX_PRE: return "PRE"; case FX_NXT: return "NXT"; case FX_FST: return "1ST";
        case FX_EAT: return "EAT"; case FX_EDC: return "EDC"; case FX_ESU: return "ESU"; case FX_ERL: return "ERL";
        case FX_MRT: return "MRT"; case FX_MKL: return "MKL"; case FX_SEN: return "SEN"; case FX_SLP: return "SLP";
        case 0xB8: return "M1A"; case 0xB9: return "M2A"; case 0xBA: return "M3A"; case 0xBB: return "M4A";
        case 0xBC: return "M5A"; case 0xBD: return "M6A"; case 0xBE: return "M7A"; case 0xBF: return "M8A";
        case FX_VTR: return "VTR"; case FX_VMV: return "VMV";
        case FX_SCA: return "SCA"; case FX_SCG: return "SCG";
        case FX_AUS: return "AUS"; case FX_AUF: return "AUF";
        case FX_MPG: return "MPG"; case FX_MPB: return "MPB";
        case FX_CCA: return "CCA"; case FX_CCB: return "CCB";
        case FX_CCC: return "CCC"; case FX_CCD: return "CCD";
        default: return "---";
    }
}

// Max parameter byte: pool refs and MPG 0x7F, SCA/SCG 0xBF, the rest 0xFF.
inline constexpr int effect_value_max(int effect_type) {
    if (studio::granular::step::isFx(effect_type))
        return studio::granular::step::command(effect_type).maxByte;
    if (effect_type == FX_SCA || effect_type == FX_SCG) return 0xBF;
    if (effect_type == FX_FIL || effect_type == FX_PRE || effect_type == FX_FST) return 1;
    return (effect_type == FX_TBL || effect_type == FX_GRV || effect_type == FX_GGR ||
            effect_type == FX_EQN || effect_type == FX_EQM ||
            effect_type == FX_MPG || effect_type == FX_INS) ? 127 : 255;
}

/** The two halves of an SCA/SCG byte. The key is clamped because a hand-written file can hold one the
 *  editor refuses; four bits is exactly the slot pool. */
inline constexpr int scale_cmd_key(int value) { return ((value >> 4) & 0x0F) > 11 ? 11 : ((value >> 4) & 0x0F); }
inline constexpr int scale_cmd_slot(int value) { return value & 0x0F; }

// The FX column's cycle order and the picker's reading order. A `.twx` stores the CODE, so re-ordering
// changes no saved cell — but it moves the picker, the input tests and the hidden tails below.
inline constexpr int EFFECT_TYPES[] = {
    FX_NONE, FX_ARC, FX_CHA, FX_LAT, FX_GRV, FX_HOP, FX_TIC, FX_ARPEGGIO, FX_KILL, FX_OFFSET,
    FX_RND, FX_RNL, FX_REPEAT, FX_TBL, FX_THO, FX_VOLUME,
    FX_PSL, FX_PBN, FX_PVB, FX_PVX, FX_PIT, FX_SLI,
    FX_PAN, FX_BCK, FX_RSEND, FX_DSEND, FX_EQN, FX_EQM,
    // Mixer faders
    FX_VTR, FX_VMV,
    // The automation pair
    FX_AUS, FX_AUF,
    // ⚠️ From here on, entries are APPENDED, not placed by subject: inserting would renumber the
    // indices the recorded EDIT test cases carry, and those have no independent author left.
    FX_CUT, FX_RES,
    FX_SCA, FX_SCG,
    FX_LPF, FX_HPF, FX_BPF,
    FX_DRV, FX_CRU,
    FX_FIN,
    FX_TSX,
    // INS, TIM, NTH and CHD sit above LPO because the tail is what a release build trims.
    FX_INS,
    FX_TIM,
    FX_NTH,
    FX_CHD,
    FX_PRB,
    FX_CH2, FX_CH3, FX_CH4,
    FX_LEG,
    FX_TPO, FX_NNA,
    FX_RNN, FX_RNS, FX_EUC, FX_REP, FX_RTO, FX_SPD, FX_GGR, FX_SNG,
    FX_VSL, FX_EAT, FX_EDC, FX_ESU, FX_ERL, FX_MRT, FX_MKL, FX_SEN, FX_SLP,
    FX_M1A, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, FX_M8A,
    FX_FIL, FX_PRE, FX_NXT, FX_FST,
    FX_MCA, FX_MCB, FX_MCC, FX_SLE,
    FX_P01, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, FX_P16,
    FX_RK1, 0x86, 0x87, FX_RK4,
    FX_TK1, 0xC5, 0xC6, FX_TK4,
    FX_LPO,
    // The MIDI commands — must stay the LAST six (asserted below)
    FX_MPG, FX_MPB, FX_CCA, FX_CCB, FX_CCC, FX_CCD,
};
inline constexpr int EFFECT_TYPE_COUNT = static_cast<int>(sizeof(EFFECT_TYPES) / sizeof(int));

inline constexpr bool granular_effect_ids_unused() {
    for (const int legacy : EFFECT_TYPES)
        if (studio::granular::step::isFx(legacy)) return false;
    return !studio::granular::step::isFx(0x36); // retired, not in the list
}
static_assert(granular_effect_ids_unused(), "a granular command collides with a legacy FX ID");

// ⚠️ A build without MIDI (platform_caps.h `midi`) shows only the first EFFECT_TYPE_COUNT_NO_MIDI
// entries. That is safe only because the six are a TAIL: every remaining index keeps its meaning.
inline constexpr int MIDI_EFFECT_COUNT         = 6;
inline constexpr int EFFECT_TYPE_COUNT_NO_MIDI = EFFECT_TYPE_COUNT - MIDI_EFFECT_COUNT;

static_assert(EFFECT_TYPES[EFFECT_TYPE_COUNT_NO_MIDI + 0] == FX_MPG &&
                  EFFECT_TYPES[EFFECT_TYPE_COUNT_NO_MIDI + 1] == FX_MPB &&
                  EFFECT_TYPES[EFFECT_TYPE_COUNT_NO_MIDI + 2] == FX_CCA &&
                  EFFECT_TYPES[EFFECT_TYPE_COUNT_NO_MIDI + 3] == FX_CCB &&
                  EFFECT_TYPES[EFFECT_TYPE_COUNT_NO_MIDI + 4] == FX_CCC &&
                  EFFECT_TYPES[EFFECT_TYPE_COUNT_NO_MIDI + 5] == FX_CCD,
              "the MIDI commands must stay the LAST six entries of EFFECT_TYPES — a build that hides "
              "them shortens the list, so anything after them would be hidden too");

// ⚠️ LPO is hidden from release builds the same way and must sit directly below the MIDI six: the
// trims nest.
inline constexpr int PREVIEW_EFFECT_COUNT     = 1;   // FX_LPO
inline constexpr int EFFECT_TYPE_COUNT_STABLE = EFFECT_TYPE_COUNT_NO_MIDI - PREVIEW_EFFECT_COUNT;

static_assert(EFFECT_TYPES[EFFECT_TYPE_COUNT_STABLE] == FX_LPO,
              "LPO must sit directly below the MIDI six — a build that hides it shortens the list, "
              "so an effect moved after it would be hidden too");

/** Index of `code` in EFFECT_TYPES, or 0 (FX_NONE) for an unknown effect. */
inline int effect_type_index(int code) {
    for (int i = 0; i < EFFECT_TYPE_COUNT; ++i)
        if (EFFECT_TYPES[i] == code) return i;
    return 0;
}

/** EFFECT_TYPES[i], or FX_NONE when out of range. */
inline int effect_type_at(int index) {
    return (index >= 0 && index < EFFECT_TYPE_COUNT) ? EFFECT_TYPES[index] : FX_NONE;
}

// The first row with a HOP that fires on every pass (no NTH or condition, no CHA that could gate it), or -1.
// A hint for the editor only: the phrase before can still HOP in below this row.
inline int phrase_certain_hop_row(const Phrase& phrase) {
    const auto unused = [](int type) { return type == FX_NONE || type == FX_NTH || is_condition(type); };
    for (int row = 0; row < static_cast<int>(phrase.steps.size()); ++row) {
        const PhraseStep step = as_played(phrase.steps[static_cast<size_t>(row)]);
        bool everyPass = true;
        for (int slot = 1; slot <= 3; ++slot)
            if ((step_fx_type(step, slot) == FX_NTH && !nth_always(step_fx_value(step, slot))) ||
                (is_condition(step_fx_type(step, slot)) &&
                 !(step_fx_type(step, slot) == FX_NXT && step_fx_value(step, slot) == 0))) everyPass = false;
        if (!everyPass) continue;
        for (int slot = 1; slot <= 3; ++slot) {
            if (step_fx_type(step, slot) != FX_HOP) continue;
            int left = slot - 1, right = slot + 1;
            while (left >= 1 && unused(step_fx_type(step, left))) --left;
            while (right <= 3 && unused(step_fx_type(step, right))) ++right;
            // The CHA to the right gates leftwards with its high nibble, the one to the left with its low.
            const bool gatedFromRight = right <= 3 && step_fx_type(step, right) == FX_CHA &&
                                        ((step_fx_value(step, right) >> 4) & 0x0F) != 0x0F;
            const bool gatedFromLeft  = left >= 1 && step_fx_type(step, left) == FX_CHA &&
                                        (step_fx_value(step, left) & 0x0F) != 0x0F;
            if (!gatedFromRight && !gatedFromLeft) return row;
        }
    }
    return -1;
}

// ─── Resolved bundle ──────────────────────────────────────────────────────────────────────────────
// An empty optional means "effect not present on this step".
struct ResolvedStepParams {
    int   startPoint    = -1;      // -1 = use instrument default
    float volume        = 1.0f;
    bool  volumeFromVxx = false;   // true when set by Vxx, not the step volume column
    std::optional<int64_t> killAtFrame;
    int   killOffsetTicks = 0;     // KIL xx: extra ticks between the KIL row and the actual stop
    std::optional<int> arcValue;          // ARC that sets the arpeggio
    std::optional<int> strumValue;        // ARC that strums the chord: the nearest CHD / ARP on its left is a CHD
    std::optional<int> repeatCount;
    std::optional<int> repeatVolRamp;
    std::optional<int> hopValue;
    std::optional<int> pslDuration;
    std::optional<int> pbnValue;
    std::optional<int> pvbValue;
    std::optional<int> pvxValue;
    std::optional<int> delayTicks;
    std::optional<int> tableOverride;
    std::optional<int> tableHopTarget;
    std::optional<int> grooveId;
    std::optional<int> pitSemitones;
    std::optional<int> sliIndex;
    std::optional<int> panValue;
    std::optional<int> reverbSendValue;
    std::optional<int> delaySendValue;
    std::optional<int> bckValue;
    std::optional<int> filterCutValue;    // CUT
    std::optional<int> filterResValue;    // RES
    // LPF / HPF / BPF: one optional for all three, so two on one step resolve last-wins like any
    // other pair instead of mixing one's type with the other's cutoff.
    std::optional<int> filterModeValue;   // LPF/HPF/BPF cutoff byte
    int filterModeType = 0;               // 1 lp | 2 hp | 3 bp; meaningless unless the above is set
    std::optional<int> driveValue;        // DRV
    std::optional<int> crushValue;        // CRU — both nibbles still packed, split at the engine
    std::optional<int> fineTuneValue;     // FIN — authored byte, turned into semitones at the engine
    std::optional<int> tsxMultiplier;     // TSX — already decoded to a signed multiplier
    std::optional<int> loopSlideValue;    // LPO — already decoded to signed sixteenths of a loop
    std::optional<int> chordValue;        // CHD — the authored byte (chords.h)
    std::optional<int> legatoTicks;       // LEG — how long the slide takes, 0 = at once
    std::optional<int> nnaValue;          // NNA, both nibbles still packed
    std::optional<int> volSlide;          // VSL — already signed, 0 = stop
    uint32_t noteCmds = 0;                // EAT-ERL, MRT, MKL, SEN, SLP, M1A-M8A: a bit per code from
    uint8_t  noteCmd[NOTE_CMD_COUNT] = {};   // NOTE_CMD_FIRST, and its byte
    uint32_t synthCmds = 0;               // RK1-RK4, MCA-MCC, SLE, P01-P16, TK1-TK4 by engine_cmd_index
    uint8_t  synthCmd[ENGINE_CMD_COUNT] = {};
    std::optional<int> eqnSlot;
    std::optional<int> eqmSlot;
    // SCA / SCG: the authored byte, split where it is applied so the key clamp lives in one place.
    std::optional<int> scaleTrackByte;   // SCA
    std::optional<int> scaleGlobalByte;  // SCG
    std::optional<int> trackVolValue;   // VTR (authored byte)
    std::optional<int> masterVolValue;  // VMV (authored byte)
    std::optional<int> delayTimeValue;  // TIM (authored byte, always the free 0-2 s scale)
    // `ccSlotValue[i]` is slot A..D's byte; the controller number is resolved consumer-side.
    std::optional<int> midiProgram;                    // MPG
    std::optional<int> midiBend;                       // MPB (authored byte, not the 14-bit value)
    std::optional<int> ccSlotValue[MIDI_CC_SLOTS];     // CCA-CCD
    studio::granular::step::Delta granular{};         // ordered Gxx operations; GCL is an operation
};

// On an instrument played over MIDI OUT, CHD and LEG on one row cannot both act — one bend moves every
// key on the channel — so the leftmost acts. The slot (1-3) of the one that does nothing, or 0.
inline int chord_legato_inert_slot(const PhraseStep& step) {
    int chord = 0, legato = 0;
    for (int slot = 3; slot >= 1; --slot) {
        if (is_chord_fx(step_fx_type(step, slot))) chord = slot;
        if (step_fx_type(step, slot) == FX_LEG) legato = slot;
    }
    if (chord == 0 || legato == 0) return 0;
    return chord < legato ? legato : chord;
}

// Fold a step's three FX slots into the bundle. `default_volume` (the instrument volume) seeds
// `volume`; Vxx overrides it. A KIL echoes `base_frame` into killAtFrame.
inline ResolvedStepParams resolve_step_params(const PhraseStep& step,
                                              int64_t base_frame, float default_volume) {
    ResolvedStepParams p;
    p.volume = default_volume;
    bool arcStrums = false;

    for (int fxSlot = 1; fxSlot <= 3; ++fxSlot) {
        int type, value;
        switch (fxSlot) {
            case 1:  type = step.fx1Type; value = step.fx1Value; break;
            case 2:  type = step.fx2Type; value = step.fx2Value; break;
            default: type = step.fx3Type; value = step.fx3Value; break;
        }

        switch (type) {
            case FX_OFFSET: p.startPoint = value; break;
            case FX_VOLUME: p.volume = value / 255.0f; p.volumeFromVxx = true; break;
            case FX_KILL:   p.killAtFrame = base_frame; p.killOffsetTicks = value; break;
            case FX_ARC:    (arcStrums ? p.strumValue : p.arcValue) = value; break;
            case FX_ARPEGGIO: arcStrums = false; break;
            case FX_REPEAT: {
                // RXY: y!=0 → retrig every y ticks + vol ramp x; y=0 → retrig every x ticks.
                int highNibble = (value >> 4) & 0x0F;
                int lowNibble  = value & 0x0F;
                if (lowNibble != 0) { p.repeatCount = lowNibble;  p.repeatVolRamp = highNibble; }
                else                { p.repeatCount = highNibble; p.repeatVolRamp = 0; }
                break;
            }
            case FX_HOP:    p.hopValue = value; break;
            case FX_PSL:    p.pslDuration = value; break;
            case FX_PBN:    p.pbnValue = value; break;
            case FX_PVB:    p.pvbValue = value; break;
            case FX_PVX:    p.pvxValue = value; break;
            case FX_LAT:    p.delayTicks = value; break;
            case FX_PAN:    p.panValue = value; break;
            case FX_RSEND:  p.reverbSendValue = value; break;
            case FX_DSEND:  p.delaySendValue = value; break;
            case FX_BCK:    p.bckValue = value; break;
            case FX_CUT:    p.filterCutValue = value; break;
            case FX_RES:    p.filterResValue = value; break;
            case FX_LPF: case FX_HPF: case FX_BPF:
                p.filterModeValue = value;
                p.filterModeType  = fx_filter_mode(type);
                break;
            case FX_DRV:    p.driveValue     = value; break;
            case FX_CRU:    p.crushValue     = value; break;
            case FX_FIN:    p.fineTuneValue  = value; break;
            // Sign-decoded here, like PIT, so the scheduler gets a number.
            case FX_TSX:    p.tsxMultiplier = (value < 0x80) ? value : value - 256; break;
            case FX_LPO:    p.loopSlideValue = loop_slide_sixteenths(value); break;
            case FX_CHD: case FX_CH2: case FX_CH3: case FX_CH4:
                p.chordValue = chord_ref(type, value); arcStrums = true; break;
            case FX_LEG:    p.legatoTicks = value & 0xFF; break;
            case FX_NNA:    p.nnaValue = value; break;
            case FX_EQN:    p.eqnSlot = value; break;
            case FX_EQM:    p.eqmSlot = value; break;
            case FX_SCA:    p.scaleTrackByte = value; break;
            case FX_SCG:    p.scaleGlobalByte = value; break;
            case FX_VTR:    p.trackVolValue = value; break;
            case FX_VMV:    p.masterVolValue = value; break;
            case FX_TIM:    p.delayTimeValue = value; break;
            case FX_TBL:    p.tableOverride = value; break;
            case FX_THO:    p.tableHopTarget = value; break;
            case FX_GRV:    p.grooveId = value; break;
            case FX_PIT:    p.pitSemitones = (value < 0x80) ? value : value - 256; break;
            case FX_SLI:    p.sliIndex = value; break;
            case FX_MPG:    p.midiProgram = value & 0x7F; break;
            case FX_MPB:    p.midiBend = value; break;
            case FX_CCA: case FX_CCB: case FX_CCC: case FX_CCD:
                p.ccSlotValue[fx_cc_slot(type)] = value;
                break;
            // ARP / CHA / RND / RNL / TIC and unknown codes: nothing to resolve.
            case FX_VSL:    p.volSlide = value - 0x80; break;
            default:
                if (is_note_cmd(type)) {
                    p.noteCmds |= 1u << (type - NOTE_CMD_FIRST);
                    p.noteCmd[type - NOTE_CMD_FIRST] = static_cast<uint8_t>(value);
                } else if (is_engine_cmd(type)) {
                    p.synthCmds |= 1u << engine_cmd_index(type);
                    p.synthCmd[engine_cmd_index(type)] = static_cast<uint8_t>(value);
                } else studio::granular::step::append(p.granular, type, value);
                break;
        }
    }
    return p;
}

// The semitones the chain and project transposes move THIS step, after TRANSP. (off wins) and TSX.
// Sliced instruments are not a case: slice selection already ignores the transpose (voice_derive.h).
inline int effective_transpose_semitones(int transposeSemitones, const Project& project,
                                         int instrumentId,
                                         const std::optional<int>& tsxMultiplier) {
    if (instrumentId >= 0 && instrumentId < static_cast<int>(project.instruments.size()) &&
        !project.instruments[static_cast<size_t>(instrumentId)].transposeEnabled) {
        return 0;
    }
    return transposeSemitones * tsxMultiplier.value_or(1);
}

}  // namespace songcore

#endif  // POCKETTRACKER_SONGCORE_EFFECTS_H
