#include "ui/key_bar.h"

#include <string>

#include "ui/app_state.h"
#include "ui/canvas.h"
#include "ui/helpers.h"
#include "ui/theme.h"
#include "ui/style.h"

namespace pt::ui {

namespace {

// One word per meaning, the same on every screen.
constexpr const char *BACK = "BACK", *EDIT = "EDIT", *HELP = "HELP", *LISTEN = "LISTEN";

// Each screen's unique shortcuts, most useful first; at most KEY_BAR_MAX_ITEMS. Checked against the
// dispatcher (the shortcut audit of 2026-11-27).
constexpr KeyBarItem SONG_ITEMS[]       = {{"R+→", "CHAIN"}, {"R+B", "MUTE"}, {"R+A", "SOLO"},
                                           {"SELECT+←/→", "VIEW"}, {"B+←/→", "LIVE"}};
// Playing outside LIVE: L+START is FILL (the FIL condition), in LIVE mode B+←/→ is not repeated.
constexpr KeyBarItem SONG_PLAYING_ITEMS[] = {{"R+→", "CHAIN"}, {"R+B", "MUTE"}, {"R+A", "SOLO"},
                                             {"SELECT+←/→", "VIEW"}, {"L+START", "FILL"}};
constexpr KeyBarItem CHAIN_ITEMS[]      = {{"R+→", "PHRASE"}, {"R+←", "SONG"}, {"SELECT+←/→", "VIEW"},
                                           {"B+←/→", "TRACK"}, {"L+B", "MARK"}};
constexpr KeyBarItem PHRASE_ITEMS[]     = {{"R+→", "INST"}, {"SELECT+↑/↓", "UNDO/REDO"},
                                           {"SELECT+←/→", "OVERVIEW"}, {"L+→", "FILL"}};
constexpr KeyBarItem INSTRUMENT_ITEMS[] = {{"R+↑", "MODS"}, {"R+→", "TABLE"}, {"SELECT+←/→", "VIEW"},
                                           {"B+←/→", "NEXT INST"}, {"R+SELECT", "STUDIO"}};
constexpr KeyBarItem TABLE_ITEMS[]      = {{"R+←", "INST"}, {"B+←/→", "TABLE"}, {"SELECT+←/→", "VIEW"},
                                           {"A+START", LISTEN},
                                           {"L+B", "MARK"}};
constexpr KeyBarItem GROOVE_ITEMS[]     = {{"R+↓", "PHRASE"}, {"R+↑", "SCALE"}, {"B+←/→", "GROOVE"},
                                           {"B+↑/↓", "QNT"}};
constexpr KeyBarItem SCALE_ITEMS[]      = {{"R+↑", "CHORD"}, {"R+↓", "GROOVE"}, {"B+←/→", "SCALE"},
                                           {"SELECT+←/→", "VIEW"}, {"R+←/→", "PHRASE"}};
constexpr KeyBarItem CHORD_ITEMS[]      = {{"R+↓", "SCALE"}, {"B+←/→", "CHORD"}, {"B+↑/↓", "SOUND"}, {"START", LISTEN}};
constexpr KeyBarItem MODS_ITEMS[]       = {{"R+↓", "INST"}, {"R+↑", "POOL"}, {"SELECT+←/→", "VIEW"},
                                           {"B+←/→", "NEXT INST"}, {"A+START", LISTEN}};
constexpr KeyBarItem INST_POOL_ITEMS[]  = {{"R+→", EDIT}, {"R+↓", "MODS"}, {"A+START", LISTEN},
                                           {"B+↑/↓", "JUMP 16"}};
constexpr KeyBarItem MIXER_ITEMS[]      = {{"R+B", "MUTE"}, {"R+A", "SOLO"}, {"L+R", "ALL ON"},
                                           {"R+↓", "EFFECTS"}};
constexpr KeyBarItem EFFECTS_ITEMS[]    = {{"R+↑", "MIXER"}, {"R+←/→", "TRACKER"}};
constexpr KeyBarItem PROJECT_ITEMS[]    = {{"R+↓", BACK}, {"R+↑", "PERFORM"}, {"R+←/→", "TRACKER"}};
constexpr KeyBarItem BACK_ITEMS[]       = {{"B", BACK}};   // SETTINGS, MIDI, MIDI_MAP
constexpr KeyBarItem PERFORM_ITEMS[]    = {{"B+←/→", "TILE KIND"}, {"L+A", "ADD TRACK"},
                                           {"L+←/→", "TRACK"}, {"R+↓", "PROJECT"}};
constexpr KeyBarItem VISUALIZER_ITEMS[] = {{"A+←/→", "STYLE"}, {"R+→", "SONG"}};

template <int N>
const KeyBarItem* list(const KeyBarItem (&items)[N], int& count) {
    static_assert(N <= KEY_BAR_MAX_ITEMS, "a key bar holds at most KEY_BAR_MAX_ITEMS");
    count = N;
    return items;
}

}  // namespace

const KeyBarItem* key_bar_items(ScreenType screen, int& count, bool canFill) {
    switch (screen) {
        case ScreenType::SONG:       return canFill ? list(SONG_PLAYING_ITEMS, count) : list(SONG_ITEMS, count);
        case ScreenType::CHAIN:      return list(CHAIN_ITEMS, count);
        case ScreenType::PHRASE:     return list(PHRASE_ITEMS, count);
        case ScreenType::INSTRUMENT: return list(INSTRUMENT_ITEMS, count);
        case ScreenType::TABLE:      return list(TABLE_ITEMS, count);
        case ScreenType::GROOVE:     return list(GROOVE_ITEMS, count);
        case ScreenType::SCALE:      return list(SCALE_ITEMS, count);
        case ScreenType::CHORD:      return list(CHORD_ITEMS, count);
        case ScreenType::MODS:       return list(MODS_ITEMS, count);
        case ScreenType::INST_POOL:  return list(INST_POOL_ITEMS, count);
        case ScreenType::MIXER:      return list(MIXER_ITEMS, count);
        case ScreenType::EFFECTS:    return list(EFFECTS_ITEMS, count);
        case ScreenType::PROJECT:    return list(PROJECT_ITEMS, count);
        case ScreenType::SETTINGS:
        case ScreenType::MIDI:
        case ScreenType::MIDI_MAP:   return list(BACK_ITEMS, count);
        case ScreenType::PERFORM:    return list(PERFORM_ITEMS, count);
        case ScreenType::VISUALIZER: return list(VISUALIZER_ITEMS, count);
        default:                     count = 0; return nullptr;
    }
}

bool key_bar_shown(const AppState& s) {
    if (!s.settings.keyBar || !s.project || s.studioOpen) return false;
    if (s.currentScreen == ScreenType::FILE_BROWSER || s.currentScreen == ScreenType::SAMPLE_EDITOR) return false;
    return true;
}

void draw_key_bar(Canvas& c, const AppState& s, int x, int w) {
    const Theme& t = s.theme;
    const int y = DESIGN_H - KEY_BAR_H;
    c.fill_rect(x, y, w, KEY_BAR_H, t.background);
    c.fill_rect(x, y, w, 1, with_alpha(t.textParam, .18f));

    int count = 0;
    const KeyBarItem* items = key_bar_items(s.currentScreen, count, s.isPlaying && !s.liveMode);
    const int right = x + w - 4;
    // SELECT HELP always shows, on the right; the screen's items stop short of it.
    const int helpX = right - style::key_hint_w("SELECT", HELP);
    int at = x + 4;
    for (int i = 0; i < count; ++i) {
        if (at + style::key_hint_w(items[i].keys, items[i].does) > helpX - 8) break;
        at = style::key_hint(c, at, y + 2, items[i].keys, items[i].does, t);
    }
    style::key_hint(c, helpX, y + 2, "SELECT", HELP, t);
}

}  // namespace pt::ui
