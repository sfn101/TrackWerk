#pragma once

// The browser's TRASH entry: what was deleted, RESTORE / DELETE FOREVER, and EMPTY TRASH.

#include <string>
#include <vector>

#include "ui/canvas.h"
#include "ui/theme.h"
#include "ui/trash.h"

namespace pt::ui {

struct TrashBoxState {
    static constexpr int RESTORE = 0, FOREVER = 1, CANCEL = 2;
    enum class Ask { NONE, ITEM, EMPTY };

    bool isOpen = false;
    std::vector<TrashItem> items;
    int  cursor = 0;
    Ask  ask    = Ask::NONE;
    int  choice = CANCEL;
    bool emptyOnly = false;   // SELECT+B on the browser's entry: B leaves, not back to the list
    std::string message;
};

std::string trash_day(int64_t when);

void draw_trash_box(Canvas& c, const TrashBoxState& s, const Theme& t);

}  // namespace pt::ui
