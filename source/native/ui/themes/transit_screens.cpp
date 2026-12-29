// TRANSIT's SONG, CHAIN, PHRASE, INSTRUMENT and MIXER, placed as in the approved drawings
// (specs/themes/pages16-6-transit.png, final16-6-transit.png, screens19-3-mixer.png).

#include "ui/themes/theme_transit.h"

#include "ui/helpers.h"
#include "ui/mixer_cell_layout.h"
#include "ui/modules/instrument_editor.h"
#include "ui/modules/mixer.h"
#include "ui/modules/modulation.h"
#include "ui/screens_dx_parts.h"
#include "ui/song_pointer.h"
#include "ui/style.h"

namespace pt::ui {
namespace transit {
namespace {

constexpr int X = 16, Y = 72, PY = 24, H = 20, ROWS = 16, FX = 3, SONG_ROWS = 256;

struct Page {
    const Pen& p;
    const AppState& s;
    int track, R;
    Argb line;
};

enum class Mark { NONE, CURSOR, SELECTED };
Mark mark_of(const AppState& s, int row, int col) {
    if (row == s.cursorRow && col == s.cursorColumn) return Mark::CURSOR;
    return s.selection_mode() && s.is_cell_selected(row, col) ? Mark::SELECTED : Mark::NONE;
}

// The pill under the cursor or a selected cell; returns the ink on it.
Argb marked(const Pen& p, Mark m, int x, int y, int w, int h, int track, Argb plain) {
    if (m == Mark::NONE) return plain;
    const Argb fill = m == Mark::CURSOR ? p.ink : mix(p.tk(track), p.bg, .45f);
    p.rr(x, y, w, h, 10, fill);
    if (m == Mark::CURSOR) p.c.mark_cursor(x, y, w, h);
    return m == Mark::CURSOR ? p.bg : Pen::on(fill);
}

void none(const Pen& p, int x, int y, int w, Argb k) { p.r(x + w / 2 - 1, y + H / 2 - 1, 3, 3, k); }

// A chain or phrase number in its pill. `plain`: the number alone; `fresh`: not the one of the row above.
void ref(const Pen& p, int x, int y, int w, int v, Mark m, int track, bool fresh, bool plain, bool hollow) {
    const Argb tint = mix(p.tk(track), p.bg, fresh ? .62f : .8f);
    const bool pill = v >= 0 && !hollow && !plain;
    if (v >= 0 && hollow && m == Mark::NONE) p.ol(x, y, w, H, 10, p.dim, p.bg);
    else if (pill && m == Mark::NONE) p.rr(x, y, w, H, 10, tint);
    const Argb ink = pill && contrast_ratio(p.ink, tint) < 3.2f ? Pen::on(tint) : p.ink;
    const Argb k = marked(p, m, x, y, w, H, track, v < 0 ? p.dim : hollow ? p.soft : ink);
    if (v < 0) none(p, x, y, w, k);
    else p.m(hex2(v), x + (w - 24) / 2 + (plain ? 4 : 0), y + (H - 18) / 2, k);   // the song's numbers stand off their line
}

void row_number(const Pen& p, const std::string& s, int x, int w, int r, bool playing) {
    const int y = Y + r * PY;
    if (playing) p.rr(x, y + 1, w, H - 2, 6, p.ink);
    p.tc(s, x, w, y + (H - 12) / 2, playing ? p.bg : r % 4 ? p.soft : p.ink);
}

// Ground, disc, title and subtitle, then the sidebar; `r`: where the top line's free room starts.
int frame(const Pen& p, const AppState& s, const std::string& title, int track, const std::string& sub, int which, bool scope) {
    SidebarInfo si = sidebar_info(s, which);
    si.subtitle = sub;
    { const Canvas::OriginScope whole(p.c, 0); draw_ground(p.c, p.l); }   // under the sidebar too
    int x = 16;
    if (track >= 0) { p.disc(26, 24, 12, num(track + 1), p.tk(track), 12); x = 46; }
    const std::string name = p.fit(title, 230, 18);
    x += p.t(name, x, 16, p.ink, 18) + 14;
    if (!sub.empty()) x += p.t(p.fit(sub, DESIGN_W - 250 - x), x, 21, p.soft) + 10;
    const int o = origin(p.l), a = std::max(x, which == 0 ? 280 : 310), b = DESIGN_W - 122;
    if (scope) p.c.mark_strip({o + a, 12, b - a, 32});
    page_says(p.c, title, track, si, true, {o + 4, 46, DESIGN_W - 124, 416});
    side_list(p, si);
    return x;
}

int transpose_of(const songcore::Chain& ch, int i) {
    return i < static_cast<int>(ch.transposeValues.size()) ? static_cast<int8_t>(ch.transposeValues[static_cast<size_t>(i)]) : 0;
}

const songcore::Phrase* phrase_of(const AppState& s, int id) {
    return id >= 0 && id < static_cast<int>(s.project->phrases.size()) ? &s.project->phrases[static_cast<size_t>(id)] : nullptr;
}
const songcore::PhraseStep* step_of(const songcore::Phrase* ph, int i) {
    return ph && i < static_cast<int>(ph->steps.size()) ? &ph->steps[static_cast<size_t>(i)] : nullptr;
}

struct Fx { int type, value; };
Fx effect_of(const songcore::PhraseStep& st, int f) {
    return f == 0 ? Fx{st.fx1Type, st.fx1Value} : f == 1 ? Fx{st.fx2Type, st.fx2Value} : Fx{st.fx3Type, st.fx3Value};
}

// The phrase's melody as a line of the map: a stop a note, 45-degree bends. `dots`: small solid stops (CHAIN).
void melody(const Pen& p, const songcore::Phrase* ph, double x0, double dx, Argb k, int cursor, bool dots) {
    if (!ph) return;
    const auto high = [](const songcore::Note& n) { return n.octave * 12 + n.pitch; };
    int lo = 999, hi = -1;
    for (const auto& st : ph->steps) if (st.note.pitch >= 0) lo = std::min(lo, high(st.note)), hi = std::max(hi, high(st.note));
    if (hi < 0) return;
    const double per = 24. / std::max(12, hi - lo);
    struct Stop { double x, y; bool on, cur; };
    std::vector<Stop> stops;
    std::vector<Pt> line;
    double lx = -1, ly = 0;
    for (int i = 0; i < ROWS; ++i) {
        const songcore::PhraseStep* st = step_of(ph, i);
        if (!st || st->note.pitch == -1) continue;
        const bool on = st->note.pitch >= 0;
        const double x = x0 + i * dx, y = p.c.tween(0xF3000000u | static_cast<uint32_t>(i), static_cast<int>(on ? std::round(36. - (high(st->note) - lo) * per) : lx < 0 ? 36. : ly));   // an edited note's stop travels to its place
        if (lx >= 0) {
            const double h = std::min(std::abs(y - ly) / 2, (x - lx) / 2), m = (x + lx) / 2;
            line.push_back({m - h, ly});
            line.push_back({m + h, y});
        }
        line.push_back({x, y});
        stops.push_back({x, y, on, i == cursor});
        lx = x; ly = y;
    }
    p.track(line, 3, k);
    for (const Stop& t : stops) {
        if (!t.on) p.track({{t.x, t.y - 5}, {t.x, t.y + 5}}, 3, k);
        else if (t.cur) p.stop(t.x, t.y, 5.5, k, 3.5, p.ink);
        else if (dots) p.ad(t.x, t.y, 3.5, k);
        else p.stop(t.x, t.y, 4, k, 2, p.bg);
    }
}

// The phrases of a chain with their line, from `x`; the cursor only on the page itself.
void chain_rows(const Page& g, const songcore::Chain& ch, int x, bool own) {
    const Pen& p = g.p;
    const AppState& s = g.s;
    const int cx = x + 44, cw = 48, tx = cx + cw + 16, ax = tx + 26 + 58;
    p.t("Phrase", cx, 50, own && s.cursorColumn == 1 ? p.ink : p.soft);
    p.t("Transpose", tx + 2, 50, own && s.cursorColumn == 2 ? p.ink : p.soft);
    p.r(ax, Y, 1, 15 * PY + H, p.dim);
    int last = -1;
    for (int r = 0; r < ROWS; ++r) if (songcore::chain_phrase_ref(ch, r) >= 0) last = r;
    if (last > 0) p.track({{x + 32., Y + 10.}, {x + 32., Y + 10. + last * PY}}, 4, g.line);
    if (s.isPlaying) for (const TrackPlayhead& h : s.playheads)
        if (h.chainId == ch.id && h.chainRow >= 0 && h.chainRow <= last) { p.train(x + 32, Y + 10 + h.chainRow * PY); break; }
    int before = -1;
    for (int r = 0; r < ROWS; ++r) {
        const int y = Y + r * PY, v = songcore::chain_phrase_ref(ch, r), t = transpose_of(ch, r);
        const Mark a = own ? mark_of(s, r, 1) : Mark::NONE, b = own ? mark_of(s, r, 2) : Mark::NONE;
        const bool cur = own && r == s.cursorRow;
        bool playing = false;
        if (s.isPlaying) for (const TrackPlayhead& h : s.playheads) playing |= h.chainId == ch.id && h.chainRow == r;
        row_number(p, hex1(r), x, 20, r, playing);
        if (v >= 0 && v != before) p.stop(x + 32, y + 10, cur ? 7 : 6, g.line, 3.5, cur ? p.ink : p.bg);
        before = v;
        ref(p, cx, y, cw, v, a, g.track, true, false, blank_phrase(*s.project, v));
        const Argb k = marked(p, b, tx - 6, y, 36, H, g.track, v < 0 ? p.dim : t ? p.ink : p.soft);
        if (v < 0) { none(p, tx, y, 24, k); continue; }
        p.m(hex2(t & 0xFF), tx, y + (H - 18) / 2, k);
        if (!t) { p.r(ax - 3, y + H / 2 - 1, 7, 3, p.soft); continue; }
        const std::string n = (t > 0 ? "+" : "") + num(t);
        const int nw = p.tw(n), len = std::min(std::abs(t) * 3, t > 0 ? 50 - nw : 50), ny = y + (H - 12) / 2;
        p.r(t > 0 ? ax + 1 : ax - len, y + H / 2 - 4, len, 8, g.line);
        if (t > 0) p.t(n, ax + len + 6, ny, p.soft);
        else if (len + nw + 8 <= 52) p.tr(n, ax - len - 5, ny, p.soft);
        else p.t(n, ax + 6, ny, p.soft);
    }
}

void draw_song(const Page& g) {
    const Pen& p = g.p;
    const AppState& s = g.s;
    const bool wide = p.wide();
    // Wide holds sixteen columns; the song has eight, and the chain under the cursor fills the other half.
    const int first = std::clamp(s.songScrollPosition, 0, SONG_ROWS - ROWS), n = wide ? 16 : 8;
    const int x0 = X + 24 + (wide ? 8 : 12), right = g.R - (wide ? 0 : 12), hy = 50;
    const double cw = double(right - x0 - (wide ? 8 : 0)) / n;
    const int w = wide ? static_cast<int>(cw) - 7 : 36;
    const auto at = [&](int t, int row) {
        const auto& refs = s.project->tracks[static_cast<size_t>(t)].chainRefs;
        return row >= 0 && row < static_cast<int>(refs.size()) ? refs[static_cast<size_t>(row)] : -1;
    };
    p.c.say_rows(hy - 8, Y, PY, ROWS, first, 2);
    song_says(p.c, first, SONG_ROWS);
    p.c.say_column(X, 24, "", true);
    for (int t = 0; t < 8; ++t) p.c.say_column(x0 + int(t * cw) - (wide ? 2 : 9), w + (wide ? 4 : 20), num(t + 1));
    for (int i = 0; i < ROWS; ++i) row_number(p, hex2(first + i), X, 24, i, false);
    if (first > 0) p.t("^", X + 8, hy, p.soft);
    for (int t = 0; t < 8; ++t) {
        const int lx = x0 + static_cast<int>(t * cw), x = wide ? lx : lx + 11, bx = wide ? x + w / 2 : lx;
        const Argb k = p.tk(t);
        p.ad(bx, hy + 3, 9, k);
        p.tc(num(t + 1), bx - 10, 21, hy - 3, Pen::on(k));
        for (int i = 0; i + 1 < ROWS; ++i)
            if (at(t, first + i) >= 0 && at(t, first + i + 1) >= 0)
                p.track({{double(bx), Y + i * PY + 10.}, {double(bx), Y + i * PY + 34.}}, 4, k);
        if (const int i = s.playheads[t].songRow - first; s.isPlaying && i >= 0 && i < ROWS && at(t, first + i) >= 0) p.train(bx, Y + 10 + i * PY);
        for (int i = 0; i < ROWS; ++i) {
            const int row = first + i, y = Y + i * PY, v = at(t, row);
            const Mark m = mark_of(s, row, t + 1);
            const bool fresh = v >= 0 && v != at(t, row - 1);
            if (!wide && fresh) p.stop(bx, y + 10, 6, k, 3.5, m == Mark::CURSOR ? p.ink : p.bg);
            ref(p, x, y, w, v, m, t, fresh, !wide, blank_chain(*s.project, v));
            if (v >= 0 && s.isPlaying && s.playheads[t].songRow == row) p.r(x, y + H - 2, w, 3, p.ink);
        }
    }
    if (!wide) return;
    const int id = at(g.track, s.cursorRow), px = x0 + static_cast<int>(8 * cw) + 8;
    p.rr(px, 54 - 8, g.R - px, 410, 10, p.pan);
    if (id < 0 || id >= static_cast<int>(s.project->chains.size())) { p.t("No chain here", px + 16, Y + 4, p.panSoft); return; }
    Pen q = p;   // the panel's own inks
    q.bg = p.pan, q.ink = p.panInk, q.soft = p.panSoft;
    chain_rows({q, s, g.track, g.R, g.line}, s.project->chains[static_cast<size_t>(id)], px + 12, false);
    p.tr("Chain " + hex2(id), g.R - 12, 50, p.panInk);
}

void draw_chain(const Page& g) {
    const Pen& p = g.p;
    const AppState& s = g.s;
    const bool wide = p.wide();
    const songcore::Chain& ch = s.project->chains[static_cast<size_t>(s.currentChain)];
    p.c.say_rows(48, Y, PY, ROWS);
    p.c.say_column(5, 260, "", true);
    chain_rows(g, ch, X, true);
    const int id = songcore::chain_phrase_ref(ch, std::clamp(s.cursorRow, 0, ROWS - 1));
    const songcore::Phrase* ph = phrase_of(s, id);
    melody(p, ph, 304, (DESIGN_W - 122 - 300 - 8) / 15., g.line, -1, true);

    const int px = X + 262, c0 = px + (wide ? 28 : 36), c1 = px + (wide ? 90 : 108), c2 = px + (wide ? 134 : 168), f0 = px + 184;
    const int fp = (g.R - f0) / FX;
    p.rr(px - 8, 54, g.R - px + 8, 402, 10, p.pan);
    p.t(ph ? "Phrase " + hex2(id) : "No phrase", px, 60, p.panInk);
    p.tr("view only", g.R - 6, 60, p.panSoft);
    p.t("Note", c0, 78, p.panSoft);
    p.t("Vol", c1, 78, p.panSoft);
    p.t("Inst", c2, 78, p.panSoft);
    if (wide) for (int f = 0; f < FX; ++f) p.t("FX" + num(f + 1), f0 + f * fp, 78, p.panSoft);
    for (int r = 0; r < ROWS; ++r) {
        const int y = 94 + r * 22;
        if (r && r % 4 == 0) p.r(px, y - 1, g.R - px - 6, 1, p.dim);
        p.tc(hex1(r), px, 16, y + 4, r % 4 ? p.panSoft : p.panInk);
        const songcore::PhraseStep* st = step_of(ph, r);
        const bool on = st && st->note.pitch != -1;
        if (on) {
            p.m(songcore::note_name(st->note), c0, y + 1, p.panInk);
            if (st->note.pitch >= 0) p.m(hex2(st->volume), c1, y + 1, p.panSoft), p.m(hex2(st->instrument), c2, y + 1, p.panSoft);
        } else none(p, c0, y, 36, p.dim);
        if (wide) for (int f = 0; f < FX; ++f) {
            const Fx e = st ? effect_of(*st, f) : Fx{0, 0};
            if (!e.type) { none(p, f0 + f * fp, y, 24, p.dim); continue; }
            p.t(songcore::effect_name(e.type), f0 + f * fp, y + 4, p.panInk);
            p.m(hex2(e.value), f0 + f * fp + 36, y + 1, p.panSoft);
        }
    }
}

// The phrase a track has at the place of the song you are in, for the notes beside PHRASE.
int phrase_beside(const AppState& s, int track) {
    if (s.isPlaying && s.playheads[track].phraseId >= 0) return s.playheads[track].phraseId;
    const int chain = songcore::chain_at(*s.project, track, pointer_song_row(s));
    return chain < 0 ? -1 : songcore::phrase_at(*s.project, chain, pointer_chain_row(s));
}

void draw_phrase(const Page& g) {
    const Pen& p = g.p;
    const AppState& s = g.s;
    const songcore::Phrase& ph = s.project->phrases[static_cast<size_t>(s.currentPhrase)];
    const bool wide = p.wide();
    const int nx = 52, vx = 106, ix = 140, f0 = 180, pi = 69, right = wide ? 738 : 516;
    const auto head = [&](const char* n, int x, bool cur) { p.t(n, x, 54, cur ? p.ink : p.soft); };
    p.c.say_rows(52, 70, 24, ROWS);
    p.c.say_column(5, 36, "", true);
    p.c.say_column(nx - 7, 50, "", true);
    p.c.say_column(vx - 6, 36, "", true);
    p.c.say_column(ix - 6, 36, "", true);
    for (int f = 0; f < FX; ++f) p.c.say_column(f0 - 5 + f * pi, 67, "FX" + num(f + 1));
    head("Note", nx, false);
    head("Vol", vx, false);
    head("Inst", ix, false);
    for (int f = 0; f < FX; ++f) p.t("FX" + num(f + 1), f0 + f * pi, 54, p.soft);
    for (int r = 4; r < ROWS; r += 4) p.r(16, 82 + r * 24 - 12, right - 16, 1, p.dim);
    p.track({{34, 82}, {34, 442}}, 4, g.line);
    if (s.isPlaying) for (const TrackPlayhead& h : s.playheads)
        if (h.phraseId == ph.id && h.step >= 0 && h.step < ROWS) { p.train(34, 82 + h.step * 24); break; }
    for (int r = 0; r < ROWS; ++r) {
        const songcore::PhraseStep* st = step_of(&ph, r);
        if (!st) break;
        const int y = 82 + r * 24;
        const bool note = st->note.pitch != -1, sounds = st->note.pitch >= 0, cur = r == s.cursorRow;
        bool playing = false;
        if (s.isPlaying) for (const TrackPlayhead& h : s.playheads) playing |= h.phraseId == ph.id && h.step == r;
        if (playing) p.rr(5, y - 9, 19, 18, 6, p.ink);
        p.tc(hex1(r), 6, 18, y - 6, playing ? p.bg : r % 4 ? p.soft : p.ink);
        if (sounds) p.stop(34, y, cur ? 6 : 4.5, g.line, cur ? 4 : 2.5, cur ? p.ink : p.bg);
        else if (note) p.r(28, y - 1, 13, 4, g.line);
        else if (cur) p.stop(34, y, 5.5, p.ink, 3, p.bg);
        // One value: its pill when marked, its figures, or a dot at `dot` when there is none.
        const auto value = [&](int col, const std::string& v, int x, int w, int dot, Argb plain) {
            const Mark m = mark_of(s, r, col);
            const Argb k = marked(p, m, x - 6, y - 10, w, 20, g.track, v.empty() ? p.dim : plain);
            if (!v.empty()) p.m(v, x, y - 9, k);
            else if (dot >= 0 || m != Mark::NONE) p.r(dot >= 0 ? dot : x + (w - 12) / 2 - 1, y - 1, 3, 3, k);
        };
        value(1, note ? songcore::note_name(st->note) : "", nx, 48, nx + 16, p.ink);
        style::tune_mark(p.c, songcore::phrase_note_cents(*s.project, ph, r), nx + 35, y - 4, mark_of(s, r, 1) == Mark::CURSOR ? p.bg : p.soft);
        value(2, sounds ? hex2(st->volume) : "", vx, 36, -1, p.ink);
        value(3, sounds ? hex2(st->instrument) : "", ix, 36, -1, p.soft);
        for (int f = 0; f < FX; ++f) {
            const Fx e = effect_of(*st, f);
            const int x = f0 + f * pi;
            const Mark a = mark_of(s, r, 4 + 2 * f), b = mark_of(s, r, 5 + 2 * f);
            const Argb ka = marked(p, a, x - 5, y - 10, 36, 20, g.track, p.ink), kb = marked(p, b, x + 29, y - 10, 32, 20, g.track, p.ink);
            if (e.type) { p.t(songcore::effect_name(e.type), x, y - 6, ka); p.m(hex2(e.value), x + 33, y - 9, kb); }
            else {
                if (b == Mark::NONE || a != Mark::NONE) p.r(x + 11, y - 1, 3, 3, a == Mark::NONE ? p.dim : ka);
                if (b != Mark::NONE) p.r(x + 44, y - 1, 3, 3, kb);
            }
        }
    }
    melody(p, &ph, f0 + 4, ((wide ? 730. : 510.) - f0 - 4) / 15, g.line, s.cursorRow, false);
    if (!wide) return;
    int i = 0;
    for (int t = 0; t < 8; ++t) {
        if (t == g.track) continue;
        const int x = 550 + 30 * i++;
        p.track({{double(x), 66.}, {double(x), 448.}}, 2, mix(p.tk(t), p.bg, .35f));
        p.ad(x, 57, 9, p.tk(t));
        p.tc(num(t + 1), x - 10, 21, 51, Pen::on(p.tk(t)));
        const songcore::Phrase* other = phrase_of(s, phrase_beside(s, t));
        for (int r = 0; r < ROWS; ++r) {
            const songcore::PhraseStep* st = step_of(other, r);
            if (!st || st->note.pitch == -1) continue;
            const int y = 82 + r * 24;
            p.r(x - 13, y - 8, 27, 16, p.bg);
            p.tc(songcore::note_name(st->note), x - 13, 27, y - 6, p.soft);
        }
    }
}

void draw_mods(const Page& g, const songcore::Instrument& ins, int mx) {
    const Pen& p = g.p;
    int my = 54;
    const int mb = 452, mr = g.R - 10;
    p.rr(mx, my, g.R - mx, mb - my, 10, p.pan);
    mx += 12;
    my += 10;
    p.t("Mods, live", mx, my, p.panInk);
    p.tr("view only", mr, my, p.panSoft);
    my += 20;
    const double ms = (mb - my - 4) / 8.;
    const int bw = mr - mx - 18 - 42;
    for (int i = 0; i < static_cast<int>(ins.modSlots.size()) && i < 8; ++i) {
        const songcore::ModSlot& m = ins.modSlots[static_cast<size_t>(i)];
        const bool on = m.type != songcore::ModType::NONE;
        const int y = my + static_cast<int>(i * ms) + 4;
        p.t(num(i + 1), mx, y, p.panSoft);
        p.t(on ? sentence(mod_row_value(m, 0, i)) : "Off", mx + 18, y, on ? p.panInk : p.panSoft);
        if (!on) continue;
        p.tr(sentence(mod_row_value(m, 1, i)), mr, y, p.panSoft);
        p.r(mx + 18, y + 24, bw, 1, p.dim);
        if (m.amount) p.track({{mx + 19., y + 24.}, {double(mx + 18 + bw * m.amount / 255), y + 24.}}, 4, g.line);
        p.m(hex2(m.amount), mr - 24, y + 15, p.panInk);
    }
}

void draw_instrument(const Page& g) {
    using Cell = InstrumentCell;
    const Pen& p = g.p;
    const AppState& s = g.s;
    const songcore::Instrument& ins = s.project->instruments[static_cast<size_t>(s.currentInstrument)];
    const songcore::InstrumentType type = ins.instrumentType;
    InstrumentEditorState is{ins};
    is.sfPresetName  = s.sfPresetName;
    is.sfPresetCount = s.sfPresetCount;
    is.sfPresetIndex = s.sfPresetIndex;
    const int gr = p.wide() ? g.R - 226 : g.R, cw = (gr - X + 8) / 3, w = cw - 8, top = 52, rows = instrument_grid_rows(type);
    const double step = 398. / std::max(14, rows);
    const int h = static_cast<int>(step) - 4;
    for (int row = 0; row < rows; ++row) {
        const InstrumentGridRow& q = instrument_grid_row(type, row);
        const int y = top + static_cast<int>(row * step);
        if (q.section) { head(p, sentence(q.section), X, y + 6, gr, g.line); continue; }
        for (int i = 0; i < 3; ++i) {
            const Cell cell = q.cells[i];
            const int x = X + i * cw;
            if (cell == Cell::NONE) {
                if (i == 0 && q.cells[1] == Cell::PRESET_SAVE) p.t("Preset", x + 8, y + (h - 12) / 2, p.soft);
                continue;
            }
            const InstrumentCursor at = instrument_grid_cursor(type, cell, q.ccSlot);
            const bool cursor = at.row == s.instrumentCursorRow && at.column == s.instrumentCursorColumn;
            const struct { std::string label; const char* button; float bar; } t{dx_instrument_label(cell, q.ccSlot), dx_instrument_button(cell), dx_instrument_fraction(cell, q.ccSlot, ins)};
            if (t.button) { pill_button(p, sentence(t.button), x, y, w, h, cursor); continue; }
            const std::string value = cell == Cell::EQ ? (ins.eqSlot < 0 ? "--" : hex2(ins.eqSlot)) : instrument_cell_text(cell, q.ccSlot, is);
            if (cell == Cell::NAME || cell == Cell::PATCH) {   // over two columns, in big letters
                const int full = 2 * cw - 8, room = full - 88;
                p.rr(x, y, full, h, h / 2, cursor ? p.ink : p.pan);
                if (cursor) p.c.mark_cursor(x, y, full, h);
                p.t(sentence(t.label), x + 10, y + (h - 12) / 2, cursor ? mix(p.bg, p.ink, .2f) : p.panSoft);
                p.t(cursor ? p.fit(p.c.marquee(value, room / 11), room, 18) : p.fit(value, room, 18), x + 76, y + (h - 18) / 2, cursor ? p.bg : p.panInk, 18);
                continue;
            }
            pill(p, {sentence(t.label), value, t.bar, cursor, g.track, true}, x, y, w, h);
        }
    }
    if (p.wide()) draw_mods(g, ins, gr + 16);
}

void draw_mixer(const Page& g, MixerCell cur, int column) {
    const Pen& p = g.p;
    const AppState& s = g.s;
    const songcore::Project& project = *s.project;
    const int x0 = X, mw = 48, cw = (g.R - x0 - mw - 34 - 6) / 8;
    int y = 52;
    const int fh = 450 - y - 22 - 54 - 94 - 4 - 2 * kMixerSlotStep;
    const auto strip = [&](int t, int x, int w, int volume, const float* peaks, bool audible, bool cursor) {
        const Argb q = t < 0 ? p.soft : audible ? p.tk(t) : mix(p.tk(t), p.bg, .55f);
        const int cx = x + w / 2, fy = y + 22, fb = fy + fh, xl = cx - 8;
        if (t < 0) p.tc("All", x, w, y + 3, p.ink);
        else { p.ad(cx, y + 9, 9, q); p.tc(num(t + 1), cx - 10, 21, y + 3, Pen::on(q)); }
        const double yh = fb - 6 - (fh - 14) * volume / 255;
        p.track({{double(xl), fy + 4.}, {double(xl), fb - 4.}}, 2, p.dim);
        p.track({{double(xl), yh}, {double(xl), fb - 4.}}, 6, q);
        p.stop(xl, yh, 9, cursor ? p.ink : q, 5, cursor ? q : p.bg);
        for (int k = 0; k < 2; ++k) {
            const int lm = audible && peaks && peaks[k] > 0.f ? static_cast<int>(static_cast<float>(fh) * dx_meter_scale(peaks[k])) : 0;
            if (lm > 4) p.track({{cx + 8. + 7 * k, double(fb - lm)}, {cx + 8. + 7 * k, fb - 3.}}, 4, mix(q, p.bg, .35f));
        }
        const int ty = fb + 6;
        if (cursor) p.rr(cx - 18, ty + 15, 36, 20, 10, p.ink), p.c.mark_cursor(cx - 18, ty + 15, 36, 20);
        p.m(hex2(volume), cx - 12, ty + 16, cursor ? p.bg : p.ink);
        p.tc(t < 0 ? "Mix" : p.fit(dx_track_sound(s, t), w + 2), x - 4, w + 8, ty, p.soft);
        p.tc(volume == 255 ? "0 dB" : p.fit(sentence(mixer_fader_db(volume)), w + 2), x - 4, w + 8, ty + 37, p.soft);
    };
    for (int t = 0; t < 8; ++t)
        strip(t, x0 + t * cw, cw - 6, project.tracks[static_cast<size_t>(t)].volume, s.trackPeaks + t * 2,
              songcore::track_audible(project, t) && songcore::dry_audible(project), cur == MixerCell::TRACK_VOL && column == t);
    strip(-1, g.R - mw, mw, project.masterVolume, s.masterPeaks, true, cur == MixerCell::MASTER_VOL);
    p.c.fill_rect(g.R - mw / 2 + 5, y + 22 + fh - static_cast<int>(static_cast<float>(fh) * kMeterGuide), 15, 1, p.ink);   // -14 LUFS

    draw_mixer_slots(p.c, p.l, s, x0, cw, cw - 6, y + 22 + fh + 57);

    y += 22 + fh + 58 + 2 * kMixerSlotStep;
    const int lx = draw_mixer_loudness(p.c, p.l, s, g.R, y, p.ink, p.soft, [&](const std::string& t, int tx, int ty, Argb q) { p.t(t, tx, ty, q); });
    head(p, "Master", X, y, lx - 8, g.line);
    y += 22;
    const int w = (g.R - X + 8) / 3;
    const bool ott = project.masterBusFx == 0;
    const int depth = ott ? project.ottDepth : project.dustDepth;
    const auto cell = [&](int at, const char* label, const std::string& value, int bar, bool cursor) {
        pill(p, {label, value, bar < 0 ? -1.f : static_cast<float>(bar) / 255.f, cursor, g.track, true}, X + at % 3 * w, y + at / 3 * 25, w - 8, 21);
    };
    cell(0, "Reverb", hex2(project.reverbWet), project.reverbWet, cur == MixerCell::REV_WET);
    cell(1, "Delay", hex2(project.delayWet), project.delayWet, cur == MixerCell::DLY_WET);
    cell(2, "EQ", project.masterEqSlot < 0 ? "--" : hex2(project.masterEqSlot), -1, cur == MixerCell::MASTER_EQ);
    cell(3, ott ? "OTT" : "Dust", hex2(depth), depth, cur == MixerCell::MASTER_FX);
    cell(4, "Limiter", hex2(project.limiterPreGain), project.limiterPreGain, cur == MixerCell::LIMITER);
    cell(5, "Mix", hex2(project.masterVolume), project.masterVolume, cur == MixerCell::MASTER_VOL);
    y += 52;
    const std::string loud = mixer_peak_db(std::max(s.masterMaximum[0], s.masterMaximum[1])), room = mixer_headroom(s.limiterInputMaximum);
    const bool number = !room.empty() && std::isdigit(static_cast<unsigned char>(room.back()));
    p.t("Loudest " + (loud == "OVER" ? "over" : loud == "--" ? loud : loud + " dB"), X, y, p.soft);
    p.tr(number ? "Room left " + room + " dB" : sentence(room), g.R, y, p.soft);
    if (cur == MixerCell::MASTER_VOL) p.tc("A clear     L+A trim", X, g.R - X, y, p.soft);
}

}  // namespace

bool draw_page(Canvas& c, const AppState& s, const DxLook& l, int which) {
    if (!s.project) return false;
    const Pen p(c, l);
    const Canvas::OriginScope here(c, origin(l));
    const int pointer = std::clamp(pointer_track(s), 0, 7);
    const int shown = s.settings.navSongRelative ? pointer : -1;
    Page g{p, s, pointer, DESIGN_W - 118, p.tk(pointer)};
    switch (which) {
        case 0:
            frame(p, s, "Song", -1, s.project->name, 0, true);
            draw_song(g);
            break;
        case 1:
            frame(p, s, "Chain " + hex2(s.currentChain), shown, shown < 0 ? "" : "Song row " + hex2(pointer_song_row(s)), 1, false);
            draw_chain(g);
            break;
        case 2:
            frame(p, s, "Phrase " + hex2(s.currentPhrase), shown, "", 2, false);
            draw_phrase(g);
            break;
        case 3:
            frame(p, s, "Instrument " + hex2(s.project->instruments[static_cast<size_t>(s.currentInstrument)].id), shown,
                  title_case(s.project->instruments[static_cast<size_t>(s.currentInstrument)].name), 3, true);
            draw_instrument(g);
            break;
        case 4: {
            const MixerCell cur = mixer_cell_at(s.mixerMasterRow, s.mixerCursorColumn);
            const bool strip = mixer_cursor_track(s.mixerMasterRow, s.mixerCursorColumn) >= 0;
            g.track = strip ? s.mixerCursorColumn : 0;
            g.line = p.tk(g.track);
            frame(p, s, "Mixer", strip ? g.track : -1, s.project->name, 4, true);
            draw_mixer(g, cur, s.mixerCursorColumn);
            break;
        }
        default: return false;
    }
    return true;
}

}  // namespace transit

bool TransitTheme::page(Canvas& c, const DxLook& l, const AppState& s, DxPage which) const {
    if (which == DxPage::SAMPLER) return transit::draw_sampler(c, s, l);
    if (which == DxPage::SOUNDS) return transit::draw_sounds(c, s, l);
    if (which == DxPage::SYNTHS) return transit::draw_synths(c, s, l);
    return which <= DxPage::MIXER && transit::draw_page(c, s, l, static_cast<int>(which));
}

}  // namespace pt::ui
