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
#include <vector>

namespace pt::ui {

namespace {

using songcore::Note;
using songcore::Phrase;
using songcore::PhraseStep;
using songcore::Project;

// The course song is "Sunset Drive": nu-disco, A minor, 120 BPM, Am7 – D7 – Fmaj7 – E7.
constexpr int KEY_A = 9;            // SCALE KEY: A
constexpr unsigned MINOR = 0x05ADu;  // songcore/scale_bank.h "Minor"
// Tracks 1-8 (0-based here). Each part is judged by its track and its own sound there.
constexpr int KICK = 0, CLAP = 1, HAT = 2, CONGA = 3, BASS = 4, ORGAN = 5, STRINGS = 6, LEAD = 7;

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

// A loaded instrument that no track before `track` plays (A, A on a note gives it the next free slot).
// Judged by track, not by the sound's name: any factory kick, clap or hat counts.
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
// ... at the sound's own root note: a factory drum plays its natural pitch there.
bool plays_root(const Project& p, const PhraseStep& st, int track) {
    return plays(p, st, track) && st.note == p.instruments[static_cast<size_t>(st.instrument)].root;
}
bool has_sound(const Project& p, int track) {
    return any_step(p, track, [&](const PhraseStep& st) { return plays(p, st, track); });
}
// One phrase on `track` plays its sound on all `rows` (at the root when `root`).
bool track_rows(const Project& p, int track, std::initializer_list<int> rows, bool root) {
    for (const int ph : song_phrases(p, track)) {
        const Phrase& phrase = p.phrases[static_cast<size_t>(ph)];
        bool all = true;
        for (const int r : rows) {
            if (r >= static_cast<int>(phrase.steps.size())) { all = false; break; }
            const auto& st = phrase.steps[static_cast<size_t>(r)];
            all = all && (root ? plays_root(p, st, track) : plays(p, st, track));
        }
        if (all) return true;
    }
    return false;
}
bool has_fx(const PhraseStep& st, int fx) { return st.fx1Type == fx || st.fx2Type == fx || st.fx3Type == fx; }
int fx_value(const PhraseStep& st, int fx) {
    return st.fx1Type == fx ? st.fx1Value : st.fx2Type == fx ? st.fx2Value : st.fx3Type == fx ? st.fx3Value : -1;
}
bool track_fx(const Project& p, int track, int fx) {
    return any_step(p, track, [&](const PhraseStep& st) { return has_fx(st, fx); });
}
int midi(const Note& n) { return n.octave * 12 + n.pitch; }

// The chain on `track`'s song row `row`, or -1.
int song_chain(const Project& p, int track, int row) {
    if (track < 0 || track >= static_cast<int>(p.tracks.size())) return -1;
    const auto& refs = p.tracks[static_cast<size_t>(track)].chainRefs;
    if (row < 0 || row >= static_cast<int>(refs.size())) return -1;
    const int c = refs[static_cast<size_t>(row)];
    return c >= 0 && c < static_cast<int>(p.chains.size()) ? c : -1;
}
// The phrase on chain `c`'s row `row`, or -1.
int chain_row(const Project& p, int c, int row) {
    if (c < 0) return -1;
    const int ph = songcore::chain_phrase_ref(p.chains[static_cast<size_t>(c)], row);
    return ph >= 0 && ph < static_cast<int>(p.phrases.size()) ? ph : -1;
}
int chain_rows(const Project& p, int c) {
    int n = 0;
    for (int r = 0; r < songcore::CHAIN_ROWS; ++r) n += chain_row(p, c, r) >= 0;
    return n;
}
// The transposes of chain `c`'s first rows are `want`.
bool chain_tsp(const Project& p, int c, std::initializer_list<int> want) {
    if (c < 0) return false;
    const auto& ch = p.chains[static_cast<size_t>(c)];
    int r = 0;
    for (const int t : want) {
        if (chain_row(p, c, r) < 0 || r >= static_cast<int>(ch.transposeValues.size()) ||
            ch.transposeValues[static_cast<size_t>(r)] != t)
            return false;
        ++r;
    }
    return true;
}
// A chain that plays no note: a rest. `off`: and one of its phrases holds an OFF, four bars long.
bool silent_chain(const Project& p, int c, bool off) {
    if (c < 0 || chain_rows(p, c) == 0) return false;
    bool hasOff = false;
    for (int r = 0; r < songcore::CHAIN_ROWS; ++r) {
        const int ph = chain_row(p, c, r);
        if (ph < 0) continue;
        for (const auto& st : p.phrases[static_cast<size_t>(ph)].steps) {
            if (songcore::note_is_pitch(st.note)) return false;
            hasOff = hasOff || st.note == Note::OFF();
        }
    }
    return !off || (hasOff && chain_rows(p, c) >= 4);
}
// The first chain on the track's song rows that plays a note (row 00 may be the intro's silent chain).
int main_chain(const Project& p, int track) {
    if (track < 0 || track >= static_cast<int>(p.tracks.size())) return -1;
    for (size_t row = 0; row < p.tracks[static_cast<size_t>(track)].chainRefs.size(); ++row) {
        const int c = song_chain(p, track, static_cast<int>(row));
        if (c >= 0 && !silent_chain(p, c, false)) return c;
    }
    return -1;
}
bool row_silent(const Project& p, int row, std::initializer_list<int> silent, std::initializer_list<int> playing) {
    for (const int t : silent)
        if (!silent_chain(p, song_chain(p, t, row), false)) return false;
    for (const int t : playing) {
        const int c = song_chain(p, t, row);
        if (c < 0 || silent_chain(p, c, false)) return false;
    }
    return true;
}
// The instrument the track plays (its first own note), or -1.
int track_instrument(const Project& p, int track) {
    int inst = -1;
    any_step(p, track, [&](const PhraseStep& st) {
        if (!plays(p, st, track)) return false;
        inst = st.instrument;
        return true;
    });
    return inst;
}
// Chain row `row` of the organ's chain: stabs on 02 06 0A 0E with this root and chord.
bool organ_chord(const Project& p, int row, int pitch, int chord) {
    const int ph = chain_row(p, main_chain(p, ORGAN), row);
    if (ph < 0) return false;
    for (const int r : {2, 6, 10, 14}) {
        const auto& st = p.phrases[static_cast<size_t>(ph)].steps[static_cast<size_t>(r)];
        if (!plays(p, st, ORGAN) || st.note.pitch != pitch || (fx_value(st, songcore::FX_CHD) >> 4) != chord) return false;
    }
    return true;
}

bool saved_as_lesson(const AppState& s) {
    return s.project && !s.project_dirty() && !s.projectPath.empty() && s.project->name == s.firstBeat.projectName;
}

// ── Lesson 2: drums ─────────────────────────────────────────────────────────────────────────────
enum L2 { TEMPO, TRACK1, KICK_SND, FLOOR, CLAP_SND, BACKBEAT, HAT_SND, SIXTEENTHS, ACCENT, CONGA_SND, CONGA_GROOVE, SWING, SAVE2, L2_COUNT };
// ── Lesson 3: the bassline ──────────────────────────────────────────────────────────────────────
enum L3 { KEY, BASS_SND, ROOT, BOUNCE, FOUR, MOVE, SAVE3, L3_COUNT };
// ── Lesson 4: chords and a hook ─────────────────────────────────────────────────────────────────
enum L4 { ORGAN_SND, AM7, SHORT, STABS, D7, FMAJ7, E7, LEAD_SND, HOOK, ANSWER, SAVE4, L4_COUNT };
// ── Lesson 5: arrangement ───────────────────────────────────────────────────────────────────────
enum L5 { STRINGS_SND, GUIDE, GUIDE_BARS, GUIDE_MOVE, DRUM_BARS, COPY, REST, INTRO, VERSE, BREAK, SAVE5, L5_COUNT };
// ── Lesson 6: movement ──────────────────────────────────────────────────────────────────────────
enum L6 { FILTER, SWEEP, ECHO, ROOM, WOBBLE, SAVE6, L6_COUNT };

bool l2_done(const AppState& s, int step) {
    const Project& p = *s.project;
    switch (step) {
        case TEMPO: return p.tempo == 120;
        case TRACK1: return !song_phrases(p, KICK).empty();
        case KICK_SND: return has_sound(p, KICK);
        case FLOOR: return track_rows(p, KICK, {0, 4, 8, 12}, true);
        case CLAP_SND: return has_sound(p, CLAP);
        case BACKBEAT: return track_rows(p, CLAP, {4, 12}, true);
        case HAT_SND: return has_sound(p, HAT);
        case SIXTEENTHS: return track_rows(p, HAT, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15}, false);
        case ACCENT:   // the off-beats louder than every other hat
            for (const int ph : song_phrases(p, HAT)) {
                const auto& st = p.phrases[static_cast<size_t>(ph)].steps;
                int offMin = 0x100, restMax = -1;
                for (int r = 0; r < 16 && r < static_cast<int>(st.size()); ++r) {
                    if (!plays(p, st[static_cast<size_t>(r)], HAT)) continue;
                    if (r % 4 == 2) offMin = std::min(offMin, st[static_cast<size_t>(r)].volume);
                    else restMax = std::max(restMax, st[static_cast<size_t>(r)].volume);
                }
                if (offMin < 0x100 && restMax >= 0 && offMin > restMax) return true;
            }
            return false;
        case CONGA_SND: return has_sound(p, CONGA);
        case CONGA_GROOVE: return track_rows(p, CONGA, {3, 6, 10, 11, 14}, false);
        case SWING: return p.swing >= 52 && p.swing <= 56;
        case SAVE2: return saved_as_lesson(s);
    }
    return false;
}

bool l3_done(const AppState& s, int step) {
    const Project& p = *s.project;
    switch (step) {
        case KEY: return p.scaleKey == KEY_A && !p.scales.empty() && songcore::scale_mask(p.scales[0]) == MINOR;
        case BASS_SND: return has_sound(p, BASS);
        case ROOT:
            return any_step(p, BASS, [&](const PhraseStep& st) { return plays(p, st, BASS) && st.note.pitch == 9 && st.note.octave <= 2; });
        case BOUNCE:   // every second row, and the octave above on some
            for (const int ph : song_phrases(p, BASS)) {
                const auto& st = p.phrases[static_cast<size_t>(ph)].steps;
                std::set<int> notes;
                bool all = true;
                for (int r = 0; r < 16; r += 2) {
                    all = all && r < static_cast<int>(st.size()) && plays(p, st[static_cast<size_t>(r)], BASS);
                    if (all) notes.insert(midi(st[static_cast<size_t>(r)].note));
                }
                if (!all) continue;
                for (const int n : notes)
                    if (notes.count(n + 12)) return true;
            }
            return false;
        case FOUR: return chain_rows(p, main_chain(p, BASS)) >= 4;
        case MOVE: return chain_tsp(p, main_chain(p, BASS), {0, 5, 8, 7});
        case SAVE3: return saved_as_lesson(s);
    }
    return false;
}

bool l4_done(const AppState& s, int step) {
    const Project& p = *s.project;
    switch (step) {
        case ORGAN_SND: return has_sound(p, ORGAN);
        case AM7:
            return any_step(p, ORGAN, [&](const PhraseStep& st) {
                return plays(p, st, ORGAN) && st.note.pitch == 9 && (fx_value(st, songcore::FX_CHD) >> 4) == 7;
            });
        case SHORT:
            return any_step(p, ORGAN, [&](const PhraseStep& st) { return plays(p, st, ORGAN) && has_fx(st, songcore::FX_KILL); });
        case STABS: return organ_chord(p, 0, 9, 7);
        case D7: return organ_chord(p, 1, 2, 8);
        case FMAJ7: return organ_chord(p, 2, 5, 6);
        case E7: return organ_chord(p, 3, 4, 8);
        case LEAD_SND: return has_sound(p, LEAD);
        case HOOK:
            for (const int ph : song_phrases(p, LEAD)) {
                int n = 0;
                for (const auto& st : p.phrases[static_cast<size_t>(ph)].steps) n += plays(p, st, LEAD);
                if (n >= 5) return true;
            }
            return false;
        case ANSWER: {
            const int c = main_chain(p, LEAD);
            std::set<int> phs;
            for (int r = 0; r < songcore::CHAIN_ROWS; ++r)
                if (chain_row(p, c, r) >= 0) phs.insert(chain_row(p, c, r));
            return chain_rows(p, c) >= 4 && phs.size() >= 3;
        }
        case SAVE4: return saved_as_lesson(s);
    }
    return false;
}

bool l5_done(const AppState& s, int step) {
    const Project& p = *s.project;
    switch (step) {
        case STRINGS_SND: return has_sound(p, STRINGS);
        case GUIDE:
            return any_step(p, STRINGS, [&](const PhraseStep& st) { return plays(p, st, STRINGS) && st.note == Note{4, 4}; });
        case GUIDE_BARS: return chain_rows(p, main_chain(p, STRINGS)) >= 4;
        case GUIDE_MOVE: return chain_tsp(p, main_chain(p, STRINGS), {0, 2, 0, 4});
        case DRUM_BARS:
            for (const int t : {KICK, CLAP, HAT, CONGA})
                if (chain_rows(p, main_chain(p, t)) < 4) return false;
            return true;
        case COPY:   // rows 00-06 hold a chain on every track (the intro and break may hold silent ones)
            for (int row = 0; row <= 6; ++row)
                for (int t = KICK; t <= LEAD; ++t)
                    if (song_chain(p, t, row) < 0) return false;
            return true;
        case REST: return silent_chain(p, song_chain(p, CLAP, 0), true);
        case INTRO: return row_silent(p, 0, {CLAP, CONGA, BASS, ORGAN, STRINGS, LEAD}, {KICK, HAT});
        case VERSE: return row_silent(p, 1, {STRINGS, LEAD}, {KICK, CLAP, HAT, CONGA, BASS, ORGAN});
        case BREAK: return row_silent(p, 4, {KICK, CLAP, BASS, LEAD}, {HAT, CONGA, ORGAN, STRINGS});
        case SAVE5: return saved_as_lesson(s);
    }
    return false;
}

// LPF with AUS right beside it, and an AUF on a later row of the same phrase: the filter opens.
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
    auto send = [&](int track, bool reverb) {
        const int i = track_instrument(p, track);
        if (i < 0) return -1;
        const auto& ins = p.instruments[static_cast<size_t>(i)];
        return reverb ? ins.reverbSend : ins.delaySend;
    };
    switch (step) {
        case FILTER: return track_fx(p, STRINGS, songcore::FX_LPF);
        case SWEEP:
            for (const int ph : song_phrases(p, STRINGS))
                if (sweeps(p.phrases[static_cast<size_t>(ph)])) return true;
            return false;
        case ECHO: return send(LEAD, false) >= 0x40;
        case ROOM: return send(CLAP, true) >= 0x40;
        case WOBBLE: return track_fx(p, LEAD, songcore::FX_PVB);
        case SAVE6: return saved_as_lesson(s);
    }
    return false;
}

