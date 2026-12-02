/* FIND HITS in the sample editor: the engine's side (which PCM, zero-crossing snap). The finder
   itself is in onset-detector.cpp. All reads are on the editor thread. */
#include "audio-engine.h"
#include "onset-detector.h"
#include "common/load_progress.h"

#include <algorithm>

int AudioEngine::detectTransients(int id, int sensitivity, int sourceRate, const TransientScan& scan,
                                  int* outMarkers, int maxMarkers) {
    if (id < 0 || id >= 256 || !samples[id] || !outMarkers || maxMarkers <= 0 || sourceRate <= 0)
        return 0;
    setFlushToZeroForCurrentThread();
    const int length = sampleLengths[id];
    // Audition FX modifies PCM until the next action. Analyze the clean edited
    // sample in that case, just as Save and TO INST do.
    const bool preview = fxPreviewBackupId == id && fxPreviewBackup && fxPreviewBackupLen == length;
    const float* left = preview ? fxPreviewBackup : samples[id].load();
    const float* right = preview ? fxPreviewBackupRight : samplesRight[id].load();
    const int mode = right ? std::clamp(scan.sourceMode, 0, 3) : 0;

    pt::OnsetRequest rq;
    rq.first = std::clamp(scan.first, 0, length);
    rq.end = scan.end < 0 ? length : std::clamp(scan.end, rq.first, length);
    rq.rate = std::clamp(sourceRate, 4000, 384000);
    rq.sensitivity = sensitivity;
    rq.type = scan.type;
    rq.count = scan.count;
    rq.cancellable = scan.cancellable;
    bool cancelled = false;
    const auto hits = pt::find_onsets(pt::OnsetSource{left, right, mode, length}, rq, maxMarkers, &cancelled);
    if (cancelled || (scan.cancellable && !pt::load_tick(1.f))) return 0;

    int count = 0;
    for (int frame : hits) {
        if (scan.snap && !preview) {
            const int snapped = findZeroCrossing(id, frame, -1, std::max(1, rq.rate * 2 / 1000), mode);
            if (snapped > rq.first && snapped < rq.end) frame = snapped;
        }
        if (count > 0 && frame <= outMarkers[count - 1]) continue;
        outMarkers[count++] = frame;
    }
    return count;
}
