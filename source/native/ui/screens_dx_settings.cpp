// SETTINGS, PROJECT, the file lists and the dialogs of the new look, full width, from the theme's parts.

#include <algorithm>
#include <functional>

#include "sample-interp.h"
#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "ui/clipboard.h"
#include "ui/first_beat.h"
#include "ui/helpers.h"
#include "ui/key_bar.h"
#include "ui/look_dx.h"
#include "ui/modules/qwerty_keyboard.h"
#include "ui/parts_dx.h"
#include "ui/screens_dx.h"
#include "ui/std_filesystem.h"

namespace pt::ui {

namespace {

constexpr int ROW_H = 24, LIST_ROWS = 16;

// A line's place in a list: a row, a heading over the rows after it, or a gap.
struct ListLine {
    int row = -1;
    const char* heading = nullptr;
};

// Hints of up to `lines` lines, broken between two hints (three spaces).
void hints(const Dx& d, std::string text, int x, int y, int w, Argb ink, int lines = 1) {
    for (int i = 0; i < lines && !text.empty(); ++i) {
        std::string line = text;
        while (i + 1 < lines && d.width(line) > w) {
            const size_t cut = line.rfind("   ");
            if (cut == std::string::npos) break;
            line.erase(cut);
        }
        // The last line drops the hints that have no room: half a hint says nothing.
        std::string shown = line;
        for (size_t cut; d.width(shown) > w && (cut = shown.rfind("   ")) != std::string::npos;) shown.erase(cut);
        d.text(dx_fit(d, shown, w), x, y + i * (d.l.lit ? 14 : 16), ink);
        text.erase(0, std::min(text.size(), line.size() + 3));
    }
}

int button(const Dx& d, const std::string& s, int x, int y, bool cursor) {
    const int w = d.width(s) + 20;
    dx_button(d, s, x - 6, y + 1, w, ROW_H - 4, cursor, d.l.track(0));
    return x + w + 8;
}

// A message on at most three lines, the second at y + 16; one line stands on `one`.
void message(const Dx& d, const std::string& s, int x, int y, int one, int w, Argb ink) {
    std::vector<std::string> lines = dx_wrap(d.p, d.l, s, w);
    for (size_t i = 3; i < lines.size(); ++i) lines[2] += " " + lines[i];
    if (d.l.lit && lines.size() == 3) lines[1] += " " + lines[2];   // under the lit screen there is room for two
    lines.resize(std::min<size_t>(d.l.lit ? 2 : 3, lines.size()));
    if (lines.size() == 3) y -= 16, d.c.fill_rect(x - 6, y - 6, w + 12, 16, d.l.pal.ground);
    for (size_t i = 0; i < lines.size(); ++i) d.text(dx_fit(d, lines[i], w), x, (lines.size() == 1 ? one : y) + int(i) * (d.l.lit ? 14 : 16), ink);
}

int bottom_y(const DxLook& l) { return l.lit ? 460 : 448; }   // a lit screen ends above it

// The message of the moment, else what the buttons do here.
void bottom_line(const Dx& d, const AppState& s, const Rect& r, const char* help, int w) {
    if (!s.statusMessage.empty())
        message(d, s.statusMessage, r.x, d.l.lit ? 452 : 446, bottom_y(d.l), w, s.statusSuccess ? d.ink() : red_on(d.l.pal.ground));
    else if (s.settings.helpMode != static_cast<int>(HelpMode::OFF))
        hints(d, help, r.x, bottom_y(d.l), w, d.l.label_ink());
}

// The first line shown: the cursor's in the middle, the ends of the list at the ends of the screen.
int first_line(const std::vector<ListLine>& lines, int cursorRow) {
    int at = 0;
    for (size_t i = 0; i < lines.size(); ++i)
        if (lines[i].row == cursorRow) at = static_cast<int>(i);
    return std::clamp(at - LIST_ROWS / 2, 0, std::max(0, static_cast<int>(lines.size()) - LIST_ROWS));
}

// Draws the headings, calls `draw(row, y)` for the rows, and says how many rows are above and below.
template <class Draw>
void list(const Dx& d, const std::vector<ListLine>& lines, int cursorRow, const Rect& r, Draw draw) {
    const int first = first_line(lines, cursorRow), end = std::min(static_cast<int>(lines.size()), first + LIST_ROWS);
    int above = 0, shown = 0, total = 0;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        const ListLine& line = lines[static_cast<size_t>(i)];
        if (line.row >= 0) ++total, above += i < first, shown += i >= first && i < end;
        if (i < first || i >= end) continue;
        const int y = r.y + (i - first) * ROW_H;
        if (line.heading) d.p.section(d.c, d.l, line.heading, r.x, y + 7, r.w - 80);
        else if (line.row >= 0) draw(line.row, y);
    }
    dx_more(d, above, shown, total, r.x + r.w, r.y + 2, d.l.lit ? 431 : 442);
}

}  // namespace

// ─── SETTINGS ────────────────────────────────────────────────────────────────────────────────────

