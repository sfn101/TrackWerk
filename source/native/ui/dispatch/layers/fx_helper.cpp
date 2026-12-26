// The FX HELPER: the effect list A+UP/DOWN raises on an FX-TYPE column, up while A is held; the release
// writes the highlighted effect. ⚠️ The cursor underneath still names the cell the commit writes.

#include "ui/dispatch/dispatch_common.h"
#include "ui/perform.h"   // synth_code
#include "songcore/chords.h"
#include "songcore/scales.h"
#include "ui/helpers.h"
#include "studio/synth.h"

namespace pt::ui {

namespace {

// A phrase step and a table row carry the same six FX fields; `slot` is 0-2.
template <class Row> auto& fx_type_of(Row& r, int slot) {
    return slot == 0 ? r.fx1Type : slot == 1 ? r.fx2Type : r.fx3Type;
}
template <class Row> auto& fx_value_of(Row& r, int slot) {
    return slot == 0 ? r.fx1Value : slot == 1 ? r.fx2Value : r.fx3Value;
}

// The phrase step or table row under the cursor, handed to `fn`; nothing on any other screen.
template <class P, class F> void with_fx_row(const AppState& s, P& p, F fn) {
    if (s.currentScreen == ScreenType::PHRASE)
        fn(p.phrases[static_cast<size_t>(s.currentPhrase)].steps[static_cast<size_t>(s.cursorRow)]);
    else if (s.currentScreen == ScreenType::TABLE)
        fn(p.tables[static_cast<size_t>(s.currentTable)].rows[static_cast<size_t>(s.tableCursorRow)]);
}

}  // namespace

GestureResult InputDispatcher::fx_helper_layer(Gesture g) {
    switch (g) {
        case Gesture::A_UP:    fx_move_up(s_.fxHelper); break;
        case Gesture::A_DOWN:  fx_move_down(s_.fxHelper); break;
        case Gesture::A_LEFT:  fx_move_left(s_.fxHelper); break;
        case Gesture::A_RIGHT: fx_move_right(s_.fxHelper); break;

        // Commits on RELEASE, so you can hold A, read the list, and let go on your choice.
        case Gesture::A_RELEASE:
            apply_fx_type_change(s_.fxHelper.selected_effect_code());
            s_.fxHelper = FxHelperState{};
            break;

        // SMOOTH. The list closes here, so the release of A that follows writes nothing.
        case Gesture::A_B: {
            const int code = s_.fxHelper.selected_effect_code();
            if (s_.currentScreen != ScreenType::PHRASE || !songcore::is_chord_fx(code)) break;
            smooth_chord(code);
            s_.fxHelper = FxHelperState{};
            break;
        }

        // The screen behind may have an audition ringing.
        case Gesture::STOP_PREVIEW: return GestureResult::PASS;

        default: break;
    }
    return GestureResult::TAKEN;
}

void InputDispatcher::open_fx_helper() {
    const SynthTarget synth = synth_target(s_);
    FxLayout layout = fx_layout_for(visible_effect_type_count(), s_.currentScreen == ScreenType::PHRASE);
    fx_name_synth(layout, synth, current_fx_type_code());
    s_.fxHelper = fx_helper_opened_at(current_fx_type_code(), std::move(layout));
    s_.fxHelper.synth = synth;
    s_.fxHelper.cellCode = current_fx_type_code();
    if (on_fx_type_column())
        with_fx_row(s_, *s_.project, [&](const auto& r) { s_.fxHelper.cellValue = fx_value_of(r, fx_slot_at_cursor()); });
}

bool InputDispatcher::on_fx_type_column() const {
    switch (s_.currentScreen) {
        case ScreenType::PHRASE:
            return s_.cursorColumn == 4 || s_.cursorColumn == 6 || s_.cursorColumn == 8;
        case ScreenType::TABLE:
            return s_.tableCursorColumn == 3 || s_.tableCursorColumn == 5 ||
                   s_.tableCursorColumn == 7;
        default:
            return false;
    }
}

int InputDispatcher::current_fx_type_code() const {
    int code = 0;
    if (on_fx_type_column())
        with_fx_row(s_, *s_.project, [&](const auto& r) { code = fx_type_of(r, fx_slot_at_cursor()); });
    return code;
}

void InputDispatcher::apply_fx_type_change(int effect_code) {
    if (!on_fx_type_column()) return;
    const bool granular = studio::granular::step::isFx(effect_code);
    if (granular && s_.currentScreen != ScreenType::PHRASE) return;
    const int slot = fx_slot_at_cursor();
    int oldType = 0, oldValue = 0;
    with_fx_row(s_, host_.edit_project(), [&](auto& r) {
        oldType = fx_type_of(r, slot);
        oldValue = fx_value_of(r, slot);
        fx_type_of(r, slot) = effect_code;
        if (granular) fx_value_of(r, slot) = std::clamp(fx_value_of(r, slot), 0, songcore::effect_value_max(effect_code));
    });
    mark_modified(/*table_touched=*/s_.currentScreen == ScreenType::TABLE);
    remember_fx_at_cursor();
    ask_poly_for_chord(oldType, oldValue);
}

// The layout of the cell's chord whose notes move least from the nearest chord above in the phrase.
void InputDispatcher::smooth_chord(int effect_code) {
    const Project& p    = *s_.project;
    const Phrase&  ph   = p.phrases[static_cast<size_t>(s_.currentPhrase)];
    const int      slot = fx_slot_at_cursor() + 1;
    const auto root_of = [&](int row) {
        const songcore::PhraseStep& st = ph.steps[static_cast<size_t>(row)];
        return songcore::phrase_note_scale(p, ph, row, st.instrument).snap(songcore::note_to_midi(st.note));
    };
    if (slot < 1 || !songcore::note_is_pitch(ph.steps[static_cast<size_t>(s_.cursorRow)].note)) {
        set_status(s_, "NEEDS A NOTE ON THIS ROW", false);
        return;
    }
    int above = s_.cursorRow - 1, from = -1;
    for (; above >= 0; --above) {
        const songcore::PhraseStep st = songcore::as_played(ph.steps[static_cast<size_t>(above)]);
        if (!songcore::note_is_pitch(st.note)) continue;
        for (int k = 1; k <= 3; ++k)
            if (songcore::is_chord_fx(songcore::step_fx_type(st, k)))
                from = songcore::chord_ref(songcore::step_fx_type(st, k), songcore::step_fx_value(st, k));
        if (from >= 0) break;
    }
    if (from < 0) {
        set_status(s_, "NO CHORD ABOVE", false);
        return;
    }
    const int oldType = current_fx_type_code();
    const int old = songcore::step_fx_value(ph.steps[static_cast<size_t>(s_.cursorRow)], slot);
    const int to  = songcore::chord_ref(effect_code, old);
    const int layout = songcore::smooth_layout(songcore::song_chord_shape(p, from), from, root_of(above),
                                               songcore::song_chord_shape(p, to), root_of(s_.cursorRow));
    set_fx_at_cursor(effect_code, (old & 0xF0) | layout);
    remember_fx_at_cursor();
    set_status(s_, "SMOOTH: LAYOUT " + hex1(layout), true);
    ask_poly_for_chord(oldType, old);
}

void InputDispatcher::set_fx_at_cursor(int type, int value) {
    const int slot = fx_slot_at_cursor();
    if (slot < 0) return;
    with_fx_row(s_, host_.edit_project(), [&](auto& r) {
        fx_type_of(r, slot) = type;
        fx_value_of(r, slot) = value;
    });
    mark_modified(/*table_touched=*/s_.currentScreen == ScreenType::TABLE);
}

void InputDispatcher::ask_poly_for_chord(int oldType, int oldValue) {
    if (s_.settings.voiceMode || songcore::is_chord_fx(oldType) || !songcore::is_chord_fx(current_fx_type_code())) return;
    const songcore::Project& p = *s_.project;
    const auto needs_poly = [&](int instrument) {
        const int code = synth_code(p, instrument);
        return code >= 0 && studio::synth_chord_way(code, p.instruments[static_cast<size_t>(instrument)].studioSynthParams) ==
                                studio::ChordWay::Voices;
    };
    bool ask = false;
    if (s_.currentScreen == ScreenType::PHRASE)
        ask = needs_poly(p.phrases[static_cast<size_t>(s_.currentPhrase)].steps[static_cast<size_t>(s_.cursorRow)].instrument);
    else   // a table: any instrument that plays it
        for (int i = 0; i < static_cast<int>(p.instruments.size()) && !ask; ++i)
            ask = p.instruments[static_cast<size_t>(i)].tableId == s_.currentTable && needs_poly(i);
    if (ask) s_.confirm.open(ConfirmDialogState::Kind::NEED_POLY, oldType << 16 | oldValue);
}

// ─── A on an empty command cell ──────────────────────────────────────────────────────────────────

int InputDispatcher::fx_slot_at_cursor() const {
    if (s_.currentScreen == ScreenType::PHRASE && s_.cursorColumn >= 4) return (s_.cursorColumn - 4) / 2;
    if (s_.currentScreen == ScreenType::TABLE && s_.tableCursorColumn >= 3)
        return (s_.tableCursorColumn - 3) / 2;
    return -1;
}

void InputDispatcher::remember_fx_at_cursor() {
    const int slot = fx_slot_at_cursor();
    if (slot < 0) return;
    int type  = songcore::FX_NONE;
    int value = 0;
    with_fx_row(s_, *s_.project, [&](const auto& r) {
        type  = fx_type_of(r, slot);
        value = fx_value_of(r, slot);
    });
    if (type == songcore::FX_NONE) return;   // a cleared cell leaves the memory alone
    s_.lastEditedFxType  = type;
    s_.lastEditedFxValue = value;
}

bool InputDispatcher::fx_insert_last(bool peek) {
    if (!on_fx_type_column() || s_.selection.active) return false;
    if (s_.lastEditedFxType == songcore::FX_NONE || current_fx_type_code() != songcore::FX_NONE) return false;
    if (studio::granular::step::isFx(s_.lastEditedFxType) && s_.currentScreen != ScreenType::PHRASE) return false;
    if (peek) return true;

    int oldValue = 0;
    with_fx_row(s_, *s_.project, [&](const auto& r) { oldValue = fx_value_of(r, fx_slot_at_cursor()); });
    set_fx_at_cursor(s_.lastEditedFxType, s_.lastEditedFxValue);
    ask_poly_for_chord(songcore::FX_NONE, oldValue);
    return true;
}

}  // namespace pt::ui