// ── Lesson 7: shaping sounds ────────────────────────────────────────────────────────────────────
enum L7 { RESONANCE, FILTER_ENV, DRIVE, SWELL, SAVE7, L7_COUNT };
// ── Lesson 8: sampling (its own song, FLIP) ─────────────────────────────────────────────────────
enum L8 { TEMPO88, TRACK6, NOTE6, OPEN_LOAD, PIANO, OPEN_EDITOR, FIND, KEEP, CUT, PITCH_DOWN, FLIP,
          KICK8_SND, KICK8_ROWS, SNARE8_SND, SNARE8_ROWS, LATE, HAT8_SND, HAT8_ROWS, SWING8, RESAMPLE, SAVE8, L8_COUNT };
// ── Lesson 9: mixing ────────────────────────────────────────────────────────────────────────────
enum L9 { HATS_DOWN, CONGA_DOWN, STRINGS_DOWN, PAN_HAT, PAN_CONGA, ROOM_WET, SAVE9, L9_COUNT };
// ── Lesson 10: finishing ────────────────────────────────────────────────────────────────────────
enum L10 { LOUDER, SAVE10, MIX, STEMS, COLLECT, L10_COUNT };

const songcore::Instrument* inst_on(const Project& p, int track) {
    const int i = track_instrument(p, track);
    return i < 0 ? nullptr : &p.instruments[static_cast<size_t>(i)];
}
// An envelope (AHD or ADSR) on `dest` whose amount, or attack, is at least `atLeast`.
bool has_env(const songcore::Instrument* ins, songcore::ModDest dest, int atLeast, bool attack) {
    if (!ins) return false;
    for (const auto& m : ins->modSlots) {
        const bool env = m.type == songcore::ModType::AHD || m.type == songcore::ModType::ADSR;
        if (env && m.dest == dest && (attack ? m.attack : m.amount) >= atLeast) return true;
    }
    return false;
}
bool path_has(const songcore::Instrument* ins, const char* part) {
    return ins && ins->sampleFilePath && ins->sampleFilePath->find(part) != std::string::npos;
}