void draw_settings_dx(Canvas& c, const AppState& s, const SettingsState& state) {
    const Dx d = dx_begin(c, s);
    const DxLook& l = d.l;
    const Rect r = d.p.frame_full(c, l, "SETTINGS", -1, top_line(s, s.appVersion.empty() ? "" : "V" + s.appVersion));
    std::vector<ListLine> lines;
    const char* heading = nullptr;
    for (const SettingsRow row : SETTINGS_DISPLAY_ORDER) {
        if (const char* name = settings_section(row)) heading = name;
        if (!settings_row_visible(row, state.caps)) continue;
        if (heading) lines.push_back({-1, heading}), heading = nullptr;   // the first row of a group may be hidden
        lines.push_back({static_cast<int>(row), nullptr});
    }
    const int valueX = r.x + 190, subX = valueX + 170, endX = r.x + r.w - 80;
    list(d, lines, state.cursorRow, r, [&](int id, int y) {
        const SettingsRow row = static_cast<SettingsRow>(id);
        SettingsRowText t = settings_row_text(row, state);
        if (row == SettingsRow::THEME && s.settings.look != LOOK_OLD) t.value = std::string(d.p.name()) + " " + l.pal.name;
        const bool on = state.cursorRow == id;
        dx_label(d, t.label, r.x + 8, y, valueX - r.x - 20, ROW_H - 2, on ? d.ink() : l.label_ink());
        const bool door = row == SettingsRow::APPEARANCE || row == SettingsRow::THEME || row == SettingsRow::EXTRA_SYNTHS;
        if (door || row == SettingsRow::TEMPLATE) {
            const int x = button(d, dx_fit(d, t.value, endX - valueX - 20), valueX, y, on && (door || state.cursorColumn == 1));
            if (!door) button(d, t.value2, x, y, on && state.cursorColumn == 2);
            return;
        }
        const bool two = !t.value2.empty();
        // LATENCY is information only; the cursor may land on it, for its help.
        dx_value(d, t.value, valueX, y, (two ? subX : endX) - valueX, on && state.cursorColumn == 1,
              row == SettingsRow::LATENCY ? l.label_ink() : d.ink());
        if (!two) return;
        const int sw = *t.sub ? d.text(t.sub, subX, y + 6, l.label_ink()) + 16 : 0;
        dx_value(d, t.value2, subX + sw, y, endX - subX - sw, on && state.cursorColumn == 2, d.ink());
    });
    const SettingsRow at = static_cast<SettingsRow>(state.cursorRow);
    const bool press = at == SettingsRow::APPEARANCE || at == SettingsRow::THEME || at == SettingsRow::EXTRA_SYNTHS || at == SettingsRow::TEMPLATE;
    bottom_line(d, s, r, at == SettingsRow::LATENCY ? "SELECT HELP" : press ? "A PRESS   SELECT HELP" : "A+D-PAD CHANGE   SELECT HELP", r.w - 90);
}

// ─── PROJECT ─────────────────────────────────────────────────────────────────────────────────────

void draw_project_dx(Canvas& c, const AppState& s, const ProjectState& state) {
    const Dx d = dx_begin(c, s);
    const DxLook& l = d.l;
    const songcore::Project& p = state.project;
    const Rect r = d.p.frame_full(c, l, "PROJECT", -1, top_line(s, dx_subtitle(d, s, "PROJECT", -1, p.name)));
    std::vector<ListLine> lines{{-1, "SONG"}};
    for (const ProjectRow row : PROJECT_DISPLAY_ORDER) {
        if (row == ProjectRow::NAME) lines.push_back({-1, "FILE"});
        if (row == ProjectRow::SYSTEM) lines.push_back({-1, "SYSTEM"});
        if (project_row_visible(row, state.caps)) lines.push_back({static_cast<int>(row), nullptr});
    }
    const int valueX = r.x + 150, endX = r.x + r.w - 80;
    const auto percent = [](float done) { return std::to_string(std::clamp(static_cast<int>(done * 100.f), 0, 100)) + "%"; };
    list(d, lines, state.cursorRow, r, [&](int id, int y) {
        const bool on = state.cursorRow == id;
        const auto name = [&](const char* text) {
            dx_label(d, text, r.x + 8, y, valueX - r.x - 20, ROW_H - 2, on ? d.ink() : l.label_ink());
        };
        const auto one = [&](const char* label, const std::string& v) {
            name(label);
            dx_value(d, v, valueX, y, endX - valueX, on && state.cursorColumn == 1, d.ink());
        };
        const auto buttons = [&](std::initializer_list<const char*> names) {
            int x = valueX, i = 1;
            for (const char* n : names) x = button(d, n, x, y, on && state.cursorColumn == i++);
            return x;
        };
        switch (static_cast<ProjectRow>(id)) {
            case ProjectRow::TEMPO:
                one("TEMPO", pad3(p.tempo));
                button(d, "TAP", valueX + 70, y, on && state.cursorColumn == 2);
                break;
            case ProjectRow::SWING: {
                const int swing = std::clamp(p.swing, 50, 75);
                one("SWING", std::to_string(swing) + (swing == 50 ? "% OFF" : "% 16TH"));
                break;
            }
            case ProjectRow::TRANSPOSE: one("TRANSPOSE", hex2(p.transpose)); break;
            case ProjectRow::LIMITER:   one("LIMITER", p.limiterMode == 1 ? "CLEAN" : "CLASSIC"); break;
            case ProjectRow::INTERP:    one("INTERP", interp_name(p.interpMode)); break;
            case ProjectRow::NAME:      one("NAME", p.name.empty() ? "______" : p.name); break;
            case ProjectRow::PROJECT:   name("PROJECT"); buttons({"SAVE", "COPY", "LOAD", "NEW"}); break;
            case ProjectRow::COLLECT: {
                const int x = buttons({"COLLECT"});
                if (state.isCollecting) d.text(percent(state.collectProgress), x, y + 6, d.ink());
                break;
            }
            case ProjectRow::EXPORT:
                name("EXPORT");
                if (state.isRendering) d.text(percent(state.renderProgress), valueX, y + 6, d.ink());
                else buttons({"MIX", "STEMS", "MIDI"});
                break;
            case ProjectRow::COMPACT: name("COMPACT"); buttons({"SEQ", "INST", "DUPS", "FILE"}); break;
            case ProjectRow::SYSTEM:  name("SYSTEM"); buttons({"SETTINGS", "STUDIO"}); break;
            case ProjectRow::MIDI:    buttons({"MIDI"}); break;
            case ProjectRow::EXIT:    buttons({"EXIT"}); break;
        }
    });
    // Developer builds only: the memory in use, at the right of the last line.
    int w = r.w - 90;
    if (state.caps.debug) {
        const std::string ram = "RAM " + megabytes_str(state.sampleRamBytes) +
                                (state.freeRamBytes > 0 ? "   FREE " + megabytes_str(state.freeRamBytes) : "");
        w -= d.width(ram) + 16;
        d.text(ram, r.x + w + 16, bottom_y(l), l.label_ink());
    }
    const ProjectRow at = static_cast<ProjectRow>(state.cursorRow);
    const bool change = project_display_index(at) <= project_display_index(ProjectRow::INTERP) && state.cursorColumn == 1;
    bottom_line(d, s, r, change ? "A+D-PAD CHANGE   SELECT HELP" : "A PRESS   SELECT HELP", w);
}

