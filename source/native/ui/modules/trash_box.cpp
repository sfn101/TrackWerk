#include "ui/modules/trash_box.h"

#include <algorithm>
#include <ctime>

#include "ui/helpers.h"

namespace pt::ui {
namespace {

std::string day_of(int64_t when) {
    const std::time_t t = static_cast<std::time_t>(when);
    const std::tm* tm = std::localtime(&t);
    char out[16] = "?";
    if (tm) std::strftime(out, sizeof(out), "%m-%d-%y", tm);
    return out;
}

}  // namespace

void draw_trash_box(Canvas& c, const TrashBoxState& s, const Theme& t) {
    if (!s.isOpen) return;
    constexpr int ROWS = 12, BOX_W = 620, PAD = 10, SMALL = 2;
    constexpr int BOX_H = (ROWS + 4) * ROW_HEIGHT + 2 * PAD;
    const int x = (DESIGN_W - BOX_W) / 2, y = (DESIGN_H - BOX_H) / 2;

    c.reset_clip();
    draw_modal_backdrop(c);
    draw_modal_box(c, x, y, BOX_W, BOX_H, t);

    int files = 0;
    int64_t bytes = 0;
    for (const TrashItem& i : s.items) { files += i.files; bytes += i.size; }
    const int titleY = y + PAD + TEXT_PADDING;
    c.draw_text("TRASH", x + PAD, titleY, t.textTitle, CHAR_SPACING, FONT_SCALE);
    const std::string total = std::to_string(files) + " FILES, " + size_label(bytes);
    c.draw_text(total, x + BOX_W - PAD - Canvas::text_width(total, CHAR_SPACING, FONT_SCALE), titleY, t.textEmpty,
                CHAR_SPACING, FONT_SCALE);

    const int listY = y + PAD + ROW_HEIGHT + 8;
    const int count = static_cast<int>(s.items.size());
    const int first = std::clamp(s.cursor - ROWS / 2, 0, std::max(0, count - ROWS));
    for (int i = 0; i < ROWS && first + i < count; ++i) {
        const TrashItem& item = s.items[static_cast<size_t>(first + i)];
        const int rowY = listY + i * ROW_HEIGHT + TEXT_PADDING;
        const bool cursor = s.cursor == first + i;
        if (cursor) c.mark_cursor(x + PAD, rowY - TEXT_PADDING, BOX_W - 2 * PAD, ROW_HEIGHT);
        const std::string name = item.rel.substr(item.rel.find_last_of('/') + 1);
        draw_cursor_cell(c, Canvas::clip_text(name, 24), x + PAD + CHAR_W, rowY, cursor, t.textValue, t);
        const std::string date = day_of(item.when);
        c.draw_text(date, x + BOX_W - PAD - Canvas::text_width(date, CHAR_SPACING, SMALL), rowY + 3, t.textParam,
                    CHAR_SPACING, SMALL);
    }

    const int footY = listY + ROWS * ROW_HEIGHT + 8;
    if (!s.message.empty()) c.draw_text(Canvas::clip_text(s.message, 48), x + PAD, footY, t.textValue, CHAR_SPACING, SMALL);
    else if (s.cursor < count) c.draw_text(Canvas::clip_text(s.items[static_cast<size_t>(s.cursor)].rel, 48), x + PAD, footY,
                                           t.textParam, CHAR_SPACING, SMALL);
    const int askY = footY + ROW_HEIGHT;
    if (s.ask == TrashBoxState::Ask::ITEM) {
        int at = x + PAD + CHAR_W, i = 0;
        for (const char* a : {"RESTORE", "DELETE FOREVER", "CANCEL"}) {
            draw_cursor_cell(c, a, at, askY, s.choice == i++, t.textValue, t);
            at += Canvas::text_width(a, CHAR_SPACING, FONT_SCALE) + 24;
        }
    } else if (s.ask == TrashBoxState::Ask::EMPTY) {
        const std::string q = "EMPTY TRASH? " + total;
        c.draw_text(q, x + PAD, askY, t.textTitle, CHAR_SPACING, SMALL);
        c.draw_text("A=YES  B=NO", x + PAD, askY + ROW_HEIGHT, t.textValue, CHAR_SPACING, SMALL);
    } else {
        c.draw_text("A OPTIONS   SELECT+B EMPTY   B CLOSE", x + PAD, askY, t.textParam, CHAR_SPACING, SMALL);
    }
}

}  // namespace pt::ui
