#include "ui/modules/confirm_dialog.h"
#include "ui/modules/qwerty_keyboard.h"   // SAVE_OVERWRITE names the save by its QwertyContext

#include "ui/helpers.h"
#include "ui/style.h"

#include <algorithm>

namespace pt::ui {

namespace {

// The fill; the border grows outward from it (helpers.h).
constexpr int BOX_W = 260;
constexpr int BOX_H = style::dialog_h(2);
constexpr int BOX_Y = (DESIGN_H - BOX_H) / 2;

// The box of every question: the question on the first row, the answers on the second. Returns the text's x.
int question_box(Canvas& c, const std::string& question, int answersW, const Theme& t) {
    const int w = std::max({BOX_W, Canvas::text_width(question, CHAR_SPACING, FONT_SCALE) + 2 * SIDE_SPACER + 2,
                            answersW + 2 * SIDE_SPACER + 2});
    const int x = (DESIGN_W_4_3 - w) / 2;
    style::dialog(c, x, BOX_Y, w, BOX_H, "CONFIRM", t);
    style::value(c, question, style::dialog_x(x), style::dialog_row(BOX_Y, 0), t.textValue);
    return style::dialog_x(x);
}

}  // namespace

std::string confirm_dialog_title(ConfirmDialogState::Kind kind, int arg) {
    switch (kind) {
        case ConfirmDialogState::Kind::M8_IMPORT: return "M8 IMPORT";
        case ConfirmDialogState::Kind::CLEAN_SEQ:   return "CLEAN SEQ?";
        case ConfirmDialogState::Kind::CLEAN_INST:  return "CLEAN INST?";
        case ConfirmDialogState::Kind::CLEAN_FILES: return "TRASH UNUSED FILES?";
        case ConfirmDialogState::Kind::MERGE_DUPS:
            return "MERGE: " + std::to_string(arg >> 16) + " PHRASES, " + std::to_string(arg & 0xFFFF) + " CHAINS";
        case ConfirmDialogState::Kind::NEW_PROJECT: return "NEW PROJECT?";
        case ConfirmDialogState::Kind::LOAD_PROJECT: return "LOAD PROJECT?";
        case ConfirmDialogState::Kind::CHANGE_TYPE: return "CHANGE TYPE?";
        case ConfirmDialogState::Kind::EXIT:        return "EXIT?";
        case ConfirmDialogState::Kind::RECOVER:     return "RECOVER WORK?";
        case ConfirmDialogState::Kind::COLLECT_EXISTS: return "ALREADY IN SONGS";
        case ConfirmDialogState::Kind::SAVE_EXISTS:    return "NAME ALREADY SAVED";
        case ConfirmDialogState::Kind::COLLECT_AS:     return "COLLECT AS";
        case ConfirmDialogState::Kind::ZIP_EXISTS:     return "ZIP ALREADY IN SONGS";
        case ConfirmDialogState::Kind::BUNDLE_SAVE_EXISTS: return "ALREADY IN SONGS";
        case ConfirmDialogState::Kind::FIRST_BEAT:  return "DISCARD WORK?";
        case ConfirmDialogState::Kind::SAVE_OVERWRITE:
            switch (static_cast<QwertyContext>(arg)) {
                case QwertyContext::INSTRUMENT_SAVE: return "INSTRUMENT EXISTS - OVERWRITE?";
                case QwertyContext::THEME_SAVE:      return "THEME EXISTS - OVERWRITE?";
                case QwertyContext::SCALE_SAVE:      return "SCALE EXISTS - OVERWRITE?";
                case QwertyContext::GROOVE_SAVE:     return "GROOVE EXISTS - OVERWRITE?";
                case QwertyContext::CHORD_SAVE:      return "CHORD EXISTS - OVERWRITE?";
                case QwertyContext::REVERB_SAVE:     return "REVERB EXISTS - OVERWRITE?";
                case QwertyContext::DELAY_SAVE:      return "DELAY EXISTS - OVERWRITE?";
                default:                             return "SONG EXISTS - OVERWRITE?";
            }
        case ConfirmDialogState::Kind::NEED_POLY:      return "NEEDS POLY VOICES. SWITCH?";
        case ConfirmDialogState::Kind::REPAIR_SONG:    return "FILE DAMAGED - REPAIR?";
        case ConfirmDialogState::Kind::NONE:        break;
    }
    return "";
}

void draw_confirm_box(Canvas& c, const std::string& title, const Theme& t) {
    const Canvas::OriginScope inMiddle(c, wide_dx());   // a 640-wide dialog, in the middle
    const int x = question_box(c, title, 0, t), y = style::dialog_row(BOX_Y, 1) + 5;
    style::key_hint(c, style::key_hint(c, x, y, "A", "YES", t), y, "B", "NO", t);
}

namespace {

// The question, and its answers as cursor cells in place of "A=YES  B=NO". As wide as its text needs.
void draw_choice_box(Canvas& c, const std::string& question,
                     std::initializer_list<const char*> answers, int chosen, const Theme& t) {
    const Canvas::OriginScope inMiddle(c, wide_dx());   // a 640-wide dialog, in the middle
    constexpr int GAP = 2 * CHAR_W;   // between answers
    const auto width_of = [](const std::string& s) { return Canvas::text_width(s, CHAR_SPACING, FONT_SCALE); };
    int width = -GAP;
    for (const char* a : answers) width += width_of(a) + GAP;
    int x = question_box(c, question, width, t);
    int i = 0;
    for (const char* a : answers) {
        draw_cursor_cell(c, a, x, style::dialog_row(BOX_Y, 1) + TEXT_PADDING, i == chosen, t.textValue, t);
        x += width_of(a) + GAP;
        ++i;
    }
}

}  // namespace

void draw_confirm_dialog(Canvas& c, const ConfirmDialogState& s, const Theme& t) {
    const Canvas::OriginScope inMiddle(c, wide_dx());   // a 640-wide dialog, in the middle
    if (!s.is_open()) return;
    draw_modal_backdrop(c);
    if(s.kind==ConfirmDialogState::Kind::M8_IMPORT){
        style::dialog(c, 18, 70, 604, 340, "M8 IMPORT", t);
        for (size_t i = 0; i < s.details.size() && i < 10; ++i)
            style::label(c, Canvas::clip_text(s.details[i], 52), style::dialog_x(18), 70 + style::TITLE_H + 12 + static_cast<int>(i) * 29,
                         i == 0 ? t.textTitle : t.textValue);
        return;
    }
    if (s.is_choice()) {
        if (s.kind == ConfirmDialogState::Kind::COLLECT_AS)
            draw_choice_box(c, confirm_dialog_title(s.kind), {"FOLDER", "ZIP", "CANCEL"}, s.arg, t);
        else
            draw_choice_box(c, confirm_dialog_title(s.kind), {"REPLACE", "NEW COPY", "CANCEL"}, s.arg, t);
    } else {
        draw_confirm_box(c, s.kind == ConfirmDialogState::Kind::CLEAN_FILES && !s.details.empty()
                                ? s.details[0] : confirm_dialog_title(s.kind, s.arg), t);
    }
}

}  // namespace pt::ui
