// The TRASH list takes every button while it is open.

#include <algorithm>
#include <ctime>

#include "ui/dispatch/dispatch_common.h"
#include "ui/project_actions.h"
#include "ui/file_cleanup.h"
#include "ui/loop_render.h"
#include "ui/trash.h"

namespace pt::ui {

void InputDispatcher::open_trash(bool empty) {
    TrashBoxState& b = s_.trashBox;
    b = {};
    b.items = list_trash(fs_);
    if (b.items.empty()) return;
    b.isOpen    = true;
    b.emptyOnly = empty;
    if (empty) b.ask = TrashBoxState::Ask::EMPTY;
}

void InputDispatcher::close_trash() {
    s_.trashBox = {};
    refresh_browser();
}

GestureResult InputDispatcher::trash_layer(Gesture g) {
    TrashBoxState& b = s_.trashBox;
    const int last = static_cast<int>(b.items.size()) - 1;
    const auto reload = [&] {
        b.items  = list_trash(fs_);
        b.ask    = TrashBoxState::Ask::NONE;
        b.cursor = std::clamp(b.cursor, 0, std::max(0, static_cast<int>(b.items.size()) - 1));
    };
    switch (b.ask) {
        case TrashBoxState::Ask::EMPTY:
            if (g == Gesture::A) {
                for (const TrashItem& item : b.items) delete_trash_item(fs_, item);
                close_trash();
                set_status(s_.fileBrowser, "TRASH EMPTIED", true);
            } else if (g == Gesture::B) {
                if (b.emptyOnly) close_trash(); else b.ask = TrashBoxState::Ask::NONE;
            }
            break;
        case TrashBoxState::Ask::ITEM:
            if (g == Gesture::DPAD_LEFT)  b.choice = std::max(b.choice - 1, TrashBoxState::RESTORE);
            if (g == Gesture::DPAD_RIGHT) b.choice = std::min(b.choice + 1, TrashBoxState::CANCEL);
            if (g == Gesture::B) b.ask = TrashBoxState::Ask::NONE;
            if (g == Gesture::A && b.cursor <= last) {
                const TrashItem item = b.items[static_cast<size_t>(b.cursor)];
                if (b.choice == TrashBoxState::RESTORE) {
                    const std::string to = restore_trash(fs_, item);
                    b.message = to.empty() ? "RESTORE FAILED"
                                           : "RESTORED: " + to.substr(to.find_last_of("/\\") + 1);
                } else if (b.choice == TrashBoxState::FOREVER) {
                    b.message = delete_trash_item(fs_, item) ? "DELETED FOREVER" : "DELETE FAILED";
                }
                reload();
                if (b.items.empty()) {
                    const std::string said = b.message;
                    close_trash();
                    set_status(s_.fileBrowser, said, true);
                }
            }
            break;
        case TrashBoxState::Ask::NONE:
            if (g == Gesture::DPAD_UP)    b.cursor = std::max(0, b.cursor - 1);
            if (g == Gesture::DPAD_DOWN)  b.cursor = std::min(last, b.cursor + 1);
            if (g == Gesture::DPAD_LEFT)  b.cursor = std::max(0, b.cursor - 12);
            if (g == Gesture::DPAD_RIGHT) b.cursor = std::min(last, b.cursor + 12);
            if (g == Gesture::A) { b.ask = TrashBoxState::Ask::ITEM; b.choice = TrashBoxState::CANCEL; b.message.clear(); }
            if (g == Gesture::SELECT_B) { b.ask = TrashBoxState::Ask::EMPTY; b.message.clear(); }
            if (g == Gesture::B) close_trash();
            break;
    }
    return GestureResult::TAKEN;
}

void InputDispatcher::purge_old_trash() {
    const int gone = purge_trash(fs_, static_cast<int64_t>(std::time(nullptr)));
    if (gone > 0) set_status(s_, "TRASH: " + std::to_string(gone) + " OLD FILES REMOVED", true);
}

// PROJECT > COMPACT > FILE: the scan, then the question.
void InputDispatcher::clean_files() {
    s_.isRendering    = true;
    s_.renderProgress = 0.0f;
    set_status(s_, "LOOKING FOR UNUSED FILES...", true);
    paint_progress();
    const CleanupScan scan = scan_unused_files(
        fs_, host_.project(), s_.projectPath, {s_.capture.path, s_.resampleView.path}, [this](float p) {
            s_.renderProgress = p;
            paint_progress();
        });
    s_.isRendering    = false;
    s_.renderProgress = 0.0f;

    if (!scan.failed.empty()) set_status(s_, "CAN'T READ " + scan.failed + " - NOTHING CLEANED", false);
    else if (scan.unused.empty()) set_status(s_, "NO UNUSED FILES", true);
    else {
        set_status(s_, "A: MOVE TO TRASH", true);
        s_.unusedFiles = scan.unused;
        s_.confirm.open(ConfirmDialogState::Kind::CLEAN_FILES);
        s_.confirm.details = {"UNUSED: " + std::to_string(scan.unused.size()) + " FILES, " + size_label(scan.bytes)};
    }
}

void InputDispatcher::trash_unused_files() {
    const int64_t now = static_cast<int64_t>(std::time(nullptr));
    int moved = 0, failed = 0;
    for (const std::string& path : s_.unusedFiles)
        if (move_to_trash(fs_, path, now)) ++moved; else ++failed;
    s_.unusedFiles.clear();
    set_status(s_, std::to_string(moved) + " FILES TO TRASH" +
                       (failed ? ", FAILED " + std::to_string(failed) : ""), failed == 0);
}

// Studio > RECORD > LOOP RENDER: export_song's shape, then the loop into the first free slot.
void InputDispatcher::render_studio_loop() {
    if (s_.isRendering) return;
    host_.stop();
    if (render_.suspend_audio) render_.suspend_audio(true);
    s_.isRendering    = true;
    s_.renderProgress = 0.0f;
    s_.studioMessage  = "Rendering loop...";
    paint_progress();

    // A marked SONG selection gives the rows; without one, the cursor's row to its section's end.
    int start = s_.currentScreen == ScreenType::SONG ? s_.cursorRow : s_.songCursorRow;
    int end   = -1;
    if (s_.currentScreen == ScreenType::SONG && s_.selection_mode()) {
        const SelectionBounds b = s_.selection.bounds();
        start = b.topLeftRow;
        end   = b.bottomRightRow;
    }
    const LoopRender r = render_loop(host_, fs_, start, end, s_.loopBars, [this](float p) {
        s_.renderProgress = p;
        paint_progress();
    });
    s_.isRendering    = false;
    s_.renderProgress = 0.0f;
    if (render_.suspend_audio) render_.suspend_audio(false);

    if (r.path.empty()) { s_.studioMessage = r.message; return; }
    const int slot = create_resampled_instrument(host_, r.path);
    if (slot < 0) { s_.studioMessage = "LOOP SAVED - NO FREE SLOT"; return; }
    songcore::Instrument& ins = host_.edit_project().instruments[static_cast<size_t>(slot)];
    ins.loopMode = "fwd";
    ins.name     = adopted_name(path_stem(r.path));
    host_.push_instrument(slot);
    mark_modified();
    s_.studioMessage = "LOOP " + std::to_string(s_.loopBars) + " BARS -> INST " + songcore::hex2(slot);
}

}  // namespace pt::ui
