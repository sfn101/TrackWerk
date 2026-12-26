#include "ui/studio_rack.h"

#include <algorithm>
#include <cctype>
#include <utility>

#include "studio/synth.h"
#include "ui/studio.h"

namespace pt::ui {

namespace {
enum class What { EFFECT, ON, MIX, KNOB, TYPE, PLACE };
struct Row { What what; int knob; };

// The second knob of the simple view: the main one, or the first when MIX is the main one (REVERB).
int front_knob(const fxrack::SlotSettings& at) {
    const int main = fxrack::main_knob(at.effect);
    return main >= 0 ? main : 0;
}

Row row_at(const fxrack::SlotSettings& at, int row) {
    static constexpr What FIRST[] = {What::EFFECT, What::ON, What::MIX};
    if (row < 3) return {FIRST[std::max(0, row)], 0};
    if (row == 3) return {What::KNOB, front_knob(at)};
    int left = row - 4;
    if (fxrack::mode_count(at.effect) > 1 && left-- == 0) return {What::TYPE, 0};
    for (int k = 0; k < fxrack::kKnobs; ++k)
        if (k != front_knob(at) && fxrack::knob_name(at.effect, at.mode, k) && left-- == 0) return {What::KNOB, k};
    return {What::PLACE, 0};
}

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

int rack_row_count(const fxrack::Settings& rack, int slot) {
    const auto& at = rack[size_t(slot)];
    if (at.effect == fxrack::NONE) return 1;
    int n = 4;
    while (row_at(at, n).what != What::PLACE) ++n;
    return n + 1;
}

std::string rack_effect_name(const fxrack::Settings& rack, int slot) { return sentence(fxrack::effect_name(rack[size_t(slot)].effect)); }

std::string rack_row_label(const fxrack::Settings& rack, int slot, int row) {
    const auto& at = rack[size_t(slot)];
    const Row it = row_at(at, row);
    switch (it.what) {
        case What::EFFECT: return "Effect";
        case What::ON:     return "On";
        case What::MIX:    return "Mix";
        case What::TYPE:   return "Type";
        case What::PLACE:  return "Place";
        default:           return sentence(fxrack::knob_name(at.effect, at.mode, it.knob));
    }
}

std::string rack_row_value(const fxrack::Settings& rack, int slot, int row) {
    const auto& at = rack[size_t(slot)];
    const Row it = row_at(at, row);
    switch (it.what) {
        case What::EFFECT: return rack_effect_name(rack, slot);
        case What::ON:     return at.on ? "On" : "Off";
        case What::MIX:    return percent(at.mix);
        case What::TYPE:   return sentence(fxrack::mode_name(at.effect, at.mode));
        case What::PLACE:  return std::to_string(slot + 1) + " / " + std::to_string(fxrack::kSlots);
        default:           return fxrack::knob_text(at.effect, at.mode, it.knob, at.knob[size_t(it.knob)]);
    }
}

int rack_row_level(const fxrack::Settings& rack, int slot, int row) {
    const auto& at = rack[size_t(slot)];
    const Row it = row_at(at, row);
    switch (it.what) {
        case What::EFFECT: return at.effect * 255 / (fxrack::EFFECT_COUNT - 1);
        case What::ON:     return at.on ? 255 : 0;
        case What::MIX:    return at.mix;
        case What::TYPE:   return at.mode * 255 / std::max(1, fxrack::mode_count(at.effect) - 1);
        case What::PLACE:  return slot * 255 / (fxrack::kSlots - 1);
        default:           return at.knob[size_t(it.knob)] * 255 / std::max(1, fxrack::knob_max(at.effect, it.knob));
    }
}

bool rack_row_main(const fxrack::Settings& rack, int slot, int row) {
    const auto& at = rack[size_t(slot)];
    return at.effect != fxrack::NONE && row == (fxrack::main_knob(at.effect) >= 0 ? 3 : 2);
}

int rack_row_edit(fxrack::Settings& rack, int slot, int row, int direction, bool coarse) {
    if (row < 0 || row >= rack_row_count(rack, slot)) return slot;
    auto& at = rack[size_t(slot)];
    const Row it = row_at(at, row);
    switch (it.what) {
        case What::EFFECT: {
            const int next = std::clamp(at.effect + direction, 0, fxrack::EFFECT_COUNT - 1);
            if (next != at.effect) at = fxrack::default_slot(next);
            break;
        }
        case What::ON:   at.on = direction > 0; break;
        case What::MIX:  at.mix = std::clamp(at.mix + direction * (coarse ? 16 : 1), 0, 255); break;
        case What::TYPE: at.mode = std::clamp(at.mode + direction, 0, fxrack::mode_count(at.effect) - 1); break;
        case What::PLACE: {
            const int next = std::clamp(slot + direction, 0, fxrack::kSlots - 1);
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

void rack_row_reset(fxrack::Settings& rack, int slot, int row) {
    if (row < 0 || row >= rack_row_count(rack, slot)) return;
    auto& at = rack[size_t(slot)];
    const auto own = fxrack::default_slot(at.effect);
    const Row it = row_at(at, row);
    switch (it.what) {
        case What::EFFECT: at = {}; break;   // the slot is empty again
        case What::ON:     at.on = own.on; break;
        case What::MIX:    at.mix = own.mix; break;
        case What::TYPE:   at.mode = own.mode; break;
        case What::PLACE:  break;
        default:           at.knob[size_t(it.knob)] = own.knob[size_t(it.knob)];
    }
}

}  // namespace pt::ui
