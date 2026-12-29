// ptui-style-check: the interface's one look (specs/ui-redesign.md). Draws every tracker screen and every
// dialog with a filled song, in 4:3 and 16:9. Portable, no assert.
// usage: ptui-style-check <demo song> [picture folder] [only screens, "" = all] [theme number, 0 = LINE] [size 1-3]
#include "songcore/project_io.h"
#include "ui/fx_helper.h"
#include "ui/key_bar.h"
#include "ui/layout.h"
#include "ui/look_dx.h"
#include "studio/folder_synth.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "ui/studio.h"
#include "ui/sample_granular_ui.h"
#include "ui/studio_sheet.h"
#include "ui/studio_rack.h"
#include "ui/style.h"
#include "ui/scene_layout.h"
#include "ui/modules/instrument_editor.h"
#include "ui/mixer_cell_layout.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace pt::ui;

namespace {
int failures = 0;
struct NoSources : SourceBackend {
    bool command(const std::string&, const std::string&) override { return true; }
    std::string state_json() override { return {}; }
};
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

constexpr int kPlainSynth = 166, kPartSynth = 132;   // synths/registry.txt: pico_ob, ym2612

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
    screen("instrument-external", ScreenType::INSTRUMENT, [](AppState& s) {
        s.currentInstrument = 122;
        auto& ins = s.project->instruments[122];
        ins.instrumentType = songcore::InstrumentType::EXTERNAL;
        ins.name = "BASS STATION";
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
    screen("mixer", ScreenType::MIXER, [](AppState& s) { s.loudness = {-23.4f, -14.6f, -0.4f}; });   // the widest readings, TP red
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
    over("send-track-rack", [](AppState& s) { s.trackRack.isOpen = true; });
    over("eq", [](AppState& s) { s.eq.isOpen = true; });
    // The Studio's SYNTH page of the new look: name, model, simple or not, the top page and lower tab, or the tab.
    const auto synth = [&](const char* name, int model, bool advanced, int page, int low, bool held = false, bool sample = false) {
        screen(name, ScreenType::PHRASE, [=](AppState& s) {
            s.currentInstrument = 3;
            auto& ins = s.project->instruments[3];
            fxrack::Settings rack;
            for (const int e : {fxrack::COMPRESSOR, fxrack::DELAY, fxrack::REVERB}) rack[size_t(e == fxrack::DELAY ? 1 : e == fxrack::REVERB ? 2 : 0)] = fxrack::default_slot(e);
            if (sample) {
                ins.instrumentType = songcore::InstrumentType::SAMPLER;
                ins.sampleFilePath = "Samples/BREAK.wav";
                ins.name = "Amen break 170";
                ins.rack = rack;
            }
            open_studio_synth(s, ins);
            if (sample) {
                if (advanced) { studio_sheet_advanced(s, true); studio_sheet_show(s, kStudioRackPage + page, 4); }
                return;
            }
            s.studioDraft.rack = rack;
            s.studioModel = model;
            if (model < 0) {   // the synth with the most settings
                int most = 0, found = 0;
                for (int i = 0; i < studio::kMaxModels; ++i) {
                    if (i >= 128 && !studio::folder_synth(i)) continue;
                    s.studioModel = i;
                    if (const int n = int(studio_sheet(s).settings.size()); n > most) most = n, found = i;
                }
                s.studioModel = found;
            }
            s.studioHarmonics = 70; s.studioTimbre = 160; s.studioMorph = 45;
            s.studioPlace.low = low;
            if (advanced) studio_sheet_advanced(s, true);
            if (advanced && studio_rack_page(page)) studio_sheet_show(s, page, 3);
            else for (int i = 0; i < page; ++i) studio_sheet_page(s, 1);
            if (held) { s.studioHeld = ~0u; s.studioHeldAt.fill(0xA1); s.studioRackHeld = 15; s.studioRackHeldAt.fill(0xA1); }
        });
    };
    synth("studio-simple", kPlainSynth, false, 0, 1);
    synth("studio-simple-filter", kPlainSynth, false, 1, 0);
    synth("studio-simple-pad", kPlainSynth, false, 0, 3);
    synth("studio-simple-frog", studio::kFrogVoiceModel, false, 0, 3);
    // The effects rack, of a synth and of a sample.
    synth("studio-simple-rack", kPlainSynth, false, 0, 2);
    synth("studio-simple-rack-held", kPlainSynth, false, 0, 2, true);
    synth("studio-advanced-rack", kPlainSynth, true, kStudioRackPage, 0);
    synth("studio-sample-rack", 0, false, 0, 0, false, true);
    synth("studio-sample-rack-slot", 0, true, 1, 0, false, true);
    synth("studio-advanced", kPlainSynth, true, 1, 0);
    synth("studio-advanced-macros", kPlainSynth, true, 0, 0);
    synth("studio-advanced-long", -1, true, 1, 0);
    // Every setting held by a phrase command.
    synth("studio-simple-held", kPlainSynth, false, 0, 1, true);
    synth("studio-advanced-held", kPlainSynth, true, 1, 0, true);
    synth("studio-simple-engine", 25, false, 0, 1);
    synth("studio-advanced-parts", kPartSynth, true, 2, 0);
    // The big synths' own tabs (studio/big_synth.h): DX7's operators, D500's partials and tones.
    synth("studio-big-dx7-ops", 129, true, 2, 0);
    synth("studio-big-dx7-voice", 129, true, 1, 0);
    synth("studio-big-d500-tone", 172, true, 2, 0);
    synth("studio-big-d500-filter", 172, true, 5, 0);
    // What a chord command does on a synth: its root only, or in place of the synth's own chord.
    const auto found_synth = [](const char* name) {
        for (int i = 0; i < studio::kMaxModels; ++i)
            if ((i < 128 || studio::folder_synth(i)) && std::string(studio::model_name(i)) == name) return std::pair{i, studio::preset_code(i, 0)};
        std::printf("no synth %s\n", name);
        std::exit(2);
    };
    for (const auto& [shot, model] : {std::pair{"mono", "ACID BOX"}, std::pair{"own", "P CHORD"}}) {
        const auto found = found_synth(model);
        synth(shot == std::string("mono") ? "studio-simple-chord-mono" : "studio-simple-chord-own", found.first, false, 0, 1);
        synth(shot == std::string("mono") ? "studio-advanced-chord-mono" : "studio-advanced-chord-own", found.first, true, 1, 0);
        screen(std::string("instrument-chord-") + shot, ScreenType::INSTRUMENT, [code = found.second](AppState& s) {
            s.currentInstrument = 3;
            s.project->instruments[3].sampleFilePath = studio::uri(code);
        });
    }
    over("dialog-poly", [](AppState& s) { s.confirm.open(ConfirmDialogState::Kind::NEED_POLY); });
    return all;
}

// ── What every frame must hold (specs/ui-redesign.md, Tests) ─────────────────────────────────────
float luminance(Argb c) {
    const auto part = [&](int shift) {
        const float v = float(c >> shift & 0xFF) / 255.f;
        return v <= .03928f ? v / 12.92f : std::pow((v + .055f) / 1.055f, 2.4f);
    };
    return .2126f * part(16) + .7152f * part(8) + .0722f * part(0);
}
float contrast(Argb a, Argb b) {
    const float x = luminance(a) + .05f, y = luminance(b) + .05f;
    return x > y ? x / y : y / x;
}

std::map<std::string, int> seen;   // one line per kind of fault, whatever the number of themes
void fault(const std::string& what) { if (seen[what]++ == 0) check(false, what); }

// Tables keep their own columns, 10 px between cells: these x, counted from column 0, and no other.
const std::map<std::string, std::vector<int>> tableColumns = {
    {"chain", {40, 90, 160}},
    {"chord", {125, 336, 412}},   // a 12-letter name has to fit between its label and SAVE
    {"effects", {110, 144, 260, 370}},
    {"groove", {40, 130, 198, 215, 370}},
    {"mixer", {4, 5, 57, 58, 111, 164, 217, 270, 376}},
    {"phrase", {40, 105, 150, 180, 195, 250, 295, 350, 395, 450}},
    {"pool", {4, 46, 287, 337, 387, 437, 471}},
    {"project", {233, 301, 313, 381, 393, 461}},   // COMPACT: four words only fit packed closer than the grid
    {"scale", {40, 100, 148, 325, 370}},
    {"settings", {379}},          // the version, against the right edge
    {"song", {56, 112, 168, 224, 280, 336, 392, 448}},
    {"table", {40, 100, 161, 216, 277, 332, 380, 393, 448}},
};

void check_text(const std::vector<Canvas::TextMark>& log, const std::string& shot, bool keyBar, int editorY) {
    const int barTop = DESIGN_H - KEY_BAR_H;
    for (const auto& m : log) {
        const std::string what = shot + ": \"" + m.text + "\" ";
        if (m.text.empty() || (m.ink >> 24) == 0) continue;
        if (m.at.y >= m.clip.y + m.clip.h || m.at.y + m.at.h <= m.clip.y) continue;   // scrolled away
        if (m.at.x >= m.clip.x + m.clip.w || m.at.x + m.at.w <= m.clip.x) continue;
        if (m.at.x < m.clip.x || m.at.x + m.at.w > m.clip.x + m.clip.w) fault(what + "is cut at the side of its box");
        if (m.at.y < m.clip.y || m.at.y + m.at.h > m.clip.y + m.clip.h) fault(what + "is cut at the top or foot of its box, y " + std::to_string(m.at.y) + "+" + std::to_string(m.at.h) + " in " + std::to_string(m.clip.y) + "+" + std::to_string(m.clip.h));
        if (m.label ? m.size != 10 : m.size != 2 && m.size != 3) fault(what + "has size " + std::to_string(m.size));
        if (keyBar && m.at.y < barTop && m.at.y + m.at.h > barTop) fault(what + "runs under the key bar");
        if (editorY >= 0 && !m.label && m.size == 3 && m.at.x < EDITOR_CLIP_RIGHT && m.at.y >= editorY && m.at.y < editorY + style::STATUS_TOP) {
            const int y = m.at.y - TEXT_PADDING - editorY;
            // Blocks may stand SCREEN_SPACER further apart, so up to three of those are on the rows too.
            const int off = (y - style::BODY_TOP) % ROW_HEIGHT;
            const bool tight = shot.rfind("instrument", 0) == 0 && off % (ROW_HEIGHT / 3) == 0;   // its headings are a third of a row shorter
            if (y != 0 && off % SCREEN_SPACER && !tight) fault(what + "is off the rows, y " + std::to_string(y));
            const int col = m.at.x - 2 * SIDE_SPACER;
            const auto own = tableColumns.find(shot.substr(0, shot.find_first_of("- ")));
            const bool allowed = own != tableColumns.end() && std::find(own->second.begin(), own->second.end(), col) != own->second.end();
            if (col % CHAR_W && !allowed) fault(what + "is off the columns, x " + std::to_string(m.at.x - 2 * SIDE_SPACER));
        }
    }
}
}  // namespace


// The new look (LINE): every screen it draws x every palette x both sides x both widths. Text sits inside
// its clip and the canvas, no two texts touch (4 px beside each other; boxes never overlap above each
// other: a line box is 2 px taller than the row's ink gap *(default)*), and ink reads on what is under it.
void check_line(const std::vector<Canvas::TextMark>& log, const Canvas& canvas, const std::string& where, uint32_t emptyInk) {
    for (size_t i = 0; i < log.size(); ++i) {
        const auto& a = log[i];
        if (a.text.empty()) continue;
        if (a.at.x < 0 || a.at.y < 0 || a.at.x + a.at.w > DESIGN_W || a.at.y + a.at.h > DESIGN_H) fault(where + ": '" + a.text + "' off the screen");
        if (a.at.x < a.clip.x || a.at.x + a.at.w > a.clip.x + a.clip.w) fault(where + ": '" + a.text + "' cut at its box");
        if (a.ink != emptyInk && a.at.x >= 0 && a.at.y >= 0 && a.at.x < DESIGN_W && a.at.y < DESIGN_H) {
            const Argb under = canvas.pixels()[size_t(std::min(DESIGN_H - 1, a.at.y + a.at.h / 2)) * DESIGN_W + std::max(0, a.at.x - 1)];   // beside the first letter
            if (contrast(a.ink, under) < 3.f) fault(where + ": '" + a.text + "' hard to read");
        }
        for (size_t j = i + 1; j < log.size(); ++j) {
            const auto& b = log[j];
            if (b.text.empty()) continue;
            const bool rows = a.at.y < b.at.y + b.at.h && b.at.y < a.at.y + a.at.h;
            const bool cols = a.at.x < b.at.x + b.at.w && b.at.x < a.at.x + a.at.w;
            if (rows && cols) fault(where + ": '" + a.text + "' overlaps '" + b.text + "'");
            else if (rows && std::max(a.at.x, b.at.x) - std::min(a.at.x + a.at.w, b.at.x + b.at.w) < 4)
                fault(where + ": '" + a.text + "' touches '" + b.text + "'");
        }
    }
}

// The bigger sizes: the page's own words are a picture there, so what the view itself writes is checked, and that the
// cursor came out whole inside the part that shows.
std::map<std::string, int> no_cursor;   // pages that say no cursor: a list to read, some have none
std::map<std::string, int> too_wide;    // a cursor wider than the view: its name and its value may not show together
void check_view(const BigView& view, std::vector<Canvas::TextMark>& log, int size, const std::string& where) {
    if (size == 1 || view.pane().w <= 0) return;   // drawn at X1: the idle pictures, VISUALIZER
    const auto px = [size](int v) { return v * (size + 1) / 2; };
    for (auto& m : log) for (Canvas::Rect* r : {&m.at, &m.clip}) *r = {px(r->x), px(r->y), px(r->w), px(r->h)};
    const Canvas::Rect at = view.cursor(), in = view.pane();
    if (at.w <= 0) return void(++no_cursor[where]);
    if (at.w > in.w) ++too_wide[where];
    // A cursor larger than the view shows its start, at most the page's margin in.
    const int wide = at.w > in.w ? in.w - 24 : at.w, high = std::min(at.h, in.h);
    if ((at.x < in.x - 3 || at.y < in.y - 3 || at.x + wide > in.x + in.w + 3 || at.y + high > in.y + in.h + 3))
        fault(where + ": the cursor is out of view, at " + std::to_string(at.x) + "," + std::to_string(at.y) + " " + std::to_string(at.w) + "x" + std::to_string(at.h) +
              " of " + std::to_string(in.x) + "," + std::to_string(in.y) + " " + std::to_string(in.w) + "x" + std::to_string(in.h));
}

// Nothing old left (specs/themes.md, Tests): the same screen in two palettes that share no colour. A pixel that is the
// same in both was not coloured by the theme; a text or box the theme did not draw is the old drawing code.
// `from`: the first row that counts; the picker's pictures show the other themes in their own palettes.
void check_themed(const Canvas& a, const Canvas& b, const std::vector<Canvas::TextMark>& log, const std::string& where, int from) {
    int same = 0, x0 = DESIGN_W, y0 = DESIGN_H, x1 = 0, y1 = 0;
    for (int y = from; y < DESIGN_H; ++y)
        for (int x = 0; x < DESIGN_W; ++x) {
            const size_t at = size_t(y) * DESIGN_W + x;
            if (a.pixels()[at] != b.pixels()[at]) continue;
            // The two inks DxLook::ink_on picks from are the same in every palette; behind a dialog the dark one is dimmed.
            const Argb ink = a.pixels()[at];
            if (ink == 0xFF1B1A1C || ink == 0xFFF6F3EC || ink == 0xFF050506 || ink == 0xFF060606) continue;
            ++same; x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y);
        }
    // A few edge pixels of mixed colours meet by chance.
    if (same > 64) fault(where + ": " + std::to_string(same) + " pixels ignore the palette, in " + std::to_string(x0) + "," + std::to_string(y0) + " to " + std::to_string(x1) + "," + std::to_string(y1));
    for (const auto& mark : log)
        if (!mark.themed && !mark.text.empty()) return fault(where + ": '" + mark.text + "' is drawn by the old code");
    if (a.old_boxes()) fault(where + ": " + std::to_string(a.old_boxes()) + " boxes drawn by the old code");
}

