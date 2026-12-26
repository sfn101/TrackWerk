// The new look's remaining pages: the full help, PERFORM, VISUALIZER's page, the long-sample range, the
// First Beat card, the start-up picture, the idle picture and the live resample mark (specs/themes.md).

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "songcore/model.h"
#include "ui/brand_graphics.h"
#include "ui/first_beat.h"
#include "ui/helpers.h"
#include "ui/live_resample.h"
#include "ui/modules/help_overlay.h"
#include "ui/parts_dx.h"
#include "ui/perform.h"
#include "ui/screens_dx_parts.h"

namespace pt::ui {
namespace {

// ─── The full help ───────────────────────────────────────────────────────────────────────────────

constexpr int HELP_PITCH = 18;
int help_w(int pageW) { return std::min(592, pageW - 12); }
int help_rows(int pageH) { return (pageH - help_overlay_geometry::FOOT_H - 16 - 58 - 24) / HELP_PITCH; }

struct HelpLine { std::string text; Argb ink; };

// The whole text of the help, one entry a row; an empty one is a blank row.
std::vector<HelpLine> help_lines(const ThemeParts& p, const DxLook& l, const HelpEntry& e, const HelpEntry* more, const std::string& moreTitle, int w) {
    std::vector<HelpLine> out;
    const int room = w - 32 - 20;   // clear of the scroll tabs
    const auto add = [&](const std::string& text, Argb ink) {
        const std::vector<std::string> lines = dx_wrap(p, l, dx_keys(text), room - 14);
        for (size_t i = 0; i < lines.size(); ++i) out.push_back({(i ? "  " : "") + lines[i], ink});
    };
    const auto prose = [&](const std::string& text, Argb ink) {
        for (const std::string& one : dx_wrap(p, l, dx_keys(text), room)) out.push_back({one, ink});
    };
    const auto blank = [&] { if (!out.empty() && !out.back().text.empty()) out.push_back({}); };
    const Argb head = contrast_ratio(l.track_text(0), l.pal.panel) >= 4.5f ? l.track_text(0) : l.pal.text;
    const auto keys = [&](const HelpEntry& of) {
        for (const char* key : of.keys) {
            if (!key || !*key) continue;
            const bool heading = help_key_is_heading(key);
            if (heading) blank();
            add(key, heading ? head : l.pal.text);
        }
    };
    const char* about = e.line1 + help_title_length(e.line1);
    prose(*about == ':' ? about + 1 : about, l.pal.label);
    blank();
    std::string run;
    bool body = false;
    for (const char* text : e.body) {
        if (text && *text) { run += std::string(" ") + text; body = true; }
        else if (!run.empty()) { prose(run, l.pal.text); blank(); run.clear(); }
    }
    if (!body) run = std::string(e.line2) + " " + e.line3;
    prose(run, l.pal.text);
    blank();
    keys(e);
    if (more) {
        blank();
        prose(moreTitle, head);
        keys(*more);
    }
    while (!out.empty() && out.back().text.empty()) out.pop_back();
    return out;
}

std::vector<HelpLine> help_lines(const AppState& s, const DxLook& l) {
    std::string moreTitle;
    const HelpEntry* more = help_more_entry(s, moreTitle);
    return help_lines(theme_parts(l.kind), l, help_entry(help_topic(s)), more, moreTitle, help_w(page_size(DESIGN_W, s.settings.lookSize)));
}

float byte(int v) { return float(std::clamp(v, 0, 255)) / 255.f; }

std::string tenths(int v) {
    char text[16];
    std::snprintf(text, sizeof text, "%d.%d", v / 10, v % 10);
    return text;
}

}  // namespace

int help_full_max_dx(const AppState& s) {
    return std::max(0, int(help_lines(s, make_look(s.settings)).size()) - help_rows(page_size(DESIGN_H, s.settings.lookSize)));
}

void draw_help_full_dx(Canvas& c, const AppState& s) {
    const Dx d = dx_begin(c, s);
    c.reset_clip();
    const HelpEntry& e = help_entry(help_topic(s));
    const std::vector<HelpLine> lines = help_lines(s, d.l);
    const int total = int(lines.size()), rows = std::min(help_rows(c.page_h()), total);
    const int first = std::clamp(s.helpScroll, 0, total - rows);
    Rect r = dx_card(d, help_w(c.page_w()), 58 + rows * HELP_PITCH + 24, std::string(e.line1, size_t(help_title_length(e.line1))));
    if (c.hints) c.hints->place = Canvas::Place::TOP;   // clear of the strip under it
    for (int i = 0; i < rows; ++i) d.text(lines[size_t(first + i)].text, r.x, r.y + i * HELP_PITCH, lines[size_t(first + i)].ink);
    if (total > rows) {   // where the shown rows lie in the whole text
        const int x = r.x + r.w - 3, tall = rows * HELP_PITCH - 8;
        c.fill_rect(x, r.y, 3, tall, d.l.pal.ground);
        c.fill_rect(x, r.y + tall * first / total, 3, std::max(8, tall * rows / total), d.l.track(0));
    }
    std::string keys = std::string(total > rows ? "UP/DOWN SCROLL   " : "") + "A QUICK   B/SELECT BACK";
    if (d.width(keys) > r.w) keys = total > rows ? "UP/DOWN SCROLL   B BACK" : "A QUICK   B BACK";
    d.text(keys, r.x, r.y + r.h - 12, d.l.pal.label);
}

// ─── PERFORM ─────────────────────────────────────────────────────────────────────────────────────

void draw_perform_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    const Dx d{c, l, p};
    const songcore::Project& song = *s.project;
    const PerformState& state = s.perform;
    const SidebarInfo side = sidebar_info(s, -1);
    const Rect r = p.frame(c, l, "PERFORM", -1, side);
    c.mark_strip({});
    const Argb red = red_on(l.pal.ground);
    const std::string load = "CPU " + tenths(state.meanLoad) + "%   PEAK " + tenths(state.worstLoad) + "%";
    const bool desk = l.kind == ThemeKind::DESKTOP;   // in the title bar, left of the window's buttons
    const Argb bar = l.track(std::max(0, side.currentTrack));
    d.text(load, r.x + r.w - (desk ? 44 : 0) - d.width(load), desk ? 16 : l.lit ? 312 : l.kind == ThemeKind::FIELD ? r.y + r.h - 18 : 25, perform_load_level(state.worstLoad) ? (desk ? red_on(bar) : red) : desk ? l.ink_on(bar) : l.label_ink());

