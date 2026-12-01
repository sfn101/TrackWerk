#include "ui/lessons.h"

#include "songcore/effects.h"
#include "songcore/host.h"
#include "songcore/model.h"
#include "songcore/scale_bank.h"
#include "ui/app_state.h"
#include "ui/canvas.h"
#include "ui/filesystem.h"
#include "ui/first_beat.h"
#include "ui/helpers.h"
#include "ui/sound_browser.h"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <set>
#include <string>

namespace pt::ui {

namespace {

using songcore::Phrase;
using songcore::PhraseStep;
using songcore::Project;

constexpr int KEY_A = 9;            // SCALE KEY: A
constexpr unsigned MINOR = 0x05ADu;  // songcore/scale_bank.h "Minor"
constexpr int KICK_TRACK = 0, CLAP_TRACK = 1, HAT_TRACK = 2, BASS_TRACK = 4;   // tracks 1, 2, 3, 5

// The phrases the song plays on `track` (every track when < 0), each once. Indices are range-checked:
// a song file is untrusted.
std::set<int> song_phrases(const Project& p, int track) {
    std::set<int> out;
    for (int t = 0; t < static_cast<int>(p.tracks.size()); ++t) {
        if (track >= 0 && t != track) continue;
        for (const int c : p.tracks[static_cast<size_t>(t)].chainRefs) {
            if (c < 0 || c >= static_cast<int>(p.chains.size())) continue;
            for (const int ph : p.chains[static_cast<size_t>(c)].phraseRefs)
                if (ph >= 0 && ph < static_cast<int>(p.phrases.size())) out.insert(ph);
        }
    }
    return out;
}
template <class F>
bool any_step(const Project& p, int track, F f) {
    for (const int ph : song_phrases(p, track))
        for (const auto& st : p.phrases[static_cast<size_t>(ph)].steps)
            if (f(st)) return true;
    return false;
}

// Each part has its track (kick 1, clap 2, hats 3, bass 5) and its own sound there: a loaded
// instrument that no track before it plays (A, A on a note gives it the next free slot). Judged by
// track, not by the sound's name: any factory kick, snap or hat counts.
bool own_sound(const Project& p, int track, int inst) {
    if (inst < 0 || inst >= static_cast<int>(p.instruments.size()) ||
        songcore::instrument_is_free(p.instruments[static_cast<size_t>(inst)]))
        return false;
    for (int t = 0; t < track; ++t)
        if (any_step(p, t, [&](const PhraseStep& st) { return songcore::note_is_pitch(st.note) && st.instrument == inst; }))
            return false;
    return true;
}
bool plays(const Project& p, const PhraseStep& st, int track) {
    return songcore::note_is_pitch(st.note) && own_sound(p, track, st.instrument);
}
bool has_sound(const Project& p, int track) {
    return any_step(p, track, [&](const PhraseStep& st) { return plays(p, st, track); });
}
// A phrase on `track` plays its sound on all `rows`.
bool track_rows(const Project& p, int track, std::initializer_list<int> rows) {
    for (const int ph : song_phrases(p, track)) {
        const Phrase& phrase = p.phrases[static_cast<size_t>(ph)];
        bool all = true;
        for (const int r : rows)
            all = all && r < static_cast<int>(phrase.steps.size()) && plays(p, phrase.steps[static_cast<size_t>(r)], track);
        if (all) return true;
    }
    return false;
}
bool has_fx(const PhraseStep& st, int fx) { return st.fx1Type == fx || st.fx2Type == fx || st.fx3Type == fx; }
int count_rows(const Phrase& ph, const Project& p, int track, bool offBeatOnly) {
    int n = 0;
    for (size_t r = 0; r < ph.steps.size(); ++r)
        if (plays(p, ph.steps[r], track) && (!offBeatOnly || r % 4 == 2)) ++n;
    return n;
}
int midi(const songcore::Note& n) { return n.octave * 12 + n.pitch; }

bool saved_as_lesson(const AppState& s) {
    return s.project && !s.project_dirty() && !s.projectPath.empty() && s.project->name == s.firstBeat.projectName;
}

// ── Lesson 2: drums that groove ──────────────────────────────────────────────────────────────────
enum L2 { TEMPO, TRACK1, KICK, FLOOR, CLAP, BACKBEAT, HAT, OFFBEAT, ACCENT, ROLL, SWING, SAVE2, L2_COUNT };
// ── Lesson 3: a bassline ────────────────────────────────────────────────────────────────────────
enum L3 { KEY, BASS, LINE, SECOND, OCTAVE, SLIDE, SHORT, SAVE3, L3_COUNT };

bool l2_done(const AppState& s, int step) {
    const Project& p = *s.project;
    switch (step) {
        case TEMPO: return p.tempo == 122;
        case TRACK1: return !song_phrases(p, 0).empty();
        case KICK: return has_sound(p, KICK_TRACK);
        case FLOOR: return track_rows(p, KICK_TRACK, {0, 4, 8, 12});
        case CLAP: return has_sound(p, CLAP_TRACK);
        case BACKBEAT: return track_rows(p, CLAP_TRACK, {4, 12});
        case HAT: return has_sound(p, HAT_TRACK);
        case OFFBEAT: return track_rows(p, HAT_TRACK, {2, 6, 10, 14});
        case ACCENT:
            for (const int ph : song_phrases(p, HAT_TRACK)) {
                std::set<int> vols;
                for (const auto& st : p.phrases[static_cast<size_t>(ph)].steps)
                    if (plays(p, st, HAT_TRACK)) vols.insert(st.volume);
                if (vols.size() >= 2) return true;
            }
            return false;
        case ROLL:
            return any_step(p, HAT_TRACK, [&](const PhraseStep& st) { return plays(p, st, HAT_TRACK) && has_fx(st, songcore::FX_REPEAT); });
        case SWING: return p.swing >= 55 && p.swing <= 60;
        case SAVE2: return saved_as_lesson(s);
    }
    return false;
}

bool l3_done(const AppState& s, int step) {
    const Project& p = *s.project;
    switch (step) {
        case KEY:
            return p.scaleKey == KEY_A && !p.scales.empty() && songcore::scale_mask(p.scales[0]) == MINOR;
        case BASS:
            return any_step(p, BASS_TRACK, [&](const PhraseStep& st) { return plays(p, st, BASS_TRACK); });
        case LINE:
            for (const int ph : song_phrases(p, BASS_TRACK))
                if (count_rows(p.phrases[static_cast<size_t>(ph)], p, BASS_TRACK, true) >= 3) return true;
            return false;
        case SECOND: {
            int lines = 0;
            for (const int ph : song_phrases(p, BASS_TRACK))
                if (count_rows(p.phrases[static_cast<size_t>(ph)], p, BASS_TRACK, false) >= 3) ++lines;
            return lines >= 2;
        }
        case OCTAVE:
            for (const int ph : song_phrases(p, BASS_TRACK)) {
                std::set<int> notes;
                for (const auto& st : p.phrases[static_cast<size_t>(ph)].steps)
                    if (plays(p, st, BASS_TRACK)) notes.insert(midi(st.note));
                for (const int n : notes)
                    if (notes.count(n + 12)) return true;
            }
            return false;
        case SLIDE:
            return any_step(p, BASS_TRACK, [&](const PhraseStep& st) { return plays(p, st, BASS_TRACK) && has_fx(st, songcore::FX_PSL); });
        case SHORT:
            return any_step(p, BASS_TRACK, [&](const PhraseStep& st) { return has_fx(st, songcore::FX_KILL); });
        case SAVE3: return saved_as_lesson(s);
    }
    return false;
}

// Card texts: title ≤ 32, what to do and the keys ≤ 44 characters each (as First Beat's).
const FirstBeatText L2_TEXT[L2_COUNT + 1] = {
    {"Tempo 122", "House sits near 122 BPM. Set TEMPO to 122.", "Hold R, press Up. On TEMPO hold A + arrows"},
    {"Track 1: chain and phrase", "Put a chain on track 1 and a phrase in it.", "A, A on track 1. R+Right, A, A. R+Right"},
    {"A kick sound", "R+Right: INSTRUMENT. A on STUDIO >, PRESET.", "Right to tab DRUM. A on a kick, A again"},
    {"Four on the floor", "Kick notes on rows 00 04 08 0C, note C-1.", "A puts a note, A+Down: an octave lower"},
    {"A clap sound", "Track 2: chain, phrase. Fast A, A on row 04.", "R+Right, STUDIO >, PRESET: a clap, A, A"},
    {"Clap on 2 and 4", "Clap notes on rows 04 and 0C, note C-4.", "B leaves Studio. A puts the last note"},
    {"A hat sound", "Track 3: chain, phrase. Fast A, A on row 02.", "R+Right, STUDIO >, PRESET: a hat, A, A"},
    {"Hats on the off-beat", "Hat notes on rows 02 06 0A 0E, note C-5.", "A puts the last note, Down: next row"},
    {"Accents", "Make some hats quieter in the VOL column.", "On VOL hold A, press Down"},
    {"A hat roll", "Put RPT on the last hat: it repeats.", "FX column: hold A, press Up for the list"},
    {"Swing", "PROJECT: SWING to 57. The hats shuffle.", "Hold R, press Up. On SWING hold A + Right"},
    {"Save the song", "PROJECT: SAVE. It keeps its LESSONS name.", "Hold R: Left to SONG, Up. A on SAVE"},
    {"Done: a beat that grooves", "Kick, clap, hats, accents, a roll, swing.", "GUIDE: LESSON 2   SELECT, START: close"},
};
const FirstBeatText L3_TEXT[L3_COUNT + 1] = {
    {"Key: A minor", "SCALE: NAME Minor, KEY A. Notes then fit.", "PHRASE: R+Up twice. Hold A + arrows"},
    {"A bass sound", "Track 5: chain, phrase. Fast A, A on row 02.", "R+Right, STUDIO >, PRESET, tab BASS, A, A"},
    {"The bassline", "Bass notes on rows 02 06 0A 0E: A C E G.", "Hold A: Left/Right a note, Up/Down octave"},
    {"A second phrase", "Chain row 01: a new phrase, other notes.", "CHAIN: A, A on row 01. R+Right into it"},
    {"An octave jump", "Move one note an octave up for bounce.", "On a note hold A, press Up"},
    {"Slide into a note", "PSL on one note: it glides into it.", "FX column: hold A, press Up, pick PSL"},
    {"A short note", "KIL 03 on a bass note cuts it short.", "FX column: KIL, then the value 03"},
    {"Save the song", "PROJECT: SAVE.", "Hold R: Left to SONG, Up. A on SAVE"},
    {"Done: a rolling bassline", "A minor, off-beat bass, a slide, a jump.", "GUIDE: LESSON 3   SELECT, START: close"},
};

}  // namespace

const char* lesson_name(int lesson) {
    switch (lesson) {
        case 1: return "FIRST BEAT";
        case 2: return "DRUMS THAT GROOVE";
        case 3: return "BASSLINE";
    }
    return "";
}

const char* lesson_made(int lesson) {
    switch (lesson) {
        case 1: return "a chain, a phrase, a synth and a saved song";
        case 2: return "a swung house beat";
        case 3: return "a bassline in A minor";
    }
    return "";
}

int lesson_step_count(int lesson) { return lesson == 2 ? L2_COUNT : lesson == 3 ? L3_COUNT : 0; }

FirstBeatText lesson_text(int lesson, int step) {
    const int n = lesson_step_count(lesson);
    if (step < 0 || step > n) return {"", "", ""};
    return lesson == 2 ? L2_TEXT[step] : L3_TEXT[step];
}

bool lesson_step_done(const AppState& s, int lesson, int step, bool) {
    if (!s.project || step >= lesson_step_count(lesson)) return false;
    return lesson == 2 ? l2_done(s, step) : lesson == 3 ? l3_done(s, step) : false;
}

bool lesson_done(const AppState& s, int lesson) {
    if (lesson == 1) return s.settings.firstBeatDone;
    return lesson > 1 && lesson < 31 && (s.settings.lessonsDone >> lesson & 1) != 0;
}

bool lesson_song(const std::string& name) {
    if (name.rfind("LESSONS", 0) != 0) return false;
    return std::all_of(name.begin() + 7, name.end(), [](unsigned char ch) { return std::isdigit(ch); });
}

// ── Starting points ──────────────────────────────────────────────────────────────────────────────

namespace {

// On a new (empty) project: chain `track` on the track's first song row, holding phrase `track`.
int new_phrase_on(Project& p, int track) {
    if (track >= static_cast<int>(p.tracks.size()) || track >= static_cast<int>(p.chains.size()) ||
        track >= static_cast<int>(p.phrases.size()) || p.chains[static_cast<size_t>(track)].phraseRefs.empty())
        return -1;
    auto& refs = p.tracks[static_cast<size_t>(track)].chainRefs;
    if (refs.empty()) refs.push_back(track);
    else refs[0] = track;
    p.chains[static_cast<size_t>(track)].phraseRefs[0] = track;
    return track;
}

void put(Project& p, int phrase, int row, int inst, songcore::Note note, int volume = 0x7F) {
    auto& st = p.phrases[static_cast<size_t>(phrase)].steps[static_cast<size_t>(row)];
    st.note = note;
    st.instrument = inst;
    st.volume = volume;
}

}  // namespace

bool lesson_build_start(int lesson, songcore::SongcoreHost& host, FileSystem& fs) {
    Project& p = host.edit_project();
    bool ok = true;
    const std::string pack = sound_pack_root(fs) + "/";
    if (lesson >= 3) {
        // Lesson 2's beat: kick, clap and open hat on tracks 1-3, accents, a roll, swing.
        p.tempo = 122;
        p.swing = 57;
        ok &= host.load_instrument_preset(0, pack + "Drums/01_Kicks-Sub/Punch_Kick/Punch_Kick_Punch.pti");
        ok &= host.load_instrument_preset(1, pack + "Drums/03_Claps-Snaps/Room_Clap/Room_Clap_Tight.pti");
        ok &= host.load_instrument_preset(2, pack + "Drums/05_Open-Hats/Air_Hat/Air_Hat_Tight.pti");
        const int kick = new_phrase_on(p, 0), clap = new_phrase_on(p, 1), hat = new_phrase_on(p, 2);
        if (kick >= 0)
            for (int r = 0; r < 16; r += 4) put(p, kick, r, 0, {0, 1});
        if (clap >= 0) {
            put(p, clap, 4, 1, {0, 4});
            put(p, clap, 12, 1, {0, 4});
        }
        if (hat >= 0) {
            for (int r = 2; r < 16; r += 4) put(p, hat, r, 2, {0, 5}, r == 6 || r == 14 ? 0x60 : 0x7F);
            put(p, hat, 15, 2, {0, 5}, 0x50);
            auto& roll = p.phrases[static_cast<size_t>(hat)].steps[15];
            roll.fx1Type = songcore::FX_REPEAT;
            roll.fx1Value = 0x30;
        }
    }
    return ok;
}

// ── The LESSONS list ─────────────────────────────────────────────────────────────────────────────

void draw_lessons_list(Canvas& c, const AppState& s) {
    const Theme& t = s.theme;
    constexpr int ROW = 22;
    const int w = 420, h = 64 + LESSON_COUNT * ROW;
    const int x = (DESIGN_W - w) / 2, y = (DESIGN_H - h) / 2;
    c.reset_clip();
    c.panel_rect(x, y, w, h, t.background, t.rowCursor, 5);
    c.draw_label("LESSONS", x + 14, y + 10, t.textTitle, 15);
    for (int i = 0; i < LESSON_COUNT; ++i) {
        const int n = i + 1, ry = y + 36 + i * ROW;
        const bool cur = s.lessonsCursor == i;
        if (cur) c.fill_rect(x + 8, ry - 3, w - 16, ROW - 2, with_alpha(t.rowCursor, .18f));
        const std::string line = (n < 10 ? " " : "") + std::to_string(n) + "  " + lesson_name(n);
        c.draw_label(line, x + 14, ry, cur ? t.textCursor : t.textValue, 12);
        if (lesson_done(s, n)) c.draw_label("DONE", x + w - 60, ry, t.textSelection, 12);
    }
    const bool onCourse = s.project && lesson_song(s.project->name);
    c.draw_label(onCourse ? "A: open on this song   START: fresh copy   B: back" : "A: open   B: back",
                 x + 14, y + h - 22, t.textParam, 12);
}

}  // namespace pt::ui
