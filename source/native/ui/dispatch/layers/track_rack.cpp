// TRACK RACK: a mixer track's two effect slots in a box over MIXER (specs/track-inserts.md), raised from a
// slot cell. The rows are the instrument rack's own. Lets START, the audition and SELECT through.

#include <algorithm>

#include "ui/dispatch/dispatch_common.h"
#include "ui/studio_rack.h"

namespace pt::ui {

GestureResult InputDispatcher::track_rack_layer(Gesture g) {
    TrackRackLayer& at = s_.trackRack;
    if (at.duck) return track_duck_question(g);
    const fxrack::Settings& rack = s_.project->tracks[static_cast<size_t>(at.track)].rack;
    const int rows = rack_row_count(rack, at.slot, /*track=*/true);
    switch (g) {
        case Gesture::DPAD_UP:    at.row = (at.row + rows - 1) % rows; break;
        case Gesture::DPAD_DOWN:  at.row = (at.row + 1) % rows; break;
        case Gesture::DPAD_LEFT:
        case Gesture::DPAD_RIGHT:
            at.slot = 1 - at.slot;
            at.row  = std::min(at.row, rack_row_count(rack, at.slot, true) - 1);
            break;

        case Gesture::A_UP:    track_rack_edit(+1, true); break;
        case Gesture::A_DOWN:  track_rack_edit(-1, true); break;
        case Gesture::A_LEFT:  track_rack_edit(-1, false); break;
        case Gesture::A_RIGHT: track_rack_edit(+1, false); break;
        case Gesture::A_B:
            rack_row_reset(host_.edit_project().tracks[static_cast<size_t>(at.track)].rack, at.slot, at.row, true);
            mark_modified();
            break;

        // Answers on the release, so A held for a D-pad edit does nothing.
        case Gesture::A: {
            const RackRow kind = rack_row_kind(rack, at.slot, at.row, true);
            if (kind == RackRow::DUCK) {
                at.duck = true;
                at.duckRow = 0;
                const int source = rack[static_cast<size_t>(at.slot)].knob[fxrack::COMP_SOURCE];
                // A track cannot usefully duck under itself: the first other one.
                at.duckTrack = source > 0 ? source : at.track == 0 ? 2 : 1;
            } else if (kind == RackRow::EFFECT || kind == RackRow::ON) toggle_track_slot(at.track, at.slot);
            break;
        }
        case Gesture::R_B: toggle_track_slot(at.track, at.slot); break;
        case Gesture::B:   at = TrackRackLayer{}; break;

        case Gesture::START:
        case Gesture::A_START:
        case Gesture::STOP_PREVIEW:
        case Gesture::SELECT:
            return GestureResult::PASS;

        default: break;
    }
    return GestureResult::TAKEN;
}

// Track, style: A fills the COMP rows with them, B leaves the slot as it was.
GestureResult InputDispatcher::track_duck_question(Gesture g) {
    TrackRackLayer& at = s_.trackRack;
    const auto step = [&](int by) {
        if (at.duckRow == 0) at.duckTrack = std::clamp(at.duckTrack + by, 1, fxrack::kTracks);
        else                 at.duckStyle = std::clamp(at.duckStyle + by, 0, fxrack::DUCK_COUNT - 1);
    };
    switch (g) {
        case Gesture::DPAD_UP:
        case Gesture::DPAD_DOWN:  at.duckRow = 1 - at.duckRow; break;
        case Gesture::DPAD_LEFT:
        case Gesture::A_LEFT:     step(-1); break;
        case Gesture::DPAD_RIGHT:
        case Gesture::A_RIGHT:    step(+1); break;
        case Gesture::A: {
            auto& slot = host_.edit_project().tracks[static_cast<size_t>(at.track)].rack[static_cast<size_t>(at.slot)];
            const int pick = slot.pick;
            slot = fxrack::duck_slot(at.duckStyle, at.duckTrack, static_cast<float>(songcore::tempo_in_force(*s_.project)));
            slot.pick = pick;
            at.duck = false;
            mark_modified();
            break;
        }
        case Gesture::B: at.duck = false; break;
        case Gesture::START:
        case Gesture::SELECT: return GestureResult::PASS;
        default: break;
    }
    return GestureResult::TAKEN;
}

void InputDispatcher::open_track_rack(int track, int slot) {
    s_.trackRack        = TrackRackLayer{};
    s_.trackRack.isOpen = true;
    s_.trackRack.track  = track;
    s_.trackRack.slot   = slot;
}

void InputDispatcher::track_rack_edit(int direction, bool coarse) {
    TrackRackLayer& at = s_.trackRack;
    fxrack::Settings& rack = host_.edit_project().tracks[static_cast<size_t>(at.track)].rack;
    at.slot = rack_row_edit(rack, at.slot, at.row, direction, coarse, /*track=*/true);
    at.row  = std::min(at.row, rack_row_count(rack, at.slot, true) - 1);
    mark_modified();
}

void InputDispatcher::toggle_track_slot(int track, int slot) {
    auto& at = host_.edit_project().tracks[static_cast<size_t>(track)].rack[static_cast<size_t>(slot)];
    if (at.effect == fxrack::NONE) return;
    at.on = !at.on;
    mark_modified();
}

}  // namespace pt::ui