    const int gap = 10, w = (r.w - (desk ? 8 : 0) - 3 * gap) / 4, h = 112;
    for (int i = 0; i < songcore::PERFORM_SLOTS; ++i) {
        using Type = songcore::PerformSlot::Type;
        const auto& slot = song.perform[size_t(i)];
        const int x = r.x + (i % 4) * (w + gap), y = r.y + (i / 4) * (h + gap), ix = x + 10, iw = w - 20;
        const bool here = i == state.cursor, off = slot.type == Type::MUTE && perform_group_muted(song, i);
        const Argb fill = here ? p.bar_fill(l, l.track(0)) : l.pal.panel, ink = here ? l.ink_on(fill) : l.pal.text;
        const Argb soft = here ? ink : l.pal.label, bare = here ? with_alpha(ink, .25f) : l.pal.ground;
        p.box(c, l, x, y, w, h, fill);
        if (here) c.mark_focus(x, y, w, h);
        d.text(std::to_string(i + 1), ix, y + 10, soft);
        // The name and what it is set to take two lines each when they are long.
        const auto lines = [&](const std::string& t, int lx, int ly, int lw, Argb color) {
            const auto part = dx_wrap(p, l, t, lw);
            for (size_t k = 0; k < std::min<size_t>(2, part.size()); ++k) d.text(dx_fit(d, k ? part[k] + (part.size() > 2 ? ".." : "") : part[k], lw), lx, ly + int(k) * 14, color);
        };
        lines(perform_slot_title(song, i), ix + 16, y + 10, iw - 16, slot.type == Type::EMPTY ? soft : ink);
        lines(perform_slot_detail(song, state.filter, i), ix, y + 46, iw + 6, off && !here ? red_on(l.pal.panel) : soft);
        const int by = y + h - 26, raw = perform_slot_value(song, state.filter, i);
        const Argb bar = here ? ink : l.track(0);
        const int value = raw >= 0 ? c.tween(0x5000000u + uint32_t(i), raw) : raw;
        if (slot.type == Type::FILTER) {   // from the middle, which is OFF: left is low-pass, right high-pass
            const int mid = ix + iw / 2, reach = (value - 128) * (iw / 2) / 128;
            c.fill_rect(ix, by, iw, 8, bare);
            c.fill_rect(reach < 0 ? mid + reach : mid, by, std::abs(reach), 8, bar);
            c.fill_rect(mid, by - 3, 1, 14, soft);
        } else if (value >= 0) {
            c.fill_rect(ix, by, iw, 8, bare);
            c.fill_rect(ix, by, int(float(iw) * byte(value)), 8, bar);
        } else if (slot.type == Type::MUTE) {
            const int step = iw / 8;
            for (int t = 0; t < 8; ++t) {   // the group's tracks: filled when heard, an outline when muted
                const int bx = ix + t * step;
                const bool in = slot.tracks >> t & 1, muted = t < int(song.tracks.size()) && song.tracks[size_t(t)].mute;
                if (in && muted) c.stroke_rect(bx, by, step - 3, 8, here ? ink : l.track(t));
                else c.fill_rect(bx, by, step - 3, 8, in ? (here ? ink : l.track(t)) : bare);
                if (here && t == state.trackCursor) c.fill_rect(bx, by + 12, step - 3, 2, ink);
            }
        }
    }

