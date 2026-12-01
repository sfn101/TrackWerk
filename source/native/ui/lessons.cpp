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
int fx_value(const PhraseStep& st, int fx) {
    return st.fx1Type == fx ? st.fx1Value : st.fx2Type == fx ? st.fx2Value : st.fx3Type == fx ? st.fx3Value : -1;
}
bool track_fx(const Project& p, int track, int fx) {
    return any_step(p, track, [&](const PhraseStep& st) { return has_fx(st, fx); });
}
// The chain on `track`'s song row `row`, or -1 (range-checked: a song file is untrusted).
int song_chain(const Project& p, int track, int row) {
    if (track < 0 || track >= static_cast<int>(p.tracks.size())) return -1;
    const auto& refs = p.tracks[static_cast<size_t>(track)].chainRefs;
    if (row < 0 || row >= static_cast<int>(refs.size())) return -1;
    const int c = refs[static_cast<size_t>(row)];
    return c >= 0 && c < static_cast<int>(p.chains.size()) ? c : -1;
}
// The phrases chain `c` plays, row by row (filled rows only).
std::vector<int> chain_phrases(const Project& p, int c) {
    std::vector<int> out;
    if (c < 0) return out;
    for (int r = 0; r < songcore::CHAIN_ROWS; ++r) {
        const int ph = songcore::chain_phrase_ref(p.chains[static_cast<size_t>(c)], r);
        if (ph >= 0 && ph < static_cast<int>(p.phrases.size())) out.push_back(ph);
    }
    return out;
}
// A chain that plays no note: a rest. `off`: and one of its phrases holds an OFF.
bool silent_chain(const Project& p, int c, bool off) {
    const std::vector<int> phs = chain_phrases(p, c);
    if (phs.empty()) return false;
    bool hasOff = false;
    for (const int ph : phs)
        for (const auto& st : p.phrases[static_cast<size_t>(ph)].steps) {
            if (songcore::note_is_pitch(st.note)) return false;
            hasOff = hasOff || st.note == songcore::Note::OFF();
        }
    return !off || hasOff;
}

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

// ── Lesson 4: chords and a hook ─────────────────────────────────────────────────────────────────
enum L4 { CHORD_SOUND, ROOT, MINOR7, FOUR_BARS, MOVE, HOOK_SOUND, HOOK, SPARKLE, SAVE4, L4_COUNT };
// ── Lesson 5: arrangement ───────────────────────────────────────────────────────────────────────
enum L5 { BARS, COPY, REST_CHAIN, REST_OFF, ALL_OUT, EVERY4, CHANCE, SAVE5, L5_COUNT };
// ── Lesson 6: movement with commands ────────────────────────────────────────────────────────────
enum L6 { FILTER, SWEEP, ECHO, ROOM, WOBBLE, LATE, SAVE6, L6_COUNT };

constexpr int CHORD_TRACK = 5, HOOK_TRACK = 6;   // tracks 6, 7
constexpr int SONG_TRACKS[] = {KICK_TRACK, CLAP_TRACK, HAT_TRACK, BASS_TRACK, CHORD_TRACK, HOOK_TRACK};

bool l4_done(const AppState& s, int step) {
    const Project& p = *s.project;
    const int chords = song_chain(p, CHORD_TRACK, 0);
    switch (step) {
        case CHORD_SOUND: return has_sound(p, CHORD_TRACK);
        case ROOT:
            return any_step(p, CHORD_TRACK, [&](const PhraseStep& st) { return plays(p, st, CHORD_TRACK) && st.note.pitch == 9; });
        case MINOR7:
            return any_step(p, CHORD_TRACK, [&](const PhraseStep& st) {
                return plays(p, st, CHORD_TRACK) && (fx_value(st, songcore::FX_CHD) >> 4) == 7;
            });
        case FOUR_BARS: return chain_phrases(p, chords).size() >= 4;
        case MOVE: {
            if (chords < 0) return false;
            std::set<int> tsp;
            const auto& ch = p.chains[static_cast<size_t>(chords)];
            for (int r = 0; r < songcore::CHAIN_ROWS && r < static_cast<int>(ch.transposeValues.size()); ++r)
                if (songcore::chain_phrase_ref(ch, r) >= 0) tsp.insert(ch.transposeValues[static_cast<size_t>(r)]);
            return tsp.count(5) && tsp.count(7);
        }
        case HOOK_SOUND: return has_sound(p, HOOK_TRACK);
        case HOOK:
            for (const int ph : song_phrases(p, HOOK_TRACK))
                if (count_rows(p.phrases[static_cast<size_t>(ph)], p, HOOK_TRACK, false) >= 4) return true;
            return false;
        case SPARKLE:
            return any_step(p, HOOK_TRACK, [&](const PhraseStep& st) { return fx_value(st, songcore::FX_ARPEGGIO) > 0; });
        case SAVE4: return saved_as_lesson(s);
    }
    return false;
}

