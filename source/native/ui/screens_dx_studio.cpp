#include "ui/parts_dx.h"
#include "ui/screens_dx_parts.h"

#include <algorithm>
#include <cmath>

#include "songcore/effects.h"
#include "studio/big_synth.h"
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "studio/synth_controls.h"
#include "studio/synth_groups.h"
#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/modules/oscilloscope.h"
#include "ui/screens_dx.h"
#include "ui/song_pointer.h"
#include "ui/studio.h"
#include "ui/studio_navigation.h"
#include "ui/studio_pages_dx.h"
#include "ui/studio_sheet.h"
#include "ui/studio_rack.h"
#include "ui/studio_synth_picker.h"
#include "ui/synth_commands.h"
#include "ui/synth_visuals.h"

namespace pt::ui {

namespace visuals {
void frog(Canvas& c, const AppState& s, int x, int y, int w, int h);   // studio_view.cpp
}

namespace {

float level_of(const AppState& s, const StudioSheet::Setting& it) {
    return float(std::clamp(studio_synth_control_level(s, it.row - 3, it.page), 0, 255)) / 255.f;
}

DxPlot envelope_plot(const std::string& name, float a, float h, float d, float sus, float r) {
    const float xa = .02f + a * .26f, xh = xa + h * .12f, xd = xh + .02f + d * .24f, xs = xd + .16f, xr = std::min(1.f, xs + .02f + r * .22f);
    DxPlot p;
    p.name = name;
    p.stops = {{0.f, 0.f}, {xa, 1.f}, {xh, 1.f}, {xd, sus}, {xs, sus}, {xr, 0.f}};
    p.line = p.stops;
    return p;
}

// 0 low pass, 1 high pass, 2 band pass, 3 notch, -1 off.
int filter_kind(std::string name) {
    std::transform(name.begin(), name.end(), name.begin(), [](unsigned char ch) { return char(std::tolower(ch)); });
    const auto has = [&](const char* part) { return name.find(part) != std::string::npos; };
    return has("off") ? -1 : has("hi") || has("hp") ? 1 : has("band") || has("bp") ? 2 : has("notch") ? 3 : 0;
}

DxPlot filter_plot(const std::string& name, int kind, float cutoff, float res) {
    DxPlot p;
    p.name = name;
    const auto gain = [&](float x) {
        const float oct = (x - cutoff) * 10.f, low = 1.f / (1.f + std::exp2(oct * 1.6f)), bump = res * std::exp(-oct * oct * 1.5f) * .4f;
        switch (kind) {
            case -1: return .6f;
            case 1:  return (1.f - low) * .6f + bump;
            case 2:  return low * (1.f - low) * 2.4f + bump;
            case 3:  return .6f * (1.f - std::exp(-oct * oct * (2.5f - 2.f * res)));
            default: return low * .6f + bump;
        }
    };
    for (int i = 0; i <= 64; ++i) p.line.push_back({float(i) / 64.f, gain(float(i) / 64.f)});
    if (kind >= 0) p.stops = {{cutoff, gain(cutoff)}};
    return p;
}

DxPlot wave_plot(const std::string& name, visuals::Wave wave, int cycles) {
    DxPlot p;
    p.name = name;
    p.middle = true;
    for (int i = 0; i <= 128; ++i) p.line.push_back({float(i) / 128.f, .5f + .46f * visuals::wave_point(wave, std::fmod(float(i * cycles) / 128.f, 1.f))});
    return p;
}

// What a drive or fold control does to a ramp.
DxPlot shaper_plot(const std::string& name, float drive, bool fold) {
    DxPlot p;
    p.name = name;
    p.middle = true;
    const float gain = 1.f + drive * (fold ? 4.f : 7.f);
    for (int i = 0; i <= 64; ++i) {
        const float x = (float(i) / 32.f - 1.f) * gain, y = fold ? std::sin(x * 1.5707963f) : std::tanh(x) / std::tanh(gain);
        p.line.push_back({float(i) / 64.f, .5f + .46f * y});
    }
    return p;
}

// What the instrument plays right now.
DxPlot output_plot(const AppState& s) {
    DxPlot p;
    p.name = "Output";
    p.middle = true;
    constexpr int STEPS = 155;
    for (int i = 0; i <= STEPS; ++i) {
        const float v = s.waveform ? s.waveform[std::min(i * WAVEFORM_SIZE / STEPS, WAVEFORM_SIZE - 1)] : 0.f;
        p.line.push_back({float(i) / STEPS, .5f + .5f * (std::isfinite(v) ? std::clamp(v, -1.f, 1.f) : 0.f)});
    }
    return p;
}

DxPlot instrument_filter(const AppState& s) {
    const int page = studio_synth_page_count(s) - 4;
    return filter_plot("Filter", filter_kind(studio_synth_control_value(s, 0, page)),
                       studio_synth_control_level(s, 1, page) / 255.f, studio_synth_control_level(s, 2, page) / 255.f);
}
DxPlot instrument_envelope(const AppState& s) {
    const int page = studio_synth_page_count(s) - 2;
    const auto at = [&](int i) { return studio_synth_control_level(s, i, page) / 255.f; };
    return envelope_plot("Envelope", at(0), 0.f, at(1), at(2), at(3));
}

// A big synth's curves: the envelopes, the filter and the key scaling of the part on show, found by the names of its settings.
void big_plots(const AppState& s, const StudioLayout& at, std::vector<DxPlot>& out) {
    const auto find = [&](const std::string& name) -> const StudioSheet::Setting* {
        for (const auto& it : at.sheet.settings)
            if (it.tab == at.tab && it.page >= 1 && (it.part < 0 || it.part == at.part) && it.label == name) return &it;
        return nullptr;
    };
    const auto lv = [&](const StudioSheet::Setting* it, float none = 0.f) { return it ? level_of(s, *it) : none; };
    const auto text = [&](const StudioSheet::Setting* it) { return studio_synth_control_value(s, it->row - 3, it->page); };
    const auto& parts = at.sheet.parts[size_t(at.tab)];
    const std::string of = parts.empty() ? "" : parts[size_t(at.part)].name + " ", tab = at.sheet.tabs[size_t(at.tab)];
    // Every stage takes from a sliver to its full share of the width, then the last level is held until the key goes up.
    const auto stages = [&](const std::string& name, std::vector<std::pair<float, float>> to, float start, float end, float last) {
        DxPlot p;
        p.name = name;
        p.stops = {{0.f, start}};
        const float share = .72f / float(to.size());
        for (const auto& stage : to) p.stops.push_back({p.stops.back().first + share * (.06f + .94f * stage.first), stage.second});
        p.stops.push_back({p.stops.back().first + .1f, p.stops.back().second});
        p.stops.push_back({p.stops.back().first + .16f * (.06f + .94f * last), end});
        p.line = p.stops;
        out.push_back(p);
    };
    // Yamaha's four rates and levels: a high rate is a short stage, and level 4 is where it starts and ends.
    for (const std::string own : {"", "Pitch "}) {
        const std::string rate = own.empty() ? "Rate " : "Pitch rate ", level = own.empty() ? "Level " : "Pitch level ";
        if (!find(rate + "1") || !find(level + "4")) continue;
        const auto r = [&](int i) { return 1.f - lv(find(rate + std::to_string(i))); };
        const auto l = [&](int i) { return lv(find(level + std::to_string(i))); };
        stages(own.empty() ? of + "envelope" : "Pitch envelope", {{r(1), l(1)}, {r(2), l(2)}, {r(3), l(3)}}, l(4), l(4), r(4));
    }
    if (const auto* point = find("Break")) {   // both sides of the break point: up or down, straight or bent
        const auto side = [&](const char* depth, const char* curve, float x) {
            const auto* c = find(curve);
            const std::string kind = c ? text(c) : "";
            const bool bent = kind.find("xp") != std::string::npos || kind.find("XP") != std::string::npos;
            return (kind.find('+') != std::string::npos ? 1.f : -1.f) * lv(find(depth)) * .46f * (bent ? x * x : x);
        };
        DxPlot p;
        p.name = of + "over the keys";
        p.middle = true;
        const float mid = std::clamp(lv(point), .02f, .98f);
        for (int i = 0; i <= 64; ++i) {
            const float x = float(i) / 64.f;
            p.line.push_back({x, .5f + (x < mid ? side("Left", "Left curve", (mid - x) / mid) : side("Right", "Right curve", (x - mid) / (1.f - mid)))});
        }
        p.stops = {{mid, .5f}};
        out.push_back(p);
    }
    // Roland's times and levels.
    for (const std::string own : {"", "P-env "}) {
        const std::string time = own.empty() ? "Time " : "P-env time ", level = own.empty() ? "Level " : "P-env level ", rest = own.empty() ? "" : "P-env ";
        if (!find(time + "1") || !find(level + "1")) continue;
        std::vector<std::pair<float, float>> to;
        const int levels = own.empty() ? 3 : 2;
        for (int i = 1; i <= levels; ++i) to.push_back({lv(find(time + std::to_string(i))), lv(find(level + std::to_string(i)))});
        to.push_back({lv(find(time + std::to_string(levels + 1))), lv(find(rest + (rest.empty() ? "Sustain" : "sustain")))});
        const auto* start = find("P-env level 0");
        const auto* end = find(rest + (rest.empty() ? "End" : "end"));
        stages(of + (own.empty() ? tab == "Amp" ? "amp envelope" : "filter envelope" : "pitch envelope"), to,
               own.empty() ? 0.f : lv(start, .5f), lv(end, own.empty() ? 0.f : .5f), lv(find(time + std::to_string(levels + 2)), .3f));
    }
    if (const auto* cut = find("Cutoff")) out.push_back(filter_plot(of + "filter", 0, level_of(s, *cut), lv(find("Resonance"))));
    if (const auto* wave = find("Wave")) out.push_back(wave_plot(of + "wave", visuals::wave_from_name(text(wave)), tab == "LFO" ? 3 : 2));
    if (tab == "LFO")
        for (const char* name : {"LFO 1 wave", "LFO 2 wave"})
            if (const auto* wave = find(name)) out.push_back(wave_plot(of + std::string(name).substr(0, 5), visuals::wave_from_name(text(wave)), 3));
}

// The curves of the settings on show: at most two, the output filling up.
std::vector<DxPlot> plots_of(const AppState& s, const StudioLayout& at) {
    using studio::ControlRole;
    std::vector<DxPlot> out;
    for (const StudioSpot& spot : at.spots) if (studio_rack_page(spot.page)) return {output_plot(s)};
    if (studio::big_synth(s.studioModel) && at.tab > 0) big_plots(s, at, out);
    const bool big = !out.empty();
    const int first = studio_synth_page_count(s) - 4;   // FILTER, AMP, ENV, XY PAD
    const StudioSheet::Setting* env[5] = {};
    const StudioSheet::Setting *cut = nullptr, *res = nullptr, *type = nullptr;
    std::vector<DxPlot> waves;
    for (const StudioSpot& spot : at.spots) {
        if (spot.setting < 0) continue;
        const StudioSheet::Setting& it = at.sheet.settings[size_t(spot.setting)];
        if (it.page == first) { out.push_back(instrument_filter(s)); break; }
        if (it.page == first + 1 || it.page == first + 2) { out.push_back(instrument_envelope(s)); break; }
        if (it.page < 1 || it.page > first || big) continue;
        const auto role = studio::synth_control(s.studioModel, (it.page - 1) * 3 + it.row - 3).role;
        if (role >= ControlRole::ENV_ATTACK && role <= ControlRole::ENV_RELEASE) {
            auto& slot = env[int(role) - int(ControlRole::ENV_ATTACK)];
            if (!slot) slot = &it;
        } else if (role == ControlRole::FILTER_CUTOFF) { if (!cut) cut = &it; }
        else if (role == ControlRole::FILTER_RES) { if (!res) res = &it; }
        else if (role == ControlRole::FILTER_TYPE) { if (!type) type = &it; }
        else if (role == ControlRole::WAVE_SHAPE || role == ControlRole::LFO_SHAPE)
            waves.push_back(wave_plot(it.label, visuals::wave_from_name(studio_synth_control_value(s, it.row - 3, it.page)), role == ControlRole::LFO_SHAPE ? 3 : 2));
        else if (role == ControlRole::DRIVE || role == ControlRole::FOLD)
            waves.push_back(shaper_plot(it.label, level_of(s, it), role == ControlRole::FOLD));
    }
    if (cut) out.push_back(filter_plot("Filter", type ? filter_kind(studio_synth_control_value(s, type->row - 3, type->page)) : 0, level_of(s, *cut), res ? level_of(s, *res) : 0.f));
    if (env[0] || env[2]) {
        const auto lv = [&](int i, float none) { return env[i] ? level_of(s, *env[i]) : none; };
        out.push_back(envelope_plot("Envelope", lv(0, 0.f), lv(1, 0.f), lv(2, .5f), lv(3, env[4] ? 1.f : 0.f), lv(4, 0.f)));
    }
    out.insert(out.end(), waves.begin(), waves.end());
    if (out.size() < 2) out.push_back(output_plot(s));
    if (out.size() > 2) out.resize(2);
    return out;
}

void draw_pad(Canvas& c, const AppState& s, const DxLook& l, const Rect& r, int track) {
    if (studio_synth_frog_model(s)) return visuals::frog(c, s, r.x, r.y, r.w, r.h);
    // The 8 px margin is the touch pad's (studio_touch_canvas).
    theme_parts(l.kind).pad(c, l, r, r.x + 8 + std::clamp(s.studioHarmonics, 0, 255) * (r.w - 17) / 255,
                            r.y + r.h - 9 - std::clamp(s.studioTimbre, 0, 255) * (r.h - 17) / 255, track);
}

}  // namespace

void ThemeParts::pad(Canvas& c, const DxLook& l, const Rect& r, int x, int y, int track) const {
    for (int i = 1; i < 4; ++i) {
        c.fill_rect(r.x + 8 + i * (r.w - 16) / 4, r.y + 8, 1, r.h - 16, l.pal.panel);
        c.fill_rect(r.x + 8, r.y + 8 + i * (r.h - 16) / 4, r.w - 16, 1, l.pal.panel);
    }
    c.stroke_rect(r.x, r.y, r.w, r.h, l.empty_ink());
    c.fill_rect(r.x + 8, y, r.w - 16, 1, l.track(track));
    c.fill_rect(x, r.y + 8, 1, r.h - 16, l.track(track));
    c.fill_rect(x - 3, y - 3, 7, 7, ground_ink(l.pal));
}

void ThemeParts::held_dot(Canvas& c, const DxLook& l, const Rect& r, bool cursor, int track) const {
    const int size = l.px(5), x = r.x + r.w - size - l.px(2), y = r.y + l.px(1);
    c.fill_rect(x - 1, y - 1, size + 2, size + 2, l.pal.ground);
    c.fill_rect(x, y, size, size, cursor ? ground_ink(l.pal) : l.track(std::max(0, track)));
}

// A value without what its slider already says: "27%", and "9" for "9 ticks".
static std::string brief(std::string v) {
    if (const size_t at = v.find(" tick"); at != std::string::npos) v.erase(at);
    if (v.size() > 2 && v.compare(v.size() - 2, 2, " %") == 0) v.erase(v.size() - 2, 1);
    return v;
}

// The synth command that holds a setting now; 0 when none does.
static int held_by(const AppState& s, int page, int k) {
    if (studio_rack_page(page)) {
        const int slot = page - kStudioRackPage;
        return (s.studioRackHeld >> slot & 1u) && rack_row_main(studio_rack(s), slot, k) ? songcore::FX_RK1 + slot : 0;
    }
    const int control = page == 0 ? k : page <= studio_synth_page_count(s) - 5 ? 3 + (page - 1) * 3 + k : -1;
    if (control < 0 || control >= int(s.studioHeldAt.size()) || !(s.studioHeld >> control & 1u)) return 0;
    return control < 3 ? songcore::FX_MCA + control : songcore::FX_P01 + control - 3;
}

bool draw_studio_dx(Canvas& c, const AppState& s) {
    if (draw_studio_page_dx(c, s)) return true;
    if (!studio_sheet_active(s)) return false;
    const DxLook l = make_look(s.settings);
    c.set_palette_font(l.pal.font);
    const ThemeParts& p = theme_parts(l.kind);
    const StudioLayout at = studio_layout(s);
    const StudioSheet& sheet = at.sheet;
    const bool advanced = s.studioPlace.advanced;
    const int track = pointer_track(s), tint = std::max(0, track), cursor = studio_spot_at(s, at);

    const auto* multi = studio::multi_engine_of(s.studioModel);
    const std::string model = studio_model_text(s), preset = studio_preset_text(s);
    SidebarInfo info = sidebar_info(s, -1);
    info.subtitle = model;
    const std::vector<StudioSheet::Part>& ownParts = sheet.parts[size_t(at.tab)];
    const bool ofPart = advanced && at.part < int(ownParts.size());
    if (ofPart) info.subtitle += (!model.empty() && model.back() == '+' ? " " : "  ") + ownParts[size_t(at.part)].name;
    if (advanced) info.page = std::to_string(at.tab + 1) + " / " + std::to_string(sheet.tabs.size());
    // What the Studio has to say, or the keys.
    const char* missing = at.sample ? nullptr : studio::folder_missing(s.studioModel);   // a data or ROM synth without its file
    const std::string line = !s.studioMessage.empty() ? s.studioMessage : missing ? missing : "";
    const std::string keys = !advanced ? "R PAGE  B STUDIO TAB  L HEAR" : ofPart ? ownParts[size_t(at.part)].onControl >= 0 && s.studioRow == kStudioPartsRow ? "A ON/OFF  B PART  L HEAR  B BACK" : "R TAB  B PART  L HEAR  B BACK" : "R TAB  L HEAR  B BACK";
    const char* chord = at.sample ? nullptr : synth_chord_note(studio_synth_code(s), s.studioDraft.studioSynthParams);
    info.hints = !line.empty() ? line : chord && p.own_parts() ? std::string(chord) + "  " + keys : keys;
    p.studio_frame(c, l, "STUDIO " + hex2(s.currentInstrument), s.settings.navSongRelative ? track : -1, info, at, advanced);

    // Settings of a part are in the part's colour.
    DxLook inPart = l;
    if (ofPart) inPart.pal.track[0] = part_ink(l, at.part, int(ownParts.size()));

    const int extra = studio_synth_page_count(s) - 5;
    for (size_t i = 0; i < at.spots.size(); ++i) {
        const StudioSpot& spot = at.spots[i];
        const Rect& r = spot.r;
        const bool here = int(i) == cursor;
        if (spot.page >= 0) {
            const int k = spot.row - 3, page = spot.page;
            const StudioSheet::Setting* it = spot.setting >= 0 ? &sheet.settings[size_t(spot.setting)] : nullptr;
            const std::string label = it ? it->label : studio_synth_control_label(s, k, page);
            std::string value = brief(studio_synth_control_value(s, k, page));
            float level = float(std::clamp(studio_synth_control_level(s, k, page), 0, 255)) / 255.f;
            const int command = held_by(s, page, k);
            if (command) {   // a phrase or table command holds it: its value, and a dot
                const bool rack = studio_rack_page(page);
                const int byte = rack ? s.studioRackHeldAt[size_t(page - kStudioRackPage)] : s.studioHeldAt[size_t(page == 0 ? k : 3 + (page - 1) * 3 + k)], choices = rack ? 0 : synth_command_choices(s.studioModel, command);
                value = brief(synth_command_value({s.studioModel, s.studioDraft.studioSynthParams, studio_rack(s)}, command, byte));
                level = choices > 1 ? float(std::min(byte, choices - 1)) / float(choices - 1) : float(byte) / 255.f;
            }
            const bool colour = it && it->part >= 0;
            const DxLook& look = colour ? inPart : l;
            const int ink = colour ? 0 : tint;
            if (!advanced && !at.sample && studio_rack_page(page) && k < 2)   // the slot's effect and its switch are names, not knobs
                p.field(c, l, k == 0 ? std::to_string(page - kStudioRackPage + 1) : "", value, r.x, r.y, r.w, r.h, here, tint);
            else if (spot.kind == StudioSpotKind::MACRO) p.macro(c, look, label, value, r, level, here, ink);
            else if (spot.kind == StudioSpotKind::CONTROL) p.control(c, look, label, value, r.x, r.y, r.w, level, here, ink);
            else {
                const int own = studio_synth_big_control(s, k, page);
                const bool toggle = own >= 0 || (studio_rack_page(page) ? k == 1 : page > extra + 4) ? value == "On" || value == "Off" : page >= 1 && page <= extra && studio::synth_control_kind(s.studioModel, (page - 1) * 3 + k) == studio::ControlKind::SWITCH;
                p.knob(c, look, label, value, r, level, toggle ? level >= .5f : -1, here, ink);
            }
            // A slim row's value ends at its right edge: the dot goes before the name.
            if (command) p.held_dot(c, look, spot.kind == StudioSpotKind::CONTROL ? Rect{r.x, r.y, 0, r.h} : r, here, ink);
        } else if (spot.kind == StudioSpotKind::TABS) {
            if (spot.row == kStudioPartsRow && advanced) {
                std::vector<DxPart> parts;
                for (size_t n = 0; n < ownParts.size(); ++n)
                    parts.push_back({ownParts[n].name, ownParts[n].on, ownParts[n].feeds, part_ink(l, int(n), int(ownParts.size())), ownParts[n].pair});
                p.part_row(c, l, parts, at.part, at.parts, here);
            } else if (spot.row == kStudioPartsRow) p.tabs(c, l, {"Filter", "Amp", "Rack", "XY pad"}, at.low, r.x, r.y, r.w, here, tint);
            else if (advanced) p.tabs(c, l, sheet.tabs, at.tab, r.x, r.y, r.w, here, tint);
            else {
                std::vector<std::string> names;
                int current = 0;
                for (const auto& tab : kStudioMusicTabs) {
                    if (tab.id == s.studioTab) current = int(names.size());
                    names.push_back(tab.label);
                }
                p.tabs(c, l, names, current, r.x, r.y, r.w, here, tint);
            }
        } else if (spot.row == 0) p.field(c, l, "Slot", hex2(s.currentInstrument), r.x, r.y, r.w, r.h, here, tint);
        else if (spot.row == 1) p.field(c, l, "Model", model, r.x, r.y, r.w, r.h, here, tint);
        else if (spot.row == 2) p.field(c, l, "Preset", preset, r.x, r.y, r.w, r.h, here, tint);
        else if (spot.row == kStudioEngineRow) p.field(c, l, multi ? multi->picker : "Engine", std::string(studio::engine_name(s.studioModel)) + studio::extra_mark(s.studioModel), r.x, r.y, r.w, r.h, here, tint);
        else if (spot.row == kStudioAdvancedRow) p.button(c, l, advanced ? "Simple >" : "Advanced >", r.x, r.y, r.w, r.h, here, tint);
        else if (spot.compare) p.button(c, l, s.studioSynthCompare.alternate ? "A / B" : "Set A", r.x, r.y, r.w, r.h, here, tint);
        else p.button(c, l, s.studioConfirm ? "Replace?" : studio_synth_live(s) ? "Live" : "Apply", r.x, r.y, r.w, r.h, here, tint);
    }

    Rect pad;
    if (studio_pad_rect(s, pad)) draw_pad(c, s, l, pad, tint);
    else if (!advanced && at.plot.h > 0) {
        DxPlot shape = at.low == 0 ? instrument_filter(s) : instrument_envelope(s);
        shape.name.clear();   // the tab above says it
        p.plot(c, l, shape, at.plot, tint);
    }
    else if (at.plot.h > 0) {
        const auto plots = plots_of(s, at);
        const int gap = at.plotGap ? at.plotGap : l.lit ? 10 : l.px(20), n = int(plots.size()), w = (at.plot.w + gap) / n - gap;
        for (int i = 0; i < n; ++i) p.plot(c, ofPart ? inPart : l, plots[size_t(i)], {at.plot.x + i * (w + gap), at.plot.y, w, at.plot.h}, ofPart ? 0 : tint);
    }

    if (!advanced) {
        const StudioSheet names = studio_sheet(s);
        const auto group = [&](int page) {   // of its first setting
            for (const auto& it : names.settings)
                if (it.page == page) return it.part >= 0 ? names.parts[size_t(it.tab)][size_t(it.part)].name : names.tabs[size_t(it.tab)];
            return std::string("Macros");
        };
        const auto name = [&](int page) {   // "Oscillators", then "Oscillators 2"
            const std::string own = group(page);
            int nth = 1;
            for (int before = 0; before < page; ++before) nth += group(before) == own;
            return nth > 1 ? own + " " + std::to_string(nth) : own;
        };
        const Rect& h = at.head;
        const int right = extra > 0 && !at.sample ? p.next_tab(c, l, name((at.top + 1) % (extra + 1)), h.x + h.w, h.y, tint) - l.px(12) : h.x + h.w;
        p.section(c, l, at.sample ? "Rack" : name(at.top), h.x, h.y + l.px(5), right - h.x, tint);
        const Rect& last = at.spots.back().r;
        const int x = at.out.w ? at.out.x : last.x + last.w + l.px(16), end = at.out.w ? at.out.x + at.out.w : DESIGN_W - (l.lit ? 18 : l.px(24)), y = last.y + l.px(6);
        if (end - x > l.px(70)) {
            const int bar = x + p.text(c, l, "Out", x, y, l.label_ink(), 12) + l.px(10);
            const float peak = std::clamp(std::max(s.masterPeaks[0], s.masterPeaks[1]), 0.f, 1.f);
            if (p.own_parts()) p.meter(c, l, bar, y + 1, end - bar, 10, peak, tint);
            else p.value_bar(c, l, bar, y + l.px(4), end - bar, peak, tint);
        }
    }

    if (p.own_parts()) return true;
    // Under the macros, or over the foot line: no line of either page has the room beside its own words.
    if (chord) {
        int low = 0;
        for (const StudioSpot& spot : at.spots) low = std::max(low, spot.r.y + spot.r.h);
        // Knobs down to here: right of the keys instead, where it fits.
        const bool full = advanced && low > l.px(445) && p.text_width(l, keys + "  " + chord, 12) <= DESIGN_W - l.px(48);
        p.text(c, l, chord, full ? DESIGN_W - l.px(24) - p.text_width(l, chord, 12) : l.px(24), l.px(!advanced ? 252 : full ? 460 : 445), l.label_ink(), 12);
    }

    // One line at the foot.
    const int y = l.px(460), room = DESIGN_W - l.px(48);
    if (line.empty()) p.key_hints(c, l, keys, l.px(24), y);
    else {
        const auto lines = dx_wrap(p, l, line, room);   // at most two in what the Studio says
        for (size_t i = 0; i < lines.size() && i < 2; ++i)
            p.text(c, l, lines[i], l.px(24), y + (lines.size() > 1 ? l.px(int(i) * 12 - 3) : 0), ground_ink(l.pal), 12);
    }
    return true;
}

}  // namespace pt::ui
