// The song's own chords and the CHORD screen (specs/chord-editor.md). Portable, no assert: CI runs it on
// Linux and Windows.
#include "chord-preview.h"
#include "songcore/chords.h"
#include "songcore/effects.h"
#include "songcore/project_io.h"
#include "songcore/project_ops.h"
#include "songcore/voice_derive.h"
#include "ui/chord_io.h"
#include "ui/harmony.h"
#include "ui/help_text.h"
#include "ui/modules/chord_editor.h"
#include "ui/navigation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const std::string& what) {
    std::printf("%s: %s\n", ok ? "ok  " : "FAIL", what.c_str());
    if (!ok) ++failures;
}

// The fixed table and voicing CHD played before chords were song data, copied as they were.
struct OldShape { int count; int semitones[4]; };
constexpr OldShape OLD[16] = {
    {3, {0, 4, 7}},     {3, {0, 3, 7}},     {3, {0, 2, 7}},      {3, {0, 5, 7}},
    {3, {0, 3, 6}},     {3, {0, 4, 8}},     {4, {0, 4, 7, 11}},  {4, {0, 3, 7, 10}},
    {4, {0, 4, 7, 10}}, {4, {0, 4, 7, 9}},  {4, {0, 3, 7, 9}},   {4, {0, 4, 7, 14}},
    {4, {0, 3, 7, 14}}, {4, {0, 4, 11, 14}}, {4, {0, 3, 10, 14}}, {4, {0, 3, 10, 17}},
};
void old_voicing(int value, int out[4]) {
    const OldShape& c = OLD[(value >> 4) & 0x0F];
    const int base = c.count, inversion = value & 0x03, layout = (value >> 2) & 0x03;
    for (int i = 0; i < base; ++i) out[i] = c.semitones[i];
    for (int s = 0; s < inversion; ++s) { songcore::chord_sort(out, base); out[0] += 12; }
    songcore::chord_sort(out, base);
    if (base == 3) out[3] = out[0] + 12;
    if (layout == 1)      out[2] -= 12;
    else if (layout == 2) out[1] -= 12;
    else if (layout == 3) { out[0] -= 12; out[3] += 12; }
    songcore::chord_sort(out, 4);
}

songcore::Project loaded(const std::string& text) {
    songcore::Project p = songcore::parse_project(songcore::json::parse(text));
    songcore::normalize_and_migrate(p);
    return p;
}

void old_songs() {
    using namespace songcore;
    const Project p = loaded("{\"version\":3,\"tempo\":120}");
    check(p.chords.size() == 64 && p.chords[7].name == "MINOR 7", "an old song opens with bank 1 the old 16 chords");
    bool same = true;
    for (int v = 0; v < 256; ++v) {
        int a[4], b[4];
        old_voicing(v, a);
        chord_voicing(song_chord_shape(p, v), v, b);
        for (int i = 0; i < 4; ++i) same &= a[i] == b[i];
    }
    check(same, "every CHD byte plays the same four notes as the old fixed table");
    const std::string text = serialize_project(p);
    check(text.find("\"chords\"") == std::string::npos, "an untouched song saves no chords");
    Project fresh;
    new_project(fresh);
    check(fresh.chords.size() == 64 && fresh.chords[0].name == "MAJOR" && fresh.chords[15].name == "MINOR 11",
          "a new song starts with the 16 built-in chords in the old order");
    check(fresh.chords[16].name == "OCTAVE" && fresh.chords[30].name == "CLUSTER" && fresh.chords[31].name.empty() &&
              fresh.chords[63].notes == std::vector<int>({0}),
          "bank 2 holds the other built-in chords, banks 3 and 4 are empty");
}

