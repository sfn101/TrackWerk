#include "ui/modules/confirm_dialog.h"
#include "ui/modules/qwerty_keyboard.h"   // SAVE_OVERWRITE names the save by its QwertyContext

#include "ui/helpers.h"

#include <algorithm>

namespace pt::ui {

namespace {

// The fill; the border grows outward from it (helpers.h).
constexpr int BOX_W = 260;
constexpr int BOX_H = 55;
constexpr int BOX_X = (DESIGN_W_4_3 - BOX_W) / 2;
constexpr int BOX_Y = (DESIGN_H - BOX_H) / 2;

// A bigger font than the editors.
constexpr int DLG_FONT_SCALE   = 3;
constexpr int DLG_CHAR_SPACING = 2;

// Two lines a fixed distance apart, the pair centred.
constexpr int DLG_LINE_PITCH = 22;
constexpr int DLG_GLYPH_H    = 5 * DLG_FONT_SCALE;
constexpr int DLG_CONTENT_H  = DLG_LINE_PITCH + DLG_GLYPH_H;
constexpr int DLG_TITLE_Y    = (BOX_H - DLG_CONTENT_H) / 2;
constexpr int DLG_INSTR_Y    = DLG_TITLE_Y + DLG_LINE_PITCH;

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
    const std::string instruction = "A=YES  B=NO";

    const int titleW = Canvas::text_width(title, DLG_CHAR_SPACING, DLG_FONT_SCALE);
    const int instrW = Canvas::text_width(instruction, DLG_CHAR_SPACING, DLG_FONT_SCALE);
    // Widened for a long question, as draw_choice_box does; the short ones keep the old box.
    const int boxW = std::max(BOX_W, titleW + 48);
    const int boxX = (DESIGN_W_4_3 - boxW) / 2;

    draw_modal_box(c, boxX, BOX_Y, boxW, BOX_H, t);

    c.draw_text(title, boxX + (boxW - titleW) / 2, BOX_Y + DLG_TITLE_Y, t.textTitle,
                DLG_CHAR_SPACING, DLG_FONT_SCALE);
    // ⚠️ The YES line takes TXT VALUE, the one ink role bright in every palette.
    c.draw_text(instruction, boxX + (boxW - instrW) / 2, BOX_Y + DLG_INSTR_Y, t.textValue,
                DLG_CHAR_SPACING, DLG_FONT_SCALE);
}

namespace {

// The question, and its answers as cursor cells in place of "A=YES  B=NO". As wide as its text needs.
void draw_choice_box(Canvas& c, const std::string& question,
                     std::initializer_list<const char*> answers, int chosen, const Theme& t) {
    const Canvas::OriginScope inMiddle(c, wide_dx());   // a 640-wide dialog, in the middle
    constexpr int GAP = 24;   // between answers
    constexpr int PAD = 24;   // either side of the widest line

    const auto width_of = [](const std::string& s) {
        return Canvas::text_width(s, DLG_CHAR_SPACING, DLG_FONT_SCALE);
    };

    int width = -GAP;
    for (const char* a : answers) width += width_of(a) + GAP;

    const int boxW = std::max(BOX_W, std::max(width_of(question), width) + 2 * PAD);
    const int boxX = (DESIGN_W_4_3 - boxW) / 2;
    draw_modal_box(c, boxX, BOX_Y, boxW, BOX_H, t);

    c.draw_text(question, boxX + (boxW - width_of(question)) / 2, BOX_Y + DLG_TITLE_Y, t.textTitle,
                DLG_CHAR_SPACING, DLG_FONT_SCALE);

    int x = boxX + (boxW - width) / 2;
    int i = 0;
    for (const char* a : answers) {
        draw_cursor_cell(c, a, x, BOX_Y + DLG_INSTR_Y, i == chosen, t.textValue, t);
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
        c.fill_rect(18,70,604,340,t.background);c.stroke_rect(18,70,604,340,t.textTitle);
        for(size_t i=0;i<s.details.size()&&i<10;++i)c.draw_text(Canvas::clip_text(s.details[i],52),30,90+static_cast<int>(i)*31,i==0?t.textTitle:t.textValue,1,2);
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