bool l7_done(const AppState& s, int step) {
    const Project& p = *s.project;
    const auto* bass = inst_on(p, BASS);
    switch (step) {
        case RESONANCE: return bass && bass->filterType != "off" && bass->filterRes >= 0x50;
        case FILTER_ENV: return has_env(bass, songcore::ModDest::FILTER_CUTOFF, 0x60, false);
        case DRIVE: return bass && bass->drive >= 0x40;
        case SWELL: return has_env(inst_on(p, STRINGS), songcore::ModDest::VOLUME, 0x40, true);
        case SAVE7: return saved_as_lesson(s);
    }
    return false;
}

// Lesson 8's tracks: kick 1, snare 2, hats 3, the piano's chops on 6.
constexpr int CHOPS_TRACK = 5;
bool l8_done(const AppState& s, int step) {
    const Project& p = *s.project;
    const auto* piano = inst_on(p, CHOPS_TRACK);
    const bool isPiano = path_has(piano, "piano-gymnopedie");
    // Note chops, not scraps: TONAL finds about 18, DRUMS 93.
    const auto notes = [](size_t marks) { return marks >= 6 && marks <= 40; };
    const bool chopped = isPiano && notes(piano->sliceMarkers.size());
    const bool editing = s.currentScreen == ScreenType::SAMPLE_EDITOR;
    switch (step) {
        case TEMPO88: return p.tempo == 88;
        case TRACK6: return !song_phrases(p, CHOPS_TRACK).empty();
        case NOTE6: return any_step(p, CHOPS_TRACK, [](const PhraseStep& st) { return songcore::note_is_pitch(st.note); });
        case OPEN_LOAD: return s.currentScreen == ScreenType::FILE_BROWSER || isPiano;
        case PIANO: return isPiano;
        case OPEN_EDITOR: return (editing && isPiano) || chopped;
        case FIND: {   // TONAL hits on show, or kept in the editor (not yet saved), or saved
            const auto& se = s.sampleEditor;
            const bool tonal = se.sliceType == 1;   // pt::ONSET_TONAL
            return (editing && tonal && (se.hitReview.open ? notes(se.hitReview.hits.size()) : notes(se.method_markers().size()))) ||
                   chopped;
        }
        case KEEP: return chopped;
        case CUT: return isPiano && piano->slicingMode == 1;
        case PITCH_DOWN: return isPiano && piano->root == Note{10, 3};
        case FLIP:   // three notes or more, so three chops, in one phrase
            for (const int ph : song_phrases(p, CHOPS_TRACK)) {
                std::set<int> notes;
                for (const auto& st : p.phrases[static_cast<size_t>(ph)].steps)
                    if (plays(p, st, CHOPS_TRACK)) notes.insert(midi(st.note));
                if (notes.size() >= 3) return true;
            }
            return false;
        case KICK8_SND: return path_has(inst_on(p, KICK), "kick-bassdrum");
        case KICK8_ROWS: return track_rows(p, KICK, {0, 7, 10}, false);
        case SNARE8_SND: return path_has(inst_on(p, CLAP), "snare");
        case SNARE8_ROWS: return track_rows(p, CLAP, {4, 12}, false);
        case LATE: return track_fx(p, CLAP, songcore::FX_LAT);
        case HAT8_SND: return path_has(inst_on(p, HAT), "hat-closed");
        case HAT8_ROWS: return track_rows(p, HAT, {0, 2, 4, 6, 8, 10, 12, 14}, false);
        case SWING8: return p.swing >= 56 && p.swing <= 60;
        case RESAMPLE:
            for (const auto& ins : p.instruments)
                if (path_has(&ins, "Resampled")) return true;
            return false;
        case SAVE8: return saved_as_lesson(s);
    }
    return false;
}

