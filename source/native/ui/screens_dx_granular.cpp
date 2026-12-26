// Sample Granular in the new look: the sample with its grains, the settings, the actions, and the list of
// grain presets. Rows, actions and keys are those of sample_granular_ui.cpp.
#include "ui/studio_pages_dx.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "songcore/note_tables.h"
#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/sample_granular_presets.h"
#include "ui/sample_granular_ui.h"
#include "ui/std_filesystem.h"

namespace pt::ui {

namespace {

using songcore::hex2;
constexpr int kMax = studio::granular::kMaxGrains;

template <class... Args> std::string text_of(const char* format, Args... args) {
    char out[80];
    std::snprintf(out, sizeof out, format, args...);
    return out;
}

// Frames of the sample along `w` pixels from `x`.
struct Span {
    double first, end;
    int x, w;
    bool has(double frame) const { return frame >= first && frame < end; }
    int at(double frame) const { return x + int(std::lround(std::clamp((frame - first) / (end - first), 0., 1.) * (w - 1))); }
};

// The sample as a line, each grain a dash as long as what it reads, high or low by its place in the stereo
// picture and coloured by its direction; under it the whole sample with the part shown above marked.
void wave(const StudioPage& v, int y) {
    const DxLook& l = v.l;
    const auto& g = v.s.sampleGranular;
    const auto& snap = g.snapshot;
    const bool cursor = v.s.studioRow == kGranularWaveRow, source = !g.waitingForSource && snap.sourceValid && snap.instrumentId == v.s.currentInstrument &&
        snap.firstFrame >= 0 && snap.endFrame > snap.firstFrame && snap.endFrame <= snap.sourceFrames && snap.sourceRate > 0. && std::isfinite(snap.sourceRate);
    const bool ready = source && g.waveformReady && g.waveformInstrument == v.s.currentInstrument && g.waveformGeneration == snap.sourceGeneration &&
        g.waveformFirst >= snap.firstFrame && g.waveformEnd <= snap.endFrame && g.waveformEnd > g.waveformFirst;
    const bool sounding = snap.active && source;

    const std::string mode = g.waveformMode == GranularWaveformMode::Position ? "A+ARROWS: POSITION" : "A+ARROWS: VIEW";
    const std::string count = text_of("%d / %d GRAINS", sounding ? std::clamp(snap.activeGrains, 0, kMax) : 0, kMax);
    v.right_text(count, v.x + v.w, y + l.px(5), sounding ? v.ink() : l.label_ink());
    v.row(g.sourcePath.empty() ? "SAMPLE" : path_name(g.sourcePath), cursor ? mode : "", v.x, y, v.w - v.p.text_width(l, count, 12) - l.px(16), cursor);

    const int top = y + l.px(26), h = l.px(78);
    if (!ready) {
        const char* hint = g.waitingForSource || source ? "PREPARING THE SAMPLE" : g.sourcePath.empty() ? "NO SAMPLE: CHOOSE LOAD SAMPLE" : "THIS SAMPLE IS NOT AVAILABLE";
        v.p.text(v.c, l, hint, v.x + (v.w - v.p.text_width(l, hint, 12)) / 2, top + h / 2, l.label_ink(), 12);
        return;
    }
    DxPlot line;
    line.middle = true;
    for (int i = 0; i < 2 * kSampleGranularWaveBins; ++i) {
        const float at = g.waveform[size_t(i)];
        line.line.push_back({float(i) / (2 * kSampleGranularWaveBins - 1), .5f + .5f * (std::isfinite(at) ? std::clamp(at, -1.f, 1.f) : 0.f)});
    }
    v.p.plot(v.c, l, line, {v.x, top, v.w, h}, v.tint);

    const Span all{double(snap.firstFrame), double(snap.endFrame), v.x, v.w}, view{double(g.waveformFirst), double(g.waveformEnd), v.x, v.w};
    const double position = all.first + std::clamp(g.parameters.position, 0.f, 1.f) * (all.end - all.first - 1.);
    const Argb forward = part_ink(l, 0, 6), back = part_ink(l, 5, 6);
    const auto grain_ink = [&](const studio::granular::GrainSnapshot& at) { return at.signedReadIncrement < 0. ? back : forward; };
    const auto shown = [&](const studio::granular::GrainSnapshot& at) {
        return at.active && all.has(at.sourceFrame) && std::isfinite(at.signedReadIncrement) && std::isfinite(at.window) && std::isfinite(at.pan);
    };
    if (sounding) {
        for (const auto& at : snap.grains) {
            if (!shown(at) || !view.has(at.sourceFrame)) continue;
            const double reach = at.signedReadIncrement * at.lengthFrames, start = at.sourceFrame - at.signedReadIncrement * at.ageFrames;
            const int gy = top + h / 2 + int(std::clamp(at.pan, -1.f, 1.f) * float(h) * .38f), size = l.px(3 + int(std::clamp(at.window, 0.f, 1.f) * 5.f));
            const int a = view.at(std::min(start, start + reach)), b = view.at(std::max(start, start + reach));
            v.c.fill_rect(a, gy, std::max(1, b - a), l.px(2), grain_ink(at));
            v.c.fill_rect(view.at(at.sourceFrame) - size / 2, gy - size / 2, size, size, grain_ink(at));
        }
        if (view.has(snap.scanSourceFrame)) v.c.fill_rect(view.at(snap.scanSourceFrame), top, l.px(1), h, forward);
    }
    if (view.has(position)) {   // where the grains start from: a post with a foot
        const int x = view.at(position);
        v.c.fill_rect(x - l.px(1), top, l.px(3), h, v.ink());
        v.c.fill_rect(std::clamp(x - l.px(6), v.x, v.x + v.w - l.px(13)), top + h - l.px(3), l.px(13), l.px(5), v.ink());
    }

    const int low = top + h + l.px(6);
    v.p.box(v.c, l, v.x, low, v.w, l.px(8), l.pal.panel);
    v.c.fill_rect(all.at(view.first), low, std::max(l.px(2), all.at(view.end) - all.at(view.first)), l.px(8), l.empty_ink());
    if (sounding) for (const auto& at : snap.grains)
        if (shown(at)) v.c.fill_rect(all.at(at.sourceFrame) - l.px(1), low + l.px(2), l.px(3), l.px(4), grain_ink(at));
    v.c.fill_rect(all.at(position) - l.px(1), low, l.px(3), l.px(8), v.ink());

    const double zoom = (all.end - all.first) / (view.end - view.first);
    int x = v.x;
    const auto say = [&](const std::string& text, Argb ink) { x += v.p.text(v.c, l, text, x, low + l.px(14), ink, 12) + l.px(20); };
    say(text_of("%.2f-%.2f S", view.first / snap.sourceRate, view.end / snap.sourceRate), l.label_ink());
    say(text_of("START %.2f S", position / snap.sourceRate), v.ink());
    if (sounding) say(snap.frozen ? "FROZEN" : snap.releasing ? "RELEASE" : "SCAN", l.label_ink());
    v.right_text(zoom <= 1.000001 ? "WHOLE" : text_of("ZOOM %.2g", zoom), v.x + v.w, low + l.px(14), l.label_ink());
}

void editor(const StudioPage& v) {
    const DxLook& l = v.l;
    const AppState& s = v.s;
    const auto& g = s.sampleGranular;
    const auto& in = s.project->instruments[size_t(s.currentInstrument)];
    const int half = v.w / 2;
    v.p.field(v.c, l, "SLOT", hex2(s.currentInstrument), v.x, l.px(90), l.px(92), l.px(24), s.studioRow == 0, v.tint);
    v.p.field(v.c, l, "GRANULAR", in.granularEnabled ? "ON" : "OFF", v.x + l.px(100), l.px(90), half - l.px(100), l.px(24), s.studioRow == 1, v.tint);
    v.p.field(v.c, l, "PRESET", g.presetName.empty() ? "CURRENT" : g.presetName, v.x + half, l.px(90), v.w - half, l.px(24), s.studioRow == 2, v.tint);
    wave(v, l.px(118));

    const int count = sample_granular_control_count(s), pages = sample_granular_page_count(), page = std::clamp(s.studioSynthPage, 0, pages - 1);
    const std::string at = std::to_string(page + 1) + " / " + std::to_string(pages) + "  R+</>";
    v.p.section(v.c, l, sample_granular_page_name(s), v.x, l.px(262), v.w - v.p.text_width(l, at, 12) - l.px(12), v.tint);
    v.right_text(at, v.x + v.w, l.px(262), l.label_ink());
    for (int i = 0; i < count; ++i)
        v.p.control(v.c, l, sample_granular_control_label(s, i), sample_granular_control_value(s, i), v.x, l.px(280 + i * 26), v.c.row_w(v.w),
                    float(std::clamp(sample_granular_control_level(s, i), 0, 255)) / 255.f, s.studioRow == i + 3, v.tint);

    using Take = studio::GranularDiskTake::State;
    const auto& take = g.recording;
    const int row = std::max(6, 3 + count), gap = l.px(8);
    const bool busy = granular_recording_busy(take);
    const int amount = g.compareMorph.amount;
    // shortcut: "Save settings" and "Load preset" keep their two jobs under shorter names, until the preset
    // browser is shared with the other synths (specs/studio-tabs-audit.md).
    const std::string names[] = {in.granularEnabled ? "TURN OFF" : "TURN ON", "LOAD SAMPLE", "CROP / EDIT", "SAVE", "LOAD PRESET",
                                 take.state == Take::Stopping ? "SAVING" : busy ? "STOP" : "RECORD", "USE TAKE",
                                 amount >= 0 ? text_of("A-B %d%%", amount) : !g.compareAvailable ? "BLEND A-B" : g.compareLiveB ? "A-B: B" : "A-B: A"};
    const auto actions = [&](int first, int n, int x, int y, int w) {
        int words = 0;
        for (int i = 0; i < n; ++i) words += v.p.text_width(l, names[first + i], 12);
        const int pad = (w - words - (n - 1) * gap) / n;
        for (int i = first; i < first + n; ++i) {
            const int each = v.p.text_width(l, names[i], 12) + pad;
            v.p.button(v.c, l, names[i], x, y, each, l.px(22), s.studioRow == row && g.action == i, v.tint);
            x += each + gap;
        }
    };
    actions(0, 5, v.x, l.px(390), v.w);
    const int left = l.px(326);
    actions(5, 3, v.x, l.px(418), left);
    const auto& snap = g.snapshot;
    std::string status = granular_recording_status(take);
    if (take.state == Take::Idle && take.message.empty() && !granular_recording_has_take(take)) {
        status = "RECORDS A STEREO WAV";
        if (snap.active && snap.rateClamped) status = "RATE LIMITED";
        else if (snap.active && snap.activeGrains >= kMax && snap.skippedSpawns) status = "ALL GRAINS IN USE";
    }
    v.p.text(v.c, l, v.cut(status, v.w - left - l.px(12)), v.x + left + l.px(12), l.px(424), l.label_ink(), 12);
    v.foot(s.studioMessage, "HOLD L LISTEN  A+ARROWS EDIT  A USE  B+</> TAB");
}

void presets(const StudioPage& v) {
    const DxLook& l = v.l;
    const AppState& s = v.s;
    const auto& g = s.sampleGranular;
    const auto& pick = g.presetPicker;
    const bool marked = pick.bank == kSampleGranularFavoritesBank;
    std::vector<std::string> banks;
    for (int i = 0; i < kSampleGranularCategories; ++i) banks.push_back(sample_granular_category_short(i));
    banks.push_back("FAVORITES");
    // The banks stand over two lines; both have to be readable, not only the open one.
    constexpr int PER = 5;
    const int cell = v.w / PER;
    for (int i = 0; i < int(banks.size()); ++i) {
        const int x = v.x + i % PER * cell, y = l.px(64 + i / PER * 26);
        v.row(v.cut(banks[size_t(i)], cell - l.px(20)), "", x, y, cell - l.px(4), pick.banksFocused && i == pick.bank, i == pick.bank);
    }

    const int count = sample_granular_picker_count(s), chosen = sample_granular_picker_index(s, pick.item);
    // Four columns are what LEFT/RIGHT move through (kSampleGranularPickerColumns).
    const int columns = kSampleGranularPickerColumns, wide = v.w / columns, rows = 6;
    const int first = std::clamp(pick.item / columns - rows / 2, 0, std::max(0, (count + columns - 1) / columns - rows));
    for (int i = first * columns; i < std::min(count, (first + rows) * columns); ++i) {
        const int index = sample_granular_picker_index(s, i), x = v.x + i % columns * wide, y = l.px(126 + (i / columns - first) * 40);
        const bool here = !pick.banksFocused && i == pick.item;
        const Argb bar = here ? v.p.bar_fill(l, l.track(v.tint)) : l.track(v.tint);
        if (here) { v.p.box(v.c, l, x, y, wide - l.px(6), l.px(36), bar); v.c.mark_focus(x, y, wide - l.px(6), l.px(36)); }
        else if (!g.custom && g.factoryPreset == index) v.c.fill_rect(x, y, l.px(3), l.px(36), bar);
        v.lines(sample_granular_factory_preset(index).name, x + l.px(8), y + l.px(5), wide - l.px(18), 2, here ? l.ink_on(bar) : v.ink());
    }
    if (chosen < 0) {
        v.p.text(v.c, l, "NO FAVORITES YET", v.x, l.px(150), v.ink(), 18);
        v.lines("Choose a preset of another bank and press A + DOWN to mark it.", v.x, l.px(180), v.w, 2, l.label_ink());
    } else {
        const auto& preset = sample_granular_factory_preset(chosen);
        const auto& set = preset.parameters;
        const bool favorite = sample_granular_preset_is_favorite(s, chosen), current = !g.custom && g.factoryPreset == chosen;
        const int y = l.px(374);
        v.p.section(v.c, l, sample_granular_category(preset.category), v.x, y, v.w - l.px(230), v.tint);
        v.right_text(favorite && current ? "CURRENT, FAVORITE" : favorite ? "FAVORITE" : current ? "CURRENT" : "", v.x + v.w, y, v.ink());
        v.lines(preset.description, v.x, y + l.px(18), v.w, 1, v.ink());
        const std::string facts[][2] = {{"SIZE", text_of("%.0f MS", set.sizeMs)}, {"DENSITY", text_of("%.0f HZ", set.densityHz)},
                                        {"PITCH", text_of("%+.0f ST", set.pitchSemitones)}, {"SCAN", set.freeze ? "FROZEN" : text_of("%+.2f", set.scanSpeed)},
                                        {"PAN", text_of("%.0f %%", set.panSpread * 100.f)}};
        for (int i = 0; i < 5; ++i) {
            v.p.text(v.c, l, facts[i][0], v.x + i * v.w / 5, y + l.px(40), l.label_ink(), 12);
            v.p.text(v.c, l, facts[i][1], v.x + i * v.w / 5, y + l.px(56), v.ink(), 12);
        }
    }
    v.foot(s.studioMessage, pick.banksFocused || count == 0 ? marked ? "B BACK  A+UP BANKS" : "A OPEN  B BACK  A+UP FAVORITES"
                            : marked ? "A USE  B BACK  A+DOWN REMOVE  A+UP BANKS" : "A USE  B BACK  A+DOWN MARK  A+UP FAVORITES");
}

}  // namespace

void draw_granular_dx(Canvas& c, const AppState& s) {
    if (s.currentInstrument < 0 || s.currentInstrument >= int(s.project->instruments.size())) return;
    if (sample_granular_preset_picker_open(s))
        presets({c, s, "GRAIN PRESETS", "FOR " + hex2(s.currentInstrument), "", false});
    else
        editor({c, s, "SAMPLE GRANULAR", "", ""});
}

}  // namespace pt::ui
