#include "ui/settings_store.h"

#include <algorithm>
#include <string>

#include "ui/sample_granular_presets.h"
#include "ui/sound_browser.h"
#include "ui/theme_io.h"
#include "ui/look_dx.h"
#include "ui/pattern_dx.h"
#include "ui/demo_font_style.h"
#include "studio/synth_groups.h"
#include "vendor/nlohmann/json.hpp"

namespace pt::ui {

namespace {

using nlohmann::json;

// settings.json as load_settings last read it; every save writes this app's values over it.
json& loaded_settings() { static json j = json::object(); return j; }

// ⚠️ Every key serialize_settings writes only sometimes, or turning it off would leave the old value.
const char* const kOptionalKeys[] = {"fontStyle", "sceneMotion", "motion", "sourceYoutube", "sampleGranularFavorites",
                                     "soundFavorites", "soundRecent", "soundPreviewLevel", "firstBeatDone", "bundledContent",
                                     "wideScreen", "look", "lookPalette", "lookSide", "lookSize", "lookReverse", "lookFont", "lookPattern",
                                     "lookColors",
                                     "midi_test_channel", "extraSynths", "frameRate"};

// "extraSynths", sorted and without doubles; anything that is not an extra synth's number is ignored.
std::vector<int> parse_extras(const json& j) {
    std::vector<int> out;
    if (const auto it = j.find("extraSynths"); it != j.end() && it->is_array()) {
        for (const auto& v : *it) {
            if (!v.is_number_integer()) continue;
            const auto m = v.get<int64_t>();
            if (m >= 0 && m < 256 && studio::synth_is_extra(static_cast<int>(m))) out.push_back(static_cast<int>(m));
        }
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

// An absent or wrong-typed key leaves the default alone.
bool get_bool(const json& j, const char* key, bool fallback) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_boolean()) return fallback;
    return it->get<bool>();
}

int get_int(const json& j, const char* key, int fallback) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_number_integer()) return fallback;
    return it->get<int>();
}

std::string get_string(const json& j, const char* key, const std::string& fallback) {
    const auto it = j.find(key);
    if (it == j.end() || !it->is_string()) return fallback;
    return it->get<std::string>();
}

int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

constexpr int VISUALIZER_COUNT = 23;   // VisualizerType — SCOPE … RIDGES

}  // namespace

std::vector<int> read_extra_synths(FileSystem& fs) {
    std::string blob;
    if (!fs.read_file(fs.settings_path(), blob)) return {};
    const json j = json::parse(blob, nullptr, /*allow_exceptions=*/false);
    return j.is_object() ? parse_extras(j) : std::vector<int>{};
}

bool write_extra_synth(FileSystem& fs, int model, bool add) {
    json j = json::object();
    std::string blob;
    if (fs.read_file(fs.settings_path(), blob)) {
        j = json::parse(blob, nullptr, /*allow_exceptions=*/false);
        if (!j.is_object()) return false;   // a damaged file is left as it is
    } else if (fs.file_exists(fs.settings_path())) {
        return false;
    }
    std::vector<int> list = parse_extras(j);
    list.erase(std::remove(list.begin(), list.end(), model), list.end());
    if (add && studio::synth_is_extra(model)) list.insert(std::lower_bound(list.begin(), list.end(), model), model);
    j["extraSynths"] = list;
    return fs.write_file(fs.settings_path(), j.dump(2, ' ', false, json::error_handler_t::replace) + "\n");
}