// CH2, CH3, CH4: the same xy as CHD, on banks 2-4.
void banks() {
    using namespace songcore;
    check(FX_CH2 == 0x80 && FX_CH3 == 0x81 && FX_CH4 == 0x82 && effect_name(FX_CH3) == "CH3",
          "the bank commands hold the codes of specs/command-codes.md");
    check(chord_ref(FX_CHD, 0x35) == 0x35 && chord_ref(FX_CH4, 0x35) == 0x335 && chord_ref_slot(0x335) == 0x33,
          "CH4 3y names chord 03 of bank 4, slot 33");
    Project p;
    new_project(p);
    p.chords[0x33].notes = {0, 3, 7};
    p.chords[0x33].name  = "MINE";
    const ChordShape c = song_chord_shape(p, chord_ref(FX_CH4, 0x30));
    check(c.count == 3 && c.semitones[1] == 3 && chord_name(p, chord_ref(FX_CH4, 0x30)) == "MINE",
          "CH4 plays the bank 4 chord, with its name");
    check(chord_name(p, chord_ref(FX_CH3, 0x50)) == "CHORD 25", "an empty slot is named by its number");

    PhraseStep st;
    st.fx1Type = FX_CH2;
    st.fx1Value = 0x21;
    check(resolve_step_params(st, 0, 1.0f).chordValue.value_or(-1) == 0x121, "the sequencer reads CH2 as bank 2");

    p.phrases[1].steps[3].fx2Type = FX_CH4;
    p.phrases[1].steps[3].fx2Value = 0x30;
    check(pt::ui::chord_usage(p, 0x33) == 1 && pt::ui::chord_usage(p, 0x03) == 0, "the header counts CH4 for its own slot");
    const std::string text = serialize_project(p);
    const Project back = loaded(text);
    check(back.chords[0x33].name == "MINE" &&
              back.phrases[1].steps[3].fx2Type == FX_CH4,
          "bank 4 chords and CH4 steps survive a save");

    pt::ui::ChordModule m;
    Chord ch(0);
    auto r = m.handle_input(ch, 0x15, 0, pt::ui::CHORD_BANK_ROW, 0, pt::ui::InputAction::set_value(3));
    check(r.newSlot == 0x35, "BANK keeps the slot inside the bank");
    r = m.handle_input(ch, 0x35, 0, pt::ui::CHORD_SLOT_ROW, 0, pt::ui::InputAction::set_value(9));
    check(r.newSlot == 0x39, "SLOT keeps the bank");
}

// LEG is 0x43, the code CH4 first had: both in one song keep their own code and act as themselves, and a
// code past 0x7F reaches the engine's table bytes whole.
struct TableBytes {
    std::vector<uint8_t> row;
    void loadTable(int, const uint8_t* d) { row.assign(d, d + 128); }
};

void leg_beside_banks() {
    using namespace songcore;
    Project p;
    new_project(p);
    PhraseStep& st = p.phrases[2].steps[4];
    st.fx1Type = FX_LEG; st.fx1Value = 0x06;
    st.fx2Type = FX_CH4; st.fx2Value = 0x35;
    TableRow& row = p.tables[1].rows[7];
    row.fx1Type = FX_CH4; row.fx1Value = 0x35;
    row.fx3Type = FX_LEG; row.fx3Value = 0x06;
    const Project back = loaded(serialize_project(p));
    const PhraseStep& b = back.phrases[2].steps[4];
    const TableRow& r = back.tables[1].rows[7];
    check(b.fx1Type == FX_LEG && b.fx2Type == FX_CH4 && r.fx1Type == FX_CH4 && r.fx3Type == FX_LEG && FX_LEG == 0x43,
          "LEG and CH4 in one song survive a save, in a phrase and a table");
    const auto params = resolve_step_params(b, 0, 1.0f);
    check(params.legatoTicks.value_or(-1) == 6 && params.chordValue.value_or(-1) == 0x335,
          "each acts as itself: LEG a 6-tick slide, CH4 a bank 4 chord");
    PhraseStep only;
    only.fx1Type = FX_LEG; only.fx1Value = 0x35;
    check(!resolve_step_params(only, 0, 1.0f).chordValue.has_value(), "LEG alone plays no chord");
    TableBytes bytes;
    push_table(bytes, back, 1);
    check(bytes.row[7 * 8 + 2] == 0x82 && bytes.row[7 * 8 + 3] == 0x35 && bytes.row[7 * 8 + 6] == 0x43,
          "the engine gets both codes from a table row");
    bool inert = true;
    for (int code : {FX_CHD, FX_CH2, FX_CH3, FX_CH4}) {
        PhraseStep s;
        s.fx1Type = code; s.fx3Type = FX_LEG;
        inert &= chord_legato_inert_slot(s) == 3;
        s.fx1Type = FX_LEG; s.fx3Type = code;
        inert &= chord_legato_inert_slot(s) == 3;
    }
    check(inert, "over MIDI OUT the leftmost of LEG and any bank's chord acts");
    bool listed = true;
    for (int code : {FX_CH2, FX_CH3, FX_CH4, FX_LEG})
        listed &= EFFECT_TYPES[effect_type_index(code)] == code && effect_value_max(code) == 255;
    check(listed, "stepping the cell reaches all four, over the full xy");
}