// ─── MIDI ────────────────────────────────────────────────────────────────────────────────────────

void draw_midi_dx(Canvas& c, const AppState& s, const MidiState& state) {
    const Dx d = dx_begin(c, s);
    const DxLook& l = d.l;
    const Rect r = d.p.frame_full(c, l, "MIDI", -1, top_line(s, ""));
    std::vector<ListLine> lines{{-1, "CABLE"}};
    for (int i = 0; i < MIDI_ROW_COUNT; ++i) {
        lines.push_back({i, nullptr});
        if (midi_row_gap_after(static_cast<MidiRow>(i))) lines.push_back({-1, static_cast<MidiRow>(i) == MidiRow::PROG_CHG ? "PLAYING IN" : "TOOLS"});
    }
    const int valueX = r.x + 150, endX = r.x + r.w - 80;
    list(d, lines, state.cursorRow, r, [&](int id, int y) {
        const MidiRowText t = midi_row_text(static_cast<MidiRow>(id), state);
        const bool on = state.cursorRow == id;
        dx_label(d, t.label, r.x + 8, y, valueX - r.x - 20, ROW_H - 2, on ? d.ink() : l.label_ink());
        if (id < static_cast<int>(MidiRow::MAPPING)) dx_value(d, t.value, valueX, y, endX - valueX, on, d.ink());
        else button(d, t.value.rfind("A: ", 0) == 0 ? t.value.substr(3) : t.value, valueX, y, on);
    });
    std::string hint = midi_row_hint(state);
    for (char& ch : hint) ch = static_cast<char>(ch >= 'a' && ch <= 'z' ? ch - 32 : ch);
    // PANIC and TEST succeed silently, so the press says it happened (or NO PORT).
    if (!state.statusText.empty()) hint = state.statusText;
    d.text(dx_fit(d, hint, r.w), r.x, 426, state.statusText.empty() ? l.label_ink() : d.ink());
    const MidiRow at = static_cast<MidiRow>(state.cursorRow);
    bottom_line(d, s, r, at < MidiRow::MAPPING ? "A+D-PAD CHANGE   SELECT HELP" : at == MidiRow::TEST ? "A PRESS   A+D-PAD CHANNEL   SELECT HELP" : "A PRESS   SELECT HELP", r.w);
}

void draw_midi_map_dx(Canvas& c, const AppState& s, const MidiMapState& state) {
    const Dx d = dx_begin(c, s);
    const DxLook& l = d.l;
    const songcore::Project& p = state.project;
    const Rect r = d.p.frame_full(c, l, "MIDI MAPPING", -1, top_line(s, ""));
    const int rows = midi_map_row_count(p), shown = LIST_ROWS - 1, first = std::clamp(state.cursorRow - shown / 2, 0, std::max(0, rows - shown));
    const int step = l.wide ? 84 : 62, y0 = r.y + ROW_H;
    // CC, what it reads now, the range, then what it moves.
    const int x[7] = {r.x + 8, r.x + 8 + step, r.x + 8 + 2 * step, r.x + 8 + 3 * step, r.x + 8 + 4 * step + 20, r.x + 8 + 5 * step + 40, r.x + 8 + 6 * step + 30};
    const auto head = [&](const char* name, int k, bool on) { d.text(name, x[k], r.y + 6, on ? d.ink() : l.label_ink()); };
    const auto at = [&](MapCol col) { return state.cursorColumn == static_cast<int>(col); };
    head("CC", 0, at(MapCol::CC)), head("NOW", 1, false), head("MIN", 2, at(MapCol::MIN)), head("MAX", 3, at(MapCol::MAX));
    head("MOVES", 4, at(MapCol::GROUP) || at(MapCol::SCOPE) || at(MapCol::PARAM));
    for (int i = first; i < std::min(rows, first + shown); ++i) {
        const int y = y0 + (i - first) * ROW_H;
        const bool here = state.cursorRow == i;
        if (i == rows - 1) {
            if (rows > songcore::MIDI_MAP_MAX) dx_value(d, "FULL: 128 MAPPINGS", x[0], y, r.w - 90, here, l.empty_ink());
            else button(d, "ADD MAPPING", x[0], y, here);
            break;
        }
        const songcore::MidiMapping& m = p.midiMappings[static_cast<size_t>(i)];
        const songcore::MapDest* dest = songcore::map_dest(m.dest);
        const Argb ink = songcore::map_dest_present(p, m) ? d.ink() : l.empty_ink();
        const int live = songcore::read_mapped(p, m);
        const auto cell = [&](const std::string& v, int k, int w, MapCol col) { dx_value(d, v, x[k], y, w, here && at(col), ink); };
        cell(hex2(m.controller), 0, step, MapCol::CC);
        d.text(live < 0 ? "--" : hex2(live), x[1], y + 6, live < 0 ? l.empty_ink() : l.label_ink());
        cell(hex2(m.rangeMin), 2, step, MapCol::MIN), cell(hex2(m.rangeMax), 3, step, MapCol::MAX);
        cell(dest ? songcore::map_group_name(dest->group) : "???", 4, step + 8, MapCol::GROUP);
        if (dest && map_scope_editable(dest->scope)) cell(midi_map_scope_text(dest->scope, m.scopeIndex), 5, step - 16, MapCol::SCOPE);
        cell(dest ? dest->cell : "---", 6, r.x + r.w - 70 - x[6], MapCol::PARAM);
    }
    dx_more(d, first, std::min(shown, rows - first), rows, r.x + r.w, y0 + 2, 418);
    d.text(dx_fit(d, midi_map_note(state), r.w), r.x, 426, d.ink());
    bottom_line(d, s, r, state.cursorRow == rows - 1 ? "A ADD   B BACK   SELECT HELP" : "A+D-PAD CHANGE   A+B DELETE   SELECT HELP", r.w);
}

