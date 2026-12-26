// The sound browser of the new look, full width: the kinds at the left, the sounds with their type, a
// listening panel under them (specs/themes.md). The Studio's list of presets and factory sounds.

#include <algorithm>
#include <cmath>

#include "studio/synth.h"
#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/parts_dx.h"
#include "ui/premium.h"
#include "ui/modules/oscilloscope.h"
#include "ui/screens_dx.h"
#include "ui/song_pointer.h"
#include "ui/studio.h"
#include "ui/studio_synth_picker.h"
#include "ui/smooth.h"

namespace pt::ui {

namespace {

// A five-pointed star: no font has to hold one.
void star(Canvas& c, int cx, int cy, float size, Argb ink) {
    if (smooth::on(c)) return smooth::star(c, cx, cy, size, ink);
    constexpr float FIFTH = 1.2566371f, e = .42f;   // e: how deep the notches are
    const float sn = std::sin(FIFTH / 2), cs = std::cos(FIFTH / 2);
    for (int y = -8; y <= 8; ++y)
        for (int x = -8; x <= 8; ++x) {
            float z = std::fmod(std::atan2(float(x), float(-y)) + 10 * FIFTH, FIFTH);
            z = std::min(z, FIFTH - z);
            const float edge = size * e * sn / (std::sin(z) * (1 - e * cs) + e * sn * std::cos(z));
            const float cover = std::clamp(edge - std::hypot(float(x), float(y)) + .5f, 0.f, 1.f);
            if (cover > 0.f) c.fill_rect(cx + x, cy + y, 1, 1, with_alpha(ink, cover));
        }
}

}  // namespace

bool draw_sounds_dx(Canvas& c, const AppState& s) {
    const auto& pick = s.studioSynthPicker;
    if (s.settings.look == LOOK_OLD || !s.studioOpen || s.studioHelp || s.studioWorkspace.open || pick.mode != StudioSynthPickerMode::Preset) return false;
    constexpr int ROWS = 11, H = 25;
    const Dx d = dx_begin(c, s);
    const DxLook& l = d.l;
    if (d.p.page(c, l, s, DxPage::SOUNDS)) return true;
    const int track = s.project ? std::clamp(pointer_track(s), 0, 7) : 0;
    const Rect r = d.p.frame_full(c, l, "SOUNDS", track, top_line(s, "FOR INST " + hex2(s.currentInstrument) + (studio_synth_live(s) ? "" : " (DRAFT)")));
    const Argb mark = l.track(track);

    // The lists, then the kinds of ALL at the left: LEFT / RIGHT walks through both.
    constexpr int LISTS = static_cast<int>(SoundTab::ALL) + 1;
    static_assert(kSoundTabCount - LISTS < ROWS, "a row for each kind");
    std::vector<std::string> lists;
    for (int i = 0; i < LISTS; ++i) lists.push_back(sound_tab_name(static_cast<SoundTab>(i)));
    d.p.tabs(c, l, lists, std::min(static_cast<int>(pick.tab), LISTS - 1), r.x, r.y + 3, r.w, false, track);
    const int listY = r.y + 34;
    for (int i = LISTS - 1; i < kSoundTabCount; ++i) {
        const bool on = i == static_cast<int>(pick.tab);
        const int y = listY + (i - LISTS + 1) * H;
        const int w = d.text(sound_tab_name(static_cast<SoundTab>(i)), r.x, y + 5, on ? d.ink() : l.label_ink());
        if (on) c.fill_rect(r.x, y + H - 4, w, 2, mark);
    }
    const int x = r.x + 114, w = r.x + r.w - x;
    c.fill_rect(x - 9, listY, 1, ROWS * H - 4, l.empty_ink());

    const bool presets = pick.tab == SoundTab::MODEL;
    static const std::vector<SoundEntry> none;
    const auto& sounds = presets ? none : browser_rows(s, pick.tab);
    const int count = presets ? studio::variation_count(s.studioModel) : static_cast<int>(sounds.size());
    const int row = std::clamp(presets ? pick.item : pick.rows[static_cast<size_t>(pick.tab)], 0, std::max(0, count - 1));
    const int first = std::clamp(row - ROWS / 2, 0, std::max(0, count - ROWS));
    const int nameX = x + 30, typeX = nameX + w * 32 / 100, kindX = nameX + w * 68 / 100, kindW = x + w - 6 - kindX;
    std::string current;
    for (int i = first; i < std::min(count, first + ROWS); ++i) {
        std::string name, type, kind;
        bool star = false, used = false;
        if (presets) {
            name = studio_synth_preset_label(s.studioModel, i);
            type = studio::model_name(s.studioModel);
            used = !s.studioSynthCustom && i == s.studioVariation;
            if (used) kind = "CURRENT";
        } else {
            const SoundEntry& e = sounds[static_cast<size_t>(i)];
            name = e.variant, type = e.family;
            used = e.key == pick.usedKey;
            kind = used ? "IN SLOT" : e.group;
            star = sound_is_favorite(s.settings.soundFavorites, e.key);
        }
        const int y = listY + (i - first) * H;
        const bool on = i == row;
        if (on) {
            c.fill_rect(x, y, w, H - 3, mark);
            c.mark_focus(x, y, w, H - 3);
            current = name;
        }
        const Argb ink = on ? l.ink_on(mark) : d.ink(), quiet = on ? premium::mix(ink, mark, .25f) : l.label_ink();
        if (star) pt::ui::star(c, x + 15, y + (H - 3) / 2, 6.5f, on ? ink : l.track_text(track));
        dx_label(d, name, nameX, y, typeX - 10 - nameX, H - 3, ink);
        dx_label(d, type, typeX, y, kindX - 10 - typeX, H - 3, quiet);
        dx_label(d, kind, kindX, y, kindW, H - 3, used && !on ? d.ink() : quiet);
    }
    if (count == 0) {
        const char* a = "NO SOUNDS IN THIS KIND", *b = "";
        if (pick.tab == SoundTab::FAV) a = "NO STARS YET", b = "R ON A SOUND STARS IT";
        else if (pick.tab == SoundTab::RECENT) a = "NOTHING USED YET", b = "A ON A SOUND USES IT";
        else if (!s.soundLibrary.found) a = "FACTORY SOUNDS NOT FOUND", b = "INSTRUMENT > LOAD OPENS .PTI FILES";
        dx_label(d, a, x, listY + 100, w, 20, d.ink(), 1);
        dx_label(d, b, x, listY + 124, w, 20, l.label_ink(), 1);
    }

    // Where the list is, the level sounds are heard at, and the scroll tabs.
    const int lineY = listY + ROWS * H + 4;
    const int last = std::min(count, first + ROWS);
    dx_label(d, !s.studioMessage.empty() ? s.studioMessage
                : count ? std::to_string(first + 1) + "-" + std::to_string(last) + " OF " + std::to_string(count) : "0 SOUNDS",
             nameX, lineY - 1, w - 160, 20, s.studioMessage.empty() ? l.label_ink() : d.ink());
    if (last < count || first > 0) {
        const int tabW = d.width(std::to_string(count)) + 28;
        if (first > 0) dx_more(d, first, ROWS, first + ROWS, r.x + r.w - tabW - 8, lineY, lineY);
        dx_more(d, 0, last, count, r.x + r.w, lineY, lineY);
    }

    // The listening panel: what is heard, and what the buttons do with the sound under the cursor.
    const int panelY = lineY + 26, panelH = 462 - panelY, waveW = r.w * 46 / 100;
    DxPlot wave;
    wave.middle = true;
    if (pick.previewSounding && s.waveform)
        for (int i = 0; i <= waveW / 3; ++i) wave.line.push_back({i * 3.f / waveW, .5f + .5f * std::clamp(s.waveform[i * (WAVEFORM_SIZE - 1) / (waveW / 3)], -1.f, 1.f)});
    d.p.plot(c, l, wave, {r.x, panelY, waveW, panelH}, track);
    const int textX = r.x + waveW + 16, textW = r.x + r.w - textX;
    dx_label(d, current, textX, panelY - 3, textW, 18, d.ink());
    const char* keys = pick.confirmReplace ? "A: REPLACE   B: KEEP"
                       : presets           ? "A: CHOOSE   B: BACK"
                       : pick.usedKey.empty() ? "A: USE   R: STAR"
                       : pick.original        ? "A: KEEP   R: STAR   B: UNDO"
                                              : "A: KEEP   R: STAR   B: CLOSE";
    std::string level = "HOLD L: LISTEN";
    if (!presets) {
        const int ceiling = pick.previewCeiling;
        level += " " + std::to_string(s.settings.soundPreviewLevel) + "%";
        if (ceiling > 0 && s.settings.soundPreviewLevel > ceiling) level += ", MAX " + std::to_string(ceiling);
    }
    dx_label(d, level, textX, panelY + 21, textW, 18, l.label_ink());
    dx_label(d, keys, textX, panelY + 45, textW, 18, pick.confirmReplace ? d.ink() : l.label_ink());
    return true;
}

}  // namespace pt::ui
