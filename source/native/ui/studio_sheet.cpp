#include "ui/studio_sheet.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>

#include "studio/big_synth.h"
#include "studio/synth.h"
#include "studio/synth_controls.h"
#include "studio/synth_groups.h"
#include "ui/look_dx.h"
#include "ui/studio.h"
#include "ui/studio_rack.h"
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
// studioPlace.part counts in the smallest parts (partials), so a tab of tones between two tabs of partials
// keeps the partial. These turn it into the part a tab shows, and back.
int most_parts(const StudioSheet& sheet) {
    size_t most = 1;
    for (const auto& list : sheet.parts) most = std::max(most, list.size());
    return int(most);
}
int shown_part(const StudioSheet& sheet, int tab, int place) {
    const int n = int(sheet.parts[size_t(tab)].size()), most = most_parts(sheet);
    return n ? std::clamp(place, 0, most - 1) * n / most : 0;
}
int place_of(const StudioSheet& sheet, int tab, int part) {   // the first of its smallest parts
    const int n = std::max(1, int(sheet.parts[size_t(tab)].size()));
    return (part * most_parts(sheet) + n - 1) / n;
}
bool on_page(const StudioSheet& sheet, const StudioSheet::Setting& it, int tab, int part) {
    return it.tab == tab && (sheet.parts[size_t(tab)].empty() || it.part == part);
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

// ── The big synths (studio/big_synth.h) ──

bool starts(const std::string& text, const char* with) { return text.rfind(with, 0) == 0; }

// Where a setting stands: the tab, its part there, and its place in the list.
struct BigPlace { std::string tab, label; int part, order; };

BigPlace fm_place(const studio::BigSynth& big, int control) {
    const studio::BigControl& c = big.controls[control];
    std::string name = c.name, group = c.group;
    if (c.part < 0) {
        if (group == "LFO") return {"LFO", starts(name, "LFO ") ? name.substr(4) : name, -1, control};
        if (big.partCount == 6 && c.slot >= 0 && name == "Osc key sync") name = "Sync override";   // DX7: over the voice's own
        return {"Voice", name, -1, control};
    }
    if (big.partCount != 6) {
        if (starts(name, "Op ") && name.size() > 5) {   // "Op 1 decay": the tab names the operator already
            name.erase(0, 5);
            name[0] = char(std::toupper(static_cast<unsigned char>(name[0])));
        }
        return {"Ops", name, c.part, c.setting};
    }
    // DX7: the approved drawing's three columns of seven, by the setting numbers of synths/dx7/big.h.
    static const struct { int setting; const char* label; } OPS[21] = {
        {16, "Level"}, {18, "Ratio"}, {19, "Fine"}, {20, "Detune"}, {17, "Mode"}, {15, "Velocity"}, {14, "Amp mod"},
        {0, "Rate 1"}, {1, "Rate 2"}, {2, "Rate 3"}, {3, "Rate 4"}, {4, "Level 1"}, {5, "Level 2"}, {6, "Level 3"},
        {7, "Level 4"}, {13, "Rate scale"}, {8, "Break"}, {9, "Left"}, {11, "Left curve"}, {10, "Right"}, {12, "Right curve"}};
    for (int i = 0; i < 21; ++i) if (OPS[i].setting == c.setting) return {"Ops", OPS[i].label, c.part, i};
    return {"Ops", name, c.part, control};
}

// D500 and PICO D5: two tones of two partials.
BigPlace la_place(const studio::BigSynth& big, int control) {
    const studio::BigControl& c = big.controls[control];
    std::string name = c.name;
    const std::string group = c.group;
    if (!name.empty()) name[0] = char(std::toupper(static_cast<unsigned char>(name[0])));
    if (c.part >= 0) {
        if (group == "Wave" || group == "Pitch") return {"Wave", name, c.part, control};
        for (const char* own : {"Filter ", "Amp "})
            if (starts(name, own)) { name.erase(0, std::strlen(own)); name[0] = char(std::toupper(static_cast<unsigned char>(name[0]))); break; }
        if (group == "Amp") return {"Amp", name, c.part, control};
        const bool env = starts(name, "Time") || starts(name, "Level") || starts(name, "Sustain") || starts(name, "End");
        return {env ? "Filter env" : "Filter", name, c.part, control};
    }
    const int tone = starts(group, "Upper") ? 0 : starts(group, "Lower") ? 1 : -1;
    if (tone < 0) return {"Patch", name, -1, control};
    const std::string rest = group.size() > 6 ? group.substr(6) : "";   // "LFO", "LFO 2", "P-env"
    if (!rest.empty() && !starts(name, rest.substr(0, 3).c_str())) {   // PICO D5 leaves the group's name out
        name[0] = char(std::tolower(static_cast<unsigned char>(name[0])));
        name = rest + " " + name;
    }
    return {starts(rest, "LFO") ? "LFO" : "Tone", name, tone, control};
}

// The routing as the sound plays it: route() reads set values only, so the sound's own are filled in.
studio::BigRouting big_routing(const AppState& s, const studio::BigSynth& big) {
    studio::SynthParams p = s.studioDraft.studioSynthParams;
    std::vector<uint8_t> ext = s.studioDraft.studioSynthExt;
    for (int i = 0; i < big.controlCount; ++i) {
        const studio::BigControl& c = big.controls[i];
        if (c.partOn || !std::strcmp(c.name, "Algorithm") || !std::strcmp(c.name, "Structure") || !std::strcmp(c.name, "Partials on"))
            studio::big_set(c, p, ext, studio_synth_big_value(s, i));
    }
    return big.route(big, p, ext);
}

void big_settings(const AppState& s, const studio::BigSynth& big, StudioSheet& sheet) {
    const bool la = !std::strcmp(big.partNoun, "Partial");
    struct Row { int tab; BigPlace at; int page, row; };
    static const char* const FM[] = {"Voice", "Ops", "LFO"};
    static const char* const LA[] = {"Patch", "Tone", "LFO", "Wave", "Filter", "Filter env", "Amp"};
    const std::vector<std::string> names = la ? std::vector<std::string>(LA, LA + 7) : std::vector<std::string>(FM, FM + 3);
    std::vector<Row> rows;
    int tones[2] = {-1, -1};   // PICO D5: one control holds the on/off bits of a tone's partials
    const auto take = [&](int first, int count) {
        for (int page = first; page < first + count; ++page)
            for (int i = 0; i < studio_synth_control_count(s, page); ++i) {
                const int at = studio_synth_big_control(s, i, page);
                if (at < 0) continue;
                const studio::BigControl& c = big.controls[at];
                if (c.partOn) continue;   // A on the part's name
                if (la && c.part < 0 && !std::strcmp(c.name, "Partials on")) { tones[starts(c.group, "Lower")] = at; continue; }
                const BigPlace place = la ? la_place(big, at) : fm_place(big, at);
                rows.push_back({int(std::find(names.begin(), names.end(), place.tab) - names.begin()), place, page, 3 + i});
            }
    };
    take(1, extra_pages(s));
    take(studio_synth_page_count(s), studio_synth_big_pages(s));
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        return a.tab != b.tab ? a.tab < b.tab : a.at.part != b.at.part ? a.at.part < b.at.part : a.at.order < b.at.order;
    });

    std::vector<StudioSheet::Part> parts, halves = {{"Upper"}, {"Lower"}};
    const studio::BigRouting route = big_routing(s, big);
    for (int n = 0; n < big.partCount; ++n) {
        const studio::BigPart& own = big.parts[n];
        StudioSheet::Part part{la ? std::string(n < 2 ? "U" : "L") + std::to_string(n % 2 + 1) : big.partCount == 2 ? own.name : "Op " + std::to_string(n + 1)};
        part.onControl = own.onControl;
        if (la && own.onControl < 0) { part.onControl = tones[n / 2]; part.onBit = n % 2; }
        if (part.onControl >= 0) {
            const int raw = studio_synth_big_value(s, part.onControl);
            part.on = part.onBit < 0 ? raw != 0 : (raw >> part.onBit & 1) != 0;
        }
        if (!la) part.feeds = route.modulates[n];
        else if (n % 2 == 0) part.pair = std::string(n ? "Lower: " : "Upper: ") + (route.modulates[n] ? "ring" : "mix");
        parts.push_back(part);
    }
    int last = -1, key = 0, partNow = -2;
    for (const Row& it : rows) {
        if (it.tab != last) {
            sheet.tabs.push_back(names[size_t(it.tab)]);
            sheet.parts.push_back(it.at.part < 0 ? std::vector<StudioSheet::Part>() : la && it.tab < 3 ? halves : parts);
        }
        if (it.tab != last || it.at.part != partNow) key = 0;   // the same place in every part
        last = it.tab; partNow = it.at.part;
        sheet.settings.push_back({it.at.label, it.page, it.row, int(sheet.tabs.size()) - 1, it.at.part, key++});
    }
}
}  // namespace