bool load_settings(FileSystem& fs, SettingsValues& values, Theme& theme) {
    loaded_settings() = json::object();
    values.extraSynths.clear();
    studio::set_added_extras({});
    std::string blob;
    if (!fs.read_file(fs.settings_path(), blob)) return false;   // first launch

    const json j = json::parse(blob, nullptr, /*allow_exceptions=*/false);
    if (!j.is_object()) return false;
    loaded_settings() = j;
    values.extraSynths = parse_extras(j);
    studio::set_added_extras(values.extraSynths);

    // SCALING: the three-way "scaling"; an older file's "scalingBilinear" carries over as BILINEAR/INT.
    if (const auto it = j.find("scaling"); it != j.end() && it->is_number_integer() &&
                                           it->get<int64_t>() >= SCALING_INT && it->get<int64_t>() <= SCALING_BILINEAR)
        values.scaling = static_cast<int>(it->get<int64_t>());
    else if (const auto old = j.find("scalingBilinear"); old != j.end() && old->is_boolean())
        values.scaling = old->get<bool>() ? SCALING_BILINEAR : SCALING_INT;
    // Unknown/future IDs and wrong types fall back to the existing classic face.
    values.fontStyle=0;
    if(const auto font=j.find("fontStyle");font!=j.end()){
        if(font->is_number_unsigned()){
            const auto id=font->get<uint64_t>();
            if(id<kDemoFontStyleCount)values.fontStyle=static_cast<int>(id);
        }else if(font->is_number_integer()){
            const auto id=font->get<int64_t>();
            if(id>=0&&id<kDemoFontStyleCount)values.fontStyle=static_cast<int>(id);
        }
    }
    // LOOK: unknown, out of range or missing values are the defaults (LINE, each theme's own palette and side).
    const auto in_range = [](const json& v, int lo, int hi, int fallback) {
        if (!v.is_number_integer() || (v.is_number_unsigned() && v.get<uint64_t>() > INT32_MAX)) return fallback;
        const int64_t n = v.get<int64_t>();
        return n >= lo && n <= hi ? static_cast<int>(n) : fallback;
    };
    const auto look_int = [&](const char* key, int lo, int hi, int fallback) {
        const auto it = j.find(key);
        return it == j.end() ? fallback : in_range(*it, lo, hi, fallback);
    };
    const auto look_array = [&](const char* key, int (&out)[THEME_COUNT], int lo, int hi, const int (&fallback)[THEME_COUNT]) {
        std::copy(fallback, fallback + THEME_COUNT, out);
        const auto it = j.find(key);
        if (it == j.end() || !it->is_array()) return;
        for (size_t i = 0; i < THEME_COUNT && i < it->size(); ++i) out[i] = in_range((*it)[i], lo, hi, fallback[i]);
    };
    const SettingsValues own;
    values.look = look_int("look", 0, LOOK_OLD, 0);
    values.lookSize = look_int("lookSize", 1, 3, 1);
    values.lookReverse = look_int("lookReverse", 0, 1, 0);
    look_array("lookPalette", values.lookPalette, 0, palette_count() - 1, own.lookPalette);
    look_array("lookSide", values.lookSide, 0, 2, own.lookSide);
    look_array("lookFont", values.lookFont, -1, dx_font_count() - 1, own.lookFont);
    look_array("lookPattern", values.lookPattern, 0, PATTERN_COUNT - 1, own.lookPattern);
    // Changed colours: a list of 13 for each theme, or anything else for none. A bad one drops the theme's whole list.
    for (auto& theme : values.lookColors) std::fill(std::begin(theme), std::end(theme), Argb{0});
    if (const auto it = j.find("lookColors"); it != j.end() && it->is_array())
        for (size_t k = 0; k < THEME_COUNT && k < it->size(); ++k) {
            const json& list = (*it)[k];
            if (!list.is_array() || list.size() != LOOK_COLORS ||
                !std::all_of(list.begin(), list.end(), [](const json& v) { return v.is_number_unsigned() && v.get<uint64_t>() <= 0xFFFFFFu; })) continue;
            for (size_t i = 0; i < LOOK_COLORS; ++i) values.lookColors[k][i] = 0xFF000000u | list[i].get<uint32_t>();
        }
    // "sceneMotion" is the ON / OFF of 1.3: OFF stays OFF, ON becomes CALM.
    values.motion = clamp(get_int(j, "motion", get_bool(j, "sceneMotion", true) ? MOTION_CALM : MOTION_OFF),
                          int(MOTION_OFF), int(MOTION_SHOW));
    values.sourceYoutube      = get_bool(j, "sourceYoutube",      false);
    values.insertBefore       = get_bool(j, "insertBefore",       values.insertBefore);
    values.cursorRemember     = get_bool(j, "cursorRemember",     values.cursorRemember);
    values.notePreviewEnabled = get_bool(j, "notePreview",        values.notePreviewEnabled);

    // This upgrade enables the requested sample memory once; a later explicit REFRESH persists.
    values.rememberFolder     = get_int(j, "sampleFolderMemoryVersion", 0) >= 1
                                  ? get_bool(j, "rememberFolder", values.rememberFolder) : true;
    values.lastSampleFolder   = get_string(j, "lastSampleFolder", values.lastSampleFolder);
    values.lastSampleSelection = get_string(j, "lastSampleSelection", values.lastSampleSelection);
    values.lastSampleCursor   = clamp(get_int(j, "lastSampleCursor", 0), 0, 1000000);
    values.lastSampleScroll   = clamp(get_int(j, "lastSampleScroll", 0), 0, 1000000);
    values.lastSampleSort     = clamp(get_int(j, "lastSampleSort", 2), 0, FILE_SORT_MODE_COUNT - 1);
    auto& favorites = values.sampleGranularFavorites;
    favorites.clear();
    if (const auto saved = j.find("sampleGranularFavorites"); saved != j.end() && saved->is_array()) {
        for (const auto& id : *saved) {
            if (favorites.size() == kSampleGranularPerCategory) break;
            if (!id.is_number_integer()) continue;
            const auto index64 = id.get<uint64_t>();
            if (index64 >= kSampleGranularFactoryCount) continue;
            const int index = static_cast<int>(index64);
            if (std::find(favorites.begin(), favorites.end(), index) == favorites.end())
                favorites.push_back(index);
        }
    }
    // The sound browser's lists: a damaged or hand-edited entry is skipped, duplicates collapse, and
    // the lists stay bounded; an older file without them leaves both empty.
    auto read_keys = [&](const char* name, std::vector<std::string>& out, int max) {
        out.clear();
        const auto saved = j.find(name);
        if (saved == j.end() || !saved->is_array()) return;
        for (const auto& key : *saved) {
            if (static_cast<int>(out.size()) == max) break;
            if (!key.is_string()) continue;
            const auto k = key.get<std::string>();
            if (sound_key_valid(k) && std::find(out.begin(), out.end(), k) == out.end()) out.push_back(k);
        }
    };
    read_keys("soundFavorites", values.soundFavorites, kSoundFavoritesMax);
    read_keys("soundRecent", values.soundRecent, kSoundRecentMax);
    values.soundPreviewLevel = clamp(get_int(j, "soundPreviewLevel", kSoundPreviewLevelDefault) / 10 * 10,
                                     kSoundPreviewLevelMin, kSoundPreviewLevelMax);
    values.navSongRelative    = get_bool(j, "navSongRelative", values.navSongRelative);
    values.traceEnabled       = get_bool(j, "trace",              values.traceEnabled);

    values.abxyIndex          = clamp(get_int(j, "abxy", values.abxyIndex), 0, 2);
    // TOUCH BUTTONS: the three-way "touchButtons"; an older file's touchButtonsWithPad carries over.
    if (const auto it = j.find("touchButtons"); it != j.end() && it->is_number_integer() &&
                                                it->get<int64_t>() >= TOUCH_AUTO && it->get<int64_t>() <= TOUCH_OFF)
        values.touchButtons = static_cast<int>(it->get<int64_t>());
    else
        values.touchButtons = get_bool(j, "touchButtonsWithPad", false) ? TOUCH_ALWAYS : TOUCH_AUTO;

    values.metronomeEnabled   = get_bool(j, "metronome", values.metronomeEnabled);
    values.metronomeVolume    = clamp(get_int(j, "metronomeVolume", values.metronomeVolume), 0, 255);

    values.helpMode           = clamp(get_int(j, "help", values.helpMode), 0, 2);
    values.interpDefault      = clamp(get_int(j, "interpDefault", values.interpDefault), 0, 4);
    values.interpLimit        = clamp(get_int(j, "interpLimit", values.interpLimit), 0, 4);
    values.voiceMode          = clamp(get_int(j, "voiceMode", values.voiceMode), 0, 1);
    const int frameRate       = get_int(j, "frameRate", 0);
    values.frameRate          = frameRate == 1 || frameRate == 2 ? frameRate : 0;   // anything else is AUTO
    values.keyBar             = get_bool(j, "keyBar", values.keyBar);

    // ── MIDI: the cable's half (the song's half is in the .twx) ──────────────────────────────────
    // Devices by name — port lists reorder on every replug; a missing name resolves to OFF.
    values.midiOutDevice      = get_string(j, "midi_out_device", values.midiOutDevice);
    values.midiInDevice       = get_string(j, "midi_in_device", values.midiInDevice);
    values.midiOffsetMs       = clamp(get_int(j, "midi_offset_ms", values.midiOffsetMs), -99, 99);
    // ⚠️ After the line above, which its fallback reads: an older file is AUTO only if its offset was 0.
    values.midiOffsetAuto     = get_bool(j, "midi_offset_auto", values.midiOffsetMs == 0);
    values.midiSyncOut        = get_bool(j, "midi_sync_out", values.midiSyncOut);
    values.midiSyncIn         = clamp(get_int(j, "midi_sync_in", values.midiSyncIn), 0, 2);
    // 0-15 or `MIDI_CTL_CH_ALL`; out of range (an older build's `-1`) → ALL.
    values.midiControlChannel = get_int(j, "midi_control_channel", values.midiControlChannel);
    if (values.midiControlChannel < 0 || values.midiControlChannel > songcore::MIDI_CTL_CH_ALL)
        values.midiControlChannel = songcore::MIDI_CTL_CH_ALL;
    values.midiTestChannel = get_int(j, "midi_test_channel", values.midiTestChannel);
    if (values.midiTestChannel < 0 || values.midiTestChannel > 15) values.midiTestChannel = 0;
    values.midiInVoices = get_int(j, "midi_in_voices", values.midiInVoices);
    if (values.midiInVoices < 1 || values.midiInVoices > 8) values.midiInVoices = 4;
    values.midiVelocity = get_bool(j, "midi_velocity", values.midiVelocity);
    values.audioOutput  = get_string(j, "audio_output", values.audioOutput);   // a driver name

    values.autosaveResumeAuto = get_bool(j, "autosaveResumeAuto", values.autosaveResumeAuto);
    values.firstBeatDone = get_bool(j, "firstBeatDone", values.firstBeatDone);
    values.bundledContent = std::max(0, get_int(j, "bundledContent", values.bundledContent));
    values.wideScreen = get_bool(j, "wideScreen", values.wideScreen);

    // ── The device rows, read and written on every platform even where not shown ─────────────────
    // ⚠️ Android's prefs import writes these keys before boot; a key one side writes and the other drops
    // would be lost on the first quit. SKIN and OVERLAY are stable names, resolved by the shell.
    values.portraitSkin       = get_string(j, "portrait_skin", values.portraitSkin);
    values.overlayName        = get_string(j, "overlay_name",  values.overlayName);
    values.buttonSoundEnabled = get_bool(j, "buttonSound",  values.buttonSoundEnabled);
    values.buttonVibroEnabled = get_bool(j, "buttonVibro",  values.buttonVibroEnabled);
    values.buttonSoundVolume  = clamp(get_int(j, "buttonSoundVolume", values.buttonSoundVolume), 0, 255);
    values.vibroPower         = clamp(get_int(j, "vibroPower",        values.vibroPower),        0, 255);
    values.overlayStrength    = clamp(get_int(j, "overlayStrength",   values.overlayStrength),   0, 255);

    // The user's, not the theme's: read first, so the theme load below cannot overwrite it.
    const int viz = clamp(get_int(j, "visualizer", static_cast<int>(theme.visualizerType)),
                          0, VISUALIZER_COUNT - 1);

    // ⚠️ The whole palette, not its name: an invented palette exists nowhere else. Through the `.ptt`
    // parser, so the two formats cannot drift.
    if (const auto it = j.find("appTheme"); it != j.end() && it->is_object())
        parse_theme(it->dump(), theme);
    else
        theme = theme_by_name(get_string(j, "theme", theme.name), theme.visualizerType);  // an older file

    theme.visualizerType = static_cast<VisualizerType>(viz);
    // The earlier theme stays whole in the file and here; a new look colours the screens through the palette.
    earlier_theme() = theme;
    if (values.look != LOOK_OLD) theme = theme_from_look(make_look(values), theme.visualizerType);
    return true;
}