// ─── The file lists ──────────────────────────────────────────────────────────────────────────────

void draw_files_dx(Canvas& c, const AppState& s) {
    const Dx d = dx_begin(c, s);
    const bool desk = d.l.kind == ThemeKind::DESKTOP;   // its window begins lower
    const int H = desk || d.l.lit ? 18 : 19;   // a row
    const DxLook& l = d.l;
    const FileBrowserState& f = s.fileBrowser;
    std::string folder = path_name(f.currentDirectory);
    if (folder.empty()) folder = f.currentDirectory;
    std::string title = browser_title(f);
    for (char& ch : title) ch = static_cast<char>(ch >= 'a' && ch <= 'z' ? ch - 32 : ch);
    const Rect r = d.p.frame_full(c, l, title, -1, top_line(s, dx_subtitle(d, s, title, -1, folder)));
    const int top = desk ? 62 : l.lit ? 68 : 50, total = static_cast<int>(f.items.size()), cols = browser_columns();
    const int visible = BROWSER_VISIBLE_ROWS * cols, gap = 16, w = (r.w - (cols - 1) * gap) / cols;
    const Argb red = red_on(l.pal.ground), accent = f.mode == BrowserMode::DELETE ? red : d.p.bar_fill(l, l.track(0));
    const int sizeW = d.width("9999MB"), extW = d.width("WAVE");
    for (int i = 0; i < visible && f.scroll + i < total; ++i) {
        const int index = f.scroll + i;
        if (index < 0) continue;
        const BrowserItem& item = f.items[static_cast<size_t>(index)];
        const int x = r.x + i / BROWSER_VISIBLE_ROWS * (w + gap), y = top + i % BROWSER_VISIBLE_ROWS * H;
        const bool file = item.kind == BrowserItem::Kind::FILE;
        const bool video = file && std::find(video_extensions().begin(), video_extensions().end(), item.extension) != video_extensions().end();
        Argb ink = file ? d.ink() : l.track_text(0), quiet = l.label_ink();
        if (video) ink = quiet;   // shown, but not loadable
        if (index == f.cursor) {
            d.p.box(c, l, x, y, w, H - 1, accent);
            c.mark_focus(x, y, w, H - 1);
            ink = quiet = l.ink_on(accent);
        } else if (f.is_selected(index)) {
            d.p.box(c, l, x, y, w, H - 1, l.pal.panel);
            c.fill_rect(x, y, 4, H - 1, l.track(0));
            ink = l.pal.text, quiet = l.pal.label;
        }
        if (!file) {   // a folder: its tab and its body
            c.fill_rect(x + 9, y + 4, 6, 2, ink);
            c.fill_rect(x + 9, y + 6, 14, 8, ink);
        }
        std::string name = item.displayName;
        if (item.kind == BrowserItem::Kind::PARENT) name = "PARENT FOLDER";
        if (item.kind == BrowserItem::Kind::FOLDER && name.size() >= 2 && name.front() == '[' && name.back() == ']')
            name = name.substr(1, name.size() - 2);
        const int sizeX = x + w - 8 - sizeW, extX = sizeX - 12 - extW, nameX = x + 30;
        dx_label(d, name, nameX, y, (file ? extX : x + w) - 12 - nameX, H - 1, ink);
        if (!file) continue;
        dx_label(d, item.extension, extX, y, extW, H - 1, quiet);
        dx_label(d, item.sizeText, sizeX, y, sizeW, H - 1, quiet, 2);
    }
    if (total == 0) {
        dx_label(d, "THIS FOLDER IS EMPTY", r.x, 190, r.w, 20, d.ink(), 1);
        dx_label(d, "CHOOSE ANOTHER FOLDER", r.x, 216, r.w, 20, l.label_ink(), 1);
        dx_label(d, "OR CHANGE THE FILE FILTER", r.x, 234, r.w, 20, l.label_ink(), 1);
    }

    // Where the cursor is in the list, its file's date, and the scroll tabs.
    const int y = desk ? 407 : l.lit ? 430 : 419, footY = desk ? 434 : l.lit ? 452 : 446;
    const BrowserItem* at = f.current();
    int x = r.x + d.text(total ? std::to_string(f.cursor + 1) + " OF " + std::to_string(total) : "0 FILES", r.x, y + 5, l.label_ink()) + 24;
    if (at && !at->dateText.empty()) d.text(at->dateText, x, y + 5, l.label_ink());
    const int tabW = d.width(std::to_string(total)) + 28;
    if (f.scroll > 0) dx_more(d, f.scroll, visible, f.scroll + visible, r.x + r.w - tabW - 8, y, y);
    dx_more(d, 0, f.scroll + visible, total, r.x + r.w, y, y);

    std::string hint;
    Argb ink = l.label_ink();
    const auto question = [&](const std::string& head, const std::string& what, const std::string& tail) {
        hint = head + dx_fit(d, what, r.w - d.width(head + tail)) + tail + "   A YES   B NO";
        ink = f.mode == BrowserMode::DELETE ? red : d.ink();
    };
    if (f.mode == BrowserMode::DELETE) {
        const auto& del = f.pendingDelete;
        question("DELETE ", del.paths.size() == 1 ? del.name : std::to_string(del.paths.size()) + " ITEMS", del.includesFolder ? " AND CONTENTS?" : "?");
    } else if (f.mode == BrowserMode::SET_HOME) {
        question("USE AS HOME: ", at ? at->displayName : "", "?");
    } else if (f.mode == BrowserMode::FORGET_ROOT) {
        question("FORGET ACCESS: ", at ? at->displayName : "", "?");
    } else if (!f.statusMessage.empty()) {
        return message(d, f.statusMessage, r.x, footY, footY, r.w, f.statusSuccess ? d.ink() : red);
    } else if (f.selectionMode) {
        hint = "B COPY   L+A CUT   L+B SELECT ALL   L+R CANCEL SELECTION";
    } else if (!f.fileClipboard.empty()) {
        hint = "L+A PASTE   " + f.clipboard_info() + "   B BACK";
    } else if (at && at->isRoot) {
        hint = "A OPEN   B BACK   SEL+A SET HOME   SEL+B FORGET ACCESS";
    } else if (total == 0) {
        hint = "B BACK   R+LEFT PARENT FOLDER   SEL+R NEW FOLDER";
    } else {
        hint = "A OPEN   B BACK   R+LEFT UP   R+UP/DOWN SORT   SEL+A RENAME   SEL+B DELETE   SEL+R NEW";
    }
    const bool one = l.lit && d.width(hint) <= r.w;   // on one line it stands clear of the lit screen
    hints(d, hint, r.x, one ? bottom_y(l) : footY, r.w, ink, 2);
}

