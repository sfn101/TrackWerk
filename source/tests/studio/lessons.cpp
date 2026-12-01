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
#include "ui/bundled_content.h"
#include "songcore/media_path.h"
#include "ui/modules/project_editor.h"
#include "ui/modules/scale_editor.h"
#include "ui/settings_row_layout.h"
#include "ui/settings_store.h"
#include "ui/sound_browser.h"
#include "ui/std_filesystem.h"
#include "ui/studio.h"

#include <algorithm>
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
    // L+Right `n` times on the cell under the cursor: the fill walks every 8, 6, 4, 3, 2, 1 rows.
    void fill(int n) { for (int i = 0; i < n; ++i) hold_tap(Button::L_SHIFT, Button::DPAD_RIGHT); }
    // The note on `r` becomes `want`: A puts one on an empty row, then A + Up/Down by octaves and
    // A + Left/Right by the scale's steps.
    void set_note(int r, songcore::Note want) {
        column(1);
        row(r);
        if (!songcore::note_is_pitch(cell().note)) tap(Button::A);
        const int target = want.octave * 12 + want.pitch;
        auto at = [&] { return cell().note.octave * 12 + cell().note.pitch; };
        for (int i = 0; i < 60 && at() != target; ++i) {
            const int d = target - at();
            a_with(std::abs(d) >= 12 ? (d > 0 ? Button::DPAD_UP : Button::DPAD_DOWN) : (d > 0 ? Button::DPAD_RIGHT : Button::DPAD_LEFT));
        }
        assert(at() == target);
    }
    // L+B+A: the phrase under the CHAIN cursor copied to a new one.
    void clone() {
        now += 400;
        press(Button::L_SHIFT);
        press(Button::B);
        tap(Button::A);
        release(Button::B);
        release(Button::L_SHIFT);
    }
    // R+Right from PHRASE to the note's INSTRUMENT; the cell on `row`, `col` dialled to `want`; back.
    void instrument_cell(int row, int col, int want, bool reverb) {
        hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
        assert(state.currentScreen == ScreenType::INSTRUMENT);
        for (int i = 0; i < 40 && state.instrumentCursorRow != row; ++i)
            tap(state.instrumentCursorRow < row ? Button::DPAD_DOWN : Button::DPAD_UP);
        for (int i = 0; i < 8 && state.instrumentCursorColumn != col; ++i)
            tap(state.instrumentCursorColumn < col ? Button::DPAD_RIGHT : Button::DPAD_LEFT);
        assert(state.instrumentCursorRow == row && state.instrumentCursorColumn == col);
        const auto& ins = p().instruments[static_cast<size_t>(state.currentInstrument)];
        dial(want, [&] { return reverb ? ins.reverbSend : ins.delaySend; });
        hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
    }
    // The song plays for `blocks` × 512 frames and is heard.
    bool hears(int blocks) {
        host.play_song(0);
        float audio[1024]{};
        double energy = 0;
        for (int b = 0; b < blocks; ++b) {
            host.poll();
            engine->processLiveBlock(audio, 512, 2, 48000);
            for (const float x : audio) { if (!std::isfinite(x)) return false; energy += double(x) * x; }
        }
        host.stop();
        return energy > 1e-3;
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
    // Tempo 120.
    r.hold_tap(Button::R_SHIFT, Button::DPAD_UP);
    r.project_row(ProjectRow::TEMPO);
    r.dial(120, [&] { return r.p().tempo; });
    assert(r.step() == 1);
    r.hold_tap(Button::R_SHIFT, Button::DPAD_DOWN);
    r.line = __LINE__; r.new_track_phrase(0);
    assert(r.step() == 2);
    // A kick: A on row 00, then the Studio's DRUM tab.
    r.column(1);
    r.row(0);
    r.tap(Button::A);
    r.line = __LINE__; r.sound(SoundTab::DRUM, "Kick");
    assert(r.step() == 3);
    // C-1, then L+Right three times: every 4th row.
    r.column(1);
    r.row(0);
    r.octave(-3);
    r.line = __LINE__; r.fill(3);
    assert(r.step() == 4);
    // A clap on track 2, rows 04 and 0C.
    r.line = __LINE__; r.new_track_phrase(1);
    r.column(1);
    r.row(4);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::DRUM, "Clap");
    assert(r.step() == 5);
    r.column(1);
    r.row(4);
    r.octave(3);    // A, A repeats the kick's C-1: C-4 is the clap's own note
    r.row(12);
    r.tap(Button::A);
    assert(r.step() == 6);
    // A closed hat on track 3: C-5, VOL 50, filled on every row; the off-beats VOL 7F.
    r.line = __LINE__; r.new_track_phrase(2);
    r.column(1);
    r.row(0);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::DRUM, "Closed");
    assert(r.step() == 7);
    r.column(1);
    r.row(0);
    r.octave(1);
    r.column(2);
    r.dial(0x50, [&] { return r.cell().volume; });
    r.column(1);
    r.line = __LINE__; r.fill(6);
    assert(r.step() == 8);
    r.column(2);
    for (int row : {2, 6, 10, 14}) { r.row(row); r.dial(0x7F, [&] { return r.cell().volume; }); }
    assert(r.step() == 9);
    // A conga on track 4: rows 03 06 0A 0B 0E.
    r.line = __LINE__; r.new_track_phrase(3);
    r.column(1);
    r.row(3);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::DRUM, "Conga");
    assert(r.step() == 10);
    r.column(1);
    r.row(3);
    r.octave(-2);   // the hat's C-5 down to C-3
    for (int row : {6, 10, 11, 14}) { r.row(row); r.tap(Button::A); }
    assert(r.step() == 11);
    // Swing 53.
    r.to_song();
    r.hold_tap(Button::R_SHIFT, Button::DPAD_UP);
    r.project_row(ProjectRow::SWING);
    r.dial(53, [&] { return r.p().swing; });
    assert(r.step() == 12);
    r.project_row(ProjectRow::PROJECT);
    r.tap(Button::A);   // SAVE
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
    assert(r.p().name == "LESSONS2" && r.p().tempo == 120 && r.p().swing == 53);
    for (int i = 0; i < 4; ++i) assert(!songcore::instrument_is_free(r.p().instruments[static_cast<size_t>(i)]));
    assert(r.hears(200));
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
    // A bass on track 5.
    r.line = __LINE__; r.new_track_phrase(4);
    r.column(1);
    r.row(0);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::BASS, "Bass");
    assert(r.step() == 2);
    // A-1, filled every 2nd row, 02 06 0A 0E an octave up.
    r.line = __LINE__; r.set_note(0, songcore::Note{9, 1});
    assert(r.step() == 3);
    r.column(1);
    r.row(0);
    r.line = __LINE__; r.fill(5);
    for (int row : {2, 6, 10, 14}) { r.row(row); r.octave(1); }
    assert(r.step() == 4);
    // Four bars, then TSP 05 08 07: A D F E.
    r.hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
    assert(r.state.currentScreen == ScreenType::CHAIN);
    const int bassChain = r.state.currentChain;
    r.column(1);
    for (int row : {1, 2, 3}) { r.row(row); r.tap(Button::A); }
    assert(r.step() == 5);
    r.column(2);
    const int tsp[] = {0, 5, 8, 7};
    for (int row : {1, 2, 3}) {
        r.row(row);
        r.dial(tsp[row], [&] { return r.p().chains[static_cast<size_t>(bassChain)].transposeValues[static_cast<size_t>(row)]; });
    }
    assert(r.step() == 6);
    r.line = __LINE__; r.save();
    assert(r.step() == lesson_step_count(3) && lesson_done(r.state, 3));
    {
        std::string bytes;
        assert(r.fs.read_file(r.fs.projects_directory() + "/LESSONS2.ptp", bytes));
        const songcore::Project back = songcore::parse_project(songcore::json::parse(bytes));
        assert(back.name == "LESSONS2" && back.tempo == 120 && back.scaleKey == 9);
    }

    // ── On a course song, A carries on there: the steps done already tick off at once ───────────
    r.tap(Button::SELECT);
    r.tap(Button::START);   // ends the finished lesson
    r.open_list();
    r.list_to(3);
    r.tap(Button::A);
    assert(r.state.firstBeat.active && r.p().name == "LESSONS2" && r.step() == lesson_step_count(3));

    // ── Lesson 4 on the same song: organ stabs on track 6, the lead on track 8 ──────────────────
    r.tap(Button::SELECT);
    r.tap(Button::START);
    r.open_list();
    r.list_to(4);
    r.tap(Button::A);
    assert(r.state.firstBeat.lesson == 4 && r.step() == 0 && r.p().name == "LESSONS2");
    r.line = __LINE__; r.new_track_phrase(5);
    r.column(1);
    r.row(2);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::CHORD, "Drawbar");
    assert(r.step() == 1);
    r.line = __LINE__; r.set_note(2, songcore::Note{9, 3});
    r.fxv(1, songcore::FX_CHD, 0x70);
    assert(r.step() == 2);
    r.fxv(2, songcore::FX_KILL, 0x05);
    assert(r.step() == 3);
    r.row(2);
    for (int col : {1, 4, 6}) { r.column(col); r.line = __LINE__; r.fill(3); }   // the note, CHD, KIL
    assert(r.step() == 4);
    // D7, Fmaj7, E7: chain row, A, L+B+A copies, then the root, the chord, refill.
    const struct { int row; songcore::Note root; int chd; } next[] = {{1, {2, 3}, 0x80}, {2, {5, 3}, 0x60}, {3, {4, 3}, 0x80}};
    for (const auto& n : next) {
        r.hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
        assert(r.state.currentScreen == ScreenType::CHAIN);
        r.column(1);
        r.row(n.row);
        r.tap(Button::A);
        const int before = r.p().chains[static_cast<size_t>(r.state.currentChain)].phraseRefs[static_cast<size_t>(n.row)];
        r.line = __LINE__; r.clone();
        assert(r.p().chains[static_cast<size_t>(r.state.currentChain)].phraseRefs[static_cast<size_t>(n.row)] != before);
        r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
        assert(r.state.currentScreen == ScreenType::PHRASE);
        r.line = __LINE__; r.set_note(2, n.root);
        r.fxv(1, songcore::FX_CHD, n.chd);
        r.row(2);
        for (int col : {1, 4}) { r.column(col); r.line = __LINE__; r.fill(3); }   // the new root, the new chord
        assert(r.step() == 4 + n.row);
    }
    // The lead on track 8: the hook E G A G E, then an answer and an ending in new phrases.
    r.line = __LINE__; r.new_track_phrase(7);
    r.column(1);
    r.row(0);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::LEAD, "Leads");
    assert(r.step() == 8);
    const struct { int row; songcore::Note n; } hook[] = {{0, {4, 5}}, {2, {7, 5}}, {4, {9, 5}}, {7, {7, 5}}, {10, {4, 5}}};
    for (const auto& h : hook) { r.line = __LINE__; r.set_note(h.row, h.n); }
    assert(r.step() == 9);
    r.hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
    r.column(1);
    r.row(0);
    r.copy_row_to({2});   // the hook again on chain row 02
    const struct { int chainRow; std::vector<std::pair<int, songcore::Note>> notes; } parts[] = {
        {1, {{0, {2, 5}}, {3, {4, 5}}, {6, {0, 5}}, {10, {9, 4}}}},
        {3, {{0, {2, 5}}, {3, {11, 4}}, {6, {4, 5}}}},
    };
    for (const auto& part : parts) {
        while (r.state.currentScreen != ScreenType::CHAIN) r.hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
        r.column(1);
        r.row(part.chainRow);
        r.double_a();
        r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
        assert(r.state.currentScreen == ScreenType::PHRASE);
        for (const auto& n : part.notes) { r.line = __LINE__; r.set_note(n.first, n.second); }
    }
    assert(r.step() == 10);
    r.line = __LINE__; r.save();
    assert(r.step() == lesson_step_count(4) && lesson_done(r.state, 4));

    // ── Lesson 5: strings, four-bar drums, the song rows ────────────────────────────────────────
    r.tap(Button::SELECT);
    r.tap(Button::START);
    r.open_list();
    r.list_to(5);
    r.tap(Button::A);
    assert(r.state.firstBeat.lesson == 5 && r.step() == 0);
    r.line = __LINE__; r.new_track_phrase(6);
    r.column(1);
    r.row(0);
    r.double_a();
    r.line = __LINE__; r.sound(SoundTab::PAD, "Ensemble");
    assert(r.step() == 1);
    r.line = __LINE__; r.set_note(0, songcore::Note{4, 4});
    assert(r.step() == 2);
    r.hold_tap(Button::R_SHIFT, Button::DPAD_LEFT);
    const int stringsChain = r.state.currentChain;
    r.column(1);
    for (int row : {1, 2, 3}) { r.row(row); r.tap(Button::A); }
    assert(r.step() == 3);
    r.column(2);
    const int guide[] = {0, 2, 0, 4};
    for (int row = 0; row < 4; ++row) {
        r.row(row);
        r.dial(guide[row], [&] { return r.p().chains[static_cast<size_t>(stringsChain)].transposeValues[static_cast<size_t>(row)]; });
    }
    assert(r.step() == 4);
    for (int t : {0, 1, 2, 3}) {   // each drum chain: row 00 copied to 01-03
        r.to_song();
        r.row(0);
        r.column(t + 1);
        r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
        r.column(1);
        r.row(0);
        r.line = __LINE__; r.copy_row_to({1, 2, 3});
    }
    assert(r.step() == 5);
    r.to_song();
    r.row(0);
    r.column(1);
    r.line = __LINE__; r.copy_row_to({1, 2, 3, 4, 5, 6});
    assert(r.step() == 6);
    // A silent chain on row 00, track 2.
    r.row(0);
    r.column(2);
    r.a_b();
    r.double_a();
    r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
    assert(r.state.currentScreen == ScreenType::CHAIN);
    r.column(1);
    r.row(0);
    r.double_a();
    for (int row : {1, 2, 3}) { r.row(row); r.tap(Button::A); }
    r.hold_tap(Button::R_SHIFT, Button::DPAD_RIGHT);
    r.column(1);
    r.row(0);
    r.a_b();   // OFF
    assert(r.step() == 7);
    // The intro, the verse and the break: the silent chain in their cells.
    r.to_song();
    const struct { int row; std::vector<int> cols; } rests[] = {{0, {4, 5, 6, 7, 8}}, {1, {7, 8}}, {4, {1, 2, 5, 8}}};
    int expect = 8;
    for (const auto& rest : rests) {
        for (const int col : rest.cols) { r.row(rest.row); r.column(col); r.a_b(); r.tap(Button::A); }
        assert(r.step() == expect++);
    }
    r.line = __LINE__; r.save();
    assert(r.step() == lesson_step_count(5) && lesson_done(r.state, 5));

    // ── Lesson 6: the strings open, echoes, room, vibrato ───────────────────────────────────────
    r.tap(Button::SELECT);
    r.tap(Button::START);
    r.open_list();
    r.list_to(6);
    r.tap(Button::A);
    assert(r.state.firstBeat.lesson == 6 && r.step() == 0);
    r.line = __LINE__; r.open_phrase(6, 2);
    r.row(0);
    r.fxv(1, songcore::FX_LPF, 0x30);
    assert(r.step() == 1);
    r.fxv(2, songcore::FX_AUS, 0x80);
    r.row(15);
    r.fxv(1, songcore::FX_AUF, 0xFF);
    assert(r.step() == 2);
    r.line = __LINE__; r.open_phrase(7, 2);
    r.column(1);
    r.row(0);
    r.line = __LINE__; r.instrument_cell(11, 3, 0x50, false);
    assert(r.step() == 3);
    r.line = __LINE__; r.open_phrase(1, 2);
    r.column(1);
    r.row(4);
    r.line = __LINE__; r.instrument_cell(11, 1, 0x40, true);
    assert(r.step() == 4);
    r.line = __LINE__; r.open_phrase(7, 2, 3);
    r.row(6);
    r.fxv(1, songcore::FX_PVB, 0x44);
    assert(r.step() == 5);
    r.line = __LINE__; r.save();
    assert(r.step() == lesson_step_count(6) && lesson_done(r.state, 6));
    assert(r.hears(600));   // the arranged song plays

    // ── Every starting point holds what the lesson before it asks: lesson n's start passes n-1 ──
    for (int lesson = 3; lesson <= LESSON_COUNT + 1; ++lesson) {   // 7: the finished song passes lesson 6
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

    // ── The bundled content: the demo songs and the lessons' samples land once, never over a user's file ──
    {
        StdFileSystem data((dir / "content-home").string());
        const fsys::path content = fsys::path(PT_TREE) / "content";
        auto read = [&](const std::string& rel, std::string& out) { return data.read_file((content / rel).string(), out); };
        std::string manifest;
        assert(read("MANIFEST.txt", manifest));
        const int files = static_cast<int>(std::count(manifest.begin(), manifest.end(), '\n')) - 1;
        int seen = 0;
        assert(seed_bundled_content(data, seen, read) == files && seen == 1);
        assert(seed_bundled_content(data, seen, read) == 0);   // once per version
        const std::string demo = data.projects_directory() + "/Demos/SUNSET-DRIVE.ptp";
        assert(data.write_file(demo, "mine"));
        seen = 0;
        assert(seed_bundled_content(data, seen, read) == 0);   // all there: nothing written
        std::string kept;
        assert(data.read_file(demo, kept) && kept == "mine");   // never over the user's file
        // Every sample Gymno Flip names is found on this device after the copy.
        std::string song;
        assert(data.read_file(data.projects_directory() + "/Demos/GYMNO-FLIP.ptp", song));
        const songcore::Project gymno = songcore::parse_project(songcore::json::parse(song));
        int samples = 0;
        for (const auto& ins : gymno.instruments) {
            if (!ins.sampleFilePath || ins.sampleFilePath->rfind("/@mutable/", 0) == 0) continue;
            const std::string tail = songcore::app_root_relative_tail(*ins.sampleFilePath);
            assert(!tail.empty() && fsys::exists(fsys::path(dir / "content-home") / tail));
            ++samples;
        }
        assert(samples >= 9);
        // A damaged manifest cannot write outside Projects/ and Samples/.
        StdFileSystem other((dir / "content-evil").string());
        auto evil = [&](const std::string& rel, std::string& out) {
            out = rel == "MANIFEST.txt" ? "version 5\nProjects/../escape.txt\nRenders/x/y.txt\nSamples/a/b/c.wav\nProjects/ok/fine.txt\n" : "x";
            return true;
        };
        seen = 0;
        assert(seed_bundled_content(other, seen, evil) == 1 && seen == 5);
        assert(!fsys::exists(dir / "escape.txt") && !fsys::exists(dir / "content-evil" / "escape.txt"));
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
