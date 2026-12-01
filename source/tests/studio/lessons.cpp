// ptlessons-check: the lessons course (ui/lessons.h, specs/help-and-lessons.md phase C) played with real
// buttons, the way the cards say: help → START opens the LESSONS list, A opens a lesson; every step of
// lessons 2 and 3 must tick off by the action alone. Lesson 3 is also opened with START (a fresh copy),
// so its starting point is built, saved and loaded back, and plays sound. Progress survives a settings
// save → load.
// usage: ptlessons-check <new run directory>
#include "audio-engine.h"
#include "songcore/effects.h"
#include "songcore/host.h"
#include "songcore/project_io.h"
#include "songcore/scales.h"
#include "ui/button_mapper.h"
#include "ui/first_beat.h"
#include "ui/input_dispatcher.h"
#include "ui/layout.h"
#include "ui/lessons.h"
#include "ui/modules/project_editor.h"
#include "ui/modules/scale_editor.h"
#include "ui/settings_row_layout.h"
#include "ui/settings_store.h"
#include "ui/sound_browser.h"
#include "ui/std_filesystem.h"
#include "ui/studio.h"

#include <cassert>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <memory>

#ifndef PT_TREE
#error "PT_TREE must name the source tree (for the factory presets)"
#endif

using namespace pt::ui;
namespace fsys = std::filesystem;

namespace {

struct Rig {
    std::unique_ptr<AudioEngine> engine = std::make_unique<AudioEngine>();
    songcore::SongcoreHost host{engine.get(), 48000};
    AppState state;
    StdFileSystem fs;
    InputDispatcher dispatch;
    MapperState mapper;
    uint64_t now = 1000;
    ButtonMods held;
    explicit Rig(const fsys::path& dir) : fs((dir / "data").string()), dispatch(state, host, fs) {
        host.new_project();
        state.project = &host.edit_project();
        state.currentScreen = ScreenType::SONG;
        const fsys::path from = fsys::path(PT_TREE) / "factory/Presets/Instruments" / kSoundPackFolder;
        fsys::copy(from, fsys::path(fs.instruments_directory()) / kSoundPackFolder, fsys::copy_options::recursive);
    }
    void set(Button b, bool down) {
        switch (b) {
            case Button::A: held.a = down; break;
            case Button::B: held.b = down; break;
            case Button::L_SHIFT: held.l = down; break;
            case Button::R_SHIFT: held.r = down; break;
            case Button::SELECT: held.select = down; break;
            default: break;
        }
    }
    int sends = 0;
    void send(Button b, ButtonAction a) {
        // A loop waiting on something that never comes stops here, saying where it was.
        if (++sends > 60000) {
            std::cerr << "too many presses: lesson " << state.firstBeat.lesson << " step " << state.firstBeat.lessonStep
                      << " screen " << static_cast<int>(state.currentScreen) << " row " << state.cursorRow << " col "
                      << state.cursorColumn << " studio " << state.studioOpen << " row " << state.studioRow << std::endl;
            std::abort();
        }
        now += 40;
        dispatch.set_now(static_cast<long long>(now));
        const ButtonEvent e{b, a, held};
        if (!studio_button(e, state, host, *engine, fs)) handle_button(e, dispatch, mapper, now);
        state.isPlaying = host.is_playing();
        first_beat_poll(state, state.isPlaying);
    }
    void press(Button b) { set(b, true); send(b, ButtonAction::PRESSED); }
    void release(Button b) { send(b, ButtonAction::RELEASED); set(b, false); }
    void tap(Button b) { if (b == Button::A) now += 400; press(b); release(b); }
    void hold_tap(Button mod, Button b) { press(mod); tap(b); release(mod); }
    void a_with(Button b) { now += 400; press(Button::A); tap(b); release(Button::A); }
    void double_a() { now += 400; press(Button::A); release(Button::A); press(Button::A); release(Button::A); }
    int step() const { return state.firstBeat.lessonStep; }
    const songcore::Project& p() const { return host.project(); }

