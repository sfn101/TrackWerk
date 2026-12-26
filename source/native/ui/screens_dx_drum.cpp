// The Studio's DRUMLAB in the new look: settings or lanes at the left, the pattern at the right, and the
// detail of one step. Rows, columns and keys are those of drumlab.cpp.
#include "ui/studio_pages_dx.h"

#include <algorithm>

#include "songcore/note_tables.h"
#include "ui/drumlab.h"

namespace pt::ui {

namespace {

constexpr int kLaneRow = 9, kActionRow = 17;
enum { SLOT, LOCK, PERIOD, HITS, ROTATE };

struct Drum {
    const StudioPage& v;
    const DrumLabState& d;
    const DxLook& l;
    Argb lane_ink(int lane) const { return l.track(lane); }   // a lane is written to the track of its number
    bool active(int lane) const { return lane < std::clamp(d.activeLanes, 1, DRUMLAB_LANES); }
    std::string sound(int lane) const {
        const int id = d.lanes[size_t(lane)].instrument;
        if (id < 0) return "EMPTY";
        const auto* project = v.s.project;
        if (!project || !drumlab_source_assigned(*project, id))
            return songcore::hex2(id) + " NO SOUND";
        return songcore::hex2(id) + " " + project->instruments[size_t(id)].name;
    }
};

// The lines of the grid in a box of height h at y; the list of sounds stands on the same ones.
int lane_top(const DxLook& l, int y) { return y + l.px(44); }
int lane_height(const DxLook& l, int h) { return (h - l.px(52)) / DRUMLAB_LANES; }

void grid(const Drum& d, int x, int y, int w, int h) {
    const StudioPage& v = d.v;
    const DxLook& l = d.l;
    const int pages = std::max(1, std::clamp(d.d.steps, 16, 64) / 16), page = std::clamp(d.d.gridPage, 0, pages - 1);
    v.p.picture_box(v.c, l, x, y, w, h, "BAR " + std::to_string(page + 1) + " / " + std::to_string(pages));
    const int names = l.px(64), gx = x + names, gw = w - names - l.px(10), top = lane_top(l, y), lh = lane_height(l, h);
    for (int beat = 0; beat < 4; ++beat)
        v.p.text(v.c, l, std::to_string(beat + 1), gx + gw * beat / 4 + l.px(3), y + l.px(28), l.pal.text, 12);
    if (d.d.previewRunning && d.d.previewDisplayStep / 16 == page && d.d.previewDisplayStep >= 0) {
        const int at = d.d.previewDisplayStep % 16;
        v.c.fill_rect(gx + gw * at / 16, top, gw / 16, lh * DRUMLAB_LANES, mix_rgb(l.pal.panel, l.pal.text, 25));
    }
    for (int lane = 0; lane < DRUMLAB_LANES; ++lane) {
        const bool on = d.active(lane), edited = d.d.gridFocused && d.d.row == lane + kLaneRow;
        const int ly = top + lane * lh, size = lh - l.px(6);
        const Argb ink = d.lane_ink(lane);
        if (edited) v.c.fill_rect(x + l.px(4), ly, l.px(3), lh - l.px(2), ink);
        v.p.text(v.c, l, drumlab_lane_short(lane), x + l.px(12), ly + (lh - l.px(12)) / 2, on ? l.pal.text : l.pal.label, 12);
        for (int step = 0; step < 16; ++step) {
            const auto& hit = d.d.grid[size_t(lane)][size_t(page * 16 + step)];
            const int cx = gx + gw * step / 16 + l.px(2), cw = gw / 16 - l.px(4);
            if (on && d.d.generated && hit.velocity > 0) {
                // A louder hit is taller; one that comes late starts further right.
                const int tall = std::max(l.px(4), size * hit.velocity / 127), late = std::min(cw / 2, int(hit.delayTicks) * cw / 24);
                v.c.fill_rect(cx + late, ly + size - tall + l.px(2), cw - late, tall, ink);
            } else {
                v.c.fill_rect(cx, ly + size, cw, l.px(2), mix_rgb(l.pal.panel, l.pal.label, !on ? 20 : step % 4 ? 45 : 90));
            }
            if (edited && d.d.gridStep == page * 16 + step) {
                v.c.stroke_rect(cx - l.px(2), ly - l.px(1), cw + l.px(4), lh, l.pal.text, l.px(2));
                v.c.mark_focus(cx - l.px(2), ly - l.px(1), cw + l.px(4), lh);
            }
        }
    }
}

// Straight to broken along the width, sparse to busy up the height.
void rhythm_map(const Drum& d, int x, int y, int w, int h) {
    const DxLook& l = d.l;
    d.v.p.picture_box(d.v.c, l, x, y, w, h, "RHYTHM MAP");
    const int mx = x + l.px(16), my = y + l.px(30), mw = w - l.px(32), mh = h - l.px(42), dot = l.px(3);
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j)
        d.v.c.fill_rect(mx + i * (mw - dot) / 2, my + j * (mh - dot) / 2, dot, dot, l.pal.label);
    const int size = l.px(10);
    d.v.c.fill_rect(mx + std::clamp(d.d.mapX, 0, 100) * (mw - size) / 100, my + (100 - std::clamp(d.d.mapY, 0, 100)) * (mh - size) / 100, size, size, l.track(d.v.tint));
}

void settings(const Drum& d, int x, int y, int w) {
    int at = y;
    for (int row = 0; row < kLaneRow; ++row) {
        if (drumlab_setting_hidden(d.d, row)) continue;
        d.v.p.control(d.v.c, d.l, caps(drumlab_setting_label(d.d, row)), caps(drumlab_setting_value(d.d, row)), x, at, d.v.c.row_w(w), -1.f, d.d.row == row, d.v.tint);
        at += d.l.px(25);
    }
    const int room = d.l.px(386) - at;
    if (d.d.genre == DRUMLAB_MAP && room >= d.l.px(70))
        rhythm_map(d, x, at + d.l.px(4), w, room - d.l.px(4));
}

// Each sound stands on the line of its lane in the grid, which says the lane's name; L: locked.
void lanes(const Drum& d, int x, int y, int w, int h) {
    const StudioPage& v = d.v;
    const DxLook& l = d.l;
    const int lw = l.px(24);
    if (d.d.genre != DRUMLAB_MAP && d.d.genre != DRUMLAB_EUCLIDEAN) {
        v.p.text(v.c, l, "SOUND", x + l.px(14), y + l.px(28), l.label_ink(), 12);
        v.right_text("LOCK", x + w, y + l.px(28), l.label_ink());
    }
    for (int lane = 0; lane < DRUMLAB_LANES; ++lane) {
        const int ly = lane_top(l, y) + lane * lane_height(l, h) + (lane_height(l, h) - l.px(22)) / 2;
        const bool here = d.d.row == lane + kLaneRow, slot = here && d.d.col == SLOT, lock = here && d.d.col == LOCK, other = here && d.d.col >= PERIOD;
        const Argb bar = d.lane_ink(lane);
        v.c.fill_rect(x, ly + l.px(1), l.px(4), l.px(20), d.active(lane) ? bar : l.pal.label);
        const int nx = x + l.px(10), room = w - l.px(10) - lw - l.px(4);
        const auto cell = [&](int cx, int cw, bool focus) {
            if (!focus) return v.ink();
            const Argb fill = v.p.bar_fill(l, l.track(v.tint));
            v.p.box(v.c, l, cx, ly, cw, l.px(22), fill);
            v.c.mark_focus(cx, ly, cw, l.px(22));
            return l.ink_on(fill);
        };
        const Argb ink = cell(nx, room, slot);
        v.p.text(v.c, l, v.cut(caps(d.sound(lane)), room - l.px(8)), nx + l.px(4), ly + l.px(6), ink, 12);
        const Argb li = cell(x + w - lw, lw, lock);
        const bool locked = d.d.lanes[size_t(lane)].locked;
        v.p.text(v.c, l, locked ? "L" : "-", x + w - lw + l.px(7), ly + l.px(6), lock || locked ? li : l.label_ink(), 12);
        if (other) v.c.stroke_rect(nx, ly, room, l.px(22), l.track(v.tint), l.px(2));
    }
}

// The three numbers of an Euclidean lane, or the density of a mapped one.
void rhythm(const Drum& d, int x, int y, int w) {
    const int lane = d.d.row - kLaneRow;
    if (lane < 0 || lane >= DRUMLAB_LANES) return;
    const auto& at = d.d.lanes[size_t(lane)];
    const bool map = d.d.genre == DRUMLAB_MAP;
    if (!map && d.d.genre != DRUMLAB_EUCLIDEAN) return;
    const char* names[] = {map ? "DENSITY" : "PERIOD", "HITS", "ROTATE"};
    const std::string values[] = {map ? std::to_string(at.mapDensity) + "%" : std::to_string(at.period), std::to_string(at.hits), std::to_string(at.rotation)};
    const int gap = d.l.px(8), fw = (w - 2 * gap) / 3;
    for (int i = 0; i < (map ? 1 : 3); ++i)
        d.v.p.field(d.v.c, d.l, names[i], values[i], x + i * (fw + gap), y, fw, d.l.px(40), d.d.col == PERIOD + i, d.v.tint);
}

void step_detail(const Drum& d, int x, int y, int w) {
    const StudioPage& v = d.v;
    const DxLook& l = d.l;
    const int lane = std::clamp(d.d.row - kLaneRow, 0, DRUMLAB_LANES - 1), step = std::clamp(d.d.gridStep, 0, DRUMLAB_MAX_STEPS - 1);
    const auto& hit = d.d.grid[size_t(lane)][size_t(step)];
    v.p.text(v.c, l, caps(drumlab_lane_name(lane)), x, y, v.ink(), 18);
    v.p.text(v.c, l, v.cut(caps(d.sound(lane)), w), x, y + l.px(24), l.label_ink(), 12);
    const std::string rows[][2] = {{"STEP", std::to_string(step + 1)}, {"HIT", hit.velocity ? "ON" : "OFF"},
        {"VELOCITY", hit.velocity ? std::to_string(hit.velocity) : "-"}, {"DELAY", hit.velocity ? std::to_string(hit.delayTicks) + " TICKS" : "-"},
        {"LANE", d.d.lanes[size_t(lane)].locked ? "LOCK" : "FREE"}, {"UNDO", std::to_string(d.d.stepHistoryCursor)},
        {"REDO", std::to_string(d.d.stepHistorySize - d.d.stepHistoryCursor)}};
    for (int i = 0; i < 7; ++i) v.p.control(v.c, l, rows[i][0], rows[i][1], x, y + l.px(50 + i * 25), v.c.row_w(w), i == 2 && hit.velocity ? hit.velocity / 127.f : -1.f, false, v.tint);
}

}  // namespace

