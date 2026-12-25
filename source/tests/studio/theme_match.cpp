// pttheme-match: draws the app's own screens with the song, the cursor and the colours of DESKTOP's approved
// drawings (specs/themes/), so the two can be laid over each other. A picture tool, not a check.
// usage: pttheme-match <picture folder>
#include "songcore/effects.h"
#include "songcore/project_io.h"
#include "studio/synth.h"
#include "ui/layout.h"
#include "ui/look_dx.h"
#include "ui/modules/instrument_editor.h"
#include "ui/studio.h"
#include "ui/studio_sheet.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

using namespace pt::ui;
namespace sc = songcore;

namespace {
constexpr int kLook = 4;

void write_bmp(const std::filesystem::path& path, const Canvas& c) {
    const int w = DESIGN_W, h = DESIGN_H, stride = (w * 3 + 3) & ~3;
    std::vector<uint8_t> out(54 + static_cast<size_t>(stride) * h);
    const auto put = [&](size_t at, uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) out[at + i] = uint8_t(v >> (8 * i)); };
    out[0] = 'B'; out[1] = 'M';
    put(2, uint32_t(out.size()), 4); put(10, 54, 4); put(14, 40, 4);
    put(18, uint32_t(w), 4); put(22, uint32_t(h), 4); put(26, 1, 2); put(28, 24, 2);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            put(54 + static_cast<size_t>(y) * stride + x * 3, c.pixels()[static_cast<size_t>(h - 1 - y) * w + x] & 0xffffffu, 3);
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
}

int chain_at(int r, int t) {
    static const int len[8] = {11, 10, 11, 9, 8, 7, 10, 5}, from[8] = {0, 1, 0, 2, 3, 4, 1, 6};
    if (r < from[t] || r >= from[t] + len[t] || (t == 5 && r == 6)) return -1;
    return t * 4 + ((r - from[t]) / 2) % 4;
}

sc::Project song() {
    sc::Project p = sc::make_default_project();
    p.name = "Sunset Drive";
    p.tempo = 120;
    static const int volume[8] = {0xD0, 0xC4, 0x9A, 0x88, 0x70, 0x8C, 0xA4, 0x60};
    for (int t = 0; t < 8; ++t) {
        p.tracks[size_t(t)].volume = volume[t];
        p.tracks[size_t(t)].chainRefs.assign(256, -1);
        for (int r = 0; r < 16; ++r) p.tracks[size_t(t)].chainRefs[size_t(r)] = chain_at(r, t);
    }
    for (int i = 0; i < 32; ++i) if (i != 19) p.chains[size_t(i)].phraseRefs[0] = i;   // 19 stays empty: the drawing's hollow chain
    struct { int phrase, tsp; } const chain[8] = {{0x1A, 0}, {0x1A, 0}, {0x1B, 0}, {0x1C, 5}, {0x1A, 0}, {0x1A, 3}, {0x20, 0}, {0x1C, -5}};
    for (int i = 0; i < 8; ++i) {
        p.chains[10].phraseRefs[size_t(i)] = chain[i].phrase;
        p.chains[10].transposeValues[size_t(i)] = chain[i].tsp;
    }
    struct Row { int note, octave, volume, fx, value; };
    static const Row rows[16] = {{0, 3, 0x7F, sc::FX_ARPEGGIO, 0x37}, {-1}, {3, 3, 0x60}, {-1, 0, 0, sc::FX_VOLUME, 0x40}, {7, 3, 0x7F}, {-1},
                                 {10, 3, 0x58, sc::FX_PSL, 0x20}, {-1}, {0, 4, 0x7F, sc::FX_DSEND, 0x30}, {-1}, {-1, 0, 0, sc::FX_CUT, 0x08}, {7, 3, 0x60},
                                 {5, 3, 0x7F}, {-1}, {3, 3, 0x50, sc::FX_REPEAT, 0x02}, {-2}};
    for (int id : {0x1A, 0x1B, 0x1C, 0x20})
        for (int i = 0; i < 16; ++i) {
            auto& s = p.phrases[size_t(id)].steps[size_t(i)];
            const Row& r = rows[i];
            if (r.note >= 0) s.note = sc::Note{r.note, r.octave}, s.instrument = 5, s.volume = r.volume;
            if (r.note == -2) s.note = sc::Note::OFF();
            s.fx1Type = r.fx; s.fx1Value = r.value;
        }
    auto& ins = p.instruments[5];
    ins.name = "Glass Lead";
    ins.volume = 0xFF; ins.pan = 0x80; ins.detune = 0x80; ins.drive = 0x22;
    ins.filterType = "lp"; ins.filterCut = 0x9A; ins.filterRes = 0x40;
    ins.reverbSend = 0x28; ins.delaySend = 0x10; ins.eqSlot = 2;
    ins.loopMode = "fwd"; ins.loopStart = 0x20; ins.loopEnd = 0xE0;
    ins.modSlots[0].type = sc::ModType::ADSR; ins.modSlots[0].dest = sc::ModDest::FILTER_CUTOFF; ins.modSlots[0].amount = 0xA8;
    ins.modSlots[1].type = sc::ModType::LFO; ins.modSlots[1].dest = sc::ModDest::PITCH; ins.modSlots[1].amount = 0x58;
    ins.modSlots[2].type = sc::ModType::LFO; ins.modSlots[2].dest = sc::ModDest::PAN; ins.modSlots[2].amount = 0x90;
    p.reverbWet = 0x40; p.delayWet = 0x2C; p.masterEqSlot = 1; p.ottDepth = 0x20; p.limiterPreGain = 0x40;
    return p;
}

