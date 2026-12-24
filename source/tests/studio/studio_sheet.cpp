// The Studio's SYNTH page in the new look (specs/themes.md, "Moving around the Studio"): every setting of
// every synth is reached with the D-pad alone, R + LEFT / RIGHT goes round every tab, B + LEFT / RIGHT round
// every part with the cursor staying on its setting, and B alone goes back one step.
#include <cassert>
#include <iostream>
#include <memory>
#include <set>
#include <tuple>
#include <vector>

#include "songcore/project_io.h"
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "ui/layout.h"
#include "ui/std_filesystem.h"
#include "ui/studio.h"
#include "ui/studio_sheet.h"

using namespace pt::ui;

namespace {
struct Keys {
    AppState& s; songcore::SongcoreHost& host; AudioEngine& engine; FileSystem& fs; ButtonMods held;
    void down(Button b) { set(b, true); send(b, ButtonAction::PRESSED); }
    void up(Button b) { set(b, false); send(b, ButtonAction::RELEASED); }
    void tap(Button b) { down(b); up(b); }
    void with(Button hold, Button b) { down(hold); tap(b); up(hold); }
    void set(Button b, bool on) { if (b == Button::A) held.a = on; if (b == Button::B) held.b = on; if (b == Button::R_SHIFT) held.r = on; if (b == Button::L_SHIFT) held.l = on; }
    void send(Button b, ButtonAction action) { studio_button({b, action, held, false}, s, host, engine, fs); }
};
using Place = std::tuple<bool, int, int, int, int, int, int, bool>;
Place place_of(const AppState& s) {
    const auto& p = s.studioPlace;
    return {p.advanced, p.top, p.low, p.tab, p.part, s.studioSynthPage, s.studioRow, s.studioSynthCompare.focused};
}
void go_to(AppState& s, const Place& at) {
    auto& p = s.studioPlace;
    std::tie(p.advanced, p.top, p.low, p.tab, p.part, s.studioSynthPage, s.studioRow, s.studioSynthCompare.focused) = at;
}
std::string setting_under(const AppState& s) {
    const auto at = studio_layout(s);
    const int spot = studio_spot_at(s, at);
    return spot >= 0 && at.spots[size_t(spot)].setting >= 0 ? at.sheet.settings[size_t(at.spots[size_t(spot)].setting)].label : "";
}
void start(AppState& s, int model) {
    open_studio_synth(s, s.project->instruments[size_t(s.currentInstrument)]);
    s.studioModel = model;
    s.studioVariation = 0;
    const auto own = studio::preset_macros(studio::preset_code(model, 0));
    s.studioHarmonics = own[0]; s.studioTimbre = own[1]; s.studioMorph = own[2];
    s.studioSynthCustom = false;
    studio_sheet_open(s);
}
}  // namespace

