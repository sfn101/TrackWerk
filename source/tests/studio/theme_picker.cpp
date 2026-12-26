// SETTINGS > THEME: the picker's buttons, what settings.json gives back (bad values too), RANDOM's
// readability and a theme file's round trip.

#include "audio-engine.h"
#include "songcore/host.h"
#include "ui/help_text.h"
#include "ui/input_dispatcher.h"
#include "ui/look_dx.h"
#include "ui/pattern_dx.h"
#include "ui/settings_store.h"
#include "ui/std_filesystem.h"
#include "ui/theme_io.h"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <memory>

using namespace pt::ui;

namespace {

SettingsValues loaded(StdFileSystem& files, const std::string& json) {
    assert(files.write_file(files.settings_path(), json));
    SettingsValues v;
    v.look = 3; v.lookPalette[1] = 9; v.lookFont[1] = 9;   // what was there must not show through
    Theme t;
    load_settings(files, v, t);
    return v;
}

bool is_default(const SettingsValues& v) {
    const LookValues d;
    bool same = v.look == d.look && v.lookSize == d.lookSize && v.lookReverse == d.lookReverse;
    for (int k = 0; k < 6; ++k) {
        same &= v.lookPalette[k] == d.lookPalette[k] && v.lookSide[k] == d.lookSide[k] && v.lookFont[k] == d.lookFont[k] && v.lookPattern[k] == d.lookPattern[k];
        for (const Argb c : v.lookColors[k]) same &= c == 0;
    }
    return same;
}

void check_settings(StdFileSystem& files) {
    for (const char* bad : {
             "{}",
             R"({"look":99,"lookPalette":[999,-1,99999999999,"x",null,2.5],"lookSide":[3,-1,[],{},true,"left"],"lookSize":7,"lookReverse":5})",
             R"({"look":-1,"lookPalette":5,"lookSide":"no","lookFont":[22,-2,1e99,null,"a",18446744073709551615],"lookPattern":[9,-1,"DOTS",null,[],99]})",
             R"({"look":"TILES","lookPalette":[],"lookFont":{},"lookPattern":null,"lookColors":[[1,2,3],"x",null,7,[-1,0,0,0,0,0,0,0,0,0,0,0,0],[16777216,0,0,0,0,0,0,0,0,0,0,0,0]]})",
             R"({"look":18446744073709551615,"lookColors":{"a":1}})"}) {
        const SettingsValues v = loaded(files, bad);
        assert(is_default(v));
        make_look(v);
    }
    // One bad entry leaves its neighbours as they are.
    const SettingsValues mixed = loaded(files, R"({"look":2,"lookPalette":[7,999,8],"lookPattern":[0,0,4,99]})");
    assert(mixed.look == 2 && mixed.lookPalette[0] == 7 && mixed.lookPalette[1] == 1 && mixed.lookPalette[2] == 8);
    assert(mixed.lookPattern[2] == 4 && mixed.lookPattern[3] == 0);

    SettingsValues v;
    v.look = 4;
    for (int k = 0; k < 6; ++k) { v.lookPalette[k] = 10 + k; v.lookSide[k] = k % 3; v.lookFont[k] = k - 1; v.lookPattern[k] = k + 3; }
    colors_of_palette(palette_at(6), v.lookColors[4]);
    assert(save_settings(files, v, Theme{}));
    SettingsValues back;
    Theme t;
    load_settings(files, back, t);
    assert(back.look == 4);
    for (int k = 0; k < 6; ++k) {
        assert(back.lookPalette[k] == v.lookPalette[k] && back.lookSide[k] == v.lookSide[k] && back.lookFont[k] == v.lookFont[k] && back.lookPattern[k] == v.lookPattern[k]);
        for (int i = 0; i < LOOK_COLORS; ++i) assert(back.lookColors[k][i] == v.lookColors[k][i]);
    }
}

void check_random() {
    uint32_t seed = 1;
    int light = 0;
    for (int i = 0; i < 5000; ++i) {
        const PaletteDx p = roll_palette(seed);
        light += p.light;
        assert(contrast_ratio(p.text, p.ground) >= 4.5f && contrast_ratio(p.text, p.panel) >= 4.5f);
        assert(contrast_ratio(p.label, p.ground) >= 3.f && contrast_ratio(p.label, p.panel) >= 3.f);
    }
    assert(light > 1000 && light < 2500);
}

void check_controls(StdFileSystem& files) {
    auto engine = std::make_unique<AudioEngine>();
    engine->setDeviceSampleRate(48000);
    songcore::SongcoreHost host(engine.get(), 48000);
    AppState s;
    s.project = &host.edit_project();
    s.currentScreen = ScreenType::SETTINGS;
    s.settingsCursorRow = static_cast<int>(SettingsRow::THEME);
    s.settingsCursorColumn = 1;
    InputDispatcher input(s, host, files);
    const LookValues& v = s.settings;

    // Six cards in a row, live; B puts everything back.
    input.on_button_a();
    assert(s.themePicker.isOpen && s.themePicker.row == PICK_THEME && help_topic(s) == HelpTopic::PICK_THEME);
    input.on_dpad_right();
    assert(v.look == 1 && s.theme.background == theme_from_look(make_look(s.settings), s.theme.visualizerType).background);
    input.on_dpad_down();
    input.on_dpad_right();
    assert(v.lookPalette[1] == 2);
    input.on_dpad_down();
    input.on_dpad_right();
    assert(v.lookFont[1] >= 0);
    input.on_dpad_left();
    assert(v.lookFont[1] == -1);   // the palette's own again
    input.on_dpad_down();
    input.on_dpad_right();
    assert(v.lookSize == 2);   // SIZE, one for all themes
    input.on_dpad_down();
    const bool left = make_look(s.settings).sideLeft;
    input.on_dpad_right();
    assert(make_look(s.settings).sideLeft != left);
    input.on_dpad_down();
    input.on_dpad_left();
    assert(v.lookPattern[1] == PATTERN_COUNT - 1);
    input.on_button_b();
    assert(!s.themePicker.isOpen && v.look == 0 && v.lookPalette[1] == 1 && v.lookSize == 1 && v.lookSide[1] == 0 && v.lookPattern[1] == 0);

    // A keeps. Every theme keeps its own.
    input.on_button_a();
    input.on_dpad_down();
    input.on_dpad_left();
    input.on_button_a();
    assert(!s.themePicker.isOpen && v.lookPalette[0] == palette_count() - 1 && v.lookPalette[1] == 1);

    // COLOURS: one channel, then RANDOM, then back to a palette.
    input.on_button_a();
    while (s.themePicker.row != PICK_COLORS) input.on_dpad_down();   // REVERSE COLOURS is POCKET's own row
    input.on_button_a();
    assert(s.themePicker.colors && help_topic(s) == HelpTopic::PICK_COLOR);
    const Argb ground = make_look(s.settings).pal.ground;
    input.on_dpad_right();
    input.on_a_right();
    assert(v.lookColors[0][0] == ground + 0x100u || (ground >> 8 & 0xFF) == 0xFF);
    input.on_dpad_left();
    input.on_dpad_up();
    assert(s.themePicker.colorRow == LOOK_COLORS);
    const Argb before = v.lookColors[0][1];
    input.on_button_a();
    assert(v.lookColors[0][1] != before);

    // SAVE writes the colours, a load gives them back; an earlier file keeps the palette's others.
    Theme read;
    assert(parse_theme(serialize_theme(s.theme), read));
    for (int i = 0; i < LOOK_COLORS; ++i) assert(read.dxColors[i] == v.lookColors[0][i]);
    Theme old;
    assert(parse_theme(R"({"background":"#FF102030","dxColor0":"#FF000001"})", old));
    assert(old.dxColors[0] == 0);
    theme_picker_use_theme(s, old);
    assert(v.lookColors[0][0] == old.background && make_look(s.settings).pal.track[5] == read.dxColors[10]);

    input.on_button_b();
    assert(s.themePicker.isOpen && !s.themePicker.colors);
    while (s.themePicker.row != PICK_PALETTE) input.on_dpad_up();
    input.on_dpad_right();
    assert(v.lookColors[0][0] == 0 && v.lookPalette[0] == 0);

    // The earlier themes, and back again.
    input.on_dpad_up();
    input.on_dpad_up();
    assert(s.themePicker.row == PICK_EARLIER);
    input.on_button_a();
    assert(v.look == LOOK_OLD && !s.themePicker.isOpen && s.themeEditor.isOpen);
    input.on_button_b();
    const Theme earlier = s.theme;
    input.on_button_a();
    assert(s.themePicker.isOpen && s.themePicker.row == PICK_EARLIER);
    input.on_dpad_down();
    input.on_dpad_right();
    assert(v.look == 0 && s.theme.background != earlier.background);
    input.on_button_b();
    assert(v.look == LOOK_OLD && s.theme.background == earlier.background && s.theme.name == earlier.name);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) { std::puts("usage: pttheme-picker-check <scratch folder>"); return 2; }
    const auto folder = std::filesystem::absolute(argv[1]);
    std::filesystem::create_directories(folder);
    StdFileSystem files(folder.string());
    check_settings(files);
    check_random();
    check_controls(files);
    std::puts("PASS: theme picker buttons, undo, colours, settings with bad values, RANDOM contrast, theme files");
}
