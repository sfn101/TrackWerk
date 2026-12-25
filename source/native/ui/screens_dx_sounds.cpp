// The sound browser of the new look, full width: the kinds at the left, the sounds with their type, a
// listening panel under them (specs/themes.md). The Studio's list of presets and factory sounds.

#include <algorithm>
#include <cmath>

#include "studio/synth.h"
#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/parts_dx.h"
#include "ui/modules/oscilloscope.h"
#include "ui/screens_dx.h"
#include "ui/song_pointer.h"
#include "ui/studio.h"
#include "ui/studio_synth_picker.h"

namespace pt::ui {

bool draw_sounds_dx(Canvas& c, const AppState& s) {
    const auto& pick = s.studioSynthPicker;
    if (s.settings.look == LOOK_OLD || !s.studioOpen || s.studioHelp || s.studioWorkspace.open || pick.mode != StudioSynthPickerMode::Preset) return false;
    constexpr int ROWS = 12, H = 24;
    const Dx d = dx_begin(c, s);
    const DxLook& l = d.l;
    if (d.p.page(c, l, s, DxPage::SOUNDS)) return true;
    const int track = s.project ? std::clamp(pointer_track(s), 0, 7) : 0;
    const Rect r = d.p.frame_full(c, l, "SOUNDS", track, top_line(s, "FOR INST " + hex2(s.currentInstrument) + (studio_synth_live(s) ? "" : " (DRAFT)")));
    const Argb mark = l.track(track);

    // The kinds, LEFT / RIGHT walks them.
    static_assert(kSoundTabCount <= ROWS, "a row for each kind");
    for (int i = 0; i < kSoundTabCount; ++i) {
        const bool on = i == static_cast<int>(pick.tab);
        const int w = d.text(sound_tab_name(static_cast<SoundTab>(i)), r.x, r.y + i * H + 6, on ? d.ink() : l.label_ink());
        if (on) c.fill_rect(r.x, r.y + i * H + 18, w, 2, mark);
    }
    const int x = r.x + 124, w = r.x + r.w - x;
    c.fill_rect(x - 16, r.y, 1, ROWS * H - 3, l.empty_ink());

    const bool presets = pick.tab == SoundTab::MODEL;
    static const std::vector<SoundEntry> none;
    const auto& sounds = presets ? none : browser_rows(s, pick.tab);
    const int count = presets ? studio::variation_count(s.studioModel) : static_cast<int>(sounds.size());
    const int row = std::clamp(presets ? pick.item : pick.rows[static_cast<size_t>(pick.tab)], 0, std::max(0, count - 1));
    const int first = std::clamp(row - ROWS / 2, 0, std::max(0, count - ROWS));
    const int nameX = x + 28, typeX = x + 28 + w * 32 / 100, kindW = d.width("PERCUSSION"), kindX = x + w - 8 - kindW;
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
        const int y = r.y + (i - first) * H;
        const bool on = i == row;
        if (on) {
            c.fill_rect(x, y, w, H - 3, mark);
            c.mark_focus(x, y, w, H - 3);
            current = name;
        }
        const Argb ink = on ? l.ink_on(mark) : d.ink(), quiet = on ? ink : l.label_ink();
        if (star)   // a four-pointed star: no font has to hold one
            for (int k = -5; k <= 5; ++k) {
                const int half = k == 0 ? 5 : std::abs(k) < 3 ? 2 : 0;
                c.fill_rect(x + 14 - half, y + 11 + k, 2 * half + 1, 1, on ? ink : l.track_text(track));
            }
        dx_label(d, name, nameX, y, typeX - 10 - nameX, H - 3, ink);
        dx_label(d, type, typeX, y, kindX - 10 - typeX, H - 3, quiet);
        dx_label(d, kind, kindX, y, kindW, H - 3, used && !on ? d.ink() : quiet);
    }
    if (count == 0) {
        const char* a = "NO SOUNDS IN THIS KIND", *b = "";
        if (pick.tab == SoundTab::FAV) a = "NO STARS YET", b = "R ON A SOUND STARS IT";
        else if (pick.tab == SoundTab::RECENT) a = "NOTHING USED YET", b = "A ON A SOUND USES IT";
        else if (!s.soundLibrary.found) a = "FACTORY SOUNDS NOT FOUND", b = "INSTRUMENT > LOAD OPENS .PTI FILES";
        dx_label(d, a, x, r.y + 120, w, 20, d.ink(), 1);
        dx_label(d, b, x, r.y + 144, w, 20, l.label_ink(), 1);
    }

    // Where the list is, the level sounds are heard at, and the scroll tabs.
    const int lineY = r.y + ROWS * H + 6;
    const int last = std::min(count, first + ROWS);
    d.text(count ? std::to_string(first + 1) + "-" + std::to_string(last) + " OF " + std::to_string(count) : "0 SOUNDS", nameX, lineY + 5, l.label_ink());
    if (last < count || first > 0) {
        const int tabW = d.width(std::to_string(count)) + 28;
        if (first > 0) dx_more(d, first, ROWS, first + ROWS, r.x + r.w - tabW - 8, lineY, lineY);
        dx_more(d, 0, last, count, r.x + r.w, lineY, lineY);
    }

    // The listening panel: what is heard, and what the buttons do with the sound under the cursor.
    const int panelY = lineY + 30, panelH = 60, waveW = r.w * 40 / 100, mid = panelY + panelH / 2;
    c.fill_rect(r.x, mid, waveW, 1, l.empty_ink());
    if (pick.previewSounding && s.waveform) {
        int from = mid;
        for (int i = 0; i < waveW; ++i) {
            const float v = s.waveform[i * (WAVEFORM_SIZE - 1) / waveW];
            const int y = mid - static_cast<int>(std::clamp(v, -1.f, 1.f) * static_cast<float>(panelH / 2 - 1));
            c.fill_rect(r.x + i, std::min(from, y), 2, std::abs(y - from) + 2, l.track_text(track));
            from = y;
        }
    }
    const int textX = r.x + waveW + 16, textW = r.x + r.w - textX;
    dx_label(d, current, textX, panelY, textW, 18, d.ink());
    const char* keys = pick.confirmReplace ? "A REPLACE   B KEEP"
                       : presets           ? "A CHOOSE   B BACK"
                       : pick.usedKey.empty() ? "A USE   R STAR   B BACK"
                       : pick.original        ? "A USE/KEEP   R STAR   B UNDO"
                                              : "A USE/KEEP   R STAR   B CLOSE";
    std::string level = "HOLD L: LISTEN";
    if (!presets) {
        const int ceiling = pick.previewCeiling;
        level += " " + std::to_string(s.settings.soundPreviewLevel) + "%";
        if (ceiling > 0 && s.settings.soundPreviewLevel > ceiling) level += ", MAX " + std::to_string(ceiling);
    }
    dx_label(d, level, textX, panelY + 21, textW, 18, l.label_ink());
    dx_label(d, keys, textX, panelY + 42, textW, 18, pick.confirmReplace ? d.ink() : l.label_ink());

    if (!s.studioMessage.empty()) dx_label(d, s.studioMessage, r.x, 448, r.w, 20, d.ink());
    else if (s.settings.helpMode != static_cast<int>(HelpMode::OFF))
        dx_label(d, presets ? "LEFT/RIGHT KIND   UP/DOWN SOUND   SELECT HELP" : "LEFT/RIGHT KIND   A+D-PAD PAGE, LEVEL", r.x, 448, r.w, 20, l.label_ink());
    return true;
}

}  // namespace pt::ui
