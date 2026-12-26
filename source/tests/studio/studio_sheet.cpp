// The Studio's SYNTH page in the new look (specs/themes.md, "Moving around the Studio"): every setting of
// every synth is reached with the D-pad alone, R + LEFT / RIGHT goes round every tab, B + LEFT / RIGHT round
// every part with the cursor staying on its setting, and B alone goes back one step.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <tuple>
#include <vector>

#include "songcore/project_io.h"
#include "studio/synth_controls.h"
#include "studio/big_synth.h"
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "ui/layout.h"
#include "ui/std_filesystem.h"
#include "ui/studio.h"
#include "ui/studio_sheet.h"
#include "ui/studio_rack.h"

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
bool filledRack = false;   // the walks below meet every kind of rack slot
fxrack::Settings some_rack() {
    fxrack::Settings rack;
    rack[0] = fxrack::default_slot(fxrack::DISTORTION);
    rack[1] = fxrack::default_slot(fxrack::DELAY);
    rack[2] = fxrack::default_slot(fxrack::REVERB);
    return rack;   // the last one is empty
}
void start(AppState& s, int model) {
    open_studio_synth(s, s.project->instruments[size_t(s.currentInstrument)]);
    s.studioModel = model;
    s.studioVariation = 0;
    const auto own = studio::preset_macros(studio::preset_code(model, 0));
    s.studioHarmonics = own[0]; s.studioTimbre = own[1]; s.studioMorph = own[2];
    s.studioSynthCustom = false;
    if (filledRack) s.studioDraft.rack = some_rack();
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
    int withParts = 0, bigs = 0, wrong = 0;

    filledRack = true;
    for (int model = 0; model < studio::kMaxModels; ++model) {
        if (model >= 128 && !studio::folder_synth(model)) continue;
        start(s, model);
        if (!studio_sheet_active(s)) continue;   // Sample Granular keeps its own page
        const StudioSheet sheet = studio_sheet(s);
        std::set<std::pair<int, int>> all, simple, advanced;
        for (const auto& it : sheet.settings) assert(all.insert({it.page, it.row}).second);   // each once
        std::set<std::pair<int, int>> classic;   // the simple view's pages
        for (int p = 0; p < studio_synth_page_count(s); ++p)
            for (int i = 0; i < studio_synth_control_count(s, p); ++i) classic.insert({p, 3 + i});
        auto every = classic;
        for (int n = 0; n < fxrack::kSlots; ++n)
            for (int i = 0; i < rack_row_count(s.studioDraft.rack, n); ++i) {
                every.insert({kStudioRackPage + n, 3 + i});
                if (i < kStudioRackSimpleRows) classic.insert({kStudioRackPage + n, 3 + i});
            }
        if (const auto* big = studio::big_synth(model)) {
            // Every control of the synth once: a setting on a tab, or A on a part's name.
            std::vector<int> times(size_t(big->controlCount));
            for (const auto& it : sheet.settings)
                if (const int at = studio_synth_big_control(s, it.row - 3, it.page); at >= 0) ++times[size_t(at)];
            std::set<int> onNames;
            for (const auto& list : sheet.parts) for (const auto& part : list) if (part.onControl >= 0 && part.onControl < kStudioRackControl) onNames.insert(part.onControl);
            for (const int at : onNames) ++times[size_t(at)];
            for (int i = 0; i < big->controlCount; ++i)
                if (times[size_t(i)] != 1) { std::cerr << big->controls[i].group << " / " << big->controls[i].name << " of model " << model << " is shown " << times[size_t(i)] << " times\n"; ++wrong; }
            ++bigs;
        } else {
            // The hidden knobs too, on their own pages: every control of the synth once.
            const int first = studio_synth_page_count(s), hidden = studio::synth_control_count(model) - studio::synth_param_count(model);
            for (int i = 0; i < hidden; ++i) {
                every.insert({first + i / 3, 3 + i % 3});
                // One step up or down lands in the control's own slot, and in no other.
                const int at = studio::synth_param_count(model) + i, slot = studio::synth_control(model, at).slot;
                const auto was = s.studioDraft.studioSynthParams;
                s.studioSynthPage = first + i / 3;
                s.studioRow = 3 + i % 3;
                assert(studio_synth_control_label(s, i % 3, s.studioSynthPage) == studio::synth_control(model, at).name);
                studio_synth_edit(s, host, *engine, s.studioRow, 1, false, &fs);
                if (s.studioDraft.studioSynthParams == was) studio_synth_edit(s, host, *engine, s.studioRow, -1, false, &fs);
                auto now = s.studioDraft.studioSynthParams;
                assert(now[size_t(slot)] != was[size_t(slot)]);
                now[size_t(slot)] = was[size_t(slot)];
                assert(now == was);
                s.studioDraft.studioSynthParams = was;
            }
            s.studioRow = s.studioSynthPage = 0;
            s.studioMessage.clear();
            assert(all == every);
        }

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
                assert(simple == classic);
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
        bool any = false;
        for (int tab = 0; tab < int(sheet.tabs.size()); ++tab) {
            const auto& own = sheet.parts[size_t(tab)];
            if (own.empty()) continue;
            if (sheet.tabs[size_t(tab)] != "Rack") { withParts += !any; any = true; }
            while (s.studioPlace.part) key.with(Button::B, Button::DPAD_RIGHT);
            while (s.studioPlace.tab != tab) key.with(Button::R_SHIFT, Button::DPAD_RIGHT);
            key.tap(Button::DPAD_DOWN);
            const std::string setting = setting_under(s);
            assert(!setting.empty());
            std::set<int> parts;
            for (size_t i = 0; i < own.size(); ++i) {
                parts.insert(studio_layout(s).part);
                key.with(Button::B, Button::DPAD_RIGHT);
                assert(!setting_under(s).empty());
                if (own.size() > 2 && sheet.tabs[size_t(tab)] != "Rack" && setting_under(s) != setting) {
                    std::cerr << "model " << model << ", " << sheet.tabs[size_t(tab)] << " " << i << ": " << setting << " became " << setting_under(s) << "\n";
                    ++wrong;
                }   // operators are alike; a modulator and a carrier need not be
            }
            assert(parts.size() == own.size() && s.studioPlace.part == 0);
            key.with(Button::B, Button::DPAD_LEFT);
            assert(studio_layout(s).part == int(own.size()) - 1 && s.studioOpen);
        }

        // The simple view goes round its pages too.
        start(s, model);
        const Place home = place_of(s);
        const int pages = studio_synth_page_count(s);   // AMP and its envelope are one tab, and the rack is one
        for (int i = 0; i < pages; ++i) { key.with(Button::R_SHIFT, Button::DPAD_RIGHT); assert(studio_spot_at(s, studio_layout(s)) >= 0); }
        assert(s.studioSynthPage == std::get<5>(home) && s.studioRow == std::get<6>(home));
    }
    std::cerr << withParts << " synths with parts, " << bigs << " big ones\n";
    assert(withParts >= 7 && bigs == 7 && !wrong);

    filledRack = false;

    // DX7 in a slot: an edit past the 48 slots is heard, A on a name silences an operator, and nothing of it
    // stays behind after a reset, A/B or another preset.
    start(s, 129);
    studio_synth_apply(s, host, *engine);
    if (!studio_synth_live(s)) studio_synth_apply(s, host, *engine);
    assert(studio_synth_live(s));
    const auto saved = [&] { return host.project().instruments[size_t(s.currentInstrument)].studioSynthExt; };
    const auto unset = [&] { const auto ext = saved(); return std::all_of(ext.begin(), ext.end(), [](uint8_t b) { return b == studio::kExtUnset; }); };
    const auto loudness = [&] {
        static float block[1024];
        studio_synth_audition(s, host, false);
        for (int i = 0; i < 200; ++i) engine->processLiveBlock(block, 512, 2, 48000);
        studio_synth_audition(s, host, true);
        double sum = 0;
        for (int i = 0; i < 40; ++i) { host.poll(); engine->processLiveBlock(block, 512, 2, 48000); for (const float v : block) sum += double(v) * v; }
        studio_synth_audition(s, host, false);
        return sum;
    };
    const double full = loudness();
    assert(full > 1e-3);
    studio_sheet_advanced(s, true);
    while (studio_sheet(s).tabs[size_t(s.studioPlace.tab)] != "Ops") key.with(Button::R_SHIFT, Button::DPAD_RIGHT);
    s.studioRow = kStudioPartsRow;
    for (int i = 0; i < 6; ++i) { key.tap(Button::A); if (i < 5) key.tap(Button::DPAD_RIGHT); }
    for (const auto& part : studio_sheet(s).parts[size_t(s.studioPlace.tab)]) assert(!part.on);
    assert(!unset() && loudness() < full * 1e-4);
    for (int i = 0; i < 6; ++i) { key.tap(Button::A); if (i < 5) key.tap(Button::DPAD_LEFT); }
    assert(loudness() > full * .5);
    start(s, 129);   // reopened from the slot below, so the draft is the slot's
    open_studio_synth(s, host.project().instruments[size_t(s.currentInstrument)]);
    s.studioSynthCompare.focused = true;
    studio_synth_compare(s, host, *engine);   // A: as it is
    const auto before = saved();
    s.studioSynthCompare.focused = false;
    studio_sheet_advanced(s, true);
    while (studio_sheet(s).tabs[size_t(s.studioPlace.tab)] != "Ops") key.with(Button::R_SHIFT, Button::DPAD_RIGHT);
    s.studioRow = kStudioPartsRow;
    key.tap(Button::DPAD_DOWN);
    while (setting_under(s) != "Rate 1") key.tap(Button::DPAD_RIGHT);
    const int rate = studio_synth_big_control(s, s.studioRow - 3), was = studio_synth_big_value(s, rate);
    key.with(Button::A, was > 50 ? Button::DPAD_LEFT : Button::DPAD_RIGHT);
    assert(std::abs(studio_synth_big_value(s, rate) - was) == 1 && saved() != before);
    key.down(Button::A); key.down(Button::B); key.up(Button::B); key.up(Button::A);   // A + B: the sound's own
    assert(studio_synth_big_value(s, rate) == was);
    key.with(Button::A, was > 50 ? Button::DPAD_LEFT : Button::DPAD_RIGHT);
    s.studioSynthCompare.focused = true;
    studio_synth_compare(s, host, *engine);   // back to A
    assert(saved() == before && studio_synth_big_value(s, rate) == was);
    studio_synth_compare(s, host, *engine);   // B again
    assert(std::abs(studio_synth_big_value(s, rate) - was) == 1);
    s.studioSynthCompare = {};
    studio_synth_edit(s, host, *engine, 2, 1, false, &fs);   // the next preset
    assert(unset());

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

    // A sample's rack, by keys alone: every setting reached, an effect picked, its knobs opened, moved to the next
    // slot, switched off and emptied; then a synth is chosen for the slot.
    s.currentInstrument = 5;
    auto& ins = s.project->instruments[5];
    ins.instrumentType = songcore::InstrumentType::SAMPLER;
    ins.sampleFilePath = "Samples/BREAK.wav";
    open_studio_synth(s, ins);
    assert(studio_sample_view(s) && s.studioSynthPage == kStudioRackPage && s.studioRow == 3);
    const auto change = [&](Button b) { key.with(Button::A, b); };
    change(Button::DPAD_RIGHT);
    assert(ins.rack[0] == fxrack::default_slot(fxrack::DISTORTION) && !s.studioPlace.advanced);
    key.tap(Button::DPAD_RIGHT); key.tap(Button::DPAD_RIGHT); key.tap(Button::DPAD_RIGHT);
    assert(s.studioRow == 6);
    const int drive = ins.rack[0].knob[0];
    change(Button::DPAD_RIGHT);
    assert(ins.rack[0].knob[0] == drive + 1);
    key.tap(Button::A);   // the slot opens on the same knob
    assert(s.studioPlace.advanced && s.studioSynthPage == kStudioRackPage && s.studioRow == 6);
    const int place = 3 + rack_row_count(ins.rack, 0) - 1;
    for (int i = 0; i < 20 && s.studioRow != place; ++i) key.tap(i % 2 ? Button::DPAD_RIGHT : Button::DPAD_DOWN);
    if (s.studioRow != place) studio_sheet_show(s, kStudioRackPage, place);
    change(Button::DPAD_RIGHT);
    assert(ins.rack[0].effect == fxrack::NONE && ins.rack[1].effect == fxrack::DISTORTION);
    assert(s.studioSynthPage == kStudioRackPage + 1 && setting_under(s) == "Place");
    s.studioRow = kStudioPartsRow;
    key.tap(Button::A);
    assert(!ins.rack[1].on);
    key.tap(Button::B);
    assert(!s.studioPlace.advanced && s.studioOpen && studio_sample_view(s));
    s.studioSynthPage = kStudioRackPage + 1;
    s.studioRow = 3;
    studio_synth_reset(s, host, *engine);
    assert(ins.rack == fxrack::Settings{});
    // A granular slot: its own pages, then the rack, then round.
    ins.granularEnabled = true;
    open_studio_synth(s, ins);
    assert(s.sampleGranular.open && !studio_sample_view(s));
    key.with(Button::R_SHIFT, Button::DPAD_LEFT);
    assert(!s.sampleGranular.open && studio_sample_view(s) && s.studioSynthPage == kStudioRackPage);
    key.with(Button::R_SHIFT, Button::DPAD_RIGHT);
    assert(s.sampleGranular.open && s.studioSynthPage == 0);
    ins.granularEnabled = false;
    open_studio_synth(s, ins);
    s.studioRow = 1;
    change(Button::DPAD_RIGHT);
    assert(!studio_sample_view(s) && !s.studioLiveBound && s.studioSynthPage == 0 && ins.sampleFilePath == "Samples/BREAK.wav");
    std::cout << "studio sheet: all passed, " << withParts << " synths with parts\n";
}
