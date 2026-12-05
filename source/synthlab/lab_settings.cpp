#include "lab_settings.h"

#include <SDL.h>

#include <algorithm>
#include <fstream>
#include <sstream>

namespace lab {

namespace {
// shortcut: factors are single-core estimates against a ~2025 desktop core; replace with real
// measurements once the Lab's CPU numbers can be taken on the devices.
const Device kDevices[] = {
    {"UNLIMITED", 0.0, 0, 8, "No limit: the PC as it is."},
    {"Strong phone", 1.3, 12288, 8, "Snapdragon 8 Gen 2/3 class, about 12 GB RAM."},
    {"Mid phone", 2.5, 6144, 8, "Snapdragon 7 / Dimensity 7000 class, about 6 GB RAM."},
    {"RG505 GammaOS PERFORMANCE", 6.0, 4096, 8, "Unisoc T618, big A75 cores at 2.0 GHz, 4 GB RAM."},
    {"RG505 GammaOS BALANCED", 9.0, 4096, 8, "Unisoc T618 held to a lower clock, 4 GB RAM."},
    {"RG505 GammaOS POWERSAVE", 14.0, 4096, 8, "Unisoc T618 on its small A55 cores, 4 GB RAM."},
    {"TrimUI Brick", 17.0, 1024, 8, "Allwinner A133P, 4x Cortex-A53 at 1.8 GHz, 1 GB RAM."},
    {"RGB20S", 28.0, 1024, 8, "Rockchip RK3326, 4x Cortex-A35 at 1.5 GHz, 1 GB RAM."},
    {"Miyoo Mini (weakest)", 70.0, 128, 8, "SigmaStar SSD202D, 2x Cortex-A7 at 1.2 GHz, 128 MB RAM."},
};
}  // namespace

int device_count() { return static_cast<int>(sizeof(kDevices) / sizeof(kDevices[0])); }
const Device& device(int index) { return kDevices[std::clamp(index, 0, device_count() - 1)]; }

const char* layout_name(int index) { return index == 1 ? "My split keyboard" : "Default (most keyboards)"; }

Layout default_layout(int index) {
    Layout l;
    if (index == 1) {
        // The owner's 36-key split board, base layer (my_notes/split-keyboard-reference.md), all
        // three finger rows of both hands, left to right across the split. The bottom row is the
        // white keys; the middle row, right above, the black keys (each above the white it sharpens
        // from below, as on a piano); the top row carries on with the next white keys up.
        //   top:     .  X  O  P  Z  |  K  M  R  Y  F   ->  F' G' A' B' C" | D" E" F" G" A"
        //   middle:  ,  B  E  N  D  |  U  I  A  H  L   ->  oct- C# D# -  F# |  G# A# -  C# D#
        //   bottom:  ;  Q  C  S  V  |  J  T  W  '  G   ->  C  D  E  F  G  |  A  B  C' D' E'
        // The middle-row gaps (no black key between E-F and B-C): comma = octave down, A = octave up.
        const SDL_Scancode bottom[] = {SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_Q, SDL_SCANCODE_C, SDL_SCANCODE_S,
                                       SDL_SCANCODE_V, SDL_SCANCODE_J, SDL_SCANCODE_T, SDL_SCANCODE_W,
                                       SDL_SCANCODE_APOSTROPHE, SDL_SCANCODE_G};
        const int bottomKey[] = {0, 2, 4, 5, 7, 9, 11, 12, 14, 16};
        const SDL_Scancode middle[] = {SDL_SCANCODE_B, SDL_SCANCODE_E, SDL_SCANCODE_D, SDL_SCANCODE_U,
                                       SDL_SCANCODE_I, SDL_SCANCODE_H, SDL_SCANCODE_L};
        const int middleKey[] = {1, 3, 6, 8, 10, 13, 15};
        const SDL_Scancode top[] = {SDL_SCANCODE_PERIOD, SDL_SCANCODE_X, SDL_SCANCODE_O, SDL_SCANCODE_P,
                                    SDL_SCANCODE_Z, SDL_SCANCODE_K, SDL_SCANCODE_M, SDL_SCANCODE_R,
                                    SDL_SCANCODE_Y, SDL_SCANCODE_F};
        const int topKey[] = {17, 19, 21, 23, 24, 26, 28, 29, 31, 33};
        for (int i = 0; i < 10; ++i) l.keys[static_cast<size_t>(bottomKey[i])] = bottom[i];
        for (int i = 0; i < 7; ++i) l.keys[static_cast<size_t>(middleKey[i])] = middle[i];
        for (int i = 0; i < 10; ++i) l.keys[static_cast<size_t>(topKey[i])] = top[i];
        l.octaveDown = SDL_SCANCODE_COMMA;
        l.octaveUp = SDL_SCANCODE_A;
        return l;
    }
    // Two rows like most trackers: Z-row from the first C, Q-row an octave up.
    const SDL_Scancode lower[] = {SDL_SCANCODE_Z, SDL_SCANCODE_S, SDL_SCANCODE_X, SDL_SCANCODE_D,
                                  SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_G, SDL_SCANCODE_B,
                                  SDL_SCANCODE_H, SDL_SCANCODE_N, SDL_SCANCODE_J, SDL_SCANCODE_M};
    const SDL_Scancode upper[] = {SDL_SCANCODE_Q, SDL_SCANCODE_2, SDL_SCANCODE_W, SDL_SCANCODE_3,
                                  SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_5, SDL_SCANCODE_T,
                                  SDL_SCANCODE_6, SDL_SCANCODE_Y, SDL_SCANCODE_7, SDL_SCANCODE_U,
                                  SDL_SCANCODE_I, SDL_SCANCODE_9, SDL_SCANCODE_O, SDL_SCANCODE_0,
                                  SDL_SCANCODE_P, SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_EQUALS,
                                  SDL_SCANCODE_RIGHTBRACKET};
    for (int i = 0; i < 12; ++i) l.keys[static_cast<size_t>(i)] = lower[i];
    for (int i = 0; i < 20; ++i) l.keys[static_cast<size_t>(12 + i)] = upper[i];
    l.octaveDown = SDL_SCANCODE_PAGEDOWN;
    l.octaveUp = SDL_SCANCODE_PAGEUP;
    return l;
}

bool load_settings(const std::string& path, Settings& out) {
    std::ifstream f(path);
    if (!f) return false;
    Settings s = out;
    const Layout splitDefault = s.layouts[1];
    int splitVersion = 0;
    std::string line;
    auto valid = [](int sc) { return sc >= 0 && sc < SDL_NUM_SCANCODES; };
    while (std::getline(f, line)) {
        std::istringstream in(line);
        std::string key;
        in >> key;
        if (key == "device") in >> s.device;
        else if (key == "octave") in >> s.octave;
        else if (key == "layout") in >> s.layout;
        else if (key == "split_layout") in >> splitVersion;
        else if (key == "midi_in") { std::getline(in >> std::ws, s.midiIn); }
        else if (key == "soundfont") { std::getline(in >> std::ws, s.soundfont); }
        else if (key == "key") {   // key <layout> <piano key> <scancode>
            int l = -1, k = -1, sc = -1;
            in >> l >> k >> sc;
            if (l >= 0 && l < kLayouts && k >= 0 && k < kPianoKeys && valid(sc))
                s.layouts[static_cast<size_t>(l)].keys[static_cast<size_t>(k)] = sc;
        } else if (key == "octave_keys") {   // octave_keys <layout> <down> <up>
            int l = -1, d = -1, u = -1;
            in >> l >> d >> u;
            if (l >= 0 && l < kLayouts && valid(d) && valid(u)) {
                s.layouts[static_cast<size_t>(l)].octaveDown = d;
                s.layouts[static_cast<size_t>(l)].octaveUp = u;
            }
        }
    }
    if (splitVersion != kSplitLayoutVersion) s.layouts[1] = splitDefault;   // edits of an older split layout
    s.device = std::clamp(s.device, 0, device_count() - 1);
    s.octave = std::clamp(s.octave, 0, 6);
    s.layout = std::clamp(s.layout, 0, kLayouts - 1);
    out = s;
    return true;
}

bool save_settings(const std::string& path, const Settings& s) {
    std::ofstream f(path, std::ios::trunc);
    if (!f) return false;
    f << "device " << s.device << "\noctave " << s.octave << "\nlayout " << s.layout << "\nsplit_layout " << kSplitLayoutVersion << "\nmidi_in " << s.midiIn
      << "\nsoundfont " << s.soundfont << "\n";
    for (int l = 0; l < kLayouts; ++l) {
        const Layout& lay = s.layouts[static_cast<size_t>(l)];
        f << "octave_keys " << l << " " << lay.octaveDown << " " << lay.octaveUp << "\n";
        for (int k = 0; k < kPianoKeys; ++k) f << "key " << l << " " << k << " " << lay.keys[static_cast<size_t>(k)] << "\n";
    }
    return static_cast<bool>(f);
}

int piano_key_for(const Settings& s, int scancode) {
    if (scancode <= 0) return -1;
    const Layout& l = s.keys();
    for (int k = 0; k < kPianoKeys; ++k)
        if (l.keys[static_cast<size_t>(k)] == scancode) return k;
    return -1;
}

}  // namespace lab