struct Shot { const char* name; ScreenType screen; std::function<void(AppState&)> set; };
}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) return std::puts("usage: pttheme-match <picture folder> [theme number, 4 = DESKTOP]"), 1;
    const int look = argc > 2 ? std::clamp(std::atoi(argv[2]), 0, 5) : kLook;
    static const Argb drawn[LOOK_COLORS] = {0xFF2C6E72, 0xFFF3EBDC, 0xFF20292B, 0xFF59605C, 0xFFAFA796, 0xFF7CCBB4, 0xFF8DB3EE,
                                            0xFFEDC962, 0xFFEF94AC, 0xFFBAA5EB, 0xFFF2A372, 0xFF7FC5DD, 0xFFB4CB70};
    const auto studio = [](AppState& s, bool advanced) {
        s.currentInstrument = 3;
        auto& ins = s.project->instruments[3];
        open_studio_synth(s, ins);
        s.studioModel = 166;
        s.studioHarmonics = 0x60; s.studioTimbre = 0x9A; s.studioMorph = 0x40;
        s.studioPlace.low = advanced ? 0 : 1;
        if (advanced) studio_sheet_advanced(s, true), studio_sheet_page(s, 1);
    };
    const std::vector<Shot> shots = {
        {"song", ScreenType::SONG, [](AppState& s) { s.cursorRow = 4; s.cursorColumn = 3; }},
        {"chain", ScreenType::CHAIN, [](AppState& s) { s.cursorRow = 4; s.cursorColumn = 1; }},
        {"phrase", ScreenType::PHRASE, [](AppState& s) { s.cursorRow = 4; s.cursorColumn = 1; }},
        {"instrument", ScreenType::INSTRUMENT, [](AppState& s) { const auto at = instrument_grid_cursor(s.project->instruments[size_t(s.currentInstrument)].instrumentType, InstrumentCell::FREQ, 0); s.instrumentCursorRow = at.row; s.instrumentCursorColumn = at.column; }},
        {"mixer", ScreenType::MIXER, [](AppState& s) { s.mixerCursorColumn = 2; }},
        {"studio", ScreenType::PHRASE, [&](AppState& s) { studio(s, false); }},
        {"studio-advanced", ScreenType::PHRASE, [&](AppState& s) { studio(s, true); }},
        {"sampler", ScreenType::SAMPLE_EDITOR, [](AppState& s) {
            SampleEditorState& e = s.sampleEditor;
            e.sampleName = "BREAK 01"; e.sampleFilePath = "BREAK 01.WAV"; e.totalFrames = 96000; e.sampleRate = 48000;
            e.hasStereoData = true; e.selectionStart = 24000; e.selectionEnd = 30000;
            for (int i = 0; i < 620; ++i) {
                const float v = std::exp(-float(i % 78) * .05f) * (.5f + .5f * std::fabs(std::sin(float(i) * 1.7f)));
                e.waveformData.push_back(-v); e.waveformData.push_back(v * .9f);
            }
            e.sliceMethod = 0; e.sliceIndex = 2;
            e.selectionStart = 0; e.selectionEnd = e.totalFrames; e.playbackPosition = .41f;
            e.transientMarkers = {12000, 24000, 29952, 48000, 60000, 72000, 77952, 86976};
            const auto rows = SampleEditorModule::page_rows(e, e.page);
            e.cursorRow = rows[1][0].row; e.cursorCol = rows[1][0].col;
        }},
        {"sounds", ScreenType::INSTRUMENT, [](AppState& s) {
            s.studioOpen = true; s.currentInstrument = 3;
            auto& p = s.studioSynthPicker;
            p.mode = StudioSynthPickerMode::Preset; p.tab = SoundTab::ALL; p.rows[size_t(SoundTab::ALL)] = 3;
            s.soundLibrary.found = true;
            static const char* const of[][3] = {{"Glass Keys", "FM 4-op", "KEYS"}, {"Night Bass", "Pico OB", "BASS"}, {"Paper Bells", "Rings", "KEYS"},
                                                {"Warm Brass", "OB Poly", "BRASS"}, {"Soft Choir", "Formant", "PADS"}};
            for (int i = 0; i < 248; ++i) s.soundLibrary.entries[size_t(SoundTab::ALL)].push_back({"Synths/" + std::to_string(i) + ".pti", of[i % 5][1], of[i % 5][0], of[i % 5][2]});
            s.soundLibrary.scanned.fill(true);
            s.settings.soundFavorites = {"Synths/1.pti", "Synths/3.pti"};
        }},
    };
    static std::vector<float> wave(4096);
    for (size_t i = 0; i < wave.size(); ++i) wave[i] = .6f * std::sin(float(i) * .05f);
    for (const bool wide : {false, true}) {
        set_design_width(wide);
        for (const Shot& shot : shots) {
            auto project = std::make_unique<sc::Project>(song());
            auto s = std::make_unique<AppState>();
            s->project = project.get();
            s->settings.look = look;
            if (look == kLook) std::copy(drawn, drawn + LOOK_COLORS, s->settings.lookColors[look]);
            s->theme = theme_from_look(make_look(s->settings), s->theme.visualizerType);
            s->settings.keyBar = true; s->settings.firstBeatDone = true; s->settings.motion = MOTION_OFF;
            s->waveform = wave.data();
            s->isPlaying = true;
            s->currentScreen = shot.screen;
            s->currentChain = 10; s->currentPhrase = 0x1A; s->currentInstrument = 5;
            s->songCursorRow = 4; s->songCursorColumn = 3; s->chainCursorRow = 4;
            static const int notes[8][2] = {{0, 3}, {4, 2}, {8, 4}, {-1}, {2, 3}, {9, 3}, {-1}, {5, 1}};
            for (int t = 0; t < 8; ++t) {
                const float l = notes[t][0] >= 0 ? project->tracks[size_t(t)].volume / 255.f * (.5f + .06f * float(t * 5 % 7)) : 0;
                s->trackPeaks[t * 2] = l; s->trackPeaks[t * 2 + 1] = l * .93f;
                if (notes[t][0] >= 0) s->trackNotes[t].pitch = notes[t][0], s->trackNotes[t].octave = notes[t][1];
                s->playheads[t].songRow = 2;
            }
            s->playheads[2].chainId = 10; s->playheads[2].chainRow = 2; s->playheads[2].phraseId = 0x1A; s->playheads[2].step = 2;
            s->masterPeaks[0] = .7f; s->masterPeaks[1] = .64f;
            s->masterMaximum[0] = s->masterMaximum[1] = s->limiterInputMaximum = .7f;
            shot.set(*s);
            auto canvas = std::make_unique<Canvas>();
            TrackerLayout().draw(*canvas, *s);
            write_bmp(std::filesystem::path(argv[1]) / (std::string(shot.name) + (wide ? "-wide.bmp" : "-43.bmp")), *canvas);
        }
    }
    return 0;
}