bool l5_done(const AppState& s, int step) {
    const Project& p = *s.project;
    switch (step) {
        case BARS:
            for (const int t : {KICK_TRACK, CLAP_TRACK, HAT_TRACK, BASS_TRACK})
                if (chain_phrases(p, song_chain(p, t, 0)).size() < 4) return false;
            return true;
        case COPY:   // row 02 is row 00 again; row 01 has a chain on every playing track
            for (const int t : SONG_TRACKS) {
                const int c = song_chain(p, t, 0);
                if (c >= 0 && (song_chain(p, t, 2) != c || song_chain(p, t, 1) < 0)) return false;
            }
            return song_chain(p, CHORD_TRACK, 0) >= 0;
        case REST_CHAIN: {
            const int c = song_chain(p, KICK_TRACK, 1);
            return c >= 0 && c != song_chain(p, KICK_TRACK, 0) && chain_phrases(p, c).size() >= 4;
        }
        case REST_OFF: return silent_chain(p, song_chain(p, KICK_TRACK, 1), true);
        case ALL_OUT:
            return silent_chain(p, song_chain(p, CLAP_TRACK, 1), false) && silent_chain(p, song_chain(p, BASS_TRACK, 1), false);
        case EVERY4: return track_fx(p, HAT_TRACK, songcore::FX_NTH);
        case CHANCE: return track_fx(p, HAT_TRACK, songcore::FX_CHA);
        case SAVE5: return saved_as_lesson(s);
    }
    return false;
}

// AUS right beside an LPF, and an AUF on a later row of the same phrase: the filter opens.
bool sweeps(const Phrase& ph) {
    for (size_t i = 0; i < ph.steps.size(); ++i) {
        const auto& st = ph.steps[i];
        const bool open = (st.fx1Type == songcore::FX_LPF && st.fx2Type == songcore::FX_AUS) ||
                          (st.fx2Type == songcore::FX_LPF && st.fx3Type == songcore::FX_AUS);
        if (!open) continue;
        for (size_t j = i + 1; j < ph.steps.size(); ++j)
            if (has_fx(ph.steps[j], songcore::FX_AUF)) return true;
    }
    return false;
}