void editing() {
    using namespace songcore;
    Project p = loaded("{\"version\":3}");
    p.chords[2].notes = {0, 3, 7, 11};   // SUS2 becomes minor-major 7
    int n[4];
    chord_voicing(song_chord_shape(p, 0x20), 0x20, n);
    check(n[0] == 0 && n[1] == 3 && n[2] == 7 && n[3] == 11, "an edited chord changes what its CHD plays");
    p.chords[3].notes = {0, 5, 9};
    chord_voicing(song_chord_shape(p, 0x30), 0x30, n);
    check(n[3] == 12, "a three-note chord doubles its root an octave up");
    bool sorted = true;
    for (int y = 0; y < 16; ++y) {
        chord_voicing(song_chord_shape(p, 0x20 | y), 0x20 | y, n);
        for (int i = 1; i < 4; ++i) sorted &= n[i - 1] <= n[i];
    }
    check(sorted, "all 16 voicings work on an edited chord");
    p.chords[4].notes = {0};
    chord_voicing(song_chord_shape(p, 0x40), 0x40, n);
    check(n[0] == 0 && n[1] == 12 && n[2] == 24 && n[3] == 36, "a one-note chord plays its octaves");

    // The screen's edits: A+B clears a note and the ones below move up; the root never clears.
    pt::ui::ChordModule m;
    Chord c(7);   // MINOR 7: 0 3 7 10
    auto r = m.handle_input(c, 7, 0, pt::ui::CHORD_NOTE_ROW + 1, 0, pt::ui::InputAction{pt::ui::ActionType::DELETE, 0});
    check(r.modified && r.cleared == 3 && c.notes == std::vector<int>({0, 7, 10}), "A+B on NOTE 2 closes the gap");
    check(pt::ui::chord_returning_note(c, 3) == 3 && pt::ui::chord_returning_note(c, 7) == 8,
          "A on a -- row brings the cleared note back, never one the chord has");
    r = m.handle_input(c, 7, 0, pt::ui::CHORD_NOTE_ROW, 0, pt::ui::InputAction{pt::ui::ActionType::DELETE, 0});
    check(!r.modified && c.notes.size() == 3, "the root cannot be cleared");
    r = m.handle_input(c, 7, 0, pt::ui::CHORD_NOTE_ROW + 1, 0, pt::ui::InputAction::set_value(99));
    check(c.notes[1] == CHORD_NOTE_MAX && CHORD_NOTE_MAX == 36, "a note stops at +36, three octaves");
    r = m.handle_input(c, 7, 0, pt::ui::CHORD_NOTE_ROW + 1, 0, pt::ui::InputAction::set_value(10));
    check(c.notes[1] == 9, "a note the chord already has is skipped, the way the press went");
    r = m.handle_input(c, 7, 0, pt::ui::CHORD_NOTE_ROW + 1, 0, pt::ui::InputAction::set_value(24));
    check(chord_differs_from_its_name(c), "an edited preset shows its star");
    r = m.handle_input(c, 7, 0, pt::ui::CHORD_NAME_ROW, 0, pt::ui::InputAction::set_value(20));
    check(c.name == "7 FLAT 9" && c.notes == std::vector<int>({0, 7, 10, 13}), "NAME picks a built-in chord");
    check(CHORD_PRESET_COUNT == 31, "31 built-in chords: the old 16, Plaits' 7 and 8 more");
    bool distinct = true;
    for (int i = 0; i < CHORD_PRESET_COUNT; ++i)
        for (int j = i + 1; j < CHORD_PRESET_COUNT; ++j) {
            Chord a(0), b(0);
            chord_apply_preset(a, i);
            chord_apply_preset(b, j);
            distinct &= a.notes != b.notes && a.name != b.name;
        }
    check(distinct, "no two built-in chords share a name or notes");

    // KEYS: A adds a key in order, takes a lit one away, keeps the root, stops at four.
    Chord k(0);   // MAJOR 0 4 7
    using pt::ui::ChordKeyResult;
    check(pt::ui::chord_toggle_key(k, 2) == ChordKeyResult::ADDED && k.notes == std::vector<int>({0, 2, 4, 7}),
          "A on a key adds the note, low to high");
    check(pt::ui::chord_toggle_key(k, 30) == ChordKeyResult::FULL, "a fifth note is refused");
    check(pt::ui::chord_toggle_key(k, 4) == ChordKeyResult::REMOVED && k.notes == std::vector<int>({0, 2, 7}),
          "A on a lit key takes it away");
    check(pt::ui::chord_toggle_key(k, 0) == ChordKeyResult::ROOT, "the root stays");
    check(pt::ui::chord_toggle_key(k, 1) == ChordKeyResult::ADDED && pt::ui::chord_toggle_key(k, 36) == ChordKeyResult::FULL,
          "a cluster is allowed; four notes is the limit");
    check(chord_interval_name(14) == "9" && chord_interval_name(30) == "b19" && chord_interval_name(0) == "R",
          "interval names past two octaves");
}