namespace {

// The exact bytes settings.json should hold — both the comparison and the write use it.
std::string serialize_settings(const SettingsValues& values, const Theme& theme) {
    // Over the file as loaded, so a key only a newer TrackWerk knows survives this one.
    json j = loaded_settings();
    for (const char* key : kOptionalKeys) j.erase(key);
    j["scaling"]            = values.scaling;
    j["scalingBilinear"]    = values.scaling == SCALING_BILINEAR;   // for older builds
    if(valid_demo_font_style(values.fontStyle))j["fontStyle"]=valid_demo_font_style(values.fontStyle);
    if(values.motion!=MOTION_CALM)j["motion"]=values.motion;
    if (values.look != 0) j["look"] = values.look;
    if (values.lookSize != 1) j["lookSize"] = values.lookSize;
    if (values.lookReverse) j["lookReverse"] = values.lookReverse;
    j["lookPalette"] = std::vector<int>(values.lookPalette, values.lookPalette + THEME_COUNT);
    j["lookSide"] = std::vector<int>(values.lookSide, values.lookSide + THEME_COUNT);
    const auto all = [](const int (&v)[THEME_COUNT], int plain) { return std::all_of(v, v + THEME_COUNT, [=](int n) { return n == plain; }); };
    if (!all(values.lookFont, -1)) j["lookFont"] = std::vector<int>(values.lookFont, values.lookFont + THEME_COUNT);
    if (!all(values.lookPattern, 0)) j["lookPattern"] = std::vector<int>(values.lookPattern, values.lookPattern + THEME_COUNT);
    json colors = json::array();
    bool changed = false;
    for (const auto& theme : values.lookColors) {
        json list = json::array();
        if (theme[0]) for (const Argb v : theme) list.push_back(v & 0xFFFFFFu);
        changed |= theme[0] != 0;
        colors.push_back(list);
    }
    if (changed) j["lookColors"] = colors;
    if(values.sourceYoutube)j["sourceYoutube"]=true;
    if (!values.extraSynths.empty()) j["extraSynths"] = values.extraSynths;
    j["insertBefore"]       = values.insertBefore;
    j["cursorRemember"]     = values.cursorRemember;
    j["notePreview"]        = values.notePreviewEnabled;
    j["rememberFolder"]     = values.rememberFolder;
    j["sampleFolderMemoryVersion"] = 1;
    j["lastSampleFolder"]   = values.lastSampleFolder;
    j["lastSampleSelection"] = values.lastSampleSelection;
    j["lastSampleCursor"]   = values.lastSampleCursor;
    j["lastSampleScroll"]   = values.lastSampleScroll;
    j["lastSampleSort"]     = values.lastSampleSort;
    if (!values.sampleGranularFavorites.empty()) j["sampleGranularFavorites"] = values.sampleGranularFavorites;
    // Written only when used, so an older file stays byte-identical.
    if (!values.soundFavorites.empty()) j["soundFavorites"] = values.soundFavorites;
    if (!values.soundRecent.empty()) j["soundRecent"] = values.soundRecent;
    if (values.soundPreviewLevel != kSoundPreviewLevelDefault) j["soundPreviewLevel"] = values.soundPreviewLevel;
    j["navSongRelative"]    = values.navSongRelative;
    j["abxy"]               = values.abxyIndex;            // 0 AUTO, 1 XBOX, 2 NINTENDO
    j["touchButtons"]       = values.touchButtons;
    j["touchButtonsWithPad"] = values.touchButtons == TOUCH_ALWAYS;   // for older builds
    j["metronome"]          = values.metronomeEnabled;
    j["metronomeVolume"]    = values.metronomeVolume;
    j["help"]               = values.helpMode;             // 0 OFF, 1 SHORT, 2 FULL
    j["interpDefault"]      = values.interpDefault;        // sample-interp.h's InterpMode
    j["interpLimit"]        = values.interpLimit;          // always: the factory value differs per device
    if (values.voiceMode) j["voiceMode"] = values.voiceMode;
    if (values.frameRate) j["frameRate"] = values.frameRate;
    j["keyBar"]             = values.keyBar;
    j["trace"]              = values.traceEnabled;
    j["autosaveResumeAuto"] = values.autosaveResumeAuto;
    if (values.firstBeatDone) j["firstBeatDone"] = true;   // an older file stays byte-identical
    if (values.bundledContent) j["bundledContent"] = values.bundledContent;
    if (values.wideScreen) j["wideScreen"] = true;         // likewise
    j["visualizer"]         = static_cast<int>(theme.visualizerType);

    j["midi_out_device"]    = values.midiOutDevice;
    j["midi_in_device"]     = values.midiInDevice;
    j["midi_offset_ms"]     = values.midiOffsetMs;
    j["midi_offset_auto"]   = values.midiOffsetAuto;
    j["midi_sync_out"]      = values.midiSyncOut;
    j["midi_sync_in"]       = values.midiSyncIn;
    j["midi_control_channel"] = values.midiControlChannel;   // 0-15 (shown 01-16), or MIDI_CTL_CH_ALL
    if (values.midiTestChannel != 0) j["midi_test_channel"] = values.midiTestChannel;   // older files stay as they were
    j["midi_in_voices"]       = values.midiInVoices;         // 1 = MONO, 2-8 = POLY
    j["midi_velocity"]        = values.midiVelocity;
    j["audio_output"]         = values.audioOutput;

    j["portrait_skin"]      = values.portraitSkin;
    j["overlay_name"]       = values.overlayName;
    j["buttonSound"]        = values.buttonSoundEnabled;
    j["buttonSoundVolume"]  = values.buttonSoundVolume;
    j["buttonVibro"]        = values.buttonVibroEnabled;
    j["vibroPower"]         = values.vibroPower;
    j["overlayStrength"]    = values.overlayStrength;

    // Under a new look the earlier theme stays as it was in the file (the palette colours the screens).
    if (values.look == LOOK_OLD) {
        j["theme"]    = theme.name;   // for older builds
        j["appTheme"] = json::parse(serialize_theme(theme), nullptr, /*allow_exceptions=*/false);
    }

    // `replace`: the default handler THROWS on a folder path that is not whole UTF-8.
    return j.dump(2, ' ', false, json::error_handler_t::replace) + "\n";
}

}  // namespace