// ─── The dialogs ─────────────────────────────────────────────────────────────────────────────────

namespace {

void draw_confirm(const Dx& d, const ConfirmDialogState& s) {
    const DxLook& l = d.l;
    if (s.kind == ConfirmDialogState::Kind::M8_IMPORT) {
        const Rect r = dx_card(d, 604, 340, "M8 IMPORT");
        for (size_t i = 0; i < s.details.size() && i < 10; ++i)
            dx_label(d, s.details[i], r.x, r.y + static_cast<int>(i) * 28, r.w, 24, i == 0 ? l.pal.label : l.pal.text);
        return;
    }
    using Kind = ConfirmDialogState::Kind;
    const std::string question = s.kind == Kind::CLEAN_FILES && !s.details.empty() ? s.details[0] : confirm_dialog_title(s.kind, s.arg);
    std::vector<std::string> answers{"A  YES", "B  NO"};
    if (s.kind == Kind::COLLECT_AS) answers = {"FOLDER", "ZIP", "CANCEL"};
    else if (s.is_choice()) answers = {"REPLACE", "NEW COPY", "CANCEL"};
    dx_question(d, question, answers, s.is_choice() ? s.arg : -1);
}

void draw_render(const Dx& d, const AppState& app) {
    const RenderDialogState& s = app.renderDialog;
    const Rect r = dx_card(d, 400, 190, s.output == RenderDialogState::Output::STEMS ? "RENDER STEMS" : "RENDER MIX");
    const int valueX = r.x + 160;
    const auto row = [&](RenderRow id, const char* label, const std::string& text) {
        const int y = r.y + static_cast<int>(id) * 26;
        d.text(label, r.x, y + 6, s.is_on(id) ? d.l.pal.text : d.l.pal.label);
        dx_value(d, text, valueX, y, r.w - 160, s.is_on(id), d.l.pal.text);
        return y;
    };
    row(RenderRow::SONG_START, "SONG START", hex2(s.startRow));
    const int endY = row(RenderRow::SONG_END, "SONG END", s.endRow >= 0 ? hex2(s.endRow) : "AUTO");
    if (s.endRow < 0) d.text(hex2(render_dialog_end_row(s, *app.project)), valueX + d.width("AUTO") + 20, endY + 6, d.l.pal.label);
    row(RenderRow::REPEAT, "REPEAT", s.repeat > 1 ? "X" + std::to_string(s.repeat) : "OFF");
    const int y = r.y + static_cast<int>(RenderRow::RENDER) * 26 + 4;
    const int w = d.width("RENDER") + 24;
    dx_key(d, "RENDER", valueX - 6, y, w, 28, s.is_on(RenderRow::RENDER));
    if (app.isRendering)
        d.text(std::to_string(std::clamp(static_cast<int>(app.renderProgress * 100.f + .5f), 0, 100)) + "%", valueX + w + 8, y + 9, d.l.pal.text);
}

void draw_keyboard(const Dx& d, const QwertyKeyboardState& s) {
    constexpr int CELL = 46, KEY_H = 26, STEP = 30;
    const DxLook& l = d.l;
    const Rect r = dx_card(d, 10 * CELL + 32, 42 + 36 + s.total_rows() * STEP + 12 + (s.sampleMode < 0 ? 0 : 24), s.fieldLabel);

    // The text, scrolled so its cursor (a line under the letter) stays in view; ".." where more is hidden.
    const int more = d.width("..") + 10;
    const QwertyTextWindow win = qwerty_text_window(s.letter_count(), s.textCursor, (r.w - 2 * more) / std::max(1, d.width("WW", 18) - d.width("W", 18)));
    const auto part = [&](int from, int to) {
        const size_t a = Canvas::glyph_offset(s.text, from);
        return s.text.substr(a, Canvas::glyph_offset(s.text, to) - a);
    };
    const int end = std::min(s.letter_count(), win.first + win.cols), at = std::clamp(s.textCursor, win.first, end);
    d.c.fill_rect(r.x, r.y - 4, r.w, 30, l.pal.ground);
    if (win.clipLeft) d.text("..", r.x + 4, r.y + 6, l.label_ink());
    d.text(part(win.first, end), r.x + more, r.y + 2, d.ink(), 18);
    const int cx = r.x + more + d.width(part(win.first, at), 18);
    d.c.fill_rect(cx, r.y + 20, std::max(10, at < end ? d.width(part(at, at + 1), 18) : 0), 4, l.track(0));
    if (win.clipRight) d.text("..", r.x + r.w - more + 2, r.y + 6, l.label_ink());

    const auto& rows = qwerty_rows(s.layout);
    const int top = r.y + 36, last = static_cast<int>(rows.size()) - 1;
    const auto on = [&](int row, int col) { return s.keyCursorRow == row && s.keyCursorCol == col; };
    for (int k = 0; k < last; ++k)
        for (int col = 0; col < static_cast<int>(rows[static_cast<size_t>(k)].size()); ++col)
            dx_key(d, std::string(1, rows[static_cast<size_t>(k)][static_cast<size_t>(col)]), r.x + col * CELL, top + k * STEP,
                     CELL - 3, KEY_H, on(k, col), 18);
    dx_key(d, "SPACE", r.x, top + last * STEP, QWERTY_SPACE_KEY_COLS * CELL - 3, KEY_H, on(last, 0));
    dx_key(d, qwerty_layout_label(1 - s.layout), r.x + QWERTY_SPACE_KEY_COLS * CELL, top + last * STEP,
             (10 - QWERTY_SPACE_KEY_COLS) * CELL - 3, KEY_H, on(last, 1));
    const int half = 5 * CELL - 3, y = top + s.action_row_index() * STEP;
    dx_key(d, "SEL+B  ABORT", r.x, y, half, KEY_H, on(s.action_row_index(), 0));
    dx_key(d, "START  APPLY", r.x + 5 * CELL, y, half, KEY_H, on(s.action_row_index(), 1));
    if (s.sampleMode >= 0) dx_label(d, s.sampleMode == 0 ? "SAMPLE: INCLUDE" : "SAMPLE: PATH ONLY", r.x, y + STEP, r.w, 20, l.pal.text, 1);
}

// A list in a card: the row's height, its band under the cursor, the scroll tabs on the title's line and under the list.
constexpr int CARD_ROW = 22;
void card_list(const Dx& d, const Rect& r, int first, int rows, int total, int cursor, const std::function<void(int, int, Argb, Argb)>& draw) {
    for (int i = first; i < std::min(total, first + rows); ++i) {
        const int y = r.y + (i - first) * CARD_ROW;
        const bool on = i == cursor;
        const Argb fill = d.p.bar_fill(d.l, d.l.track(0));
        if (on) d.p.box(d.c, d.l, r.x - 6, y, r.w + 12, CARD_ROW - 2, fill);
        const Argb ink = on ? d.l.ink_on(fill) : d.l.pal.text;
        draw(i, y, ink, on ? ink : d.l.pal.label);
    }
    dx_more(d, first, rows, total, r.x + r.w, r.y - (d.l.kind == ThemeKind::DESKTOP ? 20 : 32), r.y + rows * CARD_ROW + 2);
}

void draw_outputs(const Dx& d, const AudioDriversState& s) {
    const int total = static_cast<int>(s.names.size()), rows = std::clamp(total, 1, 8);
    const Rect r = dx_card(d, 480, 42 + 26 + rows * CARD_ROW + 46, "AUDIO DRIVERS");
    const std::string now = s.active >= 0 && s.active < total ? s.names[static_cast<size_t>(s.active)] : "";
    dx_label(d, now.empty() ? "NO SELECTABLE AUDIO OUTPUTS" : "NOW: " + now, r.x, r.y - 4, r.w, 20, d.l.pal.label);
    card_list(d, {r.x, r.y + 24, r.w, r.h}, std::max(0, s.cursor - rows + 1), rows, total, s.cursor, [&](int i, int y, Argb ink, Argb) {
        dx_label(d, s.names[static_cast<size_t>(i)], r.x, y, r.w - 56, CARD_ROW - 2, ink);
        if (i == s.active) dx_label(d, "NOW", r.x + r.w - 40, y, 40, CARD_ROW - 2, ink, 2);
    });
    // The output playing now stands at the top: only other news (SWITCHING..., an error) takes the hint's line.
    const bool news = !s.message.empty() && !(s.messageOk && s.message == "PLAYING: " + now);
    const int tabs = total > rows ? 80 : 0;
    dx_label(d, news ? s.message : "A SELECT   B BACK", r.x, r.y + 24 + rows * CARD_ROW + 4, r.w - tabs, 20,
             news ? s.messageOk ? d.l.pal.text : red_on(d.l.pal.panel) : d.l.pal.label);
}

void draw_extras(const Dx& d, const ExtraSynthsState& s, const std::vector<int>& added) {
    constexpr int ROWS = 12;
    const std::vector<int>& models = extra_synth_models();
    const int total = static_cast<int>(models.size());
    if (total == 0) return;
    const auto has = [&](int model) { return std::find(added.begin(), added.end(), model) != added.end(); };
    const Rect r = dx_card(d, 600, 42 + ROWS * CARD_ROW + 78, "EXTRA SYNTHS");
    const int groupX = r.x + 260, addedW = d.width("ADDED");
    card_list(d, r, std::clamp(s.cursor - ROWS / 2, 0, std::max(0, total - ROWS)), ROWS, total, s.cursor, [&](int i, int y, Argb ink, Argb quiet) {
        const int model = models[static_cast<size_t>(i)];
        dx_label(d, studio::model_name(model), r.x, y, groupX - r.x - 10, CARD_ROW - 2, ink);
        dx_label(d, studio::synth_group_name(studio::synth_group(model)), groupX, y, r.x + r.w - addedW - 10 - groupX, CARD_ROW - 2, quiet);
        if (has(model)) dx_label(d, "ADDED", r.x + r.w - addedW, y, addedW, CARD_ROW - 2, ink);
    });
    // The synth under the cursor: what it is, and its CPU tier where the synth list shows one.
    const int model = models[static_cast<size_t>(std::clamp(s.cursor, 0, total - 1))];
    const int y = r.y + ROWS * CARD_ROW + 4;
    const studio::SynthGroupEntry* entry = studio::synth_group_entry(model);
    dx_label(d, entry ? entry->label : "", r.x, y, r.w - 80, 20, d.l.pal.text);
    std::string foot = has(model) ? "ADDED   A REMOVE   B CLOSE" : "NOT ADDED   A ADD   B CLOSE";
    if (const studio::MultiEngineItem* item = studio::multi_engine_item(model)) foot += std::string("   CPU ") + studio::engine_cpu_name(item->cpu);
    dx_label(d, foot, r.x, y + 24, r.w, 20, d.l.pal.label);
}

void draw_trash(const Dx& d, const TrashBoxState& s) {
    constexpr int ROWS = 12;
    using Ask = TrashBoxState::Ask;
    const int total = static_cast<int>(s.items.size());
    int files = 0;
    int64_t bytes = 0;
    for (const TrashItem& i : s.items) files += i.files, bytes += i.size;
    const std::string held = std::to_string(files) + (files == 1 ? " FILE, " : " FILES, ") + size_label(bytes);
    const Rect r = dx_card(d, 600, 42 + ROWS * CARD_ROW + 82, "TRASH");
    const int dateW = d.width("00-00-00"), sizeW = d.width("9999MB"), dateX = r.x + r.w - dateW, sizeX = dateX - 16 - sizeW;
    card_list(d, r, std::clamp(s.cursor - ROWS / 2, 0, std::max(0, total - ROWS)), ROWS, total, s.cursor, [&](int i, int y, Argb ink, Argb quiet) {
        const TrashItem& item = s.items[static_cast<size_t>(i)];
        dx_label(d, item.rel.substr(item.rel.find_last_of('/') + 1), r.x, y, sizeX - 12 - r.x, CARD_ROW - 2, ink);
        dx_label(d, size_label(item.size), sizeX, y, sizeW, CARD_ROW - 2, quiet, 2);
        dx_label(d, trash_day(item.when), dateX, y, dateW, CARD_ROW - 2, quiet, 2);
    });
    const int y = r.y + ROWS * CARD_ROW + 4, tabs = total > ROWS ? 80 : 0;
    const std::string from = s.cursor < total ? s.items[static_cast<size_t>(s.cursor)].rel : "";
    dx_label(d, !s.message.empty() ? s.message : from, r.x, y, r.w - tabs, 20, d.l.pal.text);
    if (s.ask == Ask::ITEM) {
        int x = r.x + 6, i = 0;
        for (const char* a : {"RESTORE", "DELETE FOREVER", "CANCEL"}) {
            const int w = d.width(a) + 20;
            dx_key(d, a, x - 6, y + 26, w, 26, s.choice == i++);
            x += w + 8;
        }
        return;
    }
    dx_label(d, s.ask == Ask::EMPTY ? "EMPTY TRASH?   " + held + "   A YES   B NO" : held + "   A OPTIONS   SELECT+B EMPTY   B CLOSE",
             r.x, y + 28, r.w, 20, s.ask == Ask::EMPTY ? red_on(d.l.pal.panel) : d.l.pal.label);
}

}  // namespace

