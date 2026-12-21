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
    {"UNLIMITED", 0.0, 0, 8, 0, "No limit: the PC as it is."},
    {"Strong phone", 1.3, 12288, 8, 4, "Snapdragon 8 Gen 2/3 class (4 big cores), about 12 GB RAM."},
    {"Mid phone", 2.5, 6144, 8, 2, "Snapdragon 7 / Dimensity 7000 class (2 big cores), about 6 GB RAM."},
    {"RG505 GammaOS PERFORMANCE", 6.0, 4096, 8, 2, "Unisoc T618, 2 big A75 cores at 2.0 GHz, 4 GB RAM."},
    {"RG505 GammaOS BALANCED", 9.0, 4096, 8, 2, "Unisoc T618 held to a lower clock, 4 GB RAM."},
    {"RG505 GammaOS POWERSAVE", 14.0, 4096, 8, 6, "Unisoc T618 on its 6 small A55 cores, 4 GB RAM."},
    {"TrimUI Brick", 17.0, 1024, 8, 4, "Allwinner A133P, 4x Cortex-A53 at 1.8 GHz, 1 GB RAM."},
    {"RGB20S", 28.0, 1024, 8, 4, "Rockchip RK3326, 4x Cortex-A35 at 1.5 GHz, 1 GB RAM."},
    {"Miyoo Mini (weakest)", 70.0, 128, 8, 2, "SigmaStar SSD202D, 2x Cortex-A7 at 1.2 GHz, 128 MB RAM."},
};
}  // namespace

int device_count() { return static_cast<int>(sizeof(kDevices) / sizeof(kDevices[0])); }
const Device& device(int index) { return kDevices[std::clamp(index, 0, device_count() - 1)]; }

const char* layout_name(int index) { return index == 1 ? "My split keyboard (buttons, gaming layer)" : "Default (most keyboards)"; }