bool studio_sheet_active(const AppState& s) {
    return s.studioOpen && s.studioTab == 0 && s.project && s.settings.look != LOOK_OLD && !sample_granular_studio(s);
}

void studio_sheet_open(AppState& s) {
    s.studioPlace = {};
    if (studio_sample_view(s)) s.studioSynthPage = kStudioRackPage;
    else if (studio_synth_frog_model(s)) s.studioPlace.low = 3;   // the frog's stage is its gimmick: shown at once
}

StudioSheet studio_sheet(const AppState& s) {
    StudioSheet sheet;
    const int extra = extra_pages(s), params = studio::synth_param_count(s.studioModel), own = studio::synth_control_count(s.studioModel);
    const auto page = [&](const char* name, int first, int last) {
        std::string tab = name;
        if (std::find(sheet.tabs.begin(), sheet.tabs.end(), tab) != sheet.tabs.end()) tab = "Out " + tab;   // the synth has its own
        sheet.tabs.push_back(tab);
        sheet.parts.emplace_back();
        for (int p = first; p <= last; ++p)
            for (int i = 0; i < studio_synth_control_count(s, p); ++i)
                sheet.settings.push_back({studio_synth_control_label(s, i, p), p, 3 + i, int(sheet.tabs.size()) - 1, -1, int(sheet.settings.size())});
    };
    const auto rack = [&] {
        const auto& slots = studio_rack(s);
        sheet.tabs.push_back("Rack");
        sheet.parts.emplace_back();
        for (int n = 0; n < fxrack::kSlots; ++n) {
            StudioSheet::Part part{rack_effect_name(slots, n)};
            if (slots[size_t(n)].effect != fxrack::NONE) { part.on = slots[size_t(n)].on; part.onControl = kStudioRackControl + n; }
            sheet.parts.back().push_back(part);
            for (int i = 0; i < rack_row_count(slots, n); ++i)
                sheet.settings.push_back({rack_row_label(slots, n, i), kStudioRackPage + n, 3 + i, int(sheet.tabs.size()) - 1, n, i});
        }
    };
    if (studio_sample_view(s)) { rack(); return sheet; }
    page("Macros", 0, 0);

    const auto common = [&] {
        page("Filter", extra + 1, extra + 1);
        page("Amp", extra + 2, extra + 2);
        page("Env", extra + 3, extra + 3);
        rack();
        page("XY pad", extra + 4, extra + 4);
    };
    if (const auto* big = studio::big_synth(s.studioModel)) {
        big_settings(s, *big, sheet);
        common();
        return sheet;
    }

    // The synth's own settings: a tab for each of its groups; the groups that are parts share the tab OPS.
    int most = 0;
    unsigned found = 0;
    for (int i = 0; i < own; ++i) {
        const int n = part_number(studio::synth_control(s.studioModel, i).group);
        if (n) { found |= 1u << n; most = std::max(most, n); }
    }
    const bool parts = most >= 2 && found == (2u << most) - 2u;
    std::vector<std::string> partKeys;
    std::vector<int> onTab(1, kMostOnTab);
    for (int i = 0; i < own; ++i) {
        // The hidden ones have their pages after the shared settings.
        const int n3 = i < params ? i : i - params, page3 = (i < params ? 1 : studio_synth_page_count(s)) + n3 / 3;
        const auto control = studio::synth_control(s.studioModel, i);
        const std::string group = control.group;
        const int part = parts ? part_number(group) - 1 : -1;
        std::string name = part >= 0 ? "Ops" : group.empty() ? "Engine" : group;
        // A long group goes on over a second tab.
        int tab = -1;
        for (int n = 1; tab < 0; ++n) {
            const std::string title = n == 1 ? name : name + " " + std::to_string(n);
            const auto have = std::find(sheet.tabs.begin(), sheet.tabs.end(), title);
            const size_t k = size_t(have - sheet.tabs.begin());
            if (have == sheet.tabs.end()) { sheet.tabs.push_back(title); sheet.parts.emplace_back(); onTab.push_back(0); }
            if (part >= 0 || onTab[k] < kMostOnTab) { tab = int(k); ++onTab[k]; }
        }
        std::string label = studio_synth_control_label(s, n3 % 3, page3);
        int key = i;
        if (part >= 0) {
            auto& list = sheet.parts[size_t(tab)];
            label = without_part(label, group);
            const auto have = std::find(partKeys.begin(), partKeys.end(), label);
            key = int(have - partKeys.begin());
            if (have == partKeys.end()) partKeys.push_back(label);
            if (int(list.size()) < most) {
                for (int n = 1; n <= most; ++n) list.push_back({"Op " + std::to_string(n)});
                if (group == "Modulator" || group == "Carrier") {   // two operators: the first bends the second
                    list[0] = {"Modulator", true, 2u};
                    list[1] = {"Carrier"};
                }
            }
        }
        sheet.settings.push_back({label, page3, 3 + n3 % 3, tab, part, key});
    }
    common();
    return sheet;
}

