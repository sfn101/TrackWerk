// The CHORD screen (specs/chord-editor.md): its buttons, what A does, hearing the chord, and its file.

#include "ui/dispatch/dispatch_common.h"

#include "songcore/chords.h"
#include "ui/chord_io.h"   // .ptc

#include <string>

namespace pt::ui {

namespace {
// The instrument START plays the chord on: the current one if it makes a sound, else the first that
// does. −1 when none has a sound yet.
int chord_preview_instrument(const songcore::SongcoreHost& host, int current) {
    const auto& pool = host.project().instruments;
    auto sounds = [&](int id) {
        return id >= 0 && id < static_cast<int>(pool.size()) &&
               (pool[static_cast<size_t>(id)].instrumentType == songcore::InstrumentType::EXTERNAL ||
                host.instrument_media_ready(id));
    };
    if (sounds(current)) return current;
    for (int id = 0; id < static_cast<int>(pool.size()); ++id)
        if (sounds(id)) return id;
    return -1;
}
}  // namespace

GestureResult InputDispatcher::chord_screen(Gesture g) {
    switch (g) {
        case Gesture::A:
            chord_row_action();
            return GestureResult::TAKEN;

        case Gesture::B_LEFT:
        case Gesture::B_RIGHT:
            s_.currentChord = step_wrapping(s_.currentChord, g == Gesture::B_LEFT ? -1 : +1, songcore::POOL_CHORDS);
            chord_preview_follow();
            return GestureResult::TAKEN;

        // B+UP/DOWN: the next / previous SOUND, from any row; a ringing chord changes over at once.
        case Gesture::B_UP:
        case Gesture::B_DOWN:
            s_.chordSound = step_wrapping(s_.chordSound, g == Gesture::B_UP ? +1 : -1, CHORD_SOUND_CHOICES);
            set_status(s_, std::string("SOUND ") + chord_sound_name(s_.chordSound), true);
            chord_preview_follow();
            return GestureResult::TAKEN;

        // START plays the chord at C-4, laid out as VOICING says, on SOUND; START again stops it. Edits
        // are heard while it rings. While the song plays, START stops the song as everywhere.
        case Gesture::START:
            if (host_.is_playing()) return GestureResult::PASS;
            if (host_.chord_preview_ringing()) host_.chord_preview_stop();
            else                               chord_preview_start();
            return GestureResult::TAKEN;

        // A press keeps the chord ringing, so it can be edited by ear; leaving the screen stops it.
        case Gesture::STOP_PREVIEW:
            if (!host_.chord_preview_ringing()) host_.stop_preview();
            return GestureResult::TAKEN;

        default:
            return GestureResult::PASS;
    }
}

void InputDispatcher::chord_preview_start() {
    int instrument = -1;
    if (s_.chordSound == CHORD_SOUND_INST) {
        instrument = chord_preview_instrument(host_, s_.currentInstrument);
        if (instrument < 0) {
            set_status(s_, "NO INSTRUMENT HAS A SOUND", false);
            return;
        }
        if (instrument != s_.currentInstrument) set_status(s_, "PLAYS ON INSTRUMENT " + songcore::hex2(instrument), true);
    }
    host_.stop_preview(/*cut=*/true);
    host_.chord_preview(s_.chordSound, (s_.currentChord << 4) | (s_.chordVoicing & 0x0F), instrument);
}

void InputDispatcher::chord_preview_follow() {
    if (host_.chord_preview_ringing()) chord_preview_start();
}

ChordState InputDispatcher::chord_state(const songcore::Project& p) const {
    ChordState cs{p.chords[static_cast<size_t>(s_.currentChord)]};
    cs.slot         = s_.currentChord;
    cs.voicing      = s_.chordVoicing;
    cs.sound        = s_.chordSound;
    cs.cursorRow    = s_.chordCursorRow;
    cs.cursorColumn = s_.chordCursorColumn;
    cs.keyCursor    = s_.chordKeyCursor;
    cs.scaleMask    = chord_scale_mask(p);
    return cs;
}

CursorContext InputDispatcher::chord_context() const { return chordModule_.cursor_context(chord_state(*s_.project)); }

bool InputDispatcher::chord_edit(const InputAction& action) {
    songcore::Chord& chord = host_.edit_project().chords[static_cast<size_t>(s_.currentChord)];
    const ChordInputResult r = chordModule_.handle_input(chord, s_.currentChord, s_.chordVoicing, s_.chordCursorRow,
                                                         s_.chordCursorColumn, action, s_.chordSound);
    if (r.newSlot >= 0) s_.currentChord = r.newSlot;
    if (r.newVoicing >= 0) s_.chordVoicing = r.newVoicing;
    if (r.newSound >= 0) s_.chordSound = r.newSound;
    // The notes themselves follow on the next poll; a new slot, layout or sound is a new request.
    if (r.newSlot >= 0 || r.newVoicing >= 0 || r.newSound >= 0) chord_preview_follow();
    if (r.cleared >= 0) s_.chordCleared = r.cleared;
    return r.modified;
}

void InputDispatcher::chord_row_action() {
    songcore::Project& p = host_.edit_project();
    songcore::Chord& chord = p.chords[static_cast<size_t>(s_.currentChord)];

    if (s_.chordCursorRow == CHORD_NAME_ROW) {
        switch (s_.chordCursorColumn) {
            case CHORD_NAME_COL_NAME:
                open_qwerty(QwertyContext::CHORD_NAME, chord.name, "CHORD NAME:", "", songcore::CHORD_NAME_MAX);
                return;
            case CHORD_NAME_COL_SAVE: {
                const std::string dir = chords_directory(fs_);
                if (dir.empty()) { set_status(s_, "NO FOLDER", false); return; }
                const std::string seed = safe_file_name(chord.name);
                open_qwerty(QwertyContext::CHORD_SAVE, seed.empty() ? "CHORD" : seed, "SAVE CHORD:", dir,
                            /*max_length=*/20, /*clear_on_first_b=*/true);
                return;
            }
            case CHORD_NAME_COL_LOAD: {
                const std::string dir = chords_directory(fs_);
                if (dir.empty()) { set_status(s_, "NO FOLDER", false); return; }
                open_file_browser(AppState::BrowserPurpose::LOAD_CHORD, dir, {CHORD_FILE_EXT});
                return;
            }
            default: return;
        }
    }

    // A on KEYS: the key under the cursor goes in or out of the chord.
    if (s_.chordCursorRow == CHORD_KEYS_ROW) {
        switch (chord_toggle_key(chord, s_.chordKeyCursor)) {
            case ChordKeyResult::ADDED:
            case ChordKeyResult::REMOVED: mark_modified(); break;
            case ChordKeyResult::ROOT:    set_status(s_, "THE ROOT STAYS", false); break;
            case ChordKeyResult::FULL:    set_status(s_, "4 NOTES MAX", false); break;
        }
        return;
    }

    // A on a `--` NOTE row: the next note comes back, at what A+B last cleared, or the next free one above
    // when the chord has that note by now. Four at most.
    const int k = chord_row_note(s_.chordCursorRow);
    if (k > 0 && k >= static_cast<int>(chord.notes.size()) && chord.notes.size() < songcore::CHORD_MAX_NOTES) {
        chord.notes.push_back(chord_returning_note(chord, s_.chordCleared));
        s_.chordCursorRow = CHORD_NOTE_ROW + static_cast<int>(chord.notes.size()) - 1;
        mark_modified();
    }
}

void InputDispatcher::save_chord_as(const std::string& dir, const std::string& typed_text) {
    const std::string path = typed_save_path(QwertyContext::CHORD_SAVE, dir, typed_text);
    songcore::Chord& chord = host_.edit_project().chords[static_cast<size_t>(s_.currentChord)];
    // The chord takes the name it was saved under, which clears the `*`; only once the file is written.
    songcore::Chord saved = chord;
    if (!typed_text.empty()) saved.name = typed_text;
    saved.name = saved.name.substr(0, songcore::CHORD_NAME_MAX);
    const bool ok = save_chord_file(fs_, path, saved);
    if (ok && chord.name != saved.name) {
        chord.name = saved.name;
        mark_modified();
    }
    set_status(s_, ok ? "CHORD SAVED" : "SAVE FAILED", ok);
}

}  // namespace pt::ui
