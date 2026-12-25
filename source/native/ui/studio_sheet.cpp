#include "ui/studio_sheet.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "studio/synth.h"
#include "studio/synth_controls.h"
#include "studio/synth_groups.h"
#include "ui/look_dx.h"
#include "ui/studio.h"
#include "ui/studio_synth_picker.h"

namespace pt::ui {

namespace {
constexpr int kMostOnTab = 39;   // 13 rows of 3

int extra_pages(const AppState& s) { return studio_synth_page_count(s) - 5; }

// "Op 3" -> 3, "Modulator" -> 1, "Carrier" -> 2, anything else 0.
int part_number(const std::string& group) {
    if (group.size() == 4 && group.compare(0, 3, "Op ") == 0 && group[3] >= '1' && group[3] <= '8') return group[3] - '0';
    return group == "Modulator" ? 1 : group == "Carrier" ? 2 : 0;
}
// The setting's name without its part's: "Op 3 Level" -> "Level".
std::string without_part(const std::string& name, const std::string& group) {
    for (const std::string& start : {group, group.substr(0, 3)})
        if (name.size() > start.size() + 1 && name.compare(0, start.size(), start) == 0 && name[start.size()] == ' ') return name.substr(start.size() + 1);
    return name;
}
int find_setting(const StudioSheet& sheet, int page, int row) {
    for (size_t i = 0; i < sheet.settings.size(); ++i)
        if (sheet.settings[i].page == page && sheet.settings[i].row == row) return int(i);
    return -1;
}
// The part a tab shows: its settings are those of the whole synth and of this part.
bool on_page(const StudioSheet& sheet, const StudioSheet::Setting& it, int tab, int part) {
    return it.tab == tab && (tab != sheet.partTab || it.part == part);
}
void go(AppState& s, int page, int row, int x) {
    s.studioSynthPage = page;
    s.studioRow = row;
    s.studioPlace.x = x;
}
void go_first(AppState& s, const StudioSheet& sheet, int tab, int part, int key) {
    const StudioSheet::Setting* best = nullptr;
    for (const auto& it : sheet.settings)
        if (on_page(sheet, it, tab, part) && (!best || std::abs(it.key - key) < std::abs(best->key - key))) best = &it;
    if (best) { s.studioSynthPage = best->page; s.studioRow = best->row; }
}
}  // namespace

bool studio_sheet_active(const AppState& s) {
    return s.studioOpen && s.studioTab == 0 && s.project && s.settings.look != LOOK_OLD && !sample_granular_studio(s);
}

void studio_sheet_open(AppState& s) {
    s.studioPlace = {};
    if (studio_synth_frog_model(s)) s.studioPlace.low = 2;   // the frog's stage is its gimmick: shown at once
}

StudioSheet studio_sheet(const AppState& s) {
    StudioSheet sheet;
    const int extra = extra_pages(s), params = studio::synth_param_count(s.studioModel);
    const auto page = [&](const char* name, int first, int last) {
        std::string tab = name;
        if (std::find(sheet.tabs.begin(), sheet.tabs.end(), tab) != sheet.tabs.end()) tab = "Out " + tab;   // the synth has its own
        sheet.tabs.push_back(tab);
        for (int p = first; p <= last; ++p)
            for (int i = 0; i < studio_synth_control_count(s, p); ++i)
                sheet.settings.push_back({studio_synth_control_label(s, i, p), p, 3 + i, int(sheet.tabs.size()) - 1, -1, int(sheet.settings.size())});
    };
    page("Macros", 0, 0);

    // The synth's own settings: a tab for each of its groups; the groups that are parts share the tab OPS.
    int most = 0;
    unsigned found = 0;
    for (int i = 0; i < params; ++i) {
        const int n = part_number(studio::synth_control(s.studioModel, i).group);
        if (n) { found |= 1u << n; most = std::max(most, n); }
    }
    const bool parts = most >= 2 && found == (2u << most) - 2u;
    std::vector<std::string> partKeys;
    std::vector<int> onTab(1, kMostOnTab);
    for (int i = 0; i < params; ++i) {
        const auto control = studio::synth_control(s.studioModel, i);
        const std::string group = control.group;
        const int part = parts ? part_number(group) - 1 : -1;
        std::string name = part >= 0 ? "Ops" : group.empty() ? "Engine" : group;
        // A long group goes on over a second tab.
        int tab = -1;
        for (int n = 1; tab < 0; ++n) {
            const std::string at = n == 1 ? name : name + " " + std::to_string(n);
            const auto have = std::find(sheet.tabs.begin(), sheet.tabs.end(), at);
            const size_t k = size_t(have - sheet.tabs.begin());
            if (have == sheet.tabs.end()) { sheet.tabs.push_back(at); onTab.push_back(0); }
            if (part >= 0 || onTab[k] < kMostOnTab) { tab = int(k); ++onTab[k]; }
        }
        std::string label = studio_synth_control_label(s, i % 3, 1 + i / 3);
        int key = i;
        if (part >= 0) {
            sheet.partTab = tab;
            label = without_part(label, group);
            const auto have = std::find(partKeys.begin(), partKeys.end(), label);
            key = int(have - partKeys.begin());
            if (have == partKeys.end()) partKeys.push_back(label);
            if (int(sheet.parts.size()) < most) {
                for (int n = 1; n <= most; ++n) sheet.parts.push_back({"Op " + std::to_string(n)});
                if (group == "Modulator" || group == "Carrier") {   // two operators: the first bends the second
                    sheet.parts[0] = {"Modulator", true, 2u};
                    sheet.parts[1] = {"Carrier"};
                }
            }
        }
        sheet.settings.push_back({label, 1 + i / 3, 3 + i % 3, tab, part, key});
    }
    page("Filter", extra + 1, extra + 1);
    page("Amp", extra + 2, extra + 2);
    page("Env", extra + 3, extra + 3);
    page("XY pad", extra + 4, extra + 4);
    return sheet;
}

std::string studio_model_text(const AppState& s) {
    const auto* multi = studio::multi_engine_of(s.studioModel);
    return multi ? multi->name : std::string(studio::model_name(s.studioModel)) + studio::extra_mark(s.studioModel);
}
std::string studio_preset_text(const AppState& s) {
    return s.studioSynthCustom ? "Custom" : studio_synth_preset_label(s.studioModel, s.studioVariation);
}

// POCKET's page: the lit screen runs from y 72 to 398, its parts closer together (specs/themes.md).
static StudioLayout pocket_layout(const AppState& s) {
    StudioLayout out;
    constexpr int X = 18, TH = 22, BOT = 398;
    const int w = DESIGN_W - 2 * X, extra = extra_pages(s), apply = studio_synth_apply_row(s);
    const auto spot = [&](StudioSpotKind kind, int page, int row, Rect r, int setting = -1, bool compare = false) {
        out.spots.push_back({kind, page, row, compare, r, setting});
    };
    const auto fields = [&](int y) {
        const int a = w * 33 / 100, e = w * 23 / 100;
        spot(StudioSpotKind::FIELD, -1, 1, {X, y, a - 8, TH});
        spot(StudioSpotKind::FIELD, -1, 2, {X + a, y, w - a - e - 8, TH});
        spot(StudioSpotKind::BUTTON, -1, kStudioAdvancedRow, {X + w - e, y, e, TH});
    };
    if (s.studioPlace.advanced) {
        out.sheet = studio_sheet(s);
        const StudioSheet& sheet = out.sheet;
        out.tab = std::clamp(s.studioPlace.tab, 0, int(sheet.tabs.size()) - 1);
        out.part = std::clamp(s.studioPlace.part, 0, std::max(0, int(sheet.parts.size()) - 1));
        fields(72);
        spot(StudioSpotKind::TABS, -1, kStudioTabsRow, {X, 102, w, TH});
        int y = 132;
        if (out.tab == sheet.partTab) {
            out.parts = {X, 128, w, 42};
            spot(StudioSpotKind::TABS, -1, kStudioPartsRow, {X, 150, w, 20});
            y = 176;
        }
        std::vector<int> here;
        for (size_t i = 0; i < sheet.settings.size(); ++i)
            if (on_page(sheet, sheet.settings[i], out.tab, out.part)) here.push_back(int(i));
        const int n = int(here.size());
        const bool dense = n > (y > 132 ? 12 : 16);
        const int cols = dense ? (n > 36 ? 4 : 3) : 4, rows = std::max(dense ? 1 : 3, (n + cols - 1) / cols), gap = 10;   // the first row of knobs stands where the drawing has it
        const int pitch = y > 132 ? (dense ? ((BOT - y - 62) / rows >= 20 ? std::min(25, (BOT - y - 62) / rows) : std::min(24, (BOT + 4 - y) / rows)) : std::min(54, (BOT - y - 72) / rows)) :
                          dense ? std::min(24, (BOT + 4 - y) / rows) : std::min(56, (BOT - y - (rows < 4 ? 92 : 0)) / rows);
        const int plot = BOT - y - rows * pitch - 10;
        int top = y;
        if (plot >= 44) out.plot = {X, y, w, plot}, top = y + plot + 12;
        const int cw = (w - (cols - 1) * gap) / cols;
        for (int i = 0; i < n; ++i) {
            const auto& it = sheet.settings[size_t(here[size_t(i)])];
            const int col = dense ? i / rows : i % cols, row = dense ? i % rows : i / cols;
            spot(dense ? StudioSpotKind::CONTROL : StudioSpotKind::KNOB, it.page, it.row, {X + col * (cw + gap), top + row * pitch, cw, dense ? pitch : pitch - 5}, here[size_t(i)]);
        }
        return out;
    }
    out.top = std::clamp(s.studioPlace.top, 0, extra);
    out.low = std::clamp(s.studioPlace.low, 0, 2);
    spot(StudioSpotKind::TABS, -1, kStudioTabsRow, {X, 72, w, TH});
    fields(100);
    out.head = {X, 130, w, 20};
    const int big = studio_synth_control_count(s, out.top), cw = (w - 24) / 3;
    for (int i = 0; i < big; ++i) spot(StudioSpotKind::MACRO, out.top, 3 + i, {X + i * (cw + 12), 154, cw, 79});
    spot(StudioSpotKind::TABS, -1, kStudioPartsRow, {X, 241, w, TH});
    const int col = w * 29 / 100;
    const auto list = [&](int page, int column) {
        for (int i = 0; i < studio_synth_control_count(s, page); ++i)
            spot(StudioSpotKind::CONTROL, page, 3 + i, {X + column * col, 268 + i * 21, col - 8, 21});
    };
    out.plot = {X + 2 * col + 4, 269, w - 2 * col - 4, 100};
    if (out.low == 1) { list(extra + 2, 0); list(extra + 3, 1); }
    else { list(extra + (out.low == 0 ? 1 : 4), 0); out.plot.x -= col; out.plot.w += col; }
    int at = X;
    const auto foot = [&](StudioSpotKind kind, int row, int width, bool compare = false) {
        spot(kind, -1, row, {at, 376, width, 20}, -1, compare);
        at += width + 8;
    };
    foot(StudioSpotKind::FIELD, 0, 66);
    if (studio::multi_engine_of(s.studioModel)) foot(StudioSpotKind::FIELD, kStudioEngineRow, 230);
    foot(StudioSpotKind::BUTTON, apply, 74);
    foot(StudioSpotKind::BUTTON, apply, 60, true);
    return out;
}

StudioLayout studio_layout(const AppState& s) {
    StudioLayout out;
    const DxLook l = make_look(s.settings);
    if (l.lit) return pocket_layout(s);
    const auto px = [&](int n) { return l.px(n); };
    const int x = px(24), w = DESIGN_W - px(48), extra = extra_pages(s), apply = studio_synth_apply_row(s);
    const auto spot = [&](StudioSpotKind kind, int page, int row, Rect r, int setting = -1, bool compare = false) {
        out.spots.push_back({kind, page, row, compare, r, setting});
    };
    const auto fields = [&](int y) {
        const int b = px(136), first = std::max(px(78 + 12 * 7), std::min(px(78 + 12 * int(studio_model_text(s).size())), w - b - px(24) - px(92 + 12 * int(studio_preset_text(s).size()))));   // too long together: the model is cut, the title has it whole
        spot(StudioSpotKind::FIELD, -1, 1, {x, y, first, px(22)});
        spot(StudioSpotKind::FIELD, -1, 2, {x + first + px(12), y, w - b - first - px(24), px(22)});
        spot(StudioSpotKind::BUTTON, -1, kStudioAdvancedRow, {x + w - b, y, b, px(22)});
    };
    if (s.studioPlace.advanced) {
        out.sheet = studio_sheet(s);
        const StudioSheet& sheet = out.sheet;
        out.tab = std::clamp(s.studioPlace.tab, 0, int(sheet.tabs.size()) - 1);
        out.part = std::clamp(s.studioPlace.part, 0, std::max(0, int(sheet.parts.size()) - 1));
        fields(px(56));
        spot(StudioSpotKind::TABS, -1, kStudioTabsRow, {x, px(86), w, px(22)});
        int y = px(116);
        if (out.tab == sheet.partTab) {
            out.parts = {x, px(114), w, px(46)};
            spot(StudioSpotKind::TABS, -1, kStudioPartsRow, {x, px(136), w, px(24)});
            y = px(168);
        }
        std::vector<int> here;
        for (size_t i = 0; i < sheet.settings.size(); ++i)
            if (on_page(sheet, sheet.settings[i], out.tab, out.part)) here.push_back(int(i));
        const int n = int(here.size()), gap = px(20);
        const bool dense = n > 12;
        const int foot = px(dense ? 450 : 464);
        const int cols = dense ? 3 : std::min(4, std::max(n, 2)), rows = (n + cols - 1) / cols, pitch = px(dense ? 25 : 56);
        int top = std::max(y, foot - rows * pitch);
        if (top - y >= px(66)) out.plot = {x, y, w, std::min(top - y - px(12), px(170))};
        if (out.plot.h) top = std::min(top, out.plot.y + out.plot.h + px(14));
        else top = y;
        const int cw = (w + gap) / cols;
        for (int i = 0; i < n; ++i) {
            const auto& it = sheet.settings[size_t(here[size_t(i)])];
            // Lists read down the columns, knobs along the rows.
            const int col = dense ? i / rows : i % cols, row = dense ? i % rows : i / cols;
            spot(dense ? StudioSpotKind::CONTROL : StudioSpotKind::KNOB, it.page, it.row, {x + col * cw, top + row * pitch, cw - gap, pitch - px(dense ? 0 : 5)}, here[size_t(i)]);
        }
        return out;
    }
    out.top = std::clamp(s.studioPlace.top, 0, extra);
    out.low = std::clamp(s.studioPlace.low, 0, 2);
    spot(StudioSpotKind::TABS, -1, kStudioTabsRow, {x, px(56), w, px(22)});
    fields(px(97));
    out.head = {x, px(139), w, px(20)};
    const int big = studio_synth_control_count(s, out.top), gap = px(20), cw = (w + gap) / 3;
    for (int i = 0; i < big; ++i) spot(StudioSpotKind::MACRO, out.top, 3 + i, {x + i * cw, px(164), cw - gap, px(92)});
    spot(StudioSpotKind::TABS, -1, kStudioPartsRow, {x, px(277), w, px(22)});
    const int col = w * 29 / 100;
    const auto list = [&](int page, int column, bool alone = false) {
        for (int i = 0; i < studio_synth_control_count(s, page); ++i)
            spot(StudioSpotKind::CONTROL, page, 3 + i, {x + column * col, px(305) + i * px(24), (alone ? 2 : 1) * col - px(14), px(21)});
    };
    out.plot = {x + 2 * col + px(4), px(305), w - 2 * col - px(4), px(115)};
    if (out.low == 0) list(extra + 1, 0, true);
    else if (out.low == 1) { list(extra + 2, 0); list(extra + 3, 1); }
    else list(extra + 4, 0, true);
    int at = x;
    const auto foot = [&](StudioSpotKind kind, int row, int width, bool compare = false) {
        spot(kind, -1, row, {at, px(435), width, px(22)}, -1, compare);
        at += width + px(12);
    };
    foot(StudioSpotKind::FIELD, 0, px(92));
    if (studio::multi_engine_of(s.studioModel)) foot(StudioSpotKind::FIELD, kStudioEngineRow, px(298));
    foot(StudioSpotKind::BUTTON, apply, px(96));
    foot(StudioSpotKind::BUTTON, apply, px(70), true);
    return out;
}

int studio_spot_at(const AppState& s, const StudioLayout& at) {
    for (size_t i = 0; i < at.spots.size(); ++i) {
        const StudioSpot& spot = at.spots[i];
        if (spot.row != s.studioRow || (spot.page >= 0 && spot.page != s.studioSynthPage)) continue;
        if (spot.page < 0 && spot.kind == StudioSpotKind::BUTTON && spot.row != kStudioAdvancedRow && spot.compare != s.studioSynthCompare.focused) continue;
        return int(i);
    }
    return -1;
}

void studio_sheet_navigate(AppState& s, Button button) {
    const StudioLayout at = studio_layout(s);
    const int from = studio_spot_at(s, at);
    const int dx = button == Button::DPAD_RIGHT ? 1 : button == Button::DPAD_LEFT ? -1 : 0, dy = button == Button::DPAD_DOWN ? 1 : button == Button::DPAD_UP ? -1 : 0;
    if (from < 0) {   // the cursor's setting is gone (another synth): the first one here
        for (const StudioSpot& it : at.spots) if (it.page >= 0) return go(s, it.page, it.row, it.r.x);
        return;
    }
    const StudioSpot& spot = at.spots[size_t(from)];
    if (dx && spot.kind == StudioSpotKind::TABS) {   // the names are picked where the cursor stands
        auto& place = s.studioPlace;
        if (!place.advanced) { if (spot.row == kStudioPartsRow) place.low = std::clamp(at.low + dx, 0, 2); }
        else if (spot.row == kStudioTabsRow) place.tab = std::clamp(at.tab + dx, 0, int(at.sheet.tabs.size()) - 1);
        else place.part = std::clamp(at.part + dx, 0, int(at.sheet.parts.size()) - 1);
        return;
    }
    // The nearest one that way. Up and down keep the column the cursor came along.
    const int x = spot.kind == StudioSpotKind::TABS ? s.studioPlace.x : spot.r.x;
    const StudioSpot* best = nullptr;
    int bestScore = 0;
    for (const StudioSpot& it : at.spots) {
        int score = 0;
        if (dx) {
            if (it.r.y >= spot.r.y + spot.r.h || spot.r.y >= it.r.y + it.r.h || (it.r.x - spot.r.x) * dx <= 0) continue;
            score = std::abs(it.r.x - spot.r.x);
        } else {
            const int gap = dy > 0 ? it.r.y - (spot.r.y + spot.r.h) : spot.r.y - (it.r.y + it.r.h);
            if (gap < 0) continue;
            score = gap * 8 + (x < it.r.x ? it.r.x - x : x >= it.r.x + it.r.w ? x - (it.r.x + it.r.w) + 1 : 0);
        }
        if (!best || score < bestScore) best = &it, bestScore = score;
    }
    if (!best) {   // past the last big knob: the next page of them
        const int next = at.top + dx;
        if (dx && spot.kind == StudioSpotKind::MACRO && next >= 0 && next <= extra_pages(s)) {
            s.studioPlace.top = next;
            go(s, next, dx > 0 ? 3 : 2 + studio_synth_control_count(s, next), spot.r.x);
        }
        return;
    }
    s.studioSynthCompare.focused = best->compare;
    go(s, best->page >= 0 ? best->page : s.studioSynthPage, best->row, best->kind == StudioSpotKind::TABS ? s.studioPlace.x : best->r.x);
}

void studio_sheet_page(AppState& s, int direction) {
    auto& place = s.studioPlace;
    if (place.advanced) {
        const StudioSheet sheet = studio_sheet(s);
        const int n = int(sheet.tabs.size());
        place.tab = (std::clamp(place.tab, 0, n - 1) + direction + n) % n;
        go_first(s, sheet, place.tab, std::clamp(place.part, 0, std::max(0, int(sheet.parts.size()) - 1)), 0);
        return;
    }
    // The pages of big knobs, then the three lower tabs.
    const int extra = extra_pages(s), n = extra + 4, page = s.studioSynthPage;
    const int now = page <= extra ? std::clamp(place.top, 0, extra) : page == extra + 1 ? extra + 1 : page <= extra + 3 ? extra + 2 : extra + 3;
    const int next = (now + direction + n) % n;
    if (next <= extra) place.top = next; else place.low = next - extra - 1;
    go(s, next == extra + 3 ? extra + 4 : next, 3, 0);
}

void studio_sheet_part(AppState& s, int direction) {
    const StudioSheet sheet = studio_sheet(s);
    auto& place = s.studioPlace;
    if (!place.advanced || sheet.partTab < 0 || std::clamp(place.tab, 0, int(sheet.tabs.size()) - 1) != sheet.partTab) return;
    const int n = int(sheet.parts.size()), at = find_setting(sheet, s.studioSynthPage, s.studioRow);
    place.part = (std::clamp(place.part, 0, n - 1) + direction + n) % n;
    if (at >= 0) go_first(s, sheet, place.tab, place.part, sheet.settings[size_t(at)].key);
}

void studio_sheet_advanced(AppState& s, bool on) {
    auto& place = s.studioPlace;
    if (place.advanced == on) return;
    place.advanced = on;
    if (!on) {
        s.studioSynthPage = std::clamp(place.backPage, 0, studio_synth_page_count(s) - 1);
        s.studioRow = place.backRow;
        if (studio_spot_at(s, studio_layout(s)) < 0) go(s, std::clamp(place.top, 0, extra_pages(s)), 3, 0);   // another synth was chosen
        return;
    }
    place.backPage = s.studioSynthPage;
    place.backRow = s.studioRow;
    const StudioSheet sheet = studio_sheet(s);
    int at = find_setting(sheet, s.studioSynthPage, s.studioRow);
    if (at < 0) at = std::max(0, find_setting(sheet, place.top, 3));   // from the button: the page of big knobs it stands over
    place.tab = sheet.settings[size_t(at)].tab;
    place.part = std::max(0, sheet.settings[size_t(at)].part);
    s.studioSynthPage = sheet.settings[size_t(at)].page;
    s.studioRow = sheet.settings[size_t(at)].row;
}

bool studio_pad_rect(const AppState& s, Rect& r) {
    if (!studio_sheet_active(s)) return false;
    const StudioLayout at = studio_layout(s);
    if (s.studioPlace.advanced ? at.tab != int(at.sheet.tabs.size()) - 1 : at.low != 2) return false;
    r = at.plot;
    return true;
}

}  // namespace pt::ui