bool l9_done(const AppState& s, int step) {
    const Project& p = *s.project;
    auto fader = [&](int t) { return t < static_cast<int>(p.tracks.size()) ? p.tracks[static_cast<size_t>(t)].volume : 0xFF; };
    switch (step) {
        case HATS_DOWN: return fader(HAT) <= 0x60;
        case CONGA_DOWN: return fader(CONGA) <= 0x60;
        case STRINGS_DOWN: return fader(STRINGS) <= 0x70;
        case PAN_HAT: { const auto* i = inst_on(p, HAT); return i && i->pan <= 0x60; }
        case PAN_CONGA: { const auto* i = inst_on(p, CONGA); return i && i->pan >= 0xA0; }
        case ROOM_WET: return p.reverbWet >= 0xA0;
        case SAVE9: return saved_as_lesson(s);
    }
    return false;
}

bool l10_done(const AppState& s, int step) {
    const Project& p = *s.project;
    switch (step) {
        case LOUDER: return p.limiterPreGain >= 0x40;
        case SAVE10: return saved_as_lesson(s);
        case MIX: return (s.exportsDone & 1) != 0;
        case STEMS: return (s.exportsDone & 2) != 0;
        case COLLECT: return (s.exportsDone & 4) != 0;
    }
    return false;
}

