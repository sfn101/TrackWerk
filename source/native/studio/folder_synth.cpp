// The folder synth registry (folder_synth.h), from the list the build writes. A unit of its own, so the
// folders' headers never meet the Mutable firmware's macros in synth.cpp.
#include "folder_synth.h"
#include "synth_params.h"
#include "folder_synths.gen.h"

namespace studio {
namespace {
const folder_gen::Built* find(int model) {
    for (const auto& b : folder_gen::kBuilt)
        if (b.info && b.number == model) return &b;
    return nullptr;
}
// What a folder promises, checked once: a broken synth.h fails here, not in the audio thread.
bool usable(const FolderSynthInfo& i) {
    return i.name && i.macroCount >= 0 && i.macroCount <= 3 && i.controlCount >= 0 && i.controlCount <= kSynthParams &&
           (i.controlCount == 0 || i.controls) && i.shownControls >= 0 && i.shownControls <= i.controlCount &&
           i.presets && i.presetCount >= 1 && i.presetCount <= 16 && i.voiceBytes <= kFolderVoiceBytes &&
           i.voiceAlign <= 16 && i.construct;
}
}  // namespace

const FolderSynthInfo* folder_synth(int model) {
    if (model < kFirstFolderModel) return nullptr;
    const auto* b = find(model);
    if (!b) return nullptr;
    const FolderSynthInfo& i = b->info();
    return usable(i) ? &i : nullptr;
}

bool folder_registered(int model) {
    if (model < kFirstFolderModel) return false;
    for (int n : folder_gen::kRegistered)
        if (n == model) return true;
    return false;
}

int folder_built_count() {
    int n = 0;
    for (const auto& b : folder_gen::kBuilt)
        if (b.info && folder_synth(b.number)) ++n;
    return n;
}

int folder_built_model(int index) {
    // The index-th smallest built number; the list is short, so a plain count does.
    for (const auto& b : folder_gen::kBuilt) {
        if (!b.info || !folder_synth(b.number)) continue;
        int below = 0;
        for (const auto& o : folder_gen::kBuilt)
            if (o.info && folder_synth(o.number) && o.number < b.number) ++below;
        if (below == index) return b.number;
    }
    return -1;
}

bool folder_is_candidate(int model) {
    const auto* b = find(model);
    return b && b->candidate;
}

}  // namespace studio