bool save_settings(FileSystem& fs, const SettingsValues& values, const Theme& theme) {
    return fs.write_file(fs.settings_path(), serialize_settings(values, theme));
}

SettingsWrite save_settings_if_changed(FileSystem& fs, const SettingsValues& values,
                                       const Theme& theme) {
    const std::string wanted = serialize_settings(values, theme);

    // A file that cannot be read is written.
    std::string current;
    if (fs.read_file(fs.settings_path(), current) && current == wanted) return SettingsWrite::UNCHANGED;

    return save_settings(fs, values, theme) ? SettingsWrite::SAVED : SettingsWrite::FAILED;
}

SettingsWrite SettingsAutosave::poll(FileSystem& fs, const SettingsValues& values,
                                     const Theme& theme, uint64_t nowMs, bool deferWrite) {
    if (nowMs < nextCheckMs_) return SettingsWrite::UNCHANGED;
    nextCheckMs_ = nowMs + kCheckEveryMs;

    std::string wanted = serialize_settings(values, theme);
    if (!primed_) {
        // The file as loaded at start-up; a missing or unreadable one is written once it settles.
        if (!fs.read_file(fs.settings_path(), onDisk_)) onDisk_.clear();
        seen_ = wanted;
        seenAtMs_ = nowMs;
        primed_ = true;
    } else if (wanted != seen_) {
        seen_ = std::move(wanted);
        seenAtMs_ = nowMs;
    }
    if (seen_ == onDisk_ || deferWrite || nowMs - seenAtMs_ < kQuietForMs)
        return SettingsWrite::UNCHANGED;

    if (!fs.write_file(fs.settings_path(), seen_)) {
        seenAtMs_ = nowMs;   // back off one quiet period instead of retrying every second
        return SettingsWrite::FAILED;
    }
    onDisk_ = seen_;
    return SettingsWrite::SAVED;
}

SettingsWrite SettingsAutosave::flush(FileSystem& fs, const SettingsValues& values, const Theme& theme) {
    const std::string wanted = serialize_settings(values, theme);
    std::string current;
    const bool readable = fs.read_file(fs.settings_path(), current);
    primed_ = true;
    if (readable && current == wanted) {
        onDisk_ = std::move(current);
        return SettingsWrite::UNCHANGED;
    }
    if (!fs.write_file(fs.settings_path(), wanted)) {
        // Not confirmed: the cache keeps what the file held before (or nothing), so the next poll
        // still sees a difference and tries again after its quiet period.
        if (readable) onDisk_ = std::move(current); else onDisk_.clear();
        return SettingsWrite::FAILED;
    }
    onDisk_ = wanted;
    return SettingsWrite::SAVED;
}

}  // namespace pt::ui

namespace pt::ui {
Theme& earlier_theme() { static Theme t; return t; }
}  // namespace pt::ui
