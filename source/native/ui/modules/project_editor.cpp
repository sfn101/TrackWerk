#include "ui/modules/project_editor.h"
#include "sample-interp.h"

#include <algorithm>
#include <initializer_list>

#include "ui/helpers.h"
#include "ui/style.h"
#include "ui/layout.h"   // SIDE_SPACER / EDITOR_CLIP_RIGHT: the editor's visible edge

namespace pt::ui {

namespace {

constexpr int NAME_X   = 10;                       // the label column


/** `tempo` as three digits, zero-padded. */
std::string pad3(int v) {
    std::string s = std::to_string(v);
    while (s.size() < 3) s.insert(s.begin(), '0');
    return s;
}
}  // namespace

// ─── Draw ────────────────────────────────────────────────────────────────────────────────────────

void ProjectModule::draw(Canvas& c, int x, int y, const ProjectState& s) const {
    const Theme&             t = s.theme;
    const songcore::Project& p = s.project;

    c.surface_rect(x, y, WIDTH, HEIGHT, t.background);
    style::title_ground(c, x, y, WIDTH, t);

    const int labelX = x + NAME_X;
    const int valueX = x + VALUE_X;

    c.draw_text("PROJECT", labelX, y + TEXT_PADDING, t.textTitle, CHAR_SPACING, FONT_SCALE);

    const int firstRowY = y + style::BODY_TOP;
    const auto rowY = [&](ProjectRow row) {
        return firstRowY + project_row_offset_y(row, s.caps, ROW_HEIGHT);
    };

    const bool hasExit = s.caps.appExit;
    const bool hasMidi = s.caps.midi;
    const int  lastRow = static_cast<int>(project_last_row(s.caps));

    // The cursor is the cell; the row's label takes `cursor_mark_ink` while the cursor is on the row.
    const auto on_row = [&](ProjectRow row) { return s.cursorRow == static_cast<int>(row); };
    const auto on_cell = [&](ProjectRow row, int column) {
        return on_row(row) && s.cursorColumn == column;
    };

    const auto label = [&](ProjectRow row, const char* text) {
        c.draw_text(text, labelX, rowY(row) + TEXT_PADDING,
                    on_row(row) ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING, FONT_SCALE);
    };

    // ── A single-value row: TEMPO, TRANSPOSE, SYSTEM, EXIT ───────────────────────────────────────
    const auto param_row = [&](ProjectRow row, const char* name, const std::string& value) {
        label(row, name);
        draw_cursor_cell(c, value, valueX, rowY(row) + TEXT_PADDING, on_cell(row, 1), t.textValue, t);
    };

    // ── A DOOR row: COLLECT, MIDI — the button alone, no label ─────────────────────────────
    // The button names where it goes; it sits in the value column, where the cursor lands.
    const auto door_row = [&](ProjectRow row, const char* button) {
        style::action(c, button, valueX, rowY(row), on_cell(row, 1), t);
    };

    // ── A button row: EXPORT, COMPACT, SYSTEM ───────────────────────────────────────────────────
    const auto button_row = [&](ProjectRow row, const char* name,
                                std::initializer_list<const char*> options) {
        label(row, name);
        int optionX = valueX;
        int index   = 1;
        for (const char* option : options) {
            style::action(c, option, optionX, rowY(row), on_cell(row, index), t);
            optionX += (Canvas::glyph_count(option) + 2) * CHAR_W;
            ++index;
        }
    };

    param_row(ProjectRow::TEMPO,     "TEMPO",     pad3(p.tempo));

    // ── TAP — the TEMPO row's second cell; A taps the tempo (the dispatcher's arithmetic) ────────
    // ⚠️ A cell, not a gesture on the value: A is also A+DPAD's modifier and fires first, so a tap
    // read off the value counted every A+UP nudge.
    style::action(c, "TAP", valueX + 5 * CHAR_W, rowY(ProjectRow::TEMPO), on_cell(ProjectRow::TEMPO, 2), t);

    param_row(ProjectRow::TRANSPOSE, "TRANSPOSE", hex2(p.transpose));
    const int swing = clamp(p.swing, 50, 75);
    param_row(ProjectRow::SWING, "SWING", std::to_string(swing) + (swing == 50 ? "% OFF" : "% 16TH"));
    param_row(ProjectRow::LIMITER, "LIMITER", p.limiterMode == 1 ? "CLEAN" : "CLASSIC");
    param_row(ProjectRow::INTERP, "INTERP", interp_name(p.interpMode));

    // ── NAME — one cell; A opens the keyboard ────────────────────────────────────────────────────
    param_row(ProjectRow::NAME, "NAME",
              p.name.empty() ? "______"
                             : Canvas::clip_text(p.name, ProjectModule::NAME_VISIBLE_CHARS));

    // SAVE, COPY (save as), LOAD, NEW are cursor columns 1-4. "SAVE AS" does not fit the row, and
    // four words with their ">" are 2 px too wide for it, so these go without.
    constexpr int PROJECT_BUTTON_STRIDE = 5 * CHAR_W;
    static_assert(SIDE_SPACER + ProjectModule::VALUE_X + 3 * PROJECT_BUTTON_STRIDE + 3 * CHAR_W + 10 <=
                      EDITOR_CLIP_RIGHT,
                  "PROJECT's NEW button must stay clear of the editor's right edge");
    label(ProjectRow::PROJECT, "PROJECT");
    static constexpr const char* FILE_BUTTONS[4] = {"SAVE", "COPY", "LOAD", "NEW"};
    for (int i = 0; i < 4; ++i)
        draw_cursor_cell(c, FILE_BUTTONS[i], valueX + i * PROJECT_BUTTON_STRIDE, rowY(ProjectRow::PROJECT) + TEXT_PADDING,
                         on_cell(ProjectRow::PROJECT, i + 1), t.textValue, t);

    // A live percentage while a row's job runs.
    const auto progress = [&](ProjectRow row, int cell, float done) {
        const int percent = clamp(static_cast<int>(done * 100.0f), 0, 100);
        c.draw_text(std::to_string(percent) + "%", valueX + cell * CHAR_W, rowY(row) + TEXT_PADDING, t.textTitle,
                    CHAR_SPACING, FONT_SCALE);
    };

    // ── COLLECT — under PROJECT's buttons, as one of them ────────────────────────────────────────
    door_row(ProjectRow::COLLECT, "COLLECT");
    if (s.isCollecting) progress(ProjectRow::COLLECT, 9, s.collectProgress);

    // ── EXPORT — MIX / STEMS / MIDI ─────────────────────────────────────────────────────────────────────
    // The percentage takes the buttons' place: the three words fill the row.
    if (s.isRendering) {
        label(ProjectRow::EXPORT, "EXPORT");
        progress(ProjectRow::EXPORT, 0, s.renderProgress);
    } else {
        button_row(ProjectRow::EXPORT, "EXPORT", {"MIX", "STEMS", "MIDI"});
    }

    button_row(ProjectRow::COMPACT, "COMPACT", {"SEQ", "INST"});

    button_row(ProjectRow::SYSTEM, "SYSTEM", {"SETTINGS", "STUDIO"});

    // ── MIDI — the door to the MIDI screen ───────────────────────────────────────────────────────
    // Gated on the build, not the device: this row is the only way to the MIDI screen.
    if (hasMidi) door_row(ProjectRow::MIDI, "MIDI");

    // ── EXIT — the shell only ────────────────────────────────────────────────────────────────────
    // A handheld launcher needs the process back; Android apps never exit. No '>': it leaves the app.
    if (hasExit)
        draw_cursor_cell(c, "EXIT", valueX, rowY(ProjectRow::EXIT) + TEXT_PADDING, on_cell(ProjectRow::EXIT, 1),
                         t.textValue, t);

    // ── USED / FREE RAM — info lines, not cursor rows; developer builds only ─────────────────────
    // A user can do nothing with them; `poll_sample_ram` stops sampling when this is off.
    if (s.caps.debug) {
        const int ramY = firstRowY +
                         project_row_offset_y(static_cast<ProjectRow>(lastRow), s.caps, ROW_HEIGHT) +
                         ROW_HEIGHT * 2;
        c.draw_text("USED RAM", labelX, ramY + TEXT_PADDING, t.textParam, CHAR_SPACING, FONT_SCALE);
        c.draw_text(megabytes_str(s.sampleRamBytes),
                    valueX, ramY + TEXT_PADDING, t.textValue, CHAR_SPACING, FONT_SCALE);

        // Skipped when the platform cannot answer: "0.0 MB" would say the opposite of unknown.
        if (s.freeRamBytes > 0) {
            const int freeY = ramY + ROW_HEIGHT;
            c.draw_text("FREE RAM", labelX, freeY + TEXT_PADDING, t.textParam, CHAR_SPACING, FONT_SCALE);
            c.draw_text(megabytes_str(s.freeRamBytes),
                        valueX, freeY + TEXT_PADDING, t.textValue, CHAR_SPACING, FONT_SCALE);
        }
    }

    // The status line is the global overlay's (TrackerLayout::draw).
}

// ─── Cursor ──────────────────────────────────────────────────────────────────────────────────────

CursorContext ProjectModule::cursor_context(const ProjectState& s) const {
    const songcore::Project& p = s.project;

    // Column 0 is the label: unreachable, read-only if reached.
    if (s.cursorColumn == 0) return cc::read_only();

    switch (static_cast<ProjectRow>(s.cursorRow)) {
        case ProjectRow::TEMPO: {
            // Column 2 is TAP, a button (the dispatcher's); `project_row_max_column` stops at 2.
            if (s.cursorColumn == 2) return cc::read_only();
            // Decimal, but HEX_BYTE steps 20..999 the same. A+UP/DOWN jumps by 10.
            CursorContext c = cc::hex_byte(p.tempo, 20, 999);
            c.largeStep = 10;
            return c;
        }

        case ProjectRow::TRANSPOSE: {
            // Signed, as the chain transpose. A+UP/DOWN = an octave.
            CursorContext c = cc::hex_byte(p.transpose, 0, 255);
            c.largeStep = 12;
            return c;
        }

        case ProjectRow::SWING: {
            CursorContext c = cc::hex_byte(p.swing, 50, 75, -1, false, false, false, 50);
            c.largeStep = 5;
            return c;
        }

        case ProjectRow::LIMITER:
            return cc::enum_cycle(p.limiterMode, 2);

        case ProjectRow::INTERP:
            return cc::enum_cycle(p.interpMode, INTERP_MODE_COUNT);

        // Everything below is a button: plain A is the dispatcher's.
        case ProjectRow::NAME:
        case ProjectRow::PROJECT:
        case ProjectRow::COLLECT:
        case ProjectRow::EXPORT:
        case ProjectRow::COMPACT:
        case ProjectRow::SYSTEM:
            return cc::read_only();

        // The conditional rows answer `none()` where this build does not draw them.
        case ProjectRow::MIDI:
            return s.caps.midi ? cc::read_only() : cc::none();

        case ProjectRow::EXIT:
            return s.caps.appExit ? cc::read_only() : cc::none();
    }
    return cc::none();
}

// ─── Input ───────────────────────────────────────────────────────────────────────────────────────

ProjectInputResult ProjectModule::handle_input(songcore::Project& project, int cursor_row,
                                               int cursor_column, const InputAction& action) const {
    switch (static_cast<ProjectRow>(cursor_row)) {
        case ProjectRow::TEMPO:
            // ⚠️ Guarded on the column: TAP (column 2) never writes the cell to its left.
            if (cursor_column != 2 && action.type == ActionType::SET_VALUE)
                project.tempo = clamp(action.value, 20, 999);
            break;

        case ProjectRow::TRANSPOSE:
            if (action.type == ActionType::SET_VALUE)
                project.transpose = clamp(action.value, 0, 255);
            break;

        case ProjectRow::SWING:
            if (action.type == ActionType::SET_VALUE)
                project.swing = clamp(action.value, 50, 75);
            break;

        case ProjectRow::LIMITER:
            if (action.type == ActionType::SET_VALUE)
                project.limiterMode = clamp(action.value, 0, 1);
            break;

        case ProjectRow::INTERP:
            if (action.type == ActionType::SET_VALUE)
                project.interpMode = clamp(action.value, 0, INTERP_MODE_COUNT - 1);
            break;

        // The button rows edit nothing.
        default:
            break;
    }

    return ProjectInputResult{action.type != ActionType::NONE};
}

}  // namespace pt::ui
