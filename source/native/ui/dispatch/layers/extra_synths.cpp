// SETTINGS > EXTRA SYNTHS: the list takes every button while it is open. A writes `settings.extraSynths`
// (saved by the settings autosave) and the set the Studio's picker filters by.

#include <algorithm>

#include "studio/synth_groups.h"
#include "ui/dispatch/dispatch_common.h"

namespace pt::ui {

GestureResult InputDispatcher::extra_synths_layer(Gesture g) {
    ExtraSynthsState& e = s_.extraSynths;
    const auto& models = extra_synth_models();
    const int last = static_cast<int>(models.size()) - 1;
    switch (g) {
        case Gesture::DPAD_UP:    e.cursor = std::max(0, e.cursor - 1); break;
        case Gesture::DPAD_DOWN:  e.cursor = std::min(last, e.cursor + 1); break;
        case Gesture::DPAD_LEFT:  e.cursor = std::max(0, e.cursor - 12); break;
        case Gesture::DPAD_RIGHT: e.cursor = std::min(last, e.cursor + 12); break;
        case Gesture::A: {
            std::vector<int>& added = s_.settings.extraSynths;
            const int model = models[static_cast<size_t>(std::clamp(e.cursor, 0, last))];
            const auto at = std::lower_bound(added.begin(), added.end(), model);
            if (at != added.end() && *at == model) added.erase(at);
            else added.insert(at, model);
            studio::set_added_extras(added);
            break;
        }
        case Gesture::B: e.isOpen = false; break;
        default: break;
    }
    return GestureResult::TAKEN;
}

}  // namespace pt::ui
