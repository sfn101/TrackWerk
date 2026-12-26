// The plain buttons — A, B, SELECT, START — and LIVE mode's two chords.

#include "ui/dispatch/dispatch_common.h"
#include "ui/modules/help_overlay.h"
#include "ui/screens_dx.h"

#include <algorithm>

#include "songcore/project_ops.h"
#include "songcore/traversal.h"
#include "ui/song_pointer.h"

namespace pt::ui {

// ─── The plain buttons ───────────────────────────────────────────────────────────────────────────

// A and B are the screen's: every screen's handler answers them (ui/dispatch/screens/).
void InputDispatcher::on_button_a() { route(Gesture::A); }
void InputDispatcher::on_button_b() { route(Gesture::B); }

void InputDispatcher::on_select() {
    if (load_running()) return;
    if (local_sample_range_open()) {
        route(Gesture::SELECT);
        return;
    }
    s_.helpFull = static_cast<HelpMode>(s_.settings.helpMode) == HelpMode::FULL;
    s_.helpOpen = !s_.helpFull;
    s_.helpScroll = 0;
}

void InputDispatcher::on_help_button(Button button) {
    if (button == Button::A) {
        s_.helpFull = !s_.helpFull;
        s_.helpOpen = !s_.helpFull;
        s_.helpScroll = 0;
    } else if (s_.helpFull && (button == Button::DPAD_UP || button == Button::DPAD_DOWN)) {
        // UP / DOWN scroll a topic longer than the box (phase B2); a short one does not move.
        std::string moreTitle;
        const HelpEntry* more = help_more_entry(s_, moreTitle);
        const int max = s_.settings.look != LOOK_OLD ? help_full_max_dx(s_) : help_overlay_max_scroll(help_entry(help_topic(s_)), more, moreTitle.c_str());
        s_.helpScroll = std::clamp(s_.helpScroll + (button == Button::DPAD_DOWN ? 3 : -3), 0, max);
    } else if (button == Button::B || button == Button::SELECT) {
        on_help_dismiss();
    } else if (button == Button::START) {
        toggle_first_beat();   // help's foot says so (draw_first_beat_help_strip): starts or ends First Beat
    } else if (button == Button::L_SHIFT && s_.firstBeat.active) {
        first_beat_step_back(s_);
        on_help_dismiss();
    }
}

void InputDispatcher::on_help_dismiss() {
    s_.helpOpen = false;
    s_.helpFull = false;
}

// Each screen that can start an audition stops its own — under the confirm and the FX picker too.
void InputDispatcher::on_stop_preview() { route(Gesture::STOP_PREVIEW); }

// A start after a TPO plays at the song's TEMPO, not at that TPO's.
void InputDispatcher::say_tempo_from_song(int row) {
    if (songcore::tempo_command_before(*s_.project, row)) set_status(s_, "TEMPO FROM SONG ROW", true);
}

void InputDispatcher::on_start() {
    if (route(Gesture::START)) return;
    // The transport — also under the THEME and EQ editors, so an edit is heard while it is dialled.
    if (host_.is_playing()) {
        host_.stop();
        return;
    }
    switch (s_.currentScreen) {
        // SONG plays from the cursor row.
        case ScreenType::SONG:
            host_.play_song(s_.cursorRow);
            say_tempo_from_song(s_.cursorRow);
            break;

        // CHAIN plays on its own track (fader, mute, FX), not channel 1; the remembered song cell breaks a
        // tie.
        case ScreenType::CHAIN:
            host_.play_chain(s_.currentChain,
                             songcore::track_of_chain(*s_.project, s_.currentChain,
                                                      remembered_song_track()),
                             s_.cursorRow);   // from the cursor's row, as SONG does
            break;

        // No song cursor: the song from the top. MIDI too — its OFFSET and the mapping list's VAL are
        // dialled against a playing song.
        case ScreenType::MIXER:
        case ScreenType::EFFECTS:
        case ScreenType::PERFORM:
        case ScreenType::VISUALIZER:
        case ScreenType::PROJECT:
        case ScreenType::SETTINGS:
        case ScreenType::MIDI:
        case ScreenType::MIDI_MAP: host_.play_song(0); break;

        // The rest play the phrase, through the chain on screen (one phrase may sit in five chains).
        default:
            host_.play_phrase(s_.currentPhrase,
                              songcore::track_of_phrase(*s_.project, s_.currentPhrase, s_.currentChain,
                                                        remembered_song_track()),
                              s_.currentScreen == ScreenType::PHRASE ? s_.cursorRow : 0);   // PHRASE: from the cursor
            break;
    }
}

// While the song plays outside LIVE mode, L+START held is FILL (the FIL condition). In LIVE mode it
// is SONG's chord.
void InputDispatcher::on_l_start() {
    if (host_.is_playing() && !host_.live_mode()) {
        host_.set_fill(true);
        s_.fillHeld = true;
        return;
    }
    route(Gesture::L_START);
}

void InputDispatcher::on_fill_release() {
    if (!s_.fillHeld) return;
    host_.set_fill(false);
    s_.fillHeld = false;
}

// How far into the song row you came through the CHAIN or PHRASE on screen sits: whole phrases before
// its chain row. 0 when the screen was not reached through that song cell.
static int steps_into_song_row(const AppState& s) {
    if (s.currentScreen != ScreenType::CHAIN && s.currentScreen != ScreenType::PHRASE) return 0;
    const songcore::Project& p = *s.project;
    if (s.currentChain < 0 || songcore::chain_at(p, pointer_track(s), pointer_song_row(s)) != s.currentChain)
        return 0;
    const int row = std::clamp(pointer_chain_row(s), 0, songcore::CHAIN_ROWS - 1);
    if (s.currentScreen == ScreenType::PHRASE && songcore::phrase_at(p, s.currentChain, row) != s.currentPhrase)
        return 0;
    const songcore::Chain& chain = p.chains[static_cast<size_t>(s.currentChain)];
    int phrases = 0;
    for (int r = 0; r < row; ++r)
        if (!songcore::chain_is_empty(chain, r)) ++phrases;
    return phrases * songcore::PHRASE_ROWS;
}

// Below SONG, where START plays one chain or phrase, R+START plays every track from the song row you
// came through — on CHAIN and PHRASE from that chain row's phrase, the other tracks as far in.
// ⚠️ A list, not a default: the chord reaches the browser and the sample editor too.
void InputDispatcher::on_r_start() {
    if (route(Gesture::R_START)) return;
    switch (s_.currentScreen) {
        case ScreenType::CHAIN:
        case ScreenType::PHRASE:
        case ScreenType::TABLE:
        case ScreenType::GROOVE:
        case ScreenType::SCALE:
        case ScreenType::CHORD:
        case ScreenType::INSTRUMENT:
        case ScreenType::INST_POOL:
        case ScreenType::MODS:
            if (host_.is_playing()) {
                host_.stop();
            } else if (host_.live_mode()) {
                // LIVE has no "all eight": the row launches as a scene, an empty cell silent.
                host_.play_song_live(pointer_song_row(s_), live_row_mask(pointer_song_row(s_)),
                                     steps_into_song_row(s_));
            } else {
                host_.play_song(pointer_song_row(s_), steps_into_song_row(s_));
                say_tempo_from_song(pointer_song_row(s_));
            }
            break;
        default:
            break;
    }
}

void InputDispatcher::on_a_start() { route(Gesture::A_START); }

}  // namespace pt::ui