void files() {
    using namespace songcore;
    Project p = loaded("{\"version\":3}");
    p.chords[5].name  = "MY CHORD";
    p.chords[5].notes = {0, 2, 5, 9};
    const std::string text = serialize_project(p);
    const json saved = json::parse(text);
    check(saved["chords"].size() == 64, "a song with its own chords saves all 64");
    const Project back = loaded(text);
    check(back.chords[5].name == "MY CHORD" && back.chords[5].notes == p.chords[5].notes &&
              serialize_project(back) == text,
          "song chords survive SAVE and LOAD");

    const Project bad = loaded("{\"version\":4,\"chords\":[{\"name\":\"WAY TOO LONG A NAME\",\"notes\":[5,-3,99,"
                               "1,1,1,1,1,1,1,1,1,1,1,1,1]},{\"notes\":[]}]}");
    check(bad.chords[0].notes.size() == CHORD_FILE_NOTES && bad.chords[0].notes[0] == 0 &&
              bad.chords[0].notes[1] == 0 && bad.chords[0].notes[2] == CHORD_NOTE_MAX,
          "a damaged chord list is cut and clamped");
    check(bad.chords[0].name.size() == static_cast<size_t>(CHORD_NAME_MAX), "a long name is cut to 12");
    check(bad.chords[1].notes == std::vector<int>({0}) && bad.chords[2].name == "SUS2",
          "an empty list is the root; missing chords are the built-ins");

    Chord c(9);
    c.name = "SIXTH";
    c.notes = {0, 4, 9};
    Chord read(3);
    check(pt::ui::parse_chord_text(pt::ui::serialize_chord(c), read) && read.id == 3 && read.name == "SIXTH" &&
              read.notes == c.notes,
          ".ptc save and load, keeping the slot");
    Chord untouched(3);
    check(!pt::ui::parse_chord_text("{\"version\":2,\"minReader\":2,\"notes\":[0,4]}", untouched) &&
              untouched.name == "SUS4",
          "a .ptc from a newer TrackWerk is refused and changes nothing");
    check(!pt::ui::parse_chord_text("{\"version\":1,\"name\":\"X\"}", untouched), "a .ptc with no notes is refused");
}