// Card texts: title ≤ 32, what to do and the keys ≤ 44 characters each (as First Beat's).
const FirstBeatText L2_TEXT[L2_COUNT + 1] = {
    {"Set the speed: 120 BPM", "Go to PROJECT and set TEMPO to 120.", "Hold R, press Up. On TEMPO: hold A + Left", "Dance music grooves best near 120 BPM."},
    {"Make a place for the kick", "Track 1 needs a chain, the chain a phrase.", "SONG: A, A. Then R+Right, A, A, R+Right", "A song plays chains; a chain plays phrases."},
    {"Choose a kick sound", "Press A to put a note, then pick its sound.", "R+Right, STUDIO >, PRESET, tab DRUM: kick", "Each drum gets its own track and sound."},
    {"Four on the floor", "Kicks on the rows marked 00 04 08 0C, C-1.", "Hold A, press Down 3 times. Then L+Right x3", "A kick on every beat: the heart of disco."},
    {"Add a clap", "Track 2: chain, phrase. Fast A, A on 04.", "Then R+Right, STUDIO >, PRESET: a clap", "The clap answers the kick."},
    {"Clap on 2 and 4", "Claps on the rows marked 04 and 0C, C-4.", "B leaves Studio. On 04: hold A, Up 3 times", "Beats 2 and 4: the backbeat."},
    {"Add hi-hats", "Track 3: chain, phrase. Fast A, A on 00.", "Then R+Right, STUDIO >, PRESET: closed hat", "Hats keep the time moving between kicks."},
    {"Hats on every 16th", "Make the first hat C-5, with VOL 50.", "Then L+Right six times: a hat on every row", "A quiet hat on every row keeps the pulse."},
    {"Accent the off-beats", "Make the hats on 02 06 0A 0E loud: VOL 7F.", "Go to the VOL column, hold A, press Up", "Loud hats between the kicks: the disco tss."},
    {"Add a conga", "Track 4: chain, phrase. Fast A, A on 03.", "Then R+Right, STUDIO >, PRESET: a conga", "A hand drum plays across the beat."},
    {"The conga groove", "Congas on 03 06 0A 0B 0E, note C-3.", "On 03: hold A, Down twice. A on the others", "It never lands with the kick: it bounces."},
    {"Add swing", "Go to PROJECT and set SWING to 53.", "Hold R, press Up. Down to SWING: A + Right", "Late 16ths make it bounce instead of tick."},
    {"Save your work", "Go to PROJECT and press A on SAVE.", "From SONG: hold R, press Up. Down to SAVE", "The next lessons carry on in this song."},
    {"Done: a disco beat", "Kick, clap, 16th hats with accents, conga.", "GUIDE: LESSON 2   SELECT, START: close"},
};
const FirstBeatText L3_TEXT[L3_COUNT + 1] = {
    {"Choose the key: A minor", "Go to SCALE: NAME Minor, KEY A.", "From PHRASE: hold R, press Up twice", "Then every note you type fits the song."},
    {"Add a bass", "Track 5: chain, phrase. Fast A, A on 00.", "Then R+Right, STUDIO >, PRESET, tab BASS", "The bass carries the chords, low down."},
    {"Start on the root: A", "Make the first note A-1.", "Hold A: Down twice, then Left until A", "A is the home note of A minor."},
    {"The octave bounce", "Fill every 2nd row, then lift 02 06 0A 0E.", "L+Right 5 times. Then A+Up on those four", "Low, high, low, high: the disco bass."},
    {"Make it four bars", "Back in CHAIN, fill rows 01, 02 and 03.", "Hold R, press Left. A on each empty row", "One bar for each of the four chords."},
    {"Follow the chords", "In CHAIN, set TSP to 05, 08 and 07.", "Right to the TSP column. Hold A + Right", "One phrase, moved to D, F and E."},
    {"Save your work", "Go to PROJECT and press A on SAVE.", "From SONG: hold R, press Up. Down to SAVE", "Each lesson ends with a save."},
    {"Done: a disco bassline", "One phrase plays four chords by transpose.", "GUIDE: LESSON 3   SELECT, START: close"},
};
const FirstBeatText L4_TEXT[L4_COUNT + 1] = {
    {"Add an organ", "Track 6: chain, phrase. Fast A, A on 02.", "Then R+Right, STUDIO >, PRESET, tab CHORD", "Organ stabs will play the chords."},
    {"A chord from one note", "Make it A-3 and put CHD 70 in FX.", "In FX: hold A + Right until CHD, then 70", "CHD 70 turns A into Am7: A C E G."},
    {"Make the chord short", "Put KIL 05 in FX2, on the same row.", "In FX2: hold A + Right until KIL, then 05", "A short stab punches; a long one blurs."},
    {"Stabs on the off-beats", "Copy that row to 06, 0A and 0E.", "On NOTE, FX and FX2: L+Right three times", "Chords between the kicks make it bounce."},
    {"The second chord: D7", "In CHAIN row 01: a copy as D-3, CHD 80.", "A, then L+B+A copies. Change it, fill again", "Each kind of chord needs its own phrase."},
    {"The third chord: Fmaj7", "In CHAIN row 02: a copy as F-3, CHD 60.", "A, then L+B+A copies. Change it, fill again", "Soft and wide, before the tension."},
    {"The fourth chord: E7", "In CHAIN row 03: a copy as E-3, CHD 80.", "A, then L+B+A copies. Change it, fill again", "E7 pulls back home to A minor."},
    {"Add a lead", "Track 8: chain, phrase. Fast A, A on 00.", "Then R+Right, STUDIO >, PRESET, tab LEAD", "The lead plays the tune people remember."},
    {"Write the hook", "E-5 G-5 A-5 G-5 E-5 on 00 02 04 07 0A.", "A puts a note; hold A + arrows to change it", "Five notes from A minor pentatonic."},
    {"Answer it", "In CHAIN: hook, answer, hook, ending.", "New phrases. Answer D E C A, end D B E", "Call and answer makes a tune feel whole."},
    {"Save your work", "Go to PROJECT and press A on SAVE.", "From SONG: hold R, press Up. Down to SAVE", "Each lesson ends with a save."},
    {"Done: chords and a hook", "Am7 D7 Fmaj7 E7 stabs and a lead hook.", "GUIDE: LESSON 4   SELECT, START: close"},
};
const FirstBeatText L5_TEXT[L5_COUNT + 1] = {
    {"Add strings", "Track 7: chain, phrase. Fast A, A on 00.", "Then R+Right, STUDIO >, PRESET, tab PAD", "A soft line that holds the chords together."},
    {"One long note", "Make the first note E-4.", "Hold A and press Left or Right", "One note a bar, moved with the chords."},
    {"Make it four bars", "Back in CHAIN, fill rows 01, 02 and 03.", "Hold R, press Left. A on each empty row", "As long as the four chords."},
    {"Move it with the chords", "In CHAIN, set TSP to 00, 02, 00 and 04.", "Right to the TSP column. Hold A + arrows", "E, F#, E, G#: the nearest note of each."},
    {"Make the drums four bars", "Tracks 1 to 4: fill chain rows 01 to 03.", "In each chain: L+B twice, B, then L+A", "Every track's chain the same length."},
    {"Copy the song row", "In SONG, copy the first row 6 times below.", "L+B twice, B. Then down and L+A, 6 times", "Seven rows: the sections of the song."},
    {"Make a silent chain", "First row, track 2: clear it, a new chain.", "A+B, A,A. Inside: A,A, A x3. Phrase: A+B", "An empty cell stops a track: use silence."},
    {"The intro", "First row: silence all but kick and hats.", "On each: A+B clears, A puts the silence", "Start small, so the song can grow."},
    {"The verse", "Second row: silence the strings and lead.", "On each: A+B clears, A puts the silence", "Hold something back for the chorus."},
    {"The break", "Fifth row: silence kick, clap, bass, lead.", "On each: A+B clears, A puts the silence", "Taking the beat away makes its return hit."},
    {"Save your work", "Go to PROJECT and press A on SAVE.", "From SONG: hold R, press Up. Down to SAVE", "Each lesson ends with a save."},
    {"Done: an arrangement", "Intro, verse, chorus, break, chorus.", "GUIDE: LESSON 5   SELECT, START: close"},
};
const FirstBeatText L6_TEXT[L6_COUNT + 1] = {
    {"Darken the strings", "Strings phrase, first row: LPF 30 in FX.", "In FX: hold A + Right until LPF, then 30", "A low-pass filter takes the brightness away."},
    {"Open the filter", "AUS in FX2. On the last row: AUF FF.", "AUS starts a sweep, AUF says where it ends", "The strings brighten over every bar."},
    {"Add echoes", "Lead INSTRUMENT: set DEL to 50.", "On a lead note: R+Right. DEL is by REV", "The delay repeats the lead on the beat."},
    {"Put the clap in a room", "Clap INSTRUMENT: set REV to 40.", "On a clap note: R+Right. Go down to REV", "Reverb makes it sound like a real room."},
    {"Make a note sing", "PVB 44 on the lead's last E-5.", "In FX: hold A + Right until PVB, then 44", "Vibrato: a small wobble, like a voice."},
    {"Save your work", "Go to PROJECT and press A on SAVE.", "From SONG: hold R, press Up. Down to SAVE", "Each lesson ends with a save."},
    {"Done: Sunset Drive", "A sweep, echoes, room and vibrato.", "GUIDE: LESSON 6   SELECT, START: close"},
};
const FirstBeatText L7_TEXT[L7_COUNT + 1] = {
    {"Give the bass a squelch", "Bass INSTRUMENT: FILTER LP, then RES 60.", "On a bass note: R+Right. Down to FILTER", "Resonance boosts the filter's edge."},
    {"Make the filter move", "In MODS, slot 2: AHD, DEST CUT, AMT 80.", "From INSTRUMENT: hold R, Up. Then Right", "Each note opens the filter and closes it."},
    {"Add drive", "Back in INSTRUMENT, set DRIVE to 50.", "Hold R, press Down. DRIVE: left of FILTER", "Warm grit, heard on small speakers too."},
    {"Let the strings swell", "Strings MODS, slot 1: set ATK to 50.", "On a strings note: R+Right, then R+Up", "A slow attack keeps them behind the beat."},
    {"Save your work", "Go to PROJECT and press A on SAVE.", "From SONG: hold R, press Up. Down to SAVE", "Each lesson ends with a save."},
    {"Done: sounds that fit", "A squelchy bass, strings that swell.", "GUIDE: LESSON 7   SELECT, START: close"},
};
const FirstBeatText L8_TEXT[L8_COUNT + 1] = {
    {"Set the speed: 88 BPM", "Go to PROJECT and set TEMPO to 88.", "Hold R, press Up. On TEMPO: hold A + Left", "Hip hop sits lower than dance music."},
    {"Make a track for the record", "Track 6 needs a chain, the chain a phrase.", "SONG: A, A. Then R+Right, A, A, R+Right", "The piano will play from this track."},
    {"Put a note in", "Press A on the first row of the phrase.", "A note appears; its sound comes next", "A note plays its instrument's sound."},
    {"Open its instrument", "Go to INSTRUMENT and press A on LOAD.", "Press R+Right. LOAD is at the top", "We load a recording into this instrument."},
    {"Find the piano recording", "R+Right takes you home. Open Samples.", "Then TrackWerk Lessons, then the piano", "A piano piece by Satie, free to use."},
    {"Open the sample editor", "Back in INSTRUMENT, press A on EDIT >.", "EDIT > is at the top, right of LOAD", "Here we cut the recording into chops."},
    {"Find the notes", "MODE TRANSIENT, TYPE TONAL, then FIND HITS.", "A + Right on each. FIND HITS: under MODE", "TONAL: one cut per note. Retry: CLEAR MARKS"},
    {"Keep the chops", "Press A to keep them, then OVERWRITE.", "R+Left: FILE. Down to OVERWRITE, A twice", "Saved in the file, each chop is a pad."},
    {"Make each chop stop", "Go back to INSTRUMENT, set SLICE to CUT.", "Press B. SLICE is right of EQ: A + Right", "CUT ends a chop where the next one begins."},
    {"Pitch the record down", "Set ROOT to A#3, two notes lower.", "ROOT is under NAME. Hold A, Left twice", "Slower, warmer, heavier."},
    {"Flip it", "In the phrase: C-4, C#4, D-4 on 00 03 0A.", "R+Left. Each note plays one chop", "C-4 plays chop 0, C#4 chop 1, and on."},
    {"Load a kick", "Track 1: chain, phrase. Fast A, A on 00.", "Then R+Right and LOAD kick-bassdrum", "A real recorded drum, from the same folder."},
    {"The kick pattern", "Kicks on the rows marked 00, 07 and 0A.", "R+Left back to the phrase. A on 07, 0A", "Boom-bap: 1, just before 2, the and of 3."},
    {"Load a snare", "Track 2: chain, phrase. Fast A, A on 04.", "Then R+Right and LOAD snare", "The snare cracks on beats 2 and 4."},
    {"The snare pattern", "Snares on the rows marked 04 and 0C.", "R+Left back to the phrase. A on 0C", "The backbeat."},
    {"Make the snare lazy", "Put LAT 01 on both snares.", "In FX: hold A + Right until LAT, then 01", "A hair late: the laid-back hip hop feel."},
    {"Load a hat", "Track 3: chain, phrase. Fast A, A on 00.", "Then R+Right and LOAD hat-closed", "Hats keep time on the eighths."},
    {"The hat pattern", "A hat on every second row.", "R+Left. On the first row: L+Right 5 times", "Steady eighths under the swing."},
    {"Swing it", "Go to PROJECT and set SWING to 58.", "Hold R, press Up. Down to SWING: A + Right", "Hip hop swings harder than disco."},
    {"Resample the beat", "In SONG, mark tracks 1 to 3, then A, A.", "L+B marks, Right grows it. START: name", "The beat becomes one sample to chop again."},
    {"Save your work", "Go to PROJECT and press A on SAVE.", "From SONG: hold R, press Up. Down to SAVE", "Each lesson ends with a save. Song: FLIP"},
    {"Done: a flip", "A record chopped, pitched and flipped.", "GUIDE: LESSON 8   SELECT, START: close"},
};
const FirstBeatText L9_TEXT[L9_COUNT + 1] = {
    {"Turn the hats down", "In MIXER, set track 3 from 80 to 60.", "From SONG: hold R, press Down. A + Down", "Space comes from turning things down."},
    {"Turn the conga down", "In MIXER, set track 4 to 60.", "Right to track 4. Hold A + Down", "Small parts sit under the kick and bass."},
    {"Put the strings behind", "In MIXER, set track 7 to 70.", "Right to track 7. Hold A + Down", "Pads fill the back, not the front."},
    {"Hats a little left", "Hat INSTRUMENT: set PAN to 60.", "On a hat note: R+Right. PAN: right of TSP", "Apart, sounds stop hiding each other."},
    {"Conga a little right", "Conga INSTRUMENT: set PAN to A0.", "On a conga note: R+Right. Hold A + Right", "Now they answer from two sides."},
    {"More room", "In MIXER, set the REV return to A0.", "From a track, go down to REV. A + Up", "How much reverb the whole song hears."},
    {"Save your work", "Go to PROJECT and press A on SAVE.", "From SONG: hold R, press Up. Down to SAVE", "Each lesson ends with a save."},
    {"Done: a mix with space", "Levels, panning and room.", "GUIDE: LESSON 9   SELECT, START: close"},
};
const FirstBeatText L10_TEXT[L10_COUNT + 1] = {
    {"Make it louder", "In MIXER, set LIM to 50.", "Right to MIX, then down to LIM. A + Up", "The limiter lifts the mix; peaks stay safe."},
    {"Save your work", "Go to PROJECT and press A on SAVE.", "From SONG: hold R, press Up. Down to SAVE", "Save before you export."},
    {"Export the mix", "In PROJECT: EXPORT MIX, then RENDER.", "The WAV goes into the Renders folder", "One WAV that plays anywhere."},
    {"Export the stems", "Same row: EXPORT STEMS, then RENDER.", "One WAV for each track, in Renders", "Each track alone, for another program."},
    {"Collect the song", "Go to PROJECT and press A on COLLECT.", "The song and its samples go into Songs", "Everything it needs, in one folder."},
    {"Done: a finished song", "Mixed, rendered, stemmed and collected.", "GUIDE: LESSON 10   SELECT, START: close"},
};

}  // namespace