std::string studio_model_text(const AppState& s) {
    if (studio_sample_view(s)) {
        const auto& ins = s.project->instruments[size_t(s.currentInstrument)];
        return ins.soundfontPath ? "SoundFont" : ins.granularEnabled ? "Granular" : "Sample";
    }
    const auto* multi = studio::multi_engine_of(s.studioModel);
    return multi ? multi->name : std::string(studio::model_name(s.studioModel)) + studio::extra_mark(s.studioModel);
}
std::string studio_preset_text(const AppState& s) {
    if (studio_sample_view(s)) return s.project->instruments[size_t(s.currentInstrument)].name;
    return s.studioSynthCustom ? "Custom" : studio_synth_preset_label(s.studioModel, s.studioVariation);
}

// The rack's four slots, a line each: what the simple view keeps of them. `kind`: small cells, or knobs.
static void rack_spots(const AppState& s, StudioLayout& out, StudioSpotKind kind) {
    for (int n = 0; n < fxrack::kSlots; ++n)
        for (int i = 0; i < std::min(kStudioRackSimpleRows, rack_row_count(studio_rack(s), n)); ++i)
            out.spots.push_back({kind, kStudioRackPage + n, 3 + i, false, {}, -1});
}
// They stand from `top` down to the foot line, as wide as the fields of the page.
static void place_rack(const DxLook& l, StudioLayout& at, int top) {
    // EFFECT, ON, MIX, the main knob: small cells as wide as their words, knobs in even columns.
    static constexpr int CELLS[] = {0, 30, 41, 65, 100}, KNOBS[] = {0, 25, 50, 75, 100};
    const int* const FROM = at.sample ? KNOBS : CELLS;
    int x = 0, right = 0, foot = 0;
    for (const StudioSpot& p : at.spots) {
        if (p.page >= 0 || p.kind == StudioSpotKind::TABS) continue;
        if (p.row == 0) foot = p.r.y;
        if (p.row == 1) x = p.r.x;
        if (p.row == kStudioAdvancedRow) right = p.r.x + p.r.w;
    }
    const int pitch = std::min(l.px(at.sample ? 60 : 24), (foot - l.px(4) - top) / fxrack::kSlots), w = right - x, gap = l.px(12);
    for (StudioSpot& p : at.spots) {
        if (!studio_rack_page(p.page)) continue;
        const int i = p.row - 3, inset = !at.sample && i >= 2 ? l.px(4) : 0;   // a slider's cell is drawn that much wider
        const int from = x + w * FROM[i] / 100 + inset, to = x + w * FROM[i + 1] / 100 - (i < 3 ? gap : 0) - inset;
        p.r = {from, top + (p.page - kStudioRackPage) * pitch, to - from, at.sample ? pitch - l.px(5) : std::min(pitch, l.px(22))};
    }
}

