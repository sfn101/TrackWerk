// ptengine-picker-check: the multi-engine synths and the Studio's engine row (specs/app-engine-picker.md).
//  1. every model is in exactly one place: one multi-engine synth, or one purpose group (an extra synth of its own: none
//     that the app offers); each table is grouped by type, and its home engine is offered
//  2. picking a multi-engine synth loads its home engine; the synth in use keeps its engine
//  3. the engine row steps through the offered engines and stops at the ends; its list picks one; both load the
//     engine's first preset; the engine survives save and load
//  4. the cursor reaches the row with the D-pad, on multi-engine synths only
// usage: ptengine-picker-check [folder for pictures]
#include "audio-engine.h"
#include "songcore/host.h"
#include "songcore/project_io.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "ui/theme_dx.h"
#include "ui/layout.h"
#include "ui/std_filesystem.h"
#include "ui/studio.h"
#include "ui/studio_synth_picker.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>

using namespace pt::ui;

namespace {

const char* gShots = nullptr;
void shot(const char* name, AppState& s) {
    if (!gShots) return;
    Canvas c;
    TrackerLayout layout;
    layout.draw(c, s);
    std::ofstream f(std::string(gShots) + "/" + name + ".ppm", std::ios::binary);
    f << "P6\n640 480\n255\n";
    for (int i = 0; i < 640 * 480; ++i) {
        const auto p = c.pixels()[i];
        const char rgb[] = {static_cast<char>(p >> 16), static_cast<char>(p >> 8), static_cast<char>(p)};
        f.write(rgb, 3);
    }
}

void places() {
    int wrong = 0;
    auto place = [&](int m) {
        int tables = 0, tabs = 0;
        for (const auto& synth : studio::kMultiEngineSynths)
            for (const auto& e : synth) tables += e.model == m;
        const auto& groups = studio_synth_model_groups();
        for (int g = 2; g < studio_synth_model_group_count(); ++g) tabs += studio_synth_group_index(groups[g], m) >= 0;
        const int expected = studio_synth_offered(m) || tables ? 1 : 0;
        if (tables + tabs == expected) return;
        ++wrong;
        std::printf("model %d (%s): in %d multi-engine tables and %d purpose groups\n", m, studio::model_name(m), tables, tabs);
    };
    for (int m = 0; m < studio::model_count(); ++m) place(m);
    for (int i = 0; i < studio::folder_built_count(); ++i) place(studio::folder_built_model(i));
    // The families' numbers run from 0 to the last spectral engine: one left out of its table would show as a synth of
    // its own.
    for (int m = 0; m < studio::kSpectralFirstModel + studio::kSpectralModelCount; ++m)
        if (!studio::multi_engine_of(m)) { ++wrong; std::printf("engine %d (%s) is in no table\n", m, studio::model_name(m)); }
    for (const auto& synth : studio::kMultiEngineSynths) {
        if (!studio_synth_offered(synth.home) || studio::multi_engine_of(synth.home) != &synth) {
            ++wrong;
            std::printf("%s: its home engine %d is not offered\n", synth.name, synth.home);
        }
        for (int i = 1; i < synth.count; ++i) {
            const auto &a = synth.engines[i - 1], &b = synth.engines[i];
            const int ga = studio::synth_group(a.model), gb = studio::synth_group(b.model);
            if (ga < gb || (ga == gb && a.cpu <= b.cpu)) continue;
            ++wrong;
            std::printf("%s: %s is out of order (run synthlab --cpu-table)\n", synth.name, studio::model_name(b.model));
        }
    }
    assert(!wrong);
}

struct Rig {
    std::unique_ptr<AudioEngine> engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), 48000};
    AppState s;
    StdFileSystem fs{"."};
    ButtonMods held;
    Rig() {
        assert(host.push_project(songcore::serialize_project(songcore::make_default_project())));
        s.settings.look = LOOK_OLD;
        s.project = &host.edit_project();
        open();
        s.studioModel = 120;   // a synth of its own: picking a multi-engine synth is then a change
    }
    void open() { open_studio_synth(s, host.project().instruments[static_cast<size_t>(s.currentInstrument)]); }
    void send(Button b, ButtonAction a) { studio_button({b, a, held}, s, host, *engine, fs); }
    void tap(Button b) { send(b, ButtonAction::PRESSED); send(b, ButtonAction::RELEASED); }
    void a() { held.a = true; send(Button::A, ButtonAction::PRESSED); held.a = false; send(Button::A, ButtonAction::RELEASED); }
    void a_with(Button b) {
        held.a = true;
        send(Button::A, ButtonAction::PRESSED);
        tap(b);
        held.a = false;
        send(Button::A, ButtonAction::RELEASED);
    }
    StudioSynthPickerState& picker() { return s.studioSynthPicker; }
    // A on SYNTH MODEL, to the MULTI-ENGINE tab and the synth at `item`, A; the preset picker that follows is closed.
    void pick_synth(int item) {
        s.studioRow = 1;
        a();
        assert(picker().mode == StudioSynthPickerMode::Model);
        while (picker().group > 1) tap(Button::DPAD_LEFT);
        while (picker().group < 1) tap(Button::DPAD_RIGHT);
        while (picker().item > item) tap(Button::DPAD_UP);
        while (picker().item < item) tap(Button::DPAD_DOWN);
        if (item == 1) shot("model-picker", s);
        a();
        assert(picker().mode == StudioSynthPickerMode::Preset);
        tap(Button::B);
        assert(!studio_synth_picker_open(s));
    }
};

