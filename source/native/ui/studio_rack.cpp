#include "ui/studio_rack.h"

#include <algorithm>
#include <cctype>
#include <utility>

#include "studio/synth.h"
#include "ui/studio.h"

namespace pt::ui {

namespace {
using What = RackRow;
struct Row { What what; int knob; };

// The second knob of the simple view: the main one, or the first when MIX is the main one (REVERB).
int front_knob(const fxrack::SlotSettings& at) {
    const int main = fxrack::main_knob(at.effect);
    return main >= 0 ? main : 0;
}

Row row_at(const fxrack::SlotSettings& at, int row, bool track) {
    static constexpr What FIRST[] = {What::EFFECT, What::ON, What::MIX};
    if (row < 3) return {FIRST[std::max(0, row)], 0};
    if (row == 3) return {What::KNOB, front_knob(at)};
    int left = row - 4;
    if (fxrack::mode_count(at.effect) > 1 && left-- == 0) return {What::TYPE, 0};
    for (int k = 0; k < fxrack::kKnobs; ++k)
        if (k != front_knob(at) && fxrack::knob_name(at.effect, at.mode, k) && left-- == 0) return {What::KNOB, k};
    if (track && at.effect == fxrack::COMP && left-- == 0) return {What::DUCK, 0};
    if (track && left-- == 0) return {What::PICK, 0};
    return {What::PLACE, 0};
}

int slots(bool track) { return track ? fxrack::kTrackSlots : fxrack::kSlots; }
int last_effect(bool track) { return track ? fxrack::EFFECT_COUNT - 1 : fxrack::kInstrumentEffects - 1; }

// The knob TK1 / TK2 move: the slot's own choice, or the main one; -1 = MIX.
int picked_knob(const fxrack::SlotSettings& at) { return fxrack::pickable(at.effect, at.pick - 1) ? at.pick - 1 : fxrack::main_knob(at.effect); }

// "LOW PASS" -> "Low pass", as the page writes every other name.
std::string sentence(const char* name) {
    std::string out = name ? name : "";
    if (out == "EQ" || out == "OTT") return out;
    for (size_t i = 1; i < out.size(); ++i) out[i] = char(std::tolower(static_cast<unsigned char>(out[i])));
    return out;
}
std::string percent(int v) { return std::to_string((v * 100 + 127) / 255) + " %"; }
}  // namespace

bool studio_sample_view(const AppState& s) {
    if (!s.studioOpen || s.studioTab != 0 || !s.project || s.settings.look == LOOK_OLD || s.sampleGranular.open || s.studioLiveBound || s.studioPlace.draft) return false;
    if (s.currentInstrument < 0 || s.currentInstrument >= int(s.project->instruments.size()) || s.currentInstrument != s.studioSynthInstrument) return false;
    const auto& ins = s.project->instruments[size_t(s.currentInstrument)];
    if (ins.instrumentType == songcore::InstrumentType::EXTERNAL) return false;
    return ins.soundfontPath.has_value() || (ins.sampleFilePath.has_value() && studio::uri_code(ins.sampleFilePath->c_str()) < 0);
}

void studio_sample_view_leave(AppState& s) {
    if (!studio_sample_view(s)) return;
    s.studioPlace = {};
    s.studioPlace.draft = true;
    s.studioSynthPage = 0;
}

const fxrack::Settings& studio_rack(const AppState& s) {
    return studio_sample_view(s) ? s.project->instruments[size_t(s.currentInstrument)].rack : s.studioDraft.rack;
}

int rack_row_count(const fxrack::Settings& rack, int slot, bool track) {
    const auto& at = rack[size_t(slot)];
    if (at.effect == fxrack::NONE) return 1;
    int n = 4;
    while (row_at(at, n, track).what != What::PLACE) ++n;
    return n + 1;
}

std::string rack_effect_name(const fxrack::Settings& rack, int slot) { return sentence(fxrack::effect_name(rack[size_t(slot)].effect)); }

std::string rack_row_label(const fxrack::Settings& rack, int slot, int row, bool track) {
    const auto& at = rack[size_t(slot)];
    const Row it = row_at(at, row, track);
    switch (it.what) {
        case What::EFFECT: return "Effect";
        case What::ON:     return "On";
        case What::MIX:    return "Mix";
        case What::TYPE:   return "Type";
        case What::DUCK:   return "Duck";
        case What::PICK:   return "TK" + std::to_string(slot + 1) + " moves";
        case What::PLACE:  return "Place";
        default:           return sentence(fxrack::knob_name(at.effect, at.mode, it.knob));
    }
}

std::string rack_row_value(const fxrack::Settings& rack, int slot, int row, bool track) {
    const auto& at = rack[size_t(slot)];
    const Row it = row_at(at, row, track);
    switch (it.what) {
        case What::EFFECT: return rack_effect_name(rack, slot);
        case What::ON:     return at.on ? "On" : "Off";
        case What::MIX:    return percent(at.mix);
        case What::TYPE:   return sentence(fxrack::mode_name(at.effect, at.mode));
        case What::DUCK:   return "A set up";
        case What::PICK: {
            const int k = picked_knob(at);
            return k < 0 ? "Mix" : sentence(fxrack::knob_name(at.effect, at.mode, k));
        }
        case What::PLACE:  return std::to_string(slot + 1) + " / " + std::to_string(slots(track));
        default:           return fxrack::knob_text(at.effect, at.mode, it.knob, at.knob[size_t(it.knob)]);
    }
}

int rack_row_level(const fxrack::Settings& rack, int slot, int row, bool track) {
    const auto& at = rack[size_t(slot)];
    const Row it = row_at(at, row, track);
    switch (it.what) {
        case What::EFFECT: return at.effect * 255 / last_effect(track);
        case What::ON:     return at.on ? 255 : 0;
        case What::MIX:    return at.mix;
        case What::TYPE:   return at.mode * 255 / std::max(1, fxrack::mode_count(at.effect) - 1);
        case What::DUCK:
        case What::PICK:   return 0;
        case What::PLACE:  return slot * 255 / (slots(track) - 1);
        default:           return at.knob[size_t(it.knob)] * 255 / std::max(1, fxrack::knob_max(at.effect, it.knob));
    }
}

bool rack_row_main(const fxrack::Settings& rack, int slot, int row, bool track) {
    const auto& at = rack[size_t(slot)];
    if (at.effect == fxrack::NONE) return false;
    const int k = track ? picked_knob(at) : fxrack::main_knob(at.effect);
    const Row it = row_at(at, row, track);
    return k < 0 ? it.what == What::MIX : it.what == What::KNOB && it.knob == k;
}

RackRow rack_row_kind(const fxrack::Settings& rack, int slot, int row, bool track, int* knob) {
    const Row it = row_at(rack[size_t(slot)], row, track);
    if (knob) *knob = it.knob;
    return it.what;
}

int rack_row_edit(fxrack::Settings& rack, int slot, int row, int direction, bool coarse, bool track) {
    if (row < 0 || row >= rack_row_count(rack, slot, track)) return slot;
    auto& at = rack[size_t(slot)];
    const Row it = row_at(at, row, track);
    switch (it.what) {
        case What::EFFECT: {
            const int next = std::clamp(at.effect + direction, 0, last_effect(track));
            if (next != at.effect) at = fxrack::default_slot(next);
            break;
        }
        case What::ON:   at.on = direction > 0; break;
        case What::MIX:  at.mix = std::clamp(at.mix + direction * (coarse ? 16 : 1), 0, 255); break;
        case What::TYPE: at.mode = std::clamp(at.mode + direction, 0, fxrack::mode_count(at.effect) - 1); break;
        case What::DUCK: break;
        case What::PICK:
            // Past the knobs this type does not have and the one no command moves.
            for (int k = picked_knob(at) + direction, main = fxrack::main_knob(at.effect); k >= -1 && k < fxrack::kKnobs; k += direction)
                if (k < 0 ? main < 0 : fxrack::knob_name(at.effect, at.mode, k) && fxrack::pickable(at.effect, k)) {
                    at.pick = k == main ? 0 : k + 1;
                    break;
                }
            break;
        case What::PLACE: {
            const int next = std::clamp(slot + direction, 0, slots(track) - 1);
            std::swap(rack[size_t(slot)], rack[size_t(next)]);
            return next;
        }
        default: {
            const int most = fxrack::knob_max(at.effect, it.knob);
            int& v = at.knob[size_t(it.knob)];
            v = std::clamp(v + direction * (coarse && most > 16 ? 16 : 1), 0, most);
        }
    }
    return slot;
}

void rack_row_reset(fxrack::Settings& rack, int slot, int row, bool track) {
    if (row < 0 || row >= rack_row_count(rack, slot, track)) return;
    auto& at = rack[size_t(slot)];
    const auto own = fxrack::default_slot(at.effect);
    const Row it = row_at(at, row, track);
    switch (it.what) {
        case What::EFFECT: at = {}; break;   // the slot is empty again
        case What::ON:     at.on = own.on; break;
        case What::MIX:    at.mix = own.mix; break;
        case What::TYPE:   at.mode = own.mode; break;
        case What::PICK:   at.pick = 0; break;
        case What::DUCK:
        case What::PLACE:  break;
        default:           at.knob[size_t(it.knob)] = own.knob[size_t(it.knob)];
    }
}

}  // namespace pt::ui