bool l6_done(const AppState& s, int step) {
    const Project& p = *s.project;
    switch (step) {
        case FILTER: return track_fx(p, CHORD_TRACK, songcore::FX_LPF);
        case SWEEP:
            for (const int ph : song_phrases(p, CHORD_TRACK))
                if (sweeps(p.phrases[static_cast<size_t>(ph)])) return true;
            return false;
        case ECHO: return track_fx(p, HOOK_TRACK, songcore::FX_DSEND);
        case ROOM: return track_fx(p, CLAP_TRACK, songcore::FX_RSEND);
        case WOBBLE: return track_fx(p, HOOK_TRACK, songcore::FX_PVB);
        case LATE: return track_fx(p, HAT_TRACK, songcore::FX_LAT);
        case SAVE6: return saved_as_lesson(s);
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

const FirstBeatText L4_TEXT[L4_COUNT + 1] = {
    {"A chord sound", "Track 6: chain, phrase. Fast A, A on row 00.", "R+Right, STUDIO >, PRESET, tab KEYS, A, A"},
    {"The root note", "Make the note on row 00 an A (A-3).", "Hold A: Left/Right a note, Up/Down octave"},
    {"A minor 7 chord", "CHD 70 on the A: it plays A C E G.", "FX column: CHD, then the value 70"},
    {"Four bars", "CHAIN rows 01 02 03: the same phrase.", "R+Left to CHAIN. A on each empty row"},
    {"Move the root", "TSP 05 on chain row 01, 07 on row 02.", "TSP column: hold A, press Right"},
    {"A hook sound", "Track 7: chain, phrase. Fast A, A on row 00.", "R+Right, STUDIO >, PRESET, tab LEAD, A, A"},
    {"A four-note hook", "Four notes from A C E G, on any rows.", "A puts a note. Hold A: Left/Right"},
    {"Sparkle", "ARP 37 on one hook note: it ripples.", "FX column: ARP, then the value 37"},
    {"Save the song", "PROJECT: SAVE.", "Hold R: Left to SONG, Up. A on SAVE"},
    {"Done: chords and a hook", "Am7 Dm7 Em7 from one chord, and a hook.", "GUIDE: LESSON 4   SELECT, START: close"},
};
const FirstBeatText L5_TEXT[L5_COUNT + 1] = {
    {"Four bars of drums", "Tracks 1 2 3 5: chain rows 00 to 03 filled.", "CHAIN: A on each empty row"},
    {"Copy the groove", "Copy SONG row 00 to rows 01 and 02.", "L+B twice, B. Row 01: L+A. Row 02: L+A"},
    {"A silent chain", "Row 01, track 1: A+B, then A,A: new chain.", "R+Right: A,A on row 00, A on rows 01-03"},
    {"Make it silent", "In its phrase: OFF on row 00.", "R+Right into the phrase. Hold A, press B"},
    {"Clap and bass out", "Row 01, tracks 2 and 5: the silent chain.", "A+B clears, then A puts the last chain"},
    {"Every 4th bar", "NTH 44 on the hat roll: only every 4th bar.", "FX2 column of the roll: NTH, value 44"},
    {"Sometimes", "CHA 80 on one hat: it plays about half.", "FX column: CHA, then the value 80"},
    {"Save the song", "PROJECT: SAVE.", "Hold R: Left to SONG, Up. A on SAVE"},
    {"Done: an arrangement", "Groove, break, drop, and hats that change.", "GUIDE: LESSON 5   SELECT, START: close"},
};
const FirstBeatText L6_TEXT[L6_COUNT + 1] = {
    {"A filter on the chords", "LPF 20 on the chord note: darker.", "FX2 column: LPF, then the value 20"},
    {"Open it up", "AUS right of LPF. AUF FF on row 0C.", "FX3: AUS. Row 0C, FX column: AUF FF"},
    {"Echoes", "DEL 60 on the last hook note.", "FX column: DEL, then the value 60"},
    {"Room on the clap", "REV 40 on a clap note.", "FX column: REV, then the value 40"},
    {"A singing hook", "PVB 46 on a hook note: it wobbles.", "FX column: PVB, then the value 46"},
    {"A lazy hat", "LAT 02 on one hat: it lands late.", "FX column: LAT, then the value 02"},
    {"Save the song", "PROJECT: SAVE.", "Hold R: Left to SONG, Up. A on SAVE"},
    {"Done: a loop that moves", "A sweep, echoes, room, wobble, a late hat.", "GUIDE: LESSON 6   SELECT, START: close"},
};

}  // namespace

const char* lesson_name(int lesson) {
    switch (lesson) {
        case 1: return "FIRST BEAT";
        case 2: return "DRUMS THAT GROOVE";
        case 3: return "BASSLINE";
        case 4: return "CHORDS AND A HOOK";
        case 5: return "ARRANGEMENT";
        case 6: return "MOVEMENT";
    }
    return "";
}

const char* lesson_made(int lesson) {
    switch (lesson) {
        case 1: return "a chain, a phrase, a synth and a saved song";
        case 2: return "a swung house beat";
        case 3: return "a bassline in A minor";
        case 4: return "chords and a hook";
        case 5: return "a song with a break and a drop";
        case 6: return "a loop that keeps moving";
    }
    return "";
}

int lesson_step_count(int lesson) {
    switch (lesson) {
        case 2: return L2_COUNT;
        case 3: return L3_COUNT;
        case 4: return L4_COUNT;
        case 5: return L5_COUNT;
        case 6: return L6_COUNT;
    }
    return 0;
}

FirstBeatText lesson_text(int lesson, int step) {
    const int n = lesson_step_count(lesson);
    if (n == 0 || step < 0 || step > n) return {"", "", ""};
    switch (lesson) {
        case 2: return L2_TEXT[step];
        case 3: return L3_TEXT[step];
        case 4: return L4_TEXT[step];
        case 5: return L5_TEXT[step];
        default: return L6_TEXT[step];
    }
}

bool lesson_step_done(const AppState& s, int lesson, int step, bool) {
    if (!s.project || step < 0 || step >= lesson_step_count(lesson)) return false;
    switch (lesson) {
        case 2: return l2_done(s, step);
        case 3: return l3_done(s, step);
        case 4: return l4_done(s, step);
        case 5: return l5_done(s, step);
        case 6: return l6_done(s, step);
    }
    return false;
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
    if (lesson >= 4) {
        // Lesson 3's bass: A minor, off-beat A C E G, a second phrase with a short note and a slide.
        p.scaleKey = KEY_A;
        if (!p.scales.empty()) songcore::scale_apply_bank(p.scales[0], songcore::scale_bank_index_by_mask(MINOR));
        ok &= host.load_instrument_preset(3, pack + "Synths/01_Bass/Round_Analog/Round_Analog_Core_Tight.pti");
        const int bass = new_phrase_on(p, BASS_TRACK);
        if (bass >= 0) {
            const songcore::Note line[] = {{9, 2}, {0, 3}, {4, 3}, {7, 3}};
            for (int i = 0; i < 4; ++i) put(p, bass, 2 + 4 * i, 3, line[i]);
            p.chains[static_cast<size_t>(bass)].phraseRefs[1] = 8;
            put(p, 8, 2, 3, {9, 2});
            put(p, 8, 6, 3, {9, 2});
            put(p, 8, 10, 3, {9, 3});
            auto& steps = p.phrases[8].steps;
            steps[6].fx1Type = songcore::FX_KILL;
            steps[6].fx1Value = 0x03;
            steps[10].fx1Type = songcore::FX_PSL;
            steps[10].fx1Value = 0x08;
        }
    }
    if (lesson >= 5) {
        // Lesson 4: one Am7 on track 6, moved to Dm7 and Em7 by the chain's TSP; a hook on track 7.
        ok &= host.load_instrument_preset(4, pack + "Synths/04_Keys/FM_Electric/FM_Electric_Velvet_Open.pti");
        ok &= host.load_instrument_preset(5, pack + "Synths/02_Leads/Analog_Focus/Analog_Focus_Glass_Tight.pti");
        const int chords = new_phrase_on(p, CHORD_TRACK);
        if (chords >= 0) {
            put(p, chords, 0, 4, {9, 3});
            auto& root = p.phrases[static_cast<size_t>(chords)].steps[0];
            root.fx1Type = songcore::FX_CHD;
            root.fx1Value = 0x70;
            auto& ch = p.chains[static_cast<size_t>(chords)];
            const int tsp[] = {0, 5, 7, 0};
            for (int r = 0; r < 4; ++r) {
                ch.phraseRefs[static_cast<size_t>(r)] = chords;
                ch.transposeValues[static_cast<size_t>(r)] = tsp[r];
            }
        }
        const int hook = new_phrase_on(p, HOOK_TRACK);
        if (hook >= 0) {
            put(p, hook, 0, 5, {4, 4});
            put(p, hook, 3, 5, {7, 4});
            put(p, hook, 6, 5, {9, 4});
            put(p, hook, 10, 5, {0, 5});
            auto& sparkle = p.phrases[static_cast<size_t>(hook)].steps[6];
            sparkle.fx1Type = songcore::FX_ARPEGGIO;
            sparkle.fx1Value = 0x37;
        }
    }
    if (lesson >= 6) {
        // Lesson 5: every chain four bars; SONG rows 00 groove, 01 break, 02 the groove again.
        for (const int t : {KICK_TRACK, CLAP_TRACK, HAT_TRACK})
            for (int r = 1; r < 4; ++r) p.chains[static_cast<size_t>(t)].phraseRefs[static_cast<size_t>(r)] = t;
        p.chains[BASS_TRACK].phraseRefs[2] = BASS_TRACK;
        p.chains[BASS_TRACK].phraseRefs[3] = 8;
        constexpr int REST = 9;   // a chain of a phrase holding only an OFF
        p.phrases[REST].steps[0].note = songcore::Note::OFF();
        for (int r = 0; r < 4; ++r) p.chains[REST].phraseRefs[static_cast<size_t>(r)] = REST;
        for (const int t : SONG_TRACKS) {
            auto& refs = p.tracks[static_cast<size_t>(t)].chainRefs;
            if (refs.empty()) continue;
            if (refs.size() < 3) refs.resize(3, -1);
            refs[1] = (t == KICK_TRACK || t == CLAP_TRACK || t == BASS_TRACK) ? REST : refs[0];
            refs[2] = refs[0];
        }
        auto& hats = p.phrases[HAT_TRACK].steps;
        hats[15].fx2Type = songcore::FX_NTH;
        hats[15].fx2Value = 0x44;
        hats[6].fx1Type = songcore::FX_CHA;
        hats[6].fx1Value = 0x80;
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