    // How much of one core each track's sound costs.
    const int y = r.y + 2 * (h + gap) + 14, top = y + 24, tall = 64, step = r.w / 10;
    const int64_t drops = state.lateAtOpen >= 0 ? state.lateBlocks - state.lateAtOpen : 0;
    const std::string cut = perform_mono_note(state);
    const int cutX = r.x + d.text(cut.empty() ? "CPU PER TRACK, % OF ONE CORE" : "CPU %", r.x, y, l.label_ink()) + 16;
    const std::string lost = drops > 0 ? "DROPOUTS " + std::to_string(drops) : "NO DROPOUTS";
    const int lostX = r.x + r.w - d.width(lost);
    d.text(lost, lostX, y, drops > 0 ? red : l.label_ink());
    if (!cut.empty()) d.text(dx_fit(d, cut, lostX - 12 - cutX), cutX, y, d.ink());
    for (int lane = 0; lane < 10; ++lane) {
        const int x = r.x + lane * step, w = step - 10, cost = state.laneLoad[lane];
        const int high = std::min(tall, cost * tall / 333);   // full: a third of the core
        p.box(c, l, x, top, w, tall, l.pal.panel);
        c.fill_rect(x, top + tall - high, w, high, cost >= 250 ? red_on(l.pal.panel) : lane < 8 ? l.track(lane) : l.pal.label);
        dx_label(d, cost >= 100 ? std::to_string((cost + 5) / 10) : tenths(cost), x, top + tall + 8, w, 10, l.label_ink(), 1);
        const bool muted = lane < 8 && lane < int(song.tracks.size()) && song.tracks[size_t(lane)].mute;
        dx_label(d, perform_lane_name(state, lane), x, top + tall + 26, w, 10, muted ? l.empty_ink() : lane < 8 ? l.track_text(lane) : d.ink(), 1);
    }
}

// ─── The long sample ─────────────────────────────────────────────────────────────────────────────