static StudioLayout shared_layout(const AppState& s, const DxLook& l) {
    StudioLayout out;
    out.sample = studio_sample_view(s);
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
        out.part = shown_part(sheet, out.tab, s.studioPlace.part);
        fields(px(56));
        spot(StudioSpotKind::TABS, -1, kStudioTabsRow, {x, px(86), w, px(22)});
        int y = px(116);
        if (!sheet.parts[size_t(out.tab)].empty()) {
            out.parts = {x, px(114), w, px(46)};
            spot(StudioSpotKind::TABS, -1, kStudioPartsRow, {x, px(136), w, px(24)});
            y = px(168);
        }
        std::vector<int> here;
        for (size_t i = 0; i < sheet.settings.size(); ++i)
            if (on_page(sheet, sheet.settings[i], out.tab, out.part)) here.push_back(int(i));
        const int n = int(here.size());
        const bool dense = n > 12;
        const int gap = px(dense && l.kind == ThemeKind::LINE ? 14 : 20);   // LINE writes the names in full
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
    out.low = std::clamp(s.studioPlace.low, 0, 3);
    spot(StudioSpotKind::TABS, -1, kStudioTabsRow, {x, px(56), w, px(22)});
    fields(px(97));
    out.head = {x, px(139), w, px(20)};
    if (out.sample) {
        rack_spots(s, out, StudioSpotKind::KNOB);
        spot(StudioSpotKind::FIELD, -1, 0, {x, px(435), px(92), px(22)});
        return out;
    }
    const int big = studio_synth_control_count(s, out.top), gap = px(20), cw = (w + gap) / 3;
    for (int i = 0; i < big; ++i) spot(StudioSpotKind::MACRO, out.top, 3 + i, {x + i * cw, px(164), cw - gap, px(92)});
    spot(StudioSpotKind::TABS, -1, kStudioPartsRow, {x, px(277), w, px(22)});
    const int col = w * (l.kind == ThemeKind::LINE && out.low == 1 ? 36 : 29) / 100;   // LINE's two columns need room for a whole name
    const auto list = [&](int page, int column, bool alone = false) {
        for (int i = 0; i < studio_synth_control_count(s, page); ++i)
            spot(StudioSpotKind::CONTROL, page, 3 + i, {x + column * col, px(305) + i * px(24), (alone ? 2 : 1) * col - px(14), px(21)});
    };
    out.plot = {x + 2 * col + px(4), px(305), w - 2 * col - px(4), px(115)};
    if (out.low == 0) list(extra + 1, 0, true);
    else if (out.low == 1) { list(extra + 2, 0); list(extra + 3, 1); }
    else if (out.low == 2) rack_spots(s, out, StudioSpotKind::CONTROL);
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

StudioLayout studio_layout(const AppState& s) {
    const DxLook l = make_look(s.settings);
    StudioLayout out = shared_layout(s, l);
    theme_parts(l.kind).studio_arrange(out, s.studioPlace.advanced);
    if (!s.studioPlace.advanced && (out.sample || out.low == 2)) {
        place_rack(l, out, out.sample ? out.head.y + out.head.h + l.px(12) : out.plot.y);
        out.plot = {};   // the four cells of a slot take the whole width
    }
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
        if (!place.advanced) { if (spot.row == kStudioPartsRow) place.low = std::clamp(at.low + dx, 0, 3); }
        else if (spot.row == kStudioTabsRow) place.tab = std::clamp(at.tab + dx, 0, int(at.sheet.tabs.size()) - 1);
        else place.part = place_of(at.sheet, at.tab, std::clamp(at.part + dx, 0, int(at.sheet.parts[size_t(at.tab)].size()) - 1));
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
        go_first(s, sheet, place.tab, shown_part(sheet, place.tab, place.part), 0);
        return;
    }
    if (studio_sample_view(s)) return;   // one page
    // The pages of big knobs, then the four lower tabs.
    const int extra = extra_pages(s), n = extra + 5, page = s.studioSynthPage;
    const int now = studio_rack_page(page) ? extra + 3 : page <= extra ? std::clamp(place.top, 0, extra) : page == extra + 1 ? extra + 1 : page <= extra + 3 ? extra + 2 : extra + 4;
    const int next = (now + direction + n) % n;
    if (next <= extra) place.top = next; else place.low = next - extra - 1;
    go(s, next == extra + 3 ? kStudioRackPage : next, 3, 0);
}

