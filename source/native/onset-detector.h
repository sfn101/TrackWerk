#pragma once
// The sample editor's hit finder (FIND HITS), free of the engine so a check can run it on a WAV.
// Runs on the UI thread only, never in the audio callback.
#include <cstdint>
#include <vector>

namespace pt {

struct OnsetSource {
    const float* left = nullptr;
    const float* right = nullptr;   // null for mono
    int mode = 0;                   // 0 left, 1 right, 2 both sides apart, 3 the two mixed
    int length = 0;

    float sample(int frame, int plane) const {
        if (frame < 0 || frame >= length) return 0.f;
        if (mode == 3) return (left[frame] + right[frame]) * .5f;
        return (mode == 1 || plane == 1) ? right[frame] : left[frame];
    }
    float activity(int frame) const;
};

enum OnsetType { ONSET_DRUMS = 0, ONSET_TONAL = 1 };

struct OnsetRequest {
    int first = 0, end = 0;   // the frames to scan
    int rate = 44100;
    int sensitivity = 64;     // 0..255: higher admits weaker hits
    int type = ONSET_DRUMS;
    int count = 0;            // 0 = as many as stand out, else keep exactly the N strongest
    bool cancellable = false; // ticks pt::load_tick and stops when refused
};

// Hit frames in time order, at most `maxHits` (the strongest win). Empty when cancelled.
std::vector<int> find_onsets(const OnsetSource& source, const OnsetRequest& request, int maxHits,
                             bool* cancelled = nullptr);

} // namespace pt