void draw_sample_range_dx(Canvas& c, const AppState& s) {
    const Dx d = dx_begin(c, s);
    const DxLook& l = d.l;
    const LocalSampleRangeState& v = s.localSampleRange;
    const auto time = [&](int64_t frame) { return local_sample_time(frame, v.source.rate); };
    const Rect r = d.p.frame_full(c, l, "LONG SAMPLE", -1, top_line(s, ""));
    char facts[120];
    std::snprintf(facts, sizeof facts, "%.1f MB   %d HZ   %d-BIT %s   %s", double(v.source.dataBytes) / (1024. * 1024.), v.source.rate,
                  v.source.bits, v.source.isFloat ? "FLOAT" : v.source.channels == 2 ? "STEREO" : "MONO", time(v.source.totalFrames).c_str());
    const int big = d.width(v.title, 18) <= r.w ? 18 : 12;
    d.text(dx_fit(d, v.title, r.w, big), r.x, r.y, d.ink(), big);
    d.text(facts, r.x, r.y + 24, l.label_ink());

    if (v.help) {
        int y = r.y + 58;
        for (const char* text : {"The file plays from storage: the whole recording stays there, and is never changed.",
                                 "UP/DOWN picks a row, LEFT/RIGHT changes it. START plays or pauses.",
                                 "A on IN or OUT marks the place that is playing now.",
                                 "A+LEFT/RIGHT moves a mark by 10 ms, A+UP/DOWN by 10 seconds.",
                                 "R+LEFT/RIGHT moves the position by 5 seconds from any row.",
                                 "QUICK LENGTH sets OUT from IN, as long as this device's memory holds.",
                                 "CROP TO EDITOR saves the part as a new WAV and opens it. LOAD WHOLE FILE needs more memory."}) {
            for (const std::string& one : dx_wrap(d.p, l, text, r.w)) d.text(one, r.x, y, d.ink()), y += 18;
            y += 10;
        }
        d.text("B/SELECT BACK", r.x, l.kind == ThemeKind::DESKTOP ? 454 : 466, l.label_ink());
        return;
    }

    // The whole file as a line: the part from IN to OUT, and where it plays.
    const int bar = r.y + 74;
    const auto at = [&](int64_t frame) {
        return r.x + int(double(std::clamp<int64_t>(frame, 0, v.source.totalFrames)) * (r.w - 2) / double(std::max<int64_t>(1, v.source.totalFrames)));
    };
    d.text(v.source.playing ? "PLAYING" : "PAUSED", r.x, r.y + 50, l.label_ink());
    const std::string now = time(v.source.positionFrame);
    d.text(now, r.x + r.w - d.width(now), r.y + 50, d.ink());
    d.p.box(c, l, r.x, bar, r.w, 22, l.pal.panel);
    c.fill_rect(at(v.inFrame), bar, std::max(2, at(v.outFrame) - at(v.inFrame)), 22, l.track(0));
    c.fill_rect(at(v.source.positionFrame), bar - 4, 2, 30, d.ink());

    const std::string length = time(std::max<int64_t>(0, v.outFrame - v.inFrame));
    const std::pair<const char*, std::string> rows[] = {
        {"POSITION", now}, {"IN", time(v.inFrame)}, {"OUT", time(v.outFrame)}, {"QUICK LENGTH", length},
        {"PREVIEW", v.source.playing ? "PAUSE" : "PLAY FROM POSITION"}, {"CROP TO EDITOR", "NEW WAV, " + length}, {"LOAD WHOLE FILE", "CHECKS THE MEMORY FIRST"}};
    int y = bar + 40;
    const int rw = c.hints ? std::min(r.w, c.hints->w - 48) : r.w, mid = rw < 420 ? 130 : 210;   // name and value together
    for (int i = 0; i < 7; ++i, y += 28) {
        const bool here = v.row == i;
        const Argb fill = d.p.bar_fill(l, l.track(0)), on = l.ink_on(fill);
        if (here) d.p.box(c, l, r.x, y, rw, 24, fill), c.mark_focus(r.x, y, rw, 24);
        dx_label(d, rows[i].first, r.x + 10, y, mid - 30, 24, here ? on : l.label_ink());
        dx_label(d, rows[i].second, r.x + mid, y, rw - mid - 10, 24, here ? on : d.ink());
    }
    const std::string note = !v.message.empty() ? v.message : "THE EDITOR TAKES UP TO " + time(v.maxImportFrames) + " HERE";
    y = 428;
    for (const std::string& one : dx_wrap(d.p, l, note, r.w)) {
        if (y > 446) break;
        d.text(one, r.x, y, v.source.error.empty() ? d.ink() : red_on(l.pal.ground));
        y += 16;
    }
    d.text("START PLAY   A MARK/CHOOSE   SELECT GUIDE   B BACK", r.x, l.kind == ThemeKind::DESKTOP ? 454 : 466, l.label_ink());
}