bool draw_dialogs_dx(Canvas& c, const AppState& s) {
    if (s.settings.look == LOOK_OLD) return false;
    if (!s.renderDialog.isOpen && !s.qwerty.isOpen && !s.confirm.is_open()) return true;
    c.reset_clip();
    const Canvas::OriginScope whole(c, 0);
    const Dx d = dx_begin(c, s);
    if (s.renderDialog.isOpen && s.project) draw_render(d, s);
    if (s.qwerty.isOpen) draw_keyboard(d, s.qwerty);
    if (s.confirm.is_open()) draw_confirm(d, s.confirm);
    return true;
}

bool draw_lists_dx(Canvas& c, const AppState& s) {
    if (s.settings.look == LOOK_OLD) return false;
    if (!s.extraSynths.isOpen && !s.audioDrivers.isOpen && !s.trashBox.isOpen) return true;
    c.reset_clip();
    const Dx d = dx_begin(c, s);
    if (s.extraSynths.isOpen) draw_extras(d, s.extraSynths, s.settings.extraSynths);
    if (s.audioDrivers.isOpen) draw_outputs(d, s.audioDrivers);
    if (s.trashBox.isOpen) draw_trash(d, s.trashBox);
    return true;
}

// The line under a tracker screen: the message of the moment, a held chord's notes, else the screen's keys;
// the marks and the clipboard at its right end.
void draw_status_dx(Canvas& c, const AppState& s, const std::string& chord, const StatusMotion& motion) {
    Dx d = dx_begin(c, s);
    const Rect at = d.p.status_rect(d.l);
    if (c.hints) {   // the bigger sizes keep a line for it (ui/big_view.cpp)
        std::string& now = c.hints->status;
        now = !chord.empty() ? chord : !s.statusMessage.empty() ? s.statusMessage : s.selection.info();
        if (now.empty() && s.settings.helpMode != int(HelpMode::OFF) && first_beat_invite(s)) now = "NEW? SELECT, THEN START: FIRST BEAT";
        if (now.empty() && s.clipboard) now = s.clipboard->info();
        return;
    }
    d.l = d.p.body_look(d.l);
    const bool desk = d.l.desk != 0;   // DESKTOP: on the desk, under the window
    const Argb ground = desk ? d.l.desk : d.l.pal.ground, strong = desk ? d.l.ink_on(ground) : d.ink(), quiet = desk ? strong : d.l.label_ink();
    const int x = at.x, y = at.y, w = at.w;
    int right = x + w;
    for (const std::string& info : {s.clipboard ? s.clipboard->info() : std::string(), s.selection.info()}) {
        if (info.empty()) continue;
        right -= d.width(info);
        d.text(info, right, y, strong);
        right -= 16;
    }
    const int room = right - x;
    const auto say = [&](const std::string& t, Argb ink) { d.text(dx_fit(d, t, room), x, y, ink); };
    if (!chord.empty()) return say(chord, strong);
    if (!s.statusMessage.empty()) {
        // A long message takes up to three lines, over the foot of the screen: cut, it would say nothing.
        std::vector<std::string> lines = dx_wrap(d.p, d.l, s.statusMessage, room);
        for (size_t i = 3; i < lines.size(); ++i) lines[2] += " " + lines[i];
        lines.resize(std::min<size_t>(3, lines.size()));
        const bool sheet = desk && lines.size() > 1;   // a long one stands on a sheet over the window
        const Argb ink = s.statusSuccess ? (sheet ? d.ink() : strong) : red_on(sheet ? d.l.pal.ground : ground);
        const int top = y - 16 * (int(lines.size()) - 1);
        if (sheet) d.p.box(c, d.l, x - 8, top - 8, w + 8, DESIGN_H - top + 8, d.l.pal.ground);
        else if (lines.size() > 1) c.fill_rect(x - 6, top - 18, w + 6, DESIGN_H - top + 18, ground);
        int wide = 0;
        for (size_t i = 0; i < lines.size(); ++i) {
            lines[i] = dx_fit(d, lines[i], room);
            d.text(lines[i], x + motion.dx, top + int(i) * 16, with_alpha(ink, .25f + .75f * motion.in));
            wide = std::max(wide, d.width(lines[i]));
        }
        if (motion.line > 0.f) c.fill_rect(x, 478, int(float(wide) * motion.in), 1, with_alpha(ink, .7f * motion.line));
        return;
    }
    if (s.settings.helpMode != static_cast<int>(HelpMode::OFF) && first_beat_invite(s))
        return say("NEW HERE?  SELECT, THEN START: FIRST BEAT", strong);
    const bool bar = key_bar_shown(s);
    if (!bar && s.settings.helpMode == static_cast<int>(HelpMode::OFF)) return;
    std::string line, help = "SELECT HELP";
    int count = 0;
    const KeyBarItem* items = bar && !s.eq.isOpen ? key_bar_items(s.currentScreen, count, s.isPlaying && !s.liveMode) : nullptr;
    for (int i = 0; i < count; ++i) {
        const std::string more = line + dx_keys(items[i].keys) + " " + items[i].does + "   ";
        if (d.width(more + help) <= room) line = more;
    }
    say(line + help, quiet);
}

