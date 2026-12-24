#include "ui/modules/extra_synths.h"

#include <algorithm>
#include <string>

#include "studio/synth.h"
#include "studio/synth_groups.h"
#include "ui/helpers.h"

namespace pt::ui {

const std::vector<int>& extra_synth_models() {
    static const std::vector<int> models = [] {
        std::vector<int> out;
        for (int m = 0; m < 256; ++m)
            if (studio::synth_is_extra(m)) out.push_back(m);
        return out;
    }();
    return models;
}

void draw_extra_synths(Canvas& c, const ExtraSynthsState& s, const std::vector<int>& added, const Theme& t) {
    if (!s.isOpen) return;
    const std::vector<int>& models = extra_synth_models();
    constexpr int ROWS = 12, BOX_W = 620, PAD = 10, SMALL = 2;
    constexpr int BOX_H = (ROWS + 5) * ROW_HEIGHT + 2 * PAD;
    const int x = (DESIGN_W - BOX_W) / 2, y = (DESIGN_H - BOX_H) / 2;

    c.reset_clip();
    draw_modal_backdrop(c);
    draw_modal_box(c, x, y, BOX_W, BOX_H, t);

    const int titleY = y + PAD + TEXT_PADDING;
    c.draw_text("EXTRA SYNTHS", x + PAD, titleY, t.textTitle, CHAR_SPACING, FONT_SCALE);
    const std::string count = std::to_string(s.cursor + 1) + " / " + std::to_string(models.size());
    c.draw_text(count, x + BOX_W - PAD - Canvas::text_width(count, CHAR_SPACING, FONT_SCALE), titleY, t.textEmpty,
                CHAR_SPACING, FONT_SCALE);

    const int listY = y + PAD + ROW_HEIGHT + 8;
    const int first = std::clamp(s.cursor - ROWS / 2, 0, std::max(0, static_cast<int>(models.size()) - ROWS));
    for (int i = 0; i < ROWS && first + i < static_cast<int>(models.size()); ++i) {
        const int index = first + i, model = models[static_cast<size_t>(index)];
        const int rowY = listY + i * ROW_HEIGHT + TEXT_PADDING;
        const bool cursor = s.cursor == index;
        if (cursor) c.mark_cursor(x + PAD, rowY - TEXT_PADDING, BOX_W - 2 * PAD, ROW_HEIGHT);
        draw_cursor_cell(c, Canvas::clip_text(studio::model_name(model), 18), x + PAD + CHAR_W, rowY, cursor,
                         t.textValue, t);
        c.draw_text(studio::synth_group_name(studio::synth_group(model)), x + 340, rowY + 3, t.textParam, CHAR_SPACING,
                    SMALL);
        if (std::find(added.begin(), added.end(), model) != added.end())
            c.draw_text("ADDED", x + BOX_W - PAD - Canvas::text_width("ADDED", CHAR_SPACING, FONT_SCALE), rowY,
                        t.textValue, CHAR_SPACING, FONT_SCALE);
    }

    // The row under the cursor: what it is, and its CPU tier where the picker shows one.
    const int model = models[static_cast<size_t>(std::clamp(s.cursor, 0, static_cast<int>(models.size()) - 1))];
    const int footY = listY + ROWS * ROW_HEIGHT + 8;
    const studio::SynthGroupEntry* entry = studio::synth_group_entry(model);
    c.draw_text(entry ? entry->label : "", x + PAD, footY, t.textValue, CHAR_SPACING, SMALL);
    std::string state = std::find(added.begin(), added.end(), model) != added.end() ? "ADDED" : "NOT ADDED";
    if (const studio::MultiEngineItem* item = studio::multi_engine_item(model))
        state += std::string("   CPU ") + studio::engine_cpu_name(item->cpu);
    c.draw_text(state, x + PAD, footY + ROW_HEIGHT, t.textParam, CHAR_SPACING, SMALL);
    c.draw_text("A ADD / REMOVE   B CLOSE", x + PAD, footY + 2 * ROW_HEIGHT + 4, t.textParam, CHAR_SPACING, SMALL);
}

}  // namespace pt::ui