// ─── First Beat ──────────────────────────────────────────────────────────────────────────────────

void draw_first_beat_dx(Canvas& c, const AppState& s) {
    const Dx d = dx_begin(c, s);
    const DxLook& l = d.l;
    const FirstBeatText text = first_beat_text(s.firstBeat.step);
    const int w = std::min(502, c.page_w() - 12), in = 14;
    const int x = l.sideLeft && !s.studioOpen ? DESIGN_W - 24 - w : 24;
    std::string keys = dx_keys(text.keys);
    // The old card parts its keys with wide gaps, which wrapping drops.
    for (size_t at; (at = keys.find("  ")) != std::string::npos;) keys.replace(at, keys.find_first_not_of(' ', at) - at, ", ");
    if (s.caps.touchLayouts) keys += " (ON-SCREEN BUTTONS)";
    struct Line { std::string text; Argb ink; };
    std::vector<Line> lines;
    const auto add = [&](const std::string& t, Argb ink) { for (std::string& one : dx_wrap(d.p, l, t, w - 2 * in)) lines.push_back({std::move(one), ink}); };
    if (text.why) add(text.why, l.pal.label);
    add(dx_keys(text.todo), l.pal.text);
    add(keys, l.pal.text);
    const int h = 38 + int(lines.size()) * 16 + 8;
    // Above the bottom line, or at the top when the cursor is there.
    const Rect cur = c.focus_mark();
    const int low = DESIGN_H - 24 - h;
    // Whole tracker rows (22 high from 76) disappear under the card, never half of one.
    const int cover = s.studioOpen ? low - 6 : 76 + (low - 6 - 76) / 22 * 22;
    const bool under = cur.w > 0 && cur.h > 0 && cur.y + cur.h > cover + 2 && cur.x < x + w && cur.x + cur.w > x;
    const int y = under ? 6 : low;
    c.begin_layer(false, Canvas::Place::CLEAR);
    c.reset_clip();
    const int top = under ? y - 6 : cover;
    if (l.kind == ThemeKind::DESKTOP || l.lit) d.p.dialog(c, l, {x, y, w, h}, "First beat: " + dx_keys(text.title));   // one more window
    else {
        c.fill_rect(x - 6, top, w + 12, y + h + 6 - top, l.pal.ground);
        d.p.box(c, l, x, y, w, h, l.pal.panel);
        const int after = x + in + d.p.text(c, l, "FIRST BEAT", x + in, y + 10, l.pal.text, 12) + 16;
        dx_label(d, dx_keys(text.title), after, y + 10, x + w - in - after, 10, l.pal.label);
    }
    for (int i = 0; i < FIRST_BEAT_STEPS; ++i)   // one piece a step, the done ones lit
        c.fill_rect(x + in + i * (w - 2 * in) / FIRST_BEAT_STEPS, y + (l.lit ? 35 : 28), (w - 2 * in) / FIRST_BEAT_STEPS - 2, 3,
                    i < int(s.firstBeat.step) ? l.track(0) : l.lit ? l.pal.empty : l.pal.ground);
    int ty = y + 40;
    for (const Line& one : lines) d.text(one.text, x + in, ty, one.ink), ty += 16;
}

// ─── Start-up, idle ──────────────────────────────────────────────────────────────────────────────

