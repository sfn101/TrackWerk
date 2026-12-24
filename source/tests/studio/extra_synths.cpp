// ptextra-synths-check: EXTRA SYNTHS (specs/extra-synths.md).
//  1. the added list in settings.json: a missing or damaged file, unknown and out-of-range entries; the round trip;
//     the Synth Lab's add / remove keeps every other key and never overwrites a damaged file
//  2. the Studio's lists with and without added extras, and a slot that uses one not added
//  3. SETTINGS > EXTRA SYNTHS adds and removes
//  4. the folder extras play; D500 without its data file says so and stays silent
// usage: ptextra-synths-check [scratch folder]
#include "audio-engine.h"
#include "songcore/host.h"
#include "songcore/project_io.h"
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "ui/input_dispatcher.h"
#include "ui/layout.h"
#include "ui/settings_store.h"
#include "ui/std_filesystem.h"
#include "ui/studio.h"
#include "ui/studio_synth_picker.h"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>

using namespace pt::ui;

namespace {

void write(const std::string& path, const std::string& text) { std::ofstream(path, std::ios::binary) << text; }

int listed(int model) {   // in how many of the picker's purpose tabs
    int n = 0;
    const auto& groups = studio_synth_model_groups();
    for (int g = 2; g < studio_synth_model_group_count(); ++g) n += studio_synth_group_index(groups[g], model) >= 0;
    return n;
}

bool has_engine(int model) {
    for (int e : studio_synth_engines(8))
        if (e == model) return true;
    return false;
}

void settings(const std::string& root) {
    StdFileSystem fs(root);
    const std::string path = fs.settings_path();
    SettingsValues v;
    Theme theme;
    std::filesystem::remove(path);
    v.extraSynths = {167};
    load_settings(fs, v, theme);
    assert(v.extraSynths.empty() && !studio::added_extras().any() && read_extra_synths(fs).empty());

    write(path, "{ damaged");
    load_settings(fs, v, theme);
    assert(v.extraSynths.empty() && !write_extra_synth(fs, 167, true));
    std::string blob;
    assert(fs.read_file(path, blob) && blob == "{ damaged");

    write(path, "{\"extraSynths\": \"167\"}");
    load_settings(fs, v, theme);
    assert(v.extraSynths.empty());

    // Unknown, not extra (8), out of range, wrong type and doubled entries are left out, and saved without.
    write(path, "{\"extraSynths\": [167, 8, -1, 250, 99999999999, \"2\", 2.5, null, 2, 167], \"newKey\": 7}");
    load_settings(fs, v, theme);
    assert((v.extraSynths == std::vector<int>{2, 167}) && studio::added_extras().count() == 2);
    SettingsAutosave().flush(fs, v, theme);
    assert((read_extra_synths(fs) == std::vector<int>{2, 167}));

    assert(write_extra_synth(fs, 170, true) && write_extra_synth(fs, 2, false) && write_extra_synth(fs, 8, true));
    assert((read_extra_synths(fs) == std::vector<int>{167, 170}));
    assert(fs.read_file(path, blob) && blob.find("\"newKey\"") != std::string::npos);

    // The last one removed: the key goes, although the loaded file had it.
    load_settings(fs, v, theme);
    v.extraSynths.clear();
    SettingsAutosave().flush(fs, v, theme);
    assert(fs.read_file(path, blob) && blob.find("extraSynths") == std::string::npos);
    std::filesystem::remove(path);
    load_settings(fs, v, theme);
}

void lists(const std::string& root) {
    studio::set_added_extras({});
    for (int m : extra_synth_models()) {
        assert(!studio_synth_offered(m));
        assert(listed(m) == 0 && !has_engine(m));
    }
    assert(extra_synth_models().size() == 31);
    assert(!has_engine(2));
    studio::set_added_extras({2, 167});
    assert(has_engine(2) && !has_engine(3) && listed(167) == 1 && listed(170) == 0);
    assert(*studio::extra_mark(167) && !*studio::extra_mark(8));
    studio::set_added_extras({});
    assert(listed(167) == 0 && !has_engine(2));

    // A slot that uses one not added: the picker opens on it; on another synth it is gone.
    auto engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), 48000};
    AppState s;
    StdFileSystem fs(root);
    assert(host.push_project(songcore::serialize_project(songcore::make_default_project())));
    s.project = &host.edit_project();
    open_studio_synth(s, host.project().instruments[static_cast<size_t>(s.currentInstrument)]);
    s.studioRow = 1;
    s.studioModel = 167;
    assert(studio_synth_open_picker_for_row(s, host));
    assert(listed(167) == 1);
    const auto& group = studio_synth_model_groups()[s.studioSynthPicker.group];
    assert(studio_synth_group_model(group, s.studioSynthPicker.item) == 167);
    studio_synth_close_picker(s);
    s.studioModel = 2;
    assert(studio_synth_engines(2).size() == studio_synth_engines(8).size() + 1);   // the slot's own engine too
    s.studioModel = 120;
    assert(studio_synth_open_picker_for_row(s, host));
    assert(listed(167) == 0);
    studio_synth_close_picker(s);

    // SETTINGS > EXTRA SYNTHS: A adds, A again removes, B closes; the list draws.
    s.extraSynths = ExtraSynthsState{true, 0};
    InputDispatcher d(s, host, fs);
    const int first = extra_synth_models().front();
    d.on_button_a();
    assert((s.settings.extraSynths == std::vector<int>{first}) && studio_synth_offered(first));
    Canvas canvas;
    TrackerLayout layout;
    layout.draw(canvas, s);
    d.on_button_a();
    assert(s.settings.extraSynths.empty() && !studio_synth_offered(first));
    d.on_button_b();
    assert(!s.extraSynths.isOpen);
}

float peak(int model) {
    studio::Synth x;
    const int code = studio::preset_code(model, 0);
    x.start(code);
    x.update(code, studio::default_synth_params());
    float top = 0.f;
    for (int i = 0; i < 48000; ++i) {
        const float y = x.next(220.f, 48000.f);
        assert(std::isfinite(y));
        top = std::max(top, std::fabs(y));
    }
    return top;
}

void folder_extras(const std::string& root) {
    studio::set_data_root(root);   // no data files here
    for (int m : {133, 135, 144, 167, 170}) {
        assert(studio::folder_synth(m));
        if (!(peak(m) > 0.f)) { std::printf("model %d (%s) is silent\n", m, studio::model_name(m)); assert(false); }
    }
    assert(studio::folder_missing(172));
    assert(peak(172) == 0.f);
}

}  // namespace

int main(int argc, char** argv) {
    const std::filesystem::path root = argc > 1 ? std::filesystem::path(argv[1])
                                                : std::filesystem::temp_directory_path() / "ptextra-synths-check";
    std::filesystem::create_directories(root);
    settings(root.string());
    lists(root.string());
    folder_extras(root.string());
    std::printf("ptextra-synths-check: ok\n");
}