Layout default_layout(int index) {
    Layout l;
    if (index == 1) {
        // The owner's 36-key split board in its gaming mode, layer 7 (Esc + X)
        // (my_notes/split-keyboard-reference.md). Notes are 4 columns on the left hand and
        // 5 on the right (its pinky I, M, P included); the left pinky column (Z, V, 5: tap or
        // Shift/Ctrl/Alt) holds the function keys, so button column 0 has no notes. Buttons are numbered col * 3 + row.
        //   top:     -  Q  W  E  R  |  T  Y  U  O  I
        //   home:    -  A  S  D  F  |  G  H  J  K  M
        //   bottom:  -  4  3  2  1  |  6  7  9  0  P
        //   thumbs:  X = right hand scale / strum, C = octave down, Space = octave up
        const SDL_Scancode grid[kAccordionRows][kAccordionCols] = {
            {SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_4, SDL_SCANCODE_3, SDL_SCANCODE_2, SDL_SCANCODE_1,
             SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_P},
            {SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F,
             SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_M},
            {SDL_SCANCODE_UNKNOWN, SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R,
             SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_U, SDL_SCANCODE_O, SDL_SCANCODE_I},
        };
        for (int c = 0; c < kAccordionCols; ++c)
            for (int r = 0; r < kAccordionRows; ++r) l.keys[static_cast<size_t>(c * kAccordionRows + r)] = grid[r][c];
        l.octaveDown = SDL_SCANCODE_C;
        l.octaveUp = SDL_SCANCODE_SPACE;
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
        else if (key == "output_db") in >> s.outputDb;
        else if (key == "scale") in >> s.scaleRoot >> s.scale;
        else if (key == "visuals") in >> s.visuals;
        else if (key == "wheel_edits") in >> s.wheelEdits;
        else if (key == "synth_cores") in >> s.synthCores;
        else if (key == "audio_out") { std::getline(in >> std::ws, s.audioOut); }
        else if (key == "roms_dir") { std::getline(in >> std::ws, s.romsDir); }
        else if (key == "pad") {   // pad <button> <button that does its job>
            int b = -1, by = -1;
            in >> b >> by;
            if (b >= 0 && b < kPadButtons && by >= 0 && by < kPadButtons) s.pad[static_cast<size_t>(b)] = by;
        }
        else if (key == "split_layout") in >> splitVersion;
        else if (key == "accordion") {   // accordion <split> <right follow (was Strum)> <chords> <latch> <colour> <strum 0-2>
            bool* flags[5] = {&s.accSplit, &s.accRightFollow, &s.accChords, &s.accLatch, &s.accColour};
            for (bool* b : flags) {
                int v = -1;
                if (!(in >> v)) break;
                if (v == 0 || v == 1) *b = v == 1;   // anything else keeps the default
            }
            int v = -1;
            if (in >> v && v >= 0 && v <= 2) s.accStrum = v;
        } else if (key == "accordion_octaves") {   // accordion_octaves <chords -1..1> <melody>; out of range keeps the default
            int c = 99, m = 99;
            in >> c >> m;
            if (c >= -1 && c <= 1) s.accChordOct = c;
            if (m >= kMelodyOctMin && m <= kMelodyOctMax) s.accMelodyOct = m;
        }
        else if (key == "chord_page") {   // chord_page <1|2>; anything else is page 1
            int p = 0;
            in >> p;
            s.accPage = p == 2 ? 1 : 0;
        }
        else if (key == "chord_set") {   // chord_set <preset:name | user:file>; anything else is In key
            std::string v;
            std::getline(in >> std::ws, v);
            if (v.size() <= 200 && (v.rfind("preset:", 0) == 0 || v.rfind("user:", 0) == 0)) s.accChordSet = v;
        }
        else if (key == "rack") {   // rack <A 0 | B 1> <slot 0-3> <effect> <on> <mode> <mix> <knob x4>; a bad line is skipped
            int ab = -1, pos = -1, on = 1;
            fxrack::SlotSettings slot;
            in >> ab >> pos >> slot.effect >> on >> slot.mode >> slot.mix;
            for (int& k : slot.knob) in >> k;
            if (in && ab >= 0 && ab < 2 && pos >= 0 && pos < fxrack::kSlots) {
                slot.on = on != 0;
                s.rack[static_cast<size_t>(ab)][static_cast<size_t>(pos)] = fxrack::clamped(slot);
            }
        }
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
    s.outputDb = std::clamp(s.outputDb, 0, kMaxOutputDb);
    s.scaleRoot = std::clamp(s.scaleRoot, 0, 11);
    s.scale = std::max(0, s.scale);   // the Lab clamps it to its scale list
    s.layout = std::clamp(s.layout, 0, kLayouts - 1);
    s.synthCores = std::clamp(s.synthCores, -1, 3);
    out = s;
    return true;
}

bool save_settings(const std::string& path, const Settings& s) {
    std::ofstream f(path, std::ios::trunc);
    if (!f) return false;
    f << "device " << s.device << "\noctave " << s.octave << "\nlayout " << s.layout << "\noutput_db " << s.outputDb << "\nsplit_layout " << kSplitLayoutVersion << "\nmidi_in " << s.midiIn
      << "\nsoundfont " << s.soundfont << "\nscale " << s.scaleRoot << " " << s.scale << "\naudio_out " << s.audioOut << "\nvisuals " << (s.visuals ? 1 : 0) << "\nwheel_edits " << (s.wheelEdits ? 1 : 0) << "\nsynth_cores " << s.synthCores << "\n";
    if (!s.romsDir.empty()) f << "roms_dir " << s.romsDir << "\n";
    f << "accordion " << s.accSplit << " " << s.accRightFollow << " " << s.accChords << " " << s.accLatch << " " << s.accColour << " "
      << s.accStrum << "\naccordion_octaves " << s.accChordOct << " " << s.accMelodyOct << "\n";
    if (!s.accChordSet.empty()) f << "chord_set " << s.accChordSet << "\n";
    f << "chord_page " << (s.accPage == 1 ? 2 : 1) << "\n";
    for (int ab = 0; ab < 2; ++ab)
        for (int pos = 0; pos < fxrack::kSlots; ++pos) {
            const fxrack::SlotSettings& r = s.rack[static_cast<size_t>(ab)][static_cast<size_t>(pos)];
            f << "rack " << ab << " " << pos << " " << r.effect << " " << (r.on ? 1 : 0) << " " << r.mode << " " << r.mix;
            for (int k : r.knob) f << " " << k;
            f << "\n";
        }
    for (int b = 0; b < kPadButtons; ++b) f << "pad " << b << " " << s.pad[static_cast<size_t>(b)] << "\n";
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

namespace {
struct PadButton { const char* sdl; const char* label; const char* job; };
const PadButton kPad[kPadButtons] = {
    {"a", "A", "press; hold with the D-pad to turn a knob"},
    {"b", "B", "back; held with A, the D-pad turns a knob in big steps"},
    {"x", "X", "switch A/B"},
    {"y", "Y", "test note"},
    {"leftshoulder", "L", "previous tab"},
    {"rightshoulder", "R", "next tab"},
    {"start", "START", "HOLD on or off"},
    {"back", "SELECT", "STOP all sound"},
    {"dpup", "D-pad up", "move up"},
    {"dpdown", "D-pad down", "move down"},
    {"dpleft", "D-pad left", "move left"},
    {"dpright", "D-pad right", "move right"},
};
const PadButton& pad_at(int i) { return kPad[std::clamp(i, 0, kPadButtons - 1)]; }
}  // namespace
const char* pad_button(int index) { return pad_at(index).sdl; }
const char* pad_label(int index) { return pad_at(index).label; }
const char* pad_job(int index) { return pad_at(index).job; }

}  // namespace lab
