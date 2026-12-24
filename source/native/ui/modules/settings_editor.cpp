#include "ui/modules/settings_editor.h"
#include "sample-interp.h"

#include <algorithm>

#include "ui/helpers.h"
#include "ui/style.h"
#include "ui/input_config.h"   // abxy_name

namespace pt::ui {

namespace {

// The grid (ui/style.h): the row label, the value, the second value's own label (STR / VOL / POW) and
// the second value. The longest label has 10 letters.
constexpr int NAME_X     = style::col_x(0, 0);
constexpr int VAL1_X     = style::col_x(0, 11);
constexpr int SKIN_X     = style::col_x(0, 22);   // after FULLSCREEN
constexpr int SUBLABEL_X = style::col_x(0, 20);
constexpr int VAL2_X     = style::col_x(0, 24);
constexpr int VALUE_COLS = 17;                    // from the value to the panel's edge
constexpr int PANEL_W    = 499;

}  // namespace

const std::vector<std::string>& SettingsModule::visualizer_names() {
    static const std::vector<std::string> names = {
        "SCOPE", "FLAT", "OCTA", "OCTA.F", "SPECT", "SPCT.P", "COPPR", "STARS", "PLASM",
        "TUNNL", "FIRE", "RAIN", "TWIST", "RINGS", "KALEI", "BLOBS", "MAZE", "CUBE", "GLOBE", "LAND", "TORUS", "BALLS", "RIDGE",
    };
    return names;
}

// ─── Draw ────────────────────────────────────────────────────────────────────────────────────────

void SettingsModule::draw(Canvas& c, int x, int y, const SettingsState& s) const {
    const Theme&          t = s.theme;
    const SettingsValues& v = s.values;

    c.surface_rect(x, y, WIDTH, HEIGHT, t.background);
    style::title_ground(c, x, y, WIDTH, t);

    const int labelX = x + NAME_X;
    const int val1X  = x + VAL1_X;
    const int subX   = x + SUBLABEL_X;
    const int val2X  = x + VAL2_X;

    c.draw_text("SETTINGS", labelX, y + TEXT_PADDING, t.textTitle, CHAR_SPACING, FONT_SCALE);
    // The running build, right-aligned: what a bug report asks for.
    if (!s.appVersion.empty()) {
        const std::string version = "V" + s.appVersion;
        c.draw_text(version, x + PANEL_W - NAME_X - Canvas::text_width(version, CHAR_SPACING, FONT_SCALE),
                    y + TEXT_PADDING, t.textEmpty, CHAR_SPACING, FONT_SCALE);
    }

    const int firstRowY = y + style::BODY_TOP;

    // ── Scroll: whole rows, derived from the cursor row each frame; the status line stays clear ──
    const int viewportH = style::STATUS_TOP - style::BODY_TOP;
    const int contentH  = settings_content_height(s.caps, ROW_HEIGHT);
    const int maxScroll = std::max(0, contentH - viewportH);
    const int cursorTop =
        settings_row_offset_y(static_cast<SettingsRow>(s.cursorRow), s.caps, ROW_HEIGHT);
    const int scrollY = clamp(cursorTop + ROW_HEIGHT / 2 - viewportH / 2, 0, maxScroll);

    const auto rowY = [&](SettingsRow row) {
        return firstRowY + settings_row_offset_y(row, s.caps, ROW_HEIGHT) - scrollY;
    };
    const auto on_row  = [&](SettingsRow row) { return s.cursorRow == static_cast<int>(row); };
    const auto on_cell = [&](SettingsRow row, int column) {
        return on_row(row) && s.cursorColumn == column;
    };

    const auto param_row = [&](SettingsRow row, const char* name, const std::string& value) {
        if (!settings_row_visible(row, s.caps)) return;
        const int ry = rowY(row);
        c.draw_text(name, labelX, ry + TEXT_PADDING,
                    on_row(row) ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING, FONT_SCALE);
        draw_cursor_cell(c, value, val1X, ry + TEXT_PADDING, on_cell(row, 1), t.textValue, t);
    };

    // A row whose value opens something; a long name walks while the cursor is on it.
    const auto door_row = [&](SettingsRow row, const char* name, const std::string& value) {
        if (!settings_row_visible(row, s.caps)) return;
        c.draw_text(name, labelX, rowY(row) + TEXT_PADDING,
                    on_row(row) ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING, FONT_SCALE);
        style::action(c, value, val1X, rowY(row), on_cell(row, 1), t);
    };
    const auto long_value = [&](SettingsRow row, const std::string& value, int cells) {
        return on_row(row) ? c.marquee(value, cells) : Canvas::clip_text(value, cells);
    };

    // The second value behind its own little label (STR / VOL / POW).
    const auto dual_row = [&](SettingsRow row, const char* name, const std::string& value1,
                              const char* sublabel, const std::string& value2) {
        if (!settings_row_visible(row, s.caps)) return;
        const int ry = rowY(row);
        c.draw_text(name, labelX, ry + TEXT_PADDING,
                    on_row(row) ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING, FONT_SCALE);
        draw_cursor_cell(c, value1, val1X, ry + TEXT_PADDING, on_cell(row, 1), t.textValue, t);
        c.draw_text(sublabel, subX, ry + TEXT_PADDING, t.textParam, CHAR_SPACING, FONT_SCALE);
        draw_cursor_cell(c, value2, val2X, ry + TEXT_PADDING, on_cell(row, 2), t.textValue, t);
    };

    const auto on_off = [](bool b) { return std::string(b ? "ON" : "OFF"); };

    // Every row is drawn through `rowY`; clipped to the viewport.
    const Canvas::ClipScope rowsClip(c, x, firstRowY, WIDTH, viewportH);

    for (const SettingsRow row : SETTINGS_DISPLAY_ORDER)
        if (const char* name = settings_section(row))
            style::section(c, labelX, rowY(row) - ROW_HEIGHT, x + PANEL_W, name, t);

    // ── LAYOUT, and its skin column when the layout is skinned ───────────────────────────────────
    if (v.skinCount > 0) {
        param_row(SettingsRow::LAYOUT, "LAYOUT", s.layoutText);
        if (settings_row_visible(SettingsRow::LAYOUT, s.caps))
            draw_cursor_cell(c, s.skinText, x + SKIN_X, rowY(SettingsRow::LAYOUT) + TEXT_PADDING,
                             on_cell(SettingsRow::LAYOUT, 2), t.textValue, t);
    } else {
        param_row(SettingsRow::LAYOUT, "LAYOUT", s.layoutText);
    }

    // "SHARP (USING BILINEAR)" does not fit the value column.
    {
        static const char* const names[] = {"AUTO", "ALWAYS", "OFF"};
        param_row(SettingsRow::TOUCH_BTNS, "TOUCH BTNS", names[clamp(v.touchButtons, 0, 2)]);
    }

    param_row(SettingsRow::SCALING, "SCALING",
              v.scaling == SCALING_INT        ? "INT"
              : v.scaling == SCALING_BILINEAR ? "BILINEAR"
              : s.scalingFallback             ? "SHARP (BILINEAR)"
                                              : "SHARP");

    // The canvas is sized at startup: a choice that differs from the running one waits for a restart.
    const bool wideNow = DESIGN_W == DESIGN_W_WIDE;
    param_row(SettingsRow::SCREEN, "SCREEN",
              v.wideScreen != wideNow ? "RESTART TO APPLY" : v.wideScreen ? "16:9" : "4:3");

    dual_row(SettingsRow::OVERLAY, "OVERLAY", s.overlayText, "STR", hex2(v.overlayStrength));

    param_row(SettingsRow::AUDIO_OUT, "AUDIO OUT", long_value(SettingsRow::AUDIO_OUT, s.audioOutText, VALUE_COLS));
    // Information only: the value stays faded. The cursor may land on it, for its SELECT help.
    if (settings_row_visible(SettingsRow::LATENCY, s.caps)) {
        const int ry = rowY(SettingsRow::LATENCY);
        c.draw_text("LATENCY", labelX, ry + TEXT_PADDING,
                    on_row(SettingsRow::LATENCY) ? cursor_mark_ink(t) : t.textEmpty, CHAR_SPACING, FONT_SCALE);
        draw_cursor_cell(c, s.latencyText, val1X, ry + TEXT_PADDING, on_cell(SettingsRow::LATENCY, 1),
                         t.textEmpty, t);
    }

    param_row(SettingsRow::INTERP_DEF, "INTERP DEF", interp_name(v.interpDefault));
    param_row(SettingsRow::INTERP_LIM, "INTERP MAX", interp_name(v.interpLimit));

    dual_row(SettingsRow::BTN_SOUND, "BTN SOUND", on_off(v.buttonSoundEnabled),
             "VOL", hex2(v.buttonSoundVolume));
    // POW is LO/HI: the target ROMs have only EFFECT_TICK and EFFECT_CLICK (LO < 128 ≤ HI).
    dual_row(SettingsRow::BTN_VIBRO, "BTN VIBRO", on_off(v.buttonVibroEnabled),
             "POW", std::string(v.vibroPower >= 128 ? "HI" : "LO"));

    // The face-button swap; input_config.h names it, as config.json does.
    param_row(SettingsRow::ABXY, "ABXY",
              abxy_name(static_cast<AbxyLayout>(clamp(v.abxyIndex, 0, 2))));

    dual_row(SettingsRow::METRONOME, "METRONOME", on_off(v.metronomeEnabled),
             "VOL", hex2(v.metronomeVolume));

    param_row(SettingsRow::KB_INSERT, "KB INSERT", v.insertBefore ? "BEFORE" : "AFTER");
    param_row(SettingsRow::CURSOR,    "CURSOR",    v.cursorRemember ? "REMEMBER" : "REFRESH");
    param_row(SettingsRow::NAV,       "NAV",       v.navSongRelative ? "SONG" : "POOL");
    param_row(SettingsRow::NOTE_PREV, "NOTE PREV", on_off(v.notePreviewEnabled));

    {
        const std::vector<std::string>& names = visualizer_names();
        const int index = clamp(static_cast<int>(t.visualizerType), 0,
                                static_cast<int>(names.size()) - 1);
        param_row(SettingsRow::VISUALIZER, "VISUALIZER", names[static_cast<size_t>(index)]);
    }

    {
        static constexpr const char* HELP_NAMES[3] = {"NO HINT", "QUICK", "DETAIL"};
        param_row(SettingsRow::HELP, "HELP", HELP_NAMES[clamp(v.helpMode, 0, 2)]);
    }
    param_row(SettingsRow::KEY_BAR, "KEY BAR", on_off(v.keyBar));

    door_row(SettingsRow::APPEARANCE, "APPEARANCE", "PALETTE / FONT");
    // "THEME COLORS" (12 letters) ran into its value; the row is the theme.
    door_row(SettingsRow::THEME, "THEME", long_value(SettingsRow::THEME, s.themeName, VALUE_COLS - 1));

    {
        static constexpr const char* MOTION_NAMES[3] = {"OFF", "CALM", "SHOW"};
        param_row(SettingsRow::MOTION, "MOTION", MOTION_NAMES[clamp(v.motion, 0, 2)]);
    }

    // EXTRA SYNTHS: how many are added. The value sits one glyph right, clear of the 12-letter name.
    if (settings_row_visible(SettingsRow::EXTRA_SYNTHS, s.caps)) {
        const SettingsRow row = SettingsRow::EXTRA_SYNTHS;
        const int ry = rowY(row) + TEXT_PADDING;
        c.draw_text("EXTRA SYNTHS", labelX, ry, on_row(row) ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING,
                    FONT_SCALE);
        draw_cursor_cell(c, std::to_string(v.extraSynths.size()) + " ADDED >", val1X + 2 * CHAR_W, ry, on_row(row),
                         t.textValue, t);
    }

    // TEMPLATE: a button row, two options, no value.
    if (settings_row_visible(SettingsRow::TEMPLATE, s.caps)) {
        const SettingsRow row = SettingsRow::TEMPLATE;
        const int ry = rowY(row);
        c.draw_text("TEMPLATE", labelX, ry + TEXT_PADDING,
                    on_row(row) ? cursor_mark_ink(t) : t.textParam, CHAR_SPACING, FONT_SCALE);
        const char* options[2] = {"SAVE", "CLEAR"};
        for (int i = 0; i < 2; ++i) {
            style::action(c, options[i], val1X + i * 6 * CHAR_W, ry, on_cell(row, i + 1), t);
        }
    }

    param_row(SettingsRow::RESUME, "RESUME", v.autosaveResumeAuto ? "AUTO" : "ASK");

    param_row(SettingsRow::TRACE, "TRACE", on_off(v.traceEnabled));

    // FOLDER = REMEMBER / REFRESH, placed by its own offset.
    param_row(SettingsRow::FOLDER, "FOLDER", v.rememberFolder ? "REMEMBER" : "REFRESH");
}

// ─── Cursor ──────────────────────────────────────────────────────────────────────────────────────

CursorContext SettingsModule::cursor_context(const SettingsState& s) const {
    const SettingsValues& v = s.values;

    if (s.cursorColumn == 0) return cc::read_only();

    const SettingsRow row = static_cast<SettingsRow>(s.cursorRow);
    if (!settings_row_visible(row, s.caps)) return cc::none();

    switch (row) {
        case SettingsRow::LAYOUT:
            if (s.cursorColumn == 2) {
                // The skin column exists only while the layout is skinned.
                if (v.skinCount <= 0) return cc::read_only();
                return cc::enum_cycle(v.skinIndex, v.skinCount);
            }
            return cc::enum_cycle(v.layoutIndex, v.layoutCount);

        case SettingsRow::SCALING:
            return cc::enum_cycle(v.scaling, 3);

        case SettingsRow::SCREEN:
            return cc::toggle_binary(v.wideScreen);

        case SettingsRow::TOUCH_BTNS:
            return cc::enum_cycle(v.touchButtons, 3);

        case SettingsRow::OVERLAY:
            if (s.cursorColumn == 1) return cc::enum_cycle(v.overlayIndex, v.overlayCount);
            return cc::hex_byte(v.overlayStrength, 0, 255);

        case SettingsRow::BTN_SOUND:
            if (s.cursorColumn == 1) return cc::toggle_binary(v.buttonSoundEnabled);
            return cc::hex_byte(v.buttonSoundVolume, 0, 255);

        case SettingsRow::BTN_VIBRO:
            if (s.cursorColumn == 1) return cc::toggle_binary(v.buttonVibroEnabled);
            return cc::toggle_binary(v.vibroPower >= 128);  // LO / HI, not a 0..255 knob

        case SettingsRow::METRONOME:
            if (s.cursorColumn == 1) return cc::toggle_binary(v.metronomeEnabled);
            return cc::hex_byte(v.metronomeVolume, 0, 255);

        case SettingsRow::ABXY:       return cc::enum_cycle(v.abxyIndex, 3);
        case SettingsRow::AUDIO_OUT:  return cc::enum_cycle(v.audioOutIndex, v.audioOutCount);
        case SettingsRow::KB_INSERT:  return cc::toggle_binary(v.insertBefore);
        case SettingsRow::CURSOR:     return cc::toggle_binary(v.cursorRemember);
        case SettingsRow::NOTE_PREV:  return cc::toggle_binary(v.notePreviewEnabled);
        case SettingsRow::FOLDER:     return cc::toggle_binary(v.rememberFolder);
        case SettingsRow::NAV:        return cc::toggle_binary(v.navSongRelative);

        case SettingsRow::VISUALIZER:
            return cc::enum_cycle(static_cast<int>(s.theme.visualizerType),
                                  static_cast<int>(visualizer_names().size()));

        case SettingsRow::HELP:       return cc::enum_cycle(v.helpMode, 3);
        case SettingsRow::INTERP_DEF: return cc::enum_cycle(v.interpDefault, INTERP_MODE_COUNT);
        case SettingsRow::INTERP_LIM: return cc::enum_cycle(v.interpLimit, INTERP_MODE_COUNT);
        case SettingsRow::KEY_BAR:    return cc::toggle_binary(v.keyBar);
        case SettingsRow::MOTION:     return cc::enum_cycle(v.motion, 3);

        // A opens the theme editor.
        case SettingsRow::APPEARANCE: return cc::read_only();
        case SettingsRow::THEME:      return cc::read_only();
        case SettingsRow::EXTRA_SYNTHS: return cc::read_only();
        // A triggers SAVE or CLEAR.
        case SettingsRow::TEMPLATE:   return cc::read_only();
        case SettingsRow::LATENCY:    return cc::read_only();   // shown, never edited

        case SettingsRow::RESUME:     return cc::toggle_binary(v.autosaveResumeAuto);

        case SettingsRow::TRACE:      return cc::toggle_binary(v.traceEnabled);
    }
    return cc::none();
}

// ─── Input ───────────────────────────────────────────────────────────────────────────────────────

SettingsInputResult SettingsModule::handle_input(SettingsValues& v, Theme& theme,
                                                 const PlatformCaps& caps,
                                                 int cursor_row, int cursor_column,
                                                 const InputAction& action) const {
    const SettingsRow row = static_cast<SettingsRow>(cursor_row);
    if (!settings_row_visible(row, caps)) return SettingsInputResult{false};
    const SettingsInputResult done{action.type != ActionType::NONE};
    if (action.type != ActionType::SET_VALUE) return done;

    const int  value = action.value;
    const bool on    = value > 0;
    // An index the cycle could not produce falls back to the first (OFF, AUTO, …).
    const auto index_in = [value](int count) { return (value >= 0 && value < count) ? value : 0; };

    switch (row) {
        case SettingsRow::LAYOUT:
            if (cursor_column != 2)  v.layoutIndex = index_in(v.layoutCount);
            else if (v.skinCount > 0) v.skinIndex  = clamp(value, 0, v.skinCount - 1);
            break;

        case SettingsRow::OVERLAY:
            if (cursor_column == 1)      v.overlayIndex    = index_in(v.overlayCount);
            else if (cursor_column == 2) v.overlayStrength = clamp(value, 0, 255);
            break;

        case SettingsRow::BTN_SOUND:
            if (cursor_column == 1)      v.buttonSoundEnabled = on;
            else if (cursor_column == 2) v.buttonSoundVolume  = clamp(value, 0, 255);
            break;

        case SettingsRow::BTN_VIBRO:
            if (cursor_column == 1)      v.buttonVibroEnabled = on;
            // Store 64 (EFFECT_TICK) or 255 (EFFECT_CLICK).
            else if (cursor_column == 2) v.vibroPower         = on ? 255 : 64;
            break;

        case SettingsRow::METRONOME:
            if (cursor_column == 1)      v.metronomeEnabled = on;
            else if (cursor_column == 2) v.metronomeVolume  = clamp(value, 0, 255);
            break;

        case SettingsRow::ABXY: v.abxyIndex = index_in(3); break;
        case SettingsRow::SCALING: v.scaling = index_in(3); break;
        case SettingsRow::TOUCH_BTNS: v.touchButtons = index_in(3); break;
        // The shell opens the output and writes the NAME once it plays.
        case SettingsRow::AUDIO_OUT: v.audioOutIndex = index_in(v.audioOutCount); break;

        case SettingsRow::KB_INSERT: v.insertBefore       = on; break;
        case SettingsRow::SCREEN:    v.wideScreen         = on; break;
        case SettingsRow::CURSOR:    v.cursorRemember     = on; break;
        case SettingsRow::NOTE_PREV: v.notePreviewEnabled = on; break;
        case SettingsRow::KEY_BAR:   v.keyBar             = on; break;
        case SettingsRow::FOLDER:    v.rememberFolder     = on; break;
        case SettingsRow::NAV:       v.navSongRelative    = on; break;
        case SettingsRow::RESUME:    v.autosaveResumeAuto = on; break;
        case SettingsRow::TRACE:     v.traceEnabled       = on; break;

        case SettingsRow::VISUALIZER:
            theme.visualizerType =
                static_cast<VisualizerType>(index_in(static_cast<int>(visualizer_names().size())));
            break;

        case SettingsRow::MOTION: v.motion = clamp(value, 0, 2); break;
        case SettingsRow::HELP: v.helpMode = clamp(value, 0, 2); break;
        case SettingsRow::INTERP_DEF: v.interpDefault = clamp(value, 0, INTERP_MODE_COUNT - 1); break;
        case SettingsRow::INTERP_LIM: v.interpLimit   = clamp(value, 0, INTERP_MODE_COUNT - 1); break;

        // A-only rows: the dispatcher's.
        case SettingsRow::APPEARANCE:
        case SettingsRow::THEME:
        case SettingsRow::EXTRA_SYNTHS:
        case SettingsRow::TEMPLATE:
        case SettingsRow::LATENCY:   // read-only
            break;
    }
    return done;
}

}  // namespace pt::ui