const char* lesson_name(int lesson) {
    switch (lesson) {
        case 1: return "FIRST BEAT";
        case 2: return "DRUMS";
        case 3: return "BASSLINE";
        case 4: return "CHORDS AND A HOOK";
        case 5: return "ARRANGEMENT";
        case 6: return "MOVEMENT";
        case 7: return "SHAPING SOUNDS";
        case 8: return "SAMPLING";
        case 9: return "MIXING";
        case 10: return "FINISHING";
    }
    return "";
}

const char* lesson_made(int lesson) {
    switch (lesson) {
        case 1: return "a chain, a phrase, a synth and a saved song";
        case 2: return "a disco beat";
        case 3: return "a disco bassline";
        case 4: return "chords and a hook";
        case 5: return "an arranged song";
        case 6: return "Sunset Drive";
        case 7: return "sounds that fit together";
        case 8: return "a sample flip";
        case 9: return "a mix with space";
        case 10: return "a finished, exported song";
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
        case 7: return L7_COUNT;
        case 8: return L8_COUNT;
        case 9: return L9_COUNT;
        case 10: return L10_COUNT;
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
        case 6: return L6_TEXT[step];
        case 7: return L7_TEXT[step];
        case 8: return L8_TEXT[step];
        case 9: return L9_TEXT[step];
        default: return L10_TEXT[step];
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
        case 7: return l7_done(s, step);
        case 8: return l8_done(s, step);
        case 9: return l9_done(s, step);
        case 10: return l10_done(s, step);
    }
    return false;
}

