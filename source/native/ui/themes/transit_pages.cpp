// TRANSIT's sampler and sound browser, over the whole width (specs/themes/screens20-*).

#include <cstdio>

#include "studio/synth.h"
#include "ui/synth_list.h"
#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/modules/oscilloscope.h"
#include "ui/parts_dx.h"
#include "ui/premium.h"
#include "ui/screens_dx_parts.h"
#include "ui/song_pointer.h"
#include "ui/studio.h"
#include "ui/studio_synth_picker.h"
#include "ui/themes/theme_transit.h"

namespace pt::ui::transit {

namespace {

using M = SampleEditorModule;
constexpr int X = 16, TOP = 52, BOTTOM = 450;

// The sample on screen: the frames from `start`, `len` of them, over `w` pixels.
struct View {
    int x, w;
    int64_t start, len;
    int  at(double frame) const { return x + static_cast<int>(std::clamp((frame - double(start)) * w / double(len), -1e6, 1e6)); }
    bool shows(int px) const { return px >= x && px <= x + w; }
};

void cells(const Pen& p, const SampleEditorState& s, const std::vector<M::Cell>& row, int y, int w0, int track) {
    const int n = static_cast<int>(row.size()), gap = n > 4 ? 6 : 8;
    const bool name = n == 1 && (row[0].row == 18 || row[0].row == -1);
    std::vector<M::CellText> text;
    std::vector<int> need;
    int sum = 0;
    for (const auto& cell : row) {
        text.push_back(M::cell_text(cell, s));
        auto& t = text.back();
        t.label = sentence(t.label);
        if (!t.button && t.value.size() > 3) t.value = sentence(t.value);
        need.push_back(p.tw(t.label) + (t.button ? 14 : 24 + (t.value.size() <= 3 ? Pen::mw(t.value) : p.tw(t.value))));
        sum += need.back();
    }
    const int spare = std::max(0, w0 - sum - gap * (n - 1));
    int x = X;
    for (int i = 0; i < n; ++i) {
        const size_t k = static_cast<size_t>(i);
        // On the page's four columns, or, more of them in a row, each as wide as its words.
        const int w = name ? w0 : n <= 4 ? (w0 + 8) / 4 - 8 : std::min(need[k] + spare / n, X + w0 - x);
        const bool on = row[k].row >= 0 && s.cursorRow == row[k].row && s.cursorCol == row[k].col;
        if (text[k].button) pill_button(p, text[k].label, x, y, w, 22, on);
        else pill(p, {text[k].label, text[k].value, sampler_bar_dx(s, row[k]), on, track}, x, y, w, 22);
        x += w + gap;
    }
}

void letter(const Pen& p, const char* s, int x, int y) {
    p.rr(x, y, 17, 16, 8, p.ink);
    p.tc(s, x, 17, y + 2, p.bg);
}

void wave(const Pen& p, const SampleEditorState& s, const View& v, int y, int h, Argb c) {
    const int W0 = v.w, cy = y + h / 2, slices = sampler_slices_dx(s), marks = s.marker_count();
    p.rr(X, y, W0, h, 8, p.pan);
    const auto lit = sampler_lit_dx(s);
    for (const auto& [a, b] : lit) {
        const int xa = std::clamp(v.at(double(a)), X, X + W0), xb = std::clamp(v.at(double(b)), X, X + W0);
        p.r(xa, y, xb - xa, h, mix(c, p.bg, .68f));
    }
    const int bins = static_cast<int>(s.waveformData.size() / 2);
    if (!bins) {
        const bool none = s.totalFrames <= 0;
        p.tc(none ? "No sample loaded" : "Waveform loading", X, W0, cy - 30, p.panInk, 18);
        if (none) p.tc("Choose Load on the File page", X, W0, cy + 6, p.panSoft);
        return;
    }
    const float gain = static_cast<float>(1 << std::clamp(s.waveformGain, 0, 3));
    const Argb quiet = mix(c, p.bg, .35f);
    const auto inside = [&](int64_t f) { return std::any_of(lit.begin(), lit.end(), [&](const auto& r) { return f >= r.first && f < r.second; }); };
    for (int i = 0; i * 4 < W0 - 4; ++i) {
        const int from = i * 4 * bins / W0, to = std::max(from + 1, (i + 1) * 4 * bins / W0);
        float a = 0.f;
        for (int b = from; b < to && b < bins; ++b)
            a = std::max({a, std::abs(s.waveformData[static_cast<size_t>(b) * 2]), std::abs(s.waveformData[static_cast<size_t>(b) * 2 + 1])});
        const int n = std::max(1, static_cast<int>(std::min(a * gain, 1.f) * static_cast<float>(h / 2 - 6)));
        p.r(X + i * 4 + 1, cy - n, 2, 2 * n, inside(v.start + int64_t(i) * 4 * v.len / W0) ? c : quiet);
    }
    // The line, a stop where each slice starts.
    p.track({{X + 8., double(cy)}, {X + W0 - 8., double(cy)}}, 4, c);
    const auto stop = [&](int64_t frame, bool on) {
        const int px = v.at(double(frame));
        if (!v.shows(px)) return;
        const double at = std::max(X + 9., double(px));
        p.stop(at, cy, on ? 9 : 7, on ? p.ink : c, on ? 4.5 : 3.5, on ? c : p.bg);
    };
    const int hand = s.picking ? s.pickCursor : s.sliceIndex;
    for (int k = 0; k < slices; ++k) {
        int64_t a = 0, b = 0;
        s.slice_bounds(k, a, b);
        if (k != hand) stop(a, false);
    }
    if (!slices) for (int k = 0; k < marks; ++k) stop(s.marker_position(k), false);
    if (hand >= 0 && hand < slices) { int64_t a = 0, b = 0; s.slice_bounds(hand, a, b); stop(a, true); }

    const auto line = [&](double frame, int w) { const int px = v.at(frame); if (v.shows(px)) p.r(std::min(px, X + W0 - w), y + 1, w, h - 2, p.ink); };
    if (s.picks.empty() && !s.picking && (s.page == M::PAGE_EDIT || s.selectionStart > 0 || s.selectionEnd < s.totalFrames)) {
        const int a = v.at(double(s.selectionStart)), b = v.at(double(s.selectionEnd));
        line(double(s.selectionStart), 1);
        line(double(s.selectionEnd), 1);
        if (v.shows(a)) letter(p, "S", std::min(a, X + W0 - 17), y);
        if (v.shows(b)) letter(p, "E", std::max(b - 17, X), y + (v.shows(a) && b - a < 38 ? 20 : 0));
    }
    if (s.hitReview.open)
        for (const int f : s.hitReview.hits) {
            const int px = v.at(f);
            if (v.shows(px)) for (int j = 0; j < h; j += 8) p.r(std::min(px, X + W0 - 1), y + j, 1, std::min(5, h - j), p.ink);
        }
    if (s.pendingCut >= 0 && v.shows(v.at(double(s.pendingCut)))) {
        line(double(s.pendingCut), 2);
        letter(p, "+", std::min(v.at(double(s.pendingCut)) + 2, X + W0 - 17), y + 40);
    }
    if (s.picking) {
        int64_t a = 0, b = 0;
        s.slice_bounds(s.pickCursor, a, b);
        const int xa = std::clamp(v.at(double(a)), X, X + W0), xb = std::clamp(v.at(double(b)), X, X + W0);
        if (xb > xa) theme().outline(p.c, p.l, {xa, y, xb - xa, h}, p.ink);
    }
    if (s.playbackPosition >= 0.f) line(double(s.playbackPosition) * double(s.totalFrames), 2);
}

// The slices' numbers over the wave, the one in hand on a pill.
void numbers(const Pen& p, const SampleEditorState& s, const View& v, int y) {
    const int n = sampler_slices_dx(s), hand = s.picking ? s.pickCursor : s.sliceIndex;
    int handA = 0, handB = 0;
    const auto span = [&](int k, int& a, int& b) {
        int64_t fa = 0, fb = 0;
        s.slice_bounds(k, fa, fb);
        a = std::clamp(v.at(double(fa)), X, X + v.w), b = std::clamp(v.at(double(fb)), X, X + v.w);
        return b > a;
    };
    if (hand >= 0 && hand < n && span(hand, handA, handB)) {
        handB = std::max(handB, handA + p.tw(hex2(hand)) + 10);
        if (handB > X + v.w) handA -= handB - X - v.w, handB = X + v.w;
        p.rr(handA, y, handB - handA, 17, 8, p.ink);
        p.tc(hex2(hand), handA, handB - handA, y + 3, p.bg);
    }
    int last = X - 4;
    for (int k = 0; k < n; ++k) {
        int a = 0, b = 0;
        if (k == hand || !span(k, a, b)) continue;
        const int w = p.tw(hex2(k));
        if (b - a < w + 4 || a + 3 < last + 4 || (handB > handA && a + 3 + w + 4 > handA && a < handB)) continue;
        p.t(hex2(k), a + 3, y + 3, s.picked(k) ? p.ink : p.soft);
        last = a + 3 + w;
    }
}

}  // namespace

bool draw_sampler(Canvas& c, const AppState& app, const DxLook& l) {
    const SampleEditorState& s = app.sampleEditor;
    const Pen p(c, l);
    const Dx d = dx_begin(c, app);
    const int track = app.project ? std::clamp(pointer_track(app), 0, 7) : 0, W0 = DESIGN_W - 2 * X;
    const Argb k = p.tk(track);
    theme().frame_full(c, l, "SAMPLER", track, top_line(app, (s.sampleName.empty() ? "UNTITLED" : s.sampleName) + (s.isModified ? " *" : "")));
    theme().tabs(c, l, {"SLICE", "EDIT", "FX", "FILE"}, s.page, X, TOP, W0, false, track);

    const auto rows = M::page_rows(s, s.page);
    // The strip (ZOOM .. REDO) stands under the page's rows, where DOWN from the last row arrives.
    const int lines = s.picking ? 4 : std::max(4, static_cast<int>(rows.size())), h = BOTTOM - TOP - 38 - 22 - lines * 26 - 8 - 20;
    const View v{X, W0, s.view_start(), std::max<int64_t>(s.view_end() - s.view_start(), 1)};
    int y = TOP + 38;
    numbers(p, s, v, y);
    y += 20;
    wave(p, s, v, y, h, k);
    if (s.totalFrames > 0 && v.len < s.totalFrames) {   // zoomed in: which part of the file this is
        const double a = X + 4 + double(v.start) * (W0 - 8) / double(s.totalFrames), b = a + std::max(4., double(v.len) * (W0 - 8) / double(s.totalFrames));
        p.track({{X + 4., y + h - 5.}, {X + W0 - 4., y + h - 5.}}, 2, p.dim);
        p.track({{a, y + h - 5.}, {std::min(b, X + W0 - 4.), y + h - 5.}}, 4, p.ink);
    }
    y += h + 6;

    const std::string message = M::wave_message(s);
    if (!message.empty()) {
        p.t(p.fit(sentence(message), W0), X, y, p.ink);
    } else if (s.totalFrames > 0) {
        char right[40];
        const double ms = s.sampleRate > 0 ? 1000.0 * double(s.fine_step()) / s.sampleRate : 0.0;
        if (s.page == M::PAGE_SLICE && s.sliceMethod == M::SLICE_TRANSIENT) std::snprintf(right, sizeof(right), "%d hits found", sampler_slices_dx(s));
        else if (ms < 1.0) std::snprintf(right, sizeof(right), "Step %d fr", static_cast<int>(s.fine_step()));
        else std::snprintf(right, sizeof(right), "Step %.1f ms", ms);
        std::string left = (s.sampleName.empty() ? "Untitled" : s.sampleName) + (s.hasStereoData ? ", stereo, " : ", mono, ") + sentence(M::time_text(s.totalFrames, s.sampleRate));
        if (v.len < s.totalFrames) left = sentence(M::time_text(v.start, s.sampleRate)) + " to " + sentence(M::time_text(v.start + v.len, s.sampleRate));
        else if (s.page != M::PAGE_SLICE) left += ", " + num(s.sampleRate) + " Hz, " + s.bpm_display();
        p.t(p.fit(left, W0 - p.tw(right) - 16), X, y, p.soft);
        p.tr(right, X + W0, y, p.soft);
    }
    y += 20;

    const auto say = [&](const std::string& t, int row, Argb ink) { p.t(p.fit(t, W0), X, y + row * 26 + 5, ink); };
    if (s.picking) {
        say("Picking slices", 0, p.ink);
        say("A picks, A on a pick: done", 1, p.soft);
        say("B unpicks, hold B: clear all", 2, p.soft);
        say("Start plays the slice", 3, p.soft);
        foot(p, "D-pad move     R + left/right leave");
        return true;
    }
    for (size_t i = 1; i < rows.size(); ++i) {
        const int row = static_cast<int>(i) - 1;
        if (i == 1 && s.page == M::PAGE_SLICE && sampler_reviewing_dx(s)) {
            const bool chop = s.chopReview.open();
            const int at = chop ? s.chopReview.selected : s.hitReview.auditionSlice;
            const size_t of = chop ? s.chopReview.slices.size() : s.hitReview.hits.size() + 1;
            say("Preview " + num(at + 1) + " of " + std::to_string(of), row, p.ink);
            p.tr("Left/right slice     Start play", X + W0, y + row * 26 + 5, p.soft);
        } else {
            cells(p, s, rows[i], y + row * 26, W0, track);
        }
    }
    cells(p, s, rows[0], y + (lines - 1) * 26, W0, track);
    if (s.page == M::PAGE_SLICE && s.sliceMethod == M::SLICE_OFF && !sampler_reviewing_dx(s)) say("Slicing is off: set a mode, add a mark or find hits", 2, p.soft);
    if (app.settings.helpMode != static_cast<int>(HelpMode::OFF)) foot(p, "A edit     B back     Select help");
    draw_sampler_boxes_dx(d, app, track);
    return true;
}

bool draw_sounds(Canvas& c, const AppState& s, const DxLook& l) {
    constexpr int ROWS = 11, RH = 25, H = RH - 3, CW = 100;
    const auto& pick = s.studioSynthPicker;
    const Pen p(c, l);
    const int track = s.project ? std::clamp(pointer_track(s), 0, 7) : 0, W0 = DESIGN_W - 2 * X, R = X + W0;
    const Argb k = p.tk(track);
    theme().frame_full(c, l, "SOUNDS", track, top_line(s, "for Instrument " + hex2(s.currentInstrument) + (studio_synth_live(s) ? "" : " (draft)")));

    // LEFT / RIGHT walks the row of stops, then down the kinds at the left.
    const int tab = static_cast<int>(pick.tab), all = static_cast<int>(SoundTab::ALL);
    theme().tabs(c, l, {"Presets", "Stars", "Recent", "All"}, std::min(tab, all), X, TOP, W0, false, track);
    const int ly = TOP + 40, lx = X + CW + 14, rw = R - lx, ty = (H - 12) / 2;
    p.r(lx - 9, ly, 1, ROWS * RH - 4, p.dim);
    static_assert(kSoundTabCount - static_cast<int>(SoundTab::ALL) <= ROWS, "a row for each kind");
    for (int i = all; i < kSoundTabCount; ++i) {
        const int y = ly + (i - all) * RH;
        if (i == tab) p.rr(X, y, CW, H, H / 2, mix(k, p.bg, .6f));
        p.t(sentence(sound_tab_name(static_cast<SoundTab>(i))), X + 8, y + ty, i == tab ? Pen::on(mix(k, p.bg, .6f)) : p.soft);
    }

    const bool presets = pick.tab == SoundTab::MODEL;
    static const std::vector<SoundEntry> none;
    const auto& sounds = presets ? none : browser_rows(s, pick.tab);
    const int count = presets ? studio::variation_count(s.studioModel) : static_cast<int>(sounds.size());
    const int row = std::clamp(presets ? pick.item : pick.rows[static_cast<size_t>(pick.tab)], 0, std::max(0, count - 1));
    const int first = std::clamp(row - ROWS / 2, 0, std::max(0, count - ROWS)), last = std::min(count, first + ROWS);
    const int nameX = lx + 30, synthX = nameX + static_cast<int>(rw * .34), typeX = nameX + static_cast<int>(rw * .65);
    std::string current;
    for (int i = first; i < last; ++i) {
        std::string name, synth, type, note;
        bool star = false;
        if (presets) {
            name = studio_synth_preset_label(s.studioModel, i);
            synth = studio::model_name(s.studioModel);
            if (!s.studioSynthCustom && i == s.studioVariation) note = "current";
        } else {
            const SoundEntry& e = sounds[static_cast<size_t>(i)];
            name = e.variant, synth = e.family, type = sentence(e.group);
            if (e.key == pick.usedKey) note = "in slot";
            star = sound_is_favorite(s.settings.soundFavorites, e.key);
        }
        const int y = ly + (i - first) * RH;
        const bool on = i == row;
        const Argb q = on ? p.bg : p.ink, q2 = on ? mix(q, p.ink, .25f) : p.soft;
        if (on) p.rr(lx, y, rw, H, H / 2, p.ink), c.mark_cursor(lx, y, rw, H), current = name;
        if (star) p.star(lx + 15, y + H / 2, 6.5, k);
        const int end = note.empty() ? R - 10 : R - 18 - p.tw(note);
        p.t(p.fit(name, synthX - 8 - nameX), nameX, y + ty, q);
        p.t(p.fit(synth, (type.empty() ? end : typeX - 8) - synthX), synthX, y + ty, q2);
        if (end - typeX >= p.tw(type)) p.t(type, typeX, y + ty, q2);
        if (!note.empty()) p.tr(note, R - 10, y + ty, q2);
    }
    if (count == 0) {
        const char* a = "No sounds in this kind", *b = "";
        if (pick.tab == SoundTab::FAV) a = "No stars yet", b = "R on a sound stars it";
        else if (pick.tab == SoundTab::RECENT) a = "Nothing used yet", b = "A on a sound uses it";
        else if (!s.soundLibrary.found) a = "Factory sounds not found", b = "Instrument, Load opens .pti files";
        p.tc(a, lx, rw, ly + 110, p.ink);
        p.tc(b, lx, rw, ly + 134, p.soft);
    }

    int y = ly + ROWS * RH + 4;
    if (last < count) {
        const std::string more = num(last + 1);
        const int w = std::max(54, p.tw(more) + 26), x0 = R - w + (w - p.tw(more) - 15) / 2;
        p.rr(R - w, y, w, 18, 6, k);
        p.t(more, x0, y + 3, Pen::on(k));
        p.chev_down(x0 + p.tw(more) + 9, y + 6, Pen::on(k));
    }
    p.t(count ? num(first + 1) + "-" + num(last) + " of " + num(count) : "0 sounds", nameX, y + 3, p.soft);
    y += 26;

    // The listening panel: what is heard, and what the keys do with the sound under the cursor.
    const int ph = std::min(100, BOTTOM - y), pw = static_cast<int>(W0 * .46);
    DxPlot heard;
    heard.middle = true;
    if (pick.previewSounding && s.waveform)
        for (int i = 0; i < pw / 3; ++i)
            heard.line.push_back({static_cast<float>(i) / static_cast<float>(pw / 3 - 1), .5f + .5f * std::clamp(s.waveform[i * (WAVEFORM_SIZE - 1) / (pw / 3)], -1.f, 1.f)});
    theme().plot(c, l, heard, {X, y, pw, ph}, track);
    const int tx = X + pw + 16, tw = R - tx, sp = std::min(24, (ph - 12) / 2);
    std::string level = "Hold L to listen";
    if (!presets) {
        level += ", " + num(s.settings.soundPreviewLevel) + "%";
        if (pick.previewCeiling > 0 && s.settings.soundPreviewLevel > pick.previewCeiling) level += ", max " + num(pick.previewCeiling);
    }
    p.t(p.fit(current, tw), tx, y, p.ink);
    p.t(p.fit(level, tw), tx, y + sp, p.soft);
    p.t(pick.confirmReplace ? "A replaces, B keeps" : presets ? "A loads it" : "A loads it, R stars it", tx, y + 2 * sp, pick.confirmReplace ? p.ink : p.soft);
    if (!s.studioMessage.empty()) p.t(p.fit(s.studioMessage, W0), X, 460, p.ink);
    else if (s.settings.helpMode != static_cast<int>(HelpMode::OFF)) foot(p, "A load     B back     Select help");
    return true;
}

// The synths and a synth's engines: the sound browser's page with the icon beside the list.
bool draw_synths(Canvas& c, const AppState& s, const DxLook& l) {
    constexpr int RH = 25, H = RH - 3;
    const Pen p(c, l);
    const int track = s.project ? std::clamp(pointer_track(s), 0, 7) : 0, W0 = DESIGN_W - 2 * X, R = X + W0;
    const Argb k = p.tk(track);
    const SynthList v = synth_list(s);
    theme().frame_full(c, l, v.engines ? "ENGINES" : "SYNTHS", track, top_line(s, v.subtitle));
    theme().tabs(c, l, {v.title}, 0, X, TOP, W0, false, track);
    draw_synth_list(c, theme(), l, v, {X, R, TOP + 40, RH, H, (H - 12) / 2, p.ink, p.soft, p.dim,
        [&](int x, int y, int w, int h, bool on) -> std::pair<Argb, Argb> {
            if (!on) return {p.ink, p.soft};
            p.rr(x, y, w, h, h / 2, p.ink);
            c.mark_cursor(x, y, w, h);
            return {p.bg, mix(p.bg, p.ink, .25f)};
        },
        [&](int x, int y, int w, int h) {
            const Argb g = mix(k, p.bg, .6f);
            p.rr(x, y, w, h, h / 2, g);
            return Pen::on(g);
        },
        [&](int n, char dir, int right, int y) {
            const std::string t = num(n);
            if (dir != 'v') return theme().scroll_tab(c, l, t, dir, right - p.tw(t) - 24, y);
            const int w = std::max(54, p.tw(t) + 26), x0 = right - w + (w - p.tw(t) - 15) / 2;
            p.rr(right - w, y, w, 18, 6, k);
            p.t(t, x0, y + 3, Pen::on(k));
            p.chev_down(x0 + p.tw(t) + 9, y + 6, Pen::on(k));
        }});
    if (!s.studioMessage.empty()) p.t(p.fit(s.studioMessage, W0), X, 460, p.ink);
    else if (s.settings.helpMode != static_cast<int>(HelpMode::OFF)) foot(p, v.keys);
    return true;
}

}  // namespace pt::ui::transit
