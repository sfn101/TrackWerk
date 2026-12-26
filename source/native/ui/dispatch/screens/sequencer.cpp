// SONG, CHAIN, PHRASE and TABLE: their buttons — A on an empty cell inserts, A,A inserts the next
// unused item, L+B+A clones, B+DPAD changes what is on screen — and the selection's clipboard they share.

#include "ui/dispatch/dispatch_common.h"

#include "songcore/traversal.h"
#include "ui/helpers.h"
#include "ui/song_pointer.h"

#include <algorithm>
#include <map>
#include <set>
#include <vector>

namespace pt::ui {

namespace {

/** A phrase nobody has written a note into. */
bool phrase_is_blank(const Phrase& p) {
    for (const songcore::PhraseStep& s : p.steps)
        if (!songcore::step_is_empty(s)) return false;
    return true;
}

/** A chain that references no phrase. */
bool chain_is_blank(const Chain& c) {
    for (const int ref : c.phraseRefs)
        if (ref != -1) return false;
    return true;
}

/** Search forward from `start`, wrapping once; −1 when the pool is full. Starting past the last edited
 *  item finds a free one near it. */
template <typename Pred>
int first_from_wrapping(int start, int count, Pred pred) {
    for (int i = start; i < count; ++i)
        if (pred(i)) return i;
    for (int i = 0; i < start && i < count; ++i)
        if (pred(i)) return i;
    return -1;
}

/** Phrase IDs any chain references — "used" even when blank (a silent spacer inside a pad chain). */
std::set<int> used_phrase_ids(const Project& p) {
    std::set<int> used;
    for (const Chain& c : p.chains)
        for (const int ref : c.phraseRefs)
            if (ref != -1) used.insert(ref);
    return used;
}

/** Chain IDs any song track references — same "used even if blank" reasoning. */
std::set<int> used_chain_ids(const Project& p) {
    std::set<int> used;
    for (const songcore::Track& t : p.tracks)
        for (const int ref : t.chainRefs)
            if (ref != -1) used.insert(ref);
    return used;
}

/** A FREE chain from `from` on, wrapping: blank and referenced nowhere — a blank one the song plays
 *  is somebody's, a chain typed but not filled yet. −1 when the pool is full. */
int first_free_chain(const Project& p, int from) {
    const std::set<int> used = used_chain_ids(p);
    return first_from_wrapping(from, 256, [&](int i) {
        return used.count(i) == 0 && chain_is_blank(p.chains[static_cast<size_t>(i)]);
    });
}

/** As `first_free_chain` for a phrase (a blank one can be a silent spacer in a pad chain). */
int first_free_phrase(const Project& p, int from) {
    const std::set<int> used = used_phrase_ids(p);
    return first_from_wrapping(from, 256, [&](int i) {
        return used.count(i) == 0 && phrase_is_blank(p.phrases[static_cast<size_t>(i)]);
    });
}

}  // namespace

// ─── The buttons ─────────────────────────────────────────────────────────────────────────────────

GestureResult InputDispatcher::song_screen(Gesture g) {
    switch (g) {
        case Gesture::A:
            if (open_sub_screen_at_cursor(/*peek=*/false)) return GestureResult::TAKEN;
            song_insert();
            return GestureResult::TAKEN;

        case Gesture::A_A:
            // ⚠️ RESAMPLE before the double-tap gate: under a selection the first A copied, not inserted.
            if (s_.selection.active) {
                open_qwerty(QwertyContext::RESAMPLE, resample_base_name(fs_), "SAMPLE NAME:", "",
                            /*max_length=*/20, /*clear_on_first_b=*/true);
                return GestureResult::TAKEN;
            }
            if (take_double_tap()) song_insert_next();
            return GestureResult::TAKEN;

        // B+LEFT/RIGHT toggles LIVE mode.
        case Gesture::B_LEFT:
        case Gesture::B_RIGHT:
            host_.set_live_mode(!host_.live_mode());
            return GestureResult::TAKEN;

        // Pages by 16 rows.
        case Gesture::B_UP:
            s_.cursorRow = std::max(0, s_.cursorRow - 16);
            scroll_song_to_row(s_, s_.cursorRow);
            return GestureResult::TAKEN;
        case Gesture::B_DOWN:
            s_.cursorRow = std::min(255, s_.cursorRow + 16);
            scroll_song_to_row(s_, s_.cursorRow);
            return GestureResult::TAKEN;

        case Gesture::L_B_A:
            song_clone_chain();
            return GestureResult::PASS;   // the body ends the selection

        // LIVE mode's three launches. Outside LIVE, START is the transport and the two chords do nothing.
        case Gesture::START:
            if (!live_song_gesture()) return GestureResult::PASS;
            live_launch_cell();
            return GestureResult::TAKEN;
        case Gesture::L_START:
            if (live_song_gesture()) live_launch_row();
            return GestureResult::TAKEN;
        case Gesture::R_START:
            if (live_song_gesture()) live_stop_track();
            return GestureResult::TAKEN;

        default:
            return grid_clipboard(g, &InputDispatcher::song_clip, /*pasteTarget=*/0);
    }
}

GestureResult InputDispatcher::chain_screen(Gesture g) {
    switch (g) {
        case Gesture::A:
            if (open_sub_screen_at_cursor(/*peek=*/false)) return GestureResult::TAKEN;
            chain_insert();
            return GestureResult::TAKEN;

        case Gesture::A_A:
            if (take_double_tap()) chain_insert_next();
            return GestureResult::TAKEN;

        // Under NAV = SONG, B+DPAD walks the song instead of the pool (ui/song_pointer.h).
        case Gesture::B_LEFT:
        case Gesture::B_RIGHT: {
            const int delta = (g == Gesture::B_LEFT) ? -1 : +1;
            if (song_relative_b_horizontal(delta)) return GestureResult::TAKEN;
            s_.currentChain    = step_wrapping(s_.currentChain, delta, 256);
            s_.lastEditedChain = s_.currentChain;
            return GestureResult::TAKEN;
        }
        // Under NAV = POOL, B+UP/DOWN jumps 16 chains, as on INSTRUMENT and TABLE.
        case Gesture::B_UP:
        case Gesture::B_DOWN:
            if (song_relative_b_vertical((g == Gesture::B_UP) ? -1 : +1)) return GestureResult::TAKEN;
            s_.currentChain    = page_clamping(s_.currentChain, (g == Gesture::B_UP) ? +1 : -1, 256);
            s_.lastEditedChain = s_.currentChain;
            return GestureResult::TAKEN;

        case Gesture::L_B_A:
            chain_clone_phrase();
            return GestureResult::PASS;   // the body ends the selection

        default:
            return grid_clipboard(g, &InputDispatcher::chain_clip, s_.currentChain);
    }
}

bool InputDispatcher::phrase_editor_context() const {
    return s_.currentScreen == ScreenType::PHRASE && s_.project && !s_.studioOpen && !top_layer();
}

bool InputDispatcher::on_strip_view(Button direction) {
    if (strip_view_screen(s_.currentScreen) && s_.project && !s_.studioOpen && !top_layer()) {
        s_.stripViews ^= 1u << static_cast<int>(s_.currentScreen);   // AUDIO and one view: either way is the other
        return true;
    }
    if (!phrase_editor_context()) return false;
    constexpr int modes = 3;
    const int delta = direction == Button::DPAD_RIGHT ? 1 : -1;
    s_.phraseOverview = static_cast<PhraseOverview>((static_cast<int>(s_.phraseOverview) + modes + delta) % modes);
    return true;
}

bool InputDispatcher::arm_phrase_rotation() {
    if (!phrase_editor_context()) return false;
    phraseRotation_ = {s_.currentPhrase, s_.projectVersion, s_.selection};
    return true;
}

void InputDispatcher::on_phrase_rotate(Button action) {
    const auto anchor = phraseRotation_;
    phraseRotation_.phraseId = -1;
    if (!phrase_editor_context() || anchor.phraseId != s_.currentPhrase || anchor.version != s_.projectVersion ||
        anchor.selection.active != s_.selection.active) return;
    if (s_.selection.active && (anchor.selection.start != s_.selection.start ||
                                anchor.selection.end != s_.selection.end)) return;
    const auto checkpoint = phrase_checkpoint();
    if (!checkpoint) return;

    auto& phrase = host_.edit_project().phrases[static_cast<size_t>(checkpoint->phraseId)];
    const int hop = songcore::phrase_certain_hop_row(phrase);
    int first = 0, last = hop < 0 ? songcore::PHRASE_ROWS - 1 : hop - 1;
    if (s_.selection.active) {
        const auto bounds = s_.selection.bounds();
        constexpr int noteColumn = 1;
        if (bounds.topLeftColumn > noteColumn || bounds.bottomRightColumn < noteColumn) {
            set_status(s_, "INCLUDE THE NOTE COLUMN", false);
            return;
        }
        first = std::max(first, bounds.topLeftRow);
        last = std::min(last, bounds.bottomRightRow);
    }
    if (last <= first) {
        set_status(s_, "NEED TWO ACTIVE NOTE ROWS", false);
        return;
    }

    // Wrap the complete note events. Effects, including HOP, stay on their
    // original rows, even when a note-off or an empty event moves past them.
    auto shifted = checkpoint->rows;
    const bool later = action == Button::A;
    std::rotate(shifted.begin() + first, shifted.begin() + (later ? last : first + 1),
                shifted.begin() + last + 1);
    bool changed = false;
    for (int row = first; row <= last; ++row) {
        auto& dest = phrase.steps[row];
        const auto& from = shifted[row];
        if (dest.note == from.note && dest.instrument == from.instrument && dest.volume == from.volume) continue;
        dest.note = from.note;
        dest.instrument = from.instrument;
        dest.volume = from.volume;
        changed = true;
    }
    if (!changed) {
        set_status(s_, "NOTES ALREADY MATCH", false);
        return;
    }
    hasInsertPos_ = insertHeld_ = fill_.live = false;
    mark_modified();
    record_phrase_edit(checkpoint);
    set_status(s_, std::string(later ? "NOTES +1 / ROWS " : "NOTES -1 / ROWS ") + hex1(first) + "-" + hex1(last), true);
}

std::optional<InputDispatcher::PhraseCheckpoint> InputDispatcher::phrase_checkpoint() const {
    if (s_.currentScreen != ScreenType::PHRASE || !s_.project || s_.currentPhrase < 0)
        return std::nullopt;
    const auto& phrases = host_.project().phrases;
    const auto id = static_cast<size_t>(s_.currentPhrase);
    if (id >= phrases.size() || phrases[id].id != s_.currentPhrase) return std::nullopt;
    const auto rows = PhraseEditHistory::snapshot(phrases[id]);
    if (!rows) return std::nullopt;
    return PhraseCheckpoint{s_.project, s_.currentPhrase, *rows};
}

void InputDispatcher::apply_harmony_phrase() {
    auto& harmony = s_.harmony;
    harmony.write = false;
    const auto checkpoint = phrase_checkpoint();
    if (!checkpoint || host_.is_playing()) {
        harmony.status = "Open Harmony from a stopped, empty Phrase.";
        return;
    }
    auto& phrase = host_.edit_project().phrases[checkpoint->phraseId];
    if (!harmony_fill_phrase(harmony, phrase)) {
        harmony.status = "This phrase contains edits. Choose an empty phrase.";
        return;
    }
    mark_modified();
    record_phrase_edit(checkpoint);
    harmony.status = "Phrase written. B returns to it; Select + Up undoes.";
}

void InputDispatcher::record_phrase_edit(const std::optional<PhraseCheckpoint>& checkpoint) {
    if (!checkpoint || checkpoint->project != s_.project) return;
    const auto& phrases = host_.project().phrases;
    const auto id = static_cast<size_t>(checkpoint->phraseId);
    if (id < phrases.size() && phrases[id].id == checkpoint->phraseId)
        phraseHistory_.record(checkpoint->rows, phrases[id]);
}

bool InputDispatcher::on_phrase_history_arrow(Button direction) {
    if (!phrase_editor_context()) return false;
    const int edge = direction == Button::DPAD_UP ? 0 : songcore::PHRASE_ROWS - 1;
    if (!s_.selection.active && s_.settings.navSongRelative && s_.cursorRow == edge)
        return false; // At this edge an arrow can change the chain row, not just the cursor.
    phraseArrow_.phraseId = s_.currentPhrase;
    phraseArrow_.version = s_.projectVersion;
    phraseArrow_.before = {s_.cursorRow, s_.cursorColumn};
    phraseArrow_.selection = s_.selection;
    if (direction == Button::DPAD_UP) on_dpad_up();
    else on_dpad_down();
    phraseArrow_.after = {s_.cursorRow, s_.cursorColumn};
    phraseArrow_.endAfter = s_.selection.end;
    return true;
}

bool InputDispatcher::sequence_history_context() const {
    return s_.project && !s_.studioOpen && !top_layer() &&
           (s_.currentScreen == ScreenType::SONG || s_.currentScreen == ScreenType::CHAIN ||
            s_.currentScreen == ScreenType::TABLE);
}

std::optional<SequenceHistory::Parts> InputDispatcher::sequence_checkpoint() const {
    if (!sequence_history_context()) return std::nullopt;
    return SequenceHistory::take(host_.project(), s_.currentScreen == ScreenType::TABLE ? s_.currentTable : -1);
}

void InputDispatcher::record_sequence_edit(const std::optional<SequenceHistory::Parts>& before) {
    if (before) seqHistory_.record(*before, host_.project());
}

bool InputDispatcher::on_phrase_history(Button direction, bool reclaimArrow) {
    // The sample editor: SELECT+UP is its UNDO, SELECT+DOWN its REDO.
    if (!reclaimArrow && s_.currentScreen == ScreenType::SAMPLE_EDITOR && !top_layer()) {
        if (direction == Button::DPAD_DOWN) sample_editor_redo();
        else sample_editor_undo();
        return true;
    }
    // SONG, CHAIN and TABLE: SELECT+UP undoes, SELECT+DOWN redoes, as on PHRASE.
    if (!reclaimArrow && sequence_history_context()) {
        const bool redo = direction == Button::DPAD_DOWN;
        const auto result = seqHistory_.apply(host_.edit_project(), redo);
        if (result == SequenceHistory::Result::DIVERGED)
            set_status(s_, "CHANGED ELSEWHERE / HISTORY CLEARED", false);
        else if (result == SequenceHistory::Result::EMPTY)
            set_status(s_, redo ? "NOTHING TO REDO HERE" : "NOTHING TO UNDO HERE", false);
        else {
            if (s_.currentScreen == ScreenType::TABLE) host_.invalidate_tables();
            mark_modified();
            set_status(s_, std::string(redo ? "REDO / " : "UNDO / ") + std::to_string(seqHistory_.available(redo)) + " LEFT", true);
        }
        return true;
    }
    if (!phrase_editor_context()) return false;
    if (reclaimArrow) {
        const auto& arrow = phraseArrow_;
        if (arrow.phraseId != s_.currentPhrase || arrow.version != s_.projectVersion ||
            arrow.after != CursorPosition{s_.cursorRow, s_.cursorColumn} ||
            arrow.selection.active != s_.selection.active || arrow.selection.scope != s_.selection.scope ||
            arrow.selection.start != s_.selection.start || arrow.endAfter != s_.selection.end)
            return false;
        s_.cursorRow = arrow.before.row;
        s_.cursorColumn = arrow.before.column;
        s_.selection = arrow.selection;
    }
    phraseArrow_.phraseId = -1;
    const bool redo = direction == Button::DPAD_DOWN;
    const int id = s_.currentPhrase;
    auto& phrases = host_.edit_project().phrases;
    const auto result = id >= 0 && id < static_cast<int>(phrases.size()) && phrases[id].id == id
        ? phraseHistory_.apply(phrases[id], redo) : PhraseEditHistory::Result::EMPTY;
    if (result == PhraseEditHistory::Result::DIVERGED)
        set_status(s_, "PHRASE CHANGED / HISTORY CLEARED", false);
    else if (result == PhraseEditHistory::Result::EMPTY)
        set_status(s_, redo ? "NOTHING TO REDO IN THIS PHRASE" : "NOTHING TO UNDO IN THIS PHRASE", false);
    else {
        hasInsertPos_ = insertHeld_ = fill_.live = false;
        mark_modified();
        const int available = phraseHistory_.available(id, redo);
        set_status(s_, std::string(redo ? "REDO / " : "UNDO / ") + std::to_string(available) + " LEFT", true);
    }
    return true;
}

GestureResult InputDispatcher::phrase_screen(Gesture g) {
    switch (g) {
        case Gesture::A:
            if (on_phrase_instrument_cell()) {
                open_instrument_picker();
                return GestureResult::TAKEN;
            }
            if (open_sub_screen_at_cursor(/*peek=*/false)) return GestureResult::TAKEN;
            if (fx_insert_last(/*peek=*/false)) return GestureResult::TAKEN;
            phrase_insert();
            return GestureResult::TAKEN;

        // ⚠️ The audition is owed on every exit — a quick second A never reaches `phrase_insert`.
        case Gesture::A_A:
            if (take_double_tap()) phrase_next_instrument();
            preview_held_note();
            return GestureResult::TAKEN;

        // An FX-TYPE cell opens the picker instead of stepping through 60 effects.
        case Gesture::A_UP:
        case Gesture::A_DOWN:
            if (!on_fx_type_column()) return GestureResult::PASS;
            open_fx_helper();
            return GestureResult::TAKEN;

        case Gesture::B_LEFT:
        case Gesture::B_RIGHT: {
            const int delta = (g == Gesture::B_LEFT) ? -1 : +1;
            if (song_relative_b_horizontal(delta)) return GestureResult::TAKEN;
            s_.currentPhrase    = step_wrapping(s_.currentPhrase, delta, 256);
            s_.lastEditedPhrase = s_.currentPhrase;
            return GestureResult::TAKEN;
        }
        case Gesture::B_UP:
        case Gesture::B_DOWN:
            if (song_relative_b_vertical((g == Gesture::B_UP) ? -1 : +1)) return GestureResult::TAKEN;
            s_.currentPhrase    = page_clamping(s_.currentPhrase, (g == Gesture::B_UP) ? +1 : -1, 256);
            s_.lastEditedPhrase = s_.currentPhrase;
            return GestureResult::TAKEN;

        case Gesture::A_B:
            if (phrase_put_note_off()) return GestureResult::TAKEN;
            return grid_clipboard(g, &InputDispatcher::phrase_clip, s_.currentPhrase);

        case Gesture::L_B_A:
            phrase_clone();
            return GestureResult::PASS;   // the body ends the selection

        case Gesture::L_UP:
        case Gesture::L_DOWN:
        case Gesture::L_LEFT:
        case Gesture::L_RIGHT:
            phrase_fill(g);
            return GestureResult::TAKEN;

        // Only stops what it can start: a held-A preview, when the setting is on.
        case Gesture::STOP_PREVIEW:
            if (s_.settings.notePreviewEnabled) host_.stop_preview();
            return GestureResult::TAKEN;

        default:
            return grid_clipboard(g, &InputDispatcher::phrase_clip, s_.currentPhrase);
    }
}

GestureResult InputDispatcher::table_screen(Gesture g) {
    switch (g) {
        case Gesture::A:
            return fx_insert_last(/*peek=*/false) ? GestureResult::TAKEN : GestureResult::PASS;

        case Gesture::A_UP:
        case Gesture::A_DOWN:
            if (!on_fx_type_column()) return GestureResult::PASS;
            open_fx_helper();
            return GestureResult::TAKEN;

        case Gesture::B_LEFT:
        case Gesture::B_RIGHT:
            s_.currentTable    = step_wrapping(s_.currentTable, (g == Gesture::B_LEFT) ? -1 : +1, 128);
            s_.lastEditedTable = s_.currentTable;
            return GestureResult::TAKEN;
        case Gesture::B_UP:
        case Gesture::B_DOWN:
            s_.currentTable    = page_clamping(s_.currentTable, (g == Gesture::B_UP) ? +1 : -1, 128);
            s_.lastEditedTable = s_.currentTable;
            return GestureResult::TAKEN;

        // A+START auditions through the table on screen (instrument N owns table N).
        case Gesture::A_START:
            host_.set_preview_track(audition_track());
            host_.preview_instrument(s_.currentTable, /*tableIdOverride=*/s_.currentTable);
            return GestureResult::TAKEN;
        case Gesture::STOP_PREVIEW:
            host_.stop_preview();
            return GestureResult::TAKEN;

        case Gesture::L_RIGHT:
            return table_shape() ? GestureResult::TAKEN : GestureResult::PASS;

        default:
            return grid_clipboard(g, &InputDispatcher::table_clip, s_.currentTable);
    }
}

// ─── The selection's clipboard ───────────────────────────────────────────────────────────────────

GestureResult InputDispatcher::grid_clipboard(Gesture g, ClipFn clip, int pasteTarget) {
    const GridCursor& cursor = *grid();  // only the four grid screens call this
    switch (g) {
        case Gesture::L_B:
            s_.selection.handle_select_b(now_ms_, s_.*cursor.row, s_.*cursor.column,
                                         cursor.maxColumn, cursor.maxRow);
            return GestureResult::TAKEN;

        // Inside a selection: B copies, A+B deletes, L+A cuts — and each ends it. Outside one, B does
        // nothing, A+B is the cell's own delete, and L+A pastes.
        case Gesture::B:
            if (!s_.selection.active) return GestureResult::TAKEN;
            (this->*clip)(ClipOp::COPY, s_.selection.bounds());
            s_.selection.exit();
            return GestureResult::TAKEN;

        case Gesture::A_B:
            if (!s_.selection.active) return GestureResult::PASS;
            (this->*clip)(ClipOp::DELETE, s_.selection.bounds());
            mark_modified();
            s_.selection.exit();
            return GestureResult::TAKEN;

        case Gesture::L_A: {
            if (s_.selection.active) {
                (this->*clip)(ClipOp::CUT, s_.selection.bounds());
                mark_modified();
                s_.selection.exit();
                return GestureResult::TAKEN;
            }
            const PasteResult r = clip_.paste(host_.edit_project(), s_.currentScreen, pasteTarget,
                                              s_.*cursor.row, s_.*cursor.column);
            if (r.kind == PasteResult::Kind::SUCCESS && r.itemsPasted > 0) mark_modified();
            return GestureResult::TAKEN;
        }

        default:
            return GestureResult::PASS;
    }
}

void InputDispatcher::song_clip(ClipOp op, const SelectionBounds& b) {
    Project& p = host_.edit_project();
    switch (op) {
        case ClipOp::COPY:
            clip_.copy_song_cells(p, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
        case ClipOp::CUT:
            clip_.cut_song_cells(p, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
        case ClipOp::DELETE:
            clip_.delete_song_cells(p, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
    }
}

void InputDispatcher::chain_clip(ClipOp op, const SelectionBounds& b) {
    Project&  p  = host_.edit_project();
    const int id = s_.currentChain;
    switch (op) {
        case ClipOp::COPY:
            clip_.copy_chain_rows(p, id, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
        case ClipOp::CUT:
            clip_.cut_chain_rows(p, id, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
        case ClipOp::DELETE:
            clip_.delete_chain_rows(p, id, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
    }
}

void InputDispatcher::phrase_clip(ClipOp op, const SelectionBounds& b) {
    Project&  p  = host_.edit_project();
    const int id = s_.currentPhrase;
    switch (op) {
        case ClipOp::COPY:
            clip_.copy_phrase_steps(p, id, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
        case ClipOp::CUT:
            clip_.cut_phrase_steps(p, id, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
        case ClipOp::DELETE:
            clip_.delete_phrase_steps(p, id, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
    }
}

// L+RIGHT on a mark of one TABLE FX column (3-4, 5-6, 7-8): as it was, then each shape.
bool InputDispatcher::table_shape() {
    if (!s_.selection.active) return false;
    const SelectionBounds b = s_.selection.bounds();
    const int slot = (b.topLeftColumn - 1) / 2;
    if (b.topLeftColumn < 3 || slot != (b.bottomRightColumn - 1) / 2) return false;
    const int top = b.topLeftRow, bottom = b.bottomRightRow;

    std::vector<songcore::TableRow>& rows = host_.edit_project().tables[static_cast<size_t>(s_.currentTable)].rows;
    const auto same = [](const std::vector<songcore::TableRow>& a, const std::vector<songcore::TableRow>& c) {
        for (size_t i = 0; i < a.size() && i < c.size(); ++i)
            if (a[i].fx1Type != c[i].fx1Type || a[i].fx1Value != c[i].fx1Value || a[i].fx2Type != c[i].fx2Type ||
                a[i].fx2Value != c[i].fx2Value || a[i].fx3Type != c[i].fx3Type || a[i].fx3Value != c[i].fx3Value)
                return false;
        return a.size() == c.size();
    };
    TableShapeMemory& m = tableShape_;
    if (m.table != s_.currentTable || m.top != top || m.bottom != bottom || m.slot != slot || !same(m.shown, rows))
        m = TableShapeMemory{s_.currentTable, top, bottom, slot, 0, rows, rows};
    if (shape_command(m.base, top, bottom, slot) == songcore::FX_NONE) {
        set_status(s_, "PICK A COMMAND FOR THE COLUMN FIRST", false);
        return true;
    }
    if (bottom - top + 1 < SHAPE_MIN_ROWS) return true;

    m.stop  = (m.stop + 1) % 5;   // 0: as it was
    m.shown = m.base;
    if (m.stop) apply_shape(m.shown, top, bottom, slot, SHAPES[m.stop - 1], /*wobbleRows=*/1);
    if (!same(m.shown, rows)) {
        rows = m.shown;
        host_.invalidate_tables();
        mark_modified(/*table_touched=*/true);
    }
    return true;
}

void InputDispatcher::table_clip(ClipOp op, const SelectionBounds& b) {
    Project&  p  = host_.edit_project();
    const int id = s_.currentTable;
    switch (op) {
        case ClipOp::COPY:
            clip_.copy_table_rows(p, id, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
        case ClipOp::CUT:
            clip_.cut_table_rows(p, id, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
        case ClipOp::DELETE:
            clip_.delete_table_rows(p, id, b.topLeftRow, b.topLeftColumn, b.bottomRightRow, b.bottomRightColumn);
            break;
    }
}

// ─── A on an empty cell, and A,A ─────────────────────────────────────────────────────────────────
//
// A on an EMPTY cell inserts the item last edited — so A lays down the last chain again, A,A a fresh one.

void InputDispatcher::arm_double_tap() {
    hasInsertPos_ = true;
    insertScreen_ = s_.currentScreen;
    insertRow_    = s_.cursorRow;
    insertCol_    = s_.cursorColumn;
}

bool InputDispatcher::take_double_tap() {
    const bool armed = hasInsertPos_ && insertScreen_ == s_.currentScreen &&
                       insertRow_ == s_.cursorRow && insertCol_ == s_.cursorColumn;
    if (armed) hasInsertPos_ = false;
    return armed;
}

void InputDispatcher::song_insert() {
    hasInsertPos_ = false;
    if (s_.selection.active) return;
    if (s_.cursorColumn < 1 || s_.cursorColumn > 8) return;
    songcore::Track& track = host_.edit_project().tracks[static_cast<size_t>(s_.cursorColumn - 1)];
    while (static_cast<int>(track.chainRefs.size()) <= s_.cursorRow) track.chainRefs.push_back(-1);

    if (track.chainRefs[static_cast<size_t>(s_.cursorRow)] != -1) return;
    track.chainRefs[static_cast<size_t>(s_.cursorRow)] = s_.lastEditedChain;
    mark_modified();
    arm_double_tap();   // a second press inserts the next UNUSED chain
}

void InputDispatcher::song_insert_next() {
    if (s_.cursorColumn < 1 || s_.cursorColumn > 8) return;
    Project&         p     = host_.edit_project();
    songcore::Track& track = p.tracks[static_cast<size_t>(s_.cursorColumn - 1)];

    const int next = first_free_chain(p, s_.lastEditedChain + 1);
    if (next < 0) return;

    while (static_cast<int>(track.chainRefs.size()) <= s_.cursorRow) track.chainRefs.push_back(-1);
    track.chainRefs[static_cast<size_t>(s_.cursorRow)] = next;
    s_.lastEditedChain                                 = next;
    mark_modified();
}

void InputDispatcher::chain_insert() {
    hasInsertPos_ = false;
    Chain& chain = host_.edit_project().chains[static_cast<size_t>(s_.currentChain)];
    if (chain.phraseRefs[static_cast<size_t>(s_.cursorRow)] != -1) return;
    chain.phraseRefs[static_cast<size_t>(s_.cursorRow)]      = s_.lastEditedPhrase;
    chain.transposeValues[static_cast<size_t>(s_.cursorRow)] = s_.lastEditedTranspose;
    mark_modified();
    arm_double_tap();   // a second press inserts the next UNUSED phrase
}

void InputDispatcher::chain_insert_next() {
    Project& p     = host_.edit_project();
    Chain&   chain = p.chains[static_cast<size_t>(s_.currentChain)];

    const int next = first_free_phrase(p, s_.lastEditedPhrase + 1);
    if (next < 0) return;

    chain.phraseRefs[static_cast<size_t>(s_.cursorRow)]      = next;
    chain.transposeValues[static_cast<size_t>(s_.cursorRow)] = s_.lastEditedTranspose;
    s_.lastEditedPhrase                                      = next;
    mark_modified();
}

void InputDispatcher::phrase_insert() {
    hasInsertPos_ = false;
    if (s_.cursorColumn != 1 || s_.selection.active) return;   // the NOTE column only

    Phrase& ph = host_.edit_project().phrases[static_cast<size_t>(s_.currentPhrase)];
    PhraseEditorState ps{ph};
    ps.cursorRow    = s_.cursorRow;
    ps.cursorColumn = s_.cursorColumn;
    // A on an existing note inserts nothing, but holding it is how you listen.
    if (phrase_.cursor_context(ps).capabilities.isEmpty) {
        songcore::PhraseStep& step = ph.steps[static_cast<size_t>(s_.cursorRow)];
        step.note       = s_.lastEditedNote;
        step.instrument = s_.lastEditedInstrument;
        step.volume     = s_.lastEditedVolume;
        mark_modified();
        arm_double_tap();   // a second press keeps the note and re-points it at the next FREE instrument
        insertHeld_ = true;
    }
    preview_held_note();
}

void InputDispatcher::phrase_fill(Gesture g) {
    FillRange range;
    if (s_.selection.active) {
        const SelectionBounds b = s_.selection.bounds();
        range = {b.topLeftRow, b.bottomRightRow, std::max(1, b.topLeftColumn), b.bottomRightColumn,
                 /*wholeUnit=*/false};
    } else {
        if (s_.cursorColumn < 1) return;   // the row number is not a cell
        range = {s_.cursorRow, 15, s_.cursorColumn, s_.cursorColumn, /*wholeUnit=*/true};
    }

    Project&          p  = host_.edit_project();
    songcore::Phrase& ph = p.phrases[static_cast<size_t>(s_.currentPhrase)];
    if (g == Gesture::L_RIGHT) {
        const int slot = fill_shape_slot(range);
        if (slot && shape_command(ph.steps, range.top, range.bottom, slot) == songcore::FX_NONE) {
            set_status(s_, "PICK A COMMAND FOR THE COLUMN FIRST", false);
            return;
        }
    }
    if (!fill_.live || fill_.phraseId != s_.currentPhrase || !(fill_.range == range) ||
        !fill_same_steps(fill_.shown, ph))
        fill_ = FillMemory{true, s_.currentPhrase, range, ph, ph, ph, 0};

    switch (g) {
        case Gesture::L_LEFT:
        case Gesture::L_RIGHT: {
            // A line each, both laid over `base`: the other button's stop is replaced, never added to.
            const bool             spread = g == Gesture::L_LEFT;
            const std::vector<int> stops  = spread ? fill_spread_stops(fill_.base, range)
                                                   : fill_stops(fill_.base, range);
            if (fill_.spread != spread) fill_.stop = 0;
            fill_.spread = spread;
            fill_.stop   = (fill_.stop + 1) % static_cast<int>(stops.size());
            const int at = stops[static_cast<size_t>(fill_.stop)];
            fill_.placed = spread ? fill_spread(fill_.base, range, at) : fill_at_stop(fill_.base, range, at, p);
            fill_.shown  = fill_.placed;
            break;
        }
        case Gesture::L_DOWN:
            fill_.stop   = 0;   // a scatter is on no stop: the next walk starts from "as it was"
            fill_.placed = fill_scatter(fill_.base, range, fillRng_);
            fill_.shown  = fill_.placed;
            break;
        default:
            fill_.shown = fill_randomize(fill_.placed, range, p, fillRng_);
            break;
    }

    if (fill_same_steps(fill_.shown, ph)) return;
    ph.steps = fill_.shown.steps;
    mark_modified();
}

bool InputDispatcher::phrase_put_note_off() {
    if (s_.cursorColumn != 1 || s_.selection.active) return false;
    songcore::PhraseStep& step = host_.edit_project()
                                     .phrases[static_cast<size_t>(s_.currentPhrase)]
                                     .steps[static_cast<size_t>(s_.cursorRow)];
    if (step.note != Note::EMPTY() && !insertHeld_) return false;   // a note of its own: A+B clears it
    step.note     = Note::OFF();
    insertHeld_   = false;
    hasInsertPos_ = false;   // an A,A would re-point the instrument of a step that plays none
    if (heldNotePreview_) {
        heldNotePreview_ = false;
        host_.stop_preview(/*cut=*/true);
    }
    mark_modified();
    return true;
}

void InputDispatcher::phrase_next_instrument() {
    if (s_.cursorColumn != 1) return;   // the NOTE column only
    Project&              p    = host_.edit_project();
    songcore::PhraseStep& step = p.phrases[static_cast<size_t>(s_.currentPhrase)]
                                     .steps[static_cast<size_t>(s_.cursorRow)];

    // `instrument_is_free` also skips configured SoundFonts, which have a null sampleFilePath too.
    const int count = static_cast<int>(p.instruments.size());
    const int next  = first_from_wrapping(s_.lastEditedInstrument + 1, count, [&](int i) {
        return songcore::instrument_is_free(p.instruments[static_cast<size_t>(i)]);
    });
    if (next < 0) return;
    step.instrument         = next;
    s_.lastEditedInstrument = next;
    mark_modified();
}

// ─── L+B+A: clone ────────────────────────────────────────────────────────────────────────────────

void InputDispatcher::song_clone_chain() {
    if (s_.cursorColumn < 1 || s_.cursorColumn > 8) return;
    Project&         p     = host_.edit_project();
    songcore::Track& track = p.tracks[static_cast<size_t>(s_.cursorColumn - 1)];
    const int currentChainId = (s_.cursorRow < static_cast<int>(track.chainRefs.size()))
                                   ? track.chainRefs[static_cast<size_t>(s_.cursorRow)]
                                   : -1;
    if (currentChainId == -1) return;

    const Chain&        src         = p.chains[static_cast<size_t>(currentChainId)];
    const std::set<int> usedChains  = used_chain_ids(p);
    const std::set<int> usedPhrases = used_phrase_ids(p);

    // The destination must be a FREE chain: blank AND unreferenced.
    const int dstChainId = first_from_wrapping(currentChainId + 1, 256, [&](int i) {
        return usedChains.count(i) == 0 && chain_is_blank(p.chains[static_cast<size_t>(i)]);
    });

    // A deep clone: each referenced phrase gets its own free slot. Duplicate refs map to the same
    // clone, so a chain playing phrase 5 twice still plays one phrase twice.
    std::vector<int> srcPhraseIds;
    for (const int ref : src.phraseRefs)
        if (ref != -1 && std::find(srcPhraseIds.begin(), srcPhraseIds.end(), ref) == srcPhraseIds.end())
            srcPhraseIds.push_back(ref);

    // Each copy lands on the first free slot after its own original, wrapping like the chain.
    std::set<int>      reserved;
    std::map<int, int> phraseMap;
    bool               enoughPhrases = true;
    for (const int pid : srcPhraseIds) {
        const int slot = first_from_wrapping(pid + 1, 256, [&](int i) {
            return reserved.count(i) == 0 && usedPhrases.count(i) == 0 &&
                   phrase_is_blank(p.phrases[static_cast<size_t>(i)]);
        });
        if (slot < 0) { enoughPhrases = false; break; }
        reserved.insert(slot);
        phraseMap[pid] = slot;
    }

    // Capacity is checked in full first: never half-clone.
    if (dstChainId < 0) {
        set_status(s_, "NO FREE CHAINS", false);
        return;
    }
    if (!enoughPhrases) {
        set_status(s_, "NO FREE PHRASES", false);
        return;
    }

    for (const auto& kv : phraseMap)
        p.phrases[static_cast<size_t>(kv.second)].steps = p.phrases[static_cast<size_t>(kv.first)].steps;

    Chain& dst = p.chains[static_cast<size_t>(dstChainId)];
    for (size_t i = 0; i < src.phraseRefs.size(); ++i) {
        const int ref     = src.phraseRefs[i];
        dst.phraseRefs[i] = (ref == -1) ? -1 : phraseMap[ref];
    }
    dst.transposeValues = src.transposeValues;

    track.chainRefs[static_cast<size_t>(s_.cursorRow)] = dstChainId;
    s_.lastEditedChain = dstChainId;
    set_status(s_, "CHAIN CLONED", true);
    mark_modified();
}

void InputDispatcher::chain_clone_phrase() {
    Project&  p               = host_.edit_project();
    Chain&    chain           = p.chains[static_cast<size_t>(s_.currentChain)];
    const int currentPhraseId = chain.phraseRefs[static_cast<size_t>(s_.cursorRow)];
    if (currentPhraseId == -1) return;

    const std::set<int> usedPhrases = used_phrase_ids(p);
    const int next = first_from_wrapping(currentPhraseId + 1, 256, [&](int i) {
        return usedPhrases.count(i) == 0 && phrase_is_blank(p.phrases[static_cast<size_t>(i)]);
    });
    if (next < 0) return;

    p.phrases[static_cast<size_t>(next)].steps = p.phrases[static_cast<size_t>(currentPhraseId)].steps;
    chain.phraseRefs[static_cast<size_t>(s_.cursorRow)] = next;
    s_.lastEditedPhrase                                 = next;
    mark_modified();
}

void InputDispatcher::phrase_clone() {
    Project&            p           = host_.edit_project();
    const int           srcPhraseId = s_.currentPhrase;
    const std::set<int> usedPhrases = used_phrase_ids(p);
    const int next = first_from_wrapping(srcPhraseId + 1, 256, [&](int i) {
        return i != srcPhraseId && usedPhrases.count(i) == 0 &&
               phrase_is_blank(p.phrases[static_cast<size_t>(i)]);
    });
    if (next < 0) return;

    p.phrases[static_cast<size_t>(next)].steps = p.phrases[static_cast<size_t>(srcPhraseId)].steps;
    // The chain row that played the original now plays the copy, as CHAIN's L+B+A does: otherwise, under
    // NAV = SONG, the copy could not be reached again once you left it.
    const int chainRow = pointer_chain_row(s_);
    if (s_.currentChain >= 0 && s_.currentChain < static_cast<int>(p.chains.size()) && chainRow >= 0 &&
        chainRow < songcore::CHAIN_ROWS) {
        auto& ref = p.chains[static_cast<size_t>(s_.currentChain)].phraseRefs[static_cast<size_t>(chainRow)];
        if (ref == srcPhraseId) ref = next;
    }
    s_.currentPhrase    = next;   // …and follow the clone, so you are editing the copy
    s_.lastEditedPhrase = next;
    mark_modified();
}

// ─── B+DPAD under NAV = SONG ─────────────────────────────────────────────────────────────────────

// CHAIN steps to the nearest filled cell either side; PHRASE to the nearest whose chain has a phrase at
// this chain row. Both clamp.
bool InputDispatcher::song_relative_b_horizontal(int delta) {
    if (!s_.settings.navSongRelative) return false;
    const int requireRow = (s_.currentScreen == ScreenType::PHRASE) ? pointer_chain_row(s_) : -1;
    const int songRow    = pointer_song_row(s_);
    const int track      = songcore::next_song_cell_h(*s_.project, songRow, pointer_track(s_), delta,
                                                      requireRow);
    set_pointer_song_cell(s_, songRow, track);
    refresh_song_relative_refs(s_);
    return true;
}

// On CHAIN it walks the track column to the nearest filled song row, skipping gaps. On PHRASE it walks
// the chain's own filled rows and never leaves the chain. False off NAV = SONG (the pool pages instead).
bool InputDispatcher::song_relative_b_vertical(int delta) {
    if (!s_.settings.navSongRelative) return false;

    if (s_.currentScreen == ScreenType::CHAIN) {
        const int track = pointer_track(s_);
        const int row   = songcore::next_song_cell_v(*s_.project, pointer_song_row(s_), track, delta);
        set_pointer_song_cell(s_, row, track);
    } else {
        const int from = pointer_chain_row(s_);
        int row = songcore::next_chain_row(*s_.project, s_.currentChain, from, delta, /*wrap=*/false);
        // Past the chain's last (first) phrase: on into the next (previous) chain of this track, at its
        // first (last) phrase, so a whole track is walked from PHRASE without going back to CHAIN.
        if (row == from) {
            const int track   = pointer_track(s_);
            const int songRow = songcore::next_song_cell_v(*s_.project, pointer_song_row(s_), track, delta);
            const int chain   = songcore::chain_at(*s_.project, track, songRow);
            const int edge    = songcore::next_chain_row(*s_.project, chain, delta > 0 ? -1 : songcore::CHAIN_ROWS,
                                                         delta, /*wrap=*/false);
            if (songRow != pointer_song_row(s_) && edge >= 0 && edge < songcore::CHAIN_ROWS) {
                set_pointer_song_cell(s_, songRow, track);
                row = edge;
            }
        }
        set_pointer_chain_row(s_, row);
    }
    refresh_song_relative_refs(s_);
    return true;
}

// ─── LIVE mode ───────────────────────────────────────────────────────────────────────────────────

// ⚠️ In LIVE mode START QUEUES the cursor's cell rather than toggling the transport. Stopping is
// R+START (one channel) or STOP (everything).
void InputDispatcher::live_launch_cell() {
    const int track = s_.cursorColumn - 1;   // on SONG the column IS the track, 1-based
    if (!host_.is_playing()) {
        // Nothing running: this channel starts NOW, with the transport; the other seven begin silent.
        host_.play_song_live(s_.cursorRow, 1 << track);
        return;
    }
    // The two-press launch: the first press queues for the chain's end, a second on the same cell for the
    // next phrase boundary. ⚠️ Only while armed, or it cuts short a chain being heard.
    const songcore::LiveSlot q = host_.live_queue(track);
    const bool               immediate = q.armed() && !q.stop && q.targetRow == s_.cursorRow;
    host_.queue_live(track, s_.cursorRow, immediate);
}

void InputDispatcher::live_launch_row() {
    if (!host_.is_playing()) {
        // From a standing start the row launches together on one downbeat; an empty cell starts silent.
        host_.play_song_live(s_.cursorRow, live_row_mask(s_.cursorRow));
        return;
    }
    host_.queue_live_row(s_.cursorRow, live_row_armed(s_.cursorRow));
}

void InputDispatcher::live_stop_track() {
    if (!host_.is_playing()) return;   // nothing sounding, nothing to queue a stop for
    const int track = s_.cursorColumn - 1;
    // The launch's two-press promotion: chain end, then next phrase boundary.
    const songcore::LiveSlot sq = host_.live_queue(track);
    host_.queue_live_stop(track, sq.armed() && sq.stop);
}

int InputDispatcher::live_row_mask(int songRow) const {
    int mask = 0;
    for (int t = 0; t < 8; ++t) {
        // chainRefs is a growing list: a row past a track's end is empty.
        const std::vector<int>& refs = s_.project->tracks[static_cast<size_t>(t)].chainRefs;
        const int chainId = (songRow >= 0 && songRow < static_cast<int>(refs.size()))
                                ? refs[static_cast<size_t>(songRow)] : -1;
        if (chainId >= 0 && chainId < 256) mask |= 1 << t;
    }
    return mask;
}

bool InputDispatcher::live_row_armed(int songRow) const {
    for (int t = 0; t < 8; ++t) {
        const songcore::LiveSlot q = host_.live_queue(t);
        if (!q.stop && q.targetRow == songRow) return true;
    }
    return false;
}

// ─── The cursor and the edit ─────────────────────────────────────────────────────────────────────

CursorContext InputDispatcher::song_context() const {
    const Project& p = *s_.project;
    SongEditorState ss{p};
    ss.cursorRow   = s_.cursorRow;
    ss.cursorTrack = s_.cursorColumn;  // on SONG the column IS the track
    return song_.cursor_context(ss);
}

bool InputDispatcher::song_edit(const InputAction& action) {
    Project& p = host_.edit_project();
    const SongInputResult r = song_.handle_input(p, s_.cursorRow, s_.cursorColumn, action);
    if (r.hasChain) s_.lastEditedChain = r.lastEditedChain;
    return r.modified;
}

CursorContext InputDispatcher::chain_context() const {
    const Project& p = *s_.project;
    ChainEditorState cs{p.chains[static_cast<size_t>(s_.currentChain)]};
    cs.cursorRow    = s_.cursorRow;
    cs.cursorColumn = s_.cursorColumn;
    return chain_.cursor_context(cs);
}

bool InputDispatcher::chain_edit(const InputAction& action) {
    Project& p = host_.edit_project();
    const ChainInputResult r = chain_.handle_input(
        p.chains[static_cast<size_t>(s_.currentChain)], s_.cursorRow, s_.cursorColumn, action);
    if (r.hasPhrase)    s_.lastEditedPhrase    = r.lastEditedPhrase;
    if (r.hasTranspose) s_.lastEditedTranspose = r.lastEditedTranspose;
    return r.modified;
}

CursorContext InputDispatcher::phrase_context() const {
    const Project& p = *s_.project;
    PhraseEditorState ps{p.phrases[static_cast<size_t>(s_.currentPhrase)]};
    ps.cursorRow        = s_.cursorRow;
    ps.cursorColumn     = s_.cursorColumn;
    ps.effectTypeCount  = visible_effect_type_count();
    // ⚠️ The NOTE cell's scale comes from the project; null reads as chromatic, silently.
    ps.project          = &p;
    ps.insertInstrument = s_.lastEditedInstrument;
    return phrase_.cursor_context(ps);
}

bool InputDispatcher::phrase_edit(const InputAction& action) {
    Project& p = host_.edit_project();
    Phrase& ph = p.phrases[static_cast<size_t>(s_.currentPhrase)];
    const PhraseInputResult r = phrase_.handle_input(ph, s_.cursorRow, s_.cursorColumn, action);
    if (!r.modified) return false;
    remember_fx_at_cursor();
    insertHeld_ = false;

    // "Last edited" and the audition: only a step WITH a note is remembered, and only a NOTE
    // edit auditions — dialling a velocity must not retrigger the voice.
    const songcore::PhraseStep& step = ph.steps[static_cast<size_t>(s_.cursorRow)];
    if ((r.hasNote || r.hasVolume || r.hasInstrument) && songcore::step_has_note(step)) {
        s_.lastEditedNote       = step.note;
        s_.lastEditedVolume     = step.volume;
        s_.lastEditedInstrument = step.instrument;
        if (r.hasNote) preview_held_note();
    }
    // A+B under a held audition: the note is gone, so is the sound.
    if (heldNotePreview_ && !songcore::step_has_note(step)) {
        heldNotePreview_ = false;
        host_.stop_preview(/*cut=*/true);
    }
    return true;
}

CursorContext InputDispatcher::table_context() const {
    const Project& p = *s_.project;
    TableState ts{p.tables[static_cast<size_t>(s_.currentTable)]};
    ts.cursorRow       = s_.tableCursorRow;
    ts.cursorColumn    = s_.tableCursorColumn;
    ts.effectTypeCount = visible_effect_type_count();
    return table_.cursor_context(ts);
}

bool InputDispatcher::table_edit(const InputAction& action) {
    Project& p = host_.edit_project();
    const bool modified = table_
        .handle_input(p.tables[static_cast<size_t>(s_.currentTable)], s_.tableCursorRow,
                      s_.tableCursorColumn, action)
        .modified;
    if (modified) remember_fx_at_cursor();
    return modified;
}

}  // namespace pt::ui

namespace pt::ui {

// ─── The sample editor's TO PHRASE ───────────────────────────────────────────────────────────────

void InputDispatcher::sample_editor_to_phrase() {
    SampleEditorState& se = s_.sampleEditor;
    auto tell = [&](std::string message, bool ok) {
        se.toolMessage = message;
        set_status(s_, std::move(message), ok);
    };
    const auto slices = current_slices();
    if (slices.empty() || se.sampleRate <= 0) { tell("NO CHOPS: SET MODE FIRST", false); return; }
    // C-4 plays slice 0 and B-9 is the top note: 72 chops can be played by a note.
    constexpr int MAX_CHOPS = 72;
    if (static_cast<int>(slices.size()) > MAX_CHOPS) { tell("TOO MANY CHOPS / 72 AT MOST", false); return; }

    // One row is a sixteenth at the song's TEMPO; each chop goes on the row nearest its start, or the
    // next free one when two land on the same row.
    Project& p = host_.edit_project();
    const double rowFrames = se.sampleRate * 60.0 / (songcore::bounded_tempo(p.tempo) * 4.0);
    std::vector<int> rows;
    for (const auto& slice : slices) {
        int row = static_cast<int>(std::llround(static_cast<double>(slice.first) / rowFrames));
        if (!rows.empty()) row = std::max(row, rows.back() + 1);
        rows.push_back(row);
    }
    const int phraseCount = rows.back() / songcore::PHRASE_ROWS + 1;
    if (phraseCount > songcore::CHAIN_ROWS) { tell("TOO LONG FOR ONE CHAIN / RAISE TEMPO", false); return; }

    // Free = blank and placed nowhere, as a clone takes. Every slot is found before anything is written.
    const std::set<int> usedChains = used_chain_ids(p), usedPhrases = used_phrase_ids(p);
    const int chainId = first_from_wrapping(s_.lastEditedChain + 1, songcore::POOL_CHAINS, [&](int i) {
        return usedChains.count(i) == 0 && chain_is_blank(p.chains[static_cast<size_t>(i)]);
    });
    if (chainId < 0) { tell("NO FREE CHAINS", false); return; }
    std::vector<int> phraseIds;
    for (int k = 0; k < phraseCount; ++k) {
        const int start = phraseIds.empty() ? s_.lastEditedPhrase + 1 : phraseIds.back() + 1;
        const int id = first_from_wrapping(start, songcore::POOL_PHRASES, [&](int i) {
            return usedPhrases.count(i) == 0 && phrase_is_blank(p.phrases[static_cast<size_t>(i)]) &&
                   std::find(phraseIds.begin(), phraseIds.end(), i) == phraseIds.end();
        });
        if (id < 0) { tell("NO FREE PHRASES / " + std::to_string(phraseCount) + " NEEDED", false); return; }
        phraseIds.push_back(id);
    }

    // The instrument plays these cuts from now on, saved or not: the notes mean nothing otherwise.
    songcore::Instrument& ins = p.instruments[static_cast<size_t>(se.instrumentId)];
    ins.sliceMarkers.clear();
    for (size_t k = 1; k < slices.size(); ++k) ins.sliceMarkers.push_back(slices[k].first);
    if (ins.slicingMode == 0) ins.slicingMode = 1;   // CUT: each note plays its chop and stops
    host_.push_instrument(se.instrumentId);

    for (size_t k = 0; k < slices.size(); ++k) {
        auto& step = p.phrases[static_cast<size_t>(phraseIds[static_cast<size_t>(rows[k] / songcore::PHRASE_ROWS)])]
                         .steps[static_cast<size_t>(rows[k] % songcore::PHRASE_ROWS)];
        step.note       = songcore::Note{static_cast<int>(k % 12), 4 + static_cast<int>(k / 12)};
        step.instrument = se.instrumentId;
    }
    songcore::Chain& chain = p.chains[static_cast<size_t>(chainId)];
    for (int k = 0; k < phraseCount; ++k) {
        chain.phraseRefs[static_cast<size_t>(k)]      = phraseIds[static_cast<size_t>(k)];
        chain.transposeValues[static_cast<size_t>(k)] = 0;
    }
    s_.lastEditedChain  = chainId;   // A on an empty SONG cell places it
    s_.lastEditedPhrase = phraseIds.back();
    mark_modified();
    const std::string phrases = phraseCount == 1 ? "PHRASE " + songcore::hex2(phraseIds[0])
                                                 : std::to_string(phraseCount) + " PHRASES";
    tell(phrases + " IN CHAIN " + songcore::hex2(chainId) + " / A ON SONG PLACES IT", true);
}

}  // namespace pt::ui
