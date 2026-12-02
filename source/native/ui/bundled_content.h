#pragma once

// Files the release carries beside the program (the demo songs, the lessons' samples): `content/` next to
// the executable on desktop, `assets/content/` in the APK. content/MANIFEST.txt names them:
//
//   version 1
//   Projects/Demos/SUNSET-DRIVE.ptp
//   Samples/TrackWerk Lessons/snare.wav
//
//   Projects/Demos/Gymno Flip/GYMNO-FLIP.ptp      (a song with its samples beside it)
//
// Each goes into the data folder of the same name (Projects or Samples), one or two sub-folders deep. A file already
// there is never overwritten. The copy runs once per manifest version, so a demo the user deleted comes back
// only with a newer release's content.

#include <functional>
#include <string>

namespace pt::ui {

class FileSystem;

// `read(relativePath, bytes)` reads one bundled file (the manifest is "MANIFEST.txt"). `seenVersion` is the
// version copied last (settings.json); it is raised when this run copies. Returns the files written.
int seed_bundled_content(FileSystem& fs, int& seenVersion,
                         const std::function<bool(const std::string&, std::string&)>& read);

}  // namespace pt::ui
