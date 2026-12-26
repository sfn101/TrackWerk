// The six themes' GROOVE, SCALE, CHORD, INST POOL, MODS, EFFECTS and EQ (specs/themes.md). Contents,
// cursor and keys are the modules'; how they look is the theme's.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "songcore/chords.h"
#include "songcore/effects.h"
#include "songcore/groove_bank.h"
#include "songcore/scales.h"
#include "ui/fx_preset_bank.h"
#include "ui/helpers.h"
#include "ui/modules/chord_editor.h"
#include "ui/modules/effects_editor.h"
#include "ui/modules/eq_editor.h"
#include "ui/modules/groove_editor.h"
#include "ui/modules/instrument_pool.h"
#include "ui/modules/modulation.h"
#include "ui/modules/scale_editor.h"
#include "ui/parts_dx.h"
#include "ui/screens_dx_parts.h"
#include "ui/song_pointer.h"

namespace pt::ui {
namespace {

using songcore::hex2;

constexpr int ROW = 25;   // a control's height

// A page beside the sidebar: its frame, and the accent its values and cursor take.
struct Page {
    Dx   d;
    Rect r;
    int  track;
    int  px(int n) const { return d.l.px(n); }
    int  right() const { return r.x + r.w - d.l.px(6); }
    void control(const std::string& label, const std::string& value, int x, int y, int w, bool cursor, float bar = -1.f) const {
        d.p.control(d.c, d.l, label, value, x, y, d.c.row_w(w), bar, cursor, track);
    }
    void note(const std::string& s, int x, int y, int w) const { d.text(dx_fit(d, s, w), x, y, d.l.label_ink()); }
    // SAVE and LOAD, side by side, ending at `end`. Returns where they start.
    int  save_load(int end, int y, bool save, bool load) const {
        const int w = px(58), h = px(21);
        d.p.button(d.c, d.l, "SAVE", end - 2 * w - px(8), y + px(2), w, h, save, track);
        d.p.button(d.c, d.l, "LOAD", end - w, y + px(2), w, h, load, track);
        return end - 2 * w - px(8);
    }
};

Page page(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p, const std::string& title, const std::string& subtitle = "") {
    SidebarInfo si = sidebar_info(s, -1);
    si.subtitle = subtitle;
    const Rect r = p.frame(c, l, title, -1, si);
    return {Dx{c, l, p}, r, std::max(0, pointer_track(s))};
}

// A name, "----" for none, "*" after it once its values were changed.
std::string marked(const std::string& name, bool changed) { return (name.empty() ? "----" : name) + (changed ? " *" : ""); }

float byte(int v) { return float(std::clamp(v, 0, 255)) / 255.f; }

// ─── GROOVE ──────────────────────────────────────────────────────────────────────────────────────

void draw_groove(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    const songcore::Groove& g = s.project->grooves[static_cast<size_t>(s.currentGroove)];
    const Page pg = page(c, s, l, p, "GROOVE " + hex2(s.currentGroove));
    const Rect& r = pg.r;
    const int rowH = pg.px(22), cellH = pg.px(19), y0 = r.y + pg.px(24);
    const int cx = r.x + pg.px(26), bx = cx + pg.px(64), bw = pg.px(l.wide ? 150 : 90);
    const int len = std::max(1, songcore::groove_active_length(g));
    const bool onSteps = s.grooveCursorColumn != GROOVE_COL_PANEL;
    const int here = std::clamp(s.grooveCursorRow, 0, 15);

    int most = songcore::groove_ticks_per_step(g);
    for (int i = 0; i < len; ++i) most = std::max(most, g.steps[static_cast<size_t>(i)]);
    p.column_head(c, l, "TICKS", cx + pg.px(4), r.y, 0, -1, onSteps);
    for (int i = 0; i < 16; ++i) {
        const int v = g.steps[static_cast<size_t>(i)], y = y0 + i * rowH;
        const bool off = v < 0, cursor = onSteps && i == here;
        p.row_label(c, l, hex1(i), r.x, y, pg.px(20), i % 4 == 0, cursor, false, false);
        p.cell(c, l, off ? "--" : hex2(v), cx, y, pg.px(52), cellH, cursor ? CellState::CURSOR : off ? CellState::EMPTY : i >= len ? CellState::DIM : CellState::NORMAL, pg.track);
        if (!off && i < len) p.meter(c, l, bx, y + pg.px(6), bw, pg.px(8), float(v) / float(std::max(1, most)), pg.track);
    }

    const int x = bx + bw + pg.px(28), w = pg.right() - x;
    const auto on = [&](int row, int col = -1) { return !onSteps && s.groovePanelRow == row && (col < 0 || s.groovePanelColumn == col); };
    int y = r.y;
    pg.control("NAME", marked(songcore::groove_display_name(g), songcore::groove_differs_from_its_name(g)), x, y, w, on(GROOVE_PANEL_NAME));
    y += pg.px(30);
    pg.save_load(pg.right(), y, on(GROOVE_PANEL_FILE, 0), on(GROOVE_PANEL_FILE, 1));
    pg.note("FILE", x, y + pg.px(7), w);
    y += pg.px(36);
    const int swing = groove_swing_tenths(g, here, s.grooveQuantize), ppq = songcore::groove_ticks_per_step(g) * 4;
    std::string quantize = groove_quantize_label(s.grooveQuantize);
    quantize.erase(quantize.find_last_not_of(' ') + 1);
    pg.control("QUANTIZE", quantize, x, y, w, on(GROOVE_PANEL_QNT)), y += pg.px(30);
    pg.control("SWING", std::to_string(swing / 10) + "." + std::to_string(swing % 10) + "%", x, y, w, on(GROOVE_PANEL_SWG)), y += pg.px(30);
    pg.control("TICKS A BEAT", std::to_string(ppq), x, y, w, on(GROOVE_PANEL_PPQ)), y += pg.px(30);
    pg.control("LENGTH", hex2(len), x, y, w, false), y += pg.px(44);

    // One bar of it: each step as wide as it lasts, over the plain sixteenths.
    p.section(c, l, "1 BAR", x, y, w, pg.track);
    std::vector<DxBlock> bar;
    float total = 0.f, at = 0.f;
    for (int i = 0; i < 16; ++i) total += float(std::max(0, g.steps[static_cast<size_t>(i % len)]));
    if (total > 0.f) for (int i = 0; i < 16; ++i) {
        const float part = float(std::max(0, g.steps[static_cast<size_t>(i % len)])) / total;
        if (part > 0.f) bar.push_back({at, 0.f, std::max(.004f, part - .012f), .62f, onSteps && i % len == here ? BlockTone::LIT : BlockTone::NORMAL});
        at += part;
    }
    for (int i = 0; i <= 16; ++i) bar.push_back({std::min(.995f, float(i) / 16.f), .72f, .002f, i % 4 ? .12f : .28f, BlockTone::QUIET});
    p.blocks(c, l, bar, {x, y + pg.px(24), w, pg.px(70)}, pg.track);
    pg.note("16 STEPS", x, y + pg.px(100), w);
}

// ─── SCALE ───────────────────────────────────────────────────────────────────────────────────────

std::string pitch_class_name(int pc) {
    std::string n = songcore::NOTE_NAMES[songcore::scale_mod12(pc)];
    if (!n.empty() && n.back() == '-') n.pop_back();
    return n;
}

void draw_scale(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    const songcore::Scale& sc = s.project->scales[static_cast<size_t>(s.currentScale)];
    const Page pg = page(c, s, l, p, "SCALE " + hex2(s.currentScale));
    const Rect& r = pg.r;
    const int key = s.project->scaleKey;
    unsigned sounding = 0;
    for (const songcore::Note& n : s.trackNotes) if (const int m = n == songcore::Note::EMPTY() ? -1 : songcore::note_to_midi(n); m >= 0) sounding |= 1u << songcore::scale_mod12(m);

    // The twelve notes from the root, on the left.
    const int rowH = pg.px(28), cellH = pg.px(19), y0 = r.y + pg.px(28), cx = r.x + pg.px(54);
    p.column_head(c, l, "NOTE", r.x, r.y, 0, -1, false);
    p.column_head(c, l, "USE", cx + pg.px(13), r.y, 0, -1, s.scaleCursorRow >= 2 && s.scaleCursorColumn == 0);
    const int tx = cx + pg.px(56);
    p.column_head(c, l, "TUNE", tx + pg.px(8), r.y, 0, -1, s.scaleCursorRow >= 2 && s.scaleCursorColumn == SCALE_DEGREE_COL_TUNE);
    for (int i = 0; i < 12; ++i) {
        const int y = y0 + i * rowH, pc = songcore::scale_mod12(key + i);
        const bool in = sc.enabled[static_cast<size_t>(i)], cursor = s.scaleCursorRow == i + 2;
        p.row_label(c, l, pitch_class_name(pc), r.x - pg.px(4), y, pg.px(46), i == 0, cursor, sounding >> pc & 1u, false);
        p.cell(c, l, in ? "ON" : "--", cx, y, pg.px(52), cellH, cursor && s.scaleCursorColumn == 0 ? CellState::CURSOR : in ? CellState::NORMAL : CellState::EMPTY, pg.track);
        const int cents = sc.offset[static_cast<size_t>(i)];
        p.cell(c, l, scale_tune_text(cents), tx, y, pg.px(52), cellH,
               cursor && s.scaleCursorColumn == SCALE_DEGREE_COL_TUNE ? CellState::CURSOR : cents ? CellState::NORMAL : CellState::EMPTY, pg.track);
    }

    const int x = cx + pg.px(l.wide ? 156 : 126), w = pg.right() - x, count = songcore::scale_degree_count(sc);
    int y = r.y;
    const bool onName = s.scaleCursorRow == 0;
    pg.control("NAME", marked(songcore::scale_display_name(sc), songcore::scale_differs_from_its_name(sc)), x, y, w, onName && s.scaleCursorColumn == 0);
    y += pg.px(30);
    pg.save_load(pg.right(), y, onName && s.scaleCursorColumn == 1, onName && s.scaleCursorColumn == 2);
    pg.note("FILE", x, y + pg.px(7), w);
    y += pg.px(36);
    pg.control("KEY", pitch_class_name(key), x, y, w, s.scaleCursorRow == 1), y += pg.px(30);
    pg.control("NOTES", std::to_string(count), x, y, w, false), y += pg.px(48);

    std::vector<DxPianoKey> keys(12);
    for (int i = 0; i < 12; ++i) {
        DxPianoKey& k = keys[static_cast<size_t>(songcore::scale_mod12(key + i))];
        k.on = sc.enabled[static_cast<size_t>(i)];
        k.root = i == 0;
        k.cursor = s.scaleCursorRow == i + 2;
        k.lit = sounding >> songcore::scale_mod12(key + i) & 1u;
    }
    p.section(c, l, "KEYS", x, y, w, pg.track);
    p.keyboard(c, l, keys, {x, y + pg.px(26), w, pg.px(130)}, pg.track);
    pg.note("THE BAR MARKS THE ROOT, " + pitch_class_name(key), x, y + pg.px(170), w);
}

// ─── CHORD ───────────────────────────────────────────────────────────────────────────────────────

void draw_chord(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    const songcore::Project& pr = *s.project;
    const songcore::Chord& ch = pr.chords[static_cast<size_t>(s.currentChord)];
    const int bank = s.currentChord / songcore::CHORD_BANK_SIZE, slot = s.currentChord % songcore::CHORD_BANK_SIZE;
    const std::string command = songcore::effect_name(songcore::chord_fx_for_bank(bank));
    const int used = chord_usage(pr, s.currentChord);
    const Page pg = page(c, s, l, p, command + " CHORD " + hex2(slot),
                         used ? "USED ON " + std::to_string(used) + (used == 1 ? " STEP" : " STEPS") : "NOT USED");
    const Rect& r = pg.r;
    const int gap = pg.px(28), w = (r.w - pg.px(6) - gap) / 2, x2 = r.x + w + gap;
    const auto on = [&](int row) { return s.chordCursorRow == row; };
    const auto interval = [](int v) { return std::string(v < 0 ? "" : "+") + std::to_string(v); };

    int y = r.y;
    pg.control("BANK", std::to_string(bank + 1), r.x, y, w, on(CHORD_BANK_ROW));
    pg.control("SLOT", hex2(slot), x2, y, w, on(CHORD_SLOT_ROW));
    y += pg.px(28);
    pg.note("PLAYED BY " + command, r.x, y, w);
    pg.note(command + " " + hex1(slot) + "y PLAYS IT", x2, y, w);
    y += pg.px(28);
    const bool onName = on(CHORD_NAME_ROW);
    pg.control("NAME", marked(ch.name, songcore::chord_differs_from_its_name(ch)), r.x, y, w, onName && s.chordCursorColumn == CHORD_NAME_COL_NAME);
    pg.save_load(pg.right(), y, onName && s.chordCursorColumn == CHORD_NAME_COL_SAVE, onName && s.chordCursorColumn == CHORD_NAME_COL_LOAD);
    y += pg.px(40);

    p.section(c, l, "NOTES", r.x, y, w, pg.track);
    p.section(c, l, "START PLAYS", x2, y, w, pg.track);
    y += pg.px(20);
    for (int k = 0; k < 4; ++k) {
        const bool filled = k < static_cast<int>(ch.notes.size());
        const int v = filled ? ch.notes[static_cast<size_t>(k)] : 0, ny = y + k * pg.px(26);
        pg.control("NOTE " + std::to_string(k + 1), filled ? interval(v) : "--", r.x, ny, w, on(CHORD_NOTE_ROW + k));
        if (filled) pg.d.text(songcore::chord_interval_name(v), r.x + pg.px(84), ny + pg.px(7), l.kind == ThemeKind::TRANSIT ? l.pal.label : l.label_ink());   // TRANSIT: on the row's pill
    }
    if (ch.notes.size() > 4) pg.note("+" + std::to_string(ch.notes.size() - 4) + " MORE NOT PLAYED", x2, y + 3 * pg.px(26) + pg.px(7), w);
    pg.control("VOICING", songcore::chord_layout_name(s.chordVoicing), x2, y, w, on(CHORD_VOICING_ROW));
    pg.control("SOUND", chord_sound_name(s.chordSound), x2, y + pg.px(26), w, on(CHORD_SOUND_ROW));
    if (s.chordSound == CHORD_SOUND_INST) pg.note("THE CURRENT INSTRUMENT", x2, y + 2 * pg.px(26) + pg.px(7), w);
    y += 4 * pg.px(26) + pg.px(16);

    // Three octaves from the root: the chord's notes, the song's scale as dots, the key cursor.
    const bool onKeys = on(CHORD_KEYS_ROW);
    const unsigned mask = chord_scale_mask(pr);
    std::vector<DxPianoKey> keys(CHORD_KEY_COUNT);
    bool here = false;
    for (const int n : ch.notes) if (n >= 0 && n < CHORD_KEY_COUNT) keys[static_cast<size_t>(n)].on = true, here |= n == s.chordKeyCursor;
    for (int k = 0; k < CHORD_KEY_COUNT; ++k) {
        keys[static_cast<size_t>(k)].dot = mask >> (k % 12) & 1u;
        keys[static_cast<size_t>(k)].cursor = onKeys && k == s.chordKeyCursor;
    }
    keys[0].root = true;
    p.section(c, l, "KEYS", r.x, y, r.w - pg.px(6), pg.track);
    p.keyboard(c, l, keys, {r.x, y + pg.px(26), r.w - pg.px(6), pg.px(92)}, pg.track);
    std::string line;
    if (onKeys) {
        line = "KEY " + interval(s.chordKeyCursor) + " " + songcore::chord_interval_name(s.chordKeyCursor) + "   A: " +
               (s.chordKeyCursor == 0 ? "THE ROOT STAYS" : here ? "REMOVE IT"
                : ch.notes.size() >= static_cast<size_t>(songcore::CHORD_MAX_NOTES) ? "4 NOTES MAX" : "ADD IT");
    } else {
        int notes[songcore::CHORD_MAX_NOTES] = {};
        const int n = songcore::chord_voicing(songcore::chord_shape(ch), s.chordVoicing, notes);
        line = "START PLAYS";
        for (int i = 0; i < std::min<int>(n, songcore::CHORD_MAX_NOTES); ++i) line += "  " + songcore::note_name(songcore::note_from_midi(60 + notes[i]));
    }
    pg.note(line, r.x, y + pg.px(130), r.w);
}

// ─── INST POOL ───────────────────────────────────────────────────────────────────────────────────

void draw_pool(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    const songcore::Project& pr = *s.project;
    const int count = static_cast<int>(pr.instruments.size()), shown = 16;
    const int first = std::clamp(s.currentInstrument - 8, 0, std::max(0, count - shown));
    const Page pg = page(c, s, l, p, "INST POOL", s.caps.debug ? "RAM " + megabytes_str(s.sampleRamBytes) : "");
    const Rect& r = pg.r;
    const int rowH = pg.px(22), cellH = pg.px(19), y0 = r.y + pg.px(24);
    const int nx = r.x + pg.px(42), cw = pg.px(l.wide ? 80 : 58), x0 = pg.right() - 4 * cw, typeX = nx + pg.px(210);
    static const char* const HEADS[4] = {"VOL", "REV", "DEL", "EQ"};
    p.column_head(c, l, "NAME", nx, r.y, 0, -1, s.poolCursorColumn == 0);
    if (l.wide) p.column_head(c, l, "TYPE", typeX, r.y, 0, -1, false);
    for (int k = 0; k < 4; ++k) p.column_head(c, l, HEADS[k], x0 + k * cw + (cw - p.text_width(l, HEADS[k], 12)) / 2, r.y, 0, -1, s.poolCursorColumn == k + 1);
    c.mark_scroll(3, r.x, y0, r.w, shown * rowH, first * rowH);
    for (int i = 0; i < shown && first + i < count; ++i) {
        const songcore::Instrument& ins = pr.instruments[static_cast<size_t>(first + i)];
        const int y = y0 + i * rowH;
        const bool row = first + i == s.currentInstrument, free = songcore::instrument_is_free(ins);
        p.row_label(c, l, hex2(first + i), r.x, y, pg.px(28), i % 4 == 0, row, false, false);
        const std::string name = songcore::instrument_has_default_name(ins) ? (free ? "--" : "NO NAME") : ins.name;
        const bool on = row && s.poolCursorColumn == 0, quiet = songcore::instrument_has_default_name(ins);
        const int room = (l.wide ? typeX : x0) - nx - pg.px(12), size = p.text_width(l, name, 18) <= room ? 18 : 12;   // a long name is small, not cut
        const std::string fit = dx_fit(pg.d, name, room, size);
        if (on) {   // the block hugs the name
            p.cell(c, l, "", nx - pg.px(4), y, p.text_width(l, fit, size) + pg.px(8), cellH, CellState::CURSOR, pg.track);
        }
        p.text(c, l, fit, nx, y + pg.px(size == 18 ? 3 : 5), on ? (l.kind == ThemeKind::DESKTOP ? l.pal.ground : l.ink_on(p.cursor_fill(l, pg.track))) : quiet ? l.empty_ink() : pg.d.ink(), size);   // DESKTOP: a dark cursor
        if (l.wide && !free) p.text(c, l, songcore::instrument_type_name(ins.instrumentType), typeX, y + pg.px(5), l.label_ink(), 12);
        const int v[4] = {ins.volume, ins.reverbSend, ins.delaySend, ins.eqSlot};
        for (int k = 0; k < 4; ++k) {
            const bool cur = row && s.poolCursorColumn == k + 1;
            p.cell(c, l, v[k] < 0 ? "--" : hex2(v[k]), x0 + k * cw + (cw - pg.px(48)) / 2, y, pg.px(48), cellH,
                   cur ? CellState::CURSOR : v[k] < 0 || free ? CellState::EMPTY : k > 0 && k < 3 && !v[k] ? CellState::SOFT : CellState::NORMAL, pg.track);
        }
    }
}

// ─── MODS ────────────────────────────────────────────────────────────────────────────────────────

void draw_mods(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    const songcore::Instrument& ins = s.project->instruments[static_cast<size_t>(s.currentInstrument)];
    const Page pg = page(c, s, l, p, "MODS " + hex2(s.currentInstrument), songcore::instrument_has_default_name(ins) ? "" : ins.name);
    const Rect& r = pg.r;
    const int gap = pg.px(24), w = (r.w - pg.px(6) - gap) / 2, high = pg.px(206), step = pg.px(26);
    for (int i = 0; i < 4 && i < static_cast<int>(ins.modSlots.size()); ++i) {
        const songcore::ModSlot& m = ins.modSlots[static_cast<size_t>(i)];
        const int x = r.x + (i % 2) * (w + gap), y = r.y + (i / 2) * high;
        const int rows = songcore::mod_slot_row_count(m);
        const bool here = s.modCursorPair * 2 + s.modCursorSide == i, wave = rows > 4;
        const std::vector<std::string>& labels = mod_row_labels(m.type);
        const int cw = wave ? pg.px(l.wide ? 168 : 126) : w;
        p.section(c, l, "MOD " + std::to_string(i + 1), x, y, w, pg.track);
        for (int k = 0; k < rows && k < static_cast<int>(labels.size()); ++k) {
            std::string v = mod_row_value(m, k, i);
            if (v.rfind("\xE2\x86\x92", 0) == 0) v = "TO " + v.substr(3);   // an arrow would look like a play mark
            pg.control(labels[static_cast<size_t>(k)], v, x, y + pg.px(18) + k * step, cw, here && s.modCursorRow == k, k == 2 ? byte(m.amount) : -1.f);
        }
        if (!wave) continue;
        DxPlot shape;
        const std::vector<float> pts = mod_shape_points(m);
        for (size_t n = 0; n < pts.size(); ++n) shape.line.push_back({float(n) / float(pts.size() - 1), pts[n]});
        p.plot(c, l, shape, {x + cw + pg.px(18), y + pg.px(22), w - cw - pg.px(18), pg.px(l.wide ? 120 : 80)}, pg.track);
    }
}

// ─── EFFECTS ─────────────────────────────────────────────────────────────────────────────────────

// A hit, the pre-delay gap, then a grainy tail falling at DCAY's rate. A sketch from the settings, as the module draws it.
std::vector<DxBlock> reverb_picture(const songcore::Project& p) {
    std::vector<DxBlock> b{{0.f, 0.f, .012f, 1.f, BlockTone::LIT}};
    const float gap = .03f + float(p.reverbPreDelay) / 1275.f, tau = .08f + .9f * byte(p.reverbFeedback);
    uint32_t seed = 0xC0FFEEu;
    constexpr int BARS = 72;
    for (int i = 0; i < BARS; ++i) {
        const float x = float(i) / BARS;
        if (x < gap) continue;
        seed = seed * 1664525u + 1013904223u;
        const float a = std::sqrt(std::exp(-(x - gap) / tau)) * (.6f + .4f * float(seed >> 24) / 255.f);
        b.push_back({x, 1.f - a, .55f / BARS, a});
    }
    return b;
}

// The hit and its echoes, TIME apart, FDBK smaller each; PONG hangs every other one from the top.
std::vector<DxBlock> delay_picture(const songcore::Project& p) {
    static constexpr float BEATS[12] = {4.f, 2.f, 1.f, .5f, .25f, .125f, 2.f / 3, 1.f / 3, 1.f / 6, 1.5f, .75f, .375f};
    const float span = p.delaySync ? BEATS[std::clamp(p.delayTime, 0, 11)] / 4.f : float(std::max(p.delayTime, 1)) / 255.f;
    const float step = std::max(.03f, span * .35f), fb = byte(p.delayFeedback);
    std::vector<DxBlock> b;
    float amp = 1.f;
    for (float x = 0.f; x < .985f && amp > .04f; x += step, amp *= fb) {
        const float h = std::sqrt(amp);
        b.push_back({x, p.delayPong && b.size() % 2 ? 0.f : 1.f - h, .014f, h, b.empty() ? BlockTone::LIT : BlockTone::NORMAL});
    }
    return b;
}

void draw_effects(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    const songcore::Project& pr = *s.project;
    const Page pg = page(c, s, l, p, "EFFECTS");
    const Rect& r = pg.r;
    const int gap = pg.px(24), pic = l.wide ? pg.px(216) : 0, all = r.w - pg.px(6) - (pic ? pic + gap : 0), w = (all - gap) / 2;
    const auto cell = [&](EffectsRow row, int x, int y) {
        const bool cur = s.effectsCursorRow == static_cast<int>(row);
        const bool unread = !reverb_algo_reads_size_and_mod(pr.reverbAlgo);
        const auto num = [&](const char* name, int v, bool idle = false) {
            pg.control(name, hex2(v), x, y, w, cur, idle ? -1.f : byte(v));
            if (idle) pg.note("NOT USED", x + pg.px(48), y + pg.px(7), w - pg.px(90));
        };
        const auto eq = [&](int v) { pg.control("INP EQ", v < 0 ? "--" : hex2(v), x, y, w, cur); };
        switch (row) {
            case EffectsRow::MASTER_TYPE: pg.control("TYPE", pr.masterBusFx == 0 ? "OTT" : "DUST", x, y, w, cur); break;
            case EffectsRow::REV_ALGO:    pg.control("ALGO", reverb_algo_name(pr.reverbAlgo), x, y, w, cur); break;
            case EffectsRow::REV_SIZE:    num("SIZE", pr.reverbSize, unread); break;
            case EffectsRow::REV_PRE:     num("PRE", pr.reverbPreDelay); break;
            case EffectsRow::REV_DECAY:   num("DCAY", pr.reverbFeedback); break;
            case EffectsRow::REV_WIDE:    num("WIDE", pr.reverbWidth); break;
            case EffectsRow::REV_DAMP:    num("DAMP", pr.reverbDamp); break;
            case EffectsRow::REV_MOD:     num("MOD", pr.reverbMod, unread); break;
            case EffectsRow::REV_EQ:      eq(pr.reverbInputEq); break;
            case EffectsRow::DLY_PONG:    pg.control("PONG", pr.delayPong ? "ON" : "OFF", x, y, w, cur); break;
            case EffectsRow::DLY_TIME:
                if (pr.delaySync) pg.control("TIME", EffectModule::delay_sync_names()[static_cast<size_t>(std::clamp(pr.delayTime, 0, 11))], x, y, w, cur);
                else num("TIME", pr.delayTime);
                break;
            case EffectsRow::DLY_TONE:    num("TONE", pr.delayTone); break;
            case EffectsRow::DLY_FDBK:    num("FDBK", pr.delayFeedback); break;
            case EffectsRow::DLY_WOBBLE:  num("WOBL", pr.delayWobble); break;
            case EffectsRow::DLY_REV:     num("REV", pr.delayReverbSend); break;
            case EffectsRow::DLY_EQ:      eq(pr.delayInputEq); break;
            default: break;
        }
    };
    static const char* const NAMES[EFFECTS_SECTION_COUNT] = {"MASTER", "REVERB", "DELAY"};
    int y = r.y, section = -1;
    int picY[2] = {};
    for (const EffectsDisplayLine& line : EFFECTS_DISPLAY_LINES) {
        const int sec = static_cast<int>(effects_row_section(line.cell[0]));
        if (sec != section) {
            if (section >= 0) y += pg.px(l.wide ? 16 : 6);
            p.section(c, l, NAMES[section = sec], r.x, y, all, pg.track);
            if (sec > 0) picY[sec - 1] = y;
            y += pg.px(18);
        }
        if (line.count == 3) {
            const bool rev = line.cell[0] == EffectsRow::REV_TYPE;
            const auto cur = [&](int k) { return s.effectsCursorRow == static_cast<int>(line.cell[k]); };
            const std::string name = rev ? reverb_preset_display_name(pr) : delay_preset_display_name(pr);
            pg.control("PRESET", marked(name, rev ? reverb_preset_differs_from_its_name(pr) : delay_preset_differs_from_its_name(pr)), r.x, y, w, cur(0));
            pg.save_load(r.x + all, y, cur(1), cur(2));
        } else {
            for (int k = 0; k < line.count; ++k) cell(line.cell[k], r.x + k * (w + gap), y);
        }
        y += pg.px(ROW);
    }
    // What each does to a hit: beside its section when there is room, else along the foot.
    for (const int k : {0, 1}) {
        const Rect at = pic ? Rect{r.x + all + gap, picY[k] + pg.px(24), pic, pg.px(112)}
                            : Rect{r.x + k * (w + gap), y + pg.px(12), w, r.y + r.h - y - pg.px(14)};
        p.blocks(c, l, k ? delay_picture(pr) : reverb_picture(pr), at, pg.track);
    }
}

// ─── EQ ──────────────────────────────────────────────────────────────────────────────────────────

void draw_eq(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    const songcore::EqPreset& eq = s.project->eqPresets[static_cast<size_t>(s.eq.slotIndex)];
    std::string caller;
    switch (s.eq.caller.kind) {
        case EqCallerContext::Kind::MASTER:           caller = "MASTER"; break;
        case EqCallerContext::Kind::REVERB_IN:        caller = "REVERB INPUT"; break;
        case EqCallerContext::Kind::DELAY_IN:         caller = "DELAY INPUT"; break;
        case EqCallerContext::Kind::INSTRUMENT:       caller = "INSTRUMENT " + hex2(s.eq.caller.instrId); break;
        case EqCallerContext::Kind::SAMPLE_EDITOR_FX: caller = "SAMPLE"; break;
    }
    const Page pg = page(c, s, l, p, "EQ " + hex2(s.eq.slotIndex), caller);
    const Rect& r = pg.r;
    const int w = r.w - pg.px(6), left = r.x + pg.px(30), pw = r.x + w - left, top = r.y + pg.px(4), ph = pg.px(220);
    const auto dbY = [&](int db) { return top + ph / 2 - db * ph / int(2 * EqModule::VIS_DB); };

    // The sound going through it, behind the grid and the curve.
    if (s.eqSpectrum && s.eqSpectrumCount >= 2) {
        std::vector<DxBlock> bars;
        constexpr int BARS = 96;
        for (int i = 0; i < BARS; ++i) {
            const int a = i * s.eqSpectrumCount / BARS, b = std::max(a + 1, (i + 1) * s.eqSpectrumCount / BARS);
            float m = 0.f;
            for (int k = a; k < b && k < s.eqSpectrumCount; ++k) m = std::max(m, s.eqSpectrum[k]);
            m = std::clamp(m, 0.f, 1.f);
            if (m * float(ph) >= 1.f) bars.push_back({float(i) / BARS, 1.f - m, .7f / BARS, m, BlockTone::QUIET});
        }
        p.blocks(c, l, bars, {left, top, pw, ph}, pg.track);
    }
    std::vector<DxBlock> grid;
    for (const int db : {-12, -6, 0, 6, 12}) {
        const std::string n = (db > 0 ? "+" : "") + std::to_string(db);
        pg.d.text(n, left - pg.px(6) - pg.d.width(n), dbY(db) - pg.px(5), l.label_ink());
        grid.push_back({0.f, float(dbY(db) - top) / float(ph), 1.f, .001f, BlockTone::QUIET});
    }
    static constexpr std::pair<int, const char*> MARKS[] = {{20, "20"}, {100, "100"}, {500, "500"}, {1000, "1K"}, {2000, "2K"}, {5000, "5K"}, {10000, "10K"}, {20000, "20K"}};
    for (const auto& [hz, name] : MARKS) {
        const int x = left + int(std::log(float(hz) / 20.f) / std::log(1000.f) * float(pw - 1)), tw = pg.d.width(name);
        grid.push_back({float(x - left) / float(pw), 0.f, .001f, 1.f, BlockTone::QUIET});
        if (hz == 10000 && x + tw / 2 + pg.px(6) > left + pw - pg.d.width("20K")) continue;   // no room beside 20K
        pg.d.text(name, std::clamp(x - tw / 2, left, left + pw - tw), top + ph + pg.px(5), l.label_ink());
    }
    p.blocks(c, l, grid, {left, top, pw, ph}, pg.track);
    DxPlot curve;
    constexpr int POINTS = 180;
    const auto level = [&](float hz) { return .5f + EqModule::combined_gain_db(eq.bands, hz, float(s.eqSampleRate)) / (2.f * EqModule::VIS_DB); };
    for (int i = 0; i <= POINTS; ++i) curve.line.push_back({float(i) / POINTS, level(20.f * std::pow(1000.f, float(i) / POINTS))});
    curve.middle = true;
    const int band = std::clamp(s.eq.cursor_band(), 0, 2), param = s.eq.cursor_param();
    for (size_t b = 0; b < eq.bands.size(); ++b)
        if (eq.bands[b].type) curve.stops.push_back({byte(eq.bands[b].freq), level(EqModule::freq_hz_from_hex(eq.bands[b].freq))});
    p.plot(c, l, curve, {left, top - pg.px(4), pw, ph + pg.px(7)}, pg.track);

    // The three bands, side by side.
    const int gap = pg.px(24), bw = (w - 2 * gap) / 3, y = top + ph + pg.px(32);
    for (int b = 0; b < 3 && b < static_cast<int>(eq.bands.size()); ++b) {
        const songcore::EqBand& k = eq.bands[static_cast<size_t>(b)];
        const int x = r.x + b * (bw + gap);
        const auto on = [&](int i) { return band == b && param == i; };
        const float db = float(k.gain) / 10.f - 12.f;
        const auto& types = eq_band_type_names();
        p.section(c, l, "BAND " + std::to_string(b + 1), x, y, bw, pg.track);
        pg.control("TYPE", types[static_cast<size_t>(std::clamp(k.type, 0, int(types.size()) - 1))], x, y + pg.px(20), bw, on(0));
        pg.control("FREQ", EqModule::format_freq_hz(EqModule::freq_hz_from_hex(k.freq)), x, y + pg.px(48), bw, on(1), byte(k.freq));
        pg.control("GAIN", EqModule::format_gain_db(db), x, y + pg.px(76), bw, on(2), std::clamp((db + 12.f) / 24.f, 0.f, 1.f));
        pg.control("Q", hex2(k.q), x, y + pg.px(104), bw, on(3), byte(k.q));
    }
}

}  // namespace

bool draw_editor_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    if (s.eq.isOpen) return draw_eq(c, s, l, p), true;
    switch (s.currentScreen) {
        case ScreenType::GROOVE:    draw_groove(c, s, l, p); return true;
        case ScreenType::SCALE:     draw_scale(c, s, l, p); return true;
        case ScreenType::CHORD:     draw_chord(c, s, l, p); return true;
        case ScreenType::INST_POOL: draw_pool(c, s, l, p); return true;
        case ScreenType::MODS:      draw_mods(c, s, l, p); return true;
        case ScreenType::EFFECTS:   draw_effects(c, s, l, p); return true;
        default: return false;
    }
}

}  // namespace pt::ui
