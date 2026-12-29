#pragma once

// The FX picker: A+UP/DOWN over an FX type column opens it, A+DPAD moves, releasing A commits.
// Effects sit in six-wide blocks under group headings, the highlighted one's text above. No drawing
// here (ui/modules/fx_helper_overlay.h).
//
// One group is expanded at a time: the one the cursor is in. Off either end of a group opens the
// next; the list is a ring.
// ⚠️ A cell holds an effect code, not an index — some effects sit in two groups (`AUS`/`AUF`, `KIL`).
// ⚠️ A build hides the tail of `EFFECT_TYPES` exactly as the column's A+RIGHT cycle does; the MIDI
// group empties that way and is dropped.

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "songcore/effects.h"
#include "songcore/model.h"
#include "ui/synth_commands.h"

namespace pt::ui {

inline constexpr int FX_GRID_COLS = 6;
inline constexpr int FX_SYNTH_COLS = 3;   // wider: the cells carry the knobs' names

// ─── The groups — by what a command reaches: the sequence, the note, the whole song; and MIDI ────
// Order inside a group is free. Every effect must be in one (asserted below).
// ⚠️ `---` is in none: `fx_layout_for` adds it to each group after dropping the empty ones, so listed
// here it would stop the MIDI group ever emptying.

inline constexpr int FX_SEQUENCE_CODES[] = {
    songcore::FX_KILL,   // also in INSTRUMENT
    songcore::FX_HOP, songcore::FX_THO, songcore::FX_TBL, songcore::FX_TIC,
    songcore::FX_GRV, songcore::FX_LAT, songcore::FX_CHA, songcore::FX_NTH, songcore::FX_PRB, songcore::FX_RND, songcore::FX_RNL,
    songcore::FX_INS,   // beside RND/RNL, which drive it
    songcore::FX_ARC, songcore::FX_ARPEGGIO,
    songcore::FX_CHD,   // beside ARP, which moves the whole chord
    songcore::FX_CH2, songcore::FX_CH3, songcore::FX_CH4,   // chord banks 2-4
    songcore::FX_SCA,   // the track scale; SCG is in GLOBAL
    songcore::FX_RNN, songcore::FX_RNS, songcore::FX_EUC, songcore::FX_REP, songcore::FX_RTO, songcore::FX_SPD,
    songcore::FX_FIL, songcore::FX_PRE, songcore::FX_NXT, songcore::FX_FST,   // the row's conditions
};

inline constexpr int FX_INSTRUMENT_CODES[] = {
    songcore::FX_KILL, songcore::FX_OFFSET, songcore::FX_SLI, songcore::FX_BCK,
    songcore::FX_REPEAT, songcore::FX_VOLUME, songcore::FX_PAN,
    songcore::FX_PIT, songcore::FX_FIN, songcore::FX_PSL, songcore::FX_LEG, songcore::FX_PBN,
    songcore::FX_PVB, songcore::FX_PVX, songcore::FX_TSX,
    songcore::FX_LPF, songcore::FX_HPF, songcore::FX_BPF, songcore::FX_CUT, songcore::FX_RES,
    songcore::FX_DRV, songcore::FX_CRU,
    songcore::FX_RSEND, songcore::FX_DSEND, songcore::FX_EQN,
    songcore::FX_LPO,
    songcore::FX_AUS, songcore::FX_AUF,   // also in GLOBAL
};

inline constexpr int FX_GLOBAL_CODES[] = {
    songcore::FX_VTR, songcore::FX_VMV, songcore::FX_EQM,
    songcore::FX_TPO,
    songcore::FX_GGR, songcore::FX_SNG,
    songcore::FX_TIM,   // the shared delay's echo time
    songcore::FX_SCG,   // all eight tracks' scale — SCA, per track, is in SEQUENCE
    songcore::FX_AUS, songcore::FX_AUF,
};

inline constexpr int FX_MIDI_CODES[] = {
    songcore::FX_MPG, songcore::FX_MPB,
    songcore::FX_CCA, songcore::FX_CCB, songcore::FX_CCC, songcore::FX_CCD,
};

// What a command does to the one note that is sounding.
inline constexpr int FX_NOTE_CODES[] = {
    songcore::FX_VSL, songcore::FX_EAT, songcore::FX_EDC, songcore::FX_ESU, songcore::FX_ERL,
    songcore::FX_SEN, songcore::FX_SLP, songcore::FX_MRT, songcore::FX_MKL, songcore::FX_NNA,
    songcore::FX_M1A, 0xB9, 0xBA, 0xBB, 0xBC, 0xBD, 0xBE, songcore::FX_M8A,
};

// A synth's macros and knobs; `fx_name_synth` leaves the ones the track's synth has.
inline constexpr int FX_SYNTH_CODES[] = {
    songcore::FX_MCA, songcore::FX_MCB, songcore::FX_MCC, songcore::FX_SLE,
    0x90, 0x91, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0x9B, 0x9C, 0x9D, 0x9E, 0x9F,   // P01-P16
};

// The instrument's effects rack, for samples too; SLE is here as well, since only a synth's row has the group above.
inline constexpr int FX_RACK_CODES[] = {songcore::FX_RK1, 0x86, 0x87, songcore::FX_RK4, songcore::FX_SLE};
// The track's own rack (MIXER), whatever the row plays.
inline constexpr int FX_TRACK_RACK_CODES[] = {songcore::FX_TK1, 0xC5, 0xC6, songcore::FX_TK4, songcore::FX_SLE};

struct FxGroupDef {
    const char* title;
    const int*  codes;
    int         count;
    int         cols = FX_GRID_COLS;
};

// ⚠️ MIDI stays last: it can empty, and a heading missing mid-list would reorder the rest.
inline constexpr FxGroupDef FX_GROUP_DEFS[] = {
    {"SEQUENCE",   FX_SEQUENCE_CODES,   static_cast<int>(sizeof(FX_SEQUENCE_CODES) / sizeof(int))},
    {"INSTRUMENT", FX_INSTRUMENT_CODES, static_cast<int>(sizeof(FX_INSTRUMENT_CODES) / sizeof(int))},
    {"NOTE + MODS", FX_NOTE_CODES,      static_cast<int>(sizeof(FX_NOTE_CODES) / sizeof(int))},
    {"SYNTH",      FX_SYNTH_CODES,      static_cast<int>(sizeof(FX_SYNTH_CODES) / sizeof(int)), FX_SYNTH_COLS},
    {"RACK",       FX_RACK_CODES,       static_cast<int>(sizeof(FX_RACK_CODES) / sizeof(int)), FX_SYNTH_COLS},
    {"TRACK RACK", FX_TRACK_RACK_CODES, static_cast<int>(sizeof(FX_TRACK_RACK_CODES) / sizeof(int)), FX_SYNTH_COLS},
    {"GLOBAL",     FX_GLOBAL_CODES,     static_cast<int>(sizeof(FX_GLOBAL_CODES) / sizeof(int))},
    {"MIDI",       FX_MIDI_CODES,       static_cast<int>(sizeof(FX_MIDI_CODES) / sizeof(int))},
};
inline constexpr int FX_GROUP_COUNT = static_cast<int>(sizeof(FX_GROUP_DEFS) / sizeof(FxGroupDef));

constexpr bool fx_code_is_grouped(int code) {
    for (const FxGroupDef& g : FX_GROUP_DEFS)
        for (int i = 0; i < g.count; ++i)
            if (g.codes[i] == code) return true;
    return false;
}

// Every effect sits in at least one group.
constexpr bool fx_groups_cover_every_effect() {
    for (int i = 0; i < songcore::EFFECT_TYPE_COUNT; ++i)
        if (songcore::EFFECT_TYPES[i] != songcore::FX_NONE &&
            !fx_code_is_grouped(songcore::EFFECT_TYPES[i]))
            return false;
    return true;
}
static_assert(fx_groups_cover_every_effect(),
              "every effect must appear in an FX picker group — one that appears in none is an "
              "effect the picker cannot reach");

// …and no group names a non-effect, a duplicate, or `---`.
constexpr bool fx_groups_hold_real_effects_once() {
    for (const FxGroupDef& g : FX_GROUP_DEFS) {
        for (int i = 0; i < g.count; ++i) {
            if (g.codes[i] == songcore::FX_NONE) return false;
            bool known = false;
            for (int k = 0; k < songcore::EFFECT_TYPE_COUNT; ++k)
                if (songcore::EFFECT_TYPES[k] == g.codes[i]) known = true;
            if (!known) return false;
            for (int j = 0; j < i; ++j)
                if (g.codes[j] == g.codes[i]) return false;
        }
    }
    return true;
}
static_assert(fx_groups_hold_real_effects_once(),
              "an FX picker group holds an unknown effect code, the same one twice, or the empty "
              "slot — which every group is given as its first cell instead");

// Rows the biggest group needs, its leading `---` included.
constexpr int fx_max_group_rows() {
    int most = 0;
    for (const FxGroupDef& g : FX_GROUP_DEFS) {
        const int rows = (g.count + 1 + g.cols - 1) / g.cols;
        if (rows > most) most = rows;
    }
    return most;
}

// The tallest the overlay gets: a heading per group plus the biggest group (its fit is asserted in
// modules/fx_helper_overlay.cpp).
inline constexpr int FX_GRANULAR_ROWS = (studio::granular::step::kCommandCount + FX_GRID_COLS) / FX_GRID_COLS;
inline constexpr int FX_MAX_LAYOUT_ROWS = FX_GROUP_COUNT + 1 + std::max(fx_max_group_rows(), FX_GRANULAR_ROWS);

// ─── One build's picker ──────────────────────────────────────────────────────────────────────────

struct FxGroup {
    const char*      title = "";
    std::vector<int> codes;   // effect CODES, in reading order
    int              cols = FX_GRID_COLS;
    std::vector<std::string> names;   // beside each code, a synth's own word for it; empty = codes only

