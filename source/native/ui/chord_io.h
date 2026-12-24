#pragma once

// `.ptc`: one of the song's chords as a file to save and share (specs/chord-editor.md). Read through the
// song's own chord parser, so a file is checked like a song; a load never touches the slot's `id`.

#include <string>

#include "songcore/model.h"
#include "songcore/project_io.h"
#include "ui/filesystem.h"
#include "vendor/nlohmann/json.hpp"

namespace pt::ui {

inline constexpr const char* CHORD_FILE_EXT = "ptc";

// `Presets/Chords`, made on first use; empty with no folder granted (Android).
inline std::string chords_directory(FileSystem& fs) { return fs.make_app_folder("Presets/Chords"); }

inline std::string serialize_chord(const songcore::Chord& c) {
    songcore::JsonWriter w{songcore::JsonLayout::Pretty};
    w.begin_object();
    songcore::emit_format(w, songcore::CHORD_FORMAT);
    w.field_string("name", c.name);
    songcore::detail::emit_int_array(w, "notes", c.notes);
    w.end_object();
    return std::move(w.out);
}

// False when it is not a JSON object, its version is broken, it is from a newer TrackWerk, or it lists
// no notes. `out` keeps its id.
inline bool parse_chord_text(const std::string& text, songcore::Chord& out) {
    const nlohmann::json j = nlohmann::json::parse(text, nullptr, /*allow_exceptions=*/false);
    if (songcore::check_format(j, songcore::CHORD_FORMAT) != songcore::FormatCheck::OK) return false;
    const auto notes = j.find("notes");
    if (notes == j.end() || !notes->is_array() || notes->empty()) return false;
    songcore::Chord c = songcore::detail::parse_chord(j, out.id);
    c.id = out.id;
    out  = c;
    return true;
}

inline bool save_chord_file(FileSystem& fs, const std::string& path, const songcore::Chord& c) {
    return fs.write_file(path, serialize_chord(c));
}

inline bool load_chord_file(FileSystem& fs, const std::string& path, songcore::Chord& out) {
    std::string text;
    if (!fs.read_file(path, text)) return false;
    return parse_chord_text(text, out);
}

// Write the built-in chords to Presets/Chords, only when it holds no `.ptc` at all (a user who deleted
// them meant it). Never overwrites. Returns how many were written.
inline int seed_chord_bank(FileSystem& fs) {
    const std::string dir = chords_directory(fs);
    if (dir.empty() || folder_has_extension(fs, dir, CHORD_FILE_EXT)) return 0;
    int written = 0;
    for (int i = 0; i < songcore::CHORD_PRESET_COUNT; ++i) {
        const std::string safe = safe_file_name(songcore::CHORD_PRESETS[i].name);
        const std::string path = dir + "/" + (safe.empty() ? std::string("CHORD") : safe) + "." + CHORD_FILE_EXT;
        if (fs.file_exists(path)) continue;
        songcore::Chord c(0);
        c.name = songcore::CHORD_PRESETS[i].name;
        c.notes.assign(songcore::CHORD_PRESETS[i].semitones,
                       songcore::CHORD_PRESETS[i].semitones + songcore::CHORD_PRESETS[i].count);
        if (save_chord_file(fs, path, c)) ++written;
    }
    return written;
}

}  // namespace pt::ui
