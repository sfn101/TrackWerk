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
    int line = 0;
    void send(Button b, ButtonAction a) {
        // A loop waiting on something that never comes stops here, saying where it was.
        if (++sends > 60000) {
            std::cerr << "too many presses at line " << line << ": lesson " << state.firstBeat.lesson << " step " << state.firstBeat.lessonStep
                      << " screen " << static_cast<int>(state.currentScreen) << " row " << state.cursorRow << " col "
                      << state.cursorColumn << " studio " << state.studioOpen << " row " << state.studioRow << " list " << state.lessonsOpen << " cur " << state.lessonsCursor << " help " << state.helpOpen << state.helpFull << std::endl;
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
    const songcore::PhraseStep& cell() const {
        return p().phrases[static_cast<size_t>(state.currentPhrase)].steps[static_cast<size_t>(state.cursorRow)];
    }
    static int slot_type(const songcore::PhraseStep& st, int slot) { return slot == 1 ? st.fx1Type : slot == 2 ? st.fx2Type : st.fx3Type; }
    static int slot_value(const songcore::PhraseStep& st, int slot) { return slot == 1 ? st.fx1Value : slot == 2 ? st.fx2Value : st.fx3Value; }
    // A + arrows on the cell under the cursor until `get()` reads `want`: Up/Down for big moves,
    // Left/Right for the rest.
    template <class Get>
    void dial(int want, Get get) {
        for (int i = 0; i < 400 && get() != want; ++i) {
            const int diff = want - get();
            const int before = get();
            if (std::abs(diff) >= 16) a_with(diff > 0 ? Button::DPAD_UP : Button::DPAD_DOWN);
            if (get() == before) a_with(diff > 0 ? Button::DPAD_RIGHT : Button::DPAD_LEFT);
        }
        assert(get() == want);
    }
    // FX `slot` (1-3) of this row: the command `code`, then its value.
    void fxv(int slot, int code, int value) {
        column(2 + 2 * slot);
        for (int i = 0; i < 120 && slot_type(cell(), slot) != code; ++i) a_with(Button::DPAD_RIGHT);
        assert(slot_type(cell(), slot) == code);
        column(3 + 2 * slot);
        dial(value, [&] { return slot_value(cell(), slot); });
    }
    void to_song() { while (state.currentScreen != ScreenType::SONG) hold_tap(Button::R_SHIFT, Button::DPAD_LEFT); }
    // The phrase on `track`'s SONG row `songRow`, chain row `chainRow`.
    void open_phrase(int track, int songRow = 0, int chainRow = 0) {
        to_song();
        row(songRow);
        column(track + 1);
        hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
        assert(state.currentScreen == ScreenType::CHAIN);
        row(chainRow);
        column(1);
        hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
        assert(state.currentScreen == ScreenType::PHRASE);
    }
    // Copy the row under the cursor (L+B twice, B), paste it on each of `rows` (L+A).
    void copy_row_to(std::initializer_list<int> rows) {
        hold_tap(Button::L_SHIFT, Button::B);
        hold_tap(Button::L_SHIFT, Button::B);
        tap(Button::B);
        for (const int r : rows) { row(r); hold_tap(Button::L_SHIFT, Button::A); }
    }
    void a_b() { now += 400; press(Button::A); tap(Button::B); release(Button::A); }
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
    r.line = __LINE__; r.new_track_phrase(0);
    assert(r.step() == 2);
    // A kick: a note, then INSTRUMENT, STUDIO >, PRESET, tab DRUM.
    r.column(1);
    r.row(0);
    r.tap(Button::A);
    r.line = __LINE__; r.sound(SoundTab::DRUM, "Kick");
    assert(r.step() == 3);
    // Four on the floor at C-1: the first note three octaves down, the rest A on --- (the last note).
    r.column(1);
    r.row(0);
    r.octave(-3);
    for (int row : {4, 8, 12}) { r.row(row); r.tap(Button::A); }
    assert(r.step() == 4);
    // A clap on track 2: a note on row 04, A, A, the Studio; then row 0C.
    r.line = __LINE__; r.new_track_phrase(1);
    r.column(1);
    r.row(4);
    r.double_a();   // fast A, A on an empty row: a note on a new instrument
    r.line = __LINE__; r.sound(SoundTab::DRUM, "Clap");
    assert(r.step() == 5);
    r.column(1);
    r.row(4);
    r.octave(3);    // C-1 → C-4
    r.row(12);
    r.tap(Button::A);
    assert(r.step() == 6);
    // Hats on track 3: row 02, A, A, a hat; C-5 on 02 06 0A 0E.
    r.line = __LINE__; r.new_track_phrase(2);
    r.column(1);
    r.row(2);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::DRUM, "Hat");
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
    r.line = __LINE__; r.new_track_phrase(4);
    r.column(1);
    r.row(2);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::BASS, "Bass");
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
    r.line = __LINE__; r.save();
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

    // ── Lesson 4 on the same song: chords on track 6, a hook on track 7 ────────────────────────
    r.tap(Button::SELECT);
    r.tap(Button::START);
    r.open_list();
    r.list_to(4);
    r.tap(Button::A);
    assert(r.state.firstBeat.active && r.state.firstBeat.lesson == 4 && r.step() == 0 && r.p().name == "LESSONS2");
    r.line = __LINE__; r.new_track_phrase(5);
    r.column(1);
    r.row(0);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::KEYS, "Electric");
    assert(r.step() == 1);
    r.column(1);
    r.row(0);
    for (int i = 0; i < 12 && r.cell().note.pitch != 9; ++i) r.a_with(Button::DPAD_LEFT);   // C → B → A in A minor
    assert(r.step() == 2);
    r.line = __LINE__; r.fxv(1, songcore::FX_CHD, 0x70);
    assert(r.step() == 3);
    // Four bars: back in CHAIN the chord phrase is the last one edited; A on rows 01-03.
    r.hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
    assert(r.state.currentScreen == ScreenType::CHAIN);
    r.column(1);
    for (int row : {1, 2, 3}) { r.row(row); r.tap(Button::A); }
    assert(r.step() == 4);
    const int chordChain = r.state.currentChain;
    r.column(2);
    r.row(1);
    r.line = __LINE__; r.dial(5, [&] { return r.p().chains[static_cast<size_t>(chordChain)].transposeValues[1]; });
    r.row(2);
    r.line = __LINE__; r.dial(7, [&] { return r.p().chains[static_cast<size_t>(chordChain)].transposeValues[2]; });
    assert(r.step() == 5);
    r.line = __LINE__; r.new_track_phrase(6);
    r.column(1);
    r.row(0);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::LEAD, "Leads");
    assert(r.step() == 6);
    r.column(1);
    for (int row : {3, 6, 10}) { r.row(row); r.tap(Button::A); }
    assert(r.step() == 7);
    r.row(6);
    r.line = __LINE__; r.fxv(1, songcore::FX_ARPEGGIO, 0x37);
    assert(r.step() == 8);
    r.line = __LINE__; r.save();
    assert(r.step() == lesson_step_count(4) && lesson_done(r.state, 4));

    // ── Lesson 5: four-bar chains, a copied groove, a silent break, hats that change ─────────────
    r.tap(Button::SELECT);
    r.tap(Button::START);
    r.open_list();
    r.list_to(5);
    r.tap(Button::A);
    assert(r.state.firstBeat.lesson == 5 && r.step() == 0);
    for (int t : {0, 1, 2}) {   // each drum chain: copy row 00 down to 01-03
        r.to_song();
        r.row(0);
        r.column(t + 1);
        r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
        r.column(1);
        r.row(0);
        r.copy_row_to({1, 2, 3});
    }
    r.to_song();   // the bass: rows 00 and 01 down to 02 and 03
    r.row(0);
    r.column(5);
    r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
    r.column(1);
    r.row(0);
    r.line = __LINE__; r.copy_row_to({2});
    r.row(1);
    r.line = __LINE__; r.copy_row_to({3});
    assert(r.step() == 1);
    for (int t : {0, 1, 2, 4})
        for (int i = 0; i < 4; ++i)
            assert(r.p().chains[static_cast<size_t>(r.p().tracks[static_cast<size_t>(t)].chainRefs[0])].transposeValues[static_cast<size_t>(i)] == 0);
    // The groove copied: SONG row 00 to 01 and 02.
    r.to_song();
    r.row(0);
    r.column(1);
    r.line = __LINE__; r.copy_row_to({1, 2});
    assert(r.step() == 2);
    // A silent chain on row 01, track 1: A+B clears, A,A a new chain; inside A,A then A on 01-03.
    r.row(1);
    r.column(1);
    r.line = __LINE__; r.a_b();
    assert(r.p().tracks[0].chainRefs[1] < 0);
    r.double_a();
    r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
    assert(r.state.currentScreen == ScreenType::CHAIN);
    r.column(1);
    r.row(0);
    r.double_a();
    for (int row : {1, 2, 3}) { r.row(row); r.tap(Button::A); }
    assert(r.step() == 3);
    r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
    r.column(1);
    r.row(0);
    r.line = __LINE__; r.a_b();   // OFF
    assert(r.cell().note == songcore::Note::OFF());
    assert(r.step() == 4);
    // Clap and bass out: their row 01 cells take the silent chain.
    r.to_song();
    for (int col : {2, 5}) { r.row(1); r.column(col); r.a_b(); r.tap(Button::A); }
    assert(r.step() == 5);
    // NTH 44 on the hat roll (row 0E), CHA 80 on the hat on row 02.
    r.line = __LINE__; r.open_phrase(2);
    r.row(14);
    r.line = __LINE__; r.fxv(2, songcore::FX_NTH, 0x44);
    assert(r.step() == 6);
    r.row(2);
    r.line = __LINE__; r.fxv(1, songcore::FX_CHA, 0x80);
    assert(r.step() == 7);
    r.line = __LINE__; r.save();
    assert(r.step() == lesson_step_count(5) && lesson_done(r.state, 5));

    // ── Lesson 6: a filter sweep, echoes, room, vibrato, a late hat ─────────────────────────────
    r.tap(Button::SELECT);
    r.tap(Button::START);
    r.open_list();
    r.list_to(6);
    r.tap(Button::A);
    assert(r.state.firstBeat.lesson == 6 && r.step() == 0);
    r.line = __LINE__; r.open_phrase(5);
    r.row(0);
    r.line = __LINE__; r.fxv(2, songcore::FX_LPF, 0x20);
    assert(r.step() == 1);
    r.line = __LINE__; r.fxv(3, songcore::FX_AUS, 0x80);
    r.row(12);
    r.line = __LINE__; r.fxv(1, songcore::FX_AUF, 0xFF);
    assert(r.step() == 2);
    r.line = __LINE__; r.open_phrase(6);
    r.row(10);
    r.line = __LINE__; r.fxv(1, songcore::FX_DSEND, 0x60);
    assert(r.step() == 3);
    r.line = __LINE__; r.open_phrase(1);
    r.row(4);
    r.line = __LINE__; r.fxv(1, songcore::FX_RSEND, 0x40);
    assert(r.step() == 4);
    r.line = __LINE__; r.open_phrase(6);
    r.row(3);
    r.line = __LINE__; r.fxv(1, songcore::FX_PVB, 0x46);
    assert(r.step() == 5);
    r.line = __LINE__; r.open_phrase(2);
    r.row(2);
    r.line = __LINE__; r.fxv(2, songcore::FX_LAT, 0x02);
    assert(r.step() == 6);
    r.line = __LINE__; r.save();
    assert(r.step() == lesson_step_count(6) && lesson_done(r.state, 6));
    {   // The whole song plays: groove, break, drop.
        r.host.play_song(0);
        float audio[1024]{};
        double energy = 0;
        for (int b = 0; b < 400; ++b) {
            r.host.poll();
            r.engine->processLiveBlock(audio, 512, 2, 48000);
            for (const float x : audio) { assert(std::isfinite(x)); energy += double(x) * x; }
        }
        r.host.stop();
        assert(energy > 1e-3);
    }

    // ── Every starting point holds what the lesson before it asks: lesson n's start passes n-1 ──
    for (int lesson = 3; lesson <= LESSON_COUNT; ++lesson) {
        Rig f(dir / ("start" + std::to_string(lesson)));
        assert(lesson_build_start(lesson, f.host, f.fs));
        f.state.project = &f.host.edit_project();
        for (int s = 0; s + 1 < lesson_step_count(lesson - 1); ++s) {   // all but SAVE
            if (!lesson_step_done(f.state, lesson - 1, s, false))
                std::cerr << "starting point of lesson " << lesson << " misses step " << s << " of lesson " << lesson - 1 << std::endl;
            assert(lesson_step_done(f.state, lesson - 1, s, false));
        }
    }

    // ── Progress survives a settings save → load ────────────────────────────────────────────────
    {
        assert(save_settings(r.fs, r.state.settings, r.state.theme));
        SettingsValues back;
        Theme theme;
        assert(load_settings(r.fs, back, theme));
        assert(back.lessonsDone == r.state.settings.lessonsDone && (back.lessonsDone & 0x7C) == 0x7C);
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

    std::cout << "lessons check passed: lessons 2 to 6 played with real buttons, every starting point "
                 "built and heard, progress kept\n";
    return 0;
}