void usage_and_screen() {
    using namespace songcore;
    Project p = loaded("{\"version\":3}");
    p.phrases[0].steps[0].fx1Type  = FX_CHD; p.phrases[0].steps[0].fx1Value  = 0x35;
    p.phrases[4].steps[9].fx2Type  = FX_CHD; p.phrases[4].steps[9].fx2Value  = 0x30;
    p.phrases[4].steps[10].fx2Type = FX_CHD; p.phrases[4].steps[10].fx2Value = 0x40;
    p.tables[1].rows[2].fx3Type    = FX_CHD; p.tables[1].rows[2].fx3Value    = 0x3C;
    check(pt::ui::chord_usage(p, 3) == 3 && pt::ui::chord_usage(p, 4) == 1 && pt::ui::chord_usage(p, 0) == 0,
          "the header counts every CHD that uses the chord");

    using pt::ui::ScreenType;
    pt::ui::NavState s{ScreenType::SCALE, 2, false};
    check(pt::ui::navigate_up(s).screen == ScreenType::CHORD, "R+UP on SCALE reaches CHORD");
    s.currentScreen = ScreenType::CHORD;
    check(pt::ui::navigate_down(s).screen == ScreenType::SCALE, "R+DOWN on CHORD goes back to SCALE");
    check(pt::ui::SCREEN_GRID[4][2] == ScreenType::CHORD && pt::ui::navigate_up(s).screen == ScreenType::MIXER,
          "CHORD sits under PHRASE where EFFECTS was: R+UP goes to MIXER");
    check(pt::ui::navigate_left(s).screen == ScreenType::CHAIN && pt::ui::navigate_right(s).screen == ScreenType::INSTRUMENT,
          "R+LEFT/RIGHT on CHORD step onto the main row beside, as EFFECTS did");
    int dx = 0, dy = 0;
    pt::ui::nav_slide(ScreenType::SCALE, ScreenType::CHORD, dx, dy);
    bool slides = dx == 0 && dy == -1;
    pt::ui::nav_slide(ScreenType::CHORD, ScreenType::SCALE, dx, dy);
    slides &= dx == 0 && dy == 1;
    pt::ui::nav_slide(ScreenType::SONG, ScreenType::VISUALIZER, dx, dy);
    slides &= dx == -1 && dy == 0;
    pt::ui::nav_slide(ScreenType::VISUALIZER, ScreenType::SONG, dx, dy);
    slides &= dx == 1 && dy == 0;
    pt::ui::nav_slide(ScreenType::PHRASE, ScreenType::MIXER, dx, dy);
    slides &= dx == 0 && dy == 1;
    check(slides, "the wrap and VI slide the way the button went");

    bool helped = true;
    for (int row = 0; row < pt::ui::CHORD_ROW_COUNT; ++row)
        for (int col = 0; col < pt::ui::CHORD_NAME_COL_COUNT; ++col)
            helped &= pt::ui::detail::chord_cell_topic(row, col) != pt::ui::HelpTopic::NONE;
    check(helped, "every CHORD row has its SELECT help");
}