    void open_list() {
        tap(Button::SELECT);
        assert(state.helpOpen || state.helpFull);
        tap(Button::START);
        assert(state.lessonsOpen);
    }
    void list_to(int lesson) {
        while (state.lessonsCursor + 1 > lesson) tap(Button::DPAD_UP);
        while (state.lessonsCursor + 1 < lesson) tap(Button::DPAD_DOWN);
    }
    void column(int c) {
        while (state.cursorColumn < c) tap(Button::DPAD_RIGHT);
        while (state.cursorColumn > c) tap(Button::DPAD_LEFT);
    }
    void row(int r) {
        while (state.cursorRow < r) tap(Button::DPAD_DOWN);
        while (state.cursorRow > r) tap(Button::DPAD_UP);
    }
    void project_row(ProjectRow want) {
        for (int i = 0; i < 40 && state.projectCursorRow != static_cast<int>(want); ++i)
            tap(project_display_index(static_cast<ProjectRow>(state.projectCursorRow)) < project_display_index(want)
                    ? Button::DPAD_DOWN : Button::DPAD_UP);
        assert(state.projectCursorRow == static_cast<int>(want));
        for (int i = 0; i < 8 && state.projectCursorColumn < 1; ++i) tap(Button::DPAD_RIGHT);
        for (int i = 0; i < 8 && state.projectCursorColumn > 1; ++i) tap(Button::DPAD_LEFT);
        assert(state.projectCursorColumn == 1);
    }
    // On a PHRASE note: A, A gives it a new instrument; R + Right opens it; STUDIO >, PRESET, a sound
    // from `tab` whose pack path holds `word`, A to use it, A again to keep it; B back to PHRASE.
    void sound(SoundTab tab, const char* word) {
        hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
        assert(state.currentScreen == ScreenType::INSTRUMENT);
        for (int i = 0; i < 4; ++i) tap(Button::DPAD_DOWN);   // STUDIO >
        tap(Button::A);
        assert(state.studioOpen && state.studioTab == 0);
        while (state.studioRow < 2) tap(Button::DPAD_DOWN);
        while (state.studioRow > 2) tap(Button::DPAD_UP);
        tap(Button::A);   // PRESET
        auto& picker = state.studioSynthPicker;
        assert(studio_synth_picker_open(state) && picker.mode == StudioSynthPickerMode::Preset);
        while (picker.tab != tab) tap(static_cast<int>(picker.tab) < static_cast<int>(tab) ? Button::DPAD_RIGHT : Button::DPAD_LEFT);
        const auto& list = state.soundLibrary.entries[static_cast<size_t>(tab)];
        assert(!list.empty());
        for (int i = 0; i < 400; ++i) {
            const int at = picker.rows[static_cast<size_t>(tab)];
            if (list[static_cast<size_t>(at)].key.find(word) != std::string::npos) break;
            tap(Button::DPAD_DOWN);
        }
        assert(list[static_cast<size_t>(picker.rows[static_cast<size_t>(tab)])].key.find(word) != std::string::npos);
        tap(Button::A);   // use
        tap(Button::A);   // keep
        assert(!studio_synth_picker_open(state));
        while (state.studioOpen) tap(Button::B);
        hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
        assert(state.currentScreen == ScreenType::PHRASE);
    }
    // From SONG: a new chain on `track` (column track + 1), a new phrase in it, into the phrase.
    void new_track_phrase(int track) {
        while (state.currentScreen != ScreenType::SONG) hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
        row(0);
        column(track + 1);
        double_a();
        hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
        assert(state.currentScreen == ScreenType::CHAIN);
        row(0);
        column(1);
        double_a();
        hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
        assert(state.currentScreen == ScreenType::PHRASE);
    }
    // NOTE column: `octaves` A + Up (or Down when negative) on the note under the cursor.
    void octave(int octaves) {
        for (int i = 0; i < std::abs(octaves); ++i) a_with(octaves > 0 ? Button::DPAD_UP : Button::DPAD_DOWN);
    }
    // The FX column of this row: A + Right through the commands until `fx`.
    void fx(int code) {
        column(4);
        const auto& st = [&]() -> const songcore::PhraseStep& {
            return p().phrases[static_cast<size_t>(state.currentPhrase)].steps[static_cast<size_t>(state.cursorRow)];
        };
        for (int i = 0; i < 120 && st().fx1Type != code; ++i) a_with(Button::DPAD_RIGHT);
        assert(st().fx1Type == code);
    }
    void save() {
        while (state.currentScreen != ScreenType::SONG) hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
        hold_tap(Button::R_SHIFT, Button::DPAD_UP);
        assert(state.currentScreen == ScreenType::PROJECT);
        project_row(ProjectRow::PROJECT);
        tap(Button::A);   // SAVE
    }
};

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2 || fsys::exists(argv[1])) {
        std::cerr << "usage: ptlessons-check <new run directory>\n";
        return 2;
    }
    const fsys::path dir = argv[1];
    fsys::create_directories(dir);
    Rig r(dir / "a");

    // ── The list: help → START; it starts on the first lesson not done; B closes it ──────────────
    r.open_list();
    assert(r.state.lessonsCursor == 0 && !r.state.firstBeat.active);
    {
        TrackerLayout l;
        Canvas c;
        l.draw(c, r.state);   // drawn over help, nothing more to check than that it draws
    }
    r.tap(Button::B);
    assert(!r.state.lessonsOpen && !r.state.helpOpen && !r.state.helpFull);

    // ── Lesson 2 from an ordinary song: its own new project, LESSONS, on SONG ────────────────────
    r.open_list();
    r.list_to(2);
    r.tap(Button::A);
    assert(r.state.firstBeat.active && r.state.firstBeat.lesson == 2 && r.step() == 0);
    assert(r.p().name == "LESSONS" && r.state.currentScreen == ScreenType::SONG && !r.state.lessonsOpen);

    // Tempo 122: R + Up to PROJECT, TEMPO, A + Left six times.
    r.hold_tap(Button::R_SHIFT, Button::DPAD_UP);
    r.project_row(ProjectRow::TEMPO);
    while (r.p().tempo > 122) r.a_with(Button::DPAD_LEFT);
    assert(r.step() == 1);
    // Track 1: a chain, a phrase, into it.
    r.hold_tap(Button::R_SHIFT, Button::DPAD_DOWN);
    assert(r.state.currentScreen == ScreenType::SONG);
    r.new_track_phrase(0);
    assert(r.step() == 2);
    // A kick: a note, then INSTRUMENT, STUDIO >, PRESET, tab DRUM.
    r.column(1);
    r.row(0);
    r.tap(Button::A);
    r.sound(SoundTab::DRUM, "Kick");
    assert(r.step() == 3);
    // Four on the floor at C-1: the first note three octaves down, the rest A on --- (the last note).
    r.column(1);
    r.row(0);
    r.octave(-3);
    for (int row : {4, 8, 12}) { r.row(row); r.tap(Button::A); }
    assert(r.step() == 4);
    // A clap on track 2: a note on row 04, A, A, the Studio; then row 0C.
    r.new_track_phrase(1);
    r.column(1);
    r.row(4);
    r.double_a();   // fast A, A on an empty row: a note on a new instrument
    r.sound(SoundTab::DRUM, "Clap");
    assert(r.step() == 5);
    r.column(1);
    r.row(4);
    r.octave(3);    // C-1 → C-4
    r.row(12);
    r.tap(Button::A);
    assert(r.step() == 6);
    // Hats on track 3: row 02, A, A, a hat; C-5 on 02 06 0A 0E.
    r.new_track_phrase(2);
    r.column(1);
    r.row(2);
    r.double_a();
    r.sound(SoundTab::DRUM, "Hat");
    assert(r.step() == 7);
    r.column(1);
    r.row(2);
    r.octave(1);    // C-4 → C-5
    for (int row : {6, 10, 14}) { r.row(row); r.tap(Button::A); }
    assert(r.step() == 8);
    // Accents: VOL on row 06, A + Down.
    r.row(6);
    r.column(2);
    r.a_with(Button::DPAD_DOWN);
    assert(r.step() == 9);
    // The roll: RPT on the last hat.
    r.row(14);
    r.fx(songcore::FX_REPEAT);
    assert(r.step() == 10);
    // Swing 57.
    r.hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
    r.hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
    r.hold_tap(Button::R_SHIFT, Button::DPAD_UP);
    assert(r.state.currentScreen == ScreenType::PROJECT);
    r.project_row(ProjectRow::SWING);
    while (r.p().swing < 57) r.a_with(Button::DPAD_RIGHT);
    assert(r.step() == 11);
    // Save: it keeps its LESSONS name; the lesson is done and ticked in the settings.
    r.project_row(ProjectRow::PROJECT);
    r.tap(Button::A);
    assert(r.step() == lesson_step_count(2) && lesson_done(r.state, 2));
    assert(fsys::exists(fsys::path(r.fs.projects_directory()) / "LESSONS.ptp"));
    r.tap(Button::SELECT);
    r.tap(Button::START);   // help → START on the finished card closes it
    assert(!r.state.firstBeat.active && !r.state.lessonsOpen);

    // ── Lesson 3 as a fresh copy (START in the list): its starting point is lesson 2's beat ─────
    r.open_list();
    assert(r.state.lessonsCursor == 0);   // the first one not done: First Beat was never played here
    r.list_to(3);
    r.tap(Button::START);
    assert(r.state.firstBeat.active && r.state.firstBeat.lesson == 3 && r.step() == 0);
    assert(r.p().name == "LESSONS2" && r.p().tempo == 122 && r.p().swing == 57);
    for (int i = 0; i < 3; ++i) assert(!songcore::instrument_is_free(r.p().instruments[static_cast<size_t>(i)]));
    {   // It plays: kick, clap and hat sound from the factory pack.
        r.host.play_song(0);
        float audio[1024]{};
        double energy = 0;
        for (int b = 0; b < 200; ++b) {
            r.host.poll();   // the shell's per-frame scheduling
            r.engine->processLiveBlock(audio, 512, 2, 48000);
            for (const float x : audio) { assert(std::isfinite(x)); energy += double(x) * x; }
        }
        r.host.stop();
        assert(energy > 1e-3);
    }
    // Key A minor: PHRASE, R + Up twice to SCALE; NAME A + Right to Minor, KEY A + Left to A.
    r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
    r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
    assert(r.state.currentScreen == ScreenType::PHRASE);
    r.hold_tap(Button::R_SHIFT, Button::DPAD_UP);
    r.hold_tap(Button::R_SHIFT, Button::DPAD_UP);
    assert(r.state.currentScreen == ScreenType::SCALE);
    for (int i = 0; i < 20 && r.state.scaleCursorRow > SCALE_NAME_ROW; ++i) r.tap(Button::DPAD_UP);
    for (int i = 0; i < 4 && r.state.scaleCursorColumn > SCALE_NAME_COL_NAME; ++i) r.tap(Button::DPAD_LEFT);
    assert(r.state.scaleCursorRow == SCALE_NAME_ROW && r.state.scaleCursorColumn == SCALE_NAME_COL_NAME);
    for (int i = 0; i < 40 && songcore::scale_mask(r.p().scales[0]) != 0x05ADu; ++i) r.a_with(Button::DPAD_RIGHT);
    r.tap(Button::DPAD_DOWN);
    assert(r.state.scaleCursorRow == SCALE_KEY_ROW);
    for (int i = 0; i < 12 && r.p().scaleKey != 9; ++i) r.a_with(Button::DPAD_LEFT);
    assert(r.step() == 1);
    // A bass on track 5: a note on row 02, A, A, tab BASS.
    r.new_track_phrase(4);
    r.column(1);
    r.row(2);
    r.double_a();
    r.sound(SoundTab::BASS, "Bass");
    assert(r.step() == 2);
    // The line: A on 02 (A-2), C, E, G on 06 0A 0E.
    r.column(1);
    r.row(2);
    r.octave(-2);                                   // C-4 → C-2
    for (int i = 0; i < 3; ++i) r.a_with(Button::DPAD_LEFT);   // C-2 → A-1 (the scale keeps it in A minor)
    for (int row : {6, 10, 14}) { r.row(row); r.tap(Button::A); r.a_with(Button::DPAD_RIGHT); }
    assert(r.step() == 3);
    // A second phrase: CHAIN row 01, A, A, into it, three notes.
    r.hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
    assert(r.state.currentScreen == ScreenType::CHAIN);
    r.row(1);
    r.column(1);
    r.double_a();
    r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
    assert(r.state.currentScreen == ScreenType::PHRASE);
    r.column(1);
    for (int row : {2, 6, 10}) { r.row(row); r.tap(Button::A); }
    assert(r.step() == 4);
    // An octave jump: the note on 0A an octave up.
    r.row(10);
    r.octave(1);
    assert(r.step() == 5);
    // PSL on it, KIL on row 06.
    r.fx(songcore::FX_PSL);
    assert(r.step() == 6);
    r.row(6);
    r.fx(songcore::FX_KILL);
    assert(r.step() == 7);
    // Save as LESSONS2, then load it back: the song is as the lesson left it.
    r.save();
    assert(r.step() == lesson_step_count(3) && lesson_done(r.state, 3));
    {
        std::string bytes;
        assert(r.fs.read_file(r.fs.projects_directory() + "/LESSONS2.ptp", bytes));
        const songcore::Project back = songcore::parse_project(songcore::json::parse(bytes));
        assert(back.name == "LESSONS2" && back.tempo == 122 && back.scaleKey == 9);
    }

    // ── On a course song, A carries on there: the steps done already tick off at once ───────────
    r.tap(Button::SELECT);
    r.tap(Button::START);   // ends the finished lesson
    r.open_list();
    r.list_to(3);
    r.tap(Button::A);
    assert(r.state.firstBeat.active && r.p().name == "LESSONS2" && r.step() == lesson_step_count(3));

    // ── Progress survives a settings save → load ────────────────────────────────────────────────
    {
        assert(save_settings(r.fs, r.state.settings, r.state.theme));
        SettingsValues back;
        Theme theme;
        assert(load_settings(r.fs, back, theme));
        assert(back.lessonsDone == r.state.settings.lessonsDone && (back.lessonsDone & 0x0C) == 0x0C);
        // None done: no key, so an older settings.json stays byte for byte.
        StdFileSystem fresh((dir / "fresh").string());
        assert(save_settings(fresh, SettingsValues{}, theme));
        std::string text;
        assert(fresh.read_file(fresh.settings_path(), text) && text.find("lessonsDone") == std::string::npos);
    }

    // ── Card texts: titles ≤ 32, the two lines ≤ 44 characters ─────────────────────────────────
    for (int lesson = 2; lesson <= LESSON_COUNT; ++lesson)
        for (int s = 0; s <= lesson_step_count(lesson); ++s) {
            const FirstBeatText t = lesson_text(lesson, s);
            assert(std::string(t.title).size() <= 32 && std::string(t.todo).size() <= 44 &&
                   std::string(t.keys).size() <= 44);
        }

    std::cout << "lessons check passed: lessons 2 and 3 played with real buttons, a fresh starting point "
                 "built and heard, progress kept\n";
    return 0;
}
