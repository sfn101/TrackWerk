#include "ui/screens_dx_parts.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "ui/helpers.h"
#include "ui/mixer_cell_layout.h"
#include "ui/modules/mixer.h"
#include "ui/song_pointer.h"

namespace pt::ui {

// Faders and meters share one scale, -42 to +6 dB, so a setting and its level read against each other.
float dx_meter_scale(float gain) {
    return (std::clamp(20.f * std::log10(std::max(gain, .00001f)), -42.f, 6.f) + 42.f) / 48.f;
}

// The name of the first sound the track plays from the row it is on, "" when it plays none.
std::string dx_track_sound(const AppState& s, int t) {
    const songcore::Project& p = *s.project;
    const auto& rows = p.tracks[static_cast<size_t>(t)].chainRefs;
    for (size_t row = size_t(std::max(0, s.isPlaying ? s.playheads[t].songRow : pointer_song_row(s))); row < rows.size(); ++row) {
        if (rows[row] < 0 || size_t(rows[row]) >= p.chains.size()) continue;
        for (const int phrase : p.chains[size_t(rows[row])].phraseRefs) {
            if (phrase < 0 || size_t(phrase) >= p.phrases.size()) continue;
            for (const auto& step : p.phrases[size_t(phrase)].steps)
                if (!(step.note == songcore::Note::EMPTY()) && step.instrument >= 0 && size_t(step.instrument) < p.instruments.size())
                    return p.instruments[size_t(step.instrument)].name;
        }
    }
    return "";
}

int draw_mixer_loudness(Canvas& c, const DxLook& l, const AppState& s, int right, int y, Argb ink, Argb soft,
                        const std::function<void(const std::string&, int, int, Argb)>& text,
                        const std::function<int(const std::string&)>& width) {
    const auto number = [](const char* label, float v) {
        char b[24];
        if (v <= songcore::kNoLoudness) std::snprintf(b, sizeof b, "%s --", label);
        else std::snprintf(b, sizeof b, "%s %.1f", label, v);
        return std::string(b);
    };
    const songcore::LoudnessReading& r = s.loudness;
    const std::string st = number("ST", r.shortTerm), in = number("INT", r.integrated), tp = number("TP", r.truePeak);
    const Argb k = s.isPlaying ? ink : soft;
    const int tpx = right - width(tp) - 3, inx = tpx - 10 - width(in), stx = inx - 10 - width(st);
    text(st, stx, y, k);
    text(in, inx, y, k);
    if (r.truePeak > -1.0f) {
        const Argb warn = l.pal.light ? 0xFFB3261E : 0xFFFF7A6B;
        c.fill_rect(tpx - 3, y - 2, right - tpx + 3, 16, warn);
        text(tp, tpx, y, l.pal.light ? 0xFFF6F3EC : 0xFF1B1A1C);   // not ink_on: a lit screen's two inks may not read on red
    } else text(tp, tpx, y, k);
    return stx;
}

void draw_mixer_slots(Canvas& c, const DxLook& l, const AppState& s, int x, int step, int w, int y) {
    const ThemeParts& p = theme_parts(l.kind);
    for (int t = 0; t < fxrack::kTracks; ++t)
        for (int i = 0; i < fxrack::kTrackSlots; ++i) {
            const auto& at = s.project->tracks[size_t(t)].rack[size_t(i)];
            const bool here = s.mixerMasterRow == MIXER_SLOT_ROW + i && s.mixerCursorColumn == t, none = at.effect == fxrack::NONE;
            if (here) c.mark_cursor(x + t * step, y + i * kMixerSlotStep, w, kMixerSlotStep - 2);   // TRANSIT's cell leaves the mark to its page
            p.cell(c, l, fxrack::short_name(at.effect), x + t * step, y + i * kMixerSlotStep, w, kMixerSlotStep - 2,
                   here ? CellState::CURSOR : none ? CellState::EMPTY : at.on ? CellState::NORMAL : CellState::DIM, t);
        }
}

void draw_mixer_dx(Canvas& c, const AppState& s, const DxLook& l, const ThemeParts& p) {
    if (p.page(c, l, s, DxPage::MIXER)) return;
    constexpr int TRACKS = 8;
    const songcore::Project& project = *s.project;
    const int row = s.mixerMasterRow, column = s.mixerCursorColumn;
    const MixerCell cur = mixer_cell_at(row, column);
    const int shown = mixer_cursor_track(row, column), tint = std::max(0, shown);
    const Rect r = p.frame(c, l, "MIXER", shown, sidebar_info(s, 4));
    if (cur == MixerCell::MASTER_VOL) {
        const std::string hint = "A CLEAR  L+A TRIM";
        p.key_hints(c, l, hint, r.x + r.w - l.px(8) - p.text_width(l, hint, 12), l.px(24));
    }
    const int right = r.x + r.w - l.px(4), allW = l.px(48), gap = l.px(6);
    const int cw = (right - r.x - allW - l.px(18)) / TRACKS, top = r.y + l.px(2), h = l.px(304 - 2 * kMixerSlotStep);

    const auto strip = [&](int index, const std::string& name, int x, int w, int volume, const float* peaks, bool audible, bool cursor) {
        ChannelStrip st;
        st.name = name;
        st.value = hex2(volume);
        st.who = index < 0 ? "MIX" : cursor ? dx_track_sound(s, index) : "";
        st.note = cursor || index < 0 ? mixer_fader_db(volume) : "";
        const float gain = songcore::hex_to_float(volume);
        st.fader = gain > 0.f ? dx_meter_scale(gain) : 0.f;
        for (int k = 0; k < 2; ++k) st.level[k] = audible && peaks && peaks[k] > 0.f ? dx_meter_scale(peaks[k]) : 0.f;
        st.audible = audible;
        st.cursor = cursor;
        st.track = index;
        p.channel_strip(c, l, st, x, top, w, h);
    };
    for (int t = 0; t < TRACKS; ++t)
        strip(t, std::to_string(t + 1), r.x + t * cw, cw - gap, project.tracks[static_cast<size_t>(t)].volume, s.trackPeaks + t * 2,
              songcore::track_audible(project, t) && songcore::dry_audible(project), cur == MixerCell::TRACK_VOL && column == t);
    strip(-1, "ALL", right - allW, allW, project.masterVolume, s.masterPeaks, true, cur == MixerCell::MASTER_VOL);

    draw_mixer_slots(c, l, s, r.x - l.px(2), cw, cw - l.px(2), top + h);   // three letters are as wide as a strip

    int y = top + l.px(312);
    const int lx = draw_mixer_loudness(c, l, s, right, y, ground_ink(l.pal), l.empty_ink(),
                                       [&](const std::string& t, int tx, int ty, Argb k) { p.text(c, l, t, tx, ty, k, 12); },
                                       [&](const std::string& t) { return p.text_width(l, t, 12); });
    p.section(c, l, "MASTER", r.x, y, lx - l.px(8) - r.x, tint);
    y += l.px(17);
    const int pw = (right - r.x + l.px(8)) / 3, w = pw - l.px(16);
    const auto cell = [&](int at, const char* label, const std::string& value, float bar, bool cursor) {
        p.control(c, l, label, value, r.x + at % 3 * pw, y + at / 3 * l.px(25), w, bar, cursor, tint);
    };
    const bool ott = project.masterBusFx == 0;
    const int depth = ott ? project.ottDepth : project.dustDepth;
    const auto part = [](int v) { return float(v) / 255.f; };
    cell(0, "REVERB", hex2(project.reverbWet), part(project.reverbWet), cur == MixerCell::REV_WET);
    cell(1, "DELAY", hex2(project.delayWet), part(project.delayWet), cur == MixerCell::DLY_WET);
    cell(2, "EQ", project.masterEqSlot < 0 ? "--" : hex2(project.masterEqSlot), -1.f, cur == MixerCell::MASTER_EQ);
    cell(3, ott ? "OTT" : "DUST", hex2(depth), part(depth), cur == MixerCell::MASTER_FX);
    cell(4, "LIMITER", hex2(project.limiterPreGain), part(project.limiterPreGain), cur == MixerCell::LIMITER);
    cell(5, "MIX", hex2(project.masterVolume), part(project.masterVolume), cur == MixerCell::MASTER_VOL);

    // Since the last CLEAR (A on MIX).
    const float peak = std::max(s.masterMaximum[0], s.masterMaximum[1]);
    const std::string loud = mixer_peak_db(peak), room = mixer_headroom(s.limiterInputMaximum);
    const bool number = !room.empty() && std::isdigit(static_cast<unsigned char>(room.back()));
    const std::string left = "LOUDEST " + loud + (loud == "--" || loud == "OVER" ? "" : " DB"), rest = number ? "ROOM LEFT " + room + " DB" : room;
    y += l.px(57);
    p.text(c, l, left, r.x, y, l.label_ink(), 12);
    p.text(c, l, rest, right - p.text_width(l, rest, 12), y, l.label_ink(), 12);
}

}  // namespace pt::ui