void picking() {
    Rig r;
    auto& s = r.s;
    int n = 0;
    for (const auto& synth : studio::kMultiEngineSynths) {
        r.pick_synth(n++);
        assert(s.studioModel == synth.home);
        // Every offered engine by steps, both ways, stopping at the ends.
        const auto engines = studio_synth_engines(s.studioModel);
        assert(!engines.empty());
        s.studioRow = kStudioEngineRow;
        shot((std::string("page-") + synth.name).c_str(), s);
        for (int i = 0; i < synth.count; ++i) r.a_with(Button::DPAD_LEFT);
        assert(s.studioModel == engines.front());
        for (const int e : engines) {
            assert(s.studioModel == e && s.studioRow == kStudioEngineRow);
            if (e != synth.home) assert(s.studioVariation == 0 && !s.studioSynthCustom);
            s.studioVariation = 5;
            r.a_with(Button::DPAD_RIGHT);
        }
        assert(s.studioModel == engines.back() && s.studioVariation == 5);   // the end: nothing changes
        // Its list: opens on the engine in use, picks the first; picking the synth again keeps that engine.
        r.a();
        assert(r.picker().mode == StudioSynthPickerMode::Engine && r.picker().item == static_cast<int>(engines.size()) - 1);
        for (size_t i = 0; i < engines.size(); ++i) r.tap(Button::DPAD_UP);
        shot((std::string("list-") + synth.name).c_str(), s);
        r.a();
        assert(!studio_synth_picker_open(s) && s.studioRow == kStudioEngineRow);
        assert(s.studioModel == engines.front() && s.studioVariation == (engines.size() > 1 ? 0 : 5));
        r.pick_synth(n - 1);
        assert(s.studioModel == engines.front());
    }

    // An engine with its sound, applied: the song keeps the engine's own number, and Studio reopens on it.
    r.pick_synth(0);
    s.studioRow = kStudioEngineRow;
    r.a_with(Button::DPAD_RIGHT);
    const int engine = s.studioModel;
    s.studioRow = studio_synth_apply_row(s);
    r.a();
    assert(studio_synth_live(s));
    const std::string song = songcore::serialize_project(r.host.project());
    Rig again;
    assert(again.host.push_project(song));
    again.s.project = &again.host.edit_project();
    again.open();
    assert(again.s.studioModel == engine && studio_synth_live(again.s));

    // A song's extra engine still belongs to its synth, and the row steps back to the offered ones.
    s.studioModel = 2;   // an extra DX bank of PLAITS
    assert(!studio_synth_offered(2) && studio_synth_model_group(2) == 1);
    s.studioRow = kStudioEngineRow;
    r.a_with(Button::DPAD_LEFT);
    assert(studio_synth_offered(s.studioModel) && studio::multi_engine_of(s.studioModel)->home == 8);
}

void cursor() {
    Rig r;
    auto& s = r.s;
    r.pick_synth(0);
    s.studioRow = 1;
    r.tap(Button::DPAD_DOWN);
    assert(s.studioRow == kStudioEngineRow && studio_label(s, s.studioRow) == "ENGINE");
    r.tap(Button::DPAD_DOWN);
    assert(s.studioRow == 2);
    r.tap(Button::DPAD_UP);
    assert(s.studioRow == kStudioEngineRow);
    r.tap(Button::DPAD_LEFT);
    assert(s.studioRow == 0);
    r.tap(Button::DPAD_RIGHT);
    assert(s.studioRow == 1);
    // A + Left / Right on SYNTH MODEL: a multi-engine synth is one step, and a synth of its own has no engine row.
    for (const auto& synth : studio::kMultiEngineSynths) {
        assert(s.studioModel == synth.home);
        r.a_with(Button::DPAD_RIGHT);
    }
    assert(!studio::multi_engine_of(s.studioModel));
    s.studioRow = 1;
    shot("page-own", s);
    r.tap(Button::DPAD_DOWN);
    assert(s.studioRow == 2);
    r.tap(Button::DPAD_UP);
    assert(s.studioRow == 1);
    // The row does not outlive its synth: another slot with a synth of its own puts the cursor on SYNTH MODEL.
    r.pick_synth(0);
    s.studioRow = kStudioEngineRow;
    s.studioModel = 0;
    s.currentInstrument = 1;
    s.project->instruments[1].instrumentType = songcore::InstrumentType::SAMPLER;
    s.project->instruments[1].sampleId = 1;
    s.project->instruments[1].sampleFilePath = studio::uri(studio::preset_code(120, 0));
    studio_synth_sync_target(s);
    assert(!studio::multi_engine_of(s.studioModel) && s.studioRow == 1);
}

}  // namespace

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IONBF, 0);   // what is wrong still shows after the assert
    if (argc > 1) gShots = argv[1];
    places();
    picking();
    cursor();
    std::puts("ptengine-picker-check: ok");
}