    int size() const { return static_cast<int>(codes.size()); }
    int rows() const { return (size() + cols - 1) / cols; }

    // Cells on `row`; every move clamps to it, so a short last row's gaps cannot be landed on.
    int row_width(int row) const {
        const int left = size() - row * cols;
        if (left <= 0) return 0;
        return left < cols ? left : cols;
    }

    int code_at(int row, int col) const {
        const int i = row * cols + col;
        return (i >= 0 && i < size()) ? codes[static_cast<size_t>(i)] : songcore::FX_NONE;
    }
};

struct FxLayout {
    std::vector<FxGroup> groups;

    int count() const { return static_cast<int>(groups.size()); }

    int max_group_rows() const {
        int most = 0;
        for (const FxGroup& g : groups) most = std::max(most, g.rows());
        return most;
    }

    // The box is sized for the tallest group, not the open one, so the centred modal does not jump.
    int total_rows() const { return count() + max_group_rows(); }
};

// The picker for a build showing the first `visible_effect_count` of EFFECT_TYPES.
// ⚠️ Empty groups are dropped before each survivor gets its `---`; the other order empties nothing.
inline FxLayout fx_layout_for(int visible_effect_count, bool phrase_granular = false) {
    FxLayout out;
    for (const FxGroupDef& def : FX_GROUP_DEFS) {
        std::vector<int> visible;
        for (int i = 0; i < def.count; ++i)
            if (songcore::effect_type_index(def.codes[i]) < visible_effect_count)
                visible.push_back(def.codes[i]);
        if (visible.empty()) continue;

        FxGroup g;
        g.title = def.title;
        g.cols  = def.cols;
        g.codes.push_back(songcore::FX_NONE);   // clearing a command, without leaving the group
        g.codes.insert(g.codes.end(), visible.begin(), visible.end());
        out.groups.push_back(std::move(g));
    }
    if (phrase_granular) {
        // Keep the legacy cycle and Table menu unchanged. These commands are
        // scheduled by Phrase steps, including rows without a new note.
        FxGroup g;
        g.title = "GRANULAR";
        g.codes.push_back(songcore::FX_NONE);
        for (int code = studio::granular::step::kFirstFx; code <= studio::granular::step::kLastFx; ++code)
            g.codes.push_back(code);
        out.groups.push_back(std::move(g));
    }
    return out;
}

// The SYNTH group as the row's synth has it: its knobs only, by name. A row on another instrument has no such group.
// ⚠️ `cellCode`, the command already in the cell, stays reachable either way.
inline void fx_name_synth(FxLayout& layout, const SynthTarget& synth, int cellCode) {
    for (FxGroup& g : layout.groups)
        if (std::find(g.codes.begin(), g.codes.end(), songcore::FX_RK1) != g.codes.end() ||
            std::find(g.codes.begin(), g.codes.end(), songcore::FX_TK1) != g.codes.end())
            for (int code : g.codes) g.names.push_back(synth_command_name(synth, code));
    for (size_t gi = 0; gi < layout.groups.size(); ++gi) {
        FxGroup& g = layout.groups[gi];
        if (std::find(g.codes.begin(), g.codes.end(), songcore::FX_MCA) == g.codes.end()) continue;
        if (synth.model == SynthTarget::kNotSynth && (!songcore::is_synth_cmd(cellCode) || songcore::is_rack_cmd(cellCode) || cellCode == songcore::FX_SLE)) {
            layout.groups.erase(layout.groups.begin() + static_cast<std::ptrdiff_t>(gi));
            return;
        }
        g.codes.erase(std::remove_if(g.codes.begin(), g.codes.end(), [&](int code) {
            return songcore::is_synth_cmd(code) && code != cellCode && !synth_has_command(synth.model, code);
        }), g.codes.end());
        for (int code : g.codes) g.names.push_back(synth_command_name(synth.model, code));
        return;
    }
}

// Every effect, MIDI included.
inline const FxLayout& fx_layout_full() {
    static const FxLayout full = fx_layout_for(songcore::EFFECT_TYPE_COUNT);
    return full;
}

struct FxHelperState {
    bool     isOpen    = false;
    int      group     = 0;   // the expanded group — and the one the cursor is in
    int      cursorRow = 0;   // row within that group
    int      cursorCol = 0;
    int      cellCode  = 0;   // the command the cell holds, and its value
    int      cellValue = 0;
    SynthTarget synth;        // whose knobs the SYNTH commands turn here
    FxLayout layout    = fx_layout_full();