bool lesson_done(const AppState& s, int lesson) {
    if (lesson == 1) return s.settings.firstBeatDone;
    return lesson > 1 && lesson < 31 && (s.settings.lessonsDone >> lesson & 1) != 0;
}

const char* lesson_song_base(int lesson) { return lesson == 8 ? "FLIP" : "LESSONS"; }

bool lesson_song(int lesson, const std::string& name) {
    const std::string base = lesson_song_base(lesson);
    if (name.rfind(base, 0) != 0) return false;
    return std::all_of(name.begin() + static_cast<long>(base.size()), name.end(), [](unsigned char ch) { return std::isdigit(ch); });
}

// ── Starting points: Sunset Drive as the lessons before `lesson` leave it ──────────────────────────

namespace {

// Phrases and chains past the eight the tracks start on.
constexpr int D7_PHRASE = 16, F_PHRASE = 17, E7_PHRASE = 18, ANSWER_PHRASE = 19, END_PHRASE = 20, REST_ID = 21;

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

void put(Project& p, int phrase, int row, int inst, Note note, int volume = 0x7F) {
    auto& st = p.phrases[static_cast<size_t>(phrase)].steps[static_cast<size_t>(row)];
    st.note = note;
    st.instrument = inst;
    st.volume = volume;
}
void fx(Project& p, int phrase, int row, int slot, int code, int value) {
    auto& st = p.phrases[static_cast<size_t>(phrase)].steps[static_cast<size_t>(row)];
    (slot == 1 ? st.fx1Type : slot == 2 ? st.fx2Type : st.fx3Type) = code;
    (slot == 1 ? st.fx1Value : slot == 2 ? st.fx2Value : st.fx3Value) = value;
}
void chain_rows_set(Project& p, int chain, std::initializer_list<int> phrases, std::initializer_list<int> tsp = {}) {
    auto& ch = p.chains[static_cast<size_t>(chain)];
    int r = 0;
    for (const int ph : phrases) ch.phraseRefs[static_cast<size_t>(r++)] = ph;
    r = 0;
    for (const int t : tsp) ch.transposeValues[static_cast<size_t>(r++)] = t;
}
// Four stabs of one chord, cut short.
void organ_bar(Project& p, int phrase, Note root, int chd) {
    for (const int r : {2, 6, 10, 14}) {
        put(p, phrase, r, ORGAN, root, 0x70);
        fx(p, phrase, r, 1, songcore::FX_CHD, chd);
        fx(p, phrase, r, 2, songcore::FX_KILL, 0x05);
    }
}

}  // namespace

