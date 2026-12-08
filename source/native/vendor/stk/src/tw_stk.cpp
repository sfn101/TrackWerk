// TrackWerk's additions to STK (GPL-3.0-or-later): MemWvIn / MemLoop, see tw_stk.h.
#include "tw_stk.h"

namespace tw_stk {
namespace {
// StkFrames::interpolate on a table; `next` is the sample after `i` (the first one again, for a loop's end).
inline stk::StkFloat interpolate(const RawWave& w, stk::StkFloat scale, stk::StkFloat time, unsigned long next_at_end) {
    const unsigned long i = static_cast<unsigned long>(time);
    const stk::StkFloat alpha = time - static_cast<stk::StkFloat>(i);
    stk::StkFloat out = w.data[i] * scale;
    if (alpha > 0.0) {
        const unsigned long j = i + 1 < w.size ? i + 1 : next_at_end;
        out += alpha * (w.data[j] * scale - out);
    }
    return out;
}
}  // namespace

// As FileWvIn::openFile does for a raw file: one channel, the file's 22050 Hz against the sample rate, normalized.
void MemWvIn::setWave(const RawWave& wave) {
    wave_ = &wave;
    scale_ = wave.peak > 0 ? 1.0 / wave.peak : 0.0;
    chunking_ = false;
    fileSize_ = wave.size;
    lastFrame_.resize(1, 1);
    setRate(22050.0 / stk::Stk::sampleRate());
    reset();
}

// FileWvIn::tick, reading the table.
stk::StkFloat MemWvIn::tick(unsigned int) {
    if (finished_ || !wave_) return 0.0;
    if (time_ < 0.0 || time_ > static_cast<stk::StkFloat>(fileSize_ - 1.0)) {
        lastFrame_[0] = 0.0;
        finished_ = true;
        return 0.0;
    }
    lastFrame_[0] = interpolate_ ? interpolate(*wave_, scale_, time_, fileSize_ - 1) : wave_->data[static_cast<unsigned long>(time_)] * scale_;
    time_ += rate_;
    return lastFrame_[0];
}

// As FileLoop::openFile does: the first frame follows the last, for the interpolation across the loop.
void MemLoop::setWave(const RawWave& wave) {
    wave_ = &wave;
    scale_ = wave.peak > 0 ? 1.0 / wave.peak : 0.0;
    chunking_ = false;
    fileSize_ = wave.size;
    lastFrame_.resize(1, 1);
    setRate(22050.0 / stk::Stk::sampleRate());
    reset();
}

// FileLoop::tick, reading the table.
stk::StkFloat MemLoop::tick(unsigned int) {
    if (finished_ || !wave_) return 0.0;
    while (time_ < 0.0) time_ += fileSize_;
    while (time_ >= fileSize_) time_ -= fileSize_;
    stk::StkFloat tyme = time_;
    if (phaseOffset_) {
        tyme += phaseOffset_;
        while (tyme < 0.0) tyme += fileSize_;
        while (tyme >= fileSize_) tyme -= fileSize_;
    }
    lastFrame_[0] = interpolate_ ? interpolate(*wave_, scale_, tyme, 0) : wave_->data[static_cast<unsigned long>(tyme)] * scale_;
    time_ += rate_;
    return lastFrame_[0];
}

}  // namespace tw_stk