void draw_drumlab_dx(Canvas& c, const AppState& s) {
    const DrumLabState& state = s.drumLab;
    const bool lane = state.row >= kLaneRow && state.row < kActionRow, detail = state.gridFocused && lane, sources = drumlab_sources_page(state);
    const std::string pages = state.showHelp ? "HELP" : detail ? "STEP" : sources ? "LANES" : "GROOVE";
    const StudioPage v(c, s, "DRUMLAB", pages, state.showHelp || detail ? "" : sources ? "2/2" : "1/2");
    const DxLook& l = v.l;
    if (state.showHelp) {
        int y = l.px(100);
        for (const char* text : drumlab_help_lines(state)) y = v.lines(text, v.x, y, v.w, 3, v.ink()) + l.px(8);
        v.foot("", "SELECT OR B: CLOSE");
        return;
    }
    const Drum d{v, state, l};
    const int top = l.px(100), left = sources && !detail ? v.w * 54 / 100 : v.w * 2 / 5, gx = v.x + left + l.px(14), gw = v.w - left - l.px(14);
    if (detail) step_detail(d, v.x, top, left);
    else if (sources) { lanes(d, v.x, top, left, l.px(286)); rhythm(d, v.x, top, left); }
    else settings(d, v.x, top, left);
    grid(d, gx, top, gw, l.px(286));

    const char* names[] = {"GENERATE", state.confirmClear ? "A AGAIN" : "CLEAR", state.previewRunning ? "STOP" : "PREVIEW",
                           state.confirmApply ? "A AGAIN" : "APPLY"};
    const int gap = l.px(8), bw = (v.w - 3 * gap) / 4;
    for (int i = 0; i < 4; ++i)
        v.p.button(c, l, names[i], v.x + i * (bw + gap), l.px(398), bw, l.px(28), state.row == kActionRow + i, v.tint);
    // The lane under the cursor says its sound, or its lock, in full.
    const int at = state.row - kLaneRow;
    const std::string say = lane && !detail && state.col == SLOT ? caps(drumlab_lane_name(at)) + ": " + caps(d.sound(at))
                          : lane && !detail && state.col == LOCK ? caps(drumlab_lane_name(at)) + (state.lanes[size_t(at)].locked ? ": LOCKED" : ": FREE")
                          : caps(state.status);
    v.p.text(c, l, v.cut(say, v.w), v.x, l.px(438), v.ink(), 12);
    const char* keys = detail ? "A: ON/OFF  A+UP/DOWN: VEL.  A+LEFT/RIGHT: DELAY"
                     : lane && state.col == SLOT ? "A: STEPS  A+ARROWS: SLOT  L+A: OPEN ITS SOUND"
                     : lane && state.col >= PERIOD ? "LEFT/RIGHT: FIELD  A+ARROWS: EDIT"
                                                   : "A+ARROWS: EDIT  L/R: BAR  L+LEFT/RIGHT: PAGE";
    v.foot("", keys);
}

}  // namespace pt::ui