// The preview player: the shipped notes parse with their loops, the made sounds exist, four voices
// sound, and stop fades them out.
void preview() {
    auto read = [](const std::string& rel, std::string& out) {
        std::ifstream f(std::string(PT_TREE) + "/content/" + rel, std::ios::binary);
        if (!f) return false;
        out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        return true;
    };
    const auto bank = pt::load_chord_preview_sounds(read);
    bool full = static_cast<int>(bank.size()) == pt::CHORD_SOUND_COUNT;
    for (const auto& s : bank) full &= s.notes.size() == 2;
    check(full, "every built-in sound has its two notes");
    check(bank[6].notes[0].loopEnd > bank[6].notes[0].loopStart && bank[3].notes[1].loopEnd > 0 && bank[0].notes[0].loopEnd == 0 &&
              bank[2].notes[0].loopEnd > 0,
          "organ and pad loop, piano rings out");

    const auto made = pt::load_chord_preview_sounds(nullptr);
    check(made[1].notes.size() == 2 && made[2].notes.size() == 2 && made[0].notes.empty(),
          "without content/ only the made sounds play, and nothing breaks");

    pt::ChordPreviewNote n;
    std::string bad;
    read("Preview/Chords/piano-c4.wav", bad);
    bad[34] = 8;   // 8-bit
    check(!pt::parse_preview_wav(bad, n) && !pt::parse_preview_wav("RIFF", n), "a broken file is refused");

    pt::ChordPreview player;
    player.install(bank);
    const int midi[4] = {60, 64, 67, 71};
    std::vector<float> out(2 * 4410, 0.0f);
    player.play(4, midi, 4);
    player.render(out.data(), 4410, 2, 44100.0f);
    float peak = 0.0f;
    for (float v : out) peak = std::max(peak, std::fabs(v));
    check(peak > 0.05f && peak < 1.0f, "four voices sound, below clipping");
    player.stop();
    for (int b = 0; b < 3; ++b) {
        std::fill(out.begin(), out.end(), 0.0f);
        player.render(out.data(), 4410, 2, 44100.0f);
    }
    peak = 0.0f;
    for (float v : out) peak = std::max(peak, std::fabs(v));
    check(peak == 0.0f, "stop fades the chord out");
}
// Studio's Harmony: a loaded .ptc lands in bank 3, then 4, and WRITE PHRASE names the bank's command.
void harmony() {
    using namespace songcore;
    Project p;
    new_project(p);
    pt::ui::HarmonyState h;
    h.slot = 1;
    h.slots[1].chord = 0x02;   // voicing 2
    Chord mine(0);
    mine.name  = "MINE";
    mine.notes = {0, 2, 7};
    bool ok = pt::ui::harmony_take_chord(h, p, mine) && p.chords[0x20].name == "MINE" && p.chords[0x20].id == 0x20 &&
              h.slots[1].chord == (0x20 << 4 | 2);
    ok &= pt::ui::harmony_take_chord(h, p, mine) && chord_slot_empty(p.chords[0x21]);   // the same file: reused
    mine.name = "OTHER";
    ok &= pt::ui::harmony_take_chord(h, p, mine) && p.chords[0x21].name == "OTHER";
    check(ok, "Harmony puts a chord file in the first empty slot of bank 3, once");
    for (int i = 0x20; i < POOL_CHORDS; ++i) p.chords[i].name = "FULL";
    mine.name = "LATE";
    check(!pt::ui::harmony_take_chord(h, p, mine) && !h.status.empty(), "banks 3 and 4 full: refused, and said");
    h.count = 4;
    h.instrument = 0;
    h.slots[0].chord = 0x30;               // CHD 3y
    h.slots[1].chord = (0x21 << 4) | 2;    // CH3 12
    h.slots[2].chord = (0x3F << 4);        // CH4 F0
    h.slots[3].chord = (0x1E << 4) | 1;    // CH2 E1
    Phrase phrase;
    phrase.steps.resize(PHRASE_ROWS);
    check(pt::ui::harmony_fill_phrase(h, phrase) &&
          phrase.steps[0].fx1Type == FX_CHD && phrase.steps[0].fx1Value == 0x30 &&
          phrase.steps[4].fx1Type == FX_CH3 && phrase.steps[4].fx1Value == 0x12 &&
          phrase.steps[8].fx1Type == FX_CH4 && phrase.steps[8].fx1Value == 0xF0 &&
          phrase.steps[12].fx1Type == FX_CH2 && phrase.steps[12].fx1Value == 0xE1,
          "WRITE PHRASE writes CHD, CH2, CH3 or CH4 for the chord's bank");
}
}  // namespace

int main() {
    old_songs();
    banks();
    leg_beside_banks();
    editing();
    files();
    usage_and_screen();
    preview();
    harmony();
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