bool lesson_build_start(int lesson, songcore::SongcoreHost& host, FileSystem& fs) {
    Project& p = host.edit_project();
    bool ok = true;
    if (lesson == 8) return true;   // sampling starts its own song, FLIP, from nothing
    const std::string pack = sound_pack_root(fs) + "/";
    auto root = [&](int inst) { return p.instruments[static_cast<size_t>(inst)].root; };
    // Instruments are numbered as A, A hands them out: in the order the lessons add the sounds.
    constexpr int I_KICK = 0, I_CLAP = 1, I_HAT = 2, I_CONGA = 3, I_BASS = 4, I_ORGAN = 5, I_LEAD = 6, I_STRINGS = 7;
    if (lesson >= 3) {   // lesson 2: the drums
        p.tempo = 120;
        p.swing = 53;
        ok &= host.load_instrument_preset(I_KICK, pack + "Drums/01_Kicks-Sub/Punch_Kick/Punch_Kick_Punch.pti");
        ok &= host.load_instrument_preset(I_CLAP, pack + "Drums/03_Claps-Snaps/Clap_Cloud/Clap_Cloud_Bright.pti");
        ok &= host.load_instrument_preset(I_HAT, pack + "Drums/04_Closed-Hats/Tight_Hat/Tight_Hat_Bright.pti");
        ok &= host.load_instrument_preset(I_CONGA, pack + "Drums/08_Congas-Bongos/Conga_Body/Conga_Body_Round.pti");
        const int kick = new_phrase_on(p, KICK), clap = new_phrase_on(p, CLAP), hats = new_phrase_on(p, HAT),
                  conga = new_phrase_on(p, CONGA);
        if (kick >= 0)
            for (int r = 0; r < 16; r += 4) put(p, kick, r, I_KICK, root(I_KICK));
        if (clap >= 0) {
            put(p, clap, 4, I_CLAP, root(I_CLAP));
            put(p, clap, 12, I_CLAP, root(I_CLAP));
        }
        if (hats >= 0)
            for (int r = 0; r < 16; ++r) put(p, hats, r, I_HAT, root(I_HAT), r % 4 == 2 ? 0x7F : 0x50);
        if (conga >= 0)
            for (const int r : {3, 6, 10, 11, 14}) put(p, conga, r, I_CONGA, root(I_CONGA));
    }
    if (lesson >= 4) {   // lesson 3: A minor, the octave bass on one phrase, moved by TSP
        p.scaleKey = KEY_A;
        if (!p.scales.empty()) songcore::scale_apply_bank(p.scales[0], songcore::scale_bank_index_by_mask(MINOR));
        ok &= host.load_instrument_preset(I_BASS, pack + "Synths/01_Bass/Rubber_Pulse/Rubber_Pulse_Bite_Tight.pti");
        const int bass = new_phrase_on(p, BASS);
        if (bass >= 0) {
            for (int r = 0; r < 16; r += 2) put(p, bass, r, I_BASS, r % 4 == 2 ? Note{9, 2} : Note{9, 1});
            chain_rows_set(p, bass, {bass, bass, bass, bass}, {0, 5, 8, 7});
        }
    }
    if (lesson >= 5) {   // lesson 4: organ stabs Am7 D7 Fmaj7 E7, the lead's hook, answer and ending
        ok &= host.load_instrument_preset(I_ORGAN, pack + "Synths/08_Chords-Organs/Drawbar_Color/Drawbar_Color_Bright_Tight.pti");
        ok &= host.load_instrument_preset(I_LEAD, pack + "Synths/02_Leads/Sync_Line/Sync_Line_Glass_Tight.pti");
        const int organ = new_phrase_on(p, ORGAN);
        if (organ >= 0) {
            organ_bar(p, organ, {9, 3}, 0x70);
            organ_bar(p, D7_PHRASE, {2, 3}, 0x80);
            organ_bar(p, F_PHRASE, {5, 3}, 0x60);
            organ_bar(p, E7_PHRASE, {4, 3}, 0x80);
            chain_rows_set(p, organ, {organ, D7_PHRASE, F_PHRASE, E7_PHRASE});
        }
        const int hook = new_phrase_on(p, LEAD);
        if (hook >= 0) {
            const struct { int ph, row; Note n; } tune[] = {
                {hook, 0, {4, 5}}, {hook, 2, {7, 5}}, {hook, 4, {9, 5}}, {hook, 7, {7, 5}}, {hook, 10, {4, 5}},
                {ANSWER_PHRASE, 0, {2, 5}}, {ANSWER_PHRASE, 3, {4, 5}}, {ANSWER_PHRASE, 6, {0, 5}}, {ANSWER_PHRASE, 10, {9, 4}},
                {END_PHRASE, 0, {2, 5}}, {END_PHRASE, 3, {11, 4}}, {END_PHRASE, 6, {4, 5}},
            };
            for (const auto& t : tune) put(p, t.ph, t.row, I_LEAD, t.n);
            chain_rows_set(p, hook, {hook, ANSWER_PHRASE, hook, END_PHRASE});
        }
    }
    if (lesson >= 6) {   // lesson 5: a guide-tone string line, four-bar drums, the arrangement
        ok &= host.load_instrument_preset(I_STRINGS, pack + "Synths/07_Strings-Bowed/Ensemble/Ensemble_Velvet_Open.pti");
        const int strings = new_phrase_on(p, STRINGS);
        if (strings >= 0) {
            put(p, strings, 0, I_STRINGS, {4, 4}, 0x70);
            chain_rows_set(p, strings, {strings, strings, strings, strings}, {0, 2, 0, 4});
        }
        for (const int t : {KICK, CLAP, HAT, CONGA}) chain_rows_set(p, t, {t, t, t, t});
        p.phrases[REST_ID].steps[0].note = Note::OFF();
        chain_rows_set(p, REST_ID, {REST_ID, REST_ID, REST_ID, REST_ID});
        // SONG rows: 00 intro, 01 verse, 02-03 chorus, 04 break, 05-06 chorus.
        const std::vector<std::vector<int>> silent = {
            {CLAP, CONGA, BASS, ORGAN, STRINGS, LEAD}, {STRINGS, LEAD}, {}, {}, {KICK, CLAP, BASS, LEAD}, {}, {}};
        for (int t = KICK; t <= LEAD; ++t) {
            auto& refs = p.tracks[static_cast<size_t>(t)].chainRefs;
            if (refs.empty()) continue;
            const int own = refs[0];
            refs.assign(silent.size(), own);
            for (size_t row = 0; row < silent.size(); ++row)
                if (std::find(silent[row].begin(), silent[row].end(), t) != silent[row].end()) refs[row] = REST_ID;
        }
    }
    if (lesson >= 7) {   // lesson 6: the strings open every bar, echoes on the lead, room on the clap, vibrato
        fx(p, STRINGS, 0, 1, songcore::FX_LPF, 0x30);
        fx(p, STRINGS, 0, 2, songcore::FX_AUS, 0x80);
        fx(p, STRINGS, 15, 1, songcore::FX_AUF, 0xFF);
        p.instruments[I_LEAD].delaySend = 0x50;
        p.instruments[I_CLAP].reverbSend = 0x40;
        fx(p, END_PHRASE, 6, 1, songcore::FX_PVB, 0x44);
    }
    if (lesson >= 9) {   // lesson 7: a squelchy, driven bass with a filter envelope; strings that swell
        auto& bass = p.instruments[I_BASS];
        bass.filterRes = std::max(bass.filterRes, 0x60);
        bass.drive = std::max(bass.drive, 0x50);
        for (auto& m : bass.modSlots)
            if (m.dest == songcore::ModDest::FILTER_CUTOFF) m.amount = std::max(m.amount, 0x80);
        for (auto& m : p.instruments[I_STRINGS].modSlots)
            if (m.dest == songcore::ModDest::VOLUME && m.type == songcore::ModType::ADSR) m.attack = std::max(m.attack, 0x50);
    }
    if (lesson >= 10) {   // lesson 9: the mix
        p.tracks[HAT].volume = 0x60;
        p.tracks[CONGA].volume = 0x60;
        p.tracks[STRINGS].volume = 0x70;
        p.instruments[I_HAT].pan = 0x60;
        p.instruments[I_CONGA].pan = 0xA0;
        p.reverbWet = 0xA0;
    }
    if (lesson >= 11) {   // lesson 10: finishing
        p.limiterPreGain = 0x50;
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
    const bool onCourse = s.project && lesson_song(s.lessonsCursor + 1, s.project->name);
    c.draw_label(onCourse ? "A: open on this song   START: fresh copy   B: back" : "A: open   B: back",
                 x + 14, y + h - 22, t.textParam, 12);
}

}  // namespace pt::ui