    const FxGroup* open_group() const {
        if (group < 0 || group >= layout.count()) return nullptr;
        return &layout.groups[static_cast<size_t>(group)];
    }

    // The code a release of A commits.
    int selected_effect_code() const {
        const FxGroup* g = open_group();
        return g == nullptr ? songcore::FX_NONE : g->code_at(cursorRow, cursorCol);
    }
};

// Back onto a cell that exists — the row may be a short one.
inline void fx_clamp_cursor(FxHelperState& s) {
    const FxGroup* g = s.open_group();
    if (g == nullptr || g->rows() == 0) { s.cursorRow = 0; s.cursorCol = 0; return; }
    if (s.cursorRow < 0) s.cursorRow = 0;
    if (s.cursorRow >= g->rows()) s.cursorRow = g->rows() - 1;
    const int width = g->row_width(s.cursorRow);
    if (s.cursorCol < 0) s.cursorCol = 0;
    if (s.cursorCol >= width) s.cursorCol = width - 1;
}

// Open on `effect_code`, in the first group that carries it.
inline FxHelperState fx_helper_opened_at(int effect_code, FxLayout layout) {
    FxHelperState s;
    s.layout = std::move(layout);
    s.isOpen = true;
    for (int gi = 0; gi < s.layout.count(); ++gi) {
        const FxGroup& g = s.layout.groups[static_cast<size_t>(gi)];
        for (int i = 0; i < g.size(); ++i) {
            if (g.codes[static_cast<size_t>(i)] != effect_code) continue;
            s.group     = gi;
            s.cursorRow = i / g.cols;
            s.cursorCol = i % g.cols;
            return s;
        }
    }
    return s;   // a code this build hides: open at the top
}

inline FxHelperState fx_helper_opened_at(int effect_code) {
    return fx_helper_opened_at(effect_code, fx_layout_full());
}

// ─── Navigation: LEFT/RIGHT cycle within the row; UP/DOWN off a group's end open the next ────────

inline void fx_move_up(FxHelperState& s) {
    if (s.open_group() == nullptr) return;
    if (s.cursorRow > 0) {
        --s.cursorRow;
    } else {
        s.group     = (s.group + s.layout.count() - 1) % s.layout.count();
        s.cursorRow = s.open_group()->rows() - 1;
    }
    fx_clamp_cursor(s);
}

inline void fx_move_down(FxHelperState& s) {
    const FxGroup* g = s.open_group();
    if (g == nullptr) return;
    if (s.cursorRow + 1 < g->rows()) {
        ++s.cursorRow;
    } else {
        s.group     = (s.group + 1) % s.layout.count();
        s.cursorRow = 0;
    }
    fx_clamp_cursor(s);
}

inline void fx_move_left(FxHelperState& s) {
    const FxGroup* g = s.open_group();
    if (g == nullptr) return;
    const int width = g->row_width(s.cursorRow);
    if (width > 0) s.cursorCol = (s.cursorCol + width - 1) % width;
}

inline void fx_move_right(FxHelperState& s) {
    const FxGroup* g = s.open_group();
    if (g == nullptr) return;
    const int width = g->row_width(s.cursorRow);
    if (width > 0) s.cursorCol = (s.cursorCol + 1) % width;
}

// ─── The text, indexed like EFFECT_TYPES: "CODE: what it is", then 1–3 lines on the value ────────
// At most ~31 characters a line. ⚠️ No apostrophe or semicolon — the font draws them blank.

inline const std::vector<std::vector<std::string>>& effect_descriptions() {
    static const std::vector<std::vector<std::string>> d = {
        /* 00 --- */ {"---: No effect", "Empty FX slot"},
        /* 1 ARC */ {"ARC: Arpeggio config", "x=mode(0=UP 1=DN 2=PP 3=RND)", "y=speed in ticks",
                     "right of CHD: strums it, y0=no"},
        /* 2 CHA */ {"CHA: Chance for its neighbours", "x=nearest FX left, or the note", "y=nearest FX right",
                     "0=never F=always 8=about half"},
        /* 3 LAT */ {"LAT: Latency (delay trigger)", "xx=ticks before note fires"},
        /* 4 GRV */ {"GRV: Groove assign", "xx=groove ID (00=disable)"},
        /* 5 HOP */ {"HOP: Jump to the next phrase", "This row does not play at all",
                     "y=row it starts on (x unused)", "FF=stop track for this chain"},
        /* 6 TIC */ {"TIC: Table tick rate", "01-FB=ticks per row", "FC-FF=special modes"},
        /* 7 ARP */ {"ARP: Arpeggio", "x=+semitones 1st note", "y=+semitones 2nd note", "configure speed with ARC"},
        /* 8 KIL */ {"KIL: Kill voice", "xx=ticks of latency before stop", "00=immediate, 0C=next step"},
        /* 9 OFF */ {"OFF: Sample offset", "xx=start point (00-FF)"},
        /* 10 RND */ {"RND: Randomize FX", "adds 0 to xx to the last FX", "above it in this column", "00=no change  stops at FF"},
        /* 11 RNL */ {"RNL: Randomize left FX", "adds 0 to xx to the FX at left", "in FX1: x=note y=instrument", "00=no change  stops at FF"},
        /* 12 RPT */ {"RPT: Retrigger", "RX0: retrig every x ticks", "RXY(Y!=0): retrig y+vol ramp x"},
        /* 13 TBL */ {"TBL: Table override", "xx=table ID for this note"},
        /* 14 THO */ {"THO: Table hop", "xx=target row in current table"},
        /* 15 VOL */ {"VOL: Volume", "xx=volume (00=silent FF=max)", "FF=0 dB 80=-6 dB 40=-12 dB"},
        /* 16 PSL */ {"PSL: Pitch slide", "xx=duration(01=fast FF=slow)", "slides pitch from previous note"},
        /* 17 PBN */ {"PBN: Pitch bend", "01-7F=bend up  80-FF=bend down", "00=stop bending"},
        /* 18 PVB */ {"PVB: Vibrato", "x=speed(0-F Hz)", "y=depth(0-F in 1/8 semitone)"},
        /* 19 PVX */ {"PVX: Extreme vibrato", "4x depth and 2x speed", "same format as PVB"},
        /* 20 PIT */ {"PIT: Pitch semitone offset", "00-7F=+0..+127 semitones", "80-FF=-128..-1 semitones", "does not affect slice index"},
        /* 21 SLI */ {"SLI: Slice index override", "xx=slice index (00-FF)", "works even when SLICE=OFF"},
        /* 22 PAN */ {"PAN: Per-note pan", "00=left 80=center FF=right", "this note only; next reverts"},
        /* 23 BCK */ {"BCK: Playback direction", "00=reverse 01=forward", "sampler; toggle live to scratch"},
        /* 24 REV */ {"REV: Per-note reverb send", "xx=send (40=quarter 80=half)", "this note only"},
        /* 25 DEL */ {"DEL: Per-note delay send", "xx=send (40=quarter 80=half)", "this note only"},
        /* 26 EQN */ {"EQN: Per-note EQ slot", "xx=EQ preset slot (00-7F)", "this note only"},
        /* 27 EQM */ {"EQM: Master/mixer EQ slot", "xx=EQ preset slot (00-7F)", "holds till next EQM", "resets to mixer EQ on stop"},
        /* 28 VTR */ {"VTR: Track mixer fader", "00=off 80=-6 dB FF=0 dB", "replaces the MIXER fader", "resets to the MIXER on stop"},
        /* 29 VMV */ {"VMV: Master mixer fader", "00=off 80=-6 dB FF=0 dB", "replaces the MASTER fader", "resets to the MIXER on stop"},
        /* 30 AUS */ {"AUS: Automation start", "xx=curve 00=IN 80=LIN FF=OUT", "ramps the FX slot to its left", "to the value of the next AUF"},
        /* 31 AUF */ {"AUF: Automation finish", "xx=destination value", "ends the ramp an AUS opened", "one chain, or one table"},
        /* 32 CUT */ {"CUT: Filter cutoff", "xx=cutoff (00=low FF=high)", "needs a filter: INST or LPF", "this note only"},
        /* 33 RES */ {"RES: Filter resonance", "xx=resonance (00-FF)", "needs a filter: INST or LPF", "this note only"},
        /* 34 SCA */ {"SCA: Track scale", "x=key (0=C 1=C# .. B=B)", "y=scale slot (0-F), its TUNE too", "holds till next SCA or stop"},
        /* 35 SCG */ {"SCG: Global scale", "x=key (0=C 1=C# .. B=B)", "y=scale slot (0-F), its TUNE too", "moves all 8 tracks at once"},
        /* 36 LPF */ {"LPF: Low-pass filter ON", "xx=cutoff (00=dark FF=open)", "switches the filter ON", "unlike CUT which only moves it"},
        /* 37 HPF */ {"HPF: High-pass filter ON", "xx=cutoff (00=open FF=thin)", "switches the filter ON", "unlike CUT which only moves it"},
        /* 38 BPF */ {"BPF: Band-pass filter ON", "xx=centre (00=low FF=high)", "switches the filter ON", "unlike CUT which only moves it"},
        /* 39 DRV */ {"DRV: Overdrive", "xx=amount (00=clean FF=heavy)", "this note only", "cleaner on INTERP CUBIC and up"},
        /* 40 CRU */ {"CRU: Bit crush + downsample", "x=bits crushed (0=off F=most)", "y=rate drop (0=off F=most)", "this note only"},
        /* 41 FIN */ {"FIN: Fine tune", "00=flat 80=in tune FF=sharp", "one semitone either way", "bends a note already playing"},
        /* 42 TSX */ {"TSX: Transpose multiplier", "xx=how far TSP moves a note", "01=normal 02=twice 00=never", "FF=the other way FE=2x that"},
        /* 43 INS */ {"INS: Instrument for this note", "xx=instrument (00-7F)", "RNL beside or RND below it", "picks a random instrument"},
        /* 44 TIM */ {"TIM: Delay echo time", "xx=time (00-FF = 0-2 sec)", "repeats bend as the time moves",
                      "holds till next TIM or stop"},
        /* 45 NTH */ {"NTH: Row for some passes only", "plays on pass x of every y", "y=0: on pass x, then never",
                      "does nothing in a table"},
        /* 46 CHD */ {"CHD: Chord (phrase B: SMOOTH)", "x=chord of bank 1, see CHORD", "y=0-3 inversion, +4 drop-2",
                      "+8 drop-3, +C spread"},
        /* 47 PRB */ {"PRB: Chance this row plays", "xx=chance (00 and FF=always)", "80=about half the passes",
                      "same rows every play and export"},
        /* 48 CH2 */ {"CH2: Bank 2 (phrase B: SMOOTH)", "x=chord of bank 2, see CHORD", "y=voicing, as CHD",
                      "a synth drops its own chord"},
        /* 49 CH3 */ {"CH3: Bank 3 (phrase B: SMOOTH)", "x=chord of bank 3, see CHORD", "y=voicing, as CHD",
                      "a synth drops its own chord"},
        /* 50 CH4 */ {"CH4: Bank 4 (phrase B: SMOOTH)", "x=chord of bank 4, see CHORD", "y=voicing, as CHD",
                      "a synth drops its own chord"},
        /* 51 LEG */ {"LEG: Legato, no restart", "the playing note moves here", "xx=slide ticks 00=at once",
                      "nothing playing: a plain note"},
        /* 52 TPO */ {"TPO: Song tempo", "xx=BPM in hex 5A: 90 BPM", "00: SONG TEMPO",
                      "every track, till next TPO"},
        /* 53 NNA */ {"NNA: Notes that ring on", "x=ringing notes: 1 CUT 2 OFF", "3 FADE.  y=this note: 0 INST", "1 CUT 2 OFF 3 FADE 4 CONT"},
        /* 54 RNN */ {"RNN: Random note", "y=how far, in semitones", "x=0 any 1 scale 2 octaves", "05: up to 5 either way"},
        /* 55 RNS */ {"RNS: Random slice", "one of slices x to y", "03: SLICE 0 TO 3", "takes the place of SLI"},
        /* 56 EUC */ {"EUC: Euclidean retrigger", "x hits spread over y+1 rows", "37: 3 HITS IN 8 ROWS", "till a note, OFF, KIL, EUC 00"},
        /* 57 REP */ {"REP: Repeat down the column", "the FX at left, on each row", "below, moved by xx each time", "84: +4  7C: -4  80: the same"},
        /* 58 RTO */ {"RTO: Where REP stops", "xx=the value REP holds at", "on the same row as the REP", "none: REP goes to 00 or FF"},
        /* 59 SPD */ {"SPD: Track speed", "01: HALF  02: NORMAL", "04: DOUBLE SPEED", "this track, till next SPD"},
        /* 60 GGR */ {"GGR: Groove, every track", "xx=groove (00-1F)", "GRV on all eight tracks"},
        /* 61 SNG */ {"SNG: Song jump", "when this phrase ends, move", "xx rows past the next row", "80: next  81: +1  7F: again"},
        /* 62 VSL */ {"VSL: Volume slide", "xx-80 every tick", "81: up slowly  7F: down slowly", "till a note, a VOL or VSL 80"},
        /* 63 EAT */ {"EAT: Envelope attack", "xx=ticks (00-FF)", "the volume MOD, this note only", "no volume MOD: gets one"},
        /* 64 EDC */ {"EDC: Envelope decay", "xx=ticks (00-FF)", "the volume MOD, this note only", "no volume MOD: gets one"},
        /* 65 ESU */ {"ESU: Envelope sustain", "xx=level (00-FF)", "the volume MOD, this note only", "ADSR and TRIG MODs"},
        /* 66 ERL */ {"ERL: Envelope release", "xx=ticks (00-FF)", "the volume MOD, this note only", "ADSR and TRIG MODs"},
        /* 67 MRT */ {"MRT: Restart MODs", "add up: MOD1=01 MOD2=02", "MOD3=04 MOD4=08  0F: all", "without a new note"},
        /* 68 MKL */ {"MKL: Hold MODs at zero", "add up: MOD1=01 MOD2=02", "MOD3=04 MOD4=08  0F: all", "till the next note or an MRT"},
        /* 69 SEN */ {"SEN: Sample end", "xx=where it ends (00-FF)", "as the instrument END", "this note only, samples only"},
        /* 70 SLP */ {"SLP: Loop mode", "00: INSTRUMENT  01: ONE-SHOT", "02: LOOP  03: PING-PONG", "this note only, samples only"},
        /* 71 M1A */ {"M1A: MOD 1 amount", "xx-80 added to its AMT", "this note only", "80: the MOD's own AMT"},
        /* 72 M2A */ {"M2A: MOD 2 amount", "xx-80 added to its AMT", "this note only", "80: the MOD's own AMT"},
        /* 73 M3A */ {"M3A: MOD 3 amount", "xx-80 added to its AMT", "this note only", "80: the MOD's own AMT"},
        /* 74 M4A */ {"M4A: MOD 4 amount", "xx-80 added to its AMT", "this note only", "80: the MOD's own AMT"},
        /* 75 M5A */ {"M5A: MOD 5 amount", "xx-80 added to its AMT", "MOD 5-8: NOT YET", "80: the MOD's own AMT"},
        /* 76 M6A */ {"M6A: MOD 6 amount", "xx-80 added to its AMT", "MOD 5-8: NOT YET", "80: the MOD's own AMT"},
        /* 77 M7A */ {"M7A: MOD 7 amount", "xx-80 added to its AMT", "MOD 5-8: NOT YET", "80: the MOD's own AMT"},
        /* 78 M8A */ {"M8A: MOD 8 amount", "xx-80 added to its AMT", "MOD 5-8: NOT YET", "80: the MOD's own AMT"},
        /* 79 FIL */ {"FIL: Row and the FILL button", "00: only while FILL is held", "01: never while FILL is held", "FILL: hold L+START in play"},
        /* 80 PRE */ {"PRE: Row follows the last one", "the last conditional row of", "this track: 00 if it played", "01 if it did not"},
        /* 81 NXT */ {"NXT: Row needs a neighbour", "xy: a note in this phrase x", "rows before or y after", "00: always"},
        /* 82 1ST */ {"1ST: Row and the first pass", "00: the first pass only", "01: never on the first pass", "counted from PLAY"},
        /* MCA */ {"MCA: Synth macro A", "xx=00-FF, held till the next", "MCA, a new instrument or stop", "SLE makes it glide"},
        /* MCB */ {"MCB: Synth macro B", "xx=00-FF, held till the next", "MCB, a new instrument or stop", "SLE makes it glide"},
        /* MCC */ {"MCC: Synth macro C", "xx=00-FF, held till the next", "MCC, a new instrument or stop", "SLE makes it glide"},
        /* SLE */ {"SLE: Glide for synth commands", "xx=ticks a move takes (0C=step)", "this row and those after it", "00=at once"},
        /* P01 */ {"P01: Synth knob 1", "xx=00-FF, held till the next", "P01, a new instrument or stop", "SLE makes it glide"},
        /* P02 */ {"P02: Synth knob 2", "xx=00-FF, held till the next", "P02, a new instrument or stop", "SLE makes it glide"},
        /* P03 */ {"P03: Synth knob 3", "xx=00-FF, held till the next", "P03, a new instrument or stop", "SLE makes it glide"},
        /* P04 */ {"P04: Synth knob 4", "xx=00-FF, held till the next", "P04, a new instrument or stop", "SLE makes it glide"},
        /* P05 */ {"P05: Synth knob 5", "xx=00-FF, held till the next", "P05, a new instrument or stop", "SLE makes it glide"},
        /* P06 */ {"P06: Synth knob 6", "xx=00-FF, held till the next", "P06, a new instrument or stop", "SLE makes it glide"},
        /* P07 */ {"P07: Synth knob 7", "xx=00-FF, held till the next", "P07, a new instrument or stop", "SLE makes it glide"},
        /* P08 */ {"P08: Synth knob 8", "xx=00-FF, held till the next", "P08, a new instrument or stop", "SLE makes it glide"},
        /* P09 */ {"P09: Synth knob 9", "xx=00-FF, held till the next", "P09, a new instrument or stop", "SLE makes it glide"},
        /* P10 */ {"P10: Synth knob 10", "xx=00-FF, held till the next", "P10, a new instrument or stop", "SLE makes it glide"},
        /* P11 */ {"P11: Synth knob 11", "xx=00-FF, held till the next", "P11, a new instrument or stop", "SLE makes it glide"},
        /* P12 */ {"P12: Synth knob 12", "xx=00-FF, held till the next", "P12, a new instrument or stop", "SLE makes it glide"},
        /* P13 */ {"P13: Synth knob 13", "xx=00-FF, held till the next", "P13, a new instrument or stop", "SLE makes it glide"},
        /* P14 */ {"P14: Synth knob 14", "xx=00-FF, held till the next", "P14, a new instrument or stop", "SLE makes it glide"},
        /* P15 */ {"P15: Synth knob 15", "xx=00-FF, held till the next", "P15, a new instrument or stop", "SLE makes it glide"},
        /* P16 */ {"P16: Synth knob 16", "xx=00-FF, held till the next", "P16, a new instrument or stop", "SLE makes it glide"},
        /* RK1 */ {"RK1: Rack slot 1 main knob", "xx=00-FF, held till the next", "RK1, a new instrument or stop", "SLE makes it glide"},
        /* RK2 */ {"RK2: Rack slot 2 main knob", "xx=00-FF, held till the next", "RK2, a new instrument or stop", "SLE makes it glide"},
        /* RK3 */ {"RK3: Rack slot 3 main knob", "xx=00-FF, held till the next", "RK3, a new instrument or stop", "SLE makes it glide"},
        /* RK4 */ {"RK4: Rack slot 4 main knob", "xx=00-FF, held till the next", "RK4, a new instrument or stop", "SLE makes it glide"},
        /* TK1 */ {"TK1: Track rack slot 1 knob", "xx=00-FF, held till the next", "TK1 or stop", "SLE makes it glide"},
        /* TK2 */ {"TK2: Track rack slot 2 knob", "xx=00-FF, held till the next", "TK2 or stop", "SLE makes it glide"},
        /* TK3 */ {"TK3: Track rack slot 1 MIX", "xx=00-FF, held till the next", "TK3 or stop", "SLE makes it glide"},
        /* TK4 */ {"TK4: Track rack slot 2 MIX", "xx=00-FF, held till the next", "TK4 or stop", "SLE makes it glide"},
        /* 83 LPO */ {"LPO: Loop window slide", "moves the whole loop, both ends", "10=one loop 01=a 16th", "F0=back a loop  adds up"},
        /* 84 MPG */ {"MPG: MIDI program change", "xx=program (00-7F)", "external instruments only"},
        /* 85 MPB */ {"MPB: MIDI pitch bend", "00=down 80=centre FF=up", "how far: the instrument BEND", "external only, holds till stop"},
        /* 86 CCA */ {"CCA: MIDI CC slot A", "xx=value (00-FF)", "moves the CC number set in", "the instrument CC A row"},
        /* 87 CCB */ {"CCB: MIDI CC slot B", "xx=value (00-FF)", "moves the CC number set in", "the instrument CC B row"},
        /* 88 CCC */ {"CCC: MIDI CC slot C", "xx=value (00-FF)", "moves the CC number set in", "the instrument CC C row"},
        /* 89 CCD */ {"CCD: MIDI CC slot D", "xx=value (00-FF)", "moves the CC number set in", "the instrument CC D row"},
    };
    return d;
}

// A command's value in words, "" for one whose value needs none.
inline std::string fx_value_words(int code, int value) {
    const int  x = (value >> 4) & 0x0F, y = value & 0x0F, by = value - 0x80;
    const auto n = [](int v) { return std::to_string(v); };
    const auto sign = [&](int v) { return (v > 0 ? "+" : "") + n(v); };
    const std::string head = std::string(songcore::effect_name(code)) + " " + songcore::hex2(value) + ": ";
    const auto mods = [&](const char* verb) {
        std::string list;
        for (int m = 0; m < 4; ++m)
            if (value & (1 << m)) list += " " + n(m + 1);
        return head + (!list.empty() ? verb + (" MOD" + list) : value ? "MOD 5-8: NOT YET" : "NOTHING");
    };
    if (code >= songcore::FX_M1A && code <= songcore::FX_M8A) {
        const int m = code - songcore::FX_M1A + 1;
        return head + (m > 4 ? "MOD 5-8: NOT YET" : "MOD " + n(m) + " AMT " + sign(by));
    }
    switch (code) {
        case songcore::FX_TPO: return head + (value == 0 ? "SONG TEMPO" : n(std::max(value, 20)) + " BPM");
        case songcore::FX_NNA: {
            static constexpr const char* tails[] = {"", "TAILS CUT", "TAILS OFF", "TAILS FADE"};
            static constexpr const char* note[] = {"", "NOTE CUT", "NOTE OFF", "NOTE FADE", "NOTE CONT"};
            const std::string a = tails[songcore::nna_tails(value)], b = note[songcore::nna_note(value)];
            return head + (a.empty() && b.empty() ? "NOTHING" : a.empty() || b.empty() ? a + b : a + ", " + b);
        }
        case songcore::FX_VSL: return head + (by == 0 ? "STOP" : sign(by) + " PER TICK");
        case songcore::FX_RNN: {
            const std::string far = n(y) + (x == 2 ? " OCT" : "");
            return head + "UP TO " + far + (x == 1 ? " IN SCALE" : "");
        }
        case songcore::FX_RNS: return head + "SLICE " + n(std::min(x, y)) + " TO " + n(std::max(x, y));
        case songcore::FX_FIL: return head + (value == 0 ? "ONLY IN A FILL" : "NEVER IN A FILL");
        case songcore::FX_PRE: return head + (value == 0 ? "ONLY IF THE LAST PLAYED" : "ONLY IF THE LAST DID NOT");
        case songcore::FX_NXT: return head + (value == 0 ? "ALWAYS" : "ONLY WITH A NOTE " + n(x) + " BEFORE OR " + n(y) + " AFTER");
        case songcore::FX_FST: return head + (value == 0 ? "FIRST PASS ONLY" : "NEVER THE FIRST PASS");
        case songcore::FX_EUC: return head + (x == 0 ? "STOP" : n(std::min(x, y + 1)) + (x == 1 ? " HIT IN " : " HITS IN ") + n(y + 1) + (y == 0 ? " ROW" : " ROWS"));
        case songcore::FX_REP: return head + (by == 0 ? "SAME" : sign(by)) + " PER ROW";
        case songcore::FX_RTO: return head + "REP STOPS AT " + songcore::hex2(value);
        case songcore::FX_SPD: return head + (value < 2 ? "HALF SPEED" : value < 4 ? "NORMAL SPEED" : "DOUBLE SPEED");
        case songcore::FX_GGR: return head + "GROOVE " + songcore::hex2(std::min(value, 0x1F)) + " ON ALL";
        case songcore::FX_SNG: return head + (by == -1 ? "THIS ROW AGAIN" : by == 0 ? "NEXT ROW" : by > 0 ? "SKIP " + n(by) : "BACK " + n(-by - 1));
        case songcore::FX_EAT: case songcore::FX_EDC: case songcore::FX_ERL: return head + n(value) + (value == 1 ? " TICK" : " TICKS");
        case songcore::FX_ESU: return head + "LEVEL " + n(value * 100 / 255) + "%";
        case songcore::FX_MRT: return mods("RESTART");
        case songcore::FX_MKL: return mods("HOLD");
        case songcore::FX_SEN: return head + "END AT " + n(value * 100 / 255) + "%";
        case songcore::FX_SLP: return head + (value == 0 ? "INSTRUMENT" : value == 1 ? "ONE-SHOT" : value == 2 ? "LOOP" : value == 3 ? "PING-PONG" : "NOTHING");
        default:     return "";
    }
}

// The list's heading: what the cell's own value does, while the cursor is on its command.
inline std::string fx_helper_title(const FxHelperState& s) {
    if (songcore::is_engine_cmd(s.cellCode) && s.cellCode != songcore::FX_SLE && s.selected_effect_code() == s.cellCode) {
        const bool rack = songcore::is_rack_cmd(s.cellCode) || songcore::is_track_cmd(s.cellCode);
        const std::string code = songcore::effect_name(s.cellCode), name = synth_command_name(s.synth, s.cellCode);
        if (rack && name == "EMPTY") return code + ": EMPTY SLOT";
        if (!rack && s.synth.model == SynthTarget::kNotSynth) return code + ": NOT A SYNTH";
        if (s.synth.model >= 0 && name.empty()) return code + ": NO SUCH KNOB";
        const std::string value = synth_caps(synth_command_value(s.synth, s.cellCode, s.cellValue)), all = code + " " + name + " " + value;
        return name.empty() ? code + " " + value : all.size() <= 32 ? all : code + " " + value;
    }
    const std::string words = s.selected_effect_code() == s.cellCode ? fx_value_words(s.cellCode, s.cellValue) : "";
    return words.empty() ? "EFFECT" : words;
}

// The highlighted effect's lines (a cell holds a code, so through `effect_type_index`).
inline std::vector<std::string> fx_description_lines(const FxHelperState& s) {
    static const std::vector<std::string> kNone{"---", "No effect"};
    const int code = s.selected_effect_code();
    if (studio::granular::step::isFx(code)) {
        static const auto lines = [] {
            std::vector<std::vector<std::string>> descriptions;
            for (const auto& cmd : studio::granular::step::kCommands)
                descriptions.push_back({std::string(cmd.name) + "  " + cmd.title, cmd.range,
                                        cmd.response, "Phrase only / this track"});
            return descriptions;
        }();
        return lines[static_cast<std::size_t>(code - studio::granular::step::kFirstFx)];
    }
    if (songcore::is_track_cmd(code) && s.synth.onTrack) {
        std::vector<std::string> out = effect_descriptions()[static_cast<size_t>(songcore::effect_type_index(code))];
        out[0] = std::string(songcore::effect_name(code)) + " " + synth_command_name(s.synth, code);
        return out;
    }
    if (songcore::is_synth_cmd(code) && s.synth.model != SynthTarget::kUnknown) {
        std::vector<std::string> out = effect_descriptions()[static_cast<size_t>(songcore::effect_type_index(code))];
        if (code == songcore::FX_SLE) return out;
        if (songcore::is_rack_cmd(code)) { out[0] = std::string(songcore::effect_name(code)) + " " + synth_command_name(s.synth, code); return out; }
        if (s.synth.model == SynthTarget::kNotSynth) { out.back() = "NOT A SYNTH: it does nothing"; return out; }
        const std::string name = synth_command_name(s.synth.model, code);
        if (name.empty()) { out.back() = "This synth has no such knob"; return out; }
        out[0] = std::string(songcore::effect_name(code)) + " " + name;
        if (const int n = synth_command_choices(s.synth.model, code); n > 0) out[1] = "00-" + songcore::hex2(n - 1) + " picks one, held till the";
        if (synth_command_slow(s.synth.model, code)) {
            out[0] += " (STEP ONLY)";
            out[3] = "once a step at most, no glide";
        }
        return out;
    }
    const auto& all = effect_descriptions();
    const int   i   = songcore::effect_type_index(code);
    if (i < 0 || i >= static_cast<int>(all.size())) return kNone;
    return all[static_cast<size_t>(i)];
}

}  // namespace pt::ui