void studio_sheet_part(AppState& s, int direction) {
    const StudioSheet sheet = studio_sheet(s);
    auto& place = s.studioPlace;
    const int tab = std::clamp(place.tab, 0, int(sheet.tabs.size()) - 1), n = int(sheet.parts[size_t(tab)].size());
    if (!place.advanced || !n) return;
    const int at = find_setting(sheet, s.studioSynthPage, s.studioRow);
    const int part = (shown_part(sheet, tab, place.part) + direction + n) % n;
    place.part = place_of(sheet, tab, part);
    if (at >= 0) go_first(s, sheet, tab, part, sheet.settings[size_t(at)].key);
}

void studio_sheet_advanced(AppState& s, bool on) {
    auto& place = s.studioPlace;
    if (place.advanced == on) return;
    place.advanced = on;
    if (!on) {
        s.studioSynthPage = studio_rack_page(place.backPage) ? place.backPage : std::clamp(place.backPage, 0, studio_synth_page_count(s) - 1);
        s.studioRow = place.backRow;
        if (studio_spot_at(s, studio_layout(s)) < 0) go(s, studio_sample_view(s) ? kStudioRackPage : std::clamp(place.top, 0, extra_pages(s)), 3, 0);   // another synth was chosen
        return;
    }
    place.backPage = s.studioSynthPage;
    place.backRow = s.studioRow;
    studio_sheet_show(s, s.studioSynthPage, s.studioRow);
}

