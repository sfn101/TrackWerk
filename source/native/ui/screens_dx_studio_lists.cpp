// The Studio's lists in the new look: its sections (B + SELECT), the synth models, a synth's engines, and
// its help. The preset list is the sound browser (screens_dx_sounds.cpp).
#include "ui/studio_pages_dx.h"

#include <algorithm>

#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "ui/helpers.h"
#include "ui/look_dx.h"
#include "ui/sample_granular_ui.h"
#include "ui/parts_dx.h"
#include "ui/studio.h"
#include "ui/studio_help.h"
#include "ui/studio_navigation.h"
#include "ui/studio_synth_picker.h"
#include "ui/synth_icons.h"

namespace pt::ui {

namespace {

constexpr int ROW = 25;

std::string synth_title(int id) {
    if (id == kSampleGranularModel) return "Sample Granular";
    if (const auto* multi = studio::multi_engine_of(id)) return multi->name;
    return std::string(studio::model_name(id)) + studio::extra_mark(id);
}

void sections(const StudioPage& v) {
    const DxLook& l = v.l;
    static constexpr const char* kAbout[] = {"Synths and sample granular", "One effect on the whole mix", "Compressor, width, level",
                                             "Effects you hold", "An input or the song", "Beats from rules or maps",
                                             "Radio, archives, files", "Chords and progressions"};
    static_assert(std::size(kAbout) == kStudioMusicTabs.size(), "a line for each section");
    for (int i = 0; i < int(kStudioMusicTabs.size()); ++i) {
        const auto& tab = kStudioMusicTabs[size_t(i)];
        const int y = l.px(98 + i * 40);
        const bool here = i == v.s.studioWorkspace.selected;
        v.row(tab.label, tab.id == v.s.studioTab ? "OPEN" : "", v.x, y, v.w, here, tab.id == v.s.studioTab);
        v.p.text(v.c, l, v.cut(kAbout[i], v.w - l.px(250)), v.x + l.px(150), y + l.px(6),
                 here ? l.ink_on(v.p.bar_fill(l, l.track(v.tint))) : l.label_ink(), 12);
    }
    v.foot("", "UP/DOWN SECTION  A OPEN  B BACK");
}

// The panel on the right of a list: the icon in its frame (no frame for a synth with no drawing), then the name,
// what it is and a line of counts.
void icon_panel(const StudioPage& v, int model, const std::string& name, const std::string& about, const std::string& count,
                int x, int y, int w) {
    const DxLook& l = v.l;
    if (synth_icon_exists(model)) {
        const int side = std::min(w, l.px(200)), pad = l.px(12);
        const int head = v.p.icon_head();
        const Canvas::Rect frame{x, y, w, side + head};
        const Argb ground = v.p.icon_frame(v.c, l, frame, "ICON");
        draw_synth_icon(v.c, v.p, l, model, {x + pad, y + head + pad, w - 2 * pad, side - 2 * pad}, ground);
        y += head + side + l.px(12);
    }
    // A narrow panel (the square canvas beside the synth list) holds the picture only: the cursor row names it, and its
    // text goes under the list.
    if (w < l.px(140)) return;
    const int size = l.wide ? 18 : 12, step = l.wide ? 24 : 15;
    const auto head = v.wrap(name, w, size);
    for (size_t i = 0; i < head.size() && i < 4; ++i, y += l.px(step)) v.p.text(v.c, l, head[i], x, y, v.ink(), size);
    y = v.lines(about, x, y + l.px(2), w, 8, v.ink());
    if (!count.empty()) v.p.text(v.c, l, count, x, y + l.px(6), l.label_ink(), 12);
}

void models(const StudioPage& v) {
    const DxLook& l = v.l;
    const auto& pick = v.s.studioSynthPicker;
    const auto& groups = studio_synth_model_groups();
    const int shown = studio_synth_model_group_count(), left = l.px(204), top = l.px(66);
    for (int i = 0; i < shown; ++i) {
        const bool on = i == pick.group;
        const std::string name = v.cut(groups[size_t(i)].name, left - l.px(16));
        const int w = v.p.text(v.c, l, name, v.x, top + l.px(6 + i * ROW), on ? v.ink() : l.label_ink(), 12);
        if (on) v.c.fill_rect(v.x, top + l.px(19 + i * ROW), w, l.px(2), l.track(v.tint));
    }
    const int x = v.x + left;
    const IconPanelLayout box = icon_panel_layout(l, v.w - left, l.px(280));
    const int w = box.listW;
    v.c.fill_rect(x - l.px(9), top, l.px(1), l.px(shown * ROW - 3), l.empty_ink());

    const auto& group = groups[size_t(std::clamp(pick.group, 0, shown - 1))];
    constexpr int ROWS = 11;
    const int item = std::clamp(pick.item, 0, std::max(0, group.count - 1));
    const int first = std::clamp(item - ROWS / 2, 0, std::max(0, group.count - ROWS));
    const int active = sample_granular_studio(v.s) ? kSampleGranularModel : studio_synth_entry(v.s.studioModel);
    for (int i = first; i < std::min(group.count, first + ROWS); ++i) {
        const int id = studio_synth_group_model(group, i);
        v.row(synth_title(id), id == active ? "CURRENT" : "", x, top + l.px((i - first) * ROW), w, i == item, id == active);
    }
    const int id = studio_synth_group_model(group, item), foot = top + l.px(ROWS * ROW + 8);
    v.p.text(v.c, l, std::to_string(item + 1) + " / " + std::to_string(group.count), x, foot + l.px(4), l.label_ink(), 12);
    v.more(first, ROWS, group.count, x + w, foot, foot + l.px(20));
    const std::string about = id == kSampleGranularModel ? "Granulate a loaded sample. Load or crop the source in its editor." : studio_model_about(id);
    const auto* folder = studio::folder_synth(id);
    const auto* multi = studio::multi_engine_of(id);
    const std::string count = multi ? std::to_string(studio_synth_engines(id).size()) + " engines" : folder ? std::to_string(folder->presetCount) + " presets" : "";
    icon_panel(v, id, synth_title(id), about, count, x + box.panelX, top, box.panelW);
    if (box.panelW < l.px(140)) v.lines(count.empty() ? about : about + "  " + count, v.x, foot + l.px(28), v.w, 3, v.ink());
    v.foot(v.s.studioMessage, id == kSampleGranularModel ? "</> GROUP  A OPEN EDITOR  B BACK" : "</> GROUP  L LISTEN  A PRESETS  B BACK");
}

void engines(const StudioPage& v) {
    const DxLook& l = v.l;
    const auto list = studio_synth_engines(v.s.studioModel);
    if (list.empty()) return;
    const IconPanelLayout box = icon_panel_layout(l, v.w, l.px(250));
    const int w = box.listW;
    const int item = std::clamp(v.s.studioSynthPicker.item, 0, int(list.size()) - 1);
    std::vector<int> rows;   // an engine's place in the list, or -1 for the heading of the kind that follows
    int marked = 0;
    for (int i = 0; i < int(list.size()); ++i) {
        if (!i || studio::synth_group(list[size_t(i)]) != studio::synth_group(list[size_t(i) - 1])) rows.push_back(-1);
        if (i == item) marked = int(rows.size());
        rows.push_back(i);
    }
    constexpr int ROWS = 14;
    const int count = int(rows.size()), first = std::clamp(marked - ROWS / 2, 0, std::max(0, count - ROWS)), top = l.px(66);
    for (int n = first; n < std::min(count, first + ROWS); ++n) {
        const int y = top + l.px((n - first) * ROW), at = rows[size_t(n)];
        if (at < 0) {
            if (n + 1 < count) v.p.section(v.c, l, studio::synth_group_name(studio::synth_group(list[size_t(rows[size_t(n) + 1])])), v.x, y + l.px(6), w, v.tint);
            continue;
        }
        const int id = list[size_t(at)];
        v.row(std::string(studio::engine_name(id)) + studio::extra_mark(id), id == v.s.studioModel ? "CURRENT" : "", v.x, y, w, at == item, id == v.s.studioModel);
    }
    const int foot = top + l.px(ROWS * ROW + 4);
    v.p.text(v.c, l, std::to_string(item + 1) + " / " + std::to_string(list.size()), v.x, foot + l.px(4), l.label_ink(), 12);
    v.more(first, ROWS, count, v.x + w, foot, foot + l.px(20));
    const int sel = list[size_t(item)];
    icon_panel(v, sel, studio::engine_name(sel) + studio::extra_mark(sel), studio_engine_about(sel),
               std::string("CPU ") + studio::engine_cpu_name(studio::multi_engine_item(sel)->cpu), v.x + box.panelX, top, box.panelW);
    v.foot(v.s.studioMessage, "A+UP/DOWN PAGE  L LISTEN  A USE  B BACK");
}

}  // namespace

void draw_studio_lists_dx(Canvas& c, const AppState& s) {
    if (s.studioWorkspace.open) sections({c, s, "STUDIO", "GO TO SECTION", ""});
    else if (const Dx d = dx_begin(c, s); d.p.page(c, d.l, s, DxPage::SYNTHS)) return;
    else if (s.studioSynthPicker.mode == StudioSynthPickerMode::Engine) {
        const auto* multi = studio::multi_engine_of(s.studioModel);
        engines({c, s, multi ? multi->picker : "ENGINE", multi ? multi->name : "", "", false});
    } else models({c, s, "SYNTH MODEL", "FOR " + songcore::hex2(s.currentInstrument) + (studio_synth_live(s) ? "" : " (DRAFT)"), "", false});
}

void draw_studio_help_dx(Canvas& c, const AppState& s) {
    const bool quick = s.studioHelpPage == STUDIO_HELP_QUICK;
    const int topic = std::clamp(s.studioHelpTopic, 0, STUDIO_HELP_TOPICS - 1), page = std::clamp(s.studioHelpPage, 0, STUDIO_HELP_PAGES - 1);
    const StudioPage v(c, s, quick ? "QUICK HELP" : "STUDIO HELP", "",
                       quick ? "" : std::to_string(topic + 1) + " / " + std::to_string(STUDIO_HELP_TOPICS), false);
    const DxLook& l = v.l;
    const auto content = quick ? studio_help_quick_content(s) : studio_help_content(s, topic, page);
    if (!quick) v.p.tabs(c, l, {"WORKFLOW", "CONTROLS", "NOW"}, page, v.x, l.px(l.lit ? 70 : 62), v.w, true, v.tint);
    int y = l.px(quick ? 70 : 102);
    v.p.text(c, l, v.cut(caps(content.title), v.w, 18), v.x, y, v.ink(), 18);
    y += l.px(32);
    // The paragraphs stand apart when they fit that way, close together when they do not.
    size_t rows = 0;
    for (const auto& text : content.lines) rows += v.wrap(text, v.w).size();
    const int gap = std::clamp((l.px(446) - y - int(rows) * l.px(15)) / std::max(1, int(content.lines.size())), l.px(2), l.px(9));
    for (const auto& text : content.lines) y = v.lines(text, v.x, y, v.w, 24, v.ink()) + gap;
    v.foot("", quick ? "A DETAILS  B BACK" : "</> PAGE  UP/DOWN TOPIC  A QUICK  B BACK");
}

}  // namespace pt::ui
