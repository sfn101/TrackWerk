// ptui-style-check: the interface's one look (specs/ui-redesign.md). Draws every tracker screen and every
// dialog with a filled song, in 4:3 and 16:9. Portable, no assert.
// usage: ptui-style-check <demo song> [picture folder]
#include "songcore/project_io.h"
#include "ui/layout.h"
#include "ui/modules/instrument_editor.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace pt::ui;

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    if (ok) return;
    std::printf("FAIL  %s\n", what.c_str());
    ++failures;
}

void write_bmp(const std::filesystem::path& path, const Canvas& c) {
    const int w = DESIGN_W, h = DESIGN_H, stride = (w * 3 + 3) & ~3;
    std::vector<uint8_t> out(54 + static_cast<size_t>(stride) * h);
    const auto put = [&](size_t at, uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) out[at + i] = uint8_t(v >> (8 * i)); };
    out[0] = 'B'; out[1] = 'M';
    put(2, uint32_t(out.size()), 4); put(10, 54, 4); put(14, 40, 4);
    put(18, uint32_t(w), 4); put(22, uint32_t(h), 4); put(26, 1, 2); put(28, 24, 2);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const uint32_t p = c.pixels()[static_cast<size_t>(h - 1 - y) * w + x];
            put(54 + static_cast<size_t>(y) * stride + x * 3, p & 0xffffffu, 3);
        }
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
}

struct Shot {
    std::string name;
    std::function<void(AppState&)> set;
};

