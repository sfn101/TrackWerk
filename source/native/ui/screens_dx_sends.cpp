// The reverb and delay send editor in the new look, and SHOW: the song from across the room.
#include <algorithm>
#include <cmath>

#include "effects/modules/reverb-presets.h"
#include "ui/demo_fx.h"
#include "ui/fx_preset_bank.h"
#include "ui/helpers.h"
#include "ui/modules/effects_editor.h"
#include "ui/modules/oscilloscope.h"
#include "ui/parts_dx.h"
#include "ui/studio_pages_dx.h"
#include "ui/studio_rack.h"

namespace pt::ui {

namespace {

struct Cell { std::string label, value; float bar; bool idle = false; };   // bar < 0: none; idle: this ROOM does not use it

Cell send_cell(const songcore::Project& p, EffectsRow row) {
    const auto hex = [](const char* name, int v) { return Cell{name, hex2(v), float(std::clamp(v, 0, 255)) / 255.f}; };
    const auto used = [&](const char* name, int v) {
        Cell cell = hex(name, v);
        if (!reverb_algo_reads_size_and_mod(p.reverbAlgo)) cell.bar = -1.f, cell.idle = true;
        return cell;
    };
    const auto eq = [](int slot) { return Cell{"INPUT EQ", slot < 0 ? "OFF" : hex2(slot), -1.f}; };
    const auto preset = [](std::string name, bool drifted) { return Cell{"PRESET", (name.empty() ? "OWN" : name) + (drifted ? " *" : ""), -1.f}; };
    switch (row) {
        case EffectsRow::MASTER_TYPE: return {"TYPE", p.masterBusFx == 0 ? "OTT" : "DUST", -1.f};
        case EffectsRow::REV_TYPE:    return preset(reverb_preset_display_name(p), reverb_preset_differs_from_its_name(p));
        case EffectsRow::REV_ALGO:    return {"ROOM", reverb_algo_name(p.reverbAlgo), -1.f};
        case EffectsRow::REV_SIZE:    return used("SIZE", p.reverbSize);
        case EffectsRow::REV_PRE:     return hex("PRE-DELAY", p.reverbPreDelay);
        case EffectsRow::REV_DECAY:   return hex("DECAY", p.reverbFeedback);
        case EffectsRow::REV_WIDE:    return hex("WIDTH", p.reverbWidth);
        case EffectsRow::REV_DAMP:    return hex("DAMPING", p.reverbDamp);
        case EffectsRow::REV_EQ:      return eq(p.reverbInputEq);
        case EffectsRow::REV_MOD:     return used("MOVEMENT", p.reverbMod);
        case EffectsRow::DLY_TYPE:    return preset(delay_preset_display_name(p), delay_preset_differs_from_its_name(p));
        case EffectsRow::DLY_PONG:    return {"PING-PONG", p.delayPong ? "ON" : "OFF", -1.f};
        case EffectsRow::DLY_TIME:
            if (p.delaySync) return {"TIME", EffectModule::delay_sync_names()[size_t(std::clamp(p.delayTime, 0, 11))], -1.f};
            return hex("TIME", p.delayTime);
        case EffectsRow::DLY_TONE:    return hex("TONE", p.delayTone);
        case EffectsRow::DLY_FDBK:    return hex("FEEDBACK", p.delayFeedback);
        case EffectsRow::DLY_WOBBLE:  return hex("WOBBLE", p.delayWobble);
        case EffectsRow::DLY_REV:     return hex("TO REVERB", p.delayReverbSend);
        case EffectsRow::DLY_EQ:      return eq(p.delayInputEq);
        case EffectsRow::REV_SAVE: case EffectsRow::DLY_SAVE: return {"SAVE", "", -1.f};
        case EffectsRow::REV_LOAD: case EffectsRow::DLY_LOAD: return {"LOAD", "", -1.f};
        default: return {};
    }
}

}  // namespace

bool draw_send_editor_dx(Canvas& c, const AppState& s) {
    if (s.settings.look == LOOK_OLD || !s.project) return false;
    static constexpr const char* const NAMES[EFFECTS_SECTION_COUNT] = {"MASTER FX", "REVERB", "DELAY"};
    const int at = std::clamp(s.sendEditor.cursorRow, 0, EffectModule::MAX_CURSOR_ROW);
    const EffectsSection section = effects_row_section(EffectsRow(at));
    int lines = 0;
    for (const auto& line : EFFECTS_DISPLAY_LINES) lines += effects_row_section(line.cell[0]) == section;

    c.reset_clip();
    const Dx d = dx_begin(c, s);
    const Rect r = dx_card(d, d.l.px(540), 58 + d.l.px(10 + lines * 30), NAMES[int(section)]);
    DxLook l = d.l;
    if (!d.p.own_parts()) l.pal.ground = l.pal.panel;   // the controls sit on the card: LAGOON's card is light on a dark ground
    const int gap = d.l.px(16), half = (r.w - gap) / 2;
    int y = r.y + d.l.px(6);
    for (const auto& line : EFFECTS_DISPLAY_LINES) {
        if (effects_row_section(line.cell[0]) != section) continue;
        for (int i = 0; i < line.count; ++i) {
            const Cell cell = send_cell(*s.project, line.cell[i]);
            DxLook k = l;
            if (cell.idle) k.pal.text = k.pal.label = k.pal.empty;
            const bool here = int(line.cell[i]) == at;
            if (line.count == 3 && i > 0) {   // SAVE and LOAD
                const int w = d.l.px(88);
                d.p.button(c, l, cell.label, r.x + r.w - (3 - i) * w - (2 - i) * d.l.px(8), y, w, d.l.px(24), here, 0);
            } else d.p.control(c, k, cell.label, cell.value, r.x + i * (half + gap), y, line.count == 3 ? r.w - d.l.px(200) : half, cell.bar, here, 0);
        }
        y += d.l.px(30);
    }
    return true;
}

void draw_track_rack_dx(Canvas& c, const AppState& s) {
    const TrackRackLayer& at = s.trackRack;
    const fxrack::Settings& rack = s.project->tracks[size_t(at.track)].rack;
    const auto& slot = rack[size_t(at.slot)];
    constexpr int LINES = 6;   // of two columns: COMP's rows

    c.reset_clip();
    const Dx d = dx_begin(c, s);
    DxLook l = d.l;
    if (!d.p.own_parts()) l.pal.ground = l.pal.panel;
    DxLook card = l;   // what is written on the card itself
    if (l.kind == ThemeKind::TRANSIT) card.pal.ground = l.pal.panel;
    if (at.duck) {   // DUCK's question, in place of the rack
        const Rect q = dx_card(d, d.l.px(320), 58 + d.l.px(88), "DUCK");
        d.p.control(c, l, "Under", "Track " + std::to_string(at.duckTrack), q.x, q.y + d.l.px(4), q.w, -1.f, at.duckRow == 0, at.duckTrack - 1);
        d.p.control(c, l, "Style", fxrack::duck_name(at.duckStyle), q.x, q.y + d.l.px(34), q.w, -1.f, at.duckRow == 1, at.duckTrack - 1);
        dx_label(d, "A SET UP   B BACK", q.x, q.y + d.l.px(66), q.w, d.l.px(18), card.label_ink(), 1, 12);
        return;
    }
    const Rect r = dx_card(d, d.l.px(560), 58 + d.l.px(44 + LINES * 30), "TRACK " + std::to_string(at.track + 1) + " RACK");
    std::vector<std::string> names;
    for (int i = 0; i < fxrack::kTrackSlots; ++i) names.push_back(std::to_string(i + 1) + " " + rack_effect_name(rack, i));
    d.p.tabs(c, card, names, at.slot, r.x, r.y, r.w, false, at.track);

    const bool comp = slot.effect == fxrack::COMP;
    const int top = r.y + d.l.px(38), gap = d.l.px(16), half = (r.w - gap - (comp ? d.l.px(24) : 0)) / 2;
    for (int row = 0, n = rack_row_count(rack, at.slot, true); row < n; ++row) {
        const RackRow kind = rack_row_kind(rack, at.slot, row, true);
        // What a TK command holds now, with a dot before the name.
        fxrack::Settings now = rack;
        const bool main = rack_row_main(rack, at.slot, row, true) && (at.held >> at.slot & 1u), mix = kind == RackRow::MIX && (at.held >> (at.slot + 2) & 1u);
        if (main) fxrack::set_main(now[size_t(at.slot)], at.heldAt[size_t(at.slot)]);
        if (mix) now[size_t(at.slot)].mix = at.heldAt[size_t(at.slot + 2)];
        const bool names_only = kind == RackRow::EFFECT || kind == RackRow::ON || kind == RackRow::DUCK || kind == RackRow::PICK || kind == RackRow::PLACE;
        const int x = r.x + row / LINES * (half + gap), y = top + row % LINES * d.l.px(30);
        d.p.control(c, l, rack_row_label(rack, at.slot, row, true), rack_row_value(now, at.slot, row, true), x, y, half,
                    names_only ? -1.f : float(rack_row_level(now, at.slot, row, true)) / 255.f, row == at.row, at.track);
        if (main || mix) d.p.held_dot(c, l, Rect{x, y, 0, d.l.px(24)}, row == at.row, at.track);
    }
    // How far COMP turns the track down now: the whole bar is 24 dB.
    if (comp) d.p.meter(c, l, r.x + r.w - d.l.px(14), top, d.l.px(14), d.l.px(LINES * 30 - 6), std::clamp(at.reduction[size_t(at.slot)] / 24.f, 0.f, 1.f), at.track);
}

namespace demo_fx {

void draw_show_dx(Canvas& c, const AppState& s, ShowPeaks* peaks) {
    const Dx d = dx_begin(c, s);
    const DxLook& l = d.l;
    const songcore::Project* p = s.project;
    const uint64_t ms = s.animationMs;
    int row = -1, step = -1;
    for (const auto& head : s.playheads) if (head.songRow >= 0) { row = head.songRow; step = head.step; break; }
    d.p.frame_full(c, l, "SHOW", -1, top_line(s, ""));

    // The song's name across the page, as large as the letters go.
    const std::string name = p && !p->name.empty() ? p->name : "UNTITLED";
    d.p.text(c, l, dx_fit(d, name, DESIGN_W - l.px(48), 28), l.px(24), l.px(l.kind == ThemeKind::DESKTOP || l.lit ? 72 : 64), d.ink(), 28);

    // One column a track, in the track's colour: its level now, and the loudest moment as a line above it.
    const int top = l.px(116), bottom = l.px(380), left = l.px(24), gap = l.px(10), w = (DESIGN_W - 2 * left - 7 * gap) / 8, tall = bottom - top;
    for (int track = 0; track < 8; ++track) {
        const int x = left + track * (w + gap);
        const bool muted = p && (p->tracks[size_t(track)].mute || (songcore::any_solo(*p) && !p->tracks[size_t(track)].solo));
        float level = 0.f;
        if (!muted && s.trackWaveforms && ((s.trackMask >> track) & 1)) {
            const float* wave = s.trackWaveforms + size_t(track) * WAVEFORM_SIZE;
            double sum = 0;
            for (int i = 0; i < WAVEFORM_SIZE; i += 2) sum += double(wave[i]) * wave[i];
            level = std::min(1.f, float(std::sqrt(sum / (WAVEFORM_SIZE / 2))) * 3.5f);
        }
        d.p.box(c, l, x, top, w, tall, l.pal.panel);
        const int h = int(level * float(tall));
        c.fill_rect(x, bottom - h, w, h, l.track(track));
        if (peaks && ms != 0) {   // held 450 ms, then falling about a column a second
            float& peak = peaks->peak[track];
            if (level >= peak) { peak = level; peaks->held[track] = ms; }
            else if (ms > peaks->held[track] + 450 && ms > peaks->last) peak = std::max(level, peak - float(ms - peaks->last) * .0009f);
            if (const int ph = int(peak * float(tall)); ph > h + 3) c.fill_rect(x, bottom - ph, w, l.px(3), l.track(track));
        }
        dx_label(d, std::to_string(track + 1), x, bottom + l.px(8), w, l.px(18), muted ? l.empty_ink() : l.track_text(track), 1, 18);
        if (muted) dx_label(d, "OFF", x, bottom - l.px(22), w, l.px(14), l.pal.label, 1, 12);
    }
    if (peaks) peaks->last = ms;

    char where[48] = "READY";
    if (row >= 0) std::snprintf(where, sizeof where, "ROW %02X  STEP %X", row, std::max(0, step));
    d.p.text(c, l, where, left, l.px(422), d.ink(), 18);
    d.p.text(c, l, s.isPlaying ? "START: STOP  B: BACK" : "START: PLAY  B: BACK", left, l.px(l.kind == ThemeKind::DESKTOP ? 448 : 460), l.label_ink(), 12);
}

}  // namespace demo_fx

}  // namespace pt::ui