// A slow load, across the top of any screen: what is opened, how far, and the way out (never cut).
void draw_loading_dx(Canvas& c, const AppState& s) {
    const AppState::LoadingState& load = s.loading;
    if (!load.shown) return;
    const Dx d = dx_begin(c, s);
    const bool desk = d.l.kind == ThemeKind::DESKTOP;   // a small window, the other themes a strip
    c.begin_layer(false, Canvas::Place::TOP);
    const int W = c.page_w(), x = 24, w = W - 48, top = desk ? 26 : 0;
    if (desk) d.p.dialog(c, d.l, {8, 4, W - 16, 74}, "LOADING");
    else c.fill_rect(0, 0, W, 54, d.l.pal.ground);
    const std::string stop = "B STOP", name = desk ? load.detail : "LOADING " + load.detail;
    const int stopX = x + w - d.width(stop);
    d.text(stop, stopX, top + 10, d.ink());
    d.text(dx_fit(d, name, stopX - 16 - x), x, top + 10, d.ink());
    if (load.progress >= 0.f) {
        const float at = std::min(load.progress, 1.f);
        const std::string pct = std::to_string(static_cast<int>(at * 100.f + .5f)) + "%";
        d.text(pct, x + w - d.width(pct), top + 30, d.ink());
        d.p.meter(c, d.l, x, top + 31, w - d.width("100%") - 16, 8, at, 0);
        return;
    }
    // No total is known: a block sweeps to and fro.
    const int turn = load.elapsedMs % 2800;
    const float f = float(turn < 1400 ? turn : 2800 - turn) / 1400.f;
    d.p.blocks(c, d.l, {{f * .8f, 0.f, .2f, 1.f, BlockTone::LIT}}, {x, top + 31, w, 8}, 0);
}

}  // namespace pt::ui