void studio_sheet_show(AppState& s, int page, int row) {
    auto& place = s.studioPlace;
    const StudioSheet sheet = studio_sheet(s);
    int at = find_setting(sheet, page, row);
    if (at < 0) at = std::max(0, find_setting(sheet, place.top, 3));   // from the button: the page of big knobs it stands over
    place.tab = sheet.settings[size_t(at)].tab;
    place.part = place_of(sheet, place.tab, std::max(0, sheet.settings[size_t(at)].part));
    s.studioSynthPage = sheet.settings[size_t(at)].page;
    s.studioRow = sheet.settings[size_t(at)].row;
}

bool studio_sheet_toggle(const AppState& s, int& control, int& bit) {
    if (!studio_sheet_active(s) || !s.studioPlace.advanced || s.studioRow != kStudioPartsRow) return false;
    const StudioLayout at = studio_layout(s);
    const auto& parts = at.sheet.parts[size_t(at.tab)];
    if (at.part >= int(parts.size()) || parts[size_t(at.part)].onControl < 0) return false;
    control = parts[size_t(at.part)].onControl;
    bit = parts[size_t(at.part)].onBit;
    return true;
}

bool studio_pad_rect(const AppState& s, Rect& r) {
    if (!studio_sheet_active(s)) return false;
    const StudioLayout at = studio_layout(s);
    if (at.sample || (s.studioPlace.advanced ? at.tab != int(at.sheet.tabs.size()) - 1 : at.low != 3)) return false;
    r = at.plot;
    return true;
}

}  // namespace pt::ui
