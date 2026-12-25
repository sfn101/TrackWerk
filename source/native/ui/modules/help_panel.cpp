#include "ui/modules/help_panel.h"

#include "ui/helpers.h"
#include "ui/style.h"
#include <vector>
#include <sstream>

#include <array>
#include <string>

namespace pt::ui {

void HelpPanelModule::draw(Canvas& c, HelpTopic topic, const Theme& t) const {
    const Canvas::OriginScope inMiddle(c, wide_dx());   // a 640-wide dialog, in the middle
    const auto& entry = help_entry(topic);
    std::array<const char*, 5> actions{};
    int count = 0;
    for (const char* key : entry.keys) {
        if (!key || !*key || help_key_is_heading(key)) continue;   // the full help's group headings
        actions[count++] = key;
        if (count == static_cast<int>(actions.size())) break;
    }
    if (!count) {
        if (*entry.line2) actions[count++] = entry.line2;
        if (*entry.line3) actions[count++] = entry.line3;
    }

    const auto titleLength = help_title_length(entry.line1);
    const std::string title(entry.line1, titleLength);
    const char* description = entry.line1 + titleLength;
    if (*description == ':') ++description;
    while (*description == ' ') ++description;

    // LABEL size, wrapped: nothing of an entry is cut.
    constexpr int width = 620, cols = (width - 2 * (SIDE_SPACER + 1)) / style::LABEL_CHAR_W;
    struct Line { std::string text; Argb ink; };
    std::vector<Line> lines;
    const auto add = [&](const char* text, Argb ink) {
        std::istringstream words(text);
        std::string word, line;
        while (words >> word) {
            if (!line.empty() && Canvas::glyph_count(line) + 1 + Canvas::glyph_count(word) > cols) {
                lines.push_back({line, ink});
                line = "  ";
            } else if (!line.empty()) line += ' ';
            line += word;
        }
        if (!line.empty()) lines.push_back({line, ink});
    };
    add(description, t.textParam);
    for (int i = 0; i < count; ++i) add(actions[i], t.textValue);

    const int height = style::dialog_h(static_cast<int>(lines.size()) + 1);
    const int x = (DESIGN_W_4_3 - width) / 2, y = (DESIGN_H - height) / 2, left = style::dialog_x(x);
    c.reset_clip();
    draw_modal_backdrop(c);
    style::dialog(c, x, y, width, height, title, t);
    int row = 0;
    for (const Line& line : lines) style::label(c, line.text, left, style::dialog_row(y, row++), line.ink);
    const int footer = style::dialog_row(y, row) + 5;
    style::key_hint(c, style::key_hint(c, left, footer, "A", "DETAILS", t), footer, "B/SELECT", "BACK", t);
}

} // namespace pt::ui