// Eight lanes of blocks in the track colours, sliding left: the picture both share. `shown` 0..1 uncovers it from the left.
static void lanes(const Dx& d, int top, int h, uint64_t ms, float shown) {
    const int pitch = h / 8, cell = 32, right = int(float(DESIGN_W) * shown);
    for (int t = 0; t < 8; ++t) {
        const int64_t slid = int64_t(ms) * (t % 3 + 2) / 100;
        for (int i = 0; i <= DESIGN_W / cell + 4; ++i) {
            const int64_t n = slid / cell + i;
            const uint32_t roll = (uint32_t(n) * 2654435761u ^ uint32_t(t + 1) * 40503u * 977u) >> 13 & 15u;
            if (roll > 6) continue;
            const int x = int(int64_t(i) * cell - slid % cell), w = std::min(x + int(cell * (1 + roll % 3)) - 6, right) - std::max(x, 0);
            if (w <= 0) continue;
            const Argb fill = roll % 2 ? d.l.track(t) : d.l.pal.panel;
            if (d.l.kind == ThemeKind::TRANSIT) d.p.box(d.c, d.l, std::max(x, 0), top + t * pitch, w, pitch - 6, fill);   // pieces of line, round at both ends
            else d.c.fill_rect(std::max(x, 0), top + t * pitch, w, pitch - 6, fill);
        }
    }
}

void draw_splash_dx(Canvas& c, const AppState& s) {
    const Dx d = dx_begin(c, s);
    const bool still = s.settings.motion != MOTION_SHOW;
    const float p = still || !std::isfinite(s.splashProgress) ? 1.f : std::clamp(s.splashProgress, 0.f, 1.f);
    c.reset_clip();
    const Rect in = d.p.backdrop(c, d.l);
    const Canvas::ClipScope clip(c, in.x, in.y, in.w, in.h);
    const auto middle = [&](const std::string& t, int y, Argb ink, int size) { d.text(t, (DESIGN_W - d.width(t, size)) / 2, y, ink, size); };
    brand::mark(c, (DESIGN_W - 96) / 2, 84, 96, d.ink(), d.l.track_text(0));
    middle("TRACKWERK DX", 206, d.ink(), 48);
    middle("SYNTHESIS   SAMPLES   SEQUENCES", 256, d.l.label_ink(), 12);
    lanes(d, 310, 112, still ? 0 : uint64_t(p * 1800.f), std::min(1.f, p * 1.4f));
    if (!still) middle("KID BUNKA PRESENTS   ANY KEY SKIPS", 452, d.l.label_ink(), 12);
}

void draw_attract_dx(Canvas& c, const AppState& s, uint64_t ms) {
    const Dx d = dx_begin(c, s);
    c.reset_clip();
    const Rect in = d.p.backdrop(c, d.l);
    const Canvas::ClipScope clip(c, in.x, in.y, in.w, in.h);
    // The words move to another place every 12 s, so nothing burns into the screen.
    const int part = int(ms / 12000 % 3), y = part == 0 ? 40 : part == 1 ? 330 : 185;
    lanes(d, part == 0 ? 190 : 24, part == 2 ? 144 : 272, ms, 1.f);
    if (part == 2) lanes(d, 312, 144, ms + 7000, 1.f);
    const std::string name = s.project && !s.project->name.empty() ? s.project->name : "UNTITLED";
    const int bpm = s.project ? songcore::tempo_in_force(*s.project) : 120;
    brand::mark(c, 24, y, 80, d.ink(), d.l.track_text(0));
    d.text("TRACKWERK DX", 128, y + 6, d.l.label_ink(), 18);
    d.text(dx_fit(d, name, DESIGN_W - 152, 48), 128, y + 30, d.ink(), 48);
    d.text(std::to_string(bpm) + " BPM   ANY KEY GOES BACK", 128, y + 72, d.l.label_ink());
}

void draw_resample_mark_dx(Canvas& c, const AppState& s) {
    const auto& v = s.resampleView;
    if (!v.active && !v.saving && !v.failed) return;
    const DxLook l = make_look(s.settings);
    const Argb ink = v.saving ? l.track(0) : red_on(l.pal.ground);
    const int full = c.page_w(), w = v.active && v.limit > 0 ? std::clamp(int(double(full) * double(v.frames) / double(v.limit)), 1, full) : full;
    c.begin_layer(false, Canvas::Place::BOTTOM);
    c.fill_rect(0, DESIGN_H - 3, full, 3, l.pal.panel);
    c.fill_rect(0, DESIGN_H - 3, w, 3, ink);
}

}  // namespace pt::ui