std::vector<Shot> shots() {
    std::vector<Shot> all;
    const auto screen = [&](const std::string& name, ScreenType which, std::function<void(AppState&)> more = {}) {
        all.push_back({name, [=](AppState& s) { s.currentScreen = which; if (more) more(s); }});
    };
    screen("song", ScreenType::SONG);
    screen("song-play", ScreenType::SONG, [](AppState& s) { s.isPlaying = true; });
    screen("chain", ScreenType::CHAIN);
    screen("phrase", ScreenType::PHRASE);
    screen("phrase-step", ScreenType::PHRASE, [](AppState& s) { s.phraseCursorColumn = 0; s.phraseCursorRow = 4; });
    for (int i : {0, 1, 2, 3, 6, 9})
        screen("instrument-" + std::to_string(i), ScreenType::INSTRUMENT, [i](AppState& s) { s.currentInstrument = i; });
    screen("instrument-none", ScreenType::INSTRUMENT, [](AppState& s) { s.currentInstrument = 120; });
    screen("instrument-soundfont", ScreenType::INSTRUMENT, [](AppState& s) {
        s.currentInstrument = 121;
        auto& ins = s.project->instruments[121];
        ins.instrumentType = songcore::InstrumentType::SOUNDFONT;
        ins.soundfontPath = std::string("bank.sf2");
        s.sfPresetName = "GRAND PIANO"; s.sfPresetCount = 128;
    });
    screen("table", ScreenType::TABLE);
    screen("groove", ScreenType::GROOVE);
    screen("scale", ScreenType::SCALE);
    screen("chord", ScreenType::CHORD);
    screen("pool", ScreenType::INST_POOL);
    screen("mods", ScreenType::MODS, [](AppState& s) {
        using songcore::ModType;
        auto& m = s.project->instruments[0].modSlots;
        m[0].type = ModType::AHD; m[1].type = ModType::ADSR; m[2].type = ModType::LFO; m[3].type = ModType::NONE;
        for (auto& x : m) x.dest = songcore::ModDest::VOLUME;
        s.currentInstrument = 0;
    });
    screen("mods-2", ScreenType::MODS, [](AppState& s) {
        s.project->instruments[0].modSlots[2].type = songcore::ModType::LFO;
        s.currentInstrument = 0; s.modCursorPair = 1;
    });
    screen("mixer", ScreenType::MIXER);
    screen("mixer-master", ScreenType::MIXER, [](AppState& s) { s.mixerCursorColumn = 8; s.mixerMasterRow = 3; });
    screen("effects", ScreenType::EFFECTS);
    screen("project", ScreenType::PROJECT);
    screen("project-low", ScreenType::PROJECT, [](AppState& s) { s.projectCursorRow = 8; });
    screen("settings", ScreenType::SETTINGS);
    screen("settings-low", ScreenType::SETTINGS, [](AppState& s) { s.settingsCursorRow = 14; });
    screen("midi", ScreenType::MIDI);
    screen("midi-map", ScreenType::MIDI_MAP);
    screen("perform", ScreenType::PERFORM);
    screen("visualizer", ScreenType::VISUALIZER);
    const auto over = [&](const char* name, std::function<void(AppState&)> more) { screen(name, ScreenType::PHRASE, more); };
    over("dialog-confirm", [](AppState& s) { s.confirm.open(ConfirmDialogState::Kind::NEW_PROJECT); });
    over("dialog-choice", [](AppState& s) { s.confirm.open(ConfirmDialogState::Kind::SAVE_EXISTS); });
    over("dialog-long", [](AppState& s) { s.confirm.open(ConfirmDialogState::Kind::SAVE_OVERWRITE, int(QwertyContext::INSTRUMENT_SAVE)); });
    over("dialog-m8", [](AppState& s) {
        s.confirm.open(ConfirmDialogState::Kind::M8_IMPORT);
        s.confirm.details = {"M8 SONG: NIGHT DRIVE", "128 PHRASES, 40 CHAINS", "2 INSTRUMENTS NOT SUPPORTED", "A: IMPORT  B: CANCEL"};
    });
    over("dialog-render", [](AppState& s) { s.renderDialog.isOpen = true; });
    over("dialog-rendering", [](AppState& s) { s.renderDialog.isOpen = true; s.renderDialog.cursorRow = 3; s.isRendering = true; s.renderProgress = .42f; });
    over("dialog-qwerty", [](AppState& s) { s.qwerty.isOpen = true; s.qwerty.text = "SUNSET DRIVE"; s.qwerty.textCursor = 12; });
    over("dialog-drivers", [](AppState& s) { s.audioDrivers.isOpen = true; s.audioDrivers.sync_outputs({"SYSTEM", "ASIO4ALL V2", "WASAPI EXCLUSIVE"}, 0); });
    over("dialog-fx", [](AppState& s) { s.fxHelper.isOpen = true; s.fxHelper.group = 1; });
    over("dialog-map", [](AppState& s) { s.mapPicker.isOpen = true; });
    over("dialog-instruments", [](AppState& s) { s.instrumentPicker.isOpen = true; s.instrumentPicker.count = 16; s.instrumentPicker.cursor = 3; });
    over("help-panel", [](AppState& s) { s.helpOpen = true; s.phraseCursorColumn = 4; });
    over("help-full", [](AppState& s) { s.helpFull = true; });
    over("send-editor", [](AppState& s) { s.sendEditor.isOpen = true; });
    over("eq", [](AppState& s) { s.eq.isOpen = true; });
    return all;
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) { std::puts("usage: ptui-style-check <demo song> [picture folder]"); return 2; }
    std::ifstream file(argv[1], std::ios::binary);
    const auto json = nlohmann::json::parse(file, nullptr, false);
    check(!json.is_discarded(), "the demo song parses");
    if (failures) return 1;
    auto song = songcore::parse_project(json);
    songcore::normalize_project(song);

    std::vector<float> wave(4096);
    for (size_t i = 0; i < wave.size(); ++i) wave[i] = .5f * std::sin(float(i) * .05f);

    for (bool wide : {false, true}) {
        set_design_width(wide);
        for (const Theme& theme : {theme_default(), theme_by_name("DAYLIGHT", VisualizerType::SCOPE)}) {
            for (const Shot& shot : shots()) {
                auto project = song;
                AppState s;
                s.project = &project;
                s.theme = theme;
                s.settings.keyBar = true;
                s.settings.firstBeatDone = true;
                s.caps.midi = s.caps.autosave = s.caps.appExit = true;
                s.appVersion = "1.4.0";
                s.waveform = wave.data();
                s.trackMask = 0xFF;
                s.masterPeaks[0] = .7f; s.masterPeaks[1] = .6f;
                s.masterMaximum[0] = .8f; s.masterMaximum[1] = .7f; s.limiterInputMaximum = .9f;
                for (int i = 0; i < 16; ++i) s.trackPeaks[i] = .1f + i * .05f;
                shot.set(s);
                auto canvas = std::make_unique<Canvas>();
                TrackerLayout layout;
                layout.draw(*canvas, s);
                if (argc > 2) {
                    const std::string name = shot.name + (wide ? "-wide-" : "-43-") + (theme.name == "DAYLIGHT" ? "light" : "dark") + ".bmp";
                    write_bmp(std::filesystem::path(argv[2]) / name, *canvas);
                }
            }
        }
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