int main(int argc, char** argv) {
    assert(argc == 2);
    StdFileSystem fs(argv[1]);
    auto engine = std::make_unique<AudioEngine>();
    engine->setDeviceSampleRate(48000);
    songcore::SongcoreHost host(engine.get(), 48000);
    assert(host.push_project(songcore::serialize_project(songcore::make_default_project())));
    AppState s;
    s.project = &host.edit_project();
    Keys key{s, host, *engine, fs, {}};
    int withParts = 0;

    for (int model = 0; model < studio::kMaxModels; ++model) {
        if (model >= 128 && !studio::folder_synth(model)) continue;
        start(s, model);
        if (!studio_sheet_active(s)) continue;   // Sample Granular keeps its own page
        const StudioSheet sheet = studio_sheet(s);
        std::set<std::pair<int, int>> all, simple, advanced;
        for (const auto& it : sheet.settings) assert(all.insert({it.page, it.row}).second);   // each once
        size_t controls = 0;
        for (int p = 0; p < studio_synth_page_count(s); ++p) controls += size_t(studio_synth_control_count(s, p));
        assert(all.size() == controls);

        // The D-pad alone, in both views.
        for (const bool full : {false, true}) {
            start(s, model);
            if (full) studio_sheet_advanced(s, true);
            std::set<Place> been{place_of(s)};
            std::vector<Place> next(been.begin(), been.end());
            std::set<int> rows;
            while (!next.empty()) {
                const Place from = next.back();
                next.pop_back();
                go_to(s, from);
                const auto at = studio_layout(s);
                const int spot = studio_spot_at(s, at);
                assert(spot >= 0);
                const auto& it = at.spots[size_t(spot)];
                if (it.page >= 0) (full ? advanced : simple).insert({it.page, it.row});
                rows.insert(it.row + (it.compare ? 1000 : 0));
                for (const Button b : {Button::DPAD_LEFT, Button::DPAD_RIGHT, Button::DPAD_UP, Button::DPAD_DOWN}) {
                    go_to(s, from);
                    s.studioPlace.x = 0;
                    studio_sheet_navigate(s, b);
                    if (been.insert(place_of(s)).second) next.push_back(place_of(s));
                }
            }
            for (const int row : {1, 2, kStudioTabsRow, kStudioAdvancedRow}) assert(rows.count(row));
            if (full) assert(advanced == all);
            else {
                assert(simple == all);
                for (const int row : {0, studio_synth_apply_row(s), studio_synth_apply_row(s) + 1000, kStudioPartsRow}) assert(rows.count(row));
                assert(rows.count(kStudioEngineRow) == (studio::multi_engine_of(model) ? 1u : 0u));
            }
        }

        // R + RIGHT goes round every tab, R + LEFT back.
        start(s, model);
        studio_sheet_advanced(s, true);
        std::set<int> tabs;
        for (size_t i = 0; i < sheet.tabs.size(); ++i) {
            tabs.insert(s.studioPlace.tab);
            key.with(Button::R_SHIFT, Button::DPAD_RIGHT);
            assert(studio_spot_at(s, studio_layout(s)) >= 0);
        }
        assert(tabs.size() == sheet.tabs.size() && s.studioPlace.tab == 0);
        key.with(Button::R_SHIFT, Button::DPAD_LEFT);
        assert(s.studioPlace.tab == int(sheet.tabs.size()) - 1);

        // B + RIGHT goes round every part, on the same setting; on a tab without parts nothing moves.
        key.with(Button::B, Button::DPAD_RIGHT);
        assert(s.studioPlace.advanced && s.studioTab == 0);
        if (sheet.partTab >= 0) {
            ++withParts;
            while (s.studioPlace.tab != sheet.partTab) key.with(Button::R_SHIFT, Button::DPAD_RIGHT);
            key.tap(Button::DPAD_DOWN);
            const std::string setting = setting_under(s);
            assert(!setting.empty());
            std::set<int> parts;
            for (size_t i = 0; i < sheet.parts.size(); ++i) {
                parts.insert(s.studioPlace.part);
                key.with(Button::B, Button::DPAD_RIGHT);
                assert(!setting_under(s).empty());
                if (sheet.parts.size() > 2) assert(setting_under(s) == setting);   // operators are alike; a modulator and a carrier need not be
            }
            assert(parts.size() == sheet.parts.size() && s.studioPlace.part == 0);
            key.with(Button::B, Button::DPAD_LEFT);
            assert(s.studioPlace.part == int(sheet.parts.size()) - 1 && s.studioOpen);
        }

        // The simple view goes round its pages too.
        start(s, model);
        const Place home = place_of(s);
        const int pages = studio_synth_page_count(s) - 1;   // AMP and its envelope are one tab
        for (int i = 0; i < pages; ++i) { key.with(Button::R_SHIFT, Button::DPAD_RIGHT); assert(studio_spot_at(s, studio_layout(s)) >= 0); }
        assert(s.studioSynthPage == std::get<5>(home) && s.studioRow == std::get<6>(home));
    }
    assert(withParts >= 3);

    // B alone goes back one step, to where the cursor was; with a direction it does not.
    start(s, 0);
    key.tap(Button::DPAD_RIGHT);
    const int page = s.studioSynthPage, row = s.studioRow;
    s.studioRow = kStudioAdvancedRow;
    key.tap(Button::A);
    assert(s.studioPlace.advanced);
    key.tap(Button::B);
    assert(!s.studioPlace.advanced && s.studioRow == kStudioAdvancedRow && s.studioOpen);
    s.studioSynthPage = page; s.studioRow = row;
    studio_sheet_advanced(s, true);
    assert(s.studioSynthPage == page && s.studioRow == row);   // on the same setting
    key.with(Button::R_SHIFT, Button::DPAD_RIGHT);
    key.tap(Button::B);
    assert(!s.studioPlace.advanced && s.studioSynthPage == page && s.studioRow == row);

    // A + D-pad edits, A + B gives the sound's own value back, whichever is pressed first.
    const int own = s.studioTimbre;
    for (const bool aFirst : {true, false}) {
        key.with(Button::A, Button::DPAD_UP);
        assert(s.studioTimbre != own && s.studioSynthCustom);
        const Button one = aFirst ? Button::A : Button::B, two = aFirst ? Button::B : Button::A;
        key.down(one); key.down(two); key.up(two); key.up(one);
        assert(s.studioTimbre == own && !s.studioSynthCustom && s.studioOpen);
    }

    // B + RIGHT in the simple view is the next Studio tab; the last B leaves the Studio.
    key.with(Button::B, Button::DPAD_RIGHT);
    assert(s.studioTab == 1 && s.studioOpen);
    key.with(Button::B, Button::DPAD_LEFT);
    assert(s.studioTab == 0);
    // Without the shoulder keys: LEFT / RIGHT on the names.
    s.studioRow = kStudioTabsRow;
    key.tap(Button::DPAD_RIGHT);
    assert(s.studioTab == 1);
    key.with(Button::B, Button::DPAD_LEFT);
    key.tap(Button::B);
    assert(!s.studioOpen);
    std::cout << "studio sheet: all passed, " << withParts << " synths with parts\n";
}