// The screens the new look draws itself.
bool line_shot(const std::string& name) {
    for (const char* start : {"song", "chain", "phrase", "instrument", "table", "mixer", "studio", "groove", "scale", "chord", "pool",
                              "mods", "effects", "eq"})
        if (name.rfind(start, 0) == 0) return name != "phrase-step";
    return false;
}

// The new look's screens. Those the earlier themes draw too come from shots().
std::vector<Shot> dx_shots() {
    std::vector<Shot> all;
    for (const Shot& shot : shots()) {
        if (line_shot(shot.name)) all.push_back(shot);
        for (const char* name : {"project", "project-low", "settings", "settings-low", "dialog-confirm", "dialog-choice",
                                 "dialog-long", "dialog-poly", "dialog-m8", "dialog-render", "dialog-rendering", "dialog-qwerty"})
            if (shot.name == name) all.push_back(shot);
    }
    const auto add = [&](const char* name, ScreenType screen, std::function<void(AppState&)> more) {
        all.push_back({name, [=](AppState& s) { s.currentScreen = screen; more(s); }});
    };
    add("settings-voice", ScreenType::SETTINGS, [](AppState& s) { s.settingsCursorRow = int(SettingsRow::VOICE_MODE); });
    add("settings-rate", ScreenType::SETTINGS, [](AppState& s) { s.settingsCursorRow = int(SettingsRow::FRAME_RATE); });
    add("settings-door", ScreenType::SETTINGS, [](AppState& s) { s.settingsCursorRow = int(SettingsRow::THEME); });
    add("settings-message", ScreenType::SETTINGS, [](AppState& s) {
        s.settingsCursorRow = int(SettingsRow::TEMPLATE); s.settingsCursorColumn = 2;
        s.audioOutText = "SPEAKERS (REALTEK HIGH DEFINITION AUDIO)"; s.latencyText = "10 MS";
        s.statusMessage = "COULD NOT SAVE THE TEMPLATE: DISK FULL"; s.statusSuccess = false;
    });
    add("project-render", ScreenType::PROJECT, [](AppState& s) {
        s.projectCursorRow = int(ProjectRow::PROJECT); s.projectCursorColumn = 4;
        s.isRendering = s.isCollecting = true; s.renderProgress = .42f; s.collectProgress = 1.f;
        s.caps.debug = true; s.sampleRamBytes = 512 * 1048576LL; s.freeRamBytes = 2048 * 1048576LL;
        s.project->name = "A SONG WITH A LONG NAME";
    });
    const auto files = [](AppState& s, int cursor) {
        FileBrowserState& f = s.fileBrowser;
        f.currentDirectory = "C:/MUSIC/SAMPLES/DRUM MACHINES AND LOOPS OF THE NINETIES";
        f.fileExtensions = {"wav"};
        BrowserItem up;
        up.kind = BrowserItem::Kind::PARENT; up.displayName = "..";
        f.items.push_back(up);
        for (int i = 1; i < 60; ++i) {
            BrowserItem item;
            item.kind = i < 5 ? BrowserItem::Kind::FOLDER : BrowserItem::Kind::FILE;
            item.displayName = i < 5 ? "[KITS " + std::to_string(i) + "]" : i % 7 == 0 ? "AMEN BREAK FROM THE OLD TAPE, SECOND TAKE, 170 BPM" : "Kick " + std::to_string(i);
            item.path = item.displayName;
            if (i >= 5) item.extension = i == 9 ? "webm" : "wav", item.sizeText = i % 7 ? "128KB" : "1234MB", item.dateText = "2026-12-24";
            f.items.push_back(item);
        }
        f.cursor = cursor;
        browser_keep_in_view(f);
    };
    add("files", ScreenType::FILE_BROWSER, [=](AppState& s) { files(s, 7); });
    add("files-low", ScreenType::FILE_BROWSER, [=](AppState& s) { files(s, 45); });
    add("files-select", ScreenType::FILE_BROWSER, [=](AppState& s) { files(s, 9); s.fileBrowser.selectionMode = true; s.fileBrowser.selectionAnchor = 6; });
    add("files-delete", ScreenType::FILE_BROWSER, [=](AppState& s) {
        files(s, 14);
        s.fileBrowser.mode = BrowserMode::DELETE;
        s.fileBrowser.pendingDelete = {{"a"}, "", s.fileBrowser.items[14].displayName, true};
    });
    add("files-empty", ScreenType::FILE_BROWSER, [](AppState& s) { s.fileBrowser.currentDirectory = "C:/EMPTY"; });
    add("dialog-qwerty-long", ScreenType::PROJECT, [](AppState& s) {
        s.qwerty.isOpen = true; s.qwerty.fieldLabel = "SAVE PROJECT AS";
        s.qwerty.text = "A VERY LONG NAME THAT DOES NOT FIT ON THE LINE AT ALL"; s.qwerty.textCursor = 26; s.qwerty.layout = 1;
        s.qwerty.keyCursorRow = s.qwerty.action_row_index(); s.qwerty.keyCursorCol = 1;
    });
    add("dialog-outputs", ScreenType::SETTINGS, [](AppState& s) {
        s.audioDrivers.isOpen = true;
        s.audioDrivers.sync_outputs({"SPEAKERS (REALTEK HIGH DEFINITION AUDIO)", "ASIO: FOCUSRITE USB ASIO", "HEADPHONES (USB AUDIO DEVICE WITH A VERY LONG NAME INDEED, PORT 2)", "HDMI"}, 0);
        s.audioDrivers.cursor = 2;
        s.audioDrivers.message = "COULD NOT OPEN HEADPHONES (USB AUDIO DEVICE): BUSY"; s.audioDrivers.messageOk = false;
    });
    add("dialog-extras", ScreenType::SETTINGS, [](AppState& s) {
        s.extraSynths.isOpen = true; s.extraSynths.cursor = 9;
        s.settings.extraSynths = {extra_synth_models()[8], extra_synth_models()[9]};
    });
    add("dialog-trash", ScreenType::FILE_BROWSER, [](AppState& s) {
        s.trashBox.isOpen = true; s.trashBox.cursor = 1; s.trashBox.ask = TrashBoxState::Ask::ITEM;
        for (int i = 0; i < 15; ++i) {
            TrashItem item;
            item.rel = i == 1 ? "Samples/Recorded/A VERY LONG TAKE NAME THAT DOES NOT FIT ON ITS LINE.wav" : "Projects/OLD SONG " + std::to_string(i) + ".twx";
            item.when = 1766500000; item.size = 48000 * (i + 1); item.files = 1;
            s.trashBox.items.push_back(item);
        }
    });
    add("dialog-trash-empty", ScreenType::FILE_BROWSER, [](AppState& s) {
        s.trashBox.isOpen = true; s.trashBox.ask = TrashBoxState::Ask::EMPTY;
        TrashItem item; item.rel = "Projects/OLD SONG.twx"; item.when = 1766500000; item.size = 48000; item.files = 3;
        s.trashBox.items = {item};
    });
    add("dialog-qwerty-sample", ScreenType::PROJECT, [](AppState& s) {
        s.qwerty.isOpen = true; s.qwerty.fieldLabel = "SAVE PRESET"; s.qwerty.text = "PAD"; s.qwerty.textCursor = 3; s.qwerty.sampleMode = 1;
    });
    add("dialog-collect", ScreenType::PROJECT, [](AppState& s) { s.confirm.open(ConfirmDialogState::Kind::COLLECT_AS); });
    add("song-status", ScreenType::SONG, [](AppState& s) {
        s.statusMessage = "NOT SAVED: THE DISK IS FULL, FREE SOME SPACE AND SAVE AGAIN"; s.statusSuccess = false;
    });
    add("phrase-marks", ScreenType::PHRASE, [](AppState& s) { s.selection.handle_select_b(0, 2, 1, 9); });
    add("table-help", ScreenType::TABLE, [](AppState& s) { s.settings.keyBar = false; });
    add("chain-invite", ScreenType::CHAIN, [](AppState& s) { s.settings.firstBeatDone = false; });
    add("dialog-loading", ScreenType::PHRASE, [](AppState& s) {
        s.loading.shown = true; s.loading.detail = "A SONG WITH A VERY LONG NAME THAT GOES ON AND ON AND ON.TWX"; s.loading.progress = .62f;
    });
    add("dialog-loading-any", ScreenType::SONG, [](AppState& s) {
        s.loading.shown = true; s.loading.detail = "BREAK.MP3"; s.loading.progress = -1.f; s.loading.elapsedMs = 900;
    });
    add("dialog-fx", ScreenType::PHRASE, [](AppState& s) { s.fxHelper.isOpen = true; s.fxHelper.cursorCol = 2; });
    // The SYNTH group with a synth's names, on a knob the row holds.
    add("dialog-fx-synth", ScreenType::PHRASE, [](AppState& s) {
        SynthTarget synth;
        synth.model = 0;
        FxLayout layout = fx_layout_for(songcore::EFFECT_TYPE_COUNT, true);
        fx_name_synth(layout, synth, songcore::FX_P01 + 1);
        s.fxHelper = fx_helper_opened_at(songcore::FX_P01 + 1, std::move(layout));
        s.fxHelper.synth = synth;
        s.fxHelper.cellCode = songcore::FX_P01 + 1;
        s.fxHelper.cellValue = 0x99;
        s.fxHelper.isOpen = true;
    });
    for (int g = 1; g < fx_layout_full().count(); ++g)
        add(("dialog-fx-" + std::to_string(g)).c_str(), ScreenType::TABLE, [g](AppState& s) { s.fxHelper.isOpen = true; s.fxHelper.group = g; });
    for (int g = 0; g < MAP_SECTION_COUNT; ++g)
        add(("dialog-map-" + std::to_string(g)).c_str(), ScreenType::MIDI_MAP, [g](AppState& s) { s.mapPicker.isOpen = true; s.mapPicker.section = g; });
    add("dialog-instruments", ScreenType::PHRASE, [](AppState& s) { s.instrumentPicker = {true, int(s.project->instruments.size()), 3, 0}; });
    for (const auto& [name, at] : {std::pair<const char*, ScreenType>{"dialog-help-song", ScreenType::SONG}, {"dialog-help-phrase", ScreenType::PHRASE},
                                   {"dialog-help-mixer", ScreenType::MIXER}, {"dialog-help-midi", ScreenType::MIDI}, {"dialog-help-table", ScreenType::TABLE}})
        add(name, at, [](AppState& s) { s.helpOpen = true; });
    add("midi", ScreenType::MIDI, [](AppState& s) {
        s.midiDeviceNames = {"OFF", "AUTO", "MIDIIN2 (LAUNCHKEY MK3 25 KEYBOARD WITH A LONG PORT NAME, PORT 2)"}; s.midiDeviceIndex = 2;
    });
    add("midi-test", ScreenType::MIDI, [](AppState& s) { s.midiCursorRow = int(MidiRow::TEST); });
    add("midi-map", ScreenType::MIDI_MAP, [](AppState& s) {
        for (int i = 0; i < 40; ++i) s.project->midiMappings.push_back({uint8_t(i), uint8_t(i == 21 ? 250 : 1 + i), 1, 0, 255});
        s.midiMapCursorRow = 20; s.midiMapCursorColumn = int(MapCol::GROUP);
    });
    add("midi-map-none", ScreenType::MIDI_MAP, [](AppState& s) { s.project->midiMappings.clear(); });
    const auto sampler = [&](const char* name, std::function<void(SampleEditorState&)> more) {
        add(name, ScreenType::SAMPLE_EDITOR, [=](AppState& s) {
            SampleEditorState& e = s.sampleEditor;
            e.sampleName = "AMEN BREAK"; e.sampleFilePath = "C:/A/AMEN BREAK.WAV"; e.totalFrames = 288000; e.sampleRate = 48000;
            e.hasStereoData = true; e.selectionEnd = e.totalFrames;
            for (int i = 0; i < 620; ++i) {
                const float v = std::exp(-float(i % 78) * .05f) * (.5f + .5f * std::fabs(std::sin(float(i) * 1.7f)));
                e.waveformData.push_back(-v); e.waveformData.push_back(v * .9f);
            }
            e.sliceMethod = 1; e.sliceDivisions = 8; e.sliceIndex = 3; e.cursorRow = 11; e.cursorCol = SampleEditorModule::SLICE_PITCH_COL;
            more(e);
            // A cursor on a cell of the page, wherever the shot did not name one.
            const auto rows = SampleEditorModule::page_rows(e, e.page);
            bool there = false;
            for (const auto& row : rows) for (const auto& cell : row) there |= cell.row == e.cursorRow && cell.col == e.cursorCol;
            if (!there && rows.size() > 1) e.cursorRow = rows[1][0].row, e.cursorCol = rows[1][0].col;
        });
    };
    sampler("sampler", [](SampleEditorState&) {});
    sampler("sampler-many", [](SampleEditorState& e) { e.sliceDivisions = 32; e.sliceIndex = 31; });
    sampler("sampler-off", [](SampleEditorState& e) { e.sliceMethod = 2; e.selectionStart = 100000; e.selectionEnd = 101000; });
    sampler("sampler-hits", [](SampleEditorState& e) { e.sliceMethod = 0; e.hitReview.open = true; e.hitReview.end = e.totalFrames; e.hitReview.hits = {40000, 90000, 170000}; });
    sampler("sampler-chop", [](SampleEditorState& e) { e.chopReview.slices = {{0, 36000}, {36000, 72000}, {72000, 108000}}; e.chopReview.selected = 1; });
    sampler("sampler-pick", [](SampleEditorState& e) { e.picking = true; e.pickCursor = 4; e.picks = {1, 2}; });
    sampler("sampler-edit", [](SampleEditorState& e) { e.page = 1; e.selectionStart = 60000; e.selectionEnd = 180000; e.pitchSemitones = -12; });
    sampler("sampler-edit-picks", [](SampleEditorState& e) { e.page = 1; e.picks = {1, 2, 5, 6}; });
    sampler("sampler-zoom", [](SampleEditorState& e) { e.page = 1; e.zoomLevel = 3; e.viewCenter = 150000; e.selectionStart = 140000; e.selectionEnd = 156000; });
    sampler("sampler-fx", [](SampleEditorState& e) { e.page = 2; e.fxValue = 128; });
    sampler("sampler-file", [](SampleEditorState& e) { e.page = 3; e.isModified = true; e.sampleName = "AMEN BREAK FROM THE OLD TAPE, SECOND TAKE, 170 BPM, LONG"; });
    sampler("sampler-empty", [](SampleEditorState& e) { e = {}; });
    sampler("dialog-level", [](SampleEditorState& e) { e.page = 1; e.levelEdit.instrument = 0; e.levelEdit.peak = .4f; e.levelEdit.end = e.totalFrames; });
    sampler("dialog-stretch", [](SampleEditorState& e) { e.page = 1; e.stretchOpen = true; });
    sampler("dialog-close", [](SampleEditorState& e) { e.page = 3; e.showConfirmClose = true; });
    const auto sounds = [&](const char* name, SoundTab tab, std::function<void(AppState&)> more) {
        add(name, ScreenType::INSTRUMENT, [=](AppState& s) {
            s.studioOpen = true; s.currentInstrument = 3;
            s.studioSynthPicker.mode = StudioSynthPickerMode::Preset;
            s.studioSynthPicker.tab = tab;
            s.soundLibrary.found = true;
            static const char* const of[][3] = {{"Acid Motion", "Bite Open", "BASS"}, {"Glass Keys", "Soft Tine", "KEYS"}, {"Formant Choir Ensemble", "Slow and Very Wide Evening", "PLUCKS"}, {"Warm Brass", "Bright Stab", "BRASS"}};
            for (int i = 0; i < 248; ++i) {
                const auto& o = of[i % 4];
                s.soundLibrary.entries[size_t(SoundTab::ALL)].push_back({"Synths/" + std::to_string(i) + ".pti", o[0], o[1], o[2]});
            }
            s.soundLibrary.scanned.fill(true);
            s.settings.soundFavorites = {"Synths/1.pti", "Synths/3.pti", "Synths/9.pti"};
            more(s);
        });
    };
    sounds("sounds", SoundTab::ALL, [](AppState& s) { s.studioSynthPicker.rows[size_t(SoundTab::ALL)] = 3; s.studioSynthPicker.previewSounding = true; });
    sounds("sounds-used", SoundTab::ALL, [](AppState& s) {
        auto& p = s.studioSynthPicker;
        p.rows[size_t(SoundTab::ALL)] = 122; p.usedKey = "Synths/120.pti"; p.previewCeiling = 60; s.settings.soundPreviewLevel = 100; p.confirmReplace = true;
        s.studioMessage = "THIS SLOT HOLDS A SAMPLE: A AGAIN REPLACES IT";
    });
    sounds("sounds-model", SoundTab::MODEL, [](AppState&) {});
    sounds("sounds-empty", SoundTab::FAV, [](AppState& s) { s.settings.soundFavorites.clear(); });
    // The Studio's other sections, their boxes, its lists and its help.
    const auto section = [&](const char* name, int tab, std::function<void(AppState&)> more) {
        add(name, ScreenType::PHRASE, [=](AppState& s) {
            s.studioOpen = true; s.studioTab = tab; s.currentInstrument = 3;
            more(s);
        });
    };
    section("studio-fx", 1, [](AppState& s) { s.studioRow = 4; });
    section("studio-fx-top", 1, [](AppState& s) { s.studioRow = 0; });
    section("studio-master", 2, [](AppState& s) { s.studioRow = 4; });
    section("studio-punch", 3, [](AppState& s) { s.studioRow = 0; });
    section("studio-record", 4, [](AppState& s) { s.studioRow = 0; });
    section("studio-settings", 6, [](AppState& s) { s.studioRow = 1; });
    const auto drums = [&](const char* name, std::function<void(DrumLabState&)> more) {
        section(name, 5, [=](AppState& s) { drumlab_generate(s.drumLab); more(s.drumLab); });
    };
    drums("studio-drums", [](DrumLabState& d) { d.row = 2; });
    drums("studio-drums-map", [](DrumLabState& d) { d.genre = DRUMLAB_MAP; d.row = 3; drumlab_generate(d); });
    drums("studio-drums-lanes", [](DrumLabState& d) { d.genre = DRUMLAB_EUCLIDEAN; d.row = 10; d.steps = 64; drumlab_generate(d); });
    drums("studio-drums-step", [](DrumLabState& d) { d.gridFocused = true; d.row = 9; d.gridStep = 4; });
    drums("studio-drums-apply", [](DrumLabState& d) { d.row = 20; d.footerAction = 3; d.confirmApply = true; d.status = "PRESS A AGAIN TO ADD 2 BARS AT SONG ROW 10"; });
    drums("studio-drums-help", [](DrumLabState& d) { d.showHelp = true; });
    const auto sources = [&](const char* name, int row, std::function<void(SourceSamplerState&)> more) {
        section(name, 7, [=](AppState& s) {
            auto& r = s.sourceSampler;
            static NoSources none;
            r.backend = &none;
            r.row = row;
            r.providerAvailable.fill(true);
            static const char* const titles[] = {"An Evening of Early Jazz, Volume Two", "Radio Drama", "Piano Rolls 1912", "Field Recordings From the Northern Coast"};
            for (int i = 0; i < 24; ++i) {
                SourceSamplerItem item;
                item.id = std::to_string(i); item.title = titles[i % 4]; item.creator = "An Orchestra With a Long Name"; item.kind = "audio";
                item.durationMs = 61000 * (i + 1); item.license = i % 2 ? "https://creativecommons.org/publicdomain/zero/1.0/" : "https://creativecommons.org/licenses/by-nc-nd/4.0/";
                r.results.push_back(item);
            }
            r.selectedResult = 4; r.openedResult = 3;
            r.status = "24 results.";
            more(r);
        });
    };
    sources("studio-sources", 2, [](SourceSamplerState& r) { r.query = "OLD JAZZ RECORDS FROM CHICAGO"; r.col = 0; });
    sources("studio-sources-empty", 0, [](SourceSamplerState& r) { r.results.clear(); r.selectedResult = -1; });
    sources("studio-sources-cut", 7, [](SourceSamplerState& r) {
        r.durationMs = 3723400; r.positionMs = 1800000; r.inMs = 1790000; r.outMs = 1812500; r.playing = true; r.clipReady = true; r.listFocused = false;
        r.title = r.results[3].title; r.licenseUrl = r.results[3].license;
    });
    sources("studio-sources-list", 3, [](SourceSamplerState& r) { r.listFocused = true; r.sortTitle = true; });
    sources("studio-sources-radio", 6, [](SourceSamplerState& r) {
        r.live = r.liveAvailable = r.liveHistoryAvailable = r.liveRewound = r.playing = true; r.liveHistorySeconds = 300;
        r.liveWindowEndMs = 300000; r.livePlayheadMs = 240000; r.inMs = 230000; r.outMs = 250000; r.liveInSet = r.liveOutSet = true;
    });
    sources("studio-sources-record", 9, [](SourceSamplerState& r) { r.live = r.recording = true; r.progress = .4; });
    sources("studio-sources-choice", 0, [](SourceSamplerState& r) { r.choiceList = 1; r.choiceCursor = 2; });
    sources("studio-sources-link", 2, [](SourceSamplerState& r) { r.linkOpen = true; r.link = "https://www.youtube.com/watch?v=dQw4w9WgXcQ&list=abcdefghijk"; });
    sources("studio-sources-shelves", 2, [](SourceSamplerState& r) { r.collectionOpen = true; r.collectionProvider = 0; });
    sources("studio-sources-stations", 2, [](SourceSamplerState& r) { r.collectionOpen = true; r.collectionProvider = 3; r.liveAvailable = true; });
    sources("studio-sources-help", 2, [](SourceSamplerState& r) { r.showHelp = true; });
    section("studio-harmony", 8, [](AppState& s) { harmony_load(s.harmony, false, s.project); s.harmony.initialized = true; s.harmony.slots[1].locked = true; s.harmony.cursor = 3; });
    section("studio-harmony-fill", 8, [](AppState& s) { harmony_load(s.harmony, false, s.project); s.harmony.initialized = true; s.harmony.count = 8; s.harmony.cursor = 12; s.harmony.confirm = true; });
    const auto grains = [&](const char* name, std::function<void(AppState&)> more) {
        section(name, 0, [=](AppState& s) {
            s.currentInstrument = 0;
            sample_granular_open(s, s.project->instruments[0]);
            auto& g = s.sampleGranular;
            g.waveformReady = true;
            for (size_t i = 0; i < g.waveform.size(); ++i) g.waveform[i] = (i % 2 ? 1.f : -1.f) * std::fabs(std::sin(float(i) * .03f)) * .8f;
            more(s);
        });
    };
    grains("studio-grains", [](AppState& s) { s.studioRow = 3; });
    grains("studio-grains-low", [](AppState& s) { s.studioRow = 9; });
    grains("studio-grains-presets", [](AppState& s) { sample_granular_open_preset_picker(s); });
    section("studio-sections", 0, [](AppState& s) { s.studioWorkspace.open = true; s.studioWorkspace.selected = 4; });
    const auto list = [&](const char* name, StudioSynthPickerMode mode) {
        section(name, 0, [=](AppState& s) { open_studio_synth(s, s.project->instruments[3]); s.studioSynthPicker.mode = mode; });
    };
    list("studio-models", StudioSynthPickerMode::Model);
    list("studio-engines", StudioSynthPickerMode::Engine);
    // A multi-engine synth's engines, and Sample Granular (no drawing) under the cursor.
    section("studio-engines-multi", 0, [](AppState& s) {
        open_studio_synth(s, s.project->instruments[3]);
        for (int i = 0; i < 256; ++i) if (studio::multi_engine_of(i)) { s.studioModel = i; break; }
        s.studioSynthPicker.mode = StudioSynthPickerMode::Engine; s.studioSynthPicker.item = 8;
    });
    section("studio-models-granular", 0, [](AppState& s) {
        open_studio_synth(s, s.project->instruments[3]);
        s.studioSynthPicker.mode = StudioSynthPickerMode::Model;
        for (int g = 0; g < studio_synth_model_group_count(); ++g) {
            const auto& group = studio_synth_model_groups()[size_t(g)];
            for (int i = 0; i < group.count; ++i)
                if (studio_synth_group_model(group, i) == kSampleGranularModel) s.studioSynthPicker.group = g, s.studioSynthPicker.item = i;
        }
    });
    for (const int group : {1, 2, 7}) {   // the pictures beside the list: MULTI-ENGINE, KEYS, one more
        section(("studio-models-g" + std::to_string(group)).c_str(), 0, [=](AppState& s) {
            open_studio_synth(s, s.project->instruments[3]);
            s.studioSynthPicker.mode = StudioSynthPickerMode::Model; s.studioSynthPicker.group = group; s.studioSynthPicker.item = 2;
        });
    }
    for (int page = 0; page < 3; ++page)
        section(page == 0 ? "studio-help" : page == 1 ? "studio-help-2" : "studio-help-3", 0, [=](AppState& s) { s.studioHelp = true; s.studioHelpTopic = page * 2; s.studioHelpPage = page; });
    add("studio-keyboard", ScreenType::PHRASE, [](AppState& s) {
        open_studio_synth(s, s.project->instruments[3]);
        s.qwerty.isOpen = true; s.qwerty.text = "SUNSET DRIVE"; s.qwerty.textCursor = 12;
    });
    add("send-reverb", ScreenType::MIXER, [](AppState& s) { s.sendEditor.isOpen = true; s.sendEditor.cursorRow = int(EffectsRow::REV_DECAY); });
    // Racks for the pictures: a ducked bass with drive after it, and a delay that is off.
    const auto racks = [](AppState& s) {
        auto& tracks = s.project->tracks;
        tracks[1].rack[0] = fxrack::duck_slot(0, 1, 120.f);
        tracks[1].rack[1] = fxrack::default_slot(fxrack::DISTORTION);
        tracks[4].rack[0] = fxrack::default_slot(fxrack::DELAY);
        tracks[4].rack[0].on = false;
        s.mixerMasterRow = MIXER_SLOT_ROW; s.mixerCursorColumn = 1;
    };
    add("mixer-slots", ScreenType::MIXER, racks);
    const auto layer = [=](AppState& s) { racks(s); s.trackRack = {}; s.trackRack.isOpen = true; s.trackRack.track = 1; s.trackRack.row = 3; s.trackRack.held = 1; s.trackRack.heldAt[0] = 90; s.trackRack.reduction[0] = 9.f; };
    add("send-track-rack", ScreenType::MIXER, layer);
    add("send-track-drive", ScreenType::MIXER, [=](AppState& s) { layer(s); s.trackRack.slot = 1; s.trackRack.row = 0; });
    add("send-track-duck", ScreenType::MIXER, [=](AppState& s) { layer(s); s.trackRack.duck = true; });
    add("send-delay", ScreenType::MIXER, [](AppState& s) { s.sendEditor.isOpen = true; s.sendEditor.cursorRow = int(EffectsRow::DLY_SAVE); });
    static std::vector<float> tracks(8 * WAVEFORM_SIZE);
    for (size_t i = 0; i < tracks.size(); ++i) tracks[i] = .06f * float(1 + i / WAVEFORM_SIZE % 5) * std::sin(float(i) * .1f);
    add("show", ScreenType::SONG, [](AppState& s) {
        s.showActive = true; s.trackWaveforms = tracks.data(); s.trackMask = 0xff; s.project->tracks[2].mute = true; s.project->name = "NIGHTBUS";
    });
    add("card-help", ScreenType::PHRASE, [](AppState& s) { s.helpFull = true; s.phraseCursorColumn = 4; });
    add("card-help-low", ScreenType::PHRASE, [](AppState& s) { s.helpFull = true; s.phraseCursorColumn = 4; s.helpScroll = 999; });
    add("card-help-settings", ScreenType::SETTINGS, [](AppState& s) { s.helpFull = true; });
    for (int step = 0; step < FIRST_BEAT_STEPS; ++step) {
        add(("card-beat-" + std::to_string(step)).c_str(), ScreenType::PHRASE, [=](AppState& s) { s.firstBeat.active = true; s.firstBeat.step = FirstBeatStep(step); s.caps.touchLayouts = step == 1; });
    }
    const auto play = [](AppState& s) {
        s.perform.cursor = 1; s.perform.trackCursor = 2; s.perform.filter = 90; s.perform.meanLoad = 231; s.perform.worstLoad = 407;
        s.perform.lateAtOpen = 2; s.perform.lateBlocks = 2;
        for (int i = 0; i < 10; ++i) s.perform.laneLoad[i] = 12 + i * 31;
        s.project->perform[4] = {songcore::PerformSlot::Type::MACRO, 0, 0, 1};
        s.project->tracks[2].mute = s.project->tracks[3].mute = true;
    };
    add("perform", ScreenType::PERFORM, play);
    add("perform-chords", ScreenType::PERFORM, [=](AppState& s) { play(s); s.perform.chordCut = 0b01010101; s.perform.lateBlocks = 1002; });   // the longest list
    add("perform-macro", ScreenType::PERFORM, [=](AppState& s) { play(s); s.perform.cursor = 4; s.perform.lateBlocks = 14; });
    add("visualizer", ScreenType::VISUALIZER, [](AppState&) {});
    for (int i = 0; i <= static_cast<int>(VisualizerType::RIDGES); ++i)   // every style, in VI and in the strip
        for (const bool strip : {false, true})
            add((std::string(strip ? "viz-strip-" : "viz-") + std::to_string(i)).c_str(), strip ? ScreenType::PHRASE : ScreenType::VISUALIZER, [=](AppState& s) {
                s.theme.visualizerType = static_cast<VisualizerType>(i);
                s.isPlaying = true; s.trackMask = 0xFF; s.animationMs = 4321;
                static float bins[1024];
                for (int b = 0; b < 1024; ++b) bins[b] = .2f + .6f * float(b % 7) / 7.f;
                if (!s.spectrum) s.spectrum = bins;
            });
    const auto range = [](AppState& s) {
        auto& v = s.localSampleRange;
        v.isOpen = true; v.title = "A LONG FIELD RECORDING FROM THE OLD TOWN MARKET, SECOND TAKE.WAV";
        v.source.rate = 48000; v.source.bits = 24; v.source.channels = 2;
        v.source.totalFrames = 48000LL * 3725; v.source.dataBytes = v.source.totalFrames * 6; v.source.positionFrame = 48000LL * 1300;
        v.inFrame = 48000LL * 1200; v.outFrame = 48000LL * 1530; v.maxImportFrames = 48000LL * 600; v.row = 3;
    };
    add("long-sample", ScreenType::SAMPLE_EDITOR, range);
    add("long-sample-help", ScreenType::SAMPLE_EDITOR, [=](AppState& s) { range(s); s.localSampleRange.help = true; });
    add("start", ScreenType::SONG, [](AppState& s) { s.splashProgress = .6f; });
    add("idle-0", ScreenType::SONG, [](AppState& s) { s.attractActive = true; s.animationMs = 5000; });
    add("idle-1", ScreenType::SONG, [](AppState& s) { s.attractActive = true; s.animationMs = 17000; });
    add("idle-2", ScreenType::SONG, [](AppState& s) { s.attractActive = true; s.animationMs = 29000; });
    add("resample-mark", ScreenType::PHRASE, [](AppState& s) { s.resampleView.active = true; s.resampleView.frames = 400; s.resampleView.limit = 1000; });
    add("message-long", ScreenType::PHRASE, [](AppState& s) { s.statusMessage = "FREE SOME SPACE: THE CARD IS FULL AND THE SONG IS NOT SAVED"; s.statusSuccess = false; });
    add("message-long-project", ScreenType::PROJECT, [](AppState& s) { s.statusMessage = "FREE SOME SPACE: THE CARD IS FULL AND THE SONG IS NOT SAVED. DELETE FILES IN PROJECT, CLEAN"; s.statusSuccess = false; });
    for (const auto& [name, screen] : {std::pair{"strip-phrase", ScreenType::PHRASE}, {"strip-chain", ScreenType::CHAIN}, {"strip-song", ScreenType::SONG}, {"strip-instrument", ScreenType::INSTRUMENT},
                                       {"strip-mods", ScreenType::MODS}, {"strip-table", ScreenType::TABLE}, {"strip-scale", ScreenType::SCALE}}) {
        const ScreenType at = screen;
        add(name, at, [=](AppState& s) {
            if (at == ScreenType::PHRASE) s.phraseOverview = PhraseOverview::NOTES;
            else if (at != ScreenType::CHAIN) s.stripViews |= 1u << int(at);   // CHAIN's own view comes first
            else s.stripViews &= ~(1u << int(at));
        });
    }
    const auto picker = [](AppState& s, int row, bool colors) {
        s.currentScreen = ScreenType::SETTINGS;
        const LookValues keep = s.settings;
        open_theme_picker(s, 1);
        s.themePicker.row = row;
        s.themePicker.colors = colors;
        static_cast<LookValues&>(s.settings) = keep;
    };
    all.push_back({"picker", [=](AppState& s) { picker(s, PICK_THEME, false); }});
    all.push_back({"picker-rows", [=](AppState& s) { picker(s, PICK_FONT, false); s.settings.lookPattern[s.settings.look] = 5; }});
    all.push_back({"picker-colours", [=](AppState& s) { picker(s, PICK_COLORS, true); }});
    all.push_back({"picker-buttons", [=](AppState& s) { picker(s, PICK_COLORS, true); s.themePicker.colorRow = LOOK_COLORS; s.themePicker.colorColumn = 1; }});
    return all;
}

