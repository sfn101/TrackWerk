#pragma once

// The lessons course (specs/help-and-lessons.md, phase C). First Beat (ui/first_beat.h) is lesson 1;
// lessons 2 and on run on the same card, ticked off the same way: by the song, the screen and the
// transport, never a timer. The card shows only the doing; the why is in docs/lessons-en.md, one
// chapter per lesson.
//
// Every lesson after the first adds to one song, LESSONS. Opened on a LESSONS song a lesson carries
// on there; opened anywhere else (or with START in the list) it builds its own starting point in code,
// the song as the earlier lessons leave it, in a new project under a free LESSONS name.

#include <string>

namespace songcore { class SongcoreHost; struct Project; }

namespace pt::ui {

class Canvas;
class FileSystem;
struct AppState;
struct FirstBeatText;

inline constexpr int LESSON_COUNT = 10;   // 1 is First Beat; the course grows to 10

// The lesson's name in the list, and what the player made, for its done card.
const char* lesson_name(int lesson);
const char* lesson_made(int lesson);
// Counted steps of lesson 2 and on (First Beat counts its own).
int lesson_step_count(int lesson);
// One step's card texts; `step == lesson_step_count` is the done card.
FirstBeatText lesson_text(int lesson, int step);
// Is that step done in the song, the screen and the transport now?
bool lesson_step_done(const AppState& s, int lesson, int step, bool playing);

// Is lesson `lesson` ticked as done in the settings?
bool lesson_done(const AppState& s, int lesson);
// The song a lesson works on: "FLIP" for lesson 8 (sampling has its own song), "LESSONS" for the others.
const char* lesson_song_base(int lesson);
// `name` is that lesson's song: its base name, then digits (LESSONS, LESSONS2 …).
bool lesson_song(int lesson, const std::string& name);

// The starting point of `lesson` (2 and on): what the lessons before it leave, put into the open
// (new, empty) project. Sounds come from the factory pack; a missing one leaves its slot empty and
// returns false, the notes are written either way.
bool lesson_build_start(int lesson, songcore::SongcoreHost& host, FileSystem& fs);

// The LESSONS list, drawn over help while it is open.
void draw_lessons_list(Canvas& c, const AppState& s);

}  // namespace pt::ui
