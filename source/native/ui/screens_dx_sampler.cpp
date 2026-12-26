// The sampler of the new look: full width, slice numbers over the wave, the page's cells under it
// (specs/themes.md). What a cell says and where the cursor goes come from SampleEditorModule.

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "common/sample_level.h"
#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/parts_dx.h"
#include "ui/premium.h"
#include "ui/screens_dx.h"
#include "ui/screens_dx_parts.h"
#include "ui/song_pointer.h"

namespace pt::ui {

namespace {

using M = SampleEditorModule;
constexpr int CELL_H = 26;

// The wave's place on screen and the frames it shows.
struct Wave {
    int x, y, w, h;
    int64_t start, len;
    double at(double frame) const { return x + (frame - double(start)) * w / double(len); }
    bool shows(double px) const { return px >= x && px <= x + w; }
    // A span's visible part; false when none of it shows.
    bool span(int64_t a, int64_t b, int& xa, int& xb) const {
        xa = static_cast<int>(std::clamp(at(double(a)), double(x), double(x + w)));
        xb = static_cast<int>(std::clamp(at(double(b)), double(x), double(x + w)));
        return xb > xa;
    }
};

int slice_count(const SampleEditorState& s) {
    if (s.sliceMethod == M::SLICE_OFF) return 0;
    const int marks = s.marker_count();
    return marks > 0 ? marks + 1 : s.sliceMethod == M::SLICE_DIVIDE ? s.sliceDivisions : 0;
}

bool reviewing(const SampleEditorState& s) { return s.hitReview.open || s.chopReview.open(); }

// The frames drawn bright: the slice in hand on the SLICE page, else what the edits act on.
std::vector<std::pair<int64_t, int64_t>> lit_spans(const SampleEditorState& s) {
    if (s.chopReview.open())
        return {s.chopReview.slices[std::min<size_t>(static_cast<size_t>(std::max(0, s.chopReview.selected)), s.chopReview.slices.size() - 1)]};
    if (s.hitReview.open) return {{s.hitReview.audition_start(), s.hitReview.audition_end()}};
    std::vector<std::pair<int64_t, int64_t>> spans;
    const auto slice = [&](int k) {
        int64_t a = 0, b = 0;
        s.slice_bounds(k, a, b);
        spans.push_back({a, b});
    };
    if (s.picking || (!s.picks.empty() && s.page != M::PAGE_SLICE)) {
        for (const int k : s.picks) slice(k);
    } else if (s.page == M::PAGE_SLICE && slice_count(s) > 0) {
        slice(s.sliceIndex);
    } else {
        spans.push_back({s.selectionStart, s.selectionEnd});
    }
    return spans;
}

// A one-letter tag beside a line: S, E, +.
void tag(const Dx& d, const char* letter, int x, int y, Argb fill) {
    const int w = d.width(letter) + 6;
    d.c.fill_rect(x, y, w, 16, fill);
    d.text(letter, x + 3, y + 3, d.l.ink_on(fill));
}

void draw_wave(const Dx& d, const SampleEditorState& s, const Wave& v, Argb colour) {
    Canvas& c = d.c;
    const Argb ground = d.l.pal.ground, ink = d.ink();
    const int mid = v.y + v.h / 2;
    const auto line = [&](double frame, Argb a, int w = 1) {
        const double px = v.at(frame);
        if (v.shows(px)) c.fill_rect(std::min(static_cast<int>(px), v.x + v.w - w), v.y, w, v.h, a);
    };
    const auto lit = lit_spans(s);
    int xa = 0, xb = 0;
    for (const auto& [a, b] : lit)
        if (v.span(a, b, xa, xb)) c.fill_rect(xa, v.y, xb - xa, v.h, d.l.desk ? premium::mix(d.l.desk, 0xFF000000, .15f) : d.p.wave_bars() ? premium::mix(ink, ground, .75f) : premium::mix(colour, ground, .8f));
    c.fill_rect(v.x, mid, v.w, 1, d.l.empty_ink());

    const int bins = static_cast<int>(s.waveformData.size() / 2), bars = d.p.wave_bars();
    if (bins == 0) {
        const bool none = s.totalFrames <= 0;
        dx_label(d, none ? "NO SAMPLE LOADED" : "WAVEFORM LOADING", v.x, mid - 30, v.w, 24, ink, 1, 18);
        if (none) dx_label(d, "CHOOSE LOAD ON THE FILE PAGE", v.x, mid + 6, v.w, 20, d.l.desk ? ink : d.l.label_ink(), 1);
    }
    const Argb quiet = premium::mix(colour, ground, d.l.desk ? .3f : .35f), bright = contrast_ratio(colour, premium::mix(colour, ground, .8f)) >= 2.f ? colour : ink;
    const float scale = (v.h / 2.f - 6) * static_cast<float>(1 << std::clamp(s.waveformGain, 0, 3));
    for (int x = v.x; bars && bins && x < v.x + v.w; x += bars) {   // the loudest and the lowest of what each bar stands for
        const int from = std::min(bins - 1, (x - v.x) * bins / v.w), to = std::max(from + 1, std::min(bins, (x - v.x + bars) * bins / v.w));
        float low = 1.f, high = -1.f;
        for (int i = from; i < to; ++i) low = std::min(low, s.waveformData[size_t(i) * 2]), high = std::max(high, s.waveformData[size_t(i) * 2 + 1]);
        const int top = std::clamp(mid - int(high * scale), v.y, v.y + v.h - 2), bottom = std::clamp(mid - int(low * scale), top + 2, v.y + v.h);
        const int64_t frame = v.start + from * v.len / bins;
        const bool in = std::any_of(lit.begin(), lit.end(), [&](const auto& r) { return frame >= r.first && frame < r.second; });
        c.fill_rect(x, top, std::min(bars - 1, v.x + v.w - x), bottom - top, in ? bright : quiet);
    }
    const bool close = v.len <= bins;   // closer than a frame a pixel: a joined line, else thin bars
    for (int px = 0, last = mid; !bars && bins > 0 && px < v.w; px += close ? 1 : 2) {
        const int from = px * bins / v.w, to = std::clamp((px + 2) * bins / v.w, from + 1, bins);
        float low = 1.f, high = -1.f;
        for (int i = from; i < (close ? from + 1 : to); ++i) {
            low = std::min(low, s.waveformData[static_cast<size_t>(i) * 2]);
            high = std::max(high, s.waveformData[static_cast<size_t>(i) * 2 + 1]);
        }
        const auto y_of = [&](float value) { return std::clamp(mid - static_cast<int>(value * scale), v.y, v.y + v.h); };
        const int top = y_of(high), bottom = y_of(low);
        const int64_t frame = v.start + from * v.len / bins;
        const bool in = std::any_of(lit.begin(), lit.end(), [&](const auto& r) { return frame >= r.first && frame < r.second; });
        c.fill_rect(v.x + px, top, 1, std::max(1, bottom - top), in ? bright : quiet);
        if (close && px > 0) c.fill_rect(v.x + px, std::min(last, top), 1, std::abs(last - top) + 1, in ? bright : quiet);
        last = top;
    }
    if (s.totalFrames <= 0) return;

    const int marks = s.marker_count(), slices = slice_count(s);
    const auto edge = [&](int64_t frame, int k) {   // the line between slice k and k + 1
        line(double(frame), slices > 0 && (k == s.sliceIndex || k + 1 == s.sliceIndex) || d.p.own_parts() ? ink : d.l.label_ink());
    };
    for (int k = 0; k < marks; ++k) edge(s.marker_position(k), k);
    if (marks == 0)
        for (int64_t k = 1; k < slices; ++k) edge(k * s.totalFrames / slices, static_cast<int>(k) - 1);

    // The selection's edges, unless it is everything and the page does not edit it.
    if (s.picks.empty() && !s.picking && (s.page == M::PAGE_EDIT || s.selectionStart > 0 || s.selectionEnd < s.totalFrames)) {
        const double a = v.at(double(s.selectionStart)), b = v.at(double(s.selectionEnd));
        line(double(s.selectionStart), ink);
        line(double(s.selectionEnd), ink);
        const int tw = d.width("S") + 6;
        const bool showA = v.shows(a), showB = v.shows(b);
        if (showA) tag(d, "S", std::min(static_cast<int>(a), v.x + v.w - tw), v.y, ink);
        // Under the S when both would share the same place.
        if (showB) tag(d, "E", std::max(static_cast<int>(b) - tw, v.x), v.y + (showA && b - a < 2 * tw + 4 ? 20 : 0), ink);
    }
    for (const int frame : s.hitReview.open ? s.hitReview.hits : std::vector<int>{}) {
        const double px = v.at(frame);
        if (!v.shows(px)) continue;
        const int x = std::min(static_cast<int>(px), v.x + v.w - 1);
        for (int y = 0; y < v.h; y += 8) c.fill_rect(x, v.y + y, 1, std::min(5, v.h - y), ink);
    }
    if (s.pendingCut >= 0 && v.shows(v.at(double(s.pendingCut)))) {
        line(double(s.pendingCut), ink, 2);
        tag(d, "+", std::min(static_cast<int>(v.at(double(s.pendingCut))) + 2, v.x + v.w - d.width("+") - 6), v.y + 40, ink);
    }
    if (s.picking) {
        int64_t a = 0, b = 0;
        s.slice_bounds(s.pickCursor, a, b);
        if (v.span(a, b, xa, xb)) {
            c.stroke_rect(xa, v.y, xb - xa, v.h, ink);
            if (xb - xa > 4) c.stroke_rect(xa + 1, v.y + 1, xb - xa - 2, v.h - 2, ink);
        }
    }
    if (s.playbackPosition >= 0.f) line(double(s.playbackPosition) * s.totalFrames, ink, 2);
}

// The slices' numbers over the wave, the one in hand filled. A slice too narrow for its number goes without.
void draw_numbers(const Dx& d, const SampleEditorState& s, const Wave& v, int y, Argb colour) {
    const int n = slice_count(s), on = s.picking ? s.pickCursor : s.sliceIndex;
    int onA = 0, onB = 0;
    const auto span = [&](int k, int& xa, int& xb) {
        int64_t a = 0, b = 0;
        s.slice_bounds(k, a, b);
        return v.span(a, b, xa, xb);
    };
    if (on >= 0 && on < n && span(on, onA, onB)) {
        onB = std::max(onB, onA + d.width(hex2(on)) + 6);
        if (onB > v.x + v.w) onA -= onB - v.x - v.w, onB = v.x + v.w;
        d.c.fill_rect(onA, y, onB - onA, 17, colour);
        dx_label(d, hex2(on), onA, y, onB - onA, 17, d.l.ink_on(colour), 1);
    }
    for (int k = 0; k < n; ++k) {
        int xa = 0, xb = 0;
        if (k == on || !span(k, xa, xb)) continue;
        const int w = d.width(hex2(k));
        if (xb - xa < w + 7 || (onB > onA && xa + 3 + w + 4 > onA && xa < onB)) continue;
        d.text(hex2(k), xa + 3, y + 4, s.picked(k) ? d.ink() : d.l.label_ink());
    }
}

// The bar under a number, as the place of the value in its range; −1 = none.
float bar_of(const SampleEditorState& s, const M::Cell& cell) {
    if (cell.row == 2 && cell.col == 0) return (s.pitchSemitones + 24) / 48.f;
    if (cell.row == 11 && cell.col == M::SLICE_PITCH_COL) return (s.slice_setting(s.sliceIndex).pitch + 24) / 48.f;
    if (cell.row == 11 && cell.col == M::SLICE_PAN_COL) {
        const int pan = s.slice_setting(s.sliceIndex).pan;
        return pan < 0 ? -1.f : pan / 255.f;
    }
    if (cell.row == 10 && cell.col == 1 && (s.sliceMethod == M::SLICE_TRANSIENT || s.sliceMethod == M::SLICE_MANUAL)) return s.sliceSensitivity / 255.f;
    if (cell.row == 16 && cell.col == 1 && s.fxType <= M::FX_DRIVE) return s.fxValue / 255.f;
    return -1.f;
}

// One row of cells: on the page's four columns when they hold it, else in equal parts, else each as wide as its text.
void draw_row(const Dx& d, const SampleEditorState& s, const std::vector<M::Cell>& cells, int x, int y, int w, bool four, int track) {
    const int n = static_cast<int>(cells.size());
    std::vector<M::CellText> texts;
    std::vector<int> need;
    for (const auto& cell : cells) {
        texts.push_back(M::cell_text(cell, s));
        if (d.l.kind == ThemeKind::LINE && cell.row == 12 && cell.col == 1) texts.back().label = "REMOVE";      // its wide letters
        if (d.l.kind == ThemeKind::LINE && cell.row == 11 && cell.col == 2) texts.back().label = "CLEAR ALL";
        const auto& t = texts.back();
        const bool number = !t.button && t.value.size() <= 4;
        need.push_back(t.button ? d.width(t.label) + 8 : d.width(t.label) + 14 + d.width(t.value, number ? 18 : 12));
    }
    const int rowH = d.l.lit ? 24 : CELL_H;   // POCKET stands its rows closer
    const bool own = d.p.own_parts();   // DESKTOP: a value and a button are the same box
    int gap = own ? 8 : 13, sum = 0, widest = 0;
    for (const int k : need) sum += k, widest = std::max(widest, k);
    const int columns = four && n <= 4 ? 4 : n;
    const bool equal = widest <= (w + gap) / columns - gap;
    if (!equal && sum + gap * (n - 1) > w) gap = 5;
    const int spare = equal ? 0 : std::max(0, w - sum - gap * (n - 1)) / n;
    int cx = x;
    for (int i = 0; i < n; ++i) {
        const auto& t = texts[static_cast<size_t>(i)];
        const auto& cell = cells[static_cast<size_t>(i)];
        const int cw = n == 1 && !t.button && !four ? w : equal ? (w + gap) / columns - gap : std::min(need[static_cast<size_t>(i)] + spare, x + w - cx);
        const bool on = cell.row >= 0 && s.cursorRow == cell.row && s.cursorCol == cell.col;
        if (on) d.c.mark_focus(cx, y, cw, rowH - 4);
        if (t.button) dx_button(d, t.label, cx, y, cw, rowH - (own ? 5 : 4), on, d.l.track(track));
        else if (own) d.p.control(d.c, d.l, t.label, t.value, cx + 4, y, cw - 8, bar_of(s, cell), on, track);
        else d.p.control(d.c, d.l, t.label, t.value, cx, y - 1, cw, bar_of(s, cell), on, track);
        cx += cw + gap;
    }
}

std::string decibels(float gain, const char* unit) {
    char b[32];
    std::snprintf(b, sizeof(b), "%+.1f %s", sample_level::db(gain), unit);
    return b;
}

void draw_level(const Dx& d, const SampleEditorState::LevelEdit& level, int track) {
    const Rect r = dx_card(d, 580, 218, "SAMPLE LEVEL");
    const int valueDb = level.normalize ? sample_level::normalize_targets[level.target] : level.gainDb;
    const auto plan = sample_level::plan(level.peak, level.normalize, valueDb);
    int x = r.x;
    const auto key = [&](const std::string& s, bool on) {
        const int w = d.width(s) + 20;
        dx_key(d, s, x, r.y, w, 26, on, 12, track);
        x += w + 8;
    };
    key("CLEAN GAIN", !level.normalize);
    key("PEAK NORMALIZE", level.normalize);
    dx_label(d, "< " + std::string(valueDb > 0 ? "+" : "") + std::to_string(valueDb) + (level.normalize ? " DBFS >" : " DB >"), x, r.y,
             r.x + r.w - x, 26, d.l.pal.text, 2);
    const auto meter = [&](int y, const char* name, float peak) {
        d.text(name, r.x, y, d.l.pal.label);
        const float db = peak > 0.f ? sample_level::db(peak) : -60.f;
        d.p.meter(d.c, d.l, r.x + 150, y, r.w - 290, 10, std::clamp((db + 60.f) / 60.f, 0.f, 1.f), track);
        dx_label(d, peak > 0.f ? decibels(peak, "DBFS") : "SILENT", r.x + r.w - 130, y - 5, 130, 20, d.l.pal.text, 2);
    };
    meter(r.y + 42, "INPUT PEAK", level.peak);
    meter(r.y + 64, "OUTPUT PEAK", level.peak * plan.factor);
    dx_label(d, "GAIN TO APPLY " + decibels(plan.factor, "DB") + (plan.limited ? "   PEAK LIMIT" : ""), r.x, r.y + 84, r.w, 20, d.l.pal.text);
    dx_label(d, "UP/DOWN MODE   LEFT/RIGHT VALUE", r.x, r.y + 114, r.w, 20, d.l.pal.label);
    dx_label(d, "START LISTEN   A APPLY   B CANCEL", r.x, r.y + 134, r.w, 20, d.l.pal.label);
}

void draw_stretch(const Dx& d, const SampleEditorState& s, int tempo, int track) {
    const auto rows = stretch_rows(s, tempo);
    const Rect r = dx_card(d, 380, 42 + static_cast<int>(rows.size()) * 26 + 52, "TIMESTRETCH");
    int y = r.y;
    for (const auto& row : rows) {
        const bool on = row.cell >= 0 && static_cast<int>(s.stretchCursor) == row.cell;
        d.text(row.label, r.x, y + 6, on ? d.l.pal.text : d.l.pal.label);
        dx_value(d, row.value, r.x + 190, y, r.w - 190, on, row.cell < 0 ? d.l.pal.label : d.l.pal.text, track);
        y += 26;
    }
    const int half = (r.w - 8) / 2;
    dx_key(d, "PREVIEW", r.x, y + 6, half, 28, s.stretchCursor == StretchCell::PREVIEW, 12, track);
    dx_key(d, "APPLY", r.x + half + 8, y + 6, half, 28, s.stretchCursor == StretchCell::APPLY, 12, track);
}

}  // namespace

int sampler_slices_dx(const SampleEditorState& s) { return slice_count(s); }
bool sampler_reviewing_dx(const SampleEditorState& s) { return reviewing(s); }
std::vector<std::pair<int64_t, int64_t>> sampler_lit_dx(const SampleEditorState& s) { return lit_spans(s); }
float sampler_bar_dx(const SampleEditorState& s, const M::Cell& cell) { return bar_of(s, cell); }

void draw_sampler_boxes_dx(const Dx& d, const AppState& app, int track) {
    const SampleEditorState& s = app.sampleEditor;
    if (s.levelEdit.open()) draw_level(d, s.levelEdit, track);
    if (s.showConfirmClose) dx_question(d, "ARE YOU SURE?", {"A  YES", "B  NO"}, -1);
    if (s.stretchOpen && app.project) draw_stretch(d, s, app.project->tempo, track);
}

void draw_sampler_dx(Canvas& c, const AppState& app) {
    const SampleEditorState& s = app.sampleEditor;
    const Dx d = dx_begin(c, app);
    const DxLook& l = d.l;
    if (d.p.page(c, l, app, DxPage::SAMPLER)) return;
    const int track = app.project ? std::clamp(pointer_track(app), 0, 7) : 0;
    const std::string name = (s.sampleName.empty() ? "UNTITLED" : s.sampleName) + (s.isModified ? " *" : "");
    const bool own = d.p.own_parts();
    static const char* const page[] = {"", "SEL+UP UNDO", "START PLAYS WITH THE EFFECT", "B BACK"};
    std::string hint = "R+LEFT/RIGHT PAGE   ";
    if (s.picking) hint = "D-PAD MOVE   R+LEFT/RIGHT LEAVE";
    else if (s.page == M::PAGE_SLICE) hint += "START PLAYS   SELECT HELP";
    else if (s.page == M::PAGE_EDIT) hint += s.picks.empty() ? "EDITS THE SELECTION" : "EDITS EACH PICKED SLICE";
    else hint += page[std::clamp(s.page, 0, 3)];
    SidebarInfo top = top_line(app, own ? name : dx_subtitle(d, app, "SAMPLER", track, name));
    top.hints = hint;
    const Rect frame = d.p.frame_full(c, l, "SAMPLER", own ? -1 : track, top);
    const Argb colour = l.track(track);

    const auto rows = M::page_rows(s, s.page);
    // The first rows are not in the grid under the wave: the tools above it, and HITS in the line below it.
    const size_t grid = rows.size() > 1 && rows[1][0].row == 10 && rows[1][0].col == 3 ? 2 : 1;
    const SamplerBox r = d.p.sampler_box(frame, static_cast<int>(rows.size() - grid));
    d.p.tabs(c, l, {"SLICE", "EDIT", "FX", "FILE"}, s.page, r.x, own ? frame.y : frame.y + 3, r.w, false, track);
    if (!s.picking) draw_row(d, s, rows[0], r.x, r.strip, r.w, false, track);
    const Wave v{r.x, r.wave, r.w, r.waveH, s.view_start(), std::max<int64_t>(s.view_end() - s.view_start(), 1)};
    draw_numbers(d, s, v, r.numbers, own ? d.ink() : colour);
    draw_wave({c, d.p.wave_look(c, l, {v.x, v.y, v.w, v.h}), d.p}, s, v, colour);
    // Zoomed in: which part of the file this is.
    const bool zoomed = s.totalFrames > 0 && v.len < s.totalFrames;
    if (zoomed) {
        const int w = std::max(4, static_cast<int>(v.len * r.w / s.totalFrames));
        c.fill_rect(r.x, v.y + v.h + 2, r.w, 3, l.empty_ink());
        c.fill_rect(r.x + std::min(static_cast<int>(v.start * r.w / s.totalFrames), r.w - w), v.y + v.h + 2, w, 3, d.ink());
    }

    // Under the wave: the message of the moment, else the sound's own numbers, the hits, and the step A+D-PAD moves by.
    const int infoY = r.info;
    const std::string message = M::wave_message(s);
    if (!message.empty()) {
        dx_label(d, message, r.x, infoY - 5, r.w, 20, d.ink());
    } else if (s.totalFrames > 0) {
        char step[32];
        const double ms = s.sampleRate > 0 ? 1000.0 * double(s.fine_step()) / s.sampleRate : 0.0;
        if (ms < 1.0) std::snprintf(step, sizeof(step), "STEP %d FR", static_cast<int>(s.fine_step()));
        else std::snprintf(step, sizeof(step), "STEP %.1f MS", ms);
        std::string right = step;
        bool on = false;
        if (grid == 2) {
            on = s.cursorRow == 10 && s.cursorCol == 3;
            const int marks = s.marker_count();
            right = s.sliceCount > 0 ? "KEEP " + hex2(s.sliceCount) + " HITS" : on || !marks ? "KEEP ALL HITS"
                    : std::to_string(marks) + (s.sliceMethod == M::SLICE_MANUAL ? " MARKS" : marks == 1 ? " HIT FOUND" : " HITS FOUND");
        }
        const int rw = d.width(right), rx = r.x + r.w - rw - (on ? 5 : 0);
        if (on) {
            c.fill_rect(rx - 5, infoY - 4, rw + 10, 20, colour);
            c.mark_focus(rx - 5, infoY - 4, rw + 10, 20);
        }
        d.text(right, rx, infoY, on ? l.ink_on(colour) : l.label_ink());
        const bool start = grid == 2 && s.cursorRow == 11 && s.cursorCol == 1;
        dx_label(d, start ? step
                    : zoomed ? M::time_text(v.start, s.sampleRate) + " TO " + M::time_text(v.start + v.len, s.sampleRate)
                             : std::string(s.hasStereoData ? "STEREO" : "MONO") + ", " + M::time_text(s.totalFrames, s.sampleRate) + ", " +
                                   std::to_string(s.sampleRate) + " HZ, " + s.bpm_display(),
                 r.x, infoY - 5, r.w - rw - 21, 20, l.label_ink());
    }

    const auto row_y = [&](int k) { return r.cells + k * r.cellH; };
    if (s.picking) {
        const char* const lines[] = {"PICKING SLICES", "A PICKS, A ON A PICK: DONE", "B UNPICKS, HOLD B: CLEAR ALL", "START PLAYS THE SLICE   R+LEFT/RIGHT LEAVE"};
        for (int i = 0; i < 4; ++i) dx_label(d, lines[i], r.x, row_y(i), r.w, CELL_H, i == 0 ? d.ink() : l.label_ink());
        return;
    }
    for (size_t k = grid; k < rows.size(); ++k) {
        const int y = row_y(static_cast<int>(k - grid));
        if (k == grid && s.page == M::PAGE_SLICE && reviewing(s)) {
            const bool chop = s.chopReview.open();
            const int at = chop ? s.chopReview.selected : s.hitReview.auditionSlice;
            const size_t of = chop ? s.chopReview.slices.size() : s.hitReview.hits.size() + 1;
            dx_label(d, "PREVIEW " + std::to_string(at + 1) + " OF " + std::to_string(of), r.x, y, 200, CELL_H, d.ink());
            dx_label(d, "LEFT/RIGHT SLICE   START PLAY", r.x + 210, y, r.w - 210, CELL_H, l.label_ink(), 2);
            continue;
        }
        const bool whole = rows[k].size() == 1 && (rows[k][0].row == 18 || rows[k][0].row == -1);   // a name, a list of picks
        draw_row(d, s, rows[k], r.x, y, r.w, !whole, track);
    }
    if (s.page == M::PAGE_SLICE && s.sliceMethod == M::SLICE_OFF && !reviewing(s))
        dx_label(d, "SLICING OFF: SET A MODE, ADD A MARK OR FIND HITS", r.x, row_y(2), r.w, CELL_H, l.label_ink());

    if (s.levelEdit.open()) draw_level(d, s.levelEdit, track);
    if (s.showConfirmClose) dx_question(d, "ARE YOU SURE?", {"A  YES", "B  NO"}, -1);
    if (s.stretchOpen && app.project) draw_stretch(d, s, app.project->tempo, track);
}

}  // namespace pt::ui