std::string look_name(int look) { return std::array{"LINE", "TILES", "FIELD", "POCKET", "DESKTOP", "TRANSIT"}[size_t(look)]; }

int main(int argc, char** argv) {
    if (argc < 2) { std::puts("usage: ptui-style-check <demo song> [picture folder] [only the screens starting with this,or this] [only this look: 0 LINE, 1 TILES, 3 POCKET, 4 DESKTOP, 5 TRANSIT]"); return 2; }
    const std::string only = argc > 3 && *argv[3] ? "," + std::string(argv[3]) + "," : "";   // while working on a screen
    const auto wanted = [&](const std::string& name) {
        for (size_t i = 0; i + 1 < only.size(); i = only.find(',', i + 1))
            if (const std::string start = only.substr(i + 1, only.find(',', i + 1) - i - 1); name.rfind(start, 0) == 0) return true;
        return only.size() < 2;
    };
    std::ifstream file(argv[1], std::ios::binary);
    const auto json = nlohmann::json::parse(file, nullptr, false);
    check(!json.is_discarded(), "the demo song parses");
    if (failures) return 1;
    auto song = songcore::parse_project(json);
    songcore::normalize_project(song);

    std::vector<float> wave(4096);
    for (size_t i = 0; i < wave.size(); ++i) wave[i] = .5f * std::sin(float(i) * .05f);

    // Pictures: the default theme and a light one. Without a folder: every built-in and three made up.
    std::vector<Theme> themes = {theme_default(), theme_by_name("DAYLIGHT", VisualizerType::SCOPE)};
    if (argc < 3) {
        themes = theme_builtins();
        std::mt19937 rng(24);
        for (int i = 0; i < 3; ++i) {
            Theme r = theme_default();
            r.name = "RANDOM " + std::to_string(i + 1);
            const auto dark = [&] { return Argb(0xFF000000u | (rng() & 0x1F1F1Fu)); };
            const auto light = [&] { return Argb(0xFF000000u | (rng() & 0xFFFFFFu) | 0xA0A0A0u); };
            r.background = dark(); r.rowEvery4th = dark();
            r.rowCursor = light(); r.rowSelection = light(); r.textTitle = light(); r.textParam = light(); r.textValue = light();
            r.surfaceStyle = i * 5;
            themes.push_back(r);
        }
    }
    for (const Theme& t : themes)
        for (const Argb ground : {t.background, t.rowEvery4th}) {
            const std::string where = t.name + (ground == t.background ? " on GROUND" : " on BAND");
            const float v = contrast(t.textValue, ground), l = contrast(t.textParam, ground);
            check(v >= 4.5f, "VALUE contrast " + std::to_string(v) + ", " + where);
            check(l >= 3.f, "LABEL contrast " + std::to_string(l) + ", " + where);
        }

    for (bool wide : {false, true}) {
        if (!only.empty() || argc > 4) break;
        set_design_width(wide);
        for (const Theme& theme : themes) {
            for (const Shot& shot : shots()) {
                if (shot.name.rfind("studio", 0) == 0) continue;   // the new look's page only
                auto project = song;
                AppState s;
                s.project = &project;
                s.theme = theme;
                s.settings.look = LOOK_OLD;   // the earlier themes, as they were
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
                std::vector<Canvas::TextMark> log;
                canvas->log_text(&log);
                layout.draw(*canvas, s);
                canvas->log_text(nullptr);
                const bool bar = key_bar_shown(s);
                // Under a dialog or the help the editor still shows, but the dialog has its own rows.
                const bool plain = shot.name.rfind("dialog", 0) && shot.name.rfind("help", 0) && shot.name != "eq" && shot.name.rfind("send-", 0);
                const int editorY = !plain ? -1 : scene_layout(s.theme).scopeBottom ? SCREEN_SPACER : EDITOR_Y - (bar ? KEY_BAR_H : 0);
                check_text(log, shot.name + std::string(wide ? " (wide)" : ""), bar && shot.name.rfind("help", 0), editorY);

                // Motion OFF: the same frame at any clock.
                if (&theme == &themes[0]) {
                    auto first = std::make_unique<Canvas>(), later = std::make_unique<Canvas>();
                    TrackerLayout a, b;
                    s.settings.motion = MOTION_OFF;
                    s.animationMs = 1000; a.draw(*first, s);
                    s.animationMs = 7777; b.draw(*later, s);
                    bool same = true;
                    for (int y = 0; y < DESIGN_H && same; ++y)
                        for (int x = 0; x < DESIGN_W && same; ++x) same = first->pixels()[size_t(y) * DESIGN_W + x] == later->pixels()[size_t(y) * DESIGN_W + x];
                    if (!same) fault(shot.name + ": moves with Motion OFF");
                }
                if (argc > 2) {
                    const std::string name = shot.name + (wide ? "-wide-" : "-43-") + (theme.name == "DAYLIGHT" ? "light" : "dark") + ".bmp";
                    write_bmp(std::filesystem::path(argv[2]) / name, *canvas);
                }
            }
        }
    }

    // The new look's INSTRUMENT page: the D-pad reaches every setting the earlier look has.
    for (const auto type : {songcore::InstrumentType::SAMPLER, songcore::InstrumentType::SOUNDFONT, songcore::InstrumentType::EXTERNAL}) {
        std::set<std::pair<int, int>> seen;
        std::vector<InstrumentCursor> open{{0, 1}};
        while (!open.empty()) {
            const InstrumentCursor at = open.back();
            open.pop_back();
            if (!seen.insert({at.row, at.column}).second) continue;
            for (const auto& d : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) open.push_back(instrument_grid_step(type, at, d.first, d.second));
        }
        for (int r = 0; r < instrument_row_count(type); ++r)
            for (int i = 0; i < 3; ++i) {
                const InstrumentRow row = instrument_row(type, r);
                if (row.cells[i] != InstrumentCell::NONE)
                    check(seen.count({r, instrument_row_column(row.kind, i)}) == 1, "INSTRUMENT type " + std::to_string(int(type)) + ": the D-pad reaches row " + std::to_string(r) + " cell " + std::to_string(i));
            }
    }

    for (const int look : {0, 3, 4, 5}) {   // LINE, POCKET, DESKTOP and TRANSIT move: the cursor and the playing row are on their way at 40 ms, there at 300 ms, and still with Motion OFF.
        auto project = song;
        AppState s;
        s.project = &project;
        s.currentScreen = ScreenType::PHRASE;
        s.settings.look = look;
        const std::string who = std::string(look_name(look)) + ": ";
        s.theme = theme_from_look(make_look(s.settings), s.theme.visualizerType);
        s.isPlaying = true;
        const auto at = [&](TrackerLayout& layout, Canvas& c, uint64_t ms, int row) {
            s.animationMs = ms; s.cursorRow = row;
            s.playheads[0].phraseId = s.currentPhrase; s.playheads[0].step = row + 4;
            layout.draw(c, s);
            return std::vector<uint32_t>(c.pixels(), c.pixels() + size_t(DESIGN_W) * DESIGN_H);
        };
        for (int motion : {1, 0}) {
            s.settings.motion = motion;
            TrackerLayout layout, still;
            auto c = std::make_unique<Canvas>(), c2 = std::make_unique<Canvas>();
            at(layout, *c, 1000, 2);
            at(layout, *c, 1100, 3);
            const auto moving = at(layout, *c, 1140, 3);
            if (motion && argc > 2) write_bmp(std::filesystem::path(argv[2]) / (look == 0 ? "line-motion.bmp" : look == 3 ? "pocket-motion.bmp" : look == 4 ? "desktop-motion.bmp" : "transit-motion.bmp"), *c);
            const auto there = at(layout, *c, 1400, 3), settled = at(still, *c2, 1400, 3);
            check(there == settled, who + "the cursor and the playing row come to rest");
            check((moving != there) == (motion != 0), who + (motion ? "the cursor and the playing row move" : "nothing moves with Motion OFF"));
        }
    }

    {   // and its MIXER
        std::set<std::pair<int, int>> seen;
        std::vector<MixerCursor> open{{0, 0}};
        while (!open.empty()) {
            const MixerCursor at = open.back();
            open.pop_back();
            if (!seen.insert({at.row, at.column}).second) continue;
            for (const auto& d : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) open.push_back(mixer_grid_step(at, d.first, d.second));
        }
        for (int r = 0; r < MIXER_SLOT_ROW + fxrack::kTrackSlots; ++r)
            for (int col = 0; col < 9; ++col) check(mixer_cell_exists(r, col) == (seen.count({r, col}) == 1), "MIXER: the D-pad and cell " + std::to_string(r) + "," + std::to_string(col));
    }

    std::map<std::string, int> cut;   // names and values drawn with ".."
    // The themes: the new look's screens (square and wide, sidebar both sides, every palette).
    const int size = argc > 5 ? std::atoi(argv[5]) : 1;   // SIZE: 1 X1, 2 X1.5, 3 X2
    const std::vector<int> looks = argc > 4 ? std::vector<int>{std::atoi(argv[4])} : std::vector<int>{0, 1, 2, 3, 4, 5};
    for (const int look : looks)
    for (bool wide : {false, true}) {
        set_design_width(wide);
        const std::string themeName = std::string(look_name(look)) + " ";
        for (int side : {1, 2})
            for (int pal = 0; pal < palette_count(); pal += size > 1 ? std::max(1, palette_count() - 1) : 1)   // the bigger sizes: two palettes, for time
                for (const Shot& shot : dx_shots()) {
                    if (!wanted(shot.name)) continue;
                    const auto fill = [&](AppState& s, songcore::Project& project, int pal) {
                    s.project = &project;
                    s.settings.look = look;
                    s.settings.lookSize = size;
                    s.settings.lookPalette[look] = std::max(0, pal);
                    // -1: the check's own palette, whose dark tracks also turn the ink of a cursor block light.
                    static const Argb kOther[LOOK_COLORS] = {0xFFF2E6D0, 0xFFE2D2B4, 0xFF201008, 0xFF4A3020, 0xFF8A7058, 0xFF8A1C3C, 0xFF1C4A1C, 0xFF402080,
                                                             0xFF6A3A00, 0xFF005060, 0xFF701070, 0xFF303090, 0xFF5A1010};
                    if (pal < 0) std::copy(kOther, kOther + LOOK_COLORS, s.settings.lookColors[look]);
                    s.settings.lookSide[look] = side;
                    s.settings.lookReverse = look == 3 && side == 1;   // POCKET with the sidebar left: REVERSE COLOURS as well
                    s.theme = theme_from_look(make_look(s.settings), s.theme.visualizerType);
                    s.waveform = wave.data();
                    s.settings.keyBar = true;
                    s.settings.firstBeatDone = true;
                    s.settings.motion = MOTION_OFF;
                    s.masterPeaks[0] = .7f; s.masterPeaks[1] = .6f;
                    s.masterMaximum[0] = .7f; s.masterMaximum[1] = .6f; s.limiterInputMaximum = .7f;
                    for (int i = 0; i < 16; ++i) s.trackPeaks[i] = .02f + i * .03f;
                    shot.set(s);
                    if (shot.name != "song") {   // playing, with transposes and effects: the marks an idle demo does not show
                        s.isPlaying = true;
                        for (int t = 0; t < 8; ++t) {
                            s.playheads[t].songRow = 1 + t % 2;
                            if (t % 3 != 2) s.trackNotes[t].pitch = t, s.trackNotes[t].octave = 3;
                        }
                        s.playheads[1].chainId = s.currentChain; s.playheads[1].chainRow = 2;
                        s.playheads[1].phraseId = s.currentPhrase; s.playheads[1].step = 6;
                        const int tsp[8] = {0, 5, -5, 12, -12, 3, 48, -48};
                        for (int i = 0; i < 8; ++i) project.chains[size_t(s.currentChain)].transposeValues[size_t(i)] = tsp[i];
                        auto& steps = project.phrases[size_t(s.currentPhrase)].steps;
                        steps[2].note = songcore::Note{1, 4};   // the marked cell of phrase-marks
                        for (int i = 0; i < 16; i += 3) {
                            steps[size_t(i)].fx1Type = songcore::FX_LAT; steps[size_t(i)].fx1Value = 0x40 + i;
                            steps[size_t(i + 1) % 16].fx3Type = songcore::FX_LAT; steps[size_t(i + 1) % 16].fx3Value = 0xA0 + i;
                        }
                        for (auto& ins : project.instruments) {
                            auto& m = ins.modSlots;
                            m[0].type = songcore::ModType::LFO; m[0].dest = songcore::ModDest::VOLUME; m[0].amount = 0x40;
                            m[1].type = songcore::ModType::AHD; m[1].dest = songcore::ModDest::FILTER_CUTOFF;
                        }
                        auto& rows = project.tables[size_t(s.currentTable)].rows;
                        for (int i = 0; i < 16; i += 5) {
                            rows[size_t(i)].transpose = tsp[(i / 5 + 4) % 8]; rows[size_t(i)].volume = 0x80 + i;
                            rows[size_t(i)].fx1Type = songcore::FX_LAT; rows[size_t(i)].fx1Value = 0x40 + i;
                            rows[size_t(i + 1) % 16].fx3Type = songcore::FX_LAT; rows[size_t(i + 1) % 16].fx3Value = 0xA0 + i;
                        }
                        s.tablePlaybackRows[0] = 4; s.tablePlaybackRows[1] = 7; s.tablePlaybackRows[2] = 1;
                        if (shot.name == "table" && side == 2) { s.tableCursorRow = 5; s.tableCursorColumn = 4; }
                        if (shot.name == "mixer" && side == 2) { s.mixerCursorColumn = 2; }
                        if (shot.name.rfind("instrument", 0) == 0 && side == 2) s.instrumentCursorRow = 8;
                        if (shot.name == "phrase" && side == 2) { s.cursorRow = 3; s.cursorColumn = 5; }
                        if (shot.name == "chain" && side == 2) { s.cursorRow = 2; s.cursorColumn = 2; }
                    }
                    };
                    auto project = song;
                    AppState s;
                    fill(s, project, pal);
                    auto canvas = std::make_unique<Canvas>();
                    TrackerLayout layout;
                    std::vector<Canvas::TextMark> log;
                    canvas->log_text(&log);
                    layout.draw(*canvas, s);
                    canvas->log_text(nullptr);
                    check_view(layout.big_view(), log, size, look_name(look) + " " + shot.name + (side == 1 ? " left" : " right") + (wide ? " (wide)" : ""));
                    if (pal == 0 && size == 1) {
                        auto project2 = song;
                        AppState s2;
                        fill(s2, project2, -1);
                        auto other = std::make_unique<Canvas>();
                        TrackerLayout().draw(*other, s2);
                        check_themed(*canvas, *other, log, look_name(look) + " " + shot.name + (wide ? " (wide)" : ""), shot.name == "picker" || shot.name == "picker-rows" ? 316 : 0);
                    }
                    if (shot.name.rfind("dialog", 0) == 0 || shot.name.rfind("card-", 0) == 0 || shot.name.rfind("send-", 0) == 0 || shot.name == "studio-keyboard") {   // the card covers the screen under it: only its own texts count
                        s.confirm = {}; s.qwerty = {}; s.sendEditor = {}; s.trackRack = {}; s.renderDialog = {}; s.audioDrivers = {}; s.extraSynths = {}; s.trashBox = {}; s.loading = {};
                        s.fxHelper = {}; s.mapPicker = {}; s.instrumentPicker = {}; s.helpOpen = s.helpFull = false; s.firstBeat = {};
                        s.sampleEditor.levelEdit = {}; s.sampleEditor.stretchOpen = s.sampleEditor.showConfirmClose = false;
                        std::vector<Canvas::TextMark> under;
                        auto behind = std::make_unique<Canvas>();
                        behind->log_text(&under);
                        TrackerLayout().draw(*behind, s);
                        if (size == 1 && log.size() <= under.size()) fault(shot.name + ": no dialog drawn");
                        log.erase(log.begin(), log.begin() + std::ptrdiff_t(std::min(log.size(), under.size())));
                    }
                    if (shot.name == "song-status")   // the two-line message covers the scroll tab under it
                        log.erase(std::remove_if(log.begin(), log.end(), [](const Canvas::TextMark& m) { return m.text == "10"; }), log.end());
                    const std::string where = look_name(look) + " " + palette_at(pal).name + (side == 1 ? " left " : " right ") + shot.name + (wide ? " (wide)" : "");
                    check_line(log, *canvas, where, make_look(s.settings).pal.empty);
                    if (pal == 0) for (const auto& mark : log) if (mark.text.size() > 2 && mark.text.compare(mark.text.size() - 2, 2, "..") == 0) ++cut[shot.name + ": " + mark.text + (wide ? " wide" : "")];
                    if (argc > 2 && (pal == 0 || pal == look))
                        write_bmp(std::filesystem::path(argv[2]) / ((look == 5 ? "transit-" : look == 4 ? "desktop-" : look == 3 ? "pocket-" : look == 2 ? "field-" : look == 1 ? "tiles-" : "line-") + std::string(palette_at(pal).name) + (side == 1 ? "-left-" : "-right-") + shot.name + (wide ? "-wide" : "-43") + ".bmp"), *canvas);
                }
    }
    // Every synth's own names and values: each tab and part, on one dark and one light palette.
    int sheets = 0, shown = 0;
    for (const int look : looks)
    for (const int pal : {0, 4})
        for (int model = 0; model < studio::kMaxModels && only.size() < 2; ++model) {
            if (model >= 128 && !studio::folder_synth(model)) continue;
            set_design_width(pal != 0);
            auto project = song;
            AppState s;
            s.project = &project;
            s.settings.look = look;
            s.settings.lookSize = size;
            s.settings.lookPalette[look] = pal;
            s.settings.motion = MOTION_OFF;
            s.waveform = wave.data();
            const auto draw = [&](const std::string& name) {
                auto canvas = std::make_unique<Canvas>();
                TrackerLayout layout;
                std::vector<Canvas::TextMark> log;
                canvas->log_text(&log);
                layout.draw(*canvas, s);
                canvas->log_text(nullptr);
                const int before = failures;
                check_view(layout.big_view(), log, size, look_name(look) + " studio " + studio::model_name(model) + name + (pal ? " (wide)" : ""));
                check_line(log, *canvas, look_name(look) + " studio " + studio::model_name(model) + name + (pal ? " (wide)" : ""), make_look(s.settings).pal.empty);
                if (argc > 2 && failures > before && ++shown <= 6) write_bmp(std::filesystem::path(argv[2]) / ("fault-" + std::to_string(shown) + ".bmp"), *canvas);
                for (const auto& mark : log) if (mark.text.size() > 2 && mark.text.compare(mark.text.size() - 2, 2, "..") == 0) ++cut[mark.text + " y" + std::to_string(mark.at.y) + (pal ? " wide" : "")];
                ++sheets;
            };
            open_studio_synth(s, project.instruments[0]);
            s.studioModel = model;
            studio_sheet_open(s);
            if (!studio_sheet_active(s)) continue;
            for (int page = 0; page < studio_synth_page_count(s); ++page, studio_sheet_page(s, 1)) draw(" simple " + std::to_string(page));
            studio_sheet_open(s);
            studio_sheet_advanced(s, true);
            const StudioSheet sheet = studio_sheet(s);
            for (size_t tab = 0; tab < sheet.tabs.size(); ++tab, studio_sheet_page(s, 1))
                for (size_t part = 0; part < std::max<size_t>(1, sheet.parts[tab].size()); ++part, studio_sheet_part(s, 1)) draw(" " + sheet.tabs[tab] + " " + std::to_string(part));
        }
    for (const auto& [text, times] : no_cursor) std::printf("no cursor  %s\n", text.c_str());
    for (const auto& [text, times] : too_wide) std::printf("too wide  %s\n", text.c_str());
    for (const auto& [text, times] : cut) std::printf("cut  %s  x%d\n", text.c_str(), times);
    check(sheets > 1000 || only.size() > 1, "every synth's Studio pages were drawn");
    set_design_width(false);
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
