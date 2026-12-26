// The Studio's FX, MASTER, PUNCH, RECORD and look pages in the new look, and the switch between all its
// pages. The settings, their order and their keys stay in ui/studio.cpp.
#include "ui/studio_pages_dx.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

#include "songcore/project_io.h"
#include "studio/punch.h"
#include "studio/rack.h"
#include "ui/demo_font_style.h"
#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/modules/theme_editor.h"
#include "ui/modules/oscilloscope.h"
#include "ui/punch_graphics.h"
#include "ui/sample_granular_ui.h"
#include "ui/scene_animation.h"
#include "ui/screens_dx.h"
#include "ui/studio.h"
#include "ui/studio_synth_picker.h"

namespace pt::ui {

namespace {

using songcore::hex2;

const char* const kEditKeys = "A+ARROWS EDIT  A USE  B+</> TAB  SELECT HELP";

// The preset at the top of FX and MASTER: its name over the full width, what it does under it.
int preset_head(const StudioPage& v, const std::string& name, const char* category, const char* about) {
    const DxLook& l = v.l;
    v.p.field(v.c, l, "PRESET", name.substr(name.find(" / ") == std::string::npos ? 0 : name.find(" / ") + 3), v.x, l.px(96), v.w - l.px(214), l.px(40), v.s.studioRow == 0, v.tint);
    v.right_text(v.cut(caps(category), l.px(204)), v.x + v.w, l.px(102), l.label_ink());
    v.right_text("A: USE", v.x + v.w, l.px(120), v.s.studioRow == 0 ? v.ink() : l.empty_ink());
    v.lines(about, v.x, l.px(144), v.w, 3, l.label_ink());
    return l.px(196);
}

// USER SLOT, SAVE, LOAD and the library: four rows of the same two pages.
void preset_files(const StudioPage& v, int x, int y, int w, int first) {
    const DxLook& l = v.l;
    v.p.section(v.c, l, "YOUR PRESETS", x, y, w, v.tint);
    y += l.px(24);
    v.p.control(v.c, l, "SLOT", studio_value(v.s, first), x, y, v.c.row_w(w), -1, v.s.studioRow == first, v.tint);
    y += l.px(30);
    const int gap = l.px(8), half = (w - l.px(108) - 3 * gap) / 2;
    v.p.button(v.c, l, "SAVE", x, y, half, l.px(24), v.s.studioRow == first + 1, v.tint);
    v.p.button(v.c, l, "LOAD", x + half + gap, y, half, l.px(24), v.s.studioRow == first + 2, v.tint);
    v.p.button(v.c, l, "LIBRARY >", x + 2 * (half + gap), y, w - 2 * (half + gap), l.px(24), v.s.studioRow == first + 3, v.tint);
}

void fx_page(const StudioPage& v) {
    const DxLook& l = v.l;
    const AppState& s = v.s;
    const auto& m = s.project->studioMaster;
    const int top = preset_head(v, studio_value(s, 0), studio::effect_preset_category(s.studioEffectPreset),
                                studio::effect_preset_description(s.studioEffectPreset));
    const int gap = l.px(24), w = (v.w - gap) / 2, right = v.x + w + gap;
    v.p.section(v.c, l, "EFFECT", v.x, top, w, v.tint);
    static constexpr int kKeys[] = {studio::FX, studio::FX_MIX, studio::COLOR, studio::TEXTURE, studio::FEEDBACK, studio::ENABLE};
    static constexpr const char* kNames[] = {"MODULE", "MIX", "COLOR", "TEXTURE", "FEEDBACK", "ACTIVE"};
    for (int i = 0; i < 6; ++i) {
        const bool bar = i >= 1 && i <= 4;
        v.p.control(v.c, l, kNames[i], caps(studio_value(s, i + 1)), v.x, top + l.px(24 + i * 32), v.c.row_w(w),
                    bar ? m[size_t(kKeys[i])] / 255.f : -1.f, s.studioRow == i + 1, v.tint);
    }
    preset_files(v, right, top, w, 7);
    v.p.plot(v.c, l, v.output("OUTPUT"), {right, top + l.px(112), w, l.px(132)}, v.tint);
    v.foot(s.studioMessage, kEditKeys);
}

// What the compressor, the saturation and the ceiling do to a level: in along the bottom, out upward, -48..0 dB.
DxPlot dynamics_plot(const std::vector<int>& m) {
    DxPlot plot;
    plot.name = "DYNAMICS";
    const float threshold = -48 + 48 * m[studio::THRESHOLD] / 255.f, ratio = 1 + 19 * m[studio::RATIO] / 255.f;
    const float gain = 20 * (m[studio::OUTPUT] - 128) / 128.f, ceiling = -12 + 12 * m[studio::CEILING] / 255.f;
    constexpr int STEPS = 120;
    for (int i = 0; i <= STEPS; ++i) {
        const float in = -48 + 48.f * i / STEPS;
        float out = in;
        if (m[studio::ENABLE]) {
            if (m[studio::DRIVE]) {
                const float drive = 1 + 7 * m[studio::DRIVE] / 255.f;
                out = 20 * std::log10(std::max(1e-6f, std::tanh(std::pow(10.f, in / 20) * drive) / std::tanh(drive)));
            }
            if (out > threshold) out = threshold + (out - threshold) / ratio;
            out = std::min(ceiling, out + gain);
        }
        plot.line.push_back({float(i) / STEPS, std::clamp((out + 48) / 48, 0.f, 1.f)});
    }
    return plot;
}

void master_page(const StudioPage& v) {
    const DxLook& l = v.l;
    const AppState& s = v.s;
    const auto& m = s.project->studioMaster;
    int y = preset_head(v, studio_value(s, 0), studio::master_preset_category(s.studioMasterPreset),
                        studio::master_preset_description(s.studioMasterPreset));

    // The order the sound goes through (AudioEngine::mixMaster): this page's part first, then MIXER's.
    static constexpr const char* kChain[] = {"HP", "SAT", "COMP", "WIDTH", "OUT", "PEAK", "EQ", "OTT", "LIMIT"};
    int words = 0;
    for (const char* name : kChain) words += v.p.text_width(l, name, 12);
    const int links = int(std::size(kChain)) - 1, link = (v.w - words) / links;
    int x = v.x;
    for (int i = 0; i <= links; ++i) {
        const bool here = i < 6;
        x += v.p.text(v.c, l, kChain[i], x, y, here && m[studio::ENABLE] ? v.ink() : l.label_ink(), 12);
        if (i < links) v.c.fill_rect(x + l.px(6), y + l.px(4), std::max(1, link - l.px(12)), l.px(2), here ? l.track(v.tint) : l.empty_ink());
        x += link;
    }

    y += l.px(22);
    const int gap = l.px(24), w = (v.w - gap) / 2, right = v.x + w + gap;
    static constexpr int kKeys[] = {studio::ENABLE, studio::DRIVE, studio::THRESHOLD, studio::RATIO, studio::ATTACK,
                                    studio::RELEASE, studio::WIDTH, studio::OUTPUT, studio::CEILING, studio::HIGH_PASS};
    for (int i = 0; i < 10; ++i)
        v.p.control(v.c, l, caps(studio_label(s, i + 1)), caps(studio_value(s, i + 1)), i < 5 ? v.x : right, y + i % 5 * l.px(30), v.c.row_w(w),
                    i ? m[size_t(kKeys[i])] / 255.f : -1.f, s.studioRow == i + 1, v.tint);
    v.p.plot(v.c, l, dynamics_plot(m), {v.x, y + l.px(160), w, l.px(446) - y - l.px(160)}, v.tint);
    preset_files(v, right, y + l.px(l.lit ? 154 : 160), w, 11);
    v.foot(s.studioMessage, kEditKeys);
}

void punch_page(const StudioPage& v) {
    const DxLook& l = v.l;
    const AppState& s = v.s;
    const int bank = studio::punch_bank(s.studioPunch), held = studio::punch_pad(s.studioPunch);
    v.p.text(v.c, l, "BANK", v.x, l.px(103), l.label_ink(), 12);
    v.p.text(v.c, l, studio::punch_bank_name(bank), v.x + l.px(60), l.px(100), v.ink(), 18);
    v.right_text(std::to_string(bank + 1) + " / " + std::to_string(studio::kPunchBanks), v.x + v.w, l.px(103), l.label_ink());

    const int gap = l.px(12), w = (v.w - 3 * gap) / 4, h = l.px(124);
    for (int i = 0; i < studio::kPunchPads; ++i) {
        const int id = studio::punch_id(bank, i), x = v.x + (i % 4) * (w + gap), y = l.px(130) + (i / 4) * (h + gap);
        const bool here = i == held, on = here && s.studioAUsed;
        const Argb fill = on ? v.p.bar_fill(l, l.track(v.tint)) : l.pal.panel, ink = on ? l.ink_on(fill) : l.pal.text;
        v.p.box(v.c, l, x, y, w, h, fill);
        if (here) for (int k = 0; k < l.px(3); ++k) v.p.outline(v.c, l, {x + k, y + k, w - 2 * k, h - 2 * k}, l.track(v.tint));
        v.lines(studio::punch_name(id), x + l.px(10), y + l.px(11), w - l.px(20), 2, ink);
        brand::punch_gesture(v.c, bank, id, x + l.px(10), y + l.px(46), w - l.px(20), l.px(50), on, ink);
        if (on) v.p.text(v.c, l, "HELD", x + l.px(10), y + h - l.px(18), ink, 12);
    }
    v.lines(studio::punch_detail(s.studioPunch), v.x, l.px(404), v.w - l.px(180), 2, v.ink());
    v.p.plot(v.c, l, v.output("OUT"), {v.x + v.w - l.px(160), l.px(398), l.px(160), l.px(48)}, v.tint);
    v.foot(s.studioMessage, "HOLD A PLAY PAD  L/R BANK  ARROWS PAD");
}

void record_page(const StudioPage& v) {
    const DxLook& l = v.l;
    const AppState& s = v.s;
    const auto& in = s.capture;
    const auto& mix = s.resampleView;
    const bool internal = in.internal_source();
    const CaptureInput* selected = in.inputs.empty() ? nullptr : &in.inputs[size_t(std::clamp(in.selected, 0, int(in.inputs.size()) - 1))];
    const bool phone = selected && selected->kind.rfind("iphone", 0) == 0;
    const bool disconnected = selected && !selected->connected && selected->kind != "iphone-action";
    const bool receiving = internal ? mix.active && mix.frames > 0 : in.receiving();
    const int64_t frames = internal ? mix.frames : in.frames;
    const int rate = std::max(1, internal ? mix.rate : in.actualRate);

    const int gap = l.px(24), w = (v.w - gap) * 56 / 100, right = v.x + w + gap, rw = v.w - w - gap;
    static constexpr const char* kLengths[] = {"FREE / 60 SEC", "1 BAR", "2 BARS", "4 BARS", "8 BARS"};
    const bool empty = in.targetInstrument >= 0 && s.project &&
                       songcore::instrument_is_free(s.project->instruments[size_t(std::clamp(in.targetInstrument, 0, 127))]);
    const std::string rows[][2] = {
        {"SOURCE", internal || !selected ? "SONG MIX" : caps(selected->name)},
        {internal ? "LENGTH" : "CHANNELS", internal ? kLengths[std::clamp(mix.lengthIndex, 0, 4)] : in.channels == 1 ? "MONO" : "STEREO"},
        {internal ? "FORMAT" : "RATE", internal ? "STEREO" : std::to_string(in.rate) + " HZ"},
        {"SLOT", in.targetInstrument < 0 ? "FIRST EMPTY" : hex2(in.targetInstrument) + (empty ? " EMPTY" : " IN USE")}};
    v.p.section(v.c, l, "RECORD", v.x, l.px(98), w, v.tint);
    for (int i = 0; i < 4; ++i)
        v.p.control(v.c, l, rows[i][0], v.cut(rows[i][1], v.c.row_w(w) - l.px(v.c.hints ? 84 : 130)), v.x, l.px(124 + i * 30), v.c.row_w(w), -1, s.studioRow == i, v.tint);

    const std::string record = internal ? mix.saving ? "SAVING TAKE..." : mix.active ? "STOP AND SAVE" : mix.failed ? "TRY SAVING AGAIN" : "RECORD >"
                                        : in.active() ? "STOP AND KEEP" : "RECORD >";
    v.p.button(v.c, l, record, v.x, l.px(256), w, l.px(36), s.studioRow == 4, v.tint);
    const bool hasTake = internal ? mix.frames > 0 && !mix.active && !mix.saving && !mix.failed && !mix.path.empty() : !in.path.empty();
    v.p.button(v.c, l, hasTake ? "USE TAKE >" : "NO TAKE YET", v.x, l.px(302), w, l.px(28), s.studioRow == 5, v.tint);
    v.p.control(v.c, l, internal ? "LOOP RENDER" : "MONITOR", internal ? std::to_string(s.loopBars) + (s.loopBars == 1 ? " BAR" : " BARS") : in.monitor ? "ON" : "OFF", v.x, l.px(346), w, -1, s.studioRow == 6, v.tint);
    v.p.button(v.c, l, "LOOK FOR INPUTS AGAIN", v.x, l.px(382), w, l.px(24), s.studioRow == 7, v.tint);

    std::string status, detail;
    if (internal) {
        status = mix.active ? mix.frames > 0 ? "RECORDING" : "WAITING FOR SOUND" : mix.saving ? "SAVING" : mix.failed ? "SAVE FAILED" : mix.frames > 0 ? "TAKE READY" : "READY";
        detail = mix.message.empty() ? "Records what you hear, including PUNCH. Starts with the song. Stop the song before USE TAKE." : mix.message;
    } else {
        status = studio_capture_status(in);
        detail = in.inputError;
        if (detail.empty() && disconnected)
            detail = selected->detail.empty() ? "This input is disconnected. Reconnect it or choose another source; nothing is being recorded." : selected->detail;
        if (detail.empty() && phone) {
            const bool current = in.requestedId == selected->id && in.state != "idle";
            detail = in.receiving() ? "Receiving audio. " : in.phoneTrusted && current ? "Trust verified; waiting for audio. "
                     : selected->connected ? "Phone detected; audio not verified. " : "No phone detected. ";
            detail += current && !in.message.empty() ? in.message : selected->detail;
            detail += " Power warning is not an audio connection. Direct iPhone USB remains unverified.";
        } else if (detail.empty())
            detail = in.state == "idle" && selected && !selected->detail.empty() ? selected->detail
                     : in.message.empty() ? "Choose a source, then RECORD. USB charging alone is not audio. The monitor is off." : in.message;
    }
    v.p.picture_box(v.c, l, right, l.px(98), rw, l.px(346), internal ? "SONG MIX" : "INPUT LEVEL");
    const int tx = right + l.px(12), tw = rw - l.px(24);
    char time[32];
    std::snprintf(time, sizeof time, "%02lld:%02lld", static_cast<long long>(frames / rate / 60), static_cast<long long>(frames / rate % 60));
    v.p.text(v.c, l, time, tx, l.px(126), receiving ? l.pal.text : l.pal.label, 18);
    if (internal) {
        float peak = 0;
        for (int i = 0; s.waveform && i < WAVEFORM_SIZE; ++i) peak = std::max(peak, std::fabs(s.waveform[i]));
        v.p.meter(v.c, l, tx, l.px(154), tw, l.px(10), std::isfinite(peak) ? std::min(peak, 1.f) : 0.f, v.tint);
    } else {
        v.p.meter(v.c, l, tx, l.px(154), tw, l.px(10), receiving ? in.peakL : 0.f, v.tint);
        v.p.meter(v.c, l, tx, l.px(168), tw, l.px(10), receiving ? in.peakR : 0.f, v.tint);
    }
    const int y = v.lines(status, tx, l.px(192), tw, 2, l.pal.text);
    v.lines(detail, tx, y + l.px(8), tw, 14, l.pal.label);
    v.foot(s.studioMessage, "A+ARROWS EDIT  A USE  B+</> TAB  SELECT HELP");
}

// Studio settings: the look's collection, its surface and typeface (old look), and how much moves.
void look_page(const StudioPage& v) {
    const DxLook& l = v.l;
    const AppState& s = v.s;
    static constexpr const char* kMotion[][2] = {{"OFF", "Only data moves."}, {"CALM", "Short moves that show what changed."},
                                                 {"SHOW", "Also the intro and the idle demo."}};
    const auto& motion = kMotion[std::clamp(int(s.settings.motion), 0, 2)];
    const int font = theme_font(s.theme, s.settings.fontStyle);
    const std::string rows[][2] = {{"COLORS", caps(s.theme.name)}, {"SURFACE", caps(surface_style_name(s.theme.surfaceStyle))},
                                   {"TYPEFACE", caps(demo_font_style_name(font))}, {"MOTION", motion[0]}};
    const int w = v.c.row_w(v.w);
    v.p.section(v.c, l, "CLASSIC LOOK", v.x, l.px(98), w, v.tint);
    for (int i = 0; i < 4; ++i) {
        const int y = i < 3 ? 126 + i * 32 : 290;
        v.p.control(v.c, l, rows[i][0], v.cut(rows[i][1], w - l.px(v.c.hints ? 84 : 140)), v.x, l.px(y), w, -1, s.studioRow == i, v.tint);
    }
    v.lines("These three are for the CLASSIC look only. SETTINGS chooses the theme.",
            v.x, l.px(224), w, 2, l.label_ink());
    v.p.section(v.c, l, "MOVEMENT", v.x, l.px(264), w, v.tint);
    v.lines(motion[1], v.x, l.px(322), w, 1, l.label_ink());
    v.foot(s.studioMessage, "A+ARROWS EDIT  B BACK  SELECT HELP");
}

}  // namespace

bool draw_studio_page_dx(Canvas& c, const AppState& s) {
    if (!s.studioOpen || !s.project || s.settings.look == LOOK_OLD) return false;
    if (s.studioHelp) { draw_studio_help_dx(c, s); return true; }
    if (s.studioWorkspace.open || studio_synth_picker_open(s)) { draw_studio_lists_dx(c, s); return true; }
    if (sample_granular_preset_picker_open(s) || sample_granular_studio(s)) { draw_granular_dx(c, s); return true; }
    switch (s.studioTab) {
        case 1: fx_page({c, s, "FX", "MIX EFFECT", ""}); return true;
        case 2: master_page({c, s, "MASTER", "", ""}); return true;
        case 3: punch_page({c, s, "PUNCH", "", ""}); return true;
        case 4: record_page({c, s, "RECORD", "", ""}); return true;
        case 5: draw_drumlab_dx(c, s); return true;
        case 6: look_page({c, s, "STUDIO SETTINGS", "", "", false}); return true;
        case 7: draw_sources_dx(c, s); return true;
        case 8: draw_harmony_dx(c, s); return true;
        default: return false;   // SYNTH: draw_studio_dx
    }
}

}  // namespace pt::ui
